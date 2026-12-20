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
    int n, in, rank, exp;
    char buf[80];

    for (n = 0; n < MAXATTRIB; n++) {
        if (cn->attrib[n][ST_BARE] > divi) {
            cn->attrib[n][ST_BARE] += RANDOM(cn->attrib[n][ST_BARE] / divi);
        }
    }
    for (n = 0; n < MAXSKILL; n++) {
        if (cn->skill[n][ST_BARE] > divi) {
            cn->skill[n][ST_BARE] += RANDOM(cn->skill[n][ST_BARE] / divi);
        }
    }

    // name and reference = "Strong <name>", cut to 39 characters, the rest of
    // the 40 bytes zeroed (what strncpy(dst, buf, 39) + dst[39] = 0 did,
    // written so the compiler doesn't warn about the deliberate cut)
    sprintf(buf, "Strong %s", cn->name);
    memset(cn->name, 0, 40);
    memcpy(cn->name, buf, min(strlen(buf), (size_t)39));
    memset(cn->reference, 0, 40);
    memcpy(cn->reference, buf, min(strlen(buf), (size_t)39));

    in = Item::create(IT_SOULSTONE).nr();
    if (in) {
        exp = cn->points_tot / 10 + RANDOM(cn->points_tot / 20 + 1);
        rank = Ranks::rank_of(exp);

        format_text(Item(in)->name, "Soulstone");
        format_text(Item(in)->reference, "soulstone");
        format_text(Item(in)->description, "Level %d soulstone, holding %d exp.", rank, exp);

        SoulstoneData(Item(in)).set_rank(rank);
        SoulstoneData(Item(in)).set_exp(exp);
        Item(in)->temp = 0;
        Item(in)->driver = IDR_SOULSTONE;

        cn.take(Item(in));
    }
}

void report_lost_guards(int in)
{
    const auto &slot = Item(in)->data;

    for (Character c : Character::all()) {
        const unsigned int co = (unsigned int)c.nr();
        if (c->used == USE_EMPTY || c->npc_state.spawned_by != in || c.is_body()) {
            continue;
        }
        if (slot[1] != co && slot[2] != co && slot[3] != co) {
            xlog("lost guard: %s (%u at %d,%d) of %s (item %d at %d,%d, slots %u %u %u)", c->name, co, c->x, c->y,
                 Item(in)->name, in, Item(in)->x, Item(in)->y, slot[1], slot[2], slot[3]);
        }
    }
}

int spawn_penta_enemy(int in)
{
    int cn, tmp;

    report_lost_guards(in);

    if (PentagramData(Item(in)).level() == 10) {
        tmp = RANDOM(2) + 9;
    } else if (PentagramData(Item(in)).level() == 11) {
        tmp = RANDOM(2) + 11;
    } else if (PentagramData(Item(in)).level() == 17) {
        tmp = RANDOM(2) + 17;
    } else if (PentagramData(Item(in)).level() == 18) {
        tmp = RANDOM(2) + 18;
    } else if (PentagramData(Item(in)).level() == 21) {
        tmp = 22;
    } else if (PentagramData(Item(in)).level() == 22) {
        tmp = 23;
    } else if (PentagramData(Item(in)).level() == 23) {
        tmp = 24;
    } else {
        tmp = RANDOM(3) - 1 + PentagramData(Item(in)).level();
    }

    if (tmp < 0) {
        tmp = 0;
    }

    if (tmp >= 22) {
        tmp -= 22;
        if (tmp > 3) {
            tmp = 3;
        }
        cn = Npc::spawn(CT_PENTATOP1ST + tmp, 0).nr();
    } else if (tmp > 17) {
        tmp -= 17;
        if (tmp > 4) {
            tmp = 4;
        }
        cn = Npc::spawn(CT_PENTAICE1ST + tmp, 0).nr();
    } else {
        cn = Npc::spawn(CT_PENTA1ST + tmp, 0).nr();
    }

    if (!cn) {
        return 0;
    }
    Character(cn)->flags &= ~CF_RESPAWN;
    Character(cn)->npc_state.spawned_by = in;
    Character(cn)->npc.rest_pos = XY2M(Item(in)->x, Item(in)->y);
    Character(cn)->npc.random_walk = minutes(2);
    Character(cn)->npc.random_walk_distance = 8;
    Character(cn)->dir = 1;

    if (!RANDOM(25)) {
        boost_char(Character(cn), 5);
    }

    if (!Character(cn).place_near(Item(in)->x, Item(in)->y)) {
        Character(cn).destroy_items();
        Character(cn)->used = USE_EMPTY;
        return 0;
    } else {
        return cn;
    }
}

void PentagramQuest::new_round(int players_online)
{
    needed_ = players_online + RANDOM(20) + RANDOM(20) + RANDOM(20);
    xlog("New solve will be at %d (%d online)", needed_, players_online);
}

void solved_pentagram(Character cn, int in)
{
    int bonus;

    bonus = (PentagramData(Item(in)).number() * PentagramData(Item(in)).number() * 3) / 7 + 1;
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

    for (Item it : Item::all()) {
        if (it->driver != IDR_PENTAGRAM) {
            continue;
        }
        if (it->active == 0) {
            if (it->light[0] != it->light[1] && it->x > 0) {
                game().map.add_light(it->x, it->y, it->light[1] - it->light[0]);
            }
        }
        it->duration = it->active = TICKS * (10 + RANDOM(20));
    }
    game().pentagrams.new_round(globals()->players_online);
}

void pentagram(int in)
{
    int n, cn;

    if (Item(in)->active) {
        return;
    }
    if (RANDOM(18)) {
        return;
    }

    for (n = 1; n < 4; n++) {
        if ((cn = Item(in)->data[n]) == 0 || Character(cn)->npc_state.spawned_by != in ||
            Character(cn)->used == USE_EMPTY || Character(cn).is_body()) {
            Item(in)->data[n] = spawn_penta_enemy(in);
            break;
        }
    }
}
