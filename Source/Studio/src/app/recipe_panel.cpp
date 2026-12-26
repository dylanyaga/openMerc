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
static_assert(std::size(BOOK_TITLES) == std::size(BOOK_HELP), "each book has its title and its help");

const char *const EMPTY_HAND = "(nothing in the hand)", *const REFUSES = "(refuses with a text)";

/* the book's title, or for one without a title here the name of its file */
const char *book_title(const std::vector<Recipes::Named> &books, int book)
{
    return book < (int)std::size(BOOK_TITLES) ? BOOK_TITLES[book] : books[(size_t)book].name;
}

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
            snprintf(text, sizeof(text), "%s  (%zu)", book_title(books, i), books[(size_t)i].book->rows.size());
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
    if (ui.book < (int)std::size(BOOK_HELP)) {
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

namespace {

/* what a soulstone can put its power into; true when it changed */
bool soulstone_editor(RecipeUi &ui)
{
    std::set<int> &equipment = ui.form.soulstone_equipment;
    bool commit = false;
    int remove = -1, index = 0, add = 0;

    ImGui::TextUnformatted("Soulstone equipment");
    ImGui::Separator();
    for (int number : equipment) {
        ImGui::PushID(index++);
        if (ImGui::SmallButton("x")) {
            remove = number;
        }
        ImGui::SameLine();
        ImGui::TextUnformatted(label_of(ui, number, "").c_str());
        ImGui::PopID();
    }
    if (remove >= 0) {
        equipment.erase(remove);
        commit = true;
    }
    ImGui::Separator();
    if (pick_template("add", add, ui, false, "", 320) && add > 0) {
        equipment.insert(add);
        commit = true;
    }
    ImGui::SameLine();
    ImGui::TextDisabled("add an item");
    return commit;
}

/* what is told when no row fits, and in which of the log's fonts; true when it changed */
bool miss_editor(RecipeBook &b)
{
    bool commit = false;

    ImGui::TextDisabled("Miss text (told when no row fits)");
    text_field("##miss", b.miss, -1, commit);
    ImGui::SetNextItemWidth(90);
    ImGui::InputInt("log font", &b.font, 0);
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        b.font = std::clamp(b.font, 0, 3);
        commit = true;
    }
    return commit;
}

/* what a row's menu or its x asks for */
struct RowWish {
    enum class What {
        nothing,
        remove,
        up,
        down
    } what = What::nothing;
    size_t row = 0;
};

/* the row's right-click menu, on a selectable under the whole row that is there only for it */
void row_menu(const std::vector<RecipeBook::Row> &rows, size_t r, RecipeUi &ui, RowWish &wish)
{
    ImGui::Selectable("##row", false, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap,
                      ImVec2(0, ImGui::GetFrameHeight()));
    if (!ImGui::BeginPopupContextItem("##rowmenu")) {
        return;
    }
    ImGui::TextDisabled("Row %d", (int)r + 1);
    if (ImGui::MenuItem("Copy it into the new row below")) { /* the same two items twice are refused: change it first */
        ui.draft = rows[r];
    }
    if (ImGui::MenuItem("Move up", nullptr, false, r > 0)) {
        wish = {RowWish::What::up, r};
    }
    if (ImGui::MenuItem("Move down", nullptr, false, r + 1 < rows.size())) {
        wish = {RowWish::What::down, r};
    }
    if (ImGui::MenuItem("Delete the row")) {
        wish = {RowWish::What::remove, r};
    }
    ImGui::EndPopup();
}

/* does what was asked for; false when nothing was */
bool grant(const RowWish &wish, std::vector<RecipeBook::Row> &rows)
{
    const auto at = rows.begin() + (std::ptrdiff_t)wish.row;

    switch (wish.what) {
    case RowWish::What::nothing:
        return false;
    case RowWish::What::remove:
        rows.erase(at);
        break;
    case RowWish::What::up:
        std::iter_swap(at, at - 1);
        break;
    case RowWish::What::down:
        std::iter_swap(at, at + 1);
        break;
    }
    return true;
}

/* the cells of one row: ingredient, base, result or refusal, x; true when a value of it changed */
bool row_cells(std::vector<RecipeBook::Row> &rows, size_t r, RecipeUi &ui, RowWish &wish)
{
    RecipeBook::Row &row = rows[r];
    bool commit = false;

    ImGui::TableNextColumn();
    row_menu(rows, r, ui, wish);
    ImGui::SameLine();
    commit |= pick_template("ingredient", row.ingredient, ui, true, EMPTY_HAND, -1);
    ImGui::TableNextColumn();
    ImGui::TextDisabled("use on");
    ImGui::TableNextColumn();
    commit |= pick_template("base", row.base, ui, false, "", -1);
    ImGui::TableNextColumn();
    ImGui::TextDisabled("=");
    ImGui::TableNextColumn();
    commit |= pick_template("result", row.result, ui, true, REFUSES, -1);
    if (row.result == 0) { /* the text told instead of a result: there must be one, so it begins with this */
        if (row.refusal.empty()) {
            row.refusal = "That does not work.";
        }
        text_field("##refusal", row.refusal, -1, commit);
    }
    ImGui::TableNextColumn();
    if (ImGui::SmallButton("x")) {
        wish = {RowWish::What::remove, r};
    }
    return commit;
}

/* the book's rows; true when they changed */
bool rows_table(RecipeBook &b, RecipeUi &ui)
{
    if (!ImGui::BeginTable("##rows", 6,
                           ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollY |
                                   ImGuiTableFlags_Resizable,
                           ImVec2(0, ImGui::GetContentRegionAvail().y - 120))) {
        return false;
    }
    ImGui::TableSetupColumn("Ingredient (in the hand)", ImGuiTableColumnFlags_WidthStretch, 2);
    ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 58);
    ImGui::TableSetupColumn("Base", ImGuiTableColumnFlags_WidthStretch, 2);
    ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 16);
    ImGui::TableSetupColumn("Result", ImGuiTableColumnFlags_WidthStretch, 4);
    ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 26);
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableHeadersRow();
    RowWish wish;
    bool commit = false;

    for (size_t r = 0; r < b.rows.size(); r++) {
        ImGui::TableNextRow();
        ImGui::PushID((int)r);
        commit |= row_cells(b.rows, r, ui, wish);
        ImGui::PopID();
    }
    ImGui::EndTable();
    return grant(wish, b.rows) || commit;
}

/* the row about to be added, below the table; true when it is to be */
bool new_row(RecipeBook &b, RecipeUi &ui)
{
    RecipeBook::Row &draft = ui.draft;

    ImGui::TextDisabled("A new row");
    ImGui::PushID("draft");
    pick_template("ingredient", draft.ingredient, ui, true, EMPTY_HAND, 220);
    ImGui::SameLine();
    ImGui::TextDisabled("use on");
    ImGui::SameLine();
    pick_template("base", draft.base, ui, false, "(choose the base)", 220);
    ImGui::SameLine();
    ImGui::TextDisabled("=");
    ImGui::SameLine();
    pick_template("result", draft.result, ui, true, REFUSES, 220);
    if (draft.result == 0) {
        bool ignored = false;

        text_field("##refusal", draft.refusal, 500, ignored);
        ImGui::SameLine();
    }
    const bool added = ImGui::Button("Add the row");

    ImGui::PopID();
    if (added) {
        b.rows.push_back(draft);
    }
    return added;
}

/* what was done to a page in this frame */
enum class Edit {
    none,
    changed,
    added /* a new row */
};

Edit book_editor(const char *title, RecipeBook &b, RecipeUi &ui)
{
    if (ui.draft_for != ui.book) { /* a draft belongs to its book */
        ui.draft = RecipeBook::Row();
        ui.draft_for = ui.book;
    }
    ImGui::Text("%s", title);
    ImGui::Separator();
    bool commit = miss_editor(b);

    ImGui::Separator();
    commit |= rows_table(b, ui);
    ImGui::Separator();
    if (new_row(b, ui)) {
        return Edit::added;
    }
    return commit ? Edit::changed : Edit::none;
}

} // namespace

std::string recipe_editor(Editor &ed, const MapData &map, RecipeUi &ui)
{
    std::string said;

    build_templates(map, ui);
    if (!ui.form_ready || !ImGui::IsAnyItemActive()) { /* follow undo, redo and loading, but not what is being typed */
        ui.form = map.recipes;
        ui.form_ready = true;
    }
    const std::vector<Recipes::Named> books = ui.form.books();
    const int n = (int)books.size();

    ui.book = std::clamp(ui.book, 0, n);
    const Edit done = ui.book < n            ? book_editor(book_title(books, ui.book), *books[(size_t)ui.book].book, ui)
                      : soulstone_editor(ui) ? Edit::changed
                                             : Edit::none;

    if (done != Edit::none) {
        if (ed.edit_recipes(ui.form, said) && done == Edit::added) {
            ui.draft = RecipeBook::Row(); /* a refused one stays, to be put right */
        }
        ui.form = map.recipes;
    }
    return said;
}
