/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/loot_panel.h"

#include <algorithm>
#include "imgui.h"
#include "app/label_above.h"
#include "app/list_table.h"
#include "app/sprite_label.h"
#include "app/template_picker.h"
#include "world/area_names.h"
#include "world/list_order.h"
#include "world/spawners.h"

namespace {

const ImVec4 GOOD(0.5f, 1, 0.5f, 1), BAD(1, 0.5f, 0.4f, 1);

int sprite_of(const ItemTemplate *t)
{
    const TomlValue *sp = t ? table_find(t->table, "sprite") : nullptr;

    return sp && !sp->array.empty() ? (int)sp->array[0].integer : 0;
}

std::string name_of(const MapData &map, int number)
{
    const ItemTemplate *t = item_template_of(map, number);

    return t ? t->name : "no template " + std::to_string(number);
}

/* what an item giver gives, in a few words */
std::string summary(const MapData &map, const PlacedItem &p)
{
    const std::vector<Prize> all = prizes(p.table);
    const LootKind *k = loot_kind((int)table_int(p.table, "driver"));

    if (!k) {
        return "";
    }
    if (k->mode == LootMode::Gold) {
        return std::to_string(item_slot(p.table, 0)) + " gold";
    }
    std::string s;
    size_t items = 0;

    for (const Prize &x : all) {
        if (x.type != Prize::Type::Item) {
            continue;
        }
        if (!items++) {
            s = name_of(map, x.item);
        }
    }
    if (items > 1) {
        s += " and " + std::to_string(items - 1) + " more";
    }
    return s;
}

/* a mine wall's tile written back into the slots from `first`, the list closed by a 0 */
void set_walls(TomlTable &item, size_t first, const std::vector<std::pair<int, int>> &walls)
{
    for (size_t slot = first; slot < ITEM_SLOTS; slot++) {
        const size_t i = slot - first;

        set_item_slot(item, slot, i < walls.size() ? encode_position(walls[i].first, walls[i].second) : 0);
    }
}

} // namespace

bool loot_give_fields(const MapData &map, const LootKind &kind, TomlTable &fields)
{
    const std::vector<PickEntry> items = item_entries(map);
    bool changed = false;

    switch (kind.mode) {
    case LootMode::Single: {
        int v = (int)item_slot(fields, 0);

        ImGui::TextUnformatted("gives");
        if (pick_template("##gives", items, v, "")) {
            set_item_slot(fields, 0, v);
            changed = true;
        }
        break;
    }
    case LootMode::Pool: {
        std::vector<int> pool = pool_templates(fields);
        int remove = -1;
        const auto write = [&]() {
            for (size_t s = 0; s < ITEM_SLOTS; s++) {
                set_item_slot(fields, s, s < pool.size() ? pool[s] : 0);
            }
            changed = true;
        };

        const bool rows = !pool.empty() && begin_list("##pool", {{"One of these, at random", 0}, {"", 58}}, false);

        for (size_t i = 0; i < pool.size() && rows; i++) {
            ImGui::PushID((int)i);
            int v = pool[i];

            ImGui::TableNextRow();
            box_cell();
            if (pick_template("##entry", items, v, "")) {
                pool[i] = v;
                write();
            }
            ImGui::TableNextColumn();
            if (ImGui::SmallButton("Remove")) {
                remove = (int)i;
            }
            ImGui::PopID();
        }
        if (rows) {
            end_list();
        } else if (pool.empty()) {
            ImGui::TextDisabled("one of these, at random: nothing yet");
        }
        if (remove >= 0) {
            pool.erase(pool.begin() + remove);
            write();
        }
        if (pool.size() < ITEM_SLOTS && ImGui::SmallButton("Add an item")) {
            set_item_slot(fields, pool.size(), items.empty() ? 0 : items[0].number);
            changed = true;
        }
        break;
    }
    case LootMode::Gold: {
        int v = (int)item_slot(fields, 0);

        ImGui::TextUnformatted("gold it hands out");
        ImGui::SetNextItemWidth(110);
        if (ImGui::InputInt("##gold", &v, 10, 100)) {
            set_item_slot(fields, 0, std::max(v, 0));
        }
        changed = ImGui::IsItemDeactivatedAfterEdit();
        break;
    }
    }
    return changed;
}

bool loot_option_fields(const MapData &map, const LootKind &kind, TomlTable &fields)
{
    bool changed = false;

    if (kind.needs_slot >= 0) {
        const std::vector<PickEntry> items = item_entries(map);
        int v = (int)item_slot(fields, (size_t)kind.needs_slot);

        ImGui::Spacing();
        ImGui::TextUnformatted("it needs this item in the hand");
        if (pick_template("##needs", items, v, "none")) {
            set_item_slot(fields, (size_t)kind.needs_slot, v);
            changed = true;
        }
    }
    if (kind.personal_slot >= 0) {
        bool v = item_slot(fields, (size_t)kind.personal_slot) != 0;

        ImGui::Spacing();
        if (ImGui::Checkbox("The item is bound to whoever takes it", &v)) {
            set_item_slot(fields, (size_t)kind.personal_slot, v);
            changed = true;
        }
    }
    return changed;
}

void loot_list(Editor &ed, const MapData &map, ItemUi &ui, LootUi &loot)
{
    if (ImGui::Button("Add new loot...", ImVec2(-1, 0))) {
        loot.wizard.frame.start();
    }
    loot_wizard(ed, map, ui, loot.wizard);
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
        return;
    }
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##lootfilter", "filter by name, number, place or what it gives", ui.filter,
                             sizeof(ui.filter));
    ImGui::Checkbox("Only the ones with a problem", &loot.problems_only);
    const std::string want = lower_text(ui.filter);
    int count = 0;
    const LootKind *kinds = loot_kinds(count);
    size_t total = 0;

    for (const PlacedItem &p : map.items) {
        total += !p.deleted && family_of(p.table) == ItemFamily::Loot;
    }
    ImGui::TextDisabled("%zu item givers", total);
    ImGui::BeginChild("##loot");
    for (int k = 0; k < count; k++) {
        std::vector<int> rows;

        for (size_t i = 0; i < map.items.size(); i++) {
            const PlacedItem &p = map.items[i];

            if (p.deleted || table_int(p.table, "driver") != kinds[k].driver) {
                continue;
            }
            if (loot.problems_only && loot_problems(map, p.table).empty()) {
                continue;
            }
            if (!want.empty() && lower_text(p.name).find(want) == std::string::npos &&
                lower_text(summary(map, p)).find(want) == std::string::npos && std::to_string(p.number) != want &&
                (std::to_string(p.x) + "," + std::to_string(p.y)) != want) {
                continue;
            }
            rows.push_back((int)i);
        }
        if (rows.empty()) {
            continue;
        }
        sort_rows_by_name(map.items, rows);
        const std::string title = std::string(kinds[k].name) + " (" + std::to_string(rows.size()) + ")";

        if (!want.empty()) {
            ImGui::SetNextItemOpen(true);
        }
        if (!ImGui::CollapsingHeader((title + "###" + kinds[k].name).c_str())) {
            continue;
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", kinds[k].what);
        }
        if (!begin_list("##rows", {{"Name", -2}, {"At", 70}, {"Gives", 0}}, false)) {
            continue;
        }
        ImGuiListClipper clip;

        clip.Begin((int)rows.size());
        while (clip.Step()) {
            for (int r = clip.DisplayStart; r < clip.DisplayEnd; r++) {
                const PlacedItem &p = map.items[(size_t)rows[(size_t)r]];
                const bool bad = !loot_problems(map, p.table).empty();
                char label[220], at[32];

                snprintf(label, sizeof(label), "%s%s", bad ? "! " : "", p.name.c_str());
                snprintf(at, sizeof(at), "(%d,%d)", p.x, p.y);
                ImGui::PushID(p.number);
                if (bad) {
                    ImGui::PushStyleColor(ImGuiCol_Text, BAD);
                }
                if (list_row(label, ui.selected == rows[(size_t)r])) {
                    ui.selected = rows[(size_t)r];
                    ui.go_to = true;
                }
                list_cell(at);
                list_cell(summary(map, p).c_str());
                if (bad) {
                    ImGui::PopStyleColor();
                }
                ImGui::PopID();
            }
        }
        end_list();
    }
    ImGui::EndChild();
}

ItemPanelResult loot_form(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui, LootUi &loot)
{
    ItemPanelResult out;

    if (ui.selected >= (int)map.items.size() || (ui.selected >= 0 && map.items[(size_t)ui.selected].deleted)) {
        ui.selected = -1;
    }
    if (ui.armed >= 0 && ui.armed < (int)map.item_templates.size()) {
        const ItemTemplate &t = map.item_templates[(size_t)ui.armed];

        ImGui::TextColored(GOOD, "Click the map to place: %s (%d)", t.name.c_str(), t.number);
        same_line_if_fits("Stop");
        if (ImGui::SmallButton("Stop")) {
            ui.armed = -1;
        }
    }
    if (ui.selected < 0) {
        loot.picking_slot = -1;
        ImGui::TextWrapped("Click a chest, flower or other item giver on the map or in the list.");
        return out;
    }
    PlacedItem &it = map.items[(size_t)ui.selected];
    const LootKind *kind = loot_kind((int)table_int(it.table, "driver"));

    follow_item(ui, it);
    ImGui::Text("%s", it.name.c_str());
    ImGui::TextDisabled("item %d at %d, %d  %s", it.number, it.x, it.y, area_names_at(map.areas, it.x, it.y).c_str());
    if (kind) {
        ImGui::TextDisabled("%s", kind->name);
    }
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
    if (kind) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextWrapped("%s.", kind->what);
        ImGui::PopStyleColor();
        ImGui::Spacing();
        if (loot_give_fields(map, *kind, ui.form)) {
            apply();
        }
        if (loot_option_fields(map, *kind, ui.form)) {
            apply();
        }
        if (kind->walls_slot >= 0) {
            std::vector<std::pair<int, int>> walls = loot_walls(ui.form);
            int remove = -1;
            const size_t first = (size_t)kind->walls_slot;

            ImGui::Spacing();
            ImGui::TextUnformatted("Mine walls that must stand for it to come back");
            for (size_t w = 0; w < walls.size(); w++) {
                const bool stands = mine_wall_stands(map, walls[w].first, walls[w].second);
                const int slot = (int)(w + first);

                ImGui::PushID(1000 + slot);
                ImGui::TextColored(stands ? GOOD : BAD, "%d, %d%s", walls[w].first, walls[w].second,
                                   stands ? "" : "  (gone)");
                ImGui::SameLine();
                if (ImGui::SmallButton(loot.picking_slot == slot ? "click the map..." : "Pick")) {
                    loot.picking_slot = loot.picking_slot == slot ? -1 : slot;
                }
                same_line_if_fits("Remove");
                if (ImGui::SmallButton("Remove")) {
                    remove = (int)w;
                }
                ImGui::PopID();
            }
            if (remove >= 0) {
                walls.erase(walls.begin() + remove);
                set_walls(ui.form, first, walls);
                loot.picking_slot = -1;
                apply();
            }
            if (walls.size() < ITEM_SLOTS - first && ImGui::SmallButton("Add a mine wall")) {
                walls.push_back({it.x, it.y}); /* a place holder until the click says where */
                set_walls(ui.form, first, walls);
                loot.picking_slot = (int)(walls.size() - 1 + first);
                apply();
            }
        }
    }
    for (const std::string &why : loot_problems(map, it.table)) {
        ImGui::PushStyleColor(ImGuiCol_Text, BAD);
        ImGui::TextWrapped("%s", why.c_str());
        ImGui::PopStyleColor();
    }
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextUnformatted("What it can give");
    const std::vector<Prize> all = prizes(it.table);

    for (size_t n = 0; n < all.size(); n++) {
        const Prize &p = all[n];
        char chance[24];

        if (p.chance >= 0.9995) {
            snprintf(chance, sizeof(chance), "always");
        } else if (p.chance < 0.01) {
            snprintf(chance, sizeof(chance), "%.2f%%", p.chance * 100);
        } else {
            snprintf(chance, sizeof(chance), "%.0f%%", p.chance * 100);
        }
        ImGui::PushID((int)n + 5000);
        if (p.type == Prize::Type::Item) {
            const ItemTemplate *t = item_template_of(map, p.item);

            sprite_chip(store, sprite_of(t), t ? t->name.c_str() : "?", 28);
            ImGui::SameLine();
            ImGui::Text("%s%s", chance, p.random_stats ? "  random stats" : "");
        } else if (p.type == Prize::Type::Gold) {
            ImGui::Text("%s  %d gold", chance, p.gold);
        } else {
            ImGui::TextDisabled("%s  nothing", chance);
        }
        ImGui::PopID();
    }
    ImGui::Spacing();
    form_preview(store, ui.form, form_sprite(ui.form));
    if (ImGui::CollapsingHeader("All fields") && item_fields(map, ui)) {
        apply();
    }
    return out;
}

void loot_overlay(const MapData &map, int selected_item, MapView &view)
{
    for (size_t i = 0; i < map.items.size(); i++) {
        const PlacedItem &p = map.items[i];
        const int d = (int)table_int(p.table, "driver");

        if (p.deleted || family_of(p.table) != ItemFamily::Loot) {
            continue;
        }
        const bool chosen = (int)i == selected_item;
        /* the plain chests, flowers and treasure chests are hundreds: only the selected one is labelled */
        const bool rare = d != driver::CREATEITEM && d != driver::TREASURECHEST && d != driver::GOLDCHEST;

        if (rare || chosen) {
            view.tags.push_back({p.x, p.y, summary(map, p), 255, 215, 120});
        }
        if (!chosen) {
            continue;
        }
        for (const auto &w : loot_walls(p.table)) {
            const bool stands = mine_wall_stands(map, w.first, w.second);
            const Uint8 r = stands ? 120 : 255, g = stands ? 220 : 90, b = stands ? 120 : 80;

            view.wires.push_back({p.x, p.y, w.first, w.second, r, g, b, true});
            view.rings.push_back({w.first, w.second, r, g, b});
        }
    }
}
