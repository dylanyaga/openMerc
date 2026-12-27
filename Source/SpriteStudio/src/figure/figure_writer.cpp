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

#include "Common/toml.h"
#include "figure/text_format.h"

namespace {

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

std::string emblems_text(const Figure &f)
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

/* the sliders; nothing if all are where they begin */
std::string shape_text(const ShapeValues &shape)
{
    if (shape == AS_HE_IS) {
        return "";
    }
    std::string text = "\n# the sliders of his shape that are not at 100 percent\nshape = [";

    for (size_t i = 0, said = 0; i < shape.size(); i++) {
        if (shape[i] != 100) {
            text += (said++ ? ", [" : "[") + toml_quote(SHAPE_SLIDERS[i].name) + ", " +
                    std::to_string(std::lround(shape[i])) + "]";
        }
    }
    return text + "]\n";
}

std::string materials_text(const std::vector<Material> &materials)
{
    std::string text =
            "\n# name; red, green, blue; the light it takes, in percent: ambient, diffuse, shine; how sharp the shine "
            "is\n"
            "materials = [\n";

    for (const Material &m : materials) {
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
    return text + "]\n";
}

/* what a figure and a look have in common */
std::string looks(const Figure &f, bool body)
{
    std::string text = shape_text(f.shape) + materials_text(f.materials);
    const auto pictures = std::ranges::count_if(f.worn, [](const Worn &w) { return is_emblem(w.place); });

    if (body || pictures < std::ssize(f.worn)) {
        text += parts_and_worn(f, body);
    }
    return pictures ? text + emblems_text(f) : text;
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
