/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "open_sprites.h"
#include "studio_test.h"

#include "Common/tests/sprite_folder.h"
#include "village.h"

namespace {

constexpr const char *THINGS_FIRST[] = {"things", "items"}, *GROUND[] = {"ground"};

/* a folder of sprites, and a map that uses some of them */
struct Shelf {
    SpriteFolder folder{"studio-shelf"};
    SpriteFiles files;
    MapData map;
    SpriteNames called;
    SpriteShelf shelf;

    Shelf()
    {
        std::string err;

        for (const auto &[number, name] : std::map<int, std::string>{{10, "items/potions/blue"},
                                                                     {11, "items/potions/dark_red"},
                                                                     {12, "items/spoon"},
                                                                     {20, "things/lamps/oil.lit.1"},
                                                                     {21, "things/lamps/oil.lit.2"},
                                                                     {22, "things/lamps/oil.lit.3"},
                                                                     {30, "things/wall.1"},
                                                                     {31, "things/wall.low"},
                                                                     {40, "ground/grass"},
                                                                     {50, "interface/frame"},
                                                                     {2000, "characters/rat/stand/up"}}) {
            folder.sprite(number, name);
        }
        REQUIRE_MESSAGE(files.scan(folder.dir.string(), err, folder.numbers), err);
        read();
    }
    void read()
    {
        shelf.note_uses(map);
        shelf.read(files.sprites(), called);
    }
};

using Numbers = std::vector<int>;

} // namespace

TEST_CASE("the shelf of sprites: a folder with all below it, in the order the picker asks for")
{
    Shelf s;

    CHECK(s.shelf.in(THINGS_FIRST, "", false) == Numbers{20, 30, 10, 11, 12});
    CHECK(s.shelf.in(THINGS_FIRST, "items", false) == Numbers{10, 11, 12});
    CHECK(s.shelf.in(THINGS_FIRST, "items/potions", false) == Numbers{10, 11});
    CHECK(s.shelf.in(THINGS_FIRST, "items/pot", false).empty()); /* no folder, only how one begins */
    CHECK(s.shelf.in(THINGS_FIRST, "ground", false).empty());    /* not one of the picker's */
    CHECK(s.shelf.in(GROUND, "", false) == Numbers{40});
    CHECK(s.shelf.folder_of(10) == "items/potions");
    CHECK(s.shelf.folder_of(2000).empty()); /* a character is not on the shelf */
    CHECK(s.shelf.folder_of(999).empty());

    std::string menu;

    for (const ShelfFolder &f : s.shelf.folders(THINGS_FIRST, false)) {
        menu += f.name + " " + std::to_string(f.pictures) + ", ";
    }
    CHECK(menu == "things 2, things/lamps 1, items 3, items/potions 2, ");
}

TEST_CASE("the shelf of sprites: later pictures of an animation and lowered ones on request, or if something uses them")
{
    Shelf s;

    CHECK(s.shelf.in(THINGS_FIRST, "things", true) == Numbers{20, 21, 22, 30, 31});
    s.map.tiles[0].decor = 22;
    s.read();
    CHECK(s.shelf.in(THINGS_FIRST, "things", false) == Numbers{20, 22, 30});

    ItemTemplate kind;

    kind.table = record("sprite = [0, 21]");
    s.map.item_templates.push_back(kind);
    s.map.tiles[0].decor = 0;
    s.read();
    CHECK(s.shelf.in(THINGS_FIRST, "things", false) == Numbers{20, 21, 30});
}

TEST_CASE("the shelf of sprites: the search wants every word, in the name or in what has the sprite")
{
    Shelf s;

    CHECK(s.shelf.found(THINGS_FIRST, "potion", false) == Numbers{10, 11});
    CHECK(s.shelf.found(THINGS_FIRST, "Red potion", false) == Numbers{11});
    CHECK(s.shelf.found(THINGS_FIRST, "dark_red", false) == Numbers{11});
    CHECK(s.shelf.found(THINGS_FIRST, "red spoon", false).empty());
    CHECK(s.shelf.found(THINGS_FIRST, "grass", false).empty()); /* not one of the picker's folders */
    CHECK(s.shelf.found(THINGS_FIRST, "oil", true) == Numbers{20, 21, 22});
    s.called.name(12, "Ladle of Doom");
    s.read();
    CHECK(s.shelf.found(THINGS_FIRST, "doom", false) == Numbers{12});
}
