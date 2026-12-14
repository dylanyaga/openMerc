/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/panels.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include "imgui.h"
#include "view/map_view.h"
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

const char *flag_label(int bit, char *buf, size_t n)
{
    for (const FlagInfo &f : map_flag_table()) {
        if (f.bit == bit) {
            snprintf(buf, n, "%d  %s", bit, f.name);
            return buf;
        }
    }
    snprintf(buf, n, "%d  (unnamed)", bit);
    return buf;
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
    ImGui::Text("floor sprite   %d", t.sprite);
    ImGui::Text("object sprite  %d", t.fsprite);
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
    const int shown[2] = {t.sprite, t.fsprite};

    for (int nr : shown) {
        const Sprite *s = store.get(nr);

        if (s) {
            thumbnail(s, 64);
            ImGui::SameLine();
        }
    }
    ImGui::NewLine();
}

bool tool_panel(Editor &ed, const MapData &map, SpriteStore &store, PanelState &state)
{
    Brush &b = ed.brush;
    bool save = false;
    ImGui::TextUnformatted("Paint");
    ImGui::RadioButton("Flags", (int *)&b.layer, (int)Layer::Flags);
    ImGui::SameLine();
    ImGui::RadioButton("Floor", (int *)&b.layer, (int)Layer::Floor);
    ImGui::SameLine();
    ImGui::RadioButton("Object", (int *)&b.layer, (int)Layer::Object);
    ImGui::SameLine();
    ImGui::RadioButton("Zone", (int *)&b.layer, (int)Layer::Zone);

    switch (b.layer) {
    case Layer::Flags: {
        char buf[64];

        ImGui::SetNextItemWidth(-1);
        if (ImGui::BeginCombo("##flag", flag_label(b.flag_bit, buf, sizeof(buf)))) {
            for (int bit = 0; bit < 32; bit++) {
                if (ImGui::Selectable(flag_label(bit, buf, sizeof(buf)), b.flag_bit == bit)) {
                    b.flag_bit = bit;
                }
            }
            ImGui::EndCombo();
        }
        int on = b.flag_on ? 1 : 0;

        ImGui::RadioButton("Set the flag", &on, 1);
        ImGui::SameLine();
        ImGui::RadioButton("Clear it", &on, 0);
        b.flag_on = on == 1;
        for (const FlagInfo &f : map_flag_table()) {
            if (f.bit == b.flag_bit) {
                ImGui::TextDisabled("%s", f.meaning);
            }
        }
        break;
    }
    case Layer::Floor:
    case Layer::Object: {
        const Sprite *s = store.get(b.sprite);

        if (s) {
            thumbnail(s, 64);
            ImGui::SameLine();
        }
        ImGui::BeginGroup();
        ImGui::SetNextItemWidth(110);
        ImGui::InputInt("##sprite", &b.sprite, 1, 10);
        b.sprite = std::clamp(b.sprite, 0, 65535);
        if (ImGui::Button("Browse sprites...")) {
            state.palette_jump = b.layer == Layer::Floor ? 2 : 3;
        }
        if (b.layer == Layer::Object) {
            ImGui::TextDisabled("0 removes the object");
        } else {
            ImGui::Checkbox("Variants", &b.variants);
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Grass, street, parquet, stone, jungle... put down one of their look-alikes,\nas the "
                                  "game's build mode does");
            }
        }
        ImGui::EndGroup();
        break;
    }
    case Layer::Zone: {
        char buf[96];
        auto z = map.zones.find(b.zone);

        snprintf(buf, sizeof(buf), "%d  %s", b.zone,
                 b.zone == 0            ? "(none)"
                 : z != map.zones.end() ? z->second.name.c_str()
                                        : "");
        ImGui::SetNextItemWidth(-1);
        if (ImGui::BeginCombo("##zone", buf)) {
            if (ImGui::Selectable("0  (none)", b.zone == 0)) {
                b.zone = 0;
            }
            for (const auto &kv : map.zones) {
                snprintf(buf, sizeof(buf), "%d  %s", kv.first, kv.second.name.c_str());
                if (ImGui::Selectable(buf, b.zone == kv.first)) {
                    b.zone = kv.first;
                }
            }
            ImGui::EndCombo();
        }
        break;
    }
    }
    if (b.tool == Tool::Pencil) {
        ImGui::SetNextItemWidth(-1);
        ImGui::SliderInt("##size", &b.size, 1, 9, "brush %d");
    }
    if (b.tool == Tool::Item) {
        ImGui::SetNextItemWidth(-1);
        ImGui::InputInt("##level", &ed.pentagram_level, 1, 10);
        ed.pentagram_level = std::clamp(ed.pentagram_level, 1, 255);
        ImGui::TextDisabled("level of a new pentagram");
    }
    ImGui::Separator();
    ImGui::BeginDisabled(!ed.can_undo());
    if (ImGui::Button("Undo")) {
        ed.undo();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!ed.can_redo());
    if (ImGui::Button("Redo")) {
        ed.redo();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!ed.dirty());
    if (ImGui::Button("Save")) {
        save = true;
    }
    ImGui::EndDisabled();
    if (ed.dirty()) {
        ImGui::TextColored(ImVec4(1, 0.8f, 0.3f, 1), "%d chunk, %d item and %d NPC files changed", ed.dirty_chunks(),
                           ed.dirty_item_files(), ed.dirty_npc_files());
    } else {
        ImGui::TextDisabled("no unsaved changes");
    }
    return save;
}

namespace {

/* the sprites as a grid of pictures; a click takes one into the brush for the layer */
void sprite_grid(Editor &ed, SpriteStore &store, const std::vector<int> &list, Layer layer)
{
    Brush &b = ed.brush;
    const float cell = 56;
    const int columns = std::max(1, (int)(ImGui::GetContentRegionAvail().x / (cell + ImGui::GetStyle().ItemSpacing.x)));
    const int rows = ((int)list.size() + columns - 1) / columns;
    ImGuiListClipper clip;

    ImGui::Text("brush sprite %d", b.sprite);
    ImGui::BeginChild("##grid");
    clip.Begin(rows, cell + ImGui::GetStyle().ItemSpacing.y);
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
                const bool current = nr == b.sprite && b.layer == layer;

                if (current) {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.8f, 0.6f, 0.1f, 1));
                }
                bool hit;

                if (s) {
                    const float k = std::min({(cell - 8) / (float)s->w, (cell - 8) / (float)s->h, 2.f});

                    hit = ImGui::ImageButton("##s", texture_id(s), ImVec2((float)s->w * k, (float)s->h * k));
                } else {
                    hit = ImGui::Button("?", ImVec2(cell, cell));
                }
                if (current) {
                    ImGui::PopStyleColor();
                }
                if (hit) {
                    b.sprite = nr;
                    b.layer = layer;
                    if (b.tool != Tool::Pencil && b.tool != Tool::Rect && b.tool != Tool::Fill) {
                        b.tool = Tool::Pencil;
                    }
                }
                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("%d%s", nr, s ? "" : " (no picture)");
                }
                ImGui::PopID();
            }
        }
    }
    ImGui::EndChild();
}

} // namespace

int palette(Editor &ed, MapData &map, SpriteStore &store, PanelState &state, ItemUi &items, NpcUi &npcs,
            uint32_t &show_mask)
{
    static const char *const TABS[6] = {"All", "Floors", "Walls", "Items", "NPCs", "Flags"};
    int picked_npc = -1;

    if (!ImGui::BeginTabBar("##palette")) {
        return picked_npc;
    }
    for (int i = 0; i < 6; i++) {
        if (ImGui::BeginTabItem(TABS[i], nullptr, state.palette_jump == i + 1 ? ImGuiTabItemFlags_SetSelected : 0)) {
            state.palette_tab = i;
            switch (i) {
            case 0:
                sprite_grid(ed, store, state.all, ed.brush.layer == Layer::Object ? Layer::Object : Layer::Floor);
                break;
            case 1:
            case 2: {
                std::vector<int> numbers;

                for (const SpriteUse &u : i == 1 ? state.floors : state.objects) {
                    numbers.push_back(u.sprite);
                }
                sprite_grid(ed, store, numbers, i == 1 ? Layer::Floor : Layer::Object);
                break;
            }
            case 3:
                template_list(map, items);
                if (items.armed >= 0) {
                    ed.brush.tool = Tool::Item;
                }
                break;
            case 4:
                picked_npc = npc_list(map, npcs);
                break;
            case 5:
                ImGui::TextDisabled("click a flag to paint it; the box shows it on the map");
                for (const FlagInfo &f : map_flag_table()) {
                    bool on = show_mask >> f.bit & 1;
                    const bool painting = ed.brush.layer == Layer::Flags && ed.brush.flag_bit == f.bit;

                    ImGui::PushID(f.bit);
                    if (ImGui::Checkbox("##show", &on)) {
                        show_mask = on ? show_mask | (1u << f.bit) : show_mask & ~(1u << f.bit);
                    }
                    ImGui::SameLine();
                    ImGui::ColorButton("##c", ImVec4(f.r / 255.f, f.g / 255.f, f.b / 255.f, 1),
                                       ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoPicker, ImVec2(14, 14));
                    ImGui::SameLine();
                    if (ImGui::Selectable(f.name, painting)) {
                        ed.brush.layer = Layer::Flags;
                        ed.brush.flag_bit = f.bit;
                        if (ed.brush.tool != Tool::Pencil && ed.brush.tool != Tool::Rect &&
                            ed.brush.tool != Tool::Fill) {
                            ed.brush.tool = Tool::Pencil;
                        }
                    }
                    if (ImGui::IsItemHovered()) {
                        ImGui::SetTooltip("%s", f.meaning);
                    }
                    ImGui::PopID();
                }
                break;
            }
            ImGui::EndTabItem();
        }
    }
    ImGui::EndTabBar();
    state.palette_jump = 0;
    return picked_npc;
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
    case Tool::Item: /* a crate */
        d->AddRect(at(0.22f, 0.25f), at(0.78f, 0.78f), c, 0.f, 0, 2.f);
        d->AddLine(at(0.22f, 0.45f), at(0.78f, 0.45f), c, 2);
        d->AddLine(at(0.5f, 0.45f), at(0.5f, 0.78f), c, 2);
        break;
    }
}

} // namespace

void ToolIcons::load(SDL_Renderer *r, const std::string &dir)
{
    static const char *const NAMES[8] = {"select", "region", "pencil", "rect", "fill", "pick", "item", "wand"};

    for (int i = 0; i < 8; i++) {
        SDL_Surface *s = SDL_LoadPNG((dir + "/" + NAMES[i] + ".png").c_str());

        if (s) {
            texture[i] = SDL_CreateTextureFromSurface(r, s);
            SDL_DestroySurface(s);
        }
    }
}

void tool_icons(Editor &ed, const ToolIcons &icons)
{
    const struct {
        Tool tool;
        const char *name;
        const char *key;
    } tools[] = {{Tool::Select, "Select: click a tile, an item or an NPC; drag items and NPCs to move them", "V"},
                 {Tool::Region, "Select a rectangle: cut, copy, paste, move (Ctrl+X, C, V, drag inside)", "X"},
                 {Tool::Pencil, "Pencil", "B"},
                 {Tool::Rect, "Rectangle fill", "R"},
                 {Tool::Fill, "Flood fill", "F"},
                 {Tool::Pick, "Pick the tile's value into the brush", "I"},
                 {Tool::Item, "Place items from the templates", "M"},
                 {Tool::Wand, "Select the connected tiles that hold what the clicked one holds (see the layers below)",
                  "W"}};
    const float size = 36;

    for (size_t i = 0; i < sizeof(tools) / sizeof(tools[0]); i++) {
        const bool active = ed.brush.tool == tools[i].tool;

        ImGui::PushID((int)i);
        if (ImGui::InvisibleButton("##tool", ImVec2(size, size))) {
            ed.brush.tool = tools[i].tool;
        }
        const ImVec2 p0 = ImGui::GetItemRectMin(), p1 = ImGui::GetItemRectMax();
        ImDrawList *d = ImGui::GetWindowDrawList();
        const bool hot = ImGui::IsItemHovered();

        d->AddRectFilled(p0, p1,
                         active ? IM_COL32(150, 110, 20, 255)
                         : hot  ? IM_COL32(60, 60, 80, 255)
                                : IM_COL32(35, 35, 48, 255));
        d->AddRect(p0, p1, active ? IM_COL32(255, 210, 90, 255) : IM_COL32(90, 90, 110, 255));
        const ImU32 ink = active ? IM_COL32(255, 240, 200, 255) : IM_COL32(210, 210, 225, 255);

        if (icons.texture[i]) { /* a picture from the icons folder, tinted like the drawn ones */
            d->AddImage((ImTextureID)(uintptr_t)icons.texture[i], ImVec2(p0.x + 4, p0.y + 4),
                        ImVec2(p1.x - 4, p1.y - 4), ImVec2(0, 0), ImVec2(1, 1), ink);
        } else {
            draw_icon(d, tools[i].tool, p0, p1, ink);
        }
        if (hot) {
            ImGui::SetTooltip("%s (%s)", tools[i].name, tools[i].key);
        }
        ImGui::PopID();
        if (i + 1 < sizeof(tools) / sizeof(tools[0])) {
            ImGui::SameLine(0, 4);
        }
    }
}

std::string area_panel(Editor &ed, MapData &map, AreaUi &ui, int centre_x, int centre_y)
{
    std::string said;

    if (ui.selected >= (int)map.areas.size()) {
        ui.selected = -1;
    }
    if (ImGui::SmallButton("New area here")) {
        const int cx = std::clamp(centre_x, 5, MAP_SIZE - 6), cy = std::clamp(centre_y, 5, MAP_SIZE - 6);
        const int made = ed.add_area({cx - 5, cy - 5, cx + 5, cy + 5, "New area", 0}, said);

        if (made >= 0) {
            ui.selected = made;
        }
    }
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##areas",
                          ui.selected >= 0 ? map.areas[(size_t)ui.selected].name.c_str() : "choose an area...")) {
        for (int i = 0; i < (int)map.areas.size(); i++) {
            char label[128];

            snprintf(label, sizeof(label), "%s##%d", map.areas[(size_t)i].name.c_str(), i);
            if (ImGui::Selectable(label, i == ui.selected)) {
                ui.selected = i;
            }
        }
        ImGui::EndCombo();
    }
    if (ui.selected < 0) {
        ImGui::TextDisabled("Click an area's name on the map (Select tool, names on), or choose one.");
        return said;
    }
    const Area &now = map.areas[(size_t)ui.selected];

    if (ui.form_for != ui.selected || (!ui.dragging && !(ui.base == now))) { /* the form follows the area */
        ui.form = now;
        ui.base = now;
        ui.form_for = ui.selected;
    }
    char name[96];

    snprintf(name, sizeof(name), "%s", ui.form.name.c_str());
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputText("##areaname", name, sizeof(name))) {
        ui.form.name = name;
    }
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
    ImGui::SetNextItemWidth(60);
    ImGui::InputInt("##ax1", &ui.form.x1, 0);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(60);
    ImGui::InputInt("##ay1", &ui.form.y1, 0);
    ImGui::SameLine();
    ImGui::TextUnformatted("from");
    ImGui::SetNextItemWidth(60);
    ImGui::InputInt("##ax2", &ui.form.x2, 0);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(60);
    ImGui::InputInt("##ay2", &ui.form.y2, 0);
    ImGui::SameLine();
    ImGui::TextUnformatted("to");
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
    ImGui::SameLine();
    if (ImGui::Button("Revert")) {
        ui.form = ui.base;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Delete")) {
        ed.delete_area(ui.selected);
        ui.selected = -1;
    }
    if (edited) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1, 0.8f, 0.3f, 1), "not applied");
    }
    ImGui::TextDisabled("Drag the eight handles on the map to change the corners.");
    return said;
}

void select_options(SelectUi &ui)
{
    ImGui::TextDisabled("selects");
    ImGui::SameLine();
    ImGui::Checkbox("Tiles", &ui.mask.tiles);
    ImGui::SameLine();
    ImGui::Checkbox("Items", &ui.mask.items);
    ImGui::SameLine();
    ImGui::Checkbox("NPCs", &ui.mask.npcs);
    ImGui::SetNextItemWidth(-1);
    std::string title = "any tile";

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
    ImGui::TextDisabled("Shift adds, Ctrl toggles");
}

std::string selection_panel(Editor &ed, MapData &map, SelectUi &ui)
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
    if (!sel.tiles.empty()) {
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
        ImGui::Separator();
        static int floor = 0, object = 0, zone = 0;

        ImGui::SetNextItemWidth(90);
        ImGui::InputInt("##sfloor", &floor, 0);
        ImGui::SameLine();
        if (ImGui::Button("Set floor")) {
            ed.set_layer(sel, Layer::Floor, std::clamp(floor, 0, 65535));
        }
        ImGui::SetNextItemWidth(90);
        ImGui::InputInt("##sobj", &object, 0);
        ImGui::SameLine();
        if (ImGui::Button("Set object")) {
            ed.set_layer(sel, Layer::Object, std::clamp(object, 0, 65535));
        }
        ImGui::SetNextItemWidth(90);
        ImGui::InputInt("##szone", &zone, 0);
        ImGui::SameLine();
        if (ImGui::Button("Set zone")) {
            ed.set_layer(sel, Layer::Zone, std::clamp(zone, 0, 65535));
        }
    }
    if (!sel.items.empty() || !sel.npcs.empty()) {
        ImGui::Separator();
    }
    if (!sel.items.empty() && ImGui::Button("Delete the items")) {
        said = "deleted " + std::to_string(ed.delete_selected_items(sel)) + " items";
        ui.sel.items.clear();
    }
    if (!sel.npcs.empty() && ImGui::Button("Take the NPCs off the map")) {
        said = "took " + std::to_string(ed.take_off_selected_npcs(sel)) + " NPCs off the map";
    }
    return said;
}

void show_panel(ViewOptions &o, PanelState &state)
{
    ImGui::Checkbox("Floors", &o.show_floors);
    ImGui::SameLine(110);
    ImGui::Checkbox("Walls and objects", &o.show_objects);
    ImGui::Checkbox("Items", &o.show_items);
    ImGui::SameLine(110);
    ImGui::Checkbox("NPCs (C)", &o.show_npcs);
    ImGui::Separator();
    ImGui::Checkbox("Hide walls (H)", &o.hide_walls);
    ImGui::Checkbox("Transparent walls (T)", &o.transparent_walls);
    ImGui::Checkbox("Light (O)", &o.light_radius);
    ImGui::Checkbox("Grid (G, zoom 1 and up)", &o.grid);
    ImGui::Checkbox("Area names (N)", &o.area_names);
    ImGui::Checkbox("Zones", &o.zone_overlay);
    if (ImGui::Button("Flag tints (L)")) {
        state.palette_jump = 6;
    }
}
