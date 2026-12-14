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

enum class Kind {
    num, /* one number */
    arr, /* an array of numbers (rows when row is set) */
    str, /* text up to a NUL; the bytes after it are <column>_tail */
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

#define CHARACTER_FIELDS(X)                                                                                            \
    X(used, used, num, u8, 1, 0)                                                                                       \
    X(name, name, str, i8, 40, 0)                                                                                      \
    X(reference, reference, str, i8, 40, 0)                                                                            \
    X(description, description, str, i8, 200, 0)                                                                       \
    X(kindred, kindred, num, i32, 1, 0)                                                                                \
    X(player, player, num, i32, 1, 0)                                                                                  \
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
    X(attrib, attrib, arr, u8, 30, 6)                                                                                  \
    X(hp, hp, arr, u16, 6, 0)                                                                                          \
    X(endurance, end, arr, u16, 6, 0)                                                                                  \
    X(mana, mana, arr, u16, 6, 0)                                                                                      \
    X(skill, skill, arr, u8, 300, 6)                                                                                   \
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
    X(unused, unused, num, i8, 1, 0)                                                                                   \
    X(depot_sold, depot_sold, num, i8, 1, 0)                                                                           \
    X(gethit_dam, gethit_dam, num, i8, 1, 0)                                                                           \
    X(gethit_bonus, gethit_bonus, num, i8, 1, 0)                                                                       \
    X(light_bonus, light_bonus, num, u8, 1, 0)                                                                         \
    X(passwd, passwd, str, i8, 16, 0)                                                                                  \
    X(lastattack, lastattack, num, i8, 1, 0)                                                                           \
    X(future1, future1, arr, i8, 25, 0)                                                                                \
    X(alpha, alpha, num, u8, 1, 0)                                                                                     \
    X(sprite_override, sprite_override, num, i16, 1, 0)                                                                \
    X(future2, future2, arr, i16, 49, 0)                                                                               \
    X(depot, depot, arr, u32, 62, 0)                                                                                   \
    X(depot_cost, depot_cost, num, i32, 1, 0)                                                                          \
    X(luck, luck, num, i32, 1, 0)                                                                                      \
    X(unreach, unreach, num, i32, 1, 0)                                                                                \
    X(unreachx, unreachx, num, i32, 1, 0)                                                                              \
    X(unreachy, unreachy, num, i32, 1, 0)                                                                              \
    X(monster_class, monster_class, num, i32, 1, 0)                                                                    \
    X(tint, tint, num, u32, 1, 0)                                                                                      \
    X(future3, future3, arr, i32, 12, 0)                                                                               \
    X(logout_date, logout_date, num, i32, 1, 0)                                                                        \
    X(data, data, arr, i32, 100, 0)                                                                                    \
    X(text_slots, text, raw, i8, 1600, 160)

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
    X(future, future, arr, i8, 3, 0)                                                                                   \
    X(tint, tint, num, u32, 1, 0)                                                                                      \
    X(future3, future3, arr, i32, 9, 0)                                                                                \
    X(t_bought, t_bought, num, i32, 1, 0)                                                                              \
    X(t_sold, t_sold, num, i32, 1, 0)                                                                                  \
    X(driver, driver, num, u8, 1, 0)                                                                                   \
    X(data, data, arr, u32, 10, 0)

/* a field without where it lies in a struct */
struct RecordField {
    const char *column;
    Kind kind;
    Elem elem;
    size_t count, row;
};

#define RECORD_FIELD(column, member, kind, elem, count, row) {#column, Kind::kind, Elem::elem, count, row},
inline const RecordField character_record[] = {CHARACTER_FIELDS(RECORD_FIELD)};
inline const RecordField item_record[] = {ITEM_FIELDS(RECORD_FIELD)};
#undef RECORD_FIELD
