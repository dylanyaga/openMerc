/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "Common/sprite_book.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

#include "Common/char_motion.h"
#include "Common/flags.h"

namespace {

constexpr const char *CHARACTERS = "characters/";
constexpr const char *LOW = "low";
/* the actions of a character in the order of their pictures, each in the four facings an action has */
constexpr const char *ACTS[] = {"attack", "pick_up", "attack_around", "attack_other", "bow", "wave", "give", "skill"};
/* by DX_* */
constexpr const char *FACINGS[] = {"", "right", "left", "up", "down", "leftup", "leftdown", "rightup", "rightdown"};
constexpr const char *BLOCKS[] = {"nothing", "way", "sight", "way and sight"};
constexpr const char *SWAYS[] = {"", "tree", "bush", "plant"};

/* the word's place in the list, -1: it is not there */
template <size_t N> int place_of(const char *const (&words)[N], const std::string &word)
{
    const auto at = std::ranges::find(words, word);

    return at == std::end(words) ? -1 : (int)(at - std::begin(words));
}

bool is_name(std::string_view word)
{
    return !word.empty() && std::ranges::all_of(word, [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
    });
}

bool is_number(std::string_view word)
{
    return !word.empty() && word.size() <= 3 && word[0] != '0' &&
           std::ranges::all_of(word, [](char c) { return c >= '0' && c <= '9'; });
}

/* things/candle.lit.2, taken apart; the number is 0 if there is none */
struct Parsed {
    std::string sprite, part;
    int number = 0;
};

std::optional<Parsed> parse(std::string_view name)
{
    Parsed out;
    const size_t slash = name.rfind('/');
    size_t dot = name.find('.', slash == std::string_view::npos ? 0 : slash);

    out.sprite = name.substr(0, dot);
    while (dot != std::string_view::npos) {
        const size_t end = name.find('.', dot + 1);
        const std::string_view word = name.substr(dot + 1, end == std::string_view::npos ? end : end - dot - 1);

        if (out.number) {
            return {}; /* nothing comes after the number */
        }
        if (is_number(word)) {
            out.number = std::atoi(std::string(word).c_str());
        } else if (is_name(word) && out.part.empty() && !(word[0] >= '0' && word[0] <= '9')) {
            out.part = word;
        } else {
            return {};
        }
        dot = end;
    }
    for (size_t from = 0; from <= out.sprite.size();) {
        const size_t end = std::min(out.sprite.find('/', from), out.sprite.size());

        if (!is_name(std::string_view(out.sprite).substr(from, end - from))) {
            return {};
        }
        from = end + 1;
    }
    return out;
}

std::string joined(const std::string &sprite, const std::string &part, int number)
{
    return sprite + (part.empty() ? "" : "." + part) + (number ? "." + std::to_string(number) : "");
}

/* A sprite while the folder is read. */
struct Draft {
    std::map<std::string, std::map<int, std::string>> parts; /* part, number: the file; a character has none */
    std::vector<std::string> set;                            /* a character's files by their places */
    TomlTable own, lines;                                    /* its own lines, and with those of its base */
    std::string variant_of;
    enum {
        Waiting,
        Following,
        Done
    } state = Waiting;
};

class Reader {
  public:
    explicit Reader(std::string folder) : folder_(std::move(folder))
    {}

    std::string err;
    std::vector<SpritePicture> pictures;
    std::vector<Sprite> sprites;
    std::unordered_map<std::string, int> by_name;

    bool read()
    {
        return read_folder() && std::ranges::all_of(drafts_, [this](auto &d) { return inherit(d.first, d.second); }) &&
               std::ranges::all_of(drafts_, [this](auto &d) { return add(d.first, d.second); }) && set_low_pictures();
    }

  private:
    const std::string folder_;
    std::map<std::string, Draft> drafts_;

    bool fail(const std::string &where, const std::string &why)
    {
        err = folder_ + "/" + where + ": " + why;
        return false;
    }

    /* the sprite a file belongs to: a character's is its folder */
    static std::string character_of(const std::string &name)
    {
        if (!name.starts_with(CHARACTERS)) {
            return "";
        }
        return name.substr(0, name.find('/', std::string(CHARACTERS).size()));
    }

    bool read_folder()
    {
        namespace fs = std::filesystem;
        std::error_code ec;
        std::vector<fs::path> files;

        for (fs::recursive_directory_iterator at(folder_, ec), end; !ec && at != end; at.increment(ec)) {
            if (at->path().extension() == ".png" || at->path().extension() == ".toml") {
                files.push_back(at->path());
            }
        }
        if (ec) {
            err = folder_ + ": " + ec.message();
            return false;
        }
        std::ranges::sort(files); /* the first broken one is the same everywhere */
        return std::ranges::all_of(files, [this](const fs::path &file) {
            const std::string shown = file.lexically_relative(folder_).generic_string();
            const std::string name = shown.substr(0, shown.rfind('.'));

            return file.extension() == ".png" ? add_picture(shown, name) : add_text(file, shown, name);
        });
    }

    bool in_a_kind(const std::string &shown, const std::string &name)
    {
        const std::string kind = name.substr(0, name.find('/'));

        if (kind == name || std::ranges::find(SPRITE_KINDS, kind) == SPRITE_KINDS.end()) {
            return fail(shown, "it belongs into one of the folders ground, scenery, things, items, icons, effects, "
                               "interface, characters");
        }
        return true;
    }

    bool add_picture(const std::string &shown, const std::string &name)
    {
        const std::optional<Parsed> p = parse(name);

        if (!p) {
            return fail(shown, "a picture is NAME.png, NAME.PART.png, NAME.1.png or NAME.PART.1.png, with small "
                               "letters, digits and _ in the names");
        }
        if (!in_a_kind(shown, name)) {
            return false;
        }
        if (const std::string who = character_of(name); !who.empty()) {
            const int place = who.size() < name.size() ? character_place(name.substr(who.size() + 1)) : -1;
            Draft &d = drafts_[who];

            if (place < 0) {
                return fail(shown, "a character has no such picture (stand/up, walk/up.1, turn/up_to_leftup.1, "
                                   "attack/up.1)");
            }
            d.set.resize(CHARACTER_PLACES);
            if (!d.set[(size_t)place].empty()) {
                return fail(shown, "it is there with a number and without one");
            }
            d.set[(size_t)place] = name;
            return true;
        }
        drafts_[p->sprite].parts[p->part][p->number] = name;
        return true;
    }

    /* the place of a file below its character's folder, -1: none */
    static int character_place(const std::string &file)
    {
        static const std::unordered_map<std::string, int> places = [] {
            std::unordered_map<std::string, int> out;

            for (int place = 0; place < CHARACTER_PLACES; place++) {
                out.emplace(character_place_name(place), place);
                if (place < 64 && place % 8 == 0) { /* somebody who stands still has one picture for it */
                    const std::string one = character_place_name(place);

                    out.emplace(one.substr(0, one.rfind('.')), place);
                }
            }
            return out;
        }();
        const auto at = places.find(file);

        return at == places.end() ? -1 : at->second;
    }

    bool add_text(const std::filesystem::path &file, const std::string &shown, const std::string &name)
    {
        std::ifstream in(file, std::ios::binary);
        std::stringstream text;
        std::string why, sprite = name;

        if (const std::string who = character_of(name); !who.empty()) {
            const std::string own = who.substr(who.rfind('/') + 1);

            if (name != who + "/" + own) {
                return fail(shown, "a character's file is in its folder and has its name");
            }
            sprite = who;
        }
        if (const std::optional<Parsed> p = parse(sprite); !p || p->sprite != sprite) {
            return fail(shown, "a sprite's file is NAME.toml, with small letters, digits and _ in the name");
        }
        if (!in_a_kind(shown, name)) {
            return false;
        }
        text << in.rdbuf();
        if (!in) {
            return fail(shown, "it cannot be read");
        }
        Draft &d = drafts_[sprite];

        if (!toml_parse(text.str(), d.own, why)) {
            return fail(shown, why);
        }
        if (const TomlValue *v = toml_find(d.own, "variant_of")) {
            if (v->type != TomlValue::Type::string || v->string.empty()) {
                return fail(shown, "variant_of: expected the name of a sprite");
            }
            d.variant_of = v->string;
        }
        return true;
    }

    static std::string text_file(const std::string &sprite)
    {
        return sprite + (sprite.starts_with(CHARACTERS) ? sprite.substr(sprite.rfind('/')) : "") + ".toml";
    }

    /* what it does not have itself is its base's, which may be a variant too */
    bool inherit(const std::string &name, Draft &d)
    {
        if (d.state == Draft::Done) {
            return true;
        }
        if (d.state == Draft::Following) {
            return fail(text_file(name), "variant_of: it is a variant of itself");
        }
        d.state = Draft::Following;
        d.lines = d.own;
        if (!d.variant_of.empty()) {
            const auto base = drafts_.find(d.variant_of);

            if (base == drafts_.end()) {
                return fail(text_file(name), "variant_of: there is no sprite " + d.variant_of);
            }
            if (name.starts_with(CHARACTERS) != d.variant_of.starts_with(CHARACTERS)) {
                return fail(text_file(name), "variant_of: a character's is a character, and nothing else's is");
            }
            if (!inherit(base->first, base->second)) {
                return false;
            }
            take_over(base->second, d);
        }
        d.state = Draft::Done;
        return true;
    }

    static void take_over(const Draft &base, Draft &d)
    {
        d.lines = base.lines;
        for (const auto &[key, value] : d.own) {
            toml_set(d.lines, key, value);
        }
        for (const auto &[part, files] : base.parts) {
            const auto own = d.parts.find(part);

            /* one picture and a row of them do not mix: then the part is the variant's alone */
            if (own == d.parts.end() || own->second.contains(0) == files.contains(0)) {
                d.parts[part].insert(files.begin(), files.end());
            }
        }
        d.set.resize(base.set.size());
        for (size_t i = 0; i < d.set.size(); i++) {
            /* the seven pictures it moves by while it stands go with the first */
            if (d.set[i].empty() && (i >= 64 || i % 8 == 0 || d.set[i - i % 8] == base.set[i - i % 8])) {
                d.set[i] = base.set[i];
            }
        }
    }

    /* the sprite's pictures and what its lines say of them */
    bool add(const std::string &name, const Draft &d)
    {
        Sprite s{name, d.variant_of, d.own, (int)pictures.size(), 0, d.set};

        if (d.parts.empty() && d.set.empty()) {
            return fail(text_file(name), "it has no picture");
        }
        if (!d.set.empty()) {
            if (!check_set(name, d.set)) {
                return false;
            }
            pictures.push_back({name, d.set[0], (int)sprites.size(), -1, s.first, {}});
        }
        for (const std::string &part : parts_in_order(d)) {
            if (!add_part(name, part, d.parts.at(part))) {
                return false;
            }
        }
        s.count = (int)pictures.size() - s.first;
        if (!set_facts(s, d)) {
            return false;
        }
        for (int i = s.first; i < s.first + s.count; i++) {
            by_name.emplace(pictures[(size_t)i].name, i);
        }
        add_short_names(s);
        sprites.push_back(std::move(s));
        return true;
    }

    bool check_set(const std::string &name, const std::vector<std::string> &set)
    {
        for (int place = 0; place < CHARACTER_PLACES; place++) {
            const bool idle = place < 64 && place % 8, moves = idle && !set[(size_t)(place - place % 8 + 1)].empty();

            if (set[(size_t)place].empty() && (!idle || moves)) {
                return fail(name, "its picture " + character_place_name(place) + " is missing");
            }
        }
        return true;
    }

    /* the one that stands for the sprite first, the low ones last */
    static std::vector<std::string> parts_in_order(const Draft &d)
    {
        const TomlValue *shows = toml_find(d.lines, "shows");
        std::vector<std::string> out;

        for (const auto &[part, files] : d.parts) {
            out.push_back(part);
        }
        std::ranges::stable_sort(out, {}, [shows](const std::string &part) {
            return shows && part == shows->string ? 0 : part == LOW ? 2 : 1;
        });
        return out;
    }

    bool add_part(const std::string &name, const std::string &part, const std::map<int, std::string> &files)
    {
        const bool row = !files.contains(0);
        int expected = row ? 1 : 0;

        if (!row && files.size() > 1) {
            return fail(joined(name, part, 0) + ".png", "it is there with a number and without one");
        }
        for (const auto &[number, file] : files) {
            if (number != expected++) {
                return fail(joined(name, part, number) + ".png",
                            "the one before it is missing: " + joined(name, part, number - 1) + ".png");
            }
            const int at = (int)pictures.size();

            pictures.push_back({joined(name, part, number),
                                file,
                                (int)sprites.size(),
                                number == files.rbegin()->first ? -1 : at + 1,
                                at,
                                {}});
        }
        return true;
    }

    /* things/orange_door for its first picture, things/candle.lit for things/candle.lit.1 */
    void add_short_names(const Sprite &s)
    {
        by_name.emplace(s.name, s.first);
        for (int i = s.first; i < s.first + s.count; i++) {
            const Parsed p = *parse(pictures[(size_t)i].name);

            if (p.number == 1) {
                by_name.emplace(joined(p.sprite, p.part, 0), i);
            }
        }
    }

    /* the line for a picture: the one that names it, else its part's, else the sprite's */
    static const TomlValue *line_for(const TomlTable &lines, const Parsed &p, const std::string &key)
    {
        const std::string number = p.number ? std::to_string(p.number) + "." : "";
        const std::string part = p.part.empty() ? "" : p.part + ".";

        for (const std::string &before : {part + number, part, std::string()}) {
            if (const TomlValue *v = toml_find(lines, before + key)) {
                return v;
            }
        }
        return nullptr;
    }

    bool set_facts(const Sprite &s, const Draft &d)
    {
        for (const auto &[key, value] : d.own) {
            if (std::string why; !check_line(s, key, value, why)) {
                return fail(text_file(s.name), key + ": " + why);
            }
        }
        for (int i = s.first; i < s.first + s.count; i++) {
            SpritePicture &picture = pictures[(size_t)i];

            for (const char *key : {"title", "blocks", "light", "flame", "stands_at", "sways", "figure"}) {
                if (const TomlValue *v = line_for(d.lines, *parse(picture.name), key)) {
                    std::string why;

                    set_fact(key, *v, picture.facts, why);
                }
            }
            if (parse(picture.name)->part == LOW) {
                picture.facts.sways = SpriteSway::None; /* what is left of a tree is its stump */
            }
        }
        return true;
    }

    bool check_line(const Sprite &s, const std::string &key, const TomlValue &v, std::string &why) const
    {
        const size_t dot = key.rfind('.');
        const std::string fact = dot == std::string::npos ? key : key.substr(dot + 1);
        const std::string whose = dot == std::string::npos ? "" : key.substr(0, dot);
        const bool text = v.type == TomlValue::Type::string && !v.string.empty();
        SpriteFacts nobody;

        if (!whose.empty() && !has_part(s, whose)) {
            why = "it has no picture " + whose;
            return false;
        }
        if (fact == "variant_of" || fact == "shows") {
            why = !whose.empty()                              ? "it is said for the whole sprite"
                  : !text                                     ? "expected a name"
                  : fact == "shows" && !has_part(s, v.string) ? "it has no part " + v.string
                                                              : "";
            return why.empty();
        }
        if (fact == "low") { /* which picture it is, set_low_pictures() sees when all are there */
            why = text ? "" : "expected the name of a picture";
            return text;
        }
        return set_fact(fact, v, nobody, why);
    }

    /* `part` is lit, lit.2 or 2 */
    bool has_part(const Sprite &s, const std::string &part) const
    {
        const std::string name = s.name + "." + part;

        return std::any_of(
                pictures.begin() + s.first, pictures.begin() + s.first + s.count,
                [&name](const SpritePicture &p) { return p.name == name || p.name.starts_with(name + "."); });
    }

    /* false with what was expected in `why` */
    static bool set_fact(const std::string &key, const TomlValue &v, SpriteFacts &to, std::string &why)
    {
        const bool text = v.type == TomlValue::Type::string;

        if (key == "title" || key == "figure") {
            (key == "title" ? to.title : to.figure) = v.string;
            why = text && !v.string.empty() ? "" : "expected a text";
        } else if (key == "blocks") {
            const int blocks = text ? place_of(BLOCKS, v.string) : -1;

            to.blocks = (blocks & 1 ? (uint32_t)MF_MOVEBLOCK : 0) | (blocks & 2 ? (uint32_t)MF_SIGHTBLOCK : 0);
            why = blocks >= 0 ? "" : "expected nothing, way, sight or way and sight";
        } else if (key == "light") {
            int form = 0;

            while (form < ART_FORMS && !(text && v.string == art_form_name((ArtForm)form))) {
                form++;
            }
            to.light.form = form < ART_FORMS ? (ArtForm)form : ArtForm::Thing;
            why = form < ART_FORMS ? "" : "expected thing, wall, window, arch, no shadow, a door or a fence";
        } else if (key == "flame") {
            to.light.flame = (int)v.integer;
            why = toml_is_number(v, 0, 255) ? "" : "expected the row of a picture, 0 to 255";
        } else if (key == "stands_at") {
            const bool two = v.type == TomlValue::Type::array && v.array.size() == 2 &&
                             toml_is_number(v.array[0], -64, 64) && toml_is_number(v.array[1], -64, 64);

            to.light.stand_x = two ? (int)v.array[0].integer : 0;
            to.light.stand_y = two ? (int)v.array[1].integer : 0;
            why = two ? "" : "expected two numbers from -64 to 64";
        } else if (key == "sways") {
            const int sway = text ? place_of(SWAYS, v.string) : -1;

            to.sways = sway > 0 ? (SpriteSway)sway : SpriteSway::None;
            why = sway > 0 ? "" : "expected tree, bush or plant";
        } else {
            why = "there is no such line";
        }
        return why.empty();
    }

    /* its part "low" (of a row the one with the same number, if there is one), else the picture its line names */
    bool set_low_pictures()
    {
        for (const Sprite &s : sprites) {
            const Draft &d = drafts_.at(s.name);

            for (int i = s.first; i < s.first + s.count; i++) {
                const Parsed p = *parse(pictures[(size_t)i].name);
                const TomlValue *line = line_for(d.lines, p, LOW);

                if (p.part == LOW) {
                    continue;
                }
                if (line) {
                    const auto at = by_name.find(line->string);

                    if (at == by_name.end()) {
                        return fail(text_file(s.name), "low: there is no picture " + line->string);
                    }
                    pictures[(size_t)i].low = at->second;
                    continue;
                }
                for (const int number : {p.number, 0}) {
                    if (const auto at = by_name.find(joined(s.name, LOW, number)); at != by_name.end()) {
                        pictures[(size_t)i].low = at->second;
                        break;
                    }
                }
            }
        }
        return true;
    }
};

} // namespace

std::string character_place_name(int place)
{
    if (place < 0 || place >= CHARACTER_PLACES) {
        return "";
    }
    if (place < 64) { /* the pictures of standing: eight for each facing, though most characters have only the first */
        return std::string("stand/") + FACINGS[CHAR_MOTIONS[(size_t)(place / 8)].from] + "." +
               std::to_string(place % 8 + 1);
    }
    for (const CharMotion &m : CHAR_MOTIONS) {
        const int group =
                m.kind == CharMotion::Kind::Act && place >= m.picture ? (place - m.picture) / ACT_PICTURES : 0;
        const int at = place - m.picture - group * ACT_PICTURES;

        if (m.kind == CharMotion::Kind::Stand || at < 0 || at >= m.pictures) {
            continue;
        }
        const std::string folder = m.kind == CharMotion::Kind::Walk   ? "walk"
                                   : m.kind == CharMotion::Kind::Turn ? "turn"
                                                                      : ACTS[group];
        const std::string to = m.from == m.to ? "" : std::string("_to_") + FACINGS[m.to];

        return folder + "/" + FACINGS[m.from] + to + "." + std::to_string(at + 1);
    }
    return "";
}

bool SpriteBook::load(const std::string &folder, std::string &err)
{
    Reader reader(folder);

    *this = {};
    if (!reader.read()) {
        err = reader.err;
        return false;
    }
    pictures_ = std::move(reader.pictures);
    sprites_ = std::move(reader.sprites);
    by_name_ = std::move(reader.by_name);
    return true;
}

int SpriteBook::find(std::string_view name) const
{
    const auto at = by_name_.find(std::string(name));

    return at == by_name_.end() ? -1 : at->second;
}
