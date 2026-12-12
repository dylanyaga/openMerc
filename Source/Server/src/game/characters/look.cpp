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
#include "game/characters/character_rules.h"
#include "game/items/item_data.h"
#include "game/items/kinds/item_kind.h"
#include "net/connection.h"
#include "core/entity.h"
#include "app/game.h"
#include "game/characters/shop.h"
#include "game/characters/look_message.h"
#include "Common/envelope.h"
#include "game/world/area.h"
#include "game/skills/skill_driver.h"

void Character::look_at(Item it) const
{
    Character cn = *this;
    int in = it.nr();
    int n, flag = 0;

    for (n = 0; n < MAXINV; n++) {
        if (cn->item[n] == (unsigned int)in) {
            flag = 1;
            break;
        }
    }
    for (n = 0; n < 20 && !flag; n++) {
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
            if (Item(in)->damage_state == 0) {
                cn.log(1, "It's in perfect condition.\n");
            } else if (Item(in)->damage_state == 1) {
                cn.log(1, "It's showing signs of age.\n");
            } else if (Item(in)->damage_state == 2) {
                cn.log(1, "It's fairly old.\n");
            } else if (Item(in)->damage_state == 3) {
                cn.log(1, "It is old.\n");
            } else if (Item(in)->damage_state == 4) {
                cn.log(0, "It is very old and battered.\n");
            }
        }
        if (cn.is_building()) {
            cn.log(1, "Temp: %d, Sprite: %d,%d.\n", Item(in)->temp, Item(in)->sprite[0], Item(in)->sprite[1]);
            cn.log(1, "In-Active Age %d of %d.\n", Item(in)->current_age[0], Item(in)->max_age[0]);
            cn.log(1, "Active Age %d of %d.\n", Item(in)->current_age[1], Item(in)->max_age[1]);
            cn.log(1, "Damage %d of %d.\n", Item(in)->current_damage, Item(in)->max_damage);
            cn.log(1, "Active %d of %d.\n", Item(in)->active, Item(in)->duration);
            cn.log(1, "Driver=%d [%d,%d,%d,%d,%d,%d,%d,%d,%d,%d].\n", Item(in)->driver, Item(in)->data[0],
                   Item(in)->data[1], Item(in)->data[2], Item(in)->data[3], Item(in)->data[4], Item(in)->data[5],
                   Item(in)->data[6], Item(in)->data[7], Item(in)->data[8], Item(in)->data[9]);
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

bool look_is_framed(int nr)
{
    return nr > 0 && nr < MAXPLAYER && game().net.connection(nr).proto;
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
   order the packets did: the random differences come first) */
static void describe_framed(Character cn, Character co, int p, int autoflag)
{
    int nr = cn->player, hp_diff = 0, end_diff = 0, mana_diff = 0, in, spr;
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
    l.hp = co->hp[ST_TOTAL] + hp_diff;
    l.end = (unsigned short)(co->end[ST_TOTAL] + end_diff);
    l.a_hp = (unsigned short)(from_milli(co->a_hp) + hp_diff);
    l.a_end = (unsigned short)(from_milli(co->a_end) + end_diff);
    l.cn = co.nr();
    l.id = (unsigned short)co.identity();
    l.mana = (unsigned short)(co->mana[ST_TOTAL] + mana_diff);
    l.a_mana = (unsigned short)(from_milli(co->a_mana) + mana_diff);
    l.extended = co.has(CF_MERCHANT | CF_BODY) && !autoflag;
    if (l.extended && !cn.hand().empty() && co.has(CF_MERCHANT)) {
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

    for (int m = 0; m < MAXINV; m++) {
        if ((in = co->item[m]) != 0) {
            sprite[m] = Item(in)->sprite[0];
            price[m] = co.has(CF_MERCHANT) ? Shop::barter(cn, Item(in).value(), 1) : 0;
        }
    }
    for (int m = 0; m < MAXWORN; m++) { /* the look's slots: the backpack, then the worn ones */
        if ((in = co->worn[m]) != 0 && co.is_body()) {
            sprite[MAXINV + m] = Item(in)->sprite[0];
        }
    }
    if ((in = co.hand().item().nr()) != 0 && co.is_body()) {
        sprite[60] = Item(in)->sprite[0];
    }
    if (co->gold && co.is_body()) {
        spr = co->gold > 999999  ? 121
              : co->gold > 99999 ? 120
              : co->gold > 9999  ? 41
              : co->gold > 999   ? 40
              : co->gold > 99    ? 39
              : co->gold > 9     ? 38
                                 : 37;
        sprite[61] = spr;
    }
    send_look_slots(nr, sprite, price, MAXSHOP);
}

void Character::describe_to(Character cn, int p, int godflag, int autoflag, int lootflag) const
{
    Character co = *this;
    int n, nr, hp_diff = 0, end_diff = 0, mana_diff = 0, in, pr, spr, m;
    char buf[16] = {};

    if (!autoflag && !co.has(CF_MERCHANT) && !co.is_body()) {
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

    nr = cn->player;

    if (look_is_framed(nr)) {
        describe_framed(cn, co, p, autoflag);
    } else {
        buf[0] = SV_LOOK1;
        if (p <= 75) {
            put_u16(buf + 1, co->worn[WN_HEAD] ? Item(co->worn[WN_HEAD])->sprite[0] : 0);
            put_u16(buf + 3, co->worn[WN_BODY] ? Item(co->worn[WN_BODY])->sprite[0] : 0);
            put_u16(buf + 5, co->worn[WN_ARMS] ? Item(co->worn[WN_ARMS])->sprite[0] : 0);
            put_u16(buf + 7, co->worn[WN_LEGS] ? Item(co->worn[WN_LEGS])->sprite[0] : 0);
            put_u16(buf + 9, co->worn[WN_FEET] ? Item(co->worn[WN_FEET])->sprite[0] : 0);
            put_u16(buf + 11, co->worn[WN_LHAND] ? Item(co->worn[WN_LHAND])->sprite[0] : 0);
            put_u16(buf + 13, co->worn[WN_RHAND] ? Item(co->worn[WN_RHAND])->sprite[0] : 0);
            put_u8(buf + 15, autoflag);
        } else {
            put_u16(buf + 1, 35);
            put_u16(buf + 3, 35);
            put_u16(buf + 5, 35);
            put_u16(buf + 7, 35);
            put_u16(buf + 9, 35);
            put_u16(buf + 11, 35);
            put_u16(buf + 13, 35);
            put_u8(buf + 15, autoflag);
        }
        xsend(nr, (unsigned char *)buf, 16);

        buf[0] = SV_LOOK2;

        if (p <= 75) {
            put_u16(buf + 1, co->worn[WN_CLOAK] ? Item(co->worn[WN_CLOAK])->sprite[0] : 0);
            put_u16(buf + 13, co->worn[WN_LRING] ? Item(co->worn[WN_LRING])->sprite[0] : 0);
        } else {
            put_u16(buf + 1, 35);
            put_u16(buf + 13, 35);
        }

        put_u16(buf + 3, co->sprite);
        put_u32(buf + 5, co->points_tot);
        if (p > 75) {
            hp_diff = co->hp[ST_TOTAL] / 2 - RANDOM(co->hp[ST_TOTAL] + 1);
            end_diff = co->end[ST_TOTAL] / 2 - RANDOM(co->end[ST_TOTAL] + 1);
            mana_diff = co->mana[ST_TOTAL] / 2 - RANDOM(co->mana[ST_TOTAL] + 1);
        }
        put_u32(buf + 9, co->hp[ST_TOTAL] + hp_diff);
        xsend(nr, (unsigned char *)buf, 16);

        buf[0] = SV_LOOK3;
        put_u16(buf + 1, co->end[ST_TOTAL] + end_diff);
        put_u16(buf + 3, from_milli(co->a_hp) + hp_diff);
        put_u16(buf + 5, from_milli(co->a_end) + end_diff);
        put_u16(buf + 7, co.nr());
        put_u16(buf + 9, (unsigned short)co.identity());
        put_u16(buf + 11, co->mana[ST_TOTAL] + mana_diff);
        put_u16(buf + 13, from_milli(co->a_mana) + mana_diff);

        xsend(nr, (unsigned char *)buf, 16);

        buf[0] = SV_LOOK4;
        if (p <= 75) {
            put_u16(buf + 1, co->worn[WN_NECK] ? Item(co->worn[WN_NECK])->sprite[0] : 0);
            put_u16(buf + 3, co->worn[WN_BELT] ? Item(co->worn[WN_BELT])->sprite[0] : 0);
            put_u16(buf + 10, co->worn[WN_RRING] ? Item(co->worn[WN_RRING])->sprite[0] : 0);
            put_u16(buf + 12, co->worn[12] ? Item(co->worn[12])->sprite[0] : 0);
            put_u16(buf + 14, co->worn[13] ? Item(co->worn[13])->sprite[0] : 0);
        } else {
            put_u16(buf + 1, 35);
            put_u16(buf + 3, 35);
            put_u16(buf + 10, 35);
            put_u16(buf + 12, 35);
            put_u16(buf + 14, 35);
        }
        if (co.has(CF_MERCHANT | CF_BODY) && !autoflag) {
            put_u8(buf + 5, 1);
            if (!cn.hand().empty()) {
                in = cn.hand().item().nr();
                if (co.has(CF_MERCHANT)) {
                    pr = Shop::barter(cn, Item(in).value(), 0);
                } else {
                    pr = 0;
                }
            } else {
                pr = 0;
            }
            put_u32(buf + 6, pr);
        } else {
            put_u8(buf + 5, 0);
        }

        xsend(nr, (unsigned char *)buf, 16);

        buf[0] = SV_LOOK5;
        for (n = 0; n < 15; n++) {
            buf[n + 1] = co->name[n];
        }
        xsend(nr, (unsigned char *)buf, 16);

        if (co.has(CF_MERCHANT | CF_BODY) && !autoflag) {
            for (n = 0; n < MAXINV; n += 2) {
                buf[0] = SV_LOOK6;
                buf[1] = n;
                for (m = n; m < min(MAXINV, n + 2); m++) {
                    if ((in = co->item[m]) != 0) {
                        spr = Item(in)->sprite[0];
                        if (co.has(CF_MERCHANT)) {
                            pr = Shop::barter(cn, Item(in).value(), 1);
                        } else {
                            pr = 0;
                        }
                    } else {
                        spr = pr = 0;
                    }
                    put_u16(buf + 2 + (m - n) * 6, spr);
                    put_u32(buf + 4 + (m - n) * 6, pr);
                }
                xsend(nr, (unsigned char *)buf, 16);
            }

            for (n = 0; n < MAXWORN; n += 2) {
                buf[0] = SV_LOOK6;
                buf[1] = n + MAXINV; /* the look's slots: the backpack, then the worn ones */
                for (m = n; m < min(MAXWORN, n + 2); m++) {
                    if ((in = co->worn[m]) != 0 && co.is_body()) {
                        spr = Item(in)->sprite[0];
                        pr = 0;
                    } else {
                        spr = pr = 0;
                    }
                    put_u16(buf + 2 + (m - n) * 6, spr);
                    put_u32(buf + 4 + (m - n) * 6, pr);
                }
                xsend(nr, (unsigned char *)buf, 16);
            }

            buf[0] = SV_LOOK6;
            buf[1] = 60;
            if ((in = co.hand().item().nr()) != 0 && co.is_body()) {
                spr = Item(in)->sprite[0];
                pr = 0;
            } else {
                spr = pr = 0;
            }
            put_u16(buf + 2 + 0 * 6, spr);
            put_u32(buf + 4 + 0 * 6, pr);

            if (co->gold && co.is_body()) {
                if (co->gold > 999999) {
                    spr = 121;
                } else if (co->gold > 99999) {
                    spr = 120;
                } else if (co->gold > 9999) {
                    spr = 41;
                } else if (co->gold > 999) {
                    spr = 40;
                } else if (co->gold > 99) {
                    spr = 39;
                } else if (co->gold > 9) {
                    spr = 38;
                } else {
                    spr = 37;
                }
                pr = 0;
            } else {
                spr = pr = 0;
            }
            put_u16(buf + 2 + 1 * 6, spr);
            put_u32(buf + 4 + 1 * 6, pr);
            xsend(nr, (unsigned char *)buf, 16);
        }
    }

    if (cn.has(CF_GOD | CF_IMP | CF_USURP) && !autoflag && !co.has(CF_MERCHANT) && !co.is_body() && !co.is_god()) {
        cn.log(3, "This is char %d, created from template %d, pos %d,%d\n", co.nr(), co->temp, co->x, co->y);
        if (co.has(CF_GOLDEN)) {
            cn.log(3, "Golden List.\n");
        }
        if (co.has(CF_BLACK)) {
            cn.log(3, "Black List.\n");
        }
    }
}
