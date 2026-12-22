/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What the forms and lists show: names, groups, help, order; the workspaces' table; Studio's settings. */
#include "studio_test.h"

TEST_CASE("flag names list the set bits, named or not")
{
    CHECK(flag_names(0) == "");
    CHECK(flag_names(1) == "MOVEBLOCK");
    CHECK(flag_names(1 | 4) == "MOVEBLOCK, INDOORS");
    CHECK(flag_names(1u << 12) == "bit 12");
    CHECK(flag_names(1u << 31) == "bit 31");
}

TEST_CASE("the flag tables come from Common/flags.h: names, unique bits, a colour for every map flag")
{
    uint64_t seen = 0;

    for (const NamedFlag &f : item_flag_table()) {
        const bool taken = seen >> f.bit & 1;

        CHECK_FALSE(taken);
        seen |= 1ull << f.bit;
    }
    CHECK(item_flag_table().size() == 40);
    CHECK(char_flag_table().size() == 47);
    const uint64_t extra = 1ull << 50;

    CHECK(unnamed_flags(item_flag_table(), 1ull << 3 | extra) == extra);
    for (const FlagInfo &f : map_flag_table()) {
        INFO(f.name);
        const bool coloured = f.r != 200 || f.g != 200 || f.b != 200;

        CHECK(coloured);
    }
}

TEST_CASE("the numbers and texts of a record are named")
{
    TomlTable item;
    std::string err;

    REQUIRE(toml_parse("driver = 33\n", item, err));
    const std::vector<std::string> attrib = field_labels(RecordKind::Character, "attrib", item, 5);
    const std::vector<std::string> skill = field_labels(RecordKind::Item, "skill", item, 50);
    const std::vector<std::string> data = field_labels(RecordKind::Item, "data", item, 10);

    CHECK(attrib[0] == "Braveness");
    CHECK(attrib[4] == "Strength");
    CHECK(skill[3] == "Sword");
    CHECK(data[0].find("penta_number") != std::string::npos);
    CHECK(data[9].find("level") != std::string::npos);
    CHECK(field_labels(RecordKind::Item, "name", item, 1)[0].empty());
    CHECK(field_columns(RecordKind::Item, "skill", 3) == std::vector<std::string>{"worn", "active", "needed"});
    CHECK(field_columns(RecordKind::Character, "hp", 5).size() == 5);
    CHECK(field_columns(RecordKind::Item, "sprite", 3).empty());
    CHECK(field_columns(RecordKind::Item, "hp", 2).empty());
    CHECK(field_columns(RecordKind::Item, "endurance", 3).size() == 3);
    CHECK(field_columns(RecordKind::Item, "light", 2) == std::vector<std::string>{"inactive", "active"});
    CHECK(slot_noun("npc_patrol_stops") == "patrol stop");
    CHECK(slot_noun("anything else") == "value");
    CHECK(driver_title(33).find("pentagram") != std::string::npos);
    CHECK(driver_title(250).empty());
}

TEST_CASE("the template lists are cut into groups")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    size_t fixtures = 0, objects = 0, monsters = 0, named = 0, plain = 0;

    for (const ItemTemplate &t : map.item_templates) {
        fixtures += in_item_group(t, ItemGroup::Fixtures, -1);
        objects += in_item_group(t, ItemGroup::Objects, -1);
    }
    CHECK(fixtures > 0);
    CHECK(objects > 0);
    CHECK(fixtures + objects == map.item_templates.size());
    for (const Npc &n : map.npcs) {
        monsters += in_char_group(n, CharGroup::Monsters);
        named += in_char_group(n, CharGroup::Named);
        plain += in_char_group(n, CharGroup::All);
        const bool both = in_char_group(n, CharGroup::Monsters) && in_char_group(n, CharGroup::Named);
        CHECK_FALSE(both);
    }
    CHECK(plain == map.npcs.size());
    CHECK(monsters > 0);
    CHECK(named > 0);
    CHECK(named < plain);
    const std::vector<int> drivers = drivers_in_use(map.item_templates);
    CHECK(std::find(drivers.begin(), drivers.end(), 33) != drivers.end());
    size_t pentagrams = 0;
    for (const ItemTemplate &t : map.item_templates) {
        pentagrams += in_item_group(t, ItemGroup::All, 33);
    }
    CHECK(pentagrams >= 1);
}

TEST_CASE("workspaces: each has tools, its own brush layer and overlays; switching keeps a tool it has")
{
    for (int i = 0; i < WORKSPACES; i++) {
        const Workspace w = (Workspace)i;
        const WorkspaceInfo &info = workspace_info(w);

        CHECK(info.id == w);
        CHECK((info.tool_count > 0) == info.uses_map); /* a workspace without a map has no tools */
        const bool first_ok = info.tool_count == 0 || workspace_has_tool(w, info.tools[0]);

        CHECK(first_ok);
        CHECK(workspace_tool(w, info.tools[0]) == info.tools[0]);
    }
    /* a tool the workspace lacks falls back to its first */
    CHECK(workspace_tool(Workspace::Areas, Tool::Pencil) == Tool::Select);
    CHECK(workspace_tool(Workspace::Flags, Tool::Pencil) == Tool::Pencil);
    CHECK_FALSE(workspace_has_tool(Workspace::Terrain, Tool::Wand));
    CHECK(workspace_has_tool(Workspace::Flags, Tool::Wand));
    CHECK_FALSE(workspace_has_tool(Workspace::Npcs, Tool::Pencil));
    /* the Move workflow only selects; the Terrain Builder only paints floors and fsprites and selects */
    for (const Tool t : {Tool::Pencil, Tool::Rect, Tool::Fill, Tool::Pick, Tool::Item, Tool::Wand, Tool::Area}) {
        CHECK_FALSE(workspace_has_tool(Workspace::Move, t));
    }
    CHECK(workspace_info(Workspace::Move).tool_count == 2);
    CHECK(workspace_has_tool(Workspace::Move, Tool::Select));
    CHECK(workspace_has_tool(Workspace::Move, Tool::Region));
    for (const Tool t : {Tool::Item, Tool::Wand, Tool::Area}) {
        CHECK_FALSE(workspace_has_tool(Workspace::Terrain, t));
    }
    CHECK(workspace_has_tool(Workspace::Terrain, Tool::Pencil));
    CHECK(workspace_info(Workspace::Move).mask.items);
    CHECK(workspace_info(Workspace::Move).mask.npcs);
    CHECK_FALSE(workspace_info(Workspace::Terrain).mask.items);
    CHECK(workspace_works_on_tiles(Workspace::Move));
    /* the layer belongs to the workspace, but Terrain keeps a floor or object choice */
    CHECK(workspace_layer(Workspace::Flags, Layer::Floor) == Layer::Flags);
    CHECK(workspace_layer(Workspace::Zones, Layer::Flags) == Layer::Zone);
    CHECK(workspace_layer(Workspace::Terrain, Layer::Fsprite) == Layer::Fsprite);
    CHECK(workspace_layer(Workspace::Terrain, Layer::Flags) == Layer::Floor);
    /* each shows what its work needs */
    CHECK(workspace_has_tool(Workspace::Areas, Tool::Area));
    /* the view toggles are one set for all; only the overlays are tied to their own workspace */
    CHECK(workspace_info(Workspace::Npcs).view.show_npcs);
    CHECK(workspace_info(Workspace::Terrain).view.show_npcs);
    CHECK_FALSE(workspace_info(Workspace::Areas).view.area_names);
    CHECK_FALSE(workspace_info(Workspace::Zones).view.zone_overlay);
    CHECK(hidden_wall_sprite(1210) == 1211);
    CHECK(workspace_info(Workspace::Items).mask.items);
    CHECK_FALSE(workspace_info(Workspace::Items).mask.tiles);
    CHECK(workspace_works_on_tiles(Workspace::Flags));
    CHECK_FALSE(workspace_works_on_tiles(Workspace::Items));
    /* --workspace takes a name or a prefix, any case */
    Workspace w = Workspace::Terrain;

    CHECK(workspace_named("AREAS", w));
    CHECK(w == Workspace::Areas);
    CHECK(workspace_named("npc", w));
    CHECK(w == Workspace::Npcs);
    CHECK(workspace_named("rec", w));
    CHECK(w == Workspace::Recipes);
    CHECK_FALSE(workspace_info(Workspace::Recipes).uses_map);
    CHECK_FALSE(workspace_named("nothing", w));
    CHECK_FALSE(workspace_named("", w));
}

TEST_CASE("workspaces: the item workspaces each edit one family; the keys 1..9 and 0 are one workspace each")
{
    CHECK(workspace_info(Workspace::Items).family == ItemFamily::Plain);
    CHECK(workspace_info(Workspace::Pentagrams).family == ItemFamily::Pentagram);
    CHECK(workspace_edits_items(Workspace::Pentagrams));
    CHECK_FALSE(workspace_edits_items(Workspace::Move)); /* Move carries every item but edits none */
    std::set<int> digits;

    for (int i = 0; i < WORKSPACES; i++) {
        const int d = workspace_key_digit((Workspace)i);

        CHECK(d <= 9);
        if (d >= 0) {
            CHECK(digits.insert(d).second);
        }
    }
    TomlTable penta, plain;

    table_set(penta, "driver", int_value(33));
    table_set(plain, "driver", int_value(2));
    CHECK(workspace_takes_item(Workspace::Pentagrams, penta));
    CHECK_FALSE(workspace_takes_item(Workspace::Pentagrams, plain));
    CHECK(workspace_takes_item(Workspace::Items, plain));
    CHECK_FALSE(workspace_takes_item(Workspace::Items, penta));
    CHECK(workspace_takes_item(Workspace::Move, penta)); /* a workspace that edits no items takes them all */
}

TEST_CASE("poles and shrines have workspaces of their own, and each takes only its own items")
{
    CHECK(workspace_info(Workspace::Poles).family == ItemFamily::Pole);
    CHECK(workspace_info(Workspace::Shrines).family == ItemFamily::Shrine);
    CHECK(workspace_edits_items(Workspace::Poles));
    CHECK(workspace_edits_items(Workspace::Shrines));
    TomlTable pole, shrine, plain;

    table_set(pole, "driver", int_value(driver::EXPLORERPOINT));
    table_set(shrine, "driver", int_value(driver::SEYANSHRINE));
    CHECK(workspace_takes_item(Workspace::Poles, pole));
    CHECK_FALSE(workspace_takes_item(Workspace::Poles, shrine));
    CHECK(workspace_takes_item(Workspace::Shrines, shrine));
    CHECK_FALSE(workspace_takes_item(Workspace::Items, pole));
    CHECK_FALSE(workspace_takes_item(Workspace::Items, shrine));
    CHECK(workspace_takes_item(Workspace::Items, plain));
    Workspace w;

    CHECK(workspace_named("poles", w));
    CHECK(w == Workspace::Poles);
    CHECK(workspace_named("shr", w));
    CHECK(w == Workspace::Shrines);
}

TEST_CASE("lists go by number, or by name and then number; the case of a name does not matter")
{
    std::vector<Npc> all(5);
    const char *names[] = {"zed", "Bob", "bob", "Amy", "bob"};
    const int numbers[] = {10, 7, 3, 99, 5};

    for (size_t i = 0; i < all.size(); i++) {
        all[i].name = names[i];
        all[i].number = numbers[i];
    }
    std::vector<int> rows = {0, 1, 2, 3, 4};

    sort_rows_by_number(all, rows);
    CHECK(rows == std::vector<int>{2, 4, 1, 0, 3}); /* 3, 5, 7, 10, 99 */
    rows = {0, 1, 2, 3, 4};
    sort_rows_by_name(all, rows);
    CHECK(rows == std::vector<int>{3, 2, 4, 1, 0}); /* Amy, bob 3, bob 5, Bob 7, zed */
    rows = {};
    sort_rows_by_name(all, rows);
    CHECK(rows.empty());
}

TEST_CASE("Studio's settings: defaults without a file, the saved widths back, a bad file or value made safe")
{
    Scratch d("studio-settings-test");
    const std::string file = (d.dir / "settings.toml").string();

    CHECK(load_settings(file) == StudioSettings{});
    CHECK(load_settings("") == StudioSettings{});

    StudioSettings s;

    s.left_panel = 400;
    s.right_panel = 512;
    REQUIRE(save_settings(file, s));
    CHECK(load_settings(file) == s);
    CHECK_FALSE(fs::exists(file + ".tmp"));
    CHECK_FALSE(save_settings("", s));
    CHECK_FALSE(save_settings((d.dir / "nowhere" / "settings.toml").string(), s));

    d.write("settings.toml", "left_panel = 5\nright_panel = 999999\n"); /* too small, too big */
    s = load_settings(file);
    CHECK(s.left_panel == MIN_LEFT_PANEL);
    CHECK(s.right_panel == MAX_PANEL);
    d.write("settings.toml", "left_panel = \"wide\"\nright_panel = 300\n"); /* one that is no number */
    s = load_settings(file);
    CHECK(s.left_panel == DEFAULT_LEFT_PANEL);
    CHECK(s.right_panel == 300);
    d.write("settings.toml", "this is = = not toml [\n");
    CHECK(load_settings(file) == StudioSettings{});
}

TEST_CASE("every field a form shows has a readable label and an explanation")
{
    for (const RecordField &f : character_record) {
        const FieldGroup g = field_group(RecordKind::Character, f.column);
        const bool content = g != FieldGroup::Runtime && g != FieldGroup::Player && g != FieldGroup::State;

        INFO("character field ", f.column);
        if (content) {
            const FieldHelp *h = field_help(RecordKind::Character, f.column);

            REQUIRE(h != nullptr);
            CHECK(std::string(h->label).size() > 2);
            CHECK(std::string(h->help).size() > 10);
            CHECK(field_title(RecordKind::Character, f.column) == h->label);
        }
        CHECK(field_tooltip(RecordKind::Character, f.column).find(f.column) != std::string::npos);
    }
    for (const RecordField &f : item_record) {
        INFO("item field ", f.column);
        const FieldHelp *h = field_help(RecordKind::Item, f.column);

        REQUIRE(h != nullptr);
        CHECK(std::string(h->label).size() > 2);
        CHECK(std::string(h->help).size() > 10);
    }
    /* every heading field_columns can give has an explanation */
    for (const char *key : {"attrib", "skill", "hp", "endurance", "mana"}) {
        for (const std::string &h : field_columns(RecordKind::Item, key, 3)) {
            CHECK(column_help(RecordKind::Item, h) != nullptr);
        }
        for (const std::string &h : field_columns(RecordKind::Character, key, 5)) {
            CHECK(column_help(RecordKind::Character, h) != nullptr);
        }
    }
    for (const std::string &h : field_columns(RecordKind::Item, "armor", 2)) {
        CHECK(column_help(RecordKind::Item, h) != nullptr);
    }
    /* what has no entry still gets a readable title, without the engine's prefix */
    CHECK(field_title(RecordKind::Character, "state_talked_to") == "Talked to");
    CHECK(field_title(RecordKind::Item, "something_new") == "Something new");
}

TEST_CASE("every character and item field is in a group of its own kind's form, none falls into Other")
{
    for (const RecordField &f : character_record) {
        INFO("character field ", f.column);
        const FieldGroup g = field_group(RecordKind::Character, f.column);
        const auto &order = group_order(RecordKind::Character);

        CHECK(g != FieldGroup::Other);
        CHECK(std::find(order.begin(), order.end(), g) != order.end());
    }
    for (const RecordField &f : item_record) {
        INFO("item field ", f.column);
        const FieldGroup g = field_group(RecordKind::Item, f.column);
        const auto &order = group_order(RecordKind::Item);

        CHECK(g != FieldGroup::Other);
        CHECK(std::find(order.begin(), order.end(), g) != order.end());
    }
    CHECK(field_group(RecordKind::Item, "something_new") == FieldGroup::Other); /* an unknown field is not lost */
    CHECK(field_group(RecordKind::Character, "npc_say_something") == FieldGroup::Speech);
    CHECK(field_group(RecordKind::Character, "state_talked_to") == FieldGroup::State);
    CHECK(std::string(group_title(FieldGroup::Identity)) == "Identity");
    /* each form lists every group once, Other last */
    for (RecordKind k : {RecordKind::Item, RecordKind::Character}) {
        const auto &order = group_order(k);
        std::set<FieldGroup> seen(order.begin(), order.end());

        CHECK(seen.size() == order.size());
        CHECK(order.back() == FieldGroup::Other);
    }
}

TEST_CASE("fields that hold template numbers or skills say what they point to")
{
    CHECK(field_ref(RecordKind::Character, "item") == RefKind::ItemTemplate);
    CHECK(field_ref(RecordKind::Character, "worn") == RefKind::ItemTemplate);
    CHECK(field_ref(RecordKind::Character, "npc_sale") == RefKind::ItemTemplate);
    CHECK(field_ref(RecordKind::Character, "npc_protect_template") == RefKind::CharTemplate);
    CHECK(field_ref(RecordKind::Character, "npc_teach_skill") == RefKind::Skill);
    CHECK(field_ref(RecordKind::Item, "temp") == RefKind::ItemTemplate);
    CHECK(field_ref(RecordKind::Item, "data") == RefKind::None);
    CHECK(field_ref(RecordKind::Character, "hp") == RefKind::None);

    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    /* Geoffrey's worn list and what he sells are item templates */
    const Npc *geoffrey = nullptr;

    for (const Npc &n : map.npcs) {
        if (n.number == 5) {
            geoffrey = &n;
        }
    }
    REQUIRE(geoffrey);
    const TomlValue *worn = toml_find(geoffrey->table, "worn");

    REQUIRE(worn);
    int named = 0;

    for (const TomlValue &e : worn->array) {
        if (e.integer > 0) {
            CHECK_FALSE(ref_name(map, RefKind::ItemTemplate, (int)e.integer).empty());
            named++;
        }
    }
    CHECK(named > 0);
    CHECK(ref_name(map, RefKind::ItemTemplate, 0).empty());
    CHECK(ref_name(map, RefKind::ItemTemplate, 99999999).empty());
    CHECK(ref_name(map, RefKind::CharTemplate, 5) == "Geoffrey");
    CHECK(ref_name(map, RefKind::Skill, 0) == "Hand to Hand");
    CHECK(ref_name(map, RefKind::Skill, -1).empty());
    CHECK(ref_name(map, RefKind::Skill, MAXSKILL).empty());
}

TEST_CASE("workspaces: the rail has each once, NPCs under Items")
{
    std::set<int> seen;

    for (int i = 0; i < WORKSPACES; i++) {
        seen.insert((int)workspace_at(i));
    }
    CHECK(seen.size() == (size_t)WORKSPACES);
    CHECK(workspace_at((int)Workspace::Items + 1) == Workspace::Npcs);
}
