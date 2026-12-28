/*
 * stock.h - the memory cards AutoBleem 2 keeps on the USB stick. (C) Cobain Lee. License: GPL-3.0-or-later.
 *
 * What AutoBleem does (its memcard.cpp, memcard_manager.cpp, evoui_launcher_actions.cpp):
 *   - every game has its own card, Games/!SaveStates/<the game's folder>/memcards/card1.mcd; for the console's own
 *     20 games the folder is their number
 *   - a shared card is a folder of Games/!MemCards/, with a card1.mcd; a game plays with it when its Game.ini says
 *     Memcard=<that folder>, and with its own card when it says SONY, or when the shared card is gone
 *   - the emulators play with card1.mcd only; card2.mcd is there and nothing reads it
 */
#ifndef STOCK_H
#define STOCK_H
#include "card.h"
#ifdef __cplusplus
extern "C" {
#endif

enum { STOCK_SHARED, STOCK_GAME, STOCK_CONSOLE };
int stock_read(const char *root, const char *safe_dir);	/* the list: the shared cards, the stick's games, the console's; each by title */
int stock_count(void);
int stock_busy(void);				/* AutoBleem is in the middle of a card's swap (a game crashed) */
int stock_kind(int i);
const char *stock_title(int i);			/* the game's, or the shared card's name */
const char *stock_shared(int i);		/* the shared card it is, or plays with; "" for a game's own card */
const char *stock_serial(int i);		/* "SCUS-94163", "" when it is not known */
int stock_users(int i);				/* games that play with this shared card */
const char *stock_user(int i, int n);
int stock_is_of(int i, const char *code);	/* a save of the game itself; 1 when that cannot be told */
int stock_saves(int i);				/* -1: there is no card file; -2: it is no memory card */
int stock_blocks(int i);

int stock_load(int i, struct card *c);		/* 1; 0 no file yet, a blank card given; -1 it cannot be read */
/* written whole or not at all, and read back; the card there was is kept first in safe_dir (the last 5 of each).
   0 and errno: the card is as it was */
int stock_save(int i, const struct card *c);
int stock_undo_there(int i);			/* a kept one is there */
int stock_undo(int i, struct card *c);		/* the last one kept, to be given to stock_undo_do() */
int stock_undo_do(int i);			/* it is the card again; the one there was is kept in its place */

#ifdef __cplusplus
}
#endif
#endif
