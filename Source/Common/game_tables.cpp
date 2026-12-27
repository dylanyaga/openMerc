/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "Common/game_tables.h"

#include <climits>

#include "Common/content_text.h"
#include "Common/quote.h"
#include "Common/skill_table.h"
#include "Common/world_limits.h"

namespace {

using Type = TomlValue::Type;
using Row = std::vector<TomlValue>;

/* ---- writing ---- */

std::string number_list(const int *begin, const int *end)
{
    std::string s;

    for (const int *n = begin; n != end; n++) {
        s += (n == begin ? "" : ", ") + std::to_string(*n);
    }
    return s;
}

std::string number_list(const std::vector<int> &list)
{
    return "[" + number_list(list.data(), list.data() + list.size()) + "]";
}

std::string skill_name(int skill)
{
    return toml_quote(skill_table[skill].name);
}

/* the names behind a row: each once, in the order they come */
std::string names_of(const std::vector<int> &numbers, const std::function<std::string(int)> &name)
{
    std::string s;
    std::vector<int> seen;

    for (int n : numbers) {
        bool again = !name || !n;

        for (int old : seen) {
            again = again || old == n;
        }
        if (again) {
            continue;
        }
        seen.push_back(n);
        s += (s.empty() ? "" : ", ") + name(n);
    }
    return s;
}

struct Line {
    std::string row, names;
};

/* `key = [ row, ... ]`, a line for each with what its numbers are */
std::string rows(const char *comment, const char *key, const std::vector<Line> &lines)
{
    std::string s = std::string("# ") + comment + "\n" + key + " = [\n";

    for (const Line &l : lines) {
        s += "  [" + l.row + "]," + (l.names.empty() ? "" : " # " + l.names) + "\n";
    }
    return s + "]\n";
}

/* ---- reading: each takes the row apart, or leaves the reason in `why` ---- */

struct Reader {
    const TableNames &names;
    std::string why;

    bool wrong(const std::string &reason)
    {
        why = reason;
        return false;
    }
    bool number(const TomlValue &v, int from, int to, const char *what, int &out)
    {
        if (v.type != Type::integer || v.integer < from || v.integer > to) {
            return wrong(std::string(what) + ": a number from " + std::to_string(from) + " to " + std::to_string(to));
        }
        out = (int)v.integer;
        return true;
    }
    bool item(const TomlValue &v, int &out)
    {
        return number(v, 1, MAXTITEM - 1, "an item", out) &&
               (!names.item || names.item(out) || wrong("there is no item template " + std::to_string(out)));
    }
    bool npc(const TomlValue &v, int &out)
    {
        return number(v, 0, MAXTCHARS - 1, "a character", out) &&
               (!out || !names.npc || names.npc(out) || wrong("there is no character template " + std::to_string(out)));
    }
    bool skill(const TomlValue &v, int &out)
    {
        for (int n = 0; n < MAXSKILL; n++) {
            if (v.type == Type::string && v.string == skill_table[n].name && !v.string.empty()) {
                out = n;
                return true;
            }
        }
        return wrong("expected a skill's name");
    }
    bool sprite(const TomlValue &v, std::string &out)
    {
        if (v.type != Type::string || v.string.empty()) {
            return wrong("expected a sprite's name");
        }
        out = v.string;
        return !names.sprite || names.sprite(out) || wrong("there is no sprite " + out);
    }
    bool items(const TomlValue &v, std::vector<int> &out)
    {
        if (v.type != Type::array || v.array.empty()) {
            return wrong("expected a list of items");
        }
        for (const TomlValue &e : v.array) {
            out.emplace_back();
            if (!item(e, out.back())) {
                return false;
            }
        }
        return true;
    }
    bool columns(const Row &r, size_t count, const char *what)
    {
        return r.size() == count || wrong(std::string("expected [") + what + "]");
    }

    bool read(const Row &r, Treasure &t)
    {
        return columns(r, 3, "more experience than, [common items], [rare items]") &&
               number(r[0], -1, INT_MAX, "the experience", t.more_than) && items(r[1], t.common) && items(r[2], t.rare);
    }
    bool read(const Row &r, std::vector<int> &pile)
    {
        TomlValue list;

        list.type = Type::array;
        list.array = r;
        return items(list, pile);
    }
    bool read(const Row &r, CrystalFind &f)
    {
        return columns(r, 3, "once in so many, when its base is over, [items]") &&
               number(r[0], 1, INT_MAX, "once in", f.once_in) && number(r[1], 0, INT_MAX, "the base", f.base_over) &&
               items(r[2], f.items);
    }
    bool read(const Row &r, ArmorTier &t)
    {
        if (!columns(r, 1 + ARMOR_PIECES, "agility and strength, head, body, arms, legs, feet, cloak") ||
            !number(r[0], 0, 255, "agility and strength", t.agility_and_strength)) {
            return false;
        }
        for (int n = 0; n < ARMOR_PIECES; n++) {
            if (!item(r[(size_t)n + 1], t.piece[n])) {
                return false;
            }
        }
        return true;
    }
    bool read(const Row &r, WeaponTier &t)
    {
        if (!columns(r, 5, "skill, how much of it, agility, strength, weapon")) {
            return false;
        }
        return skill(r[0], t.skill) && number(r[1], 0, 255, "the skill", t.least_skill) &&
               number(r[2], 0, 255, "agility", t.agility) && number(r[3], 0, 255, "strength", t.strength) &&
               item(r[4], t.weapon);
    }
    bool read(const Row &r, RareWeapon &w)
    {
        if (!columns(r, 1 + RARE_SETS, "plain weapon, Gorn's, Kwai's, the Purple One's, Skua's") ||
            !item(r[0], w.plain)) {
            return false;
        }
        for (int n = 0; n < RARE_SETS; n++) {
            if (!item(r[(size_t)n + 1], w.rare[n])) {
                return false;
            }
        }
        return true;
    }
    bool read(const Row &r, SpecialArmor &a)
    {
        return columns(r, 2, "armour, the sprite of a special one") && item(r[0], a.item) && sprite(r[1], a.sprite);
    }
    bool read(const Row &r, LabyrinthPart &p)
    {
        return columns(r, 3, "x, y, who guards the way out") && number(r[0], 1, MAPX - 2, "x", p.x) &&
               number(r[1], 1, MAPY - 2, "y", p.y) && npc(r[2], p.keeper);
    }
    bool read(const Row &r, SoulstoneChange &c)
    {
        return columns(r, 4, "item, what it becomes, more hitpoints, more mana") && item(r[0], c.held) &&
               item(r[1], c.made) && number(r[2], 0, 1000, "hitpoints", c.hitpoints) &&
               number(r[3], 0, 1000, "mana", c.mana);
    }
    bool skills(const TomlValue &v, std::vector<int> &out)
    {
        out.clear();
        if (v.type != Type::array) {
            return wrong("skills: expected a list of names");
        }
        for (const TomlValue &e : v.array) {
            out.emplace_back();
            if (!skill(e, out.back())) {
                return wrong("skills: " + why);
            }
        }
        return true;
    }

    template <class T> bool list(const char *key, const TomlValue &v, std::vector<T> &out)
    {
        out.clear();
        if (v.type != Type::array) {
            return wrong(std::string(key) + ": expected a list of rows");
        }
        for (size_t n = 0; n < v.array.size(); n++) {
            const std::string where = std::string(key) + ", row " + std::to_string(n + 1) + ": ";

            out.emplace_back();
            if (v.array[n].type != Type::array) {
                return wrong(where + "expected [...]");
            }
            if (!read(v.array[n].array, out.back())) {
                return wrong(where + why);
            }
        }
        return true;
    }
};

/* a row that can never be reached is a mistake: the first that fits counts */
bool best_first(const std::vector<Treasure> &treasures, std::string &why)
{
    for (size_t n = 1; n < treasures.size(); n++) {
        if (treasures[n].more_than >= treasures[n - 1].more_than) {
            why = "treasures, row " + std::to_string(n + 1) + ": the rows go from much experience to little";
            return false;
        }
    }
    return true;
}

/* ---- the files ---- */

std::string treasures_toml(const GameTables &t, const TableNames &names)
{
    std::vector<Line> treasures, piles, finds;

    for (const Treasure &r : t.treasures) {
        std::vector<int> all = r.common;

        all.insert(all.end(), r.rare.begin(), r.rare.end());
        treasures.push_back({std::to_string(r.more_than) + ", " + number_list(r.common) + ", " + number_list(r.rare),
                             names_of(all, names.item_name)});
    }
    for (const std::vector<int> &r : t.stone_piles) {
        piles.push_back({number_list(r.data(), r.data() + r.size()), names_of(r, names.item_name)});
    }
    for (const CrystalFind &r : t.crystal_finds) {
        finds.push_back({std::to_string(r.once_in) + ", " + std::to_string(r.base_over) + ", " + number_list(r.items),
                         names_of(r.items, names.item_name)});
    }
    return rows("what an evil creature may carry besides its gear: a row for those with more experience than its first "
                "number\n"
                "# (the first row that fits counts), then what four in five of the finds are and what the others are; "
                "an\n"
                "# item that stands there twice is found twice as often",
                "treasures", treasures) +
           rows("what the stone piles hide: a row for each level, from 0", "stone_piles", piles) +
           rows("what a crystal's creature may carry: once in so many, when its base is over a number, one of these",
                "crystal_finds", finds);
}

std::string gear_toml(const GameTables &t, const TableNames &names)
{
    std::vector<Line> armor, weapons;

    for (const ArmorTier &r : t.armor) {
        armor.push_back({std::to_string(r.agility_and_strength) + ", " + number_list(r.piece, r.piece + ARMOR_PIECES),
                         names_of({r.piece[0]}, names.item_name)});
    }
    for (const WeaponTier &r : t.weapons) {
        weapons.push_back({skill_name(r.skill) + ", " + std::to_string(r.least_skill) + ", " +
                                   std::to_string(r.agility) + ", " + std::to_string(r.strength) + ", " +
                                   std::to_string(r.weapon),
                           names_of({r.weapon}, names.item_name)});
    }
    return rows("what a crystal's creature wears: the first row whose number its agility and its strength both reach;\n"
                "# then head, body, arms, legs, feet and cloak",
                "armor", armor) +
           rows("and what it wields: the first row whose skill, agility and strength it reaches", "weapons", weapons);
}

std::string rare_weapons_toml(const GameTables &t, const TableNames &names)
{
    std::vector<Line> lines;

    for (const RareWeapon &r : t.rare_weapons) {
        lines.push_back({std::to_string(r.plain) + ", " + number_list(r.rare, r.rare + RARE_SETS),
                         names_of({r.plain}, names.item_name)});
    }
    return rows("an evil creature's weapon is now and then a rare one: the plain weapon, then Gorn's, Kwai's, the "
                "Purple One's\n"
                "# and Skua's",
                "rare_weapons", lines);
}

std::string special_armor_toml(const GameTables &t, const TableNames &names)
{
    std::vector<Line> lines;

    for (const SpecialArmor &r : t.special_armor) {
        lines.push_back({std::to_string(r.item) + ", " + toml_quote(r.sprite), names_of({r.item}, names.item_name)});
    }
    return rows(
            "the armour a treasure chest always gives as a special piece (Godly, of the Lion, ...), and what it looks "
            "like then",
            "special_armor", lines);
}

std::string labyrinth_toml(const GameTables &t, const TableNames &names)
{
    std::vector<Line> lines;

    for (const LabyrinthPart &r : t.labyrinth) {
        lines.push_back({std::to_string(r.x) + ", " + std::to_string(r.y) + ", " + std::to_string(r.keeper),
                         names_of({r.keeper}, names.npc_name)});
    }
    return rows("the parts of the Labyrinth in their order: where each begins (x, y), and who guards the way out (0: "
                "nobody)",
                "parts", lines);
}

std::string soulstone_toml(const GameTables &t, const TableNames &names)
{
    std::vector<Line> lines;
    std::string skills;

    for (const SoulstoneChange &r : t.soulstone_changes) {
        lines.push_back({std::to_string(r.held) + ", " + std::to_string(r.made) + ", " + std::to_string(r.hitpoints) +
                                 ", " + std::to_string(r.mana),
                         names_of({r.held, r.made}, names.item_name)});
    }
    for (int skill : t.soulstone_skills) {
        skills += (skills.empty() ? "" : ", ") + skill_name(skill);
    }
    return rows("what a soulstone makes of a thing, using both up: the thing, what it becomes, and how many hitpoints "
                "and\n"
                "# how much mana that gives more than usual",
                "changes", lines) +
           "# the skills it can raise in a weapon or armour, each as likely\nskills = [" + skills + "]\n";
}

} // namespace

std::map<std::string, std::string> table_files(const GameTables &t, const TableNames &names)
{
    return {{"treasures", treasures_toml(t, names)},       {"gear", gear_toml(t, names)},
            {"rare-weapons", rare_weapons_toml(t, names)}, {"special-armor", special_armor_toml(t, names)},
            {"labyrinth", labyrinth_toml(t, names)},       {"soulstone", soulstone_toml(t, names)}};
}

bool read_table_file(const std::string &name, const TomlTable &t, const TableNames &names, GameTables &out,
                     std::string &err)
{
    Reader r{names, ""};
    bool ok = true;

    for (const auto &[key, v] : t) {
        if (name == "treasures" && key == "treasures") {
            ok = r.list("treasures", v, out.treasures) && best_first(out.treasures, r.why);
        } else if (name == "treasures" && key == "stone_piles") {
            ok = r.list("stone_piles", v, out.stone_piles);
        } else if (name == "treasures" && key == "crystal_finds") {
            ok = r.list("crystal_finds", v, out.crystal_finds);
        } else if (name == "gear" && key == "armor") {
            ok = r.list("armor", v, out.armor);
        } else if (name == "gear" && key == "weapons") {
            ok = r.list("weapons", v, out.weapons);
        } else if (name == "rare-weapons" && key == "rare_weapons") {
            ok = r.list("rare_weapons", v, out.rare_weapons);
        } else if (name == "special-armor" && key == "special_armor") {
            ok = r.list("special_armor", v, out.special_armor);
        } else if (name == "labyrinth" && key == "parts") {
            ok = r.list("parts", v, out.labyrinth);
        } else if (name == "soulstone" && key == "changes") {
            ok = r.list("changes", v, out.soulstone_changes);
        } else if (name == "soulstone" && key == "skills") {
            ok = r.skills(v, out.soulstone_skills);
        } else {
            ok = r.wrong("not a table this file has: " + key);
        }
        if (!ok) {
            err = r.why;
            return false;
        }
    }
    if (!table_files({}, {}).contains(name)) {
        err = "not a file of tables: treasures, gear, rare-weapons, special-armor, labyrinth, soulstone";
        return false;
    }
    return true;
}
