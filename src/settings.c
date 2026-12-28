/*
 * settings.c - see settings.h. (C) Cobain Lee. License: GPL-3.0-or-later.
 */
#define _GNU_SOURCE
#include "common.h"
#include "settings.h"
#include "drive.h"
#include "drivelists.h"
#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define LINK_LEN 300
#define PREFIX "https://drive.google.com/drive/folders/"

static const char *const names[FOLDERS] = { "Games", "Memory Cards", "Covers", "Overlays" };
static const char *const keys[FOLDERS] = { "games", "cards", "covers", "overlays" };
static char link_file[400], choice_file[400];

static char main_link[LINK_LEN];	/* "" none */
static char main_name[128];		/* "" it was not read yet */
static struct folder {
	char link[LINK_LEN], name[128];	/* link "" none chosen */
	int have, number;		/* its list is there; settings.h */
} folders[FOLDERS];

/* the folders in the main one, as last read in this run */
static struct sub { char link[LINK_LEN], name[128]; } *subs;
static int nsubs, subs_read;

/* ------------------------------------------------------------------------------------------------ the two files */
static void list_file(int which, char *out, size_t n)
{
	snprintf(out, n, "%s/list-%s.txt", app_dir, keys[which]);
}

/* the list of single files of a function */
static int files_of(int which)
{
	return which == F_COVERS ? DF_PICTURES : which == F_OVERLAYS ? DF_OVERLAYS : DF_CARDS;
}

/* the list of the folder there was: gone, here and on the stick */
static void forget_list(int which)
{
	char path[450];
	list_file(which, path, sizeof(path));
	unlink(path);
	folders[which].have = 0;
	folders[which].number++;
	if (which == F_GAMES)
		dgames_clear();
	else
		dfiles_clear(files_of(which));
}

static void choose(int which, const char *link, const char *name)
{
	struct folder *f = &folders[which];
	if (strcmp(f->link, link) != 0) {
		snprintf(f->link, sizeof(f->link), "%s", link);
		forget_list(which);
		logmsg("%s folder: %s", names[which], *name ? name : "none");
	}
	snprintf(f->name, sizeof(f->name), "%s", name);
}

static void read_choices(void)
{
	FILE *f = fopen(choice_file, "r");
	char text[700], link[LINK_LEN], read_name[128] = "";
	struct folder found[FOLDERS];
	int i, same = 0;

	memset(found, 0, sizeof(found));
	while (f && fgets(text, sizeof(text), f)) {
		char *value = strchr(text, '='), *tab;
		text[strcspn(text, "\r\n")] = 0;
		if (!value)
			continue;
		*value++ = 0;
		tab = strchr(value, '\t');
		if (tab)
			*tab++ = 0;
		if (strcmp(text, "link") == 0)
			same = drive_clean_link(value, link, sizeof(link)) && main_link[0] && drive_same_folder(link, main_link);
		else if (strcmp(text, "main") == 0)
			snprintf(read_name, sizeof(read_name), "%s", value);
		for (i = 0; i < FOLDERS; i++)
			if (strcmp(text, keys[i]) == 0 && tab && drive_clean_link(value, link, sizeof(link))) {
				snprintf(found[i].link, sizeof(found[i].link), "%s", link);
				snprintf(found[i].name, sizeof(found[i].name), "%s", tab);
			}
	}
	if (f)
		fclose(f);
	if (same) {
		snprintf(main_name, sizeof(main_name), "%s", read_name);
		memcpy(folders, found, sizeof(folders));
		return;
	}
	if (f)
		logmsg("another link than before: the folders are to be chosen again");
	for (i = 0; i < FOLDERS; i++)
		forget_list(i);
}

/* the first link of folder.txt */
static void read_link(void)
{
	FILE *f = fopen(link_file, "r");
	char text[600], link[LINK_LEN];
	int more = 0;

	main_link[0] = 0;
	while (f && fgets(text, sizeof(text), f))
		if (drive_clean_link(text, link, sizeof(link))) {
			if (main_link[0])
				more++;
			else
				snprintf(main_link, sizeof(main_link), "%s", link);
		}
	if (f)
		fclose(f);
	if (more)
		logmsg("folder.txt: the App takes one link; %d after the first are not used", more);
}

static int put_in_place(FILE *out, int ok, const char *temp, const char *path)
{
	ok = !ferror(out) && ok;
	ok = fflush(out) == 0 && fsync(fileno(out)) == 0 && ok;
	ok = fclose(out) == 0 && ok;
	if (ok && rename(temp, path) == 0)
		return 1;
	unlink(temp);
	return 0;
}

/* the link in place of the one (or those) in folder.txt; the user's notes stay */
static int write_link(void)
{
	char temp[410], text[600], found[LINK_LEN];
	FILE *in = fopen(link_file, "r"), *out;
	int put = 0, last = '\n';

	snprintf(temp, sizeof(temp), "%s.new", link_file);
	out = fopen(temp, "w");
	if (!out) {
		if (in)
			fclose(in);
		return 0;
	}
	while (in && fgets(text, sizeof(text), in)) {
		if (drive_clean_link(text, found, sizeof(found))) {
			if (put++)
				continue;
			snprintf(text, sizeof(text), "%s\r\n", main_link);
		}
		fputs(text, out);
		if (text[0])
			last = text[strlen(text) - 1];
	}
	if (!put)
		fprintf(out, "%s%s\r\n", last == '\n' ? "" : "\r\n", main_link);
	if (in)
		fclose(in);
	return put_in_place(out, 1, temp, link_file);
}

static int write_choices(void)
{
	char temp[410];
	FILE *out;
	int i;

	snprintf(temp, sizeof(temp), "%s.new", choice_file);
	out = fopen(temp, "w");
	if (!out)
		return 0;
	fprintf(out, "link=%s\nmain=%s\n", main_link, main_name);
	for (i = 0; i < FOLDERS; i++)
		if (folders[i].link[0])
			fprintf(out, "%s=%s\t%s\n", keys[i], folders[i].link, folders[i].name);
	return put_in_place(out, 1, temp, choice_file);
}

static void save(int link_too)
{
	int ok = !link_too || write_link();
	if (!write_choices() || !ok) {
		logmsg("settings: %s", strerror(errno));
		tell(C_WARN, "The settings could not be written to the USB stick: they are kept until you leave");
	}
}

void settings_open(void)
{
	snprintf(link_file, sizeof(link_file), "%s/folder.txt", app_dir);
	snprintf(choice_file, sizeof(choice_file), "%s/settings.txt", app_dir);
	read_link();
	read_choices();
	logmsg("Google Drive link: %s; games: %s; memory cards: %s; covers: %s; overlays: %s", main_link[0] ? main_link : "none",
	       folders[0].name, folders[1].name, folders[2].name, folders[3].name);
}

/* ------------------------------------------------------------------------------------------------ the main folder */
/* "Memory Cards", "memory-card", "01 Memory Cards": the letters alone */
static int named_for(const char *name)
{
	static const struct { const char *word; int which; } known[] = {
		{ "games", F_GAMES }, { "game", F_GAMES }, { "covers", F_COVERS }, { "cover", F_COVERS },
		{ "overlays", F_OVERLAYS }, { "overlay", F_OVERLAYS },
		{ "memorycards", F_CARDS }, { "memorycard", F_CARDS }, { "cards", F_CARDS },
	};
	char word[40];
	unsigned i, n = 0;
	for (; *name && n < sizeof(word) - 1; name++)
		if (isalpha((unsigned char)*name))
			word[n++] = (char)tolower((unsigned char)*name);
		else if ((unsigned char)*name >= 128)
			return -1;
	word[n] = 0;
	for (i = 0; i < sizeof(known) / sizeof(known[0]); i++)
		if (strcmp(word, known[i].word) == 0)
			return known[i].which;
	return -1;
}

static const struct sub *sub_of(const char *link)
{
	int i;
	for (i = 0; i < nsubs; i++)
		if (link[0] && drive_same_folder(subs[i].link, link))
			return &subs[i];
	return NULL;
}

/*
 * the folders in the main one. Those chosen take their names of today, one that is gone is not chosen any more, and a
 * function without one gets the folder that is named for it.
 */
static int read_main(const char *link)
{
	int i, r = read_drive(link, 0);

	if (r != READ_OK)
		return r;
	free(subs);
	nsubs = drive_subfolders();
	subs = calloc((size_t)nsubs + 1, sizeof(*subs));
	if (!subs)
		exit(4);
	for (i = 0; i < nsubs; i++) {
		snprintf(subs[i].link, sizeof(subs[i].link), "%s", drive_subfolder_link(i));
		snprintf(subs[i].name, sizeof(subs[i].name), "%s", drive_subfolder_name(i));
	}
	subs_read = 1;
	if (link != main_link)
		snprintf(main_link, sizeof(main_link), "%s", link);
	snprintf(main_name, sizeof(main_name), "%s", drive_main_name());
	for (i = 0; i < FOLDERS; i++) {
		const struct sub *s = sub_of(folders[i].link);
		choose(i, s ? s->link : "", s ? s->name : "");
	}
	for (i = 0; i < nsubs; i++) {
		int which = named_for(subs[i].name);
		if (which >= 0 && !folders[which].link[0])
			choose(which, subs[i].link, subs[i].name);
	}
	logmsg("%s: %d folders", main_name, nsubs);
	return READ_OK;
}

#define NOT_SHARED "Google Drive does not show this folder: share it with \"Anyone with the link\""

/* read_main() of the link there is, and why not is told: 1 when it is read */
static int read_again(void)
{
	int r = read_main(main_link);
	if (r == READ_OK)
		save(0);
	else if (r == READ_REFUSED)
		tell(C_ERR, NOT_SHARED);
	else if (r == READ_FAILED)
		tell(C_ERR, "%s", read_why);
	return r == READ_OK;
}

static void tell_empty(void)
{
	tell(C_WARN, "There are no folders in \"%s\" - make them on Google Drive first", main_name);
}

/* ------------------------------------------------------------------------------------------------ the screen */
static int set_row;
#define ROW_H 78

static void draw_settings(void)
{
	static const char *const images[] = { "row-drive", "row-games", "row-cards", "row-covers", "row-overlays" };
	static const char *const under[] = { "", "The subfolder with your games", "The subfolder with your memory cards",
					     "The subfolder with your cover pictures", "The subfolder with your overlays" };
	char title[60];
	int i;

	draw_header();
	draw_text("Settings", 32, 64, 122, C_TEXT, 0);
	fill(48, 170, W - 96, 16 + (FOLDERS + 1) * ROW_H, C_PANEL, 255);
	for (i = 0; i <= FOLDERS; i++) {
		const int y = 178 + i * ROW_H;
		const struct folder *f = i ? &folders[i - 1] : NULL;
		const char *value = f ? f->name : main_name;
		int there = f ? f->link[0] != 0 : main_link[0] != 0;
		if (i == set_row) {
			fill(54, y, W - 108, ROW_H, C_ACCENT, 60);
			fill(54, y, 5, ROW_H, C_ACCENT, 255);
		}
		draw_image(images[i], 74, y - 3);
		snprintf(title, sizeof(title), f ? "%s folder" : "Google Drive link", f ? names[i - 1] : "");
		draw_text(title, 29, 177, y + 7, i == set_row ? 0xffffff : C_TEXT, 0);
		(i == set_row ? draw_text_slide : draw_text_fit)(i ? under[i] : there ? main_link + 8 : "The link of the main folder", 22, 177, y + 42, 620, C_DIM, 0);
		(i == set_row ? draw_text_slide : draw_text_fit)(!there ? f ? "Not chosen" : "No link" : value[0] ? value : "Not read yet", 28, W - 82, y + 23, 380,
			      there && value[0] ? C_OK : C_WARN, 2);
	}
	draw_text("Share the main folder on Google Drive with \"Anyone with the link\", then choose its subfolders here.", 22, 66, 590, C_DIM, 0);
	draw_text("On a PC the link can be pasted into Apps/" APP "/folder.txt. Who has the link can see the folder.", 22, 66, 618, C_DIM, 0);
	draw_hints(set_row == 0 && main_link[0] ? "X:Change|P:Read again|O:Back" : set_row == 0 ? "X:Type the link|O:Back" : "X:Choose|O:Back");
}

/* the link typed. A pop-up goes back to the keyboard, with what was typed */
static void change_link(void)
{
	char text[LINK_LEN], clean[LINK_LEN];

	snprintf(text, sizeof(text), "%s", main_link[0] ? main_link : PREFIX);
	while (keyboard("The link of your main Google Drive folder", text, 200, 0)) {
		int i, r, other;
		if (!drive_clean_link(text, clean, sizeof(clean))) {
			tell(C_ERR, "That is not a Google Drive folder's link");
			continue;
		}
		other = !main_link[0] || !drive_same_folder(clean, main_link);
		r = read_main(clean);
		if (r == READ_STOPPED)
			continue;
		if (r == READ_REFUSED) {
			tell(C_ERR, NOT_SHARED);
			continue;
		}
		if (r == READ_FAILED && other) {	/* no network now: what was typed is not lost */
			snprintf(main_link, sizeof(main_link), "%s", clean);
			main_name[0] = 0;
			nsubs = subs_read = 0;
			for (i = 0; i < FOLDERS; i++)
				choose(i, "", "");
		}
		save(1);
		if (r == READ_FAILED)
			tell(C_WARN, "%s The link is kept", read_why);
		else if (nsubs == 0)
			tell_empty();
		return;
	}
}

/* the folders in the main one, one of them for `which` */
static void choose_folder(int which)
{
	static const char *first[] = { "Type the link", "Back" };
	struct screen under;
	struct row *rows = NULL;
	char title[80];
	int i, k, sel = 0, button;

	if (!main_link[0]) {
		if (popup("The Google Drive link comes first", first, 2, 0) != 0)
			return;
		change_link();
		if (!subs_read || nsubs == 0 || folders[which].link[0])	/* not read, as told; or found by its name */
			return;
	}
	if (!subs_read && !read_again())
		return;
	if (nsubs == 0) {
		tell_empty();
		return;
	}
	under = screen_keep();
	snprintf(title, sizeof(title), "%s folder  -  choose one", names[which]);
	while (!quit_requested) {
		rows = realloc(rows, ((size_t)nsubs + 1) * sizeof(*rows));
		if (!rows)
			exit(4);
		memset(rows, 0, ((size_t)nsubs + 1) * sizeof(*rows));
		for (i = 0; i < nsubs; i++) {
			snprintf(rows[i].left, sizeof(rows[i].left), "%s", subs[i].name);
			rows[i].color = C_TEXT;
			for (k = FOLDERS - 1; k >= 0; k--)
				if (folders[k].link[0] && drive_same_folder(folders[k].link, subs[i].link) && (k == which || rows[i].tag_color != C_OK)) {
					snprintf(rows[i].tag, sizeof(rows[i].tag), "%s", names[k]);
					rows[i].tag_color = k == which ? C_OK : C_DIM;
					if (k == which && !ls_keep_top)
						sel = i;
				}
		}
		plain_list();
		i = list_screen(title, rows, nsubs, sel, "X:Choose|P:Read again|L:Page|R:Page|O:Back", "There are no folders in the main one", &button);
		if (i < 0)
			break;
		sel = i;
		ls_keep_top = 1;
		if (button == BN_START) {
			if (read_again())
				ls_keep_top = 0, sel = 0;
		} else if (button == BN_OK && nsubs > 0) {
			choose(which, subs[sel].link, subs[sel].name);
			screen_back(&under);
			save(0);
			free(rows);
			return;
		}
	}
	screen_back(&under);
	free(rows);
}

void screen_settings(int row)
{
	struct screen under = screen_keep();

	set_row = row;
	screen_is(draw_settings, "Settings");
	if (main_link[0] && !main_name[0])	/* pasted on a PC: not read yet */
		read_again();
	while (!quit_requested) {
		static const char *const where[] = { "Settings | link", "Settings | Games", "Settings | Memory Cards", "Settings | Covers", "Settings | Overlays" };
		int b;
		screen_is(draw_settings, where[set_row]);
		draw_settings();
		present();
		b = pump();
		if (b == BN_BACK)
			break;
		if (b == BN_UP)
			set_row = (set_row + FOLDERS) % (FOLDERS + 1);
		else if (b == BN_DOWN)
			set_row = (set_row + 1) % (FOLDERS + 1);
		else if (b == BN_OK && set_row == 0)
			change_link();
		else if (b == BN_OK)
			choose_folder(set_row - 1);
		else if (b == BN_START && set_row == 0 && main_link[0] && read_again() && nsubs == 0)
			tell_empty();
	}
	screen_back(&under);
}

/* ------------------------------------------------------------------------------------------------ for the functions */
static const char *to_settings[] = { "Open Settings", "Back" };

int folder_ready(int which)
{
	char title[100];

	/* a link from the PC, or a folder made since: the names may do */
	if (!folders[which].link[0] && main_link[0] && !subs_read)
		if (!read_again())
			return 0;
	if (folders[which].link[0])
		return 1;
	snprintf(title, sizeof(title), main_link[0] ? "The %s folder is not chosen yet" : "%s: there is no Google Drive link yet", names[which]);
	if (popup(title, to_settings, 2, 0) == 0)
		screen_settings(main_link[0] ? 1 + which : 0);
	return folders[which].link[0] && !quit_requested;	/* chosen there: on to what was wanted */
}

int list_number(int which)
{
	return folders[which].number;
}

int list_ready(int which, int again)
{
	const int list = files_of(which);
	struct folder *f = &folders[which];
	char path[450], title[200];
	int r, n;

	if (!folder_ready(which))
		return 0;
	if (f->have && !again)
		return 1;
	list_file(which, path, sizeof(path));
	r = read_drive(f->link, 1);
	if (r == READ_OK) {
		if (which == F_GAMES)
			dgames_make();
		else
			dfiles_make(list);
		n = which == F_GAMES ? dgames_count() : dfiles_count(list);
		logmsg("%s: %d in %d folders of \"%s\"", names[which], n, drive_folders_read(), drive_main_name());
		if (!(which == F_GAMES ? dgames_save(path) : dfiles_save(list, path)))
			logmsg("cannot write %s", path);
		f->have = 1;
		f->number++;
		return 1;
	}
	if (r == READ_REFUSED) {
		const int was = f->number;
		snprintf(title, sizeof(title), "The folder \"%s\" is gone or not shared", f->name);
		if (popup(title, to_settings, 2, 0) == 0) {
			screen_settings(1 + which);
			if (f->number != was && f->link[0] && !quit_requested)	/* another one chosen there */
				return list_ready(which, 1);
		}
	} else if (r == READ_FAILED) {
		tell(C_ERR, "%s", read_why);
	}
	if (f->have)
		return 0;
	/* the list of the last time will do */
	if ((which == F_GAMES ? dgames_load(path) : dfiles_load(list, path)) && (which == F_GAMES ? dgames_count() : dfiles_count(list)) > 0) {
		f->have = 1;
		f->number++;
		return 1;
	}
	return 0;
}
