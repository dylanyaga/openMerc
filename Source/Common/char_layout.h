/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What a character holds besides the common record fields, by who owns it: the layout that replaces data[100] and
   text[10][160] (the numeric slots of chardata.h, named in char_slots.h). Each list has X(field, old slot) for one
   int, A(field, first old slot, count) for a list of ints, S(field, bytes, old text slot) for a text and
   I(field, count, old text slot) for ints kept in a text slot. The server's structs (core/char_layout.h) and the
   field tables (record_fields.h) are generated from the lists, so a field is written down once. The old slot is where the value lives in a world from before the split: the
   migration of the stored data and the converter of the content files read the same lists.

   Who owns a field: `any` every character; `player` a played character; `npc` the settings of a computer-run
   character (what the content files hold) and `npc_state` what it works out while running; `corpse` a body; the
   three brains keep a private state each. Two kinds of character never share a slot any more: where one slot
   meant two things (the kill flags and the master, the riddler and #purple, the arena fight and the kills below
   rank, the corpse's owner and the allowed looter), each meaning is a field of its own. */
#ifndef OPENMERC_COMMON_CHAR_LAYOUT_H
#define OPENMERC_COMMON_CHAR_LAYOUT_H

#include <cstddef>

/* every character */
#define CHAR_ANY_FIELDS(X, A, S, I)                                                                                    \
    X(group, 42)                                                                                                       \
    X(following, 10)                                                                                                   \
    X(follow_suspend, 12)                                                                                              \
    X(queued_spells, 96)                                                                                               \
    X(usurped_by, 97)                                                                                                  \
    X(awake, 92)

/* a played character; killed_by_* split slot 15 (cn|0x10000 = a character, else a template) */
#define CHAR_PLAYER_FIELDS(X, A, S, I)                                                                                 \
    X(afk, 0)                                                                                                          \
    A(group_members, 1, 9)                                                                                             \
    X(dont_fight_back, 11)                                                                                             \
    X(bank, 13)                                                                                                        \
    X(deaths, 14)                                                                                                      \
    X(killed_by_character, 15)                                                                                         \
    X(killed_by_template, 15)                                                                                          \
    X(death_date, 16)                                                                                                  \
    X(death_area, 17)                                                                                                  \
    X(pent_exp, 18)                                                                                                    \
    X(lag_threshold, 19)                                                                                               \
    X(gorge_solved, 20)                                                                                                \
    X(seyan_shrines, 21)                                                                                               \
    X(arena_monster, 22)                                                                                               \
    X(arena_fight, 23)                                                                                                 \
    X(kills_below, 23)                                                                                                 \
    X(kills_at, 24)                                                                                                    \
    X(kills_above, 25)                                                                                                 \
    X(bskills_below, 26)                                                                                               \
    X(bskills_at, 27)                                                                                                  \
    X(bskills_above, 28)                                                                                               \
    X(player_kills, 29)                                                                                                \
    A(ignored, 30, 10)                                                                                                 \
    X(shop_kills, 40)                                                                                                  \
    X(bs_points, 41)                                                                                                   \
    X(candles_returned, 43)                                                                                            \
    X(times_saved, 44)                                                                                                 \
    X(rank_bonus, 45)                                                                                                  \
    A(explored, 46, 4)                                                                                                 \
    A(hard_ignored, 50, 10)                                                                                            \
    A(kill_flags, 60, 4)                                                                                               \
    X(companion, 64)                                                                                                   \
    X(allowed_looter, 65)                                                                                              \
    X(riddler, 67)                                                                                                     \
    X(purple_asked, 67)                                                                                                \
    X(attack_time, 68)                                                                                                 \
    X(attack_victim, 69)                                                                                               \
    X(fire_points, 70)                                                                                                 \
    X(say_count, 71)                                                                                                   \
    X(bad_words, 72)                                                                                                   \
    A(login_nets, 80, 10)                                                                                              \
    S(name_request, 80, 0)                                                                                             \
    S(afk_text, 160, 0)                                                                                                \
    S(description_start, 80, 1)                                                                                        \
    S(description_end, 80, 2)                                                                                          \
    S(imp_mark, 160, 3)

/* a body (a player's body is no player any more) */
#define CHAR_CORPSE_FIELDS(X, A, S, I)                                                                                 \
    X(owner, 66)                                                                                                       \
    X(age, 98)                                                                                                         \
    X(was_player, 99)

/* what the content files set on a computer-run character; next_stop (a state) counts from the first stop here */
#define CHAR_NPC_FIELDS(X, A, S, I)                                                                                    \
    A(sale, 0, 10)                                                                                                     \
    A(patrol_stops, 10, 9)                                                                                             \
    A(doors_to_close, 20, 4)                                                                                           \
    X(fight_mode, 24)                                                                                                  \
    X(special, 25)                                                                                                     \
    X(special_sub, 26)                                                                                                 \
    X(rest_pos, 29)                                                                                                    \
    X(rest_dir, 30)                                                                                                    \
    X(protect_template, 31)                                                                                            \
    A(lights_to_keep, 32, 4)                                                                                           \
    X(daylight, 41)                                                                                                    \
    A(attack_groups, 43, 4)                                                                                            \
    X(garbage, 47)                                                                                                     \
    X(death_talk, 48)                                                                                                  \
    X(want_item, 49)                                                                                                   \
    X(teach_skill, 50)                                                                                                 \
    X(teach_exp, 51)                                                                                                   \
    X(shout_code, 52)                                                                                                  \
    X(help_code, 53)                                                                                                   \
    X(rest_time, 57)                                                                                                   \
    X(help_group, 59)                                                                                                  \
    X(random_walk, 60)                                                                                                 \
    X(make_light, 62)                                                                                                  \
    X(die_at, 64)                                                                                                      \
    X(give_item, 66)                                                                                                   \
    X(knowledge, 68)                                                                                                   \
    X(know_area, 72)                                                                                                   \
    X(random_walk_distance, 73)                                                                                        \
    X(patrol_rest, 79)                                                                                                 \
    X(attack_distance, 93)                                                                                             \
    X(keyword, 95)                                                                                                     \
    X(talkative, 71)                                                                                                   \
    S(say_kill, 160, 0)                                                                                                \
    S(say_enemy, 160, 1)                                                                                               \
    S(say_greeting, 160, 2)                                                                                            \
    S(say_death, 160, 3)                                                                                               \
    S(say_guard_shout, 160, 4)                                                                                         \
    S(say_rescue, 160, 5)                                                                                              \
    S(stop_keyword, 160, 6)                                                                                            \
    S(stop_reply, 160, 7)                                                                                              \
    S(say_warning, 160, 8)                                                                                             \
    S(special_command, 16, 2)

/* what a computer-run character works out while it runs */
#define CHAR_NPC_STATE_FIELDS(X, A, S, I)                                                                              \
    X(next_stop, 19)                                                                                                   \
    X(stop_time, 27)                                                                                                   \
    X(exp_earned, 28)                                                                                                  \
    X(frustration, 36)                                                                                                 \
    A(talked_to, 37, 4)                                                                                                \
    X(shout_pos, 54)                                                                                                   \
    X(shout_time, 55)                                                                                                  \
    X(greet_time2, 56)                                                                                                 \
    X(job_priority, 58)                                                                                                \
    X(elapsed, 61)                                                                                                     \
    X(friend_hurt, 65)                                                                                                 \
    X(greet_time, 67)                                                                                                  \
    X(follow_target, 69)                                                                                               \
    X(god_call_time, 70)                                                                                               \
    X(ghost_time, 74)                                                                                                  \
    X(stun_time, 75)                                                                                                   \
    X(enemy_pos, 76)                                                                                                   \
    X(enemy_pos_time, 77)                                                                                              \
    X(invisible_attack, 78)                                                                                            \
    A(enemies, 80, 12)                                                                                                 \
    X(warn_time, 94)                                                                                                   \
    X(master, 63)                                                                                                      \
    X(no_see_master_time, 98)                                                                                          \
    X(lab_player, 0)                                                                                                   \
    X(lab_number, 1)                                                                                                   \
    X(lab_exp, 2)                                                                                                      \
    X(spawned_by, 0)                                                                                                   \
    X(candle_day, 0)                                                                                                   \
    I(graves_seen, 40, 9)

/* Grolmy (the stunrun brain, template 498): slots 0..69 */
#define CHAR_STUNRUN_FIELDS(X, A, S, I)                                                                                \
    A(seen, 0, 20)                                                                                                     \
    X(attacker, 20)                                                                                                    \
    X(attack_time, 21)                                                                                                 \
    X(state, 22)                                                                                                       \
    X(home_time, 23)                                                                                                   \
    X(slow_time, 24)                                                                                                   \
    A(hurt, 30, 5)                                                                                                     \
    A(hurt_time, 35, 5)                                                                                                \
    X(runs, 40)                                                                                                        \
    A(seen_time, 50, 20)

/* the brain that waits to be saved (slots 0..2) */
#define CHAR_MALTE_FIELDS(X, A, S, I)                                                                                  \
    X(saver, 0)                                                                                                        \
    X(state, 1)                                                                                                        \
    X(timer, 2)

/* the monsters attacking the city (slots 0..1) */
#define CHAR_CITYATTACK_FIELDS(X, A, S, I)                                                                             \
    X(state, 0)                                                                                                        \
    X(failed_moves, 1)

/* who owns a field; a column is the owner's prefix and the field's name (a field of `any` has no prefix) */
enum class Owner {
    any,
    player,
    corpse,
    npc,
    npc_state,
    stunrun,
    malte,
    cityattack
};

#endif
