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

#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <algorithm>

#include "Common/toml.h"
#include "figure/worn.h"

namespace fs = std::filesystem;

namespace {

using Values = std::vector<TomlValue>;
using Type = TomlValue::Type;

std::string tenths(double v)
{
    return std::to_string(std::lround(v * 10));
}

/* what a reader found wrong; every check goes through it, so the first mistake is the one that is told */
class Check {
  public:
    explicit Check(std::string &to) : err(to)
    {
        err.clear();
    }
    bool good() const
    {
        return err.empty();
    }
    void wrong(const std::string &what)
    {
        if (good()) {
            err = what;
        }
    }
    /* a number from least to most, which the file gives in this many parts of one */
    double number(const TomlValue &v, double least, double most, const std::string &what, int parts = 10)
    {
        const double n = (double)v.integer / parts;

        if (v.type != Type::integer || n < least || n > most) {
            std::ostringstream range;

            range << what << " must be a number from " << least * parts << " to " << most * parts;
            wrong(range.str());
            return 0;
        }
        return n;
    }
    int whole(const TomlValue &v, int least, int most, const std::string &what)
    {
        return (int)number(v, least, most, what, 1);
    }
    /* a whole number up to `most`, as a value that can also lie between two while it is searched for */
    double count(const TomlValue &v, int most, const std::string &what)
    {
        return number(v, 0, most, what, 1);
    }
    std::string text(const TomlValue &v, const std::string &what)
    {
        if (v.type != Type::string || v.string.empty()) {
            wrong(what + " must be a text");
        }
        return v.string;
    }
    /* a list of `least` or more, up to `most`; else an empty one */
    const Values &list(const TomlValue &v, size_t least, size_t most, const std::string &what)
    {
        static const Values none;

        if (v.type != Type::array || v.array.size() < least || v.array.size() > most) {
            wrong(what + " must be a list of " + std::to_string(least) +
                  (most > least ? " to " + std::to_string(most) : ""));
            return none;
        }
        return v.array;
    }
    /* the word's place among `count` words */
    int word(const TomlValue &v, const char *const *words, int count, const std::string &what)
    {
        for (int i = 0; v.type == Type::string && i < count; i++) {
            if (v.string == words[i]) {
                return i;
            }
        }
        wrong(what + " is unknown: " + v.string);
        return 0;
    }

  private:
    std::string &err;
};

Material read_material(Check &check, const TomlValue &row)
{
    const Values &v = check.list(row, 8, 11, "a material");
    Material m;

    if (check.good()) {
        m.name = check.text(v[0], "a material's name");
        m.colour = {check.count(v[1], 255, m.name + ": red"), check.count(v[2], 255, m.name + ": green"),
                    check.count(v[3], 255, m.name + ": blue")};
        m.ambient = check.count(v[4], 200, m.name + ": ambient");
        m.diffuse = check.count(v[5], 200, m.name + ": diffuse");
        m.shine = check.count(v[6], 400, m.name + ": shine");
        m.sharpness = check.whole(v[7], 1, 100, m.name + ": sharpness");
        m.grain = v.size() > 8 ? check.count(v[8], 100, m.name + ": grain") : 0;
        if (v.size() == 10) {
            check.wrong(m.name + ": a pattern needs its strength");
        } else if (v.size() == 11) {
            m.pattern = (Pattern)check.word(v[9], PATTERN_NAMES, PATTERNS, m.name + ": the pattern");
            m.marked = check.count(v[10], 100, m.name + ": the pattern's strength");
        }
    }
    return m;
}

size_t read_material_name(Check &check, const TomlValue &v, const std::vector<Material> &materials,
                          const std::string &what)
{
    const std::string material = check.text(v, what + ": the material");
    const auto found = std::ranges::find(materials, material, &Material::name);

    if (found == materials.end()) {
        check.wrong(what + ": there is no material " + material);
        return 0;
    }
    return (size_t)(found - materials.begin());
}

constexpr const char *PLATE = "plate";     /* the word for a part that lies on one side only */
constexpr const char *EDGE = "edge";       /* and for one that is a weapon's edge */
constexpr const char *POINTED = "pointed"; /* after "open": its lower edge runs down to a point */

Part read_part(Check &check, const TomlValue &row, const std::vector<Material> &materials)
{
    constexpr size_t FIXED = 7; /* before the rings, or before words: how it hangs, or what else it is */
    const Values &v = check.list(row, FIXED + 2, FIXED + 2 + MOST_RINGS, "a part");
    Part p;

    if (!check.good()) {
        return p;
    }
    p.name = check.text(v[0], "a part's name");
    p.bone = (Bone)check.word(v[1], BONE_NAMES, BONES, p.name + ": the bone");
    p.side = (Side)check.word(v[2], SIDE_NAMES, SIDES, p.name + ": the side");
    if (is_paired(p.bone) && p.side == Side::Middle) {
        check.wrong(p.name + ": he has two of this bone, so its side can't be the middle");
    }
    p.material = read_material_name(check, v[3], materials, p.name);
    p.square = check.count(v[4], 100, p.name + ": how square it is");
    const Values &round = check.list(v[5], 2, 2, p.name + ": its round ends");
    const Values &shift = check.list(v[6], 2, 2, p.name + ": its shift");

    if (!check.good()) {
        return p;
    }
    p.round_start = check.number(round[0], 0, LONGEST, p.name + ": its round start");
    p.round_end = check.number(round[1], 0, LONGEST, p.name + ": its round end");
    p.shift_front = check.number(shift[0], -LONGEST, LONGEST, p.name + ": its shift to the front");
    p.shift_out = check.number(shift[1], -LONGEST, LONGEST, p.name + ": its shift outwards");
    size_t first = FIXED;

    if (v[FIXED].type == Type::string) {
        first++;
        p.plate = v[FIXED].string == PLATE;
        p.edge = v[FIXED].string == EDGE;
        p.hang =
                p.plate || p.edge ? Hang::No : (Hang)check.word(v[FIXED], HANG_NAMES, HANGS, p.name + ": how it hangs");
        if (p.hang != Hang::No && (p.bone != Bone::Hips || p.side != Side::Middle)) {
            check.wrong(p.name + ": only a part on the middle of the hips can hang");
        }
        if (p.edge && p.bone != Bone::Weapon) {
            check.wrong(p.name + ": only a weapon has an edge");
        }
    }
    if (p.hang == Hang::Open && v[first].type == Type::string) {
        check.word(v[first], &POINTED, 1, p.name + ": how its lower edge is");
        p.pointed = true;
        first++;
    }
    if (v.size() < first + 2 || v.size() > first + MOST_RINGS) {
        check.wrong(p.name + " needs 2 to " + std::to_string(MOST_RINGS) + " rings");
    }
    for (size_t i = first; i < v.size(); i++) {
        const std::string what = p.name + ": ring " + std::to_string(i - first + 1);
        const Values &r = check.list(v[i], 4, 4, what);

        if (!check.good()) {
            return p;
        }
        const Ring ring = {(double)check.whole(r[0], -1000, 1000, what + ", its place"),
                           check.number(r[1], 0, LONGEST, what + ", its width"),
                           check.number(r[2], -LONGEST, LONGEST, what + ", its front"),
                           check.number(r[3], -LONGEST, LONGEST, what + ", its back")};

        if (!p.rings.empty() && ring.at <= p.rings.back().at) {
            check.wrong(what + " must lie beyond the one before it");
        }
        if (ring.fore + ring.back < 0) {
            check.wrong(what + ": its front is behind its back");
        }
        p.rings.push_back(ring);
    }
    return p;
}

/* one thing he wears, with its parts */
void read_worn(Check &check, const TomlValue &row, Figure &f)
{
    const Values &v = check.list(row, 5, 6, "something worn");

    if (!check.good()) {
        return;
    }
    Worn w;

    w.name = check.text(v[1], "the name of something worn");
    w.place = (Place)check.word(v[0], PLACE_NAMES, PLACES, w.name + ": the place");
    if (w.place == Place::Body) {
        check.wrong(w.name + ": nothing can be worn at the place " + v[0].string);
    } else if (is_emblem(w.place)) {
        check.wrong(w.name + ": the place " + v[0].string + " is for an emblem");
    } else if (worn_at(f, w.place)) {
        check.wrong(w.name + ": the place " + v[0].string + " is taken");
    }
    for (const TomlValue &c : check.list(v[2], 0, MOST_PARTS, w.name + ": what it covers")) {
        const Values &names = check.list(c, 2, MOST_PARTS, w.name + ": a material and the parts that get it");

        for (size_t i = 1; i < names.size(); i++) {
            w.covers.push_back({check.text(names[i], w.name + ": a part it covers"),
                                read_material_name(check, names[0], f.materials, w.name)});
        }
    }
    for (const TomlValue &h : check.list(v[3], 0, MOST_PARTS, w.name + ": what it hides")) {
        w.hides.push_back(check.text(h, w.name + ": a part it hides"));
    }
    for (const TomlValue &p : check.list(v[4], 0, MOST_PARTS, w.name + ": its parts")) {
        f.parts.push_back(read_part(check, p, f.materials));
        f.parts.back().place = w.place;
    }
    if (v.size() > 5) {
        w.torn = check.count(v[5], 100, w.name + ": how torn it is");
    }
    f.worn.push_back(w);
}

void read_emblem(Check &check, const TomlValue &row, Figure &f)
{
    const Values &v = check.list(row, 7, 7, "an emblem");

    if (!check.good()) {
        return;
    }
    Worn w;
    Drawing &d = w.drawing;

    w.name = check.text(v[1], "an emblem's name");
    w.place = (Place)check.word(v[0], PLACE_NAMES, PLACES, w.name + ": the place");
    if (!is_emblem(w.place) || worn_at(f, w.place)) {
        check.wrong(w.name + ": there can't be an emblem " + v[0].string);
    }
    d.wide = check.number(v[2], 1, LONGEST, w.name + ": its width");
    d.up = check.number(v[3], -LONGEST, LONGEST, w.name + ": how far up it is");
    d.aside = check.number(v[4], -LONGEST, LONGEST, w.name + ": how far aside it is");
    for (const TomlValue &m : check.list(v[5], 1, 9, w.name + ": its materials")) {
        d.materials.push_back(read_material_name(check, m, f.materials, w.name));
    }
    for (const TomlValue &r : check.list(v[6], 1, MOST_CELLS, w.name + ": its picture")) {
        const std::string cells = check.text(r, w.name + ": a row of its picture");
        const auto known = [&d](char c) {
            return c == '.' || (c >= '1' && c < '1' + (int)d.materials.size());
        };

        if (cells.size() > (size_t)MOST_CELLS || (!d.rows.empty() && cells.size() != d.rows.front().size())) {
            check.wrong(w.name + ": the rows of its picture must be as long as each other, and up to " +
                        std::to_string(MOST_CELLS));
        }
        if (!std::ranges::all_of(cells, known)) {
            check.wrong(w.name + ": its picture is made of dots and the numbers of its materials: " + cells);
        }
        d.rows.push_back(cells);
    }
    f.worn.push_back(w);
}

void read_slider(Check &check, const TomlValue &row, ShapeValues &shape)
{
    const Values &v = check.list(row, 2, 2, "a slider's name and percent");

    if (!check.good()) {
        return;
    }
    const auto slider =
            std::ranges::find_if(SHAPE_SLIDERS, [&](const ShapeSlider &s) { return v[0].string == s.name; });

    if (slider == std::end(SHAPE_SLIDERS)) {
        check.wrong("shape: there is no slider " + v[0].string);
        return;
    }
    shape[(size_t)(slider - std::begin(SHAPE_SLIDERS))] =
            check.number(v[1], slider->least, slider->most, "shape: " + v[0].string, 1);
}

template <class It> std::string measures(const Figure &f, It from, It to)
{
    std::string text;

    for (; from != to; from++) {
        text += std::string(from->name) + " = " + tenths(f.body.*from->value) + "\n";
    }
    return text;
}

std::string part_row(const Part &p, const std::vector<Material> &materials, const std::string &indent)
{
    std::string text = indent + "[" + toml_quote(p.name) + ", " + toml_quote(BONE_NAMES[(int)p.bone]) + ", " +
                       toml_quote(SIDE_NAMES[(int)p.side]) + ", " + toml_quote(materials[p.material].name) + ", " +
                       std::to_string(std::lround(p.square)) + ", [" + tenths(p.round_start) + ", " +
                       tenths(p.round_end) + "], [" + tenths(p.shift_front) + ", " + tenths(p.shift_out) + "]";

    if (p.hang != Hang::No) {
        text += ", " + toml_quote(HANG_NAMES[(int)p.hang]) + (p.pointed ? ", " + toml_quote(POINTED) : "");
    } else if (p.plate) {
        text += ", " + toml_quote(PLATE);
    } else if (p.edge) {
        text += ", " + toml_quote(EDGE);
    }
    for (const Ring &r : p.rings) {
        text += (&r == &p.rings.front() ? ",\n" + indent + "  [" : ", [") + std::to_string(std::lround(r.at)) + ", " +
                tenths(r.wide) + ", " + tenths(r.fore) + ", " + tenths(r.back) + "]";
    }
    return text + "],\n";
}

std::string worn_row(const Worn &w, const Figure &f)
{
    std::string text = "  [" + toml_quote(PLACE_NAMES[(int)w.place]) + ", " + toml_quote(w.name) + ", [";

    for (size_t i = 0; i < w.covers.size(); i++) {
        const bool same = i > 0 && w.covers[i].material == w.covers[i - 1].material;

        text += (same    ? ""
                 : i > 0 ? "], [" + toml_quote(f.materials[w.covers[i].material].name)
                         : "[" + toml_quote(f.materials[w.covers[i].material].name)) +
                (", " + toml_quote(w.covers[i].part));
    }
    text += std::string(w.covers.empty() ? "" : "]") + "], [";
    for (size_t i = 0; i < w.hides.size(); i++) {
        text += (i ? ", " : "") + toml_quote(w.hides[i]);
    }
    text += "], [\n";
    for (const Part &p : f.parts) {
        if (p.place == w.place) {
            text += part_row(p, f.materials, "    ");
        }
    }
    return text + "  ]" + (std::lround(w.torn) ? ", " + std::to_string(std::lround(w.torn)) : "") + "],\n";
}

std::string emblem_row(const Worn &w, const std::vector<Material> &materials)
{
    const Drawing &d = w.drawing;
    std::string text = "  [" + toml_quote(PLACE_NAMES[(int)w.place]) + ", " + toml_quote(w.name) + ", " +
                       tenths(d.wide) + ", " + tenths(d.up) + ", " + tenths(d.aside) + ", [";

    for (size_t i = 0; i < d.materials.size(); i++) {
        text += (i ? ", " : "") + toml_quote(materials[d.materials[i]].name);
    }
    text += "], [\n";
    for (const std::string &r : d.rows) {
        text += "    " + toml_quote(r) + ",\n";
    }
    return text + "  ]],\n";
}

/* the parts of his body, and what he wears */
std::string parts_and_worn(const Figure &f, bool body)
{
    std::string text =
            "\n# A part: name, bone, side, material, how square it is (0 to 100), how far its two ends bulge\n"
            "# out, how far it is off the bone (to the front, outwards); \"closed\", \"open\" or \"flap\" if it\n"
            "# is hanging cloth, after \"open\" also \"pointed\" if its lower edge runs down to a point, \"plate\"\n"
            "# if it lies on one side only, \"edge\" if it is the blade of a weapon that faces his opponent; then\n"
            "# its rings: the place on the bone in percent, its width to either side, to the front and to the\n"
            "# back. All but the percents in tenths of a pixel.\n";
    if (body) {
        text += "# These are his body's, with nothing on.\nparts = [\n";
        for (const Part &p : f.parts) {
            if (p.place == Place::Body) {
                text += part_row(p, f.materials, "  ");
            }
        }
        text += "]\n\n";
    }
    text += "# What he wears, one thing at each place: the place, its name, what it covers (a material, then\n"
            "# the parts of the body that get it), which parts it hides, its own parts, and how torn it is in\n"
            "# percent, if it is.\n"
            "worn = [\n";
    for (const Worn &w : f.worn) {
        text += is_emblem(w.place) ? "" : worn_row(w, f);
    }
    text += "]\n";
    return text;
}

std::string emblems(const Figure &f)
{
    std::string text =
            "\n# Pictures on what he wears there, or on his skin: the place, its name, how wide it is, how far up "
            "and\n"
            "# aside from its usual spot, all in tenths of a pixel; its materials; and the picture, where 1 is "
            "the\n"
            "# first of the materials, 2 the second, and a dot is nothing.\n"
            "emblems = [\n";
    for (const Worn &w : f.worn) {
        text += is_emblem(w.place) ? emblem_row(w, f.materials) : "";
    }
    text += "]\n";
    return text;
}

/* what a figure and a look have in common */
std::string looks(const Figure &f, bool body)
{
    std::string text;

    if (f.shape != AS_HE_IS) {
        text += "\n# the sliders of his shape that are not at 100 percent\nshape = [";
        for (size_t i = 0, said = 0; i < f.shape.size(); i++) {
            if (f.shape[i] != 100) {
                text += (said++ ? ", [" : "[") + toml_quote(SHAPE_SLIDERS[i].name) + ", " +
                        std::to_string(std::lround(f.shape[i])) + "]";
            }
        }
        text += "]\n";
    }
    text += "\n# name; red, green, blue; the light it takes, in percent: ambient, diffuse, shine; how sharp the shine "
            "is\n"
            "materials = [\n";
    for (const Material &m : f.materials) {
        text += "  [" + toml_quote(m.name);
        for (const double n : {m.colour.r, m.colour.g, m.colour.b, m.ambient, m.diffuse, m.shine, m.sharpness}) {
            text += ", " + std::to_string(std::lround(n));
        }
        if (m.grain || m.pattern != Pattern::Plain) {
            text += ", " + std::to_string(std::lround(m.grain));
        }
        if (m.pattern != Pattern::Plain) {
            text += ", " + toml_quote(PATTERN_NAMES[(size_t)m.pattern]) + ", " + std::to_string(std::lround(m.marked));
        }
        text += "],\n";
    }
    text += "]\n";

    const auto pictures = std::ranges::count_if(f.worn, [](const Worn &w) { return is_emblem(w.place); });

    if (body || pictures < std::ssize(f.worn)) {
        text += parts_and_worn(f, body);
    }
    return pictures ? text + emblems(f) : text;
}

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

bool read_file(const std::string &path, std::string &text, std::string &err)
{
    std::ifstream in(path, std::ios::binary);
    std::ostringstream all;

    if (!in || !(all << in.rdbuf())) {
        err = path + ": can't be read";
        return false;
    }
    text = all.str();
    return true;
}

/* how he hangs in chains, if there is a file that says it */
bool add_chains(const fs::path &folder, PoseSet &poses, std::string &err)
{
    const std::string path = (folder / (std::string(IN_CHAINS) + ".toml")).string();
    std::error_code ec;
    std::string text;
    PoseSet chained;

    if (!fs::exists(path, ec)) {
        return true;
    }
    if (!read_file(path, text, err)) {
        return false;
    }
    if (!poses_from_toml(text, chained, err)) {
        err = path + ": " + err;
        return false;
    }
    poses.in_chains = chained.stand;
    poses.in_chains->in_irons = true;
    return true;
}

} // namespace

std::string figure_toml(const Figure &f)
{
    std::string text = "name = " + toml_quote(f.name) + "\n";

    if (f.kind != BodyKind::Person) {
        text += "kind = " + toml_quote(KIND_NAMES[(int)f.kind]) + "\n";
    }
    text += "poses = " + toml_quote(f.poses) + "\n\n";
    if (f.kind == BodyKind::Spider) {
        text += "# the body, in tenths of a pixel; the legs' angles, from straight ahead, in tenths of a degree\n";
        for (const SpiderMeasure &m : SPIDER_MEASURES) {
            text += std::string(m.name) + " = " + tenths(f.spider.*m.value) + "\n";
        }
    } else {
        text += "# the body, in tenths of a pixel\n" + measures(f, std::begin(BODY_MEASURES), std::end(BODY_MEASURES));
    }
    return text + looks(f, true);
}

std::string look_toml(const Figure &f)
{
    const bool armed = std::ranges::any_of(f.worn, [](const Worn &w) { return w.place == Place::Weapon; });

    return "name = " + toml_quote(f.name) + "\n" +
           (f.kind == BodyKind::Person ? "" : "kind = " + toml_quote(KIND_NAMES[(int)f.kind]) + "\n") +
           (armed ? "\n# how long the weapon is, in tenths of a pixel\nweapon = " + tenths(f.body.weapon) + "\n" : "") +
           looks(f, false);
}

bool look_from_toml(const std::string &text, Figure &out, std::string &err)
{
    TomlTable table;

    if (!toml_parse(text, table, err)) {
        return false;
    }
    Check check(err);
    Figure f;
    const TomlValue *parts = nullptr, *worn = nullptr,
                    *emblems = nullptr; /* they name materials, which may come later */

    for (const auto &[key, value] : table) {
        const auto measure =
                std::ranges::find_if(BODY_MEASURES, [&k = key](const BodyMeasure &m) { return k == m.name; });

        const auto spider =
                std::ranges::find_if(SPIDER_MEASURES, [&k = key](const SpiderMeasure &m) { return k == m.name; });

        if (key == "name") {
            f.name = check.text(value, key);
        } else if (key == "poses") {
            f.poses = check.text(value, key);
        } else if (key == "materials") {
            for (const TomlValue &row : check.list(value, 0, MOST_PARTS, key)) {
                f.materials.push_back(read_material(check, row));
            }
        } else if (key == "shape") {
            for (const TomlValue &row : check.list(value, 0, SHAPES, key)) {
                read_slider(check, row, f.shape);
            }
        } else if (key == "parts") {
            parts = &value;
        } else if (key == "worn") {
            worn = &value;
        } else if (key == "emblems") {
            emblems = &value;
        } else if (key == "kind") {
            f.kind = (BodyKind)check.word(value, KIND_NAMES, KINDS, key);
        } else if (spider != std::end(SPIDER_MEASURES)) {
            f.spider.*spider->value = check.number(value, 0, spider->most, key);
        } else if (measure != std::end(BODY_MEASURES)) {
            f.body.*measure->value = check.number(value, 0, LONGEST, key);
        } else {
            check.wrong("unknown: " + key);
        }
    }
    if (parts) {
        for (const TomlValue &row : check.list(*parts, 0, MOST_PARTS, "parts")) {
            f.parts.push_back(read_part(check, row, f.materials));
        }
    }
    if (worn) {
        for (const TomlValue &row : check.list(*worn, 0, PLACES - 1, "worn")) {
            read_worn(check, row, f);
        }
    }
    if (emblems) {
        for (const TomlValue &row : check.list(*emblems, 0, PLACES - 1, "emblems")) {
            read_emblem(check, row, f);
        }
    }
    for (const Part &part : f.parts) {
        if (!has_bone(f.kind, part.bone)) {
            check.wrong(part.name + ": a " + KIND_NAMES[(int)f.kind] + " has no " + BONE_NAMES[(int)part.bone]);
        }
    }
    if (f.name.empty()) {
        check.wrong("it needs a name");
    }
    if (check.good()) {
        std::ranges::sort(f.worn, {}, &Worn::place);
        out = f;
    }
    return check.good();
}

bool figure_from_toml(const std::string &text, Figure &out, std::string &err)
{
    Figure f;

    if (!look_from_toml(text, f, err)) {
        return false;
    }
    if (f.poses.empty()) {
        err = "a figure needs its poses";
        return false;
    }
    out = f;
    return true;
}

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
    std::vector<const PoseValue *> values;

    if (const TomlValue *names = toml_find(table, "values")) {
        const std::vector<const PoseValue *> known = all_pose_values();

        for (const TomlValue &n : check.list(*names, 0, known.size(), "values")) {
            const auto v = std::ranges::find_if(known, [&n](const PoseValue *p) { return n.string == p->name; });

            if (v == known.end()) {
                check.wrong("values: unknown: " + n.string);
                return false;
            }
            values.push_back(*v);
        }
    }
    const TomlValue *stand = toml_find(table, "stand");

    if (!stand) {
        check.wrong("there is no pose for standing");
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
            check.wrong("unknown: " + key);
        }
    }
    if (check.good()) {
        out = s;
    }
    return check.good();
}

std::string poses_path(const std::string &figure_path, const Figure &figure)
{
    return (fs::path(figure_path).parent_path() / "poses" / (figure.poses + ".toml")).string();
}

bool load_figure(const std::string &path, Figure &figure, PoseSet &poses, std::string &err)
{
    std::string text;

    if (!read_file(path, text, err)) {
        return false;
    }
    if (!figure_from_toml(text, figure, err)) {
        err = path + ": " + err;
        return false;
    }
    const std::string of_poses = poses_path(path, figure);

    if (!read_file(of_poses, text, err)) {
        return false;
    }
    if (!poses_from_toml(text, poses, err)) {
        err = of_poses + ": " + err;
        return false;
    }
    return figure.kind == BodyKind::Spider || add_chains(fs::path(of_poses).parent_path(), poses, err);
}

bool load_look(const std::string &path, Figure &look, std::string &err)
{
    std::string text;

    if (!read_file(path, text, err)) {
        return false;
    }
    if (!look_from_toml(text, look, err)) {
        err = path + ": " + err;
        return false;
    }
    return true;
}

bool save_text(const std::string &text, const std::string &path, std::string &err)
{
    /* beside it first: a full disk must not cost the file that was there */
    const std::string made = path + ".tmp";
    std::error_code ec;
    std::ofstream file(made, std::ios::binary);

    file << text;
    file.close();
    if (file) {
        fs::rename(made, path, ec);
    }
    if (!file || ec) {
        err = path + ": can't be written";
        fs::remove(made, ec);
        return false;
    }
    return true;
}
