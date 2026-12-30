# G-Drive Downloader

An app for [AutoBleem 2](https://github.com/autobleem2) on the PlayStation Classic. It brings games, saves, covers and overlays
from your own Google Drive straight to the console, over Wi-Fi. No PC, and no pulling out the USB stick.

https://github.com/user-attachments/assets/696d4473-7d4d-4170-9899-7ef1d3b0a0af

![The games list](docs/games.png)

| | |
|---|---|
| ![Main menu](docs/menu.png) | ![New cover](docs/cover.png) |
| ![Memory card editor](docs/saves.png) | ![Overlays](docs/overlay.png) |

*The games, covers and saves in the video and the pictures are made up.*

## What it does

- **Games**: shows the cover each game will have before you download it, and downloads one or many to the USB stick. A download that
  was cut off goes on from there. Renames mods.
- **Memory Cards**: copies single saves, or replaces a whole card. The last change can be undone.
- **Covers**: from your Drive or from AutoBleem's database, also for the console's own 20 games.
- **Overlays**: puts a frame around a game. **This needs our emulator
  [pcsx-reframed](https://github.com/cobainlee-new/pcsx-reframed)**, a fork of
  [pcsx-abnxt](https://github.com/autobleem2/pcsx-abnxt). All the rest works without it.

## Install

You need AutoBleem 2 (made with alpha 1.1) with a working network connection.
If your Wi-Fi stick is a TP-Link TL-WN725N v2/v3 and does not connect, install [Wi-Fi Fix](https://github.com/cobainlee-new/wifi-fix) first.

1. Download `g-drive-downloader-v1.1.zip` from [Releases](../../releases) and copy the folder in it into `Apps` on your AutoBleem
   USB stick.
2. In Google Drive make one main folder, with the folders you need in it: `Games`, `Memory Cards`, `Covers`, `Overlays`.
3. Share the main folder: *Anyone with the link*, *Viewer*. Copy the link.
4. Paste the link into a text file `folder.txt` in `Apps/g-drive-downloader`, or type it on the console: Settings > Google Drive link.
5. Start the app from the Apps tab.

> [!WARNING]
> Anyone who has the link can see the main folder and all in it, and Google may show them the e-mail address of your account too.
> Keep nothing private there. Use it only for games you have the right to.

How to lay out the folders, which files work and what to do when something goes wrong is in the
[readme](app/g-drive-downloader/readme.txt).

## Good to know

- Nothing is ever written to your Drive, and no Google account or password is asked for: the app reads the page of the shared folder.
  If Google changes that page, the app will need an update.
- Nothing is written to the console itself, only to the USB stick.
- Turning the wireless controller off while it downloads can make the Wi-Fi faster.

## Build

With Docker, in the image AutoBleem is built in:

```sh
docker run --rm -v "$PWD:/work" ghcr.io/autobleem2/autobleem-build:latest bash /work/src/build.sh
```

The program is then `out/gdrive`; it goes to `app/g-drive-downloader/bin/gdrive`. The extension for the covers of the console's own
games is built with `src/extension/build.sh`, the tests run with `src/test/run_test.sh`; both say at their top what they need.

## Contributors

- [Cobain Lee](https://github.com/cobainlee-new)
- [Claude](https://github.com/claude), the AI by Anthropic

## License

(C) 2026 Cobain Lee. GNU General Public License 3.0 or later, see [LICENSE](LICENSE).

It uses [SQLite](https://sqlite.org) and [stb_truetype](https://github.com/nothings/stb) (public domain), and the font Red Hat Text
([SIL Open Font License 1.1](app/g-drive-downloader/font-OFL.txt)).

Not made or endorsed by Google, Sony or the AutoBleem team.
