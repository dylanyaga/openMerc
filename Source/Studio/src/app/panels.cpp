/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/colours.h"
#include "app/panels.h"
#include "app/scenery_panel.h"
#include "Common/ground.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include "imgui.h"
#include "app/help_marker.h"
#include "app/label_above.h"
#include "app/icon_button.h"
#include "app/list_table.h"
#include "world/text_search.h"
#include "app/sprite_cell.h"
#include "app/sprite_label.h"
#include "app/workspace.h"
#include "Common/zone_data.h"
#include "view/map_view.h"
#include "world/area_names.h"
#include "world/loot.h"
#include "world/map_flags.h"

namespace {

ImTextureID texture_id(const Sprite *s)
{
    return (ImTextureID)(uintptr_t)s->texture;
}

/* the sprite in a box of side `box`, scaled to fit (never above 2x) */
void thumbnail(const Sprite *s, float box)
{
    const float k = std::min({box / (float)s->w, box / (float)s->h, 2.f});

    ImGui::Image(texture_id(s), ImVec2((float)s->w * k, (float)s->h * k));
}

} // namespace

void tile_panel(const MapData &map, SpriteStore &store, int x, int y)
{
    if (!MapData::inside(x, y)) {
        ImGui::TextDisabled("Hover or click a tile.");
        return;
    }
    const Tile &t = map.at(x, y);

    ImGui::Text("Tile %d, %d", x, y);
    ImGui::TextDisabled("chunk %02d-%02d", x / CHUNK, y / CHUNK);
    ImGui::Separator();
    ImGui::Text("background      %d", t.sprite);
    ImGui::Text("foreground      %d", t.fsprite);
    if (t.decor) {
        ImGui::Text("decoration      %d", t.decor);
        ImGui::TextDisabled("%d right, %d down", t.decor_x, t.decor_y);
    }
    ImGui::Text("flags          0x%08x", t.flags);
    ImGui::TextWrapped("%s", t.flags ? flag_names(t.flags).c_str() : "(none)");
    auto zone = map.zones.find(t.zone);

    if (t.zone) {
        ImGui::Text("zone           %d %s", t.zone, zone != map.zones.end() ? zone->second.name.c_str() : "");
    }
    for (int it = map.item_at(x, y); it >= 0; it = map.items[(size_t)it].next) {
        const PlacedItem &p = map.items[(size_t)it];

        ImGui::Separator();
        ImGui::Text("item %d: %s", p.number, p.name.c_str());
        ImGui::Text("sprite %d", p.sprite);
    }
    ImGui::Separator();
    ImGui::TextDisabled("background");
    sprite_chip(store, t.sprite, "background", 56);
    if (t.fsprite) {
        ImGui::TextDisabled("foreground");
        sprite_chip(store, t.fsprite, "foreground", 56);
    }
    if (t.decor) {
        ImGui::TextDisabled("decoration");
        sprite_chip(store, t.decor, "decoration", 56);
    }
}

/* the sprites as a grid of pictures; a click takes one into the brush for the layer */
void sprite_grid(Editor &ed, SpriteStore &store, const std::vector<int> &list, Layer layer, Selection *selection,
                 int *scroll_to)
{
    Brush &b = ed.brush;
    const int columns = sprite_cell_columns();
    const int rows = ((int)list.size() + columns - 1) / columns;
    ImGuiListClipper clip;

    sprite_zoom_slider();
    ImGui::BeginChild("##grid");
    const float row_height = sprite_cell_height() + ImGui::GetStyle().ItemSpacing.y;

    if (scroll_to && *scroll_to > 0) { /* the eyedropper took a sprite: bring it into view */
        const auto at = std::find(list.begin(), list.end(), *scroll_to);

        if (at != list.end()) {
            ImGui::SetScrollY((float)((at - list.begin()) / columns) * row_height - row_height);
        }
        *scroll_to = -1;
    }
    clip.Begin(rows, row_height);
    while (clip.Step()) {
        for (int row = clip.DisplayStart; row < clip.DisplayEnd; row++) {
            for (int col = 0; col < columns; col++) {
                const int i = row * columns + col;

                if (i >= (int)list.size()) {
                    break;
                }
                const int nr = list[(size_t)i];
                const Sprite *s = store.get(nr);

                if (col) {
                    ImGui::SameLine();
                }
                ImGui::PushID(nr);
                const bool chosen = b.layer == layer && nr == b.sprite;

                if (sprite_cell(s, chosen)) {
                    b.use_sprite(nr);
                    b.layer = layer;
                }
                if (layer == Layer::Floor) { /* the first sprite of a family of look-alikes */
                    if (const GroundFamily *family = ground_family_of(nr); family && family->base == nr) {
                        const ImVec2 at = ImGui::GetItemRectMin();

                        ImGui::GetWindowDrawList()->AddRectFilled(at, ImVec2(at.x + 14, at.y + 14),
                                                                  IM_COL32(20, 90, 160, 220));
                        ImGui::GetWindowDrawList()->AddText(ImVec2(at.x + 3, at.y + 1), IM_COL32(255, 255, 255, 255),
                                                            "V");
                    }
                }
                if (ImGui::IsItemHovered()) {
                    sprite_cell_tooltip(nr, s);
                }
                if (ImGui::BeginPopupContextItem("##cellmenu")) {
                    ImGui::TextDisabled("Sprite %d", nr);
                    if (ImGui::MenuItem("Use as the brush")) {
                        b.use_sprite(nr);
                        b.layer = layer;
                    }
                    if (ImGui::MenuItem("Copy the number")) {
                        ImGui::SetClipboardText(std::to_string(nr).c_str());
                    }
                    if (ImGui::MenuItem("Select every tile that uses it")) {
                        SelectMask tiles_only;

                        tiles_only.items = tiles_only.npcs = false;
                        if (selection) {
                            *selection = ed.select_sprite(nr, layer, tiles_only);
                        }
                    }
                    const bool can_replace =
                            b.sprite != nr && b.sprite > 0 && layer != Layer::Flags && layer != Layer::Zone;
                    char label[96];

                    snprintf(label, sizeof(label), "Replace every use with the brush sprite (%d)", b.sprite);
                    if (ImGui::MenuItem(label, nullptr, false, can_replace)) {
                        ed.replace_sprite(layer, nr, b.sprite);
                    }
                    ImGui::EndPopup();
                }
                ImGui::PopID();
            }
        }
    }
    ImGui::EndChild();
}

void tile_tooltip(const MapData &map, int x, int y)
{
    if (!MapData::inside(x, y)) {
        return;
    }
    const Tile &t = map.at(x, y);
    const std::string where = area_names_at(map.areas, x, y);
    auto zone = map.zones.find(t.zone);

    ImGui::BeginTooltip();
    ImGui::Text("%d, %d%s%s", x, y, where.empty() ? "" : "  ", where.c_str());
    ImGui::Text("background %d   foreground %d", t.sprite, t.fsprite);
    if (t.decor) {
        ImGui::Text("decoration %d", t.decor);
    }
    ImGui::Text("flags: %s", t.flags ? flag_names(t.flags).c_str() : "none");
    if (t.zone) {
        ImGui::Text("zone %d %s", t.zone, zone != map.zones.end() ? zone->second.name.c_str() : "");
    }
    for (int it = map.item_at(x, y); it >= 0; it = map.items[(size_t)it].next) {
        ImGui::Text("item %d: %s", map.items[(size_t)it].number, map.items[(size_t)it].name.c_str());
    }
    ImGui::EndTooltip();
}

bool toolbar(Editor &ed)
{
    bool save = false;

    ImGui::BeginDisabled(!ed.history.can_undo());
    if (ImGui::Button("Undo")) {
        ed.history.undo();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!ed.history.can_redo());
    if (ImGui::Button("Redo")) {
        ed.history.redo();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!ed.history.dirty());
    if (ImGui::Button("Save")) {
        save = true;
    }
    ImGui::EndDisabled();
    if (ed.history.dirty()) {
        ImGui::TextColored(NOTE, "unsaved: %d chunk, %d item, %d NPC files%s%s", ed.history.dirty_chunks(),
                           ed.history.dirty_item_files(), ed.history.dirty_npc_files(),
                           ed.history.areas_changed() ? ", areas" : "", ed.history.zones_changed() ? ", zones" : "");
    } else {
        ImGui::TextDisabled("no unsaved changes");
    }
    return save;
}

bool world_layers(WorldLayer &layer, int &tab_shown)
{
    static const char *const NAMES[WORLD_LAYERS] = {"Background", "Foreground", "Decoration"};
    static const char *const WHAT[] = {
            "paint and select the background: the ground tiles, a tile's sprite (Tab switches tabs)",
            "paint and select the foreground: walls, trees, tables, objects, a tile's fsprite (Tab switches tabs)",
            "paint and select the decorations: what hangs on a wall or lies on a table and does nothing, each picture "
            "moved to where it should be (Tab switches tabs). What can be read, used or taken is a placed item: Items"};
    const WorldLayer before = layer;

    const bool follow = tab_shown != (int)layer; /* chosen elsewhere: the bar is told */

    if (ImGui::BeginTabBar("##layertabs")) {
        for (int i = 0; i < WORLD_LAYERS; i++) {
            const ImGuiTabItemFlags flags = follow && (int)layer == i ? ImGuiTabItemFlags_SetSelected : 0;
            const bool open = ImGui::BeginTabItem(NAMES[i], nullptr, flags);

            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("%s", WHAT[i]);
            }
            if (open) {
                if (!follow) {
                    layer = (WorldLayer)i;
                }
                ImGui::EndTabItem();
            }
        }
        ImGui::EndTabBar();
    }
    tab_shown = (int)layer;
    return layer != before;
}

/* the pencil's sizes as small isometric squares of 1x1 to 5x5 tiles */
static void size_buttons(int &size)
{
    const ImVec2 box(46, 30);

    for (int n = 1; n <= Brush::MAX_SIZE; n++) {
        if (n > 1) {
            ImGui::SameLine();
        }
        ImGui::PushID(n);
        const bool hit = ImGui::InvisibleButton("##size", box);
        const ImVec2 p0 = ImGui::GetItemRectMin();
        ImDrawList *d = ImGui::GetWindowDrawList();
        const bool chosen = size == n;
        const float hw = 20, hh = 10;
        const ImVec2 c(p0.x + box.x / 2, p0.y + box.y / 2 - hh);
        auto at = [&](int i, int j) { /* the corner (i, j) of the n x n grid */
                                      return ImVec2(c.x + (float)(i - j) * hw / (float)n,
                                                    c.y + (float)(i + j) * hh / (float)n);
        };
        const ImU32 line = chosen ? IM_COL32(255, 240, 200, 255) : IM_COL32(150, 150, 170, 255);

        d->AddRectFilled(p0, ImVec2(p0.x + box.x, p0.y + box.y),
                         chosen                   ? IM_COL32(150, 110, 20, 255)
                         : ImGui::IsItemHovered() ? IM_COL32(60, 60, 80, 255)
                                                  : IM_COL32(35, 35, 48, 255));
        d->AddQuadFilled(at(0, 0), at(n, 0), at(n, n), at(0, n),
                         chosen ? IM_COL32(200, 150, 40, 255) : IM_COL32(60, 60, 80, 255));
        for (int k = 0; k <= n; k++) {
            d->AddLine(at(k, 0), at(k, n), line);
            d->AddLine(at(0, k), at(n, k), line);
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("brush %d x %d", n, n);
        }
        if (hit) {
            size = n;
        }
        ImGui::PopID();
    }
}

void ready_objects(Editor &ed, const MapData &map, SpriteStore &store, PanelState &state, ItemUi &items)
{
    constexpr float ROW = 36;
    Brush &b = ed.brush;
    const ItemTemplate *chosen = b.paints_object() ? item_template_of(map, b.object) : nullptr;

    if (ImGui::CollapsingHeader("Ready-made objects")) {
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##objectfilter", "filter by name or number", state.object_filter,
                                 sizeof(state.object_filter));
        const std::vector<int> shown = object_templates(map, state.object_filter);

        ImGui::BeginChild("##objects", ImVec2(0, 220), ImGuiChildFlags_Borders);
        for (const int i : shown) {
            const ItemTemplate &t = map.item_templates[(size_t)i];
            const int sprite = (int)table_first(t.table, "sprite");

            ImGui::PushID(t.number);
            if (ImGui::Selectable("##object", chosen == &t, 0, ImVec2(0, ROW))) {
                b.use_layer(Layer::Fsprite);
                b.use_object(t.number, sprite, object_flags(t));
                b.tool = b.tool == Tool::Rect || b.tool == Tool::Fill ? b.tool : Tool::Pencil;
            }
            const Sprite *s = store.get(sprite);
            const ImVec2 at = ImGui::GetItemRectMin();
            ImDrawList *d = ImGui::GetWindowDrawList();

            if (ImGui::IsItemHovered()) {
                sprite_cell_tooltip(sprite, s);
            }
            if (s) {
                const float k = std::min({ROW / (float)s->w, ROW / (float)s->h, 2.f});

                d->AddImage(texture_id(s), at, ImVec2(at.x + (float)s->w * k, at.y + (float)s->h * k));
            }
            d->AddText(ImVec2(at.x + ROW + 8, at.y + (ROW - ImGui::GetTextLineHeight()) / 2),
                       ImGui::GetColorU32(ImGuiCol_Text), (t.name + " (" + std::to_string(t.number) + ")").c_str());
            ImGui::PopID();
        }
        ImGui::EndChild();
    }
    if (!chosen) {
        return;
    }
    const uint32_t flags = b.object_flags;

    ImGui::TextWrapped("%s (%d): %s", chosen->name.c_str(), chosen->number,
                       flags == (MF_MOVEBLOCK | MF_SIGHTBLOCK) ? "blocks the way and the sight"
                       : flags == MF_MOVEBLOCK                 ? "blocks the way"
                       : flags == MF_SIGHTBLOCK                ? "blocks the sight"
                                                               : "blocks nothing");
    if (ImGui::SmallButton("Edit the object")) {
        items.edit_template = (int)(chosen - map.item_templates.data());
        items.edit_selected_seen = items.selected;
    }
}

void terrain_panel(Editor &ed, SpriteStore &store, PanelState &state)
{
    Brush &b = ed.brush;
    const bool fsprite = b.layer == Layer::Fsprite, floor = b.layer == Layer::Floor;
    const Sprite *s = store.get(b.sprite);
    const float box = 64;

    /* the brush's picture with its number inside it */
    if (s) {
        thumbnail(s, box);
    } else {
        ImGui::Dummy(ImVec2(box, box));
    }
    {
        const ImVec2 p0 = ImGui::GetItemRectMin();
        char number[16];

        snprintf(number, sizeof(number), "%d", b.sprite);
        const ImVec2 t = ImGui::CalcTextSize(number);
        ImDrawList *d = ImGui::GetWindowDrawList();

        d->AddRectFilled(ImVec2(p0.x, p0.y), ImVec2(p0.x + t.x + 6, p0.y + t.y + 2), IM_COL32(0, 0, 0, 170));
        d->AddText(ImVec2(p0.x + 3, p0.y + 1), IM_COL32(255, 255, 255, 255), number);
    }
    ImGui::SameLine();
    ImGui::BeginGroup();
    if (ImGui::SmallButton(floor     ? "No background (erase)"
                           : fsprite ? "No foreground (erase)"
                                     : "No decoration (erase)")) {
        b.use_sprite(0);
    }
    if (floor) {
        const GroundFamily *family = ground_family_of(b.sprite);
        const bool base = family && family->base == b.sprite;

        ImGui::BeginDisabled(!base);
        ImGui::Checkbox("Variants", &b.variants);
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
            ImGui::SetTooltip("Grass, street, parquet, stone, jungle... put down one of their look-alikes,\nas the "
                              "game's build mode does. Only the first sprite of such a family does this (marked V in "
                              "the palette).");
        }
        if (!family) {
            ImGui::TextDisabled("this sprite has no variants");
        } else if (!base) {
            ImGui::TextDisabled("a variant of %s %d: paint with %d to get the family", family->name, family->base,
                                family->base);
        } else {
            ImGui::TextDisabled("%s: %d variants%s", family->name, (int)family->sprites.size(),
                                family->at_random ? "" : ", in a pattern that follows the tile");
        }
    }
    ImGui::EndGroup();
    if (b.tool == Tool::Pencil && (floor || fsprite)) {
        size_buttons(b.size);
    }
    if (!floor && !fsprite) {
        b.size = 1; /* they are put up one by one */
        shift_boxes(s, b.right, b.down);
    }
    ImGui::Separator();
    ImGui::Checkbox("Every sprite, not only those the game uses", &state.every_sprite);
    std::vector<int> numbers;

    if (!state.every_sprite) {
        static const ArtLibrary none;
        std::vector<int> used;

        for (const SpriteUse &u : floor ? state.floors : fsprite ? state.fsprites : state.decors) {
            used.push_back(u.sprite);
        }
        if (floor || fsprite) {
            numbers = terrain_sprites(state.art ? *state.art : none, fsprite, used, state.spare);
        } else { /* any picture can hang on a wall: those that do first, then what items and tiles use */
            numbers = used;
            for (const int nr : state.item_sprites) {
                if (std::find(used.begin(), used.end(), nr) == used.end()) {
                    numbers.push_back(nr);
                }
            }
        }
    } else {
        for (const int nr : state.everything) { /* not those that only the other tab uses */
            if (ed.sprite_fits(b.layer, nr)) {
                numbers.push_back(nr);
            }
        }
    }
    sprite_grid(ed, store, numbers, b.layer, state.selection, &state.scroll_to);
}

void flags_panel(Editor &ed, SelectUi &sel, uint32_t &tint_mask)
{
    Brush &b = ed.brush;
    const bool painting = b.tool == Tool::Pencil || b.tool == Tool::Rect || b.tool == Tool::Fill;

    if (painting) {
        int on = b.flag_on ? 1 : 0;

        ImGui::RadioButton("Set the flag", &on, 1);
        ImGui::SameLine();
        ImGui::RadioButton("Clear it", &on, 0);
        b.flag_on = on == 1;
        if (b.tool == Tool::Pencil) {
            size_buttons(b.size);
        }
    } else {
        select_options(sel, false);
    }
    ImGui::Separator();
    ImGui::TextDisabled("%s", painting ? "click a flag's name to paint it; its box (only) shows it on the map"
                                       : "a flag's box shows it on the map");
    ImGui::BeginChild("##flaglist");
    for (const FlagInfo &f : map_flag_table()) {
        bool on = tint_mask >> f.bit & 1;
        const bool chosen = b.flag_bit == f.bit;

        ImGui::PushID(f.bit);
        if (ImGui::Checkbox("##show", &on)) {
            tint_mask = on ? tint_mask | (1u << f.bit) : tint_mask & ~(1u << f.bit);
        }
        ImGui::SameLine();
        ImGui::ColorButton("##c", ImVec4(f.r / 255.f, f.g / 255.f, f.b / 255.f, 1),
                           ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoPicker, ImVec2(14, 14));
        ImGui::SameLine();
        if (ImGui::Selectable(f.name, chosen)) {
            b.flag_bit = f.bit;
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", f.meaning);
        }
        ImGui::PopID();
    }
    ImGui::EndChild();
}

void zones_panel(Editor &ed, const MapData &map)
{
    Brush &b = ed.brush;

    if (b.tool == Tool::Pencil) {
        ImGui::SetNextItemWidth(-1);
        ImGui::SliderInt("##size", &b.size, 1, 9, "brush %d");
    }
    ImGui::TextDisabled("click a zone to paint it; paint the eraser to take tiles out of their zone");
    if (ImGui::Button("New zone")) {
        Zone z;
        std::string ignored;

        z.name = "New zone";
        const int id = ed.next_zone();

        if (ed.edit_zone(id, z, ignored)) {
            b.zone = id;
        }
    }
    if (!begin_list("##zonelist", {{"No.", 46}, {"Name", 0}}, true)) {
        return;
    }
    if (list_row("-", b.zone == 0)) {
        b.zone = 0;
    }
    list_cell("Eraser (no zone)");
    for (const auto &kv : map.zones) {
        if (list_row(std::to_string(kv.first).c_str(), b.zone == kv.first)) {
            b.zone = kv.first;
        }
        list_cell(kv.second.name.c_str());
    }
    end_list();
}

namespace {

const char *const STRENGTH_HELP = "How dense the effect is, in percent. A weather spell has two numbers: each time "
                                  "it starts, the strength is picked between them.";

/* a text field that changes `s` as it is typed */
void text_edit(const char *id, std::string &s, float width)
{
    char buf[256];

    snprintf(buf, sizeof(buf), "%s", s.c_str());
    ImGui::SetNextItemWidth(width);
    if (ImGui::InputText(id, buf, sizeof(buf))) {
        s = buf;
    }
}

/* a drop-down of the effect kinds a zone can hold (the ones content may name) */
bool effect_kind_combo(const char *id, int &kind)
{
    bool changed = false;

    if (ImGui::BeginCombo(id, zone_effect_name(kind))) {
        for (const ZoneEffectName &e : zone_effect_names) {
            if (ImGui::Selectable(e.name, e.kind == kind)) {
                kind = e.kind;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

} // namespace

std::string zone_form(Editor &ed, MapData &map, ZoneUi &ui, int zone)
{
    std::string said;
    auto found = map.zones.find(zone);

    if (zone == 0 || found == map.zones.end()) {
        ImGui::TextDisabled("Zone %d: none. Pick a zone in the list to edit its weather.", zone);
        return said;
    }
    if (ui.form_for != zone || !(ui.base == found->second)) { /* another zone, or it changed under the form */
        ui.form = ui.base = found->second;
        ui.form_for = zone;
    }
    Zone &z = ui.form;

    ImGui::Text("Zone %d", zone);
    ImGui::TextDisabled("name");
    text_edit("##zname", z.name, -1);
    ImGui::Checkbox("Weather also falls indoors", &z.indoors);
    help_marker("Weather normally stays off roofed tiles. Tick this when the whole zone is indoors (a cave, a "
                "dungeon) but should still have its weather.");
    ImGui::Separator();
    ImGui::TextDisabled("always there");
    help_marker("Effects this zone has in every season: fog, rain, snow, ash... Strength is how dense, in percent. "
                "The seasons below add their own weather on top.");
    int remove = -1;
    const bool open_effects = !z.effects.empty() &&
                              begin_list("##effects", {{"Effect", 0}, {"Strength", 0, STRENGTH_HELP}, {"", 22}}, false);

    for (size_t i = 0; i < z.effects.size() && open_effects; i++) {
        ZoneEffect &e = z.effects[i];

        ImGui::PushID((int)i);
        ImGui::TableNextRow();
        box_cell();
        effect_kind_combo("##kind", e.kind);
        box_cell();
        ImGui::SliderInt("##strength", &e.strength, 0, 100, "%d%%");
        ImGui::TableNextColumn();
        if (ImGui::SmallButton("x")) {
            remove = (int)i;
        }
        ImGui::PopID();
    }
    if (open_effects) {
        end_list();
    }
    if (remove >= 0) {
        z.effects.erase(z.effects.begin() + remove);
    }
    if (ImGui::SmallButton("Add an effect")) {
        for (const ZoneEffectName &n : zone_effect_names) {
            if (!z.effect(n.kind)) {
                z.effects.push_back({n.kind, 50});
                break;
            }
        }
    }
    ImGui::Separator();
    for (int season = 0; season < SEASONS; season++) {
        std::vector<WeatherSpell> &spells = z.climate[(size_t)season];
        char head[64];

        snprintf(head, sizeof(head), "%s (%zu)###season%d", season_name((Season)season), spells.size(), season);
        if (!ImGui::CollapsingHeader(head)) {
            continue;
        }
        ImGui::PushID(season);
        int gone = -1;

        for (size_t i = 0; i < spells.size(); i++) {
            WeatherSpell &w = spells[i];

            ImGui::PushID((int)i);
            ImGui::Separator();
            if (begin_list("##when",
                           {{"chance", 0,
                             "How likely this weather is compared with the season's other weather. 2 is twice as "
                             "likely as 1."},
                            {"from (h)", 0, "The shortest it lasts, in game hours."},
                            {"to (h)", 0, "The longest it lasts, in game hours."}},
                           false)) {
                ImGui::TableNextRow();
                box_cell();
                ImGui::InputInt("##chance", &w.weight, 0);
                box_cell();
                ImGui::InputInt("##from", &w.hours_lo, 0);
                box_cell();
                ImGui::InputInt("##to", &w.hours_hi, 0);
                end_list();
            }
            w.weight = std::max(w.weight, 1);
            w.hours_lo = std::max(w.hours_lo, 1);
            w.hours_hi = std::max(w.hours_hi, w.hours_lo);
            if (w.effects.empty()) {
                ImGui::TextDisabled("clear weather");
            }
            int off = -1;

            const bool open_fx = !w.effects.empty() &&
                                 begin_list("##fx", {{"Effect", 0}, {"Strength", 0, STRENGTH_HELP}, {"", 22}}, false);

            for (size_t k = 0; k < w.effects.size() && open_fx; k++) {
                SpellEffect &e = w.effects[k];

                ImGui::PushID((int)k);
                ImGui::TableNextRow();
                box_cell();
                effect_kind_combo("##k", e.kind);
                box_cell();
                ImGui::DragIntRange2("##r", &e.lo, &e.hi, 1, 0, 100, "%d%%", "%d%%");
                ImGui::TableNextColumn();
                if (ImGui::SmallButton("x")) {
                    off = (int)k;
                }
                ImGui::PopID();
            }
            if (open_fx) {
                end_list();
            }
            if (off >= 0) {
                w.effects.erase(w.effects.begin() + off);
            }
            if (ImGui::SmallButton("Add an effect to it")) {
                for (const ZoneEffectName &n : zone_effect_names) {
                    bool have = false;

                    for (const SpellEffect &e : w.effects) {
                        have |= e.kind == n.kind;
                    }
                    if (!have) {
                        w.effects.push_back({n.kind, 30, 60});
                        break;
                    }
                }
            }
            same_line_if_fits("Remove this weather");
            if (ImGui::SmallButton("Remove this weather")) {
                gone = (int)i;
            }
            ImGui::PopID();
        }
        if (gone >= 0) {
            spells.erase(spells.begin() + gone);
        }
        if (ImGui::SmallButton("Add a kind of weather")) {
            spells.push_back(WeatherSpell());
        }
        ImGui::PopID();
    }
    ImGui::Separator();
    if (ImGui::Button("Apply")) {
        std::sort(z.effects.begin(), z.effects.end(),
                  [](const ZoneEffect &a, const ZoneEffect &b) { return a.kind < b.kind; });
        for (auto &spells : z.climate) {
            for (WeatherSpell &w : spells) {
                std::sort(w.effects.begin(), w.effects.end(),
                          [](const SpellEffect &a, const SpellEffect &b) { return a.kind < b.kind; });
            }
        }
        if (!ed.edit_zone(zone, z, said)) {
            if (said.empty()) {
                said = "that zone cannot be saved";
            }
        }
    }
    same_line_if_fits("Revert");
    if (ImGui::Button("Revert")) {
        ui.form = ui.base;
    }
    same_line_if_fits("Delete zone");
    if (ImGui::Button("Delete zone")) {
        if (ed.delete_zone(zone, said)) {
            ui.form_for = -1;
        }
    }
    return said;
}

void items_panel(Editor &ed, const MapData &map, ItemUi &items, ItemWizard &wizard)
{
    if (ImGui::Button("Add a new item...", ImVec2(-1, 0))) {
        wizard.frame.start();
    }
    item_wizard(ed, map, items, wizard);
    if (ImGui::RadioButton("Kinds", !items.placed)) {
        items.placed = false;
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("On the map", items.placed)) {
        items.placed = true;
    }
    if (items.placed) {
        placed_item_list(map, items);
        return;
    }
    template_list(map, items);
    if (items.armed >= 0) {
        ed.brush.tool = Tool::Item;
    }
}

namespace {

/* the tool's picture in the box p0 - p1 */
void draw_icon(ImDrawList *d, Tool tool, ImVec2 p0, ImVec2 p1, ImU32 c)
{
    const float w = p1.x - p0.x, h = p1.y - p0.y;
    auto at = [&](float fx, float fy) {
        return ImVec2(p0.x + w * fx, p0.y + h * fy);
    };

    switch (tool) {
    case Tool::Select: /* the arrow */
        d->AddTriangleFilled(at(0.28f, 0.15f), at(0.28f, 0.82f), at(0.78f, 0.58f), c);
        d->AddLine(at(0.5f, 0.6f), at(0.68f, 0.88f), c, 3);
        break;
    case Tool::Region: /* the dashed rectangle */
        for (int i = 0; i < 4; i++) {
            const float a = 0.2f + 0.15f * (float)i * 1.0f, e = a + 0.09f;

            d->AddLine(at(a, 0.2f), at(e, 0.2f), c, 2);
            d->AddLine(at(a, 0.8f), at(e, 0.8f), c, 2);
            d->AddLine(at(0.2f, a), at(0.2f, e), c, 2);
            d->AddLine(at(0.8f, a), at(0.8f, e), c, 2);
        }
        break;
    case Tool::Wand: /* a stick with sparkles */
        d->AddLine(at(0.2f, 0.85f), at(0.65f, 0.4f), c, 4);
        d->AddLine(at(0.78f, 0.12f), at(0.78f, 0.34f), c, 2);
        d->AddLine(at(0.67f, 0.23f), at(0.89f, 0.23f), c, 2);
        d->AddCircleFilled(at(0.5f, 0.2f), 2, c);
        d->AddCircleFilled(at(0.85f, 0.55f), 2, c);
        break;
    case Tool::Pencil:
        d->AddLine(at(0.75f, 0.2f), at(0.3f, 0.65f), c, 4);
        d->AddTriangleFilled(at(0.3f, 0.65f), at(0.2f, 0.85f), at(0.4f, 0.75f), c);
        break;
    case Tool::Rect:
        d->AddRectFilled(at(0.2f, 0.28f), at(0.8f, 0.72f), c);
        break;
    case Tool::Fill: /* a bucket and a drop */
        d->AddQuadFilled(at(0.2f, 0.4f), at(0.55f, 0.2f), at(0.8f, 0.5f), at(0.45f, 0.75f), c);
        d->AddCircleFilled(at(0.82f, 0.74f), w * 0.09f, c);
        break;
    case Tool::Pick: /* the eyedropper */
        d->AddLine(at(0.7f, 0.3f), at(0.3f, 0.7f), c, 4);
        d->AddCircleFilled(at(0.76f, 0.24f), w * 0.1f, c);
        d->AddTriangleFilled(at(0.3f, 0.7f), at(0.2f, 0.85f), at(0.15f, 0.8f), c);
        break;
    case Tool::Area: /* a box with a plus */
        d->AddRect(at(0.18f, 0.3f), at(0.72f, 0.78f), c, 0.f, 0, 2.f);
        d->AddLine(at(0.78f, 0.1f), at(0.78f, 0.4f), c, 3);
        d->AddLine(at(0.63f, 0.25f), at(0.93f, 0.25f), c, 3);
        break;
    case Tool::Item: /* a crate */
        draw_crate(d, p0, p1, c);
        break;
    }
}

} // namespace

void ToolIcons::load(SDL_Renderer *r, const std::string &dir)
{
    static const char *const NAMES[TOOLS + WORKSPACES] = {
            "select",  "region", "pencil",  "rect",  "fill",    "pick",  "item",       "wand",    "area",
            "terrain", "move",   "flags",   "zones", "areas",   "items", "pentagrams", "portals", "spawners",
            "loot",    "poles",  "shrines", "npcs",  "recipes", "art",   "players"};

    folder = dir;
    for (int i = 0; i < TOOLS + WORKSPACES; i++) {
        SDL_Surface *s = SDL_LoadPNG((dir + "/" + NAMES[i] + ".png").c_str());

        if (texture[i]) {
            SDL_DestroyTexture(texture[i]);
            texture[i] = nullptr;
        }
        if (s) {
            texture[i] = SDL_CreateTextureFromSurface(r, s);
            SDL_DestroySurface(s);
        }
    }
}

ToolIcons::~ToolIcons()
{
    for (SDL_Texture *t : texture) {
        if (t) {
            SDL_DestroyTexture(t);
        }
    }
}

void tool_icons(Editor &ed, const ToolIcons &icons, Workspace ws, bool tiles_only_off)
{
    struct Entry {
        Tool tool;
        int icon; /* the picture's index in ToolIcons */
        const char *name;
        const char *key;
    };
    static const Entry tools[] = {
            {Tool::Select, 0, "Select: click a tile, an item or an NPC (Shift adds, Ctrl removes)", "V"},
            {Tool::Region, 1, "Region Select: drag a rectangle (Shift adds, Ctrl removes)", "X"},
            {Tool::Pencil, 2, "Draw", "B"},
            {Tool::Rect, 3, "Rect Fill: drag a rectangle", "R"},
            {Tool::Fill, 4, "Flood: the connected tiles that look the same", "F"},
            {Tool::Pick, 5, "Eyedropper: take the tile's sprite into the brush", "I"},
            {Tool::Item, 6, "Place one of a kind", "M"},
            {Tool::Wand, 7, "Select the connected tiles that hold what the clicked one holds (see the layers below)",
             "W"},
            {Tool::Area, 8, "Drag a rectangle to make a new named area", "A"}};
    const WorkspaceInfo &info = workspace_info(ws);
    const float size = 36;
    int drawn = 0;

    for (int n = 0; n < info.tool_count; n++) {
        const Entry *e = nullptr;

        for (const Entry &t : tools) {
            if (t.tool == info.tools[(size_t)n]) {
                e = &t;
            }
        }
        if (!e) {
            continue;
        }
        const bool active = ed.brush.tool == e->tool;
        /* what paints or picks tiles has nothing to do on the Items and NPCs layers */
        const bool off = tiles_only_off && (e->tool == Tool::Pencil || e->tool == Tool::Rect || e->tool == Tool::Fill ||
                                            e->tool == Tool::Pick || e->tool == Tool::Wand);

        if (drawn++ &&
            ImGui::GetItemRectMax().x + 4 + size <= ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x) {
            ImGui::SameLine(0, 4); /* a narrow panel wraps the row */
        }
        ImGui::PushID(n);
        ImGui::BeginDisabled(off);
        if (ImGui::InvisibleButton("##tool", ImVec2(size, size)) && !off) {
            ed.brush.tool = e->tool;
        }
        ImGui::EndDisabled();
        const ImVec2 p0 = ImGui::GetItemRectMin(), p1 = ImGui::GetItemRectMax();
        ImDrawList *d = ImGui::GetWindowDrawList();
        const ImU32 ink = icon_button_frame(active, off);

        if (icons.texture[e->icon]) { /* a picture from the icons folder, tinted like the drawn ones */
            d->AddImage((ImTextureID)(uintptr_t)icons.texture[e->icon], ImVec2(p0.x + 4, p0.y + 4),
                        ImVec2(p1.x - 4, p1.y - 4), ImVec2(0, 0), ImVec2(1, 1), ink);
        } else {
            draw_icon(d, e->tool, p0, p1, ink);
        }
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
            if (off) {
                ImGui::SetTooltip("%s: not for items and NPCs", e->name);
            } else {
                ImGui::SetTooltip("%s (%s)", e->name, e->key);
            }
        }
        ImGui::PopID();
    }
}

std::string area_list(Editor &ed, MapData &map, AreaUi &ui, int centre_x, int centre_y)
{
    std::string said;

    if (ui.selected >= (int)map.areas.size()) {
        ui.selected = -1;
    }
    if (ImGui::Button("New area here")) {
        const int cx = std::clamp(centre_x, 5, MAP_SIZE - 6), cy = std::clamp(centre_y, 5, MAP_SIZE - 6);
        const int made = ed.add_area({cx - 5, cy - 5, cx + 5, cy + 5, "New area", 0}, said);

        if (made >= 0) {
            ui.selected = made;
            ui.centre = true;
        }
    }
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##areafind", "search the areas", ui.find, sizeof(ui.find));
    ImGui::BeginChild("##arealist");
    for (int i = 0; i < (int)map.areas.size(); i++) {
        const std::string &name = map.areas[(size_t)i].name;

        if (ui.find[0] && !has_text(name, lower_text(ui.find))) {
            continue;
        }
        char label[128];

        snprintf(label, sizeof(label), "%s##%d", name.c_str(), i);
        if (ImGui::Selectable(label, i == ui.selected)) {
            ui.selected = i;
            ui.centre = true;
        }
    }
    ImGui::EndChild();
    return said;
}

std::string area_panel(Editor &ed, MapData &map, AreaUi &ui)
{
    std::string said;

    if (ui.selected >= (int)map.areas.size()) {
        ui.selected = -1;
    }
    if (ui.selected < 0) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextWrapped("Click an area's name on the map, or choose one from the list.");
        ImGui::PopStyleColor();
        return said;
    }
    const Area &now = map.areas[(size_t)ui.selected];

    if (ui.form_for != ui.selected || (!ui.dragging && !(ui.base == now))) { /* the form follows the area */
        ui.form = now;
        ui.base = now;
        ui.form_for = ui.selected;
    }
    char name[96];

    ImGui::TextDisabled("Name");
    snprintf(name, sizeof(name), "%s", ui.form.name.c_str());
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputText("##areaname", name, sizeof(name))) {
        ui.form.name = name;
    }
    ImGui::TextDisabled("Told as");
    static const char *const HOWS[AREA_HOWS] = {"in", "in the", "on", "at"};

    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##how", HOWS[std::clamp(ui.form.flag, 0, AREA_HOWS - 1)])) {
        for (int i = 0; i < AREA_HOWS; i++) {
            if (ImGui::Selectable(HOWS[i], i == ui.form.flag)) {
                ui.form.flag = i;
            }
        }
        ImGui::EndCombo();
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("how a character is told where it is: \"in Aston\", \"in the Temple\", \"on Temple Street\"");
    }
    ImGui::TextDisabled("Corners");
    if (begin_list("##corners", {{"", 40}, {"x", 0}, {"y", 0}}, false)) {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("from");
        box_cell();
        ImGui::InputInt("##ax1", &ui.form.x1, 0);
        box_cell();
        ImGui::InputInt("##ay1", &ui.form.y1, 0);
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("to");
        box_cell();
        ImGui::InputInt("##ax2", &ui.form.x2, 0);
        box_cell();
        ImGui::InputInt("##ay2", &ui.form.y2, 0);
        end_list();
    }
    const bool edited = !(ui.form == ui.base);

    ImGui::BeginDisabled(!edited);
    if (ImGui::Button("Apply")) {
        std::string err;

        if (ed.edit_area(ui.selected, ui.form, err)) {
            ui.base = ui.form = map.areas[(size_t)ui.selected];
        } else {
            said = err;
        }
    }
    same_line_if_fits("Revert");
    if (ImGui::Button("Revert")) {
        ui.form = ui.base;
    }
    ImGui::EndDisabled();
    same_line_if_fits("Delete");
    if (ImGui::Button("Delete")) {
        ed.delete_area(ui.selected);
        ui.selected = -1;
    }
    if (edited) {
        ImGui::SameLine();
        ImGui::TextColored(NOTE, "not applied");
    }
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("Drag the eight handles on the map to change the corners.");
    ImGui::PopStyleColor();
    return said;
}

void select_options(SelectUi &ui, bool layers)
{
    if (layers) {
        /* five layers, any of them together; background, foreground and decoration are the parts of a tile */
        bool floor = ui.mask.tiles && (ui.mask.parts & PART_FLOOR),
             object = ui.mask.tiles && (ui.mask.parts & PART_FSPRITE),
             decor = ui.mask.tiles && (ui.mask.parts & PART_DECOR);

        ImGui::TextDisabled("selects");
        ImGui::SameLine();
        const bool a = ImGui::Checkbox("Background##sel", &floor);

        ImGui::SameLine();
        const bool b = ImGui::Checkbox("Foreground##sel", &object);

        ImGui::TextDisabled("        ");
        ImGui::SameLine();
        const bool c = ImGui::Checkbox("Decoration##sel", &decor);

        if (a || b || c) {
            ui.mask.tiles = floor || object || decor;
            ui.mask.parts = (floor ? PART_FLOOR : 0u) | (object ? PART_FSPRITE : 0u) | (decor ? PART_DECOR : 0u);
            if (!ui.mask.tiles) {
                ui.mask.parts = PART_FLOOR;
            }
        }
        ImGui::TextDisabled("        ");
        ImGui::SameLine();
        ImGui::Checkbox("Items##sel", &ui.mask.items);
        ImGui::SameLine();
        ImGui::Checkbox("NPCs##sel", &ui.mask.npcs);
    }
    ImGui::SetNextItemWidth(-1);
    std::string title = "any tile";

    ImGui::TextDisabled("%s", layers ? "keep only tiles with" : "select only tiles with");

    if (ui.mask.flags) {
        title = "only tiles with:";
        for (const FlagInfo &f : map_flag_table()) {
            if (ui.mask.flags >> f.bit & 1) {
                title += std::string(" ") + f.name;
            }
        }
    }
    if (ImGui::BeginCombo("##selflags", title.c_str())) {
        if (ImGui::Selectable("any tile", ui.mask.flags == 0)) {
            ui.mask.flags = 0;
        }
        for (const FlagInfo &f : map_flag_table()) {
            bool on = ui.mask.flags >> f.bit & 1;

            if (ImGui::Checkbox(f.name, &on)) {
                ui.mask.flags = on ? ui.mask.flags | (1u << f.bit) : ui.mask.flags & ~(1u << f.bit);
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("%s", f.meaning);
            }
        }
        ImGui::EndCombo();
    }
    ImGui::TextDisabled("Shift adds, Ctrl removes");
}

std::string selection_panel(Editor &ed, MapData &map, SelectUi &ui, Workspace ws)
{
    std::string said;
    const Selection &sel = ui.sel;

    if (sel.empty()) {
        return said;
    }
    ImGui::Text("Selected: %zu tiles, %zu items, %zu NPCs", sel.tiles.size(), sel.items.size(), sel.npcs.size());
    if (ImGui::SmallButton("Deselect")) {
        ui.sel.clear();
        return said;
    }
    /* each workspace edits only its own kind of work: flags in Flags, ground and walls in World, zones in Zones */
    if (!sel.tiles.empty() && ws == Workspace::Flags) {
        ImGui::Separator();
        ImGui::TextUnformatted("Flags of the selected tiles (click: set for all, or clear when all have it)");
        for (const FlagInfo &f : map_flag_table()) {
            size_t have = 0;

            for (int i : sel.tiles) {
                have += map.tiles[(size_t)i].flags >> f.bit & 1;
            }
            const bool all = have == sel.tiles.size(), none = have == 0;
            bool on = all;

            ImGui::PushItemFlag(ImGuiItemFlags_MixedValue, !all && !none);
            if (ImGui::Checkbox(f.name, &on)) {
                ed.edit_flags(sel, 1u << f.bit, all ? FlagAction::Clear : FlagAction::Set);
            }
            ImGui::PopItemFlag();
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("%s: %zu of %zu tiles", f.meaning, have, sel.tiles.size());
            }
        }
    }
    if (!sel.tiles.empty() && ws == Workspace::Terrain) {
        const bool floor = ed.brush.layer == Layer::Floor, decor = ed.brush.layer == Layer::Decor;

        ImGui::Separator();
        if (!decor && ImGui::Button(floor ? "Fill with the brush background" : "Fill with the brush foreground")) {
            ed.set_layer(sel, ed.brush.layer, std::clamp(ed.brush.sprite, 0, 65535));
        }
        if (!decor) {
            ImGui::SameLine();
        }
        if (ImGui::Button(floor ? "Clear the background" : decor ? "Clear the decoration" : "Clear the foreground")) {
            ed.set_layer(sel, ed.brush.layer, 0);
        }
    }
    if (!sel.tiles.empty() && ws == Workspace::Zones) {
        ImGui::Separator();
        ImGui::SetNextItemWidth(90);
        ImGui::InputInt("##szone", &ui.zone, 0);
        same_line_if_fits("Set zone");
        if (ImGui::Button("Set zone")) {
            ed.set_layer(sel, Layer::Zone, std::clamp(ui.zone, 0, 65535));
        }
        same_line_if_fits("Remove the zone");
        if (ImGui::Button("Remove the zone")) {
            ed.set_layer(sel, Layer::Zone, 0);
        }
    }
    const bool objects = ws == Workspace::Items || ws == Workspace::Npcs;

    if (objects && (!sel.items.empty() || !sel.npcs.empty())) {
        ImGui::Separator();
    }
    if (objects && !sel.items.empty() && ImGui::Button("Delete the items")) {
        said = "deleted " + std::to_string(ed.delete_selected_items(sel)) + " items";
        ui.sel.items.clear();
    }
    if (objects && !sel.npcs.empty() && ImGui::Button("Take the NPCs off the map")) {
        said = "took " + std::to_string(ed.take_off_selected_npcs(sel)) + " NPCs off the map";
    }
    return said;
}
