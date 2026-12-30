/*
 * common.h - what every part of the App uses: where things are, downloads by AutoBleem's abfetch, the reading of a
 * Google Drive folder, the App's own pictures. (C) Cobain Lee. License: GPL-3.0-or-later.
 */
#ifndef COMMON_H
#define COMMON_H
#include <sys/types.h>
#include "ui.h"

#define VERSION "1.1"
#define APP "g-drive-downloader"
#define MB 1048576.0

extern const char *app_dir, *root_dir;
extern char games_dir[400];
extern char temp_dir[200];		/* in RAM; emptied whenever a function is left */
void common_open(void);
void common_close(void);

double file_size(const char *path);	/* -1: there is none */
int is_dir(const char *path);
void clean_temp(void);
int is_page(const char *path);		/* a Google page instead of the file: "quota exceeded", "sign in" */

/* a download, by AutoBleem's own downloader */
pid_t fetch_start(const char *url, const char *out, int resume);
pid_t fetch_beginning(const char *url, const char *out, long most);	/* no more than so many bytes of it, whatever happens here */
void fetch_stop(pid_t pid);
int fetch_done(pid_t pid);		/* -1 while it runs, else its exit code (abfetch's) */
const char *fetch_error(int code);

/*
 * a folder of Google Drive read into drive.h, over the screen there is. deep: with every folder in it.
 * READ_FAILED: read_why says why. READ_REFUSED: it is not shared, or it is not there any more.
 */
enum { READ_STOPPED = -1, READ_FAILED, READ_OK, READ_REFUSED };
extern const char *read_why;
int read_drive(const char *link, int deep);

void draw_image(const char *name, int x, int y);	/* images/<name>.png, its top left corner there */
int has_image(const char *name);
int image_width(const char *name);	/* 0: there is none */
#endif
