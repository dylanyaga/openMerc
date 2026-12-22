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
#include "app/loot_panel.h"

#include <algorithm>
#include <cmath>
#include "imgui.h"
#include "app/item_form.h"
#include "app/list_table.h"
#include "app/sprite_label.h"
#include "app/template_picker.h"

namespace {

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

std::vector<KindName> kind_names()
{
    int count = 0;
    const LootKind *kinds = loot_kinds(count);
    std::vector<KindName> out;

    for (int k = 0; k < count; k++) {
        out.push_back({kinds[k].driver, kinds[k].name, kinds[k].what});
    }
    return out;
}

void content_step(const MapData &map, int driver, TomlTable &fields)
{
    loot_give_fields(map, *loot_kind(driver), fields);
}

void settings_step(const MapData &map, int driver, TomlTable &fields)
{
    const LootKind &kind = *loot_kind(driver);

    if (kind.needs_slot < 0 && kind.personal_slot < 0) {
        ImGui::TextDisabled("This kind has nothing more to set.");
    }
    loot_option_fields(map, kind, fields);
}

std::vector<std::string> contents(const MapData &map, const TomlTable &fields)
{
    std::vector<std::string> out;

    for (const Prize &p : prizes(fields)) {
        const std::string chance = std::to_string((int)std::lround(p.chance * 100)) + "%  ";

        if (p.type == Prize::Type::Item) {
            const ItemTemplate *t = item_template_of(map, p.item);

            out.push_back(chance + (t ? t->name : "?") + " (" + std::to_string(p.item) + ")");
        } else if (p.type == Prize::Type::Gold) {
            out.push_back(std::to_string(p.gold) + " gold");
        } else {
            out.push_back(chance + "nothing");
        }
    }
    return out;
}

} // namespace

const KindFamily LOOT_FAMILY = {
        .kinds = kind_names(),
        .summary = summary,
        .problems = loot_problems,
        .add = "Add new loot...",
        .filter_hint = "filter by name, number, place or what it gives",
        .problems_only = "Only the ones with a problem",
        .plural = "item givers",
        .summary_title = "Gives",
        .wizard_title = "Add new loot",
        .content_step = "What it gives",
        .content = content_step,
        .settings = settings_step,
        .contents_title = "Gives:",
        .contents = contents,
        .note = [](int) -> const char * { return nullptr; },
        .checked_from = KIND_STEP_SETTINGS, /* the item it needs in the hand is set there */
};

ItemPanelResult loot_form(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui)
{
    ItemForm form(ed, map, store, ui);

    armed_template(map, ui);
    if (!form.selected("Click a chest, flower or other item giver on the map or in the list.")) {
        return form.out;
    }
    const PlacedItem &it = form.item();
    const LootKind *kind = loot_kind((int)table_int(it.table, "driver"));

    if (!form.heading(kind ? kind->name : "")) {
        return form.out;
    }
    if (kind) {
        dim_text(std::string(kind->what) + ".");
        ImGui::Spacing();
        bool edited = loot_give_fields(map, *kind, ui.form);

        edited |= loot_option_fields(map, *kind, ui.form);
        if (edited) {
            form.apply();
        }
        form.walls("Mine walls that must stand for it to come back");
    }
    for (const std::string &why : loot_problems(map, it.table)) {
        coloured_text(BAD, why);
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
    form.look_and_fields();
    return form.out;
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
        mine_wall_wires(map, p, view);
    }
}
