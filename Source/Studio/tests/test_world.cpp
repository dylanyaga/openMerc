/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Zones, areas, recipes, Go to, Check the map. */
#include "open_sprites.h"
#include "sitting.h"

TEST_CASE("zones: edit, add, delete, undo, and save writes the changed files and removes the old name")
{
    Scratch s("studio-test-save-zones");
    MapData map;
    std::string err;

    village(map);
    REQUIRE_FALSE(map.zones.empty());
    fs::create_directories(s.dir / "zones");
    for (const auto &kv : map.zones) {
        std::ofstream(s.dir / "zones" / zone_file_name(kv.second)) << zone_toml(kv.second);
    }
    Editor ed(map);
    const int id = map.zones.begin()->first;
    Zone z = map.zones.begin()->second;
    const std::map<int, Zone> before = map.zones;

    CHECK_FALSE(ed.history.zones_changed());
    CHECK(ed.edit_zone(id, z, err)); /* no change: no step */
    CHECK_FALSE(ed.history.can_undo());
    z.name = "Renamed by a test";
    z.effects.clear();
    z.effects.push_back({ZE_FOG, 33});
    REQUIRE(ed.edit_zone(id, z, err));
    CHECK(map.zones[id].name == "Renamed by a test");
    CHECK(ed.history.zones_changed());
    CHECK(ed.history.dirty());
    CHECK(ed.history.undo());
    CHECK(map.zones == before);
    CHECK_FALSE(ed.history.zones_changed());
    CHECK(ed.history.redo());

    Zone nameless = z;

    nameless.name = "";
    CHECK_FALSE(ed.edit_zone(id, nameless, err)); /* the server would refuse the file */
    CHECK_FALSE(ed.edit_zone(0, z, err));

    const int fresh = ed.next_zone();
    Zone made;

    made.name = "Made by a test";
    REQUIRE(ed.edit_zone(fresh, made, err));
    int written = 0;

    REQUIRE(ed.history.save(s.dir.string(), plain_ids(), err, written));
    CHECK(written == 2);
    CHECK_FALSE(ed.history.dirty());
    int files = 0;

    for (const auto &e : fs::directory_iterator(s.dir / "zones")) {
        files += e.path().extension() == ".toml";
    }
    CHECK(files == (int)map.zones.size()); /* the renamed zone's old file is gone */
    CHECK(fs::exists(s.dir / "zones" / zone_file_name(map.zones[fresh])));
    CHECK(fs::exists(s.dir / "zones" / zone_file_name(map.zones[id])));

    REQUIRE(ed.delete_zone(fresh, err));
    REQUIRE(ed.history.save(s.dir.string(), plain_ids(), err, written));
    CHECK(files == (int)map.zones.size() + 1);
    CHECK_FALSE(fs::exists(s.dir / "zones" / zone_file_name(made)));
    CHECK_FALSE(ed.delete_zone(id, err)); /* painted on the map */
    CHECK(err.find("tiles") != std::string::npos);
}

TEST_CASE("area names at a tile, the smallest area first")
{
    const std::vector<Area> areas = default_areas();

    CHECK(area_names_at(areas, 500, 510) == "Temple of Skua, Aston");
    CHECK(area_names_at(areas, 0, 1000).empty());
    /* a click inside chooses the smallest area there */
    const int inside = area_index_at(areas, 500, 510);

    REQUIRE(inside >= 0);
    CHECK(areas[(size_t)inside].name == "Temple of Skua");
    CHECK(area_index_at(areas, 0, 1000) == -1);
}

TEST_CASE("areas are edited, added and deleted with undo, and saved as areas.toml")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    Area skua = map.areas[0];

    REQUIRE(skua.name == "Temple");
    skua.name = "Skua's Temple";
    skua.x2 += 3;
    REQUIRE(ed.edit_area(0, skua, err));
    CHECK(ed.history.dirty());
    CHECK(map.areas[0].name == "Skua's Temple");
    ed.history.undo();
    CHECK(map.areas[0].name == "Temple");
    ed.history.redo();
    CHECK(map.areas[0].x2 == skua.x2);

    Area bad = skua;
    bad.x1 = bad.x2 + 1;
    CHECK_FALSE(ed.edit_area(0, bad, err));
    bad = skua;
    bad.name.clear();
    CHECK_FALSE(ed.edit_area(0, bad, err));
    bad = skua;
    bad.y2 = 5000;
    CHECK_FALSE(ed.edit_area(0, bad, err));

    const size_t count = map.areas.size();
    const int made = ed.add_area({10, 10, 20, 20, "New Place", 2}, err);
    REQUIRE(made == (int)count);
    CHECK(ed.delete_area(made));
    CHECK(map.areas.size() == count);
    ed.history.undo();
    CHECK(map.areas.size() == count + 1);

    /* save into a scratch folder: the file reads back as the same areas */
    Scratch s("studio-test-areas");
    int written = 0;

    fs::create_directories(s.dir);
    REQUIRE(ed.history.save(s.dir.string(), plain_ids(), err, written));
    CHECK(fs::exists(s.dir / "areas.toml"));
    std::ifstream in(s.dir / "areas.toml");
    std::stringstream ss;
    TomlTable t;
    std::vector<Area> back;

    ss << in.rdbuf();
    REQUIRE(toml_parse(ss.str(), t, err));
    REQUIRE(areas_from_toml(t, MAP_SIZE, back, err));
    CHECK(back == map.areas);
    CHECK_FALSE(ed.history.dirty());
}

TEST_CASE("the Recipes workspace names a kind as it is called now")
{
    Sitting s(Workspace::Recipes);
    const int apple = template_index(s.map(), 57);
    std::string err;

    CHECK(s.screen->has("57  Apple"));
    TomlTable t = s.map().item_templates[(size_t)apple].table;

    table_set(t, "name", string_value("Pear"));
    REQUIRE(s.desk->editor.replace_item_template(apple, t, err));
    s.screen->frame();
    CHECK(s.screen->has("57  Pear"));
    CHECK_FALSE(s.screen->has("57  Apple"));
}

TEST_CASE(
        "recipes are edited with undo, refused when the server would refuse them, and only the changed books are saved")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    REQUIRE_FALSE(ed.history.dirty());
    const Recipes before = map.recipes;
    REQUIRE(before.ring.rows.size() > 0);

    /* one more row in the polish book */
    Recipes more = map.recipes;
    const int base = before.potion.rows[0].base, result = before.potion.rows[0].result;

    more.polish.rows.push_back({base, 0, result, ""});
    CHECK(ed.edit_recipes(more, err));
    CHECK(map.recipes.polish.rows.size() == before.polish.rows.size() + 1);
    CHECK(ed.history.recipes_changed());
    CHECK(ed.history.dirty());

    /* a template that does not exist, or a row with neither result nor refusal, is refused and changes nothing */
    Recipes bad = map.recipes;

    bad.polish.rows.push_back({MAXTITEM - 1, 0, result, ""});
    bool missing = true;

    for (const ItemTemplate &t : map.item_templates) {
        missing = missing && t.number != MAXTITEM - 1;
    }
    if (missing) {
        CHECK_FALSE(ed.edit_recipes(bad, err));
        CHECK(map.recipes.polish.rows.size() == before.polish.rows.size() + 1);
    }
    Recipes empty_row = map.recipes;

    empty_row.polish.rows.push_back({base, 0, 0, ""});
    CHECK_FALSE(ed.edit_recipes(empty_row, err));

    /* the soulstone's equipment too */
    Recipes stone = map.recipes;

    stone.soulstone_equipment.erase(stone.soulstone_equipment.begin());
    CHECK(ed.edit_recipes(stone, err));

    /* save: the polish book and the soulstone are written, the others are not */
    Scratch s("studio-test-recipes");
    int written = 0;

    REQUIRE(ed.history.save(s.dir.string(), plain_ids(), err, written));
    CHECK(written == 2);
    CHECK(fs::exists(s.dir / "recipes" / "polish.toml"));
    CHECK(fs::exists(s.dir / "recipes" / "soulstone.toml"));
    CHECK_FALSE(fs::exists(s.dir / "recipes" / "potion.toml"));
    CHECK_FALSE(ed.history.dirty());
    ed.history.undo();
    CHECK(ed.history.recipes_changed()); /* undone: differs from what was saved */
    ed.history.undo();
    CHECK(map.recipes.polish.rows.size() == before.polish.rows.size());
    CHECK(map.recipes.soulstone_equipment == before.soulstone_equipment);
    CHECK(ed.history.recipes_changed()); /* the saved files hold the edits, so the undone state counts as changed */
    ed.history.redo();
    ed.history.redo();
    CHECK_FALSE(ed.history.recipes_changed());
}

TEST_CASE("the check says who looks like something that is not a character, once for each sprite")
{
    MapData map;
    std::string err;

    village(map);
    SpriteFiles files;
    const SpriteFolder s("studio-test-check-looks");
    const auto wrong = [&] {
        std::vector<std::string> found;

        for (const MapIssue &i : check_map(map, &files, 100000)) {
            if (i.text.starts_with("NPC ") && i.text.find("which") != std::string::npos) {
                found.push_back(i.text);
            }
        }
        return found;
    };

    s.sprite(1, "ground/grass", 4, 4, 10);
    s.sprite(3024, "characters/guard/stand/up", 4, 4, 10);
    REQUIRE(files.scan(s.dir.string(), err, s.numbers));
    for (Npc &n : map.npcs) {
        n.sprite = 3024;
    }
    CHECK(wrong().empty());
    Npc &someone = map.npcs[0];

    someone.sprite = map.npcs[1].sprite = 1;
    CHECK(wrong() == std::vector<std::string>{"NPC " + std::to_string(someone.number) + " (" + someone.name +
                                              ") looks like ground/grass, which is not a character"});
    map.npcs[1].sprite = 3024;
    someone.sprite = 3025; /* in the middle of a character's set */
    CHECK(wrong().size() == 1);
    someone.sprite = 0; /* a record without a look yet */
    CHECK(wrong().empty());
}

TEST_CASE("map check: missing pictures, unknown zones, NPCs in walls and doubled names are found")
{
    MapData map;
    std::string err;

    village(map);
    SpriteFiles files;
    const SpriteFolder s("studio-test-check");

    s.sprite(1, "things/lamp", 4, 4);
    REQUIRE(files.scan(s.dir.string(), err, s.numbers));
    map.tiles[(size_t)(10 + 10 * MAP_SIZE)].sprite = 12345; /* no such picture */
    map.tiles[(size_t)(11 + 10 * MAP_SIZE)].zone = 4242;    /* no such zone */
    map.areas.push_back(map.areas.front());                 /* the same name twice */
    const std::vector<MapIssue> found = check_map(map, &files, 100000);
    bool floor = false, zone = false, twice = false;

    for (const MapIssue &i : found) {
        floor |= i.text.find("Background sprite 12345") != std::string::npos && i.x == 10 && i.y == 10;
        zone |= i.text.find("Zone 4242") != std::string::npos && i.x == 11;
        twice |= i.text.find("Two areas are called") != std::string::npos;
    }
    CHECK(floor);
    CHECK(zone);
    CHECK(twice);
    CHECK(check_map(map, &files, 3).size() == 3); /* the limit */
    bool skipped = true;

    for (const MapIssue &i : check_map(map, nullptr, 100000)) {
        skipped &=
                i.text.find("picture") == std::string::npos; /* without a file list the picture checks are left out */
    }
    CHECK(skipped);
}

TEST_CASE("go to: a tile by its numbers, areas, items and NPCs by name or number")
{
    MapData map;
    std::string err;

    village(map);
    std::vector<GotoHit> hits = goto_find(map, "808,791");

    REQUIRE(hits.size() == 1);
    CHECK(hits[0].kind == GotoHit::Kind::Tile);
    CHECK(hits[0].x == 808);
    CHECK(goto_find(map, "808 791").size() == 1);
    CHECK(goto_find(map, "5000,5").empty()); /* off the map: read as text, which nothing has */
    hits = goto_find(map, "fire in bowl");
    REQUIRE_FALSE(hits.empty());
    CHECK(hits[0].kind == GotoHit::Kind::Item);
    CHECK(map.items[(size_t)hits[0].index].x == hits[0].x);
    CHECK(goto_find(map, "3").front().label.find("3") != std::string::npos);
    CHECK(goto_find(map, "").empty());
    CHECK(goto_find(map, "e", 5).size() == 5); /* the limit */
    REQUIRE_FALSE(map.areas.empty());
    hits = goto_find(map, map.areas[0].name);
    REQUIRE_FALSE(hits.empty());
    CHECK(hits[0].kind == GotoHit::Kind::Area);
}
