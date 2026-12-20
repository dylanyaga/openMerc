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
    int in2;

    if (cn->player.gorge_solved < nr) {
        cn->player.gorge_solved = nr;
        cn.log(0, "You have solved the %d%s%s%s%s part of the Labyrinth.\n", nr, nr == 1 ? "st" : "",
               nr == 2 ? "nd" : "", nr == 3 ? "rd" : "", nr >= 4 ? "th" : "");

        cn.give_exp(exp, 0, -1);
        chlog(cn.nr(), "Solved Labyrinth Part %d", nr);
    }
    if ((in2 = cn.hand().item().nr()) && (Item(in2)->flags & IF_LABYDESTROY)) {
        cn.hand().clear();
        Item(in2)->used = USE_EMPTY;
        cn.log(1, "Your %s vanished.\n", Item(in2)->reference);
    }
    for (auto [slot, it] : cn.inventory()) {
        if (it->flags & IF_LABYDESTROY) {
            cn->item[slot] = 0;
            it->used = USE_EMPTY;
            cn.log(1, "Your %s vanished.\n", it->reference);
        }
    }
    for (auto [slot, it] : cn.worn()) {
        if (it->flags & IF_LABYDESTROY) {
            cn->worn[slot] = 0;
            it->used = USE_EMPTY;
            cn.log(1, "Your %s vanished.\n", it->reference);
        }
    }

    for (auto [slot, it] : cn.spells()) {
        cn->spell[slot] = 0;
        it->used = USE_EMPTY;
        cn.log(1, "Your %s vanished.\n", it->name);
    }

    cn.show_effect(FX_GOODMAGIC);
    cn.show_spell_visual(SPELL_VISUAL_TELEPORT_LEAVE);
    cn.transfer_to(512, 512);
    cn.show_effect(FX_GOODMAGIC);
    cn.show_spell_visual(SPELL_VISUAL_RECALL_ARRIVE);

    cn->temple_x = cn->tavern_x = cn->x;
    cn->temple_y = cn->tavern_y = cn->y;
}

int Character::use_labtransfer(int nr, int exp) const
{
    Character cn = *this;
    int x, y, co;

    for (y = 159; y < 179; y++) {
        for (x = 164; x <= 184; x++) {
            if ((co = Tile::at(x, y)->ch) && Character(co).has(CF_PLAYER | CF_LABKEEPER)) {
                cn.log(0, "Sorry, the area is still busy. %s is there.\n", Character(co)->name);
                chlog(cn.nr(), "Sorry, the area is still busy. %s is there", Character(co)->name);
                return 0;
            }
        }
    }

    switch (nr) {
    case 1:
        co = Npc::spawn(CT_GROLMWARRIOR, 0).nr();
        break; // grolms
    case 2:
        co = Npc::spawn(CT_LIZARDWARRIOR, 0).nr();
        break; // lizard
    case 3:
        co = Npc::spawn(CT_SPELLCASTER, 0).nr();
        break; // spellcaster
    case 4:
        co = Npc::spawn(CT_KNIGHT, 0).nr();
        break; // knight
    case 5:
        co = Npc::spawn(CT_UNDEAD, 0).nr();
        break; // undead
    case 6:
        co = Npc::spawn(CT_SKELETON, 0).nr();
        break; // light&dark
    case 7:
        co = Npc::spawn(CT_GOLEM_LAB7, 0).nr();
        break; // underwater
    case 8:
        co = Npc::spawn(CT_GOLEM_LAB8, 0).nr();
        break; // forest / golem
    case 9:
        co = Npc::spawn(CT_LIBRARIAN, 0).nr();
        break; // riddle
    case 10:
        co = Npc::spawn(CT_ICEGARGOYLE, 0).nr();
        break; // seasons
    default:
        cn.log(0, "Sorry, could not determine which enemy to send you.\n");
        chlog(cn.nr(), "Sorry, could not determine which enemy to send you");
        return 0;
    }

    if (!co) {
        cn.log(0, "Sorry, could not create your enemy.\n");
        chlog(cn.nr(), "Sorry, could not create your enemy");
        return 0;
    }

    if (!Character(co).place_at(174, 172)) {
        cn.log(0, "Sorry, could not place your enemy.\n");
        chlog(cn.nr(), "Sorry, could not place your enemy");
        Character(co).destroy_items();
        Character(co)->used = USE_EMPTY;
        return 0;
    }

    Character(co)->npc.die_at = globals()->ticker + minutes(5); // die in two minutes if not otherwise
    Character(co)->npc.fight_mode = 0;                          // do not interfere in fights
    Character(co)->npc_state.frustration = 0;                   // no walking around
    Character(co)->npc.attack_groups[0] = 0;                    // don't attack anyone
    Character(co)->npc_state.enemies[0] = 0;                    // no enemies

    Character(co)->npc_state.lab_player = cn.nr(); // person to make solve
    Character(co)->npc_state.lab_number = nr;      // labnr
    Character(co)->npc_state.lab_exp = exp;        // exp plr is supposed to get
    Character(co)->flags |= CF_LABKEEPER | CF_NOSLEEP;
    Character(co)->flags &= ~CF_RESPAWN;

    if (Npc keeper = Character(co).as_npc()) { /* just made from its template: an NPC */
        keeper.make_enemy(cn, 1);              // make him attack the solver
    }

    if (!cn.transfer_to(174, 166)) {
        cn.log(0, "Sorry, could not transfer you to your enemy.\n");
        chlog(cn.nr(), "Sorry, could not transfer you to your enemy");
        Character(co).destroy_items();
        Character(co)->used = USE_EMPTY;
        return 0;
    }
    chlog(cn.nr(), "Entered Labkeeper room");

    return 1;
}

void Character::use_labtransfer2(Character co) const
{
    Character cn = *this;
    int cc;

    if (cn.is_companion() && (cc = cn->npc_state.master) == co->npc_state.lab_player) {
        Character(cc).log(0, "Your Companion killed your enemy.\n");
        Character(cc).finish_labyrinth(co->npc_state.lab_number, co->npc_state.lab_exp);
        cn.transfer_to(512, 512);
        chlog(cc, "Labkeeper room solved by GC");
        return;
    }
    if (co->npc_state.lab_player != cn.nr()) {
        cn.log(0, "Sorry, this killing does not count, as you're not the designated killer.\n");
        chlog(cn.nr(), "Sorry, this killing does not count, as you're not the designated killer");
        return;
    }
    cn.finish_labyrinth(co->npc_state.lab_number, co->npc_state.lab_exp);
    chlog(cn.nr(), "Solved Labkeeper Room");

    if ((cc = cn->player.companion) && (Character(cc).sane() && !Character(cc).is_player()) &&
        Character(cc).is_companion()) // transfer GC as well
    {
        Character(cc).transfer_to(512, 512);
    }
}
