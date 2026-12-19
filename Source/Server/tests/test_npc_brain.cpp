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
 * The NPC brains and sights by number (npc_brain.cpp).
 */
#include "testutil.h"

#include <string.h>

#include "core/server.h"
#include "core/entity.h"
#include "game/npc/brains/npc_brain.h"
#include "game/npc/brains/stunrun_brain.h"
#include "game/npc/brains/generic_brain.h"
#include "game/npc/brains/city_attack_brain.h"
#include "game/npc/brains/malte_brain.h"
#include "game/npc/sights/npc_sight.h"
#include "game/npc/sights/city_guard_sight.h"
#include "game/npc/frust.h"

#include "characterize.h"

TEST_CASE("npc brains: one per NSP_ number, the generic one for none, one that logs for the rest")
{
    CHECK(dynamic_cast<const GenericBrain *>(&npc_brain(NSP_NONE)));
    CHECK(dynamic_cast<const StunrunBrain *>(&npc_brain(NSP_STUNRUN)));
    CHECK(dynamic_cast<const CityAttackBrain *>(&npc_brain(NSP_CITYATTACK)));
    CHECK(dynamic_cast<const MalteBrain *>(&npc_brain(NSP_MALTE)));
    const NpcBrain *unknown = &npc_brain(4);
    CHECK_FALSE(dynamic_cast<const GenericBrain *>(unknown));
    CHECK_FALSE(dynamic_cast<const StunrunBrain *>(unknown));
    CHECK_FALSE(dynamic_cast<const CityAttackBrain *>(unknown));
    CHECK_FALSE(dynamic_cast<const MalteBrain *>(unknown));
    CHECK(&npc_brain(-1) == unknown);
    CHECK(&npc_brain(1000) == unknown);
}

TEST_CASE("npc sights: the two city guards have one, the property-only sub-drivers none")
{
    CHECK(dynamic_cast<const CityGuardSight *>(npc_sight(NSS_OUTPOSTGUARD)));
    CHECK(dynamic_cast<const CityGuardSight *>(npc_sight(NSS_CITYGUARD)));
    CHECK(npc_sight(NSS_OUTPOSTGUARD) != npc_sight(NSS_CITYGUARD));
    CHECK(npc_sight(NSS_SHIVA) == nullptr); /* a property, checked elsewhere */
    CHECK(npc_sight(NSS_FLAME) == nullptr);
    CHECK(npc_sight(NSS_UNIQUEWARN) == nullptr);
    CHECK(npc_sight(NSS_NONE) == nullptr);
    CHECK(npc_sight(6) == nullptr);
    CHECK(npc_sight(-1) == nullptr);
}

TEST_CASE("npc frustration: the offsets around the goal by the counter's base-5 digits")
{
    /* the old get_frust_x_off/get_frust_y_off: f % 5 and (f / 5) % 5 read as 0, 1, -1, 2, -2 */
    static const int table[5] = {0, 1, -1, 2, -2};
    for (int f = -30; f < 200; f++) {
        INFO("f = ", f);
        int dx = f % 5, dy = (f / 5) % 5;
        CHECK(frust_x(f) == (dx >= 0 ? table[dx] : 0));
        CHECK(frust_y(f) == (dy >= 0 ? table[dy] : 0));
    }
}

/* an evil NPC looting a grave right of it: the two-handed rule in equip_item */
struct GraveLooting {
    OpenWorld w;
    int npc = 0, body = 0, grave = 0;
    int sword = 0, torch = 0;

    /* a plain item: no requirements or bonuses, value only */
    static int item(int placement, int value)
    {
        Item it = Item::create(IT_REDFLOWER);
        REQUIRE(it);
        struct item &r = world.items[it.nr()];
        memset(r.attrib, 0, sizeof(r.attrib));
        memset(r.skill, 0, sizeof(r.skill));
        memset(r.hp, 0, sizeof(r.hp));
        memset(r.end, 0, sizeof(r.end));
        memset(r.mana, 0, sizeof(r.mana));
        r.weapon[0] = r.armor[0] = 0;
        r.damage_state = 0;
        r.placement = placement;
        r.value = value;
        return it.nr();
    }

    GraveLooting()
    {
        game().item_pool.init();
        ensure_see_map();
        for (int cn = first_npc(); cn < MAXCHARS && !body; cn++) {
            const struct character &c = world.chars[cn];
            if (c.used == USE_ACTIVE && !(c.flags & (CF_PLAYER | CF_BODY)) && c.temp != CT_COMPANION &&
                c.npc.special == NSP_NONE) {
                (npc ? body : npc) = cn;
            }
        }
        REQUIRE(body);
        int m0 = 0; /* a free tile with a free one right of it, well inside the map */
        for (int m = 80 * MAPX; m < (MAPY - 80) * MAPX && !m0; m++) {
            if (m % MAPX >= 80 && m % MAPX < MAPX - 80 && free_tile(m) && free_tile(m + 1)) {
                m0 = m;
            }
        }
        REQUIRE(m0);
        for (int y = m0 / MAPX - 3; y <= m0 / MAPX + 3; y++) {
            for (int x = m0 % MAPX - 3; x <= m0 % MAPX + 3; x++) {
                world.map[x + y * MAPX].light = 200;
            }
        }
        struct character &c = world.chars[npc];
        world.map[c.x + c.y * MAPX].ch = 0;
        stand_on(npc, m0);
        c.dir = DX_RIGHT;
        c.alignment = -50;
        c.flags |= CF_ISLOOTING;
        c.citem = 0;
        memset(c.worn, 0, sizeof(c.worn));
        memset(c.item, 0, sizeof(c.item));
        memset(c.npc_state.graves_seen, 0, sizeof(c.npc_state.graves_seen));
        world.globals->flags |= GF_LOOTING;

        struct character &b = world.chars[body];
        memset(b.worn, 0, sizeof(b.worn));
        memset(b.item, 0, sizeof(b.item));
        b.gold = 0;
        grave = Item::create(IT_TOMBSTONE).nr();
        REQUIRE(grave);
        world.items[grave].driver = IDR_TOMB;
        world.items[grave].data[IDD_TOMB_BODY] = body;
        world.map[m0 + 1].it = grave;
        world.items[grave].x = (m0 + 1) % MAPX;
        world.items[grave].y = (m0 + 1) / MAPX;
        world.items[grave].carried = 0;

        sword = item(PL_WEAPON, 1000);
        torch = item(PL_SHIELD, 1000);
    }
    void wear(int cn, int slot, int in)
    {
        world.chars[cn].worn[slot] = in;
        world.items[in].carried = cn;
    }
    void loot()
    {
        npc_brain(NSP_NONE).low(Character(npc).as_npc());
    }
    /* the last count backpack slots taken by worthless items (the free
       ones first) */
    void fill_backpack(int count)
    {
        for (int n = MAXINV - count; n < MAXINV; n++) {
            world.chars[npc].item[n] = item(0, 0);
            world.items[world.chars[npc].item[n]].carried = npc;
        }
    }
    int backpack_used()
    {
        int used = 0;
        for (int n = 0; n < MAXINV; n++) {
            used += world.chars[npc].item[n] != 0;
        }
        return used;
    }
    bool in_backpack(int in)
    {
        for (int n = 0; n < MAXINV; n++) {
            if (v(world.chars[npc].item[n]) == (unsigned)in) {
                return true;
            }
        }
        return false;
    }
};

TEST_CASE("npc brains: a looted two-handed weapon better than the sword also puts the torch away")
{
    GraveLooting g;
    g.wear(g.npc, WN_RHAND, g.sword);
    g.wear(g.npc, WN_LHAND, g.torch);
    int twohander = GraveLooting::item(PL_WEAPON | PL_TWOHAND, 2000);
    g.wear(g.body, WN_RHAND, twohander);

    g.loot();
    CHECK(v(world.chars[g.npc].worn[WN_RHAND]) == twohander);
    CHECK(v(world.chars[g.npc].worn[WN_LHAND]) == 0);
    CHECK(g.in_backpack(g.sword));
    CHECK(g.in_backpack(g.torch));
    CHECK(v(world.chars[g.npc].citem) == 0);
    CHECK(v(world.chars[g.body].worn[WN_RHAND]) == 0);
}

TEST_CASE("npc brains: a looted two-handed weapon no better than the sword is left in the grave")
{
    GraveLooting g;
    g.wear(g.npc, WN_RHAND, g.sword);
    g.wear(g.npc, WN_LHAND, g.torch);
    int twohander = GraveLooting::item(PL_WEAPON | PL_TWOHAND, 1000);
    g.wear(g.body, WN_RHAND, twohander);

    g.loot();
    CHECK(v(world.chars[g.npc].worn[WN_RHAND]) == g.sword);
    CHECK(v(world.chars[g.npc].worn[WN_LHAND]) == g.torch);
    CHECK(v(world.chars[g.body].worn[WN_RHAND]) == twohander);
}

TEST_CASE("npc brains: an empty right hand takes a looted two-handed weapon and puts the torch away")
{
    GraveLooting g;
    g.wear(g.npc, WN_LHAND, g.torch);
    int twohander = GraveLooting::item(PL_WEAPON | PL_TWOHAND, 10);
    g.wear(g.body, WN_RHAND, twohander);

    g.loot();
    CHECK(v(world.chars[g.npc].worn[WN_RHAND]) == twohander);
    CHECK(v(world.chars[g.npc].worn[WN_LHAND]) == 0);
    CHECK(g.in_backpack(g.torch));
}

TEST_CASE("npc brains: a looted two-handed weapon needs backpack room for both hands' items")
{
    GraveLooting g;
    g.wear(g.npc, WN_RHAND, g.sword);
    g.wear(g.npc, WN_LHAND, g.torch);
    g.fill_backpack(MAXINV - 1); /* one free slot: not enough */
    int twohander = GraveLooting::item(PL_WEAPON | PL_TWOHAND, 2000);
    g.wear(g.body, WN_RHAND, twohander);

    g.loot();
    CHECK(v(world.chars[g.npc].worn[WN_RHAND]) == g.sword);
    CHECK(v(world.chars[g.npc].worn[WN_LHAND]) == g.torch);
    CHECK(v(world.chars[g.npc].item[0]) == 0);
    CHECK(v(world.chars[g.body].worn[WN_RHAND]) == twohander);
}

TEST_CASE("npc brains: a looted torch stays in the grave under a two-handed weapon")
{
    GraveLooting g;
    int twohander = GraveLooting::item(PL_WEAPON | PL_TWOHAND, 2000);
    g.wear(g.npc, WN_RHAND, twohander);
    int torch = GraveLooting::item(PL_SHIELD, 1000);
    g.wear(g.body, WN_LHAND, torch);

    g.loot();
    CHECK(v(world.chars[g.npc].worn[WN_RHAND]) == twohander);
    CHECK(v(world.chars[g.npc].worn[WN_LHAND]) == 0);
    CHECK(v(world.chars[g.body].worn[WN_LHAND]) == torch);
}

TEST_CASE("npc brains: a looted torch goes into a free left hand beside a one-handed sword")
{
    GraveLooting g;
    g.wear(g.npc, WN_RHAND, g.sword);
    int torch = GraveLooting::item(PL_SHIELD, 1000);
    g.wear(g.body, WN_LHAND, torch);

    g.loot();
    CHECK(v(world.chars[g.npc].worn[WN_LHAND]) == torch);
    CHECK(v(world.chars[g.body].worn[WN_LHAND]) == 0);
    CHECK(v(world.chars[g.npc].worn[WN_RHAND]) == g.sword);
    CHECK(g.backpack_used() == 0);
}

TEST_CASE("npc brains: a looted better one-handed sword keeps the torch")
{
    GraveLooting g;
    g.wear(g.npc, WN_RHAND, g.sword);
    g.wear(g.npc, WN_LHAND, g.torch);
    int better = GraveLooting::item(PL_WEAPON, 2000);
    g.wear(g.body, WN_RHAND, better);

    g.loot();
    CHECK(v(world.chars[g.npc].worn[WN_RHAND]) == better);
    CHECK(v(world.chars[g.npc].worn[WN_LHAND]) == g.torch);
    CHECK(g.in_backpack(g.sword));
    CHECK(g.backpack_used() == 1);
}

TEST_CASE("npc brains: a looted two-handed weapon with just enough backpack room")
{
    for (bool sword : {true, false}) {
        INFO("a sword in the right hand: ", sword);
        GraveLooting g;
        if (sword) {
            g.wear(g.npc, WN_RHAND, g.sword);
        }
        g.wear(g.npc, WN_LHAND, g.torch);
        g.fill_backpack(MAXINV - (sword ? 2 : 1));
        int twohander = GraveLooting::item(PL_WEAPON | PL_TWOHAND, 2000);
        g.wear(g.body, WN_RHAND, twohander);

        g.loot();
        CHECK(v(world.chars[g.npc].worn[WN_RHAND]) == twohander);
        CHECK(v(world.chars[g.npc].worn[WN_LHAND]) == 0);
        CHECK(g.in_backpack(g.torch));
        CHECK(g.in_backpack(g.sword) == sword);
        CHECK(g.backpack_used() == MAXINV);
    }
}

TEST_CASE("npc brains: a better looted item with the backpack full leaves the worn one worn and the hand empty")
{
    /* storing the worn item failed and left it in the hand as well as
       worn; the next item looted then threw the hand's item away, so the
       worn slot pointed at an empty item */
    GraveLooting g;
    g.wear(g.npc, WN_RHAND, g.sword);
    g.fill_backpack(MAXINV);
    int better = GraveLooting::item(PL_WEAPON, 2000);
    int ring = GraveLooting::item(PL_RING, 10);
    g.wear(g.body, WN_RHAND, better);
    g.wear(g.body, WN_RRING, ring);

    g.loot();
    CHECK(v(world.chars[g.npc].worn[WN_RHAND]) == g.sword);
    CHECK(v(world.items[g.sword].used) == USE_ACTIVE);
    CHECK(v(world.chars[g.npc].citem) == 0);
    CHECK(v(world.chars[g.body].worn[WN_RHAND]) == better);
    bool ring_taken =
            world.chars[g.npc].worn[WN_RRING] == (unsigned)ring || world.chars[g.npc].worn[WN_LRING] == (unsigned)ring;
    CHECK(ring_taken);
}
