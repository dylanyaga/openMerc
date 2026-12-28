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

const SpriteFacts &facts_of(const SpriteBook &sprites, const NamedSprite &s)
{
    return sprites.pictures()[(size_t)s.first].facts;
}

/* the sprite drawn from the figure; nullptr: there is none */
const NamedSprite *sprite_of(const SpriteBook &sprites, const std::string &figure, CastAs as)
{
    const std::vector<NamedSprite> &all = sprites.sprites();
    const auto at = std::ranges::find_if(all, [&](const NamedSprite &s) {
        return s.set.empty() == (as == CastAs::InChains) && facts_of(sprites, s).figure == figure;
    });

    return at == all.end() ? nullptr : &*at;
}

std::string shown_name(const SpriteBook &sprites, const NamedSprite &s)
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
    SpriteBook sprites;
    std::vector<GameCharacter> out;

    sprites.load(graphics, err);
    for (const NamedSprite &s : sprites.sprites()) {
        if (!s.set.empty()) {
            out.push_back({s.name, shown_name(sprites, s)});
        }
    }
    return out;
}

bool find_in_game(const std::string &graphics, const std::string &figure, CastAs as, InGame &out, std::string &err)
{
    SpriteBook sprites;

    if (!sprites.load(graphics, err)) {
        return false;
    }
    const NamedSprite *there = sprite_of(sprites, figure, as);

    out = there ? InGame{there->name, shown_name(sprites, *there)} : InGame{};
    return true;
}

bool put_in_game(const PictureSet &pictures, const std::string &graphics, const std::string &figure, CastAs as,
                 const std::string &name, InGame &out, std::string &err)
{
    SpriteBook sprites; /* as they are now: Studio may have changed them */

    if (!sprites.load(graphics, err)) {
        return false;
    }
    const NamedSprite *there = sprite_of(sprites, figure, as);
    std::string sprite = there ? there->name : "";
    SpriteChange change(graphics);

    if (!there) {
        const std::string word = sprite_word(as == CastAs::Character ? name : figure);

        sprite = free_sprite_name(sprites, (as == CastAs::Character ? "characters/" : "things/chained/") +
                                                   (word.empty() ? "nameless" : word));
        change.write(sprite_text_file(sprite), sprite_text(new_lines(name, figure, as)));
    }
    for (const auto &[offset, picture] : pictures) {
        change.write(file_of(sprite, there, offset) + ".png",
                     [&picture](const std::string &path, std::string &why) { return save_png(picture, path, why); });
    }
    return change.finish(err) && find_in_game(graphics, figure, as, out, err);
}
