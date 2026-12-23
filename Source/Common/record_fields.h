/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The fields of the character and item records as the content files and the world database hold them, in record
   order: X(column, member, kind, elem, count, row). `column` is the key in a content file and the database column;
   `member` the struct member (core/data.h); count the number of elements (the bytes of a string or raw field);
   row the elements in a row of a two-dimensional array (a raw field: the bytes of a row), else 0. The server builds
   its field tables with offsets from these lists (storage/db/record_fields.cpp, which also checks every size against
   data.h) and Studio its forms from them, so a record's fields are described here once. */
#pragma once

#include <cstddef>

#include "Common/char_layout.h"

enum class Kind {
    num, /* one number */
    arr, /* an array of numbers (rows when row is set) */
    str, /* text up to a NUL; nothing is kept after it */
    raw  /* bytes (rows of them when row is set) */
};
enum class Elem {
    u8,
    i8,
    u16,
    i16,
    u32,
    i32,
    u64,
    i64
};

constexpr size_t elem_bytes(Elem e)
{
    constexpr size_t BYTES[] = {1, 1, 2, 2, 4, 4, 8, 8};

    return BYTES[(int)e];
}

/* The rows of the fields the layout (Common/char_layout.h) lists, written to a sink macro the user of
   CHARACTER_FIELDS defines before it: CHARACTER_LAYOUT_ROW(column, member, kind, elem, count, row). A column is the
   owner's prefix and the field's name; a field of every character has no prefix. */
#define ROW_ANY_X(name, slot)               CHARACTER_LAYOUT_ROW(name, any.name, num, i32, 1, 0)
#define ROW_ANY_A(name, first, count)       CHARACTER_LAYOUT_ROW(name, any.name, arr, i32, count, 0)
#define ROW_ANY_S(name, bytes, slot)        CHARACTER_LAYOUT_ROW(name, any.name, str, i8, bytes, 0)
#define ROW_ANY_I(name, count, slot)        CHARACTER_LAYOUT_ROW(name, any.name, arr, i32, count, 0)
#define ROW_PLAYER_X(name, slot)            CHARACTER_LAYOUT_ROW(player_##name, player.name, num, i32, 1, 0)
#define ROW_PLAYER_A(name, first, count)    CHARACTER_LAYOUT_ROW(player_##name, player.name, arr, i32, count, 0)
#define ROW_PLAYER_S(name, bytes, slot)     CHARACTER_LAYOUT_ROW(player_##name, player.name, str, i8, bytes, 0)
#define ROW_PLAYER_I(name, count, slot)     CHARACTER_LAYOUT_ROW(player_##name, player.name, arr, i32, count, 0)
#define ROW_CORPSE_X(name, slot)            CHARACTER_LAYOUT_ROW(corpse_##name, corpse.name, num, i32, 1, 0)
#define ROW_CORPSE_A(name, first, count)    CHARACTER_LAYOUT_ROW(corpse_##name, corpse.name, arr, i32, count, 0)
#define ROW_CORPSE_S(name, bytes, slot)     CHARACTER_LAYOUT_ROW(corpse_##name, corpse.name, str, i8, bytes, 0)
#define ROW_CORPSE_I(name, count, slot)     CHARACTER_LAYOUT_ROW(corpse_##name, corpse.name, arr, i32, count, 0)
#define ROW_NPC_X(name, slot)               CHARACTER_LAYOUT_ROW(npc_##name, npc.name, num, i32, 1, 0)
#define ROW_NPC_A(name, first, count)       CHARACTER_LAYOUT_ROW(npc_##name, npc.name, arr, i32, count, 0)
#define ROW_NPC_S(name, bytes, slot)        CHARACTER_LAYOUT_ROW(npc_##name, npc.name, str, i8, bytes, 0)
#define ROW_NPC_I(name, count, slot)        CHARACTER_LAYOUT_ROW(npc_##name, npc.name, arr, i32, count, 0)
#define ROW_NPC_STATE_X(name, slot)         CHARACTER_LAYOUT_ROW(state_##name, npc_state.name, num, i32, 1, 0)
#define ROW_NPC_STATE_A(name, first, count) CHARACTER_LAYOUT_ROW(state_##name, npc_state.name, arr, i32, count, 0)
#define ROW_NPC_STATE_S(name, bytes, slot)  CHARACTER_LAYOUT_ROW(state_##name, npc_state.name, str, i8, bytes, 0)
#define ROW_NPC_STATE_I(name, count, slot)  CHARACTER_LAYOUT_ROW(state_##name, npc_state.name, arr, i32, count, 0)
#define ROW_STUNRUN_X(name, slot)           CHARACTER_LAYOUT_ROW(stunrun_##name, npc_state.stunrun.name, num, i32, 1, 0)
#define ROW_STUNRUN_A(name, first, count)                                                                              \
    CHARACTER_LAYOUT_ROW(stunrun_##name, npc_state.stunrun.name, arr, i32, count, 0)
#define ROW_STUNRUN_S(name, bytes, slot) CHARACTER_LAYOUT_ROW(stunrun_##name, npc_state.stunrun.name, str, i8, bytes, 0)
#define ROW_STUNRUN_I(name, count, slot)                                                                               \
    CHARACTER_LAYOUT_ROW(stunrun_##name, npc_state.stunrun.name, arr, i32, count, 0)
#define ROW_MALTE_X(name, slot)         CHARACTER_LAYOUT_ROW(malte_##name, npc_state.malte.name, num, i32, 1, 0)
#define ROW_MALTE_A(name, first, count) CHARACTER_LAYOUT_ROW(malte_##name, npc_state.malte.name, arr, i32, count, 0)
#define ROW_MALTE_S(name, bytes, slot)  CHARACTER_LAYOUT_ROW(malte_##name, npc_state.malte.name, str, i8, bytes, 0)
#define ROW_MALTE_I(name, count, slot)  CHARACTER_LAYOUT_ROW(malte_##name, npc_state.malte.name, arr, i32, count, 0)
#define ROW_CITYATTACK_X(name, slot)    CHARACTER_LAYOUT_ROW(cityattack_##name, npc_state.cityattack.name, num, i32, 1, 0)
#define ROW_CITYATTACK_A(name, first, count)                                                                           \
    CHARACTER_LAYOUT_ROW(cityattack_##name, npc_state.cityattack.name, arr, i32, count, 0)
#define ROW_CITYATTACK_S(name, bytes, slot)                                                                            \
    CHARACTER_LAYOUT_ROW(cityattack_##name, npc_state.cityattack.name, str, i8, bytes, 0)
#define ROW_CITYATTACK_I(name, count, slot)                                                                            \
    CHARACTER_LAYOUT_ROW(cityattack_##name, npc_state.cityattack.name, arr, i32, count, 0)
#define CHARACTER_LAYOUT_ROWS                                                                                          \
    CHAR_ANY_FIELDS(ROW_ANY_X, ROW_ANY_A, ROW_ANY_S, ROW_ANY_I)                                                        \
    CHAR_PLAYER_FIELDS(ROW_PLAYER_X, ROW_PLAYER_A, ROW_PLAYER_S, ROW_PLAYER_I)                                         \
    CHAR_CORPSE_FIELDS(ROW_CORPSE_X, ROW_CORPSE_A, ROW_CORPSE_S, ROW_CORPSE_I)                                         \
    CHAR_NPC_FIELDS(ROW_NPC_X, ROW_NPC_A, ROW_NPC_S, ROW_NPC_I)                                                        \
    CHAR_NPC_STATE_FIELDS(ROW_NPC_STATE_X, ROW_NPC_STATE_A, ROW_NPC_STATE_S, ROW_NPC_STATE_I)                          \
    CHAR_STUNRUN_FIELDS(ROW_STUNRUN_X, ROW_STUNRUN_A, ROW_STUNRUN_S, ROW_STUNRUN_I)                                    \
    CHAR_MALTE_FIELDS(ROW_MALTE_X, ROW_MALTE_A, ROW_MALTE_S, ROW_MALTE_I)                                              \
    CHAR_CITYATTACK_FIELDS(ROW_CITYATTACK_X, ROW_CITYATTACK_A, ROW_CITYATTACK_S, ROW_CITYATTACK_I)

#define CHARACTER_FIELDS(X)                                                                                            \
    X(used, used, num, u8, 1, 0)                                                                                       \
    X(name, name, str, i8, 40, 0)                                                                                      \
    X(reference, reference, str, i8, 40, 0)                                                                            \
    X(description, description, str, i8, 200, 0)                                                                       \
    X(kindred, kindred, num, i32, 1, 0)                                                                                \
    X(player, connection, num, i32, 1, 0)                                                                              \
    X(pass1, pass1, num, u32, 1, 0)                                                                                    \
    X(pass2, pass2, num, u32, 1, 0)                                                                                    \
    X(sprite, sprite, num, u16, 1, 0)                                                                                  \
    X(sound, sound, num, u16, 1, 0)                                                                                    \
    X(flags, flags, num, u64, 1, 0)                                                                                    \
    X(alignment, alignment, num, i16, 1, 0)                                                                            \
    X(temple_x, temple_x, num, u16, 1, 0)                                                                              \
    X(temple_y, temple_y, num, u16, 1, 0)                                                                              \
    X(tavern_x, tavern_x, num, u16, 1, 0)                                                                              \
    X(tavern_y, tavern_y, num, u16, 1, 0)                                                                              \
    X(temp, temp, num, u16, 1, 0)                                                                                      \
    X(attrib, attrib, arr, u8, 25, 5)                                                                                  \
    X(hp, hp, arr, u16, 5, 0)                                                                                          \
    X(endurance, end, arr, u16, 5, 0)                                                                                  \
    X(mana, mana, arr, u16, 5, 0)                                                                                      \
    X(skill, skill, arr, u8, 250, 5)                                                                                   \
    X(weapon_bonus, weapon_bonus, num, u8, 1, 0)                                                                       \
    X(armor_bonus, armor_bonus, num, u8, 1, 0)                                                                         \
    X(a_hp, a_hp, num, i32, 1, 0)                                                                                      \
    X(a_end, a_end, num, i32, 1, 0)                                                                                    \
    X(a_mana, a_mana, num, i32, 1, 0)                                                                                  \
    X(light, light, num, u8, 1, 0)                                                                                     \
    X(mode, mode, num, u8, 1, 0)                                                                                       \
    X(speed, speed, num, i16, 1, 0)                                                                                    \
    X(points, points, num, i32, 1, 0)                                                                                  \
    X(points_tot, points_tot, num, i32, 1, 0)                                                                          \
    X(armor, armor, num, i16, 1, 0)                                                                                    \
    X(weapon, weapon, num, i16, 1, 0)                                                                                  \
    X(x, x, num, i16, 1, 0)                                                                                            \
    X(y, y, num, i16, 1, 0)                                                                                            \
    X(tox, tox, num, i16, 1, 0)                                                                                        \
    X(toy, toy, num, i16, 1, 0)                                                                                        \
    X(frx, frx, num, i16, 1, 0)                                                                                        \
    X(fry, fry, num, i16, 1, 0)                                                                                        \
    X(status, status, num, i16, 1, 0)                                                                                  \
    X(status2, status2, num, i16, 1, 0)                                                                                \
    X(dir, dir, num, u8, 1, 0)                                                                                         \
    X(gold, gold, num, i32, 1, 0)                                                                                      \
    X(item, item, arr, u32, 40, 0)                                                                                     \
    X(worn, worn, arr, u32, 20, 0)                                                                                     \
    X(spell, spell, arr, u32, 20, 0)                                                                                   \
    X(citem, citem, num, u32, 1, 0)                                                                                    \
    X(creation_date, creation_date, num, i32, 1, 0)                                                                    \
    X(login_date, login_date, num, i32, 1, 0)                                                                          \
    X(addr, addr, num, u32, 1, 0)                                                                                      \
    X(current_online_time, current_online_time, num, u32, 1, 0)                                                        \
    X(total_online_time, total_online_time, num, u32, 1, 0)                                                            \
    X(comp_volume, comp_volume, num, u32, 1, 0)                                                                        \
    X(raw_volume, raw_volume, num, u32, 1, 0)                                                                          \
    X(idle, idle, num, u32, 1, 0)                                                                                      \
    X(attack_cn, attack_cn, num, u16, 1, 0)                                                                            \
    X(skill_nr, skill_nr, num, u16, 1, 0)                                                                              \
    X(skill_target1, skill_target1, num, u16, 1, 0)                                                                    \
    X(skill_target2, skill_target2, num, u16, 1, 0)                                                                    \
    X(goto_x, goto_x, num, u16, 1, 0)                                                                                  \
    X(goto_y, goto_y, num, u16, 1, 0)                                                                                  \
    X(use_nr, use_nr, num, u16, 1, 0)                                                                                  \
    X(misc_action, misc_action, num, u16, 1, 0)                                                                        \
    X(misc_target1, misc_target1, num, u16, 1, 0)                                                                      \
    X(misc_target2, misc_target2, num, u16, 1, 0)                                                                      \
    X(cerrno, cerrno, num, u16, 1, 0)                                                                                  \
    X(escape_timer, escape_timer, num, u16, 1, 0)                                                                      \
    X(enemy, enemy, arr, u16, 4, 0)                                                                                    \
    X(current_enemy, current_enemy, num, u16, 1, 0)                                                                    \
    X(retry, retry, num, u16, 1, 0)                                                                                    \
    X(stunned, stunned, num, u16, 1, 0)                                                                                \
    X(speed_mod, speed_mod, num, i8, 1, 0)                                                                             \
    X(last_action, last_action, num, i8, 1, 0)                                                                         \
    X(depot_sold, depot_sold, num, i8, 1, 0)                                                                           \
    X(gethit_dam, gethit_dam, num, i8, 1, 0)                                                                           \
    X(gethit_bonus, gethit_bonus, num, i8, 1, 0)                                                                       \
    X(light_bonus, light_bonus, num, u8, 1, 0)                                                                         \
    X(passwd, passwd, str, i8, 16, 0)                                                                                  \
    X(lastattack, lastattack, num, i8, 1, 0)                                                                           \
    X(alpha, alpha, num, u8, 1, 0)                                                                                     \
    X(sprite_override, sprite_override, num, i16, 1, 0)                                                                \
    X(depot, depot, arr, u32, 62, 0)                                                                                   \
    X(depot_cost, depot_cost, num, i32, 1, 0)                                                                          \
    X(luck, luck, num, i32, 1, 0)                                                                                      \
    X(unreach, unreach, num, i32, 1, 0)                                                                                \
    X(unreachx, unreachx, num, i32, 1, 0)                                                                              \
    X(unreachy, unreachy, num, i32, 1, 0)                                                                              \
    X(monster_class, monster_class, num, i32, 1, 0)                                                                    \
    X(tint, tint, num, u32, 1, 0)                                                                                      \
    X(logout_date, logout_date, num, i32, 1, 0)                                                                        \
    CHARACTER_LAYOUT_ROWS

/* the character record's field that is the world's state, not content: which values a placed NPC has of its own
   (Common/placed_npc.h: the files say it by what they hold) */
#define CHARACTER_STATE_FIELDS(X) X(own, own, num, u32, 1, 0)

#define ITEM_FIELDS(X)                                                                                                 \
    X(used, used, num, u8, 1, 0)                                                                                       \
    X(name, name, str, i8, 40, 0)                                                                                      \
    X(reference, reference, str, i8, 40, 0)                                                                            \
    X(description, description, str, i8, 200, 0)                                                                       \
    X(flags, flags, num, u64, 1, 0)                                                                                    \
    X(value, value, num, u32, 1, 0)                                                                                    \
    X(placement, placement, num, u16, 1, 0)                                                                            \
    X(temp, temp, num, u16, 1, 0)                                                                                      \
    X(damage_state, damage_state, num, u8, 1, 0)                                                                       \
    X(max_age, max_age, arr, u32, 2, 0)                                                                                \
    X(current_age, current_age, arr, u32, 2, 0)                                                                        \
    X(max_damage, max_damage, num, u32, 1, 0)                                                                          \
    X(current_damage, current_damage, num, u32, 1, 0)                                                                  \
    X(attrib, attrib, arr, i8, 15, 3)                                                                                  \
    X(hp, hp, arr, i16, 3, 0)                                                                                          \
    X(endurance, end, arr, i16, 3, 0)                                                                                  \
    X(mana, mana, arr, i16, 3, 0)                                                                                      \
    X(skill, skill, arr, i8, 150, 3)                                                                                   \
    X(armor, armor, arr, i8, 2, 0)                                                                                     \
    X(weapon, weapon, arr, i8, 2, 0)                                                                                   \
    X(light, light, arr, i16, 2, 0)                                                                                    \
    X(duration, duration, num, u32, 1, 0)                                                                              \
    X(cost, cost, num, u32, 1, 0)                                                                                      \
    X(power, power, num, u32, 1, 0)                                                                                    \
    X(active, active, num, u32, 1, 0)                                                                                  \
    X(x, x, num, u16, 1, 0)                                                                                            \
    X(y, y, num, u16, 1, 0)                                                                                            \
    X(carried, carried, num, u16, 1, 0)                                                                                \
    X(sprite_override, sprite_override, num, u16, 1, 0)                                                                \
    X(sprite, sprite, arr, u16, 2, 0)                                                                                  \
    X(status, status, arr, u8, 2, 0)                                                                                   \
    X(gethit_dam, gethit_dam, arr, i8, 2, 0)                                                                           \
    X(min_rank, min_rank, num, i8, 1, 0)                                                                               \
    X(alpha, alpha, num, u8, 1, 0)                                                                                     \
    X(tint, tint, num, u32, 1, 0)                                                                                      \
    X(driver, driver, num, u8, 1, 0)                                                                                   \
    X(data, data, arr, u32, 10, 0)

/* the item record's fields that are the world's state, not content: world.db keeps them, the content files do not
   (what the shops bought and sold of each item; which values a placed item has of its own, Common/placed_item.h: the
   files say it by what they hold) */
#define ITEM_STATE_FIELDS(X)                                                                                           \
    X(t_bought, t_bought, num, i32, 1, 0)                                                                              \
    X(t_sold, t_sold, num, i32, 1, 0)                                                                                  \
    X(own, own, num, u32, 1, 0)

/* a field without where it lies in a struct */
struct RecordField {
    const char *column;
    Kind kind;
    Elem elem;
    size_t count, row;
};

#define RECORD_FIELD(column, member, kind, elem, count, row) {#column, Kind::kind, Elem::elem, count, row},
#define CHARACTER_LAYOUT_ROW                                 RECORD_FIELD
inline const RecordField character_record[] = {CHARACTER_FIELDS(RECORD_FIELD)};
#undef CHARACTER_LAYOUT_ROW
inline const RecordField item_record[] = {ITEM_FIELDS(RECORD_FIELD)};
#undef RECORD_FIELD
