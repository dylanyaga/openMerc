/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "figure/figure_text.h"

#include <algorithm>

#include "figure/check.h"
#include "figure/text_format.h"

namespace {

/* a person's and a spider's */
std::vector<const PoseValue *> all_pose_values()
{
    std::vector<const PoseValue *> out;

    for (const PoseValue &v : POSE_VALUES) {
        out.push_back(&v);
    }
    for (const PoseValue &v : SPIDER_POSE_VALUES) {
        out.push_back(&v);
    }
    return out;
}

/* the values any of the poses has */
std::vector<const PoseValue *> used_values(const PoseSet &s)
{
    std::vector<const PoseValue *> out;

    for (const PoseValue *value : all_pose_values()) {
        const PoseValue &v = *value;

        const auto set = [&v](const Pose &p) {
            return p.*v.value != 0;
        };
        bool used = set(s.stand) || std::ranges::any_of(s.walk, set);

        for (const auto &a : s.actions) {
            used = used || std::ranges::any_of(a, set);
        }
        if (used) {
            out.push_back(&v);
        }
    }
    return out;
}

std::string pose_row(const Pose &p, const std::vector<const PoseValue *> &values)
{
    std::string text = "[";

    for (const PoseValue *v : values) {
        text += (v == values.front() ? "" : ", ") + tenths(p.*v->value);
    }
    return text + "]";
}

Pose read_pose(Check &check, const TomlValue &row, const std::vector<const PoseValue *> &values,
               const std::string &what)
{
    const Values &v = check.list(row, values.size(), values.size(), what);
    Pose p;

    for (size_t i = 0; check.good() && i < values.size(); i++) {
        p.*values[i]->value = check.number(v[i], values[i]->least, values[i]->most, what + ", " + values[i]->name);
    }
    return p;
}

/* which value each number of a pose is */
std::vector<const PoseValue *> read_values(Check &check, const TomlTable &table)
{
    const std::vector<const PoseValue *> known = all_pose_values();
    const TomlValue *const names = toml_find(table, "values");
    std::vector<const PoseValue *> out;

    if (!names) {
        return out;
    }
    for (const TomlValue &n : check.list(*names, 0, known.size(), "values")) {
        const auto v = std::ranges::find_if(known, [&n](const PoseValue *p) { return n.string == p->name; });

        if (v == known.end()) {
            check.wrong("values: unknown value: " + n.string);
            break;
        }
        out.push_back(*v);
    }
    return out;
}

} // namespace

std::string poses_toml(const PoseSet &s)
{
    const std::vector<const PoseValue *> values = used_values(s);
    std::string text = "name = " + toml_quote(s.name) +
                       "\n\n# what the numbers of a pose are; angles in tenths of a degree, " +
                       "forward and rise in tenths of a pixel\nvalues = [";
    const auto poses = [&](const char *key, const auto &list) {
        text += std::string(key) + " = [\n";
        for (const Pose &p : list) {
            text += "  " + pose_row(p, values) + ",\n";
        }
        text += "]\n";
    };

    for (const PoseValue *v : values) {
        text += (v == values.front() ? "" : ", ") + toml_quote(v->name);
    }
    text += "]\n\n# how far the pictures of a turn are on their way to the next facing\nturn = [";
    for (const double &t : s.turn) {
        text += (&t == &s.turn.front() ? "" : ", ") + tenths(t);
    }
    text += "]\n\nstand = " + pose_row(s.stand, values) + "\n";
    poses("walk", s.walk);
    for (int a = 0; a < ACTIONS; a++) {
        poses(ACTION_NAMES[a], s.actions[(size_t)a]);
    }
    return text;
}

bool poses_from_toml(const std::string &text, PoseSet &out, std::string &err)
{
    TomlTable table;

    if (!toml_parse(text, table, err)) {
        return false;
    }
    Check check(err);
    const std::vector<const PoseValue *> values = read_values(check, table);

    if (!check.good()) {
        return false;
    }
    const TomlValue *stand = toml_find(table, "stand");

    if (!stand) {
        check.wrong("the pose for standing is missing");
        return false;
    }
    PoseSet s = PoseSet::still(read_pose(check, *stand, values, "stand"));
    const auto read_poses = [&](const std::string &key, const TomlValue &value, auto &list) {
        const Values &rows = check.list(value, list.size(), list.size(), key);

        for (size_t i = 0; check.good() && i < list.size(); i++) {
            list[i] = read_pose(check, rows[i], values, key + " " + std::to_string(i + 1));
        }
    };

    for (const auto &[key, value] : table) {
        const auto action = std::ranges::find(ACTION_NAMES, key);

        if (key == "name") {
            s.name = check.text(value, key);
        } else if (key == "turn") {
            const Values &t = check.list(value, TURN_FRAMES, TURN_FRAMES, key);

            for (size_t i = 0; check.good() && i < s.turn.size(); i++) {
                s.turn[i] = check.number(t[i], 0, 45, key);
            }
        } else if (key == "walk") {
            read_poses(key, value, s.walk);
        } else if (action != std::end(ACTION_NAMES)) {
            read_poses(key, value, s.actions[(size_t)(action - std::begin(ACTION_NAMES))]);
        } else if (key != "values" && key != "stand") {
            check.wrong("unknown setting: " + key);
        }
    }
    if (check.good()) {
        out = s;
    }
    return check.good();
}
