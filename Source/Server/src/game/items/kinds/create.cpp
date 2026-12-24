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
 * Item kinds (game/items/kinds/item_kind.h): chests, tombstones, candles and others that
 * hand out or take items.
 */
#include "core/server.h"
#include "game/items/kinds/kinds.h"
#include "game/items/items.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/effects/effect_kind.h"
#include "game/npc/driver.h"
#include "core/entity.h"
#include "game/characters/shop.h"
#include "game/skills/skill_driver.h"

static int create_item_use(Character c, Item it)
{
    int n;
    if (it->active) {
        return 0;
    }

    n = CreateData(it).template_nr();

    if (n <= 0 || n >= MAXTITEM) {
        return 0;
    }

    Item made = Item::create(n);

    if (!hand_over(c, it, made, "Your backpack is full, so you can't take the %s.\n")) {
        return 0;
    }

    if (CreateData(it).personal() && it->driver == IDR_PERSONALCHEST) {
        char buf[300];

        c.log(0, "You feel yourself form a magical connection with the %s.\n", made->reference);
        PersonalData(made).set_owner(c.nr());

        snprintf(buf, sizeof(buf), "%s Engraved in it are the letters \"%s\".", made->description, c->name);
        if (strlen(buf) < 200) {
            copy_text(made->description, buf);
        }
    }

    if (it->driver == IDR_ATTACKTRIGGER) {
        game().map.notice_hit_me(c, it->x, it->y);
    }

    return 1;
}

static int gold_chest_use(Character c, Item it)
{
    int n;
    if (it->active) {
        return 0;
    }

    n = GoldChestData(it).amount();

    c.log(1, "You got a %dG.\n", n);
    chlog(c.nr(), "Got %dG from %s", n, it->name);
    c->gold += n * 100;

    return 1;
}

static int treasure_chest_use(Character c, Item it)
{
    int in2, n;
    if (it->active) {
        return 0;
    }

    for (n = 0; n < 10; n++) {
        if (!it.data(n)) {
            break;
        }
    }
    if (n == 0) {
        return 0;
    }

    n = RANDOM(n);
    n = it.data(n);

    if (n <= 0 || n >= MAXTITEM) {
        return 0;
    }

    switch (n) {
    case IT_BRONZE_HELMET:
    case IT_BRONZE_ARMOR:
    case IT_STEEL_HELMET:
    case IT_STEEL_ARMOR:
    case IT_GOLDEN_HELMET:
    case IT_GOLDEN_ARMOR:
    case IT_CRYSTAL_HELMET:
    case IT_CRYSTAL_ARMOR:
    case IT_TITANIUM_HELMET:
    case IT_TITANIUM_ARMOR:
    case IT_EMERALD_HELMET:
    case IT_EMERALD_ARMOR:
        in2 = create_special_item(n);
        break;

    default:
        in2 = Item::create(n).nr();
        break;
    }

    Item found(in2);
    if (!found) {
        c.log(1, "It's empty...\n");
        return 1;
    }

    if (!hand_over(c, it, found, "Your backpack is full, so you can't take anything.\n")) {
        return 0;
    }

    return 1;
}

static int tomb_use(Character c, Item it)
{
    Character body(TombData(it).body());
    int owner = body->corpse.owner;
    const Shop grave(body);

    // prevent graverobbing by the unauthorized (who fetches a quest's thing sees no other)
    if (!grave.may_search(c) && !grave.has_quest_item_for(c)) {
        c.log(0,
              "This is %s's grave, not yours. "
              "You may only search it with %s permission.\n",
              Character(owner)->name, Character(owner).his_her());
        if (body.active() && Character(owner)->x) {
            Character(owner).log(0,
                                 "%s just tried to search your grave. "
                                 "You must #ALLOW %s if you want %s to.\n",
                                 c->name, c->name, Character(c.nr()).him_her());
        }
        return 0;
    }

    c.log(1, "You search the remains of %s.\n", body->reference);
    c.look_at(body, 0, 0, 1);
    return 1;
}

static int trash_can_use(Character c, Item it)
{
    int in2, val;
    /* if no character, do nothing */

    if (c.hand().empty()) {
        c.log(1, "You feel that you could dispose of unwanted items in this digusting garbage can.\n");
        return 0;
    }
    if (c.hand().holds_money()) {
        val = c.hand().money();
        c.hand().clear();

        c.log(1, "You disposed of %u gold and %u silver.\n", val / 100, val % 100);
    } else {
        in2 = c.hand().item().nr();
        c.hand().clear();
        Item(in2)->used = USE_EMPTY;
        /* JC, 000615: set item in hand to nothing, effectively destroying it */

        c.log(1, "You disposed of the %s.\n", Item(in2)->reference);
    }

    return 1;
}

static int water_pot_use(Character c, Item it)
{
    int n, in3;
    if (it->active) {
        return 0;
    }

    if ((in3 = c.hand().item().nr()) == 0) {
        return 0;
    }
    Item water(in3);
    if (water->temp != WaterPotData(it).needs()) {
        return 0;
    }

    n = WaterPotData(it).template_nr();

    if (n <= 0 || n >= MAXTITEM) {
        return 0;
    }

    Item made = Item::create(n);

    if (!hand_over(c, it, made, "Your backpack is full, so you can't take the %s.\n")) {
        return 0;
    }

    water->used = USE_EMPTY;
    c.hand().clear();

    return 1;
}

static int stone_pile_use(Character c, Item it)
{
    int x, y, m, level, tmp, chance;
    static int find[] = {361, 361, 339, 342, 345, 339, 342, 345, 359, 359, // silver, small jewels, skeleton
                         361, 361, 339, 342, 345, 339, 342, 345, 359, 359, // silver, small jewels, skeleton
                         361, 361, 339, 342, 345, 339, 342, 345, 359, 359, // silver, small jewels, skeleton

                         361, 361, 361, 340, 343, 346, 371, 371, 371, 371, // silver, med jewels, golem
                         361, 361, 361, 340, 343, 346, 371, 371, 371, 371, // silver, med jewels, golem
                         361, 361, 361, 340, 343, 346, 371, 371, 371, 371, // silver, med jewels, golem

                         360, 341, 344, 347, 372, 372, 372, 487, 372, 372,  // gold, big jewels, gargoyle
                         360, 341, 344, 347, 372, 372, 372, 488, 372, 372,  // gold, big jewels, gargoyle
                         360, 341, 344, 347, 372, 372, 372, 489, 372, 372}; // gold, big jewels, gargoyle

    if (it->active) {
        return 0;
    }

    // destroy this object
    it->used = USE_EMPTY;
    x = it->x;
    y = it->y;
    m = XY2M(x, y);
    level = StonePileData(it).level();
    Tile(m)->it = 0;

    // decide what the player's gonna find
    chance = 6;
    if (c->luck < 0) {
        chance++;
    }
    if (c->luck <= -100) {
        chance++;
    }
    if (c->luck <= -500) {
        chance++;
    }
    if (c->luck <= -1000) {
        chance++;
    }
    if (c->luck <= -2000) {
        chance++;
    }
    if (c->luck <= -3000) {
        chance++;
    }
    if (c->luck <= -4000) {
        chance++;
    }
    if (c->luck <= -6000) {
        chance++;
    }
    if (c->luck <= -8000) {
        chance++;
    }
    if (c->luck <= -10000) {
        chance++;
    }

    if (!RANDOM(chance)) // something there?
    {
        tmp = RANDOM(30) + level * 30;
        tmp = find[tmp];

        // create it and give it to player (unless it's the monster, then have it attack)
        Item found = Item::create_or_log(tmp, "stone_pile_use");
        if (!found) {
            return 1;
        }
        if (found->flags & IF_TAKE) // takeable object?
        {
            c.log(0, "You've found a %s!\n", found->reference);
            c.receive(found);
        } else // no? then it's an object which creates a monster
        {
            found.drop_at(x, y);
            fx_add_effect(FX_ITEMANIM, 16, found.nr(), found.data(0), 0);
        }
    }
    return 1;
}

static int candle_use(Character c, Item it)
{
    return 1; /* Item::use() lights it (IF_USEACTIVATE) */
}

namespace {

/* chests, flowers, the personal chest, the silver candle: hand out an item (item_create.cpp) */
const UserKind create_item{{.use_by = create_item_use}};
/* treasure chest with gold (item_create.cpp) */
const UserKind gold_chest{{.use_by = gold_chest_use}};
/* treasure chests (item_create.cpp) */
const UserKind treasure_chest{{.use_by = treasure_chest_use}};
/* tombstone holding a dead player's items (item_create.cpp) */
const UserKind tomb{{.use_by = tomb_use}};
/* trash can (item_create.cpp) */
const UserKind trash_can{{.use_by = trash_can_use}};
/* water pot (item_create.cpp) */
const UserKind water_pot{{.use_by = water_pot_use}};
/* stone pile (item_create.cpp) */
const UserKind stone_pile{{.use_by = stone_pile_use}};
/* candles: using one lights it; the template does the rest (its light and
   lit sprite for its duration, then the ticker puts it out) (item_use.cpp) */
const UserKind candle{{.use_by = candle_use}};
} // namespace

const ItemKind &create_item_kind = create_item;
const ItemKind &gold_chest_kind = gold_chest;
const ItemKind &treasure_chest_kind = treasure_chest;
const ItemKind &tomb_kind = tomb;
const ItemKind &trash_can_kind = trash_can;
const ItemKind &water_pot_kind = water_pot;
const ItemKind &stone_pile_kind = stone_pile;
const ItemKind &candle_kind = candle;
