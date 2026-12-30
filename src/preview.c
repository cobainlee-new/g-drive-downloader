/*
 * preview.c - see preview.h. (C) Cobain Lee. License: GPL-3.0-or-later.
 */
#define _GNU_SOURCE
#include "common.h"
#include "preview.h"
#include "coversdb.h"
#include "disc.h"
#include "drivelists.h"
#include "pictures.h"
#include "usbgames.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { P_WAIT, P_LOADING, P_DONE, P_FAILED };
#define NO_ROW INT_MIN
static const char Refused[] = "Google Drive refused it - try again later";
static struct {
	int row, state, fetch;
	Uint32 since, looked;
	pid_t pid;
	double need;		/* bytes of the image, as far as is known */
	char serial[24], why[120];
	struct shown pic;
} now = { .row = NO_ROW };

void game_target(int game, char *out, size_t n)
{
	char name[300];
	dgame_folder_name(dgame_title(game), name, sizeof(name));
	snprintf(out, n, "%s/%s", games_dir, name);
}

void game_stage(int game, char *out, size_t n)
{
	snprintf(out, n, "%s/downloads/%s", app_dir, dgame_file_id(game, 0));
}

/* ------------------------------------------------------------------------------------------------ the picture */
static void part_file(char *out, size_t n)
{
	snprintf(out, n, "%s/beginning", temp_dir);
}

static void end_fetch(void)
{
	char part[300];
	fetch_stop(now.pid);
	now.pid = 0;
	part_file(part, sizeof(part));
	unlink(part);
}

void preview_stop(void)
{
	end_fetch();
	if (now.state == P_LOADING)
		now.state = P_WAIT;
	now.since = SDL_GetTicks();
}

void preview_forget(void)
{
	preview_stop();
	drop_shown(&now.pic);
	now.row = NO_ROW;
}

/* a cover of AutoBleem's databases; -1: it has none */
static void show_cover(int cover, const char *by)
{
	char file[300];
	now.state = P_DONE;
	logmsg("%s: %s: %s%s%s", dgame_title(now.row), by, cover < 0 ? "no cover" : coversdb_title(cover), cover < 0 ? "" : ", ", coversdb_region(cover));
	if (cover < 0)
		return;
	snprintf(file, sizeof(file), "%s/preview", temp_dir);
	if (coversdb_extract(cover, file))
		show_file(file, &now.pic);
	unlink(file);
}

static void show_serial(const char *serial)
{
	snprintf(now.serial, sizeof(now.serial), "%s", serial);
	show_cover(coversdb_by_serial(serial), serial[0] ? serial : "a disc without a number");
}

/* the number out of an image or its beginning: 1 when that settles it. ("Read again" asks once more for a disc without one) */
static int read_number(int game, const char *image, int whole)
{
	char serial[24];
	const double size = file_size(image);

	if (size <= 0 || (!whole && size < now.need) || is_page(image))
		return 0;
	if (disc_serial(image, whole || size >= DISC_MOST, serial, sizeof(serial), &now.need) < 0)
		return 0;
	serial_note(dgame_file_id(game, dgame_disc_file(game)), serial);
	show_serial(serial);
	return 1;
}

/* the image where it is on the stick, finished or not */
static int on_the_stick(int game, const char *folder)
{
	char dir[720], file[1100];
	const char *name = dgame_file_name(game, dgame_disc_file(game));

	snprintf(file, sizeof(file), "%s/%s", folder, name);
	if (read_number(game, file, 1))
		return 1;
	game_stage(game, dir, sizeof(dir));
	snprintf(file, sizeof(file), "%s/%s", dir, name);
	if (read_number(game, file, 1))
		return 1;
	strncat(file, ".part", sizeof(file) - strlen(file) - 1);
	return read_number(game, file, 0);
}

/* no number to be had: the cover by the name, if there can be no doubt, else why */
static void fail(const char *why)
{
	const int cover = coversdb_by_name(dgame_title(now.row));

	logmsg("%s: no disc number: %s", dgame_title(now.row), why);
	if (cover >= 0) {
		show_cover(cover, "by its name");
		return;
	}
	now.state = P_FAILED;
	snprintf(now.why, sizeof(now.why), "%s", why);
}

static void look(int row, Uint32 waited)
{
	char path[1200], folder[720], part[300], url[700];
	const char *serial;
	int disc;

	if (row < 0) {
		const char *gaadata = getenv("AB_GAADATA");	/* (a test's) */
		snprintf(folder, sizeof(folder), "%s/console-covers", app_dir);
		if (console_shown(-1 - row, gaadata ? gaadata : "/gaadata", folder, path, sizeof(path), now.serial, sizeof(now.serial)) && path[0])
			show_file(path, &now.pic);
		now.state = P_DONE;
		return;
	}
	game_target(row, folder, sizeof(folder));
	if (folder_shown(folder, path, sizeof(path), now.serial, sizeof(now.serial))) {
		if (path[0])
			show_file(path, &now.pic);
		now.state = P_DONE;
		return;
	}
	disc = dgame_disc_file(row);
	if (disc < 0) {
		show_cover(coversdb_by_name(dgame_title(row)), "by its name");
		return;
	}
	serial = serial_of(dgame_file_id(row, disc));
	if (serial) {
		show_serial(serial);
		return;
	}
	if (on_the_stick(row, folder) || !now.fetch)
		return;
	if (serial_refused(dgame_file_id(row, disc))) {
		fail(Refused);
		return;
	}
	if (waited < 400)
		return;
	part_file(part, sizeof(part));
	unlink(part);
	dgame_url(row, disc, 1, url, sizeof(url));
	now.pid = fetch_beginning(url, part, DISC_MOST);
	now.state = P_LOADING;
}

static void fetched(void)
{
	char part[300];
	int code = fetch_done(now.pid);

	part_file(part, sizeof(part));
	if (code == -1) {
		if (read_number(now.row, part, 0))	/* so much is enough */
			end_fetch();
		return;
	}
	now.pid = 0;
	if (is_page(part)) {
		serial_refuse(dgame_file_id(now.row, dgame_disc_file(now.row)));
		fail(Refused);
	} else if (!read_number(now.row, part, code == 0))
		fail(fetch_error(code));
	end_fetch();
}

void preview_step(int row, int fetch)
{
	const Uint32 ticks = SDL_GetTicks();

	/* what could not be fetched comes with the download, and the other way round */
	if (row != now.row || (now.state == P_FAILED && fetch != now.fetch)) {
		preview_forget();
		now.row = row;
		now.state = P_WAIT;
		now.since = ticks;
		now.looked = 0;
		now.need = 0;
		now.serial[0] = now.why[0] = 0;
	}
	now.fetch = fetch;
	if (now.state == P_LOADING) {
		fetched();
	} else if (now.state == P_WAIT && ticks - now.since >= 150 && ticks - now.looked >= 200) {	/* the cursor stays */
		now.looked = ticks;
		look(row, ticks - now.since);
	}
}

/* ------------------------------------------------------------------------------------------------ the panel */
void preview_nothing(void)
{
	draw_cover_side(NULL, "", "", "");
}

void preview_draw(int row)
{
	static const char *dots[] = { "Loading", "Loading.", "Loading..", "Loading..." };
	const int same = row == now.row;
	const char *without = "";
	char under[120] = "";

	if (row >= 0) {
		const int discs = dgame_discs(row);
		snprintf(under, sizeof(under), "%s", dgame_kind(row));
		if (discs > 1)
			snprintf(under + strlen(under), sizeof(under) - strlen(under), ", %d discs", discs);
	}
	if (same && now.serial[0])
		snprintf(under + strlen(under), sizeof(under) - strlen(under), "%s%s", under[0] ? "  -  " : "", now.serial);
	if (same && (now.state == P_LOADING || (now.state == P_WAIT && !now.fetch)))
		without = dots[SDL_GetTicks() / 400 % 4];
	else if (same && now.state != P_WAIT)
		without = now.state == P_FAILED ? now.why : "No cover";
	draw_cover_side(same ? &now.pic : NULL, without, row >= 0 ? dgame_title(row) : console_title(-1 - row), under);
}

/* ------------------------------------------------------------------------------------------------ open, close */
void preview_open(void)
{
	static int known;
	char file[500];

	pictures_open(SHAPE_COVER, NULL);
	base_covers(0);
	if (!known) {
		known = 1;
		snprintf(file, sizeof(file), "%s/disc-numbers.txt", app_dir);
		serials_load(file);
	}
}

void preview_close(void)
{
	preview_forget();
	pictures_close();
	if (!serials_save())
		logmsg("cannot write disc-numbers.txt");
}

void preview_read_again(void)
{
	preview_forget();
	serials_clear();
}
