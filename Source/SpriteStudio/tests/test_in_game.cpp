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
        REQUIRE(save_png(dot(1, 1), new_sprite(folder, 5072, "characters/mercenary_m/stand/up"), err));
        REQUIRE(save_png(dot(1, 1), new_sprite(folder, 64464, "characters/golem/stand/up"), err));
        REQUIRE(save_png(dot(1, 1), new_sprite(folder, 700, "things/lamp"), err));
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
    /* every file there is, whatever it is */
    int files() const
    {
        return (int)std::ranges::count_if(fs::recursive_directory_iterator(scratch.dir),
                                          [](const fs::directory_entry &e) { return e.is_regular_file(); });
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
    CHECK(place.places == 29); /* 30 above the game's own pictures; one is taken */
    REQUIRE_MESSAGE(
            put_in_game(some_pictures(200), game.folder, "dwarf", CastAs::Character, "Old dwarf", place, game.err),
            game.err);
    CHECK(place.first == 63440);
    CHECK(place.name == "Old dwarf");
    CHECK(place.places == 28);
    REQUIRE(load_original(game.folder, 63440, there, game.err));
    CHECK(there == some_pictures(200));
    CHECK(game.files() == 10); /* six, three pictures and what he is: nothing is left over */
    CHECK(fs::exists(game.scratch.dir / "characters/old_dwarf/stand/up.png"));
    CHECK(fs::exists(game.scratch.dir / "characters/old_dwarf/walk/up.1.png"));
    CHECK(game.sprites().names().at(63440) == "characters/old_dwarf");
    CHECK(game.sprites().names().size() == 4);
    CHECK(game.read("characters/old_dwarf/old_dwarf.toml") == "title = \"Old dwarf\"\nfigure = \"dwarf\"\n");

    /* somebody calls him something else, and another name for his folder; then he is drawn anew */
    game.write("characters/old_dwarf/old_dwarf.toml", "title = \"Gimbal\"\nfigure = \"dwarf\"\n");
    REQUIRE(rename_sprite(game.sprites(), "characters/old_dwarf", "characters/gimbal", game.err));
    REQUIRE(find_in_game(game.folder, "dwarf", CastAs::Character, place, game.err));
    CHECK(place.first == 63440);
    CHECK(place.name == "Gimbal");
    REQUIRE_MESSAGE(
            put_in_game(some_pictures(90), game.folder, "dwarf", CastAs::Character, "Old dwarf", place, game.err),
            game.err);
    CHECK(place.first == 63440);
    CHECK(place.name == "Gimbal");
    REQUIRE(load_original(game.folder, 63440, there, game.err));
    CHECK(there == some_pictures(90));
    CHECK(game.sprites().names().at(63440) == "characters/gimbal");
    CHECK(game.files() == 10);

    REQUIRE(put_in_game(some_pictures(10), game.folder, "elf", CastAs::Character, "Old dwarf", place, game.err));
    CHECK(place.first == 62416); /* the figure's file counts, not the name */
    CHECK(place.name == "Old dwarf");
    CHECK(game.sprites().names().at(62416) == "characters/old_dwarf");
    REQUIRE(put_in_game(some_pictures(10), game.folder, "gnome", CastAs::Character, "Old dwarf", place, game.err));
    CHECK(game.sprites().names().at(61392) == "characters/old_dwarf_2"); /* the name is taken */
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

    REQUIRE(save_png(dot(1, 1), new_sprite(game.folder, FIRST_NEW_SPRITE + 1), game.err));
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
    CHECK(place.name == "chained/dwarf");
    CHECK(game.sprites().names().at(place.first) == "things/chained/dwarf.north");
    CHECK(game.sprites().names().at(place.first + 1) == "things/chained/dwarf.east");
    CHECK(game.sprites().picture(place.first)->facts.figure == "dwarf");
    CHECK(game.sprites().picture(place.first + 1)->facts.light == ArtLight{.stand_y = 1});

    /* each is drawn anew where it is, whatever it is called now */
    REQUIRE(rename_sprite(game.sprites(), "things/chained/dwarf", "things/gimbal_caught", game.err));
    REQUIRE(put_in_game(chained(90), game.folder, "dwarf", CastAs::InChains, "Dwarf in chains", place, game.err));
    CHECK(place.first == FIRST_NEW_SPRITE + 2);
    CHECK(place.name == "gimbal_caught");
    shows(place.first, dot(30, 30, 90));
    REQUIRE(find_in_game(game.folder, "dwarf", CastAs::Character, place, game.err));
    CHECK(place.first == 63440);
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

TEST_CASE("Studio is told of new pictures by the list's time, also when the list stays the same")
{
    Game game;
    InGame place;

    REQUIRE(put_in_game(some_pictures(200), game.folder, "dwarf", CastAs::Character, "Dwarf", place, game.err));
    const std::string before = game.read(SPRITE_NUMBERS_FILE);
    const fs::file_time_type past = fs::last_write_time(game.scratch.file(SPRITE_NUMBERS_FILE)) - std::chrono::hours(1);

    fs::last_write_time(game.scratch.file(SPRITE_NUMBERS_FILE), past);
    REQUIRE(put_in_game(some_pictures(90), game.folder, "dwarf", CastAs::Character, "Dwarf", place, game.err));
    CHECK(game.read(SPRITE_NUMBERS_FILE) == before);
    CHECK(fs::last_write_time(game.scratch.file(SPRITE_NUMBERS_FILE)) > past);
}

TEST_CASE("a character that can't be put into the game leaves it as it was")
{
    Game game;
    InGame place;
    const std::string before = game.read(SPRITE_NUMBERS_FILE);

    SUBCASE("a picture can't be written")
    {
        fs::create_directories(game.scratch.dir / "characters/dwarf/walk/up.1.png.tmp/x");
        CHECK_FALSE(put_in_game(some_pictures(200), game.folder, "dwarf", CastAs::Character, "Dwarf", place, game.err));
        CHECK(game.files() == 6);
    }
    SUBCASE("the list can't be written")
    {
        fs::create_directories(game.scratch.dir / "numbers.toml.tmp/x");
        CHECK_FALSE(put_in_game(some_pictures(200), game.folder, "dwarf", CastAs::Character, "Dwarf", place, game.err));
        CHECK(game.files() == 6);
    }
    SUBCASE("there is no room")
    {
        const NumberedSprites before_it = game.sprites();

        /* a character in every set, and pictures in what is left after the last one */
        for (int nr = FIRST_NEW_SPRITE; nr <= ITEM_SPRITE_MAX;) {
            const bool set = nr + CHARACTER_BLOCK <= ITEM_SPRITE_MAX;

            if (!before_it.taken(nr)) {
                const std::string name = set ? "characters/c" + std::to_string(nr) + "/stand/up" : "";

                REQUIRE(save_png(dot(1, 1), new_sprite(game.folder, nr, name), game.err));
            }
            nr += set ? CHARACTER_BLOCK : 1;
        }
        const std::map<int, std::string> names = game.sprites().names();
        const int files = game.files();

        CHECK_FALSE(put_in_game(some_pictures(200), game.folder, "dwarf", CastAs::Character, "Dwarf", place, game.err));
        CHECK(game.err == "The game has no room for another character.");
        CHECK_FALSE(put_in_game(some_pictures(200), game.folder, "dwarf", CastAs::InChains, "Dwarf", place, game.err));
        CHECK(game.err == "The game has no room for more pictures.");
        CHECK(game.files() == files);
        CHECK(game.sprites().names() == names);
        return;
    }
    CHECK_FALSE(game.err.empty());
    CHECK(place.first == 0);
    CHECK(game.read(SPRITE_NUMBERS_FILE) == before);
}

TEST_CASE("numbers that can't be read are not written over")
{
    Game game;
    InGame place;

    game.write(SPRITE_NUMBERS_FILE, "1 = \"things/no_lamp\"\n");
    CHECK_FALSE(find_in_game(game.folder, "dwarf", CastAs::Character, place, game.err));
    game.err.clear();
    CHECK_FALSE(put_in_game(some_pictures(200), game.folder, "dwarf", CastAs::Character, "Dwarf", place, game.err));
    CHECK(game.err == game.folder + "/numbers.toml: 1: there is no picture things/no_lamp");
    CHECK(game.files() == 6);
    CHECK(game.read(SPRITE_NUMBERS_FILE).find("no_lamp") != std::string::npos);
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
    REQUIRE(load_original(game.folder, 63440, there, game.err));
    CHECK(there == some_pictures(200));
    CHECK(game.files() == 10); /* and nothing is left over */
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

TEST_CASE("the game's characters are the sprites in the folder for them, by number")
{
    Game g;
    std::vector<int> numbers;
    std::string names;

    REQUIRE(save_png(dot(1, 1), new_sprite(g.folder, 16336), g.err)); /* the wall of a mine: a set could begin there */
    for (const GameCharacter &a : characters_of_game(g.folder, g.err)) {
        numbers.push_back(a.first);
        names += a.name + ".";
    }
    CHECK(numbers == std::vector{5072, 64464});
    CHECK(names == "Mercenary (M).golem."); /* without a title it is the folder's name */
    CHECK(g.err.empty());

    g.write(SPRITE_NUMBERS_FILE, "5072 = ");
    CHECK(characters_of_game(g.folder, g.err).empty());
    CHECK_FALSE(g.err.empty());
}
