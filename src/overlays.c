/*
 * overlays.c - Overlays: a game of the USB stick is picked, then a PNG of the Google Drive folder that the emulator is to
 * draw over the game - a frame at its sides, for one. As Covers (covers.c), but the picture goes to the stick's folder
 * Overlays, named as the game's folder - or a game of the console (usbgames.h) - and the emulator is told to show it.
 * (C) Cobain Lee. License: GPL-3.0-or-later.
 */
#define _GNU_SOURCE
#include "common.h"
#include "functions.h"
#include "settings.h"
#include "drivelists.h"
#include "usbgames.h"
#include "pictures.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* the emulator takes no larger one than MOST; such a picture is saved as large as a television shows it */
#define MOST_W 3840
#define MOST_H 2160
#define SAVED_W 1920
#define SAVED_H 1080

#define SIDE_PIC_W 360		/* next to a list */
#define PIC_H(w) ((w) * 9 / 16)

static char overlay_dir[400];
static struct { char has, changed; } *overlays;	/* by game */
static struct row *game_rows, *picture_rows;
static int chosen_game;

static int find_overlay(int game, char *path, int size)
{
	return game_overlay(game, overlay_dir, path, size);
}

/* ------------------------------------------------------------------------------------------------ the screens */
/* a television with a game on it, 4:3 in the middle, and the overlay over it */
static void draw_overlay(const struct shown *p, int x, int y, int w, const char *without)
{
	const int h = PIC_H(w), game_w = h * 4 / 3;

	fill(x - 6, y - 6, w + 12, h + 12, 0x000000, 255);
	fill(x + (w - game_w) / 2, y, game_w, h, 0x2c4a86, 255);
	if (p && p->tex) {
		SDL_Rect to = { x, y, w, h };
		draw_text("Game", 24, x + w / 2, y + h / 2 - 16, C_TEXT, 1);
		SDL_RenderCopy(ren, p->tex, NULL, &to);
	} else if (without) {
		draw_text_fit(without, 22, x + w / 2, y + h / 2 - 14, game_w - 20, C_TEXT, 1);
	}
	outline(x - 6, y - 6, w + 12, h + 12, 1, C_DARK, 255);
}

static const char hides[] = "Not transparent: it hides the game";

static void draw_side(const struct shown *p, const char *without, const char *name, const char *under)
{
	const int y = 188 + PIC_H(SIDE_PIC_W);

	fill(SIDE_X, 170, SIDE_W, LS_VISIBLE * 52 + 12, C_PANEL, 255);
	draw_overlay(p, SIDE_MID - SIDE_PIC_W / 2, 188, SIDE_PIC_W, without);
	draw_wrapped(name, 22, SIDE_MID, y + 24, SIDE_W - 24, 3, C_TEXT);
	draw_text_fit(under, 20, SIDE_MID, y + 116, SIDE_W - 24, C_DIM, 1);
	if (p && p->tex && p->hides)
		draw_text_fit(hides, 20, SIDE_MID, y + 146, SIDE_W - 24, C_WARN, 1);
}

static const char *without_old(void)
{
	return !old.loaded ? "" : old.pic.why ? "It cannot be shown" : "No overlay";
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
	draw_side(&old.pic, without_old(), game_title(ls_sel), text[0] ? text : game_serial(ls_sel));
}

static void tick_pictures(void)
{
	view_step(ls_n > 0 ? ls_sel : -1, 0);
}

static void side_pictures(void)
{
	static const char *dots[] = { "Loading", "Loading.", "Loading..", "Loading..." };
	char text[80];
	if (ls_n == 0) {
		draw_side(NULL, "", "", "");
		return;
	}
	picture_text(&view.pic, text, sizeof(text));
	draw_side(&view.pic, view.state == V_FAILED ? "No picture" : view.state == V_LOADING ? dots[SDL_GetTicks() / 400 % 4] : "",
		  view.state == V_FAILED ? view.why : picture_title(ls_sel), text);
}

static void draw_change(void)
{
	char text[80];
	const int left = 334, right = W - 334, y = 232, under = y + SCREEN_H;

	draw_header();
	fill(48, 122, W - 96, 526, C_PANEL, 255);
	draw_text_slide(game_title(chosen_game), 32, W / 2, 132, W - 160, C_TEXT, 1);
	draw_text("Now", 22, left, 192, C_DIM, 1);
	draw_text("New overlay", 22, right, 192, C_ACCENT, 1);
	draw_overlay(&old.pic, left - 500 / 2, y, 500, without_old());
	draw_overlay(&view.pic, right - 500 / 2, y, 500, "");
	draw_arrow(y + PIC_H(500) / 2);
	picture_text(&old.pic, text, sizeof(text));
	draw_text(text, 20, left, under + 4, C_DIM, 1);
	draw_text_slide(picture_title(view.index), 22, right, under + 2, 520, C_TEXT, 1);
	picture_text(&view.pic, text, sizeof(text));
	draw_text(text, 20, right, under + 32, C_DIM, 1);
	if (view.pic.hides)
		draw_text(hides, 22, right, under + 62, C_WARN, 1);
	draw_hints(overlays[chosen_game].has ? "X:Replace the overlay|O:Back" : "X:Use this overlay|O:Back");
}

/* ------------------------------------------------------------------------------------------------ the games */
static void make_game_rows(void)
{
	int i, n = games_count();
	for (i = 0; i < n; i++) {
		struct row *r = &game_rows[i];
		game_row(i, r);
		snprintf(r->tag, sizeof(r->tag), "%s", !overlays[i].has ? "No overlay" : overlays[i].changed ? "New overlay" : "Overlay");
		r->tag_color = !overlays[i].has ? C_DIM : overlays[i].changed ? C_OK : C_TEXT;
	}
}

/* what the stick has now; two games with folders of one name share their overlay */
static void look_again(void)
{
	char path[1200];
	int i, n = games_count();
	for (i = 0; i < n; i++) {
		overlays[i].has = find_overlay(i, path, sizeof(path));
		if (!overlays[i].has)
			overlays[i].changed = 0;
	}
	make_game_rows();
	old_forget();
	old_step(chosen_game, 1);	/* the list is to be seen again */
}

/* the picture downloaded written as the game's overlay and turned on in its settings: 1, 2 when only the first; 0 */
static int save_overlay(void)
{
	char file[500], small[500], path[1200];
	const char *from = file;
	int ok, why;

	busy_frame("Writing to the USB stick...", 0);
	picture_file(view.index, file, sizeof(file));
	snprintf(small, sizeof(small), "%s/small", temp_dir);
	if ((view.pic.w > MOST_W || view.pic.h > MOST_H) && shrink(file, view.pic.kind, small, SAVED_W, SAVED_H, 0))
		from = small;
	ok = game_set_overlay(chosen_game, overlay_dir, from);
	why = errno;
	unlink(small);
	if (ok && !game_use_overlay(chosen_game, 1)) {
		logmsg("the overlay is not turned on: %s", strerror(errno));
		ok = 2;
	}
	if (ok)
		overlays[chosen_game].changed = 1;
	look_again();
	find_overlay(chosen_game, path, sizeof(path));
	logmsg("%s: %s%s%s", path, picture_title(view.index), ok ? "" : ": ", ok ? "" : strerror(why));
	if (!ok)
		tell(C_ERR, why == ENOSPC ? "The USB stick is full" : "The overlay could not be written to the USB stick");
	return ok;
}

/* old and new side by side, until the new one is written or Back: 1 when it is */
static int screen_change(void)
{
	struct screen under = screen_keep();
	int saved = 0;

	old_step(chosen_game, 1);
	screen_is(draw_change, "old and new overlay");
	while (!saved && !quit_requested) {
		int b;
		draw_change();
		present();
		b = pump();
		if (b == BN_BACK)
			break;
		if (b == BN_OK) {
			saved = save_overlay();
			if (saved == 1)
				tell(C_OK, "Done - the game has it on the next time you start it");
			else if (saved)
				tell(C_WARN, "The overlay is saved, but not turned on: in the game's menu, Picture > Overlay");
		}
	}
	screen_back(&under);
	return saved != 0;
}

/* 1 when it is gone. Only offered for a game that has one */
static int delete_overlay(void)
{
	char path[1200];

	if (!find_overlay(chosen_game, path, sizeof(path)) || !confirm("Delete the overlay of this game?"))
		return 0;
	busy_frame("Deleting...", 0);
	if (!game_delete_overlay(chosen_game, overlay_dir)) {
		logmsg("%s: %s", path, strerror(errno));
		tell(C_ERR, "The overlay could not be deleted");
		return 0;
	}
	logmsg("%s: deleted", path);
	if (!game_use_overlay(chosen_game, 0))
		logmsg("it is not turned off: %s", strerror(errno));	/* without its picture the emulator shows none */
	look_again();
	tell(C_OK, "Deleted - the game is shown without it");
	return 1;
}

/* a picture for the game chosen, until one is its overlay (1) or Back (0). Back from the two overlays: the pictures again */
static int screen_pictures(void)
{
	struct screen under = screen_keep();
	char title[300], name[200];
	int sel = drive_rows(DF_OVERLAYS, chosen_game, &picture_rows), button, done = 0;

	fit_text(game_title(chosen_game), 32, 420, name, sizeof(name), 0);
	snprintf(title, sizeof(title), "Overlay for %s", name);
	while (!done && !quit_requested) {
		int n = dfiles_count(DF_OVERLAYS);
		side_list(side_pictures, tick_pictures);
		sel = list_screen(title, picture_rows, n, sel, "X:Choose|P:Read again|L:Page|R:Page|2:Letter|O:Back",
				  "No pictures (.png) in the folder", &button);
		if (sel < 0)
			break;
		ls_keep_top = 1;
		if (button == BN_START) {
			view_clear();
			if (list_ready(F_OVERLAYS, 1)) {
				sel = drive_rows(DF_OVERLAYS, chosen_game, &picture_rows);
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

/* what is to be done, until it is: then the games again. Given up on the way: the choice again. A game without an overlay
 * can only get one: nothing to choose, the pictures open at once */
static void screen_source(void)
{
	static const char *sources[] = { "A picture from Google Drive", "Delete the overlay" };
	int source = 0, done = 0;

	if (!overlays[chosen_game].has) {
		if (list_ready(F_OVERLAYS, 0))
			screen_pictures();
		return;
	}
	while (!done && !quit_requested) {
		source = popup(game_title(chosen_game), sources, 2, source);
		if (source < 0)
			return;
		if (source == 1)
			done = delete_overlay();
		else if (list_ready(F_OVERLAYS, 0))
			done = screen_pictures();
	}
}

void screen_overlays(void)
{
	static int sel;
	struct screen under = screen_keep();
	int n;

	pictures_open(SHAPE_SCREEN, find_overlay);
	view_source = FROM_OVERLAYS;
	n = usb_games();
	if (!overlays) {
		snprintf(overlay_dir, sizeof(overlay_dir), "%s/Overlays", root_dir);
		overlays = calloc((size_t)n + 1, sizeof(*overlays));
		game_rows = calloc((size_t)n + 1, sizeof(*game_rows));
		if (!overlays || !game_rows)
			exit(4);
		look_again();
	}
	while (!quit_requested) {
		char title[80];
		int button, choice;

		snprintf(title, sizeof(title), "Your games  -  %d", n);
		side_list(side_games, tick_games);
		choice = list_screen(title, game_rows, n, sel, "X:Change the overlay|L:Page|R:Page|2:Letter|O:Back",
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
