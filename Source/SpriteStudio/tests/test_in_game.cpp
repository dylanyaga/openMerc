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

#include <algorithm>
#include <chrono>
#include <fstream>
#include <thread>

#include "Common/art_text.h"
#include "Common/sprite_numbers.h"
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

/* the game's pictures, with a character of the game's own, one added with Studio and a picture nobody has named */
struct Game {
    Scratch scratch;
    std::string folder = scratch.dir.string(), err;

    Game()
    {
        const std::vector<Art> art = {
                {.name = "Mercenary (M)", .kind = ArtKind::Character, .first = 5072, .count = CHARACTER_BLOCK},
                {.name = "Lamp", .first = 700, .light = {.form = ArtForm::NoShadow, .flame = 7}},
                {.name = "Golem", .kind = ArtKind::Character, .first = 64464, .count = CHARACTER_BLOCK}};

        REQUIRE(save_art(folder, art, err));
        REQUIRE(save_png(dot(1, 1), scratch.file("63441.png"), err));
    }
    std::vector<Art> art()
    {
        std::vector<Art> out;

        REQUIRE_MESSAGE(load_art(folder, out, err), err);
        return out;
    }
    std::string list() const
    {
        std::ifstream in(scratch.file("art.toml"));

        return {std::istreambuf_iterator<char>(in), {}};
    }
    int files() const
    {
        return (int)std::distance(fs::directory_iterator(scratch.dir), {});
    }
};

} // namespace

TEST_CASE("a character gets a set of its own among the game's, and keeps it")
{
    Game game;
    InGame place;
    PictureSet there;

    REQUIRE(find_in_game(game.folder, "dwarf", CastAs::Character, place, game.err));
    CHECK(place.first == 0);
    CHECK(place.places == 28); /* 30 above the game's own pictures; two are taken */
    REQUIRE_MESSAGE(
            put_in_game(some_pictures(200), game.folder, "dwarf", CastAs::Character, "Old dwarf", place, game.err),
            game.err);
    CHECK(place.first == 62416);
    CHECK(place.name == "Old dwarf");
    CHECK(place.places == 27);
    REQUIRE(load_original(game.folder, 62416, there, game.err));
    CHECK(there == some_pictures(200));
    CHECK(game.files() == 5); /* nothing is left over */

    std::vector<Art> art = game.art();

    REQUIRE(art.size() == 4);
    CHECK(art[0].name == "Mercenary (M)");
    CHECK(art[1].light == ArtLight{.form = ArtForm::NoShadow, .flame = 7});
    CHECK(art[3].name == "Old dwarf");
    CHECK(art[3].kind == ArtKind::Character);
    CHECK(art[3].first == 62416);
    CHECK(art[3].count == CHARACTER_BLOCK);
    CHECK(art[3].figure == "dwarf");

    /* somebody calls him something else in Studio; then he is drawn anew */
    art[3].name = "Gimbal";
    REQUIRE(save_art(game.folder, art, game.err));
    REQUIRE(find_in_game(game.folder, "dwarf", CastAs::Character, place, game.err));
    CHECK(place.first == 62416);
    CHECK(place.name == "Gimbal");
    REQUIRE_MESSAGE(
            put_in_game(some_pictures(90), game.folder, "dwarf", CastAs::Character, "Old dwarf", place, game.err),
            game.err);
    CHECK(place.first == 62416);
    CHECK(place.name == "Gimbal");
    REQUIRE(load_original(game.folder, 62416, there, game.err));
    CHECK(there == some_pictures(90));
    CHECK(game.art().size() == 4);
    CHECK(game.art()[3].name == "Gimbal");
    CHECK(game.files() == 5);

    REQUIRE(put_in_game(some_pictures(10), game.folder, "elf", CastAs::Character, "Old dwarf", place, game.err));
    CHECK(place.first == 61392); /* the figure's file counts, not the name */
}

TEST_CASE("him in chains is a thing of the game, beside the character he is")
{
    Game game;
    InGame place;
    const auto chained = [](uint8_t red) {
        return PictureSet{{FIRST_CHAINED, dot(30, 30, red)}, {FIRST_CHAINED + 1, dot(31, 30, red)}};
    };
    const auto shows = [&game](int number, const Picture &p) {
        PictureSet there;

        REQUIRE_MESSAGE(load_original(game.folder, number, there, game.err), game.err);
        CHECK(there.at(0) == p);
    };

    REQUIRE(save_png(dot(1, 1), game.scratch.file(sprite_file(FIRST_NEW_SPRITE + 1)), game.err));
    REQUIRE(put_in_game(some_pictures(200), game.folder, "dwarf", CastAs::Character, "Dwarf", place, game.err));
    REQUIRE(find_in_game(game.folder, "dwarf", CastAs::InChains, place, game.err));
    CHECK(place.first == 0); /* the character of that figure is another one */
    CHECK(place.places == 1);
    REQUIRE_MESSAGE(
            put_in_game(chained(50), game.folder, "dwarf", CastAs::InChains, "Dwarf in chains", place, game.err),
            game.err);
    CHECK(place.first == FIRST_NEW_SPRITE + 2); /* the first two free ones in a row */
    shows(place.first, dot(30, 30, 50));
    shows(place.first + 1, dot(31, 30, 50));
    std::vector<Art> art = game.art();

    REQUIRE(art.size() == 5);
    CHECK(art[4].kind == ArtKind::Object);
    CHECK(art[4].count == 2);
    CHECK(art[4].figure == "dwarf");
    CHECK(art[4].light.form == ArtForm::Thing);

    /* each is drawn anew where it is */
    art[4].name = "Gimbal, caught";
    std::ranges::reverse(art);
    REQUIRE(save_art(game.folder, art, game.err));
    REQUIRE(put_in_game(chained(90), game.folder, "dwarf", CastAs::InChains, "Dwarf in chains", place, game.err));
    CHECK(place.first == FIRST_NEW_SPRITE + 2);
    CHECK(place.name == "Gimbal, caught");
    shows(place.first, dot(30, 30, 90));
    REQUIRE(find_in_game(game.folder, "dwarf", CastAs::Character, place, game.err));
    CHECK(place.first == 62416);
    CHECK(place.name == "Dwarf");
    CHECK(art_toml(game.art()) == art_toml(art));

    art.push_back({.name = "All of it", .first = FIRST_NEW_SPRITE + 4, .count = 30764});
    REQUIRE(save_art(game.folder, art, game.err));
    CHECK_FALSE(put_in_game(chained(90), game.folder, "elf", CastAs::InChains, "Elf", place, game.err));
    CHECK(game.err == "The game has no room for more pictures.");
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

TEST_CASE("Studio is told of new pictures by the list's time, also when the list stays the same")
{
    Game game;
    InGame place;

    REQUIRE(put_in_game(some_pictures(200), game.folder, "dwarf", CastAs::Character, "Dwarf", place, game.err));
    const std::string before = game.list();
    const fs::file_time_type past = fs::last_write_time(game.scratch.file("art.toml")) - std::chrono::hours(1);

    fs::last_write_time(game.scratch.file("art.toml"), past);
    REQUIRE(put_in_game(some_pictures(90), game.folder, "dwarf", CastAs::Character, "Dwarf", place, game.err));
    CHECK(game.list() == before);
    CHECK(fs::last_write_time(game.scratch.file("art.toml")) > past);
}

TEST_CASE("a character that can't be put into the game leaves it as it was")
{
    Game game;
    InGame place;
    const std::string before = game.list();

    SUBCASE("a picture can't be written")
    {
        fs::create_directories(game.scratch.dir / "62480.png.tmp" / "x");
        CHECK_FALSE(put_in_game(some_pictures(200), game.folder, "dwarf", CastAs::Character, "Dwarf", place, game.err));
        CHECK(game.files() == 3);
    }
    SUBCASE("the list can't be written")
    {
        fs::create_directories(game.scratch.dir / "art.toml.tmp" / "x");
        CHECK_FALSE(put_in_game(some_pictures(200), game.folder, "dwarf", CastAs::Character, "Dwarf", place, game.err));
        CHECK(game.files() == 3);
    }
    SUBCASE("there is no room")
    {
        std::vector<Art> art = game.art();

        art.push_back({.name = "All of it", .first = FIRST_NEW_SPRITE, .count = 30768});
        REQUIRE(save_art(game.folder, art, game.err));
        CHECK_FALSE(put_in_game(some_pictures(200), game.folder, "dwarf", CastAs::Character, "Dwarf", place, game.err));
        CHECK(game.err == "The game has no room for another character.");
        CHECK(game.files() == 2);
        CHECK(game.art().size() == 4);
        return;
    }
    CHECK_FALSE(game.err.empty());
    CHECK(place.first == 0);
    CHECK(game.list() == before);
}

TEST_CASE("a list of art that can't be read is not written over")
{
    Game game;
    InGame place;

    std::ofstream(game.scratch.file("art.toml")) << "art = [ [\"Lamp\", \"lamp\", 1, 1, 0] ]\n";
    CHECK_FALSE(find_in_game(game.folder, "dwarf", CastAs::Character, place, game.err));
    game.err.clear();
    CHECK_FALSE(put_in_game(some_pictures(200), game.folder, "dwarf", CastAs::Character, "Dwarf", place, game.err));
    CHECK(game.err.find("art.toml") != std::string::npos);
    CHECK(game.files() == 2);
    CHECK(game.list().find("lamp") != std::string::npos);
}

TEST_CASE("pictures that can't be replaced: it says how many are new already")
{
    Game game;
    InGame place;

    REQUIRE(put_in_game(some_pictures(200), game.folder, "dwarf", CastAs::Character, "Dwarf", place, game.err));
    fs::remove(game.scratch.file("62480.png"));
    fs::create_directories(game.scratch.dir / "62480.png" / "x");
    CHECK_FALSE(put_in_game(some_pictures(90), game.folder, "dwarf", CastAs::Character, "Dwarf", place, game.err));
    CHECK(game.err.find("(1 of 3 pictures were replaced)") != std::string::npos);
    CHECK(game.files() == 5); /* those that were there; none is lost and nothing is left over */
    CHECK(game.art().size() == 4);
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

TEST_CASE("the game's characters are those its list of art names, by number")
{
    Game g;
    std::vector<int> numbers;
    std::vector<Art> art = g.art();

    std::ranges::reverse(art);
    art.push_back({.name = "Wall of a mine", .kind = ArtKind::Wall, .first = 16336});
    REQUIRE(save_art(g.folder, art, g.err));
    for (const Art &a : characters_of_game(g.folder, g.err)) {
        numbers.push_back(a.first);
    }
    CHECK(numbers == std::vector{5072, 64464});
    CHECK(g.err.empty());

    std::ofstream(g.scratch.file("art.toml")) << "art = [";
    CHECK(characters_of_game(g.folder, g.err).empty());
    CHECK_FALSE(g.err.empty());
}
