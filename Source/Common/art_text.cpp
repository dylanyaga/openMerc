/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "Common/art_text.h"

#include <filesystem>
#include <fstream>
#include <sstream>

#include "Common/flags.h"
#include "Common/quote.h"

namespace {

const char *const KINDS[ART_KINDS] = {"object", "floor", "wall", "character"};
const char *const FORMS[ART_FORMS] = {"thing",
                                      "wall",
                                      "window",
                                      "arch",
                                      "door north-south",
                                      "door west-east",
                                      "no shadow",
                                      "fence north-south",
                                      "fence west-east",
                                      "fence north-west",
                                      "fence north-east",
                                      "fence south-west",
                                      "fence south-east"};

/* what a wall blocks, as the file says it; the index is the two flags, way 1 and sight 2 */
const char *const BLOCKS[] = {"nothing", "way", "sight", "way and sight"};

/* the word's place in the list, -1: it is not there */
int find_word(const char *const *words, int count, const TomlValue &v)
{
    for (int i = 0; v.type == TomlValue::Type::string && i < count; i++) {
        if (v.string == words[i]) {
            return i;
        }
    }
    return -1;
}

bool read_row(const std::vector<TomlValue> &v, Art &a)
{
    const int kind = v.size() >= 5 ? find_word(KINDS, ART_KINDS, v[1]) : -1;
    size_t next = 5;

    if (kind < 0 || v[2].integer <= 0 || v[2].integer > 0xFFFF || v[3].integer <= 0 || v[3].integer > 0xFFFF) {
        return false;
    }
    a.name = v[0].string;
    a.kind = (ArtKind)kind;
    a.first = (int)v[2].integer;
    a.count = (int)v[3].integer;
    a.status = (int)v[4].integer;
    if (a.kind == ArtKind::Wall) {
        const int blocks = next < v.size() ? find_word(BLOCKS, 4, v[next++]) : -1;

        if (blocks < 0) {
            return false;
        }
        a.blocks = (blocks & 1 ? (uint32_t)MF_MOVEBLOCK : 0) | (blocks & 2 ? (uint32_t)MF_SIGHTBLOCK : 0);
    }
    if (a.kind == ArtKind::Character && next < v.size()) {
        if (v[next].type != TomlValue::Type::string) {
            return false;
        }
        a.figure = v[next++].string;
    }
    if (next < v.size()) {
        const int form = find_word(FORMS, ART_FORMS, v[next++]);

        if (form < 0) {
            return false;
        }
        a.light.form = (ArtForm)form;
    }
    const auto number = [&v, &next](int least, int most, int &to) {
        if (next < v.size()) {
            const TomlValue &n = v[next++];

            if (n.type != TomlValue::Type::integer || n.integer < least || n.integer > most) {
                return false;
            }
            to = (int)n.integer;
        }
        return true;
    };
    if (!number(-1, 255, a.light.flame) || !number(-64, 64, a.light.stand_x) || !number(-64, 64, a.light.stand_y)) {
        return false;
    }
    if (a.kind == ArtKind::Object && next < v.size() && v[next].type == TomlValue::Type::string) {
        a.figure = v[next++].string;
    }
    return next == v.size();
}

} // namespace

const char *art_kind_name(ArtKind k)
{
    return KINDS[(int)k];
}

const char *art_form_name(ArtForm f)
{
    return FORMS[(int)f];
}

std::string art_toml(const std::vector<Art> &art)
{
    std::string text = "# the art that has a name: name, kind, first sprite number, numbers held, animation; a wall: "
                       "what it blocks; a character: the figure it is drawn from (Resources/Figures);\n# then what it "
                       "is to the light (thing if it is not said) and, if it shines, "
                       "the row of the picture the light comes from (-1: none);\n# then where it touches the "
                       "ground, in pixels right of and below the middle of its tile;\n# then, for an object that is "
                       "somebody who stands there, the figure it is drawn from\nart = [\n";

    for (const Art &a : art) {
        const bool wall = a.kind == ArtKind::Wall, somebody = a.kind == ArtKind::Object && !a.figure.empty();
        const bool off = a.light.stand_x || a.light.stand_y || somebody;
        const bool shines = a.light.flame >= 0, lit = wall || shines || off || a.light.form != ArtForm::Thing;

        text += "  [" + toml_quote(a.name) + ", " + toml_quote(KINDS[(int)a.kind]) + ", " + std::to_string(a.first) +
                ", " + std::to_string(a.count) + ", " + std::to_string(a.status);
        if (wall) {
            text += ", " + toml_quote(BLOCKS[(a.blocks & MF_MOVEBLOCK ? 1 : 0) + (a.blocks & MF_SIGHTBLOCK ? 2 : 0)]);
        }
        if (a.kind == ArtKind::Character && (lit || !a.figure.empty())) {
            text += ", " + toml_quote(a.figure);
        }
        if (lit) {
            text += ", " + toml_quote(FORMS[(int)a.light.form]);
        }
        if (shines || off) {
            text += ", " + std::to_string(a.light.flame);
        }
        if (off) {
            text += ", " + std::to_string(a.light.stand_x) + ", " + std::to_string(a.light.stand_y);
        }
        if (somebody) {
            text += ", " + toml_quote(a.figure);
        }
        text += "],\n";
    }
    return text + "]\n";
}

bool art_from_toml(const std::string &text, std::vector<Art> &art, std::string &err)
{
    TomlTable table;

    art.clear();
    if (!toml_parse(text, table, err)) {
        return false;
    }
    const TomlValue *all = toml_find(table, "art");

    for (const TomlValue &row : all ? all->array : std::vector<TomlValue>()) {
        Art a;

        if (!read_row(row.array, a)) {
            err = "entry " + std::to_string(art.size() + 1) +
                  ": it is [name, kind, first, count, status], a wall's goes on with what it blocks (nothing, way, "
                  "sight, way and sight), a character's with the figure it is drawn from; then what it is to the "
                  "light, the row of its flame, where it stands and, for an object, the figure it is drawn from";
            art.clear();
            return false;
        }
        art.push_back(std::move(a));
    }
    return true;
}

bool load_art(const std::string &graphics, std::vector<Art> &art, std::string &err)
{
    const std::filesystem::path path = std::filesystem::path(graphics) / "art.toml";
    std::ifstream in(path, std::ios::binary);
    std::stringstream text;

    art.clear();
    if (!in) {
        return true;
    }
    text << in.rdbuf();
    if (!art_from_toml(text.str(), art, err)) {
        err = path.string() + ": " + err;
        return false;
    }
    return true;
}

bool save_art(const std::string &graphics, const std::vector<Art> &art, std::string &err)
{
    namespace fs = std::filesystem;
    const fs::path path = fs::path(graphics) / "art.toml", temp = fs::path(graphics) / "art.toml.tmp";
    {
        std::ofstream out(temp, std::ios::binary);

        out << art_toml(art);
        if (!out.flush()) {
            err = temp.string() + ": cannot write";
            return false;
        }
    }
    std::error_code ec;

    fs::rename(temp, path, ec);
    if (ec) {
        err = path.string() + ": " + ec.message();
        return false;
    }
    err.clear();
    return true;
}
