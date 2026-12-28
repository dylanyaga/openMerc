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

#include "Common/pictures.h"
#include "Common/tests/sprite_folder.h"
#include "village.h"

namespace {

using Lines = std::vector<std::string>;

struct Used {
    SpriteFolder folder{"studio-uses"};
    NumberedSprites sprites;
    MapData map;
    SpriteUses uses;

    void sprite(int number, const std::string &name)
    {
        folder.sprite(number, name);
    }
    const Lines &of(const std::string &name)
    {
        std::string err;

        REQUIRE_MESSAGE(sprites.load(folder.dir.string(), err, folder.numbers), err);
        uses.count(map, sprites);
        return uses.of(name);
    }
};

} // namespace

TEST_CASE("what uses a sprite: tiles, items and their kinds, NPCs by their look or a changed one, a table")
{
    Used u;

    u.sprite(10, "things/lamp.off");
    u.sprite(11, "things/lamp.lit");
    u.sprite(12, "things/lampion");
    u.sprite(2000, "characters/rat/stand/up");
    CHECK(u.of("things/lamp").empty());

    u.map.tiles[0].decor = 11;
    u.map.tiles[1].fsprite = u.map.tiles[1].decor = 10; /* one tile */
    CHECK(u.of("things/lamp") == Lines{"2 map tiles"});
    CHECK(u.of("things/lampion").empty());

    PlacedItem lamp;
    ItemTemplate kind, potion;
    Npc rat;

    lamp.table = record("sprite = [10, 11]");
    u.map.tiles[0].decor = u.map.tiles[1].fsprite = u.map.tiles[1].decor = 0;
    u.map.items = {lamp, lamp};
    kind.number = 7;
    kind.name = "Lamp";
    kind.table = record("sprite = [0, 11]");
    potion.number = 8;
    potion.name = "Potion of Rats";
    potion.table = record("sprite = [12, 0]\nsprite_override = 2000");
    u.map.item_templates = {kind, potion};
    rat.number = 9;
    rat.name = "Rat";
    rat.table = record("sprite = 2000");
    u.map.npcs = {rat};
    u.map.tables.special_armor = {{.item = 7, .sprite = "things/lampion"}};
    CHECK(u.of("things/lamp") == Lines{"2 placed items", "Item kind 7  Lamp"});
    CHECK(u.of("things/lampion") ==
          Lines{"Item kind 8  Potion of Rats", "The table of special armor, for item kind 7"});
    CHECK(u.of("characters/rat") == Lines{"Item kind 8  Potion of Rats", "NPC 9  Rat"});
}

TEST_CASE("what uses a sprite: the game's code and other sprites")
{
    Used u;

    u.sprite(10, "items/belts/rainbow.1"); /* its first picture is Picture::rainbow_belt */
    u.sprite(11, "items/belts/rainbow.2");
    u.sprite(15, "interface/font.1"); /* no server knows it, the client writes with it */
    u.sprite(16, "interface/font.2");
    u.sprite(17, "interface/fonts");
    u.sprite(20, "scenery/stone");
    u.sprite(30, "scenery/snowy_stone.1");
    u.sprite(31, "scenery/snowy_stone.2");
    u.sprite(40, "scenery/rubble");
    std::ofstream(u.folder.dir / "scenery/snowy_stone.toml")
            << "variant_of = \"scenery/stone\"\nlow = \"scenery/rubble\"\n";
    CHECK(u.of("items/belts/rainbow") == Lines{"The game itself, by this name"});
    CHECK(u.of("interface/font") == Lines{"The game itself, by this name"});
    CHECK(u.of("interface/fonts").empty());
    CHECK(u.of("scenery/stone") == Lines{"The sprite scenery/snowy_stone, its variant"});
    CHECK(u.of("scenery/rubble") == Lines{"The sprite scenery/snowy_stone, while walls are hidden"});
    CHECK(u.of("scenery/snowy_stone").empty());
}
