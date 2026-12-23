/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The drafts behind the "Add a new ..." windows. */
#include "village.h"

TEST_CASE("the wizards on the game's content: every kind of spawner and of loot has a template to start from")
{
    MapData map;
    std::string err;
    int count = 0;

    REQUIRE(map.load(CONTENT, err));
    const SpawnerKind *spawners = spawner_kinds(count);

    for (int k = 0; k < count; k++) {
        CHECK_MESSAGE(!bases_of_driver(map, spawners[k].driver).empty(), std::string(spawners[k].name));
    }
    const LootKind *loot = loot_kinds(count);

    for (int k = 0; k < count; k++) {
        const std::vector<int> bases = bases_of_driver(map, loot[k].driver);

        INFO(std::string(loot[k].name));
        REQUIRE_FALSE(bases.empty());
        CHECK(mine_walls(kind_draft(map, bases[0])).empty()); /* what only a placed one holds stays behind */
    }
}

TEST_CASE("add a new spawner: a draft from a green ball becomes a rock that spawns golems")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);

    TomlTable rock = kind_draft(map, bases_of_driver(map, driver::GREENBALL)[0]);

    CHECK(kind_draft_problems(map, rock).empty());
    set_draft_text(rock, "", "");
    CHECK(kind_draft_problems(map, rock).size() == 1); /* it needs a name */
    set_draft_text(rock, "Odd Rock", "A rock. It hums.");
    CHECK(table_string(rock, "reference") == "odd rock");
    CHECK(draft_blocks(rock));
    set_draft_blocks(rock, false);
    CHECK_FALSE(draft_blocks(rock));
    set_chosen_templates(rock, {323, 460, 461, 462});
    CHECK(chosen_templates(rock) == std::vector<int>{323, 460, 461}); /* a nest has three choice slots */
    set_item_slot(rock, 7, 2);
    set_item_slot(rock, 8, 60);
    const int made = ed.add_item_template(rock, err);

    REQUIRE(made >= 0);
    const int placed = ed.add_item(made, 700, 700, err);

    REQUIRE(placed >= 0);
    const TomlTable &t = map.items[(size_t)placed].table;

    CHECK(table_string(t, "name") == "Odd Rock");
    CHECK(item_slot(t, 4) == 323);
    CHECK(item_slot(t, 7) == 2);
    CHECK(item_slot(t, 8) == 60);
    /* what only a spawner in use holds is not taken over */
    const TomlTable skull = kind_draft(map, bases_of_driver(map, driver::SKULL)[0]);

    CHECK(mine_walls(skull).empty());
}

TEST_CASE("add new loot: a draft of every kind, and a treasure chest with its own list")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    TomlTable chest = kind_draft(map, bases_of_driver(map, driver::TREASURECHEST)[0]);

    set_draft_text(chest, "Odd Chest", "A chest. It ticks.");
    set_item_slot(chest, 0, 57);
    for (size_t s = 1; s < ITEM_SLOTS; s++) {
        set_item_slot(chest, s, 0);
    }
    CHECK(kind_draft_problems(map, chest).empty());
    set_draft_text(chest, "", "");
    CHECK(kind_draft_problems(map, chest).size() == 1); /* it needs a name */
    set_draft_text(chest, "Odd Chest", "A chest. It ticks.");
    const int made = ed.add_item_template(chest, err);

    REQUIRE(made >= 0);
    const int placed = ed.add_item(made, 700, 700, err);

    REQUIRE(placed >= 0);
    CHECK(table_string(map.items[(size_t)placed].table, "name") == "Odd Chest");
    CHECK(pool_templates(map.items[(size_t)placed].table) == std::vector<int>{57});
}

TEST_CASE("add a new item: scenery with a look text is a decoration")
{
    MapData map;
    std::string err;

    village(map);
    const std::vector<std::vector<int>> bases = item_type_bases(map);
    bool found = false;

    for (size_t k = 0; k < bases.size(); k++) {
        if (std::string(item_types()[k].name) != "Decoration") {
            continue;
        }
        for (int i : bases[k]) {
            found |= map.item_templates[(size_t)i].number == 484; /* Skeleton in Chains */
        }
    }
    CHECK(found);
}

TEST_CASE("add a new item: what a draft leaves behind, and a door with a key that is not there")
{
    MapData map;
    std::string err;

    village(map);
    const std::vector<std::vector<int>> bases = item_type_bases(map);

    for (size_t k = 0; k < bases.size(); k++) {
        const ItemType &type = item_types()[k];

        if (std::string(type.name) != "Door") {
            continue;
        }
        TomlTable door = plain_draft(map, bases[k][0]);

        table_set(door, "current_damage", int_value(5));
        set_item_slot(door, 0, 4000000);
        CHECK(plain_problems(map, type, door).empty()); /* 65500 and above: no key opens it */
        set_item_slot(door, 0, 4540);
        CHECK(plain_problems(map, type, door).size() == 1);
    }
    TomlTable used = map.item_templates[(size_t)bases[0][0]].table;

    table_set(used, "current_damage", int_value(5));
    map.item_templates[(size_t)bases[0][0]].table = used;
    CHECK_FALSE(table_find(plain_draft(map, bases[0][0]), "current_damage"));
}

TEST_CASE("add a new NPC: the template is off the map, placing it makes an NPC, undo takes both back")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    TomlTable draft = npc_draft(map, npc_role_bases(map)[0][0]);

    set_npc_text(draft, "Odd Beast", "A beast.");
    CHECK(npc_problems(npc_roles()[0], draft).empty());
    const int made = ed.add_char_template(draft, err);

    REQUIRE(made >= 0);
    CHECK(map.npcs[(size_t)made].name == "Odd Beast");
    CHECK_FALSE(map.npcs[(size_t)made].on_map());
    CHECK((map.npcs[(size_t)made].flags() & 16) == 0);
    const int number = map.npcs[(size_t)made].number;
    const int placed = ed.add_npc(made, 560, 560, err);

    REQUIRE(placed >= 0);
    CHECK(map.npcs[(size_t)placed].number == number + 1);
    CHECK(map.npcs[(size_t)placed].on_map());
    Scratch s("studio_npc_wizard");
    int written = 0;

    REQUIRE(ed.history.save(s.dir.string(), err, written));
    CHECK(fs::exists(s.dir / "char_templates" / content_file_name(4, number, "Odd Beast")));
    CHECK(ed.history.undo());
    CHECK(ed.history.undo());
    CHECK(map.npcs[(size_t)made].deleted);
}

TEST_CASE("add a new portal: an end with a look of its own is still a portal that can be placed as a pair")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    const int magic = template_index(map, 179);

    REQUIRE(magic >= 0);
    TomlTable own = map.item_templates[(size_t)magic].table;

    set_draft_text(own, "Odd Portal", "A portal. It leans.");
    const int made = ed.add_item_template(own, err);

    REQUIRE(made >= 0);
    REQUIRE(free_tile(map, 700, 700));
    REQUIRE(free_tile(map, 712, 703));
    const int first = add_portal(ed, made, 700, 700, magic, 712, 703, err);

    REQUIRE(first >= 0);
    CHECK(map.items[(size_t)first].name == "Odd Portal");
}
