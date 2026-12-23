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
 * What of a player's record can be set from outside the game (merc-server player-set, Studio's Players workspace). The rest
 * belongs to the running world: where they stand, what they carry, whom they fight, when they came. A wrong number there
 * would point the server at a tile or an item that is not there. The login keys have a command of their own.
 */
#ifndef OPENMERC_COMMON_PLAYER_FIELDS_H
#define OPENMERC_COMMON_PLAYER_FIELDS_H

#include <algorithm>
#include <iterator>
#include <string>

/* columns of record_fields.h */
inline constexpr const char *PLAYER_FIELDS[] = {"name",
                                                "reference",
                                                "description",
                                                "kindred",
                                                "sprite",
                                                "sound",
                                                "flags",
                                                "alignment",
                                                "temple_x",
                                                "temple_y",
                                                "tavern_x",
                                                "tavern_y",
                                                "attrib",
                                                "hp",
                                                "endurance",
                                                "mana",
                                                "skill",
                                                "a_hp",
                                                "a_end",
                                                "a_mana",
                                                "points",
                                                "points_tot",
                                                "gold",
                                                "luck",
                                                "passwd",
                                                "alpha",
                                                "tint",
                                                "sprite_override",
                                                "total_online_time",
                                                "player_dont_fight_back",
                                                "player_bank",
                                                "player_deaths",
                                                "player_pent_exp",
                                                "player_gorge_solved",
                                                "player_seyan_shrines",
                                                "player_kills_below",
                                                "player_kills_at",
                                                "player_kills_above",
                                                "player_bskills_below",
                                                "player_bskills_at",
                                                "player_bskills_above",
                                                "player_player_kills",
                                                "player_shop_kills",
                                                "player_bs_points",
                                                "player_candles_returned",
                                                "player_times_saved",
                                                "player_rank_bonus",
                                                "player_explored",
                                                "player_kill_flags",
                                                "player_fire_points",
                                                "player_bad_words",
                                                "player_afk_text"};

inline bool is_player_field(const std::string &column)
{
    return std::find(std::begin(PLAYER_FIELDS), std::end(PLAYER_FIELDS), column) != std::end(PLAYER_FIELDS);
}

#endif
