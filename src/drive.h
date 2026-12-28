/*
 * drive.h - a folder of Google Drive shared with "Anyone with the link", read. (C) Cobain Lee. License: GPL-3.0-or-later.
 *
 * No Google account and no key: a folder's plain listing page (embeddedfolderview) is fetched, one page per folder.
 * This part only reads text; fetching the pages is the program's (common.h, read_drive()). What the files are - games,
 * covers, memory cards - is drivelists.h's.
 */
#ifndef DRIVE_H
#define DRIVE_H

#ifdef __cplusplus
extern "C" {
#endif

/* a folder's link (or its bare id) understood: 1, and `link` as it is worth keeping; 0 when it is no folder's */
int drive_clean_link(const char *text, char *link, int size);
int drive_same_folder(const char *link, const char *other);	/* two links as drive_clean_link() gives them */

/*
 * reading: begin, then for every address of drive_next() the page fetched and given to drive_feed() with the number
 * drive_next() returned. Several may be on their way at once; a page fed can bring new addresses, so the reading is
 * over when drive_next() has none and none is on its way. The folder begun with is number 1.
 */
int drive_begin(const char *link, int deep);	/* deep: the folders in it too; 0: only it. Returns 0 for no folder's link */
int drive_next(char *url, int size);		/* the number and the address; 0: none now */
int drive_feed(int number, const char *page_file);	/* 0: the page is no folder's listing (not shared, or no such folder) */
int drive_folders_read(void);
int drive_folders_skipped(void);		/* over the limit, not read */

/* the folder begun with, once it is read */
const char *drive_main_name(void);
int drive_subfolders(void);			/* directly in it, by name */
const char *drive_subfolder_name(int i);
const char *drive_subfolder_link(int i);

/* what a file's address gave: 0 the file, 1 the "too large to scan" page (*bytes = the size it names), 2 a page saying no */
int drive_answer(const char *path, double *bytes);

#ifdef __cplusplus
}
#endif
#endif
