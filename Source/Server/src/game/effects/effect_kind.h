/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * What each effect type (FX_* in effects.h) does every tick: every type has
 * an EffectKind, a value of its name and its tick function (effects.cpp).
 * EffectTicker::tick() (game().effect_ticker, effect_kind.cpp) runs, for
 * every active effect, the kind of each entry of effect_chain whose type
 * matches, in the chain's order. Adding an effect type: its tick function
 * and object in effects.cpp, declared below, and its place in effect_chain
 * (the position only matters if a kind changes an effect's type).
 */
#ifndef OPENMERC_EFFECTS_EFFECT_KIND_H
#define OPENMERC_EFFECTS_EFFECT_KIND_H

#include "core/entity/character.h"
#include "core/entity/effect.h"

struct EffectKind {
    /* its name in #effect's list (six letters) */
    const char *name;
    void (*tick)(Effect fx);
    /* what #effect's list says after the name; nullptr: nothing */
    void (*details)(Effect fx, char *buf, int size) = nullptr;
    /* details() into buf (size bytes), empty without one */
    void list_details(Effect fx, char *buf, int size) const;
};

extern const EffectKind injured_effect, respawn_timer_effect, death_mist_effect, tomb_rise_effect, respawn_mist_effect,
        item_anim_effect, respawn_item_effect, unqueue_spell_effect, teleport_mist_effect, spell_visual_effect;

struct EffectChainEntry {
    int type; /* FX_* */
    const EffectKind *kind;
};

extern const EffectChainEntry effect_chain[];
extern const int effect_chain_len;

/* the kind of effect type type (its first in effect_chain); nullptr for
   an unknown type */
const EffectKind *effect_kind(int type);

/* a new effect with its first three data slots; none when there are as many as can be */
Effect fx_add_effect(int type, int duration, int d1, int d2, int d3);

/* an NPC of this template appears again after the time its template says (npc.respawn_minutes and up to a quarter more),
   else after `usual` ticks and up to `more`; `left`: ticks to wait before that */
void respawn_later(CharTemplate temp, int usual, int more, int left = 0);
/* the dead one's record is free again, all it had is gone; its kind comes back (respawn_later) if it is one that does */
void make_way(Character dead, int usual, int more, int left = 0);

/* (character.h) */
inline void Character::show_effect(int type) const
{
    fx_add_effect(type, 0, rec().x, rec().y, 0);
}

/* a spell's picture (SPELL_VISUAL_*) round the character; none for 0 */
inline void Character::show_spell_visual(int kind) const
{
    if (kind != 0) {
        fx_add_effect(FX_SPELLVISUAL, 0, rec().x, rec().y, kind);
    }
}

#endif
