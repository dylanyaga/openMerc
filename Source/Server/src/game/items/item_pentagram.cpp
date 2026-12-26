/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The pentagram quest (enemy spawns, solving, the pentagram tick) and the blood pentagram. */

#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/items/item_pentagram.h"
#include "game/items/item_data.h"
#include "game/items/items.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"

static void boost_char(Character cn, int divi)
{
    for (int n = 0; n < MAXATTRIB; n++) {
        if (cn->attrib[n][ST_BARE] > divi) {
            cn->attrib[n][ST_BARE] += RANDOM(cn->attrib[n][ST_BARE] / divi);
        }
    }
    for (int n = 0; n < MAXSKILL; n++) {
        if (cn->skill[n][ST_BARE] > divi) {
            cn->skill[n][ST_BARE] += RANDOM(cn->skill[n][ST_BARE] / divi);
        }
    }

    format_text(cn->name, "Strong %s", std::string(cn->name).c_str());
    copy_text(cn->reference, cn->name);

    if (Item stone = make_soulstone(cn->points_tot / 10 + RANDOM(cn->points_tot / 20 + 1))) {
        if (!cn.take(stone)) {
            stone->used = USE_EMPTY;
        }
    }
}

void report_lost_guards(Item spawner)
{
    for (Character c : Character::all()) {
        if (c->npc_state.spawned_by != spawner.nr() || c.is_body() ||
            c->npc.rest_pos != XY2M(spawner->x, spawner->y)) { /* (a creature of the Random Dungeon has its strength
                                                                  in spawned_by, and rests nowhere) */
            continue;
        }
        const Character guards[] = {Character((int)spawner->data[1]), Character((int)spawner->data[2]),
                                    Character((int)spawner->data[3])};
        if (std::ranges::find(guards, c) == std::end(guards)) {
            xlog("lost guard: %s (%d at %d,%d) of %s (item %d at %d,%d, slots %d %d %d)", c->name, c.nr(), c->x, c->y,
                 spawner->name, spawner.nr(), spawner->x, spawner->y, guards[0].nr(), guards[1].nr(), guards[2].nr());
        }
    }
}

Character spawn_penta_enemy(Item it)
{
    const int level = PentagramData(it).level();
    int tmp;
    Character cn;

    report_lost_guards(it);

    if (level == 10) {
        tmp = RANDOM(2) + 9;
    } else if (level == 11) {
        tmp = RANDOM(2) + 11;
    } else if (level == 17) {
        tmp = RANDOM(2) + 17;
    } else if (level == 18) {
        tmp = RANDOM(2) + 18;
    } else if (level == 21) {
        tmp = 22;
    } else if (level == 22) {
        tmp = 23;
    } else if (level == 23) {
        tmp = 24;
    } else {
        tmp = RANDOM(3) - 1 + level;
    }

    if (tmp < 0) {
        tmp = 0;
    }

    if (tmp >= 22) {
        tmp -= 22;
        if (tmp > 3) {
            tmp = 3;
        }
        cn = Npc::spawn(CT_PENTATOP1ST + tmp, 0);
    } else if (tmp > 17) {
        tmp -= 17;
        if (tmp > 4) {
            tmp = 4;
        }
        cn = Npc::spawn(CT_PENTAICE1ST + tmp, 0);
    } else {
        cn = Npc::spawn(CT_PENTA1ST + tmp, 0);
    }

    if (!cn) {
        return cn;
    }
    if (!RANDOM(25)) {
        boost_char(cn, 5);
    }
    return post_guard(cn, it) ? cn : Character();
}

bool guard_missing(Item spawner, int slot)
{
    const Character guard((int)spawner.data(slot));

    return !guard || guard->npc_state.spawned_by != spawner.nr() || guard->used == USE_EMPTY || guard.is_body();
}

bool post_guard(Character cn, Item spawner)
{
    cn->flags &= ~CF_RESPAWN;
    cn->npc_state.spawned_by = spawner.nr();
    cn->npc.rest_pos = XY2M(spawner->x, spawner->y);
    cn->npc.random_walk = minutes(2);
    cn->npc.random_walk_distance = 8;
    cn->dir = DX_RIGHT;
    if (!cn.place_near(spawner->x, spawner->y)) {
        cn.discard();
        return false;
    }
    return true;
}

void PentagramQuest::new_round(int players_online)
{
    needed_ = players_online + RANDOM(20) + RANDOM(20) + RANDOM(20);
    xlog("New solve will be at %d (%d online)", needed_, players_online);
}

void solved_pentagram(Character cn, Item it)
{
    const int number = PentagramData(it).number(), bonus = (number * number * 3) / 7 + 1;

    cn->player.pent_exp += bonus;

    cn.log(0, "You solved the pentagram quest. Congratulations! You will get %d bonus experience points.\n", bonus);
    chlog(cn.nr(), "Solved pentagram quest");

    for (Character co : Character::all()) {
        if (!co.is_played()) {
            continue;
        }

        if (co->used == USE_ACTIVE) {
            if (co.nr() != cn.nr()) {
                co.log(0, "%s solved the pentagram quest!\n", cn->name);
            }
        }

        if (co->player.pent_exp) {
            co.give_exp(co->player.pent_exp, 0, -1);
            co->player.pent_exp = 0;
        }
    }

    for (Item star : Item::all()) {
        if (star->driver != IDR_PENTAGRAM) {
            continue;
        }
        star->duration = TICKS * (10 + RANDOM(20));
        star.switch_to(star->duration);
    }
    game().pentagrams.new_round(globals()->players_online);
}

void pentagram(Item it)
{
    if (it->active) {
        return;
    }
    if (RANDOM(18)) {
        return;
    }

    for (int n = 1; n < 4; n++) {
        if (guard_missing(it, n)) {
            it->data[n] = spawn_penta_enemy(it).nr();
            break;
        }
    }
}
