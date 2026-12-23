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
#include "app/pentagram_panel.h"
#include "world/text_search.h"

#include <algorithm>
#include <map>
#include "imgui.h"
#include "app/help_marker.h"
#include "app/label_above.h"
#include "app/item_form.h"
#include "app/item_list.h"
#include "world/area_names.h"
#include "world/spawn_templates.h"

namespace {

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
    return {(int)item_slot(t, IDD_PENTA_NUMBER), (int)item_slot(t, IDD_PENTA_LEVEL)};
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

void placed_pentagrams(const MapData &map, ItemUi &ui, PentagramUi &state)
{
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
    if (ImGui::BeginCombo("##pentalevel", state.shown_level < 0
                                                  ? "any level"
                                                  : ("level " + std::to_string(state.shown_level)).c_str())) {
        if (ImGui::Selectable("any level", state.shown_level < 0)) {
            state.shown_level = -1;
        }
        for (int l : levels) {
            if (ImGui::Selectable(("level " + std::to_string(l)).c_str(), state.shown_level == l)) {
                state.shown_level = l;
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

        if ((state.shown_level >= 0 && pi.level != state.shown_level) ||
            (!want.empty() &&
             !filter_passes(want, it, {it.name, area_names_at(map.areas, it.x, it.y)}, {std::to_string(pi.number)}))) {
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
        ImGui::TextColored(WARN, "%d numbers used twice", dup);
    }
    item_rows("##pentagrams",
              {{"No.", 44,
                "The pentagram's number in the quest. Each should be used once: a number used twice is shown in "
                "orange."},
               {"Level", 44, "How tough the monsters it calls up are."},
               {"At", 78},
               {"Area", 0}},
              true, map, ui, shown.size(), [&](size_t n) {
                  const PlacedItem &it = map.items[(size_t)shown[n]];
                  const PentaInfo pi = info_of(it.table);
                  ItemRow row = {shown[n],
                                 {"#" + std::to_string(pi.number), std::to_string(pi.level), place_text(it),
                                  area_names_at(map.areas, it.x, it.y)},
                                 "",
                                 {}};

                  if (counts.at(pi.number) > 1) {
                      row.tip = "another pentagram has the number " + std::to_string(pi.number);
                      row.colour = WARN;
                  }
                  return row;
              });
}

} // namespace

void pentagram_overlay(const MapData &map, MapView &view)
{
    const std::map<int, int> counts = number_counts(map);

    for (const PlacedItem &p : map.items) {
        if (!p.deleted && family_of(p.table) == ItemFamily::Pentagram) {
            const PentaInfo pi = info_of(p.table);
            const bool twice = counts.at(pi.number) > 1;

            view.tags.push_back({p.x, p.y, "#" + std::to_string(pi.number) + " L" + std::to_string(pi.level), 255,
                                 (Uint8)(twice ? 130 : 230), (Uint8)(twice ? 80 : 255)});
        }
    }
}

void pentagram_list(Editor &ed, const MapData &map, ItemUi &ui, PentagramUi &state)
{
    ImGui::InputInt(label_above("level of a new pentagram", 110,
                                "How tough the monsters it calls up are. A higher level calls up stronger ones."),
                    &ed.pentagram_level, 1, 10);
    ed.pentagram_level = std::clamp(ed.pentagram_level, 0, 255);
    if (placed_or_templates(ed, map, ui)) {
        placed_pentagrams(map, ui, state);
    }
}

ItemPanelResult pentagram_form(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui, PentagramUi &state,
                               const std::set<int> &picked)
{
    ItemForm form(ed, map, store, ui);
    std::set<int> many;

    for (int i : picked) {
        if (i >= 0 && i < (int)map.items.size() && !map.items[(size_t)i].deleted &&
            family_of(map.items[(size_t)i].table) == ItemFamily::Pentagram) {
            many.insert(i);
        }
    }
    armed_template(map, ui, ", level " + std::to_string(ed.pentagram_level));
    if (many.size() > 1) { /* several: one level for all, one undo step */
        ImGui::Text("%zu pentagrams selected", many.size());
        ImGui::SetNextItemWidth(110);
        ImGui::InputInt("##bulklevel", &state.bulk_level, 1, 10);
        state.bulk_level = std::clamp(state.bulk_level, 0, 255);
        same_line_if_fits("Set the level of all");
        if (ImGui::Button("Set the level of all")) {
            form.out.message = "set the level of " +
                               std::to_string(ed.set_item_slots(many, IDD_PENTA_LEVEL, state.bulk_level)) +
                               " pentagrams to " + std::to_string(state.bulk_level);
        }
        return form.out;
    }
    if (!form.selected("Click a pentagram on the map or in the list. Select several with Region Select or Shift "
                       "to set their level together.")) {
        return form.out;
    }
    const PlacedItem &it = form.item();
    PentaInfo pi = info_of(ui.form);

    if (!form.heading("", "Pentagram " + std::to_string(pi.number))) {
        return form.out;
    }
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
            set_item_slot(ui.form, IDD_PENTA_NUMBER, std::max(pi.number, 1));
            form.apply();
        }
        if (set_level) {
            set_item_slot(ui.form, IDD_PENTA_LEVEL, std::clamp(pi.level, 0, 255));
            form.apply();
        }
    }
    if (number_counts(map)[(int)item_slot(it.table, IDD_PENTA_NUMBER)] > 1) {
        ImGui::TextColored(WARN, "another pentagram has this number");
    }
    dim_text("Solving the quest from this one gives " +
             std::to_string(penta_bonus((int)item_slot(it.table, IDD_PENTA_NUMBER))) + " experience.");
    ImGui::Spacing();
    ImGui::TextUnformatted("It calls up one of:");
    for (int nr : penta_enemies((int)item_slot(it.table, IDD_PENTA_LEVEL))) {
        const std::string name = char_template_name(map, nr);

        ImGui::BulletText("%s (%d)", name.empty() ? "?" : name.c_str(), nr);
    }
    form.look_and_fields();
    return form.out;
}
