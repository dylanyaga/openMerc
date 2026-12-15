/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Some ground sprites stand for a whole family: painting one in build mode puts down one of its variants, so a
   field is not a printed pattern. The rule is the server's build mode (Builder::drop) and Studio's floor brush. */
#pragma once

#include <vector>

/* The sprite that painting `base` at tile (x, y) puts down. `random(n)` gives a number 0..n-1 and is called once for
   a family that is picked at random and not at all for any other sprite (the server's generator must give the same
   numbers in the same order as before). */
template <typename Random> int ground_variant(int base, int x, int y, Random random)
{
    switch (base) {
    case 1003: { /* jungle: 1003 and 1005..1007 */
        const int n = base + (int)random(4);

        return n > 1003 ? n + 1 : n;
    }
    case 542: /* street */
        return base + (int)random(9);
    case 551: /* grass */
        return base + (int)random(4);
    case 133: /* parquet */
        return base + (int)random(9);
    case 142: /* parquet */
        return base + (int)random(4);
    case 170: /* stone */
        return base + (int)random(6);
    case 704: {
        static const int tab[4] = {704, 659, 660, 688};

        return tab[random(4)];
    }
    case 950:
        return base + (int)random(9);
    case 959: /* the 3 x 3 pattern follows the tile */
        return base + (x % 3) * 3 + (y % 3);
    case 16670:
        return base + (int)random(4);
    case 16933: {
        static const int tab[4] = {16933, 16957, 16958, 16959};

        return tab[random(4)];
    }
    }
    return base;
}

/* The sprites a base sprite can turn into, the base first: what ground_variant() can return for it. Every family
   ground_variant() knows is here (a test checks that nothing else comes out of it). */
struct GroundFamily {
    int base;
    std::vector<int> sprites;
    const char *name;
    bool at_random; /* false: the sprite follows the tile (959), the rest are picked at random */
};

inline const std::vector<GroundFamily> &ground_families()
{
    static const std::vector<GroundFamily> families = [] {
        std::vector<GroundFamily> f;
        auto run = [&f](int base, int first, int count, const char *name, bool at_random = true) {
            GroundFamily g{base, {}, name, at_random};

            for (int i = 0; i < count; i++) {
                g.sprites.push_back(first + i);
            }
            f.push_back(g);
        };

        run(1003, 1003, 1, "jungle");
        f.back().sprites = {1003, 1005, 1006, 1007};
        run(542, 542, 9, "street");
        run(551, 551, 4, "grass");
        run(133, 133, 9, "parquet");
        run(142, 142, 4, "parquet");
        run(170, 170, 6, "stone");
        f.push_back({704, {704, 659, 660, 688}, "ground", true});
        run(950, 950, 9, "ground");
        run(959, 959, 9, "ground pattern", false);
        run(16670, 16670, 4, "ground");
        f.push_back({16933, {16933, 16957, 16958, 16959}, "ground", true});
        return f;
    }();

    return families;
}

/* the family a sprite belongs to (as its base or as one of the variants), or nullptr */
inline const GroundFamily *ground_family_of(int sprite)
{
    for (const GroundFamily &g : ground_families()) {
        for (int s : g.sprites) {
            if (s == sprite) {
                return &g;
            }
        }
    }
    return nullptr;
}
