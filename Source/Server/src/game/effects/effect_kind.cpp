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
#include "core/server.h"
#include "game/items/item_data.h"
#include "core/helper.h"
#include "game/effects/effect_kind.h"
#include "game/world/effect_ticker.h"
#include "app/game.h"
#include "app/game_log.h"

/* The effects, in the order EffectTicker::tick() checks them. The order matters:
   a kind may change the effect's type (the respawn timer becomes a
   respawn mist), and a type later in the list then also runs in the same
   tick, as in the original chain of ifs. */
const EffectChainEntry effect_chain[] = {
        {FX_INJURED, &injured_effect},
        {FX_RESPAWNTIMER, &respawn_timer_effect},
        {FX_DEATHMIST, &death_mist_effect},
        {FX_TOMB, &tomb_rise_effect},
        {FX_RESPAWNMIST, &respawn_mist_effect},
        {FX_ITEMANIM, &item_anim_effect},
        {FX_RESPAWNITEM, &respawn_item_effect},
        {FX_UNQUEUESPELL, &unqueue_spell_effect},
        {FX_TELEPORTMIST, &teleport_mist_effect},
        {FX_SPELLVISUAL, &spell_visual_effect},
};
const int effect_chain_len = sizeof(effect_chain) / sizeof(effect_chain[0]);

const EffectKind *effect_kind(int type)
{
    for (int i = 0; i < effect_chain_len; i++) {
        if (effect_chain[i].type == type) {
            return effect_chain[i].kind;
        }
    }
    return nullptr;
}

void EffectKind::list_details(Effect fx, char *buf, int size) const
{
    if (details) {
        details(fx, buf, size);
    } else {
        buf[0] = 0;
    }
}

void EffectTicker::tick(void)
{
    int n, cnt = 0, i;

    for (n = 1; n < MAXEFFECT; n++) {
        Effect fx(n);
        if (fx->used == USE_EMPTY) {
            continue;
        }
        cnt++;
        if (fx->used != USE_ACTIVE) {
            continue;
        }
        if (!effect_kind(fx->type)) { /* from a world of an older server */
            fx->used = USE_EMPTY;
            continue;
        }
        for (i = 0; i < effect_chain_len; i++) {
            if (fx->type == effect_chain[i].type) {
                effect_chain[i].kind->tick(fx);
            }
        }
    }
    globals()->effect_cnt = cnt;
}

int fx_add_effect(int type, int duration, int d1, int d2, int d3)
{
    int n;

    for (n = 1; n < MAXEFFECT; n++) {
        if (!Effect(n).used()) {
            break;
        }
    }
    if (n == MAXEFFECT) {
        return 0;
    }

    Effect fx(n);
    fx->used = USE_ACTIVE;

    fx->type = type;
    fx->duration = duration;

    fx->flags = 0;

    fx.set_data(0, d1);
    fx.set_data(1, d2);
    fx.set_data(2, d3);

    return n;
}
