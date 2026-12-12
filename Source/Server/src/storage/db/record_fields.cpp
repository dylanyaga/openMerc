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
 * The field tables (record_fields.h).
 */
#include <cstddef>

#include "storage/db/record_fields.h"
#include "core/server.h"

#define CH(f) offsetof(struct character, f), sizeof(((struct character *)0)->f)
#define IT(f) offsetof(struct item, f), sizeof(((struct item *)0)->f)
#define FX(f) offsetof(struct effect, f), sizeof(((struct effect *)0)->f)

const Field character_fields[] = {
        {"used", CH(used), Kind::num, Elem::u8, 0},
        {"name", CH(name), Kind::str, Elem::i8, 0},
        {"reference", CH(reference), Kind::str, Elem::i8, 0},
        {"description", CH(description), Kind::str, Elem::i8, 0},
        {"kindred", CH(kindred), Kind::num, Elem::i32, 0},
        {"player", CH(player), Kind::num, Elem::i32, 0},
        {"pass1", CH(pass1), Kind::num, Elem::u32, 0},
        {"pass2", CH(pass2), Kind::num, Elem::u32, 0},
        {"sprite", CH(sprite), Kind::num, Elem::u16, 0},
        {"sound", CH(sound), Kind::num, Elem::u16, 0},
        {"flags", CH(flags), Kind::num, Elem::u64, 0},
        {"alignment", CH(alignment), Kind::num, Elem::i16, 0},
        {"temple_x", CH(temple_x), Kind::num, Elem::u16, 0},
        {"temple_y", CH(temple_y), Kind::num, Elem::u16, 0},
        {"tavern_x", CH(tavern_x), Kind::num, Elem::u16, 0},
        {"tavern_y", CH(tavern_y), Kind::num, Elem::u16, 0},
        {"temp", CH(temp), Kind::num, Elem::u16, 0},
        {"attrib", CH(attrib), Kind::arr, Elem::u8, sizeof(((struct character *)0)->attrib[0])},
        {"hp", CH(hp), Kind::arr, Elem::u16, 0},
        {"endurance", CH(end), Kind::arr, Elem::u16, 0},
        {"mana", CH(mana), Kind::arr, Elem::u16, 0},
        {"skill", CH(skill), Kind::arr, Elem::u8, sizeof(((struct character *)0)->skill[0])},
        {"weapon_bonus", CH(weapon_bonus), Kind::num, Elem::u8, 0},
        {"armor_bonus", CH(armor_bonus), Kind::num, Elem::u8, 0},
        {"a_hp", CH(a_hp), Kind::num, Elem::i32, 0},
        {"a_end", CH(a_end), Kind::num, Elem::i32, 0},
        {"a_mana", CH(a_mana), Kind::num, Elem::i32, 0},
        {"light", CH(light), Kind::num, Elem::u8, 0},
        {"mode", CH(mode), Kind::num, Elem::u8, 0},
        {"speed", CH(speed), Kind::num, Elem::i16, 0},
        {"points", CH(points), Kind::num, Elem::i32, 0},
        {"points_tot", CH(points_tot), Kind::num, Elem::i32, 0},
        {"armor", CH(armor), Kind::num, Elem::i16, 0},
        {"weapon", CH(weapon), Kind::num, Elem::i16, 0},
        {"x", CH(x), Kind::num, Elem::i16, 0},
        {"y", CH(y), Kind::num, Elem::i16, 0},
        {"tox", CH(tox), Kind::num, Elem::i16, 0},
        {"toy", CH(toy), Kind::num, Elem::i16, 0},
        {"frx", CH(frx), Kind::num, Elem::i16, 0},
        {"fry", CH(fry), Kind::num, Elem::i16, 0},
        {"status", CH(status), Kind::num, Elem::i16, 0},
        {"status2", CH(status2), Kind::num, Elem::i16, 0},
        {"dir", CH(dir), Kind::num, Elem::u8, 0},
        {"gold", CH(gold), Kind::num, Elem::i32, 0},
        {"item", CH(item), Kind::arr, Elem::u32, 0},
        {"worn", CH(worn), Kind::arr, Elem::u32, 0},
        {"spell", CH(spell), Kind::arr, Elem::u32, 0},
        {"citem", CH(citem), Kind::num, Elem::u32, 0},
        {"creation_date", CH(creation_date), Kind::num, Elem::i32, 0},
        {"login_date", CH(login_date), Kind::num, Elem::i32, 0},
        {"addr", CH(addr), Kind::num, Elem::u32, 0},
        {"current_online_time", CH(current_online_time), Kind::num, Elem::u32, 0},
        {"total_online_time", CH(total_online_time), Kind::num, Elem::u32, 0},
        {"comp_volume", CH(comp_volume), Kind::num, Elem::u32, 0},
        {"raw_volume", CH(raw_volume), Kind::num, Elem::u32, 0},
        {"idle", CH(idle), Kind::num, Elem::u32, 0},
        {"attack_cn", CH(attack_cn), Kind::num, Elem::u16, 0},
        {"skill_nr", CH(skill_nr), Kind::num, Elem::u16, 0},
        {"skill_target1", CH(skill_target1), Kind::num, Elem::u16, 0},
        {"skill_target2", CH(skill_target2), Kind::num, Elem::u16, 0},
        {"goto_x", CH(goto_x), Kind::num, Elem::u16, 0},
        {"goto_y", CH(goto_y), Kind::num, Elem::u16, 0},
        {"use_nr", CH(use_nr), Kind::num, Elem::u16, 0},
        {"misc_action", CH(misc_action), Kind::num, Elem::u16, 0},
        {"misc_target1", CH(misc_target1), Kind::num, Elem::u16, 0},
        {"misc_target2", CH(misc_target2), Kind::num, Elem::u16, 0},
        {"cerrno", CH(cerrno), Kind::num, Elem::u16, 0},
        {"escape_timer", CH(escape_timer), Kind::num, Elem::u16, 0},
        {"enemy", CH(enemy), Kind::arr, Elem::u16, 0},
        {"current_enemy", CH(current_enemy), Kind::num, Elem::u16, 0},
        {"retry", CH(retry), Kind::num, Elem::u16, 0},
        {"stunned", CH(stunned), Kind::num, Elem::u16, 0},
        {"speed_mod", CH(speed_mod), Kind::num, Elem::i8, 0},
        {"last_action", CH(last_action), Kind::num, Elem::i8, 0},
        {"unused", CH(unused), Kind::num, Elem::i8, 0},
        {"depot_sold", CH(depot_sold), Kind::num, Elem::i8, 0},
        {"gethit_dam", CH(gethit_dam), Kind::num, Elem::i8, 0},
        {"gethit_bonus", CH(gethit_bonus), Kind::num, Elem::i8, 0},
        {"light_bonus", CH(light_bonus), Kind::num, Elem::u8, 0},
        {"passwd", CH(passwd), Kind::str, Elem::i8, 0},
        {"lastattack", CH(lastattack), Kind::num, Elem::i8, 0},
        {"future1", CH(future1), Kind::arr, Elem::i8, 0},
        {"sprite_override", CH(sprite_override), Kind::num, Elem::i16, 0},
        {"future2", CH(future2), Kind::arr, Elem::i16, 0},
        {"depot", CH(depot), Kind::arr, Elem::u32, 0},
        {"depot_cost", CH(depot_cost), Kind::num, Elem::i32, 0},
        {"luck", CH(luck), Kind::num, Elem::i32, 0},
        {"unreach", CH(unreach), Kind::num, Elem::i32, 0},
        {"unreachx", CH(unreachx), Kind::num, Elem::i32, 0},
        {"unreachy", CH(unreachy), Kind::num, Elem::i32, 0},
        {"monster_class", CH(monster_class), Kind::num, Elem::i32, 0},
        {"future3", CH(future3), Kind::arr, Elem::i32, 0},
        {"logout_date", CH(logout_date), Kind::num, Elem::i32, 0},
        {"data", CH(data), Kind::arr, Elem::i32, 0},
        {"text_slots", CH(text), Kind::raw, Elem::i8, sizeof(((struct character *)0)->text[0])},
};
const size_t character_field_count = count(character_fields);

const Field item_record_fields[] = {
        {"used", IT(used), Kind::num, Elem::u8, 0},
        {"name", IT(name), Kind::str, Elem::i8, 0},
        {"reference", IT(reference), Kind::str, Elem::i8, 0},
        {"description", IT(description), Kind::str, Elem::i8, 0},
        {"flags", IT(flags), Kind::num, Elem::u64, 0},
        {"value", IT(value), Kind::num, Elem::u32, 0},
        {"placement", IT(placement), Kind::num, Elem::u16, 0},
        {"temp", IT(temp), Kind::num, Elem::u16, 0},
        {"damage_state", IT(damage_state), Kind::num, Elem::u8, 0},
        {"max_age", IT(max_age), Kind::arr, Elem::u32, 0},
        {"current_age", IT(current_age), Kind::arr, Elem::u32, 0},
        {"max_damage", IT(max_damage), Kind::num, Elem::u32, 0},
        {"current_damage", IT(current_damage), Kind::num, Elem::u32, 0},
        {"attrib", IT(attrib), Kind::arr, Elem::i8, sizeof(((struct item *)0)->attrib[0])},
        {"hp", IT(hp), Kind::arr, Elem::i16, 0},
        {"endurance", IT(end), Kind::arr, Elem::i16, 0},
        {"mana", IT(mana), Kind::arr, Elem::i16, 0},
        {"skill", IT(skill), Kind::arr, Elem::i8, sizeof(((struct item *)0)->skill[0])},
        {"armor", IT(armor), Kind::arr, Elem::i8, 0},
        {"weapon", IT(weapon), Kind::arr, Elem::i8, 0},
        {"light", IT(light), Kind::arr, Elem::i16, 0},
        {"duration", IT(duration), Kind::num, Elem::u32, 0},
        {"cost", IT(cost), Kind::num, Elem::u32, 0},
        {"power", IT(power), Kind::num, Elem::u32, 0},
        {"active", IT(active), Kind::num, Elem::u32, 0},
        {"x", IT(x), Kind::num, Elem::u16, 0},
        {"y", IT(y), Kind::num, Elem::u16, 0},
        {"carried", IT(carried), Kind::num, Elem::u16, 0},
        {"sprite_override", IT(sprite_override), Kind::num, Elem::u16, 0},
        {"sprite", IT(sprite), Kind::arr, Elem::i16, 0},
        {"status", IT(status), Kind::arr, Elem::u8, 0},
        {"gethit_dam", IT(gethit_dam), Kind::arr, Elem::i8, 0},
        {"min_rank", IT(min_rank), Kind::num, Elem::i8, 0},
        {"future", IT(future), Kind::arr, Elem::i8, 0},
        {"future3", IT(future3), Kind::arr, Elem::i32, 0},
        {"t_bought", IT(t_bought), Kind::num, Elem::i32, 0},
        {"t_sold", IT(t_sold), Kind::num, Elem::i32, 0},
        {"driver", IT(driver), Kind::num, Elem::u8, 0},
        {"data", IT(data), Kind::arr, Elem::u32, 0},
};
const size_t item_record_field_count = count(item_record_fields);

const Field effect_record_fields[] = {
        {"used", FX(used), Kind::num, Elem::u8, 0},  {"flags", FX(flags), Kind::num, Elem::u8, 0},
        {"type", FX(type), Kind::num, Elem::u8, 0},  {"duration", FX(duration), Kind::num, Elem::u32, 0},
        {"data", FX(data), Kind::arr, Elem::u32, 0},
};
const size_t effect_record_field_count = count(effect_record_fields);
