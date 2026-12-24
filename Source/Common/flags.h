/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The named bits of the map's, the items' and the characters' flags, one list each: X(name, bit, meaning).
   The MF_*, IF_* and CF_* constants below and Studio's checkboxes are made from them, so a flag is added here and nowhere
   else. */
#pragma once

/* the map's static flags (bits 0-31; the higher ones are dynamic and never stored) */
#define MAP_FLAG_LIST(X)                                                                                               \
    X(MOVEBLOCK, 0, "nobody can walk here")                                                                            \
    X(SIGHTBLOCK, 1, "blocks the line of sight")                                                                       \
    X(INDOORS, 2, "indoors (no weather, no daylight)")                                                                 \
    X(UWATER, 3, "under water")                                                                                        \
    X(NOLAG, 4, "no lag compensation here")                                                                            \
    X(NOMONST, 5, "monsters do not come here")                                                                         \
    X(BANK, 6, "bank: depot access")                                                                                   \
    X(TAVERN, 7, "tavern: players may log out here")                                                                   \
    X(NOMAGIC, 8, "no magic")                                                                                          \
    X(DEATHTRAP, 9, "death trap")                                                                                      \
    X(ARENA, 11, "arena")                                                                                              \
    X(NOEXPIRE, 13, "items lying here do not expire")                                                                  \
    X(NOFIGHT, 14, "no fighting")                                                                                      \
    X(SURFACE, 15, "things can be put on it (a table), though nobody can walk here")

/* the items' flags */
#define ITEM_FLAG_LIST(X)                                                                                              \
    X(MOVEBLOCK, 0, "blocks walking")                                                                                  \
    X(SIGHTBLOCK, 1, "blocks the line of sight")                                                                       \
    X(TAKE, 2, "can be picked up")                                                                                     \
    X(MONEY, 3, "is money")                                                                                            \
    X(LOOK, 4, "has a look text")                                                                                      \
    X(LOOKSPECIAL, 5, "has a special look routine")                                                                    \
    X(SPELL, 6, "is a spell")                                                                                          \
    X(NOREPAIR, 7, "cannot be repaired")                                                                               \
    X(ARMOR, 8, "a piece of armor")                                                                                    \
    X(USE, 9, "can be used")                                                                                           \
    X(USESPECIAL, 10, "has a special use routine")                                                                     \
    X(SINGLEAGE, 11, "does not use the second age even if active")                                                     \
    X(SHOPDESTROY, 12, "destroyed when sold to a shop")                                                                \
    X(UPDATE, 13, "updated from its template")                                                                         \
    X(ALWAYSEXP1, 14, "expires even when not lying in the open and when not active")                                   \
    X(ALWAYSEXP2, 15, "expires even when active")                                                                      \
    X(WP_SWORD, 16, "weapon: sword")                                                                                   \
    X(WP_DAGGER, 17, "weapon: dagger")                                                                                 \
    X(WP_AXE, 18, "weapon: axe")                                                                                       \
    X(WP_STAFF, 19, "weapon: staff")                                                                                   \
    X(WP_TWOHAND, 20, "weapon: two-handed sword")                                                                      \
    X(USEDESTROY, 21, "using it destroys the object")                                                                  \
    X(USEACTIVATE, 22, "can be turned on")                                                                             \
    X(USEDEACTIVATE, 23, "can be turned off")                                                                          \
    X(MAGIC, 24, "is magical")                                                                                         \
    X(MISC, 25, "neither weapon nor armor nor magical")                                                                \
    X(REACTIVATE, 26, "reactivates whenever it expires")                                                               \
    X(PERMSPELL, 27, "permanent spell (may take mana to keep up)")                                                     \
    X(UNIQUE, 28, "unique item")                                                                                       \
    X(DONATE, 29, "auto-donated")                                                                                      \
    X(LABYDESTROY, 30, "destroyed when leaving the labyrinth")                                                         \
    X(NOMARKET, 31, "the price is not changed by the market")                                                          \
    X(HIDDEN, 32, "hard to see, data[9] is the difficulty")                                                            \
    X(STEPACTION, 33, "special routine when stepped on")                                                               \
    X(NODEPOT, 34, "cannot be stored in the depot")                                                                    \
    X(LIGHTAGE, 35, "ages faster when exposed to light")                                                               \
    X(EXPIREPROC, 36, "special procedure for expiring")                                                                \
    X(IDENTIFIED, 37, "has been identified")                                                                           \
    X(NOEXPIRE, 38, "does not expire")                                                                                 \
    X(SOULSTONE, 39, "enhanced by a soulstone")                                                                        \
    X(POTION, 40, "is a potion: who senses magic finds it in a corpse")                                                \
    X(SCROLL, 41, "is a magic scroll: who senses magic finds it in a corpse")

/* the characters' flags */
#define CHAR_FLAG_LIST(X)                                                                                              \
    X(IMMORTAL, 0, "will not suffer any damage")                                                                       \
    X(GOD, 1, "may issue #god commands")                                                                               \
    X(CREATOR, 2, "may use the creators' commands (#light)")                                                           \
    X(RESPAWN, 4, "will respawn after death - not for players")                                                        \
    X(PLAYER, 5, "is a player")                                                                                        \
    X(NEWUSER, 6, "new account created. player may change name")                                                       \
    X(NOTELL, 8, "tell will only work on him if used by a god")                                                        \
    X(NOSHOUT, 9, "shout will only work in him if used by a god")                                                      \
    X(MERCHANT, 10, "will sell his inventory if looked at")                                                            \
    X(STAFF, 11, "member of the staff")                                                                                \
    X(NOHPREG, 12, "no hp regeneration")                                                                               \
    X(NOENDREG, 13, "no end regeneration")                                                                             \
    X(NOMANAREG, 14, "no mana regeneration")                                                                           \
    X(INVISIBLE, 15, "character is completely invisible")                                                              \
    X(INFRARED, 16, "sees in the dark")                                                                                \
    X(BODY, 17, "dead body")                                                                                           \
    X(NOSLEEP, 18, "stay awake all the time")                                                                          \
    X(UNDEAD, 19, "is undead, can be killed with holy water")                                                          \
    X(NOMAGIC, 20, "no magic zone")                                                                                    \
    X(STONED, 21, "turned to stone due to lag")                                                                        \
    X(USURP, 22, "NPC is being played by player")                                                                      \
    X(IMP, 23, "may impersonate monsters")                                                                             \
    X(SHUTUP, 24, "player is unable to talk till next day")                                                            \
    X(NODESC, 25, "player cannot change his description")                                                              \
    X(PROF, 26, "profiler listing")                                                                                    \
    X(SIMPLE, 27, "uses simple animation system (move, turn, 1 attack)")                                               \
    X(KICKED, 28, "player got kicked, may not login again for a certain time")                                         \
    X(NOLIST, 29, "dont list character in top ten")                                                                    \
    X(NOWHO, 30, "don't list character in #WHO")                                                                       \
    X(SPELLIGNORE, 31, "ignore spells cast on me")                                                                     \
    X(CCP, 32, "does not log out: an imp's own body while usurping (#usurp), or set by #ccp")                          \
    X(SAFE, 33, "safety measures for gods")                                                                            \
    X(NOSTAFF, 34, "#stell will only work if flag off")                                                                \
    X(POH, 35, "clan purples of honor")                                                                                \
    X(POH_LEADER, 36, "clan purples of honor")                                                                         \
    X(THRALL, 37, "is enthralled NPC")                                                                                 \
    X(LABKEEPER, 38, "is labkeeper")                                                                                   \
    X(ISLOOTING, 39, "is currently looting a grave")                                                                   \
    X(GOLDEN, 40, "is on the golden list (a good player)")                                                             \
    X(BLACK, 41, "is on the black list (a bad player)")                                                                \
    X(PASSWD, 42, "has passwd set")                                                                                    \
    X(UPDATE, 43, "client side update needed")                                                                         \
    X(SAVEME, 44, "save this player to disk")                                                                          \
    X(GREATERGOD, 45, "greater god")                                                                                   \
    X(GREATERINV, 46, "no one sees me, ever")                                                                          \
    X(NOSHADOW, 47, "casts no shadow (ghosts and other things that float)")                                            \
    X(INNOCENT, 48, "shopkeeper or quest giver: calls a Peacekeeper, and killing it angers the gods")

/* the bits each list names: a stored flags word holds no others */
#define FLAG_LIST_BIT(name, bit, meaning) | (1ull << (bit))
constexpr unsigned long long MAP_FLAGS_NAMED = 0ull MAP_FLAG_LIST(FLAG_LIST_BIT);
constexpr unsigned long long ITEM_FLAGS_NAMED = 0ull ITEM_FLAG_LIST(FLAG_LIST_BIT);
constexpr unsigned long long CHAR_FLAGS_NAMED = 0ull CHAR_FLAG_LIST(FLAG_LIST_BIT);
#undef FLAG_LIST_BIT

/* the flags as the programs test them: MF_MOVEBLOCK, IF_TAKE, CF_RESPAWN ... */
#define FLAG_CONSTANT(name, bit, meaning) constexpr unsigned long long MF_##name = 1ull << (bit);
MAP_FLAG_LIST(FLAG_CONSTANT)
#undef FLAG_CONSTANT
#define FLAG_CONSTANT(name, bit, meaning) constexpr unsigned long long IF_##name = 1ull << (bit);
ITEM_FLAG_LIST(FLAG_CONSTANT)
#undef FLAG_CONSTANT
#define FLAG_CONSTANT(name, bit, meaning) constexpr unsigned long long CF_##name = 1ull << (bit);
CHAR_FLAG_LIST(FLAG_CONSTANT)
#undef FLAG_CONSTANT

/* what a character is (its kindred): class, sex, or an NPC's kind */
#define KINDRED_LIST(X)                                                                                                \
    X(MERCENARY, 0, "a mercenary")                                                                                     \
    X(SEYAN_DU, 1, "a Seyan'Du")                                                                                       \
    X(PURPLE, 2, "follows the Purple One")                                                                             \
    X(MONSTER, 3, "a monster")                                                                                         \
    X(TEMPLAR, 4, "a templar")                                                                                         \
    X(ARCHTEMPLAR, 5, "an arch templar")                                                                               \
    X(HARAKIM, 6, "a harakim")                                                                                         \
    X(MALE, 7, "male")                                                                                                 \
    X(FEMALE, 8, "female")                                                                                             \
    X(ARCHHARAKIM, 9, "an arch harakim")                                                                               \
    X(WARRIOR, 10, "a warrior: an arch mercenary")                                                                     \
    X(SORCERER, 11, "a sorcerer: an arch mercenary")
#define FLAG_CONSTANT(name, bit, meaning) inline constexpr unsigned KIN_##name = 1u << (bit);
KINDRED_LIST(FLAG_CONSTANT)
#undef FLAG_CONSTANT
