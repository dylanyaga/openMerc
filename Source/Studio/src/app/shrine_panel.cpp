/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/shrine_panel.h"

#include <algorithm>
#include "imgui.h"
#include "app/label_above.h"
#include "app/list_table.h"
#include "app/sprite_label.h"
#include "app/template_picker.h"
#include "world/area_names.h"

namespace {

const ImVec4 WARN(1, 0.55f, 0.3f, 1);

std::string bit_text(int bit)
{
    return bit >= 0 ? "bit " + std::to_string(bit) : bit == -1 ? "no bit" : "several bits";
}

/* the room drawn small and seen from above in the map's own turn: x goes right and down, y right and up */
void plan(Facing facing)
{
    const ShrineStamp s = shrine_stamp(facing);
    const float w = 10, h = 5; /* half the diamond of a tile */
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImVec2 mid(origin.x + 100, origin.y + 70);
    ImDrawList *d = ImGui::GetWindowDrawList();
    auto centre = [&](int dx, int dy) {
        return ImVec2(mid.x + (float)(dx + dy) * w, mid.y + (float)(dx - dy) * h);
    };
    auto diamond = [&](int dx, int dy, ImU32 fill, ImU32 line) {
        const ImVec2 c = centre(dx, dy);

        d->AddQuadFilled(ImVec2(c.x - w, c.y), ImVec2(c.x, c.y - h), ImVec2(c.x + w, c.y), ImVec2(c.x, c.y + h), fill);
        d->AddQuad(ImVec2(c.x - w, c.y), ImVec2(c.x, c.y - h), ImVec2(c.x + w, c.y), ImVec2(c.x, c.y + h), line);
    };

    for (const ShrineTile &t : s.tiles) {
        const bool wall = t.fsprite != 0;

        diamond(t.dx, t.dy, wall ? IM_COL32(95, 95, 110, 255) : IM_COL32(190, 170, 120, 255),
                IM_COL32(30, 30, 40, 255));
    }
    for (const ShrineItem &i : s.items) {
        const ImVec2 c = centre(i.dx, i.dy);

        switch (i.role) {
        case ShrineItem::Role::Shrine:
            d->AddCircleFilled(c, 4.5f, IM_COL32(255, 215, 60, 255));
            break;
        case ShrineItem::Role::Door:
            diamond(i.dx, i.dy, IM_COL32(80, 150, 255, 255), IM_COL32(30, 30, 40, 255));
            break;
        case ShrineItem::Role::Candle:
            d->AddCircleFilled(c, 2.5f, IM_COL32(255, 120, 60, 255));
            break;
        }
    }
    ImGui::Dummy(ImVec2(200, 140));
}

} // namespace

void shrine_list(Editor &ed, const MapData &map, ItemUi &ui, ShrineUi &state)
{
    if (ed.brush.tool == Tool::Item) { /* building a new shrine */
        ImGui::TextWrapped("Pick the side the door is on, name it, then click the map where the shrine itself goes. "
                           "The whole room is built at once: the floor, the walls, the door, two candles and the "
                           "shrine, which gets the next free bit.");
        ImGui::TextDisabled("door on the side of");
        for (int f = 0; f < FACINGS; f++) {
            if (f) {
                ImGui::SameLine();
            }
            if (ImGui::RadioButton(facing_name((Facing)f), state.facing == (Facing)f)) {
                state.facing = (Facing)f;
            }
        }
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextWrapped("North is toward smaller y, East toward larger x. In the plan: gold = the shrine, blue = "
                           "the door, orange = candles, grey = walls.");
        ImGui::PopStyleColor();
        plan(state.facing);
        if (!state.custom_name) {
            snprintf(state.name, sizeof(state.name), "%s",
                     state.area.empty() ? "Shrine" : ("Shrine in " + state.area).c_str());
        }
        ImGui::SetNextItemWidth(-1);
        if (ImGui::InputText("##shrinename", state.name, sizeof(state.name))) {
            state.custom_name = true;
        }
        if (state.custom_name && ImGui::SmallButton("Name it after the area")) {
            state.custom_name = false;
        }
        const int bit = next_free_shrine_bit(map);

        if (bit < 0) {
            ImGui::TextColored(WARN, "all 32 bits are in use");
        } else {
            ImGui::TextWrapped("It will be %s, and a Seyan'Du's tally will read \"of the %zu shrines\".",
                               bit_text(bit).c_str(), shrines(map).size() + 1);
        }
        if (!state.blocked.empty()) {
            ImGui::TextColored(WARN, "not here: %s", state.blocked.c_str());
        }
        if (ImGui::Button("Stop")) {
            ed.brush.tool = Tool::Select;
        }
        return;
    }
    if (ImGui::Button("New shrine")) {
        ed.brush.tool = Tool::Item;
        ui.selected = -1;
    }
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##shrinefilter", "filter by name or place", state.filter, sizeof(state.filter));
    ImGui::Checkbox("only shrines with a problem", &state.problems_only);
    const std::string want = lower_text(state.filter);
    const std::vector<ShrineInfo> all = shrines(map);
    std::vector<const ShrineInfo *> shown;
    size_t bad = 0;

    for (const ShrineInfo &s : all) {
        const PlacedItem &it = map.items[(size_t)s.item];

        bad += s.problem != ShrineProblem::None;
        if (state.problems_only && s.problem == ShrineProblem::None) {
            continue;
        }
        if (!want.empty() && lower_text(it.name).find(want) == std::string::npos &&
            lower_text(area_names_at(map.areas, it.x, it.y)).find(want) == std::string::npos &&
            (std::to_string(it.x) + "," + std::to_string(it.y)) != want) {
            continue;
        }
        shown.push_back(&s);
    }
    std::stable_sort(shown.begin(), shown.end(),
                     [](const ShrineInfo *a, const ShrineInfo *b) { return a->bit < b->bit; });
    ImGui::TextDisabled("%zu of %zu shrines, %d of 32 bits used", shown.size(), all.size(),
                        (int)std::count_if(all.begin(), all.end(), [](const ShrineInfo &s) { return s.bit >= 0; }));
    if (bad) {
        ImGui::SameLine();
        ImGui::TextColored(WARN, "%zu with a problem", bad);
    }
    if (!begin_list("##shrines",
                    {{"Bit", 56,
                      "Every shrine owns one of 32 bits in a player's record of the shrines visited. Two shrines that "
                      "share a bit count as one visit."},
                     {"At", 78},
                     {"Name", 0}},
                    true)) {
        return;
    }
    ImGuiListClipper clip;

    clip.Begin((int)shown.size());
    while (clip.Step()) {
        for (int row = clip.DisplayStart; row < clip.DisplayEnd; row++) {
            const ShrineInfo &s = *shown[(size_t)row];
            const PlacedItem &it = map.items[(size_t)s.item];
            char at[32];

            snprintf(at, sizeof(at), "(%d,%d)", it.x, it.y);
            ImGui::PushID(it.number);
            if (s.problem != ShrineProblem::None) {
                ImGui::PushStyleColor(ImGuiCol_Text, WARN);
            }
            if (list_row(bit_text(s.bit).c_str(), ui.selected == s.item)) {
                ui.selected = s.item;
                ui.armed = -1;
                ui.go_to = true;
            }
            if (s.problem != ShrineProblem::None && ImGui::IsItemHovered()) {
                ImGui::SetTooltip("%s", shrine_problem_text(s.problem));
            }
            list_cell(at);
            list_cell(it.name.c_str());
            if (s.problem != ShrineProblem::None) {
                ImGui::PopStyleColor();
            }
            ImGui::PopID();
        }
    }
    end_list();
}

ItemPanelResult shrine_form(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui, ShrineUi &state)
{
    ItemPanelResult out;

    (void)state;
    if (ed.brush.tool == Tool::Item) {
        return out;
    }
    if (ui.selected >= (int)map.items.size() || (ui.selected >= 0 && map.items[(size_t)ui.selected].deleted)) {
        ui.selected = -1;
    }
    if (ui.selected < 0) {
        ImGui::TextWrapped("Click a shrine on the map or in the list to edit it, or press New shrine to build one.");
        return out;
    }
    PlacedItem &it = map.items[(size_t)ui.selected];

    follow_item(ui, it);
    const int bit = shrine_bit(it.table);
    ShrineProblem problem = ShrineProblem::None;

    for (const ShrineInfo &s : shrines(map)) {
        if (s.item == ui.selected) {
            problem = s.problem;
        }
    }
    ImGui::Text("%s", it.name.c_str());
    ImGui::TextDisabled("item %d at %d, %d  %s", it.number, it.x, it.y, area_names_at(map.areas, it.x, it.y).c_str());
    if (ImGui::Button("Delete")) {
        ed.delete_item(ui.selected);
        return out;
    }
    same_line_if_fits("Go to");
    if (ImGui::Button("Go to")) {
        out.centre = true;
    }
    auto apply = [&]() {
        if (ed.replace_item(ui.selected, ui.form, out.message)) {
            ui.base = map.items[(size_t)ui.selected].table;
            ui.form = ui.base;
        }
    };
    ImGui::Separator();
    char name[160];

    snprintf(name, sizeof(name), "%s", table_string(ui.form, "name").c_str());
    if (ImGui::InputText(label_above("name"), name, sizeof(name))) {
        table_set(ui.form, "name", string_value(name));
    }
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        apply();
    }
    ImGui::Text("%s", bit_text(bit).c_str());
    if (problem != ShrineProblem::None) {
        ImGui::TextColored(WARN, "%s", shrine_problem_text(problem));
        const int free_bit = next_free_shrine_bit(map);

        if (free_bit < 0) {
            ImGui::TextDisabled("all 32 bits are in use");
        } else if (ImGui::Button(("Give it a free bit (" + std::to_string(free_bit) + ")").c_str())) {
            if (ed.give_free_bit(ui.selected, out.message)) {
                out.message = "gave it bit " + std::to_string(free_bit) +
                              ": a Seyan'Du who visited it before will find it new again";
            }
        }
    }
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("Visiting it for the first time gives a Seyan'Du 10 luck and makes their sword 4 stronger.");
    ImGui::PopStyleColor();
    ImGui::Spacing();
    form_preview(store, ui.form, form_sprite(ui.form));
    if (ImGui::CollapsingHeader("All fields") && item_fields(map, ui)) {
        apply();
    }
    return out;
}

void shrine_overlay(const MapData &map, MapView &view)
{
    for (const ShrineInfo &s : shrines(map)) {
        const PlacedItem &it = map.items[(size_t)s.item];
        const bool bad = s.problem != ShrineProblem::None;

        view.tags.push_back({it.x, it.y, s.bit >= 0 ? "bit " + std::to_string(s.bit) : "no bit", (Uint8)255,
                             (Uint8)(bad ? 130 : 230), (Uint8)(bad ? 80 : 120)});
    }
}

void shrine_ghosts(Facing facing, int x, int y, MapView &view)
{
    const ShrineStamp s = shrine_stamp(facing);
    struct Standing {
        int x, y, sprite;
    };
    std::vector<Standing> up;

    for (const ShrineTile &t : s.tiles) { /* the floor of a tile first, the map draws all floors before objects */
        if (t.sprite) {
            view.ghosts.push_back({x + t.dx, y + t.dy, t.sprite});
        }
        if (t.fsprite) {
            up.push_back({x + t.dx, y + t.dy, t.fsprite});
        }
    }
    for (const ShrineItem &i : s.items) {
        up.push_back({x + i.dx, y + i.dy,
                      i.role == ShrineItem::Role::Shrine ? SHRINE_SPRITE
                      : i.role == ShrineItem::Role::Door ? SHRINE_DOOR_SPRITE
                                                         : SHRINE_CANDLE_SPRITE});
    }
    std::stable_sort(up.begin(), up.end(),
                     [](const Standing &a, const Standing &b) { return a.y != b.y ? a.y > b.y : a.x < b.x; });
    for (const Standing &u : up) {
        view.ghosts.push_back({u.x, u.y, u.sprite});
    }
}
