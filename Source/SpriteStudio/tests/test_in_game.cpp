/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "figures_test.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <thread>

#include "Common/sprite_change.h"
#include "Common/tests/sprite_folder.h"
#include "edit/in_game.h"
#include "edit/stage.h"
#include "edit/whole_set.h"
#include "figure/figure_text.h"
#include "fit/compare.h"

namespace fs = std::filesystem;

namespace {

/* a picture with one solid pixel */
Picture dot(int x, int y, uint8_t red = 200)
{
    Picture p;

    std::copy_n(std::array<uint8_t, 4>{red, 0, 0, 255}.data(), 4, &p.rgba[(size_t)(y * PICTURE_SIZE + x) * 4]);
    return p;
}

PictureSet some_pictures(uint8_t red)
{
    return {{0, dot(30, 30, red)}, {64, dot(31, 30, red)}, {447, dot(32, 30, red)}};
}

/* the game's pictures: a character of the game's own, one added with Studio and a lamp */
struct Game {
    Scratch scratch;
    std::string folder = scratch.dir.string(), err;

    Game()
    {
        REQUIRE(save_png(dot(1, 1), new_sprite(folder, "characters/mercenary_m/stand/up"), err));
        REQUIRE(save_png(dot(1, 1), new_sprite(folder, "characters/golem/stand/up"), err));
        REQUIRE(save_png(dot(1, 1), new_sprite(folder, "things/lamp"), err));
        write("characters/mercenary_m/mercenary_m.toml", "title = \"Mercenary (M)\"\n");
        write("things/lamp.toml", "flame = 7\n");
    }
    void write(const std::string &file, const std::string &text) const
    {
        std::ofstream(scratch.dir / file) << text;
    }
    std::string read(const std::string &file) const
    {
        std::ifstream in(scratch.dir / file);

        return {std::istreambuf_iterator<char>(in), {}};
    }
    NumberedSprites sprites()
    {
        NumberedSprites out;

        REQUIRE_MESSAGE(out.load(folder, err), err);
        return out;
    }
    /* the names of all pictures, a character's by its folder */
    std::string names()
    {
        std::string out;
        const NumberedSprites there = sprites();

        for (const auto &[number, name] : there.names()) {
            out += name + " ";
        }
        return out;
    }
    /* every file there is, whatever it is */
    int files() const
    {
        return (int)std::ranges::count_if(fs::recursive_directory_iterator(scratch.dir),
                                          [](const fs::directory_entry &e) { return e.is_regular_file(); });
    }
};

} // namespace

TEST_CASE("a character gets a folder of its own among the game's, and keeps it")
{
    Game game;
    InGame place;
    PictureSet there;

    REQUIRE(find_in_game(game.folder, "dwarf", CastAs::Character, place, game.err));
    CHECK(place.sprite.empty());
    REQUIRE_MESSAGE(
            put_in_game(some_pictures(200), game.folder, "dwarf", CastAs::Character, "Old dwarf", place, game.err),
            game.err);
    CHECK(place.sprite == "characters/old_dwarf");
    CHECK(place.name == "Old dwarf");
    REQUIRE(load_original(game.folder, "characters/old_dwarf", there, game.err));
    CHECK(there == some_pictures(200));
    CHECK(game.files() == 9); /* five, three pictures and what he is: nothing is left over */
    CHECK(fs::exists(game.scratch.dir / "characters/old_dwarf/stand/up.png"));
    CHECK(fs::exists(game.scratch.dir / "characters/old_dwarf/walk/up.1.png"));
    CHECK(game.read("characters/old_dwarf/old_dwarf.toml") == "title = \"Old dwarf\"\nfigure = \"dwarf\"\n");

    /* somebody calls him something else, and another name for his folder; then he is drawn anew */
    game.write("characters/old_dwarf/old_dwarf.toml", "title = \"Gimbal\"\nfigure = \"dwarf\"\n");
    REQUIRE(rename_sprite(game.sprites(), "characters/old_dwarf", "characters/gimbal", game.err));
    REQUIRE(find_in_game(game.folder, "dwarf", CastAs::Character, place, game.err));
    CHECK(place.sprite == "characters/gimbal");
    CHECK(place.name == "Gimbal");
    REQUIRE_MESSAGE(
            put_in_game(some_pictures(90), game.folder, "dwarf", CastAs::Character, "Old dwarf", place, game.err),
            game.err);
    CHECK(place.sprite == "characters/gimbal");
    CHECK(place.name == "Gimbal");
    REQUIRE(load_original(game.folder, "characters/gimbal", there, game.err));
    CHECK(there == some_pictures(90));
    CHECK(game.files() == 9);

    REQUIRE(put_in_game(some_pictures(10), game.folder, "elf", CastAs::Character, "Old dwarf", place, game.err));
    CHECK(place.sprite == "characters/old_dwarf"); /* the figure's file counts, not the name */
    CHECK(place.name == "Old dwarf");
    REQUIRE(put_in_game(some_pictures(10), game.folder, "gnome", CastAs::Character, "Old dwarf", place, game.err));
    CHECK(place.sprite == "characters/old_dwarf_2"); /* the name is taken */
}

TEST_CASE("the game has room for as many characters as somebody makes")
{
    Game game;
    InGame place;

    for (int i = 1; i <= 40; i++) { /* there were 30 places once */
        const std::string figure = "dwarf_" + std::to_string(i);

        REQUIRE_MESSAGE(
                put_in_game(some_pictures(200), game.folder, figure, CastAs::Character, figure, place, game.err),
                game.err);
    }
    CHECK(characters_of_game(game.folder, game.err).size() == 42);
}

TEST_CASE("him in chains is a thing of the game, beside the character he is")
{
    Game game;
    InGame place;
    const auto chained = [](uint8_t red) {
        return PictureSet{{FIRST_CHAINED, dot(30, 30, red)}, {FIRST_CHAINED + 1, dot(31, 30, red)}};
    };
    const auto shows = [&game](const std::string &name, const Picture &p) {
        SDL_Surface *there = SDL_LoadPNG(game.scratch.file(name + ".png").c_str());

        REQUIRE(there);
        for (int y = 0; y < PICTURE_SIZE; y++) {
            for (int x = 0; x < PICTURE_SIZE; x++) {
                std::array<uint8_t, 4> c = {};

                SDL_ReadSurfacePixel(there, x, y, &c[0], &c[1], &c[2], &c[3]);
                if (c[3] || p.rgba[(size_t)(y * PICTURE_SIZE + x) * 4 + 3]) {
                    CHECK(std::equal(c.begin(), c.end(), &p.rgba[(size_t)(y * PICTURE_SIZE + x) * 4]));
                }
            }
        }
        SDL_DestroySurface(there);
    };

    REQUIRE(put_in_game(some_pictures(200), game.folder, "dwarf", CastAs::Character, "Dwarf", place, game.err));
    REQUIRE(find_in_game(game.folder, "dwarf", CastAs::InChains, place, game.err));
    CHECK(place.sprite.empty()); /* the character of that figure is another one */
    REQUIRE_MESSAGE(
            put_in_game(chained(50), game.folder, "dwarf", CastAs::InChains, "Dwarf in chains", place, game.err),
            game.err);
    CHECK(place.sprite == "things/chained/dwarf");
    CHECK(place.name == "chained/dwarf");
    shows("things/chained/dwarf.north", dot(30, 30, 50));
    shows("things/chained/dwarf.east", dot(31, 30, 50));
    const SpriteBook book = game.sprites().book();

    CHECK(book.picture_of("things/chained/dwarf").name == "things/chained/dwarf.north");
    CHECK(book.picture_of("things/chained/dwarf.north").facts.figure == "dwarf");
    CHECK(book.picture_of("things/chained/dwarf.east").facts.light == ArtLight{.stand_y = 1});

    /* each is drawn anew where it is, whatever it is called now */
    REQUIRE(rename_sprite(game.sprites(), "things/chained/dwarf", "things/gimbal_caught", game.err));
    REQUIRE(put_in_game(chained(90), game.folder, "dwarf", CastAs::InChains, "Dwarf in chains", place, game.err));
    CHECK(place.sprite == "things/gimbal_caught");
    CHECK(place.name == "gimbal_caught");
    shows("things/gimbal_caught.north", dot(30, 30, 90));
    REQUIRE(find_in_game(game.folder, "dwarf", CastAs::Character, place, game.err));
    CHECK(place.sprite == "characters/dwarf");
    CHECK(place.name == "Dwarf");
}

TEST_CASE("what a figure gives for the game: all of a character, or the two pictures in chains")
{
    const Figure he = plain_figure({ball(Bone::Torso, Side::Middle, 50, 5)});
    PoseSet poses = standing();

    CHECK(draw_cast(he, poses, CastAs::InChains).empty());
    poses.in_chains = Pose{.lean = 20};
    CHECK(draw_cast(he, poses, CastAs::Character) == draw_set(he, poses));
    CHECK(draw_cast(he, poses, CastAs::InChains) == draw_chained(he, poses));
    CHECK(cast_name(he, CastAs::Character) == "Test");
    CHECK(cast_name(he, CastAs::InChains) == "Test in chains");
}

TEST_CASE("a character that can't be put into the game leaves it as it was")
{
    Game game;
    InGame place;
    const std::string names = game.names();

    SUBCASE("a picture can't be written")
    {
        fs::create_directories(game.scratch.dir / "characters/dwarf/walk/up.1.png.tmp/x");
    }
    SUBCASE("what he is can't be written")
    {
        fs::create_directories(game.scratch.dir / "characters/dwarf/dwarf.toml.tmp/x");
    }
    CHECK_FALSE(put_in_game(some_pictures(200), game.folder, "dwarf", CastAs::Character, "Dwarf", place, game.err));
    CHECK_FALSE(game.err.empty());
    CHECK(place.sprite.empty());
    CHECK(game.files() == 5);
    fs::remove_all(game.scratch.dir / "characters/dwarf"); /* what was in the way */
    CHECK(game.names() == names);
}

TEST_CASE("nothing is put among sprites that can't be read")
{
    Game game;
    InGame place;

    game.write("things/no_lamp.toml", "flame = 7\n"); /* it has no picture */
    CHECK_FALSE(find_in_game(game.folder, "dwarf", CastAs::Character, place, game.err));
    game.err.clear();
    CHECK_FALSE(put_in_game(some_pictures(200), game.folder, "dwarf", CastAs::Character, "Dwarf", place, game.err));
    CHECK(game.err.find("no_lamp") != std::string::npos);
    CHECK(game.files() == 6);
}

TEST_CASE("when one picture can't be replaced, all are the old ones")
{
    Game game;
    InGame place;
    PictureSet there;

    REQUIRE(put_in_game(some_pictures(200), game.folder, "dwarf", CastAs::Character, "Dwarf", place, game.err));
    fs::create_directories(game.scratch.dir / "characters/dwarf/walk/up.1.png.old/x"); /* where the old one waits */
    CHECK_FALSE(put_in_game(some_pictures(90), game.folder, "dwarf", CastAs::Character, "Dwarf", place, game.err));
    CHECK(game.err.find("walk/up.1.png") != std::string::npos);
    REQUIRE(load_original(game.folder, "characters/dwarf", there, game.err));
    CHECK(there == some_pictures(200));
    CHECK(game.files() == 9); /* and nothing is left over */
}

TEST_CASE("the motions in which a character is cut off are named, with how much")
{
    PictureSet pictures;

    for (const SetPicture &p : set_pictures(standing())) {
        pictures[p.offset] = dot(30, 30);
    }
    CHECK(losses(pictures).empty());
    CHECK(losses({{FIRST_CHAINED, dot(30, 30)}}).empty());
    pictures[64 + 9].lost = 1;
    CHECK(losses(pictures) == "Walk: 1 picture, 1 pixel");
    pictures[8].lost = 2;
    pictures[128].lost = 5;
    pictures[192 + 3].lost = 14;
    pictures[192 + 4].lost = 3;
    CHECK(losses(pictures) == "Stand: 1 picture, 2 pixels\nWalk: 1 picture, 1 pixel\nTurn around: 1 picture, 5 pixels\n"
                              "Attack: 2 pictures, up to 14 pixels");
}

TEST_CASE("a whole set is drawn beside the window, as the character was when it began")
{
    Scratch s;
    Document document;
    std::string err;
    WholeSet set;
    Figure ball_figure = plain_figure({ball(Bone::Torso, Side::Middle, 50, 5)});

    CHECK_FALSE(set.ready());
    fs::create_directories(s.dir / "poses");
    std::ofstream(s.file("poses/test.toml")) << poses_toml(standing());
    std::ofstream(s.file("ball.toml")) << figure_toml(ball_figure);
    REQUIRE_MESSAGE(document.open(s.file("ball.toml"), err), err);
    set.draw(document);
    const PictureSet before = draw_set(document.figure(), document.poses());

    document.set_material(0, {"blue", {0, 0, 200}, 100, 0, 0, 1});
    const PictureSet *got = nullptr;

    for (int i = 0; i < 3000 && !got; i++) {
        got = set.ready();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    REQUIRE(got);
    CHECK(*got == before);
    CHECK(set.ready() == got); /* it stays */
    set.draw(document);
    CHECK(set.cut_off().empty());
}

TEST_CASE("the game's characters are the sprites in the folder for them, by name")
{
    Game g;
    std::string all;

    for (const GameCharacter &a : characters_of_game(g.folder, g.err)) {
        all += a.sprite + " " + a.name + ".";
    }
    CHECK(all ==
          "characters/golem golem.characters/mercenary_m Mercenary (M)."); /* without a title: the folder's name */
    CHECK(g.err.empty());

    g.write("things/lamp.toml", "flame = ");
    CHECK(characters_of_game(g.folder, g.err).empty());
    CHECK_FALSE(g.err.empty());
}
