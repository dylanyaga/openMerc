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


COLOURS = {'green': 0x9CFF9C, 'earth': 0xD8FF90, 'purple': 0xD8A0FF, 'portal': 0xFF7060, 'fire': 0xFFB870, 'torch': 0xFFC078}


def colour_of(name):
    return next((c for word, c in COLOURS.items() if word in name.lower()), 0)


# as the server spreads light (Map::add_light): what stands in the way stops it
def sees(blocked, x, y, tx, ty):
    n = max(abs(tx - x), abs(ty - y))
    return all((round(x + (tx - x) * k / n), round(y + (ty - y) * k / n)) not in blocked for k in range(1, n))


def spread(sources, blocked):
    light = {}
    for (sx, sy), strength in sources.items():
        for y in range(sy - 10, sy + 11):
            for x in range(sx - 10, sx + 11):
                dx, dy = abs(x - sx), abs(y - sy)
                if dx * dx + dy * dy <= 101 and (dx + dy == 0 or sees(blocked, sx, sy, x, y)):
                    light[x, y] = light.get((x, y), 0) + (strength // (max(dx, dy) * (dx + dy)) if dx + dy else strength)
    return light


def main():
    content, cx, cy = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
    kinds, tiles, items, decor, shift = {}, {}, {}, {}, {}
    for f in glob.glob(content + '/item_templates/*.toml'):
        with open(f, 'rb') as file:
            kinds[int(re.match(r'\d+', f.rsplit('/', 1)[1])[0])] = tomllib.load(file)
    with open(content + '/map/legend.toml', 'rb') as file: # what the numbers in the map's files stand for
        legend = {int(number): name for number, name in tomllib.load(file).items()}
    for f in glob.glob(content + '/map/[0-9]*.toml'):
        a, b = map(int, re.findall(r'\d+', f.rsplit('/', 1)[1]))
        if abs(a * 32 + 16 - cx) < 56 and abs(b * 32 + 16 - cy) < 56:
            with open(f, 'rb') as file:
                d = tomllib.load(file)
            for r in range(32):
                for c in range(32):
                    tiles[a * 32 + c, b * 32 + r] = [d[k][r][c] if k in d else 0 for k in ('sprite', 'fsprite', 'flags')]
            for c, r, number, *moved in d.get('decor', []):
                decor[a * 32 + c, b * 32 + r] = legend[number], *moved
            for c, r, *what in d.get('item_shift', []):
                shift[a * 32 + c, b * 32 + r] = what
    for f in glob.glob(content + '/items/*.toml'):
        with open(f, 'rb') as file:
            own = file.read()
        place = [re.search(rb'^%s\s*=\s*(\d+)' % k, own, re.M) for k in (b'x', b'y')]
        if all(place) and (int(place[0][1]), int(place[1][1])) in tiles:
            d = tomllib.loads(own.decode())
            items[d['x'], d['y']] = {**kinds.get(d.get('temp'), {}), **d}
    blocked = {at for at, t in tiles.items() if t[2] & 2}
    lights = [{at: d.get('light', [0, 0])[k] or d.get('light', [0, 0])[0] for at, d in items.items()} for k in (0, 1)]
    lamps = [spread({at: v for at, v in l.items() if v > 0}, blocked) for l in lights]
    near = sorted((abs(x) + abs(y), max(abs(x), abs(y)), x, y) for x in range(-10, 11) for y in range(-10, 11)
                  if 0 < x * x + y * y <= 101)
    near.sort(key=lambda n: n[0] * n[1])
    for y in range(cy - N // 2, cy + N // 2):
        for x in range(cx - N // 2, cx + N // 2):
            floor, foreground, flags = tiles.get((x, y), [0, 0, 0])
            d = items.get((x, y), {})
            sprites = [name or '-' for name in d.get('sprite', ['', ''])]
            day = 256
            if flags >> 2 & 1:
                day = next((256 // (a * b) for a, b, dx, dy in near if not tiles.get((x + dx, y + dy), [0, 0, 4])[2] & 4
                            and sees(blocked, x, y, x + dx, y + dy)), 0)
            print(x, y, legend.get(floor, '-'), legend.get(foreground, '-'), sprites[0], flags >> 2 & 1,
                  *decor.get((x, y), ('-', 0, 0)),
                  *shift.get((x, y), (0, 0)), flags >> 1 & 1, sprites[1] if sprites[1] != '-' else sprites[0], lights[0].get((x, y), 0),
                  lights[1].get((x, y), 0), colour_of(d.get('name', '')), lamps[0].get((x, y), 0), lamps[1].get((x, y), 0),
                  day, int(d.get('driver') in (2, 6, 35, 66) and max(d.get('light', [0])) <= 0), d.get('alpha', 0))


main()
