/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>

#include "core/server.h"
#include "game/npc/driver.h"
#include "game/npc/npc.h"
#include "game/npc/npc_brain.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/effect_kind.h"

// NOTE: Even though we don't use the data[] array, we may only use it as it is used in driver.c, since a lot
//	 of other functions rely on the data in there being either absent or correct.

// data[0] to data[24] are safe to use:

// data[0] = player CN who saved us (MALTE_SAVER)
// data[1] = state (MALTE_STATE)
// data[2] = tick the next state starts (MALTE_TIMER)

// data[29] to data[41] are safe to use:

// data[50] to data[70] are safe to use:

int npc_malte_gotattack(int cn, int co)
{
    Character malte(cn), attacker(co);
    Character target(malte->attack_cn);

    if (malte.group() != attacker.group()) {
        if (!target || npc_dist(cn, co) < npc_dist(cn, target.nr())) {
            malte->attack_cn = co;
            malte->goto_x = 0;
        }
    }

    return 1;
}

int MalteBrain::msg(Character npc, int type, int dat1, int dat2, int dat3, int dat4) const
{
    switch (type) {
    case NT_GOTHIT:
    case NT_GOTMISS:
        return npc_malte_gotattack(npc.nr(), dat1);
    case NT_DIDHIT:
    case NT_DIDMISS:
    case NT_DIDKILL:
    case NT_GOTEXP:
    case NT_SEEKILL:
    case NT_SEEHIT:
    case NT_SEEMISS:
    case NT_GIVE:
    case NT_SEE:
    case NT_DIED:
    case NT_SHOUT:
    case NT_HITME:
        return 0;
    default:
        xlog("Unknown NPC message for %d (%s): %d", npc.nr(), npc->name, type);
        return 0;
    }
}

int MalteBrain::high(Character) const
{
    return 0;
}

/* the next line of Malte's farewell: advance the state, wait <seconds> */
static void malte_next(Character malte, int seconds)
{
    malte.set_data(MALTE_TIMER, world.globals->ticker + TICKS * seconds);
    malte.set_data(MALTE_STATE, malte.data(MALTE_STATE) + 1);
}

/* after being freed, Malte thanks his saver, hands over a coin part and recalls */
void MalteBrain::low(Character npc) const
{
    Character malte = npc;
    Character saver(malte.data(MALTE_SAVER));
    int in;

    if (world.globals->ticker < malte.data(MALTE_TIMER)) {
        return;
    }

    switch (malte.data(MALTE_STATE)) {
    case 0:
        do_sayx(npc.nr(), "Thank you so much for saving me, %s!", saver->name);
        malte_next(malte, 8);
        malte->misc_action = DR_TURN;
        malte->misc_target1 = DX_DOWN;
        break;
    case 1:
        do_sayx(npc.nr(),
                "Before the monsters caught me, I discovered that you need a coin to open certain doors down here.");
        malte_next(malte, 8);
        break;
    case 2:
        do_sayx(npc.nr(),
                "I found this part of the coin, and I heard that Damor in Aston has another one. Ask him for the "
                "'Black Stronghold Coin'.");
        malte_next(malte, 5);
        in = malte->citem = Item::create(IT_BSCOIN_EMPTY).nr();
        Item(in)->carried = npc.nr();
        malte->misc_action = DR_GIVE;
        malte->misc_target1 = saver.nr();
        break;
    case 3:
        do_sayx(npc.nr(), "Shiva, the mage who creates all the monsters, has the third part of it.");
        malte_next(malte, 8);
        break;
    case 4:
        do_sayx(npc.nr(), "I have no idea where the other parts are.");
        malte_next(malte, 8);
        break;
    case 5:
        do_sayx(npc.nr(), "I will recall now. I have enough of this prison!");
        malte_next(malte, 6);
        fx_add_effect(FX_CASTERMAGIC, 0, malte.x(), malte.y(), 0);
        break;
    case 6:
        do_sayx(npc.nr(), "Good luck my friend. And thank you for freeing me!");
        game().map.remove(npc);
        npc.destroy_items();
        malte->used = USE_EMPTY;
        break;
    }
}
