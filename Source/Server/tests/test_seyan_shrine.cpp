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
 * The Seyan'Du shrines (kinds/shrines.cpp, seyan_shrine_use): each placed shrine has its own bit; visiting one sets
 * it for the character, and the message says how many of the shrines there are, counted from the shrines placed in
 * the world (the editor can add more), while the sword's damage keeps growing by 4 for each one found.
 */
#include "testutil.h"

#include "core/server.h"
#include "app/game.h"
#include "game/items/item_data.h"
#include "game/items/kinds/item_kind.h"
#include "characterize.h"

namespace {
/* the bits of the shrines placed in the world */
unsigned int placed_bits()
{
    unsigned int bits = 0;
    for (Item it : Item::all()) {
        if (it->used == USE_ACTIVE && it->driver == IDR_SEYANSHRINE) {
            bits |= SeyanShrineData(it).bit();
        }
    }
    return bits;
}
/* the character's sword (the shrine hands it to the cursor or the pack) */
Item sword_of(int pl)
{
    for (Item it : Item::all()) {
        if (it->used == USE_ACTIVE && it->driver == IDR_SEYANSWORD && SeyanSwordData(it).owner() == (unsigned int)pl) {
            return it;
        }
    }
    return Item(0);
}
int count(unsigned int bits)
{
    int n = 0;
    for (; bits; bits >>= 1) {
        n += bits & 1;
    }
    return n;
}
} // namespace

TEST_CASE("seyan shrines: the message counts the shrines placed in the world")
{
    OpenWorld w;
    srandom(1);
    game().item_pool.init();
    Listener la(MAXPLAYER - 2);
    const int pl = 1;
    la.attach(pl);
    Character c(pl);
    c->kindred |= KIN_SEYAN_DU;
    c->luck = 100;
    c->data[CHD_SEYANSHRINES] = 0;

    /* two shrines of our own, on bits nobody else uses */
    const unsigned int taken = placed_bits();
    unsigned int free_bits[2] = {0, 0};
    for (unsigned int bit = 1, found = 0; bit && found < 2; bit <<= 1) {
        if (!(taken & bit)) {
            free_bits[found++] = bit;
        }
    }
    REQUIRE(free_bits[1] != 0);
    const int a = STATS_ITEM1 + 10, b = STATS_ITEM1 + 11;
    for (int n : {a, b}) {
        world.items[n].used = USE_ACTIVE;
        world.items[n].driver = IDR_SEYANSHRINE;
    }
    SeyanShrineData(Item(a)).set_bit(free_bits[0]);
    SeyanShrineData(Item(b)).set_bit(free_bits[1]);
    const int total = count(placed_bits());
    CHECK(total == count(taken) + 2);

    item_kind(IDR_SEYANSHRINE).use(c, Item(a));
    std::string text = la.text();
    CHECK(text.find("You found a new shrine of Kwai!") != std::string::npos);
    CHECK(text.find("You have visited 1 of the " + std::to_string(total) + " shrines of Kwai.") != std::string::npos);
    REQUIRE(sword_of(pl).nr());
    c->worn[WN_RHAND] = (unsigned int)sword_of(pl).nr(); /* wielded, so the next visits keep it */
    CHECK(sword_of(pl)->weapon[0] == 15 + 1 * 4);

    item_kind(IDR_SEYANSHRINE).use(c, Item(b));
    text = la.text();
    CHECK(text.find("You have visited 2 of the " + std::to_string(total) + " shrines of Kwai.") != std::string::npos);
    CHECK(sword_of(pl)->weapon[0] == 15 + 2 * 4);

    /* the same shrine again finds nothing new */
    item_kind(IDR_SEYANSHRINE).use(c, Item(b));
    text = la.text();
    CHECK(text.find("new shrine") == std::string::npos);
    CHECK(text.find("You have visited 2 of the") != std::string::npos);

    /* a shrine taken off the map is not counted any more */
    world.items[b].used = USE_EMPTY;
    item_kind(IDR_SEYANSHRINE).use(c, Item(a));
    text = la.text();
    CHECK(text.find("of the " + std::to_string(total - 1) + " shrines of Kwai.") != std::string::npos);
}
