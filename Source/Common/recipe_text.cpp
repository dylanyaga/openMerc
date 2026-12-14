/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "Common/recipe_text.h"

#include <algorithm>

const char *const SOULSTONE_FILE = "soulstone";

const RecipeBook::Row *RecipeBook::find(int base, int ingredient) const
{
    for (const Row &r : rows) {
        if (r.base == base && r.ingredient == ingredient) {
            return &r;
        }
    }
    return nullptr;
}

std::vector<Recipes::Named> Recipes::books()
{
    return {{"potion", &potion}, {"ring", &ring}, {"polish", &polish}, {"amulet", &amulet}};
}

std::string book_toml(const char *name, const RecipeBook &b, const RecipeTemplates &temps)
{
    std::string t = std::string("# recipes: ") + name +
                    "; rows [base, ingredient, result] or, refused, [base, ingredient, \"what the user is told\"]\n"
                    "# (item template numbers; ingredient 0 = nothing in the hand; miss = told when no row fits)\n";
    std::string mixes, refusals;

    if (!b.miss.empty()) {
        t += "miss = " + toml_quote((const unsigned char *)b.miss.data(), b.miss.size()) + "\n";
    }
    if (b.font) {
        t += "font = " + std::to_string(b.font) + "\n";
    }
    for (const RecipeBook::Row &r : b.rows) {
        std::string pair = "  [" + std::to_string(r.base) + ", " + std::to_string(r.ingredient) + ", ";
        std::string who = temps.name(r.base) + (r.ingredient ? " + " + temps.name(r.ingredient) : "");

        if (r.refusal.empty()) {
            mixes += pair + std::to_string(r.result) + "], # " + who + " -> " + temps.name(r.result) + "\n";
        } else {
            refusals +=
                    pair + toml_quote((const unsigned char *)r.refusal.data(), r.refusal.size()) + "], # " + who + "\n";
        }
    }
    if (!mixes.empty()) {
        t += "mixes = [\n" + mixes + "]\n";
    }
    if (!refusals.empty()) {
        t += "refusals = [\n" + refusals + "]\n";
    }
    return t;
}

std::string soulstone_toml(const std::set<int> &equipment, const RecipeTemplates &temps)
{
    std::string t = "# what a soulstone puts its power into (item template numbers)\nequipment = [\n";

    for (int n : equipment) {
        t += "  " + std::to_string(n) + ", # " + temps.name(n) + "\n";
    }
    return t + "]\n";
}

/* a template number in a recipe file: one of the templates being loaded */
static bool recipe_template(const TomlValue &v, bool zero_ok, const RecipeTemplates &temps, int &out, std::string &err)
{
    if (v.type != TomlValue::Type::integer || v.integer < 0 || v.integer >= temps.limit) {
        err = "expected an item template number";
        return false;
    }
    out = (int)v.integer;
    if (out == 0 && zero_ok) {
        return true;
    }
    if (!temps.used(out)) {
        err = "item template " + std::to_string(out) + " is not in use";
        return false;
    }
    return true;
}

bool book_from_toml(const TomlTable &t, RecipeBook &b, const RecipeTemplates &temps, std::string &err)
{
    for (const auto &kv : t) {
        const std::string &key = kv.first;
        const TomlValue &v = kv.second;

        if (key == "miss" && v.type == TomlValue::Type::string) {
            b.miss = v.string;
        } else if (key == "font" && v.type == TomlValue::Type::integer && v.integer >= 0 && v.integer < 256) {
            b.font = (int)v.integer;
        } else if ((key == "mixes" || key == "refusals") && v.type == TomlValue::Type::array) {
            bool refusal = key == "refusals";

            for (const TomlValue &row : v.array) {
                RecipeBook::Row r;

                if (row.type != TomlValue::Type::array || row.array.size() != 3) {
                    err = key + ": every row has three values";
                    return false;
                }
                if (!recipe_template(row.array[0], false, temps, r.base, err) ||
                    !recipe_template(row.array[1], true, temps, r.ingredient, err)) {
                    err = key + ": " + err;
                    return false;
                }
                if (refusal) {
                    if (row.array[2].type != TomlValue::Type::string || row.array[2].string.empty()) {
                        err = "refusals: the third value is what the user is told";
                        return false;
                    }
                    r.refusal = row.array[2].string;
                } else if (!recipe_template(row.array[2], false, temps, r.result, err)) {
                    err = "mixes: " + err;
                    return false;
                }
                if (b.find(r.base, r.ingredient)) {
                    err = key + ": " + std::to_string(r.base) + " + " + std::to_string(r.ingredient) +
                          " is there twice";
                    return false;
                }
                b.rows.push_back(r);
            }
        } else {
            err = "unknown key or wrong type: " + key + " (miss = text, font = number, mixes, refusals)";
            return false;
        }
    }
    std::sort(b.rows.begin(), b.rows.end(), [](const RecipeBook::Row &x, const RecipeBook::Row &y) {
        return x.base != y.base ? x.base < y.base : x.ingredient < y.ingredient;
    });
    return true;
}

bool soulstone_from_toml(const TomlTable &t, std::set<int> &equipment, const RecipeTemplates &temps, std::string &err)
{
    for (const auto &kv : t) {
        if (kv.first != "equipment" || kv.second.type != TomlValue::Type::array) {
            err = "unknown key or wrong type: " + kv.first + " (equipment = [template numbers])";
            return false;
        }
        for (const TomlValue &v : kv.second.array) {
            int n;

            if (!recipe_template(v, false, temps, n, err)) {
                err = "equipment: " + err;
                return false;
            }
            if (!equipment.insert(n).second) {
                err = "equipment: " + std::to_string(n) + " is there twice";
                return false;
            }
        }
    }
    return true;
}
