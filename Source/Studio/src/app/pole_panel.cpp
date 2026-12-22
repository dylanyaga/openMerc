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
#include "app/pole_panel.h"
#include "world/text_search.h"

#include <algorithm>
#include "imgui.h"
#include "app/help_marker.h"
#include "app/label_above.h"
#include "app/item_form.h"
#include "app/item_list.h"
#include "world/area_names.h"
#include "world/bit_owners.h"
#include "world/poles.h"

namespace {

const char *const EXP_HELP = "Roughly the experience a player gets the first time they find it. The real amount "
                             "varies around this, and is never more than a tenth of their total experience.";

const char *const BIT_HELP = "Every pole owns one of 128 bits in a player's record of the poles found. Two poles "
                             "that share a bit count as one find for the player.";

} // namespace

void pole_list(Editor &ed, const MapData &map, ItemUi &ui, PoleUi &state)
{
    if (ed.brush.tool == Tool::Item) { /* making a new pole */
        ImGui::TextWrapped("Click the map to put a new pole there. It gets the next free bit and a name made from "
                           "it.");
        ImGui::InputInt(label_above("average experience", 130, EXP_HELP), &state.exp, 500, 5000);
        state.exp = std::clamp(state.exp, 1, 2000000000);
        const int bit = next_free_pole_bit(map);

        if (bit < 0) {
            ImGui::TextColored(WARN, "all 128 bits are in use");
        } else {
            ImGui::TextWrapped("It will be %s: %s.", bit_text(bit).c_str(), pole_name(bit).c_str());
        }
        ImGui::TextWrapped("A player gets %lld to %lld (never more than a tenth of their total experience).",
                           (long long)pole_least(state.exp), (long long)pole_most(state.exp));
        if (ImGui::Button("Stop")) {
            ed.brush.tool = Tool::Select;
        }
        return;
    }
    if (ImGui::Button("New pole")) {
        ed.brush.tool = Tool::Item;
        ui.selected = -1;
    }
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##polefilter", "filter by name, place or experience", state.filter, sizeof(state.filter));
    ImGui::Checkbox("only poles with a problem", &state.problems_only);
    const std::string want = lower_text(state.filter);
    const std::vector<PoleInfo> all = poles(map);
    std::vector<const PoleInfo *> shown;
    size_t bad = 0;

    for (const PoleInfo &p : all) {
        const PlacedItem &it = map.items[(size_t)p.item];

        bad += p.problem != PoleProblem::None;
        if ((!state.problems_only || p.problem != PoleProblem::None) &&
            (want.empty() ||
             filter_passes(want, it, {it.name, area_names_at(map.areas, it.x, it.y)}, {std::to_string(p.exp)}))) {
            shown.push_back(&p);
        }
    }
    std::stable_sort(shown.begin(), shown.end(), [](const PoleInfo *a, const PoleInfo *b) { return a->bit < b->bit; });
    ImGui::TextDisabled("%zu of %zu poles, %d of 128 bits used", shown.size(), all.size(),
                        (int)std::count_if(all.begin(), all.end(), [](const PoleInfo &p) { return p.bit >= 0; }));
    if (bad) {
        ImGui::SameLine();
        ImGui::TextColored(WARN, "%zu with a problem", bad);
    }
    item_rows("##poles", {{"Bit", 56, BIT_HELP}, {"Exp.", 64, EXP_HELP}, {"At", 78}, {"Area", 0}}, true, map, ui,
              shown.size(), [&](size_t n) {
                  const PoleInfo &p = *shown[n];
                  const PlacedItem &it = map.items[(size_t)p.item];
                  ItemRow row = {p.item,
                                 {bit_text(p.bit), std::to_string(p.exp), place_text(it),
                                  area_names_at(map.areas, it.x, it.y)},
                                 "",
                                 {}};

                  if (p.problem != PoleProblem::None) {
                      row.tip = pole_problem_text(p.problem);
                      row.colour = WARN;
                  }
                  return row;
              });
}

ItemPanelResult pole_form(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui)
{
    if (ed.brush.tool == Tool::Item) {
        return {};
    }
    ItemForm form(ed, map, store, ui);

    if (!form.selected("Click a pole on the map or in the list to edit it, or press New pole.") || !form.heading()) {
        return form.out;
    }
    const PlacedItem &it = form.item();
    const int bit = pole_bit(it.table);
    PoleProblem problem = PoleProblem::None;

    for (const PoleInfo &p : poles(map)) {
        if (p.item == ui.selected) {
            problem = p.problem;
        }
    }
    form.name();
    int exp = (int)pole_exp(ui.form);

    ImGui::InputInt(label_above("average experience", 130, EXP_HELP), &exp, 500, 5000);
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        set_item_slot(ui.form, POLE_EXP, std::max(exp, 1));
        form.apply();
    }
    ImGui::Text("%s", bit_text(bit).c_str());
    help_marker(BIT_HELP);
    if (bit >= 0) {
        ImGui::SameLine();
        ImGui::TextDisabled("(word %d, mask %u)", bit / 32, 1u << (bit % 32));
    }
    if (problem != PoleProblem::None) {
        ImGui::TextColored(WARN, "%s", pole_problem_text(problem));
        if (problem != PoleProblem::NoExp) {
            form.free_bit(next_free_pole_bit(map), "all 128 bits are in use",
                          "players who used it before will find it new again",
                          "Makes a template of its own with the bit. A character that already used the pole keeps the "
                          "old bit, so it counts as new for them.");
        }
    }
    dim_text("A player gets " + std::to_string(pole_least(pole_exp(it.table))) + " to " +
             std::to_string(pole_most(pole_exp(it.table))) +
             " experience the first time (never more than a tenth of their total experience).");
    form.look_and_fields();
    return form.out;
}

void pole_overlay(const MapData &map, MapView &view)
{
    for (const PoleInfo &p : poles(map)) {
        const PlacedItem &it = map.items[(size_t)p.item];
        const bool bad = p.problem != PoleProblem::None;

        char text[32];

        snprintf(text, sizeof(text), "%lld xp", (long long)p.exp);
        view.tags.push_back({it.x, it.y, text, (Uint8)255, (Uint8)(bad ? 130 : 230), (Uint8)(bad ? 80 : 120)});
    }
}
