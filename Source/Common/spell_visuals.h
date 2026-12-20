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
 * target's tile (Tile.spell in the protocol, 0..255); the client starts the
 * picture when a kind appears on a tile with a character. The values are
 * stored in the world's tile flags while they last: never renumber.
 */
#ifndef OPENMERC_COMMON_SPELL_VISUALS_H
#define OPENMERC_COMMON_SPELL_VISUALS_H

enum {
    SPELL_VISUAL_NONE = 0,
    SPELL_VISUAL_PROTECT = 1, /* a rune circle underfoot and rising sparks, silver */
    SPELL_VISUAL_BLESS = 2,   /* a rune circle underfoot and rising sparks, light blue */
    SPELL_VISUAL_ENHANCE = 3, /* a rune circle underfoot and rising sparks, red orange */
    SPELL_VISUAL_CURSE = 4,   /* a rune circle overhead and falling sparks, red */
    SPELL_VISUAL_STUN =
            5, /* on who is stunned: a rune circle overhead and falling sparks, teal, and electricity round the body */
    SPELL_VISUAL_BLAST = 6,             /* on who is blasted: the same, fiery orange, and a burst of fire */
    SPELL_VISUAL_CURSE_CAST = 7,        /* on who casts Curse: a rune circle underfoot and rising sparks, red */
    SPELL_VISUAL_LIGHT = 8,             /* a rune circle underfoot and rising sparks, pale yellow */
    SPELL_VISUAL_MSHIELD = 9,           /* a rune circle underfoot and rising sparks, dark copper */
    SPELL_VISUAL_IDENTIFY = 10,         /* a rune circle underfoot and rising sparks, violet */
    SPELL_VISUAL_RECALL = 11,           /* a rune circle underfoot and rising sparks, magenta */
    SPELL_VISUAL_GUARDIAN = 12,         /* a rune circle underfoot and rising sparks, gold */
    SPELL_VISUAL_HEAL = 13,             /* a rune circle underfoot and rising sparks, green */
    SPELL_VISUAL_DISPEL = 14,           /* a rune circle underfoot and rising sparks, indigo: a good Dispel Magic */
    SPELL_VISUAL_STUN_CAST = 15,        /* on who casts Stun: a rune circle underfoot and rising sparks, teal */
    SPELL_VISUAL_BLAST_CAST = 16,       /* on who casts Blast: the same, fiery orange */
    SPELL_VISUAL_DISPEL_HARM = 17,      /* on who loses a good spell to Dispel: overhead and falling, acid lime */
    SPELL_VISUAL_DISPEL_HARM_CAST = 18, /* on who cast that Dispel: underfoot and rising, acid lime */
    SPELL_VISUAL_RECALL_ARRIVE = 19,    /* on who arrives by Recall: a flash of light and a ring, magenta */
    SPELL_VISUAL_GHOST = 20,            /* on a new ghost companion: wisps spiralling up into it */
    SPELL_VISUAL_WARCRY = 21,           /* on who shouts a warcry: rings of sound spreading at shoulder height */
    SPELL_VISUAL_BLAST_KILL = 22,       /* on the tile where Blast killed: drawn as Blast, with nobody on it */
    SPELL_VISUAL_TRANSFER = 23,         /* on who a ghost companion transfers to: its wisps stream in, pale */
    SPELL_VISUAL_GHOST_LEAVE = 24,      /* on the tile a ghost companion vanished from: its wisps rise away */
    SPELL_VISUAL_WARCRY_HIT = 25,     /* on who a warcry frightens: a rune circle overhead and falling sparks, crimson,
                                        and rings of sound closing in */
    SPELL_VISUAL_TELEPORT_LEAVE = 26, /* on the tile a teleport left: drawn as Recall, with nobody on it */
    SPELL_VISUAL_UNDEAD_CAST = 27,    /* on who uses the Staff of Kill Undead: as Blast's caster, sickly green */
    SPELL_VISUAL_UNDEAD_HIT = 28,     /* on an undead the staff hits: as Blast, the fire sickly green */
    SPELL_VISUAL_UNDEAD_KILL = 29,    /* on the tile where the staff killed: drawn as its hit, with nobody on it */
    SPELL_VISUAL_PURPLE = 30,         /* on who kills a priest or turns purple: overhead and falling, dark purple */
    SPELL_VISUAL_MANA = 31,       /* on who a shrine refills: a rune circle underfoot and rising sparks, light purple */
    SPELL_VISUAL_SKUA = 32,       /* on who returns to Skua: as turning purple, royal blue */
    SPELL_VISUAL_SKUA_GRACE = 33, /* on who calls Skua for help: underfoot and rising, royal blue */
    SPELL_VISUAL_SKUA_SUMMON = 34, /* on a Shadow of Peace as it comes: the ghost's wisps, royal blue */
    SPELL_VISUAL_CANDLE = 35,      /* on the tile of a candle Shiva works from afar: a silver circle and sparks */
    SPELL_VISUAL_CASTER = 128,     /* added to a good spell's kind: on who casts it on another, the circle and sparks
                                        alone */
};

#endif
