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
 * The spell visuals: a picture a spell draws round its target, on top of the
 * three plain glows (evil, good, caster). The server puts the kind on the
 * target's tile (Tile.spell in the protocol, 0..15); the client starts the
 * picture when a kind appears on a tile with a character. The values are
 * stored in the world's tile flags while they last: never renumber.
 */
#ifndef OPENMERC_COMMON_SPELL_VISUALS_H
#define OPENMERC_COMMON_SPELL_VISUALS_H

enum {
    SPELL_VISUAL_NONE = 0,
    SPELL_VISUAL_PROTECT = 1, /* a rune circle underfoot and rising sparks, steel blue */
    SPELL_VISUAL_BLESS = 2,   /* a rune circle underfoot and rising sparks, gold */
    SPELL_VISUAL_ENHANCE = 3, /* a rune circle underfoot and rising sparks, orange */
    SPELL_VISUAL_CURSE = 4,   /* a rune circle overhead and falling sparks, red */
    SPELL_VISUAL_STUN = 5,    /* four bolts of lightning shoot from the ground and meet on the character's chest */
    SPELL_VISUAL_BLAST = 6,   /* a ball of fire bursts open on the character, with sparks and a scorch on the ground */
    SPELL_VISUAL_CURSE_CAST = 7, /* on who casts Curse: a rune circle underfoot and rising sparks, red */
};

#endif
