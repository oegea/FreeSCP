#!/usr/bin/env python3
"""pictures.py <directory> : pictures for the view Thumbnails (standard library only), and files that only pretend to be some."""
import os, struct, sys, zlib

def png(path, width, height, color, rows=None):
    def chunk(kind, data): return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    line = b"\0" + bytes(color) * (width if rows is None else 1)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(line * (height if rows is None else rows))) + chunk(b"IEND", b""))

d = sys.argv[1]; os.makedirs(d, exist_ok=True); at = lambda n: os.path.join(d, n)
png(at("wide.png"), 400, 200, (200, 30, 30)); png(at("tall ñ.png"), 100, 300, (30, 160, 60)); png(at("small.png"), 20, 10, (40, 60, 200))
png(at("really.jpg"), 300, 300, (230, 180, 40))                 # a PNG, whatever its name says
png(at("huge.png"), 60000, 60000, (1, 2, 3), rows=1)            # claims 3.6 thousand million points
open(at("broken.png"), "wb").write(b"\x89PNG\r\n\x1a\nnothing"); open(at("text.jpg"), "w").write("no picture"); open(at("notes.txt"), "w").write("text")
open(at("draw.svg"), "w").write('<svg xmlns="http://www.w3.org/2000/svg" width="9" height="9"/>')
open(at("empty.png"), "w").close(); os.makedirs(at("dir.png"), exist_ok=True)
