/*
 * card.h - a PlayStation memory card (128 KB) and its saves. (C) Cobain Lee. License: GPL-3.0-or-later.
 *
 * Block 0 is the directory: "MC", then one 128-byte entry for each of the 15 other blocks - free, a save's first block,
 * or a later one. A save can be several blocks, each entry naming the next. (psx-spx, "Memory Card Data Format".)
 */
#ifndef CARD_H
#define CARD_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define CARD_SIZE 131072
#define CARD_SLOTS 15
struct card { unsigned char b[CARD_SIZE]; };

void card_blank(struct card *c);			/* formatted, no saves */
/* a file's bytes: .mcd/.mcr/.mc/.srm as they are, DexDrive .gme, PSP .vmp and .vgs without their header. 0: no card */
long card_header(long size);				/* the bytes before the card in a file of that size; -1: it is none */
int card_take(struct card *c, const unsigned char *file, long size);

enum { SLOT_FREE, SLOT_SAVE, SLOT_MORE, SLOT_BAD };	/* SLOT_SAVE: a save's first block */
int card_slot(const struct card *c, int slot);
int card_chain(const struct card *c, int slot, int *slots);	/* a save's blocks in order: how many; 0: it is broken */
int card_first(const struct card *c, int slot);		/* the save a later block belongs to; -1 */
int card_free(const struct card *c);
int card_saves(const struct card *c);
int card_used(const struct card *c);			/* blocks */

void card_name(const struct card *c, int slot, char *out);	/* its file's name, at most 20: "BASCUS-94163FF7-S01" */
void card_code(const struct card *c, int slot, char *out);	/* the game's: "SCUS-94163" (12 bytes) */
void card_title(const struct card *c, int slot, char *out, int size);	/* what the screen's font can show of it */
int card_find(const struct card *c, const char *name);	/* the save of that name; -1 */
int card_same(const struct card *a, int sa, const struct card *b, int sb);	/* the same data */

int card_copy(const struct card *from, int slot, struct card *to);	/* 0: no room, or it is broken */
void card_delete(struct card *c, int slot);		/* the whole save, whichever block of it */
int card_compact(struct card *c);			/* the saves together from the first block on; 0: one is broken */

int card_frames(const struct card *c, int slot);	/* of its icon: 1 to 3 */
void card_icon(const struct card *c, int slot, int frame, uint32_t *argb);	/* 16 x 16; a later block's: its save's */

#ifdef __cplusplus
}
#endif
#endif
