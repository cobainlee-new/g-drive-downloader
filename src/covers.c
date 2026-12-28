/*
 * covers.c - Covers: a game of the USB stick is picked, then a picture of the Google Drive folder, or a cover of AutoBleem's
 * own databases - or it is left without one.
 *   - a picture is downloaded into RAM, decoded with the library AutoBleem's menu decodes covers with, and only then
 *     written into the game's folder under the name AutoBleem looks for (usbgames.h)
 *   - AutoBleem's databases are only read (coversdb.h)
 *   - the console's own games are in its own memory, which is not written: console-covers.sh
 * (C) Cobain Lee. License: GPL-3.0-or-later.
 */
#define _GNU_SOURCE
#include "common.h"
#include "functions.h"
#include "settings.h"
#include "drivelists.h"
#include "usbgames.h"
#include "coversdb.h"
#include "pictures.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

#define CONSOLE_SIDE 512	/* one for a game of the console: it is kept in RAM while the console is on */
#define MAX_SIDE 1024		/* a larger picture is made smaller: AutoBleem draws covers 226 wide and decodes them whole */

static char base_dir[400], empty_png[400];	/* AutoBleem's cover databases; the blank disc a game without a cover gets */

/* the whole picture; AutoBleem itself cuts a little off a square one's sides, for its CD case */
static void draw_cover(const struct shown *p, int x, int y, const char *without)
{
	fill(x - 6, y - 6, COVER_W + 12, COVER_H + 12, 0x000000, 255);
	fill(x, y, COVER_W, COVER_H, 0x182648, 255);
	if (p && p->tex) {
		SDL_Rect to;
		picture_fit(p->w, p->h, COVER_W, COVER_H, &to.w, &to.h);
		to.x = x + (COVER_W - to.w) / 2;
		to.y = y + (COVER_H - to.h) / 2;
		SDL_RenderCopy(ren, p->tex, NULL, &to);
	} else if (without) {
		draw_text_fit(without, 22, x + COVER_W / 2, y + COVER_H / 2 - 14, COVER_W - 20, C_DIM, 1);
	}
	outline(x - 6, y - 6, COVER_W + 12, COVER_H + 12, 1, C_DARK, 255);
}

/* ------------------------------------------------------------------------------------------------ the screens */
static void draw_side(const struct shown *p, const char *without, const char *name, const char *under)
{
	fill(SIDE_X, 170, SIDE_W, LS_VISIBLE * 52 + 12, C_PANEL, 255);
	draw_cover(p, SIDE_MID - COVER_W / 2, 188, without);
	draw_wrapped(name, 22, SIDE_MID, 556, SIDE_W - 24, 2, C_TEXT);
	draw_text_fit(under, 20, SIDE_MID, 618, SIDE_W - 24, C_DIM, 1);
}

/* ------------------------------------------------------------------------------------------------ the games */
/* what AutoBleem shows for a game: its empty case, the App's blank disc as the user wanted, or a cover - the game's own
 * file, AutoBleem's thumbnail or the console's */
enum { COVER_NONE, COVER_BLANK, COVER_THERE };
static struct { char kind, changed; } *covers;	/* by game */
static void make_game_rows(void);
static struct row *game_rows, *picture_rows, *base_rows;
static int chosen_game;

static char cover_kind(int game)
{
	char path[1200];
	if (game_no_cover(game))
		return COVER_BLANK;
	return game_shown(game, path, sizeof(path)) ? COVER_THERE : COVER_NONE;
}

static void tick_games(void)
{
	old_step(ls_n > 0 ? ls_sel : -1, 0);
}

static void side_games(void)
{
	char text[80];
	if (ls_n == 0) {
		draw_side(NULL, "", "", "");
		return;
	}
	picture_text(&old.pic, text, sizeof(text));
	draw_side(&old.pic, old_without(), game_title(ls_sel), text[0] ? text : game_serial(ls_sel));
}

static void tick_pictures(void)
{
	view_step(ls_n > 0 ? ls_sel : -1, 0);
}

static void side_pictures(void)
{
	static const char *dots[] = { "Loading", "Loading.", "Loading..", "Loading..." };
	char text[80], under[160];
	if (ls_n == 0) {
		draw_side(NULL, "", "", "");
		return;
	}
	picture_text(&view.pic, text, sizeof(text));
	snprintf(under, sizeof(under), "%s%s%s", view_source == FROM_BASE ? coversdb_serial(ls_sel) : "", view_source == FROM_BASE && text[0] ? "  -  " : "", text);
	draw_side(&view.pic, view.state == V_FAILED ? "No picture" : view.state == V_LOADING ? dots[SDL_GetTicks() / 400 % 4] : "",
		  view.state == V_FAILED ? view.why : picture_title(ls_sel), under);
}

static void draw_change(void)
{
	char text[80];
	const int left = 330, right = W - 330, y = 214;

	draw_header();
	fill(48, 122, W - 96, 526, C_PANEL, 255);
	draw_text_slide(game_title(chosen_game), 32, W / 2, 132, W - 160, C_TEXT, 1);
	draw_text("Now", 22, left, 178, C_DIM, 1);
	draw_text("New cover", 22, right, 178, C_ACCENT, 1);
	draw_cover(&old.pic, left - COVER_W / 2, y, old_without());
	draw_cover(&view.pic, right - COVER_W / 2, y, "");
	draw_arrow(y + COVER_H / 2);
	picture_text(&old.pic, text, sizeof(text));
	draw_text(text, 20, left, y + COVER_H + 14, C_DIM, 1);
	draw_text_slide(picture_title(view.index), 22, right, y + COVER_H + 12, 520, C_TEXT, 1);
	picture_text(&view.pic, text, sizeof(text));
	draw_text(text, 20, right, y + COVER_H + 40, C_DIM, 1);
	draw_hints(covers[chosen_game].kind == COVER_THERE ? "X:Replace the cover|O:Back" : "X:Use this cover|O:Back");
}

/* a cover of one of the console's games was chosen or given up: seen to by console-covers.sh. 0: it could not */
static int cover_console(void)
{
	char script[500];
	int st = -1;
	pid_t pid;

	if (!game_console(chosen_game))
		return 1;
	snprintf(script, sizeof(script), "%s/console-covers.sh", app_dir);
	pid = fork();
	if (pid == 0) {
		execl("/bin/sh", "sh", script, (char *)NULL);
		_exit(127);
	}
	if (pid < 0 || waitpid(pid, &st, 0) != pid || !WIFEXITED(st) || WEXITSTATUS(st) != 0) {
		logmsg("%s: %d", script, st);
		return 0;
	}
	return 1;
}

static const char not_shown[] = "The choice is saved, but the console did not let the App show it";

/* the picture downloaded written as the game's cover: 1 when it is */
static int save_cover(void)
{
	char file[500], small[500], path[1200];
	const char *from = file;
	int ok, why, console = game_console(chosen_game), most = console ? CONSOLE_SIDE : MAX_SIDE;

	busy_frame("Writing to the USB stick...", 0);
	picture_file(view.index, file, sizeof(file));
	snprintf(small, sizeof(small), "%s/small", temp_dir);
	if ((view.pic.w > most || view.pic.h > most || (console && view.pic.kind != PICTURE_PNG)) &&
	    shrink(file, view.pic.kind, small, most, most, console))
		from = small;
	ok = game_set_cover(chosen_game, from, console && from == small ? PICTURE_PNG : view.pic.kind);
	why = errno;
	unlink(small);
	covers[chosen_game].kind = cover_kind(chosen_game);
	old_forget();
	if (!ok) {
		logmsg("%s: %s", game_folder(chosen_game), strerror(why));
		old_step(chosen_game, 1);
		tell(C_ERR, why == ENOSPC ? "The USB stick is full" : console ? "The cover could not be written to the USB stick" :
		     "The cover could not be written to the game's folder");
		return 0;
	}
	ok = cover_console();
	covers[chosen_game].changed = 1;
	make_game_rows();
	logmsg("%s: %s%s", path, picture_title(view.index), view_source == FROM_BASE ? " (AutoBleem's)" : "");
	old_step(chosen_game, 1);
	if (ok)
		tell(C_OK, "Done - AutoBleem shows it after you leave the App");
	else
		tell(C_WARN, not_shown);
	return 1;
}

/* old and new side by side, until the new one is written or Back: 1 when it is */
static int screen_change(void)
{
	struct screen under = screen_keep();
	int done = 0;

	old_step(chosen_game, 1);
	screen_is(draw_change, "old and new cover");
	while (!done && !quit_requested) {
		int b;
		draw_change();
		present();
		b = pump();
		if (b == BN_BACK)
			break;
		if (b == BN_OK)
			done = save_cover();
	}
	screen_back(&under);
	return done;
}

/* the covers of AutoBleem's databases, read the first time they are wanted: how many; 0 and why is told */
static Uint32 base_frame;

static int base_step(int so_far)
{
	char text[80];
	if (SDL_GetTicks() - base_frame < 100)
		return 1;
	snprintf(text, sizeof(text), "Reading AutoBleem's covers... (%d)", so_far);
	if (!busy_frame(text, 1))
		return 0;
	base_frame = SDL_GetTicks();
	return 1;
}

static int read_base(void)
{
	int i, n;

	if (base_rows)
		return coversdb_count();
	base_frame = 0;
	n = coversdb_read(base_dir, base_step);
	if (n < 0)
		return 0;
	logmsg("%s: %d covers in %d databases", base_dir, n, coversdb_files());
	if (n == 0) {
		tell(C_WARN, "AutoBleem's cover databases are not on this USB stick");
		return 0;
	}
	base_rows = calloc(n, sizeof(*base_rows));
	if (!base_rows)
		exit(4);
	for (i = 0; i < n; i++) {
		struct row *r = &base_rows[i];
		snprintf(r->left, sizeof(r->left), "%s", coversdb_title(i));
		r->color = C_TEXT;
		snprintf(r->tag, sizeof(r->tag), "%s", coversdb_region(i));
		r->tag_color = C_DARK;
	}
	return n;
}

/* the game left without a cover: 1 when it is */
static int leave_without(void)
{
	char path[1200];
	int why, done = 0;

	/* chosen for it before: written again without asking - the App's picture may be another by now */
	if (!game_no_cover(chosen_game) &&
	    !confirm(game_cover(chosen_game, path, sizeof(path)) ? "Leave it without a cover? The one it has is deleted"
								  : "Leave it without a cover?"))
		return 0;
	busy_frame("Writing to the USB stick...", 0);
	if (!game_set_no_cover(chosen_game, empty_png)) {
		why = errno;
		logmsg("%s: no cover: %s", game_folder(chosen_game), strerror(why));
		tell(C_ERR, why == ENOSPC ? "The USB stick is full" : why == ENOENT || why == EINVAL ?
		     "The App's picture no-cover.png was not found - copy the App again" : "It could not be written to the USB stick");
	} else {
		done = 1;
		if (!cover_console()) {
			tell(C_WARN, not_shown);
		} else {
			logmsg("%s: left without a cover", game_folder(chosen_game));
			tell(C_OK, "Done - AutoBleem shows it without a cover after you leave the App");
		}
	}
	covers[chosen_game].kind = cover_kind(chosen_game);
	covers[chosen_game].changed = 0;
	old_forget();
	old_step(chosen_game, 1);	/* the list is to be seen again */
	make_game_rows();
	return done;
}

/* the cover file taken away: AutoBleem chooses again. 1 when it is gone. Only offered for a game that has one */
static int delete_cover(void)
{
	char path[1200];
	int why, done = 0, console = game_console(chosen_game);

	if (!game_cover(chosen_game, path, sizeof(path)))
		return 0;
	if (!confirm(console ? "Put the console's cover back? The one it has is deleted" : "Delete the cover? AutoBleem then chooses one itself"))
		return 0;
	busy_frame("Deleting...", 0);
	if (!game_delete_cover(chosen_game)) {
		why = errno;
		logmsg("%s: %s", path, strerror(why));
		tell(C_ERR, "The cover could not be deleted");
	} else {
		done = 1;
		if (!cover_console()) {
			tell(C_WARN, not_shown);
		} else {
			logmsg("%s: deleted", path);
			tell(C_OK, console ? "Done - the console's cover is back after you leave the App" : "Deleted - at its next scan AutoBleem puts its own there, if it has one");
		}
	}
	covers[chosen_game].kind = cover_kind(chosen_game);
	covers[chosen_game].changed = 0;
	old_forget();
	old_step(chosen_game, 1);	/* the list is to be seen again */
	make_game_rows();
	return done;
}

static void read_games(void)
{
	int i, n = usb_games(), without = 0;

	snprintf(base_dir, sizeof(base_dir), "%s/Autobleem/bin/db", root_dir);
	snprintf(empty_png, sizeof(empty_png), "%s/no-cover.png", app_dir);
	covers = calloc(n + 1, sizeof(*covers));
	game_rows = calloc(n + 1, sizeof(*game_rows));
	if (!covers || !game_rows)
		exit(4);
	for (i = 0; i < n; i++) {
		covers[i].kind = cover_kind(i);
		without += covers[i].kind != COVER_THERE;
	}
	logmsg("%d games, %d without a cover", n, without);
}

static void make_game_rows(void)
{
	static const struct { const char *state; Uint32 color; } kinds[] = {
		{ "No cover", C_WARN }, { "Blank cover", C_DIM }, { "Cover", C_TEXT } };
	int i, n = games_count();
	for (i = 0; i < n; i++) {
		struct row *r = &game_rows[i];
		game_row(i, r);
		snprintf(r->tag, sizeof(r->tag), "%s", covers[i].changed ? "New cover" : kinds[(int)covers[i].kind].state);
		r->tag_color = covers[i].changed ? C_OK : kinds[(int)covers[i].kind].color;
	}
}

/* a picture for the game chosen, until one is its cover (1) or Back (0). Back from the two covers: the pictures again */
static int screen_pictures(void)
{
	struct screen under = screen_keep();
	char title[300], name[200];
	int sel, button, done = 0;

	if (view_source == FROM_BASE) {
		sel = coversdb_match(game_title(chosen_game), game_serial(chosen_game));
		if (sel < 0)
			sel = coversdb_near(game_title(chosen_game));
	} else {
		sel = drive_rows(DF_PICTURES, chosen_game, &picture_rows);
	}
	fit_text(game_title(chosen_game), 32, 440, name, sizeof(name), 0);
	snprintf(title, sizeof(title), "Cover for %s", name);
	while (!done && !quit_requested) {
		int n = view_source == FROM_BASE ? coversdb_count() : dfiles_count(DF_PICTURES);
		side_list(side_pictures, tick_pictures);
		sel = list_screen(title, view_source == FROM_BASE ? base_rows : picture_rows, n, sel,
				  view_source == FROM_BASE ? "X:Choose|L:Page|R:Page|2:Letter|O:Back" : "X:Choose|P:Read again|L:Page|R:Page|2:Letter|O:Back",
				  "No pictures (.png, .jpg) in the folder", &button);
		if (sel < 0)
			break;
		ls_keep_top = 1;
		if (button == BN_START && view_source != FROM_BASE) {
			view_clear();
			if (list_ready(F_COVERS, 1)) {
				sel = drive_rows(DF_PICTURES, chosen_game, &picture_rows);
				ls_keep_top = 0;
			}
			continue;
		}
		if (button != BN_OK || n == 0)
			continue;
		if (view.state == V_FAILED)
			view_clear();		/* once more */
		do
			view_step(sel, 1);
		while (view.state != V_READY && view.state != V_FAILED && busy_frame("Downloading the picture...", 1));
		if (view.state == V_FAILED)
			tell(C_ERR, "%s", view.why);
		else if (view.state != V_READY)
			view_clear();		/* stopped */
		else
			done = screen_change();
		ls_keep_top = 1;
	}
	view_clear();
	screen_back(&under);
	return done;
}

/* where the game's cover is to come from, until it has it: then the games again. Given up on the way: the choice again */
static void screen_source(void)
{
	const char *sources[] = { "A picture from Google Drive", "A cover from AutoBleem's database", "No cover",
				  game_console(chosen_game) ? "The console's cover" : "Delete the cover" };
	static int last;		/* the next game's is likely the same */
	int done = 0;

	while (!done && !quit_requested) {
		char path[1200];
		int n = game_cover(chosen_game, path, sizeof(path)) ? 4 : 3;	/* the last one: only with a cover to take away */
		int source = popup(game_title(chosen_game), sources, n, last < n ? last : 0);
		if (source < 0)
			return;
		last = source;
		view_source = source == 1 ? FROM_BASE : FROM_COVERS;
		if (source == 2)
			done = leave_without();
		else if (source == 3)
			done = delete_cover();
		else if (view_source == FROM_BASE ? read_base() > 0 : list_ready(F_COVERS, 0))
			done = screen_pictures();
	}
}

void screen_covers(void)
{
	static int sel;
	struct screen under = screen_keep();

	pictures_open(SHAPE_COVER, game_shown);
	if (!covers)
		read_games();
	while (!quit_requested) {
		char title[80];
		int n = games_count(), button, choice;

		make_game_rows();
		snprintf(title, sizeof(title), "Your games  -  %d", n);
		side_list(side_games, tick_games);
		choice = list_screen(title, game_rows, n, sel, "X:Change the cover|L:Page|R:Page|2:Letter|O:Back",
				     "No games here: let AutoBleem scan them first", &button);
		sel = choice < 0 ? ls_sel : choice;	/* the next time it opens here */
		if (choice < 0)
			break;
		if (button == BN_OK && n > 0) {
			chosen_game = sel;
			screen_source();
		}
		ls_keep_top = 1;
	}
	pictures_close();
	screen_back(&under);
}
