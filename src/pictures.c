/*
 * pictures.c - see pictures.h. (C) Cobain Lee. License: GPL-3.0-or-later.
 */
#define _GNU_SOURCE
#include "common.h"
#include "pictures.h"
#include "drivelists.h"
#include "usbgames.h"
#include "coversdb.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <SDL_image.h>

#define MAX_BYTES (30 * MB)	/* of a picture; one is well under that */
#define MAX_PIXELS 40e6		/* 160 MB decoded */

static int shape;
static int (*find_old)(int game, char *path, int size);

/* ------------------------------------------------------------------------------------------------ pictures */
/* `s` from the part `from` averaged down (or up) to w x h: smooth where a plain scaling would flicker */
static SDL_Surface *resized(SDL_Surface *s, SDL_Rect from, int w, int h)
{
	SDL_Surface *out = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
	int x, y, i, j;

	if (!out)
		return NULL;
	for (y = 0; y < h; y++) {
		int y0 = from.y + (int)((Sint64)y * from.h / h), y1 = from.y + (int)((Sint64)(y + 1) * from.h / h);
		Uint32 *to = (Uint32 *)((Uint8 *)out->pixels + y * out->pitch);
		if (y1 <= y0)
			y1 = y0 + 1;
		for (x = 0; x < w; x++) {
			int x0 = from.x + (int)((Sint64)x * from.w / w), x1 = from.x + (int)((Sint64)(x + 1) * from.w / w);
			Uint64 a = 0, r = 0, g = 0, b = 0;
			unsigned n;
			if (x1 <= x0)
				x1 = x0 + 1;
			for (j = y0; j < y1; j++) {
				const Uint32 *p = (const Uint32 *)((const Uint8 *)s->pixels + j * s->pitch) + x0;
				for (i = x0; i < x1; i++, p++) {
					Uint32 pa = *p >> 24;
					a += pa;
					r += ((*p >> 16) & 0xff) * pa;
					g += ((*p >> 8) & 0xff) * pa;
					b += (*p & 0xff) * pa;
				}
			}
			n = (unsigned)(x1 - x0) * (unsigned)(y1 - y0);
			to[x] = a == 0 ? 0 : (Uint32)((a + n / 2) / n) << 24 | (Uint32)(r / a) << 16 | (Uint32)(g / a) << 8 | (Uint32)(b / a);
		}
	}
	return out;
}

/* a picture's file decoded as AutoBleem does it; NULL and why it is no cover */
static SDL_Surface *decode(const char *path, int *kind, const char **why)
{
	SDL_Surface *raw, *s;
	int w, h;

	*kind = picture_kind(path, &w, &h);
	if (*kind == PICTURE_NONE) {
		*why = "It is not a PNG or JPEG picture";
		return NULL;
	}
	if ((double)w * h > MAX_PIXELS) {
		*why = "The picture is too large";
		return NULL;
	}
	raw = IMG_Load(path);
	s = raw ? SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_ARGB8888, 0) : NULL;
	if (!s) {
		logmsg("%s: %s", path, SDL_GetError());
		*why = "AutoBleem cannot read this picture";
	}
	SDL_FreeSurface(raw);
	return s;
}

void drop_shown(struct shown *p)
{
	if (p->tex)
		SDL_DestroyTexture(p->tex);
	memset(p, 0, sizeof(*p));
}

void picture_fit(int w, int h, int most_w, int most_h, int *to_w, int *to_h)
{
	if ((Sint64)w * most_h > (Sint64)h * most_w) {
		*to_w = most_w;
		*to_h = (int)((Sint64)h * most_w / w);
	} else {
		*to_h = most_h;
		*to_w = (int)((Sint64)w * most_h / h);
	}
	if (*to_w < 1)
		*to_w = 1;
	if (*to_h < 1)
		*to_h = 1;
}

/* nothing of the game would be seen in the middle: not one pixel in ten there lets it through */
static int hides_game(const SDL_Surface *s)
{
	int x, y, all = 0, solid = 0;
	for (y = s->h / 4; y < s->h - s->h / 4; y++) {
		const Uint32 *p = (const Uint32 *)((const Uint8 *)s->pixels + y * s->pitch);
		for (x = s->w / 4; x < s->w - s->w / 4; x++, all++)
			solid += (p[x] >> 24) >= 250;
	}
	return solid * 10 > all * 9;
}

int show_file(const char *path, struct shown *p)
{
	SDL_Surface *s, *small;
	SDL_Rect all = { 0, 0, 0, 0 };
	int w = SCREEN_W, h = SCREEN_H;	/* an overlay: the emulator stretches it over the whole screen */

	drop_shown(p);
	p->bytes = file_size(path);
	s = decode(path, &p->kind, &p->why);
	if (!s)
		return 0;
	if (shape == SHAPE_SCREEN && p->kind != PICTURE_PNG) {
		SDL_FreeSurface(s);
		p->why = "It is not a PNG picture";
		return 0;
	}
	all.w = p->w = s->w;
	all.h = p->h = s->h;
	if (shape == SHAPE_COVER)
		picture_fit(all.w, all.h, COVER_W, COVER_H, &w, &h);
	/* a small one keeps its pixels: the screen scales it up, smoothly */
	small = resized(s, all, all.w < w ? all.w : w, all.h < h ? all.h : h);
	SDL_FreeSurface(s);
	if (small) {
		p->hides = shape == SHAPE_SCREEN && hides_game(small);
		p->tex = SDL_CreateTextureFromSurface(ren, small);
		SDL_FreeSurface(small);
	}
	if (!p->tex) {
		p->why = "Not enough memory for this picture";
		return 0;
	}
	SDL_SetTextureBlendMode(p->tex, SDL_BLENDMODE_BLEND);
	return 1;
}

int shrink(const char *path, int kind, const char *out, int most_w, int most_h, int png)
{
	const char *why;
	SDL_Surface *s = decode(path, &kind, &why), *small = NULL;
	SDL_Rect all = { 0, 0, s ? s->w : 0, s ? s->h : 0 };
	int ok = 0, w, h;

	if (s && (all.w > most_w || all.h > most_h)) {
		picture_fit(all.w, all.h, most_w, most_h, &w, &h);
		small = resized(s, all, w, h);
	} else if (s && png) {
		small = s;
		s = NULL;
	}
	if (png)
		kind = PICTURE_PNG;
	SDL_FreeSurface(s);
	if (small) {
		ok = (kind == PICTURE_PNG ? IMG_SavePNG(small, out) : IMG_SaveJPG(small, out, 92)) == 0;
		logmsg("%d x %d made %d x %d: %s", all.w, all.h, small->w, small->h, ok ? "ok" : SDL_GetError());
		SDL_FreeSurface(small);
	}
	return ok;
}

void picture_text(const struct shown *p, char *out, size_t n)
{
	if (p->tex)
		snprintf(out, n, "%s, %d x %d, %.0f KB", p->kind == PICTURE_PNG ? "PNG" : "JPEG", p->w, p->h, p->bytes / 1024 + 0.5);
	else
		out[0] = 0;
}

/* a text over up to `lines` lines, cut at spaces */
void draw_wrapped(const char *text, int px, int x, int y, int w, int lines, Uint32 rgb)
{
	char line[300];
	while (*text && lines > 0) {
		size_t len = strlen(text), cut;
		if (len >= sizeof(line))
			len = sizeof(line) - 1;
		snprintf(line, sizeof(line), "%.*s", (int)len, text);
		if (lines == 1 || text_width(line, px) <= w) {
			draw_text_fit(line, px, x, y, w, rgb, 1);
			return;
		}
		for (cut = len; cut > 0; cut--) {
			if (line[cut] != ' ')
				continue;
			line[cut] = 0;
			if (text_width(line, px) <= w)
				break;
		}
		if (cut == 0) {		/* one long word */
			draw_text_fit(text, px, x, y, w, rgb, 1);
			return;
		}
		draw_text(line, px, x, y, rgb, 1);
		text += cut + 1;
		y += px + 6;
		lines--;
	}
}

/* ------------------------------------------------------------------------------------------------ the picture under the cursor */
/*
 * The one the list stands on is downloaded and shown next to it. Those downloaded stay in RAM (temp_dir) until the
 * function is left, or until they are too many.
 */
struct view view = { .index = -1 };
static double kept_bytes;
int view_source;

static int drive_list(void)
{
	return view_source == FROM_OVERLAYS ? DF_OVERLAYS : DF_PICTURES;
}

const char *picture_title(int i)
{
	return view_source == FROM_BASE ? coversdb_title(i) : dfile_title(drive_list(), i);
}

void picture_file(int i, char *out, size_t n)
{
	if (view_source == FROM_BASE)
		snprintf(out, n, "%s/base-%d", temp_dir, i);
	else
		snprintf(out, n, "%s/%s", temp_dir, dfile_id(drive_list(), i));
}

static void forget_files(void)
{
	clean_temp();
	kept_bytes = 0;
}

static void view_stop(void)
{
	char part[500];
	if (view.pid > 0) {
		fetch_stop(view.pid);
		snprintf(part, sizeof(part), "%s/part", temp_dir);
		unlink(part);
	}
	view.pid = 0;
}

void view_clear(void)
{
	view_stop();
	drop_shown(&view.pic);
	view.index = -1;
	view.state = V_NONE;
	view.why[0] = 0;
}

static void view_fail(const char *why)
{
	view.state = V_FAILED;
	snprintf(view.why, sizeof(view.why), "%s", why);
	logmsg("picture %s: %s", picture_title(view.index), why);
}

static void view_show(const char *file)
{
	if (show_file(file, &view.pic)) {
		view.state = V_READY;
		return;
	}
	unlink(file);
	view_fail(view.pic.why);
}

/* a step of it; `now`: without waiting whether the cursor stays */
void view_step(int index, int now)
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
	picture_file(index, file, sizeof(file));
	snprintf(part, sizeof(part), "%s/part", temp_dir);
	if (view.state == V_WAIT) {
		Uint32 waited = SDL_GetTicks() - view.since;
		if (!now && waited < 150)
			return;
		if (file_size(file) > 0) {
			view_show(file);
		} else if (view_source == FROM_BASE) {
			if (kept_bytes > 60 * MB)
				forget_files();
			if (coversdb_extract(index, file)) {
				kept_bytes += file_size(file);
				view_show(file);
			} else {
				view_fail("It could not be read from AutoBleem's database");
			}
		} else if (now || waited >= 400) {
			if (kept_bytes > 60 * MB)
				forget_files();
			unlink(part);
			dfile_url(drive_list(), index, url, sizeof(url));
			view.pid = fetch_start(url, part, 0);
			view.state = V_LOADING;
		}
		return;
	}
	if (view.state != V_LOADING)
		return;
	code = fetch_done(view.pid);
	if (code == -1) {
		if (file_size(part) > MAX_BYTES) {
			view_stop();
			view_fail("The picture is too large");
		}
		return;
	}
	view.pid = 0;
	if (code != 0) {
		unlink(part);
		view_fail(fetch_error(code));
	} else if (is_page(part)) {
		unlink(part);
		view_fail("Google Drive refused it - try again later");
	} else if (rename(part, file) != 0) {
		unlink(part);
		view_fail("There is no memory left for it");
	} else {
		kept_bytes += file_size(file);
		view_show(file);
	}
}

/* ------------------------------------------------------------------------------------------------ the one the game has */
struct old old = { .index = -1 };

void old_forget(void)
{
	drop_shown(&old.pic);
	old.index = -1;
}

/* the cover the game has, from the stick; `now`: without waiting whether the cursor stays */
void old_step(int game, int now)
{
	char path[1200];
	if (game != old.index) {
		drop_shown(&old.pic);
		old.index = game;
		old.loaded = 0;
		old.since = SDL_GetTicks();
	}
	if (old.loaded || (!now && SDL_GetTicks() - old.since < 120))
		return;
	old.loaded = 1;
	if (find_old && find_old(game, path, sizeof(path)))
		show_file(path, &old.pic);
}

const char *old_without(void)
{
	return !old.loaded ? "" : old.pic.why ? "It cannot be shown" : "No cover";
}

/* the whole picture; AutoBleem itself cuts a little off a square one's sides, for its CD case */
void draw_cover(const struct shown *p, int x, int y, const char *without)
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
		draw_wrapped(without, 22, x + COVER_W / 2, y + COVER_H / 2 - 14, COVER_W - 20, 3, C_DIM);
	}
	outline(x - 6, y - 6, COVER_W + 12, COVER_H + 12, 1, C_DARK, 255);
}

void draw_cover_side(const struct shown *p, const char *without, const char *name, const char *under)
{	/* the panel beside a list */
	fill(SIDE_X, 170, SIDE_W, LS_VISIBLE * 52 + 12, C_PANEL, 255);
	draw_cover(p, SIDE_MID - COVER_W / 2, 188, without);
	draw_wrapped(name, 22, SIDE_MID, 556, SIDE_W - 24, 2, C_TEXT);
	draw_text_fit(under, 20, SIDE_MID, 618, SIDE_W - 24, C_DIM, 1);
}

void draw_arrow(int y)
{
	int i;
	fill(W / 2 - 40, y - 4, 56, 9, C_ACCENT, 255);
	for (i = 0; i < 24; i++)
		fill(W / 2 + 16 + i, y - 24 + i, 1, 2 * (24 - i) + 1, C_ACCENT, 255);
}

void pictures_open(int of_shape, int (*find)(int, char *, int))
{
	view_clear();
	old_forget();
	shape = of_shape;
	find_old = find;
}

void pictures_close(void)
{
	view_clear();
	old_forget();
	forget_files();
}

/* ------------------------------------------------------------------------------------------------ AutoBleem's covers */
static Uint32 base_frame;
static int base_stop;

static int base_step(int so_far)
{
	char text[80];
	if (SDL_GetTicks() - base_frame < 100)
		return 1;
	snprintf(text, sizeof(text), "Reading AutoBleem's covers... (%d)", so_far);
	if (!busy_frame(text, base_stop))
		return 0;
	base_frame = SDL_GetTicks();
	return 1;
}

int base_covers(int stop)
{
	static int there;
	char dir[500];
	int n;

	if (there)
		return coversdb_count();
	base_frame = 0;
	base_stop = stop;
	snprintf(dir, sizeof(dir), "%s/Autobleem/bin/db", root_dir);
	n = coversdb_read(dir, base_step);
	if (n < 0)
		return -1;
	logmsg("%s: %d covers in %d databases", dir, n, coversdb_files());
	there = n > 0;
	return n;
}

/* ------------------------------------------------------------------------------------------------ the games */
int usb_games(void)
{
	static int there;
	if (!there) {
		const char *gaadata = getenv("AB_GAADATA");	/* (a test's) */
		char covers[500];
		busy_frame("Reading the games of the USB stick...", 0);
		games_read(games_dir);
		snprintf(covers, sizeof(covers), "%s/console-covers", app_dir);
		games_add_console(root_dir, gaadata ? gaadata : "/gaadata", covers);
		there = 1;
		logmsg("%d games; %d folders not usable", games_count(), games_unscanned());
	}
	return games_count();
}

void game_row(int i, struct row *r)
{
	const int n = games_count();
	int twin = (i > 0 && strcasecmp(game_title(i), game_title(i - 1)) == 0) ||
		   (i + 1 < n && strcasecmp(game_title(i), game_title(i + 1)) == 0);
	memset(r, 0, sizeof(*r));
	if (twin)	/* two games of one title: their folders tell them apart */
		snprintf(r->left, sizeof(r->left), "%s  [%s]", game_title(i), game_console(i) ? "Console" : strrchr(game_folder(i), '/') + 1);
	else
		snprintf(r->left, sizeof(r->left), "%s", game_title(i));
	r->color = C_TEXT;
	r->columns = COLUMNS;
	r->group = game_console(i) != 0;
	snprintf(r->place, sizeof(r->place), "%s", game_console(i) ? "Console" : "USB");
}

int drive_rows(int list, int game, struct row **rows)
{
	int i, n = dfiles_count(list), sel;

	free(*rows);
	*rows = calloc((size_t)n + 1, sizeof(**rows));
	if (!*rows)
		exit(4);
	for (i = 0; i < n; i++) {
		struct row *r = &(*rows)[i];
		snprintf(r->left, sizeof(r->left), "%s", dfile_title(list, i));
		r->color = C_TEXT;
		snprintf(r->tag, sizeof(r->tag), "%s", dfile_folder(list, i));
		r->tag_color = C_DARK;
	}
	sel = dfile_match(list, game_title(game), game_serial(game));
	return sel < 0 ? 0 : sel;
}
