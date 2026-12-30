/*
 * disc.h - the number of a PlayStation disc ("SLUS-00594"), read as AutoBleem's scan reads it, but from the beginning of
 * its image only: enough of a game on Google Drive to know its cover before it is downloaded.
 * (C) Cobain Lee. License: GPL-3.0-or-later.
 */
#ifndef DISC_H
#define DISC_H

#ifdef __cplusplus
extern "C" {
#endif

#define DISC_MOST 1048576	/* so much of an image is read, no more: the numbers are in the first 100 KB or so */
/*
 * path: a .bin or .img, or the beginning of one (whole: there is no more of it). 1 and the number; 0: the disc has none,
 * and AutoBleem finds no cover for it; -1: not so far, *need says how many bytes it takes.
 */
int disc_serial(const char *path, int whole, char *serial, int size, double *need);

/* the numbers read, by the file's id on Google Drive, so that a game is asked for once. Kept in a file */
void serials_load(const char *path);
int serials_save(void);				/* when there is something new: 1, 0 it cannot be written */
void serials_clear(void);			/* to be asked for again */
void serial_refuse(const char *id);		/* Google does not give it: not to be asked for again until serials_clear() or the next start */
int serial_refused(const char *id);
const char *serial_of(const char *id);		/* NULL: not known, "": the disc has none */
void serial_note(const char *id, const char *serial);

#ifdef __cplusplus
}
#endif
#endif
