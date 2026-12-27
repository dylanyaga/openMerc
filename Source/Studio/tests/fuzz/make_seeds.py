# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

"""The fuzzers' starting inputs: a tiny pack of each kind, and one real content file for each reader.
usage: make_seeds.py PACK_DIR CONTENT_DIR"""
import glob
import os
import struct
import sys
import zlib


def png(w, h):
    def chunk(tag, body):
        return struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag + body))

    rows = b"".join(b"\0" + bytes((90, 120, 60, 200)) * w for _ in range(h))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))


def bmp(w, h):
    row = bytes((60, 120, 90)) * w
    row += b"\0" * (-len(row) % 4)
    body = row * h
    return (b"BM" + struct.pack("<IHHI", 54 + len(body), 0, 0, 54)
            + struct.pack("<IiiHHIIiiII", 40, w, h, 1, 24, 0, len(body), 0, 0, 0, 0) + body)


def pack(kind, index, data):
    return bytes((kind,)) + struct.pack("<H", len(index)) + index + data


def write(folder, name, data):
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, name), "wb") as f:
        f.write(data)


packs, content = sys.argv[1], sys.argv[2]
gx00 = struct.pack("<3i", 0, 0, 0) + struct.pack("<3i", 4, 4, 0)
write(packs, "gx00", pack(0, gx00, struct.pack("<16H", *([0xF81F, 0x07E0] * 8))))
write(packs, "pnglib", pack(1, struct.pack("<2i", 0, 4), b"\0" * 4 + png(4, 4)))
write(packs, "png", pack(2, b"", png(4, 4)))
write(packs, "bmp", pack(3, b"", bmp(4, 4)))

texts = os.path.join(os.path.dirname(packs), "content")
art = b'34768 = "things/lamp"\n34769 = "things/lamp.lit.1"\n\nplays = 6\nlit.flame = 5\nlit.2.light = "wall"\n'
write(texts, "art", bytes((0,)) + art)
for reader, pattern in enumerate(("items/*.toml", "char_templates/*.toml", "map/*.toml", "zones/*.toml",
                                  "areas.toml", "recipes/*.toml"), start=1):
    files = sorted(glob.glob(os.path.join(content, pattern)), key=os.path.getsize)
    if files:
        with open(files[len(files) // 2 if reader != 3 else 0], "rb") as f:
            write(texts, "reader%d" % reader, bytes((reader,)) + f.read()[:60000])
write(texts, "nested", bytes((1,)) + b"x = " + b"[" * 60000)
