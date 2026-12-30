/*
 * pictures.h - what Covers, Overlays and the panel of Games share: a picture's file decoded and shown, the one under the cursor downloaded, the
 * one the game has now, and the games of the stick as rows. (C) Cobain Lee. License: GPL-3.0-or-later.
 */
#ifndef PICTURES_H
#define PICTURES_H
#include "ui.h"

/* how a picture is shown: a cover whole and in its own shape, as large as fits, an overlay over the whole screen */
enum { SHAPE_COVER, SHAPE_SCREEN };
#define COVER_W 330
#define COVER_H 355
#define SCREEN_W 544
#define SCREEN_H 306
/* before the first of the calls below, and when the function is left. find: the picture's file a game has now, 0 none */
void pictures_open(int shape, int (*find)(int game, char *path, int size));
void pictures_close(void);

struct shown {
	SDL_Texture *tex;
	int w, h, kind;		/* of the file */
	int hides;		/* an overlay that lets nothing of the game through */
	double bytes;
	const char *why;	/* no tex: why */
};
void drop_shown(struct shown *p);
void picture_fit(int w, int h, int most_w, int most_h, int *to_w, int *to_h);	/* the largest of its shape in most_w x most_h */
int show_file(const char *path, struct shown *p);
void picture_text(const struct shown *p, char *out, size_t n);	/* "PNG, 500 x 500, 120 KB" */
/* one larger than most_w x most_h written smaller into `out`; 1 when `out` is the one to take. png: as a PNG, whatever its
   size and kind */
int shrink(const char *path, int kind, const char *out, int most_w, int most_h, int png);

/* the picture under the cursor, of the list view_source says */
enum { FROM_COVERS, FROM_BASE, FROM_OVERLAYS };		/* Google Drive's, AutoBleem's databases, Google Drive's */
enum { V_NONE, V_WAIT, V_LOADING, V_READY, V_FAILED };
extern int view_source;
extern struct view {
	int index, state;
	Uint32 since;
	pid_t pid;
	char why[120];
	struct shown pic;
} view;
void view_clear(void);
void view_step(int index, int now);	/* now: without waiting whether the cursor stays */
const char *picture_title(int i);
void picture_file(int i, char *out, size_t n);	/* where it is in RAM once it is V_READY */

/* the picture the game has now, from the stick */
extern struct old {
	int index, loaded;
	Uint32 since;
	struct shown pic;
} old;
void old_step(int game, int now);
void old_forget(void);
const char *old_without(void);		/* what is said in its place */

/* a text over up to `lines` lines, cut at spaces */
void draw_wrapped(const char *text, int px, int x, int y, int w, int lines, Uint32 rgb);
/* a cover in its frame, whole; without: what is said when there is none */
void draw_cover(const struct shown *p, int x, int y, const char *without);
void draw_cover_side(const struct shown *p, const char *without, const char *name, const char *under);	/* the panel beside a list */
void draw_arrow(int y);			/* from the old one to the new one */

/* the titles of the covers in AutoBleem's databases (coversdb.h), read the first time: how many; -1: stopped with Circle, which
   only works with `stop` */
int base_covers(int stop);
int usb_games(void);			/* the games of the stick and the console's own, read the first time: how many */
void game_row(int i, struct row *r);	/* a game's title and where it is: "Console" or "USB"; the tag is the caller's */
int drive_rows(int list, int game, struct row **rows);	/* a list of Google Drive (drivelists.h); the row most like the game's name */
#endif
