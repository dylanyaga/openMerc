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

#include <vector>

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

#endif
