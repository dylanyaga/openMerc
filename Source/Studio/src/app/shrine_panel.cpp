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
#include "app/shrine_panel.h"
#include "world/text_search.h"

#include <algorithm>
#include "imgui.h"
#include "app/item_form.h"
#include "app/item_list.h"
#include "world/area_names.h"
#include "world/bit_owners.h"

namespace {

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
        ImGui::TextWrapped("Choose the side of the door, enter a name, then click the map where the shrine itself "
                           "goes. The whole room is built at once: the floor, the walls, the door, two candles and the "
                           "shrine, which gets the next free bit.");
        ImGui::TextDisabled("Side of the door");
        for (int f = 0; f < FACINGS; f++) {
            if (f) {
                ImGui::SameLine();
            }
            if (ImGui::RadioButton(facing_name((Facing)f), state.facing == (Facing)f)) {
                state.facing = (Facing)f;
            }
        }
        dim_text("North is toward smaller y, East toward larger x. In the plan, gold is the shrine, blue the door, "
                 "orange the candles and grey the walls.");
        plan(state.facing);
        if (!state.custom_name) {
            snprintf(state.name, sizeof(state.name), "%s",
                     state.area.empty() ? "Shrine" : ("Shrine in " + state.area).c_str());
        }
        ImGui::SetNextItemWidth(-1);
        if (ImGui::InputText("##shrinename", state.name, sizeof(state.name))) {
            state.custom_name = true;
        }
        if (state.custom_name && ImGui::SmallButton("Name after the area")) {
            state.custom_name = false;
        }
        const int bit = next_free_shrine_bit(map);

        if (bit < 0) {
            ImGui::TextColored(WARN, "All 32 bits are in use");
        } else {
            ImGui::TextWrapped("Next free: %s. A Seyan'Du's tally will read \"of the %zu shrines\".",
                               bit_text(bit).c_str(), shrines(map).size() + 1);
        }
        if (!state.blocked.empty()) {
            ImGui::TextColored(WARN, "Cannot build here. %s", state.blocked.c_str());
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
    ImGui::InputTextWithHint("##shrinefilter", "Filter by name or place", state.filter, sizeof(state.filter));
    ImGui::Checkbox("Only shrines with a problem", &state.problems_only);
    const std::string want = lower_text(state.filter);
    const std::vector<ShrineInfo> all = shrines(map);
    std::vector<const ShrineInfo *> shown;
    size_t bad = 0;

    for (const ShrineInfo &s : all) {
        const PlacedItem &it = map.items[(size_t)s.item];

        bad += s.problem != ShrineProblem::None;
        if ((!state.problems_only || s.problem != ShrineProblem::None) &&
            (want.empty() || filter_passes(want, it, {it.name, area_names_at(map.areas, it.x, it.y)}))) {
            shown.push_back(&s);
        }
    }
    std::stable_sort(shown.begin(), shown.end(),
                     [](const ShrineInfo *a, const ShrineInfo *b) { return a->bit < b->bit; });
    ImGui::TextDisabled("%zu of %zu shrines, %d of 32 bits used", shown.size(), all.size(),
                        (int)std::count_if(all.begin(), all.end(), [](const ShrineInfo &s) { return s.bit >= 0; }));
    if (bad) {
        ImGui::SameLine();
        ImGui::TextColored(WARN, "%zu with a problem", bad);
    }
    item_rows("##shrines",
              {{"Bit", 56,
                "Every shrine owns one of 32 bits in a player's record of the shrines visited. Two shrines that "
                "share a bit count as one visit."},
               {"At", 78},
               {"Name", 0}},
              true, map, ui, shown.size(), [&](size_t n) {
                  const ShrineInfo &s = *shown[n];
                  const PlacedItem &it = map.items[(size_t)s.item];
                  ItemRow row = {s.item, {bit_text(s.bit), place_text(it), it.name}, "", {}};

                  if (s.problem != ShrineProblem::None) {
                      row.tip = shrine_problem_text(s.problem);
                      row.colour = WARN;
                  }
                  return row;
              });
}

ItemPanelResult shrine_form(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui)
{
    if (ed.brush.tool == Tool::Item) {
        return {};
    }
    ItemForm form(ed, map, store, ui);

    if (!form.selected("Click a shrine on the map or in the list to edit it, or press New shrine to build one.") ||
        !form.heading()) {
        return form.out;
    }
    ShrineProblem problem = ShrineProblem::None;

    for (const ShrineInfo &s : shrines(map)) {
        if (s.item == ui.selected) {
            problem = s.problem;
        }
    }
    form.name();
    ImGui::Text("%s", bit_text(shrine_bit(form.item().table)).c_str());
    if (problem != ShrineProblem::None) {
        ImGui::TextColored(WARN, "%s", shrine_problem_text(problem));
        form.free_bit(next_free_shrine_bit(map), "All 32 bits are in use",
                      "a Seyan'Du who visited it before will find it new again");
    }
    dim_text("Visiting it for the first time gives a Seyan'Du 10 luck and makes their sword 4 stronger.");
    form.look_and_fields();
    return form.out;
}

void shrine_overlay(const MapData &map, MapView &view)
{
    for (const ShrineInfo &s : shrines(map)) {
        const PlacedItem &it = map.items[(size_t)s.item];
        const bool bad = s.problem != ShrineProblem::None;

        view.tags.push_back({it.x, it.y, s.bit >= 0 ? "Bit " + std::to_string(s.bit) : "No bit", (Uint8)255,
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
