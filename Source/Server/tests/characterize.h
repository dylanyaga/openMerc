/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * Helpers for the characterisation tests (test_characterize*.cpp): a
 * digest to fold results into, a setup RNG independent of the game's
 * random(), and ways to pick and make up characters and items. Include
 * after testutil.h and the server headers.
 */
#ifndef OPENMERC_TESTS_CHARACTERIZE_H
#define OPENMERC_TESTS_CHARACTERIZE_H

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "app/game.h"
#include "net/connection.h"

/* FNV-1a over ints */
struct Digest {
    unsigned long long h = 0xcbf29ce484222325ULL;

    void add(long long x)
    {
        for (int i = 0; i < 8; i++) {
            h = (h ^ ((unsigned long long)x >> (8 * i) & 0xff)) * 0x100000001b3ULL;
        }
    }
};

/* the characters of a kind in the test world, in number order */
inline std::vector<int> chars_where(bool (*pred)(int cn), size_t limit)
{
    std::vector<int> out;

    for (int cn = 1; cn < MAXCHARS && out.size() < limit; cn++) {
        if (world.chars[cn].used == USE_ACTIVE && pred(cn)) {
            out.push_back(cn);
        }
    }
    return out;
}

/* the sight maps, which init_world() sets up in the server */
inline void ensure_see_map(void)
{
    game().visibility.init();
}

inline bool is_npc(int cn)
{
    return !(world.chars[cn].flags & (CF_PLAYER | CF_BODY));
}

inline std::vector<int> items_in_world(size_t limit)
{
    std::vector<int> out;

    for (int in = 1; in < MAXITEM && out.size() < limit; in++) {
        if (world.items[in].used == USE_ACTIVE) {
            out.push_back(in);
        }
    }
    return out;
}

/* setup values for the stats tests, independent of the game's random() */
struct Rng {
    unsigned long long s;

    explicit Rng(unsigned long long seed) : s(seed)
    {}
    int next(int n) /* 0..n-1 */
    {
        s ^= s << 13;
        s ^= s >> 7;
        s ^= s << 17;
        return (int)(s % (unsigned long long)n);
    }
    int range(int lo, int hi)
    {
        return lo + next(hi - lo + 1);
    }
};

inline void fold_bytes(Digest &d, const void *p, size_t n)
{
    const unsigned char *b = (const unsigned char *)p;

    for (size_t i = 0; i < n; i++) {
        d.h = (d.h ^ b[i]) * 0x100000001b3ULL;
    }
}

/* a made-up item in slot in: a worn item or a spell, with random modifiers */
inline void craft_item(int in, Rng &r, int temp, unsigned long long flags)
{
    struct item &it = world.items[in];

    memset(&it, 0, sizeof(it));
    it.used = USE_ACTIVE;
    it.temp = temp;
    it.flags = flags;
    snprintf(it.name, sizeof(it.name), "Thing %d", in);
    for (int z = 0; z < 5; z++) {
        it.attrib[z][0] = r.range(-20, 20);
        it.attrib[z][1] = r.range(-20, 20);
    }
    for (int k = 0; k < 2; k++) {
        it.hp[k] = r.range(-150, 150);
        it.end[k] = r.range(-150, 150);
        it.mana[k] = r.range(-150, 150);
        it.armor[k] = r.range(-40, 60);
        it.weapon[k] = r.range(-40, 60);
        it.light[k] = r.next(4) ? r.range(-60, 120) : 0;
        it.gethit_dam[k] = r.range(-20, 30);
    }
    for (int z = 0; z < 50; z++) {
        if (r.next(5) == 0) {
            it.skill[z][0] = r.range(-30, 30);
            it.skill[z][1] = r.range(-30, 30);
        }
    }
    it.active = r.next(2) ? r.range(1, 5000) : 0;
    it.sprite_override = r.next(6) == 0 ? r.range(1, 30000) : 0;
}

/* item slots far above anything the item pool hands out */
constexpr int STATS_ITEM1 = MAXITEM - 2000;

/* ---- characters on the map, and what they are told ---- */

/* a fake connection on game().net.connection(nr) that collects what its character is told */
struct Listener {
    int nr;
    Connection &c;
    bool own;
    int cn = 0;

    explicit Listener(int n) : nr(n), c(game().net.connection(n)), own(!game().net.connection(n).tbuf)
    {
        if (own) {
            c.allocate();
        }
        c.sock = 1000000; /* "connected": nothing here reads or writes it */
        c.tptr = 0;
        c.iptr = c.optr = 0;
    }
    void attach(int who)
    {
        cn = who;
        c.usnr = who;
        world.chars[who].player = nr;
    }
    void fold(Digest &d)
    {
        for (int i = 0; i < c.tptr; i++) {
            d.add(c.tbuf[i]);
        }
        c.tptr = 0;
        c.iptr = c.optr = 0;
    }
    /* the text he was told (the log packets: kind, then 15 characters), then forgotten */
    std::string text()
    {
        std::string t;
        for (int p = 0; p + 16 <= c.tptr; p += 16) {
            if (c.tbuf[p] >= SV_LOG0 && c.tbuf[p] <= SV_LOG3) {
                t.append((const char *)c.tbuf + p + 1, 15);
            }
        }
        c.tptr = 0;
        c.iptr = c.optr = 0;
        return t;
    }
    ~Listener()
    {
        if (cn) {
            world.chars[cn].player = 0;
        }
        c.usnr = 0;
        c.sock = 0;
        c.tptr = 0;
        c.iptr = c.optr = 0;
        if (own) {
            free(c.tbuf);
            free(c.obuf);
            c.tbuf = c.obuf = nullptr;
        }
    }
};

inline bool free_tile(int m)
{
    return !world.map[m].ch && !world.map[m].to_ch && !world.map[m].it &&
           !(world.map[m].flags & (MF_MOVEBLOCK | MF_NOFIGHT | MF_ARENA | MF_TAVERN | MF_DEATHTRAP | MF_NOMAGIC));
}

/* put cn (a logged-out player, say) on a free tile near (x, y), by hand */
inline void stand(int cn, int x, int y)
{
    for (int r = 0; r < 20; r++) {
        for (int yy = y - r; yy <= y + r; yy++) {
            for (int xx = x - r; xx <= x + r; xx++) {
                if (xx < 2 || yy < 2 || xx >= MAPX - 2 || yy >= MAPY - 2) {
                    continue;
                }
                int m = xx + yy * MAPX;
                if (free_tile(m)) {
                    world.chars[cn].used = USE_ACTIVE;
                    world.chars[cn].x = world.chars[cn].tox = xx;
                    world.chars[cn].y = world.chars[cn].toy = yy;
                    world.map[m].ch = cn;
                    return;
                }
            }
        }
    }
    FAIL("no free tile near ", x, ",", y);
}

/* put cn exactly on tile m (whoever stands there steps aside), else near it */
inline void stand_on(int cn, int m)
{
    if (int other = world.map[m].ch; other && other != cn && world.chars[other].x + world.chars[other].y * MAPX == m) {
        world.map[m].ch = 0;
        stand(other, m % MAPX + 8, m / MAPX);
    }
    if (!world.map[m].ch && !world.map[m].to_ch && !(world.map[m].flags & MF_MOVEBLOCK)) {
        world.chars[cn].used = USE_ACTIVE;
        world.chars[cn].x = world.chars[cn].tox = m % MAPX;
        world.chars[cn].y = world.chars[cn].toy = m / MAPX;
        world.map[m].ch = cn;
        return;
    }
    stand(cn, m % MAPX, m / MAPX);
}

/* move cn (standing on the map) next to co if there is room: true if moved */
inline bool move_next_to(int cn, int co)
{
    int m = world.chars[co].x + world.chars[co].y * MAPX;
    for (int o : {1, -1, MAPX, -MAPX, 2, -2, 2 * MAPX, -2 * MAPX}) {
        if (!world.map[m + o].ch && !world.map[m + o].to_ch && !(world.map[m + o].flags & MF_MOVEBLOCK)) {
            int old = world.chars[cn].x + world.chars[cn].y * MAPX;
            if (world.map[old].ch == (unsigned)cn) {
                world.map[old].ch = 0;
            }
            world.chars[cn].x = world.chars[cn].tox = (m + o) % MAPX;
            world.chars[cn].y = world.chars[cn].toy = (m + o) / MAPX;
            world.map[m + o].ch = cn;
            return true;
        }
    }
    return false;
}

/* a tile with these flags (and none of the blocking ones) */
inline int tile_with(unsigned long long flags)
{
    for (int m = MAPX * 5; m < MAPX * (MAPY - 5); m++) {
        if ((world.map[m].flags & flags) == flags && !world.map[m].ch && !world.map[m].it &&
            !(world.map[m].flags & (MF_MOVEBLOCK | MF_TAVERN | MF_DEATHTRAP))) {
            return m;
        }
    }
    return 0;
}

inline std::vector<int> the_players(void)
{
    std::vector<int> out;
    for (int cn = 1; cn < MAXCHARS; cn++) {
        if (world.chars[cn].used != USE_EMPTY && (world.chars[cn].flags & CF_PLAYER)) {
            out.push_back(cn);
        }
    }
    return out;
}

inline void fold_char(Digest &d, int cn)
{
    fold_bytes(d, &world.chars[cn], sizeof(world.chars[cn]));
}

/* the log lines in file, each without its time (up to the first ": ");
   returns how many there were */
inline int fold_log_lines(Digest &d, const std::string &file)
{
    std::string text = read_file(file);
    size_t pos = 0;
    int lines = 0;
    while (pos < text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) {
            end = text.size();
        }
        std::string line = text.substr(pos, end - pos);
        size_t cut = line.find(": "); /* after the time */
        line = cut == std::string::npos ? line : line.substr(cut + 2);
        for (char ch : line) {
            d.add(ch);
        }
        d.add('\n');
        lines++;
        pos = end + 1;
    }
    return lines;
}

/* the same, then the number of lines */
inline void fold_log(Digest &d, const std::string &file)
{
    d.add(fold_log_lines(d, file));
}

#endif
