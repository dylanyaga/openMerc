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
