/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/pentagram_panel.h"

#include <algorithm>
#include <map>
#include "imgui.h"
#include "app/help_marker.h"
#include "app/label_above.h"
#include "app/list_table.h"
#include "app/sprite_label.h"
#include "world/area_names.h"
#include "world/spawn_templates.h"

namespace {

std::string lower_text(std::string s)
{
    for (char &c : s) {
        c = (char)std::tolower((unsigned char)c);
    }
    return s;
}

/* the name of character template `number`, or "" */
std::string char_template_name(const MapData &map, int number)
{
    for (const Npc &n : map.npcs) {
        if (n.number == number) {
            return n.name;
        }
    }
    return "";
}

/* a pentagram's own fields: the number it is counted by and the level that picks its enemies */
struct PentaInfo {
    int number, level;
};

PentaInfo info_of(const TomlTable &t)
{
    return {(int)item_slot(t, PENTA_NUMBER), (int)item_slot(t, PENTA_LEVEL)};
}

std::map<int, int> number_counts(const MapData &map)
{
    std::map<int, int> counts;

    for (const PlacedItem &p : map.items) {
        if (!p.deleted && family_of(p.table) == ItemFamily::Pentagram) {
            counts[info_of(p.table).number]++;
        }
    }
    return counts;
}

void placed_pentagrams(const MapData &map, ItemUi &ui)
{
    static int level_filter = -1;
    const std::map<int, int> counts = number_counts(map);
    std::vector<int> levels;

    for (const PlacedItem &p : map.items) {
        if (!p.deleted && family_of(p.table) == ItemFamily::Pentagram) {
            levels.push_back(info_of(p.table).level);
        }
    }
    std::sort(levels.begin(), levels.end());
    levels.erase(std::unique(levels.begin(), levels.end()), levels.end());
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##pentafilter", "filter by number, place or name", ui.filter, sizeof(ui.filter));
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##pentalevel",
                          level_filter < 0 ? "any level" : ("level " + std::to_string(level_filter)).c_str())) {
        if (ImGui::Selectable("any level", level_filter < 0)) {
            level_filter = -1;
        }
        for (int l : levels) {
            if (ImGui::Selectable(("level " + std::to_string(l)).c_str(), level_filter == l)) {
                level_filter = l;
            }
        }
        ImGui::EndCombo();
    }
    const std::string want = lower_text(ui.filter);
    std::vector<int> shown;

    for (size_t i = 0; i < map.items.size(); i++) {
        const PlacedItem &it = map.items[i];

        if (it.deleted || family_of(it.table) != ItemFamily::Pentagram) {
            continue;
        }
        const PentaInfo pi = info_of(it.table);

        if (level_filter >= 0 && pi.level != level_filter) {
            continue;
        }
        if (!want.empty() && std::to_string(pi.number) != want &&
            lower_text(area_names_at(map.areas, it.x, it.y)).find(want) == std::string::npos &&
            (std::to_string(it.x) + "," + std::to_string(it.y)) != want) {
            continue;
        }
        shown.push_back((int)i);
    }
    std::stable_sort(shown.begin(), shown.end(), [&](int a, int b) {
        const PlacedItem &x = map.items[(size_t)a], &y = map.items[(size_t)b];
        const PentaInfo px = info_of(x.table), py = info_of(y.table);

        return px.number != py.number ? px.number < py.number
               : px.level != py.level ? px.level < py.level
                                      : x.number < y.number;
    });
    int dup = 0;

    for (const auto &c : counts) {
        dup += c.second > 1;
    }
    ImGui::TextDisabled("%zu pentagrams", shown.size());
    if (dup) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1, 0.5f, 0.3f, 1), "%d numbers used twice", dup);
    }
    if (!begin_list("##pentagrams",
                    {{"No.", 44,
                      "The pentagram's number in the quest. Each should be used once: a number used twice is shown in "
                      "orange."},
                     {"Level", 44, "How tough the monsters it calls up are."},
                     {"At", 78},
                     {"Area", 0}},
                    true)) {
        return;
    }
    ImGuiListClipper clip;

    clip.Begin((int)shown.size());
    while (clip.Step()) {
        for (int row = clip.DisplayStart; row < clip.DisplayEnd; row++) {
            const PlacedItem &it = map.items[(size_t)shown[(size_t)row]];
            const PentaInfo pi = info_of(it.table);
            const bool twice = counts.at(pi.number) > 1;
            char level[16], at[32];

            snprintf(level, sizeof(level), "%d", pi.level);
            snprintf(at, sizeof(at), "(%d,%d)", it.x, it.y);
            ImGui::PushID(it.number);
            if (twice) {
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 0.55f, 0.3f, 1));
            }
            if (list_row(("#" + std::to_string(pi.number)).c_str(), ui.selected == shown[(size_t)row])) {
                ui.selected = shown[(size_t)row];
                ui.armed = -1;
                ui.go_to = true;
            }
            if (twice && ImGui::IsItemHovered()) {
                ImGui::SetTooltip("another pentagram has the number %d", pi.number);
            }
            list_cell(level);
            list_cell(at);
            list_cell(area_names_at(map.areas, it.x, it.y).c_str());
            if (twice) {
                ImGui::PopStyleColor();
            }
            ImGui::PopID();
        }
    }
    end_list();
}

} // namespace

std::vector<PentagramLabel> pentagram_labels(const MapData &map)
{
    const std::map<int, int> counts = number_counts(map);
    std::vector<PentagramLabel> out;

    for (const PlacedItem &p : map.items) {
        if (!p.deleted && family_of(p.table) == ItemFamily::Pentagram) {
            const PentaInfo pi = info_of(p.table);

            out.push_back({p.x, p.y, pi.number, pi.level, counts.at(pi.number) > 1});
        }
    }
    return out;
}

void pentagram_list(Editor &ed, const MapData &map, ItemUi &ui)
{
    ImGui::InputInt(label_above("level of a new pentagram", 110,
                                "How tough the monsters it calls up are. A higher level calls up stronger ones."),
                    &ed.pentagram_level, 1, 10);
    ed.pentagram_level = std::clamp(ed.pentagram_level, 0, 255);
    if (ImGui::RadioButton("Templates", !ui.placed)) {
        ui.placed = false;
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("On the map", ui.placed)) {
        ui.placed = true;
    }
    if (ui.placed) {
        placed_pentagrams(map, ui);
        return;
    }
    template_list(map, ui);
    if (ui.armed >= 0) {
        ed.brush.tool = Tool::Item;
    }
}

ItemPanelResult pentagram_form(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui, const std::set<int> &picked)
{
    ItemPanelResult out;
    std::set<int> many;

    for (int i : picked) {
        if (i >= 0 && i < (int)map.items.size() && !map.items[(size_t)i].deleted &&
            family_of(map.items[(size_t)i].table) == ItemFamily::Pentagram) {
            many.insert(i);
        }
    }
    if (ui.selected >= (int)map.items.size() || (ui.selected >= 0 && map.items[(size_t)ui.selected].deleted)) {
        ui.selected = -1;
    }
    if (ui.armed >= 0 && ui.armed < (int)map.item_templates.size()) {
        const ItemTemplate &t = map.item_templates[(size_t)ui.armed];

        ImGui::TextColored(ImVec4(0.5f, 1, 0.5f, 1), "Click the map to place: %s (%d), level %d", t.name.c_str(),
                           t.number, ed.pentagram_level);
        same_line_if_fits("Stop");
        if (ImGui::SmallButton("Stop")) {
            ui.armed = -1;
        }
    }
    if (many.size() > 1) { /* several: one level for all, one undo step */
        static int level = 21;

        ImGui::Text("%zu pentagrams selected", many.size());
        ImGui::SetNextItemWidth(110);
        ImGui::InputInt("##bulklevel", &level, 1, 10);
        level = std::clamp(level, 0, 255);
        same_line_if_fits("Set the level of all");
        if (ImGui::Button("Set the level of all")) {
            out.message = "set the level of " + std::to_string(ed.set_item_slots(many, PENTA_LEVEL, level)) +
                          " pentagrams to " + std::to_string(level);
        }
        return out;
    }
    if (ui.selected < 0) {
        ImGui::TextWrapped("Click a pentagram on the map or in the list. Select several with Region Select or Shift "
                           "to set their level together.");
        return out;
    }
    PlacedItem &it = map.items[(size_t)ui.selected];

    follow_item(ui, it);
    PentaInfo pi = info_of(ui.form);

    ImGui::Text("Pentagram %d at %d, %d", pi.number, it.x, it.y);
    ImGui::TextDisabled("item %d  %s", it.number, area_names_at(map.areas, it.x, it.y).c_str());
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
    if (begin_list("##penta", {{"number", 0}, {"level", 0}}, false)) {
        bool set_number = false, set_level = false;

        ImGui::TableNextRow();
        box_cell();
        ImGui::InputInt("##number", &pi.number, 0);
        set_number = ImGui::IsItemDeactivatedAfterEdit();
        box_cell();
        ImGui::InputInt("##level", &pi.level, 0);
        set_level = ImGui::IsItemDeactivatedAfterEdit();
        end_list();
        if (set_number) {
            set_item_slot(ui.form, PENTA_NUMBER, std::max(pi.number, 1));
            apply();
        }
        if (set_level) {
            set_item_slot(ui.form, PENTA_LEVEL, std::clamp(pi.level, 0, 255));
            apply();
        }
    }
    if (number_counts(map)[(int)item_slot(it.table, PENTA_NUMBER)] > 1) {
        ImGui::TextColored(ImVec4(1, 0.55f, 0.3f, 1), "another pentagram has this number");
    }
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("Solving the quest from this one gives %d experience.",
                       penta_bonus((int)item_slot(it.table, PENTA_NUMBER)));
    ImGui::PopStyleColor();
    ImGui::Spacing();
    ImGui::TextUnformatted("It calls up one of:");
    for (int nr : penta_enemies((int)item_slot(it.table, PENTA_LEVEL))) {
        const std::string name = char_template_name(map, nr);

        ImGui::BulletText("%s (%d)", name.empty() ? "?" : name.c_str(), nr);
    }
    ImGui::Spacing();
    form_preview(store, ui.form, form_sprite(ui.form));
    if (ImGui::CollapsingHeader("All fields") && item_fields(map, ui)) {
        apply();
    }
    return out;
}
