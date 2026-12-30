/*
 * coversdb.h - AutoBleem 2's own covers: the databases coversU.db, coversP.db and coversJ.db (USA, Europe, Japan) in
 * Autobleem/bin/db, the ones its scan takes a new game's cover from. (C) Cobain Lee.
 *
 * They are only read. Each is optional in AutoBleem's installer, so any of them may be missing.
 */
#ifndef COVERSDB_H
#define COVERSDB_H

#ifdef __cplusplus
extern "C" {
#endif

/*
 * the list of all the covers, by title (not the pictures): how many; 0 when there is no database, -1 when `step` ended
 * it. step(covers so far) is called now and then, 0 from it stops the reading.
 */
int coversdb_read(const char *dir, int (*step)(int));
int coversdb_files(void);			/* the databases read */
int coversdb_count(void);
const char *coversdb_title(int i);
const char *coversdb_region(int i);		/* "USA", "Europe", "Japan" */
const char *coversdb_serial(int i);		/* its first disc's number */
int coversdb_match(const char *title, const char *serial);	/* the game's cover: by the disc's number, else by name; -1 */
/* the cover AutoBleem's scan takes for a disc, by its number alone; -1: none */
int coversdb_by_serial(const char *serial);
/* the only cover there is of that name, in the region its brackets tell - "(USA)", "(Europe)", "(J)"; -1: none, or more than one */
int coversdb_by_name(const char *title);
int coversdb_near(const char *title);		/* where the title would be in the list */
int coversdb_extract(int i, const char *path);	/* the picture written to a file: 1, 0 when it cannot be had */

#ifdef __cplusplus
}
#endif
#endif
