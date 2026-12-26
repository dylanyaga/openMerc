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
 * Effect types (struct effect's type field, data.h) and their data[]
 * slots. Effects are timed map events run by EffectTicker::tick() in
 * effect_kind.cpp; fx_add_effect(type, duration, d1, d2, d3) fills
 * data[0..2] with d1..d3.
 *
 * The values are stored in the world (world.db's effects): never renumber.
 */
#ifndef OPENMERC_EFFECTS_H
#define OPENMERC_EFFECTS_H

enum {
    FX_INJURED = 1,      /* injury marks on a map tile; removed when it ends */
    FX_RESPAWNTIMER = 2, /* waits, then becomes FX_RESPAWNMIST at the spawn point */
    FX_DEATHMIST = 3,    /* a character dies: mist, then the body / FX_TOMB */
    FX_TOMB = 4,         /* a dead player's tombstone rises */
    /* (5 to 7 are free) */
    FX_RESPAWNMIST = 8,   /* mist, then the NPC respawns */
    FX_ITEMANIM = 9,      /* item animation, optionally creating a monster */
    FX_RESPAWNITEM = 10,  /* recreates an item (e.g. a mine wall) */
    FX_UNQUEUESPELL = 11, /* clears queued spell flags of a character */
    FX_TELEPORTMIST = 12, /* mist where a character teleported from / to */
    FX_SPELLVISUAL = 13,  /* a spell's picture on a tile (Common/spell_visuals.h), kept 8 ticks */
};

/* data[] slots */
enum {
    FXD_X = 0, /* tile (all but FX_ITEMANIM and FX_UNQUEUESPELL) */
    FXD_Y = 1,
    FXD_CHAR = 2,         /* FX_DEATHMIST, FX_TOMB: the dead character (the mist: 0 once it is out of it) */
    FXD_KILLER = 3,       /* FX_DEATHMIST, FX_TOMB: who killed them, 0 = unknown */
    FXD_WAITS = 4,        /* FX_DEATHMIST: 1 = there is no room for the grave yet, the mist plays on */
    FXD_TEMPLATE = 2,     /* FX_RESPAWNTIMER, FX_RESPAWNMIST: character template; FX_RESPAWNITEM: item template */
    FXD_ANIM_ITEM = 0,    /* FX_ITEMANIM: the item */
    FXD_ANIM_MONSTER = 1, /* FX_ITEMANIM: character template created, 0 = none */
    FXD_SPELL_CHAR = 0,   /* FX_UNQUEUESPELL: the character */
    FXD_SPELL_BITS = 1,   /* FX_UNQUEUESPELL: the flags to clear */
    FXD_VISUAL = 2,       /* FX_SPELLVISUAL: the kind, SPELL_VISUAL_* */
};

#endif
