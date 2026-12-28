/*
 * ui.c - see ui.h. (C) Cobain Lee. License: GPL-3.0-or-later.
 *
 * For trying the App on a PC: AB_STEPS="ok,down*2,shot=menu.bmp,back" presses the buttons one after the other, each once
 * the screen has come to rest, and logs which screen that is; the App ends after the last. "wait=1000" waits, and
 * "1500!back" presses 1.5 s after the step before, whatever the App is doing. AB_QUIT_MS ends it in any case.
 */
#define _GNU_SOURCE
#include "ui.h"
#include "common.h"
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <sys/stat.h>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "stb_truetype.h"
#pragma GCC diagnostic pop

/*
 * Who has the id of a Google Drive folder can open it, and a log is shown to those who help. So of an id - 20 letters,
 * digits, "-" and "_" or more after a "/" or a "=", big, small and digits among them - only the beginning is written.
 */
static void shorten_ids(char *s)
{
	static const char big[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ", small[] = "abcdefghijklmnopqrstuvwxyz", digits[] = "0123456789",
		all[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
	for (; *s; s++) {
		size_t n = *s == '/' || *s == '=' ? strspn(s + 1, all) : 0;
		if (n >= 20 && strcspn(s + 1, big) < n && strcspn(s + 1, small) < n && strcspn(s + 1, digits) < n) {
			memmove(s + 8, s + 1 + n, strlen(s + 1 + n) + 1);
			memcpy(s + 5, "...", 3);
		}
	}
}

void logmsg(const char *fmt, ...)
{
	char text[2000];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(text, sizeof(text), fmt, ap);
	va_end(ap);
	shorten_ids(text);
	fprintf(stderr, "[%6.1f] %s\n", SDL_GetTicks() / 1000.0, text);
	fflush(stderr);
}

const char *env_or(const char *name, const char *def)
{
	const char *v = getenv(name);
	return v && *v ? v : def;
}

/* ------------------------------------------------------------------------------------------------ SDL, text */
static SDL_Window *win;
SDL_Renderer *ren;
static stbtt_fontinfo font;
static unsigned char *font_data;
static SDL_Texture *tex_circle;
int quit_requested;

struct cached { char text[400]; int px; SDL_Texture *tex; int w, h; unsigned int used; };
#define CACHE_SIZE 192
static struct cached cache[CACHE_SIZE];
static unsigned int cache_clock;

unsigned char *read_file(const char *path, long *size)
{
	FILE *f = fopen(path, "rb");
	unsigned char *buf;
	long n;

	if (f == NULL)
		return NULL;
	if (fseek(f, 0, SEEK_END) != 0 || (n = ftell(f)) < 0) {
		fclose(f);
		return NULL;
	}
	fseek(f, 0, SEEK_SET);
	buf = malloc(n + 1);
	if (buf != NULL && fread(buf, 1, n, f) != (size_t)n) {
		free(buf);
		buf = NULL;
	}
	fclose(f);
	if (buf != NULL) {
		buf[n] = 0;
		if (size)
			*size = n;
	}
	return buf;
}

/* one UTF-8 character (a stray byte is taken as Latin-1) */
static int utf8_next(const unsigned char **p)
{
	const unsigned char *s = *p;
	int c = s[0], n = 0, i;

	if (c < 0x80) {
		*p = s + 1;
		return c;
	}
	if ((c & 0xe0) == 0xc0)
		n = 1, c &= 0x1f;
	else if ((c & 0xf0) == 0xe0)
		n = 2, c &= 0x0f;
	else if ((c & 0xf8) == 0xf0)
		n = 3, c &= 0x07;
	else {
		*p = s + 1;
		return c;
	}
	for (i = 1; i <= n; i++) {
		if ((s[i] & 0xc0) != 0x80) {
			*p = s + 1;
			return s[0];
		}
		c = (c << 6) | (s[i] & 0x3f);
	}
	*p = s + n + 1;
	return c;
}

int text_width(const char *s, int px)
{
	float scale = stbtt_ScaleForPixelHeight(&font, (float)px);
	const unsigned char *p = (const unsigned char *)s;
	int x = 0;

	while (*p) {
		int c = utf8_next(&p), adv, lsb;
		stbtt_GetCodepointHMetrics(&font, c, &adv, &lsb);
		x += (int)(adv * scale + 0.5f);
		if (*p) {
			const unsigned char *q = p;
			x += (int)(stbtt_GetCodepointKernAdvance(&font, c, utf8_next(&q)) * scale);
		}
	}
	return x;
}

/* letters reach out of their own box: "/" and an i with an accent to the left, a capital with a ring upwards. So the picture of a text has room around it */
#define PAD_X 6
#define PAD_Y 4

/* the text as w x h bytes of grey, PAD_X and PAD_Y around it; left_out: the letters that did not fit (none, or a key has no letter on it) */
static unsigned char *text_bits(const char *s, int px, int *tw, int *th, int *left_out)
{
	float scale = stbtt_ScaleForPixelHeight(&font, (float)px);
	int ascent, descent, gap, x = PAD_X, w, h, base;
	const unsigned char *p = (const unsigned char *)s;
	unsigned char *gray;

	stbtt_GetFontVMetrics(&font, &ascent, &descent, &gap);
	h = (int)((ascent - descent) * scale) + 2 + 2 * PAD_Y;
	w = text_width(s, px) + 2 * PAD_X;
	base = PAD_Y + (int)(ascent * scale);
	*left_out = 0;
	gray = calloc(w * h, 1);
	if (gray == NULL)
		return NULL;
	while (*p) {
		int c = utf8_next(&p), adv, lsb, gw, gh, x0, y0, i, j;
		unsigned char *g = stbtt_GetCodepointBitmap(&font, scale, scale, c, &gw, &gh, &x0, &y0);
		stbtt_GetCodepointHMetrics(&font, c, &adv, &lsb);
		if (g != NULL && (x + x0 < 0 || x + x0 + gw > w || base + y0 < 0 || base + y0 + gh > h))
			++*left_out;
		for (j = 0; g != NULL && j < gh; j++)
			for (i = 0; i < gw; i++) {	/* what is there already stays: the boxes of two letters may overlap, as in "//" */
				int tx = x + x0 + i, ty = base + y0 + j;
				if (tx >= 0 && tx < w && ty >= 0 && ty < h && g[j * gw + i] > gray[ty * w + tx])
					gray[ty * w + tx] = g[j * gw + i];
			}
		stbtt_FreeBitmap(g, NULL);
		x += (int)(adv * scale + 0.5f);
		if (*p) {
			const unsigned char *q = p;
			x += (int)(stbtt_GetCodepointKernAdvance(&font, c, utf8_next(&q)) * scale);
		}
	}
	*tw = w;
	*th = h;
	return gray;
}

static SDL_Texture *make_text(const char *s, int px, int *tw, int *th)
{
	int i, w, h, left_out;
	unsigned char *gray = text_bits(s, px, &w, &h, &left_out);
	Uint32 *argb;
	SDL_Texture *tex;

	if (gray == NULL)
		return NULL;
	argb = malloc(w * h * 4);
	if (argb == NULL) {
		free(gray);
		return NULL;
	}
	for (i = 0; i < w * h; i++)
		argb[i] = ((Uint32)gray[i] << 24) | 0x00ffffff;
	free(gray);
	tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, w, h);
	if (tex != NULL) {
		SDL_UpdateTexture(tex, NULL, argb, w * 4);
		SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
	}
	free(argb);
	*tw = w;
	*th = h;
	return tex;
}

/* align: 0 left, 1 centre, 2 right (x is the right edge) */
void draw_text(const char *s, int px, int x, int y, Uint32 rgb, int align)
{
	struct cached *c = NULL, *oldest = &cache[0];
	SDL_Rect dst;
	int i;

	if (s == NULL || s[0] == 0)
		return;
	for (i = 0; i < CACHE_SIZE; i++) {
		if (cache[i].tex != NULL && cache[i].px == px && strcmp(cache[i].text, s) == 0) {
			c = &cache[i];
			break;
		}
		if (cache[i].used < oldest->used)
			oldest = &cache[i];
	}
	if (c == NULL) {
		c = oldest;
		if (c->tex != NULL)
			SDL_DestroyTexture(c->tex);
		snprintf(c->text, sizeof(c->text), "%s", s);
		c->px = px;
		c->tex = make_text(c->text, px, &c->w, &c->h);
		if (c->tex == NULL)
			return;
	}
	c->used = ++cache_clock;
	SDL_SetTextureColorMod(c->tex, (rgb >> 16) & 0xff, (rgb >> 8) & 0xff, rgb & 0xff);
	i = c->w - 2 * PAD_X;	/* the text's own width; a little air on its right as well */
	dst.x = (align == 1 ? x - i / 2 - 2 : align == 2 ? x - i - 5 : x + 1) - PAD_X;
	dst.y = y - PAD_Y;
	dst.w = c->w;
	dst.h = c->h;
	SDL_RenderCopy(ren, c->tex, NULL, &dst);
}

/* the text cut with "..." to fit maxw (tail: keep the end instead, for a long typed text) */
void fit_text(const char *s, int px, int maxw, char *out, size_t n, int tail)
{
	size_t len;

	snprintf(out, n, "%s", s);
	if (text_width(out, px) <= maxw)
		return;
	len = strlen(out);
	if (tail) {
		const char *p = s;
		while (*p) {
			char tmp[512];
			snprintf(tmp, sizeof(tmp), "...%s", p);
			if (text_width(tmp, px) <= maxw) {
				snprintf(out, n, "%s", tmp);
				return;
			}
			p++;
			while ((*p & 0xc0) == 0x80)
				p++;
		}
		snprintf(out, n, "...");
		return;
	}
	while (len > 0) {
		len--;
		while (len > 0 && (out[len] & 0xc0) == 0x80)
			len--;
		out[len] = 0;
		if (len + 4 < n) {
			char tmp[512];
			snprintf(tmp, sizeof(tmp), "%s...", out);
			if (text_width(tmp, px) <= maxw) {
				snprintf(out, n, "%s", tmp);
				return;
			}
		}
	}
	snprintf(out, n, "...");
}

void draw_text_fit(const char *s, int px, int x, int y, int maxw, Uint32 rgb, int align)
{
	/* measured once, not in every frame: with nine long names in a list that would make the sliding one jerky */
	static struct fitted { char text[256], cut[260]; int px, maxw; } fitted[128];
	unsigned int h = (unsigned int)(px * 31 + maxw);
	const char *p;
	struct fitted *f;

	for (p = s; *p; p++)
		h = h * 33 + (unsigned char)*p;
	f = &fitted[h % 128];
	if (strlen(s) >= sizeof(f->text)) {
		char buf[512];
		fit_text(s, px, maxw, buf, sizeof(buf), 0);
		draw_text(buf, px, x, y, rgb, align);
		return;
	}
	if (f->px != px || f->maxw != maxw || strcmp(f->text, s) != 0) {
		snprintf(f->text, sizeof(f->text), "%s", s);
		f->px = px;
		f->maxw = maxw;
		fit_text(s, px, maxw, f->cut, sizeof(f->cut), 0);
	}
	draw_text(f->cut, px, x, y, rgb, align);
}

/*
 * for the one text the user is at. Too long for its place, it is not only cut: it stands a moment ("The name of th..."),
 * then slides to the left until its beginning comes in again from the right, and so on. It starts afresh when it was not
 * on the screen in the frame before, and it stands still under a popup (slide_still).
 */
#define SLIDE_WAIT 1300		/* ms it stands */
#define SLIDE_SPEED 120		/* pixels a second: two a frame */
#define SLIDE_GAP 90		/* between its end and its beginning */
static unsigned int frame_number = 1;
static int slide_still;

void draw_text_slide(const char *s, int px, int x, int y, int maxw, Uint32 rgb, int align)
{
	static struct slide { char text[400]; int px, x, y, ms; Uint32 at; unsigned int frame; } slides[8];
	struct slide *l = NULL;
	Uint32 now = SDL_GetTicks();
	char most[400];
	int i, w = text_width(s, px), left = align == 1 ? x - maxw / 2 : align == 2 ? x - maxw : x, off;
	SDL_Rect clip = { left, y - PAD_Y, maxw, 2 * px };

	if (w <= maxw) {
		draw_text(s, px, x, y, rgb, align);
		return;
	}
	if (w > 3600) {		/* the widest picture a text can be on the console is 4096 */
		fit_text(s, px, 3600, most, sizeof(most), 0);
		s = most;
		w = text_width(s, px);
	}
	for (i = 0; i < 8 && !l; i++)
		if (slides[i].px == px && slides[i].x == x && slides[i].y == y && frame_number - slides[i].frame <= 1 && strcmp(slides[i].text, s) == 0)
			l = &slides[i];
	if (!l) {
		for (l = &slides[0], i = 1; i < 8; i++)
			if (slides[i].frame < l->frame)
				l = &slides[i];
		snprintf(l->text, sizeof(l->text), "%s", s);
		l->px = px;
		l->x = x;
		l->y = y;
		l->ms = 0;
		l->at = now;
	}
	if (!slide_still)
		l->ms += now - l->at > 100 ? 100 : (int)(now - l->at);
	l->at = now;
	l->frame = frame_number;
	off = (l->ms - SLIDE_WAIT) * SLIDE_SPEED / 1000;
	if (off >= w + SLIDE_GAP)
		l->ms = off = 0;
	if (off <= 0) {
		draw_text_fit(s, px, left, y, maxw, rgb, 0);
		return;
	}
	SDL_RenderSetClipRect(ren, &clip);
	draw_text(s, px, left - off, y, rgb, 0);
	draw_text(s, px, left - off + w + SLIDE_GAP, y, rgb, 0);
	SDL_RenderSetClipRect(ren, NULL);
}

/* a screen as it stands under a popup or a wait */
static void draw_under(void (*draw)(void))
{
	slide_still++;
	draw();
	slide_still--;
}

void fill(int x, int y, int w, int h, Uint32 rgb, Uint8 a)
{
	SDL_Rect rc = { x, y, w, h };
	SDL_SetRenderDrawColor(ren, (rgb >> 16) & 0xff, (rgb >> 8) & 0xff, rgb & 0xff, a);
	SDL_RenderFillRect(ren, &rc);
}

void outline(int x, int y, int w, int h, int t, Uint32 rgb, Uint8 a)
{
	fill(x, y, w, t, rgb, a);
	fill(x, y + h - t, w, t, rgb, a);
	fill(x, y + t, t, h - 2 * t, rgb, a);
	fill(x + w - t, y + t, t, h - 2 * t, rgb, a);
}

void line(int x1, int y1, int x2, int y2, int t, Uint32 rgb)
{
	int i, j;
	SDL_SetRenderDrawColor(ren, (rgb >> 16) & 0xff, (rgb >> 8) & 0xff, rgb & 0xff, 255);
	for (i = -t / 2; i <= t / 2; i++)
		for (j = -t / 2; j <= t / 2; j++)
			SDL_RenderDrawLine(ren, x1 + i, y1 + j, x2 + i, y2 + j);
}

static void make_circle(void)
{
	Uint32 px[64 * 64];
	int x, y;
	for (y = 0; y < 64; y++)
		for (x = 0; x < 64; x++) {
			float dx = x - 31.5f, dy = y - 31.5f, d = SDL_sqrtf(dx * dx + dy * dy);
			float a = 32.0f - d;
			if (a < 0)
				a = 0;
			if (a > 1)
				a = 1;
			px[y * 64 + x] = ((Uint32)(a * 255) << 24) | 0x00ffffff;
		}
	tex_circle = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 64, 64);
	if (tex_circle) {
		SDL_UpdateTexture(tex_circle, NULL, px, 64 * 4);
		SDL_SetTextureBlendMode(tex_circle, SDL_BLENDMODE_BLEND);
	}
}

void circle(int cx, int cy, int r, Uint32 rgb, Uint8 a)
{
	SDL_Rect d = { cx - r, cy - r, 2 * r, 2 * r };
	if (!tex_circle)
		return;
	SDL_SetTextureColorMod(tex_circle, (rgb >> 16) & 0xff, (rgb >> 8) & 0xff, rgb & 0xff);
	SDL_SetTextureAlphaMod(tex_circle, a);
	SDL_RenderCopy(ren, tex_circle, NULL, &d);
}

/* a small arrow over or under a list: there is more that way. 7 px high, between the list and the buttons */
static void more_arrow(int cx, int y, int down)
{
	int i;
	for (i = 0; i < 7; i++)
		fill(cx - i - 1, down ? y + 6 - i : y + i, 2 * i + 2, 1, C_ACCENT, 255);
}

/* the PlayStation button chips of the footer */
enum { G_CROSS, G_CIRCLE, G_SQUARE, G_TRIANGLE, G_START, G_L1, G_R1, G_L2R2, G_SELECT };

static int glyph(int kind, int x, int y)
{
	static const char *pictures[] = { "button-cross", "button-circle", "button-square", "button-triangle", "button-start",
					  "button-l1", "button-r1", "button-l2", "button-select" };
	int cx = x + 15, cy = y + 15;
	int w = image_width(pictures[kind]);
	const char *word = kind == G_START ? "START" : kind == G_SELECT ? "SELECT" : kind == G_L1 ? "L1" : kind == G_R1 ? "R1" : kind == G_L2R2 ? "L2/R2" : NULL;

	if (w) {
		draw_image(pictures[kind], x, y - 7);
		if (kind == G_L2R2) {
			draw_image("button-r2", x + w + 2, y - 7);
			w += 2 + image_width("button-r2");
		}
		return w;
	}
	/* without the pictures: plain ones */
	if (word) {
		w = text_width(word, 18) + 18;
		fill(x, y + 3, w, 24, 0x2a3a66, 255);
		draw_text(word, 18, x + w / 2, y + 3, C_TEXT, 1);
		return w;
	}
	circle(cx, cy, 15, 0x2a3a66, 255);
	switch (kind) {
	case G_CROSS:
		line(cx - 6, cy - 6, cx + 6, cy + 6, 3, 0x8fb8ff);
		line(cx - 6, cy + 6, cx + 6, cy - 6, 3, 0x8fb8ff);
		break;
	case G_CIRCLE:
		circle(cx, cy, 8, 0xff7a7a, 255);
		circle(cx, cy, 5, 0x2a3a66, 255);
		break;
	case G_SQUARE:
		outline(cx - 6, cy - 6, 13, 13, 2, 0xf2a0d8, 255);
		break;
	case G_TRIANGLE:
		line(cx, cy - 7, cx - 7, cy + 5, 2, 0x6fe0a0);
		line(cx, cy - 7, cx + 7, cy + 5, 2, 0x6fe0a0);
		line(cx - 7, cy + 5, cx + 7, cy + 5, 2, 0x6fe0a0);
		break;
	}
	return 30;
}

/* "X:Select|O:Back|S:Delete|T:Shift|P:Done|L:..|R:.." */
void draw_hints(const char *spec)
{
	char buf[256], *tok, *save = NULL;
	int x = 62;

	snprintf(buf, sizeof(buf), "%s", spec);
	for (tok = strtok_r(buf, "|", &save); tok; tok = strtok_r(NULL, "|", &save)) {
		int kind;
		switch (tok[0]) {
		case 'X': kind = G_CROSS; break;
		case 'O': kind = G_CIRCLE; break;
		case 'S': kind = G_SQUARE; break;
		case 'T': kind = G_TRIANGLE; break;
		case 'P': kind = G_START; break;
		case 'L': kind = G_L1; break;
		case 'R': kind = G_R1; break;
		case '2': kind = G_L2R2; break;
		case 'E': kind = G_SELECT; break;
		default: continue;
		}
		x += glyph(kind, x, 668) + 8;
		draw_text(tok + 2, 22, x, 670, C_DIM, 0);
		x += text_width(tok + 2, 22) + 26;
	}
}


/* ------------------------------------------------------------------------------------------------ test script */
static char *steps;		/* what is left of the script */
static int step_times;
static Uint32 step_at, busy_at, quit_at;
static char shot_file[300];

static int button_of_name(const char *s)
{
	static const char *names[] = { "", "up", "down", "left", "right", "ok", "back", "square", "triangle", "start",
				       "l1", "r1", "l2", "r2", "select" };
	int i;
	for (i = 1; i < (int)(sizeof(names) / sizeof(names[0])); i++)
		if (strcmp(s, names[i]) == 0)
			return i;
	return BN_NONE;
}

/* ------------------------------------------------------------------------------------------------ input */
static int queue[32], qhead, qtail;
static int dpad[5];		/* by BN_UP..BN_RIGHT */
static int stick_x, stick_y;
static int trigger_down[2];
static int held_dir;
static Uint32 held_next;

static void push_button(int b)
{
	int next = (qtail + 1) % 32;
	if (next != qhead) {
		queue[qtail] = b;
		qtail = next;
	}
}

static int dpad_of_controller(int b)
{
	switch (b) {
	case SDL_CONTROLLER_BUTTON_DPAD_UP: return BN_UP;
	case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return BN_DOWN;
	case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return BN_LEFT;
	case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return BN_RIGHT;
	}
	return BN_NONE;
}

static int dpad_of_key(SDL_Keycode k)
{
	switch (k) {
	case SDLK_UP: return BN_UP;
	case SDLK_DOWN: return BN_DOWN;
	case SDLK_LEFT: return BN_LEFT;
	case SDLK_RIGHT: return BN_RIGHT;
	}
	return BN_NONE;
}

static void update_held(Uint32 now)
{
	int dir = BN_NONE, i;
	for (i = BN_UP; i <= BN_RIGHT; i++)
		if (dpad[i])
			dir = i;
	if (dir == BN_NONE) {
		if (stick_y < -16000)
			dir = BN_UP;
		else if (stick_y > 16000)
			dir = BN_DOWN;
		else if (stick_x < -16000)
			dir = BN_LEFT;
		else if (stick_x > 16000)
			dir = BN_RIGHT;
	}
	if (dir != held_dir) {
		held_dir = dir;
		if (dir != BN_NONE) {
			push_button(dir);
			held_next = now + 380;
		}
	} else if (dir != BN_NONE && (Sint32)(now - held_next) >= 0) {
		push_button(dir);
		held_next = now + 85;
	}
}

/* ------------------------------------------------------------------------------------------------ the frame */
void (*cur_draw)(void);
static const char *cur_name = "";

void screen_is(void (*draw)(void), const char *name)
{
	cur_draw = draw;
	cur_name = name;
}

void ui_busy(void)
{
	busy_at = SDL_GetTicks();
}

static const char *where(void);

/* the next step of the script, once the screen is at rest */
static void script_step(Uint32 now)
{
	char tok[320], *p, *star;
	size_t len;
	int button;

	if (!steps || shot_file[0])
		return;
	len = strcspn(steps, ",");
	snprintf(tok, sizeof(tok), "%.*s", (int)len, steps);
	p = tok;
	if (strchr(tok, '!')) {
		if (now - step_at < (Uint32)atoi(tok))
			return;
		p = strchr(tok, '!') + 1;
	} else if (now - step_at < 130 || now - busy_at < 130) {
		return;
	}
	if (strncmp(p, "wait=", 5) == 0) {
		if (now - step_at < (Uint32)atoi(p + 5))
			return;
	} else {
		logmsg("at %s", where());
	}
	star = strchr(p, '*');
	if (star)
		*star = 0;
	button = button_of_name(p);
	if (strncmp(p, "shot=", 5) == 0)
		snprintf(shot_file, sizeof(shot_file), "%s", p + 5);
	else if (button != BN_NONE)
		push_button(button);
	else if (*p == 0)
		quit_requested = 1;	/* the end */
	else if (strncmp(p, "wait=", 5) != 0)
		logmsg("no such step: %s", p);
	step_at = now;
	if (star && ++step_times < atoi(star + 1))
		return;
	step_times = 0;
	steps += len;
	if (*steps == ',')
		steps++;
}

void present(void)
{
	if (shot_file[0]) {
		SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
		if (s && SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch) == 0)
			SDL_SaveBMP(s, shot_file);
		SDL_FreeSurface(s);
		shot_file[0] = 0;
	}
	SDL_RenderPresent(ren);
	frame_number++;
	SDL_Delay(steps ? 25 : 12);
}

/* everything that comes in: the pads, the keys, the script, the events. One button, or BN_NONE */
int pump(void)
{
	SDL_Event ev;
	Uint32 now = SDL_GetTicks();
	int b;

	while (SDL_PollEvent(&ev)) {
		switch (ev.type) {
		case SDL_QUIT:
			quit_requested = 1;
			break;
		case SDL_CONTROLLERDEVICEADDED:
			if (SDL_GameControllerOpen(ev.cdevice.which))
				logmsg("pad: %s", SDL_GameControllerNameForIndex(ev.cdevice.which));
			break;
		case SDL_CONTROLLERDEVICEREMOVED:
			logmsg("pad: gone");
			break;
		case SDL_CONTROLLERBUTTONDOWN:
		case SDL_CONTROLLERBUTTONUP: {
			int down = ev.type == SDL_CONTROLLERBUTTONDOWN, d = dpad_of_controller(ev.cbutton.button);
			if (d != BN_NONE) {
				dpad[d] = down;
				break;
			}
			if (!down)
				break;
			switch (ev.cbutton.button) {
			case SDL_CONTROLLER_BUTTON_A: push_button(BN_OK); break;
			case SDL_CONTROLLER_BUTTON_B: push_button(BN_BACK); break;
			case SDL_CONTROLLER_BUTTON_X: push_button(BN_SQUARE); break;
			case SDL_CONTROLLER_BUTTON_Y: push_button(BN_TRIANGLE); break;
			case SDL_CONTROLLER_BUTTON_START: push_button(BN_START); break;
			case SDL_CONTROLLER_BUTTON_BACK: push_button(BN_SELECT); break;
			case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: push_button(BN_L1); break;
			case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: push_button(BN_R1); break;
			}
			break;
		}
		case SDL_CONTROLLERAXISMOTION:
			if (ev.caxis.axis == SDL_CONTROLLER_AXIS_LEFTX)
				stick_x = ev.caxis.value;
			else if (ev.caxis.axis == SDL_CONTROLLER_AXIS_LEFTY)
				stick_y = ev.caxis.value;
			else if (ev.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT || ev.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT) {
				int t = ev.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT, down = ev.caxis.value > 16000;
				if (down && !trigger_down[t])
					push_button(t ? BN_R2 : BN_L2);
				trigger_down[t] = down;
			}
			break;
		case SDL_KEYDOWN:
		case SDL_KEYUP: {
			int down = ev.type == SDL_KEYDOWN, d = dpad_of_key(ev.key.keysym.sym);
			if (d != BN_NONE) {
				dpad[d] = down;
				break;
			}
			if (!down || ev.key.repeat)
				break;
			switch (ev.key.keysym.sym) {
			case SDLK_RETURN: case SDLK_KP_ENTER: push_button(BN_OK); break;
			case SDLK_ESCAPE: push_button(BN_BACK); break;
			case SDLK_BACKSPACE: push_button(BN_SQUARE); break;
			case SDLK_TAB: push_button(BN_TRIANGLE); break;
			case SDLK_F1: push_button(BN_START); break;
			case SDLK_F2: push_button(BN_SELECT); break;
			case SDLK_PAGEUP: push_button(BN_L1); break;
			case SDLK_PAGEDOWN: push_button(BN_R1); break;
			case SDLK_HOME: push_button(BN_L2); break;
			case SDLK_END: push_button(BN_R2); break;
			}
			break;
		}
		}
	}
	update_held(now);
	script_step(now);
	if (quit_at && now >= quit_at)
		quit_requested = 1;
	if (qhead == qtail)
		return BN_NONE;
	b = queue[qhead];
	qhead = (qhead + 1) % 32;
	return b;
}

/* ------------------------------------------------------------------------------------------------ busy */
static char busy_msg[200];
static int busy_cancellable;

static void draw_busy_overlay(void)
{
	Uint32 now = SDL_GetTicks();
	int i, bw = 720, bx = (W - bw) / 2, by = 270;

	fill(0, 0, W, H, 0x000000, 150);
	fill(bx, by, bw, 180, C_PANEL, 255);
	outline(bx, by, bw, 180, 2, C_ACCENT, 255);
	for (i = 0; i < 12; i++) {
		float a = i * 6.2831853f / 12;
		int phase = (int)((now / 80 + 12 - i) % 12);
		Uint8 alpha = (Uint8)(255 - phase * 18);
		circle(bx + 70 + (int)(SDL_cosf(a) * 26), by + 90 + (int)(SDL_sinf(a) * 26), 5, C_ACCENT, alpha);
	}
	draw_text_slide(busy_msg, 28, bx + 130, by + 56, bw - 160, C_TEXT, 0);
	if (busy_cancellable) {
		int x = bx + 130;
		x += glyph(G_CIRCLE, x, by + 108) + 10;
		draw_text("Stop", 22, x, by + 110, C_DIM, 0);
	} else {
		draw_text("Please wait", 22, bx + 130, by + 110, C_DIM, 0);
	}
}

/* one frame of a wait: 0 once Circle stopped it (cancellable only) */
int busy_frame(const char *msg, int cancellable)
{
	int b;
	snprintf(busy_msg, sizeof(busy_msg), "%s", msg);
	busy_cancellable = cancellable;
	if (cur_draw)
		draw_under(cur_draw);
	else
		draw_header();
	draw_busy_overlay();
	present();
	ui_busy();
	b = pump();
	if (quit_requested)
		return 0;
	return !(cancellable && b == BN_BACK);
}

/* ------------------------------------------------------------------------------------------------ popups */
static const char *pop_title;
static const char **pop_items;
static int pop_n, pop_sel;
static void (*pop_under)(void);

static void draw_popup(void)
{
	int i, bw = text_width(pop_title, 28) + 64, bh, bx, by;
	if (bw < 640)
		bw = 640;
	if (bw > W - 80)
		bw = W - 80;
	bh = 96 + pop_n * 56, bx = (W - bw) / 2, by = (H - bh) / 2 - 20;
	if (pop_under)
		draw_under(pop_under);
	fill(0, 0, W, H, 0x000000, 150);
	fill(bx, by, bw, bh, C_PANEL, 255);
	outline(bx, by, bw, bh, 2, C_ACCENT, 255);
	draw_text_slide(pop_title, 28, bx + 32, by + 22, bw - 64, C_TEXT, 0);
	for (i = 0; i < pop_n; i++) {
		int y = by + 80 + i * 56;
		if (i == pop_sel) {
			fill(bx + 20, y, bw - 40, 48, C_ACCENT, 60);
			fill(bx + 20, y, 5, 48, C_ACCENT, 255);
		}
		draw_text(pop_items[i], 28, bx + 44, y + 8, i == pop_sel ? 0xffffff : C_DIM, 0);
	}
	/* the screen underneath's own hints out of the way: its bar, dimmed like the rest, then the popup's */
	fill(0, H - 72, W, 72, C_BG, 255);
	fill(0, H - 72, W, 72, 0x000000, 150);
	draw_hints("X:Select|O:Back");
}

/* a choice over the current screen: its index, -1 for Back */
int popup(const char *title, const char **items, int n, int sel)
{
	void (*under)(void) = cur_draw;
	int result = -2;

	pop_title = title;
	pop_items = items;
	pop_n = n;
	pop_sel = sel;
	pop_under = under;
	cur_draw = draw_popup;
	while (result == -2 && !quit_requested) {
		int b;
		draw_popup();
		present();
		b = pump();
		if (b == BN_UP)
			pop_sel = (pop_sel + n - 1) % n;
		else if (b == BN_DOWN)
			pop_sel = (pop_sel + 1) % n;
		else if (b == BN_OK)
			result = pop_sel;
		else if (b == BN_BACK)
			result = -1;
	}
	cur_draw = under;
	return result < 0 ? -1 : result;
}

int confirm(const char *title)
{
	static const char *yes_no[] = { "Yes", "No" };
	return popup(title, yes_no, 2, 1) == 0;
}

/* a text over up to `lines` lines, cut at spaces: the y under it. draw 0: only measured */
int draw_lines(const char *text, int px, int x, int y, int w, int lines, Uint32 rgb, int draw)
{
	char line[400];
	while (*text && lines-- > 0) {
		size_t len = strlen(text), cut;
		if (len >= sizeof(line))
			len = sizeof(line) - 1;
		snprintf(line, sizeof(line), "%.*s", (int)len, text);
		for (cut = len; lines > 0 && cut > 0 && text_width(line, px) > w; cut--)
			if (line[cut] == ' ' || line[cut] == 0)
				line[cut] = 0;
		if (lines > 0 && (cut = strlen(line)) < len)
			while (cut > 0 && line[cut] != ' ' && text[cut] != ' ')
				cut--;
		else
			cut = len;
		if (cut == 0)
			cut = len;	/* one long word */
		snprintf(line, sizeof(line), "%.*s", (int)cut, text);
		if (draw)
			draw_text_fit(line, px, x, y, w, rgb, 0);
		text += cut;
		while (*text == ' ')
			text++;
		y += px + 8;
	}
	return y;
}

/* something the user should think about first: a title, up to 5 texts, then the choices. The last choice is the safe
 * one, where the cursor stands and what Back means */
static const char *warn_title, **warn_texts;
static Uint32 warn_color;

static void draw_warning(void)
{
	const int bw = 880, bx = (W - bw) / 2, tw = bw - 88;
	int i, y = 0, h, by;

	for (i = 0; warn_texts[i]; i++)
		y = draw_lines(warn_texts[i], 24, 0, y, tw, 4, 0, 0) + 8;
	h = 84 + y + 12 + pop_n * 52 + 20;
	by = (H - 60 - h) / 2;
	if (pop_under)
		draw_under(pop_under);
	fill(0, 0, W, H, 0x000000, 170);
	fill(bx, by, bw, h, C_PANEL, 255);
	outline(bx, by, bw, h, 3, warn_color, 255);
	/* the sign: a triangle with a mark in it */
	for (i = 0; i < 34; i++)
		fill(bx + 57 - i * 19 / 34, by + 22 + i, 2 * (i * 19 / 34) + 1, 1, warn_color, 255);
	fill(bx + 55, by + 34, 5, 11, C_PANEL, 255);
	fill(bx + 55, by + 48, 5, 5, C_PANEL, 255);
	draw_text_fit(warn_title, 32, bx + 92, by + 20, bw - 120, warn_color, 0);
	y = by + 84;
	for (i = 0; warn_texts[i]; i++)
		y = draw_lines(warn_texts[i], 24, bx + 44, y, tw, 4, C_TEXT, 1) + 8;
	y += 12;
	for (i = 0; i < pop_n; i++, y += 52) {
		if (i == pop_sel) {
			fill(bx + 28, y, bw - 56, 46, i == pop_n - 1 ? C_ACCENT : warn_color, 60);
			fill(bx + 28, y, 5, 46, i == pop_n - 1 ? C_ACCENT : warn_color, 255);
		}
		draw_text(pop_items[i], 26, bx + 52, y + 8, i == pop_sel ? 0xffffff : C_DIM, 0);
	}
	fill(0, H - 72, W, 72, C_BG, 255);
	fill(0, H - 72, W, 72, 0x000000, 150);
	draw_hints("X:Select|O:Back");
}

int warning(Uint32 color, const char *title, const char **texts, const char **items, int n)
{
	void (*under)(void) = cur_draw;
	int result = -1;

	warn_color = color;
	warn_title = title;
	warn_texts = texts;
	pop_items = items;
	pop_n = n;
	pop_sel = n - 1;
	pop_under = under;
	cur_draw = draw_warning;
	logmsg("warning: %s", title);
	while (result < 0 && !quit_requested) {
		int b;
		draw_warning();
		present();
		b = pump();
		if (b == BN_UP)
			pop_sel = (pop_sel + n - 1) % n;
		else if (b == BN_DOWN)
			pop_sel = (pop_sel + 1) % n;
		else if (b == BN_OK)
			result = pop_sel;
		else if (b == BN_BACK)
			result = n - 1;
	}
	cur_draw = under;
	logmsg("  %s", result < 0 ? "left" : items[result]);
	return result < 0 ? n - 1 : result;
}

/* ------------------------------------------------------------------------------------------------ on-screen keyboard */
/* AutoBleem 2's keyboard, the same layout and buttons: four pages of four rows of ten keys - letters (digits,
 * qwerty), symbols, two pages of accented letters - and a function row under them: Shift (2 columns; once for
 * a capital, twice for caps lock), the page key (2), Space (3), Backspace (1), Done (2).
 *   Pad: Cross types the key, Triangle deletes, Square is a space, L1 is Shift, R1 the next page, L2/R2 move
 *        the text cursor, Start is Done, Circle cancels. The selection wraps round the grid both ways. */
#define KB_COLS 10
#define KB_ROWS 4
#define KB_PAGES 4

static const char *const kb_pages[KB_PAGES][2][KB_ROWS][KB_COLS] = {
	/* letters */
	{ { { "1", "2", "3", "4", "5", "6", "7", "8", "9", "0" },
	    { "q", "w", "e", "r", "t", "y", "u", "i", "o", "p" },
	    { "a", "s", "d", "f", "g", "h", "j", "k", "l", "'" },
	    { "z", "x", "c", "v", "b", "n", "m", ",", ".", "-" } },
	  { { "1", "2", "3", "4", "5", "6", "7", "8", "9", "0" },
	    { "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P" },
	    { "A", "S", "D", "F", "G", "H", "J", "K", "L", "\"" },
	    { "Z", "X", "C", "V", "B", "N", "M", ";", ":", "_" } } },
	/* symbols: what URLs, paths and passwords need */
	{ { { "!", "@", "#", "$", "%", "^", "&", "*", "(", ")" },
	    { "/", "\\", ":", ";", "?", "=", "+", "-", "_", "~" },
	    { "\"", "'", "`", "|", "<", ">", "[", "]", "{", "}" },
	    { ".", ",", "€", "£", "¥", "¢", "§", "°", "¿", "¡" } },
	  { { "!", "@", "#", "$", "%", "^", "&", "*", "(", ")" },
	    { "/", "\\", ":", ";", "?", "=", "+", "-", "_", "~" },
	    { "\"", "'", "`", "|", "<", ">", "[", "]", "{", "}" },
	    { ".", ",", "€", "£", "¥", "¢", "§", "°", "¿", "¡" } } },
	/* accents: the Western and Central European letters */
	{ { { "à", "á", "â", "ä", "ã", "å", "æ", "ç", "è", "é" },
	    { "ê", "ë", "ì", "í", "î", "ï", "ñ", "ò", "ó", "ô" },
	    { "ö", "õ", "ø", "ù", "ú", "û", "ü", "ý", "ÿ", "ß" },
	    { "ą", "ć", "ę", "ł", "ń", "ś", "ź", "ż", "œ", "ð" } },
	  { { "À", "Á", "Â", "Ä", "Ã", "Å", "Æ", "Ç", "È", "É" },
	    { "Ê", "Ë", "Ì", "Í", "Î", "Ï", "Ñ", "Ò", "Ó", "Ô" },
	    { "Ö", "Õ", "Ø", "Ù", "Ú", "Û", "Ü", "Ý", "Ÿ", "ß" },
	    { "Ą", "Ć", "Ę", "Ł", "Ń", "Ś", "Ź", "Ż", "Œ", "Ð" } } },
	/* more: Czech/Slovak, Turkish, Romanian, Hungarian, Nordic */
	{ { { "č", "ď", "ě", "ň", "ř", "š", "ť", "ů", "ž", "ľ" },
	    { "ĺ", "ŕ", "ş", "ğ", "ı", "ș", "ț", "ă", "ő", "ű" },
	    { "þ", "ā", "ē", "ī", "ō", "ū", "ė", "į", "ų", "ģ" },
	    { "ķ", "ļ", "ņ", "«", "»", "„", "“", "”", "…", "·" } },
	  { { "Č", "Ď", "Ě", "Ň", "Ř", "Š", "Ť", "Ů", "Ž", "Ľ" },
	    { "Ĺ", "Ŕ", "Ş", "Ğ", "I", "Ș", "Ț", "Ă", "Ő", "Ű" },
	    { "Þ", "Ā", "Ē", "Ī", "Ō", "Ū", "Ė", "Į", "Ų", "Ģ" },
	    { "Ķ", "Ļ", "Ņ", "«", "»", "„", "“", "”", "…", "·" } } },
};
static const char *const kb_page_key[KB_PAGES] = { "?123", "àé", "čş", "abc" };
static const char *const kb_page_name[KB_PAGES] = { "Symbols", "Accents", "More", "Letters" };

enum { K_CHAR, K_SHIFT, K_PAGE, K_SPACE, K_BACKSPACE, K_DONE };
enum { SHIFT_OFF, SHIFT_ONCE, SHIFT_LOCK };
struct keycap { int kind; const char *text; int first, span; };

static int kb_page, kb_row, kb_col, kb_shift;
static char kb_text[160], kb_title[160], kb_note[160];
static size_t kb_cursor, kb_max;
static Uint32 kb_note_color;

/* the key under (row, column): row 4 is the function row - Shift 0-1, Page 2-3, Space 4-6, Backspace 7, Done 8-9 */
static struct keycap kb_key_at(int row, int col)
{
	static const struct { int kind, first, span; } fn[] = {
		{ K_SHIFT, 0, 2 }, { K_PAGE, 2, 2 }, { K_SPACE, 4, 3 }, { K_BACKSPACE, 7, 1 }, { K_DONE, 8, 2 },
	};
	struct keycap cap = { K_CHAR, "", col, 1 };
	int i;
	if (row < KB_ROWS) {
		cap.text = kb_pages[kb_page][kb_shift != SHIFT_OFF][row][col];
		return cap;
	}
	for (i = 0; i < 5; i++)
		if (col >= fn[i].first && col < fn[i].first + fn[i].span) {
			cap.kind = fn[i].kind;
			cap.first = fn[i].first;
			cap.span = fn[i].span;
			cap.text = fn[i].kind == K_SPACE ? " " : "";
		}
	return cap;
}

/* UTF-8: the start of the character before / after a byte offset */
static size_t kb_prev(size_t at)
{
	if (at == 0)
		return 0;
	at--;
	while (at > 0 && ((unsigned char)kb_text[at] & 0xc0) == 0x80)
		at--;
	return at;
}

static size_t kb_next(size_t at)
{
	size_t l = strlen(kb_text);
	if (at >= l)
		return l;
	at++;
	while (at < l && ((unsigned char)kb_text[at] & 0xc0) == 0x80)
		at++;
	return at;
}

static void kb_type(const char *s)
{
	size_t l = strlen(kb_text), n = strlen(s);
	if (n == 0)
		return;
	if (l + n > kb_max || l + n + 1 > sizeof(kb_text)) {
		kb_note_color = C_WARN;
		snprintf(kb_note, sizeof(kb_note), "That is as long as it can be");
		return;
	}
	memmove(kb_text + kb_cursor + n, kb_text + kb_cursor, l - kb_cursor + 1);
	memcpy(kb_text + kb_cursor, s, n);
	kb_cursor += n;
	if (kb_shift == SHIFT_ONCE)
		kb_shift = SHIFT_OFF;
	kb_note[0] = 0;
}

static void kb_backspace(void)
{
	size_t from = kb_prev(kb_cursor);
	if (kb_cursor == 0)
		return;
	memmove(kb_text + from, kb_text + kb_cursor, strlen(kb_text) - kb_cursor + 1);
	kb_cursor = from;
	kb_note[0] = 0;
}

/* round the grid both ways; on the function row a step is a key, going up or down keeps the column */
static void kb_move(int dx, int dy)
{
	if (dy) {
		kb_row = (kb_row + dy + KB_ROWS + 1) % (KB_ROWS + 1);
		if (kb_row == KB_ROWS)
			kb_col = kb_key_at(kb_row, kb_col).first;
	}
	if (dx) {
		if (kb_row == KB_ROWS) {
			struct keycap cap = kb_key_at(kb_row, kb_col);
			kb_col = dx > 0 ? cap.first + cap.span : cap.first - 1;
			kb_col = (kb_col + KB_COLS) % KB_COLS;
			kb_col = kb_key_at(kb_row, kb_col).first;
		} else {
			kb_col = (kb_col + dx + KB_COLS) % KB_COLS;
		}
	}
}

#define KB_FIELD_X 124
#define KB_FIELD_W 1032
#define KB_FIELD_Y 170
#define KB_KEY_W 96
#define KB_KEY_H 64
#define KB_GAP 8
#define KB_GRID_Y 260

static void kb_draw_key(SDL_Rect r, struct keycap cap, int selected)
{
	int lit = cap.kind == K_SHIFT && kb_shift != SHIFT_OFF, cx = r.x + r.w / 2, cy = r.y + r.h / 2, i;

	if (selected) {
		fill(r.x, r.y, r.w, r.h, C_TEXT, 60);
		outline(r.x, r.y, r.w, r.h, 1, C_TEXT, 255);
	} else {
		fill(r.x, r.y, r.w, r.h, 0xffffff, lit ? 50 : cap.kind != K_CHAR ? 8 : 18);
		outline(r.x, r.y, r.w, r.h, 1, C_DIM, 110);
	}
	switch (cap.kind) {
	case K_CHAR:
		draw_text(cap.text, 30, cx, cy - 20, C_TEXT, 1);
		break;
	case K_SPACE:
		draw_text("Space", 22, cx, cy - 15, C_TEXT, 1);
		break;
	case K_DONE:
		draw_text("Confirm", 22, cx, cy - 15, C_TEXT, 1);
		break;
	case K_PAGE:
		draw_text(kb_page_key[kb_page], 22, cx, cy - 15, C_TEXT, 1);
		break;
	case K_SHIFT:	/* an arrow up; a bar under it for caps lock */
		for (i = 0; i < 9; i++)
			fill(cx - i, cy - 12 + i, 2 * i + 1, 1, C_TEXT, 255);
		fill(cx - 4, cy - 3, 9, 9, C_TEXT, 255);
		if (kb_shift == SHIFT_LOCK)
			fill(cx - 8, cy + 9, 17, 3, C_TEXT, 255);
		break;
	case K_BACKSPACE:	/* an arrow left */
		for (i = 0; i < 9; i++)
			fill(cx - 12 + i, cy - i, 1, 2 * i + 1, C_TEXT, 255);
		fill(cx - 3, cy - 3, 15, 7, C_TEXT, 255);
		break;
	}
}

static void draw_keyboard(void)
{
	SDL_Rect clip = { KB_FIELD_X + 2, KB_FIELD_Y + 2, KB_FIELD_W - 4, 52 };
	char before[sizeof(kb_text)];
	int r, c, bw, scroll, tx;

	draw_header();
	draw_text_fit(kb_title, 28, KB_FIELD_X, 124, KB_FIELD_W, C_TEXT, 0);
	/* the field: the text scrolled so the caret stays in view */
	fill(KB_FIELD_X, KB_FIELD_Y, KB_FIELD_W, 56, 0xffffff, 14);
	outline(KB_FIELD_X, KB_FIELD_Y, KB_FIELD_W, 56, 1, C_DIM, 160);
	memcpy(before, kb_text, kb_cursor);
	before[kb_cursor] = 0;
	bw = text_width(before, 30);
	scroll = bw - (KB_FIELD_W - 40) > 0 ? bw - (KB_FIELD_W - 40) : 0;
	tx = KB_FIELD_X + 16 - scroll;
	SDL_RenderSetClipRect(ren, &clip);
	draw_text(kb_text, 30, tx, KB_FIELD_Y + 8, C_TEXT, 0);
	if ((SDL_GetTicks() / 500) % 2 == 0)
		fill(tx + 1 + bw, KB_FIELD_Y + 12, 2, 32, C_TEXT, 255);
	SDL_RenderSetClipRect(ren, NULL);
	if (kb_note[0])
		draw_text(kb_note, 20, KB_FIELD_X, KB_FIELD_Y + 60, kb_note_color, 0);
	/* the keys */
	for (r = 0; r <= KB_ROWS; r++)
		for (c = 0; c < KB_COLS;) {
			struct keycap cap = kb_key_at(r, c);
			SDL_Rect k = { KB_FIELD_X + c * (KB_KEY_W + KB_GAP), KB_GRID_Y + r * (KB_KEY_H + KB_GAP),
				       KB_KEY_W * cap.span + KB_GAP * (cap.span - 1), KB_KEY_H };
			kb_draw_key(k, cap, r == kb_row && kb_key_at(kb_row, kb_col).first == cap.first);
			c += cap.span;
		}
	{
		char hints[256];
		snprintf(hints, sizeof(hints), "X:Select|T:Backspace|S:Space|L:Shift|R:%s|2:Move cursor|P:Confirm|O:Cancel",
			 kb_page_name[kb_page]);
		draw_hints(hints);
	}
}

/* validate: 0 text, 1 a WPA password (8-63 characters, or 64 hex digits), 2 a WEP key */
static int kb_valid(int kind)
{
	size_t l = strlen(kb_text), i;
	int hex = 1;
	for (i = 0; i < l; i++)
		if (!isxdigit((unsigned char)kb_text[i]))
			hex = 0;
	if (kind == 0)
		return l > 0;
	if (kind == 1)
		return (l >= 8 && l <= 63) || (l == 64 && hex);
	return l == 5 || l == 13 || ((l == 10 || l == 26) && hex);
}

static int kb_confirm(int kind)
{
	if (kb_valid(kind))
		return 1;
	kb_note_color = C_ERR;
	if (kind == 1)
		snprintf(kb_note, sizeof(kb_note), "The password needs 8 to 63 characters");
	else if (kind == 2)
		snprintf(kb_note, sizeof(kb_note), "Not a WEP key: 5 or 13 characters, or 10 or 26 hex digits");
	else
		snprintf(kb_note, sizeof(kb_note), "Type something first");
	return 0;
}

/* the text typed; 1 when confirmed, 0 cancelled */
int keyboard(const char *title, char *buf, size_t maxlen, int kind)
{
	void (*under)(void) = cur_draw;
	int result = -1;

	snprintf(kb_title, sizeof(kb_title), "%s", title);
	snprintf(kb_text, sizeof(kb_text), "%s", buf);
	kb_max = maxlen < sizeof(kb_text) - 1 ? maxlen : sizeof(kb_text) - 1;
	kb_cursor = strlen(kb_text);	/* the cursor starts at the end of the text */
	kb_page = 0;
	kb_row = 1;
	kb_col = 0;
	kb_shift = SHIFT_OFF;
	if (kind == 1)
		snprintf(kb_note, sizeof(kb_note), "8 to 63 characters - upper and lower case are different");
	else if (kind == 2)
		snprintf(kb_note, sizeof(kb_note), "A WEP key: 5 or 13 characters, or 10 or 26 hexadecimal digits");
	else
		kb_note[0] = 0;
	kb_note_color = C_DIM;
	cur_draw = draw_keyboard;
	while (result < 0 && !quit_requested) {
		int b;
		draw_keyboard();
		present();
		b = pump();
		switch (b) {
		case BN_UP: kb_move(0, -1); break;
		case BN_DOWN: kb_move(0, 1); break;
		case BN_LEFT: kb_move(-1, 0); break;
		case BN_RIGHT: kb_move(1, 0); break;
		case BN_TRIANGLE: kb_backspace(); break;
		case BN_SQUARE: kb_type(" "); break;
		case BN_L1: kb_shift = (kb_shift + 1) % 3; break;
		case BN_R1: kb_page = (kb_page + 1) % KB_PAGES; break;
		case BN_L2: kb_cursor = kb_prev(kb_cursor); break;
		case BN_R2: kb_cursor = kb_next(kb_cursor); break;
		case BN_START:
			if (kb_confirm(kind))
				result = 1;
			break;
		case BN_BACK:
			result = 0;
			break;
		case BN_OK: {
			struct keycap cap = kb_key_at(kb_row, kb_col);
			switch (cap.kind) {
			case K_CHAR: case K_SPACE: kb_type(cap.text); break;
			case K_SHIFT: kb_shift = (kb_shift + 1) % 3; break;
			case K_PAGE: kb_page = (kb_page + 1) % KB_PAGES; break;
			case K_BACKSPACE: kb_backspace(); break;
			case K_DONE:
				if (kb_confirm(kind))
					result = 1;
				break;
			}
			break;
		}
		}
	}
	cur_draw = under;
	if (result == 1) {
		snprintf(buf, maxlen + 1, "%s", kb_text);
		return 1;
	}
	return 0;
}

/* ------------------------------------------------------------------------------------------------ lists */
static const char *ls_title, *ls_hints, *ls_empty;
static struct row *ls_rows;
int ls_n;
int ls_sel;
int ls_top;
int ls_keep_top;		/* the next list_screen() opens scrolled as the last one was left */
static int ls_right = W - 48;	/* the right edge: less, and the program draws ls_side() next to the list */
static void (*ls_side)(void);
static void (*ls_tick)(void);	/* every frame of the list, before it is drawn */

void plain_list(void)
{
	ls_right = W - 48;
	ls_side = NULL;
	ls_tick = NULL;
}

void side_list(void (*side)(void), void (*tick)(void))
{
	ls_right = SIDE_X - 16;
	ls_side = side;
	ls_tick = tick;
}

struct screen screen_keep(void)
{
	struct screen s = { cur_draw, cur_name, { ls_title, ls_hints, ls_empty, ls_rows, ls_n, ls_sel, ls_top, ls_right, ls_side, ls_tick } };
	ls_keep_top = 0;
	return s;
}

void screen_back(const struct screen *s)
{
	const struct list_state *l = &s->list;
	screen_is(s->draw, s->name);
	ls_title = l->title;
	ls_hints = l->hints;
	ls_empty = l->empty;
	ls_rows = l->rows;
	ls_n = l->n;
	ls_sel = l->sel;
	ls_top = l->top;
	ls_right = l->right;
	ls_side = l->side;
	ls_tick = l->tick;
	ls_keep_top = 1;	/* the list, if it was one, goes on where it stood */
}

static const char *hints_now(void)
{
	static char few[256];
	const char *p, *end;
	size_t at = 0;

	/* an empty list: only what needs no row - Start (read again), Square (another choice of rows) and Back */
	for (p = ls_hints; ls_n == 0 && *p; p = *end ? end + 1 : end) {
		end = p + strcspn(p, "|");
		if ((*p == 'P' || *p == 'S' || *p == 'O') && at + (size_t)(end - p) + 2 < sizeof(few))
			at += (size_t)snprintf(few + at, sizeof(few) - at, "%s%.*s", at ? "|" : "", (int)(end - p), p);
	}
	if (ls_n == 0)
		return at ? few : "O:Back";
	return ls_n > 0 && ls_rows[ls_sel].hints ? ls_rows[ls_sel].hints : ls_hints;
}

static void draw_list(void)
{
	int i;
	char count[32];

	draw_header();
	draw_text(ls_title, 32, 64, 122, C_TEXT, 0);
	if (ls_n > LS_VISIBLE) {
		snprintf(count, sizeof(count), "%d of %d", ls_sel + 1, ls_n);
		draw_text(count, 22, ls_right - 16, 130, C_DIM, 2);
	}
	fill(48, 170, ls_right - 48, LS_VISIBLE * 52 + 12, C_PANEL, 255);
	if (ls_n == 0)
		draw_text(ls_empty, 28, (48 + ls_right) / 2, 380, C_DIM, 1);
	for (i = ls_top; i < ls_n && i < ls_top + LS_VISIBLE; i++) {
		struct row *r = &ls_rows[i];
		int y = 176 + (i - ls_top) * 52, x = 80, right = ls_right - 32;
		if (i == ls_sel) {
			fill(54, y, ls_right - 60, 50, C_ACCENT, 50);
			fill(54, y, 5, 50, C_ACCENT, 255);
		}
		if (i > ls_top && r->group != ls_rows[i - 1].group)
			fill(64, y - 2, ls_right - 80, 2, C_DIM, 130);
		if (r->columns) {
			if (r->columns == COLUMNS_KIND) {
				draw_text_fit(r->right, 22, right, y + 13, LS_KIND_W, C_DIM, 2);
				right -= LS_KIND_W + 16;
			}
			right -= LS_STATE_W;
			(i == ls_sel ? draw_text_slide : draw_text_fit)(r->tag, 22, right, y + 13, LS_STATE_W, r->tag_color, 0);
			right -= LS_PLACE_W + 12;
			draw_text_fit(r->place, 22, right, y + 13, LS_PLACE_W, C_DIM, 0);
			right -= 6;
		} else if (r->tag[0]) {
			int tw = text_width(r->tag, 22);
			(i == ls_sel ? draw_text_slide : draw_text_fit)(r->tag, 22, right, y + 13, LS_TAG_W, r->tag_color, 2);
			right -= (tw < LS_TAG_W ? tw : LS_TAG_W) + 16;
		}
		(i == ls_sel ? draw_text_slide : draw_text_fit)(r->left, 28, x, y + 9, right - x - 10, i == ls_sel ? 0xffffff : r->color, 0);
	}
	if (ls_top > 0)
		more_arrow((48 + ls_right) / 2, 160, 0);
	if (ls_top + LS_VISIBLE < ls_n)
		more_arrow((48 + ls_right) / 2, 653, 1);
	if (ls_side)
		ls_side();
	draw_hints(hints_now());
}

/* the first row of the next first letter; back: of this letter, or of the one before when it is there already. In each
 * group the letters begin again */
static int next_letter(int i, int step)
{
#define LETTER(r) (ls_rows[r].group * 256 + tolower((unsigned char)ls_rows[r].left[0]))
	int at = i;
	if (step > 0) {
		while (at < ls_n && LETTER(at) == LETTER(i))
			at++;
		return at < ls_n ? at : i;
	}
	if (at > 0 && LETTER(at - 1) != LETTER(at))
		at--;
	while (at > 0 && LETTER(at - 1) == LETTER(at))
		at--;
	return at;
#undef LETTER
}

/* the list until a choice: the row, and the button in *button (ui.h), or -1 (Back) */
int list_screen(const char *title, struct row *rows, int n, int sel, const char *hints, const char *empty,
		       int *button)
{
	void (*under)(void) = cur_draw;
	int result = -2;

	ls_title = title;
	ls_rows = rows;
	ls_n = n;
	ls_sel = sel < n ? sel : 0;
	ls_hints = hints;
	ls_empty = empty;
	if (!ls_keep_top)
		ls_top = ls_sel - LS_VISIBLE / 2;
	ls_keep_top = 0;
	if (ls_top > n - LS_VISIBLE)
		ls_top = n - LS_VISIBLE;
	if (ls_top < 0)
		ls_top = 0;
	cur_draw = draw_list;
	*button = BN_NONE;
	while (result == -2 && !quit_requested) {
		int b;
		if (ls_tick)
			ls_tick();
		draw_list();
		present();
		b = pump();
		if (n > 0 && b == BN_UP)
			ls_sel = (ls_sel + n - 1) % n;
		else if (n > 0 && b == BN_DOWN)
			ls_sel = (ls_sel + 1) % n;
		else if (n > 0 && b == BN_L1)
			ls_sel = ls_sel >= LS_VISIBLE ? ls_sel - LS_VISIBLE : 0;
		else if (n > 0 && b == BN_R1)
			ls_sel = ls_sel + LS_VISIBLE < n ? ls_sel + LS_VISIBLE : n - 1;
		else if (n > 0 && (b == BN_L2 || b == BN_R2))
			ls_sel = next_letter(ls_sel, b == BN_R2 ? 1 : -1);
		else if (b == BN_OK && n > 0)
			*button = BN_OK, result = ls_sel;
		else if (b == BN_TRIANGLE || b == BN_SQUARE || b == BN_SELECT)
			*button = b, result = ls_sel;
		else if (b == BN_START && strstr(hints_now(), "P:"))
			*button = b, result = ls_sel;
		else if (b == BN_BACK)
			result = -1;
		if (ls_sel < ls_top)
			ls_top = ls_sel;
		if (ls_sel >= ls_top + LS_VISIBLE)
			ls_top = ls_sel - LS_VISIBLE + 1;
	}
	/* a choice keeps the list behind what comes next (its options, the keyboard, a scan, a connection);
	 * Back leaves it. The caller's rows stay put meanwhile (static), and the main screen takes the screen
	 * back once the caller returns. */
	cur_draw = result >= 0 ? draw_list : under;
	return result == -2 ? -1 : result;
}

static char msg[256];

/* an outcome inside a tab: the message for the main screen, and told at once over the tab, which stays */
void tell(Uint32 color, const char *fmt, ...)
{
	static const char *ok[] = { "OK" };
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(msg, sizeof(msg), fmt, ap);
	va_end(ap);
	(void)color;
	logmsg("screen: %s", msg);
	popup(msg, ok, 1, 0);
}


int read_line_file(const char *path, char *out, size_t n)
{
	FILE *f = fopen(path, "r");
	out[0] = 0;
	if (!f)
		return 0;
	if (!fgets(out, (int)n, f))
		out[0] = 0;
	fclose(f);
	out[strcspn(out, "\r\n")] = 0;
	return out[0] != 0;
}

/* the screen there is, for the script's log: "list title | the row it stands on", with columns " | USB | New cover" too */
static const char *where(void)
{
	static char text[400];
	if (cur_draw == draw_popup)
		snprintf(text, sizeof(text), "popup: %s | %s", pop_title, pop_items[pop_sel]);
	else if (cur_draw == draw_warning)
		snprintf(text, sizeof(text), "warning: %s | %s", warn_title, pop_items[pop_sel]);
	else if (cur_draw == draw_keyboard)
		snprintf(text, sizeof(text), "keyboard: %s | %s", kb_title, kb_text);
	else if (cur_draw == draw_list)
		snprintf(text, sizeof(text), ls_n > 0 && ls_rows[ls_sel].columns ? "list: %s | %s | %s | %s" : "list: %s | %s", ls_title,
			 ls_n > 0 ? ls_rows[ls_sel].left : "", ls_n > 0 ? ls_rows[ls_sel].place : "", ls_n > 0 ? ls_rows[ls_sel].tag : "");
	else
		snprintf(text, sizeof(text), "%s", cur_name);
	return text;
}

/* ------------------------------------------------------------------------------------------------ open, close */
/* 0, or the exit code of a screen that did not start */
int ui_open(const char *font_path, const char *title, const char *root, int test)
{
	int i;

	if (getenv("AB_STEPS"))
		steps = strdup(getenv("AB_STEPS"));
	if (getenv("AB_QUIT_MS"))
		quit_at = (Uint32)atoi(getenv("AB_QUIT_MS"));
	font_data = read_file(font_path, NULL);
	if (font_data == NULL || !stbtt_InitFont(&font, font_data, stbtt_GetFontOffsetForIndex(font_data, 0))) {
		logmsg("cannot load the font %s", font_path);
		return 3;
	}
	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER) != 0) {
		logmsg("SDL_Init: %s", SDL_GetError());
		return 3;
	}
	{
		/* the launcher's pad database (app_env.sh gives AB_PAD_DB only to abpadd, so it is found here too) */
		char list[1024], *p, *save = NULL;
		const char *db = getenv("AB_PAD_DB");
		if (db && *db)
			snprintf(list, sizeof(list), "%s", db);
		else
			snprintf(list, sizeof(list), "/etc/autobleem/gamecontrollerdb.txt:%s/Autobleem/bin/autobleem/gamecontrollerdb.txt", root);
		for (p = strtok_r(list, ":", &save); p; p = strtok_r(NULL, ":", &save)) {
			struct stat s;
			if (stat(p, &s) == 0)
				logmsg("pad mappings: %d from %s", SDL_GameControllerAddMappingsFromFile(p), p);
		}
	}
	{
		/* the window at the desktop's own size, as AutoBleem's launcher makes it */
		SDL_DisplayMode mode;
		int ww = W, wh = H;
		if (!test && SDL_GetDesktopDisplayMode(0, &mode) == 0 && mode.w > 0 && mode.h > 0)
			ww = mode.w, wh = mode.h;
		win = SDL_CreateWindow(title, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, ww, wh,
				       test ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
	}
	if (win != NULL)
		ren = SDL_CreateRenderer(win, -1, test ? SDL_RENDERER_SOFTWARE : SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
	if (win != NULL && ren == NULL)
		ren = SDL_CreateRenderer(win, -1, 0);
	if (ren == NULL) {
		logmsg("the screen did not open: %s", SDL_GetError());
		SDL_Quit();
		return 3;
	}
	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
	SDL_RenderSetLogicalSize(ren, W, H);
	SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
	SDL_ShowCursor(SDL_DISABLE);
	make_circle();
	step_at = SDL_GetTicks();
	for (i = 0; i < SDL_NumJoysticks(); i++)
		if (SDL_IsGameController(i)) {
			SDL_GameControllerOpen(i);
		} else {
			char guid[40];
			SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(i), guid, sizeof(guid));
			logmsg("pad %d (%s, %s): no mapping", i, SDL_JoystickNameForIndex(i), guid);
		}
	return 0;
}

void ui_close(void)
{
	int i;
	for (i = 0; i < CACHE_SIZE; i++)
		if (cache[i].tex)
			SDL_DestroyTexture(cache[i].tex);
	SDL_DestroyRenderer(ren);
	SDL_DestroyWindow(win);
	SDL_Quit();
}
