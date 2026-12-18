/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The character's data[] slots by what they hold: one accessor per slot (a reference into data[], so reads, writes
   and |= all work), named like the field it will become. A slot that two kinds use for different things has one
   accessor per use. Generated from chardata.h's names; see there for what each slot means. */
#ifndef OPENMERC_CHAR_SLOTS_H
#define OPENMERC_CHAR_SLOTS_H

#define CHAR_SLOTS(X)                                                                                                  \
    X(afk, CHD_AFK)                                                                                                    \
    X(following, CHD_FOLLOWING)                                                                                        \
    X(dont_fight_back, CHD_FIGHTBACK)                                                                                  \
    X(follow_suspend, CHD_FOLLOWSUSPEND)                                                                               \
    X(bank, CHD_BANK)                                                                                                  \
    X(deaths, CHD_DEATHS)                                                                                              \
    X(killed_by, CHD_KILLEDBY)                                                                                         \
    X(death_date, CHD_DEATHDATE)                                                                                       \
    X(death_area, CHD_DEATHAREA)                                                                                       \
    X(pent_exp, CHD_PENTEXP)                                                                                           \
    X(lag_threshold, CHD_LAG)                                                                                          \
    X(gorge_solved, CHD_GORGE)                                                                                         \
    X(seyan_shrines, CHD_SEYANSHRINES)                                                                                 \
    X(arena_monster, CHD_ARENAMONSTER)                                                                                 \
    X(kills_below, CHD_KILLS_BELOW)                                                                                    \
    X(kills_at, CHD_KILLS_AT)                                                                                          \
    X(kills_above, CHD_KILLS_ABOVE)                                                                                    \
    X(bskills_below, CHD_BSKILLS_BELOW)                                                                                \
    X(bskills_at, CHD_BSKILLS_AT)                                                                                      \
    X(bskills_above, CHD_BSKILLS_ABOVE)                                                                                \
    X(player_kills, CHD_PLAYERKILLS)                                                                                   \
    X(shop_kills, CHD_SHOPKILLS)                                                                                       \
    X(bs_points, CHD_BSPOINTS)                                                                                         \
    X(group, CHD_GROUP)                                                                                                \
    X(candles_returned, CHD_CANDLES)                                                                                   \
    X(times_saved, CHD_SAVED)                                                                                          \
    X(rank_bonus, CHD_RANKBONUS)                                                                                       \
    X(master, CHD_MASTER)                                                                                              \
    X(companion, CHD_COMPANION)                                                                                        \
    X(allowed_looter, CHD_ALLOW)                                                                                       \
    X(corpse_owner, CHD_CORPSEOWNER)                                                                                   \
    X(riddler, CHD_RIDDLER)                                                                                            \
    X(purple_asked, CHD_PURPLEASKED)                                                                                   \
    X(attack_time, CHD_ATTACKTIME)                                                                                     \
    X(attack_victim, CHD_ATTACKVICT)                                                                                   \
    X(fire_points, CHD_FIREPOINTS)                                                                                     \
    X(talkative, CHD_TALKATIVE)                                                                                        \
    X(say_count, CHD_SAYCOUNT)                                                                                         \
    X(bad_words, CHD_BADWORDS)                                                                                         \
    X(db_number, CHD_DBNUMBER)                                                                                         \
    X(awake, CHD_AWAKE)                                                                                                \
    X(queued_spells, CHD_QUEUEDSPELLS)                                                                                 \
    X(usurped_by, CHD_USURP)                                                                                           \
    X(save_index, CHD_SAVEINDEX)                                                                                       \
    X(corpse_age, CHD_BODY_AGE)                                                                                        \
    X(corpse_was_player, CHD_BODY_PLAYER)                                                                              \
    X(next_stop, NPD_NEXTSTOP)                                                                                         \
    X(fight_mode, NPD_FIGHTMODE)                                                                                       \
    X(special, NPD_SPECIAL)                                                                                            \
    X(special_sub, NPD_SPECIALSUB)                                                                                     \
    X(stop_time, NPD_STOPTIME)                                                                                         \
    X(exp_earned, NPD_EXP)                                                                                             \
    X(rest_pos, NPD_RESTPOS)                                                                                           \
    X(rest_dir, NPD_RESTDIR)                                                                                           \
    X(protect_template, NPD_PROTECTTEMP)                                                                               \
    X(frustration, NPD_FRUST)                                                                                          \
    X(daylight, NPD_DAYLIGHT)                                                                                          \
    X(garbage, NPD_GARBAGE)                                                                                            \
    X(death_talk, NPD_DEATHTALK)                                                                                       \
    X(want_item, NPD_WANTITEM)                                                                                         \
    X(teach_skill, NPD_TEACHSKILL)                                                                                     \
    X(teach_exp, NPD_TEACHEXP)                                                                                         \
    X(shout_code, NPD_SHOUTCODE)                                                                                       \
    X(help_code, NPD_HELPCODE)                                                                                         \
    X(shout_pos, NPD_SHOUTPOS)                                                                                         \
    X(shout_time, NPD_SHOUTTIME)                                                                                       \
    X(greet_time2, NPD_GREETTIME2)                                                                                     \
    X(rest_time, NPD_RESTTIME)                                                                                         \
    X(job_priority, NPD_JOBPRIO)                                                                                       \
    X(help_group, NPD_HELPGROUP)                                                                                       \
    X(random_walk, NPD_RANDWALK)                                                                                       \
    X(elapsed, NPD_ELAPSED)                                                                                            \
    X(make_light, NPD_MAKELIGHT)                                                                                       \
    X(die_at, NPD_DIEAT)                                                                                               \
    X(friend_hurt, NPD_FRIENDHURT)                                                                                     \
    X(give_item, NPD_GIVEITEM)                                                                                         \
    X(greet_time, NPD_GREETTIME)                                                                                       \
    X(knowledge, NPD_KNOWLEDGE)                                                                                        \
    X(follow_target, NPD_FOLLOW)                                                                                       \
    X(god_call_time, NPD_GODCALL)                                                                                      \
    X(know_area, NPD_KNOWAREA)                                                                                         \
    X(random_walk_distance, NPD_RANDWALKDIST)                                                                          \
    X(ghost_time, NPD_GHOSTTIME)                                                                                       \
    X(stun_time, NPD_STUNTIME)                                                                                         \
    X(enemy_pos, NPD_ENEMYPOS)                                                                                         \
    X(enemy_pos_time, NPD_ENEMYPOSTIME)                                                                                \
    X(invisible_attack, NPD_INVISATTACK)                                                                               \
    X(patrol_rest, NPD_PATROLREST)                                                                                     \
    X(no_sleep, NPD_NOSLEEP)                                                                                           \
    X(attack_distance, NPD_ATTACKDIST)                                                                                 \
    X(warn_time, NPD_WARNTIME)                                                                                         \
    X(keyword, NPD_KEYWORD)                                                                                            \
    X(no_see_master_time, NPD_NOSEEMASTER)                                                                             \
    X(arena_fight, CHD_KILLS_BELOW)                                                                                    \
    X(candle_day, 0)

#define CHAR_SLOT_ARRAYS(X)                                                                                            \
    X(group_members, CHD_MINGROUP, 9)                                                                                  \
    X(ignored, CHD_IGNORE1ST, 10)                                                                                      \
    X(explored, CHD_EXPLORE1ST, 4)                                                                                     \
    X(hard_ignored, CHD_HARDIGNORE1ST, 10)                                                                             \
    X(kill_flags, CHD_KILLFLAGS1ST, 4)                                                                                 \
    X(enemies, CHD_ENEMY1ST, 12)                                                                                       \
    X(login_nets, CHD_NET1ST, 10)                                                                                      \
    X(patrol_stops, NPD_PATROL1ST, 9)                                                                                  \
    X(doors_to_close, NPD_DOOR1ST, 4)                                                                                  \
    X(lights_to_keep, NPD_LIGHT1ST, 4)                                                                                 \
    X(talked_to, NPD_TALK1ST, 4)                                                                                       \
    X(attack_groups, NPD_ATTACKGROUP1ST, 4)                                                                            \
    X(sale, 0, 10)

/* The ten text[] slots by what they hold, like the data slots (a slot two kinds use differently has one accessor per
   use). say_text(n) takes the number: SAY_* below. */
#define CHAR_TEXTS(X)                                                                                                  \
    X(player_name, 0)                                                                                                  \
    X(afk_text, 0)                                                                                                     \
    X(say_kill, 0)                                                                                                     \
    X(description_start, 1)                                                                                            \
    X(say_enemy, 1)                                                                                                    \
    X(description_end, 2)                                                                                              \
    X(say_greeting, 2)                                                                                                 \
    X(special_command, 2)                                                                                              \
    X(imp_mark, 3)                                                                                                     \
    X(say_death, 3)                                                                                                    \
    X(say_guard_shout, 4)                                                                                              \
    X(say_rescue, 5)                                                                                                   \
    X(stop_keyword, 6)                                                                                                 \
    X(stop_reply, 7)                                                                                                   \
    X(say_warning, 8)                                                                                                  \
    X(graves_seen, 9)

/* the numbers say_text(n) takes */
enum {
    SAY_KILL = 0,
    SAY_ENEMY = 1,
    SAY_GREETING = 2,
    SAY_DEATH = 3,
    SAY_GUARD_SHOUT = 4,
    SAY_RESCUE = 5,
    SAY_WARNING = 8,
};

/* how many each list holds */
enum {
    GROUP_MEMBERS = 9,
    IGNORED = 10,
    EXPLORED = 4,
    HARD_IGNORED = 10,
    KILL_FLAGS = 4,
    ENEMIES = 12,
    LOGIN_NETS = 10,
    PATROL_STOPS = 9,
    DOORS_TO_CLOSE = 4,
    LIGHTS_TO_KEEP = 4,
    TALKED_TO = 4,
    ATTACK_GROUPS = 4,
    SALE = 10,
};

#endif
