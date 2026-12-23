/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Placed items and item templates. */
#include "village.h"

#include "world/template_filter.h"

TEST_CASE("items: move to a free tile, undo and redo")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    const int fire = item_index(map, 3); /* Fire in Bowl at 808,791 */

    REQUIRE(fire >= 0);
    REQUIRE(free_tile(map, 809, 791));
    REQUIRE(ed.move_item(fire, 809, 791, err));
    CHECK(map.items[(size_t)fire].x == 809);
    CHECK(table_int(map.items[(size_t)fire].table, "x") == 809);
    CHECK(map.item_at(808, 791) < 0);
    CHECK(map.item_at(809, 791) == fire);
    CHECK(ed.history.dirty_item_files() == 1);
    CHECK(ed.history.undo());
    CHECK(map.item_at(808, 791) == fire);
    CHECK(map.item_at(809, 791) < 0);
    CHECK(map.items[(size_t)fire].x == 808);
    CHECK(ed.history.redo());
    CHECK(map.item_at(809, 791) == fire);
}

TEST_CASE("items: a move to an occupied tile, tile 0,0 or off the map is refused and changes nothing")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    const int fire = item_index(map, 3);
    const int other = map.item_at(map.items[(size_t)fire].x, map.items[(size_t)fire].y);

    CHECK(other == fire);
    const int neighbour = [&]() {
        for (size_t i = 0; i < map.items.size(); i++) {
            if ((int)i != fire) {
                return (int)i;
            }
        }
        return -1;
    }();

    CHECK_FALSE(ed.move_item(fire, map.items[(size_t)neighbour].x, map.items[(size_t)neighbour].y, err));
    CHECK(err.find("another item") != std::string::npos);
    CHECK_FALSE(ed.move_item(fire, 0, 0, err));
    CHECK_FALSE(ed.move_item(fire, 1024, 5, err));
    CHECK_FALSE(ed.move_item(fire, -1, 5, err));
    CHECK(map.items[(size_t)fire].x == 808);
    CHECK_FALSE(ed.history.dirty());
    CHECK_FALSE(ed.history.can_undo());
}

TEST_CASE("items: delete and undo")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    const int fire = item_index(map, 3);

    REQUIRE(ed.delete_item(fire));
    CHECK(map.item_at(808, 791) < 0);
    CHECK(map.items[(size_t)fire].deleted);
    CHECK_FALSE(ed.delete_item(fire));
    CHECK(ed.history.undo());
    CHECK(map.item_at(808, 791) == fire);
    CHECK_FALSE(map.items[(size_t)fire].deleted);
}

TEST_CASE("items: a duplicate gets the next number, a free tile near the original and the same fields")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    const int fire = item_index(map, 3);
    int top = 0;

    for (const PlacedItem &it : map.items) {
        top = std::max(top, it.number);
    }
    const size_t before = map.items.size();
    const int copy = ed.duplicate_item(fire, err);

    REQUIRE(copy >= 0);
    CHECK(map.items.size() == before + 1);
    const PlacedItem &c = map.items[(size_t)copy];

    CHECK(c.number == top + 1);
    CHECK(c.name == "Fire in Bowl");
    CHECK(c.sprite == 16510);
    CHECK(std::abs(c.x - 808) <= 1);
    CHECK(std::abs(c.y - 791) <= 1);
    const bool moved = c.x != 808 || c.y != 791;

    CHECK(moved);
    CHECK(map.item_at(c.x, c.y) == copy);
    CHECK(map.item_at(808, 791) == fire);
    CHECK(c.file.empty());
    CHECK(ed.history.undo());
    CHECK(map.item_at(c.x, c.y) < 0);
    CHECK(ed.history.redo());
    CHECK(map.item_at(c.x, c.y) == copy);
}

TEST_CASE("items: a new or duplicated one never takes the number of an item that lies about and is not loaded")
{
    Scratch s("studio-test-duplicate-number");

    fs::create_directories(s.dir / "items");
    fs::create_directories(s.dir / "item_templates");
    s.write("item_templates/0007-table.toml", "used = 1\nname = \"Table\"\n");
    s.write("items/000003-chair.toml", "used = 1\nname = \"Chair\"\nx = 10\ny = 10\n");
    s.write("items/000004-coin.toml",
            "used = 1\nname = \"Coin\"\nflags = " + std::to_string(IF_TAKE) + "\nx = 3\ny = 4\n");
    MapData map;
    std::string err;

    REQUIRE(map.load(s.dir.string(), err));
    Editor ed(map);
    const int made = ed.duplicate_item(0, err);

    REQUIRE(made >= 0);
    CHECK(map.items[(size_t)made].number == 5);
    ed.history.undo(); /* (a number taken back is not given out again: its place in the list stays) */
    const int placed = ed.add_item(0, 20, 20, err);

    REQUIRE(placed >= 0);
    CHECK(map.items[(size_t)placed].number == 6);
}

TEST_CASE("items: a new item from a template carries the template's fields and its number as temp")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    int t = -1;

    for (size_t i = 0; i < map.item_templates.size(); i++) {
        if (map.item_templates[i].number == 741) { /* the fire in a bowl's template */
            t = (int)i;
        }
    }
    REQUIRE(t >= 0);
    REQUIRE(free_tile(map, 700, 700));
    const int n = ed.add_item(t, 700, 700, err);

    REQUIRE(n >= 0);
    const PlacedItem &it = map.items[(size_t)n];

    CHECK(table_int(it.table, "temp") == 741);
    CHECK(it.x == 700);
    CHECK(it.y == 700);
    CHECK(it.name == map.item_templates[(size_t)t].name);
    CHECK(table_int(it.table, "used") == 1);
    CHECK(map.item_at(700, 700) == n);
    CHECK(ed.add_item(t, 700, 700, err) == -1); /* the tile is taken now */
    CHECK(ed.add_item(-1, 701, 700, err) == -1);
    CHECK(ed.history.undo());
    CHECK(map.item_at(700, 700) < 0);
}

TEST_CASE("item templates: a new one is a copy without a place, an edit reaches what is placed, undo and save")
{
    Scratch s("studio-test-save-item-templates");
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    int sign = -1, top = 0;

    for (size_t i = 0; i < map.item_templates.size(); i++) {
        top = std::max(top, map.item_templates[i].number);
        if (map.item_templates[i].number == 163) {
            sign = (int)i;
        }
    }
    REQUIRE(sign >= 0);
    const size_t count = map.item_templates.size();
    TomlTable fields = map.item_templates[(size_t)sign].table;

    table_set(fields, "name", string_value("Blank sign"));
    table_set(fields, "description", string_value(""));
    const int made = ed.add_item_template(fields, err);

    REQUIRE(made >= 0);
    CHECK(map.item_templates.size() == count + 1);
    CHECK(map.item_templates[(size_t)made].number == top + 1);
    CHECK(map.item_templates[(size_t)made].name == "Blank sign");
    CHECK(toml_find(map.item_templates[(size_t)made].table, "x") == nullptr);
    CHECK(ed.history.dirty());

    /* a sign placed from the new template follows it */
    int tile_x = 0, tile_y = 0;

    for (int y = 1; y < MAP_SIZE && !tile_x; y++) {
        std::string ignored;

        if (ed.can_place(-1, 5, y, ignored)) {
            tile_x = 5;
            tile_y = y;
        }
    }
    REQUIRE(tile_x > 0);
    const int placed = ed.add_item(made, tile_x, tile_y, err);

    REQUIRE(placed >= 0);
    TomlTable edited = map.item_templates[(size_t)made].table;

    table_set(edited, "description", string_value("changed later"));
    REQUIRE(ed.replace_item_template(made, edited, err));
    CHECK(table_string(map.items[(size_t)placed].table, "description") == "changed later");
    CHECK(table_string(map.item_templates[(size_t)made].table, "description") == "changed later");

    int written = 0;

    REQUIRE(ed.history.save(s.dir.string(), err, written));
    CHECK_FALSE(ed.history.dirty());
    char file[64];

    snprintf(file, sizeof(file), "%04d-blank-sign.toml", top + 1);
    REQUIRE(fs::exists(s.dir / "item_templates" / file));
    std::ifstream in(s.dir / "item_templates" / file);
    std::stringstream buffer;

    buffer << in.rdbuf();
    const std::string text = buffer.str();

    CHECK(text.find("changed later") != std::string::npos);
    const bool has_comment = text.rfind("# item template ", 0) == 0;

    CHECK(has_comment);

    CHECK(ed.history.undo()); /* the template edit, then the placed item */
    CHECK(ed.history.undo());
    CHECK(table_string(map.item_templates[(size_t)made].table, "description").empty());
    CHECK(ed.history.undo());
    CHECK(map.item_templates[(size_t)made].deleted);
    REQUIRE(ed.history.save(s.dir.string(), err, written));
    CHECK_FALSE(fs::exists(s.dir / "item_templates" / file));
}

TEST_CASE("items: a kind's change reaches all that are placed but for their own values, in one step, and is saved so")
{
    Scratch s("studio-test-save-kinds");
    MapData map;
    std::string err;
    int written = 0;

    village(map);
    Editor ed(map);
    const int kind = template_index(map, 163);
    const int plain = ed.add_item(kind, 700, 700, err), bank = ed.add_item(kind, 702, 700, err);

    REQUIRE(bank >= 0);
    CHECK(map.items[(size_t)plain].own == 0u);
    TomlTable fields = map.items[(size_t)bank].table;

    table_set(fields, "description", string_value("The bank."));
    set_item_slot(fields, 4, 44);
    REQUIRE(ed.replace_item(bank, fields, err));
    CHECK(map.items[(size_t)bank].own == (OWN_DESCRIPTION | own_slot(4)));

    TomlTable changed = map.item_templates[(size_t)kind].table;

    table_set(changed, "name", string_value("Board"));
    table_set(changed, "description", string_value("A board."));
    table_set(changed, "alpha", int_value(90));
    set_item_slot(changed, 4, 1);
    set_item_slot(changed, 5, 5);
    REQUIRE(ed.replace_item_template(kind, changed, err));
    const auto look = [&map](int i) {
        const PlacedItem &it = map.items[(size_t)i];

        return it.name + "|" + table_string(it.table, "description") + "|" +
               std::to_string(table_int(it.table, "alpha")) + "|" + std::to_string(item_slot(it.table, 4)) + "|" +
               std::to_string(item_slot(it.table, 5));
    };

    CHECK(look(plain) == "Board|A board.|90|1|5");
    CHECK(look(bank) == "Board|The bank.|90|44|5");
    CHECK(map.items[(size_t)bank].x == 702);
    CHECK(ed.history.undo());
    CHECK(look(plain) == "Sign|Mind the step.|0|0|0");
    CHECK(look(bank) == "Sign|The bank.|0|44|0");
    CHECK(ed.history.redo());

    REQUIRE(ed.history.save(s.dir.string(), err, written));
    const PlacedItem &it = map.items[(size_t)bank];

    CHECK(slurp(s.dir / "items" / it.file) ==
          "# item " + std::to_string(it.number) +
                  " at 702,700\ntemp                = 163\nx                   = 702\ny                   = 700\n"
                  "description         = \"The bank.\"\nown_data            = [\n  [4, 44],\n]\n");

    REQUIRE(ed.use_kinds_values(bank, OWN_DESCRIPTION, err)); /* the kind's word again */
    CHECK(look(bank) == "Board|A board.|90|44|5");
    CHECK(ed.history.undo());
    CHECK(look(bank) == "Board|The bank.|90|44|5");
}

TEST_CASE("items: what is the kind's cannot be changed on one item, and another kind can be chosen")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    const int fire = map.item_at(808, 791);
    TomlTable fields = map.items[(size_t)fire].table;

    table_set(fields, "alpha", int_value(5));
    CHECK_FALSE(ed.replace_item(fire, fields, err));
    CHECK(err.rfind("alpha comes from the kind", 0) == 0);
    CHECK_FALSE(ed.history.can_undo());

    fields = map.items[(size_t)fire].table;
    table_set(fields, "description", string_value("Hot."));
    table_set(fields, "temp", int_value(296));
    REQUIRE(ed.replace_item(fire, fields, err));
    CHECK(map.items[(size_t)fire].name == "Black Candle");
    CHECK(table_first(map.items[(size_t)fire].table, "light") == 30);
    CHECK(table_string(map.items[(size_t)fire].table, "description") == "Hot.");
    table_set(fields, "temp", int_value(9999));
    CHECK_FALSE(ed.replace_item(fire, fields, err));
}

TEST_CASE("items: the form's fields replace the item's, keeping the field order")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    const int fire = item_index(map, 3);
    TomlTable fields = map.items[(size_t)fire].table;

    table_set(fields, "name", string_value("Big Fire"));
    TomlValue sprite = map.item_schema.zero_for("sprite");

    sprite.array[0].integer = 123;
    table_set(fields, "sprite", sprite);
    table_set(fields, "active", int_value(55)); /* a field the item did not have */
    REQUIRE(ed.replace_item(fire, fields, err));
    const PlacedItem &it = map.items[(size_t)fire];

    CHECK(it.name == "Big Fire");
    CHECK(it.sprite == 123);
    CHECK(table_int(it.table, "active") == 55);
    CHECK(map.item_schema.index_of(it.table[3].first) <= map.item_schema.index_of(it.table[4].first));
    for (size_t i = 1; i < it.table.size(); i++) { /* in the field order */
        CHECK(map.item_schema.index_of(it.table[i - 1].first) < map.item_schema.index_of(it.table[i].first));
    }
    CHECK(ed.history.undo());
    CHECK(map.items[(size_t)fire].name == "Fire in Bowl");
    CHECK(table_find(map.items[(size_t)fire].table, "active") == nullptr);
    /* refused */
    TomlTable bad = map.items[(size_t)fire].table;

    table_set(bad, "used", int_value(0));
    CHECK_FALSE(ed.replace_item(fire, bad, err));
    bad = map.items[(size_t)fire].table;
    table_set(bad, "x", int_value(5000));
    CHECK_FALSE(ed.replace_item(fire, bad, err));
    /* the same fields again: nothing to undo */
    const bool had = ed.history.can_undo();

    CHECK(ed.replace_item(fire, map.items[(size_t)fire].table, err));
    CHECK(ed.history.can_undo() == had);
}

TEST_CASE("items: saving writes, renames and removes the item files and nothing else")
{
    Scratch s("studio-test-save-items");
    MapData map;
    std::string err;

    village(map);
    fs::create_directories(s.dir / "items");
    fs::create_directories(s.dir / "map");
    for (const char *f : {"000003-fire-in-bowl.toml", "000007-invisible.toml"}) {
        fs::copy_file(fs::path(CONTENT) / "items" / f, s.dir / "items" / f);
    }
    fs::copy(fs::path(CONTENT) / "item_templates", s.dir / "item_templates"); /* the kinds of the two */
    const std::string untouched = slurp(s.dir / "items" / "000007-invisible.toml");
    Editor ed(map);
    const int fire = item_index(map, 3);
    TomlTable fields = map.items[(size_t)fire].table;

    table_set(fields, "name", string_value("Big Fire!"));
    REQUIRE(ed.replace_item(fire, fields, err));
    REQUIRE(ed.move_item(fire, 809, 791, err));
    const int copy = ed.duplicate_item(fire, err);

    REQUIRE(copy >= 0);
    int written = 0;

    REQUIRE(ed.history.save(s.dir.string(), err, written));
    CHECK(written == 2);
    CHECK_FALSE(ed.history.dirty());
    CHECK_FALSE(fs::exists(s.dir / "items" / "000003-fire-in-bowl.toml")); /* renamed */
    REQUIRE(fs::exists(s.dir / "items" / "000003-big-fire.toml"));
    const std::string text = slurp(s.dir / "items" / "000003-big-fire.toml");

    CHECK(text.rfind("# item 3 at 809,791\n", 0) == 0);
    CHECK(text.find("name                = \"Big Fire!\"") != std::string::npos);
    CHECK(text.find("x                   = 809") != std::string::npos);
    CHECK(fs::exists(s.dir / "items" / content_file_name(6, map.items[(size_t)copy].number, "Big Fire!")));
    CHECK(slurp(s.dir / "items" / "000007-invisible.toml") == untouched);
    /* the folder loads again, with the edits */
    MapData again;

    REQUIRE(again.load(s.dir.string(), err));
    CHECK(again.items.size() == 3);
    CHECK(again.item_at(809, 791) >= 0);
    /* deleting removes the file */
    REQUIRE(ed.delete_item(fire));
    REQUIRE(ed.history.save(s.dir.string(), err, written));
    CHECK_FALSE(fs::exists(s.dir / "items" / "000003-big-fire.toml"));
    CHECK(ed.history.undo()); /* the delete comes back and is written again */
    REQUIRE(ed.history.save(s.dir.string(), err, written));
    CHECK(fs::exists(s.dir / "items" / "000003-big-fire.toml"));
}

TEST_CASE("a fixture template becomes the tile's object and blocking flags, not an item")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    int fixture = -1, usable = -1;

    for (int i = 0; i < (int)map.item_templates.size(); i++) {
        const ItemTemplate &t = map.item_templates[(size_t)i];
        const bool blocks = (table_int(t.table, "flags") & 3) != 0;

        if (is_fixture(t) && blocks && table_first(t.table, "sprite") > 0 && fixture < 0) {
            fixture = i;
        }
        if (!is_fixture(t) && usable < 0 && table_int(t.table, "driver") != 33) {
            usable = i;
        }
    }
    REQUIRE(fixture >= 0);
    REQUIRE(usable >= 0);
    int x = 900, y = 900;
    while (map.item_at(x, y) >= 0) {
        x++;
    }
    const size_t items = map.items.size();
    int item = 5;
    const ItemTemplate &t = map.item_templates[(size_t)fixture];
    const int64_t flags = table_int(t.table, "flags");

    REQUIRE(ed.place_template(fixture, x, y, item, err));
    CHECK(item == -1);
    CHECK(map.items.size() == items);
    CHECK(map.at(x, y).fsprite == table_first(t.table, "sprite"));
    CHECK(((map.at(x, y).flags & 1) != 0) == ((flags & 1) != 0));
    CHECK(((map.at(x, y).flags & 2) != 0) == ((flags & 2) != 0));
    ed.history.undo();
    CHECK(map.at(x, y).fsprite == 0);
    REQUIRE(ed.place_template(usable, x, y, item, err));
    CHECK(item >= 0);
    CHECK_FALSE(ed.place_template(fixture, x, y, item, err)); /* an item stands here */
}

TEST_CASE("a ready-made object is painted with the flags it blocks with, until another picture is the brush")
{
    MapData map;

    village(map);
    Editor ed(map);
    const std::vector<int> trees = object_templates(map, "oak");

    REQUIRE(trees.size() == 1);
    const ItemTemplate &oak = map.item_templates[(size_t)trees[0]];
    const int sprite = (int)table_first(oak.table, "sprite");

    CHECK(object_templates(map, std::to_string(oak.number)) == trees);
    CHECK(object_templates(map, "sign").empty()); /* it can be looked at: an item */
    CHECK(object_flags(oak) == (MF_MOVEBLOCK | MF_SIGHTBLOCK));
    ed.brush.layer = Layer::Fsprite;
    ed.brush.use_object(oak.number, sprite, object_flags(oak));
    const uint32_t before = map.at(700, 700).flags;

    ed.paint_rect(700, 700, 702, 700);
    CHECK(map.at(702, 700).fsprite == sprite);
    CHECK(map.at(702, 700).flags == (before | MF_MOVEBLOCK | MF_SIGHTBLOCK));
    ed.brush.use_sprite(sprite); /* the picture alone */
    ed.paint_rect(700, 702, 702, 702);
    CHECK(map.at(702, 702).fsprite == sprite);
    CHECK(map.at(702, 702).flags == before);
    CHECK(ed.history.undo());
    CHECK(ed.history.undo());
    CHECK(map.at(702, 700).fsprite == 0);
    CHECK(map.at(702, 700).flags == before);
}
