#!/usr/bin/env python3
"""Called as abfetch is: a pretended Google Drive. FAKE_MODE: "" normal, private (404), offline (exit 2). FAKE_GONE: ids not shared.
FAKE_DELAY: seconds a folder's page takes. FAKE_CUT="6,-3": the first try of a "slow" file ends with code 6 when half of it is there, the second with 3
before a byte came. An error is said on stderr with the address, as abfetch does it."""
import os, sys, time, re, shutil
a = sys.argv[1:]
out = a[a.index("-o") + 1]; url = a[-1]; resume = "--continue" in a
E = os.environ.get
mode = E("FAKE_MODE", ""); state = os.environ["FAKE_STATE"]; pics = "/tmp/pics"; cards = "/tmp/cards"
open(os.path.join(state, "calls.txt"), "a").write(("resume " if resume else "") + url + "\n")
def no(code):
    sys.stderr.write(f"abfetch: the server answered 404 for {url}\n"); sys.exit(code)
if mode == "offline": sys.exit(2)
if mode == "private": sys.exit(4)
def page(title, items):
    h = f'<!DOCTYPE html><html><head><title>{title}</title></head><div id="flip-contents">'
    for link, name in items:
        h += f'<div class="flip-entry" id="entry-x"><a href="https://drive.google.com/{link}"><div class="flip-entry-title">{name}</div></a></div>'
    return (h + "</div></html>").encode()
f = lambda i, n: (f"file/d/{i}/view?usp=drive_web", n)
d = lambda i, n: (f"drive/folders/{i}", n)
def own():
    names = ["Rayman", "Homebrew Demo", "Final Fantasy VII"] + [f"Jogo {i:02}" for i in range(1, 58)]
    pages["own-folder-00001"] = page("PSC", [d(f"own-game-{n:06}", x) for n, x in enumerate(names)])
    for n, x in enumerate(names): pages[f"own-game-{n:06}"] = page(x, [f(f"fast-own{n:04}-cue", "game.cue"), f(f"fast-own{n:04}-bin", "game.bin")])
    pages["own-game-000001"] = page("Homebrew Demo", [f("fast-homebrew-1", "demo.img")])
    pages["own-game-000002"] = page("Final Fantasy VII", [f(f"fast-ff7-{x}-{e}-00", f"FF7 (Disc {x}).{e}") for x in (1, 2, 3) for e in ("bin", "cue")])
def discs():
    re2 = "Resident Evil 2 - Dual Shock Ver. (USA) (Disc %d)"; dirs = []
    for x in (1, 2):
        for k, name, files in (("re2", re2 % x, [(re2 % x) + ".cue", (re2 % x) + ".bin"]), ("img", f"Img Game (Disc {x})", [f"img{x}.img"]),
                               ("same", f"Same (Disc {x})", ["game.cue", "Game.bin"])):
            dirs.append(d(f"disc-{k}-0000{x}", name))
            pages[f"disc-{k}-0000{x}"] = page(name, [f(f"fast-{k}-{x}-{n[-3:]}-0", n) for n in files])
    pages["disc-folder-0001"] = page("PSC", dirs)
pages = {
 # the main folder, as the user is told to make it
 "main-folder-0001": page("My PSC", [d("game-folder-0001", "Games"), d("pics-folder-0001", "Covers"), d("card-folder-0001", "Memory Cards"), d("more-folder-0001", "More games"), d("over-folder-0001", "Overlays"), d("empty-folder-001", "Empty"), f("fast-loose-0001", "Loose.chd")]),
 "odd0-folder-0001": page("Odd", [d("game-folder-0001", "Jogos"), d("card-folder-0001", "Cartoes")]),
 # ids as long as Google's
 "1ZyXwVuTsRqPoNmLkJiHgFeDcBa543210": page("Secret", [d("1QwErTyUiOpAsDfGhJkLzXcVbNm098765", "Games")]),
 "1QwErTyUiOpAsDfGhJkLzXcVbNm098765": page("Games", [f("1MnBvCxZlKjHgFdSaPoIuYtReWq135790", "Gone.chd"), f("fast-loose-0001", "Loose.chd")]),
 "none-folder-0001": page("Lonely", [f("fast-loose-0001", "Loose.chd")]),
 "q" * 12: page("Typed", [d("more-folder-0001", "GAME"), d("pics-folder-0001", "02 - covers"), d("card-folder-0001", "memory-cards")]),
 "empty-folder-001": page("Empty", []),
 # games. The list: Crash, Final Fantasy VII, Homebrew 01-08, Resident Evil 2, Spyro, Tekken 3, Tomb Raider
 "game-folder-0001": page("Games", [d("game-folder-0002", "Resident Evil 2 (USA)"),
    f("slow-crash-0001", "Crash Bandicoot (USA).chd"), f("fast-tekken-001", "Tekken 3 (USA).bin"), f("fast-tomb-00001", "Tomb Raider (Europe).zip"),
    f("quota-ffvii-0001", "Final Fantasy VII (USA) (Disc 1).chd"), f("quota-ffvii-0002", "Final Fantasy VII (USA) (Disc 2).chd"),
    f("drop-spyro-00001", "Spyro the Dragon (USA).chd")] + [f(f"fast-game-{i:05}", f"Homebrew {i:02}.chd") for i in range(1, 9)]),
 "game-folder-0002": page("Resident Evil 2 (USA)", [f("fast-re2-000001", "disc1.chd"), f("fast-re2-000002", "disc2.chd")]),
 "more-folder-0001": page("More games", [d("more-game-0001", "Rayman"), d("more-game-0002", "Zero Divide")]),
 # covers
 "pics-folder-0001": page("Covers", [d("pics-folder-0002", "Rayman"), f("pic-red-00001", "Crash Bandicoot (USA).png"),
    f("pic-green-0001", "Final Fantasy VII.jpg"), f("pic-green-0002", "SLUS-00594.jpg"), f("pic-big-000001", "Tekken 3.JPEG"), f("pic-fake-00001", "Not a picture.png"),
    f("pic-quota-0001", "Quota.jpg"), f("pic-slow-00001", "Slow.jpg"), f("text-0000001", "notes.txt"), f("game-0000001", "Crash.chd"),
    f("pic-gif-000001", "Anim.gif")] + [f(f"pic-blue-{i:04}", f"Homebrew {i:02}.png") for i in range(1, 21)]),
 "pics-folder-0002": page("Rayman", [f("pic-blue-rayman", "front.png"), f("game-0000002", "rayman.bin")]),
 "over-folder-0001": page("Overlays", [d("over-folder-0002", "Rayman"), f("pic-frame-0001", "Crash Bandicoot (USA) overlay.png"), f("pic-wide-00001", "Final Fantasy VII.PNG"), f("pic-green-0003", "Jpeg.png"),
    f("pic-quota-0002", "Quota.png"), f("pic-solid-0001", "Solid.png"), f("pic-green-0004", "Tekken 3.jpg"), f("text-0000002", "notes.txt")]),
 "over-folder-0002": page("Rayman", [f("pic-frame-0002", "Bezel.png")]),
 # cards, by name: Broken, card1 (folder Tekken 3), Crash Bandicoot, Empty, Final Fantasy VII, Full, Not a card, Quota, Slow
 "card-folder-0001": page("Memory Cards", [d("card-folder-0002", "Tekken 3"), f("card-drive-crash", "Crash Bandicoot.mcd"), f("card-drive-ff7", "Final Fantasy VII.MCR"),
    f("card-empty-0001", "Empty.mcd"), f("card-full-0001", "Full.srm"), f("card-broken-0001", "Broken.mcd"), f("card-text-0001", "Not a card.mcd"), f("card-quota-0001", "Quota.mcd"), f("card-slow-0001", "Slow.mcd"), f("notes-0000001", "notes.txt"), f("cover-0000001", "Crash.png")]),
 "card-folder-0002": page("Tekken 3", [f("card-gme-00001", "card1.gme")]),
}
# names too long for their place, up to what a FAT stick takes
LONG = "Castlevania - Symphony of the Night - Nocturne in the Moonlight - Limited Edition with Art Book and Soundtrack (USA) (Rev 1)"
MOST = "Pokémon Ação " + "WWWW Wide Letters " * 12 + "The End"
pages["long-folder-0001"] = page("Games with names that do not fit anywhere at all, not even in Settings", [f("slow-long-00001", LONG + ".chd"), f("fast-long-00002", MOST + ".chd"), f("fast-long-00003", "Short.chd")])
pages["long-folder-0002"] = page("Covers", [d("long-folder-0003", "Front covers in high resolution scanned from the originals"), f("pic-green-long", "Aaa.jpg")])
pages["long-folder-0003"] = page("Front", [f("pic-red-long0", LONG + ".png")])
own(); discs()
for n, x in ((1, "Rayman"), (2, "Zero Divide")): pages[f"more-game-000{n}"] = page(x, [f(f"fast-more{n}-cue-00", "more.cue"), f(f"fast-more{n}-bin-00", "more.bin")])
i = re.search(r"[?&]id=([\w-]+)", url).group(1)
if "embeddedfolderview" in url:
    time.sleep(float(E("FAKE_DELAY", "0.1")))
    if i not in pages or i in E("FAKE_GONE", ""): no(4)
    once = os.path.join(state, "refused")
    if i == "own-game-000009" and not os.path.exists(once): open(once, "w").close(); sys.exit(4)  # Drive says no once
    open(out, "wb").write(pages[i]); sys.exit(0)
if "quota" in i:
    open(out, "wb").write(b"<!DOCTYPE html><html><title>Google Drive - Quota exceeded</title></html>"); sys.exit(0)
if i.startswith("pic-") or i.startswith("card-"):
    kind = i.split("-")[1]
    if kind == "fake": open(out, "wb").write(b"RIFF\x10\x00\x00\x00WEBPVP8 " + b"x" * 5000); sys.exit(0)
    if kind == "slow": open(out, "wb").write(b"\xff\xd8\xff"); time.sleep(30); sys.exit(0)
    time.sleep(0.15)
    if i.startswith("pic-"): shutil.copy(os.path.join(pics, {"red": "red.png", "green": "green.jpg", "blue": "blue.png", "big": "big.jpg", "frame": "frame.png", "solid": "solid.png", "wide": "wide.png"}[kind]), out)
    else: shutil.copy(os.path.join(cards, {"card-drive-crash": "drive-crash.mcd", "card-drive-ff7": "drive-ff7.mcd", "card-empty-0001": "empty.mcd", "card-full-0001": "full.mcd", "card-broken-0001": "broken.mcd", "card-text-0001": "text.mcd", "card-gme-00001": "drive.gme"}[i]), out)
    sys.exit(0)
if i.startswith("slow") and "confirm=t" not in url:
    open(out, "wb").write(b'<!DOCTYPE html><html><span class="uc-name-size"><a href="/x">Crash.chd</a> (6.0M)</span><form id="download-form">'); sys.exit(0)
if i.startswith("1Mn"): no(4)
size = 6 * 1048576 if i.startswith("slow") else 300000
if i.startswith("fast-same") and "-cue-" in i:
    open(out, "wb").write(b'FILE "game.bin" BINARY\r\n  TRACK 01 MODE2/2352\r\n    INDEX 01 00:00:00\r\n'); sys.exit(0)
body = (("MComprHD" + i).encode() * (size // 8))[:size]
have = os.path.getsize(out) if resume and os.path.exists(out) else 0
if i.startswith("slow"):
    cuts = [x for x in E("FAKE_CUT", "").split(",") if x]; tries = os.path.join(state, "tries")
    open(tries, "a").write(f"{have}\n"); n = len(open(tries).readlines())
    if n <= len(cuts):
        if cuts[n - 1][0] != "-": open(out, "ab").write(body[have:size // 2])
        no(abs(int(cuts[n - 1])))
if i.startswith("drop") and not os.path.exists(os.path.join(state, "dropped")):
    open(os.path.join(state, "dropped"), "w").close()
    open(out, "ab").write(body[have:size // 2]); sys.exit(6)
with open(out, "ab" if resume else "wb") as o:
    for at in range(have, size, 200000):
        o.write(body[at:at + 200000]); o.flush()
        if i.startswith("slow"): time.sleep(float(E("FAKE_SLOW", "0.15")))
