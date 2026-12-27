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
    s.screen->frame();
    s.screen->click("New shrine");
    s.point(600, 700); /* the pole is in the way */
    CHECK_FALSE(s.picks().shrines.blocked.empty());
    s.look_at(600, 750);
    s.click(600, 750);
    CHECK(s.map().item_at(600, 750) == s.picks().items.selected);
    CHECK(s.map().at(600, 750).sprite != 1008); /* on a floor of its own */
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

TEST_CASE("the line over the map names the layer that is painted")
{
    Sitting s;

    for (const auto &[layer, name] :
         {std::pair(WorldLayer::Floor, "background 700"), std::pair(WorldLayer::Fsprite, "foreground 700"),
          std::pair(WorldLayer::Decor, "decoration 700")}) {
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
    const Scratch graphics("studio-test-scenery");
    Sitting s;

    s.project.gfx = graphics.dir.string();
    s.project.art.entries.push_back({"Old Oak", ArtKind::Wall, 1238, 2, 0, MF_MOVEBLOCK | MF_SIGHTBLOCK});
    s.desk->set_world_layer(WorldLayer::Fsprite);
    s.desk->editor.brush.tool = Tool::Pencil;
    s.screen->frame();
    s.screen->click("Ready-made objects");
    s.screen->type("##objectfilter", "oak");
    s.screen->click("##Old Oak");
    CHECK(s.screen->shows("Old Oak: blocks the way and the sight"));
    s.look_at(600, 700);
    s.click(600, 700);
    CHECK(s.map().at(600, 700).fsprite == 1238);
    CHECK((s.map().at(600, 700).flags & 3) == 3);
    s.screen->click("Show in Art");
    CHECK(s.desk->workspace == Workspace::Art);
    s.screen->click("Blocks sight");
    CHECK(s.project.art.entries[0].blocks == MF_MOVEBLOCK);
    ArtLibrary again;
    std::string err;

    REQUIRE(again.load(s.project.gfx, err)); /* written at once */
    REQUIRE(again.entries.size() == 1);
    CHECK(again.entries[0].blocks == MF_MOVEBLOCK);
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
    REQUIRE(again.load(s.project.gfx, err));
    CHECK(again.entries[0].light.form == ArtForm::Wall);
    CHECK(again.entries[0].light.flame >= 0);
    s.screen->click("Paint in Terrain Builder");
    s.look_at(604, 700);
    s.click(604, 700);
    CHECK(s.map().at(604, 700).fsprite == 1238);
    CHECK((s.map().at(604, 700).flags & 3) == MF_MOVEBLOCK);
}

TEST_CASE("an object with several pictures: the one the Art page shows is used for a new item")
{
    Sitting s(Workspace::Art);

    s.project.art.entries = {{"Prisoner", ArtKind::Object, 700, 2, 0, 0, {}, "dwarf"},
                             {"Lamp", ArtKind::Object, 710, 1, 0},
                             {"Door", ArtKind::Object, 720, 2, ART_PAIR}};
    s.desk->art.show(0);
    s.screen->frame();
    CHECK(s.screen->has("Picture"));
    CHECK(s.screen->shows("Still object, 2 pictures"));
    CHECK(s.screen->shows("Resources/Figures/dwarf.toml"));
    s.desk->art.wall = 1;
    s.screen->frame();
    s.screen->click("Create item...");
    CHECK(s.desk->workspace == Workspace::Items);
    CHECK(s.desk->picks.item_wizard.art.first == 701);
    CHECK(s.project.art.entries[0].first == 700);
}

TEST_CASE("only a still object has pictures to choose from")
{
    CHECK(still_pictures({"Prisoner", ArtKind::Object, 700, 2, 0}) == 2);
    CHECK(still_pictures({"Lamp", ArtKind::Object, 710, 1, 0}) == 1);
    CHECK(still_pictures({"Door", ArtKind::Object, 720, 2, ART_PAIR}) == 1);
    CHECK(still_pictures({"Fire", ArtKind::Object, 730, 8, 2}) == 1);
    CHECK(still_pictures({"Rock", ArtKind::Wall, 740, 4, 0}) == 1);
}

TEST_CASE("a character that Sprite Studio puts into the game is there at once, and so is a new picture of it")
{
    const Scratch graphics("studio-test-follow");
    const std::string dir = graphics.dir.string();
    const fs::path list = graphics.dir / "art.toml";
    ArtLibrary other; /* the other program's */
    std::string err;
    int minutes = 0;
    const auto written = [&] {
        REQUIRE(other.save(dir, err));
        fs::last_write_time(list, fs::file_time_type::clock::now() + std::chrono::minutes(++minutes));
    };

    write_test_png(graphics.dir / "00700.png", 32, 32, 10);
    other.entries = {{"Lamp", ArtKind::Object, 700, 1, 0}, {"Rug", ArtKind::Object, FIRST_NEW_SPRITE, 1, 0}};
    write_test_png(graphics.dir / sprite_file(FIRST_NEW_SPRITE), 32, 32, 10);
    written();

    Sitting s(Workspace::Art);
    const auto offered = [&s](int nr) {
        const std::vector<int> &all = s.desk->panels.item_sprites;

        return std::find(all.begin(), all.end(), nr) != all.end();
    };

    s.project.gfx = dir;
    s.screen->frame();
    REQUIRE(s.project.art.entries.size() == 2);
    CHECK(s.project.files.next_character() == 64464);
    CHECK(offered(FIRST_NEW_SPRITE));
    s.desk->art.show(0);
    s.screen->frame();
    CHECK(s.screen->shows("Sprite number 700"));

    write_test_png(graphics.dir / "64464.png", 32, 32, 10);
    other.entries.push_back({"Ghost", ArtKind::Character, 63440, CHARACTER_BLOCK, 0}); /* without pictures */
    other.entries.insert(other.entries.begin(),
                         {"Old dwarf", ArtKind::Character, 64464, CHARACTER_BLOCK, 0, 0, {}, "old_dwarf"});
    written();
    s.screen->frame();
    CHECK(s.said("New art: Old dwarf"));
    CHECK(s.project.files.has_file(64464));
    CHECK(s.project.files.next_character() == 62416);
    CHECK(sprite_names().of(64464) == "Old dwarf");
    CHECK_FALSE(offered(64464)); /* it is no thing */
    s.screen->frame();
    CHECK(s.screen->shows("Sprite number 700")); /* the lamp is still the chosen one */
    s.screen->click("Old dwarf  (64464)");
    CHECK(s.screen->shows("Resources/Figures/old_dwarf.toml"));

    s.desk->message.clear();
    s.screen->frame();
    CHECK(s.desk->message.empty()); /* once is enough */
    std::ofstream(list) << "art = 5 [\n";
    fs::last_write_time(list, fs::file_time_type::clock::now() + std::chrono::minutes(++minutes));
    s.screen->frame();
    CHECK(s.said("could not be reloaded"));
    CHECK(s.project.art.entries.size() == 4); /* it keeps what it had */
    s.desk->message.clear();
    s.screen->frame();
    CHECK(s.desk->message.empty());

    other.entries = {{"Lamp", ArtKind::Object, 700, 1, 0}}; /* the others are taken out */
    fs::remove(graphics.dir / "64464.png");
    fs::remove(graphics.dir / sprite_file(FIRST_NEW_SPRITE));
    written();
    s.screen->frame();
    CHECK(s.desk->art.selected == -1);
    CHECK_FALSE(offered(FIRST_NEW_SPRITE));
    CHECK(s.project.files.next_character() == 64464);
}

TEST_CASE("a picture that Sprite Studio has drawn anew is read again")
{
    const Scratch graphics("studio-test-follow-pictures");
    SDL_Surface *screen = SDL_CreateSurface(64, 64, SDL_PIXELFORMAT_RGBA32);
    SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(screen);
    std::string err;

    REQUIRE(renderer);
    write_test_png(graphics.dir / "64464.png", 32, 32, 10);
    write_test_png(graphics.dir / "00700.png", 32, 32, 10);
    {
        Project project;

        project.gfx = graphics.dir.string();
        project.art.entries = {{"Dwarf", ArtKind::Character, 64464, CHARACTER_BLOCK, 0, 0, {}, "dwarf"}};
        REQUIRE(project.art.save(project.gfx, err));
        REQUIRE(project.load_art(err));
        village(project.map);
        Desk desk(project, nullptr, renderer);

        while (!desk.overview.done()) {
            SDL_Delay(1);
        }
        desk.follow_art();
        REQUIRE(desk.store.get(64464));
        CHECK(desk.store.get(64464)->w == 32);
        fs::remove(graphics.dir / "64464.png");
        write_test_png(graphics.dir / "64464.png", 64, 32, 10);
        fs::last_write_time(graphics.dir / "art.toml", fs::file_time_type::clock::now() + std::chrono::minutes(1));
        desk.follow_art();
        REQUIRE(desk.store.get(64464));
        CHECK(desk.store.get(64464)->w == 64);
    }
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(screen);
}

TEST_CASE("the thing under the mouse is lightened in the shape of its picture, also when that is another one now")
{
    const Scratch graphics("studio-test-shape");
    SDL_Surface *screen = SDL_CreateSurface(64, 64, SDL_PIXELFORMAT_RGBA32), *clear = blank(32, 32);
    SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(screen);
    std::string err;

    REQUIRE(renderer);
    write_test_png(graphics.dir / "64464.png", 32, 32, 10);
    {
        Project project;

        project.gfx = graphics.dir.string();
        project.art.entries = {{"Dwarf", ArtKind::Character, 64464, CHARACTER_BLOCK, 0, 0, {}, "dwarf"}};
        REQUIRE(project.art.save(project.gfx, err));
        REQUIRE(project.load_art(err));
        Desk desk(project, nullptr, renderer);
        const auto pixel = [&](bool under_mouse) {
            Uint8 r = 0, g = 0, b = 0, a = 0;

            desk.view.hover_object = under_mouse;
            desk.view.hover_sprite = 64464;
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
        REQUIRE(SDL_SavePNG(clear, (graphics.dir / "64464.png").string().c_str()));
        fs::last_write_time(graphics.dir / "art.toml", fs::file_time_type::clock::now() + std::chrono::minutes(1));
        desk.follow_art(); /* another program has drawn it anew */
        CHECK(pixel(true) == pixel(false));
    }
    SDL_DestroySurface(clear);
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(screen);
}
