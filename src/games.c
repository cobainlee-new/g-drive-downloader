/*
 * games.c - Games: those of the Google Drive folder, picked with the pad, downloaded and put into Games/ for AutoBleem's scan.
 *   - a game is downloaded into the App's downloads/ folder and only moved into Games/, whole, once all of it is there
 *   - the console's own games are in the list too, only to be seen: they are there already
 *   - a .zip, .7z or .rar goes there packed: AutoBleem's unzip processor unpacks it at the scan
 * (C) Cobain Lee. License: GPL-3.0-or-later.
 */
#define _GNU_SOURCE
#include "common.h"
#include "functions.h"
#include "settings.h"
#include "drive.h"
#include "drivelists.h"
#include "usbgames.h"
#include "pictures.h"
#include "preview.h"
#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/statvfs.h>

static char work_dir[400];
/* the groups of the list, in this order, each by title: begun and not finished, not downloaded, in Games, the console's own */
enum { G_BEGUN, G_DRIVE, G_THERE, G_CONSOLE };
static char *marked, *group;	/* by game of Google Drive */

static double free_space(const char *path)
{
	struct statvfs64 v;
	return statvfs64(path, &v) == 0 ? (double)v.f_bavail * v.f_frsize : -1;
}

/* a folder of downloads/ and the files in it (it has no folders) */
static void remove_stage(const char *dir)
{
	DIR *d = opendir(dir);
	struct dirent *e;
	char p[900];
	while (d && (e = readdir(d)) != NULL)
		if (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0) {
			snprintf(p, sizeof(p), "%s/%s", dir, e->d_name);
			unlink(p);
		}
	if (d)
		closedir(d);
	rmdir(dir);
}

/* ------------------------------------------------------------------------------------------------ a download */
static struct {
	char title[300], file[300], state[80];
	int row;			/* the game of Google Drive */
	int game, games, disc, files;	/* "game 1 of 3", "file 1 of 2" */
	char part[1000];
	double done, total;		/* of the file; total 0 = not known */
	double speed, mark_done;
	Uint32 mark_at;
	int running;
	Uint32 log_from, log_at;	/* for the speed in last-run.txt: since when, and the last line */
	double log_first, log_done;
} dl;

static const char *speed_text(double bytes, Uint32 ms, char *out, size_t n)
{
	double s = ms > 0 ? bytes * 1000 / ms : 0;
	if (s >= MB)
		snprintf(out, n, "%.2f MB/s", s / MB);
	else
		snprintf(out, n, "%.0f KB/s", s / 1024);
	return out;
}

static void size_text(double bytes, char *out, size_t n)
{
	if (bytes >= 1000 * MB)
		snprintf(out, n, "%.2f GB", bytes / (1024 * MB));
	else
		snprintf(out, n, "%.1f MB", bytes / MB);
}

static void update_progress(void)
{
	Uint32 now = SDL_GetTicks();
	double size;
	if (!dl.running || now - dl.mark_at < 1000)
		return;
	size = file_size(dl.part);
	dl.done = size > 0 ? size : 0;
	if (dl.mark_done >= 0 && dl.done >= dl.mark_done) {
		double s = (dl.done - dl.mark_done) * 1000.0 / (now - dl.mark_at);
		dl.speed = dl.speed > 0 ? dl.speed * 0.7 + s * 0.3 : s;
	}
	dl.mark_done = dl.done;
	dl.mark_at = now;
	/* a line every 10 s, after five minutes one a minute */
	if (now - dl.log_at >= (now - dl.log_from < 300000 ? 10000u : 60000u)) {
		char s[40];
		logmsg("  %.1f MB, now %s", dl.done / MB, speed_text(dl.done - dl.log_done, now - dl.log_at, s, sizeof(s)));
		dl.log_done = dl.done;
		dl.log_at = now;
	}
}

/* the end of a try: all it brought, and how fast that was. Nothing about the small page Google asks its question on */
static void log_speed(void)
{
	Uint32 ms = SDL_GetTicks() - dl.log_from;
	double got = file_size(dl.part) - dl.log_first;
	char s[40];
	if (got >= 65536 || ms >= 10000)
		logmsg("  %s: %.1f MB in %.0f s, %s", dl.file, got > 0 ? got / MB : 0, ms / 1000.0, speed_text(got > 0 ? got : 0, ms, s, sizeof(s)));
}

static void draw_download(void)
{
	char a[40], b[40], text[360];
	const int x = 80, w = SIDE_X - 16 - 32 - x, bar = 402;
	Uint32 now = SDL_GetTicks();

	update_progress();
	draw_header();
	if (dl.games > 1)
		snprintf(text, sizeof(text), "Downloading  -  game %d of %d", dl.game, dl.games);
	else
		snprintf(text, sizeof(text), "Downloading");
	draw_text(text, 32, 64, 122, C_TEXT, 0);
	fill(48, 170, SIDE_X - 16 - 48, LS_VISIBLE * 52 + 12, C_PANEL, 255);
	preview_draw(dl.row);		/* where it is beside the list */
	draw_text_slide(dl.title, 38, x, 276, w, C_TEXT, 0);
	if (dl.files > 1)
		snprintf(text, sizeof(text), "File %d of %d:  %s", dl.disc, dl.files, dl.file);
	else
		snprintf(text, sizeof(text), "%s", dl.file);
	draw_text_slide(text, 24, x, 340, w, C_DIM, 0);
	fill(x, bar, w, 26, 0xffffff, 25);
	if (dl.total > 0) {
		double f = dl.done / dl.total;
		fill(x, bar, (int)(w * (f > 1 ? 1 : f)), 26, C_ACCENT, 255);
	} else if (dl.running && dl.done > 0) {		/* no size known: a light going round */
		int at = (int)(now / 3 % (Uint32)(w - 160));
		fill(x + at, bar, 160, 26, C_ACCENT, 255);
	}
	size_text(dl.done, a, sizeof(a));
	if (dl.total > 0) {
		double f = dl.done * 100 / dl.total;
		size_text(dl.total, b, sizeof(b));
		snprintf(text, sizeof(text), "%s of about %s   (%d%%)", a, b, (int)(f > 99 ? 99 : f));
	} else {
		snprintf(text, sizeof(text), "%s", dl.done > 0 ? a : "");
	}
	draw_text(text, 28, x, 444, C_TEXT, 0);
	if (dl.state[0]) {
		draw_text(dl.state, 28, x, 516, C_WARN, 0);
	} else if (dl.speed > 1) {
		int left = dl.total > dl.done ? (int)((dl.total - dl.done) / dl.speed) : -1;
		if (dl.speed >= MB)
			snprintf(a, sizeof(a), "%.1f MB/s", dl.speed / MB);
		else
			snprintf(a, sizeof(a), "%.0f KB/s", dl.speed / 1024);
		if (left >= 60)
			snprintf(text, sizeof(text), "%s   -   about %d min left", a, (left + 59) / 60);
		else if (left >= 0)
			snprintf(text, sizeof(text), "%s   -   less than a minute left", a);
		else
			snprintf(text, sizeof(text), "%s", a);
		draw_text(text, 28, x, 516, C_DIM, 0);
	}
	draw_hints("O:Stop");
}

enum { D_OK, D_FAILED, D_OFFLINE, D_STOPPED };

/* one frame of a download: 0 goes on, 1 stop and keep, 2 stop and delete */
static int download_frame(void)
{
	static const char *choices[] = { "Keep downloading", "Stop - continue from here another time",
					 "Stop and delete what arrived" };
	preview_step(dl.row, 0);	/* the number of the disc comes with the game itself */
	draw_download();
	present();
	ui_busy();
	if (pump() == BN_BACK) {
		int c = popup("Stop the download?", choices, 3, 0);
		if (c > 0)
			return c;
	}
	return quit_requested ? 1 : 0;
}

/* one file into `target`. Continues what is there; waits when the network drops; says no to a web page */
static int download_file(int game, int file, const char *target, char *why, size_t why_n, int *stop)
{
	char url[700], size_file[1000], text[40];
	int confirmed, quiet_tries = 0;
	FILE *f;

	snprintf(dl.part, sizeof(dl.part), "%s.part", target);
	snprintf(size_file, sizeof(size_file), "%s.size", target);
	dl.total = 0;
	if (read_line_file(size_file, text, sizeof(text)))
		dl.total = atof(text);
	for (;;) {
		double before = file_size(dl.part), named = 0, room;
		pid_t pid;
		int code, answer;

		if (before > 0 && before < 65536 && drive_answer(dl.part, &named) != 0) {
			unlink(dl.part);	/* half a web page is no beginning of a file */
			before = -1;
		}
		confirmed = before > 0 || dl.total > 0;
		if (before < 0)
			before = 0;
		dgame_url(game, file, confirmed, url, sizeof(url));
		dl.done = before;
		dl.speed = 0;
		dl.mark_done = before;
		dl.mark_at = SDL_GetTicks();
		dl.state[0] = 0;
		dl.log_from = dl.log_at = dl.mark_at;
		dl.log_first = dl.log_done = before;
		dl.running = 1;
		pid = fetch_start(url, dl.part, 1);
		while ((code = fetch_done(pid)) == -1)
			if ((*stop = download_frame()) != 0) {
				fetch_stop(pid);
				dl.running = 0;
				log_speed();
				return D_STOPPED;
			}
		dl.running = 0;
		log_speed();
		if (code == 0) {
			answer = drive_answer(dl.part, &named);
			if (answer == 0) {
				unlink(size_file);
				if (rename(dl.part, target) == 0)
					return D_OK;
				snprintf(why, why_n, "%s", fetch_error(5));
				return D_FAILED;
			}
			unlink(dl.part);
			if (answer == 1 && !confirmed && named > 0) {
				/* "too large to scan for viruses": it says how large, and is asked again */
				dl.total = named;
				room = free_space(work_dir);
				if (room >= 0 && room < named * (dgame_packed(game) ? 2.2 : 1.02) + 16 * MB) {
					snprintf(why, why_n, "Not enough space on the USB stick (about %.0f MB needed)",
						 named * (dgame_packed(game) ? 2.2 : 1.02) / MB + 16);
					return D_FAILED;
				}
				if ((f = fopen(size_file, "w")) != NULL) {
					fprintf(f, "%.0f\n", named);
					fclose(f);
				}
				continue;
			}
			unlink(size_file);
			snprintf(why, why_n, "Google Drive refused it - its daily limit for the file? Try later");
			return D_FAILED;
		}
		logmsg("%s: abfetch %d", dl.file, code);
		/* whatever went wrong, what arrived stays: the next time it goes on from there */
		if (code != 2 && code != 3 && code != 6) {
			snprintf(why, why_n, "%s", fetch_error(code));
			return D_FAILED;
		}
		/* the network (3: cut while the secure connection was made): once more after 5 s, for two minutes or so without a byte */
		quiet_tries = file_size(dl.part) > before ? 0 : quiet_tries + 1;
		if (quiet_tries >= 12) {
			snprintf(why, why_n, "%s", fetch_error(code));
			return D_OFFLINE;
		}
		snprintf(dl.state, sizeof(dl.state), "Waiting for the network...");
		{
			Uint32 until = SDL_GetTicks() + 5000;
			while ((Sint32)(SDL_GetTicks() - until) < 0)
				if ((*stop = download_frame()) != 0)
					return D_STOPPED;
		}
	}
}

static int has_ext(const char *name, const char *ext)
{
	const char *dot = strrchr(name, '.');
	return dot && strcasecmp(dot, ext) == 0;
}

/* what there is of a game not finished: the bytes in its folder of downloads/, but no web page and no note of a size */
static double arrived(const char *stage)
{
	DIR *d = opendir(stage);
	struct dirent *e;
	char p[900];
	double all = 0, size, named;
	while (d && (e = readdir(d)) != NULL) {
		if (e->d_name[0] == '.' || has_ext(e->d_name, ".size"))
			continue;
		snprintf(p, sizeof(p), "%s/%s", stage, e->d_name);
		size = file_size(p);
		if (size > 0 && !(size < 65536 && has_ext(e->d_name, ".part") && drive_answer(p, &named) != 0))
			all += size;
	}
	if (d)
		closedir(d);
	return all;
}

/*
 * A disc that is one bare .bin or .img gets the .cue AutoBleem needs (one data track). For a single disc its scan would
 * write one, but it takes the bare images of several discs for the tracks of one. Tracks without their .cue are left:
 * there is nothing true to write.
 */
static void write_cues(int game, const char *stage)
{
	char path[1000];
	int i, j, n = dgame_files(game);

	for (i = 0; i < n; i++) {
		const char *name = dgame_file_name(game, i);
		int alone = has_ext(name, ".bin") || has_ext(name, ".img");
		FILE *f;
		for (j = 0; alone && j < n; j++) {
			const char *other = dgame_file_name(game, j);
			if (j != i && dgame_file_disc(game, j) == dgame_file_disc(game, i) &&
			    (has_ext(other, ".cue") || has_ext(other, ".bin") || has_ext(other, ".img")))
				alone = 0;
		}
		if (!alone)
			continue;
		snprintf(path, sizeof(path), "%s/%.*s.cue", stage, (int)(strrchr(name, '.') - name), name);
		if ((f = fopen(path, "w")) != NULL) {
			fprintf(f, "FILE \"%s\" BINARY\n  TRACK 01 MODE2/2352\n    INDEX 01 00:00:00\n", name);
			fclose(f);
		}
	}
}

/* files named alike in two discs' folders were renamed "Disc N - name" (drivelists.h): their .cue files say so too */
static int mend_cues(int game, const char *stage)
{
	char path[1000], temp[1010], line[1200], prefix[24], wanted[400];
	int i, j, n = dgame_files(game);

	for (i = 0; i < n; i++) {
		const char *name = dgame_file_name(game, i);
		FILE *in, *out;
		int mended = 0, ok;
		snprintf(prefix, sizeof(prefix), "Disc %d - ", dgame_file_disc(game, i));
		if (!has_ext(name, ".cue") || strncmp(name, prefix, strlen(prefix)) != 0)
			continue;
		snprintf(path, sizeof(path), "%s/%s", stage, name);
		snprintf(temp, sizeof(temp), "%s.new", path);
		in = fopen(path, "rb");
		out = in ? fopen(temp, "wb") : NULL;
		if (!out) {
			if (in)
				fclose(in);
			return 0;
		}
		while (fgets(line, sizeof(line), in)) {
			char *open = strchr(line, '"'), *close = open ? strchr(open + 1, '"') : NULL;
			char *word = line + strspn(line, " \t\xEF\xBB\xBF");
			const char *now = NULL;
			if (close && strncasecmp(word, "FILE", 4) == 0) {
				snprintf(wanted, sizeof(wanted), "%s%.*s", prefix, (int)(close - open - 1), open + 1);
				for (j = 0; j < n; j++)
					if (strcasecmp(dgame_file_name(game, j), wanted) == 0)
						now = dgame_file_name(game, j);
			}
			if (now) {
				fprintf(out, "%.*s\"%s%s", (int)(open - line), line, now, close);
				mended = 1;
			} else {
				fputs(line, out);
			}
		}
		ok = !ferror(in) && !ferror(out);
		fclose(in);
		ok = fclose(out) == 0 && ok;
		if (!ok || !mended)
			unlink(temp);
		else
			ok = rename(temp, path) == 0;
		if (!ok)
			return 0;
	}
	return 1;
}

/* a whole game: its files into downloads/<id>/, then that folder moved to Games/<title>/ */
static int download_game(int game, int number, int of, char *why, size_t why_n)
{
	char stage[600], target[960], dest[720];
	int i, n = dgame_files(game), result = D_OK, stop = 0;

	memset(&dl, 0, sizeof(dl));
	snprintf(dl.title, sizeof(dl.title), "%s", dgame_title(game));
	dl.row = game;
	dl.game = number;
	dl.games = of;
	dl.files = n;
	game_stage(game, stage, sizeof(stage));
	mkdir(work_dir, 0755);
	mkdir(stage, 0755);
	logmsg("downloading %s (%d files)", dl.title, n);
	screen_is(draw_download, "downloading");
	for (i = 0; i < n && result == D_OK; i++) {
		snprintf(dl.file, sizeof(dl.file), "%s", dgame_file_name(game, i));
		dl.disc = i + 1;
		dl.done = dl.total = 0;
		snprintf(target, sizeof(target), "%s/%s", stage, dgame_file_name(game, i));
		if (file_size(target) > 0)
			continue;	/* finished another time */
		result = download_file(game, i, target, why, why_n, &stop);
	}
	if (result != D_OK) {
		logmsg("%s: %s", dl.title, result == D_STOPPED ? "stopped" : why);
		if (stop == 2 || arrived(stage) == 0)
			remove_stage(stage);
		return result;
	}
	if (!mend_cues(game, stage)) {
		snprintf(why, why_n, "%s", fetch_error(5));
		return D_FAILED;
	}
	write_cues(game, stage);
	snprintf(dl.state, sizeof(dl.state), "Writing to the USB stick...");
	draw_download();
	present();
	sync();
	game_target(game, dest, sizeof(dest));
	mkdir(games_dir, 0755);
	if (rename(stage, dest) != 0) {
		logmsg("cannot move %s to %s: %s", stage, dest, strerror(errno));
		snprintf(why, why_n, "It cannot be moved to the Games folder");
		return D_FAILED;
	}
	sync();
	logmsg("%s: in %s", dl.title, dest);
	return D_OK;
}

static void make_rows(int *sel);

/* the marked games (or the one chosen), one after the other; then what came of it is told over the list. The row the list
 * stands on then: that of the same game, in the group it is in now */
static int download_games(int chosen)
{
	struct screen under = screen_keep();
	char why[200] = "", failed[200] = "", dest[720];
	int i, of = 0, number = 0, ok = 0, bad = 0, packed = 0, single, last = D_OK;
	int n = dgames_count();

	for (i = 0; i < n; i++)
		of += marked[i];
	single = of == 0;
	if (single)
		marked[chosen] = 1, of = 1;
	for (i = 0; i < n; i++)
		packed |= marked[i] && dgame_packed(i);
	if (packed) {
		snprintf(dest, sizeof(dest), "%s/System/Processors/unzip", root_dir);
		if (!is_dir(dest) && !confirm("AutoBleem's unzip processor is missing: archives stay packed. Go on?")) {
			if (single)
				marked[chosen] = 0;
			return ls_sel;
		}
	}
	for (i = 0; i < n && last != D_STOPPED && last != D_OFFLINE && !quit_requested; i++) {
		if (!marked[i])
			continue;
		number++;
		last = download_game(i, number, of, why, sizeof(why));
		if (last == D_OK)
			ok++, marked[i] = 0;
		else if (last != D_STOPPED) {
			if (bad++ == 0)
				snprintf(failed, sizeof(failed), "%s", why);
		}
	}
	if (single)
		marked[chosen] = 0;
	screen_back(&under);
	make_rows(&ls_sel);
	if (ls_sel < ls_top || ls_sel >= ls_top + LS_VISIBLE) {
		ls_top = ls_sel - LS_VISIBLE / 2;
		if (ls_top > ls_n - LS_VISIBLE)
			ls_top = ls_n - LS_VISIBLE;
		if (ls_top < 0)
			ls_top = 0;
	}
	if (bad == 0 && ok == 0)
		;		/* stopped: the user knows */
	else if (bad == 0)
		tell(C_OK, ok == 1 ? "Downloaded - it shows in AutoBleem after you leave the App"
				   : "%d games downloaded - they show in AutoBleem after you leave the App", ok);
	else if (ok == 0)
		tell(C_ERR, "%s", failed);
	else
		tell(C_WARN, "%d downloaded, %d not: %s", ok, bad, failed);
	return ls_sel;
}

/* ------------------------------------------------------------------------------------------------ the list */
/* the buttons, only those that do something on the row: a game that is there already is not downloaded or marked, and
 * Triangle needs one that can be renamed. "Read again" is on Start, as everywhere */
static const char hints[] = "X:Download|S:Mark|P:Read again|L:Page|R:Page|2:Letter|O:Back",
	hints_marked[] = "X:Download the marked|S:Mark|E:Unmark all|P:Read again|L:Page|R:Page|O:Back",
	hints_there[] = "P:Read again|L:Page|R:Page|2:Letter|O:Back",
	hints_there_marked[] = "X:Download the marked|E:Unmark all|P:Read again|L:Page|R:Page|O:Back",
	hints_rename[] = "T:Rename|P:Read again|L:Page|R:Page|2:Letter|O:Back",
	hints_rename_marked[] = "X:Download the marked|T:Rename|E:Unmark all|P:Read again|L:Page|R:Page|O:Back";

static struct row *rows;
static int *row_game, nrows;	/* by row: the game of Google Drive, or -1 - the console's (console_title) */

static void find_groups(void)
{
	DIR *d = opendir(work_dir);
	struct dirent *e;
	char path[900];
	int i, n = dgames_count();

	for (i = 0; i < n; i++) {
		game_target(i, path, sizeof(path));
		group[i] = is_dir(path) ? G_THERE : G_DRIVE;
	}
	while (d && (e = readdir(d)) != NULL)
		for (i = 0; i < n && e->d_name[0] != '.'; i++)
			if (group[i] == G_DRIVE && strcmp(dgame_file_id(i, 0), e->d_name) == 0) {
				snprintf(path, sizeof(path), "%s/%s", work_dir, e->d_name);
				if (arrived(path) > 0)
					group[i] = G_BEGUN;
			}
	if (d)
		closedir(d);
}

/* the rows as things are now; *sel stays on its game, wherever that is now */
static void make_rows(int *sel)
{
	int at, i, g, marks = 0, n = dgames_count(), had = nrows > 0, game = had ? row_game[*sel] : 0;

	for (i = 0; i < n; i++)
		marks += marked[i];
	find_groups();
	nrows = 0;
	for (g = G_BEGUN; g < G_CONSOLE; g++)
		for (i = 0; i < n; i++)		/* (both lists are by title already) */
			if (group[i] == g)
				row_game[nrows++] = i;
	for (i = 0; i < console_titles(root_dir); i++)
		row_game[nrows++] = -1 - i;
	for (at = 0; had && at < nrows; at++)
		if (row_game[at] == game)
			*sel = at;
	for (at = 0; at < nrows; at++) {
		char dest[720], now[300];
		struct row *r = &rows[at];
		i = row_game[at];
		memset(r, 0, sizeof(*r));
		r->columns = COLUMNS;
		r->group = i < 0 ? G_CONSOLE : group[i];
		if (i < 0) {
			snprintf(r->left, sizeof(r->left), "%s", console_title(-1 - i));
			snprintf(r->place, sizeof(r->place), "Console");
			snprintf(r->tag, sizeof(r->tag), "Built-in");
			r->tag_color = C_OK;
			r->color = C_DIM;
			r->hints = marks ? hints_there_marked : hints_there;
			continue;
		}
		snprintf(r->left, sizeof(r->left), "%s", dgame_title(i));
		game_target(i, dest, sizeof(dest));
		r->color = C_TEXT;
		if (group[i] == G_THERE) {
			snprintf(r->place, sizeof(r->place), "USB");
			snprintf(r->tag, sizeof(r->tag), "In Games");
			r->tag_color = C_OK;
			r->color = C_DIM;
			marked[i] = 0;
			if (folder_title(dest, now, sizeof(now)))	/* AutoBleem has scanned it */
				r->hints = marks ? hints_rename_marked : hints_rename;
			else
				r->hints = marks ? hints_there_marked : hints_there;
		} else if (marked[i]) {
			snprintf(r->tag, sizeof(r->tag), "Marked");
			r->tag_color = C_ACCENT;
		} else if (group[i] == G_BEGUN) {	/* stopped or failed: it goes on from there */
			snprintf(r->tag, sizeof(r->tag), "Unfinished");
			r->tag_color = C_WARN;
		} else {	/* only on Google Drive: it has no place yet */
			snprintf(r->tag, sizeof(r->tag), "Not downloaded");
			r->tag_color = C_DIM;
		}
	}
}

/* the title AutoBleem shows for a game, typed: the keyboard opens with its name on Google Drive */
static void rename_game(int game)
{
	char dest[720], now[300], title[400], name[160];
	size_t l;
	int done, why;

	game_target(game, dest, sizeof(dest));
	if (!folder_title(dest, now, sizeof(now)))
		return;
	snprintf(name, sizeof(name), "%s", dgame_title(game));
	l = strlen(name);
	if (l < strlen(dgame_title(game))) {	/* cut: not in the middle of a letter */
		while (l > 0 && (dgame_title(game)[l] & 0xc0) == 0x80)
			l--;
		name[l] = 0;
	}
	snprintf(title, sizeof(title), "New name for %s", now);
	for (;;) {
		if (!keyboard(title, name, sizeof(name) - 1, 0))
			return;
		if (strcmp(name, now) == 0) {
			tell(C_DIM, "It has that name already");
			return;
		}
		done = folder_rename(root_dir, dest, name);
		why = errno;
		if (done || why != EINVAL)
			break;
		tell(C_WARN, "A name needs a letter or a number");	/* and the keyboard again, with what was typed */
	}
	logmsg("%s: \"%s\" is now \"%s\": %s", dest, now, name, done == 1 ? "ok" : done ? "not in AutoBleem's list" : strerror(why));
	if (done == 1)
		tell(C_OK, "Renamed - AutoBleem shows it when you leave the App");
	else if (done)
		tell(C_WARN, "Renamed - now choose Re-scan games in AutoBleem's menu");
	else
		tell(C_ERR, "The name could not be written: %s", strerror(why));
}

/* after a list was read or loaded: room for its games and the console's; make_rows() fills it */
static void new_list(void)
{
	int n = dgames_count(), own = console_titles(root_dir);

	free(rows);
	free(row_game);
	free(marked);
	free(group);
	rows = calloc((size_t)(n + own) + 1, sizeof(*rows));
	row_game = calloc((size_t)(n + own) + 1, sizeof(*row_game));
	marked = calloc((size_t)n + 1, 1);
	group = calloc((size_t)n + 1, 1);
	if (!rows || !row_game || !marked || !group)
		exit(4);
	nrows = 0;
}

/* the cover of the game the list stands on (preview.h) */
static void tick_games(void)
{
	if (ls_n > 0)
		preview_step(row_game[ls_sel], 1);
}

static void side_games(void)
{
	if (ls_n > 0)
		preview_draw(row_game[ls_sel]);
	else
		preview_nothing();
}

void screen_games(void)
{
	static int sel, number = -1;	/* the list as it was left */
	struct screen under = screen_keep();

	snprintf(work_dir, sizeof(work_dir), "%s/downloads", app_dir);
	if (!list_ready(F_GAMES, 0)) {
		screen_back(&under);
		return;
	}
	preview_open();
	while (!quit_requested) {
		char title[300], name[80], builtin[40] = "";
		int i, n = dgames_count(), own = console_titles(root_dir), marks = 0, button, choice;

		if (number != list_number(F_GAMES)) {
			number = list_number(F_GAMES);
			new_list();
			sel = 0;
			ls_keep_top = 0;
			for (i = 0; i < dgames_problems(); i++)
				logmsg("  %s", dgames_problem(i));
		}
		make_rows(&sel);
		for (i = 0; i < n; i++)
			marks += marked[i];
		fit_text(dgames_name()[0] ? dgames_name() : "Google Drive", 32, own ? 260 : 380, name, sizeof(name), 0);
		if (own)
			snprintf(builtin, sizeof(builtin), ", %d in the console", own);
		if (marks)
			snprintf(title, sizeof(title), "%s  -  %d marked", name, marks);
		else
			snprintf(title, sizeof(title), "%s  -  %d %s%s", name, n, n == 1 ? "game" : "games", builtin);
		side_list(side_games, tick_games);
		choice = list_screen(title, rows, nrows, sel,
				     nrows == 0 ? hints_there : marks ? hints_marked : hints,
				     "No PlayStation games in the folder", &button);
		sel = choice < 0 ? ls_sel : choice;	/* the next time it opens here */
		if (button != BN_SQUARE && button != BN_SELECT)
			preview_stop();
		if (choice < 0)
			break;
		ls_keep_top = 1;
		if (button == BN_START) {
			if (list_ready(F_GAMES, 1))
				preview_read_again();
		} else if (button == BN_TRIANGLE) {
			if (nrows > 0 && (rows[choice].hints == hints_rename || rows[choice].hints == hints_rename_marked))
				rename_game(row_game[choice]);
		} else if (button == BN_SELECT) {
			memset(marked, 0, (size_t)n);
		} else if (nrows == 0) {
			continue;
		} else if (row_game[choice] < 0 && !(button == BN_OK && marks)) {
			tell(C_DIM, "It is one of the console's own games: you have it already");
		} else if (rows[choice].tag_color == C_OK && !(button == BN_OK && marks)) {
			tell(C_DIM, "It is in your Games folder already");
		} else if (button == BN_SQUARE) {
			marked[row_game[choice]] = !marked[row_game[choice]];
		} else {
			sel = download_games(row_game[choice]);	/* (with games marked, those) */
			preview_forget();
		}
		ls_keep_top = 1;
	}
	preview_close();
	screen_back(&under);
}
