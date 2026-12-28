/* card.c - see card.h. (C) Cobain Lee. License: GPL-3.0-or-later. */
#include "card.h"
#include <stdio.h>
#include <string.h>

#define ENTRY(c, slot) ((c)->b + 128 + 128 * (slot))
#define BLOCK(c, slot) ((c)->b + 8192 + 8192 * (slot))

static void sum(unsigned char *frame)	/* its last byte: the others xor'ed */
{
	int i;
	frame[127] = 0;
	for (i = 0; i < 127; i++)
		frame[127] ^= frame[i];
}

static void free_entry(unsigned char *e)
{
	memset(e, 0, 128);
	e[0] = 0xa0;
	e[8] = e[9] = 0xff;
	sum(e);
}

void card_blank(struct card *c)
{
	int i;
	memset(c, 0, sizeof(*c));
	c->b[0] = 'M';
	c->b[1] = 'C';
	sum(c->b);
	for (i = 0; i < CARD_SLOTS; i++)
		free_entry(ENTRY(c, i));
	for (i = 16; i < 36; i++) {	/* the list of worn sectors: none */
		unsigned char *f = c->b + 128 * i;
		memset(f, 0xff, 4);
		f[8] = f[9] = 0xff;
		sum(f);
	}
	memcpy(c->b + 128 * 63, c->b, 128);
}

long card_header(long size)
{
	return size == CARD_SIZE ? 0 : size == 134976 ? 3904 : size == 131200 ? 128 : size == 131136 ? 64 : -1;
}

int card_take(struct card *c, const unsigned char *file, long size)
{
	long skip = card_header(size);
	if (skip < 0 || file[skip] != 'M' || file[skip + 1] != 'C')
		return 0;
	memcpy(c->b, file + skip, CARD_SIZE);
	return 1;
}

int card_slot(const struct card *c, int slot)
{
	int s;
	if (slot < 0 || slot >= CARD_SLOTS)
		return SLOT_BAD;
	s = ENTRY(c, slot)[0];
	return s == 0x51 ? SLOT_SAVE : s == 0x52 || s == 0x53 ? SLOT_MORE : (s & 0xf0) == 0xa0 ? SLOT_FREE : SLOT_BAD;
}

int card_chain(const struct card *c, int slot, int *slots)
{
	int n = 0, seen = 0;
	if (card_slot(c, slot) != SLOT_SAVE)
		return 0;
	for (;;) {
		const unsigned char *e = ENTRY(c, slot);
		if (seen & 1 << slot)
			return 0;
		seen |= 1 << slot;
		slots[n++] = slot;
		if (e[8] == 0xff)
			return n;
		slot = e[8];
		if (e[9] != 0 || card_slot(c, slot) != SLOT_MORE)
			return 0;
	}
}

int card_first(const struct card *c, int slot)
{
	int i, j, n, slots[CARD_SLOTS];
	for (i = 0; i < CARD_SLOTS; i++)
		for (n = card_chain(c, i, slots), j = 0; j < n; j++)
			if (slots[j] == slot)
				return i;
	return -1;
}

static int count(const struct card *c, int kind)
{
	int i, n = 0;
	for (i = 0; i < CARD_SLOTS; i++)
		n += card_slot(c, i) == kind;
	return n;
}
int card_free(const struct card *c) { return count(c, SLOT_FREE); }
int card_saves(const struct card *c) { return count(c, SLOT_SAVE); }
int card_used(const struct card *c) { return count(c, SLOT_SAVE) + count(c, SLOT_MORE); }

void card_name(const struct card *c, int slot, char *out)
{
	const unsigned char *e = ENTRY(c, slot) + 10;
	int i;
	for (i = 0; i < 20 && e[i]; i++)
		out[i] = e[i] >= 0x20 && e[i] < 0x7f ? (char)e[i] : '?';
	out[i] = 0;
}

void card_code(const struct card *c, int slot, char *out)
{
	char name[21];
	card_name(c, slot, name);
	snprintf(out, 11, "%s", strlen(name) > 2 ? name + 2 : name);	/* "BA", "BE", "BI": the region */
}

/* Shift-JIS to what the font has: the Latin letters, digits and signs, which most titles write in their wide form */
static const char *wide(int c)
{
	static char one[2];
	static const struct { unsigned short from; const char *to; } signs[] = {
		{ 0x8140, " " }, { 0x8143, "," }, { 0x8144, "." }, { 0x8145, "\xc2\xb7" }, { 0x8146, ":" }, { 0x8147, ";" },
		{ 0x8148, "?" }, { 0x8149, "!" }, { 0x814f, "^" }, { 0x8151, "_" }, { 0x815b, "-" }, { 0x815c, "-" }, { 0x815d, "-" }, { 0x815e, "/" },
		{ 0x8160, "~" }, { 0x8163, "..." }, { 0x8165, "'" }, { 0x8166, "'" }, { 0x8167, "\"" }, { 0x8168, "\"" },
		{ 0x8169, "(" }, { 0x816a, ")" }, { 0x816d, "[" }, { 0x816e, "]" }, { 0x816f, "{" }, { 0x8170, "}" },
		{ 0x817b, "+" }, { 0x817c, "-" }, { 0x8181, "=" }, { 0x8183, "<" }, { 0x8184, ">" }, { 0x8190, "$" },
		{ 0x8193, "%" }, { 0x8194, "#" }, { 0x8195, "&" }, { 0x8196, "*" }, { 0x8197, "@" },
	};
	unsigned i;
	one[0] = c >= 0x824f && c <= 0x8258 ? (char)('0' + c - 0x824f) : c >= 0x8260 && c <= 0x8279 ? (char)('A' + c - 0x8260)
		 : c >= 0x8281 && c <= 0x829a ? (char)('a' + c - 0x8281) : 0;
	if (one[0])
		return one;
	for (i = 0; i < sizeof(signs) / sizeof(signs[0]); i++)
		if (signs[i].from == c)
			return signs[i].to;
	return "";
}

void card_title(const struct card *c, int slot, char *out, int size)
{
	const unsigned char *t = BLOCK(c, slot) + 4;
	int i, n = 0;

	out[0] = 0;
	if (card_slot(c, slot) != SLOT_SAVE)
		return;
	for (i = 0; i < 64 && t[i]; i++) {
		char one[2] = { 0, 0 };
		const char *s = one;
		if ((t[i] >= 0x81 && t[i] <= 0x9f) || (t[i] >= 0xe0 && t[i] <= 0xfc)) {
			if (i == 63 || !t[i + 1])
				break;
			s = wide(t[i] << 8 | t[i + 1]);
			i++;
		} else if (t[i] >= 0x20 && t[i] < 0x7f) {
			one[0] = (char)t[i];
		}
		if (s[0] == ' ' && (n == 0 || out[n - 1] == ' '))
			continue;	/* titles are filled up with spaces */
		if (s[0] && n + (int)strlen(s) < size)
			n += sprintf(out + n, "%s", s);
	}
	while (n > 0 && out[n - 1] == ' ')
		out[--n] = 0;
	if (n < 2) {		/* a title in Japanese */
		char name[21];
		card_name(c, slot, name);
		snprintf(out, (size_t)size, "%s", name[0] ? name : "(no title)");
	}
}

int card_find(const struct card *c, const char *name)
{
	char other[21];
	int i;
	for (i = 0; i < CARD_SLOTS; i++)
		if (card_slot(c, i) == SLOT_SAVE) {
			card_name(c, i, other);
			if (strcmp(name, other) == 0)
				return i;
		}
	return -1;
}

int card_same(const struct card *a, int sa, const struct card *b, int sb)
{
	int x[CARD_SLOTS], y[CARD_SLOTS], n = card_chain(a, sa, x), i;
	if (n == 0 || n != card_chain(b, sb, y))
		return 0;
	for (i = 0; i < n; i++)
		if (memcmp(BLOCK(a, x[i]), BLOCK(b, y[i]), 8192) != 0)
			return 0;
	return 1;
}

int card_copy(const struct card *from, int slot, struct card *to)
{
	int src[CARD_SLOTS], dst[CARD_SLOTS], n = card_chain(from, slot, src), i, free = 0;

	if (n == 0)
		return 0;
	for (i = 0; i < CARD_SLOTS && free < n; i++)
		if (card_slot(to, i) == SLOT_FREE)
			dst[free++] = i;
	if (free < n)
		return 0;
	for (i = 0; i < n; i++) {
		unsigned char *e = ENTRY(to, dst[i]);
		memcpy(BLOCK(to, dst[i]), BLOCK(from, src[i]), 8192);
		memset(e, 0, 128);
		if (i == 0) {		/* the name and the size are in the first entry only */
			memcpy(e, ENTRY(from, src[0]), 128);
			e[4] = 0;
			e[5] = (unsigned char)(n * 0x20);
			e[6] = (unsigned char)(n * 0x2000 >> 16);
			e[7] = 0;
		}
		e[0] = i == 0 ? 0x51 : i == n - 1 ? 0x53 : 0x52;
		e[8] = i == n - 1 ? 0xff : (unsigned char)dst[i + 1];
		e[9] = i == n - 1 ? 0xff : 0;
		sum(e);
	}
	return n;
}

void card_delete(struct card *c, int slot)
{
	int slots[CARD_SLOTS], n, i;
	if (card_slot(c, slot) == SLOT_MORE && card_first(c, slot) >= 0)
		slot = card_first(c, slot);
	n = card_chain(c, slot, slots);
	if (n == 0 && (card_slot(c, slot) == SLOT_SAVE || card_slot(c, slot) == SLOT_MORE))
		slots[0] = slot, n = 1;		/* a broken one: this block of it */
	for (i = 0; i < n; i++)
		free_entry(ENTRY(c, slots[i]));
}

int card_compact(struct card *c)
{
	static struct card out;
	int i, slots[CARD_SLOTS];
	for (i = 0; i < CARD_SLOTS; i++)
		if ((card_slot(c, i) == SLOT_SAVE && card_chain(c, i, slots) == 0) || (card_slot(c, i) == SLOT_MORE && card_first(c, i) < 0))
			return 0;
	card_blank(&out);
	for (i = 0; i < CARD_SLOTS; i++)
		if (card_slot(c, i) == SLOT_SAVE)
			card_copy(c, i, &out);
	*c = out;
	return 1;
}

int card_frames(const struct card *c, int slot)
{
	int k = card_slot(c, slot) == SLOT_SAVE ? BLOCK(c, slot)[2] : 0;
	return k == 0x12 ? 2 : k == 0x13 ? 3 : 1;
}

void card_icon(const struct card *c, int slot, int frame, uint32_t *argb)
{
	const unsigned char *b;
	uint32_t color[16];
	int i;

	if (card_slot(c, slot) == SLOT_MORE)
		slot = card_first(c, slot), frame = 0;
	if (card_slot(c, slot) != SLOT_SAVE) {
		memset(argb, 0, 256 * sizeof(*argb));
		return;
	}
	b = BLOCK(c, slot);
	for (i = 0; i < 16; i++) {	/* 15 bits, blue first; 0 is transparent */
		uint32_t v = (uint32_t)(b[0x60 + 2 * i] | b[0x61 + 2 * i] << 8), r = v & 31, g = v >> 5 & 31, bl = v >> 10 & 31;
		color[i] = v == 0 ? 0 : 0xff000000u | (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (bl << 3 | bl >> 2);
	}
	for (i = 0; i < 256; i++)
		argb[i] = color[b[0x80 + 128 * frame + i / 2] >> (i & 1 ? 4 : 0) & 15];
}
