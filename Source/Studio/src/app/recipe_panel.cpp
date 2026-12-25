/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/recipe_panel.h"
#include "world/text_search.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include "imgui.h"
#include "Common/recipe_data.h"

namespace {

const char *const BOOK_TITLES[] = {"Potions", "Rings", "Polishing", "Amulets"};
const char *const BOOK_HELP[] = {"A flask or potion in the hand of a mixing station and a herb: what they make.",
                                 "A plain ring and a gem: the ring they make.",
                                 "A piece of gold or silver with nothing in the hand: what polishing makes.",
                                 "Two parts of an amulet put together."};

/* the list has the kinds there are now, by the names they have now */
bool up_to_date(const MapData &map, const RecipeUi &ui)
{
    size_t n = 0;

    for (const ItemTemplate &t : map.item_templates) {
        if (t.deleted) {
            continue;
        }
        if (n == ui.templates.size() || ui.templates[n].number != t.number || ui.templates[n].name != t.name) {
            return false;
        }
        n++;
    }
    return n == ui.templates.size();
}

void build_templates(const MapData &map, RecipeUi &ui)
{
    if (up_to_date(map, ui)) {
        return;
    }
    ui.templates.clear();
    ui.at.clear();
    for (const ItemTemplate &t : map.item_templates) {
        if (t.deleted) {
            continue;
        }
        ui.at[t.number] = ui.templates.size();
        ui.templates.push_back({t.number, t.name, lower_text(t.name)});
    }
}

std::string label_of(const RecipeUi &ui, int number, const char *zero)
{
    if (number == 0) {
        return zero;
    }
    auto f = ui.at.find(number);

    return std::to_string(number) + "  " +
           (f == ui.at.end() ? std::string("(no such item)") : ui.templates[f->second].name);
}

/* a button naming an item template; a click opens a list with a filter. True when another was chosen. */
bool pick_template(const char *id, int &number, RecipeUi &ui, bool allow_zero, const char *zero, float width)
{
    bool changed = false;

    ImGui::PushID(id);
    if (ImGui::Button(label_of(ui, number, zero).c_str(), ImVec2(width, 0))) {
        ImGui::OpenPopup("pick");
        ui.filter[0] = 0;
    }
    if (ImGui::BeginPopup("pick")) {
        if (ImGui::IsWindowAppearing()) {
            ImGui::SetKeyboardFocusHere();
        }
        ImGui::SetNextItemWidth(320);
        ImGui::InputTextWithHint("##filter", "filter by name or number", ui.filter, sizeof(ui.filter));
        const std::string want = lower_text(ui.filter);

        if (allow_zero && ImGui::Selectable(zero)) {
            number = 0;
            changed = true;
            ImGui::CloseCurrentPopup();
        }
        std::vector<int> shown;

        for (size_t i = 0; i < ui.templates.size(); i++) {
            const RecipeUi::Entry &e = ui.templates[i];

            if (want.empty() || e.lower.find(want) != std::string::npos || std::to_string(e.number) == want) {
                shown.push_back((int)i);
            }
        }
        ImGui::BeginChild("##list", ImVec2(320, 300));
        ImGuiListClipper clip;

        clip.Begin((int)shown.size());
        while (clip.Step()) {
            for (int r = clip.DisplayStart; r < clip.DisplayEnd; r++) {
                const RecipeUi::Entry &e = ui.templates[(size_t)shown[(size_t)r]];
                char text[160];

                snprintf(text, sizeof(text), "%d  %s##%d", e.number, e.name.c_str(), r);
                if (ImGui::Selectable(text, e.number == number)) {
                    number = e.number;
                    changed = true;
                    ImGui::CloseCurrentPopup();
                }
            }
        }
        ImGui::EndChild();
        ImGui::EndPopup();
    }
    ImGui::PopID();
    return changed;
}

/* a text field that commits when it is left */
bool text_field(const char *id, std::string &value, float width, bool &commit)
{
    char buf[512];

    snprintf(buf, sizeof(buf), "%s", value.c_str());
    ImGui::SetNextItemWidth(width);
    const bool edited = ImGui::InputText(id, buf, sizeof(buf));

    if (edited) {
        value = buf;
    }
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        commit = true;
    }
    return edited;
}

} // namespace

void recipe_list(const Editor &ed, const MapData &map, RecipeUi &ui)
{
    Recipes copy = map.recipes;
    const std::vector<Recipes::Named> books = copy.books();
    const int n = (int)books.size();

    for (int i = 0; i <= n; i++) {
        char text[96];

        if (i < n) {
            snprintf(text, sizeof(text), "%s  (%zu)", i < 4 ? BOOK_TITLES[i] : books[(size_t)i].name,
                     books[(size_t)i].book->rows.size());
        } else {
            snprintf(text, sizeof(text), "Soulstone equipment  (%zu)", map.recipes.soulstone_equipment.size());
        }
        if (ImGui::Selectable(text, ui.book == i)) {
            ui.book = i;
        }
    }
    ImGui::Separator();
    ImGui::TextDisabled("%s", ed.history.recipes_changed() ? "unsaved recipe changes" : "no unsaved recipe changes");
}

void recipe_help(const RecipeUi &ui)
{
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    if (ui.book < 4) {
        ImGui::TextWrapped("%s", BOOK_HELP[ui.book]);
        ImGui::TextWrapped(
                "Read a row as: the ingredient in the hand, used on the base, makes the result (no ingredient: "
                "nothing in the hand). A row either makes a result or refuses with a text; when no row fits, the Miss "
                "text "
                "is told. Edits are saved with Ctrl+S into content/recipes; Ctrl+P brings them to the server.");
    } else {
        ImGui::TextWrapped("The items a soulstone can put its power into (weapons and armour). Add an item, "
                           "or remove one.");
    }
    ImGui::PopStyleColor();
}

std::string recipe_editor(Editor &ed, const MapData &map, RecipeUi &ui)
{
    std::string said;

    build_templates(map, ui);
    if (!ui.form_ready || !ImGui::IsAnyItemActive()) { /* follow undo, redo and loading, but not what is being typed */
        ui.form = map.recipes;
        ui.form_ready = true;
    }
    bool commit = false;
    const std::vector<Recipes::Named> books = ui.form.books();
    const int n = (int)books.size();

    ui.book = std::clamp(ui.book, 0, n);
    if (ui.book == n) { /* the soulstone's equipment */
        ImGui::TextUnformatted("Soulstone equipment");
        ImGui::Separator();
        int remove = -1;
        int index = 0;

        for (int number : ui.form.soulstone_equipment) {
            ImGui::PushID(index++);
            if (ImGui::SmallButton("x")) {
                remove = number;
            }
            ImGui::SameLine();
            ImGui::TextUnformatted(label_of(ui, number, "").c_str());
            ImGui::PopID();
        }
        if (remove >= 0) {
            ui.form.soulstone_equipment.erase(remove);
            commit = true;
        }
        ImGui::Separator();
        int add = 0;

        if (pick_template("add", add, ui, false, "", 320) && add > 0) {
            ui.form.soulstone_equipment.insert(add);
            commit = true;
        }
        ImGui::SameLine();
        ImGui::TextDisabled("add an item");
    } else {
        RecipeBook &b = *books[(size_t)ui.book].book;

        ImGui::Text("%s", BOOK_TITLES[std::min(ui.book, 3)]);
        ImGui::Separator();
        ImGui::TextDisabled("Miss text (told when no row fits)");
        text_field("##miss", b.miss, -1, commit);
        ImGui::SetNextItemWidth(90);
        ImGui::InputInt("log font", &b.font, 0);
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            b.font = std::clamp(b.font, 0, 3);
            commit = true;
        }
        ImGui::Separator();
        if (ImGui::BeginTable("##rows", 6,
                              ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollY |
                                      ImGuiTableFlags_Resizable,
                              ImVec2(0, ImGui::GetContentRegionAvail().y - 120))) {
            ImGui::TableSetupColumn("Ingredient (in the hand)", ImGuiTableColumnFlags_WidthStretch, 2);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 58);
            ImGui::TableSetupColumn("Base", ImGuiTableColumnFlags_WidthStretch, 2);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 16);
            ImGui::TableSetupColumn("Result", ImGuiTableColumnFlags_WidthStretch, 4);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 26);
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableHeadersRow();
            int remove = -1, copy = -1, up = -1, down = -1;

            for (size_t r = 0; r < b.rows.size(); r++) {
                RecipeBook::Row &row = b.rows[r];

                ImGui::TableNextRow();
                ImGui::PushID((int)r);
                ImGui::TableNextColumn();
                /* a selectable under the whole row, only for its right-click menu */
                ImGui::Selectable("##row", false,
                                  ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap,
                                  ImVec2(0, ImGui::GetFrameHeight()));
                if (ImGui::BeginPopupContextItem("##rowmenu")) {
                    ImGui::TextDisabled("Row %d", (int)r + 1);
                    if (ImGui::MenuItem("Duplicate the row")) {
                        copy = (int)r;
                    }
                    if (ImGui::MenuItem("Move up", nullptr, false, r > 0)) {
                        up = (int)r;
                    }
                    if (ImGui::MenuItem("Move down", nullptr, false, r + 1 < b.rows.size())) {
                        down = (int)r;
                    }
                    if (ImGui::MenuItem("Delete the row")) {
                        remove = (int)r;
                    }
                    ImGui::EndPopup();
                }
                ImGui::SameLine();
                commit |= pick_template("ingredient", row.ingredient, ui, true, "(nothing in the hand)", -1);
                ImGui::TableNextColumn();
                ImGui::TextDisabled("use on");
                ImGui::TableNextColumn();
                commit |= pick_template("base", row.base, ui, false, "", -1);
                ImGui::TableNextColumn();
                ImGui::TextDisabled("=");
                ImGui::TableNextColumn();
                commit |= pick_template("result", row.result, ui, true, "(refuses with a text)", -1);
                if (row.result == 0) { /* the text told instead of a result */
                    text_field("##refusal", row.refusal, -1, commit);
                }
                ImGui::TableNextColumn();
                if (ImGui::SmallButton("x")) {
                    remove = (int)r;
                }
                ImGui::PopID();
            }
            ImGui::EndTable();
            if (remove >= 0) {
                b.rows.erase(b.rows.begin() + remove);
                commit = true;
            } else if (copy >= 0) {
                b.rows.insert(b.rows.begin() + copy, b.rows[(size_t)copy]);
                commit = true;
            } else if (up >= 0) {
                std::swap(b.rows[(size_t)up], b.rows[(size_t)up - 1]);
                commit = true;
            } else if (down >= 0) {
                std::swap(b.rows[(size_t)down], b.rows[(size_t)down + 1]);
                commit = true;
            }
        }
        ImGui::Separator();
        if (ui.draft_for != ui.book) {
            ui.draft = RecipeBook::Row();
            ui.draft_for = ui.book;
        }
        ImGui::TextDisabled("A new row");
        ImGui::PushID("draft");
        pick_template("ingredient", ui.draft.ingredient, ui, true, "(nothing in the hand)", 220);
        ImGui::SameLine();
        ImGui::TextDisabled("use on");
        ImGui::SameLine();
        pick_template("base", ui.draft.base, ui, false, "(choose the base)", 220);
        ImGui::SameLine();
        ImGui::TextDisabled("=");
        ImGui::SameLine();
        pick_template("result", ui.draft.result, ui, true, "(refuses with a text)", 220);
        if (ui.draft.result == 0) {
            bool ignored = false;

            text_field("##refusal", ui.draft.refusal, 500, ignored);
            ImGui::SameLine();
        }
        if (ImGui::Button("Add the row")) {
            b.rows.push_back(ui.draft);
            commit = true;
            ui.draft = RecipeBook::Row();
        }
        ImGui::PopID();
    }
    if (commit) {
        std::string err;

        if (!ed.edit_recipes(ui.form, err)) {
            said = err;
        }
        ui.form = map.recipes;
    }
    return said;
}
