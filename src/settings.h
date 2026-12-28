/*
 * settings.h - the one Google Drive link of the App and the folders in it: which has the games, which the covers, which
 * the overlays, which the memory cards. (C) Cobain Lee. License: GPL-3.0-or-later.
 *
 * This is the only place where a link or a folder is chosen; the functions only ask for theirs.
 *   folder.txt     the link; it can be written on a PC too. Lines that are no link are the user's notes. Only the first
 *                  link counts
 *   settings.txt   the folders chosen, for that link: with another one in folder.txt they are forgotten
 */
#ifndef SETTINGS_H
#define SETTINGS_H

enum { F_GAMES, F_CARDS, F_COVERS, F_OVERLAYS, FOLDERS };

void settings_open(void);
void screen_settings(int row);		/* row: where the cursor stands, 0 the link, 1 + F_... a folder */

/*
 * the list of a function (drivelists.h), read from its folder when it is wanted for the first time, or `again`.
 * 1: it is there (again: it is new); 0: not - the user knows why, and goes back to where they were. A folder that is
 * missing can be chosen in Settings on the way: then it goes on with that one.
 */
int list_ready(int which, int again);
int list_number(int which);		/* another one each time the list is a new one */
int folder_ready(int which);		/* the first half of it: a folder is chosen, before or now in Settings */
#endif
