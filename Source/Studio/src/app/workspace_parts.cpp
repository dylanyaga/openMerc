/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/workspace_parts.h"

#include "imgui.h"
#include "app/desk.h"
#include "app/loot_panel.h"
#include "app/spawner_panel.h"
#include "edit/makers.h"
#include "app/scenery_panel.h"
#include "world/area_names.h"
#include "world/poles.h"
#include "world/shrines.h"

namespace {

void say_if(Desk &d, const std::string &note)
{
    if (!note.empty()) {
        d.say(note);
    }
}

/* ---- what several workspaces show ---- */

void selected_things(Desk &d)
{
    if (!d.picks.selection.sel.empty() && ImGui::CollapsingHeader("Selection", ImGuiTreeNodeFlags_DefaultOpen)) {
        say_if(d, selection_panel(d.editor, d.map, d.picks.selection, d.workspace));
    }
}

/* the form of the template being edited, from any workspace whose list has "Edit the kind": true when it is shown,
   in place of the workspace's own form */
bool edited_template(Desk &d)
{
    d.answer_item(template_panel(d.editor, d.map, d.store, d.picks.items));
    return d.picks.items.edit_template >= 0;
}

/* ---- the map itself ---- */

void terrain_left(Desk &d)
{
    const Tool tool = d.editor.brush.tool;
    WorldLayer layer = d.world_layer;

    if (world_layers(layer, d.panels.tab_shown)) {
        d.set_world_layer(layer);
    }
    ImGui::Separator();
    if (tool == Tool::Pick) {
        ImGui::TextDisabled("Click a tile to use its sprite on this tab as the brush.");
    } else if (tool == Tool::Select || tool == Tool::Region) { /* a click takes the tab's part of the tiles */
        select_options(d.picks.selection, false);
        ImGui::Separator();
        ImGui::TextDisabled("%s", d.world_layer == WorldLayer::Decor
                                          ? "Click a decoration, then drag it or press the arrow keys to move it by "
                                            "pixels. Press Delete to remove it."
                                          : "Select tiles, then fill them with the brush or clear them (Delete).");
    } else {
        if (d.world_layer == WorldLayer::Fsprite) {
            if (const int entry = ready_objects(d.editor, d.store, d.panels); entry >= 0) {
                d.enter(Workspace::Art);
                d.art.show(entry);
                return;
            }
        }
        terrain_panel(d.editor, d.store, d.panels);
    }
}

void terrain_right(Desk &d)
{
    if (edited_template(d)) {
        return;
    }
    selected_things(d);
    if (d.world_layer == WorldLayer::Decor) {
        decor_form(d.editor, d.map, d.store, d.picks.selection.sel.tiles);
    } else if (d.world_layer == WorldLayer::Fsprite) {
        table_form(d.editor, d.map, d.picks.selection.sel.tiles);
    }
    if (ImGui::CollapsingHeader("Tile", ImGuiTreeNodeFlags_DefaultOpen)) { /* the clicked one */
        tile_panel(d.map, d.store, d.view.selected_x, d.view.selected_y);
    }
}

void move_left(Desk &d)
{
    select_options(d.picks.selection, true); /* any layers together */
    ImGui::Separator();
    ImGui::TextDisabled(d.editor.brush.tool == Tool::Region
                                ? "Drag a rectangle. Ctrl+C, X and V copy, cut and paste it."
                                : "Click to select, drag to move.");
}

void move_right(Desk &d)
{
    selected_things(d);
    if (d.picks.selection.sel.empty()) {
        ImGui::TextWrapped(
                "Select background, foreground, decorations, items and NPCs (chosen with the checkboxes on the left), "
                "then drag them or use Ctrl+C, X and V. Right-click to edit them in Terrain Builder, Items or NPCs.");
    }
}

void flags_right(Desk &d)
{
    selected_things(d);
    if (d.picks.selection.sel.empty()) {
        ImGui::TextWrapped("Select tiles with the Select, Rectangle select or Wand tool to set or clear their flags "
                           "together, or choose a flag and paint it with the Pencil. Hover a tile to see its flags.");
    }
}

void zones_right(Desk &d)
{
    selected_things(d);
    say_if(d, zone_form(d.editor, d.map, d.picks.zones, d.editor.brush.zone));
}

void areas_left(Desk &d)
{
    AreaUi &ui = d.picks.areas;
    const bool over = d.view.hover_x >= 0;

    say_if(d, area_list(d.editor, d.map, ui, over ? d.view.hover_x : d.home_x, over ? d.view.hover_y : d.home_y));
    if (ui.centre) {
        d.show_area(ui.selected);
    }
    ui.centre = false;
}

/* ---- the placed items ---- */

void items_right(Desk &d)
{
    ItemUi &ui = d.picks.items;

    if (edited_template(d)) {
        return;
    }
    d.answer_item(item_panel(d.editor, d.map, d.store, ui));
    if (ui.selected < 0 && ui.armed < 0) {
        ImGui::TextDisabled("Click an item on the map to edit it.");
    }
}

void pentagrams_right(Desk &d)
{
    if (!edited_template(d)) {
        d.answer_item(pentagram_form(d.editor, d.map, d.store, d.picks.items, d.picks.pentagrams,
                                     d.picks.selection.sel.items));
    }
}

void spawners_right(Desk &d)
{
    if (!edited_template(d)) {
        d.answer_item(spawner_form(d.editor, d.map, d.store, d.picks.items));
    }
}

void loot_right(Desk &d)
{
    if (!edited_template(d)) {
        d.answer_item(loot_form(d.editor, d.map, d.store, d.picks.items));
    }
}

void portals_left(Desk &d)
{
    PortalUi &ui = d.picks.portals;

    if (ImGui::Button("New portal...", ImVec2(-1, 0))) {
        ui.wizard.frame.start();
    }
    portal_wizard(d.editor, d.map, d.picks.items, ui, ui.wizard);
    if (d.editor.brush.tool == Tool::Item) {
        portal_place_panel(d.map, ui);
    } else {
        portal_list(d.map, d.picks.items, ui);
    }
}

void portals_right(Desk &d)
{
    PortalUi &ui = d.picks.portals;

    if (edited_template(d)) {
        return;
    }
    d.answer_item(portal_form(d.editor, d.map, d.store, d.picks.items, ui));
    if (const Link *l = ui.go_destination ? link_of(ui, d.picks.items.selected) : nullptr; l && l->dest.editable()) {
        d.view.centre_on(l->dest.x, l->dest.y);
    }
    ui.go_destination = false;
}

void portals_overlay(Desk &d)
{
    refresh_links(d.map, d.picks.portals, d.picks.items.selected);
    portal_overlay(d.map, d.picks.portals, d.picks.items.selected, d.view);
}

/* the first click says where the portal stands, the second where it leads (or where its other end stands) */
void portal_press(Desk &d, const Mouse &m)
{
    PortalUi &ui = d.picks.portals;
    const PortalRecipe &recipe = PORTAL_RECIPES[ui.recipe];
    std::string why;

    if (!ui.second) {
        if (d.editor.can_place(-1, m.cx, m.cy, why)) {
            ui.second = true;
            ui.first_x = m.cx;
            ui.first_y = m.cy;
        } else {
            d.say(why);
        }
        return;
    }
    const int made = add_portal(d.editor, ui.tmpl_a, ui.first_x, ui.first_y, recipe.driver_b ? ui.tmpl_b : -1, m.cx,
                                m.cy, why, ui.own_a, ui.own_b);

    if (made < 0) {
        d.say(why);
        return;
    }
    d.picks.items.selected = made;
    ui.second = false;
    d.say(recipe.driver_b ? "Placed both ends. They lead to each other." : "Placed the portal");
}

void portal_show(Desk &d, const Mouse &m)
{
    const PortalUi &ui = d.picks.portals;
    const bool two_ends = PORTAL_RECIPES[ui.recipe].driver_b != 0;
    std::string ignored;

    if (ui.second) {
        d.view.ghosts.push_back({ui.first_x, ui.first_y, template_sprite(d.map, ui.tmpl_a)});
        mark_tile(d.view, ui.first_x, ui.first_y, true);
    }
    if (!m.over) {
        return;
    }
    const int sprite = !ui.second ? template_sprite(d.map, ui.tmpl_a)
                       : two_ends ? template_sprite(d.map, ui.tmpl_b)
                                  : 0;

    if (sprite) {
        d.view.ghosts.push_back({m.cx, m.cy, sprite});
    }
    mark_tile(d.view, m.cx, m.cy, d.editor.can_place(-1, m.cx, m.cy, ignored));
}

const Placer PORTAL_PLACER = {portal_press, portal_show};

/* a new pole or shrine stands: it is selected, and the next click does not make another */
void placed(Desk &d, int made, const std::string &said, const std::string &why)
{
    if (made >= 0) {
        d.picks.items.selected = made;
        d.editor.brush.tool = Tool::Select;
    }
    d.say(made >= 0 ? said : why);
}

void pole_press(Desk &d, const Mouse &m)
{
    std::string why;
    const int made = add_pole(d.editor, m.cx, m.cy, d.picks.poles.exp, why);

    placed(d, made, "Placed a pole with the next free bit", why);
}

void pole_show(Desk &d, const Mouse &m)
{
    std::string ignored;

    if (m.over) {
        d.view.ghosts.push_back({m.cx, m.cy, pole_sprite(d.map)});
        mark_tile(d.view, m.cx, m.cy, d.editor.can_place(-1, m.cx, m.cy, ignored));
    }
}

void poles_right(Desk &d)
{
    if (!edited_template(d)) {
        d.answer_item(pole_form(d.editor, d.map, d.store, d.picks.items));
    }
}

const Placer POLE_PLACER = {pole_press, pole_show};

void shrine_press(Desk &d, const Mouse &m)
{
    std::string why;
    const int made = add_shrine(d.editor, d.picks.shrines.facing, m.cx, m.cy, d.picks.shrines.name, why);

    placed(d, made, "Built the shrine and its room. It has the next free bit.", why);
}

/* the room as it would stand, and its outline: green, or red when it cannot */
void shrine_show(Desk &d, const Mouse &m)
{
    ShrineUi &ui = d.picks.shrines;
    const ShrineStamp room = shrine_stamp(ui.facing);

    ui.area = m.over ? area_names_at(d.map.areas, m.cx, m.cy) : "";
    ui.blocked = m.over ? shrine_blocked(d.map, room, m.cx, m.cy) : "";
    if (m.over) {
        const bool ok = ui.blocked.empty();

        shrine_ghosts(ui.facing, shrine_look(d.map, d.project.files.sprites()), m.cx, m.cy, d.view);
        d.view.markers.push_back({m.cx + room.x0, m.cy + room.y0, m.cx + room.x1, m.cy + room.y1,
                                  (Uint8)(ok ? 80 : 255), (Uint8)(ok ? 255 : 60), 80});
    }
}

void shrines_right(Desk &d)
{
    if (!edited_template(d)) {
        d.answer_item(shrine_form(d.editor, d.map, d.store, d.picks.items));
    }
}

const Placer SHRINE_PLACER = {shrine_press, shrine_show};

/* ---- the characters ---- */

void npcs_left(Desk &d)
{
    NpcUi &ui = d.picks.npcs;

    if (ImGui::Button("New NPC...", ImVec2(-1, 0))) {
        d.picks.npc_wizard.frame.start();
    }
    npc_wizard(d.editor, d.map, ui, d.picks.items.choice, d.picks.npc_wizard);
    if (const int picked = npc_list(d.map, ui, d.project.files.sprites()); picked >= 0) {
        ui.selected = picked;
        d.picks.items.selected = -1;
        d.answer_npc({true, ""});
    }
}

void npcs_right(Desk &d)
{
    NpcUi &ui = d.picks.npcs;
    const std::set<int> &many = d.picks.selection.sel.npcs;

    if (many.size() > 1) {
        d.answer_npc(
                npc_bulk_panel(d.editor, d.map, ui, std::vector<int>(many.begin(), many.end()), d.picks.items.choice));
    } else if (ui.selected >= 0) {
        d.answer_npc(npc_panel(d.editor, d.map, d.store, ui, d.picks.items.choice));
    } else {
        ImGui::TextDisabled("Click an NPC on the map or in the list to edit it.");
    }
}

/* ---- the pictures ---- */

/* "Use it": to the workspace that makes something of the picture, with it in hand */
void use_art(Desk &d, const Art &art)
{
    if (art.kind == ArtKind::Floor) {
        d.paint_with(WorldLayer::Floor, art.first());
    } else if (art.kind == ArtKind::Wall) {
        const int sprite = shown_picture(d.art, art);

        d.paint_with(WorldLayer::Fsprite, sprite);
        d.editor.brush.use_object(sprite, art.blocks);
    } else if (art.kind == ArtKind::Character) {
        d.picks.npc_wizard.next = art.first();
        d.picks.npc_wizard.frame.start();
        d.enter(Workspace::Npcs);
    } else {
        d.picks.item_wizard.next = art;
        if (still_pictures(art) > 1) {
            d.picks.item_wizard.next.numbers = {shown_picture(d.art, art)};
            d.picks.item_wizard.next.lowered = 0;
        }
        d.picks.item_wizard.frame.start();
        d.enter(Workspace::Items);
    }
}

void art_right(Desk &d)
{
    if (const Art *use = art_details(d.art, d.art_env())) {
        use_art(d, *use);
    }
}

/* the NPC chosen in a form, on the map; -1 = none */
void show_npc(Desk &d, int npc)
{
    if (npc >= 0) {
        d.enter(Workspace::Npcs);
        d.picks.npcs.templates = false;
        d.picks.npcs.selected = npc;
        d.answer_npc({.centre = true, .message = ""});
    }
}

/* in the enum's order */
const WorkspaceParts PARTS[WORKSPACES] = {
        /* Terrain */ {.left = terrain_left, .right = terrain_right},
        /* Move */ {.left = move_left, .right = move_right},
        /* Flags */
        {.left = [](Desk &d) { flags_panel(d.editor, d.picks.selection, d.flags_shown); }, .right = flags_right},
        /* Zones */ {.left = [](Desk &d) { zones_panel(d.editor, d.map); }, .right = zones_right},
        /* Areas */
        {.left = areas_left, .right = [](Desk &d) { say_if(d, area_panel(d.editor, d.map, d.picks.areas)); }},
        /* Items */
        {.left = [](Desk &d) { items_panel(d.editor, d.map, d.picks.items, d.picks.item_wizard); },
         .right = items_right},
        /* Pentagrams */
        {.left = [](Desk &d) { pentagram_list(d.editor, d.map, d.picks.items, d.picks.pentagrams); },
         .right = pentagrams_right,
         .overlay = [](Desk &d) { pentagram_overlay(d.map, d.view); }},
        /* Portals */
        {.left = portals_left, .right = portals_right, .overlay = portals_overlay, .placer = &PORTAL_PLACER},
        /* Spawners */
        {.left = [](Desk &d) { kind_list(SPAWNER_FAMILY, d.editor, d.map, d.picks.items, d.picks.spawners); },
         .right = spawners_right,
         .overlay = [](Desk &d) { spawner_overlay(d.map, d.picks.items.selected, d.view); }},
        /* Loot */
        {.left = [](Desk &d) { kind_list(LOOT_FAMILY, d.editor, d.map, d.picks.items, d.picks.loot); },
         .right = loot_right,
         .overlay = [](Desk &d) { loot_overlay(d.map, d.picks.items.selected, d.view); }},
        /* Poles */
        {.left = [](Desk &d) { pole_list(d.editor, d.map, d.picks.items, d.picks.poles); },
         .right = poles_right,
         .overlay = [](Desk &d) { pole_overlay(d.map, d.view); },
         .placer = &POLE_PLACER},
        /* Shrines */
        {.left = [](Desk &d) { shrine_list(d.editor, d.map, d.picks.items, d.picks.shrines); },
         .right = shrines_right,
         .overlay = [](Desk &d) { shrine_overlay(d.map, d.view); },
         .placer = &SHRINE_PLACER},
        /* Npcs */ {.left = npcs_left, .right = npcs_right},
        /* Quests */
        {.left = [](Desk &d) { say_if(d, quest_list(d.editor, d.map, d.picks.quests)); },
         .right = [](Desk &d) { show_npc(d, quest_details(d.map, d.picks.quests)); },
         .middle = [](Desk &d) { say_if(d, quest_editor(d.editor, d.map, d.picks.quests)); }},
        /* Dialogue */
        {.left = [](Desk &d) { say_if(d, knowledge_list(d.editor, d.map, d.picks.dialogue)); },
         .right = [](Desk &d) { show_npc(d, knowledge_details(d.map, d.picks.dialogue)); },
         .middle = [](Desk &d) { knowledge_editor(d.editor, d.map, d.picks.dialogue); }},
        /* Recipes */
        {.left = [](Desk &d) { recipe_list(d.editor, d.map, d.picks.recipes); },
         .right = [](Desk &d) { recipe_help(d.picks.recipes); },
         .middle = [](Desk &d) { say_if(d, recipe_editor(d.editor, d.map, d.picks.recipes)); }},
        /* Art */
        {.left = [](Desk &d) { art_list(d.art, d.art_env()); },
         .right = art_right,
         .middle = [](Desk &d) { art_preview(d.art, d.art_env()); }},
        /* Players */
        {.left = [](Desk &d) { player_list(d.players, d.server); },
         .right = [](Desk &d) { player_details(d.players, d.server, d.window); },
         .middle = [](Desk &d) { player_form(d.map, d.project.ids(), d.players, d.server, d.picks.items.choice); }},
};

} // namespace

const WorkspaceParts &workspace_parts(Workspace w)
{
    return PARTS[(int)w];
}

Targets workspace_targets(const Desk &d)
{
    const SelectMask &m = d.picks.selection.mask;
    Targets t;

    t.npc = m.npcs;
    t.item = m.items;
    t.floor = m.tiles;
    if (d.workspace == Workspace::Move) {
        t.fsprite = m.tiles && (m.parts & PART_FSPRITE);
        t.floor = m.tiles && (m.parts & PART_FLOOR);
        t.decor = m.tiles && (m.parts & PART_DECOR);
    } else if (d.workspace == Workspace::Terrain) {
        t.fsprite = d.world_layer == WorldLayer::Fsprite;
        t.decor = d.world_layer == WorldLayer::Decor &&
                  d.tools.tool(d) != Tool::Pencil; /* (the pencil points at tiles) */
    }
    return t;
}
