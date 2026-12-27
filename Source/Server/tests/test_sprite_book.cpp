/* The pictures by name (Common/sprite_book.h): what a folder of files is read as, and what is refused. */

#include "core/server.h"
#include "doctest.h"

#include <filesystem>
#include <fstream>
#include <string>

#include "Common/flags.h"
#include "Common/sprite_book.h"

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
    CHECK(refused(folder) == "characters/flame: its picture stand/up.5 is missing");
}

TEST_CASE("sprite book: a variant of a character has the pictures it does not bring from its base")
{
    Folder folder;

    folder.character("characters/imp")
            .pictures({"characters/red_imp/stand/up"})
            .file("characters/red_imp/red_imp.toml", "variant_of = \"characters/imp\"\n");
    const SpriteBook book = read(folder);
    const std::vector<std::string> &set = book.sprites()[1].set;

    CHECK(picture(book, "characters/red_imp").file == "characters/red_imp/stand/up");
    REQUIRE(set.size() == (size_t)CHARACTER_PLACES);
    CHECK(set[8] == "characters/imp/stand/down");
    CHECK(set[64] == "characters/imp/walk/up.1");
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
    CHECK(why({"characters/imp/stand/up"}) == "characters/imp: its picture stand/down.1 is missing");
    CHECK(why({"characters/imp/stand/down"}) == "characters/imp: its picture stand/up.1 is missing");
    CHECK(why({"characters/imp/dance/up.1"}) == "characters/imp/dance/up.1.png: a character has no such picture "
                                                "(stand/up, walk/up.1, turn/up_to_leftup.1, attack/up.1)");
    CHECK(why({"characters/imp/walk/up"}).starts_with("characters/imp/walk/up.png: a character has no such picture"));
    CHECK(why({"characters/imp"}).starts_with("characters/imp.png: a character has no such picture"));
    CHECK(why({"characters/imp/stand/up", "characters/imp/stand/up.1"}) ==
          "characters/imp/stand/up.png: it is there with a number and without one");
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
    CHECK(why("flame = 256") == "things/door.toml: flame: expected the row of a picture, 0 to 255");
    CHECK(why("stands_at = [1]") == "things/door.toml: stands_at: expected two numbers from -64 to 64");
    CHECK(why("stands_at = [65, 0]") == "things/door.toml: stands_at: expected two numbers from -64 to 64");
    CHECK(why("stands_at = [-65, 0]") == "things/door.toml: stands_at: expected two numbers from -64 to 64");
    CHECK(why("stands_at = [0, 65]") == "things/door.toml: stands_at: expected two numbers from -64 to 64");
    CHECK(why("stands_at = [0, -65]") == "things/door.toml: stands_at: expected two numbers from -64 to 64");
    CHECK(why("flame = -1") == "things/door.toml: flame: expected the row of a picture, 0 to 255");
    CHECK(why("title = \"\"") == "things/door.toml: title: expected a text");
    CHECK(why("low = \"\"") == "things/door.toml: low: expected the name of a picture");
    CHECK(why("variant_of = \"\"") == "things/door.toml: variant_of: expected the name of a sprite");
    CHECK(why("variant_of = 3") == "things/door.toml: variant_of: expected the name of a sprite");
    CHECK(why("sways = \"\"") == "things/door.toml: sways: expected tree, bush or plant");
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
