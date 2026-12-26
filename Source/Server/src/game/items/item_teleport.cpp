/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Teleports, the labyrinth, ladders, the Seyan'Du portal and explorer points. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Common/spell_visuals.h"
#include "core/server.h"
#include "game/items/item_data.h"
#include "game/items/items.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/world/area.h"
#include "game/effects/effect_kind.h"
#include "game/god/god.h"
#include "game/skills/skill_driver.h"

void Character::finish_labyrinth(int nr, int exp) const
{
    Character cn = *this;

    if (cn->player.gorge_solved < nr) {
        cn->player.gorge_solved = nr;
        cn.log(0, "You have solved the %s part of the Labyrinth.\n", ordinal(nr).c_str());

        cn.give_exp(exp, 0, -1);
        chlog(cn.nr(), "Solved Labyrinth Part %d", nr);
    }
    cn.lose_items([](Item it) { return it.has(IF_LABYDESTROY); }, true);
    for (auto [slot, it] : cn.spells()) {
        cn->spell[slot] = 0;
        it->used = USE_EMPTY;
        cn.log(1, "Your %s vanished.\n", it->name);
    }

    cn.teleport_to(TEMPLE_OF_SKUA.x, TEMPLE_OF_SKUA.y);
    cn.settle_at({cn->x, cn->y});
}

int Character::use_labtransfer(int nr, int exp) const
{
    Character cn = *this;

    for (int y = 159; y < 179; y++) {
        for (int x = 164; x <= 184; x++) {
            if (const Character there = Tile::at(x, y).character(); there && there.has(CF_PLAYER | CF_LABKEEPER)) {
                cn.log(0, "Sorry, the area is still busy. %s is there.\n", there->name);
                chlog(cn.nr(), "Sorry, the area is still busy. %s is there", there->name);
                return 0;
            }
        }
    }

    const auto &parts = game().tables.labyrinth;

    if (nr < 1 || nr > (int)parts.size() || !parts[(size_t)nr - 1].keeper) {
        cn.log(0, "Sorry, could not determine which enemy to send you.\n");
        chlog(cn.nr(), "Sorry, could not determine which enemy to send you");
        return 0;
    }
    const Character co = Npc::spawn(parts[(size_t)nr - 1].keeper, 0);
    if (!co) {
        cn.log(0, "Sorry, could not create your enemy.\n");
        chlog(cn.nr(), "Sorry, could not create your enemy");
        return 0;
    }

    if (!co.place_at(174, 172)) {
        cn.log(0, "Sorry, could not place your enemy.\n");
        chlog(cn.nr(), "Sorry, could not place your enemy");
        co.discard();
        return 0;
    }

    co->npc.die_at = globals()->ticker + minutes(5); // die in two minutes if not otherwise
    co->npc.fight_mode = 0;                          // do not interfere in fights
    co->npc_state.frustration = 0;                   // no walking around
    co->npc.attack_groups[0] = 0;                    // don't attack anyone
    co->npc_state.enemies[0] = 0;                    // no enemies

    co->npc_state.lab_player = cn.nr(); // person to make solve
    co->npc_state.lab_number = nr;      // labnr
    co->npc_state.lab_exp = exp;        // exp plr is supposed to get
    co->flags |= CF_LABKEEPER | CF_NOSLEEP;
    co->flags &= ~CF_RESPAWN;

    if (Npc keeper = co.as_npc()) { /* just made from its template: an NPC */
        keeper.make_enemy(cn, 1);   // make him attack the solver
    }

    if (!cn.transfer_to(174, 166)) {
        cn.log(0, "Sorry, could not transfer you to your enemy.\n");
        chlog(cn.nr(), "Sorry, could not transfer you to your enemy");
        game().map.remove(co); /* else the room would stay busy with nobody in it */
        co.discard();
        return 0;
    }
    chlog(cn.nr(), "Entered Labkeeper room");

    return 1;
}

void Character::use_labtransfer2(Character co) const
{
    Character cn = *this;

    if (cn.is_companion() && cn->npc_state.master == co->npc_state.lab_player) {
        const Character master(cn->npc_state.master);

        master.log(0, "Your Companion killed your enemy.\n");
        master.finish_labyrinth(co->npc_state.lab_number, co->npc_state.lab_exp);
        cn.transfer_to(TEMPLE_OF_SKUA.x, TEMPLE_OF_SKUA.y);
        chlog(master.nr(), "Labkeeper room solved by GC");
        return;
    }
    if (co->npc_state.lab_player != cn.nr()) {
        cn.log(0, "Sorry, this killing does not count, as you're not the designated killer.\n");
        chlog(cn.nr(), "Sorry, this killing does not count, as you're not the designated killer");
        return;
    }
    cn.finish_labyrinth(co->npc_state.lab_number, co->npc_state.lab_exp);
    chlog(cn.nr(), "Solved Labkeeper Room");

    if (const Character companion = cn.companion();
        companion && companion.sane() && !companion.is_player() && companion.is_companion()) {
        companion.transfer_to(TEMPLE_OF_SKUA.x, TEMPLE_OF_SKUA.y);
    }
}
