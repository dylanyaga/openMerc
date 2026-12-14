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
        ImGui::Text("zone           %d %s", t.zone, zone != map.zones.end() ? zone->second.c_str() : "");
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
    const struct {
        Tool tool;
        const char *name;
        const char *key;
    } tools[] = {{Tool::Select, "Select", "V"}, {Tool::Pencil, "Pencil", "B"}, {Tool::Rect, "Rectangle", "R"},
                 {Tool::Fill, "Fill", "F"},     {Tool::Pick, "Pick", "I"},     {Tool::Item, "Items", "M"}};

    for (const auto &t : tools) {
        char label[32];

        snprintf(label, sizeof(label), "%s (%s)", t.name, t.key);
        if (ImGui::RadioButton(label, b.tool == t.tool)) {
            b.tool = t.tool;
        }
    }
    ImGui::Separator();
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
            state.picker_open = true;
            state.picker_tab = b.layer == Layer::Floor ? 0 : 1;
            state.picker_jump = true;
        }
        if (b.layer == Layer::Object) {
            ImGui::TextDisabled("0 removes the object");
        }
        ImGui::EndGroup();
        break;
    }
    case Layer::Zone: {
        char buf[96];
        auto z = map.zones.find(b.zone);

        snprintf(buf, sizeof(buf), "%d  %s", b.zone,
                 b.zone == 0            ? "(none)"
                 : z != map.zones.end() ? z->second.c_str()
                                        : "");
        ImGui::SetNextItemWidth(-1);
        if (ImGui::BeginCombo("##zone", buf)) {
            if (ImGui::Selectable("0  (none)", b.zone == 0)) {
                b.zone = 0;
            }
            for (const auto &kv : map.zones) {
                snprintf(buf, sizeof(buf), "%d  %s", kv.first, kv.second.c_str());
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
        ImGui::TextColored(ImVec4(1, 0.8f, 0.3f, 1), "%d chunk and %d item files changed", ed.dirty_chunks(),
                           ed.dirty_item_files());
    } else {
        ImGui::TextDisabled("no unsaved changes");
    }
    return save;
}

void sprite_picker(Editor &ed, SpriteStore &store, PanelState &state)
{
    if (!state.picker_open) {
        return;
    }
    ImGui::SetNextWindowPos(ImVec2(290, 40), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(520, 560), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Sprites", &state.picker_open)) {
        ImGui::End();
        return;
    }
    static const char *const TABS[3] = {"Floors on the map", "Objects on the map", "All sprites"};

    if (ImGui::BeginTabBar("##tabs")) {
        for (int i = 0; i < 3; i++) {
            if (ImGui::BeginTabItem(TABS[i], nullptr,
                                    state.picker_jump && state.picker_tab == i ? ImGuiTabItemFlags_SetSelected : 0)) {
                state.picker_tab = i;
                ImGui::EndTabItem();
            }
        }
        ImGui::EndTabBar();
        state.picker_jump = false;
    }
    std::vector<int> numbers;
    const std::vector<int> *list = &state.all;

    if (state.picker_tab != 2) {
        for (const SpriteUse &u : state.picker_tab == 0 ? state.floors : state.objects) {
            numbers.push_back(u.sprite);
        }
        list = &numbers;
    }
    ImGui::Text("selected %d", ed.brush.sprite);
    const float cell = 60;
    const int columns = std::max(1, (int)(ImGui::GetContentRegionAvail().x / (cell + ImGui::GetStyle().ItemSpacing.x)));
    const int rows = ((int)list->size() + columns - 1) / columns;
    ImGuiListClipper clip;

    ImGui::BeginChild("##grid");
    clip.Begin(rows, cell + ImGui::GetStyle().ItemSpacing.y);
    while (clip.Step()) {
        for (int row = clip.DisplayStart; row < clip.DisplayEnd; row++) {
            for (int col = 0; col < columns; col++) {
                const int i = row * columns + col;

                if (i >= (int)list->size()) {
                    break;
                }
                const int nr = (*list)[(size_t)i];
                const Sprite *s = store.get(nr);

                if (col) {
                    ImGui::SameLine();
                }
                ImGui::PushID(nr);
                if (nr == ed.brush.sprite) {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.8f, 0.6f, 0.1f, 1));
                }
                bool hit;

                if (s) {
                    const float k = std::min({(cell - 8) / (float)s->w, (cell - 8) / (float)s->h, 2.f});

                    hit = ImGui::ImageButton("##s", texture_id(s), ImVec2((float)s->w * k, (float)s->h * k));
                } else {
                    hit = ImGui::Button("?", ImVec2(cell, cell));
                }
                if (nr == ed.brush.sprite) {
                    ImGui::PopStyleColor();
                }
                if (hit) {
                    ed.brush.sprite = nr;
                }
                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("%d%s", nr, s ? "" : " (no picture)");
                }
                ImGui::PopID();
            }
        }
    }
    ImGui::EndChild();
    ImGui::End();
}

void flags_window(bool &open, uint32_t &mask)
{
    if (!open) {
        return;
    }
    if (!ImGui::Begin("Show flags", &open, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::End();
        return;
    }
    for (const FlagInfo &f : map_flag_table()) {
        bool on = mask >> f.bit & 1;

        ImGui::PushID(f.bit);
        ImGui::ColorButton("##c", ImVec4(f.r / 255.f, f.g / 255.f, f.b / 255.f, 1),
                           ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoPicker, ImVec2(14, 14));
        ImGui::SameLine();
        if (ImGui::Checkbox(f.name, &on)) {
            mask = on ? mask | (1u << f.bit) : mask & ~(1u << f.bit);
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", f.meaning);
        }
        ImGui::PopID();
    }
    ImGui::Separator();
    if (ImGui::SmallButton("None")) {
        mask = 0;
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("All")) {
        for (const FlagInfo &f : map_flag_table()) {
            mask |= 1u << f.bit;
        }
    }
    ImGui::End();
}

void show_window(bool &open, ViewOptions &o, bool &flags_open)
{
    if (!open) {
        return;
    }
    ImGui::SetNextWindowPos(ImVec2(ImGui::GetIO().DisplaySize.x - 220, 380), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Show", &open, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::End();
        return;
    }
    ImGui::Checkbox("Floors", &o.show_floors);
    ImGui::Checkbox("Walls and objects", &o.show_objects);
    ImGui::Checkbox("Items", &o.show_items);
    ImGui::Checkbox("NPCs (C)", &o.show_npcs);
    ImGui::Separator();
    ImGui::Checkbox("Hide walls (H)", &o.hide_walls);
    ImGui::Checkbox("Transparent walls (T)", &o.transparent_walls);
    ImGui::Checkbox("Light radius (O)", &o.light_radius);
    ImGui::Checkbox("Grid (G, zoom 1 and up)", &o.grid);
    ImGui::Checkbox("Area names (N)", &o.area_names);
    ImGui::Checkbox("Zones", &o.zone_overlay);
    ImGui::Checkbox("Flags (L)", &flags_open);
    ImGui::End();
}
