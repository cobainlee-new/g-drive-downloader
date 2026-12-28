/*
 * cards.c - Memory Cards: those of the Google Drive folder brought to the cards AutoBleem keeps on the USB stick; single
 * saves, copied as AutoBleem's own memory card manager does it, or a whole card.
 *   - nothing is ever written to Google Drive, and no AutoBleem file but the card chosen (stock.h)
 *   - the card there was is kept first: "Undo the last change"
 * (C) Cobain Lee. License: GPL-3.0-or-later.
 */
#define _GNU_SOURCE
#include "common.h"
#include "functions.h"
#include "settings.h"
#include "drivelists.h"
#include "stock.h"
#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

#define MAX_BYTES 1048576	/* of a card's file; the largest known is 135 KB */

static char safe_dir[400];

/* ------------------------------------------------------------------------------------------------ a card on the screen */
struct face {
	struct card c;
	int there;		/* 1 a card, 0 none yet (c is a blank one), -1 it cannot be read */
	SDL_Texture *icons;	/* 3 frames across, 15 blocks down, 16 x 16 each */
};

static void face_icons(struct face *f)
{
	static uint32_t px[CARD_SLOTS * 16][48];
	uint32_t one[256];
	int s, k, i;

	if (!f->icons) {
		SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");	/* whole pixels, as on the PlayStation */
		f->icons = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 48, CARD_SLOTS * 16);
		SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
		if (!f->icons)
			return;
		SDL_SetTextureBlendMode(f->icons, SDL_BLENDMODE_BLEND);
	}
	for (s = 0; s < CARD_SLOTS; s++)
		for (k = 0; k < 3; k++) {
			card_icon(&f->c, s, k, one);
			for (i = 0; i < 256; i++)
				px[s * 16 + i / 16][k * 16 + i % 16] = one[i];
		}
	SDL_UpdateTexture(f->icons, NULL, px, 48 * 4);
}

static void draw_block(const struct face *f, int slot, int x, int y, int size, int frame)
{
	SDL_Rect from = { frame * 16, slot * 16, 16, 16 }, to = { x, y, size, size };
	int dim = card_slot(&f->c, slot) == SLOT_MORE ? 90 : 255;
	if (!f->icons)
		return;
	SDL_SetTextureColorMod(f->icons, (Uint8)dim, (Uint8)dim, (Uint8)dim);
	SDL_RenderCopy(ren, f->icons, &from, &to);
}

static const char *plural(int n, const char *one, const char *more)
{
	return n == 1 ? one : more;
}

static void contents(const struct card *c, char *out, size_t n)
{
	int saves = card_saves(c), used = card_used(c);
	if (used == 0)
		snprintf(out, n, "Empty");
	else
		snprintf(out, n, "%d %s, %d of 15 blocks", saves, plural(saves, "save", "saves"), used);
}

/* the titles of a card's saves, one after the other */
static void titles(const struct card *c, char *out, size_t n)
{
	char title[100];
	size_t at = 0;
	int i, left = card_saves(c);

	out[0] = 0;
	for (i = 0; i < CARD_SLOTS; i++) {
		if (card_slot(c, i) != SLOT_SAVE)
			continue;
		card_title(c, i, title, sizeof(title));
		if (at > 200) {
			snprintf(out + at, n - at, " and %d more", left);
			return;
		}
		at += (size_t)snprintf(out + at, n - at, "%s%s", at ? ", " : "", title);
		left--;
	}
}

/* its 15 blocks, 5 by 3, and its saves by title under them */
static void draw_face(const struct face *f, int mid, int y, int w, int lines)
{
	char text[128], title[100];
	int i, n = 0, x = mid - 160, saves = card_saves(&f->c);

	for (i = 0; i < CARD_SLOTS; i++) {
		fill(x + i % 5 * 64 + 4, y + i / 5 * 64 + 4, 56, 56, 0x182648, 255);
		draw_block(f, i, x + i % 5 * 64 + 8, y + i / 5 * 64 + 8, 48, 0);
	}
	y += 3 * 64 + 8;
	contents(&f->c, text, sizeof(text));
	draw_text(f->there == 0 ? "No card yet" : text, 22, mid, y, C_ACCENT, 1);
	y += 32;
	for (i = 0; i < CARD_SLOTS; i++) {
		if (card_slot(&f->c, i) != SLOT_SAVE)
			continue;
		if (n == lines - 1 && saves > lines) {
			snprintf(text, sizeof(text), "and %d more", saves - n);
			draw_text(text, 20, mid, y, C_DIM, 1);
			return;
		}
		card_title(&f->c, i, title, sizeof(title));
		draw_text_fit(title, 20, mid, y, w - 24, C_TEXT, 1);
		y += 26;
		n++;
	}
}

/* ------------------------------------------------------------------------------------------------ the Drive card under the cursor */
/* The one the list stands on is downloaded and shown next to it. Those downloaded stay in RAM until Memory Cards is left. */
enum { V_NONE, V_WAIT, V_LOADING, V_READY, V_FAILED };
static struct {
	int index, state;
	Uint32 since;
	pid_t pid;
	char why[120];
	struct face face;
} view = { .index = -1 };

static void view_clear(void)
{
	char part[500];
	if (view.pid > 0) {
		fetch_stop(view.pid);
		snprintf(part, sizeof(part), "%s/part", temp_dir);
		unlink(part);
	}
	view.pid = 0;
	view.index = -1;
	view.state = V_NONE;
	view.why[0] = 0;
}

static void view_fail(const char *why)
{
	view.state = V_FAILED;
	snprintf(view.why, sizeof(view.why), "%s", why);
	logmsg("card %s: %s", dfile_title(DF_CARDS, view.index), why);
}

static void view_show(const char *file)
{
	long size = 0;
	unsigned char *bytes = read_file(file, &size);
	int ok = bytes && card_take(&view.face.c, bytes, size);
	free(bytes);
	if (!ok) {
		unlink(file);
		view_fail("It is not a memory card");
		return;
	}
	view.face.there = 1;
	face_icons(&view.face);
	view.state = V_READY;
}

/* a step of it; `now`: without waiting whether the cursor stays */
static void view_step(int index, int now)
{
	char file[500], part[500], url[700];
	int code;

	if (index != view.index) {
		view_clear();
		view.index = index;
		view.state = V_WAIT;
		view.since = SDL_GetTicks();
	}
	if (index < 0 || view.state == V_NONE)
		return;
	snprintf(file, sizeof(file), "%s/card-%s", temp_dir, dfile_id(DF_CARDS, index));
	snprintf(part, sizeof(part), "%s/part", temp_dir);
	if (view.state == V_WAIT) {
		Uint32 waited = SDL_GetTicks() - view.since;
		if (!now && waited < 100)
			return;
		if (file_size(file) > 0) {
			view_show(file);
		} else if (now || waited >= 350) {
			unlink(part);
			dfile_url(DF_CARDS, index, url, sizeof(url));
			view.pid = fetch_start(url, part, 0);
			view.state = V_LOADING;
		}
		return;
	}
	if (view.state != V_LOADING)
		return;
	code = fetch_done(view.pid);
	if (code == -1 && file_size(part) <= MAX_BYTES)
		return;
	if (code == -1) {
		int i = view.index;
		view_clear();
		view.index = i;
		view_fail("It is not a memory card");
		return;
	}
	view.pid = 0;
	if (code != 0) {
		unlink(part);
		view_fail(fetch_error(code));
	} else if (is_page(part)) {
		unlink(part);
		view_fail("This memory card could not be downloaded");
	} else if (rename(part, file) != 0) {
		unlink(part);
		view_fail("There is no memory left for it");
	} else {
		view_show(file);
	}
}

/* ------------------------------------------------------------------------------------------------ the cards of the stick */
static struct row *card_rows, *drive_rows;
static int *shown_cards, nshown;	/* the rows are these cards of stock.h */
static int only_saves;			/* the list is that of the cards with saves in them */
static char *changed;			/* by card: written in this run */
static int chosen;			/* the card of the stick everything is done to */
static struct { int index, loaded; Uint32 since; struct face face; } mine = { .index = -1 };

static void mine_step(int card, int now)
{
	if (card != mine.index) {
		mine.index = card;
		mine.loaded = 0;
		mine.since = SDL_GetTicks();
	}
	if (card < 0 || mine.loaded || (!now && SDL_GetTicks() - mine.since < 100))
		return;
	mine.loaded = 1;
	mine.face.there = stock_load(card, &mine.face.c);
	if (mine.face.there >= 0)
		face_icons(&mine.face);
}

/* "Shared card, used by Tekken 3, Rayman and 2 more games"; "" for a game's own card */
static void sharing(int card, char *out, size_t n)
{
	int i, users = stock_users(card);
	size_t at;

	out[0] = 0;
	if (!stock_shared(card)[0])
		return;
	at = (size_t)snprintf(out, n, "Shared card \"%s\", used by ", stock_shared(card));
	if (users == 0)
		snprintf(out + at, n - at, "no game");
	for (i = 0; i < users && at < n; i++) {
		if (i == 3 && users > 4) {
			snprintf(out + at, n - at, " and %d more games", users - i);
			break;
		}
		at += (size_t)snprintf(out + at, n - at, "%s%s", i == 0 ? "" : i == users - 1 ? " and " : ", ", stock_user(card, i));
	}
}

static void tick_cards(void)
{
	mine_step(ls_n > 0 ? shown_cards[ls_sel] : -1, 0);
}

static void side_cards(void)
{
	char text[400];
	fill(SIDE_X, 170, SIDE_W, LS_VISIBLE * 52 + 12, C_PANEL, 255);
	if (ls_n == 0 || !mine.loaded)
		return;
	if (mine.face.there < 0) {
		draw_text("This card is damaged", 24, SIDE_MID, 370, C_ERR, 1);
		return;
	}
	draw_face(&mine.face, SIDE_MID, 178, SIDE_W, 5);
	sharing(mine.index, text, sizeof(text));
	draw_lines(text, 18, SIDE_X + 16, 570, SIDE_W - 32, 3, C_WARN, 1);
}

static void card_row(struct row *r, int i)
{
	int saves = stock_saves(i), kind = stock_kind(i);
	char state[40];

	memset(r, 0, sizeof(*r));
	/* a shared card has a name of its own; the games that play with it say so in their state */
	snprintf(r->left, sizeof(r->left), kind == STOCK_SHARED ? "%s  [Shared card]" : "%s", stock_title(i));
	r->color = C_TEXT;
	r->columns = COLUMNS;
	r->group = kind;
	snprintf(r->place, sizeof(r->place), "%s", kind == STOCK_CONSOLE ? "Console" : "USB");
	if (saves == -2)
		snprintf(state, sizeof(state), "Damaged");
	else if (saves > 0)
		snprintf(state, sizeof(state), "%d %s", saves, plural(saves, "save", "saves"));
	else
		snprintf(state, sizeof(state), "Empty");
	if (changed[i]) {
		snprintf(r->tag, sizeof(r->tag), "Changed, %s", state);
		r->tag_color = C_OK;
	} else if (kind != STOCK_SHARED && stock_shared(i)[0]) {
		snprintf(r->tag, sizeof(r->tag), "%s, shared", state);
		r->tag_color = saves == -2 ? C_ERR : C_WARN;
	} else {
		snprintf(r->tag, sizeof(r->tag), "%s", state);
		r->tag_color = saves == -2 ? C_ERR : saves > 0 ? C_TEXT : C_DIM;
	}
}

static void make_card_rows(void)
{
	int i;

	nshown = 0;
	for (i = 0; i < stock_count(); i++)	/* the one just emptied stays: what became of it is to be seen */
		if (!only_saves || stock_saves(i) > 0 || stock_saves(i) == -2 || (i == chosen && changed[i])) {
			shown_cards[nshown] = i;
			card_row(&card_rows[nshown++], i);
		}
}

/* AutoBleem keeps a crashed game's card aside until it starts again: writing one now could undo that, or be undone */
static int can_write(void)
{
	if (!stock_busy())
		return 1;
	tell(C_ERR, "The last game did not end well: restart the console first, AutoBleem then puts its card back");
	return 0;
}

static int write_failed(int why)
{
	logmsg("%s: %s", stock_title(chosen), strerror(why));
	tell(C_ERR, why == ENOSPC ? "The USB stick is full. The card is as it was"
				  : why == EROFS ? "The USB stick is read-only. The card is as it was"
						 : "The card could not be written. It is as it was");
	return 0;
}

static void written(void)
{
	int i;
	/* a shared card is in the list more than once */
	for (i = 0; i < stock_count(); i++)
		if (i == chosen || (stock_shared(chosen)[0] && strcmp(stock_shared(i), stock_shared(chosen)) == 0))
			changed[i] = 1;
	/* the list is to be seen again, under what is open now: the same rows, as they are now */
	for (i = 0; i < nshown; i++)
		card_row(&card_rows[i], shown_cards[i]);
	mine.index = -1;
	mine_step(chosen, 1);
	logmsg("%s: written, %d saves now", stock_title(chosen), stock_saves(chosen));
}

#define AFRESH "Your card is written. Now start the game afresh: its resume point may not know it"

/* ------------------------------------------------------------------------------------------------ saves from card to card */
/*
 * AutoBleem's memory card manager, with its buttons: the stick's card on the left, the Drive's on the right. Only the
 * left one changes, and nothing is written before the changes were shown and confirmed.
 */
#define GRID_Y 172
#define CELL 80
#define LEFT_X 64
#define RIGHT_X (W - 64 - 3 * CELL)
static struct { struct face left; struct card before; int side, col, row, slot_was; Uint32 since; char title[200]; } ed;

static int ed_slot(void) { return ed.row * 3 + ed.col; }
static const struct face *ed_face(void) { return ed.side ? &view.face : &ed.left; }

static void draw_grid(const struct face *f, int x, int side, const char *name, const char *where)
{
	char text[80];
	int i;

	draw_text(where, 18, x + 120, 112, C_DIM, 1);
	(ed.side == side ? draw_text_slide : draw_text_fit)(name, 22, x + 120, 136, 250, ed.side == side ? C_TEXT : C_DIM, 1);
	fill(x - 4, GRID_Y - 4, 3 * CELL + 8, 5 * CELL + 8, C_PANEL, 255);
	for (i = 0; i < CARD_SLOTS; i++) {
		int cx = x + i % 3 * CELL, cy = GRID_Y + i / 3 * CELL, here = ed.side == side && i == ed_slot(), frame = 0;
		fill(cx + 3, cy + 3, CELL - 6, CELL - 6, 0x182648, 255);
		if (here) {
			int frames = card_frames(&f->c, i);
			if (frames > 1)
				frame = (int)((SDL_GetTicks() - ed.since) / (frames == 2 ? 320 : 220)) % frames;
		}
		draw_block(f, i, cx + 8, cy + 8, 64, frame);
		if (here)
			outline(cx, cy, CELL, CELL, 4, C_ACCENT, 255);
	}
	contents(&f->c, text, sizeof(text));
	draw_text(text, 20, x + 120, GRID_Y + 5 * CELL + 12, C_DIM, 1);
	snprintf(text, sizeof(text), "%d free", card_free(&f->c));
	draw_text(text, 20, x + 120, GRID_Y + 5 * CELL + 38, C_DIM, 1);
}

static void draw_editor(void)
{
	const struct face *f = ed_face();
	int slot = ed_slot(), kind = card_slot(&f->c, slot), top = kind == SLOT_MORE ? card_first(&f->c, slot) : slot;
	int x = 340, w = W - 680, blocks[CARD_SLOTS], n;
	char text[200], other[32];

	draw_header();
	draw_grid(&ed.left, LEFT_X, 0, stock_shared(chosen)[0] ? stock_shared(chosen) : stock_title(chosen), "On the USB stick");
	draw_grid(&view.face, RIGHT_X, 1, dfile_title(DF_CARDS, view.index), "Google Drive  -  is not changed");
	fill(x, GRID_Y - 4, w, 5 * CELL + 8, C_PANEL, 255);
	if (top >= 0 && card_slot(&f->c, top) == SLOT_SAVE) {
		card_title(&f->c, top, text, sizeof(text));
		draw_lines(text, 30, x + 28, GRID_Y + 24, w - 56, 3, C_TEXT, 1);
		card_code(&f->c, top, other);
		snprintf(text, sizeof(text), "Game code:  %s", other);
		draw_text(text, 24, x + 28, GRID_Y + 160, C_DIM, 0);
		card_name(&f->c, top, other);
		snprintf(text, sizeof(text), "Save's name:  %s", other);
		draw_text(text, 24, x + 28, GRID_Y + 196, C_DIM, 0);
		n = card_chain(&f->c, top, blocks);
		if (n == 0)
			snprintf(text, sizeof(text), "This save is damaged");
		else
			snprintf(text, sizeof(text), "Size:  %d %s", n, plural(n, "block", "blocks"));
		draw_text(text, 24, x + 28, GRID_Y + 232, n ? C_DIM : C_ERR, 0);
		if (ed.side) {
			card_name(&f->c, top, other);
			n = card_find(&ed.left.c, other);
			if (n >= 0)
				draw_text(card_same(&ed.left.c, n, &f->c, top) ? "The same save is on the left already"
									     : "The left card has another one of this name", 22, x + 28, GRID_Y + 280,
					  card_same(&ed.left.c, n, &f->c, top) ? C_OK : C_WARN, 0);
		}
	} else {
		draw_text(kind == SLOT_FREE ? "Free block" : "Damaged block", 30, x + 28, GRID_Y + 24, C_DIM, 0);
	}
	if (memcmp(ed.before.b, ed.left.c.b, CARD_SIZE) != 0)
		draw_text("Changed  -  written when you leave (Circle)", 22, x + 28, GRID_Y + 360, C_WARN, 0);
	draw_hints(ed.side ? "S:Copy to the USB stick|P:Another Drive card|X:Start over|O:Back"
			   : "T:Delete|E:Defragment|P:Another Drive card|X:Start over|O:Back");
}

static void ed_move(int dx, int dy)
{
	ed.col += dx;
	if (ed.col < 0 || ed.col > 2) {	/* over the edge is the other card */
		ed.side = !ed.side;
		ed.col = ed.col < 0 ? 2 : 0;
	}
	ed.row += dy;
	ed.row = ed.row < 0 ? 0 : ed.row > 4 ? 4 : ed.row;
	ed.since = SDL_GetTicks();
}

static void ed_copy(void)
{
	static const char *items[] = { "Yes, replace that save", "No, keep the one on my card" };
	char name[21], title[100], text[300];
	int slot = ed_slot(), there, blocks[CARD_SLOTS], n;
	struct card trial;

	if (!ed.side) {
		tell(C_WARN, "Copying goes from the Drive card to yours: pick a save on the right");
		return;
	}
	if (card_slot(&view.face.c, slot) == SLOT_MORE)
		slot = card_first(&view.face.c, slot);
	if (slot < 0 || card_slot(&view.face.c, slot) != SLOT_SAVE)
		return;
	n = card_chain(&view.face.c, slot, blocks);
	if (n == 0) {
		tell(C_ERR, "This save is damaged: it cannot be copied");
		return;
	}
	card_name(&view.face.c, slot, name);
	card_title(&view.face.c, slot, title, sizeof(title));
	trial = ed.left.c;
	there = card_find(&trial, name);
	if (there >= 0) {	/* a game finds its save by the name: two of one name and it only sees the first */
		char old[100];
		const char *texts[] = { text, "A game only sees one of them. The save on your card would be lost.", NULL };
		if (card_same(&trial, there, &view.face.c, slot)) {
			tell(C_OK, "The same save is on your card already");
			return;
		}
		card_title(&trial, there, old, sizeof(old));
		snprintf(text, sizeof(text), "Your card has a save of the same game slot already: \"%s\". The one from Google Drive is \"%s\".", old, title);
		if (warning(C_WARN, "Replace the save on your card?", texts, items, 2) != 0)
			return;
		card_delete(&trial, there);
	}
	if (!card_copy(&view.face.c, slot, &trial)) {
		tell(C_ERR, "Not enough room: it needs %d %s, your card has %d free", n, plural(n, "block", "blocks"), card_free(&trial));
		return;
	}
	ed.left.c = trial;
	face_icons(&ed.left);
	logmsg("copied: %s (%s)", name, title);
}

static void ed_delete(void)
{
	static const char *items[] = { "Yes, delete it", "No, keep it" };
	char title[100], text[200];
	const char *texts[] = { text, NULL };
	int slot = ed_slot();

	if (ed.side) {
		tell(C_WARN, "The cards on Google Drive are never changed here");
		return;
	}
	if (card_slot(&ed.left.c, slot) == SLOT_MORE && card_first(&ed.left.c, slot) >= 0)
		slot = card_first(&ed.left.c, slot);
	if (card_slot(&ed.left.c, slot) != SLOT_SAVE && card_slot(&ed.left.c, slot) != SLOT_MORE)
		return;
	card_title(&ed.left.c, slot, title, sizeof(title));
	snprintf(text, sizeof(text), "\"%s\" would go from your card.", title[0] ? title : "A damaged block");
	if (warning(C_WARN, "Delete this save?", texts, items, 2) != 0)
		return;
	card_delete(&ed.left.c, slot);
	face_icons(&ed.left);
	logmsg("deleted: %s", title);
}

/* what became of the card: the saves that came, those written over, those that are gone */
static int differences(const struct card *was, const struct card *is, char *out, size_t n)
{
	static const char *const what[] = { "Copied in: ", "Replaced: ", "Deleted: " };
	int k, i, all = 0;
	size_t at = 0;

	out[0] = 0;
	for (k = 0; k < 3; k++) {
		const struct card *from = k == 2 ? was : is, *in = k == 2 ? is : was;
		int count = 0;
		for (i = 0; i < CARD_SLOTS && at + 140 < n; i++) {
			char name[21], title[100];
			int other;
			if (card_slot(from, i) != SLOT_SAVE)
				continue;
			card_name(from, i, name);
			other = card_find(in, name);
			if (k == 1 ? other < 0 || card_same(from, i, in, other) : other >= 0)
				continue;
			card_title(from, i, title, sizeof(title));
			at += (size_t)snprintf(out + at, n - at, "%s%s", count ? ", " : at ? ".  " : "", count ? "" : what[k]);
			at += (size_t)snprintf(out + at, n - at, "%s", title);
			count++;
		}
		all += count;
	}
	return all;
}

/* leaving with changes: 0 to go on, 1 there are none (any more), 2 they are written */
static int ed_leave(void)
{
	static const char *items[] = { "Write them to my card", "Throw the changes away", "Go on editing" };
	static const char kept[] = "A copy of the card as it was is kept: \"Undo the last change\" brings it back.";
	char what[700], shared[400];
	const char *texts[4];
	int n = 0, choice;

	if (memcmp(ed.before.b, ed.left.c.b, CARD_SIZE) == 0)
		return 1;
	if (!differences(&ed.before, &ed.left.c, what, sizeof(what)))
		snprintf(what, sizeof(what), "The saves are the same, in other blocks.");
	texts[n++] = what;
	sharing(chosen, shared, sizeof(shared));
	if (shared[0])
		texts[n++] = shared;
	if (ed.left.there > 0)
		texts[n++] = kept;
	texts[n] = NULL;
	choice = warning(C_WARN, "Write the changes to your card?", texts, items, 3);
	if (choice == 1) {	/* gone: what is opened next starts with the card there is */
		ed.left.c = ed.before;
		face_icons(&ed.left);
	}
	if (choice != 0)
		return choice == 1;
	if (!can_write())
		return 0;
	busy_frame("Writing to the USB stick...", 0);
	if (!stock_save(chosen, &ed.left.c))
		return write_failed(errno);
	ed.before = ed.left.c;
	ed.left.there = 1;
	written();
	tell(C_OK, AFRESH);
	return 2;
}

static int start_over(void)
{
	static const char *items[] = { "Yes, start over", "No" };
	static const char *texts[] = { "The changes made here are thrown away. Your card on the USB stick stays as it is.", NULL };
	if (memcmp(ed.before.b, ed.left.c.b, CARD_SIZE) == 0 || warning(C_WARN, "Start over?", texts, items, 2) != 0)
		return 0;
	ed.left.c = ed.before;
	face_icons(&ed.left);
	return 1;
}

/* the card `view` has with the one chosen, until another Drive card is wanted: with Start the changes stay, with Circle
 * they are written or thrown away first. 1 when they are written */
static int screen_editor(void)
{
	struct screen under = screen_keep();
	int over = 0;

	screen_is(draw_editor, "editor");
	ed.side = 1;		/* where there is something to copy */
	ed.col = ed.row = 0;
	ed.since = SDL_GetTicks();
	while (!over && !quit_requested) {
		int b;
		draw_editor();
		present();
		b = pump();
		switch (b) {
		case BN_LEFT: ed_move(-1, 0); break;
		case BN_RIGHT: ed_move(1, 0); break;
		case BN_UP: ed_move(0, -1); break;
		case BN_DOWN: ed_move(0, 1); break;
		case BN_SQUARE: ed_copy(); break;
		case BN_TRIANGLE: ed_delete(); break;
		case BN_OK: start_over(); break;
		case BN_SELECT:
			if (ed.side)
				tell(C_WARN, "The cards on Google Drive are never changed here");
			else if (!card_compact(&ed.left.c))
				tell(C_ERR, "A save on this card is damaged: it is left as it is");
			face_icons(&ed.left);
			break;
		case BN_START: over = 1; break;
		case BN_BACK: over = ed_leave(); break;
		}
	}
	screen_back(&under);
	return over == 2;
}

/* ------------------------------------------------------------------------------------------------ a whole card */
static void draw_replace(void)
{
	const int left = 326, right = W - 326, y = 230;
	int i;

	draw_header();
	fill(48, 122, W - 96, 526, C_PANEL, 255);
	draw_text_slide(stock_title(chosen), 32, W / 2, 128, W - 160, C_TEXT, 1);
	draw_text("Your card now", 22, left, 172, C_DIM, 1);
	draw_text("From Google Drive", 22, right, 172, C_ACCENT, 1);
	draw_text_slide(dfile_title(DF_CARDS, view.index), 20, right, 200, 480, C_TEXT, 1);
	draw_text_slide(stock_shared(chosen)[0] ? stock_shared(chosen) : "This game's own card", 20, left, 200, 480, C_TEXT, 1);
	if (mine.face.there >= 0)
		draw_face(&mine.face, left, y, 520, 7);
	else
		draw_text("This card is damaged", 24, left, y + 90, C_ERR, 1);
	draw_face(&view.face, right, y, 520, 7);
	fill(W / 2 + 4, y + 90, 40, 9, C_ACCENT, 255);	/* from the right to the left */
	for (i = 0; i < 24; i++)
		fill(W / 2 - 20 + i, y + 94 - i, 1, 2 * i + 1, C_ACCENT, 255);
	draw_hints("X:Replace the whole card|O:Back");
}

/* 0 to go on here, 1 it is not to be written: another Drive card is wanted, 2 it is written */
static int replace_card(void)
{
	static const char *items[] = { "Yes, replace the whole card", "No, keep my card" };
	static const char kept[] = "A copy of the card as it is now is kept: \"Undo the last change\" brings it back.";
	char lost[500], names[300], shared[400];
	const char *texts[6];
	int i, n = 0, own = 0, saves = mine.face.there > 0 ? card_saves(&mine.face.c) : 0;
	Uint32 color = C_WARN;

	if (mine.face.there > 0 && memcmp(mine.face.c.b, view.face.c.b, CARD_SIZE) == 0) {
		tell(C_OK, "Your card is the same as this one already");
		return 1;
	}
	if (saves > 0) {
		titles(&mine.face.c, names, sizeof(names));
		snprintf(lost, sizeof(lost), "ALL saves of your card are lost, not only one: %s.", names);
		texts[n++] = lost;
		color = C_ERR;
	} else if (mine.face.there < 0) {
		texts[n++] = "Your card is damaged. Its file is kept next to the new one, as card1.mcd.damaged.";
	} else {
		texts[n++] = "Your card is empty: nothing is lost.";
	}
	sharing(chosen, shared, sizeof(shared));
	if (shared[0])
		texts[n++] = shared;
	for (i = 0; i < CARD_SLOTS; i++)
		if (card_slot(&view.face.c, i) == SLOT_SAVE) {
			char code[12];
			card_code(&view.face.c, i, code);
			own += stock_is_of(chosen, code);
		}
	if (card_saves(&view.face.c) == 0)
		texts[n++] = "The card from Google Drive has NO saves.";
	else if (own == 0)
		texts[n++] = "None of the saves from Google Drive is of this game, or of this version of it.";
	if (mine.face.there > 0)
		texts[n++] = kept;
	texts[n] = NULL;
	if (warning(color, "Replace the whole memory card?", texts, items, 2) != 0 || !can_write())
		return 0;
	busy_frame("Writing to the USB stick...", 0);
	if (!stock_save(chosen, &view.face.c)) {
		int why = errno;
		mine.index = -1;
		mine_step(chosen, 1);
		return write_failed(why);
	}
	written();
	tell(C_OK, AFRESH);
	return 2;
}

/* 1 when the card is written */
static int screen_replace(void)
{
	struct screen under = screen_keep();
	int done = 0;

	mine_step(chosen, 1);
	screen_is(draw_replace, "old and new card");
	while (!quit_requested && !done) {
		int b;
		draw_replace();
		present();
		b = pump();
		if (b == BN_BACK)
			break;
		if (b == BN_OK)
			done = replace_card();
	}
	screen_back(&under);
	return done == 2;
}

/* 1 when the card is back as it was */
static int undo(void)
{
	static const char *items[] = { "Yes, put it back", "No, leave it" };
	static struct card c;
	char names[300], text[400], shared[400];
	const char *texts[4];
	int n = 0;

	if (!stock_undo(chosen, &c)) {
		tell(C_ERR, "The copy kept cannot be read");
		return 0;
	}
	titles(&c, names, sizeof(names));
	snprintf(text, sizeof(text), "The card goes back to these saves: %s.", names[0] ? names : "none");
	texts[n++] = text;
	texts[n++] = "The card as it is now is kept in its place.";
	sharing(chosen, shared, sizeof(shared));
	if (shared[0])
		texts[n++] = shared;
	texts[n] = NULL;
	if (warning(C_WARN, "Undo the last change?", texts, items, 2) != 0 || !can_write())
		return 0;
	busy_frame("Writing to the USB stick...", 0);
	if (!stock_undo_do(chosen))
		return write_failed(errno);
	written();
	tell(C_OK, "The card is back as it was before the last change");
	return 1;
}

/* ------------------------------------------------------------------------------------------------ the cards of Google Drive */
static void tick_drive(void)
{
	view_step(ls_n > 0 ? ls_sel : -1, 0);
}

static void side_drive(void)
{
	static const char *dots[] = { "Loading", "Loading.", "Loading..", "Loading..." };
	fill(SIDE_X, 170, SIDE_W, LS_VISIBLE * 52 + 12, C_PANEL, 255);
	if (ls_n == 0)
		return;
	if (view.state == V_READY)
		draw_face(&view.face, SIDE_MID, 178, SIDE_W, 8);
	else if (view.state == V_FAILED)
		draw_lines(view.why, 22, SIDE_X + 24, 350, SIDE_W - 48, 3, C_ERR, 1);
	else if (view.state == V_LOADING)
		draw_text(dots[SDL_GetTicks() / 400 % 4], 24, SIDE_MID, 370, C_DIM, 1);
}

/* ------------------------------------------------------------------------------------------------ the list */
static int copy_file(const char *from, const char *to)
{
	long size = 0;
	unsigned char *bytes = read_file(from, &size);
	FILE *f = bytes ? fopen(to, "wb") : NULL;
	int ok = f && fwrite(bytes, 1, (size_t)size, f) == (size_t)size;
	if (f)
		ok = fclose(f) == 0 && ok;
	free(bytes);
	return ok;
}

/* the copies kept by the G-Drive Cards App there was before this one, for "Undo the last change": taken over once, and
 * left where they are */
static void take_old_copies(void)
{
	char old[420], fresh[420], from[900], to[900];
	DIR *all, *one;
	struct dirent *card, *file;
	int ok = 1, n = 0;

	snprintf(old, sizeof(old), "%s/Apps/g-drive-cards/kept-cards", root_dir);
	snprintf(fresh, sizeof(fresh), "%s.new", safe_dir);
	if (is_dir(safe_dir) || (all = opendir(old)) == NULL)
		return;
	mkdir(fresh, 0755);
	while (ok && (card = readdir(all)) != NULL) {
		if (card->d_name[0] == '.')
			continue;
		snprintf(to, sizeof(to), "%s/%s", fresh, card->d_name);
		snprintf(from, sizeof(from), "%s/%s", old, card->d_name);
		one = opendir(from);
		if (!one)
			continue;
		mkdir(to, 0755);
		while (ok && (file = readdir(one)) != NULL) {
			if (file->d_name[0] == '.')
				continue;
			snprintf(to, sizeof(to), "%s/%s/%s", fresh, card->d_name, file->d_name);
			snprintf(from, sizeof(from), "%s/%s/%s", old, card->d_name, file->d_name);
			ok = copy_file(from, to);
			n++;
		}
		closedir(one);
	}
	closedir(all);
	ok = ok && rename(fresh, safe_dir) == 0;
	logmsg("%d copies kept by G-Drive Cards taken over: %s", n, ok ? "ok" : strerror(errno));
}

static void read_cards(void)
{
	int n;

	snprintf(safe_dir, sizeof(safe_dir), "%s/kept-cards", app_dir);
	take_old_copies();
	n = stock_read(root_dir, safe_dir);
	card_rows = calloc((size_t)n + 1, sizeof(*card_rows));
	shown_cards = calloc((size_t)n + 1, sizeof(*shown_cards));
	changed = calloc((size_t)n + 1, 1);
	if (!card_rows || !shown_cards || !changed)
		exit(4);
	logmsg("%d memory cards on the stick%s", n, stock_busy() ? "; AutoBleem has a card swapped" : "");
}

/* ------------------------------------------------------------------------------------------------ the screens */
/* the cards of Google Drive as rows, and the one like the name of the card chosen */
static int make_drive_rows(void)
{
	int i, n = dfiles_count(DF_CARDS), sel;

	free(drive_rows);
	drive_rows = calloc((size_t)n + 1, sizeof(*drive_rows));
	if (!drive_rows)
		exit(4);
	for (i = 0; i < n; i++) {
		struct row *r = &drive_rows[i];
		snprintf(r->left, sizeof(r->left), "%s", dfile_title(DF_CARDS, i));
		r->color = C_TEXT;
		snprintf(r->tag, sizeof(r->tag), "%s", dfile_folder(DF_CARDS, i));
		r->tag_color = C_DARK;
	}
	sel = dfile_match(DF_CARDS, stock_title(chosen), stock_serial(chosen));
	return sel < 0 ? 0 : sel;
}

/* a Drive card for the one chosen; `whole`: it takes its place, else saves are copied from it. 1 when the card is written */
static int screen_drive(int whole)
{
	struct screen under;
	char title[300], name[200];
	int sel, button, done = 0;

	if (!whole) {
		int there = stock_load(chosen, &ed.left.c);
		if (there < 0) {
			tell(C_ERR, "Your card is damaged: only a whole card can take its place");
			return 0;
		}
		ed.left.there = there;
		ed.before = ed.left.c;
		face_icons(&ed.left);
	}
	if (!list_ready(F_CARDS, 0))
		return 0;
	under = screen_keep();
	sel = make_drive_rows();
	fit_text(stock_title(chosen), 32, 380, name, sizeof(name), 0);
	snprintf(title, sizeof(title), whole ? "New card for %s" : "Saves for %s", name);
	while (!done && !quit_requested) {
		int n = dfiles_count(DF_CARDS);
		side_list(side_drive, tick_drive);
		sel = list_screen(title, drive_rows, n, sel, "X:Choose|P:Read again|L:Page|R:Page|2:Letter|O:Back",
				  "No memory cards (.mcd, .mcr) in the folder", &button);
		if (sel < 0) {
			int left = 1;
			if (!whole)	/* with saves copied from the cards before, it asks - over this list */
				left = ed_leave();
			sel = ls_sel;
			done = left == 2;
			if (left)
				break;
			ls_keep_top = 1;
			continue;
		}
		ls_keep_top = 1;
		if (button == BN_START) {
			view_clear();
			if (list_ready(F_CARDS, 1)) {
				sel = make_drive_rows();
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
		while (view.state != V_READY && view.state != V_FAILED && busy_frame("Downloading the memory card...", 1));
		if (view.state == V_FAILED)
			tell(C_ERR, "%s", view.why);
		else if (view.state != V_READY)
			view_clear();		/* stopped */
		else if (whole)
			done = screen_replace();
		else
			done = screen_editor();
		ls_keep_top = 1;
	}
	view_clear();
	screen_back(&under);
	return done;
}

/* what is to be done with the card chosen, until it is written: then the cards again. Given up on the way: the choice again */
static void screen_card(void)
{
	int last = 0, done = 0;

	while (!done && !quit_requested) {
		const char *items[3];
		char title[400];
		int n = 0, choice;

		items[n++] = "Copy saves from a card on Google Drive";
		items[n++] = "Replace the whole card with one from Google Drive";
		if (stock_undo_there(chosen))
			items[n++] = "Undo the last change";
		snprintf(title, sizeof(title), "%s: %s", stock_shared(chosen)[0] ? "Shared card" : "Card", stock_shared(chosen)[0] ? stock_shared(chosen) : stock_title(chosen));
		/* no single save goes on a damaged card */
		choice = popup(title, items, n, stock_saves(chosen) == -2 ? 1 : last < n ? last : 0);
		if (choice < 0)
			return;
		last = choice;
		if (choice == 2)
			done = undo();
		else if (can_write())
			done = screen_drive(choice == 1);
	}
}

void screen_cards(void)
{
	static int sel;
	struct screen under = screen_keep();

	if (!folder_ready(F_CARDS)) {
		screen_back(&under);
		return;
	}
	if (!card_rows) {
		busy_frame("Reading the memory cards of the USB stick...", 0);
		read_cards();
	}
	can_write();
	while (!quit_requested) {
		char title[80];
		int button, choice;

		make_card_rows();
		snprintf(title, sizeof(title), only_saves ? "Memory cards with saves  -  %d" : "Your memory cards  -  %d", nshown);
		side_list(side_cards, tick_cards);
		choice = list_screen(title, card_rows, nshown, sel,
				     only_saves ? "X:Choose|S:Show all|L:Page|R:Page|2:Letter|O:Back"
						: "X:Choose|S:Only with saves|L:Page|R:Page|2:Letter|O:Back",
				     only_saves ? "No card has a save" : "No games here: let AutoBleem scan them first", &button);
		sel = choice < 0 ? ls_sel : choice;	/* the next time it opens here */
		if (choice < 0)
			break;
		ls_keep_top = 1;
		if (button == BN_SQUARE) {
			int was = nshown > 0 ? shown_cards[sel] : 0;
			only_saves = !only_saves;
			make_card_rows();
			for (sel = 0; sel + 1 < nshown && shown_cards[sel] < was; sel++)
				;
			ls_keep_top = 0;
		} else if (button == BN_OK && nshown > 0) {
			chosen = shown_cards[sel];
			screen_card();
			make_card_rows();	/* one emptied before may be gone now: the cursor stays on the card */
			for (sel = 0; sel + 1 < nshown && shown_cards[sel] < chosen; sel++)
				;
			ls_keep_top = 1;
		}
	}
	view_clear();
	clean_temp();
	screen_back(&under);
}
