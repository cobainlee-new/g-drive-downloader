/*
 * usbgames.h - the PlayStation games on the USB stick and their cover files. (C) Cobain Lee.
 *
 * What AutoBleem 2 does (its game_scanner.cpp, filesystem.cpp findGameCover, carousel_game.cpp): a folder of Games/ with
 * a Game.ini is a scanned game; its cover is the first there is of <disc>.png, <disc>.jpg, <disc>.jpeg in that folder,
 * <disc> being the first name of Game.ini's "discs" ("Game.chd.png" for a .chd). There is no setting for it: the file's
 * name is the setting, and it goes before a RetroArch thumbnail.
 *   The console's own 20 games are in /gaadata/<number>/, which is never written: a cover for one of them is a PNG in this
 * App's folder console-covers, and console-covers.sh lays it over the one in /gaadata.
 */
#ifndef USBGAMES_H
#define USBGAMES_H

#ifdef __cplusplus
extern "C" {
#endif

int games_read(const char *games_dir);		/* how many; sorted by title */
int games_add_console(const char *root, const char *gaadata, const char *covers_dir);	/* theirs after them; how many then */
int games_count(void);
/* one alone, by its folder, or by console_title()'s number: 1, the picture AutoBleem shows for it ("": none) and its number;
   0: not scanned yet, or no such folder. Nothing of the above is needed */
int folder_shown(const char *folder, char *path, int size, char *serial, int serial_size);
int console_shown(int i, const char *gaadata, const char *covers_dir, char *path, int size, char *serial, int serial_size);
/* only the titles of the console's own games, by name, read the first time: how many. Nothing of the above is needed */
int console_titles(const char *root);
const char *console_title(int i);
int games_unscanned(void);			/* folders with a Game.ini that names no disc */
const char *game_title(int i);
const char *game_folder(int i);
int game_console(int i);			/* one of the console's own: its number, 1 and up; 0 for a game of the stick */
const char *game_serial(int i);			/* "SLUS-00594", "" when AutoBleem found none */
int game_cover(int i, char *path, int size);	/* the cover file in its folder: 1, or 0 when it has none (its own, a console's) */
/* what AutoBleem shows: that file, else the RetroArch thumbnail its scan noted in Game.ini (Cached_cover_path), or the console's */
int game_shown(int i, char *path, int size);
/*
 * "no cover": deleting the file is not enough - AutoBleem then shows its RetroArch thumbnail, and its scan puts one there
 * again. So the game gets `picture`, a PNG, as its cover file, with a remark in it that this App knows it by.
 */
int game_set_no_cover(int i, const char *picture);	/* 1; 0 and errno (ENOENT, EINVAL: the picture) */
int game_no_cover(int i);			/* 1: it was chosen for the game */
/* the picture put there as the game's cover, and any other cover file of the game removed: 1; 0 and errno. A game of the
   console takes a PNG only */
int game_set_cover(int i, const char *picture, int kind);

/* the game's cover file (or files) deleted, no other picture in its folder: 1; 0 and errno (ENOENT: it has none) */
int game_delete_cover(int i);

/*
 * the game's overlay, a PNG that pcsx-reframed draws over the game: <the game's folder>.png in `dir`, the stick's folder
 * Overlays. Not in the game's own folder: AutoBleem would take it for a cover. Two games with folders of one name
 * have one overlay, as they have one save state folder in AutoBleem. A game of the console: its title in plain letters.
 */
int game_overlay(int i, const char *dir, char *path, int size);		/* 1, or 0 when it has none; path is set in both cases */
int game_set_overlay(int i, const char *dir, const char *picture);	/* 1; 0 and errno. dir is made when it is not there */
int game_delete_overlay(int i, const char *dir);			/* 1; 0 and errno (ENOENT: it has none) */
/*
 * the emulator told to show it (1) or not (0), from the next start of the game on: 1; 0 and errno. A game whose settings
 * were saved in the emulator has them changed there; every other setting of the game stays as it is
 */
int game_use_overlay(int i, int on);

/*
 * The title AutoBleem shows, by the game's folder; games_read() is not needed. Only a game it has scanned has one, which is
 * a Game.ini with the discs in it.
 */
int folder_title(const char *folder, char *title, int size);	/* 1; 0: not scanned yet, or no such folder */
/*
 * Another title for it, written where Rename in AutoBleem's game options writes it: in Game.ini, and in AutoBleem's list of
 * games, System/Databases/regional.db (root: the stick). Nothing else in them changes, and no scan is needed.
 * 1; 2: only in Game.ini - Re-scan games in AutoBleem takes it from there; 0 and errno (ENOENT: not scanned, EINVAL: no name)
 */
int folder_rename(const char *root, const char *folder, const char *title);

enum { PICTURE_NONE, PICTURE_PNG, PICTURE_JPEG };
/* what a file really is, by its first bytes, and its size in pixels (0 x 0: not found in it) */
int picture_kind(const char *path, int *w, int *h);

#ifdef __cplusplus
}
#endif
#endif
