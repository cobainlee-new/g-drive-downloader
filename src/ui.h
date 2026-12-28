/*
 * ui.h - the screen of an AutoBleem 2 App: drawing, text, pads, popups, the on-screen keyboard and lists.
 * (C) Cobain Lee. License: GPL-3.0-or-later.
 *
 * WHERE A SCREEN GOES BACK TO.
 *   given up or failed   Circle, "No", an error: one step, to the screen the button was pressed on, as it was left
 *   done                 written, deleted, undone: to the list the game or the card was picked from, which shows what it
 *                        has now. The steps in between have done their work and are not seen again
 *   something missing    no link, no folder: the popup leads to where it is put right, and then on to what was wanted
 *   nothing to do        a choice that could do nothing for this game is not offered
 * popup(), warning(), tell() and keyboard() are one step by themselves. A list or a screen of its own that is opened over
 * another one is wrapped in screen_keep() ... screen_back(): the one underneath is then there as it was left. It returns
 * whether the work is done, and what opened it returns too if so - up to the list.
 */
#ifndef UI_H
#define UI_H
#include <stdio.h>
#include <SDL.h>

#define W 1280
#define H 720

/* colours */
#define C_BG 0x0a1226
#define C_BAND 0x13204a
#define C_PANEL 0x101c3c
#define C_ACCENT 0x00c8ff
#define C_TEXT 0xe6ecf8
#define C_DIM 0x8a9cc4
#define C_DARK 0x4a5a80
#define C_OK 0x6fe08a
#define C_ERR 0xff6a6a
#define C_WARN 0xffd36a

/* buttons */
enum { BN_NONE, BN_UP, BN_DOWN, BN_LEFT, BN_RIGHT, BN_OK, BN_BACK, BN_SQUARE, BN_TRIANGLE, BN_START, BN_L1, BN_R1, BN_L2, BN_R2, BN_SELECT };

void logmsg(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
const char *env_or(const char *name, const char *def);
unsigned char *read_file(const char *path, long *size);
int read_line_file(const char *path, char *out, size_t n);

int ui_open(const char *font_path, const char *title, const char *root, int test);	/* 0, or the exit code of a screen that did not start */
void ui_close(void);
extern SDL_Renderer *ren;
extern int quit_requested;

/* drawing. align: 0 left, 1 centre, 2 right (x is the right edge) */
void draw_text(const char *s, int px, int x, int y, Uint32 rgb, int align);
void draw_text_fit(const char *s, int px, int x, int y, int maxw, Uint32 rgb, int align);	/* cut with "..." */
void draw_text_slide(const char *s, int px, int x, int y, int maxw, Uint32 rgb, int align);	/* the same, but a longer one slides by: for what is chosen */
int draw_lines(const char *text, int px, int x, int y, int w, int lines, Uint32 rgb, int draw);
int text_width(const char *s, int px);
void fit_text(const char *s, int px, int maxw, char *out, size_t n, int tail);
void fill(int x, int y, int w, int h, Uint32 rgb, Uint8 a);
void outline(int x, int y, int w, int h, int t, Uint32 rgb, Uint8 a);
void line(int x1, int y1, int x2, int y2, int t, Uint32 rgb);
void circle(int cx, int cy, int r, Uint32 rgb, Uint8 a);
void draw_hints(const char *spec);	/* the buttons at the bottom: "X:Select|O:Back" */
void draw_header(void);			/* the program gives it */

/* the frame */
void present(void);
int pump(void);				/* what came in: one button, or BN_NONE */
int busy_frame(const char *msg, int cancellable);	/* one frame of a wait: 0 once Circle stopped it */
void ui_busy(void);			/* the test script waits: the program is at work */

/* the screen there is */
extern void (*cur_draw)(void);
void screen_is(void (*draw)(void), const char *name);
struct screen { void (*draw)(void); const char *name; struct list_state { const char *title, *hints, *empty; struct row *rows;
		int n, sel, top, right; void (*side)(void), (*tick)(void); } list; };
struct screen screen_keep(void);
void screen_back(const struct screen *s);

int popup(const char *title, const char **items, int n, int sel);	/* a choice: its index, -1 for Back */
int confirm(const char *title);
/* something the user should think about first: a title, up to 5 texts, then the choices. The last choice is the safe
 * one, where the cursor stands and what Back means */
int warning(Uint32 color, const char *title, const char **texts, const char **items, int n);
void tell(Uint32 color, const char *fmt, ...) __attribute__((format(printf, 2, 3)));	/* an outcome, over the screen there is */
int keyboard(const char *title, char *buf, size_t maxlen, int kind);	/* the text typed: 1 when confirmed, 0 cancelled */

/* lists */
/*
 * Without columns: the name, and the tag at the right edge. With COLUMNS each part stands in a place of its own, the same
 * in every row: name | where the game is | its state, and with COLUMNS_KIND also what is in `right`, at the edge.
 */
enum { COLUMNS_NONE, COLUMNS, COLUMNS_KIND };
struct row {
	char left[256];
	char place[16];		/* "Console", "USB" (columns only) */
	char tag[200];		/* at most LS_TAG_W wide on the screen; with columns the state, LS_STATE_W */
	char right[40];		/* with COLUMNS_KIND only */
	Uint32 color, tag_color;
	int columns;
	int group;		/* a thin line stands between two rows of different groups */
	const char *hints;	/* the buttons while the list stands on it; NULL: the list's */
};
#define LS_VISIBLE 9
#define LS_TAG_W 240
#define LS_PLACE_W 72
#define LS_STATE_W 156
#define LS_KIND_W 144
extern int ls_n, ls_sel, ls_top;
extern int ls_keep_top;			/* the next list_screen() opens scrolled as the last one was left */
/* until a choice: the row (with *button OK, TRIANGLE, SQUARE, SELECT or, where the hints have a "P:", START) or -1 (Back) */
int list_screen(const char *title, struct row *rows, int n, int sel, const char *hints, const char *empty, int *button);
/* the next list_screen(): over the whole width, or with room for side() next to it; tick() before every frame */
void plain_list(void);
void side_list(void (*side)(void), void (*tick)(void));
#define SIDE_X 848
#define SIDE_W (W - 48 - SIDE_X)
#define SIDE_MID (SIDE_X + SIDE_W / 2)
#endif
