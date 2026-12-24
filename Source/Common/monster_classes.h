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
 * The monster classes by number (a character's monster_class): what "You just killed your first ..." calls it, and what a
 * quest can ask to be killed. A player's record holds one bit for each class killed: a class keeps its number.
 */
#ifndef OPENMERC_COMMON_MONSTER_CLASSES_H
#define OPENMERC_COMMON_MONSTER_CLASSES_H

inline constexpr const char *MONSTER_CLASSES[] = {
        "", /* 0 */
        "Weak Thief",
        "Thief",
        "Ghost",
        "Weak Skeleton",
        "Strong Skeleton",
        "Skeleton",
        "Outlaw",
        "Grolm Fighter",
        "Grolm Warrior",
        "Grolm Knight", /* 10 */
        "Lizard Youngster",
        "Lizard Youth",
        "Lizard Worker",
        "Lizard Fighter",
        "Lizard Warrior",
        "Lizard Mage",
        "Ratling",
        "Ratling Fighter",
        "Ratling Warrior",
        "Ratling Knight", /* 20 */
        "Ratling Baron",
        "Ratling Count",
        "Ratling Duke",
        "Ratling Prince",
        "Ratling King",
        "Spellcaster",
        "Knight",
        "Weak Golem",
        "Captain Gargoyle",
        "Undead", /* 30 */
        "Very Strong Ice Gargoyle",
        "Strong Outlaw",
        "Private Grolm",
        "PFC Grolm",
        "Lance Corp Grolm",
        "Corporal Grolm",
        "Sergeant Grolm",
        "Staff Sergeant Grolm",
        "Master Sergeant Grolm",
        "First Sergeant Grolm", /* 40 */
        "Sergeant Major Grolm",
        "2nd Lieutenant Grolm",
        "1st Lieutenant Grolm",
        "Major Gargoyle",
        "Lt. Colonel Gargoyle",
        "Colonel Gargoyle",
        "Brig. General Gargoyle",
        "Major General Gargoyle",
        "Lieutenant Gargoyle",
        "Weak Spider", /* 50 */
        "Spider",
        "Strong Spider",
        "Very Strong Outlaw",
        "Lizard Knight",
        "Lizard Archmage",
        "Undead Lord",
        "Undead King",
        "Very Weak Ice Gargoyle",
        "Strong Golem",
        "Strong Ghost", /* 60 */
        "Shiva",
        "Flame",
        "Weak Ice Gargoyle",
        "Ice Gargoyle",
        "Strong Ice Gargoyle",
        "Greenling",
        "Greenling Fighter",
        "Greenling Warrior",
        "Greenling Knight",
        "Greenling Baron", /* 70 */
        "Greenling Count",
        "Greenling Duke",
        "Greenling Prince",
        "Greenling King",
        "Strong Thief",
        "Major Grolm",
};
inline constexpr int MONSTER_CLASS_COUNT = (int)(sizeof(MONSTER_CLASSES) / sizeof(*MONSTER_CLASSES));

/* "" for no class, nullptr for a number that is none */
constexpr const char *monster_class_name(int nr)
{
    return nr >= 0 && nr < MONSTER_CLASS_COUNT ? MONSTER_CLASSES[nr] : nullptr;
}

#endif
