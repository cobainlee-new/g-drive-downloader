/*
 * gdrive - the G-Drive Downloader App (AutoBleem 2, PlayStation Classic). (C) Cobain Lee. License: GPL-3.0-or-later.
 *
 * Games, memory cards, covers and overlays of one Google Drive folder shared with "Anyone with the link", for the USB stick. The
 * main menu opens Games (games.c), Memory Cards (cards.c), Covers (covers.c), Overlays (overlays.c) and Settings (settings.c), and each of
 * them comes back to it. AutoBleem's program is not changed.
 *
 *   gdrive <font.ttf>     (environment: AB_APP_DIR, AB_ROOT; the log goes to stderr)
 *
 * For trying it on a PC: AB_DRIVE_TEST=1 (a window), AB_DRIVE_FETCH=<a program called as abfetch is>, AB_DRIVE_TEMP=<a
 * folder>, and ui.c's AB_STEPS, AB_QUIT_MS.
 */
#include "common.h"
#include "functions.h"
#include "settings.h"
#include "padback.h"
#include <stdlib.h>
#include <unistd.h>

void draw_header(void)
{
	fill(0, 0, W, H, C_BG, 255);
	fill(0, 0, W, 104, C_BAND, 255);
	fill(0, 104, W, 3, C_ACCENT, 255);
	draw_text("G-Drive Downloader", 46, 64, 16, C_ACCENT, 0);
	draw_text("Games, memory cards, covers and overlays from your Google Drive  -  by Cobain Lee", 22, 66, 70, C_DIM, 0);
	draw_text("v" VERSION, 22, W - 64, 70, C_DIM, 2);
}

/* ------------------------------------------------------------------------------------------------ the main menu */
#define CARDS 5
#define CARD_W 222
#define CARD_H 340
#define CARD_Y 176
#define CARD_X(i) (53 + (i) * 238)
#define GLOW 56		/* the pictures of the cards have this much around them, for the chosen one's light */

static const struct { const char *name, *on, *off, *text; } cards[CARDS] = {
	{ "Games", "menu-games-on", "menu-games-off", "Download games to your USB stick" },
	{ "Memory Cards", "menu-cards-on", "menu-cards-off", "Copy saves or whole memory cards" },
	{ "Covers", "menu-covers-on", "menu-covers-off", "Give your games new covers" },
	{ "Overlays", "menu-overlays-on", "menu-overlays-off", "Put a frame around your games" },
	{ "Settings", "menu-settings-on", "menu-settings-off", "Choose your Google Drive folders" },
};
static int menu_sel;

static void draw_card(int i)
{
	const char *picture = i == menu_sel ? cards[i].on : cards[i].off;
	if (has_image(picture)) {
		draw_image(picture, CARD_X(i) - GLOW, CARD_Y - GLOW);
		return;
	}
	fill(CARD_X(i), CARD_Y, CARD_W, CARD_H, C_PANEL, 255);
	outline(CARD_X(i), CARD_Y, CARD_W, CARD_H, i == menu_sel ? 5 : 1, i == menu_sel ? C_ACCENT : C_DARK, 255);
	draw_text(cards[i].name, 32, CARD_X(i) + CARD_W / 2, CARD_Y + CARD_H / 2 - 20, i == menu_sel ? 0xffffff : C_DIM, 1);
}

static void draw_menu(void)
{
	int i;
	draw_header();
	for (i = 0; i < CARDS; i++)
		if (i != menu_sel)
			draw_card(i);
	draw_card(menu_sel);	/* over its neighbours */
	draw_text(cards[menu_sel].text, 30, W / 2, 580, C_TEXT, 1);
	draw_hints("X:Select|O:Exit");
}

static void screen_menu(void)
{
	while (!quit_requested) {
		static const char *const names[CARDS] = { "menu | Games", "menu | Memory Cards", "menu | Covers", "menu | Overlays", "menu | Settings" };
		int b;
		screen_is(draw_menu, names[menu_sel]);
		draw_menu();
		present();
		b = pump();
		if (b == BN_BACK)
			return;
		if (b == BN_LEFT)
			menu_sel = (menu_sel + CARDS - 1) % CARDS;
		else if (b == BN_RIGHT)
			menu_sel = (menu_sel + 1) % CARDS;
		else if (b == BN_OK && menu_sel == 0)
			screen_games();
		else if (b == BN_OK && menu_sel == 1)
			screen_cards();
		else if (b == BN_OK && menu_sel == 2)
			screen_covers();
		else if (b == BN_OK && menu_sel == 3)
			screen_overlays();
		else if (b == BN_OK)
			screen_settings(0);
	}
}

int main(int argc, char **argv)
{
	int code;

	if (argc < 2) {
		fprintf(stderr, "usage: gdrive <font.ttf>\n");
		return 2;
	}
	pads_back_later();
	common_open();
	code = ui_open(argv[1], "G-Drive Downloader", root_dir, getenv("AB_DRIVE_TEST") != NULL);
	if (code == 0) {
		settings_open();
		screen_menu();
		logmsg("exit");
	}
	common_close();
	if (code == 0)
		ui_close();
	sync();
	return code;
}
