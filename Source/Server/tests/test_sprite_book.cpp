/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The pictures by name (Common/sprite_book.h): what a folder of files is read as, and what is refused. */

#include "core/server.h"
#include "doctest.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>

#include "Common/flags.h"
#include "Common/sprite_change.h"
#include "Common/sprite_numbers.h"

namespace {

namespace fs = std::filesystem;

/* a folder of sprites; what is in a picture does not matter to the book */
class Folder {
  public:
    Folder()
    {
        std::string name = (fs::temp_directory_path() / "sprite-book-XXXXXX").string();

        REQUIRE(mkdtemp(name.data()));
        path = name;
    }
    ~Folder()
    {
        fs::remove_all(path);
    }
    Folder(const Folder &) = delete;
    Folder &operator=(const Folder &) = delete;

    Folder &file(const std::string &name, const std::string &text = "")
    {
        fs::create_directories((path / name).parent_path());
        std::ofstream(path / name) << text;
        return *this;
    }
    Folder &pictures(std::initializer_list<const char *> names)
    {
        for (const char *name : names) {
            file(std::string(name) + ".png");
        }
        return *this;
    }
    /* all 392 of somebody who does not move while standing */
    Folder &character(const std::string &name)
    {
        for (int place = 0; place < CHARACTER_PLACES; place++) {
            const std::string file_name = character_place_name(place);

            if (place >= 64) {
                file(name + "/" + file_name + ".png");
            } else if (place % 8 == 0) {
                file(name + "/" + file_name.substr(0, file_name.rfind('.')) + ".png");
            }
        }
        return *this;
    }

    fs::path path;
};

SpriteBook read(const Folder &folder)
{
    SpriteBook book;
    std::string err;

    REQUIRE_MESSAGE(book.load(folder.path.string(), err), err);
    return book;
}

/* why the folder is refused, without the folder's own name */
std::string refused(const Folder &folder)
{
    SpriteBook book;
    std::string err;

    CHECK_FALSE(book.load(folder.path.string(), err));
    CHECK(book.pictures().empty());
    return err.starts_with(folder.path.string() + "/") ? err.substr(folder.path.string().size() + 1) : err;
}

const SpritePicture &picture(const SpriteBook &book, const std::string &name)
{
    const int at = book.find(name);

    REQUIRE_MESSAGE(at >= 0, name);
    return book.pictures()[(size_t)at];
}

/* the picture's full name; "" for none */
std::string name_at(const SpriteBook &book, int at)
{
    return at < 0 ? "" : book.pictures()[(size_t)at].name;
}

std::string low_of(const SpriteBook &book, const std::string &name)
{
    return name_at(book, picture(book, name).low);
}

} // namespace

TEST_CASE("sprite book: a file is a picture, and its path is its name")
{
    Folder folder;
    const SpriteBook book = read(folder.pictures({"items/potions/red", "ground/grass.1", "ground/grass.2"}));

    CHECK(book.pictures().size() == 3);
    CHECK(book.sprites().size() == 2);
    CHECK(picture(book, "items/potions/red").file == "items/potions/red");
    CHECK(book.find("items/potions/blue") == -1);
    CHECK(book.find("items/potions") == -1);
    CHECK(book.find("items/potions/red.1") == -1);
    CHECK(book.find("") == -1);

    Folder az;

    CHECK(read(az.pictures({"items/az_09"})).find("items/az_09") == 0);
}

TEST_CASE("sprite book: a name without a number is the first of several, and each knows the next")
{
    Folder folder;
    const SpriteBook book = read(folder.pictures({"items/sword.1", "items/sword.2", "items/sword.3"}));

    CHECK(picture(book, "items/sword").name == "items/sword.1");
    CHECK(name_at(book, picture(book, "items/sword.1").next) == "items/sword.2");
    CHECK(name_at(book, picture(book, "items/sword.2").next) == "items/sword.3");
    CHECK(picture(book, "items/sword.3").next == -1);
}

TEST_CASE("sprite book: ten and more pictures of a row are in the order of their numbers")
{
    Folder folder;

    for (int i = 1; i <= 11; i++) {
        folder.file("things/fire." + std::to_string(i) + ".png");
    }
    const SpriteBook book = read(folder);

    CHECK(name_at(book, picture(book, "things/fire.9").next) == "things/fire.10");
    CHECK(name_at(book, picture(book, "things/fire.10").next) == "things/fire.11");
}

TEST_CASE("sprite book: the parts of a sprite, and the one that is shown")
{
    Folder folder;

    folder.pictures(
                  {"things/door.open", "things/door.shut", "things/lamp.lit.1", "things/lamp.lit.2", "things/lamp.out"})
            .file("things/door.toml", "shows = \"shut\"\n");
    const SpriteBook book = read(folder);

    CHECK(picture(book, "things/door").name == "things/door.shut");
    CHECK(picture(book, "things/door.open").next == -1);
    CHECK(picture(book, "things/lamp.lit").name == "things/lamp.lit.1");
    CHECK(name_at(book, picture(book, "things/lamp.lit.1").next) == "things/lamp.lit.2");
    CHECK(picture(book, "things/lamp.lit.2").next == -1); /* not the lamp that is out */
}

TEST_CASE("sprite book: the low picture never stands for the sprite where another does")
{
    Folder folder;
    const SpriteBook book = read(folder.pictures({"things/lamp.low", "things/lamp.out"}));

    CHECK(picture(book, "things/lamp").name == "things/lamp.out");
}

TEST_CASE("sprite book: what is drawn while walls are hidden")
{
    Folder folder;

    folder.pictures({"scenery/stone", "scenery/stone.low", "scenery/lava", "scenery/bush", "things/rock.1",
                     "things/rock.2", "things/rock.low", "things/fire.1", "things/fire.2", "things/fire.low.1",
                     "things/fire.low.2"})
            .file("scenery/lava.toml", "low = \"scenery/stone.low\"\n");
    const SpriteBook book = read(folder);

    CHECK(low_of(book, "scenery/stone") == "scenery/stone.low");
    CHECK(low_of(book, "scenery/stone.low") == "scenery/stone.low");
    CHECK(low_of(book, "scenery/lava") == "scenery/stone.low");
    CHECK(low_of(book, "scenery/bush") == "scenery/bush");
    CHECK(low_of(book, "things/rock.2") == "things/rock.low"); /* each stage of a mine's wall */
    CHECK(low_of(book, "things/fire.2") == "things/fire.low.2");
}

TEST_CASE("sprite book: a line says which low picture a part has instead of its sprite's")
{
    Folder folder;

    folder.pictures({"things/lamp.lit", "things/lamp.out", "things/lamp.low"})
            .file("things/lamp.toml", "low = \"things/lamp.out\"\nlit.low = \"things/lamp.low\"\nlow.flame = 0\n");
    const SpriteBook book = read(folder);

    CHECK(low_of(book, "things/lamp.lit") == "things/lamp.low");
    CHECK(low_of(book, "things/lamp.out") == "things/lamp.out");
    CHECK(low_of(book, "things/lamp.low") == "things/lamp.low"); /* nothing is lower than that */
    CHECK(picture(book, "things/lamp.low").facts.light.flame == 0);
}

TEST_CASE("sprite book: the lines of a sprite are those of all its pictures, unless a part has its own")
{
    Folder folder;

    folder.pictures(
                  {"things/door.shut", "things/door.open", "things/lamp.lit.1", "things/lamp.lit.2", "things/lamp.out"})
            .file("things/door.toml", "title = \"Orange door\"\nblocks = \"way and sight\"\n"
                                      "light = \"door north-south\"\nopen.light = \"fence west-east\"\n"
                                      "open.stands_at = [-10, 1]\nopen.blocks = \"nothing\"\n")
            .file("things/lamp.toml", "lit.flame = 12\nlit.2.flame = 14\nlight = \"wall\"\nout.light = "
                                      "\"thing\"\nsways = \"plant\"\nfigure = \"imp\"\n");
    const SpriteBook book = read(folder);
    const SpriteFacts shut = picture(book, "things/door.shut").facts, open = picture(book, "things/door.open").facts;

    CHECK(shut.title == "Orange door");
    CHECK(open.title == "Orange door");
    CHECK(shut.blocks == (uint32_t)(MF_MOVEBLOCK | MF_SIGHTBLOCK));
    CHECK(open.blocks == 0);
    CHECK(shut.light == ArtLight{ArtForm::DoorX, -1, 0, 0});
    CHECK(open.light == ArtLight{ArtForm::FenceY, -1, -10, 1});
    CHECK(picture(book, "things/lamp.lit.1").facts.light.flame == 12);
    CHECK(picture(book, "things/lamp.lit.2").facts.light.flame == 14);
    CHECK(picture(book, "things/lamp.out").facts.light.flame == -1);
    CHECK(picture(book, "things/lamp.lit.1").facts.light.form == ArtForm::Wall);
    CHECK(picture(book, "things/lamp.out").facts.light.form == ArtForm::Thing);
    CHECK(picture(book, "things/lamp.out").facts.sways == SpriteSway::Plant);
    CHECK(picture(book, "things/lamp.out").facts.figure == "imp");
}

TEST_CASE("sprite book: a tree sways, its stump does not")
{
    Folder folder;
    const SpriteBook book =
            read(folder.pictures({"scenery/tree", "scenery/tree.low"}).file("scenery/tree.toml", "sways = \"tree\"\n"));

    CHECK(picture(book, "scenery/tree").facts.sways == SpriteSway::Tree);
    CHECK(picture(book, "scenery/tree.low").facts.sways == SpriteSway::None);
}

TEST_CASE("sprite book: a variant has the pictures and lines of its base, but for its own")
{
    Folder folder;

    folder.pictures({"scenery/stone", "scenery/stone.low", "scenery/snowy_stone"})
            .file("scenery/stone.toml", "title = \"Stone\"\nlight = \"wall\"\nblocks = \"way\"\n")
            .file("scenery/snowy_stone.toml", "variant_of = \"scenery/stone\"\ntitle = \"Snowy stone\"\n")
            .file("scenery/icy_stone.toml", "variant_of = \"scenery/snowy_stone\"\nblocks = \"sight\"\n");
    const SpriteBook book = read(folder);
    const SpritePicture snowy = picture(book, "scenery/snowy_stone"), icy = picture(book, "scenery/icy_stone");

    CHECK(snowy.file == "scenery/snowy_stone");
    CHECK(picture(book, "scenery/snowy_stone.low").file == "scenery/stone.low");
    CHECK(low_of(book, "scenery/snowy_stone") == "scenery/snowy_stone.low");
    CHECK(snowy.facts.title == "Snowy stone");
    CHECK(snowy.facts.blocks == (uint32_t)MF_MOVEBLOCK);
    CHECK(snowy.facts.light.form == ArtForm::Wall);
    CHECK(icy.file == "scenery/snowy_stone"); /* a variant of a variant */
    CHECK(icy.facts.title == "Snowy stone");
    CHECK(icy.facts.blocks == (uint32_t)MF_SIGHTBLOCK);
}

TEST_CASE("sprite book: a variant's part is its own when one picture stands against a row")
{
    Folder folder;

    folder.pictures({"things/fire.1", "things/fire.2", "things/cold_fire"})
            .file("things/cold_fire.toml", "variant_of = \"things/fire\"\n");
    const SpriteBook book = read(folder);

    CHECK(picture(book, "things/cold_fire").file == "things/cold_fire");
    CHECK(book.find("things/cold_fire.2") == -1);
}

TEST_CASE("sprite book: the names of a character's pictures, by their places")
{
    CHECK(character_place_name(0) == "stand/up.1");
    CHECK(character_place_name(63) == "stand/rightdown.8");
    CHECK(character_place_name(64) == "walk/up.1");
    CHECK(character_place_name(127) == "walk/rightdown.8");
    CHECK(character_place_name(128) == "turn/up_to_leftup.1");
    CHECK(character_place_name(191) == "turn/rightdown_to_down.4");
    CHECK(character_place_name(192) == "attack/up.1");
    CHECK(character_place_name(200) == "attack/down.1");
    CHECK(character_place_name(224) == "pick_up/up.1");
    CHECK(character_place_name(447) == "skill/right.8");
    CHECK(character_place_name(448).empty());
    CHECK(character_place_name(-1).empty());
}

TEST_CASE("sprite book: a character is a folder, and one picture stands for all")
{
    Folder folder;

    folder.character("characters/imp").file("characters/imp/imp.toml", "title = \"Imp\"\nfigure = \"imp\"\n");
    const SpriteBook book = read(folder);

    REQUIRE(book.sprites().size() == 1);
    CHECK(book.pictures().size() == 1);
    CHECK(picture(book, "characters/imp").file == "characters/imp/stand/up");
    CHECK(picture(book, "characters/imp").facts.title == "Imp");
    const std::vector<std::string> &set = book.sprites()[0].set;

    REQUIRE(set.size() == (size_t)CHARACTER_PLACES);
    CHECK(set[8] == "characters/imp/stand/down");
    CHECK(set[9].empty()); /* it does not move while it stands */
    CHECK(set[64] == "characters/imp/walk/up.1");
    CHECK(set[447] == "characters/imp/skill/right.8");
}

TEST_CASE("sprite book: a character that moves while it stands has eight pictures for it")
{
    Folder folder;

    folder.character("characters/flame");
    fs::remove(folder.path / "characters/flame/stand/up.png");
    for (int i = 1; i <= 8; i++) {
        folder.file("characters/flame/stand/up." + std::to_string(i) + ".png");
    }
    CHECK(read(folder).sprites()[0].set[7] == "characters/flame/stand/up.8");

    fs::remove(folder.path / "characters/flame/stand/up.5.png");
    CHECK(read(folder).sprites()[0].set[4].empty()); /* one it lacks is not drawn */
}

TEST_CASE("sprite book: a character need not have all its pictures, but one")
{
    Folder folder, empty;
    const SpriteBook book = read(folder.pictures({"characters/imp/walk/up.3"}));

    CHECK(picture(book, "characters/imp").name == "characters/imp");
    REQUIRE(book.sprites()[0].set.size() == (size_t)CHARACTER_PLACES);
    CHECK(book.sprites()[0].set[66] == "characters/imp/walk/up.3");
    CHECK(book.sprites()[0].set[0].empty());
    CHECK(refused(empty.file("characters/imp/imp.toml", "title = \"Imp\"\n")) ==
          "characters/imp/imp.toml: it has no picture");
}

TEST_CASE("sprite book: what lies in a folder with a dot before its name is not read, nor is the file of numbers")
{
    Folder folder;
    const SpriteBook book = read(folder.pictures({"things/lamp", ".removed/things/Old Lamp", "things/.old/lamp"})
                                         .file("things/README.MD", "Lamps and such"));

    CHECK(book.pictures().size() == 1);
}

TEST_CASE("sprite book: a part may say that it has nothing of what the sprite has")
{
    Folder folder;
    const SpriteBook book = read(folder.pictures({"things/tree", "things/tree.cut"})
                                         .file("things/tree.toml", "sways = \"tree\"\nflame = 0\nplays = 6\n"
                                                                   "cut.sways = \"no\"\ncut.flame = -1\n"));

    CHECK(picture(book, "things/tree").facts.sways == SpriteSway::Tree);
    CHECK(picture(book, "things/tree").facts.light.flame == 0);
    CHECK(picture(book, "things/tree").facts.plays == 6);
    CHECK(picture(book, "things/tree.cut").facts.sways == SpriteSway::None);
    CHECK(picture(book, "things/tree.cut").facts.light.flame == -1);
}

TEST_CASE("sprite book: a variant of a character has the pictures it does not bring from its base")
{
    Folder folder;

    folder.character("characters/imp")
            .pictures({"characters/red_imp/stand/up"})
            .file("characters/imp/imp.toml", "title = \"Imp\"\nfigure = \"imp\"\n")
            .file("characters/red_imp/red_imp.toml", "variant_of = \"characters/imp\"\n");
    const SpriteBook book = read(folder);
    const std::vector<std::string> &set = book.sprites()[1].set;

    CHECK(picture(book, "characters/red_imp").file == "characters/red_imp/stand/up");
    REQUIRE(set.size() == (size_t)CHARACTER_PLACES);
    CHECK(set[8] == "characters/imp/stand/down");
    CHECK(set[64] == "characters/imp/walk/up.1");
    CHECK(picture(book, "characters/red_imp").facts.title == "Imp");
    CHECK(picture(book, "characters/imp").facts.figure == "imp");
    CHECK(picture(book, "characters/red_imp").facts.figure.empty()); /* nobody draws it from there */
}

TEST_CASE("sprite book: a variant that brings one picture of standing does not move while it stands")
{
    Folder folder;

    folder.character("characters/flame");
    for (const char *facing : {"up", "down"}) {
        fs::remove(folder.path / "characters/flame/stand" / (std::string(facing) + ".png"));
        for (int i = 1; i <= 8; i++) {
            folder.file(std::string("characters/flame/stand/") + facing + "." + std::to_string(i) + ".png");
        }
    }
    folder.pictures({"characters/ember/stand/up"})
            .file("characters/ember/ember.toml", "variant_of = \"characters/flame\"\n");
    const std::vector<std::string> set = read(folder).sprites()[0].set;

    REQUIRE(set.size() == (size_t)CHARACTER_PLACES);
    CHECK(set[0] == "characters/ember/stand/up");
    CHECK(set[1].empty());
    CHECK(set[9] == "characters/flame/stand/down.2");
}

TEST_CASE("sprite book: pictures that are refused")
{
    const auto why = [](std::initializer_list<const char *> names) {
        Folder folder;

        return refused(folder.pictures(names));
    };
    const std::string form = ": a picture is NAME.png, NAME.PART.png, NAME.1.png or NAME.PART.1.png, with small "
                             "letters, digits and _ in the names";
    const std::string kind = ": it belongs into one of the folders ground, scenery, things, items, icons, effects, "
                             "interface, characters";

    CHECK(why({"things/Door"}) == "things/Door.png" + form);
    CHECK(why({"things/red door"}) == "things/red door.png" + form);
    CHECK(why({"things/door.1.open"}) == "things/door.1.open.png" + form);
    CHECK(why({"things/door.open.wide"}) == "things/door.open.wide.png" + form);
    CHECK(why({"things/door.0"}) == "things/door.0.png" + form);
    CHECK(why({"things/door.01"}) == "things/door.01.png" + form);
    CHECK(why({"things/door.1000"}) == "things/door.1000.png" + form);
    CHECK(why({"things/door.100"}).starts_with("things/door.100.png: the one before it is missing"));
    CHECK(why({"things/door..open"}) == "things/door..open.png" + form);
    CHECK(why({"things/.open"}) == "things/.open.png" + form);
    CHECK(why({"things/door.9a"}) == "things/door.9a.png" + form);
    CHECK(why({"Things/door"}) == "Things/door.png" + form);
    CHECK(why({"old.things/door"}) == "old.things/door.png" + form);
    CHECK(why({"door"}) == "door.png" + kind);
    CHECK(why({"doors/red"}) == "doors/red.png" + kind);
    CHECK(why({"ground/grass.1", "ground/grass.3"}) ==
          "ground/grass.3.png: the one before it is missing: ground/grass.2.png");
    CHECK(why({"ground/grass.2"}) == "ground/grass.2.png: the one before it is missing: ground/grass.1.png");
    CHECK(why({"ground/grass", "ground/grass.1"}) == "ground/grass.png: it is there with a number and without one");
    CHECK(why({"characters/imp/dance/up.1"}) == "characters/imp/dance/up.1.png: a character has no such picture "
                                                "(stand/up, walk/up.1, turn/up_to_leftup.1, attack/up.1)");
    CHECK(why({"characters/imp/walk/up"}).starts_with("characters/imp/walk/up.png: a character has no such picture"));
    CHECK(why({"characters/imp"}).starts_with("characters/imp.png: a character has no such picture"));
    CHECK(why({"characters/imp/stand/up", "characters/imp/stand/up.1"}) ==
          "characters/imp/stand/up.png: it is there with a number and without one");

    /* the server tells the clients the names: they have to fit its message */
    const std::string fits = "things/" + std::string(SPRITE_NAME_MAX - 7, 'x');
    const std::string who = "characters/" + std::string(SPRITE_NAME_MAX - 11, 'x');

    Folder good;
    SpriteBook book;
    std::string err;

    good.pictures({fits.c_str(), (who + "/turn/up_to_leftup.1").c_str()}); /* a character's name is its folder's */
    CHECK_MESSAGE(book.load(good.path.string(), err), err);
    CHECK(why({(fits + "x").c_str()}) == fits + "x.png: the name is longer than 63 letters");
    CHECK(why({(who + "x/stand/up").c_str()}) == who + "x/stand/up.png: the name is longer than 63 letters");
}

TEST_CASE("sprite book: lines that are refused")
{
    const auto why = [](const std::string &line, const char *file = "things/door.toml") {
        Folder folder;

        folder.pictures({"things/door.shut", "things/door.open"}).character("characters/imp");
        return refused(folder.file(file, line + "\n"));
    };

    CHECK(why("colour = \"red\"") == "things/door.toml: colour: there is no such line");
    CHECK(why("half.light = \"wall\"") == "things/door.toml: half.light: it has no picture half");
    CHECK(why("light = \"walls\"") ==
          "things/door.toml: light: expected thing, wall, window, arch, no shadow, a door or a fence");
    CHECK(why("blocks = \"all\"") == "things/door.toml: blocks: expected nothing, way, sight or way and sight");
    CHECK(why("flame = 256") == "things/door.toml: flame: expected the row of a picture, 0 to 255, or -1 for none");
    CHECK(why("stands_at = [1]") == "things/door.toml: stands_at: expected two numbers from -64 to 64");
    CHECK(why("stands_at = [65, 0]") == "things/door.toml: stands_at: expected two numbers from -64 to 64");
    CHECK(why("stands_at = [-65, 0]") == "things/door.toml: stands_at: expected two numbers from -64 to 64");
    CHECK(why("stands_at = [0, 65]") == "things/door.toml: stands_at: expected two numbers from -64 to 64");
    CHECK(why("stands_at = [0, -65]") == "things/door.toml: stands_at: expected two numbers from -64 to 64");
    CHECK(why("flame = -2") == "things/door.toml: flame: expected the row of a picture, 0 to 255, or -1 for none");
    CHECK(why("title = \"\"") == "things/door.toml: title: expected a text");
    CHECK(why("low = \"\"") == "things/door.toml: low: expected the name of a picture");
    CHECK(why("variant_of = \"\"") == "things/door.toml: variant_of: expected the name of a sprite");
    CHECK(why("variant_of = 3") == "things/door.toml: variant_of: expected the name of a sprite");
    CHECK(why("sways = \"\"") == "things/door.toml: sways: expected tree, bush, plant or no");
    CHECK(why("title = 3") == "things/door.toml: title: expected a text");
    CHECK(why("shows = \"ajar\"") == "things/door.toml: shows: it has no part ajar");
    CHECK(why("open.shows = \"open\"") == "things/door.toml: open.shows: it is said for the whole sprite");
    CHECK(why("low = \"things/wall.low\"") == "things/door.toml: low: there is no picture things/wall.low");
    CHECK(why("low = 7") == "things/door.toml: low: expected the name of a picture");
    CHECK(why("light") == "things/door.toml: line 1: expected = after light");
    CHECK(why("variant_of = \"things/gate\"") == "things/door.toml: variant_of: there is no sprite things/gate");
    CHECK(why("variant_of = \"things/door\"") == "things/door.toml: variant_of: it is a variant of itself");
    CHECK(why("variant_of = \"characters/imp\"") ==
          "things/door.toml: variant_of: a character's is a character, and nothing else's is");
    CHECK(why("title = \"Gate\"", "things/gate.toml") == "things/gate.toml: it has no picture");
    CHECK(why("title = \"Imp\"", "characters/imp/devil.toml") ==
          "characters/imp/devil.toml: a character's file is in its folder and has its name");
    CHECK(why("variant_of = \"things/door\"", "doors/red.toml").starts_with("doors/red.toml: it belongs into one"));
    CHECK(why("variant_of = \"things/door\"", "things/door.open.toml") ==
          "things/door.open.toml: a sprite's file is NAME.toml, with small letters, digits and _ in the name");
}

TEST_CASE("sprite book: a floor may twinkle, and be painted with a mix or a pattern of its pictures")
{
    Folder folder;

    folder.pictures({"ground/moss.1", "ground/moss.2", "ground/tiles.1", "ground/tiles.2", "ground/tiles.3",
                     "ground/tiles.4", "ground/sand"});
    folder.file("ground/moss.toml", "paint = \"random\"\ntwinkles = \"yes\"\n");
    folder.file("ground/tiles.toml", "paint = \"pattern\"\n");
    const SpriteBook book = read(folder);

    CHECK(picture(book, "ground/moss").facts.paint == SpritePaint::Random);
    CHECK(picture(book, "ground/moss.2").facts.twinkles);
    CHECK(picture(book, "ground/tiles").facts.paint == SpritePaint::Pattern);
    CHECK_FALSE(picture(book, "ground/tiles").facts.twinkles);
    CHECK(picture(book, "ground/sand").facts == SpriteFacts{});

    folder.pictures({"ground/tiles.5"});
    CHECK(refused(folder) == "ground/tiles.toml: paint: a pattern is a square of 4, 9, 16 ... pictures, not of 5");
    folder.file("ground/tiles.toml", "paint = \"mixed\"\n");
    CHECK(refused(folder) == "ground/tiles.toml: paint: expected one, random or pattern");
    folder.file("ground/tiles.toml", "twinkles = 1\n");
    CHECK(refused(folder) == "ground/tiles.toml: twinkles: expected yes or no");
}

TEST_CASE("sprite book: a sprite may be lowered on an item players can look at")
{
    Folder folder;

    folder.pictures({"things/rock.1", "things/rock.2", "things/rock.low", "things/wall", "things/wall.low"});
    folder.file("things/rock.toml", "low_as_item = \"yes\"\n");
    const SpriteBook book = read(folder);

    CHECK(picture(book, "things/rock.2").facts.low_as_item);
    CHECK_FALSE(picture(book, "things/wall").facts.low_as_item);
    folder.file("things/rock.toml", "low_as_item = \"low\"\n");
    CHECK(refused(folder) == "things/rock.toml: low_as_item: expected yes or no");
}

TEST_CASE("sprite book: how many of a pattern's pictures lie side by side")
{
    CHECK(pattern_side(4) == 2);
    CHECK(pattern_side(9) == 3);
    CHECK(pattern_side(16) == 4);
    for (const int none : {0, 1, 2, 3, 5, 8, 10, 15, 17}) {
        CHECK(pattern_side(none) == 0);
    }
}

TEST_CASE("sprite book: a mirror says which way it looks and where its glass is")
{
    Folder folder;
    const auto why = [&folder](const std::string &lines) {
        return refused(folder.file("things/mirror.toml", lines + "\n"));
    };

    folder.pictures({"things/mirror"});
    folder.file("things/mirror.toml", "mirror = \"south\"\nglass = [[8, 31, 51], [9, 30, 30]]\nimage_at = [-10, 12]\n");
    const SpriteBook book = read(folder);
    const SpriteMirror &mirror = picture(book, "things/mirror").facts.mirror;

    CHECK(mirror.looks == SpriteMirror::South);
    CHECK(mirror.glass == std::vector<SpriteMirror::Column>{{8, 31, 51}, {9, 30, 30}});
    CHECK(mirror.image_x == -10);
    CHECK(mirror.image_y == 12);

    const std::string columns =
            "things/mirror.toml: glass: expected the columns of the glass, each [column, first row, last row]";
    CHECK(why("mirror = \"west\"") ==
          "things/mirror.toml: mirror: it needs a line glass, which says where the glass is");
    CHECK(why("mirror = \"north\"") == "things/mirror.toml: mirror: expected west, south or no");
    CHECK(why("glass = 8") == columns);
    CHECK(why("glass = [8, 31, 51]") == columns);
    CHECK(why("glass = [[8, 31]]") == columns);
    CHECK(why("glass = [[8, 31, 256]]") == columns);
    CHECK(why("glass = [[8, 51, 31]]") == columns); /* upside down */
    CHECK(why("image_at = [0, 65]") == "things/mirror.toml: image_at: expected two numbers from -64 to 64");
}

TEST_CASE("sprite book: variants that go in a circle are refused")
{
    Folder folder;

    folder.pictures({"things/a", "things/b"})
            .file("things/a.toml", "variant_of = \"things/b\"\n")
            .file("things/b.toml", "variant_of = \"things/a\"\n");
    CHECK(refused(folder) == "things/a.toml: variant_of: it is a variant of itself");
}

TEST_CASE("sprite book: a folder that is not there is refused")
{
    SpriteBook book;
    std::string err;

    CHECK_FALSE(book.load("/nowhere/sprites", err));
    CHECK(err.starts_with("/nowhere/sprites: "));
}

TEST_CASE("sprite facts: the lines that say what a sprite is, and no more of them than are needed")
{
    Folder folder;
    const auto lines = [&folder](const std::string &part, const SpriteFacts &facts, size_t which = 0) {
        return sprite_text(with_facts(read(folder).sprites()[which], part, facts));
    };

    folder.pictures({"things/gate.shut", "things/gate.open"}).file("things/gate.toml", "shows = \"shut\"\n");
    CHECK(lines("", {}) == "shows = \"shut\"\n"); /* what goes without saying */
    CHECK(lines("", {.light = {.form = ArtForm::Wall, .flame = 3}}) ==
          "shows = \"shut\"\nlight = \"wall\"\nflame = 3\n");
    CHECK(lines("open", {.blocks = MF_MOVEBLOCK, .sways = SpriteSway::Bush}) ==
          "shows = \"shut\"\nopen.blocks = \"way\"\nopen.sways = \"bush\"\n");
    CHECK(lines("", {.light = {.stand_x = -3, .stand_y = 4}, .plays = 2}) ==
          "shows = \"shut\"\nstands_at = [-3, 4]\nplays = 2\n");
    CHECK(lines("", {.low_as_item = true}) == "shows = \"shut\"\nlow_as_item = \"yes\"\n");
    CHECK(lines("", {.twinkles = true, .paint = SpritePaint::Random}) ==
          "shows = \"shut\"\ntwinkles = \"yes\"\npaint = \"random\"\n");
    CHECK(lines("", {.mirror = {SpriteMirror::West, -10, 10, {{8, 31, 51}, {9, 31, 51}}}}) ==
          "shows = \"shut\"\nmirror = \"west\"\nglass = [[8, 31, 51], [9, 31, 51]]\nimage_at = [-10, 10]\n");

    folder.file("things/gate.toml", "light = \"wall\"\nshows = \"shut\"\nopen.light = \"thing\"\n");
    CHECK(lines("", {.light = {.form = ArtForm::Arch}}) ==
          "light = \"arch\"\nshows = \"shut\"\nopen.light = \"thing\"\n"); /* the line keeps its place */
    CHECK(lines("open", {.light = {.form = ArtForm::Wall}}) == "light = \"wall\"\nshows = \"shut\"\n");
    CHECK(lines("open", {}) == "light = \"wall\"\nshows = \"shut\"\nopen.light = \"thing\"\n");

    folder.pictures({"things/red_gate.shut"}).file("things/red_gate.toml", "variant_of = \"things/gate\"\n");
    CHECK(lines("", {.light = {.form = ArtForm::Wall}}, 1) == "variant_of = \"things/gate\"\n"); /* as its base */
    CHECK(lines("", {}, 1) == "variant_of = \"things/gate\"\nlight = \"thing\"\n");
}

namespace {

/* the sprites of the folder, with these numbers as far as they are given */
NumberedSprites numbered(const Folder &folder, const std::map<int, std::string> &known = {})
{
    NumberedSprites sprites;
    std::string err;

    REQUIRE_MESSAGE(sprites.load(folder.path.string(), err, known), err);
    return sprites;
}

/* the text of a file, "-" if there is none */
std::string text_of(const Folder &folder, const std::string &name)
{
    std::ifstream in(folder.path / name);

    return in ? std::string(std::istreambuf_iterator<char>(in), {}) : "-";
}

/* every file below the folder */
std::set<std::string> files_in(const Folder &folder)
{
    std::set<std::string> out;

    for (const auto &e : fs::recursive_directory_iterator(folder.path)) {
        if (e.is_regular_file()) {
            out.insert(fs::relative(e.path(), folder.path).generic_string());
        }
    }
    return out;
}

} // namespace

TEST_CASE("sprite numbers: which picture a number has")
{
    Folder folder;
    const NumberedSprites sprites =
            numbered(folder.pictures({"things/lamp", "things/lamp.lit.1", "things/lamp.lit.2", "ground/moss.1"}),
                     {{5, "things/lamp"}, {6, "things/lamp.lit.2"}, {65535, "ground/moss.1"}});

    CHECK(sprites.file(6) == "things/lamp.lit.2");
    CHECK(sprites.path(6) == folder.path.string() + "/things/lamp.lit.2.png");
    CHECK(sprites.picture(5)->name == "things/lamp");
    CHECK(sprites.all() == std::vector<int>{5, 6, 65535, 65536});
    CHECK(sprites.number_of("things/lamp") == 5);
    CHECK(sprites.number_of("ground/moss") == 65535); /* the first of several stands for the sprite */
    CHECK(sprites.number_of("things/lamp.lit.1") == 65536);
    CHECK(sprites.number_of("things/rug") == 0);
    CHECK(sprites.end() == 65537);
    for (const int none : {-1, 0, 4, 7, 65537, 1000000}) {
        CAPTURE(none);
        CHECK(sprites.file(none).empty());
        CHECK(sprites.path(none).empty());
        CHECK(sprites.picture(none) == nullptr);
        CHECK_FALSE(sprites.is_character(none));
    }
}

TEST_CASE("sprite numbers: the picture some steps on in the row, the low one, and what a number is")
{
    Folder folder;
    const NumberedSprites sprites =
            numbered(folder.pictures({"items/sword.1", "items/sword.2", "items/sword.3", "things/pillar",
                                      "things/pillar.low", "characters/imp/stand/up", "characters/imp/walk/up.1"})
                             .file("things/pillar.toml", "light = \"wall\"\n"),
                     {{7, "items/sword.1"},
                      {5, "items/sword.2"},
                      {9, "items/sword.3"},
                      {8, "things/pillar"},
                      {3, "things/pillar.low"},
                      {2000, "characters/imp"}});

    CHECK(sprites.after(7, 0) == 7);
    CHECK(sprites.after(7, 1) == 5); /* by the name, whatever the numbers are */
    CHECK(sprites.after(7, 2) == 9);
    CHECK(sprites.after(7, 3) == 9); /* never the picture of something else */
    CHECK(sprites.after(5, 1) == 9);
    CHECK(sprites.after(8, 1) == 8);
    CHECK(sprites.after(2000, 1) == 2000);
    CHECK(sprites.after(6, 1) == 6);
    CHECK(sprites.after(0, 1) == 0);

    CHECK(sprites.low(8) == 3);
    CHECK(sprites.low(3) == 3);
    CHECK(sprites.low(7) == 7);
    CHECK(sprites.low(2064) == 2064);
    CHECK(sprites.low(6) == 6);

    CHECK(sprites.facts(8).light.form == ArtForm::Wall);
    CHECK(sprites.facts(7) == SpriteFacts{});
    CHECK(sprites.facts(6) == SpriteFacts{});
    CHECK(sprites.facts(-1) == SpriteFacts{});
}

TEST_CASE("sprite numbers: a tree is what lies in the folder of trees")
{
    Folder folder;
    const NumberedSprites sprites =
            numbered(folder.pictures({"scenery/trees/oak", "scenery/trees/oak.low", "scenery/trees_of_stone",
                                      "scenery/walls/oak", "characters/imp/stand/up"}),
                     {{4, "scenery/trees/oak"},
                      {5, "scenery/trees/oak.low"},
                      {6, "scenery/trees_of_stone"},
                      {7, "scenery/walls/oak"},
                      {2000, "characters/imp"}});

    CHECK(sprites.is_tree(4));
    CHECK(sprites.is_tree(5));
    for (int other : {6, 7, 2000, 99, 0, -1}) {
        CHECK_FALSE(sprites.is_tree(other));
    }
}

TEST_CASE("sprite numbers: every picture has one, the characters after all others, each with all his places")
{
    Folder folder;
    NumberedSprites sprites;
    std::string err;

    folder.pictures({"characters/imp/stand/up", "characters/imp/walk/up.3", "things/lamp.lit.1", "things/lamp.lit.2",
                     "characters/ape/stand/up", "ground/moss"});
    REQUIRE_MESSAGE(sprites.load(folder.path.string(), err), err);
    CHECK(sprites.all().size() == 6);
    std::set<int> others;
    for (const char *name : {"things/lamp.lit.1", "things/lamp.lit.2", "ground/moss"}) {
        INFO(name);
        others.insert(sprites.number_of(name));
        CHECK(sprites.file(sprites.number_of(name)) == name);
        CHECK(sprites.names().at(sprites.number_of(name)) == name);
        CHECK_FALSE(sprites.is_character(sprites.number_of(name)));
    }
    CHECK(others == std::set<int>{1, 2, 3});
    const int ape = sprites.number_of("characters/ape"), imp = sprites.number_of("characters/imp");

    CHECK(std::min(ape, imp) == 4);
    CHECK(std::abs(ape - imp) == CHARACTER_PLACES);
    CHECK(sprites.file(imp) == "characters/imp/stand/up");
    CHECK(sprites.file(imp + 66) == "characters/imp/walk/up.3");
    CHECK(sprites.picture(imp + 66)->name == "characters/imp");
    CHECK(sprites.file(imp + 1).empty());
    CHECK(sprites.is_character(imp + 1)); /* he has no picture there, but it is his */
    CHECK(sprites.is_character(imp + CHARACTER_PLACES - 1));
    CHECK(sprites.names().size() == 5);
    CHECK(sprites.end() == 4 + 2 * CHARACTER_PLACES);
    CHECK_FALSE(sprites.is_character(sprites.end()));
    CHECK(sprites.file(sprites.end()).empty());

    folder.file("things/lamp.toml", "light = \"no such thing\"\n");
    CHECK_FALSE(sprites.load(folder.path.string(), err));
    CHECK(err.find("things/lamp.toml") != std::string::npos);
    CHECK(sprites.end() == 1); /* nothing is left of it */
    CHECK(sprites.number_of("ground/moss") == 0);
}

TEST_CASE("sprite numbers: what has one keeps it, and what is new gets none that something had")
{
    Folder folder;
    std::map<int, std::string> known =
            numbered(folder.pictures({"things/lamp", "things/rug", "characters/imp/stand/up"})).names();
    const std::map<int, std::string> before = known;

    REQUIRE(before == std::map<int, std::string>{{1, "things/lamp"}, {2, "things/rug"}, {3, "characters/imp"}});
    folder.pictures({"ground/moss.1", "ground/moss.2", "characters/ape/stand/up"});
    fs::remove(folder.path / "things/rug.png");
    fs::remove_all(folder.path / "characters/imp");
    const NumberedSprites now = numbered(folder, known);

    CHECK(now.number_of("things/lamp") == 1);
    CHECK(now.picture(2) == nullptr); /* the rug's */
    CHECK_FALSE(now.is_character(3 + 5));
    CHECK(now.number_of("ground/moss.1") == 3 + CHARACTER_PLACES); /* after all the imp had */
    CHECK(now.number_of("ground/moss.2") == 4 + CHARACTER_PLACES);
    CHECK(now.number_of("characters/ape") == 5 + CHARACTER_PLACES);

    known.merge(std::map<int, std::string>(now.names()));
    folder.pictures({"things/rug"});
    CHECK(numbered(folder, known).number_of("things/rug") == 2); /* it is there again */
    CHECK(numbered(folder, {{7, "things/lamp"}, {8, "things/lamp"}}).names().at(7) ==
          "things/lamp"); /* one is enough */
    CHECK_FALSE(numbered(folder, {{7, "things/lamp"}, {8, "things/lamp"}}).names().contains(8));
}

TEST_CASE("a folder is one of sprites if it has a folder of a kind")
{
    Folder folder;

    CHECK_FALSE(has_sprites(folder.path.string()));
    CHECK_FALSE(has_sprites((folder.path / "none").string()));
    folder.file("pictures/lamp.png", "").file("things", "not a folder");
    CHECK_FALSE(has_sprites(folder.path.string()));
    folder.pictures({"ground/moss"});
    CHECK(has_sprites(folder.path.string()));
}

TEST_CASE("sprite change: all of it is done, or nothing")
{
    Folder folder;
    const auto start = [&folder] {
        folder.file("a", "old a").file("b", "old b").file("things/c", "old c");
    };
    const std::set<std::string> before = {"a", "b", "things/c"};
    std::string err;

    start();
    {
        SpriteChange change(folder.path.string());

        CHECK(change.write("a", "new a"));
        CHECK(change.write("deep/down/d", "new d"));
        change.move("things/c", "elsewhere/c");
        change.remove("b");
        CHECK(text_of(folder, "a") == "old a"); /* not before the end */
        CHECK_MESSAGE(change.finish(err), err);
    }
    CHECK(files_in(folder) == std::set<std::string>{"a", "deep/down/d", "elsewhere/c", ".removed/b"});
    CHECK(text_of(folder, "a") == "new a");
    CHECK_FALSE(fs::exists(folder.path / "things")); /* nothing was left in it */

    fs::remove_all(folder.path);
    start();
    {
        SpriteChange change(folder.path.string());

        change.write("a", "new a");
        change.move("b", "things/b");
        change.move("nothing", "things/d"); /* there is no such file */
        CHECK_FALSE(change.finish(err));
        CHECK(err.find("things/d") != std::string::npos);
    }
    CHECK(files_in(folder) == before);
    CHECK(text_of(folder, "a") == "old a");
    {
        SpriteChange change(folder.path.string());

        change.write("a", "new a");
        change.move("b", "things/c"); /* another file is there */
        CHECK_FALSE(change.finish(err));
        CHECK(err.ends_with("things/c: there is such a file already"));
    }
    CHECK(files_in(folder) == before);
    CHECK(text_of(folder, "a") == "old a");
    CHECK(text_of(folder, "things/c") == "old c");
    {
        SpriteChange change(folder.path.string());

        change.write("a", "new a");
        CHECK_FALSE(change.write("d", [](const std::string &, std::string &why) {
            why = "no paint";
            return false;
        }));
        CHECK_FALSE(change.finish(err));
        CHECK(err == "no paint");
    }
    CHECK(files_in(folder) == before);
    for (const bool moved : {false, true}) { /* the next start would refuse the folder */
        SpriteChange change(folder.path.string());
        const std::string name = "things/" + std::string(SPRITE_NAME_MAX - 6, 'x');

        if (moved) {
            change.move("a", name + ".png");
        } else {
            change.write(name + ".png", "new");
        }
        CHECK_FALSE(change.finish(err));
        CHECK(err == name + ": the name is longer than 63 letters");
    }
    CHECK(files_in(folder) == before);
    {
        SpriteChange change(folder.path.string());

        change.write("a", "new a"); /* it is not finished: nothing is left behind */
    }
    CHECK(files_in(folder) == before);
}

TEST_CASE("sprite change: what is removed twice is there twice")
{
    Folder folder;
    std::string err;

    for (const char *text : {"first", "second"}) {
        SpriteChange change(folder.file("things/a.png", text).path.string());

        change.remove("things/a.png");
        CHECK(change.finish(err));
    }
    CHECK(files_in(folder) == std::set<std::string>{".removed/things/a.png", ".removed/things/a.png.2"});
    CHECK(text_of(folder, ".removed/things/a.png") == "first");
}

TEST_CASE("sprite change: a sprite with nothing to say has no text file")
{
    Folder folder;
    std::string err;
    TomlTable lines;

    REQUIRE(toml_parse("flame = 5\n", lines, err));
    for (const TomlTable &say : {lines, TomlTable(), TomlTable()}) {
        SpriteChange change(folder.path.string());

        CHECK(change.write_lines("things/lamp", say));
        CHECK(change.finish(err));
        CHECK(text_of(folder, "things/lamp.toml") == (say.empty() ? "-" : "flame = 5\n"));
    }
    CHECK(files_in(folder).empty());
}

TEST_CASE("sprite names: what is typed becomes a name for a file")
{
    CHECK(sprite_word("Big red vase!") == "big_red_vase");
    CHECK(sprite_word("  Bob's -- lamp 2 ") == "bobs_lamp_2");
    CHECK(sprite_word("?!") == "");
    CHECK(sprite_path("things/", "Lamps/Old lamp") == "things/lamps/old_lamp");
    CHECK(sprite_path("things/", "/ lamps // old/") == "things/lamps/old");
    CHECK(sprite_path("things/", " / ") == "");
    Folder folder;
    const SpriteBook book = read(folder.pictures({"things/lamp", "things/lamp_2"}));

    CHECK(free_sprite_name(book, "things/rug") == "things/rug");
    CHECK(free_sprite_name(book, "things/lamp") == "things/lamp_3");
}

TEST_CASE("a sprite is renamed: its files, and what others say of it")
{
    Folder folder;
    std::string err;
    const NumberedSprites sprites = numbered(
            folder.pictures({"scenery/oak", "scenery/oak.low", "scenery/oak_2", "scenery/elm", "scenery/red_oak"})
                    .file("scenery/oak.toml", "low = \"scenery/oak.low\"\n")
                    .file("scenery/elm.toml", "low = \"scenery/oak.low\"\nblocks = \"way\"\n")
                    .file("scenery/red_oak.toml", "variant_of = \"scenery/oak\"\n"));

    REQUIRE_MESSAGE(rename_sprite(sprites, "scenery/oak", "scenery/trees/old_oak", err), err);
    NumberedSprites now;

    REQUIRE_MESSAGE(now.load(folder.path.string(), err), err);
    CHECK(files_in(folder) == std::set<std::string>{"scenery/elm.png", "scenery/elm.toml", "scenery/oak_2.png",
                                                    "scenery/red_oak.png", "scenery/red_oak.toml",
                                                    "scenery/trees/old_oak.low.png", "scenery/trees/old_oak.png",
                                                    "scenery/trees/old_oak.toml"});
    CHECK(now.book().find("scenery/oak") == -1);
    CHECK(text_of(folder, "scenery/trees/old_oak.toml") == "low = \"scenery/trees/old_oak.low\"\n");
    CHECK(text_of(folder, "scenery/elm.toml") == "low = \"scenery/trees/old_oak.low\"\nblocks = \"way\"\n");
    CHECK(text_of(folder, "scenery/red_oak.toml") == "variant_of = \"scenery/trees/old_oak\"\n");
    CHECK_FALSE(fs::exists(folder.path / "scenery/oak.toml"));

    for (const char *no : {"scenery/elm", "things/oak", "scenery/", "scenery", "scenery/Elm", "scenery//x",
                           "scenery/x/", "scenery/x.low"}) {
        CAPTURE(no);
        CHECK_FALSE(rename_sprite(now, "scenery/oak_2", no, err));
    }
    CHECK_FALSE(rename_sprite(now, "scenery/oak", "scenery/ash", err));
    CHECK(err == "There is no sprite scenery/oak");
}

TEST_CASE("a character is renamed with its folder")
{
    Folder folder;
    std::string err;
    const NumberedSprites sprites = numbered(folder.pictures({"characters/imp/stand/up", "characters/imp/walk/up.1"})
                                                     .file("characters/imp/imp.toml", "title = \"Imp\"\n"));

    CHECK_FALSE(rename_sprite(sprites, "characters/imp", "characters/small/imp", err));
    REQUIRE_MESSAGE(rename_sprite(sprites, "characters/imp", "characters/devil", err), err);
    CHECK(files_in(folder) == std::set<std::string>{"characters/devil/devil.toml", "characters/devil/stand/up.png",
                                                    "characters/devil/walk/up.1.png"});
    NumberedSprites now;

    REQUIRE_MESSAGE(now.load(folder.path.string(), err), err);
    CHECK(now.file(now.number_of("characters/devil") + 64) == "characters/devil/walk/up.1");
}

TEST_CASE("a sprite is removed with its files, but not while another needs it")
{
    Folder folder;
    std::string err;

    folder.pictures({"things/lamp", "things/lamp.lit.1", "things/red_lamp", "things/lampshade"})
            .file("things/lamp.toml", "lit.flame = 5\n")
            .file("things/red_lamp.toml", "variant_of = \"things/lamp\"\n");
    CHECK_FALSE(remove_sprite(numbered(folder), "things/lamp", err));
    CHECK(err == "things/red_lamp needs it");
    CHECK_FALSE(remove_sprite(numbered(folder), "things/rug", err));
    REQUIRE_MESSAGE(remove_sprite(numbered(folder), "things/red_lamp", err), err); /* its base's stay */
    CHECK(fs::exists(folder.path / "things/lamp.lit.1.png"));
    REQUIRE_MESSAGE(remove_sprite(numbered(folder), "things/lamp", err), err);
    NumberedSprites now;

    REQUIRE_MESSAGE(now.load(folder.path.string(), err), err);
    CHECK(now.names() == std::map<int, std::string>{{1, "things/lampshade"}});
    CHECK(files_in(folder) == std::set<std::string>{".removed/things/lamp.lit.1.png", ".removed/things/lamp.png",
                                                    ".removed/things/lamp.toml", ".removed/things/red_lamp.png",
                                                    ".removed/things/red_lamp.toml", "things/lampshade.png"});
}

TEST_CASE("toml: a key may have dots between its words")
{
    TomlTable t;
    std::string err;

    REQUIRE_MESSAGE(toml_parse("open.light = 1\nlit.2.flame = 3\n", t, err), err);
    CHECK(toml_find(t, "open.light")->integer == 1);
    CHECK(toml_find(t, "lit.2.flame")->integer == 3);
    for (const char *text : {".light = 1", "open. = 1", "open..light = 1"}) {
        CHECK_FALSE_MESSAGE(toml_parse(text, t, err), text);
    }
}
