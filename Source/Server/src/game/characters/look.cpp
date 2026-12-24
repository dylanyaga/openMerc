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
 * Looking at an item or a character: descriptions, condition, comparing
 * with the held item, the look packets (what a character wears, a
 * merchant's wares, a body's contents). Character methods, declared in
 * core/entity/character.h.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/items/coins.h"
#include "game/characters/character_rules.h"
#include "game/items/item_data.h"
#include "game/items/kinds/item_kind.h"
#include "net/connection.h"
#include "core/entity.h"
#include "app/game.h"
#include "game/quests/quest_rules.h"
#include "game/quests/quest_view.h"
#include "game/characters/shop.h"
#include "game/characters/look_message.h"
#include "Common/envelope.h"
#include "game/world/area.h"
#include "game/skills/skill_driver.h"
#include "game/items/item_info.h"

void Character::look_at(Item it) const
{
    Character cn = *this;
    int in = it.nr();
    int n, flag = 0;

    if (!in) { /* an empty tile (0 would pass for carried: so are the empty slots) */
        return;
    }
    for (n = 0; n < MAXINV; n++) {
        if (cn->item[n] == (unsigned int)in) {
            flag = 1;
            break;
        }
    }
    for (n = 0; n < MAXWORN && !flag; n++) {
        if (cn->worn[n] == (unsigned int)in) {
            flag = 1;
            break;
        }
    }
    if (!flag && !cn.sees(Item(in))) {
        return;
    }

    it.describe_to(cn);
}

void Item::describe_to(Character cn) const
{
    int in = nr();
    int in2, act;

    if (Item(in)->active) {
        act = 1;
    } else {
        act = 0;
    }

    if (Item(in)->flags & IF_LOOKSPECIAL) {
        Item(in).look_more(cn);
    } else {
        cn.log(1, "%s\n", Item(in)->description);
        if (Item(in)->max_age[act] || Item(in)->max_damage) {
            const char *state = damage_text(Item(in)->damage_state);
            if (*state) {
                cn.log(Item(in)->damage_state == 4 ? 0 : 1, "%s\n", state);
            }
        }
        if (cn.is_god()) {
            cn.log(2, "ID=%d, Temp=%d, Value: %dG %dS.\n", in, Item(in)->temp, Item(in)->value / 100,
                   Item(in)->value % 100);
            cn.log(2, "active=%d, sprite=%d/%d\n", Item(in)->active, Item(in)->sprite[0], Item(in)->sprite[1]);
            cn.log(2, "max_age=%d/%d, current_age=%d/%d\n", Item(in)->max_age[0], Item(in)->max_age[1],
                   Item(in)->current_age[0], Item(in)->current_age[1]);
            cn.log(2, "max_damage=%d, current_damage=%d\n", Item(in)->max_damage, Item(in)->current_damage);
        }

        in2 = cn.hand().item().nr();
        /* CS, 000208: Check for sane item */
        if (Item(in2).sane()) {
            cn.log(1, " \n");
            cn.log(1, "You compare it with a %s:\n", Item(in2)->name);
            if (Item(in)->weapon[0] > Item(in2)->weapon[0]) {
                cn.log(1, "A %s is the better weapon.\n", Item(in)->name);
            } else if (Item(in)->weapon[0] < Item(in2)->weapon[0]) {
                cn.log(1, "A %s is the better weapon.\n", Item(in2)->name);
            } else {
                cn.log(1, "No difference as a weapon.\n");
            }

            if (Item(in)->armor[0] > Item(in2)->armor[0]) {
                cn.log(1, "A %s is the better armor.\n", Item(in)->name);
            } else if (Item(in)->armor[0] < Item(in2)->armor[0]) {
                cn.log(1, "A %s is the better armor.\n", Item(in2)->name);
            } else {
                cn.log(1, "No difference as armor.\n");
            }
        } else {
            if (Item(in)->flags & IF_IDENTIFIED) {
                Item(in).identify_to(cn, 1);
            }
        }
        // Remote scan of tombstones (by template: whatever its driver)
        if (Item(in)->temp == IT_TOMBSTONE && TombData(Item(in)).body()) {
            cn.sense_corpse(Character(TombData(Item(in)).body()), "In the tombstone you notice %s!\n");
        }
        item_kind(Item(in)->driver).describe_more(cn, Item(in));
    }
}

// will put citem into item[X], X being the first free slot.
// returns the slot number on success, -1 otherwise.

void Character::look_at(Character co, int godflag, int autoflag, int lootflag) const
{
    Character cn = *this;
    int p;

    if (!co.sane()) {
        return;
    }

    if (co.is_body() && abs(cn->x - co->x) + abs(cn->y - co->y) > 1) {
        return;
    }
    if (co.is_body() && !lootflag) {
        return;
    }

    if (godflag || co.is_body()) {
        p = 1;
    } else {
        p = cn.sees(co);
    }
    if (!p) {
        return;
    }

    co.describe_to(cn, p, godflag, autoflag, lootflag);
}

void send_look_message(int nr, const merc_LookAt &look)
{
    merc_Envelope e = merc_Envelope_init_zero;

    e.which_body = merc_Envelope_look_at_tag;
    e.body.look_at = look;
    xsend_message(nr, e);
}

void send_look_slots(int nr, const unsigned short *sprite, const unsigned *price, int count)
{
    for (int first = 0; first < count; first += 12) {
        merc_Envelope e = merc_Envelope_init_zero;

        e.which_body = merc_Envelope_look_slots_tag;
        e.body.look_slots.first = first;
        e.body.look_slots.slot_count = (pb_size_t)min(12, count - first);
        for (int n = 0; n < e.body.look_slots.slot_count; n++) {
            e.body.look_slots.slot[n].sprite = sprite[first + n];
            e.body.look_slots.slot[n].price = price[first + n];
        }
        xsend_message(nr, e);
    }
}

/* the same look for a player who logged in with the framed login (the values are computed in the
   order the packets did: the random differences come first); trades: a merchant shows what he sells */
static void describe_framed(Character cn, Character co, int p, int autoflag, bool trades)
{
    int nr = cn->connection, hp_diff = 0, end_diff = 0, mana_diff = 0, in;
    merc_LookAt l = merc_LookAt_init_zero;

    l.worn_count = 14;
    for (int w = 0; w < 14; w++) {
        l.worn[w] = p <= 75 ? (co->worn[w] ? Item(co->worn[w])->sprite[0] : 0) : 35;
    }
    l.sprite = co->sprite;
    l.points = co->points_tot;
    if (p > 75) {
        hp_diff = co->hp[ST_TOTAL] / 2 - RANDOM(co->hp[ST_TOTAL] + 1);
        end_diff = co->end[ST_TOTAL] / 2 - RANDOM(co->end[ST_TOTAL] + 1);
        mana_diff = co->mana[ST_TOTAL] / 2 - RANDOM(co->mana[ST_TOTAL] + 1);
    }
    /* a guess too low is nothing left, not the huge number it would be without a sign */
    const auto about = [](int value, int diff) {
        return (unsigned short)max(0, value + diff);
    };
    l.hp = co->hp[ST_TOTAL] + hp_diff;
    l.end = about(co->end[ST_TOTAL], end_diff);
    l.a_hp = about(from_milli(co->a_hp), hp_diff);
    l.a_end = about(from_milli(co->a_end), end_diff);
    l.cn = co.nr();
    l.id = (unsigned short)co.identity();
    l.mana = about(co->mana[ST_TOTAL], mana_diff);
    l.a_mana = about(from_milli(co->a_mana), mana_diff);
    l.extended = (trades || co.is_body()) && !autoflag;
    if (l.extended && !cn.hand().empty() && trades) {
        in = cn.hand().item().nr();
        l.pl_price = Shop::barter(cn, Item(in).value(), 0);
    }
    memcpy(l.name, co->name, strnlen(co->name, 15));
    l.quiet = autoflag != 0;
    send_look_message(nr, l);

    if (!l.extended) {
        return;
    }
    unsigned short sprite[MAXSHOP] = {};
    unsigned price[MAXSHOP] = {};
    const Shop what(co);

    for (int m = 0; m < MAXINV; m++) {
        if ((in = co->item[m]) != 0 && what.shows(cn, Item(in))) {
            sprite[m] = Item(in)->sprite[0];
            price[m] = trades ? Shop::barter(cn, Item(in).value(), 1) : 0;
        }
    }
    for (int m = 0; m < MAXWORN; m++) { /* the look's slots: the backpack, then the worn ones */
        if ((in = co->worn[m]) != 0 && co.is_body() && what.shows(cn, Item(in))) {
            sprite[MAXINV + m] = Item(in)->sprite[0];
        }
    }
    if ((in = co.hand().item().nr()) != 0 && co.is_body() && what.shows(cn, Item(in))) {
        sprite[60] = Item(in)->sprite[0];
    }
    if (co->gold && co.is_body() && what.may_search(cn)) {
        sprite[61] = coin_pile(co->gold).sprite;
    }
    send_look_slots(nr, sprite, price, MAXSHOP);
}

/* it sells things or has a quest for him, but he is too far away for either */
static bool has_business_from_afar(Character cn, Character co)
{
    return !co.is_player() && !co.is_body() && !cn.can_talk_to(co) &&
           (co.has(CF_MERCHANT) || quest_mark(cn, co) != merc_QuestMark_QUEST_NONE);
}

void Character::describe_to(Character cn, int p, int godflag, int autoflag, int lootflag) const
{
    Character co = *this;
    /* from too far away a merchant is looked at like anybody else */
    const bool trades = co.has(CF_MERCHANT) && !co.is_body() && (godflag || cn.can_talk_to(co));

    if (!autoflag && !trades && !co.is_body()) {
        if (cn.rules().speech.talks_too_fast(cn)) {
            return;
        }

        if (co->description[0]) {
            cn.log(1, "%s\n", co->description);
        } else {
            cn.log(1, "You see %s.\n", co->reference);
        }

        co.rules().look.tell_status(co, cn);

        if (!godflag && cn != co && cn.rules().look.announces_looks && !cn.is_invisible() && !cn.has(CF_SHUTUP)) {
            co.log(1, "%s looks at you.\n", cn->name);
        }

        co.rules().look.tell_history(co, cn);
    }

    const bool talks = !autoflag && !godflag && !lootflag; /* lootflag: a shop's window that is open is shown anew */

    if (talks && trades && ask_shop_or_quests(cn, co)) {
        return;
    }
    describe_framed(cn, co, p, autoflag, trades);
    if (talks && !trades && !talk_about_quests(cn, co) && has_business_from_afar(cn, co)) {
        cn.log(1, "You must come closer to talk to %s.\n", co->name);
    }

    if (cn.has(CF_GOD | CF_IMP | CF_USURP) && !autoflag && !trades && !co.is_body() && !co.is_god()) {
        cn.log(3, "This is char %d, created from template %d, pos %d,%d\n", co.nr(), co->temp, co->x, co->y);
        if (co.has(CF_GOLDEN)) {
            cn.log(3, "Golden List.\n");
        }
        if (co.has(CF_BLACK)) {
            cn.log(3, "Black List.\n");
        }
    }
}
