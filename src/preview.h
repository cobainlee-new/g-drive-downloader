/*
 * preview.h - the panel beside the games of Google Drive: the cover a game will have. (C) Cobain Lee. License: GPL-3.0-or-later.
 *
 * One that AutoBleem has scanned, and the console's own: the cover it has. Any other: the one AutoBleem's scan will take from
 * its databases. By the number of the disc, if that is known or on the stick already, as the scan does; else by the name, which
 * must be all but the same and fit one cover only; else by the number again, for which the beginning of the .bin or .img is
 * fetched, once for each game. (Google at times refuses files for hours, so it is asked last; a .chd or an archive does not
 * show its number.) In doubt: "No cover", or why the number could not be read.
 */
#ifndef PREVIEW_H
#define PREVIEW_H
#include <stddef.h>

/* a row: a game of Google Drive, or console_title()'s number as PREVIEW_CONSOLE(i) */
#define PREVIEW_CONSOLE(i) (-1 - (i))

void preview_open(void);		/* before any of these, over the screen there is: reads the databases' titles the first time */
void preview_close(void);
void preview_step(int row, int fetch);	/* in every frame. fetch 0: only from what is on the stick, for a game being downloaded */
void preview_draw(int row);
void preview_nothing(void);		/* the panel of an empty list */
void preview_stop(void);		/* no fetching meanwhile: another screen comes */
void preview_forget(void);		/* the row is to be looked at again: things have changed */
void preview_read_again(void);		/* the numbers known are asked for again */

/* where a game of Google Drive is: its folder in Games/, and the one it is downloaded into */
void game_target(int game, char *out, size_t n);
void game_stage(int game, char *out, size_t n);
#endif
