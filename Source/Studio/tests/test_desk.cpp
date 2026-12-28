/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The whole of Studio as a person uses it: clicks and drags on the map, keys, menus, questions. (tests/sitting.h) */
#include "app/open_folder.h"
#include "open_sprites.h"
#include "sitting.h"

#include "app/workspace_parts.h"

namespace {

constexpr int FIRE = 3; /* the fire in a bowl's number; it stands on 808,791 */

} // namespace

TEST_CASE("the pencil paints where the mouse is dragged, as one step")
{
    Sitting s;
    Brush &b = s.desk->editor.brush;

    b.tool = Tool::Pencil;
    b.sprite = 1200;
    s.look_at(600, 700);
    s.drag(600, 700, 604, 700);
    for (int x = 600; x <= 604; x++) {
        CHECK(s.map().at(x, 700).sprite == 1200);
    }
    s.screen->press(ImGuiMod_Ctrl, ImGuiKey_Z);
    CHECK(s.map().at(600, 700).sprite == 1008);
    CHECK(s.map().at(604, 700).sprite == 1008);
    CHECK_FALSE(s.desk->editor.history.can_undo());
}

TEST_CASE("Escape in the middle of a stroke or a rectangle leaves the map as it was")
{
    Sitting s;
    Brush &b = s.desk->editor.brush;

    b.sprite = 1200;
    s.look_at(600, 700);
    for (const Tool tool : {Tool::Pencil, Tool::Rect}) {
        CAPTURE((int)tool);
        b.tool = tool;
        s.point(600, 700);
        s.screen->hold(true);
        s.point(603, 702);
        s.screen->press(ImGuiKey_Escape);
        s.screen->hold(false);
        CHECK(s.map().at(600, 700).sprite == 1008);
        CHECK(s.map().at(603, 702).sprite == 1008);
        CHECK_FALSE(s.desk->editor.history.dirty());
    }
    s.drag(600, 700, 603, 702); /* the rectangle, let go */
    CHECK(s.map().at(600, 700).sprite == 1200);
    CHECK(s.map().at(603, 702).sprite == 1200);
}

TEST_CASE("an item is selected by a click, dragged by holding on, deleted and duplicated by keys")
{
    Sitting s(Workspace::Items);
    const int fire = s.item(FIRE);

    s.look_at(808, 791);
    s.click(808, 791);
    CHECK(s.picks().items.selected == fire);
    CHECK(s.screen->shows("Item 3 at 808, 791"));
    s.drag(808, 791, 806, 789);
    CHECK(s.map().items[(size_t)fire].x == 806);
    CHECK(s.map().items[(size_t)fire].y == 789);
    s.screen->press(ImGuiMod_Ctrl, ImGuiKey_D);
    CHECK(s.picks().items.selected == (int)s.map().items.size() - 1);
    CHECK(s.map().items.back().name == "Fire in Bowl");
    s.screen->press(ImGuiKey_Delete);
    CHECK(s.map().items.back().deleted);
    s.click(806, 789);
    CHECK(s.picks().items.selected == fire);
    s.screen->press(ImGuiKey_Escape);
    CHECK(s.picks().items.selected == -1);
}

TEST_CASE("an item dropped on another stays where it was, and Studio says why")
{
    Sitting s(Workspace::Items);
    const int fire = s.item(FIRE);

    s.look_at(808, 791);
    s.drag(808, 791, 810, 791); /* the chair */
    CHECK(s.map().items[(size_t)fire].x == 808);
    CHECK_FALSE(s.desk->message.empty());
    s.point(808, 791); /* and Escape puts back what is on the cursor */
    s.screen->hold(true);
    s.point(806, 789);
    CHECK(s.desk->tools.dragging());
    s.screen->press(ImGuiKey_Escape);
    s.screen->hold(false);
    CHECK(s.map().items[(size_t)fire].x == 808);
    CHECK_FALSE(s.desk->editor.history.dirty());
}

TEST_CASE("an armed template is placed by each click until Escape")
{
    Sitting s(Workspace::Items);
    const size_t before = s.map().items.size();

    s.look_at(808, 780);
    s.screen->click("16"); /* the chair */
    CHECK(s.desk->editor.brush.tool == Tool::Item);
    s.click(808, 780);
    s.click(806, 780);
    CHECK(s.map().items.size() == before + 2);
    CHECK(s.map().item_at(806, 780) == (int)before + 1);
    s.screen->press(ImGuiKey_Escape);
    CHECK(s.picks().items.armed == -1);
    s.click(804, 780);
    CHECK(s.map().items.size() == before + 2);
}

TEST_CASE("an NPC is dragged, and Delete takes it off the map")
{
    Sitting s(Workspace::Npcs);

    s.look_at(549, 500);
    s.click(549, 500);
    REQUIRE(s.picks().npcs.selected >= 0);
    const Npc &geoffrey = s.map().npcs[(size_t)s.picks().npcs.selected];

    CHECK(geoffrey.name == "Geoffrey");
    s.drag(549, 500, 547, 500);
    CHECK(geoffrey.x == 547);
    s.screen->press(ImGuiKey_Delete);
    CHECK_FALSE(geoffrey.on_map());
    s.screen->press(ImGuiMod_Ctrl, ImGuiKey_Z);
    CHECK(geoffrey.x == 547);
}

TEST_CASE("Move: a selection is dragged with what stands on it, a rectangle is copied and pasted")
{
    Sitting s(Workspace::Move);
    RegionTool &region = s.desk->tools.region;

    s.look_at(808, 791);
    s.desk->editor.brush.tool = Tool::Region;
    s.drag(807, 790, 809, 792);
    CHECK(region.has);
    CHECK(s.picks().selection.sel.tiles.size() == 9);
    CHECK(s.picks().selection.sel.items.size() == 1);
    s.screen->press(ImGuiMod_Ctrl, ImGuiKey_C);
    CHECK(s.said("Copied 3 x 3"));
    s.screen->press(ImGuiMod_Ctrl, ImGuiKey_V);
    CHECK(region.pasting);
    s.click(800, 780);
    CHECK(s.map().item_at(801, 781) >= 0); /* a second fire */
    CHECK(s.map().item_at(808, 791) == s.item(FIRE));
    region.pasting = false;
    s.drag(800, 780, 803, 780); /* the pasted rectangle is the new one: it moves */
    CHECK(s.map().item_at(801, 781) == -1);
    CHECK(s.map().item_at(804, 781) >= 0);
}

TEST_CASE("Shift adds to the selection and Ctrl takes away")
{
    Sitting s(Workspace::Zones);
    const std::set<int> &tiles = s.picks().selection.sel.tiles;

    s.desk->editor.brush.tool = Tool::Region;
    s.look_at(600, 700);
    s.drag(600, 700, 603, 700);
    CHECK(tiles.size() == 4);
    s.screen->hold_key(ImGuiMod_Shift, true);
    s.drag(600, 702, 601, 702);
    s.screen->hold_key(ImGuiMod_Shift, false);
    CHECK(tiles.size() == 6);
    s.screen->hold_key(ImGuiMod_Ctrl, true);
    s.drag(600, 700, 600, 702);
    s.screen->hold_key(ImGuiMod_Ctrl, false);
    CHECK(tiles.size() == 4);
    CHECK(tiles.count(601 + 702 * MAP_SIZE));
    s.screen->press(ImGuiKey_Escape);
    CHECK(tiles.empty());
}

TEST_CASE("Q turns a paint tool into Select while it is held")
{
    Sitting s(Workspace::Flags);

    s.desk->editor.brush.tool = Tool::Pencil;
    s.look_at(600, 700);
    s.screen->hold_key(ImGuiKey_Q, true);
    s.click(600, 700);
    s.screen->hold_key(ImGuiKey_Q, false);
    CHECK(s.picks().selection.sel.tiles.size() == 1);
    CHECK_FALSE(s.desk->editor.history.dirty());
    s.click(600, 700);
    CHECK(s.desk->editor.history.dirty());
}

TEST_CASE("an area is dragged out, and a click inside chooses it")
{
    Sitting s(Workspace::Areas);
    const size_t before = s.map().areas.size();

    s.look_at(620, 560);
    s.desk->editor.brush.tool = Tool::Area;
    s.drag(620, 560, 624, 563);
    REQUIRE(s.map().areas.size() == before + 1);
    CHECK(s.map().areas.back().x1 == 620);
    CHECK(s.map().areas.back().y2 == 563);
    CHECK(s.picks().areas.selected == (int)before);
    CHECK(s.desk->editor.brush.tool == Tool::Select);
    s.click(630, 565); /* outside it, in the village */
    CHECK(s.map().areas[(size_t)s.picks().areas.selected].name == "Village");
    s.screen->press(ImGuiKey_Escape);
    CHECK(s.picks().areas.selected == -1);
}

TEST_CASE("an area's edge moves by how far its handle is dragged")
{
    Sitting s(Workspace::Areas);
    std::string why;
    const int index = s.desk->editor.add_area({620, 560, 624, 563, "Yard", 0}, why);

    s.look_at(622, 561);
    s.picks().areas.selected = index;
    s.screen->frame();
    s.screen->frame();
    int handle = -1;
    ImVec2 at;

    for (float y = 100; y < 800 && handle < 0; y += 2) { /* a handle that moves the second x and no y */
        for (float x = 400; x < 1200; x += 2) {
            const int h = s.desk->view.area_handle_at(x, y);

            if (h >= 0 && MapView::area_handle_sx(h) > 0 && MapView::area_handle_sy(h) == 0) {
                handle = h;
                at = ImVec2(x, y);
                break;
            }
        }
    }
    REQUIRE(handle >= 0);
    const Vec from = s.studio->tile_on_screen(620, 560), to = s.studio->tile_on_screen(623, 560);

    s.screen->move_to(at.x, at.y);
    s.screen->hold(true);
    CHECK(s.map().areas[(size_t)index].x2 == 624);
    s.screen->move_to(at.x + (to.x - from.x), at.y + (to.y - from.y));
    s.screen->hold(false);
    CHECK(s.map().areas[(size_t)index].x2 == 627);
    CHECK(s.map().areas[(size_t)index].x1 == 620);
    CHECK(s.map().areas[(size_t)index].y2 == 563);
}

TEST_CASE("Portals: Alt+click goes where a portal leads, and the first end of a new one can be taken back")
{
    Sitting s(Workspace::Portals);
    PortalUi &ui = s.picks().portals;

    s.look_at(300, 600);
    s.screen->hold_key(ImGuiMod_Alt, true);
    s.click(300, 600); /* the ladder */
    s.screen->hold_key(ImGuiMod_Alt, false);
    int x, y;
    world_to_tile(s.desk->view.camera.centre, x, y);
    CHECK(x == 340);
    CHECK(y == 600);

    s.desk->editor.brush.tool = Tool::Item;
    s.screen->frame();
    s.click(344, 600);
    CHECK(ui.second);
    s.screen->press(ImGuiKey_Escape);
    CHECK_FALSE(ui.second);
    CHECK_FALSE(s.desk->editor.history.dirty());
    s.click(344, 600);
    s.click(348, 600);
    CHECK(s.map().item_at(344, 600) >= 0);
    CHECK(s.picks().items.selected == s.map().item_at(344, 600));
}

TEST_CASE("Poles and Shrines: the Place tool makes one thing, then selects it")
{
    Sitting s(Workspace::Poles);

    s.screen->click("New pole");
    s.look_at(600, 700);
    s.click(600, 700);
    CHECK(s.map().item_at(600, 700) == s.picks().items.selected);
    CHECK(s.desk->editor.brush.tool == Tool::Select);
    s.desk->enter(Workspace::Shrines);
    s.desk->editor.sprites = &known_by_studio();
    s.screen->frame();
    s.screen->click("New shrine");
    s.point(600, 700); /* the pole is in the way */
    CHECK_FALSE(s.picks().shrines.blocked.empty());
    s.look_at(600, 750);
    s.click(600, 750);
    CHECK(s.map().item_at(600, 750) == s.picks().items.selected);
    CHECK(s.map().at(600, 750).sprite == known_by_studio().number_of("ground/earth"));
}

TEST_CASE("a pick on the map does not follow into another workspace")
{
    Sitting s(Workspace::Spawners);

    s.look_at(640, 665);
    s.click(640, 665); /* the skull */
    s.screen->click("Add a mine wall");
    REQUIRE(s.picks().items.pick.active());
    s.desk->enter(Workspace::Loot);
    s.screen->frame();
    CHECK_FALSE(s.picks().items.pick.active());
    s.desk->enter(Workspace::Spawners);
    s.screen->frame();
    s.click(640, 665);
    s.screen->click("Pick");
    s.click(644, 660);
    CHECK(mine_walls(s.map().items[(size_t)s.item(70)].table) == std::vector<std::pair<int, int>>{{644, 660}});
    CHECK(s.desk->message.empty());
}

TEST_CASE("another workspace drops what is on the cursor and what it does not edit")
{
    Sitting s(Workspace::Items);

    s.look_at(808, 791);
    s.point(808, 791);
    s.screen->hold(true);
    s.point(806, 789);
    REQUIRE(s.desk->tools.dragging());
    s.screen->press(ImGuiMod_Ctrl, ImGuiKey_3); /* Flags */
    CHECK(s.desk->workspace == Workspace::Flags);
    CHECK_FALSE(s.desk->tools.dragging());
    s.screen->hold(false);
    CHECK_FALSE(s.desk->editor.history.dirty());
    s.desk->enter(Workspace::Loot);
    CHECK(s.picks().items.selected == -1); /* the fire hands out nothing */
}

TEST_CASE("the keys leave the map alone while a question is open, and Escape answers it with Cancel")
{
    Sitting s(Workspace::Items);
    const int fire = s.item(FIRE);

    s.look_at(808, 791);
    s.click(808, 791);
    s.drag(808, 791, 806, 789);
    s.screen->press(ImGuiMod_Ctrl, ImGuiKey_Q);
    REQUIRE(s.screen->has("Discard"));
    CHECK(s.screen->shows("1 file has unsaved changes"));
    const bool walls = s.desk->view.options.hide_walls;

    s.screen->press(ImGuiKey_Delete);
    s.screen->press(ImGuiMod_Ctrl, ImGuiKey_D);
    s.screen->press(ImGuiMod_Ctrl, ImGuiKey_Z);
    s.screen->press(ImGuiKey_H);
    CHECK_FALSE(s.map().items[(size_t)fire].deleted);
    CHECK(s.map().items[(size_t)fire].x == 806);
    CHECK(s.desk->view.options.hide_walls == walls);
    s.screen->press(ImGuiKey_Escape);
    s.screen->frame();
    CHECK_FALSE(s.screen->has("Discard"));
    CHECK(s.studio->running);
    CHECK(s.picks().items.selected == fire); /* only the question was closed */
    s.screen->press(ImGuiMod_Ctrl, ImGuiKey_Q);
    s.screen->click("Discard");
    CHECK_FALSE(s.studio->running);
}

TEST_CASE("Save as the answer: Studio goes on only when all of it was saved")
{
    const Scratch dir("studio-test-quit");
    Sitting s(Workspace::Quests);
    Quest fresh;

    s.project.content = dir.dir.string();
    fresh.number = 5;
    fresh.title = "New quest";
    s.desk->editor.put_quest(fresh); /* nobody gives it yet */
    s.screen->frame();
    CHECK(s.screen->shows("Unsaved: quests")); /* and none of what did not change */
    s.screen->press(ImGuiMod_Ctrl, ImGuiKey_Q);
    s.screen->click("Save", 1); /* the question's: the panel behind it has one too */
    CHECK(s.said("not saved: quest 5"));
    CHECK(s.studio->running);
    CHECK(s.map().quests.contains(5));

    fresh.giver = fresh.ender = 5;
    fresh.offer = "Kill them.";
    fresh.done = "Thanks.";
    fresh.objectives = {{.goal = QuestGoal::kill, .text = "Skeletons", .count = 2, .kinds = {1024}}};
    s.desk->editor.put_quest(fresh);
    s.screen->press(ImGuiMod_Ctrl, ImGuiKey_Q);
    s.screen->click("Save", 1);
    CHECK_FALSE(s.studio->running);
}

TEST_CASE("without changes, quitting asks nothing")
{
    Sitting s;

    s.studio->quit();
    CHECK_FALSE(s.studio->running);
}

TEST_CASE("typing in a box does not press the map's keys")
{
    Sitting s(Workspace::Items);
    const bool walls = s.desk->view.options.hide_walls;

    s.screen->click("##filter");
    s.screen->press(ImGuiKey_H);
    CHECK(s.desk->view.options.hide_walls == walls);
    s.look_at(808, 791);
    s.click(808, 791);
    s.screen->press(ImGuiKey_H);
    CHECK(s.desk->view.options.hide_walls != walls);
}

TEST_CASE("Tab switches the Terrain Builder's tab: the brush, the mask and what a click lands on")
{
    Sitting s;

    s.screen->press(ImGuiKey_Tab);
    CHECK(s.desk->world_layer == WorldLayer::Fsprite);
    CHECK(s.desk->editor.brush.layer == Layer::Fsprite);
    CHECK(s.picks().selection.mask.parts == PART_FSPRITE);
    CHECK(workspace_targets(*s.desk).fsprite);
    s.screen->frame();
    s.screen->click("Background");
    CHECK(s.desk->world_layer == WorldLayer::Floor);
    CHECK(s.desk->editor.brush.layer == Layer::Floor);
}

TEST_CASE("the line over the map names the layer that is painted, and the sprite")
{
    const SpriteFolder graphics("studio-test-brush-name");
    std::string err;
    Sitting s;

    graphics.sprite(700, "things/lamp");
    open_art(s.project, graphics);
    for (const auto &[layer, name] : {std::pair(WorldLayer::Floor, "background things/lamp"),
                                      std::pair(WorldLayer::Fsprite, "foreground things/lamp"),
                                      std::pair(WorldLayer::Decor, "decoration things/lamp")}) {
        s.desk->paint_with(layer, 700);
        s.screen->frame();
        CAPTURE(name);
        CHECK(s.screen->shows(name));
    }
}

TEST_CASE("the right-click menu takes an item to the workspace that edits it")
{
    Sitting s(Workspace::Move);

    s.look_at(640, 665);
    s.point(640, 665);
    s.screen->hold(true, 1);
    s.screen->hold(false, 1);
    s.screen->frame();
    s.screen->click("Edit spawner in Spawners");
    CHECK(s.desk->workspace == Workspace::Spawners);
    CHECK(s.picks().items.selected == s.item(70));
}

TEST_CASE("the right-click menu's Edit item opens its form in the workspace that edits it")
{
    for (const auto &[workspace, number, x, y] :
         {std::tuple(Workspace::Poles, 51, 653, 635), std::tuple(Workspace::Items, 4, 810, 791)}) {
        Sitting s(workspace);

        CAPTURE(number);
        s.look_at(x, y);
        s.point(x, y);
        s.screen->hold(true, 1);
        s.screen->hold(false, 1);
        s.screen->frame();
        s.screen->click("Edit item");
        CHECK(s.desk->workspace == workspace);
        CHECK(s.picks().items.selected == s.item(number));
    }
}

TEST_CASE("every workspace draws its panels, with nothing selected and with something")
{
    Sitting s;

    for (int i = 0; i < WORKSPACES; i++) {
        const Workspace w = workspace_at(i);

        CAPTURE(workspace_info(w).name);
        s.desk->enter(w);
        s.screen->frame();
        for (const PlacedItem &it : s.map().items) {
            if (workspace_edits_items(w) && workspace_takes_item(w, it.table)) {
                s.look_at(it.x, it.y);
                s.click(it.x, it.y);
                CHECK(s.picks().items.selected == s.item(it.number));
                break;
            }
        }
        s.screen->frame();
        CHECK(s.screen->has("Undo"));
    }
}

TEST_CASE("a reload starts over everything that pointed into the map")
{
    Sitting s(Workspace::Npcs, CONTENT);
    Picks &p = s.picks();
    std::string why;

    const int made = s.desk->editor.add_npc(0, 3, 3, why);

    p.npcs.selected = made; /* beyond what the files hold */
    p.items.selected = (int)s.map().items.size() - 1;
    p.selection.sel.npcs = {0, made};
    p.areas.selected = (int)s.map().areas.size() - 1;
    p.portals.second = true;
    p.spawners.frame.start();
    p.issues.push_back({"gone", 1, 1});
    s.desk->tools.region.has = true;
    s.studio->quit(); /* there are changes: a question */
    s.screen->frame();
    s.screen->click("Cancel");
    s.desk->reload();
    CHECK(s.said("Reloaded"));
    CHECK(p.npcs.selected == -1);
    CHECK(p.items.selected == -1);
    CHECK(p.selection.sel.empty());
    CHECK(p.areas.selected == -1);
    CHECK_FALSE(p.portals.second);
    CHECK_FALSE(p.spawners.frame.opening);
    CHECK(p.issues.empty());
    CHECK_FALSE(s.desk->tools.region.has);
    CHECK_FALSE(s.desk->editor.history.dirty());
    CHECK(p.selection.mask.npcs); /* the workspace is the same, and set up again */
    CHECK_FALSE(p.selection.mask.tiles);
    s.ready();
    CHECK(s.screen->has("Undo"));
}

TEST_CASE("Restore: when the files it put back can't be read, that is what is said")
{
    Scratch dir("studio-test-restore");
    Sitting s;
    std::string err;

    s.project.content = dir.dir.string();
    dir.write("areas.toml", "areas = 5 [");
    REQUIRE(apply_file_ops(dir.dir, {{dir.dir / "areas.toml", false, "areas = []"}}, err));
    s.desk->restore();
    CHECK(slurp(dir.dir / "areas.toml") == "areas = 5 [");
    CHECK(s.said("areas.toml"));
    CHECK_FALSE(s.said("Restored"));
    CHECK_FALSE(s.map().quests.empty()); /* the map is the one from before */
}

TEST_CASE("a ready-made object is picked in Terrain and clicked onto the map, and what it blocks is set in Art")
{
    const SpriteFolder graphics("studio-test-scenery");
    Sitting s;

    std::string err;

    graphics.sprite(1238, "scenery/old_oak");
    graphics.sprite(1239, "scenery/old_oak.low");
    std::ofstream(graphics.dir / "scenery/old_oak.toml") << "blocks = \"way and sight\"\n";
    open_art(s.project, graphics);
    s.desk->set_world_layer(WorldLayer::Fsprite);
    s.desk->editor.brush.tool = Tool::Pencil;
    s.screen->frame();
    s.screen->click("Ready-made objects");
    s.screen->type("##objectfilter", "oak");
    s.screen->click("##old_oak");
    CHECK(s.screen->shows("old_oak: blocks the way and the sight"));
    s.look_at(600, 700);
    s.click(600, 700);
    CHECK(s.map().at(600, 700).fsprite == 1238);
    CHECK((s.map().at(600, 700).flags & 3) == 3);
    s.screen->click("Show in Art");
    CHECK(s.desk->workspace == Workspace::Art);
    s.screen->click("Blocks sight");
    CHECK(s.project.art.entries[0].blocks == MF_MOVEBLOCK);
    CHECK(slurp(graphics.dir / "scenery/old_oak.toml") == "blocks = \"way\"\n"); /* written at once */
    /* and what it is to the light, in the list above "It can shine" (ImGui tells the tests no name of a list) */
    const ImVec2 box = s.screen->place_of("Can give light", 0);

    s.screen->move_to(box.x, box.y - ImGui::GetFrameHeightWithSpacing());
    s.screen->hold(true);
    s.screen->hold(false);
    s.screen->frame();
    CHECK(s.screen->has("Fence, north to south"));
    CHECK_FALSE(s.screen->has("Closed door, west to east")); /* scenery does not open */
    s.screen->click("Wall that fills its tile");
    s.screen->click("Can give light");
    s.screen->frame();
    const std::string says = slurp(graphics.dir / "scenery/old_oak.toml");

    CHECK(says.find("light = \"wall\"") != std::string::npos);
    CHECK(says.find("flame = ") != std::string::npos);
    s.screen->click("Paint in Terrain Builder");
    s.look_at(604, 700);
    s.click(604, 700);
    CHECK(s.map().at(604, 700).fsprite == 1238);
    CHECK((s.map().at(604, 700).flags & 3) == MF_MOVEBLOCK);
}

TEST_CASE("an object with several pictures: the one the Art page shows is used for a new item")
{
    const SpriteFolder graphics("studio-test-several");
    Sitting s(Workspace::Art);
    std::string err;

    for (const auto &[number, name] : {std::pair(700, "things/prisoner.north"), std::pair(701, "things/prisoner.east"),
                                       std::pair(710, "things/lamp")}) {
        graphics.sprite(number, name);
    }
    std::ofstream(graphics.dir / "things/prisoner.toml") << "shows = \"north\"\nfigure = \"dwarf\"\n";
    open_art(s.project, graphics);
    s.screen->frame();
    s.screen->click("prisoner");
    CHECK(s.screen->has("Picture"));
    CHECK(s.screen->shows("Still object, 2 pictures"));
    CHECK(s.screen->shows("Resources/Figures/dwarf.toml"));
    s.desk->art.picture = 1;
    s.screen->frame();
    s.screen->click("Create item...");
    CHECK(s.desk->workspace == Workspace::Items);
    CHECK(s.desk->picks.item_wizard.art.numbers == std::vector<int>{701});
    CHECK(s.project.art.at(700)->first() == 700);
}

TEST_CASE("the Art page: a sprite gets another name and stays the chosen one; one that nothing uses can be removed")
{
    const SpriteFolder graphics("studio-test-art-page");
    Sitting s(Workspace::Art);
    std::string err;

    graphics.sprite(700, "things/lamp");
    graphics.sprite(710, "things/rug");
    graphics.sprite(730, "things/vase");
    open_art(s.project, graphics);
    s.screen->frame();
    s.screen->type("##artfilter", "lam");
    CHECK_FALSE(s.screen->has("rug"));
    s.screen->click("lamp");
    s.screen->type("##name", "Zoo/Big Lamp");
    s.screen->click("Zoom"); /* the box is left */
    s.screen->frame();
    CHECK(fs::exists(graphics.dir / "things/zoo/big_lamp.png"));
    REQUIRE(s.desk->art.selected >= 0);
    CHECK(s.project.art.entries[(size_t)s.desk->art.selected].name == "zoo/big_lamp");
    s.screen->type("##name", "rug"); /* there is one */
    s.screen->click("Zoom");
    s.screen->frame();
    CHECK(s.screen->shows("already"));
    CHECK(fs::exists(graphics.dir / "things/zoo/big_lamp.png"));

    /* the game shows gold by itself, and somebody carries the vase */
    graphics.sprite(720, "items/money/gold_1");
    open_art(s.project, graphics);
    ItemTemplate kind;

    kind.table = record("sprite = [730, 0]");
    s.desk->map.item_templates.push_back(kind);
    s.desk->art.selected = -1;
    s.desk->art.uses_at = 0;
    s.screen->type("##artfilter", "gold");
    s.screen->click("money/gold_1");
    CHECK(s.screen->shows("The game itself, by this name"));
    CHECK(s.screen->shows("cannot be removed"));
    s.screen->type("##artfilter", "s"); /* all are in things/ or items/ */
    CHECK(s.screen->has("vase"));
    s.screen->click("Only sprites without a known use");
    s.screen->frame();
    CHECK(s.screen->has("rug"));
    CHECK_FALSE(s.screen->has("vase"));
    CHECK_FALSE(s.screen->has("money/gold_1"));
    s.desk->map.item_templates.pop_back();
    s.desk->art.uses_at = 0;
    s.screen->frame();
    s.screen->click("vase");
    CHECK_FALSE(s.screen->shows("cannot be removed"));
    s.screen->click("Remove");
    s.screen->frame();
    s.screen->click("Remove", 1); /* the question's */
    s.screen->frame();
    CHECK_FALSE(s.project.files.has_file(730));
    CHECK(fs::exists(graphics.dir / ".removed/things/vase.png"));
    CHECK(s.desk->art.selected == -1);
}

TEST_CASE("the Art page opens the folder of the sprite that is chosen")
{
    const SpriteFolder graphics("studio-test-open folder");
    Sitting s(Workspace::Art);
    std::vector<std::string> opened;
    bool works = true;

    graphics.sprite(700, "things/doors/oak.shut");
    graphics.sprite(701, "things/doors/oak.open");
    graphics.sprite(5000, "characters/dwarf/stand/up");
    graphics.facts("characters/dwarf/dwarf", "title = \"Old dwarf\"\n");
    open_art(s.project, graphics);
    s.desk->open_url = [&](const char *url) {
        opened.push_back(url);
        return works;
    };
    const auto rest_on_it = [&s] { /* until its tooltip comes */
                                   for (int i = 0; i < 60; i++) {
                                       s.screen->frame();
                                   }
    };

    s.screen->frame();
    s.screen->click("Open folder"); /* nothing is chosen */
    CHECK(opened.empty());
    rest_on_it();
    CHECK(s.screen->shows("Choose a sprite first"));
    s.screen->click("doors/oak");
    s.screen->click("Open folder");
    rest_on_it();
    CHECK(s.screen->shows("Shows the files of doors/oak: things/doors"));
    s.screen->click("Old dwarf");
    s.screen->click("Open folder");
    const std::string there = "file://" + fs::temp_directory_path().generic_string() + "/studio-test-open%20folder/";

    CHECK(opened == std::vector{there + "things/doors", there + "characters/dwarf"});
    CHECK(s.desk->message.empty());
    works = false;
    s.screen->click("Open folder");
    CHECK(s.said("/studio-test-open folder/characters/dwarf cannot be opened"));
}

TEST_CASE("the wizard takes a character's folder as the game has it")
{
    const SpriteFolder graphics("studio-test-wizard-folder");
    Sitting s(Workspace::Art);

    graphics.sprite(700, "things/rug");
    open_art(s.project, graphics);
    s.screen->frame();
    s.screen->click("Add art...");
    s.screen->click("Character");
    s.screen->click("Next");
    CHECK(s.screen->shows("(walk/up.1.png)"));
    s.screen->click("Folder");
    s.screen->type("##path", (fs::path(GFX) / "characters/ratling").string());
    s.screen->click("Load");
    CHECK(s.screen->shows("Loaded 392 of 392 pictures."));
    s.screen->click("Next");
    s.screen->click("Next");
    CHECK(s.screen->shows("All 392 pictures are there."));
}

TEST_CASE("the address of a folder")
{
    CHECK(folder_url("/home/me/my game/50%/Säle") == "file:///home/me/my%20game/50%25/S%C3%A4le");
    CHECK(folder_url("/a/./b/../c") == "file:///a/c");
    CHECK(folder_url("here").ends_with("/here"));
    CHECK(folder_url("here").starts_with("file:///"));
}

TEST_CASE("the Art page says and changes what the picture it shows is to the light")
{
    const SpriteFolder graphics("studio-test-gate");
    const fs::path file = graphics.dir / "things/gate.toml";
    Sitting s(Workspace::Art);
    std::string err;

    graphics.sprite(700, "things/gate.shut");
    graphics.sprite(701, "things/gate.open");
    std::ofstream(file) << "shows = \"shut\"\nlight = \"door north-south\"\nopen.light = \"fence west-east\"\n";
    open_art(s.project, graphics);
    s.screen->frame();
    s.screen->click("gate");
    CHECK(s.screen->shows("Closed door, north to south"));
    s.screen->click("In use");
    CHECK(s.screen->shows("Fence, west to east"));
    s.screen->click("Can give light");
    s.screen->frame();
    CHECK(slurp(file).starts_with("shows = \"shut\"\nlight = \"door north-south\"\nopen.light = \"fence west-east\"\n"
                                  "open.flame = "));
}

TEST_CASE("the Art page offers the look while walls are hidden for what has a lowered picture")
{
    const SpriteFolder graphics("studio-test-tables");
    Sitting s(Workspace::Art);
    std::string err;

    graphics.sprite(700, "scenery/brick");
    graphics.sprite(701, "scenery/brick.low");
    graphics.sprite(710, "scenery/table");
    graphics.sprite(711, "scenery/table.smooth");
    open_art(s.project, graphics);
    s.screen->frame();
    s.screen->click("brick");
    CHECK(s.screen->has("Walls hidden"));
    s.screen->click("table");
    CHECK_FALSE(s.screen->has("Walls hidden"));
}

TEST_CASE("only what stands still has pictures to choose from, and not the lowered one")
{
    CHECK(still_pictures({"Prisoner", ArtKind::Object, {700, 701}}) == 2);
    CHECK(still_pictures({"Lamp", ArtKind::Object, {710}}) == 1);
    CHECK(still_pictures({"Door", ArtKind::Object, {720, 721}, 0, ART_PAIR}) == 1);
    CHECK(still_pictures({"Fire", ArtKind::Object, {730, 731}, 0, 2}) == 1);
    CHECK(still_pictures({"Rock", ArtKind::Wall, {740, 741}, 1}) == 1);
    CHECK(still_pictures({"Table", ArtKind::Wall, {750, 751}}) == 2);
    CHECK(still_pictures({"Moss", ArtKind::Floor, {760, 761}}) == 1);
    CHECK(still_pictures({"Runes", ArtKind::Screen, {770, 771}}) == 2);
}

TEST_CASE("a character that Sprite Studio puts into the game is there at once, and so is a picture somebody puts there")
{
    const SpriteFolder graphics("studio-test-follow");

    graphics.picture("things/lamp");
    Sitting s(Workspace::Art);
    const auto number = [&s](const char *name) {
        return s.project.files.sprites().number_of(name);
    };
    const auto offered = [&s](int nr) {
        return !s.desk->panels.shelf.folder_of(nr).empty();
    };

    open_art(s.project, graphics);
    see_changes(*s.desk);
    CHECK(s.desk->message.empty()); /* nothing is new to who opens the folder */
    graphics.picture("things/rug");
    see_changes(*s.desk);
    CHECK(s.said("New art: rug"));
    REQUIRE(s.project.art.entries.size() == 2);
    const int rug = number("things/rug");

    CHECK(offered(rug));
    s.screen->frame();
    s.screen->click("lamp");
    CHECK(s.screen->shows("things/lamp"));

    graphics.picture("characters/dwarf/stand/up");
    graphics.facts("characters/dwarf/dwarf", "title = \"Old dwarf\"\nfigure = \"old_dwarf\"\n");
    see_changes(*s.desk);
    CHECK(s.said("New art: Old dwarf"));
    const int dwarf = number("characters/dwarf");

    CHECK(s.project.files.has_file(dwarf));
    CHECK(sprite_names().of(dwarf) == "Old dwarf");
    CHECK_FALSE(offered(dwarf)); /* it is no thing */
    s.screen->frame();
    CHECK(s.screen->shows("things/lamp")); /* the lamp is still the chosen one */
    s.screen->click("Old dwarf");
    CHECK(s.screen->shows("Resources/Figures/old_dwarf.toml"));

    s.desk->message.clear();
    see_changes(*s.desk);
    CHECK(s.desk->message.empty()); /* once is enough */

    graphics.facts("things/lamp", "flame = ");
    see_changes(*s.desk);
    CHECK(s.said("could not be reloaded"));
    CHECK(s.project.art.entries.size() == 3); /* it keeps what it had */
    s.desk->message.clear();
    see_changes(*s.desk);
    CHECK(s.desk->message.empty());

    fs::remove(graphics.dir / "things/lamp.toml");
    fs::remove_all(graphics.dir / "characters");
    fs::remove(graphics.dir / "things/rug.png");
    see_changes(*s.desk);
    CHECK(s.said("Another program changed the art"));
    CHECK(s.desk->art.selected == -1);
    CHECK_FALSE(offered(rug));
    CHECK(s.project.art.entries.size() == 1);
}

TEST_CASE("another program is looked for once a second, and is waited for until it is done")
{
    const SpriteFolder graphics("studio-test-follow-when");

    graphics.picture("things/lamp");
    Sitting s(Workspace::Art);

    open_art(s.project, graphics);
    see_changes(*s.desk);
    graphics.picture("things/rug");
    s.desk->follow_art();
    CHECK(s.project.art.entries.size() == 1);
    CHECK(s.desk->look_again > 0);
    s.desk->look_again = 0;
    s.desk->follow_art(); /* it is seen, but there may be more */
    CHECK(s.project.art.entries.size() == 1);
    graphics.picture("things/vase");
    s.desk->look_again = 0;
    s.desk->follow_art();
    CHECK(s.project.art.entries.size() == 1);
    s.desk->look_again = 0;
    s.desk->follow_art();
    CHECK(s.said("New art: rug, vase"));
}

TEST_CASE("a picture that Sprite Studio has drawn anew is read again, and one that was painted over in its file")
{
    const SpriteFolder graphics("studio-test-follow-pictures");
    SDL_Surface *screen = SDL_CreateSurface(64, 64, SDL_PIXELFORMAT_RGBA32);
    SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(screen);

    REQUIRE(renderer);
    graphics.sprite(5000, "characters/dwarf/stand/up");
    graphics.sprite(700, "things/lamp");
    {
        Project project;

        open_art(project, graphics);
        village(project.map);
        Desk desk(project, nullptr, renderer);
        const auto width = [&desk](int nr) {
            const Sprite *const s = desk.store.get(nr);

            return s ? s->w : 0;
        };

        while (!desk.overview.done()) {
            SDL_Delay(1);
        }
        see_changes(desk);
        CHECK(width(5000) == 32);
        CHECK(width(700) == 32);
        graphics.picture("characters/dwarf/stand/up.new", 64, 32); /* as Sprite Studio does it */
        fs::rename(graphics.dir / "characters/dwarf/stand/up.new.png", graphics.dir / "characters/dwarf/stand/up.png");
        see_changes(desk);
        CHECK(width(5000) == 64);
        CHECK(desk.message.find("Another program changed the art") != std::string::npos);

        desk.message.clear();
        graphics.picture("things/lamp", 64, 32);
        see_changes(desk);
        CHECK(width(700) == 32);
        desk.every_file = true; /* somebody comes back to this window */
        see_changes(desk);
        CHECK(width(700) == 64);
        CHECK_FALSE(desk.message.empty());
    }
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(screen);
}

TEST_CASE("the thing under the mouse is lightened in the shape of its picture, also when that is another one now")
{
    const SpriteFolder graphics("studio-test-shape");
    SDL_Surface *screen = SDL_CreateSurface(64, 64, SDL_PIXELFORMAT_RGBA32), *clear = blank(32, 32);
    SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(screen);

    REQUIRE(renderer);
    graphics.sprite(5000, "characters/dwarf/stand/up");
    {
        Project project;

        open_art(project, graphics);
        Desk desk(project, nullptr, renderer);
        const auto pixel = [&](bool under_mouse) {
            Uint8 r = 0, g = 0, b = 0, a = 0;

            desk.view.hover_object = under_mouse;
            desk.view.hover_sprite = 5000;
            desk.view.hover_box = {16, 16, 32, 32};
            desk.view.draw(renderer, {0, 0, 64, 64});
            SDL_RenderPresent(renderer);
            REQUIRE(SDL_ReadSurfacePixel(screen, 32, 32, &r, &g, &b, &a));
            return r + g + b;
        };

        while (!desk.overview.done()) {
            SDL_Delay(1);
        }
        CHECK(pixel(true) > pixel(false));
        REQUIRE(SDL_SavePNG(clear, (graphics.dir / "characters/dwarf/stand/up.png").string().c_str()));
        desk.every_file = true;
        see_changes(desk); /* another program has drawn it anew */
        CHECK(pixel(true) == pixel(false));
    }
    SDL_DestroySurface(clear);
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(screen);
}

TEST_CASE("the brush's pictures: those on the map first, the folder of a sprite that is not, and what a tab may paint")
{
    const SpriteFolder graphics("studio-test-brush");
    std::string err;
    Sitting s(Workspace::Terrain);

    for (const auto &[number, name] : std::map<int, std::string>{{700, "scenery/walls/brick"},
                                                                 {701, "scenery/walls/lattice"},
                                                                 {702, "scenery/trees/fir"},
                                                                 {703, "ground/moss"}}) {
        graphics.sprite(number, name);
    }
    open_art(s.project, graphics);
    s.desk->panels.shelf.read(s.project.files.sprites(), {});
    s.desk->panels.fsprites = {{700, 1}};
    SpriteBrowse &browse = s.desk->panels.browse[(int)WorldLayer::Fsprite];

    s.desk->paint_with(WorldLayer::Fsprite, 700);
    s.screen->frame();
    CHECK(browse.folder == SpriteBrowse::OWN);
    s.desk->paint_with(WorldLayer::Fsprite, 701); /* on no tile yet, as after "Paint in Terrain Builder" */
    s.screen->frame();
    CHECK(browse.folder == "scenery/walls");
    CHECK(s.screen->shows("scenery/walls  (2)"));
    s.screen->type("##spritesearch", "fir");
    CHECK(s.screen->shows("Found in all folders  (1)"));
    s.screen->type("##spritesearch", "moss"); /* no foreground */
    CHECK(s.screen->shows("Found in all folders  (0)"));
}
