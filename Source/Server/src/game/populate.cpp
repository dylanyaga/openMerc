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
#include "core/raise_cost.h"
#include "game/npc/driver.h"
#include "app/game.h"

void init_lights(void)
{
    int x, y, in, m, cnt1 = 0, cnt2 = 0;

    for (y = m = 0; y < MAPY; y++) {
        for (x = 0; x < MAPX; x++, m++) {
            world.map[m].light = 0;
            world.map[m].dlight = 0;
        }
    }

    bool progress = isatty(STDOUT_FILENO); /* not into logs and pipes */

    for (y = m = 0; y < MAPY; y++) {
        if (progress) {
            printf("%4d/%4d (%d,%d)\r", y, MAPY, cnt1, cnt2);
            fflush(stdout);
        }
        for (x = 0; x < MAPX; x++, m++) {
            if (world.map[m].flags & MF_INDOORS) {
                cnt2++;
                game().map.compute_daylight(x, y);
            }
            if ((in = world.map[m].it) == 0) {
                continue;
            }
            if (world.items[in].active) {
                if (world.items[in].light[1]) {
                    game().map.add_light(x, y, world.items[in].light[1]);
                    cnt1++;
                }
            } else {
                if (world.items[in].light[0]) {
                    game().map.add_light(x, y, world.items[in].light[0]);
                    cnt1++;
                }
            }
        }
    }
}

int pop_create_item(int temp, int cn)
{
    int in = 0;

    if (!in && world.chars[cn].alignment < 0 && !RANDOM(150)) {
        switch (temp) // gorn uniques
        {
        case IT_BRONZE_DAGGER:
            in = god_create_item(IT_GORN_BRONZE_DAGGER);
            break; // bronze dagger
        case IT_STEEL_DAGGER:
            in = god_create_item(IT_GORN_STEEL_DAGGER);
            break; // steel dagger
        case IT_GOLDEN_DAGGER:
            in = god_create_item(IT_GORN_GOLDEN_DAGGER);
            break; // gold dagger
        case IT_CRYSTAL_DAGGER:
            in = god_create_item(IT_GORN_CRYSTAL_DAGGER);
            break; // crystal dagger
        case IT_TITANIUM_DAGGER:
            in = god_create_item(IT_GORN_TITANIUM_DAGGER);
            break; // titan dagger
        case IT_BRONZE_SWORD:
            in = god_create_item(IT_GORN_BRONZE_SWORD);
            break; // bronze sword
        case IT_STEEL_SWORD:
            in = god_create_item(IT_GORN_STEEL_SWORD);
            break; // steel sword
        case IT_GOLDEN_SWORD:
            in = god_create_item(IT_GORN_GOLDEN_SWORD);
            break; // gold sword
        case IT_CRYSTAL_SWORD:
            in = god_create_item(IT_GORN_CRYSTAL_SWORD);
            break; // crystal sword
        case IT_TITANIUM_SWORD:
            in = god_create_item(IT_GORN_TITANIUM_SWORD);
            break; // titan sword
        case IT_BRONZE_TWOHANDER:
            in = god_create_item(IT_GORN_BRONZE_TWOHANDER);
            break; // bronze two
        case IT_STEEL_TWOHANDER:
            in = god_create_item(IT_GORN_STEEL_TWOHANDER);
            break; // steel two
        case IT_GOLDEN_TWOHANDER:
            in = god_create_item(IT_GORN_GOLDEN_TWOHANDER);
            break; // gold two
        case IT_CRYSTAL_TWOHANDER:
            in = god_create_item(IT_GORN_CRYSTAL_TWOHANDER);
            break; // crystal two
        case IT_TITANIUM_TWOHANDER:
            in = god_create_item(IT_GORN_TITANIUM_TWOHANDER);
            break; // titan two
        default:
            break;
        }
    }

    if (!in && world.chars[cn].alignment < 0 && !RANDOM(150)) {
        switch (temp) // kwai uniques
        {
        case IT_BRONZE_DAGGER:
            in = god_create_item(IT_KWAI_BRONZE_DAGGER);
            break; // bronze dagger
        case IT_STEEL_DAGGER:
            in = god_create_item(IT_KWAI_STEEL_DAGGER);
            break; // steel dagger
        case IT_GOLDEN_DAGGER:
            in = god_create_item(IT_KWAI_GOLDEN_DAGGER);
            break; // gold dagger
        case IT_CRYSTAL_DAGGER:
            in = god_create_item(IT_KWAI_CRYSTAL_DAGGER);
            break; // crystal dagger
        case IT_TITANIUM_DAGGER:
            in = god_create_item(IT_KWAI_TITANIUM_DAGGER);
            break; // titan dagger
        case IT_BRONZE_SWORD:
            in = god_create_item(IT_KWAI_BRONZE_SWORD);
            break; // bronze sword
        case IT_STEEL_SWORD:
            in = god_create_item(IT_KWAI_STEEL_SWORD);
            break; // steel sword
        case IT_GOLDEN_SWORD:
            in = god_create_item(IT_KWAI_GOLDEN_SWORD);
            break; // gold sword
        case IT_CRYSTAL_SWORD:
            in = god_create_item(IT_KWAI_CRYSTAL_SWORD);
            break; // crystal sword
        case IT_TITANIUM_SWORD:
            in = god_create_item(IT_KWAI_TITANIUM_SWORD);
            break; // titan sword
        case IT_BRONZE_TWOHANDER:
            in = god_create_item(IT_KWAI_BRONZE_TWOHANDER);
            break; // bronze two
        case IT_STEEL_TWOHANDER:
            in = god_create_item(IT_KWAI_STEEL_TWOHANDER);
            break; // steel two
        case IT_GOLDEN_TWOHANDER:
            in = god_create_item(IT_KWAI_GOLDEN_TWOHANDER);
            break; // gold two
        case IT_CRYSTAL_TWOHANDER:
            in = god_create_item(IT_KWAI_CRYSTAL_TWOHANDER);
            break; // crystal two
        case IT_TITANIUM_TWOHANDER:
            in = god_create_item(IT_KWAI_TITANIUM_TWOHANDER);
            break; // titan two
        default:
            break;
        }
    }

    if (!in && world.chars[cn].alignment < 0 && !RANDOM(150)) {
        switch (temp) // purple one uniques
        {
        case IT_BRONZE_DAGGER:
            in = god_create_item(IT_PURPLE_BRONZE_DAGGER);
            break; // bronze dagger
        case IT_STEEL_DAGGER:
            in = god_create_item(IT_PURPLE_STEEL_DAGGER);
            break; // steel dagger
        case IT_GOLDEN_DAGGER:
            in = god_create_item(IT_PURPLE_GOLDEN_DAGGER);
            break; // gold dagger
        case IT_CRYSTAL_DAGGER:
            in = god_create_item(IT_PURPLE_CRYSTAL_DAGGER);
            break; // crystal dagger
        case IT_TITANIUM_DAGGER:
            in = god_create_item(IT_PURPLE_TITANIUM_DAGGER);
            break; // titan dagger
        case IT_BRONZE_SWORD:
            in = god_create_item(IT_PURPLE_BRONZE_SWORD);
            break; // bronze sword
        case IT_STEEL_SWORD:
            in = god_create_item(IT_PURPLE_STEEL_SWORD);
            break; // steel sword
        case IT_GOLDEN_SWORD:
            in = god_create_item(IT_PURPLE_GOLDEN_SWORD);
            break; // gold sword
        case IT_CRYSTAL_SWORD:
            in = god_create_item(IT_PURPLE_CRYSTAL_SWORD);
            break; // crystal sword
        case IT_TITANIUM_SWORD:
            in = god_create_item(IT_PURPLE_TITANIUM_SWORD);
            break; // titan sword
        case IT_BRONZE_TWOHANDER:
            in = god_create_item(IT_PURPLE_BRONZE_TWOHANDER);
            break; // bronze two
        case IT_STEEL_TWOHANDER:
            in = god_create_item(IT_PURPLE_STEEL_TWOHANDER);
            break; // steel two
        case IT_GOLDEN_TWOHANDER:
            in = god_create_item(IT_PURPLE_GOLDEN_TWOHANDER);
            break; // gold two
        case IT_CRYSTAL_TWOHANDER:
            in = god_create_item(IT_PURPLE_CRYSTAL_TWOHANDER);
            break; // crystal two
        case IT_TITANIUM_TWOHANDER:
            in = god_create_item(IT_PURPLE_TITANIUM_TWOHANDER);
            break; // titan two
        default:
            break;
        }
    }

    if (!in && world.chars[cn].alignment < 0 && !RANDOM(150)) {
        switch (temp) // skua uniques
        {
        case IT_BRONZE_DAGGER:
            in = god_create_item(IT_SKUA_BRONZE_DAGGER);
            break; // bronze dagger
        case IT_STEEL_DAGGER:
            in = god_create_item(IT_SKUA_STEEL_DAGGER);
            break; // steel dagger
        case IT_GOLDEN_DAGGER:
            in = god_create_item(IT_SKUA_GOLDEN_DAGGER);
            break; // gold dagger
        case IT_CRYSTAL_DAGGER:
            in = god_create_item(IT_SKUA_CRYSTAL_DAGGER);
            break; // crystal dagger
        case IT_TITANIUM_DAGGER:
            in = god_create_item(IT_SKUA_TITANIUM_DAGGER);
            break; // titan dagger
        case IT_BRONZE_SWORD:
            in = god_create_item(IT_SKUA_BRONZE_SWORD);
            break; // bronze sword
        case IT_STEEL_SWORD:
            in = god_create_item(IT_SKUA_STEEL_SWORD);
            break; // steel sword
        case IT_GOLDEN_SWORD:
            in = god_create_item(IT_SKUA_GOLDEN_SWORD);
            break; // gold sword
        case IT_CRYSTAL_SWORD:
            in = god_create_item(IT_SKUA_CRYSTAL_SWORD);
            break; // crystal sword
        case IT_TITANIUM_SWORD:
            in = god_create_item(IT_SKUA_TITANIUM_SWORD);
            break; // titan sword
        case IT_BRONZE_TWOHANDER:
            in = god_create_item(IT_SKUA_BRONZE_TWOHANDER);
            break; // bronze two
        case IT_STEEL_TWOHANDER:
            in = god_create_item(IT_SKUA_STEEL_TWOHANDER);
            break; // steel two
        case IT_GOLDEN_TWOHANDER:
            in = god_create_item(IT_SKUA_GOLDEN_TWOHANDER);
            break; // gold two
        case IT_CRYSTAL_TWOHANDER:
            in = god_create_item(IT_SKUA_CRYSTAL_TWOHANDER);
            break; // crystal two
        case IT_TITANIUM_TWOHANDER:
            in = god_create_item(IT_SKUA_TITANIUM_TWOHANDER);
            break; // titan two
        default:
            break;
        }
    }
    if (!in) {
        in = god_create_item(temp);
        if (in && world.items[in].max_damage > 0) {
            if (RANDOM(2)) {
                world.items[in].current_damage = world.items[in].max_damage + 1;
                item_age(in);
            }
            world.items[in].current_damage = RANDOM(world.items[in].max_damage);
        }
    } else {
        xlog("%s got unique item %s.", world.chars[cn].name, world.items[in].name);
    }

    return in;
}

int pop_create_bonus(int cn, int chance)
{
    int n;

    // this check removed from here for speed reasons
    // they are the same as in pop_create_bonus_belt()
    // if (RANDOM(chance)) return 0;

    if (world.chars[cn].points_tot > 20000000) {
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
    } else if (world.chars[cn].points_tot > 1500000) {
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
    } else if (world.chars[cn].points_tot > 125000) {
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
    } else if (world.chars[cn].points_tot > 11250) {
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
        n = god_create_item(n);

        chlog(cn, "got %s (t=%d)", world.items[n].name, world.items[n].temp);
    }

    return n;
}

/*	Added by SoulHunter  04.04.2000	*/
int pop_create_bonus_belt(int cn)
{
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
        return 0; //
    }
    if (n) {
        n = god_create_item(n); // creating belt from template
        if (!n) {
            return 0; // return if failed
        }
        // problem is if we keep template for newly created and
        // then changed item, it sometimes doesnt keep changes
        // we need template number for is_belt() function
        // but seems there is some checks by template so we reset it
        // and people wont notice belt :)
        world.items[n].temp = 0; // clearing template
        world.items[n].sprite[0] = 16964;
        strcpy(world.items[n].name, "Rainbow Belt");
        strcpy(world.items[n].description, "An ancient belt. It seems to be highly magical");
        strcpy(world.items[n].reference, "rainbow belt");
        // putting message about created belt into log-file
        chlog(cn, ", with rank %d, got %s (t=%d)", rank, world.items[n].name, world.items[n].temp);
    }

    j = RANDOM(rank); // how many skills will be in belt?
    if (j == 0) {
        j = 1; //
    }
    world.items[n].power += 5 * j;     // counting power of item, *remind* power = 10 in template
    world.items[n].value += 10000 * j; // counting price value, value = 100 in template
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
            world.items[n].attrib[AT_BRAVE][0] += skill_value;
            // this will check for max level = 12
            // and if it is reached, will down it back to 12
            if (world.items[n].attrib[AT_BRAVE][0] > 12) {
                world.items[n].attrib[AT_BRAVE][0] = 12;
            }
            // this line will set requirements
            world.items[n].attrib[AT_BRAVE][2] = 10 + (world.items[n].attrib[AT_BRAVE][0] * RANDOM(7));
            break;
        case 1:
            world.items[n].attrib[AT_WILL][0] += skill_value;
            if (world.items[n].attrib[AT_WILL][0] > 12) {
                world.items[n].attrib[AT_WILL][0] = 12;
            }
            world.items[n].attrib[AT_WILL][2] = 10 + (world.items[n].attrib[AT_WILL][0] * RANDOM(7));
            break;
        case 2:
            world.items[n].attrib[AT_INT][0] += skill_value;
            if (world.items[n].attrib[AT_INT][0] > 12) {
                world.items[n].attrib[AT_INT][0] = 12;
            }
            world.items[n].attrib[AT_INT][2] = 10 + (world.items[n].attrib[AT_INT][0] * RANDOM(7));
            break;
        case 3:
            world.items[n].attrib[AT_AGIL][0] += skill_value;
            if (world.items[n].attrib[AT_AGIL][0] > 12) {
                world.items[n].attrib[AT_AGIL][0] = 12;
            }
            world.items[n].attrib[AT_AGIL][2] = 10 + (world.items[n].attrib[AT_AGIL][0] * RANDOM(7));
            break;
        case 4:
            world.items[n].attrib[AT_STREN][0] += skill_value;
            if (world.items[n].attrib[AT_STREN][0] > 12) {
                world.items[n].attrib[AT_STREN][0] = 12;
            }
            world.items[n].attrib[AT_STREN][2] = 10 + (world.items[n].attrib[AT_STREN][0] * RANDOM(7));
            break;
        case 5:
            world.items[n].hp[0] += (skill_value * 5);
            if (world.items[n].hp[0] > 60) {
                world.items[n].hp[0] = 60;
            }
            world.items[n].hp[2] = 50 + (world.items[n].hp[0] * RANDOM(7));
            break;
        case 6:
            world.items[n].end[0] += (skill_value * 5);
            if (world.items[n].end[0] > 60) {
                world.items[n].end[0] = 60;
            }
            world.items[n].end[2] = 50 + (world.items[n].end[0] * RANDOM(7));
            break;
        case 7:
            world.items[n].mana[0] += (skill_value * 5);
            if (world.items[n].mana[0] > 60) {
                world.items[n].mana[0] = 60;
            }
            world.items[n].mana[2] = 50 + (world.items[n].mana[0] * RANDOM(7));
            break;
        case 8:
            world.items[n].armor[0] += skill_value;
            if (world.items[n].armor[0] > 12) {
                world.items[n].armor[0] = 12;
            }
            break;
        case 9:
            world.items[n].skill[SK_WARCRY][0] += skill_value;
            if (world.items[n].skill[SK_WARCRY][0] > 12) {
                world.items[n].skill[SK_WARCRY][0] = 12;
            }
            break;
        case 10:
            world.items[n].skill[SK_HAND][0] += skill_value;
            if (world.items[n].skill[SK_HAND][0] > 12) {
                world.items[n].skill[SK_HAND][0] = 12;
            }
            world.items[n].skill[SK_HAND][2] = (world.items[n].skill[SK_HAND][0] * RANDOM(7));
            break;
        case 11:
            world.items[n].skill[SK_SWORD][0] += skill_value;
            if (world.items[n].skill[SK_SWORD][0] > 12) {
                world.items[n].skill[SK_SWORD][0] = 12;
            }
            break;
        case 12:
            world.items[n].skill[SK_DAGGER][0] += skill_value;
            if (world.items[n].skill[SK_DAGGER][0] > 12) {
                world.items[n].skill[SK_DAGGER][0] = 12;
            }
            break;
        case 13:
            world.items[n].skill[SK_TWOHAND][0] += skill_value;
            if (world.items[n].skill[SK_TWOHAND][0] > 12) {
                world.items[n].skill[SK_TWOHAND][0] = 12;
            }
            break;
        case 14:
            world.items[n].skill[SK_LOCK][0] += skill_value;
            if (world.items[n].skill[SK_LOCK][0] > 12) {
                world.items[n].skill[SK_LOCK][0] = 12;
            }
            world.items[n].skill[SK_LOCK][2] = (world.items[n].skill[SK_LOCK][0] * RANDOM(7));
            break;
        case 15:
            world.items[n].skill[SK_STEALTH][0] += skill_value;
            if (world.items[n].skill[SK_STEALTH][0] > 12) {
                world.items[n].skill[SK_STEALTH][0] = 12;
            }
            break;
        case 16:
            world.items[n].skill[SK_PERCEPT][0] += skill_value;
            if (world.items[n].skill[SK_PERCEPT][0] > 12) {
                world.items[n].skill[SK_PERCEPT][0] = 12;
            }
            world.items[n].skill[SK_PERCEPT][2] = (world.items[n].skill[SK_PERCEPT][0] * RANDOM(7));
            break;
        case 17:
            world.items[n].skill[SK_MSHIELD][0] += skill_value;
            if (world.items[n].skill[SK_MSHIELD][0] > 12) {
                world.items[n].skill[SK_MSHIELD][0] = 12;
            }
            break;
        case 18:
            world.items[n].skill[SK_BARTER][0] += skill_value;
            if (world.items[n].skill[SK_BARTER][0] > 12) {
                world.items[n].skill[SK_BARTER][0] = 12;
            }
            world.items[n].skill[SK_BARTER][2] = (world.items[n].skill[SK_BARTER][0] * RANDOM(7));
            break;
        case 19:
            world.items[n].skill[SK_REPAIR][0] += skill_value;
            if (world.items[n].skill[SK_REPAIR][0] > 12) {
                world.items[n].skill[SK_REPAIR][0] = 12;
            }
            world.items[n].skill[SK_REPAIR][2] = (world.items[n].skill[SK_REPAIR][0] * RANDOM(7));
            break;
        case 20:
            world.items[n].skill[SK_LIGHT][0] += skill_value;
            if (world.items[n].skill[SK_LIGHT][0] > 12) {
                world.items[n].skill[SK_LIGHT][0] = 12;
            }
            world.items[n].skill[SK_LIGHT][2] = (world.items[n].skill[SK_LIGHT][0] * RANDOM(7));
            break;
        case 21:
            world.items[n].skill[SK_RECALL][0] += skill_value;
            if (world.items[n].skill[SK_RECALL][0] > 12) {
                world.items[n].skill[SK_RECALL][0] = 12;
            }
            world.items[n].skill[SK_RECALL][2] = (world.items[n].skill[SK_RECALL][0] * RANDOM(7));
            break;
        case 22:
            world.items[n].skill[SK_PROTECT][0] += skill_value;
            if (world.items[n].skill[SK_PROTECT][0] > 12) {
                world.items[n].skill[SK_PROTECT][0] = 12;
            }
            world.items[n].skill[SK_PROTECT][2] = (world.items[n].skill[SK_PROTECT][0] * RANDOM(7));
            break;
        case 23:
            world.items[n].skill[SK_ENHANCE][0] += skill_value;
            if (world.items[n].skill[SK_ENHANCE][0] > 12) {
                world.items[n].skill[SK_ENHANCE][0] = 12;
            }
            world.items[n].skill[SK_ENHANCE][2] = (world.items[n].skill[SK_ENHANCE][0] * RANDOM(7));
            break;
        case 24:
            world.items[n].skill[SK_STUN][0] += skill_value;
            if (world.items[n].skill[SK_STUN][0] > 12) {
                world.items[n].skill[SK_STUN][0] = 12;
            }
            break;
        case 25:
            world.items[n].skill[SK_CURSE][0] += skill_value;
            if (world.items[n].skill[SK_CURSE][0] > 12) {
                world.items[n].skill[SK_CURSE][0] = 12;
            }
            break;
        case 26:
            world.items[n].skill[SK_BLESS][0] += skill_value;
            if (world.items[n].skill[SK_BLESS][0] > 12) {
                world.items[n].skill[SK_BLESS][0] = 12;
            }
            world.items[n].skill[SK_BLESS][2] = (world.items[n].skill[SK_BLESS][0] * RANDOM(7));
            break;
        case 27:
            world.items[n].skill[SK_IDENT][0] += skill_value;
            if (world.items[n].skill[SK_IDENT][0] > 12) {
                world.items[n].skill[SK_IDENT][0] = 12;
            }
            world.items[n].skill[SK_IDENT][2] = (world.items[n].skill[SK_IDENT][0] * RANDOM(7));
            break;
        case 28:
            world.items[n].skill[SK_RESIST][0] += skill_value;
            if (world.items[n].skill[SK_RESIST][0] > 12) {
                world.items[n].skill[SK_RESIST][0] = 12;
            }
            world.items[n].skill[SK_RESIST][2] = (world.items[n].skill[SK_RESIST][0] * RANDOM(7));
            break;
        case 29:
            world.items[n].skill[SK_BLAST][0] += skill_value;
            if (world.items[n].skill[SK_BLAST][0] > 12) {
                world.items[n].skill[SK_BLAST][0] = 12;
            }
            break;
        case 30:
            world.items[n].skill[SK_DISPEL][0] += skill_value;
            if (world.items[n].skill[SK_DISPEL][0] > 12) {
                world.items[n].skill[SK_DISPEL][0] = 12;
            }
            break;
        case 31:
            world.items[n].skill[SK_HEAL][0] += skill_value;
            if (world.items[n].skill[SK_HEAL][0] > 12) {
                world.items[n].skill[SK_HEAL][0] = 12;
            }
            world.items[n].skill[SK_HEAL][2] = (world.items[n].skill[SK_HEAL][0] * RANDOM(7));
            break;
        case 32:
            world.items[n].skill[SK_GHOST][0] += skill_value;
            if (world.items[n].skill[SK_GHOST][0] > 12) {
                world.items[n].skill[SK_GHOST][0] = 12;
            }
            break;
        case 33:
            world.items[n].skill[SK_REGEN][0] += skill_value;
            if (world.items[n].skill[SK_REGEN][0] > 12) {
                world.items[n].skill[SK_REGEN][0] = 12;
            }
            break;
        case 34:
            world.items[n].skill[SK_REST][0] += skill_value;
            if (world.items[n].skill[SK_REST][0] > 12) {
                world.items[n].skill[SK_REST][0] = 12;
            }
            world.items[n].skill[SK_REST][2] = (world.items[n].skill[SK_REST][0] * RANDOM(7));
            break;
        case 35:
            world.items[n].skill[SK_MEDIT][0] += skill_value;
            if (world.items[n].skill[SK_MEDIT][0] > 12) {
                world.items[n].skill[SK_MEDIT][0] = 12;
            }
            break;
        case 36:
            world.items[n].skill[SK_SENSE][0] += skill_value;
            if (world.items[n].skill[SK_SENSE][0] > 12) {
                world.items[n].skill[SK_SENSE][0] = 12;
            }
            world.items[n].skill[SK_SENSE][2] = (world.items[n].skill[SK_SENSE][0] * RANDOM(7));
            break;
        case 37:
            world.items[n].skill[SK_IMMUN][0] += skill_value;
            if (world.items[n].skill[SK_IMMUN][0] > 12) {
                world.items[n].skill[SK_IMMUN][0] = 12;
            }
            break;
        case 38:
            world.items[n].skill[SK_SURROUND][0] += skill_value;
            if (world.items[n].skill[SK_SURROUND][0] > 12) {
                world.items[n].skill[SK_SURROUND][0] = 12;
            }
            break;
        case 39:
            world.items[n].skill[SK_CONCEN][0] += skill_value;
            if (world.items[n].skill[SK_CONCEN][0] > 12) {
                world.items[n].skill[SK_CONCEN][0] = 12;
            }
            break;
            // this will be created in future, right now it is not needed
            /*		case 40:
                        world.items[n].weapon[0] += skill_value;
                        if(world.items[n].weapon[0] > 12)
                        {
                                world.items[n].weapon[0] = 12;
                        }
                        break; */
        default:
            break;
        }
    }

    return n;
}
/*	--end	*/

int pop_create_char(int n, int drop)
{
    int cn, tmp, m, flag = 0, hasitems = 0, chance;

    for (cn = 1; cn < MAXCHARS; cn++) {
        if (world.chars[cn].used == USE_EMPTY) {
            break;
        }
    }
    if (cn == MAXCHARS) {
        xlog("MAXCHARS reached!\n");
        return 0;
    }

    world.chars[cn] = world.char_templates[n];
    world.chars[cn].pass1 = RANDOM(0x3fffffff);
    world.chars[cn].pass2 = RANDOM(0x3fffffff);
    world.chars[cn].temp = n;

    for (m = 0; m < 40; m++) {
        if ((tmp = world.chars[cn].item[m]) != 0) {
            tmp = god_create_item(tmp);
            if (!tmp) {
                flag = 1;
                world.chars[cn].item[m] = 0;
            } else {
                world.items[tmp].carried = cn;
                world.chars[cn].item[m] = tmp;
                hasitems = 1;
            }
        }
    }

    for (m = 0; m < 20; m++) {
        if ((tmp = world.chars[cn].worn[m]) != 0) {
            tmp = pop_create_item(tmp, cn);
            if (!tmp) {
                flag = 1;
                world.chars[cn].worn[m] = 0;
            } else {
                world.items[tmp].carried = cn;
                world.chars[cn].worn[m] = tmp;
                hasitems = 1;
            }
        }
    }

    for (m = 0; m < 20; m++) {
        if (world.chars[cn].spell[m] != 0) {
            world.chars[cn].spell[m] = 0;
        }
    }

    if ((tmp = world.chars[cn].citem) != 0) {
        tmp = god_create_item(tmp);
        if (!tmp) {
            flag = 1;
            world.chars[cn].citem = 0;
        } else {
            world.items[tmp].carried = cn;
            world.chars[cn].citem = tmp;
        }
    }

    if (flag) {
        god_destroy_items(cn);
        world.chars[cn].used = USE_EMPTY;
        return 0;
    }

    world.chars[cn].a_end = 1000000;
    world.chars[cn].a_hp = 1000000;
    if (world.chars[cn].skill[SK_MEDIT][0]) {
        world.chars[cn].a_mana = 1000000;
    } else {
        world.chars[cn].a_mana = RANDOM(8) * RANDOM(8) * RANDOM(8) * RANDOM(8) * 100;
    }
    world.chars[cn].dir = DX_DOWN;
    world.chars[cn].data[CHD_AWAKE] = TICKS * 60;

    chance = 25;
    if (!world.chars[cn].skill[SK_MEDIT][0] && world.chars[cn].a_mana > 15 * 100) {
        chance -= 6;
    }
    if (!world.chars[cn].skill[SK_MEDIT][0] && world.chars[cn].a_mana > 30 * 100) {
        chance -= 6;
    }
    if (!world.chars[cn].skill[SK_MEDIT][0] && world.chars[cn].a_mana > 65 * 100) {
        chance -= 6;
    }

    if (world.chars[cn].alignment < 0) {
        for (m = 0; m < 40; m++) {
            if (world.chars[cn].item[m] == 0 && hasitems) {
                // this check placed here for speed reasons
                // they are the same as in pop_create_bonus_belt()
                if (RANDOM(chance) == 0) {
                    tmp = pop_create_bonus(cn, chance);
                    if (tmp) {
                        world.items[tmp].carried = cn;
                        world.chars[cn].item[m] = tmp;
                    }
                }
                break;
            }
        }

        /*	Added by SoulHunter  04.04.2000	*/
        // creating rainbow belts
        for (m = 0; m < 40; m++) {
            if (world.chars[cn].item[m] == 0 && hasitems) {
                //	item will be created with chance 1 from 10000
                // this check placed here for speed reasons
                if (RANDOM(10000) == 0) {
                    tmp = pop_create_bonus_belt(cn);
                    if (tmp) {
                        world.items[tmp].carried = cn;
                        world.chars[cn].item[m] = tmp;
                    }
                }
                break;
            }
        }
        /*	--end	*/
    }

    if (drop) {
        if (!god_drop_char(cn, world.chars[cn].x, world.chars[cn].y)) {
            printf("Could not drop char %d\n", n);
            god_destroy_items(cn);
            world.chars[cn].used = USE_EMPTY;
            return 0;
        }
    }

    Character(cn).update();
    world.globals->npcs_created++;
    return cn;
}

void reset_char(int n)
{
    int cn, m, z, pts = 0, cnt = 0;

    if (n < 1 || n >= MAXTCHARS) {
        return;
    }
    if (!world.char_templates[n].used) {
        return;
    }
    if (!(world.char_templates[n].flags & CF_RESPAWN)) {
        return;
    }

    xlog("Resetting char %d (%s)", n, world.char_templates[n].name);

    for (z = 0; z < 5; z++) {
        for (m = 10; m < world.char_templates[n].attrib[z][0]; m++) {
            pts += RaiseCost::attrib(m, 3);
        }
    }

    for (m = 50; m < world.char_templates[n].hp[0]; m++) {
        pts += RaiseCost::hp(m, 3);
    }

    for (m = 50; m < world.char_templates[n].end[0]; m++) {
        pts += RaiseCost::end(m, 2);
    }

    for (m = 50; m < world.char_templates[n].mana[0]; m++) {
        pts += RaiseCost::mana(m, 3);
    }

    for (z = 0; z < 50; z++) {
        if (z == SK_PERCEPT || z == SK_STEALTH || z == SK_LOCK) {
            continue;
        }
        for (m = 1; m < world.char_templates[n].skill[z][0]; m++) {
            pts += RaiseCost::skill(m, 2);
        }
    }

    world.char_templates[n].points_tot = pts;

    for (cn = 1; cn < MAXCHARS; cn++) {
        if (world.chars[cn].used != USE_ACTIVE) {
            continue;
        }
        if (world.chars[cn].temp == n) {
            xlog(" --> %s (%d) (%d,%d).", world.chars[cn].name, cn, world.chars[cn].x, world.chars[cn].y);
            god_destroy_items(cn);
            game().map.remove(Character(cn));
            world.chars[cn].used = USE_EMPTY;
            cnt++;
        }
    }

    for (m = 0; m < MAXEFFECT; m++) {
        if (world.effects[m].used != USE_ACTIVE) {
            continue;
        }
        if (world.effects[m].type == FX_RESPAWNTIMER && world.effects[m].data[FXD_TEMPLATE] == (unsigned int)n) {
            xlog(" --> effect %d", m);
            world.effects[m].used = USE_EMPTY;
            cnt++;
        }
    }

    for (m = 0; m < MAXITEM; m++) {
        if (world.items[m].used != USE_ACTIVE) {
            continue;
        }
        if (world.items[m].driver == IDR_TOMB && (cn = world.items[m].data[IDD_TOMB_BODY]) != 0) {
            if (world.chars[cn].temp == n) {
                xlog(" --> grave %d", m);
                god_destroy_items(cn);
                world.chars[cn].used = USE_EMPTY;
                world.items[m].data[IDD_TOMB_BODY] = 0;
                cnt++;
            }
        }
    }

    if (cnt != 1) {
        xlog("AUTO-RESPAWN: Found %d instances of %s (%d)", cnt, world.char_templates[n].name, n);
    }

    if (world.char_templates[n].used == USE_ACTIVE) // schedule respawn
    {
        fx_add_effect(FX_RESPAWNTIMER, TICKS * 10, world.char_templates[n].x, world.char_templates[n].y, n);
    }
}

int skillcost(int val, int dif, int start)
{
    int n, p = 0;

    for (n = start; n < val; n++) {
        p += RaiseCost::skill(n, dif);
    }

    return p;
}

void pop_skill(void)
{
    int cn, n, t, p;

    for (cn = 1; cn < MAXCHARS; cn++) {
        if (!(world.chars[cn].flags & (CF_PLAYER))) {
            continue;
        }
        t = world.chars[cn].temp;

        for (n = 0; n < 50; n++) {
            if (world.chars[cn].skill[n][0] == 0 && world.char_templates[t].skill[n][0]) {
                world.chars[cn].skill[n][0] = world.char_templates[t].skill[n][0];
                xlog("added %s to %s", skilltab[n].name, world.chars[cn].name);
            }
            if (world.char_templates[t].skill[n][2] < world.chars[cn].skill[n][0]) {
                p = skillcost(world.chars[cn].skill[n][0], world.chars[cn].skill[n][3],
                              world.char_templates[t].skill[n][2]);
                xlog("reduced %s on %s from %d to %d, added %d exp", skilltab[n].name, world.chars[cn].name,
                     world.chars[cn].skill[n][0], world.char_templates[t].skill[n][2], p);
                world.chars[cn].skill[n][0] = world.char_templates[t].skill[n][2];
                world.chars[cn].points += p;
            }

            world.chars[cn].skill[n][1] = world.char_templates[t].skill[n][1];
            world.chars[cn].skill[n][2] = world.char_templates[t].skill[n][2];
            world.chars[cn].skill[n][3] = world.char_templates[t].skill[n][3];
        }
    }
    xlog("Changed Skills.");
}

void reset_item(int n)
{
    int in;
    struct item tmp;

    if (n < 2 || n >= MAXTITEM) {
        return; // never reset blank template (1) stuff
    }
    xlog("Resetting item %d (%s)", n, world.item_templates[n].name);

    for (in = 1; in < MAXITEM; in++) {
        if (world.items[in].used != USE_ACTIVE) {
            continue;
        }
        if (world.items[in].flags & IF_SPELL) {
            continue;
        }
        if (world.items[in].temp == n) {
            xlog(" --> %s (%d) (%d, %d,%d).", world.items[in].name, in, world.items[in].carried, world.items[in].x,
                 world.items[in].y);
            // make light calculations and update characters!!!

            if ((world.item_templates[n].flags & (IF_TAKE | IF_LOOK | IF_LOOKSPECIAL | IF_USE | IF_USESPECIAL)) ||
                world.items[in].carried) {
                tmp = world.item_templates[n];
                tmp.x = world.items[in].x;
                tmp.y = world.items[in].y;
                tmp.carried = world.items[in].carried;
                tmp.temp = n;
                // do we need to copy more ? !!!
                world.items[in] = tmp;
            } else {
                world.map[world.items[in].x + world.items[in].y * MAPX].it = 0;
                world.items[in].used = USE_EMPTY;
                world.map[world.items[in].x + world.items[in].y * MAPX].fsprite = world.item_templates[n].sprite[0];
                if (world.item_templates[n].flags & IF_MOVEBLOCK) {
                    world.map[world.items[in].x + world.items[in].y * MAPX].flags |= MF_MOVEBLOCK;
                }
                if (world.item_templates[n].flags & IF_SIGHTBLOCK) {
                    world.map[world.items[in].x + world.items[in].y * MAPX].flags |= MF_SIGHTBLOCK;
                }
            }
        }
    }
}

void reset_changed_items(void)
{
    static int changelist[] = {};
    int n;

    for (n = 0; n < (int)(sizeof(changelist) / sizeof(int)); n++) {
        reset_item(changelist[n]);
    }
}

#define RESETTICKER (TICKS * 60)

void pop_tick(void)
{
    static int last_reset = 0;
    int nr;

    if (world.globals->ticker - last_reset >= RESETTICKER) // reset one character per minute
    {
        nr = (world.globals->ticker / RESETTICKER) % MAXTCHARS;
        if (nr > 0 && nr < MAXTCHARS) // yes, we're paranoid :)
        {
            reset_char(nr);
        }
        last_reset = world.globals->ticker;
    }

    if (world.globals->reset_char) {
        reset_char(world.globals->reset_char);
        world.globals->reset_char = 0;
    }
    if (world.globals->reset_item) {
        reset_item(world.globals->reset_item);
        world.globals->reset_item = 0;
    }
}

void pop_reset_all(void)
{
    int n;

    for (n = 1; n < MAXTCHARS; n++) {
        if (world.char_templates[n].used != USE_EMPTY) {
            reset_char(n);
        }
    }
    for (n = 1; n < MAXTITEM; n++) {
        if (world.item_templates[n].used != USE_EMPTY && world.item_templates[n].driver != IDR_LAB13GATE1 &&
            world.item_templates[n].driver != IDR_LAB13GATE2) {
            reset_item(n);
        }
    }
}

void pop_wipe(void)
{
    int n;

    for (n = 1; n < MAXCHARS; n++) {
        if (world.chars[n].used == USE_EMPTY) {
            continue;
        }
        god_destroy_items(n);
        if (world.chars[n].used == USE_ACTIVE) {
            game().map.remove(Character(n));
        }

        world.chars[n].used = USE_EMPTY;
    }

    for (n = 1; n < MAXITEM; n++) {
        if (world.items[n].used == USE_EMPTY) {
            continue;
        }
        if (!(world.items[n].flags & IF_TAKE) && world.items[n].driver != IDR_TOMB) {
            continue;
        }
        if (world.items[n].used == USE_ACTIVE) {
            world.map[world.items[n].x + world.items[n].y * MAPX].it = 0;
        }
        world.items[n].used = USE_EMPTY;
    }

    for (n = 1; n < MAXEFFECT; n++) {
        if (world.effects[n].used == USE_EMPTY) {
            continue;
        }
        world.effects[n].used = USE_EMPTY;
    }

    world.globals->players_created = 0;
    world.globals->npcs_created = 0;
    world.globals->players_died = 0;
    world.globals->npcs_died = 0;
    world.globals->expire_cnt = 0;
    world.globals->expire_run = 0;
    world.globals->gc_cnt = 0;
    world.globals->gc_run = 0;
    world.globals->lost_cnt = 0;
    world.globals->lost_run = 0;
    world.globals->reset_char = 0;
    world.globals->reset_item = 0;
    world.globals->total_online_time = 0;
    world.globals->uptime = 0;
    for (n = 0; n < 24; n++) {
        world.globals->online_per_hour[n] = 0;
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
void pop_remove(void)
{
    std::vector<bool> char_gone(MAXCHARS), item_keep(MAXITEM);
    int n, m, in, chars = 0, items = 0, effects = 0;

    for (n = 1; n < MAXCHARS; n++) {
        Character c(n);
        if (c->used == USE_EMPTY) {
            continue;
        }
        if (!remove_keeps(c)) {
            char_gone[n] = true;
            continue;
        }
        for (m = 0; m < 40; m++) {
            if ((in = c->item[m]) > 0 && in < MAXITEM) {
                item_keep[in] = true;
            }
        }
        for (m = 0; m < 20; m++) {
            if ((in = c->worn[m]) > 0 && in < MAXITEM) {
                item_keep[in] = true;
            }
            if ((in = c->spell[m]) > 0 && in < MAXITEM) {
                item_keep[in] = true;
            }
        }
        for (m = 0; m < 62; m++) {
            if ((in = c->depot[m]) > 0 && in < MAXITEM) {
                item_keep[in] = true;
            }
        }
        if ((in = c->citem) > 0 && in < MAXITEM) {
            item_keep[in] = true;
        }
    }

    /* the effects first: some still point at characters that go */
    for (n = 1; n < MAXEFFECT; n++) {
        struct effect &fx = world.effects[n];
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
        m = fx.data[FXD_X] + fx.data[FXD_Y] * MAPX;
        if (m >= 0 && m < MAPX * MAPY) {
            if (fx.type == FX_TOMB || (fx.type == FX_RESPAWNMIST && fx.duration < 9)) {
                world.map[m].flags &= ~MF_MOVEBLOCK;
            }
            world.map[m].flags &= ~(MF_GFX_DEATH | MF_GFX_TOMB);
        }
        fx.used = USE_EMPTY;
        effects++;
    }

    for (n = 1; n < MAXCHARS; n++) {
        if (!char_gone[n]) {
            continue;
        }
        god_destroy_items(n);
        if (world.chars[n].used == USE_ACTIVE && !(world.chars[n].flags & CF_BODY)) {
            game().map.remove(Character(n));
        }
        world.chars[n].used = USE_EMPTY;
        chars++;
    }

    for (n = 1; n < MAXITEM; n++) {
        struct item &it = world.items[n];

        if (it.used == USE_EMPTY || item_keep[n]) {
            continue;
        }
        if (it.driver == IDR_TOMB) {
            unsigned int body = it.data[IDD_TOMB_BODY];
            if (body > 0 && body < MAXCHARS && !char_gone[body] && world.chars[body].used != USE_EMPTY) {
                continue; // a player's grave
            }
        } else if (!(it.flags & IF_TAKE) && !it.carried) {
            continue; // part of the built world
        }
        if (it.used == USE_ACTIVE && !it.carried && it.x > 0 && it.x < MAPX && it.y > 0 && it.y < MAPY) {
            m = it.x + it.y * MAPX;
            if (world.map[m].it == (unsigned int)n) {
                if (it.light[it.active ? 1 : 0]) {
                    game().map.add_light(it.x, it.y, -it.light[it.active ? 1 : 0]);
                }
                world.map[m].it = 0;
            }
        }
        it.used = USE_EMPTY;
        items++;
    }

    /* the players' links to characters that are gone */
    for (n = 1; n < MAXCHARS; n++) {
        struct character &c = world.chars[n];

        if (c.used == USE_EMPTY) {
            continue;
        }
        c.attack_cn = remove_unlink(c.attack_cn, char_gone);
        c.skill_target1 = remove_unlink(c.skill_target1, char_gone);
        c.current_enemy = remove_unlink(c.current_enemy, char_gone);
        for (m = 0; m < 4; m++) {
            c.enemy[m] = remove_unlink(c.enemy[m], char_gone);
        }
        if (c.data[CHD_COMPANION] > 0 && c.data[CHD_COMPANION] < MAXCHARS && char_gone[c.data[CHD_COMPANION]]) {
            c.data[CHD_COMPANION] = 0;
        }
    }

    xlog("Removed %d characters (with what they carried), %d loose items and %d effects; the players, "
         "their corpses and their items stay. populate brings the NPCs back.",
         chars, items, effects);
}

void populate(void)
{
    int n, m;

    xlog("Started Populate");

    xlog("Creating NPCs from Templates");

    for (n = 1; n < MAXTCHARS; n++) {
        if (world.char_templates[n].used != USE_EMPTY) {
            for (m = 1; m < MAXCHARS; m++) {
                if (world.chars[m].used != USE_ACTIVE) {
                    continue;
                }
                if (world.chars[m].flags & CF_BODY) {
                    continue;
                }
                if (world.chars[m].temp == n) {
                    break;
                }
            }
            if (m == MAXCHARS) {
                reset_char(n);
            }
        }
    }
}
