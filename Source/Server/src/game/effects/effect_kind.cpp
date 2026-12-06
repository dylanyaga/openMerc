/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include "core/server.h"
#include "game/items/item_data.h"
#include "core/helper.h"
#include "game/effects/effect_kind.h"
#include "game/effects/injured/injured_kind.h"
#include "game/effects/respawn_timer/respawn_timer_kind.h"
#include "game/effects/death_mist/death_mist_kind.h"
#include "game/effects/tomb_rise/tomb_rise_kind.h"
#include "game/effects/respawn_mist/respawn_mist_kind.h"
#include "game/effects/item_anim/item_anim_kind.h"
#include "game/effects/respawn_item/respawn_item_kind.h"
#include "game/effects/unqueue_spell/unqueue_spell_kind.h"
#include "game/effects/teleport_mist/teleport_mist_kind.h"
#include "game/effects/magic/evil_magic/evil_magic_kind.h"
#include "game/effects/magic/good_magic/good_magic_kind.h"
#include "game/effects/magic/caster_magic/caster_magic_kind.h"
#include "game/effect_ticker.h"
#include "app/game.h"
#include "app/game_log.h"

/* The effects, in the order EffectTicker::tick() checks them. The order matters:
   a kind may change the effect's type (the respawn timer becomes a
   respawn mist), and a type later in the list then also runs in the same
   tick, as in the original chain of ifs. */
namespace {

const InjuredKind injured{};
const RespawnTimerKind respawn_timer{};
const DeathMistKind death_mist{};
const TombRiseKind tomb_rise{};
const EvilMagicKind evil_magic{};
const GoodMagicKind good_magic{};
const CasterMagicKind caster_magic{};
const RespawnMistKind respawn_mist{};
const ItemAnimKind item_anim{};
const RespawnItemKind respawn_item{};
const UnqueueSpellKind unqueue_spell{};
const TeleportMistKind teleport_mist{};

} // namespace

const EffectChainEntry effect_chain[] = {
        {FX_INJURED, &injured},          {FX_RESPAWNTIMER, &respawn_timer}, {FX_DEATHMIST, &death_mist},
        {FX_TOMB, &tomb_rise},           {FX_EVILMAGIC, &evil_magic},       {FX_GOODMAGIC, &good_magic},
        {FX_CASTERMAGIC, &caster_magic}, {FX_RESPAWNMIST, &respawn_mist},   {FX_ITEMANIM, &item_anim},
        {FX_RESPAWNITEM, &respawn_item}, {FX_UNQUEUESPELL, &unqueue_spell}, {FX_TELEPORTMIST, &teleport_mist},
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
    buf[0] = 0;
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

/* the tile a map effect is on (FXD_X, FXD_Y) */
Tile EffectKind::fx_tile(Effect fx)
{
    return Tile::at(fx.data(FXD_X), fx.data(FXD_Y));
}
