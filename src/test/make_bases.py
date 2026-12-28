#!/usr/bin/env python3
"""Pretended coversU/P/J.db with the tables of AutoBleem's own: make_bases.py <pictures> <folder>"""
import os, sqlite3, sys
pics, out = sys.argv[1:]
pic = lambda n: open(os.path.join(pics, n), "rb").read()
small = pic("old.jpg")
bases = {
 "U": [("Crash Bandicoot", ["SCUS-94900"], pic("green.jpg")), ("Final Fantasy VII", ["SCUS-94165", "SCUS-94164", "SCUS-94163"], pic("red.png")),
       ("Rayman", ["SLUS-00005"], b"not a picture at all"), ("Tekken 3", ["SLUS-00402"], pic("blue.png")), ("No Picture", ["SLUS-99999"], None)],
 "P": [("Tekken 3", ["SCES-01237"], small), ("crash bandicoot", ["SCES-00344"], small), ("Suffixed", ["SLES-12345-1"], small)],
 "J": [("Zero Divide", ["SLPS-00083"], pic("red.png"))] + [("Homebrew %04d" % i, ["SLPS-%05d" % (20000 + i)], small) for i in range(1500)],
}
os.makedirs(out, exist_ok=True)
for region, games in bases.items():
    path = os.path.join(out, "covers%s.db" % region)
    if os.path.exists(path): os.remove(path)
    db = sqlite3.connect(path)
    db.execute("PRAGMA page_size=1024")
    db.execute("CREATE TABLE `SERIALS` ( `SERIAL` TEXT NOT NULL, `GAME` INTEGER NOT NULL, PRIMARY KEY(`SERIAL`) )")
    db.execute("CREATE TABLE `GAME` ( `ID` INTEGER NOT NULL UNIQUE, `TITLE` TEXT NOT NULL, `PUBLISHER` TEXT NOT NULL, `RELEASE` INTEGER NOT NULL, "
               "`PLAYERS` INTEGER NOT NULL, `COVER` BLOB, %sPRIMARY KEY(`ID`) )" % ("" if region == "J" else "VERSION INT NOT NULL DEFAULT 1, "))
    for i, (title, serials, cover) in enumerate(games, 1):
        db.execute("INSERT INTO GAME (ID,TITLE,PUBLISHER,RELEASE,PLAYERS,COVER) VALUES (?,?,'x',1997,1,?)", (i, title, cover))
        db.executemany("INSERT INTO SERIALS VALUES (?,?)", [(s, i) for s in serials])
    db.commit(); db.close()
