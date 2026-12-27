/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The forms for zones, recipes and several NPCs at once, and the grids of sprites, used through their widgets. */
#include "village.h"

#include "app/item_panel.h"
#include "app/panels.h"
#include "app/recipe_panel.h"
#include "app/sprite_chooser.h"
#include "gfx/sprite_store.h"
#include "Common/tests/ui_screen.h"

namespace {

/* the village and an editor on it */
struct Ground {
    MapData map;
    Editor ed{map};
    std::string said; /* the last thing a form said */

    Ground()
    {
        village(map);
    }
    void heard(const std::string &s)
    {
        if (!s.empty()) {
            said = s;
        }
    }
    int npc(int number) const
    {
        for (size_t i = 0; i < map.npcs.size(); i++) {
            if (map.npcs[i].number == number) {
                return (int)i;
            }
        }
        return -1;
    }
};

using Effects = std::vector<ZoneEffect>;
using Spells = std::vector<WeatherSpell>;
using Rows = std::vector<RecipeBook::Row>;

/* the right mouse button on the nth widget with this label */
void right_click(UiScreen &screen, const std::string &label, int nth)
{
    const ImVec2 at = screen.place_of(label, nth);

    screen.move_to(at.x, at.y);
    screen.hold(true, 1);
    screen.hold(false, 1);
    screen.frame();
}

/* opens the drop-down at the left of the row that ends in the nth x (ImGui tells no name of a drop-down) */
void open_kind_beside_x(UiScreen &screen, int nth)
{
    screen.move_to(40, screen.place_of("x", nth).y);
    screen.hold(true);
    screen.hold(false);
    screen.frame();
}

/* opens the list behind the button, narrows it to what fits `filter`, and takes `item` */
void pick(UiScreen &screen, const std::string &button, const std::string &filter, const std::string &item, int nth = 0)
{
    screen.click(button, nth);
    screen.type("##filter", filter);
    screen.click(item);
}

} // namespace

TEST_CASE("a zone's form: what it changes is the zone's when Apply is pressed, in one step, and follows an undo")
{
    Ground g;
    ZoneUi ui;
    UiScreen screen([&] { g.heard(zone_form(g.ed, g.map, ui, 1)); });

    CHECK(screen.shows("Zone 1"));
    screen.type("##zname", "Old Village");
    screen.click("Weather also falls indoors");
    screen.click("Add an effect");
    CHECK(g.map.zones[1].name == "Village"); /* not yet */
    CHECK(g.map.zones[1].effects.empty());
    screen.click("Apply");
    CHECK(g.map.zones[1].name == "Old Village");
    CHECK(g.map.zones[1].indoors);
    CHECK(g.map.zones[1].effects == Effects{{ZE_FOG, 50}});
    CHECK(g.map.zones[2].name == "Hills");
    CHECK(g.said.empty());
    REQUIRE(g.ed.history.undo());
    CHECK(g.map.zones[1].name == "Village");
    CHECK_FALSE(g.map.zones[1].indoors);
    screen.frame();
    CHECK(ui.form == g.map.zones[1]);
}

TEST_CASE("a zone's form: another zone's values come with the zone, and no zone has no form")
{
    Ground g;
    ZoneUi ui;
    int zone = 1;
    UiScreen screen([&] { g.heard(zone_form(g.ed, g.map, ui, zone)); });

    screen.type("##zname", "Nowhere");
    zone = 2;
    screen.frame();
    CHECK(ui.form.name == "Hills");
    for (const int none : {0, 77}) {
        zone = none;
        screen.frame();
        CHECK_FALSE(screen.has("Apply"));
        CHECK(screen.shows("Zone " + std::to_string(none) + " does not exist."));
    }
}

TEST_CASE("a zone's effects: each new one is of a kind not there yet, one goes with its x, Apply puts them in order")
{
    Ground g;
    ZoneUi ui;
    UiScreen screen([&] { g.heard(zone_form(g.ed, g.map, ui, 2)); });

    for (int n = 0; n < 3; n++) {
        screen.click("Add an effect");
    }
    CHECK(ui.form.effects == Effects{{ZE_FOG, 50}, {ZE_CLOUDS, 50}, {ZE_RAIN, 50}});
    screen.click("x", 1);
    CHECK(ui.form.effects == Effects{{ZE_FOG, 50}, {ZE_RAIN, 50}});
    open_kind_beside_x(screen, 0);
    screen.click("snow");
    CHECK(ui.form.effects == Effects{{ZE_SNOW, 50}, {ZE_RAIN, 50}});
    screen.click("Apply");
    CHECK(g.map.zones[2].effects == Effects{{ZE_RAIN, 50}, {ZE_SNOW, 50}});
    for (int n = 0; n < 9; n++) { /* six kinds and no more */
        screen.click("Add an effect");
    }
    CHECK(ui.form.effects.size() == std::size(zone_effect_names));
    screen.click("Revert");
    CHECK(ui.form.effects == Effects{{ZE_RAIN, 50}, {ZE_SNOW, 50}});
    screen.click("x", 0);
    CHECK(ui.form.effects == Effects{{ZE_SNOW, 50}});
}

TEST_CASE("a zone's seasons: a kind of weather is added with its chance and hours, and its effects")
{
    Ground g;
    ZoneUi ui;
    UiScreen screen([&] { g.heard(zone_form(g.ed, g.map, ui, 1)); });

    screen.click("Summer (0)");
    screen.click("Add weather");
    CHECK(screen.shows("Clear weather"));
    screen.type("##chance", "3");
    screen.type("##from", "5");
    screen.type("##to", "2"); /* never less than from */
    CHECK(ui.form.climate[1] == Spells{{3, 5, 5, {}}});
    screen.type("##to", "8");
    screen.type("##chance", "0"); /* a chance of one at least */
    for (int n = 0; n < 3; n++) {
        screen.click("Add an effect to it");
    }
    CHECK_FALSE(screen.shows("Clear weather"));
    CHECK(ui.form.climate[1] == Spells{{1, 5, 8, {{ZE_FOG, 30, 60}, {ZE_CLOUDS, 30, 60}, {ZE_RAIN, 30, 60}}}});
    screen.click("x", 1);
    open_kind_beside_x(screen, 0);
    screen.click("snow");
    screen.click("Apply");
    CHECK(g.map.zones[1].climate[1] == Spells{{1, 5, 8, {{ZE_RAIN, 30, 60}, {ZE_SNOW, 30, 60}}}});
    for (const size_t other : {0, 2, 3}) {
        CHECK(g.map.zones[1].climate[other].empty());
    }
    screen.click("x", 0);
    CHECK(ui.form.climate[1] == Spells{{1, 5, 8, {{ZE_SNOW, 30, 60}}}});
}

TEST_CASE("a zone's seasons: of several kinds of weather the one goes whose button is pressed")
{
    Ground g;
    ZoneUi ui;

    g.map.zones[1].climate[3] = {{1, 2, 3, {}}, {2, 2, 3, {}}, {4, 2, 3, {{ZE_SNOW, 10, 20}}}};
    UiScreen screen([&] { g.heard(zone_form(g.ed, g.map, ui, 1)); });

    screen.click("Winter (3)");
    screen.click("Remove this weather", 1);
    CHECK(ui.form.climate[3] == Spells{{1, 2, 3, {}}, {4, 2, 3, {{ZE_SNOW, 10, 20}}}});
    CHECK(screen.has("Winter (2)"));
    screen.click("Remove this weather", 0);
    CHECK(ui.form.climate[3] == Spells{{4, 2, 3, {{ZE_SNOW, 10, 20}}}});
}

TEST_CASE("a zone's form: a painted zone is not deleted and says why, an unpainted one goes, a nameless one is refused")
{
    Ground g;
    ZoneUi ui;
    int zone = 1;
    UiScreen screen([&] { g.heard(zone_form(g.ed, g.map, ui, zone)); });

    screen.click("Delete zone");
    CHECK(g.said.find("still painted") != std::string::npos);
    CHECK(g.map.zones.count(1) == 1);
    zone = 2;
    screen.frame();
    g.said.clear();
    screen.click("##zname");
    screen.press(ImGuiMod_Ctrl, ImGuiKey_A);
    screen.press(ImGuiKey_Backspace);
    screen.click("Apply");
    CHECK_FALSE(g.said.empty());
    CHECK(g.map.zones[2].name == "Hills");
    screen.click("Delete zone");
    CHECK(g.map.zones.count(2) == 0);
    CHECK_FALSE(screen.has("Apply"));
}

TEST_CASE("a recipe book: what is chosen by name goes into the row at once, in a step of its own")
{
    Ground g;
    RecipeUi ui;
    UiScreen screen([&] { g.heard(recipe_editor(g.ed, g.map, ui)); }, 1100);
    const Rows before = g.map.recipes.potion.rows;

    CHECK(screen.shows("Potions"));
    screen.click("90  Iron Key");
    screen.type("##filter", "candle"); /* the golden and the black one */
    CHECK(screen.has("5  Golden Candle"));
    CHECK_FALSE(screen.has("800  Short Sword"));
    screen.click("5  Golden Candle");
    CHECK(g.map.recipes.potion.rows == Rows{{57, 5, 296, ""}, before[1]});
    REQUIRE(g.ed.history.undo());
    screen.frame();
    CHECK(screen.has("90  Iron Key"));
    CHECK(g.map.recipes.potion.rows == before);
    CHECK(g.said.empty());
}

TEST_CASE("a recipe book: a row goes with its x or from its menu")
{
    Ground g;
    RecipeUi ui;
    UiScreen screen([&] { g.heard(recipe_editor(g.ed, g.map, ui)); }, 1100);
    Rows &rows = g.map.recipes.potion.rows;
    const Rows before = rows;

    REQUIRE(before.size() == 2);
    screen.click("x", 1);
    CHECK(rows == Rows{before[0]});
    g.ed.history.undo();
    CHECK(rows == before);
    right_click(screen, "##row", 0);
    CHECK(screen.shows("Row 1"));
    screen.click("Delete row");
    CHECK(rows == Rows{before[1]});
    screen.click("x", 0);
    CHECK(rows.empty());
    CHECK(g.map.recipes.ring.rows.size() == 1); /* the other books keep theirs */
}

TEST_CASE("a recipe book: a new row is put together below the table and added")
{
    Ground g;
    RecipeUi ui;

    ui.book = 2; /* polishing: empty */
    UiScreen screen([&] { g.heard(recipe_editor(g.ed, g.map, ui)); }, 1100);
    Rows &rows = g.map.recipes.polish.rows;

    CHECK(screen.shows("Polishing"));
    screen.click("Add row"); /* no base */
    CHECK(rows.empty());
    CHECK_FALSE(g.said.empty());
    g.said.clear();
    screen.type("##refusal", "It is shiny enough.");
    screen.click("Add row"); /* still no base: refused, and nothing typed is lost */
    CHECK(rows.empty());
    CHECK(ui.draft.refusal == "It is shiny enough.");
    g.said.clear();
    pick(screen, "(Choose the base)", "apple", "57  Apple");
    screen.click("Add row");
    CHECK(rows == Rows{{57, 0, 0, "It is shiny enough."}});
    CHECK(g.said.empty());
    CHECK(ui.draft == RecipeBook::Row());
    pick(screen, "(Nothing in the hand)", "90", "90  Iron Key", 1); /* the first is the row's above */
    pick(screen, "(Choose the base)", "SWORD", "800  Short Sword");
    pick(screen, "(Refuses with a text)", "16", "16  Chair", 1);
    screen.click("Add row");
    CHECK(rows == Rows{{57, 0, 0, "It is shiny enough."}, {800, 90, 16, ""}});
    ui.draft.base = 57;
    ui.book = 1; /* a draft belongs to its book */
    screen.frame();
    CHECK(ui.draft == RecipeBook::Row());
}

TEST_CASE("a recipe book: what is told when no row fits, its font within the log's four, and a refusal's text")
{
    Ground g;
    RecipeUi ui;
    UiScreen screen([&] { g.heard(recipe_editor(g.ed, g.map, ui)); }, 1100);

    screen.type("##miss", "Nothing happens.");
    CHECK(g.map.recipes.potion.miss == "Nothing happens.");
    screen.type("Log font", "9");
    CHECK(g.map.recipes.potion.font == 3);
    screen.type("##refusal", "Eat it.");
    CHECK(g.map.recipes.potion.rows[1].refusal == "Eat it.");
    CHECK(g.map.recipes.ring.miss.empty());
}

TEST_CASE("the soulstone's equipment: one goes with its x, one is added by name")
{
    Ground g;
    RecipeUi ui;

    ui.book = 99; /* the last page */
    UiScreen screen([&] { g.heard(recipe_editor(g.ed, g.map, ui)); }, 1100);

    CHECK(screen.shows("Soulstone equipment"));
    CHECK(screen.shows("16  Chair"));
    screen.click("x", 0);
    CHECK(g.map.recipes.soulstone_equipment == std::set<int>{800});
    pick(screen, "", "57", "57  Apple");
    CHECK(g.map.recipes.soulstone_equipment == std::set<int>{57, 800});
}

TEST_CASE("several NPCs at once: a value they share is shown and set for all, one that differs only when asked")
{
    Ground g;
    NpcUi ui;
    const std::vector<int> three = {g.npc(5), g.npc(6), g.npc(7)};

    for (const int index : three) {
        table_set(g.map.npcs[(size_t)index].table, "gold", int_value(700));
        table_set(g.map.npcs[(size_t)index].table, "group", int_value(index));
    }
    table_set(g.map.npcs[(size_t)three[0]].table, "npc_talkative", int_value(9));
    UiScreen screen([&] { g.heard(npc_bulk_panel(g.ed, g.map, ui, three, {}).message); });
    const auto all_have = [&](const char *key, int value) {
        for (const int index : three) {
            CHECK(table_int(g.map.npcs[(size_t)index].table, key) == value);
        }
    };

    CHECK(screen.shows("3 NPCs selected"));
    CHECK(screen.shows("Different"));
    CHECK(screen.shows("Only 1 have it"));
    CHECK(ui.bulk_touched.empty());
    screen.click("Apply to all"); /* nothing changed: nothing to apply */
    CHECK(g.said.empty());
    screen.type("##v", "1200");
    CHECK(ui.bulk_touched == std::set<std::string>{"gold"});
    screen.click("Apply to all");
    all_have("gold", 1200);
    CHECK(g.said == "Changed 1 field on 3 NPCs");
    for (const int index : three) {
        CHECK(table_int(g.map.npcs[(size_t)index].table, "group") == index);
    }
    REQUIRE(g.ed.history.undo());
    all_have("gold", 700);
}

TEST_CASE("several NPCs at once: the first one's value set for all, a field added to all, and Revert")
{
    Ground g;
    NpcUi ui;
    std::vector<int> two = {g.npc(6), g.npc(7)};

    table_set(g.map.npcs[(size_t)two[0]].table, "gold", int_value(100));
    table_set(g.map.npcs[(size_t)two[1]].table, "gold", int_value(200));
    UiScreen screen([&] { g.heard(npc_bulk_panel(g.ed, g.map, ui, two, {}).message); });
    const auto gold = [&](int which) {
        return table_int(g.map.npcs[(size_t)two[(size_t)which]].table, "gold");
    };

    REQUIRE(screen.shows("Different"));
    screen.click("Set for all", 1); /* the names differ too */
    CHECK(ui.bulk_touched == std::set<std::string>{"gold"});
    screen.click("Revert");
    CHECK(ui.bulk_touched.empty());
    CHECK(screen.shows("Different"));
    screen.click("Set for all", 1);
    /* the list of fields to add, below the buttons */
    const ImVec2 above = screen.place_of("Apply to all");

    screen.move_to(above.x, above.y + ImGui::GetFrameHeightWithSpacing());
    screen.hold(true);
    screen.hold(false);
    screen.frame();
    CHECK_FALSE(screen.has("alpha")); /* the kind's, not an NPC's own */
    CHECK_FALSE(screen.has("name"));  /* all of them have it already */
    screen.click("group");
    screen.type("##v", "31", 1);
    screen.click("Apply to all");
    CHECK(g.said == "Changed 2 fields on 2 NPCs");
    for (const int which : {0, 1}) {
        CHECK(gold(which) == 100);
        CHECK(table_int(g.map.npcs[(size_t)two[(size_t)which]].table, "group") == 31);
    }
    ui.bulk_touched.insert("gold");
    two.pop_back(); /* other NPCs: another form */
    screen.frame();
    CHECK(ui.bulk_touched.empty());
    CHECK(screen.shows("1 NPCs selected"));
}

namespace {

/* pictures in a folder of their own, a renderer that draws nowhere, and what a sprite chooser takes */
struct Pictures {
    Scratch folder{"studio-forms-gfx"};
    SDL_Surface *paper = SDL_CreateSurface(8, 8, SDL_PIXELFORMAT_RGBA32);
    SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(paper);
    SpriteFiles files;
    std::unique_ptr<SpriteStore> store;
    SpriteChooser chooser;
    std::vector<int> sprites, told;
    SpriteShelf shelf;

    explicit Pictures(std::vector<int> numbers, const std::map<int, std::string> &named = {})
        : sprites(std::move(numbers))
    {
        std::string err;

        for (const int nr : sprites) {
            write_test_png(new_sprite(folder.dir, nr), 32, 32, 90);
        }
        for (const auto &[nr, name] : named) {
            write_test_png(new_sprite(folder.dir, nr, name), 32, 32, 90);
        }
        REQUIRE(renderer);
        REQUIRE(files.scan(folder.dir.string(), err));
        store = std::make_unique<SpriteStore>(renderer, files);
        shelf.read(files.sprites(), {});
    }
    ~Pictures()
    {
        chooser.import.pack.thumbs.clear();
        store.reset();
        SDL_DestroyRenderer(renderer);
        SDL_DestroySurface(paper);
    }
    SpriteChoice choice()
    {
        return {store.get(), &shelf,   &files,  nullptr, [this](int nr) { told.push_back(nr); },
                renderer,    &chooser, nullptr, nullptr};
    }
};

/* a drop-down has no label a test could find: it is the row below the box to search in */
void open_folder_menu(UiScreen &screen)
{
    const ImVec2 box = screen.place_of("##spritesearch");

    screen.move_to(box.x, box.y + ImGui::GetFrameHeightWithSpacing());
    screen.hold(true);
    screen.hold(false);
    screen.frame();
}

} // namespace

TEST_CASE("the sprite chooser: it opens in the folder of the sprite, a search looks in all, a folder ends the search")
{
    Pictures pics({402, 410, 500}, {{600, "items/potions/blue"}, {601, "items/potions/red"}, {700, "interface/frame"}});
    TomlValue sprites = record("sprite = [402, 0]")[0].second;
    int changes = 0;
    const SpriteChoice choice = pics.choice();
    UiScreen screen([&] { changes += sprite_field(sprites, choice, {"Inactive", "Active"}); }, 600);

    CHECK(screen.shows("Active"));
    CHECK(screen.shows("things/s402"));
    screen.click("Choose...");
    CHECK(pics.chooser.browse.folder == "things");
    CHECK(screen.has("##cell"));
    screen.click("##cell", 2);
    CHECK(sprites.array[0].integer == 500);
    CHECK(sprites.array[1].integer == 0);
    CHECK(changes == 1);
    CHECK_FALSE(screen.has("##cell")); /* the chooser is closed */

    screen.click("Choose...", 1); /* no picture yet: the items */
    CHECK(pics.chooser.browse.folder == "items");
    screen.type("##spritesearch", "S41");
    CHECK(screen.shows("Found in all folders  (1)"));
    screen.click("##cell");
    CHECK(sprites.array[1].integer == 410);

    screen.click("Choose...", 1);
    screen.type("##spritesearch", "blue");
    open_folder_menu(screen);
    CHECK_FALSE(screen.has("interface  (1)")); /* nothing looks like a part of the client's screen */
    screen.click("items/potions  (2)");
    screen.click("##cell", 1);
    CHECK(sprites.array[1].integer == 601);

    screen.click("Choose...", 1);
    screen.click("Cancel");
    CHECK(sprites.array[1].integer == 601);
    screen.click("Choose...", 1);
    screen.click("Use no picture");
    CHECK(sprites.array[1].integer == 0);
    CHECK(changes == 4);
}

TEST_CASE("the brush's grid: a click makes the sprite the brush on that layer, the right button copies its name")
{
    Ground g;
    Pictures pics({100, 200, 300});
    int scroll_to = -1;
    std::vector<int> many;

    UiScreen screen([&] { brush_pictures(g.ed, *pics.store, pics.sprites, Layer::Fsprite, nullptr, &scroll_to); });

    screen.click("##cell", 1);
    CHECK(g.ed.brush.sprite == 200);
    CHECK(g.ed.brush.layer == Layer::Fsprite);
    right_click(screen, "##cell", 2);
    CHECK(screen.shows("things/s300"));
    screen.click("Use as brush");
    CHECK(g.ed.brush.sprite == 300);

    /* in a long list the sprite the eyedropper took is brought into view */
    for (int nr = 1; nr <= 600; nr++) {
        many.push_back(nr);
    }
    pics.sprites = many;
    screen.frame();
    g.ed.brush.sprite = 0;
    scroll_to = 590;
    screen.frame();
    CHECK(scroll_to == 0);
    screen.frame();
    int seen = 0; /* (the test's screen draws the whole list, most of it far above the panel) */

    while (screen.place_of("##cell", seen).y < 100) {
        seen++;
    }
    screen.click("##cell", seen);
    CHECK(g.ed.brush.sprite > 500);
    CHECK(g.ed.brush.sprite <= 590);
}

TEST_CASE("a graphics pack: its pictures are selected by hand or all that are shown, and imported under names of their "
          "own")
{
    Pictures pics({402});
    Scratch pack("studio-forms-pack");
    PackImport &ui = pics.chooser.import.pack;
    const SpriteChoice choice = pics.choice();
    int first = 0;

    for (const char *name : {"00100.png", "00101.png", "00402.png"}) {
        write_test_png(pack.dir / name, 32, 32, 10);
    }
    write_test_png(pack.dir / "00150.png", NEW_SPRITE_SIZE_MAX, 4, 10);
    write_test_png(pack.dir / "00102.png", NEW_SPRITE_SIZE_MAX + 1, 4, 10);
    UiScreen screen(
            [&] {
                if (const int made = pack_import(choice, ui)) {
                    first = made;
                }
            },
            900);

    screen.click("Import from a graphics pack (gx00, pnglib or loose files)");
    screen.type("##packpath", pack.dir.string());
    screen.click("Open");
    CHECK(screen.shows("5 pictures in"));
    screen.click("##cell", 0); /* 100: on, off and on again */
    CHECK(ui.picked == std::set<int>{100});
    screen.click("##pick", 0);
    CHECK(ui.picked.empty());
    screen.click("##pick", 0);
    screen.click("##cell", 2); /* 102 is too big */
    screen.click("##pick", 2);
    CHECK(ui.picked == std::set<int>{100});
    screen.click("Clear selection");
    CHECK(ui.picked.empty());
    screen.type("##packfilter", "100-140");
    screen.click("Select shown");
    CHECK(ui.picked == std::set<int>{100, 101});
    screen.type("##packfilter", "402");
    screen.click("Select shown");
    CHECK(ui.picked == std::set<int>{100, 101, 402});
    screen.click("Import 3 selected");
    CHECK(pics.told == std::vector<int>{FIRST_NEW_SPRITE, FIRST_NEW_SPRITE + 1, FIRST_NEW_SPRITE + 2});
    CHECK(first == FIRST_NEW_SPRITE);
    CHECK(ui.picked.empty());
    CHECK(fs::exists(pics.folder.dir / "things/pack_101.png"));
    CHECK_FALSE(fs::exists(pics.folder.dir / "things/pack_150.png"));
    CHECK(screen.shows("Imported 3 sprites: things/pack_100 to things/pack_402"));

    screen.type("##packfilter", "150"); /* as wide as a sprite may be */
    screen.click("Select shown");
    screen.click("Import 1 selected");
    CHECK(pics.told.back() == FIRST_NEW_SPRITE + 3);
    CHECK(screen.shows("Imported 1 sprite: things/pack_150"));
}

TEST_CASE("a graphics pack: a folder without pictures says so")
{
    Pictures pics({402});
    Scratch empty("studio-forms-no-pack");
    PackImport &ui = pics.chooser.import.pack;
    const SpriteChoice choice = pics.choice();
    UiScreen screen([&] { pack_import(choice, ui); }, 900);

    screen.click("Import from a graphics pack (gx00, pnglib or loose files)");
    screen.type("##packpath", empty.dir.string());
    screen.click("Open");
    CHECK_FALSE(ui.opened);
    CHECK(ui.note_bad);
    CHECK_FALSE(ui.note.empty());
    CHECK(screen.shows(ui.note));
    CHECK_FALSE(screen.has("Select shown"));
}

TEST_CASE("several NPCs at once: a field the first of them lacks is set for all as another one has it")
{
    Ground g;
    NpcUi ui;
    const std::vector<int> two = {g.npc(6), g.npc(7)};

    table_set(g.map.npcs[(size_t)two[1]].table, "gold", int_value(200));
    REQUIRE_FALSE(table_find(g.map.npcs[(size_t)two[0]].table, "gold"));
    UiScreen screen([&] { g.heard(npc_bulk_panel(g.ed, g.map, ui, two, {}).message); });

    REQUIRE(screen.shows("Only 1 have it"));
    screen.click("Set for all", 1); /* the names differ too */
    CHECK(ui.bulk_touched == std::set<std::string>{"gold"});
    screen.click("Apply to all");
    for (const int index : two) {
        CHECK(table_int(g.map.npcs[(size_t)index].table, "gold") == 200);
    }
}

TEST_CASE("a recipe book: a row that made something is made one that refuses, with a text to change")
{
    Ground g;
    RecipeUi ui;
    UiScreen screen([&] { g.heard(recipe_editor(g.ed, g.map, ui)); }, 1100);
    const RecipeBook::Row &row = g.map.recipes.potion.rows[0];

    pick(screen, "296  Black Candle", "296", "(Refuses with a text)");
    CHECK(g.said.empty());
    CHECK(row.result == 0);
    CHECK(row.refusal == "That does not work.");
    screen.type("##refusal", "Not these two.", 0);
    CHECK(g.map.recipes.potion.rows[0].refusal == "Not these two.");
    CHECK(g.map.recipes.potion.rows[1].refusal == "It is just an apple.");
}

TEST_CASE("a recipe book: a row like another begins as its copy in the new row")
{
    Ground g;
    RecipeUi ui;
    UiScreen screen([&] { g.heard(recipe_editor(g.ed, g.map, ui)); }, 1100);
    const Rows before = g.map.recipes.potion.rows;

    right_click(screen, "##row", 0);
    screen.click("Copy to the new row below");
    CHECK(g.map.recipes.potion.rows == before);
    CHECK(ui.draft == before[0]);
    pick(screen, "90  Iron Key", "short", "800  Short Sword", 1);
    screen.click("Add row");
    CHECK(g.said.empty());
    CHECK(g.map.recipes.potion.rows == Rows{before[0], before[1], {57, 800, 296, ""}});
}
