/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/item_list.h"

#include <algorithm>
#include "imgui.h"
#include "world/text_search.h"

bool filter_passes(const std::string &want, const PlacedItem &it, std::initializer_list<std::string> within,
                   std::initializer_list<std::string> equal)
{
    return want.empty() || std::to_string(it.x) + "," + std::to_string(it.y) == want ||
           std::find(equal.begin(), equal.end(), want) != equal.end() ||
           std::any_of(within.begin(), within.end(), [&](const std::string &text) { return has_text(text, want); });
}

std::string place_text(const PlacedItem &it)
{
    return "(" + std::to_string(it.x) + "," + std::to_string(it.y) + ")";
}

void item_rows(const char *id, std::initializer_list<ListColumn> columns, bool scroll, const MapData &map, ItemUi &ui,
               size_t count, const std::function<ItemRow(size_t)> &row)
{
    if (!begin_list(id, columns, scroll)) {
        return;
    }
    ImGuiListClipper clip;

    clip.Begin((int)count);
    while (clip.Step()) {
        for (int n = clip.DisplayStart; n < clip.DisplayEnd; n++) {
            const ItemRow r = row((size_t)n);

            ImGui::PushID(map.items[(size_t)r.item].number);
            if (r.colour) {
                ImGui::PushStyleColor(ImGuiCol_Text, *r.colour);
            }
            if (list_row(r.cells[0].c_str(), ui.selected == r.item)) {
                ui.selected = r.item;
                ui.armed = -1;
                ui.go_to = true;
            }
            const bool hovered = ImGui::IsItemHovered();

            for (size_t c = 1; c < r.cells.size(); c++) {
                list_cell(r.cells[c].c_str());
            }
            if (r.colour) {
                ImGui::PopStyleColor();
            }
            if (hovered && !r.tip.empty()) {
                ImGui::SetTooltip("%s", r.tip.c_str());
            }
            ImGui::PopID();
        }
    }
    end_list();
}

bool placed_or_templates(Editor &ed, const MapData &map, ItemUi &ui)
{
    if (ImGui::RadioButton("Templates", !ui.placed)) {
        ui.placed = false;
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("On the map", ui.placed)) {
        ui.placed = true;
    }
    if (!ui.placed) {
        template_list(map, ui);
        if (ui.armed >= 0) {
            ed.brush.tool = Tool::Item;
        }
    }
    return ui.placed;
}
