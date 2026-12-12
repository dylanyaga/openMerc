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
 * The skill table, one row per skill number, shared by the server and the
 * client.
 *
 * The server reads the names (messages) and the attributes (a skill's
 * base value is the average of its three attributes); the client reads
 * the names, the sort keys (its skill list) and the descriptions (said
 * when a skill is clicked). The descriptions are the client's, with the
 * mana costs; the attributes are the server's (the client's own copy had
 * other ones for Resistance and Blast, which it never read). Rows 36..49
 * are unused.
 */
#ifndef OPENMERC_COMMON_SKILL_TABLE_H
#define OPENMERC_COMMON_SKILL_TABLE_H

#include "Common/sizes.h"

struct SkillRow {
    int nr;       /* the skill's number, the same as its row */
    char sortkey; /* the client's skill list groups by it (C, G, M, R, B; Z unused) */
    const char *name;
    const char *desc;
    int attrib[3]; /* AT_* */
};

inline constexpr SkillRow skill_table[MAXSKILL] = {
        {0, 'C', "Hand to Hand", "Fighting without weapons.", {AT_BRAVE, AT_AGIL, AT_STREN}},
        {1, 'C', "Karate", "Fighting without weapons and doing damage.", {AT_BRAVE, AT_AGIL, AT_STREN}},
        {2, 'C', "Dagger", "Fighting with daggers or similiar weapons.", {AT_BRAVE, AT_AGIL, AT_INT}},
        {3, 'C', "Sword", "Fighting with swords or similiar weapons.", {AT_BRAVE, AT_AGIL, AT_STREN}},
        {4, 'C', "Axe", "Fighting with axes or similiar weapons.", {AT_BRAVE, AT_STREN, AT_STREN}},
        {5, 'C', "Staff", "Fighting with staffs or similiar weapons.", {AT_AGIL, AT_STREN, AT_STREN}},
        {6, 'C', "Two-Handed", "Fighting with two-handed weapons.", {AT_AGIL, AT_STREN, AT_STREN}},
        {7, 'G', "Lock-Picking", "Opening doors without keys.", {AT_INT, AT_WILL, AT_AGIL}},
        {8, 'G', "Stealth", "Moving without being seen or heard.", {AT_INT, AT_WILL, AT_AGIL}},
        {9, 'G', "Perception", "Seeing and hearing.", {AT_INT, AT_WILL, AT_AGIL}},
        {10, 'M', "Swimming", "Moving through water without drowning.", {AT_INT, AT_WILL, AT_AGIL}},
        {11, 'R', "Magic Shield", "Spell: Create a magic shield (Cost: 25 Mana).", {AT_BRAVE, AT_INT, AT_WILL}},
        {12, 'G', "Bartering", "Getting good prices from merchants.", {AT_BRAVE, AT_INT, AT_WILL}},
        {13, 'G', "Repair", "Repairing items.", {AT_INT, AT_WILL, AT_AGIL}},
        {14, 'R', "Light", "Spell: Create light (Cost: 5 Mana).", {AT_BRAVE, AT_INT, AT_WILL}},
        {15, 'R', "Recall", "Spell: Teleport to temple (Cost: 15 Mana).", {AT_BRAVE, AT_INT, AT_WILL}},
        {16,
         'R',
         "Guardian Angel",
         "Spell: No permanent HP/mana loss at death, may keep items. Stops regeneration.",
         {AT_BRAVE, AT_INT, AT_WILL}},
        {17, 'R', "Protection", "Spell: Enhance Armor of target (Cost: 15 Mana).", {AT_BRAVE, AT_INT, AT_WILL}},
        {18, 'R', "Enhance Weapon", "Spell: Enhance Weapon of target (Cost: 15 Mana).", {AT_BRAVE, AT_INT, AT_WILL}},
        {19, 'R', "Stun", "Spell: Make target motionless (Cost: 20 Mana).", {AT_BRAVE, AT_INT, AT_WILL}},
        {20, 'R', "Curse", "Spell: Decrease attributes of target (Cost: 35 Mana).", {AT_BRAVE, AT_INT, AT_WILL}},
        {21, 'R', "Bless", "Spell: Increase attributes of target (Cost: 35 Mana).", {AT_BRAVE, AT_INT, AT_WILL}},
        {22, 'R', "Identify", "Spell: Read stats of item/character. (Cost: 25 Mana)", {AT_BRAVE, AT_INT, AT_WILL}},
        {23, 'G', "Resistance", "Resist against magic.", {AT_BRAVE, AT_WILL, AT_STREN}},
        {24, 'R', "Blast", "Spell: Inflict injuries to target (Cost: varies).", {AT_BRAVE, AT_INT, AT_WILL}},
        {25,
         'R',
         "Dispel Magic",
         "Spell: Removes curse magic from target (Cost: 25 Mana).",
         {AT_BRAVE, AT_INT, AT_WILL}},
        {26, 'R', "Heal", "Spell: Heal injuries (Cost: 25 Mana).", {AT_BRAVE, AT_INT, AT_WILL}},
        {27, 'R', "Ghost Companion", "Spell: Create a ghost to attack an enemy.", {AT_BRAVE, AT_INT, AT_WILL}},
        {28, 'B', "Regenerate", "Regenerate Hitpoints faster.", {AT_STREN, AT_STREN, AT_STREN}},
        {29, 'B', "Rest", "Regenerate Endurance faster.", {AT_AGIL, AT_AGIL, AT_AGIL}},
        {30, 'B', "Meditate", "Regenerate Mana faster.", {AT_INT, AT_WILL, AT_WILL}},
        {31, 'G', "Sense Magic", "Find out who casts what at you.", {AT_BRAVE, AT_INT, AT_WILL}},
        {32, 'G', "Immunity", "Partial immunity against negative magic.", {AT_BRAVE, AT_AGIL, AT_STREN}},
        {33, 'G', "Surround Hit", "Hit all your enemies at once.", {AT_BRAVE, AT_AGIL, AT_STREN}},
        {34, 'G', "Concentrate", "Reduces mana cost for all spells.", {AT_WILL, AT_WILL, AT_WILL}},
        {35, 'G', "Warcry", "Frighten all enemies in hearing distance.", {AT_BRAVE, AT_BRAVE, AT_STREN}},
        {36, 'Z', "", "", {0, 0, 0}},
        {37, 'Z', "", "", {0, 0, 0}},
        {38, 'Z', "", "", {0, 0, 0}},
        {39, 'Z', "", "", {0, 0, 0}},
        {40, 'Z', "", "", {0, 0, 0}},
        {41, 'Z', "", "", {0, 0, 0}},
        {42, 'Z', "", "", {0, 0, 0}},
        {43, 'Z', "", "", {0, 0, 0}},
        {44, 'Z', "", "", {0, 0, 0}},
        {45, 'Z', "", "", {0, 0, 0}},
        {46, 'Z', "", "", {0, 0, 0}},
        {47, 'Z', "", "", {0, 0, 0}},
        {48, 'Z', "", "", {0, 0, 0}},
        {49, 'Z', "", "", {0, 0, 0}},
};

#endif
