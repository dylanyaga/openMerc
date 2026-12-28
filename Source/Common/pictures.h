/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The sprites that the code of the programs knows, by name. All others are named by the content: a kind of
   item says itself what it looks like. A name here has to be in the folder of sprites (a test looks), so Studio renames
   and removes none of these. */
#pragma once

#include <cstddef>
#include <string_view>

#define PICTURES(X)                                                                                                    \
    /* worn things a player is too far away to see */                                                                  \
    X(unseen_place, "interface/unseen_place")                                                                          \
    /* money, by its amount (game/items/coins.h) */                                                                    \
    X(silver_1, "items/money/silver_1")                                                                                \
    X(silver_10, "items/money/silver_10")                                                                              \
    X(gold_1, "items/money/gold_1")                                                                                    \
    X(gold_10, "items/money/gold_10")                                                                                  \
    X(gold_100, "items/money/gold_100")                                                                                \
    X(gold_1000, "items/money/gold_1000")                                                                              \
    X(gold_10000, "items/money/gold_10000")                                                                            \
    /* the spells that lie on somebody, as their window shows them: a spell's sprite[1] */                             \
    X(light, "icons/light")                                                                                            \
    X(protection, "icons/protection")                                                                                  \
    X(enhance_weapon, "icons/enhance_weapon")                                                                          \
    X(bless, "icons/bless")                                                                                            \
    X(curse, "icons/curse") /* a warcry's fear too */                                                                  \
    X(recall, "icons/recall")                                                                                          \
    X(stun, "icons/stun")             /* a warcry's too */                                                             \
    X(item_spell, "icons/item_spell") /* what an item casts, when it names no picture */                               \
    X(guardian_angel, "icons/guardian_angel")                                                                          \
    X(magic_shield, "icons/magic_shield")                                                                              \
    X(exhaustion, "icons/exhaustion")                                                                                  \
    /* the belt that is found once in ten thousand times */                                                            \
    X(rainbow_belt, "items/belts/rainbow.1")                                                                           \
    /* these two die with a cry of their own */                                                                        \
    X(grolm, "characters/grolm")                                                                                       \
    X(gargoyle, "characters/gargoyle")                                                                                 \
    /* the client: what the player is about to do, on the tile or over somebody */                                     \
    X(mark_goto, "interface/marks/goto")                                                                               \
    X(mark_drop, "interface/marks/drop")                                                                               \
    X(mark_pick_up, "interface/marks/pick_up")                                                                         \
    X(mark_attack, "interface/marks/attack")                                                                           \
    X(mark_use, "interface/marks/use")                                                                                 \
    /* its windows */                                                                                                  \
    X(first_rank, "interface/rank.1")                                                                                  \
    X(blocked_place, "interface/blocked_place")                                                                        \
    X(shop_window, "interface/shop_window")                                                                            \
    X(setup_backdrop, "interface/setup_backdrop") /* repeated behind the setup screen */                               \
    /* the floor of a tile the player does not see */                                                                  \
    X(unseen_ground, "ground/unseen")                                                                                  \
    /* the floor of one whose picture this client does not have */                                                     \
    X(unknown_ground, "ground/unknown")                                                                                \
    /* what happens on a tile, a picture for each step (see Tile in the protocol) */                                   \
    X(blood, "effects/blood.1") /* by how hard the blow was */                                                         \
    X(tomb_rising, "effects/tomb_rising.1")                                                                            \
    X(death_mist, "effects/death_mist.1")                                                                              \
    /* who can be played, as the setup screen shows them */                                                            \
    X(templar_m, "characters/templar_m")                                                                               \
    X(templar_f, "characters/templar_f")                                                                               \
    X(mercenary_m, "characters/mercenary_m")                                                                           \
    X(mercenary_f, "characters/mercenary_f")                                                                           \
    X(harakim_m, "characters/harakim_m")                                                                               \
    X(harakim_f, "characters/harakim_f")                                                                               \
    X(seyan_du_m, "characters/seyan_du_m")                                                                             \
    X(seyan_du_f, "characters/seyan_du_f")                                                                             \
    X(arch_templar_m, "characters/arch_templar_m")                                                                     \
    X(arch_templar_f, "characters/arch_templar_f")                                                                     \
    X(arch_harakim_m, "characters/arch_harakim_m")                                                                     \
    X(arch_harakim_f, "characters/arch_harakim_f")                                                                     \
    X(warrior_m, "characters/warrior_m")                                                                               \
    X(warrior_f, "characters/warrior_f")                                                                               \
    X(sorcerer_m, "characters/sorcerer_m")                                                                             \
    X(sorcerer_f, "characters/sorcerer_f")

enum class Picture {
#define X(id, name) id,
    PICTURES(X)
#undef X
};

inline constexpr const char *PICTURE_NAMES[] = {
#define X(id, name) name,
        PICTURES(X)
#undef X
};

/* its name: the folders and the file under Resources/Sprites */
constexpr const char *name_of(Picture p)
{
    return PICTURE_NAMES[(size_t)p];
}

/* What the client draws itself with, a letter as much as a border: the server never speaks of these. "interface/font"
   stands for all of its pictures. */
inline constexpr const char *WINDOW_PICTURES[] = {
        "interface/font",        "interface/unknown",      "interface/border_top", "interface/border_bottom",
        "interface/border_left", "interface/border_right", "interface/divider",    "interface/stone_navy",
        "interface/stone_red",   "interface/mark_answer",  "interface/mark_offer"};

/* What Studio knows: the room it builds around a shrine, and who is no person with a name of their own. */
inline constexpr const char *STUDIO_PICTURES[] = {
        "ground/earth",        "scenery/walls/brown_stone", "characters/grolm",
        "characters/gargoyle", "characters/ice_gargoyle",   "characters/ratling",
        "characters/greenling"};

/* the name of one of a list; another one does not compile, so nothing that is drawn by its name is missing from it */
template <size_t N> consteval const char *picture_in(const char *const (&list)[N], std::string_view name)
{
    for (const char *const one : list) {
        if (name == one) {
            return one;
        }
    }
    throw "a picture that the list does not have";
}
consteval const char *window_picture(std::string_view name)
{
    return picture_in(WINDOW_PICTURES, name);
}
consteval const char *studio_picture(std::string_view name)
{
    return picture_in(STUDIO_PICTURES, name);
}
