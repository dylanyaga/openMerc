/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* Item ageing, damage to worn items, expiry and the per-tick item sweep (item_tick). */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/items/items.h"
#include "game/items/item_behaviour.h"
#include "core/funcs.h"
#include "app/game.h"

int item_age(int in)
{
    int act, st;

    if (world.items[in].active) {
        act = 1;
    } else {
        act = 0;
    }

    if ((world.items[in].max_age[act] && world.items[in].current_age[act] > world.items[in].max_age[act]) ||
        (world.items[in].max_damage && world.items[in].current_damage > world.items[in].max_damage)) {
        world.items[in].flags |= IF_UPDATE;

        world.items[in].current_damage = 0;

        world.items[in].current_age[0] = 0;
        world.items[in].current_age[1] = 0;

        world.items[in].damage_state++;

        world.items[in].value /= 2;

        if (world.items[in].damage_state > 1) {
            st = max(0, 4 - world.items[in].damage_state);

            if (world.items[in].armor[0] > st) {
                world.items[in].armor[0]--;
            }
            if (world.items[in].armor[1] > st) {
                world.items[in].armor[1]--;
            }

            if (world.items[in].weapon[0] > st * 2) {
                world.items[in].weapon[0]--;
                if (world.items[in].weapon[0] > 0) {
                    world.items[in].weapon[0]--;
                }
            }
            if (world.items[in].weapon[1] > st * 2) {
                world.items[in].weapon[1]--;
                if (world.items[in].weapon[1] > 0) {
                    world.items[in].weapon[1]--;
                }
            }
        }

        if (world.items[in].max_age[0]) {
            world.items[in].sprite[0]++;
        }
        if (world.items[in].max_age[1]) {
            world.items[in].sprite[1]++;
        }

        return 1;
    }

    // expire no-age items in one jump after thirty minutes
    // lag scrolls vanish after 60 seconds
    if (!world.items[in].max_age[act] &&
        (world.items[in].current_age[act] > TICKS * 60 * 30 ||
         (world.items[in].temp == IT_LAGSCROLL && world.items[in].current_age[act] > TICKS * 60 * 2))) {
        world.items[in].damage_state = 5;
        return 1;
    }

    return 0;
}

void item_damage_worn(int cn, int n, int dam)
{
    int in;

    if ((in = world.chars[cn].worn[n]) != 0 && world.items[in].max_damage) {
        world.items[in].current_damage += dam;
        if (item_age(in)) {
            if (world.items[in].damage_state == 1) {
                Character(cn).log(1, "The %s you are using is showing signs of use.\n", world.items[in].reference);
            } else if (world.items[in].damage_state == 2) {
                Character(cn).log(1, "The %s you are using was slightly damaged.\n", world.items[in].reference);
            } else if (world.items[in].damage_state == 3) {
                Character(cn).log(1, "The %s you are using was damaged.\n", world.items[in].reference);
            } else if (world.items[in].damage_state == 4) {
                Character(cn).log(0, "The %s you are using was badly damaged.\n", world.items[in].reference);
            } else if (world.items[in].damage_state == 5) {
                world.chars[cn].worn[n] = 0;
                world.items[in].used = USE_EMPTY;
                Character(cn).log(0, "The %s you were using was destroyed.\n", world.items[in].reference);
            }
            Character(cn).update();
        }
    }
}

void item_damage_citem(int cn, int dam)
{
    int in;

    if ((in = world.chars[cn].citem) != 0 && !(in & 0x80000000) && world.items[in].max_damage) {
        world.items[in].current_damage += dam;
        if (item_age(in)) {
            if (world.items[in].damage_state == 1) {
                Character(cn).log(1, "The %s you are using is showing signs of use.\n", world.items[in].reference);
            } else if (world.items[in].damage_state == 2) {
                Character(cn).log(1, "The %s you are using was slightly damaged.\n", world.items[in].reference);
            } else if (world.items[in].damage_state == 3) {
                Character(cn).log(1, "The %s you are using was damaged.\n", world.items[in].reference);
            } else if (world.items[in].damage_state == 4) {
                Character(cn).log(0, "The %s you are using was badly damaged.\n", world.items[in].reference);
            } else if (world.items[in].damage_state == 5) {
                world.chars[cn].citem = 0;
                world.items[in].used = USE_EMPTY;
                Character(cn).log(0, "The %s you were using was destroyed.\n", world.items[in].reference);
            }
        }
    }
}

void item_damage_armor(int cn, int dam)
{
    int n;

    dam = dam / 4 + 1;

    for (n = 0; n < 20; n++) {
        if (n != WN_RHAND && n != WN_LHAND) {
            if (RANDOM(3)) {
                item_damage_worn(cn, n, dam);
            }
        }
    }
}

void item_damage_weapon(int cn, int dam)
{
    dam = dam / 4 + 1;
    item_damage_worn(cn, WN_RHAND, dam);
}

static void lightage(int in, int multi)
{
    int m, cn, light, act;

    if ((cn = world.items[in].carried) != 0) {
        m = world.chars[cn].x + world.chars[cn].y * MAPX;
    } else {
        m = world.items[in].x + world.items[in].y * MAPX;
    }

    if (m < 1 || m >= MAPX * MAPY) {
        return;
    }

    light = world.map[m].light;
    if (light < 1) {
        return;
    }
    if (light > 250) {
        light = 250;
    }

    light *= multi;

    if (world.items[in].active) {
        act = 1;
    } else {
        act = 0;
    }

    world.items[in].current_age[act] += light * 2;
}

/* CS, 991114: age messages for ice stuff and other stuff */
static void age_message(int cn, int in, const char *where)
{
    const char *msg = "whatzit";
    int font = 1;

    if (world.items[in].driver == IDR_ICE) // ice egg or cloak
    {
        switch (world.items[in].damage_state) {
        case 1:
            msg = "The %s %s is beginning to melt.\n";
            break;
        case 2:
            msg = "The %s %s is melting fairly rapidly.\n";
            break;
        case 3:
            msg = "The %s %s is melting down as you look and dripping water everywhere.\n";
            break;
        case 4:
            msg = "The %s %s has melted down to a small icy lump and large puddles of water.\n";
            font = 0;
            break;
        case 5:
            font = 0;
            msg = "The %s %s has completely melted away, leaving you all wet.\n";
        }
    } else // anything else
    {
        switch (world.items[in].damage_state) {
        case 1:
            msg = "The %s %s is showing signs of age.\n";
            break;
        case 2:
            msg = "The %s %s is getting fairly old.\n";
            break;
        case 3:
            msg = "The %s %s is getting old.\n";
            break;
        case 4:
            msg = "The %s %s is getting very old and battered.\n";
            font = 0;
            break;
        case 5:
            font = 0;
            msg = "The %s %s was so old and battered that it finally vanished.\n";
        }
    }
    Character(cn).log(font, msg, world.items[in].reference, where);
}

void char_item_expire(int cn)
{
    int n, in, act;
    /* CS, 991114: Age ice cloak more slowly if not worn */
    static int clock4 = 0;
    int must_update = 0;

    if (IS_BUILDING(cn)) {
        return;
    }

    clock4++;
    /* age items in backpack */
    for (n = 0; n < 40; n++) {
        in = world.chars[cn].item[n];
        if (in) {
            if (world.items[in].active) {
                act = 1;
            } else {
                act = 0;
            }

            if ((act == 0 && (world.items[in].flags & IF_ALWAYSEXP1)) ||
                (act == 1 && (world.items[in].flags & IF_ALWAYSEXP2))) {
                // ice cloak ages more slowly when not worn or held
                if (world.items[in].driver == IDR_ICE && (clock4 % 4 != 0)) {
                    continue;
                }
                world.items[in].current_age[act]++;
                if (world.items[in].flags & IF_LIGHTAGE) {
                    lightage(in, 1);
                }
                if (item_age(in)) {
                    must_update = 1;
                    age_message(cn, in, "in your backpack");
                    if (world.items[in].damage_state == 5) {
                        world.chars[cn].item[n] = 0;
                        world.items[in].used = USE_EMPTY;
                    }
                }
            }
        }
    }

    /* age items in inventory */
    for (n = 0; n < 20; n++) {
        in = world.chars[cn].worn[n];
        if (in) {
            if (world.items[in].active) {
                act = 1;
            } else {
                act = 0;
            }

            if ((act == 0 && (world.items[in].flags & IF_ALWAYSEXP1)) ||
                (act == 1 && (world.items[in].flags & IF_ALWAYSEXP2))) {
                world.items[in].current_age[act]++;
                if (world.items[in].flags & IF_LIGHTAGE) {
                    lightage(in, 1);
                }
                if (item_age(in)) {
                    must_update = 1;
                    if (world.items[in].damage_state == 5) {
                        age_message(cn, in, "you were using");
                        world.chars[cn].worn[n] = 0;
                        world.items[in].used = USE_EMPTY;
                    } else {
                        age_message(cn, in, "you are using");
                    }
                }
            }
        }
    }

    /* age item under mouse cursor (held) */
    in = world.chars[cn].citem;
    if (in && !(in & 0x80000000)) {
        if (world.items[in].active) {
            act = 1;
        } else {
            act = 0;
        }

        if ((act == 0 && (world.items[in].flags & IF_ALWAYSEXP1)) ||
            (act == 1 && (world.items[in].flags & IF_ALWAYSEXP2))) {
            world.items[in].current_age[act]++;
            if (world.items[in].flags & IF_LIGHTAGE) {
                lightage(in, 1);
            }
            if (item_age(in)) {
                must_update = 1;
                if (world.items[in].damage_state == 5) {
                    age_message(cn, in, "you were using");
                    world.chars[cn].citem = 0;
                    world.items[in].used = USE_EMPTY;
                } else {
                    age_message(cn, in, "you are using");
                }
            }
        }
    }
    if (must_update) {
        Character(cn).update();
    }
}

static int may_deactivate(int in)
{
    int n, m, in2;

    if (world.items[in].driver != IDR_CREATEITEM) {
        return 1;
    }

    for (n = 1; n < 10; n++) {
        if ((m = world.items[in].data[n]) == 0) {
            return 1;
        }
        if ((in2 = world.map[m].it) == 0) {
            return 0;
        }
        if (world.items[in2].driver != IDR_MINEWALLFAST) {
            return 0;
        }
    }
    return 1;
}

static void spiderweb(int in)
{
    int n, cn;

    if (world.items[in].active) {
        return;
    }
    if (RANDOM(60)) {
        return;
    }

    for (n = 1; n < 4; n++) {
        if ((cn = world.items[in].data[n]) == 0 || world.chars[cn].data[0] != in || world.chars[cn].used == USE_EMPTY ||
            (world.chars[cn].flags & CF_BODY)) {
            cn = Npc::spawn(CT_SPIDER1ST + RANDOM(3), 0).nr();
            if (!cn) {
                continue;
            }
            world.chars[cn].flags &= ~CF_RESPAWN;
            world.chars[cn].data[0] = in;
            world.chars[cn].data[NPD_RESTPOS] = world.items[in].x + world.items[in].y * MAPX;
            world.chars[cn].data[NPD_RANDWALK] = TICKS * 60 * 2;
            world.chars[cn].data[NPD_RANDWALKDIST] = 8;
            world.chars[cn].dir = 1;
            if (!Character(cn).place_near(world.items[in].x, world.items[in].y)) {
                Character(cn).destroy_items();
                world.chars[cn].used = USE_EMPTY;
            } else {
                world.items[in].data[n] = cn;
            }
            break;
        }
    }
}

static void greenlingball(int in)
{
    int n, cn;

    if (world.items[in].active) {
        return;
    }
    if (RANDOM(20)) {
        return;
    }

    for (n = 1; n < 4; n++) {
        if ((cn = world.items[in].data[n]) == 0 || world.chars[cn].data[0] != in || world.chars[cn].used == USE_EMPTY ||
            (world.chars[cn].flags & CF_BODY)) {
            cn = Npc::spawn(CT_GREENLING1ST + world.items[in].data[IDD_GREENBALL_KIND], 0).nr();
            if (!cn) {
                continue;
            }
            world.chars[cn].flags &= ~CF_RESPAWN;
            world.chars[cn].data[0] = in;
            world.chars[cn].data[NPD_RESTPOS] = world.items[in].x + world.items[in].y * MAPX;
            world.chars[cn].data[NPD_RANDWALK] = TICKS * 60 * 2;
            world.chars[cn].data[NPD_RANDWALKDIST] = 8;
            world.chars[cn].dir = 1;
            if (!Character(cn).place_near(world.items[in].x, world.items[in].y)) {
                Character(cn).destroy_items();
                world.chars[cn].used = USE_EMPTY;
            } else {
                world.items[in].data[n] = cn;
            }
            break;
        }
    }
}

static void expire_driver(int in)
{
    const ItemBehaviour &behaviour = item_behaviour(world.items[in].driver);

    if (behaviour.expire) {
        behaviour.expire(in);
    } else {
        xlog("unknown expire driver %d for item %s (%d)\n", world.items[in].driver, world.items[in].name, in);
    }
}

#define EXP_TIME (MAPY / 4)

static void item_tick_expire(void)
{
    static int y = 0;
    int x, in, m, act, cn;

    for (x = 0, m = y * MAPX; x < MAPX; x++, m++) {
        if ((in = world.map[m].it) != 0) {
            if ((world.items[in].flags & IF_REACTIVATE) && !world.items[in].active) {
                if (!world.map[m].ch && !world.map[m].to_ch) {
                    world.items[in].active = world.items[in].duration;
                    if (world.items[in].light[0] != world.items[in].light[1]) {
                        game().map.add_light(x, y, world.items[in].light[1] - world.items[in].light[0]);
                    }
                }
            }
            // active and expire
            if (world.items[in].active && world.items[in].active != 0xffffffff) {
                if (world.items[in].active <= EXP_TIME) {
                    if (may_deactivate(in) && !world.map[m].ch && !world.map[m].to_ch) {
                        use_driver(0, in, 0);
                        world.items[in].active = 0;
                        if (world.items[in].light[0] != world.items[in].light[1]) {
                            game().map.add_light(x, y, world.items[in].light[0] - world.items[in].light[1]);
                        }
                    }
                } else {
                    world.items[in].active -= EXP_TIME;
                }
            }

            // legacy drivers, replace by IF_EXPIREPROC!
            if (world.items[in].driver == IDR_PENTAGRAM) {
                pentagram(in);
            }
            if (world.items[in].driver == IDR_SPIDERWEB) {
                spiderweb(in);
            }
            if (world.items[in].driver == IDR_GREENBALL) {
                greenlingball(in);
            }

            if (world.items[in].flags & IF_EXPIREPROC) {
                expire_driver(in);
            }

            if (!(world.items[in].flags & IF_TAKE) && world.items[in].driver != IDR_TOMB) {
                goto noexpire;
            }
            if ((world.map[m].flags & MF_NOEXPIRE) && world.items[in].driver != IDR_TOMB) {
                goto noexpire; // yuck!
            }
            if (world.items[in].driver == IDR_TRAP) {
                goto noexpire;
            }

            if (world.items[in].flags & IF_NOEXPIRE) {
                goto noexpire;
            }

            if (world.items[in].active) {
                act = 1;
            } else {
                act = 0;
            }

            world.items[in].current_age[act] += EXP_TIME; // each place is only checked every MAPY ticks
                                                          // so we add MAPY instead of one

            if (world.items[in].flags & IF_LIGHTAGE) {
                lightage(in, EXP_TIME);
            }

            if (item_age(in) && world.items[in].damage_state == 5) {
                if (world.items[in].light[act]) {
                    game().map.add_light(x, y, -world.items[in].light[act]);
                }
                world.map[m].it = 0;
                world.items[in].used = USE_EMPTY;
                world.globals->expire_cnt++;

                if (world.items[in].driver == IDR_TOMB) // tomb
                {
                    int co, temp;

                    co = world.items[in].data[IDD_TOMB_BODY];
                    temp = world.chars[co].temp;

                    Character(co).destroy_items();
                    world.chars[co].used = USE_EMPTY;

                    if (temp && (world.chars[co].flags & CF_RESPAWN)) {
                        if (temp == CT_RATLINGKING || temp == CT_GREENLINGKING) {
                            fx_add_effect(FX_RESPAWNTIMER, TICKS * 60 * 20 + RANDOM(TICKS * 60 * 5),
                                          world.char_templates[temp].x, world.char_templates[temp].y, temp);
                        } else {
                            fx_add_effect(FX_RESPAWNTIMER, TICKS * 60 * 1 + RANDOM(TICKS * 60 * 1),
                                          world.char_templates[temp].x, world.char_templates[temp].y, temp);
                        }
                        xlog("respawn %d (%s): YES", co, world.chars[co].name);
                    } else {
                        xlog("respawn %d (%s): NO", co, world.chars[co].name);
                    }
                }
            }
        }

    noexpire:
        // checker
        if ((cn = world.map[m].ch) != 0) {
            if (world.chars[cn].x != x || world.chars[cn].y != y || world.chars[cn].used != USE_ACTIVE) {
                xlog("map[%d,%d].ch reset from %d (%s) to 0", x, y, cn, world.chars[cn].reference);
                world.map[m].ch = 0;
                world.globals->lost_cnt++;
            }
        }
        if ((cn = world.map[m].to_ch) != 0) {
            if (world.chars[cn].tox != x || world.chars[cn].toy != y || world.chars[cn].used != USE_ACTIVE) {
                xlog("map[%d,%d].to_ch reset from %d (%s) to 0", x, y, cn, world.chars[cn].reference);
                world.map[m].to_ch = 0;
                world.globals->lost_cnt++;
            }
        }
        if ((in = world.map[m].it) != 0) {
            if (world.items[in].x != x || world.items[in].y != y || world.items[in].used != USE_ACTIVE) {
                xlog("map[%d,%d].it reset from %d (%s) to 0", x, y, in, world.items[in].reference);
                world.map[m].it = 0;
                world.globals->lost_cnt++;
            }
        }
    }

    y++;
    if (y >= MAPY) {
        world.globals->expire_run++;
        world.globals->lost_run++;
        y = 0;
    }
}

static void item_tick_gc(void)
{
    static int off = 0, cnt = 0;
    int n, m, cn, z, in2;

    m = min(off + 256, MAXITEM);

    for (n = off; n < m; n++) {
        if (world.items[n].used == USE_EMPTY) {
            continue;
        }
        cnt++;

        // hack: make reset seyan swords unuable
        if (world.items[n].driver == IDR_SEYANSWORD && !world.items[n].data[IDD_SEYANSWORD_OWNER]) {
            struct item tmp;

            tmp = world.item_templates[IT_SEYANSWORD_VOID];
            tmp.x = world.items[n].x;
            tmp.y = world.items[n].y;
            tmp.carried = world.items[n].carried;
            tmp.temp = IT_SEYANSWORD_VOID;
            world.items[n] = tmp;
            world.items[n].flags |= IF_UPDATE;

            cn = world.items[n].carried;

            if (cn) {
                Character(cn).update();
            }

            xlog("reset sword from %s (%d)", world.chars[cn].name, cn);
        }

        if ((cn = world.items[n].carried) != 0) {
            if (IS_SANECHAR(cn) && world.chars[cn].used) {
                for (z = 0; z < 40; z++) {
                    if (world.chars[cn].item[z] == (unsigned int)n) {
                        break;
                    }
                }
                if (z < 40) {
                    continue;
                }
                for (z = 0; z < 20; z++) {
                    if (world.chars[cn].worn[z] == (unsigned int)n) {
                        break;
                    }
                    if (world.chars[cn].spell[z] == (unsigned int)n) {
                        break;
                    }
                }
                if (z < 20) {
                    continue;
                }
                if (world.chars[cn].citem == (unsigned int)n) {
                    continue;
                }
                if (world.chars[cn].flags & CF_PLAYER) {
                    for (z = 0; z < 62; z++) {
                        if (world.chars[cn].depot[z] == (unsigned int)n) {
                            break;
                        }
                    }
                    if (z < 62) {
                        continue;
                    }
                }
            }
        } else {
            in2 = world.map[world.items[n].x + world.items[n].y * MAPX].it;
            if (in2 == n) {
                continue;
            }
        }
        xlog("Garbage: Item %d (%s) (%d, %d,%d)", n, world.items[n].reference, world.items[n].carried, world.items[n].x,
             world.items[n].y);
        world.items[n].used = USE_EMPTY;
        world.globals->gc_cnt++;
    }
    off += 256;
    if (off >= MAXITEM) {
        off = 0;
        world.globals->item_cnt = cnt;
        world.globals->gc_run++;
        cnt = 0;
    }
}

void item_tick(void)
{
    item_tick_expire();
    item_tick_expire();
    item_tick_expire();
    item_tick_expire();
    item_tick_gc();
}
