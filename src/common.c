/*
 * common.c - see common.h. (C) Cobain Lee. License: GPL-3.0-or-later.
 */
#define _GNU_SOURCE
#include "common.h"
#include "drive.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <dirent.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <SDL_image.h>

const char *app_dir = ".", *root_dir = "/media";
char games_dir[400], temp_dir[200];
static char fetch_prog[400];

/* ------------------------------------------------------------------------------------------------ files */
double file_size(const char *path)
{
	struct stat64 s;
	return stat64(path, &s) == 0 && !S_ISDIR(s.st_mode) ? (double)s.st_size : -1;
}

int is_dir(const char *path)
{
	struct stat s;
	return stat(path, &s) == 0 && S_ISDIR(s.st_mode);
}

void clean_temp(void)
{
	DIR *d = opendir(temp_dir);
	struct dirent *e;
	char p[500];
	while (d && (e = readdir(d)) != NULL)
		if (e->d_name[0] != '.') {
			snprintf(p, sizeof(p), "%s/%s", temp_dir, e->d_name);
			unlink(p);
		}
	if (d)
		closedir(d);
}

int is_page(const char *path)
{
	char head[65] = "";
	FILE *f = fopen(path, "r");
	const char *p = head;
	if (!f)
		return 0;
	head[fread(head, 1, sizeof(head) - 1, f)] = 0;
	fclose(f);
	p += strspn(p, " \t\r\n");
	return strncasecmp(p, "<!doctype html", 14) == 0 || strncasecmp(p, "<html", 5) == 0;
}

/* ------------------------------------------------------------------------------------------------ fetching */
/* what abfetch says about an error names the address: it goes into the log by logmsg(), which leaves the ids out */
static struct { pid_t pid; int fd; } said[16];	/* fd: a file without a name in temp_dir; six pages and a picture at most */

static int said_open(void)
{
	char path[300];
	int fd;
	snprintf(path, sizeof(path), "%s/said", temp_dir);
	fd = open(path, O_RDWR | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
	unlink(path);
	return fd >= 0 ? fd : open("/dev/null", O_RDWR | O_CLOEXEC);
}

static void said_close(pid_t pid, int log)
{
	char text[1500], *l, *save = NULL;
	ssize_t n;
	int i;
	for (i = 0; i < 16; i++) {
		if (said[i].pid != pid)
			continue;
		n = log ? pread(said[i].fd, text, sizeof(text) - 1, 0) : 0;
		text[n > 0 ? n : 0] = 0;
		for (l = strtok_r(text, "\r\n", &save); l; l = strtok_r(NULL, "\r\n", &save))
			logmsg("  %s", l);
		close(said[i].fd);
		said[i].pid = 0;
	}
}

static pid_t start(const char *url, const char *out, int resume, long most)
{
	int fd = said_open(), i;
	pid_t pid = fork();
	for (i = 0; pid > 0 && i < 16; i++)
		if (said[i].pid == 0) {
			said[i].pid = pid;
			said[i].fd = fd;
			return pid;
		}
	if (pid != 0 && fd >= 0)
		close(fd);
	if (pid == 0) {
		const char *argv[12];
		int n = 0;
		prctl(PR_SET_PDEATHSIG, SIGTERM);	/* the App ended by the Reset button: this too */
		if (fd >= 0)
			dup2(fd, 2);
		if (most > 0) {
			struct rlimit end = { (rlim_t)most, (rlim_t)most };
			setrlimit(RLIMIT_FSIZE, &end);
		}
		argv[n++] = fetch_prog;
		if (resume)
			argv[n++] = "--continue";
		argv[n++] = "--connect-timeout";
		argv[n++] = "15";
		argv[n++] = "--stall-timeout";
		argv[n++] = "30";
		argv[n++] = "-o";
		argv[n++] = out;
		argv[n++] = url;
		argv[n] = NULL;
		execv(fetch_prog, (char *const *)argv);
		_exit(127);
	}
	return pid;
}

pid_t fetch_start(const char *url, const char *out, int resume)
{
	return start(url, out, resume, 0);
}

pid_t fetch_beginning(const char *url, const char *out, long most)
{
	return start(url, out, 0, most);
}

void fetch_stop(pid_t pid)
{
	int st;
	if (pid <= 0)
		return;
	kill(pid, SIGTERM);
	waitpid(pid, &st, 0);
	said_close(pid, 0);
}

int fetch_done(pid_t pid)
{
	int st;
	pid_t r;
	if (pid <= 0)
		return 126;
	r = waitpid(pid, &st, WNOHANG);
	if (r == 0)
		return -1;
	said_close(pid, 1);
	return r == pid && WIFEXITED(st) ? WEXITSTATUS(st) : 126;
}

const char *fetch_error(int code)
{
	switch (code) {
	case 2: case 6: return "No connection to Google Drive - is the Wi-Fi on?";
	case 3: return "The secure connection to Google Drive failed";
	case 4: return "Google Drive does not give it - is it shared with \"Anyone with the link\"?";
	case 5: return "The USB stick is full or cannot be written";
	case 126: case 127: return "AutoBleem's downloader (abfetch) did not start";
	}
	return "The download failed";
}

/* ------------------------------------------------------------------------------------------------ a folder read */
#define PAGES 6		/* asked for at the same time: with a folder for each game, one by one takes minutes */

static struct page {
	int number, tries;	/* number 0: free */
	pid_t pid;		/* 0: waiting to be tried again */
	Uint32 again;
	char url[700], file[300];
} pages[PAGES];
const char *read_why = "";

static void drop_pages(void)
{
	int i;
	for (i = 0; i < PAGES; i++) {
		if (pages[i].number)
			fetch_stop(pages[i].pid);
		if (pages[i].file[0])
			unlink(pages[i].file);
		memset(&pages[i], 0, sizeof(pages[i]));
	}
}

int read_drive(const char *link, int deep)
{
	char text[100];
	int i, busy, code;

	read_why = "";
	if (!drive_begin(link, deep))
		return READ_REFUSED;
	for (;;) {
		busy = 0;
		for (i = 0; i < PAGES; i++) {
			struct page *p = &pages[i];
			if (!p->number) {
				p->number = drive_next(p->url, sizeof(p->url));
				if (!p->number)
					continue;
				snprintf(p->file, sizeof(p->file), "%s/page-%d.html", temp_dir, i);
				p->tries = 0;
				p->pid = 0;
				p->again = SDL_GetTicks();
			}
			busy++;
			if (p->pid == 0) {
				if ((Sint32)(SDL_GetTicks() - p->again) >= 0) {
					unlink(p->file);
					p->pid = fetch_start(p->url, p->file, 0);
				}
				continue;
			}
			code = fetch_done(p->pid);
			if (code == -1)
				continue;
			p->pid = 0;
			if (code == 0 && !drive_feed(p->number, p->file))
				code = 4;	/* a sign-in page */
			if (code == 0) {
				p->number = 0;	/* busy still: its page may have brought new folders */
				continue;
			}
			logmsg("reading %s: %d", p->url, code);
			if (++p->tries < (p->number == 1 ? 2 : 4) && code != 127) {
				p->again = SDL_GetTicks() + (p->number == 1 ? 0 : 1500 * p->tries);
				continue;
			}
			i = p->number;
			drop_pages();
			if (code == 4 && i == 1)
				return READ_REFUSED;
			read_why = code != 4 ? fetch_error(code) : "Google Drive did not give one of the folders - try again later";
			return READ_FAILED;
		}
		if (!busy)
			break;
		if (drive_folders_read() > 0)
			snprintf(text, sizeof(text), "Reading Google Drive... (%d folders)", drive_folders_read());
		else
			snprintf(text, sizeof(text), "Reading Google Drive...");
		if (!busy_frame(text, 1)) {
			drop_pages();
			return READ_STOPPED;
		}
	}
	drop_pages();
	if (drive_folders_skipped())
		logmsg("too many folders: %d were not read", drive_folders_skipped());
	return READ_OK;
}

/* ------------------------------------------------------------------------------------------------ pictures */
static struct image { char name[32]; SDL_Texture *tex; int w, h; } images[32];

static struct image *image(const char *name)
{
	char path[500];
	int i;

	for (i = 0; i < 32 && images[i].name[0]; i++)
		if (strcmp(images[i].name, name) == 0)
			return &images[i];
	if (i == 32)
		return NULL;
	snprintf(images[i].name, sizeof(images[i].name), "%s", name);
	snprintf(path, sizeof(path), "%s/images/%s.png", app_dir, name);
	images[i].tex = IMG_LoadTexture(ren, path);
	if (!images[i].tex) {
		logmsg("%s: %s", path, SDL_GetError());
	} else {
		SDL_SetTextureBlendMode(images[i].tex, SDL_BLENDMODE_BLEND);
		SDL_QueryTexture(images[i].tex, NULL, NULL, &images[i].w, &images[i].h);
	}
	return &images[i];
}

int has_image(const char *name)
{
	struct image *p = image(name);
	return p && p->tex;
}

int image_width(const char *name)
{
	struct image *p = image(name);
	return p && p->tex ? p->w : 0;
}

void draw_image(const char *name, int x, int y)
{
	struct image *p = image(name);
	if (p && p->tex) {
		SDL_Rect to = { x, y, p->w, p->h };
		SDL_RenderCopy(ren, p->tex, NULL, &to);
	}
}

/* ------------------------------------------------------------------------------------------------ open, close */
void common_open(void)
{
	app_dir = env_or("AB_APP_DIR", ".");
	root_dir = env_or("AB_ROOT", "/media");
	snprintf(games_dir, sizeof(games_dir), "%s/Games", root_dir);
	snprintf(temp_dir, sizeof(temp_dir), "%s", env_or("AB_DRIVE_TEMP", "/tmp/" APP));
	if (getenv("AB_DRIVE_FETCH"))
		snprintf(fetch_prog, sizeof(fetch_prog), "%s", getenv("AB_DRIVE_FETCH"));
	else
		snprintf(fetch_prog, sizeof(fetch_prog), "%s/Autobleem/bin/autobleem/abfetch", root_dir);
	signal(SIGPIPE, SIG_IGN);
	mkdir(temp_dir, 0755);
	clean_temp();
}

void common_close(void)
{
	int i;
	for (i = 0; i < 32; i++)
		if (images[i].tex)
			SDL_DestroyTexture(images[i].tex);
	clean_temp();
	rmdir(temp_dir);
	IMG_Quit();
}
