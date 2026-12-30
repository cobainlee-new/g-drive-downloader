================================================================================
                   G-Drive Downloader - AutoBleem 2 App, v1.1
                                 by Cobain Lee
================================================================================

Brings PlayStation games, saves, covers and overlays from your own Google Drive
straight to the console. Nothing is ever written to your Drive.
You need AutoBleem 2 with a working network connection.

SET IT UP, ONCE
---------------
1. In Google Drive make ONE main folder, with these folders in it (only those
   you need):

     My PSC/            (any name)
       Games/
       Memory Cards/
       Covers/
       Overlays/

2. Share the MAIN folder: "Anyone with the link", as Viewer. Copy the link.
3. Copy the folder "g-drive-downloader" into "Apps" on your AutoBleem USB stick.
4. Paste the link into a text file "folder.txt" in Apps/g-drive-downloader. Or
   type it on the console: Settings > Google Drive link.
5. Start the App. The folders are found by these names; others are chosen in
   Settings.

ANYONE WHO HAS THE LINK CAN SEE THE MAIN FOLDER AND ALL IN IT: keep nothing
private there. Use it only for games you have the right to.

Each screen shows its buttons at the bottom. Holding Start+Select for 2 seconds
closes the App.

GAMES
-----
- One folder for each game, with its .cue and .bin (or .img). Or one file: .chd,
  .pbp, .zip, .7z, .rar.
- Several discs: all in one folder, or in folders that differ only in
  "(Disc 1)", "(Disc 2)".
- Beside the list is the cover the game will have in AutoBleem, before you
  download it. It is found by the name, if that is the same as in AutoBleem's
  database and only one cover fits: "(USA)", "(Europe)" or "(Japan)" in the name
  helps. Else by the number of the disc, for which the beginning of the .bin or
  .img is read; a .chd, .pbp or an archive does not show it. In doubt it says
  "No cover". A game you have already shows the cover it has.
- A download that was stopped or cut off goes on from there: pick the game
  again.
- AutoBleem finds the new games when you leave the App.
- Triangle renames a game, once AutoBleem has found it. Good for mods: AutoBleem
  gives them the title of the original.

MEMORY CARDS
------------
- Copy single saves, or replace the whole card. Nothing is written before you
  say yes, and "Undo the last change" brings the card back.
- START THE GAME AFRESH after a change, not from its resume point.
- A save only works in the version of the game (USA, Europe, Japan) it is from.
- Cards of 128 KB: .mcd, .mcr, .mc, .srm, .ddf, .mem, .gme, .vmp, .vgs. Single
  saves (.mcs, .psv) do not work.

COVERS
------
- From your Drive (.png, .jpg) or from AutoBleem's database. Square ones fit
  best, about 500 x 500.
- THE OLD COVER IS DELETED. To keep one, copy it from the game's folder first.
- The console's 20 games too: nothing is written to the console. The App puts a
  small extension, "Console covers", on the stick that shows yours.

OVERLAYS
--------
- THEY NEED OUR EMULATOR, pcsx-reframed, a fork of pcsx-abnxt. Others do not
  show them.
- A .png with a transparent middle, best 1280 x 720. The game has it on the next
  time you start it. The game's old overlay is replaced.

Covers, overlays and cards named as the game - "My Game.png" - are found by
themselves.

IF SOMETHING GOES WRONG
-----------------------
- "Google Drive does not show this folder": step 2, for the MAIN folder.
- "Google Drive refused it": Google limits the downloads per day. Try later.
- "No connection to Google Drive", "The secure connection to Google Drive
  failed": check the Wi-Fi and try again.
- "The last game did not end well": restart the console first.
- Anything else: Apps/g-drive-downloader/last-run.txt tells what happened.

TO REMOVE
---------
Delete Apps/g-drive-downloader, and Extensions/console-covers if it is there.
Your games, covers, overlays and saves stay.

LICENSE
-------
(C) 2026 Cobain Lee. Free software under the GNU General Public License 3.0 or
later, see LICENSE.txt. The source is in src/ and at
https://github.com/cobainlee-new/g-drive-downloader
Uses stb_truetype by Sean Barrett and SQLite (both public domain). font.ttf is
Red Hat Text Medium, Copyright 2024 The Red Hat Project Authors, under the SIL
Open Font License 1.1 - see font-OFL.txt.
Not made or endorsed by Google or Sony.
================================================================================
