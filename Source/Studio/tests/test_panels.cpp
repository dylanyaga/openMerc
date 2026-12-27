/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The item workflows' panels, used through their widgets: the lists on the left and the form on the right. */
#include "village.h"

#include "app/item_form.h"
#include "app/item_list.h"
#include "app/loot_panel.h"
#include "app/pentagram_panel.h"
#include "app/pole_panel.h"
#include "app/portal_panel.h"
#include "app/shrine_panel.h"
#include "app/spawner_panel.h"
#include "gfx/sprite_store.h"
#include "Common/tests/ui_screen.h"
#include "world/loot.h"

namespace {

/* the village, an editor on it, and the state the item panels share */
struct Bench {
    MapData map;
    Editor ed{map};
    SpriteFiles files;
    SpriteStore store{nullptr, files};
    ItemUi ui;
    ItemPanelResult last; /* what the form asked for: the message stays until the next one */

    Bench()
    {
        village(map);
    }
    void select(int number)
    {
        ui.selected = -1;
        for (size_t i = 0; i < map.items.size(); i++) {
            if (map.items[i].number == number && !map.items[i].deleted) {
                ui.selected = (int)i;
            }
        }
        REQUIRE(ui.selected >= 0);
    }
    const PlacedItem &item() const
    {
        return map.items[(size_t)ui.selected];
    }
    void heard(const ItemPanelResult &r)
    {
        last.centre |= r.centre;
        if (!r.message.empty()) {
            last.message = r.message;
        }
    }
};

std::string text_of(const TomlTable &t)
{
    RecordFile r;

    r.table = t;
    return record_text(r);
}

} // namespace

TEST_CASE("a mine wall is added in the form and placed by a click on the map")
{
    Bench b;

    b.select(70); /* the skull */
    UiScreen screen([&] { b.heard(spawner_form(b.ed, b.map, b.store, b.ui)); });

    CHECK(screen.shows("Mine walls that must stand for it to spawn"));
    CHECK_FALSE(screen.has("Pick"));
    screen.click("Add a mine wall");
    CHECK(mine_walls(b.item().table) == std::vector<std::pair<int, int>>{{640, 665}}); /* its own place, until */
    CHECK(b.ui.pick.of_wall(0));
    CHECK(screen.has("Click the map..."));

    std::string why;

    CHECK(finish_pick(b.ed, b.map, b.ui, 700, 30, why));
    CHECK(mine_walls(b.item().table) == std::vector<std::pair<int, int>>{{700, 30}});
    CHECK_FALSE(b.ui.pick.active());
    screen.frame();
    CHECK(screen.shows("700, 30  (gone)")); /* no mine wall stands there */
    screen.click("Remove");
    CHECK(mine_walls(b.item().table).empty());
}

TEST_CASE("a pick ends when another item is selected")
{
    Bench b;

    b.select(70);
    UiScreen screen([&] { b.heard(spawner_form(b.ed, b.map, b.store, b.ui)); });

    screen.click("Add a mine wall");
    REQUIRE(b.ui.pick.active());
    b.select(21); /* a candle */
    const std::string before = text_of(b.item().table);
    screen.frame();
    CHECK_FALSE(b.ui.pick.active());
    /* and a click that comes before the form is drawn again finds no wall to set in it */
    std::string why;

    b.ui.pick = {MapPick::What::MineWall, 0};
    CHECK(finish_pick(b.ed, b.map, b.ui, 700, 30, why));
    CHECK(text_of(b.item().table) == before);
}

TEST_CASE("where a portal leads is picked on the map")
{
    Bench b;
    PortalUi portals;

    b.select(84); /* leads to 900,900 */
    UiScreen screen([&] {
        portals.links = portal_links(b.map, b.ui.selected);
        b.heard(portal_form(b.ed, b.map, b.store, b.ui, portals));
    });

    screen.click("Pick on the map");
    CHECK(b.ui.pick.what == MapPick::What::Destination);
    screen.click("Click the map... (Esc to cancel)");
    CHECK_FALSE(b.ui.pick.active());
    screen.click("Pick on the map");
    std::string why;

    CHECK(finish_pick(b.ed, b.map, b.ui, 512, 512, why));
    const Destination d = destination_of(b.item().table, b.item().x, b.item().y);

    CHECK(d.x == 512);
    CHECK(d.y == 512);
}

TEST_CASE("every item form names its item, goes to it and deletes it")
{
    Bench b;
    PortalUi portals;
    PentagramUi pentagrams;
    const std::vector<std::pair<int, std::function<ItemPanelResult()>>> forms = {
            {70, [&] { return spawner_form(b.ed, b.map, b.store, b.ui); }},
            {80, [&] { return portal_form(b.ed, b.map, b.store, b.ui, portals); }},
            {50, [&] { return pole_form(b.ed, b.map, b.store, b.ui); }},
            {60, [&] { return shrine_form(b.ed, b.map, b.store, b.ui); }},
            {40, [&] { return pentagram_form(b.ed, b.map, b.store, b.ui, pentagrams, {}); }},
            {3, [&] { return item_panel(b.ed, b.map, b.store, b.ui); }},
    };

    for (const auto &[number, form] : forms) {
        CAPTURE(number);
        b.select(number);
        b.last = {};
        const int item = b.ui.selected;
        const PlacedItem &it = b.item();
        UiScreen screen([&, f = form] { b.heard(f()); });

        CHECK(screen.shows("tem " + std::to_string(number) + " at " + std::to_string(it.x) + ", " +
                           std::to_string(it.y)));
        screen.click("Go to");
        CHECK(b.last.centre);
        screen.click("Delete");
        CHECK(b.map.items[(size_t)item].deleted);
        CHECK(b.ui.selected == -1);
        CHECK(b.ed.history.undo());
        CHECK_FALSE(b.map.items[(size_t)item].deleted);
    }
}

TEST_CASE("a placed item's form: its kind, its own values, and the way back to the kind's")
{
    Bench b;

    b.select(51); /* a pole */
    UiScreen screen([&] { b.heard(item_panel(b.ed, b.map, b.store, b.ui)); });
    const ItemTemplate &kind = *item_template_of(b.map, (int)table_int(b.item().table, "temp"));
    std::string why;

    CHECK(screen.shows("Kind: " + kind.name));
    REQUIRE(b.ed.use_kinds_values(b.ui.selected, ~0u, why));
    screen.frame();
    CHECK_FALSE(screen.has("Reset to kind"));

    TomlTable named = b.item().table;

    table_set(named, "name", string_value("Lucky Point"));
    REQUIRE(b.ed.replace_item(b.ui.selected, named, why));
    screen.frame();
    screen.click("Reset to kind");
    CHECK(b.item().name == kind.name);
    CHECK(b.item().own == 0);
    CHECK(b.ed.history.undo());
    CHECK(b.item().name == "Lucky Point");
    /* the kind's own fields are not to be changed here */
    screen.click("From the kind (read-only)");
    CHECK_FALSE(screen.has("Add a field..."));
    screen.click("Edit kind");
    CHECK(b.map.item_templates[(size_t)b.ui.edit_template].number == kind.number);
}

TEST_CASE("an item is made a kind of its own: a copy of what it is, and its old kind lets go of it")
{
    Bench b;

    b.select(51);
    const int old_kind = (int)table_int(b.item().table, "temp");
    const size_t others = b.map.placed_of(old_kind).size() - 1, kinds = b.map.item_templates.size();
    const std::string before = text_of(b.item().table), name = b.item().name;

    REQUIRE(others > 0);
    UiScreen screen([&] { b.heard(item_panel(b.ed, b.map, b.store, b.ui)); });

    screen.click("Create kind from it");
    REQUIRE(b.map.item_templates.size() == kinds + 1);
    const ItemTemplate &made = b.map.item_templates.back();

    CHECK(b.ui.edit_template == (int)kinds);
    CHECK(made.name == name);
    CHECK(table_int(made.table, "x") == 0);
    CHECK(table_int(made.table, "temp") == 0);
    CHECK(b.map.placed_of(made.number) == std::vector<int>{b.ui.selected});
    CHECK(b.map.placed_of(old_kind).size() == others);
    CHECK(b.item().own == 0);
    CHECK(b.ed.history.undo()); /* one step */
    CHECK(text_of(b.item().table) == before);
    CHECK(b.map.placed_of(old_kind).size() == others + 1);
}

TEST_CASE("the kind's form says how many are placed and goes from one to the next")
{
    Bench b;

    b.select(51);
    const int number = (int)table_int(b.item().table, "temp");
    const std::vector<int> placed = b.map.placed_of(number);

    REQUIRE(placed.size() > 1);
    b.ui.edit_template = (int)(item_template_of(b.map, number) - b.map.item_templates.data());
    b.ui.edit_selected_seen = b.ui.selected = placed.back();
    UiScreen screen([&] { b.heard(template_panel(b.ed, b.map, b.store, b.ui)); });

    CHECK(screen.shows(std::to_string(placed.size()) + " placed"));
    screen.click("Go to next"); /* round to the first */
    CHECK(b.ui.selected == placed.front());
    CHECK(b.last.centre);
    CHECK(b.ui.edit_template >= 0); /* the form stays open */
    screen.click("Go to next");
    CHECK(b.ui.selected == placed[1]);
}

TEST_CASE("a pole gets a new name, and a bit of its own when it shares one")
{
    Bench b;

    b.select(51);
    TomlTable same = b.item().table;
    std::string err;

    set_item_slot(same, 0, 1); /* the first pole's bit */
    REQUIRE(b.ed.replace_item(b.ui.selected, same, err));
    UiScreen screen([&] { b.heard(pole_form(b.ed, b.map, b.store, b.ui)); });

    screen.type("##Name", "Lucky Point");
    CHECK(b.item().name == "Lucky Point");
    CHECK(screen.shows("Bit 0"));
    screen.click("Use free bit (1)");
    CHECK(pole_bit(b.item().table) == 1);
    CHECK(b.last.message.find("Now has bit 1") == 0);
    screen.frame();
    CHECK_FALSE(screen.has("Use free bit (1)")); /* nothing is wrong any more */
}

TEST_CASE("the lists show what the filter lets through, and a click on a row selects the item")
{
    Bench b;
    PoleUi poles_ui;

    snprintf(poles_ui.filter, sizeof(poles_ui.filter), "653,635");
    UiScreen screen([&] { pole_list(b.ed, b.map, b.ui, poles_ui); });

    CHECK(screen.shows("1 of 2 poles"));
    CHECK_FALSE(screen.has("Bit 0"));
    b.ui.armed = 3;
    screen.click("Bit 1");
    CHECK(b.item().number == 51);
    CHECK(b.ui.go_to);
    CHECK(b.ui.armed == -1);
}

TEST_CASE("a list by kind opens the kinds the filter finds something in")
{
    Bench b;
    KindUi state;

    b.ui.placed = true;
    b.ui.family = ItemFamily::Spawner;
    UiScreen screen([&] { kind_list(SPAWNER_FAMILY, b.ed, b.map, b.ui, state); });

    CHECK(screen.shows("1 spawners"));
    CHECK(screen.has("Mine skulls (1)"));
    CHECK_FALSE(screen.has("Graves (0)"));
    screen.type("##kindfilter", "guard"); /* what it spawns */
    screen.click("Skull");
    CHECK(b.item().number == 70);
    screen.type("##kindfilter", "gargoyle");
    CHECK_FALSE(screen.has("Mine skulls (1)"));
}

TEST_CASE("the wizard arms the spawner it is told of: no new kind for a name")
{
    Bench b;
    KindUi state;
    const size_t before = b.map.item_templates.size();
    UiScreen screen([&] { kind_list(SPAWNER_FAMILY, b.ed, b.map, b.ui, state); }, 700);

    screen.click("New spawner...");
    screen.click("Next"); /* no type yet: the button is dead */
    CHECK(state.frame.step == 0);
    screen.click("Mine skulls");
    screen.click("Next");
    screen.type("##name", "Grinning Skull");
    screen.click("Next");
    CHECK(state.frame.step == KIND_STEP_CONTENT);
    screen.click("Next");
    screen.click("Next");
    CHECK(screen.shows("Grinning Skull  (Mine skulls)"));
    CHECK(screen.shows("Guard (6)"));
    CHECK(screen.shows("The mine walls it needs are set on each placed one"));
    CHECK(screen.shows("with its own name and settings"));
    screen.click("Create and place");
    CHECK(b.map.item_templates.size() == before);
    CHECK(b.ed.brush.tool == Tool::Item);
    REQUIRE(b.ui.armed >= 0);
    int made = -1;
    std::string why;

    made = b.ed.add_item(b.ui.armed, 700, 700, why, b.ui.armed_own);
    REQUIRE(made >= 0);
    CHECK(b.map.items[(size_t)made].name == "Grinning Skull");
    CHECK(mine_walls(b.map.items[(size_t)made].table).empty()); /* the kind it was made from has two */
    b.ui.arm(b.ui.armed);                                       /* picked in the list: as the kind is */
    CHECK(b.ui.armed_own.empty());
}

TEST_CASE("the wizard does not go on while the spawner calls up nothing")
{
    Bench b;
    KindUi state;

    village_template(b.map, 444, "name = \"Dull Skull\"\nsprite = [402, 0]\ndriver = " + std::to_string(IDR_SPAWN));
    UiScreen screen([&] { kind_list(SPAWNER_FAMILY, b.ed, b.map, b.ui, state); }, 700);

    screen.click("New spawner...");
    screen.click("Skulls and candles");
    screen.click("Next");
    screen.click("Next");
    REQUIRE(state.frame.step == KIND_STEP_CONTENT);
    screen.click("Next");
    CHECK(state.frame.step == KIND_STEP_CONTENT);
    set_item_slot(state.draft.fields, 2, 6); /* the guard */
    screen.frame();
    screen.click("Next");
    CHECK(state.frame.step == KIND_STEP_SETTINGS);
}

TEST_CASE("a sprite is chosen from a file: the dialog's answer, a new sprite, the item's picture")
{
    Scratch gfx("studio-chooser-gfx"), from("studio-chooser-from");
    SpriteFiles files;
    std::string err;

    write_test_png(new_sprite(gfx.dir, 402), 32, 32, 90);
    write_test_png(from.dir / "vase.png", 32, 32, 10);
    REQUIRE(files.scan(gfx.dir.string(), err));
    SpriteStore store(nullptr, files);
    SpriteChooser chooser;
    const std::vector<int> offered = {402};
    int told = 0;
    const SpriteChoice choice = {&store,  &offered, &files,  nullptr, [&](int nr) { told = nr; },
                                 nullptr, nullptr,  &chooser};
    TomlValue sprites = record("sprite = [7, 0]")[0].second;
    bool changed = false;
    UiScreen screen([&] { changed |= sprite_field(sprites, choice); }, 600);

    screen.click("Sprite 1...");
    const std::string path = (from.dir / "vase.png").string();
    const char *const list[] = {path.c_str(), nullptr};

    FileDialog::done(chooser.import.dialog.new_ticket(), list, 0);
    screen.frame();
    CHECK(std::string(chooser.import.path) == path);
    screen.click("Import and use");
    CHECK(told == FIRST_NEW_SPRITE);
    CHECK(changed);
    CHECK(sprites.array[1].integer == FIRST_NEW_SPRITE);
    CHECK(sprites.array[0].integer == 7);
    CHECK(files.sprites().picture(told)->name == "things/vase"); /* called like the file */
    CHECK_FALSE(screen.has("None (0)"));                         /* the chooser is closed */
    screen.click("Sprite 0...");
    screen.click("None (0)");
    CHECK(sprites.array[0].integer == 0);
}

TEST_CASE("a file dialog's answer is given once, in the order of the names, and may come after the panel is gone")
{
    const char *const list[] = {"b.png", "a.png", nullptr}, *const none[] = {nullptr};
    std::vector<std::string> paths;
    void *late = nullptr;
    {
        FileDialog d;

        CHECK_FALSE(d.chosen(paths));
        FileDialog::done(d.new_ticket(), none, 0); /* cancelled */
        CHECK_FALSE(d.chosen(paths));
        FileDialog::done(d.new_ticket(), list, 0);
        REQUIRE(d.chosen(paths));
        CHECK(paths == std::vector<std::string>{"a.png", "b.png"});
        CHECK_FALSE(d.chosen(paths));
        late = d.new_ticket();
    }
    FileDialog::done(late, list, 0);
}
