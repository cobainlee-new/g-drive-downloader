#!/usr/bin/env python3
"""Memory cards for the tests, made without the App's code: make_cards.py <folder>."""
import os, sys, random
out = sys.argv[1]; os.makedirs(out, exist_ok=True)
def xor(f): f[127] = 0; x = 0
def seal(f):
    x = 0
    for v in f[:127]: x ^= v
    f[127] = x; return f
def blank():
    c = bytearray(131072); c[0:2] = b"MC"; c[127] = 0x0e
    for i in range(1, 16): f = bytearray(128); f[0] = 0xa0; f[8] = f[9] = 0xff; c[128*i:128*i+128] = seal(f)
    for i in range(16, 36): f = bytearray(128); f[0:4] = b"\xff"*4; f[8] = f[9] = 0xff; c[128*i:128*i+128] = seal(f)
    return c
def wide(t): return "".join("\u3000" if ch == " " else chr(ord(ch) + 0xfee0) if ch.isalnum() else ch for ch in t).encode("cp932")
def card(saves):
    """saves: (name, title, blocks, seed, frames, order of its blocks)"""
    c = blank()
    for name, title, blocks, seed, frames in saves:
        r = random.Random(seed); n = len(blocks)
        for k, b in enumerate(blocks):
            f = bytearray(128); f[0] = 0x51 if k == 0 else 0x53 if k == n - 1 else 0x52
            f[8:10] = b"\xff\xff" if k == n - 1 else bytes([blocks[k+1], 0])
            if k == 0: f[4:8] = (n * 8192).to_bytes(4, "little"); f[10:10+len(name)] = name.encode()
            c[128*(b+1):128*(b+2)] = seal(f)
            d = bytearray(r.getrandbits(8) for _ in range(8192))
            if k == 0:
                d[0:2] = b"SC"; d[2] = 0x10 + frames; d[3] = n
                t = title if isinstance(title, bytes) else wide(title); d[4:68] = t.ljust(64, b"\0")[:64]; d[0x44:0x60] = bytes(0x1c)
                h = r.randrange(3)
                for p in range(16): v = 0 if p == 0 else (p * 2) << (5 * h) | (31 - p) << (5 * ((h + 1) % 3)); d[0x60+2*p:0x62+2*p] = v.to_bytes(2, "little")
                for fr in range(3):
                    for y in range(16):
                        for x in range(8):
                            q = lambda X: 0 if (X - 7.5) ** 2 + (y - 7.5) ** 2 > (50 - fr * 12) else 1 + (X + y + fr * 3) % 15
                            d[0x80 + 128*fr + 8*y + x] = q(2*x) | q(2*x+1) << 4
            c[8192*(b+1):8192*(b+2)] = d
    return bytes(c)
def put(n, b): open(os.path.join(out, n), "wb").write(b)
crash = ("BASCUS-94900CRASH01", "CRASH BANDICOOT 50%", [0], 1, 2)
put("mine-crash.mcd", card([crash]))
put("drive-crash.mcd", card([("BASCUS-94900CRASH01", "CRASH BANDICOOT 99%", [0], 2, 3), ("BASLUS-00005RAYMAN", b"Rayman (plain title)", [3, 1, 7], 3, 1), ("BISLPS-00001JAPAN", "\u30c6\u30b9\u30c8\u30b2\u30fc\u30e0".encode("cp932"), [2], 4, 1)]))
ff = [("BASCUS-94163FF7-S%02d" % i, "FF7 SAVE%02d  TIME 0%d:12" % (i, i), [14 - i], 10 + i, 1) for i in range(1, 11)]
put("drive-ff7.mcd", card(ff))
put("shared.mcd", card([("BASLUS-00402TEKKEN3", "TEKKEN 3", [4], 30, 1), ("BASLUS-00005RAYMAN", "RAYMAN", [5, 6], 31, 1)]))
put("full.mcd", card([("BASLUS-0059%dFULL" % i, "FULL %d" % i, [i], 40 + i, 1) for i in range(14)]))
put("empty.mcd", bytes(blank()))
gme = bytearray(3904); gme[0:12] = b"123-456-STD\0"; put("drive.gme", bytes(gme) + card([("BASLUS-00402TEKKEN3", "TEKKEN 3 ALL", [0], 50, 1)]))
b = bytearray(card([("BASLUS-00402TEKKEN3", "BROKEN", [0, 1, 2], 60, 1), ("BASLUS-00594MGS", "METAL GEAR SOLID", [5], 61, 1)])); b[128*2] = 0xa0; put("broken.mcd", bytes(b))
put("text.mcd", b"this is no memory card\n")
