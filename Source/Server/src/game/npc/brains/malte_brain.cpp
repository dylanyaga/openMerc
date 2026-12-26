/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>

#include "Common/spell_visuals.h"
#include "core/server.h"
#include "game/npc/brain_data.h"
#include "game/npc/driver.h"
#include "game/npc/npc.h"
#include "game/npc/brains/malte_brain.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"

/* what Malte keeps between two ticks: MalteData (game/npc/brain_data.h) */

int MalteBrain::on_got_hit(Npc npc, Character attacker, int) const
{
    take_closer_enemy(npc, attacker);
    return 1;
}

int MalteBrain::on_got_miss(Npc npc, Character attacker) const
{
    take_closer_enemy(npc, attacker);
    return 1;
}

int MalteBrain::high(Npc) const
{
    return 0;
}

/* the next line of Malte's farewell comes <seconds> after this one */
static void malte_wait(Character malte, int seconds)
{
    MalteData(malte).set_timer(globals()->ticker + TICKS * seconds);
}

/* what he was given lies beside him: he has no use for it (gone if there is no room) */
static void malte_lays_down(Character malte, Item it)
{
    malte.release(it);
    if (!it.drop_near(malte->x, malte->y)) {
        it->used = USE_EMPTY;
    }
}

bool MalteBrain::ready(Npc npc) const
{
    return globals()->ticker >= MalteData(npc).timer();
}

int MalteBrain::state(Npc npc) const
{
    return MalteData(npc).state();
}

void MalteBrain::set_state(Npc npc, int state) const
{
    MalteData(npc).set_state(state);
}

/* after being freed, Malte thanks his saver, hands over a coin part and recalls */
bool MalteBrain::step(Npc npc, int state) const
{
    Character malte = npc;
    Character saver(MalteData(malte).saver());

    switch (state) {
    case 0:
        npc.speak("Thank you so much for saving me, %s!", saver->name);
        malte_wait(malte, 8);
        malte.order_turn(DX_DOWN);
        return true;
    case 1:
        npc.speak("Before the monsters caught me, I discovered that you need a coin to open certain doors down here.");
        malte_wait(malte, 8);
        return true;
    case 2:
        npc.speak("I found this part of the coin, and I heard that Damor in Aston has another one. Ask him for the "
                  "'Black Stronghold Coin'.");
        malte_wait(malte, 5);
        if (const Item in = Item::create_or_log(IT_BSCOIN_EMPTY, "Malte's coin")) {
            if (const Item given = malte.hand().item()) {
                malte_lays_down(malte, given);
            }
            malte.hand().hold(in);
            in->carried = npc.nr();
            malte->misc_action = DR_GIVE;
            malte->misc_target1 = saver.nr();
        }
        return true;
    case 3:
        npc.speak("Shiva, the mage who creates all the monsters, has the third part of it.");
        malte_wait(malte, 8);
        return true;
    case 4:
        npc.speak("I have no idea where the other parts are.");
        malte_wait(malte, 8);
        return true;
    case 5:
        npc.speak("I will recall now. I have enough of this prison!");
        malte_wait(malte, 6);
        fx_add_effect(FX_SPELLVISUAL, 0, malte.x(), malte.y(), SPELL_VISUAL_RECALL);
        return true;
    case 6:
        npc.speak("Good luck my friend. And thank you for freeing me!");
        game().map.remove(npc);
        for (auto [slot, given] : malte.inventory()) {
            malte_lays_down(malte, given);
        }
        if (const Item given = malte.hand().item()) { /* or his coin, if he could not give it to them */
            malte_lays_down(malte, given);
        }
        npc.destroy_items();
        malte->used = USE_EMPTY;
        return false;
    }
    return false;
}
