# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# The tiles round a place of the shipped map, for the drawing bench (tests/bench/run.sh):
#   map_tiles.py CONTENT_FOLDER X Y > FILE     one line per tile: x y floor foreground item roofed decor right down item-right item-down
import glob
import re
import sys
import tomllib

N = 56  # TILEX (Common/sizes.h)


def main():
    content, cx, cy = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
    tiles, items, decor, shift = {}, {}, {}, {}
    for f in glob.glob(content + '/map/*.toml'):
        a, b = map(int, re.findall(r'\d+', f.rsplit('/', 1)[1]))
        if abs(a * 32 + 16 - cx) < 48 and abs(b * 32 + 16 - cy) < 48:
            with open(f, 'rb') as file:
                d = tomllib.load(file)
            for r in range(32):
                for c in range(32):
                    tiles[a * 32 + c, b * 32 + r] = [d[k][r][c] if k in d else 0 for k in ('sprite', 'fsprite', 'flags')]
            for c, r, *what in d.get('decor', []):
                decor[a * 32 + c, b * 32 + r] = what
            for c, r, *what in d.get('item_shift', []):
                shift[a * 32 + c, b * 32 + r] = what
    for f in glob.glob(content + '/items/*.toml'):
        with open(f, 'rb') as file:
            d = tomllib.load(file)
        if (d.get('x'), d.get('y')) in tiles:
            items[d['x'], d['y']] = d.get('sprite', [0])[0]
    for y in range(cy - N // 2, cy + N // 2):
        for x in range(cx - N // 2, cx + N // 2):
            floor, foreground, flags = tiles.get((x, y), [0, 0, 0])
            print(x, y, floor, foreground, items.get((x, y), 0), flags >> 2 & 1, *decor.get((x, y), (0, 0, 0)),
                  *shift.get((x, y), (0, 0)))


main()
