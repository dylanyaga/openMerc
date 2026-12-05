/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* Items that hand out other items or gold: chests, gold, graves (searching a body), piles, garbage cans. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/items/items.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/effect_kind.h"

int CreateItemKind::use(Character c, Item it) const
{
    int n;

    if (!c) {
        return 0;
    }
    if (it->active) {
        return 0;
    }

    n = it.data(IDD_CREATE_TEMPLATE);

    if (n <= 0 || n >= MAXTITEM) {
        return 0;
    }

    Item made = Item::create(n);

    if (!c.take(made)) {
        c.log(0, "Your backpack is full, so you can't take the %s.\n", made->reference);
        made->used = USE_EMPTY;
        return 0;
    }
    c.log(1, "You got a %s.\n", made->reference);
    chlog(c.nr(), "Got %s from %s", made->name, it->name);

    if (it.data(IDD_CREATE_PERSONAL) && it->driver == IDR_PERSONALCHEST) {
        char buf[300];

        c.log(0, "You feel yourself form a magical connection with the %s.\n", made->reference);
        made.set_data(IDD_PERSONAL_OWNER, c.nr());

        sprintf(buf, "%s Engraved in it are the letters \"%s\".", made->description, c->name);
        if (strlen(buf) < 200) {
            copy_text(made->description, buf);
        }
    }

    if (it->driver == IDR_ATTACKTRIGGER) {
        game().map.area_notify(c, Character(), it->x, it->y, NT_HITME, c.nr(), 0, 0, 0);
    }

    return 1;
}

int GoldChestKind::use(Character c, Item it) const
{
    int n;

    if (!c) {
        return 0;
    }
    if (it->active) {
        return 0;
    }

    n = it.data(IDD_GOLDCHEST_AMOUNT);

    c.log(1, "You got a %dG.\n", n);
    chlog(c.nr(), "Got %dG from %s", n, it->name);
    c->gold += n * 100;

    return 1;
}

int WaterPotKind::use(Character c, Item it) const
{
    int n, in3;

    if (!c) {
        return 0;
    }
    if (it->active) {
        return 0;
    }

    if ((in3 = c->citem) == 0 || (in3 & 0x80000000)) {
        return 0;
    }
    Item water(in3);
    if (water->temp != it.data(IDD_WATERPOT_NEEDS)) {
        return 0;
    }

    n = it.data(IDD_WATERPOT_TEMPLATE);

    if (n <= 0 || n >= MAXTITEM) {
        return 0;
    }

    Item made = Item::create(n);

    if (!c.take(made)) {
        c.log(0, "Your backpack is full, so you can't take the %s.\n", made->reference);
        made->used = USE_EMPTY;
        return 0;
    }
    c.log(1, "You got a %s.\n", made->reference);
    chlog(c.nr(), "Got %s from %s", made->name, it->name);

    water->used = USE_EMPTY;
    c->citem = 0;

    return 1;
}

int create_special_item(int temp)
{
    int in, mul = 1, spr;
    const char *pref, *suffix;
    char name[60];

    in = Item::create(temp).nr();
    if (!in) {
        return 0;
    }

    Item(in)->temp = 0;

    switch (RANDOM(8)) {
    case 0:
        pref = "Shining ";
        Item(in)->light[0] += 10;
        break;
    case 1:
        pref = "Godly ";
        mul = 2;
        break;
    default:
        pref = "";
        break;
    }
    switch (RANDOM(8)) // SH 04.04.2000
    {                  //        switch(RANDOM(7)) {
    case 0:
        suffix = " of the Lion";
        Item(in)->attrib[AT_BRAVE][IB_WORN] += 4 * mul;
        break;
    case 1:
        suffix = " of the Snake";
        Item(in)->attrib[AT_WILL][IB_WORN] += 4 * mul;
        break;
    case 2:
        suffix = " of the Owl";
        Item(in)->attrib[AT_INT][IB_WORN] += 4 * mul;
        break;
    case 3:
        suffix = " of the Weasel";
        Item(in)->attrib[AT_AGIL][IB_WORN] += 4 * mul;
        break;
    case 4:
        suffix = " of the Bear";
        Item(in)->attrib[AT_STREN][IB_WORN] += 4 * mul;
        break;
    case 5:
        suffix = " of Magic";
        Item(in)->mana[IB_WORN] += 10 * mul;
        break;
    case 6:
        suffix = " of Life";
        Item(in)->hp[IB_WORN] += 10 * mul;
        break;
        /* Added by SoulHunter 04.04.2000 */
    case 7:
        suffix = " of Defence";
        Item(in)->armor[0] += 2 * mul;
        break;
        /* --end */
    default:
        suffix = "";
        break; // not reached!
    }

    switch (temp) {
    case IT_BRONZE_HELMET:
        spr = 840;
        break;
    case IT_BRONZE_ARMOR:
        spr = 845;
        break;
    case IT_STEEL_HELMET:
        spr = 830;
        break;
    case IT_STEEL_ARMOR:
        spr = 835;
        break;
    case IT_GOLDEN_HELMET:
        spr = 870;
        break;
    case IT_GOLDEN_ARMOR:
        spr = 875;
        break;
    case IT_CRYSTAL_HELMET:
        spr = 850;
        break;
    case IT_CRYSTAL_ARMOR:
        spr = 855;
        break;
    case IT_TITANIUM_HELMET:
        spr = 860;
        break;
    case IT_TITANIUM_ARMOR:
        spr = 865;
        break;
    case IT_EMERALD_HELMET:
        spr = 16860;
        break; // DY - Fix Special Emerald Helm
    case IT_EMERALD_ARMOR:
        spr = 16865;
        break; // DY - Special Emerald Armor
    default:
        spr = Item(in)->sprite[0];
        break;
    }

    Item(in)->sprite[0] = spr;
    Item(in)->max_damage = 0;

    strcpy(name, Item(in)->name);
    /* cut to the fields (a prefix, a long template name and a suffix can be more than 39 characters) */
    Item it(in);
    snprintf(it->name, sizeof(it->name), "%s%s%s", pref, name, suffix);
    snprintf(it->reference, sizeof(it->reference), "%s%s%s", pref, name, suffix);
    snprintf(it->description, sizeof(it->description), "A %s%s%s.", pref, name, suffix);
    Item(in)->name[0] = toupper(Item(in)->name[0]);

    return in;
}

int TreasureChestKind::use(Character c, Item it) const
{
    int in2, n;

    if (!c) {
        return 0;
    }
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
    case 57:
    case 59:
    case 63:
    case 65:
    case 69:
    case 71:
    case 75:
    case 76:
    case 94:
    case 95:
    case 981:
    case 982:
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

    if (!c.take(found)) {
        c.log(0, "Your backpack is full, so you can't take anything.\n");
        found->used = USE_EMPTY;
        return 0;
    }
    c.log(1, "You got a %s.\n", found->reference);
    chlog(c.nr(), "Got %s from %s", found->name, it->name);

    return 1;
}

int TombKind::use(Character c, Item it) const
{
    Character body(it.data(IDD_TOMB_BODY));
    int owner = body.data(CHD_CORPSEOWNER);

    // prevent graverobbing by the unauthorized
    if (owner && owner != c.nr() && !c.may_attack(Character(owner), 0) && Character(owner).data(CHD_ALLOW) != c.nr()) {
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

int StonePileKind::use(Character c, Item it) const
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
    level = it.data(IDD_PILE_LEVEL);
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
        Item found = Item::create(tmp);
        if (found->flags & IF_TAKE) // takeable object?
        {
            c.take(found);
            c.log(0, "You've found a %s!\n", found->reference);
        } else // no? then it's an object which creates a monster
        {
            found.drop_at(x, y);
            fx_add_effect(FX_ITEMANIM, 16, found.nr(), found.data(0), 0);
        }
    }
    return 1;
}

int TrashCanKind::use(Character c, Item it) const
{
    int in2, val;

    if (!c) {
        return 0;
    }
    /* if no character, do nothing */

    if ((in2 = c->citem) == 0) {
        c.log(1, "You feel that you could dispose of unwanted items in this digusting garbage can.\n");
        return 0;
    }
    if (in2 & 0x80000000) {
        val = in2 & 0x7fffffff;
        c->citem = 0;

        c.log(1, "You disposed of %u gold and %u silver.\n", val / 100, val % 100);
    } else {
        c->citem = 0;
        Item(in2)->used = USE_EMPTY;
        /* JC, 000615: set item in hand to nothing, effectively destroying it */

        c.log(1, "You disposed of the %s.\n", Item(in2)->reference);
    }

    return 1;
}
