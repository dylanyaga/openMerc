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
#include "figure/worn.h"

namespace {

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
            check.wrong(m.name + ": a pattern needs a strength");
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

/* the words of a part, from `at` on: how it hangs, or what else it is; returns the place after them */
size_t read_words(Check &check, const Values &v, size_t at, Part &p)
{
    if (v[at].type != TomlValue::Type::string) {
        return at;
    }
    p.plate = v[at].string == PLATE;
    p.edge = v[at].string == EDGE;
    p.hang = p.plate || p.edge ? Hang::No : (Hang)check.word(v[at], HANG_NAMES, HANGS, p.name + ": how it hangs");
    if (p.hang != Hang::No && (p.bone != Bone::Hips || p.side != Side::Middle)) {
        check.wrong(p.name + ": only a part on the middle of the hips can hang");
    }
    if (p.edge && p.bone != Bone::Weapon) {
        check.wrong(p.name + ": only a weapon has an edge");
    }
    at++;
    if (p.hang == Hang::Open && v[at].type == TomlValue::Type::string) {
        check.word(v[at], &POINTED, 1, p.name + ": how its lower edge is");
        p.pointed = true;
        at++;
    }
    return at;
}

/* the next ring of a part */
void read_ring(Check &check, const TomlValue &row, Part &p)
{
    const std::string what = p.name + ": ring " + std::to_string(p.rings.size() + 1);
    const Values &r = check.list(row, 4, 4, what);

    if (!check.good()) {
        return;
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
        check.wrong(p.name + ": there are two of this bone, so its side cannot be the middle");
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
    const size_t first = read_words(check, v, FIXED, p);

    if (v.size() < first + 2 || v.size() > first + MOST_RINGS) {
        check.wrong(p.name + " needs 2 to " + std::to_string(MOST_RINGS) + " rings");
    }
    for (size_t i = first; check.good() && i < v.size(); i++) {
        read_ring(check, v[i], p);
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
    if (!is_emblem(w.place)) {
        check.wrong(w.name + ": an emblem cannot be at the place " + v[0].string);
    } else if (worn_at(f, w.place)) {
        check.wrong(w.name + ": the place " + v[0].string + " is taken");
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
            check.wrong(w.name + ": the rows of its picture must have the same length, at most " +
                        std::to_string(MOST_CELLS));
        }
        if (!std::ranges::all_of(cells, known)) {
            check.wrong(w.name + ": its picture can only contain dots and the numbers of its materials: " + cells);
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

/* a value of the file, but for the lists in read_rows() */
void read_value(Check &check, const std::string &key, const TomlValue &value, Figure &f)
{
    const auto measure = std::ranges::find_if(BODY_MEASURES, [&](const BodyMeasure &m) { return key == m.name; });
    const auto spider = std::ranges::find_if(SPIDER_MEASURES, [&](const SpiderMeasure &m) { return key == m.name; });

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
    } else if (key == "kind") {
        f.kind = (BodyKind)check.word(value, KIND_NAMES, KINDS, key);
    } else if (spider != std::end(SPIDER_MEASURES)) {
        f.spider.*spider->value = check.number(value, 0, spider->most, key);
    } else if (measure != std::end(BODY_MEASURES)) {
        f.body.*measure->value = check.number(value, 0, LONGEST, key);
    } else if (key != "parts" && key != "worn" && key != "emblems") {
        check.wrong("unknown setting: " + key);
    }
}

/* the lists whose rows name materials */
void read_rows(Check &check, const TomlTable &table, Figure &f)
{
    const auto rows = [&](const char *key, int most) -> const Values & {
        static const Values none;
        const TomlValue *const list = toml_find(table, key);

        return list ? check.list(*list, 0, (size_t)most, key) : none;
    };

    for (const TomlValue &row : rows("parts", MOST_PARTS)) {
        f.parts.push_back(read_part(check, row, f.materials));
    }
    for (const TomlValue &row : rows("worn", PLACES - 1)) {
        read_worn(check, row, f);
    }
    for (const TomlValue &row : rows("emblems", PLACES - 1)) {
        read_emblem(check, row, f);
    }
}

} // namespace

bool look_from_toml(const std::string &text, Figure &out, std::string &err)
{
    TomlTable table;

    if (!toml_parse(text, table, err)) {
        return false;
    }
    Check check(err);
    Figure f;

    for (const auto &[key, value] : table) {
        read_value(check, key, value, f);
    }
    read_rows(check, table, f); /* the materials may come after them in the file */
    for (const Part &part : f.parts) {
        if (!has_bone(f.kind, part.bone)) {
            check.wrong(part.name + ": a " + KIND_NAMES[(int)f.kind] + " has no " + BONE_NAMES[(int)part.bone]);
        }
    }
    if (f.name.empty()) {
        check.wrong("the name is missing");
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
        err = "the name of the poses is missing";
        return false;
    }
    out = f;
    return true;
}
