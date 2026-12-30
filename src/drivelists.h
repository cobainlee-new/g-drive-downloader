/*
 * drivelists.h - the lists made of a Google Drive folder that was read (drive.h). (C) Cobain Lee. License: GPL-3.0-or-later.
 *
 * Each list is its own and stays when another folder is read.
 */
#ifndef DRIVELISTS_H
#define DRIVELISTS_H

#ifdef __cplusplus
extern "C" {
#endif

/*
 * the games: "(Disc 1)" and "(Disc 2)" of a title together, a .cue with its .bin tracks; a folder with .bin, .cue or
 * .img files is one game, named as the folder; the folders "Game (Disc 1)" and "Game (Disc 2)" are one game, "Game".
 * Files named alike in them become "Disc 1 - name" and "Disc 2 - name".
 */
void dgames_make(void);				/* of the folder just read; replaces the list there was */
void dgames_clear(void);
int dgames_save(const char *path);
int dgames_load(const char *path);
const char *dgames_name(void);			/* the folder's */
int dgames_count(void);
int dgames_problems(void);
const char *dgames_problem(int i);
const char *dgame_title(int game);
int dgame_files(int game);
int dgame_discs(int game);			/* 1 for a game with no disc numbers */
const char *dgame_file_name(int game, int file);
int dgame_file_disc(int game, int file);	/* 0 = no number */
const char *dgame_file_id(int game, int file);
const char *dgame_kind(int game);		/* "CHD", "CUE/BIN", "ZIP"... */
int dgame_disc_file(int game);		/* the .bin or .img AutoBleem reads the first disc's number in; -1: a .chd, an archive... */
int dgame_packed(int game);			/* an archive: AutoBleem's unzip processor unpacks it */
/* a file's address; confirmed = past the "too large to scan for viruses" page */
void dgame_url(int game, int file, int confirmed, char *url, int size);
/* a title as a folder's name on FAT */
void dgame_folder_name(const char *title, char *out, int size);

/* single files, by name: cover pictures (.png, .jpg, .jpeg), memory cards (.mcd, .mcr, .gme...) and overlays (.png) */
enum { DF_PICTURES, DF_CARDS, DF_OVERLAYS, DF_LISTS };
void dfiles_make(int list);
void dfiles_clear(int list);
int dfiles_save(int list, const char *path);
int dfiles_load(int list, const char *path);
int dfiles_count(int list);
const char *dfile_title(int list, int i);	/* the file's name without .png */
const char *dfile_folder(int list, int i);	/* the folder it is in; "" for the one chosen itself */
const char *dfile_id(int list, int i);
int dfile_match(int list, const char *title, const char *serial);	/* the file whose name is most like the game's; -1: none is */
void dfile_url(int list, int i, char *url, int size);

double name_likeness(const char *a, const char *b);	/* of two titles: 0 nothing in common ... 1 the same */

#ifdef __cplusplus
}
#endif
#endif
