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
#include "net/connection.h"
#include "core/entity.h"
#include "app/game.h"
#include "game/shop.h"
#include "game/area.h"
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

        in2 = cn->citem;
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
        // Remote scan of tombstones
        if (Item(in)->temp == IT_TOMBSTONE && Item(in)->data[IDD_TOMB_BODY]) {
            cn.sense_corpse(Character(Item(in)->data[IDD_TOMB_BODY]), "In the tombstone you notice %s!\n");
        }
        if (Item(in)->driver == IDR_EXPLORERPOINT) {
            int percent;

            percent = min(100u, 100 * (cn->points_tot / 10) / (Item(in)->data[IDD_EXPLORE_EXP] + 1));

            if (percent < 50) {
                cn.log(2, "You sense that it's too early in your career to touch this pole.\n");
            } else if (percent < 70) {
                cn.log(2, "You sense that it's a bit early in your career to touch this pole.\n");
            }
        }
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

void Character::describe_to(Character cn, int p, int godflag, int autoflag, int lootflag) const
{
    Character co = *this;
    int n, nr, hp_diff = 0, end_diff = 0, mana_diff = 0, in, pr, spr, m;
    char buf[16] = {};
    const char *killer;

    if (!autoflag && !co.has(CF_MERCHANT) && !co.is_body()) {
        if (cn.is_player() && !autoflag) {
            cn->data[CHD_SAYCOUNT] += CNTSAY;
            if (cn->data[CHD_SAYCOUNT] > MAXSAY) {
                cn.log(0, "Oops, you're a bit too fast for me!\n");
                return;
            }
        }

        if (co->description[0]) {
            cn.log(1, "%s\n", co->description);
        } else {
            cn.log(1, "You see %s.\n", co->reference);
        }

        if (co.is_player() && co->data[CHD_AFK]) {
            if (co->text[0][0]) {
                cn.log(0, "%s is away from keyboard; Message:\n", co->name);
                cn.log(3, "  \"%s\"\n", co->text[0]);
            } else {
                cn.log(0, "%s is away from keyboard.\n", co->name);
            }
        }

        if (co.is_player() && (co->kindred & KIN_PURPLE)) {
            cn.log(0, "%s is a follower of the Purple One.\n", co->reference);
        }

        if (!godflag && cn != co && cn.is_player() && !cn.is_invisible() && !cn.has(CF_SHUTUP)) {
            co.log(1, "%s looks at you.\n", cn->name);
        }

        if (co.is_player() && co->data[CHD_DEATHS] && !co.is_god()) {
            if (!co->data[CHD_KILLEDBY]) {
                killer = "unknown causes";
            } else if (co->data[CHD_KILLEDBY] >= MAXCHARS) {
                killer = Character(co->data[CHD_KILLEDBY] & 0xffff)->reference;
            } else {
                killer = CharTemplate((int)co->data[CHD_KILLEDBY])->reference;
            }

            cn.log(1, "%s died %d times, the last time on the day %d of the year %d, killed by %s %s.\n", co->reference,
                   co->data[CHD_DEATHS], co->data[CHD_DEATHDATE] % 300, co->data[CHD_DEATHDATE] / 300, killer,
                   get_area_m(co->data[CHD_DEATHAREA] % MAPX, co->data[CHD_DEATHAREA] / MAPX, 1));
        }

        if (co.is_player() && co->data[CHD_SAVED] && !co.is_god()) {
            cn.log(1, "%s was saved from death %d times.\n", co->reference, co->data[CHD_SAVED]);
        }

        if (co.is_player() && co.has(CF_POH)) {
            if (co.has(CF_POH_LEADER)) {
                cn.log(0, "%s is a Leader among the Purples of Honor.\n", co->reference);
            } else {
                cn.log(0, "%s is a Purple of Honor.\n", co->reference);
            }
        }

        if (co->text[3][0] && co.is_player()) {
            cn.log(0, "%s\n", co->text[3]);
        }
    }

    nr = cn->player;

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
        if ((in = cn->citem) != 0) {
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
        if ((in = co->citem) != 0 && co.is_body()) {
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
