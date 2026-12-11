/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>

#include <vector>

#include "core/server.h"
#include "game/items/item_data.h"
#include "core/helper.h"
#include "core/raise_cost.h"
#include "game/npc/driver.h"
#include "app/game.h"
#include "game/world/populator.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"

void Populator::init_lights(void)
{
    int x, y, in, m, cnt1 = 0, cnt2 = 0;

    for (y = m = 0; y < MAPY; y++) {
        for (x = 0; x < MAPX; x++, m++) {
            Tile(m)->light = 0;
            Tile(m)->dlight = 0;
        }
    }

    bool progress = isatty(STDOUT_FILENO); /* not into logs and pipes */

    for (y = m = 0; y < MAPY; y++) {
        if (progress) {
            printf("%4d/%4d (%d,%d)\r", y, MAPY, cnt1, cnt2);
            fflush(stdout);
        }
        for (x = 0; x < MAPX; x++, m++) {
            if (Tile(m)->flags & MF_INDOORS) {
                cnt2++;
                game().map.compute_daylight(x, y);
            }
            if ((in = Tile(m)->it) == 0) {
                continue;
            }
            if (Item(in)->active) {
                if (Item(in)->light[1]) {
                    game().map.add_light(x, y, Item(in)->light[1]);
                    cnt1++;
                }
            } else {
                if (Item(in)->light[0]) {
                    game().map.add_light(x, y, Item(in)->light[0]);
                    cnt1++;
                }
            }
        }
    }
}

Item Populator::bonus_item(Character c)
{
    int cn = c.nr();
    int n;

    // this check removed from here for speed reasons
    // they are the same as in bonus_belt()
    // if (RANDOM(chance)) return 0;

    if (Character(cn)->points_tot > 20000000) {
        static int gitem[] = {273, 274, 693, 273, 274, 694, 273, 274, 695, 273, 274, 696, 273, 274, 697, 273,
                              274, 698, 361, 360, 487, 361, 360, 488, 361, 360, 489, 337, 361, 292, 525, 526};
        static int item[] = {273, 274};

        if (RANDOM(5)) {
            n = RANDOM(sizeof(item) / sizeof(int));
            n = item[n];
        } else {
            n = RANDOM(sizeof(gitem) / sizeof(int));
            n = gitem[n];
        }
    } else if (Character(cn)->points_tot > 1500000) {
        static int gitem[] = {273, 274, 699, 273, 274, 700, 273, 274, 701, 273, 274, 702, 273, 274, 703, 273,
                              274, 704, 361, 360, 347, 361, 360, 344, 361, 360, 341, 337, 283, 287, 291};
        static int item[] = {273, 274};

        if (RANDOM(5)) {
            n = RANDOM(sizeof(item) / sizeof(int));
            n = item[n];
        } else {
            n = RANDOM(sizeof(gitem) / sizeof(int));
            n = gitem[n];
        }
    } else if (Character(cn)->points_tot > 125000) {
        static int gitem[] = {101, 102, 705, 101, 102, 706, 101, 102, 707, 101, 102, 708, 101, 102, 709,
                              101, 102, 710, 360, 338, 361, 340, 361, 343, 361, 346, 282, 286, 290};
        static int item[] = {101, 102};

        if (RANDOM(5)) {
            n = RANDOM(sizeof(item) / sizeof(int));
            n = item[n];
        } else {
            n = RANDOM(sizeof(gitem) / sizeof(int));
            n = gitem[n];
        }
    } else if (Character(cn)->points_tot > 11250) {
        static int gitem[] = {18, 46, 711, 18,  46,  712, 18,  46,  713, 18,  46,  714, 18,  46, 715,
                              18, 46, 716, 360, 338, 361, 339, 361, 342, 361, 345, 281, 285, 289};
        static int item[] = {18, 46, 100};

        if (RANDOM(5)) {
            n = RANDOM(sizeof(item) / sizeof(int));
            n = item[n];
        } else {
            n = RANDOM(sizeof(gitem) / sizeof(int));
            n = gitem[n];
        }
    } else {
        static int gitem[] = {18, 46, 361, 348, 18, 46, 351, 18, 46, 354, 361, 338, 280, 284, 288};
        static int item[] = {18, 46, 100};

        if (RANDOM(5)) {
            n = RANDOM(sizeof(item) / sizeof(int));
            n = item[n];
        } else {
            n = RANDOM(sizeof(gitem) / sizeof(int));
            n = gitem[n];
        }
    }

    if (n) {
        n = Item::create(n).nr();

        chlog(cn, "got %s (t=%d)", Item(n)->name, Item(n)->temp);
    }

    return Item(n);
}

/*	Added by SoulHunter  04.04.2000	*/
Item Populator::bonus_belt(Character c)
{
    int cn = c.nr();
    int n = 1106; // value to store id-number of created belt
                  // at start it contains template of 'rainbow_belt'
    int i, j;
    int rank, skill_value, skill_number;

    //	item will be created with chance 1 from 10000
    //	if (RANDOM(10000)) return 0;
    //      it is moved outside the function cause item is rarely created
    //      but function is called each time when NPC respawning.
    //	so it will be much faster if it will check for chances before
    //	the function call

    // MAX_POWER = rank
    // MAX_SKILLS = rank
    rank = Character(cn).rank(); // private wont get this belt
    if (!rank) {
        return Item(); //
    }
    if (n) {
        n = Item::create(n).nr(); // creating belt from template
        if (!n) {
            return Item(); // return if failed
        }
        // problem is if we keep template for newly created and
        // then changed item, it sometimes doesnt keep changes
        // we need template number for is_belt() function
        // but seems there is some checks by template so we reset it
        // and people wont notice belt :)
        Item(n)->temp = 0; // clearing template
        Item(n)->sprite[0] = 16964;
        copy_text(Item(n)->name, "Rainbow Belt");
        copy_text(Item(n)->description, "An ancient belt. It seems to be highly magical");
        copy_text(Item(n)->reference, "rainbow belt");
        // putting message about created belt into log-file
        chlog(cn, ", with rank %d, got %s (t=%d)", rank, Item(n)->name, Item(n)->temp);
    }

    j = RANDOM(rank); // how many skills will be in belt?
    if (j == 0) {
        j = 1; //
    }
    Item(n)->power += 5 * j;     // counting power of item, *remind* power = 10 in template
    Item(n)->value += 10000 * j; // counting price value, value = 100 in template
    // here we decide which skills will be in belt, not more than rank
    for (i = 0; i < j; i++) {
        skill_number = RANDOM(39);      // which skill it will be
        skill_value = RANDOM(rank);     // with that value of skill
        skill_value = skill_value >> 1; // divide it by 2, cause it cant be more than 12 (max_rank/2)
        if (skill_value == 0) {
            skill_value = 1; // and cant be zero
        }
        // the following code put all these skills in belt
        // sometimes requirements are zeroed, cause if we have, in example,
        // dagger and sword skills in belt, this belt can be used only by
        // templar/seyan, but i dont want this
        switch (skill_number) {
        case 0:
            // this line is how much it will raise attribute
            Item(n)->attrib[AT_BRAVE][IB_WORN] += skill_value;
            // this will check for max level = 12
            // and if it is reached, will down it back to 12
            if (Item(n)->attrib[AT_BRAVE][IB_WORN] > 12) {
                Item(n)->attrib[AT_BRAVE][IB_WORN] = 12;
            }
            // this line will set requirements
            Item(n)->attrib[AT_BRAVE][IB_REQUIRED] = 10 + (Item(n)->attrib[AT_BRAVE][IB_WORN] * RANDOM(7));
            break;
        case 1:
            Item(n)->attrib[AT_WILL][IB_WORN] += skill_value;
            if (Item(n)->attrib[AT_WILL][IB_WORN] > 12) {
                Item(n)->attrib[AT_WILL][IB_WORN] = 12;
            }
            Item(n)->attrib[AT_WILL][IB_REQUIRED] = 10 + (Item(n)->attrib[AT_WILL][IB_WORN] * RANDOM(7));
            break;
        case 2:
            Item(n)->attrib[AT_INT][IB_WORN] += skill_value;
            if (Item(n)->attrib[AT_INT][IB_WORN] > 12) {
                Item(n)->attrib[AT_INT][IB_WORN] = 12;
            }
            Item(n)->attrib[AT_INT][IB_REQUIRED] = 10 + (Item(n)->attrib[AT_INT][IB_WORN] * RANDOM(7));
            break;
        case 3:
            Item(n)->attrib[AT_AGIL][IB_WORN] += skill_value;
            if (Item(n)->attrib[AT_AGIL][IB_WORN] > 12) {
                Item(n)->attrib[AT_AGIL][IB_WORN] = 12;
            }
            Item(n)->attrib[AT_AGIL][IB_REQUIRED] = 10 + (Item(n)->attrib[AT_AGIL][IB_WORN] * RANDOM(7));
            break;
        case 4:
            Item(n)->attrib[AT_STREN][IB_WORN] += skill_value;
            if (Item(n)->attrib[AT_STREN][IB_WORN] > 12) {
                Item(n)->attrib[AT_STREN][IB_WORN] = 12;
            }
            Item(n)->attrib[AT_STREN][IB_REQUIRED] = 10 + (Item(n)->attrib[AT_STREN][IB_WORN] * RANDOM(7));
            break;
        case 5:
            Item(n)->hp[IB_WORN] += (skill_value * 5);
            if (Item(n)->hp[IB_WORN] > 60) {
                Item(n)->hp[IB_WORN] = 60;
            }
            Item(n)->hp[IB_REQUIRED] = 50 + (Item(n)->hp[IB_WORN] * RANDOM(7));
            break;
        case 6:
            Item(n)->end[IB_WORN] += (skill_value * 5);
            if (Item(n)->end[IB_WORN] > 60) {
                Item(n)->end[IB_WORN] = 60;
            }
            Item(n)->end[IB_REQUIRED] = 50 + (Item(n)->end[IB_WORN] * RANDOM(7));
            break;
        case 7:
            Item(n)->mana[IB_WORN] += (skill_value * 5);
            if (Item(n)->mana[IB_WORN] > 60) {
                Item(n)->mana[IB_WORN] = 60;
            }
            Item(n)->mana[IB_REQUIRED] = 50 + (Item(n)->mana[IB_WORN] * RANDOM(7));
            break;
        case 8:
            Item(n)->armor[0] += skill_value;
            if (Item(n)->armor[0] > 12) {
                Item(n)->armor[0] = 12;
            }
            break;
        case 9:
            Item(n)->skill[SK_WARCRY][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_WARCRY][IB_WORN] > 12) {
                Item(n)->skill[SK_WARCRY][IB_WORN] = 12;
            }
            break;
        case 10:
            Item(n)->skill[SK_HAND][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_HAND][IB_WORN] > 12) {
                Item(n)->skill[SK_HAND][IB_WORN] = 12;
            }
            Item(n)->skill[SK_HAND][IB_REQUIRED] = (Item(n)->skill[SK_HAND][IB_WORN] * RANDOM(7));
            break;
        case 11:
            Item(n)->skill[SK_SWORD][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_SWORD][IB_WORN] > 12) {
                Item(n)->skill[SK_SWORD][IB_WORN] = 12;
            }
            break;
        case 12:
            Item(n)->skill[SK_DAGGER][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_DAGGER][IB_WORN] > 12) {
                Item(n)->skill[SK_DAGGER][IB_WORN] = 12;
            }
            break;
        case 13:
            Item(n)->skill[SK_TWOHAND][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_TWOHAND][IB_WORN] > 12) {
                Item(n)->skill[SK_TWOHAND][IB_WORN] = 12;
            }
            break;
        case 14:
            Item(n)->skill[SK_LOCK][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_LOCK][IB_WORN] > 12) {
                Item(n)->skill[SK_LOCK][IB_WORN] = 12;
            }
            Item(n)->skill[SK_LOCK][IB_REQUIRED] = (Item(n)->skill[SK_LOCK][IB_WORN] * RANDOM(7));
            break;
        case 15:
            Item(n)->skill[SK_STEALTH][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_STEALTH][IB_WORN] > 12) {
                Item(n)->skill[SK_STEALTH][IB_WORN] = 12;
            }
            break;
        case 16:
            Item(n)->skill[SK_PERCEPT][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_PERCEPT][IB_WORN] > 12) {
                Item(n)->skill[SK_PERCEPT][IB_WORN] = 12;
            }
            Item(n)->skill[SK_PERCEPT][IB_REQUIRED] = (Item(n)->skill[SK_PERCEPT][IB_WORN] * RANDOM(7));
            break;
        case 17:
            Item(n)->skill[SK_MSHIELD][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_MSHIELD][IB_WORN] > 12) {
                Item(n)->skill[SK_MSHIELD][IB_WORN] = 12;
            }
            break;
        case 18:
            Item(n)->skill[SK_BARTER][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_BARTER][IB_WORN] > 12) {
                Item(n)->skill[SK_BARTER][IB_WORN] = 12;
            }
            Item(n)->skill[SK_BARTER][IB_REQUIRED] = (Item(n)->skill[SK_BARTER][IB_WORN] * RANDOM(7));
            break;
        case 19:
            Item(n)->skill[SK_REPAIR][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_REPAIR][IB_WORN] > 12) {
                Item(n)->skill[SK_REPAIR][IB_WORN] = 12;
            }
            Item(n)->skill[SK_REPAIR][IB_REQUIRED] = (Item(n)->skill[SK_REPAIR][IB_WORN] * RANDOM(7));
            break;
        case 20:
            Item(n)->skill[SK_LIGHT][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_LIGHT][IB_WORN] > 12) {
                Item(n)->skill[SK_LIGHT][IB_WORN] = 12;
            }
            Item(n)->skill[SK_LIGHT][IB_REQUIRED] = (Item(n)->skill[SK_LIGHT][IB_WORN] * RANDOM(7));
            break;
        case 21:
            Item(n)->skill[SK_RECALL][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_RECALL][IB_WORN] > 12) {
                Item(n)->skill[SK_RECALL][IB_WORN] = 12;
            }
            Item(n)->skill[SK_RECALL][IB_REQUIRED] = (Item(n)->skill[SK_RECALL][IB_WORN] * RANDOM(7));
            break;
        case 22:
            Item(n)->skill[SK_PROTECT][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_PROTECT][IB_WORN] > 12) {
                Item(n)->skill[SK_PROTECT][IB_WORN] = 12;
            }
            Item(n)->skill[SK_PROTECT][IB_REQUIRED] = (Item(n)->skill[SK_PROTECT][IB_WORN] * RANDOM(7));
            break;
        case 23:
            Item(n)->skill[SK_ENHANCE][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_ENHANCE][IB_WORN] > 12) {
                Item(n)->skill[SK_ENHANCE][IB_WORN] = 12;
            }
            Item(n)->skill[SK_ENHANCE][IB_REQUIRED] = (Item(n)->skill[SK_ENHANCE][IB_WORN] * RANDOM(7));
            break;
        case 24:
            Item(n)->skill[SK_STUN][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_STUN][IB_WORN] > 12) {
                Item(n)->skill[SK_STUN][IB_WORN] = 12;
            }
            break;
        case 25:
            Item(n)->skill[SK_CURSE][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_CURSE][IB_WORN] > 12) {
                Item(n)->skill[SK_CURSE][IB_WORN] = 12;
            }
            break;
        case 26:
            Item(n)->skill[SK_BLESS][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_BLESS][IB_WORN] > 12) {
                Item(n)->skill[SK_BLESS][IB_WORN] = 12;
            }
            Item(n)->skill[SK_BLESS][IB_REQUIRED] = (Item(n)->skill[SK_BLESS][IB_WORN] * RANDOM(7));
            break;
        case 27:
            Item(n)->skill[SK_IDENT][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_IDENT][IB_WORN] > 12) {
                Item(n)->skill[SK_IDENT][IB_WORN] = 12;
            }
            Item(n)->skill[SK_IDENT][IB_REQUIRED] = (Item(n)->skill[SK_IDENT][IB_WORN] * RANDOM(7));
            break;
        case 28:
            Item(n)->skill[SK_RESIST][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_RESIST][IB_WORN] > 12) {
                Item(n)->skill[SK_RESIST][IB_WORN] = 12;
            }
            Item(n)->skill[SK_RESIST][IB_REQUIRED] = (Item(n)->skill[SK_RESIST][IB_WORN] * RANDOM(7));
            break;
        case 29:
            Item(n)->skill[SK_BLAST][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_BLAST][IB_WORN] > 12) {
                Item(n)->skill[SK_BLAST][IB_WORN] = 12;
            }
            break;
        case 30:
            Item(n)->skill[SK_DISPEL][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_DISPEL][IB_WORN] > 12) {
                Item(n)->skill[SK_DISPEL][IB_WORN] = 12;
            }
            break;
        case 31:
            Item(n)->skill[SK_HEAL][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_HEAL][IB_WORN] > 12) {
                Item(n)->skill[SK_HEAL][IB_WORN] = 12;
            }
            Item(n)->skill[SK_HEAL][IB_REQUIRED] = (Item(n)->skill[SK_HEAL][IB_WORN] * RANDOM(7));
            break;
        case 32:
            Item(n)->skill[SK_GHOST][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_GHOST][IB_WORN] > 12) {
                Item(n)->skill[SK_GHOST][IB_WORN] = 12;
            }
            break;
        case 33:
            Item(n)->skill[SK_REGEN][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_REGEN][IB_WORN] > 12) {
                Item(n)->skill[SK_REGEN][IB_WORN] = 12;
            }
            break;
        case 34:
            Item(n)->skill[SK_REST][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_REST][IB_WORN] > 12) {
                Item(n)->skill[SK_REST][IB_WORN] = 12;
            }
            Item(n)->skill[SK_REST][IB_REQUIRED] = (Item(n)->skill[SK_REST][IB_WORN] * RANDOM(7));
            break;
        case 35:
            Item(n)->skill[SK_MEDIT][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_MEDIT][IB_WORN] > 12) {
                Item(n)->skill[SK_MEDIT][IB_WORN] = 12;
            }
            break;
        case 36:
            Item(n)->skill[SK_SENSE][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_SENSE][IB_WORN] > 12) {
                Item(n)->skill[SK_SENSE][IB_WORN] = 12;
            }
            Item(n)->skill[SK_SENSE][IB_REQUIRED] = (Item(n)->skill[SK_SENSE][IB_WORN] * RANDOM(7));
            break;
        case 37:
            Item(n)->skill[SK_IMMUN][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_IMMUN][IB_WORN] > 12) {
                Item(n)->skill[SK_IMMUN][IB_WORN] = 12;
            }
            break;
        case 38:
            Item(n)->skill[SK_SURROUND][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_SURROUND][IB_WORN] > 12) {
                Item(n)->skill[SK_SURROUND][IB_WORN] = 12;
            }
            break;
        case 39:
            Item(n)->skill[SK_CONCEN][IB_WORN] += skill_value;
            if (Item(n)->skill[SK_CONCEN][IB_WORN] > 12) {
                Item(n)->skill[SK_CONCEN][IB_WORN] = 12;
            }
            break;
            // this will be created in future, right now it is not needed
            /*		case 40:
                        Item(n)->weapon[0] += skill_value;
                        if(Item(n)->weapon[0] > 12)
                        {
                                Item(n)->weapon[0] = 12;
                        }
                        break; */
        default:
            break;
        }
    }

    return Item(n);
}
/*	--end	*/

void Populator::reset_char(int n)
{
    int cn, m, z, pts = 0, cnt = 0;

    if (n < 1 || n >= MAXTCHARS) {
        return;
    }
    if (!CharTemplate(n)->used) {
        return;
    }
    if (!(CharTemplate(n)->flags & CF_RESPAWN)) {
        return;
    }

    xlog("Resetting char %d (%s)", n, CharTemplate(n)->name);

    for (z = 0; z < MAXATTRIB; z++) {
        for (m = 10; m < CharTemplate(n)->attrib[z][ST_BARE]; m++) {
            pts += RaiseCost::attrib(m, 3);
        }
    }

    for (m = 50; m < CharTemplate(n)->hp[ST_BARE]; m++) {
        pts += RaiseCost::hp(m, 3);
    }

    for (m = 50; m < CharTemplate(n)->end[ST_BARE]; m++) {
        pts += RaiseCost::end(m, 2);
    }

    for (m = 50; m < CharTemplate(n)->mana[ST_BARE]; m++) {
        pts += RaiseCost::mana(m, 3);
    }

    for (z = 0; z < MAXSKILL; z++) {
        if (z == SK_PERCEPT || z == SK_STEALTH || z == SK_LOCK) {
            continue;
        }
        for (m = 1; m < CharTemplate(n)->skill[z][ST_BARE]; m++) {
            pts += RaiseCost::skill(m, 2);
        }
    }

    CharTemplate(n)->points_tot = pts;

    for (Character co : Character::all()) {
        if (co->used != USE_ACTIVE) {
            continue;
        }
        if (co->temp == n) {
            xlog(" --> %s (%d) (%d,%d).", co->name, co.nr(), co->x, co->y);
            co.destroy_items();
            game().map.remove(co);
            co->used = USE_EMPTY;
            cnt++;
        }
    }

    for (m = 0; m < MAXEFFECT; m++) {
        if (Effect(m)->used != USE_ACTIVE) {
            continue;
        }
        if (Effect(m)->type == FX_RESPAWNTIMER && Effect(m)->data[FXD_TEMPLATE] == (unsigned int)n) {
            xlog(" --> effect %d", m);
            Effect(m)->used = USE_EMPTY;
            cnt++;
        }
    }

    for (m = 0; m < MAXITEM; m++) {
        if (Item(m)->used != USE_ACTIVE) {
            continue;
        }
        if (Item(m)->driver == IDR_TOMB && (cn = TombData(Item(m)).body()) != 0) {
            if (Character(cn)->temp == n) {
                xlog(" --> grave %d", m);
                Character(cn).destroy_items();
                Character(cn)->used = USE_EMPTY;
                TombData(Item(m)).set_body(0);
                cnt++;
            }
        }
    }

    if (cnt != 1) {
        xlog("AUTO-RESPAWN: Found %d instances of %s (%d)", cnt, CharTemplate(n)->name, n);
    }

    if (CharTemplate(n)->used == USE_ACTIVE) // schedule respawn
    {
        fx_add_effect(FX_RESPAWNTIMER, seconds(10), CharTemplate(n)->x, CharTemplate(n)->y, n);
    }
}

static int skillcost(int val, int dif, int start)
{
    int n, p = 0;

    for (n = start; n < val; n++) {
        p += RaiseCost::skill(n, dif);
    }

    return p;
}

void Populator::update_skills(void)
{
    int cn, n, t, p;

    for (cn = 1; cn < MAXCHARS; cn++) {
        if (!Character(cn).is_player()) {
            continue;
        }
        t = Character(cn)->temp;

        for (n = 0; n < MAXSKILL; n++) {
            if (Character(cn)->skill[n][ST_BARE] == 0 && CharTemplate(t)->skill[n][ST_BARE]) {
                Character(cn)->skill[n][ST_BARE] = CharTemplate(t)->skill[n][ST_BARE];
                xlog("added %s to %s", skilltab[n].name, Character(cn)->name);
            }
            if (CharTemplate(t)->skill[n][ST_MAX] < Character(cn)->skill[n][ST_BARE]) {
                p = skillcost(Character(cn)->skill[n][ST_BARE], Character(cn)->skill[n][ST_DIFFICULTY],
                              CharTemplate(t)->skill[n][ST_MAX]);
                xlog("reduced %s on %s from %d to %d, added %d exp", skilltab[n].name, Character(cn)->name,
                     Character(cn)->skill[n][ST_BARE], CharTemplate(t)->skill[n][ST_MAX], p);
                Character(cn)->skill[n][ST_BARE] = CharTemplate(t)->skill[n][ST_MAX];
                Character(cn)->points += p;
            }

            Character(cn)->skill[n][ST_PRESET] = CharTemplate(t)->skill[n][ST_PRESET];
            Character(cn)->skill[n][ST_MAX] = CharTemplate(t)->skill[n][ST_MAX];
            Character(cn)->skill[n][ST_DIFFICULTY] = CharTemplate(t)->skill[n][ST_DIFFICULTY];
        }
    }
    xlog("Changed Skills.");
}

void Populator::reset_item(int n)
{
    struct item tmp;

    if (n < 2 || n >= MAXTITEM) {
        return; // never reset blank template (1) stuff
    }
    xlog("Resetting item %d (%s)", n, ItemTemplate(n)->name);

    for (Item it : Item::all()) {
        if (it->used != USE_ACTIVE) {
            continue;
        }
        if (it->flags & IF_SPELL) {
            continue;
        }
        if (it->temp == n) {
            xlog(" --> %s (%d) (%d, %d,%d).", it->name, it.nr(), it->carried, it->x, it->y);
            // make light calculations and update characters!!!

            if ((ItemTemplate(n)->flags & (IF_TAKE | IF_LOOK | IF_LOOKSPECIAL | IF_USE | IF_USESPECIAL)) ||
                it->carried) {
                tmp = ItemTemplate(n).rec();
                tmp.x = it->x;
                tmp.y = it->y;
                tmp.carried = it->carried;
                tmp.temp = n;
                // do we need to copy more ? !!!
                it.rec() = tmp;
            } else {
                Tile::at(it->x, it->y)->it = 0;
                it->used = USE_EMPTY;
                Tile::at(it->x, it->y)->fsprite = ItemTemplate(n)->sprite[0];
                if (ItemTemplate(n)->flags & IF_MOVEBLOCK) {
                    Tile::at(it->x, it->y)->flags |= MF_MOVEBLOCK;
                }
                if (ItemTemplate(n)->flags & IF_SIGHTBLOCK) {
                    Tile::at(it->x, it->y)->flags |= MF_SIGHTBLOCK;
                }
            }
        }
    }
}

void Populator::reset_changed_items(void)
{
    static int changelist[] = {};
    int n;

    for (n = 0; n < (int)(sizeof(changelist) / sizeof(int)); n++) {
        reset_item(changelist[n]);
    }
}

#define RESETTICKER (TICKS * 60)

void Populator::tick(void)
{
    int nr;

    if (globals()->ticker - last_reset >= RESETTICKER) // reset one character per minute
    {
        nr = (globals()->ticker / RESETTICKER) % MAXTCHARS;
        if (nr > 0 && nr < MAXTCHARS) // yes, we're paranoid :)
        {
            reset_char(nr);
        }
        last_reset = globals()->ticker;
    }

    if (globals()->reset_char) {
        reset_char(globals()->reset_char);
        globals()->reset_char = 0;
    }
    if (globals()->reset_item) {
        reset_item(globals()->reset_item);
        globals()->reset_item = 0;
    }
}

void Populator::reset_all(void)
{
    int n;

    for (n = 1; n < MAXTCHARS; n++) {
        if (CharTemplate(n)->used != USE_EMPTY) {
            reset_char(n);
        }
    }
    for (n = 1; n < MAXTITEM; n++) {
        if (ItemTemplate(n)->used != USE_EMPTY && ItemTemplate(n)->driver != IDR_LAB13GATE1 &&
            ItemTemplate(n)->driver != IDR_LAB13GATE2) {
            reset_item(n);
        }
    }
}

void Populator::wipe(void)
{
    int n;

    for (Character co : Character::all()) {
        co.destroy_items();
        if (co->used == USE_ACTIVE) {
            game().map.remove(co);
        }

        co->used = USE_EMPTY;
    }

    for (Item it : Item::all()) {
        if (!(it->flags & IF_TAKE) && it->driver != IDR_TOMB) {
            continue;
        }
        if (it->used == USE_ACTIVE) {
            Tile::at(it->x, it->y)->it = 0;
        }
        it->used = USE_EMPTY;
    }

    for (n = 1; n < MAXEFFECT; n++) {
        if (Effect(n)->used == USE_EMPTY) {
            continue;
        }
        Effect(n)->used = USE_EMPTY;
    }

    globals()->players_created = 0;
    globals()->npcs_created = 0;
    globals()->players_died = 0;
    globals()->npcs_died = 0;
    globals()->expire_cnt = 0;
    globals()->expire_run = 0;
    globals()->gc_cnt = 0;
    globals()->gc_run = 0;
    globals()->lost_cnt = 0;
    globals()->lost_run = 0;
    globals()->reset_char = 0;
    globals()->reset_item = 0;
    globals()->total_online_time = 0;
    globals()->uptime = 0;
    for (n = 0; n < 24; n++) {
        globals()->online_per_hour[n] = 0;
    }
}

/* the characters "remove" keeps: players and their corpses */
static bool remove_keeps(Character c)
{
    if (c->used == USE_EMPTY) {
        return false;
    }
    if (c.is_body()) {
        return c.data(CHD_BODY_PLAYER) != 0;
    }
    return c.is_player();
}

/* a character number that no longer leads anywhere becomes 0 */
static unsigned short remove_unlink(unsigned short cn, const std::vector<bool> &gone)
{
    return (cn > 0 && cn < MAXCHARS && gone[cn]) ? 0 : cn;
}

/* remove (the job): everything except the players, their corpses and what
   they carry, wear or keep in a depot. NPCs, NPC corpses and graves, loose
   takeable items, respawn timers and the effects that would bring an NPC
   back go; the built world (doors, chests, signs, torches: items that can't
   be taken) and short visual effects stay. `populate` brings the NPCs back.
   (The original saved the players to files in .tmp/ for a pop_load that was
   never finished; this does the whole job in the world.) */
void Populator::remove(void)
{
    std::vector<bool> char_gone(MAXCHARS), item_keep(MAXITEM);
    int n, m, in, chars = 0, items = 0, effects = 0;

    for (Character c : Character::all()) {
        if (!remove_keeps(c)) {
            char_gone[c.nr()] = true;
            continue;
        }
        for (m = 0; m < MAXINV; m++) {
            if ((in = c->item[m]) > 0 && in < MAXITEM) {
                item_keep[in] = true;
            }
        }
        for (m = 0; m < MAXWORN; m++) {
            if ((in = c->worn[m]) > 0 && in < MAXITEM) {
                item_keep[in] = true;
            }
            if ((in = c->spell[m]) > 0 && in < MAXITEM) {
                item_keep[in] = true;
            }
        }
        for (m = 0; m < MAXDEPOT; m++) {
            if ((in = c->depot[m]) > 0 && in < MAXITEM) {
                item_keep[in] = true;
            }
        }
        if ((in = c.hand().item().nr()) > 0 && in < MAXITEM) {
            item_keep[in] = true;
        }
    }

    /* the effects first: some still point at characters that go */
    for (n = 1; n < MAXEFFECT; n++) {
        struct effect &fx = Effect(n).rec();
        bool go = false;

        if (fx.used == USE_EMPTY) {
            continue;
        }
        switch (fx.type) {
        case FX_RESPAWNTIMER:
        case FX_RESPAWNMIST:
            go = true;
            break;
        case FX_DEATHMIST:
        case FX_TOMB:
            go = fx.data[FXD_CHAR] >= MAXCHARS || char_gone[fx.data[FXD_CHAR]];
            break;
        case FX_UNQUEUESPELL:
            go = fx.data[FXD_SPELL_CHAR] >= MAXCHARS || char_gone[fx.data[FXD_SPELL_CHAR]];
            break;
        case FX_ITEMANIM:
            fx.data[FXD_ANIM_MONSTER] = 0; // the animation runs out, no monster comes
            break;
        }
        if (!go) {
            continue;
        }
        /* what the effect drew on its tile (or blocked) goes with it */
        m = XY2M(fx.data[FXD_X], fx.data[FXD_Y]);
        if (m >= 0 && m < MAPX * MAPY) {
            if (fx.type == FX_TOMB || (fx.type == FX_RESPAWNMIST && fx.duration < 9)) {
                Tile(m)->flags &= ~MF_MOVEBLOCK;
            }
            Tile(m)->flags &= ~(MF_GFX_DEATH | MF_GFX_TOMB);
        }
        fx.used = USE_EMPTY;
        effects++;
    }

    for (n = 1; n < MAXCHARS; n++) {
        if (!char_gone[n]) {
            continue;
        }
        Character(n).destroy_items();
        if (Character(n)->used == USE_ACTIVE && !Character(n).is_body()) {
            game().map.remove(Character(n));
        }
        Character(n)->used = USE_EMPTY;
        chars++;
    }

    for (Item it : Item::all()) {
        if (item_keep[it.nr()]) {
            continue;
        }
        if (it->driver == IDR_TOMB) {
            unsigned int body = TombData(it).body();
            if (body > 0 && body < MAXCHARS && !char_gone[body] && Character(body)->used != USE_EMPTY) {
                continue; // a player's grave
            }
        } else if (!(it->flags & IF_TAKE) && !it->carried) {
            continue; // part of the built world
        }
        if (it->used == USE_ACTIVE && !it->carried && it->x > 0 && it->x < MAPX && it->y > 0 && it->y < MAPY) {
            m = XY2M(it->x, it->y);
            if (Tile(m)->it == (unsigned int)it.nr()) {
                if (it->light[it->active ? 1 : 0]) {
                    game().map.add_light(it->x, it->y, -it->light[it->active ? 1 : 0]);
                }
                Tile(m)->it = 0;
            }
        }
        it->used = USE_EMPTY;
        items++;
    }

    /* the players' links to characters that are gone */
    for (Character c : Character::all()) {
        c->attack_cn = remove_unlink(c->attack_cn, char_gone);
        c->skill_target1 = remove_unlink(c->skill_target1, char_gone);
        c->current_enemy = remove_unlink(c->current_enemy, char_gone);
        for (m = 0; m < 4; m++) {
            c->enemy[m] = remove_unlink(c->enemy[m], char_gone);
        }
        if (c->data[CHD_COMPANION] > 0 && c->data[CHD_COMPANION] < MAXCHARS && char_gone[c->data[CHD_COMPANION]]) {
            c->data[CHD_COMPANION] = 0;
        }
    }

    xlog("Removed %d characters (with what they carried), %d loose items and %d effects; the players, "
         "their corpses and their items stay. populate brings the NPCs back.",
         chars, items, effects);
}

void Populator::populate(void)
{
    int n, m;

    xlog("Started Populate");

    xlog("Creating NPCs from Templates");

    for (n = 1; n < MAXTCHARS; n++) {
        if (CharTemplate(n)->used != USE_EMPTY) {
            for (m = 1; m < MAXCHARS; m++) {
                if (Character(m)->used != USE_ACTIVE) {
                    continue;
                }
                if (Character(m).is_body()) {
                    continue;
                }
                if (Character(m)->temp == n) {
                    break;
                }
            }
            if (m == MAXCHARS) {
                reset_char(n);
            }
        }
    }
}
