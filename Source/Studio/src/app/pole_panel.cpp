/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/pole_panel.h"

#include <algorithm>
#include "imgui.h"
#include "app/help_marker.h"
#include "app/label_above.h"
#include "app/list_table.h"
#include "app/sprite_label.h"
#include "app/template_picker.h"
#include "world/area_names.h"
#include "world/poles.h"

namespace {

const ImVec4 WARN(1, 0.55f, 0.3f, 1);

const char *const EXP_HELP = "Roughly the experience a player gets the first time they find it. The real amount "
                             "varies around this, and is never more than a tenth of their total experience.";

const char *const BIT_HELP = "Every pole owns one of 128 bits in a player's record of the poles found. Two poles "
                             "that share a bit count as one find for the player.";

std::string bit_text(int bit)
{
    return bit >= 0 ? "bit " + std::to_string(bit) : bit == -1 ? "no bit" : "several bits";
}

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
        if (state.problems_only && p.problem == PoleProblem::None) {
            continue;
        }
        if (!want.empty() && lower_text(it.name).find(want) == std::string::npos &&
            lower_text(area_names_at(map.areas, it.x, it.y)).find(want) == std::string::npos &&
            std::to_string(p.exp) != want && (std::to_string(it.x) + "," + std::to_string(it.y)) != want) {
            continue;
        }
        shown.push_back(&p);
    }
    std::stable_sort(shown.begin(), shown.end(), [](const PoleInfo *a, const PoleInfo *b) { return a->bit < b->bit; });
    ImGui::TextDisabled("%zu of %zu poles, %d of 128 bits used", shown.size(), all.size(),
                        (int)std::count_if(all.begin(), all.end(), [](const PoleInfo &p) { return p.bit >= 0; }));
    if (bad) {
        ImGui::SameLine();
        ImGui::TextColored(WARN, "%zu with a problem", bad);
    }
    if (!begin_list("##poles", {{"Bit", 56, BIT_HELP}, {"Exp.", 64, EXP_HELP}, {"At", 78}, {"Area", 0}}, true)) {
        return;
    }
    ImGuiListClipper clip;

    clip.Begin((int)shown.size());
    while (clip.Step()) {
        for (int row = clip.DisplayStart; row < clip.DisplayEnd; row++) {
            const PoleInfo &p = *shown[(size_t)row];
            const PlacedItem &it = map.items[(size_t)p.item];
            char exp[32], at[32];

            snprintf(exp, sizeof(exp), "%lld", (long long)p.exp);
            snprintf(at, sizeof(at), "(%d,%d)", it.x, it.y);
            ImGui::PushID(it.number);
            if (p.problem != PoleProblem::None) {
                ImGui::PushStyleColor(ImGuiCol_Text, WARN);
            }
            if (list_row(bit_text(p.bit).c_str(), ui.selected == p.item)) {
                ui.selected = p.item;
                ui.armed = -1;
                ui.go_to = true;
            }
            if (p.problem != PoleProblem::None && ImGui::IsItemHovered()) {
                ImGui::SetTooltip("%s", pole_problem_text(p.problem));
            }
            list_cell(exp);
            list_cell(at);
            list_cell(area_names_at(map.areas, it.x, it.y).c_str());
            if (p.problem != PoleProblem::None) {
                ImGui::PopStyleColor();
            }
            ImGui::PopID();
        }
    }
    end_list();
}

ItemPanelResult pole_form(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui, PoleUi &state)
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
        ImGui::TextWrapped("Click a pole on the map or in the list to edit it, or press New pole.");
        return out;
    }
    PlacedItem &it = map.items[(size_t)ui.selected];

    follow_item(ui, it);
    const int bit = pole_bit(it.table);
    PoleProblem problem = PoleProblem::None;

    for (const PoleInfo &p : poles(map)) {
        if (p.item == ui.selected) {
            problem = p.problem;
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
    int exp = (int)pole_exp(ui.form);

    ImGui::InputInt(label_above("average experience", 130, EXP_HELP), &exp, 500, 5000);
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        set_item_slot(ui.form, POLE_EXP, std::max(exp, 1));
        apply();
    }
    ImGui::Text("%s", bit_text(bit).c_str());
    help_marker("Every pole owns one of 128 bits in a player's record of the poles found. Two poles that share a "
                "bit count as one find for the player.");
    if (bit >= 0) {
        ImGui::SameLine();
        ImGui::TextDisabled("(word %d, mask %u)", bit / 32, 1u << (bit % 32));
    }
    if (problem != PoleProblem::None) {
        ImGui::TextColored(WARN, "%s", pole_problem_text(problem));
        if (problem != PoleProblem::NoExp) {
            const int free_bit = next_free_pole_bit(map);

            if (free_bit < 0) {
                ImGui::TextDisabled("all 128 bits are in use");
            } else if (ImGui::Button(("Give it a free bit (" + std::to_string(free_bit) + ")").c_str())) {
                if (ed.give_free_bit(ui.selected, out.message)) {
                    out.message = "gave it bit " + std::to_string(free_bit) +
                                  ": players who used it before will find it new again";
                }
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Makes a template of its own with the bit. A character that already used the pole "
                                  "keeps the old bit, so it counts as new for them.");
            }
        }
    }
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("A player gets %lld to %lld experience the first time (never more than a tenth of their total "
                       "experience).",
                       (long long)pole_least(pole_exp(it.table)), (long long)pole_most(pole_exp(it.table)));
    ImGui::PopStyleColor();
    ImGui::Spacing();
    form_preview(store, ui.form, form_sprite(ui.form));
    if (ImGui::CollapsingHeader("All fields") && item_fields(map, ui)) {
        apply();
    }
    return out;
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
