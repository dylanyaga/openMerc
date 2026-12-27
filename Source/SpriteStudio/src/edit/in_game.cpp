/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "edit/in_game.h"

#include <algorithm>
#include <iterator>

#include "Common/sprite_change.h"

namespace {

constexpr int CHAINED = (int)std::size(CHAINED_FACINGS);
/* the pictures of somebody in chains: the wall he hangs on, in the order of CHAINED_FACINGS */
constexpr const char *WALLS[CHAINED] = {"north", "east"};

/* the first numbers a new one can have, the best one first */
std::vector<int> free_places(const NumberedSprites &sprites, CastAs as)
{
    const auto is_taken = [&sprites](int number) {
        return sprites.taken(number);
    };

    if (as == CastAs::Character) {
        return free_character_sets(is_taken);
    }
    const int first = free_run(CHAINED, is_taken);

    return first < 0 ? std::vector<int>() : std::vector<int>{first};
}

const SpriteFacts &facts_of(const NumberedSprites &sprites, const NamedSprite &s)
{
    return sprites.book().pictures()[(size_t)s.first].facts;
}

/* the sprite drawn from the figure; nullptr: there is none */
const NamedSprite *sprite_of(const NumberedSprites &sprites, const std::string &figure, CastAs as)
{
    const std::vector<NamedSprite> &all = sprites.book().sprites();
    const auto at = std::ranges::find_if(all, [&](const NamedSprite &s) {
        return s.set.empty() == (as == CastAs::InChains) && facts_of(sprites, s).figure == figure;
    });

    return at == all.end() ? nullptr : &*at;
}

std::string shown_name(const NumberedSprites &sprites, const NamedSprite &s)
{
    const std::string &title = facts_of(sprites, s).title;

    return title.empty() ? s.name.substr(s.name.find('/') + 1) : title;
}

/* the file of a picture, by its place in what draw_cast() gives: the one it has, else its place's */
std::string file_of(const std::string &sprite, const NamedSprite *old, int offset)
{
    if (offset >= FIRST_CHAINED) {
        return sprite + "." + WALLS[offset - FIRST_CHAINED];
    }
    if (old && old->set[(size_t)offset].starts_with(sprite + "/")) {
        return old->set[(size_t)offset];
    }
    std::string place = character_place_name(offset);

    if (offset < 64) { /* ours stand still */
        place.resize(place.rfind('.'));
    }
    return sprite + "/" + place;
}

/* the lines of a new one */
TomlTable new_lines(const std::string &name, const std::string &figure, CastAs as)
{
    TomlTable lines;
    std::string why;
    const std::string drawn_from = "figure = " + toml_quote(figure) + "\n";

    toml_parse(as == CastAs::Character
                       ? "title = " + toml_quote(name) + "\n" + drawn_from
                       /* his feet are a little nearer to us than the middle of the tile */
                       : std::string("shows = \"") + WALLS[0] + "\"\n" + drawn_from + "stands_at = [0, 1]\n",
               lines, why);
    return lines;
}

} // namespace

PictureSet draw_cast(const Figure &figure, const PoseSet &poses, CastAs as)
{
    return as == CastAs::Character ? draw_set(figure, poses) : draw_chained(figure, poses);
}

std::string cast_name(const Figure &figure, CastAs as)
{
    return figure.name + (as == CastAs::Character ? "" : " in chains");
}

std::vector<GameCharacter> characters_of_game(const std::string &graphics, std::string &err)
{
    NumberedSprites sprites;
    std::vector<GameCharacter> out;

    sprites.load(graphics, err);
    for (const auto &[number, name] : sprites.names()) {
        const NamedSprite &s = sprites.book().sprites()[(size_t)sprites.book().picture_of(name).sprite];

        if (!s.set.empty()) {
            out.push_back({number, shown_name(sprites, s)});
        }
    }
    return out;
}

bool find_in_game(const std::string &graphics, const std::string &figure, CastAs as, InGame &out, std::string &err)
{
    NumberedSprites sprites;

    if (!sprites.load(graphics, err)) {
        return false;
    }
    const NamedSprite *there = sprite_of(sprites, figure, as);

    out = {.first = there ? sprites.number_of(there->name) : 0,
           .name = there ? shown_name(sprites, *there) : "",
           .places = (int)free_places(sprites, as).size()};
    return true;
}

bool put_in_game(const PictureSet &pictures, const std::string &graphics, const std::string &figure, CastAs as,
                 const std::string &name, InGame &out, std::string &err)
{
    NumberedSprites sprites; /* as they are now: Studio may have changed them */

    if (!sprites.load(graphics, err)) {
        return false;
    }
    const NamedSprite *there = sprite_of(sprites, figure, as);
    std::map<int, std::string> names = sprites.names();
    std::string sprite = there ? there->name : "";
    SpriteChange change(graphics);

    if (!there) {
        const std::vector<int> free = free_places(sprites, as);
        const std::string word = sprite_word(as == CastAs::Character ? name : figure);

        if (free.empty()) {
            err = as == CastAs::Character ? "The game has no room for another character."
                                          : "The game has no room for more pictures.";
            return false;
        }
        sprite = free_sprite_name(sprites.book(), (as == CastAs::Character ? "characters/" : "things/chained/") +
                                                          (word.empty() ? "nameless" : word));
        change.write(sprite_text_file(sprite), sprite_text(new_lines(name, figure, as)));
        if (as == CastAs::Character) {
            names[free[0]] = sprite;
        } else {
            for (int i = 0; i < CHAINED; i++) {
                names[free[0] + i] = sprite + "." + WALLS[i];
            }
        }
    }
    for (const auto &[offset, picture] : pictures) {
        change.write(file_of(sprite, there, offset) + ".png",
                     [&picture](const std::string &path, std::string &why) { return save_png(picture, path, why); });
    }
    /* the numbers last, and also if they say nothing new: Studio looks at the pictures again when this file is written */
    change.write(SPRITE_NUMBERS_FILE, sprite_numbers_text(names));
    return change.finish(err) && find_in_game(graphics, figure, as, out, err);
}
