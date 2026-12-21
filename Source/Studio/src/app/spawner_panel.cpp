/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/spawner_panel.h"

#include <algorithm>
#include <cctype>
#include "imgui.h"
#include "app/label_above.h"
#include "app/list_table.h"
#include "app/sprite_label.h"
#include "app/template_picker.h"
#include "world/area_names.h"
#include "world/list_order.h"

namespace {

/* what a spawner calls up, in a few words */
std::string summary(const MapData &map, const PlacedItem &p)
{
    const int d = (int)table_int(p.table, "driver");

    if (d == driver::CRYSTAL) {
        return "group " + std::to_string(item_slot(p.table, 0)) + ", keeps " + std::to_string(item_slot(p.table, 1));
    }
    const std::vector<int> nrs = spawned_templates(p.table);

    if (nrs.empty()) {
        return "";
    }
    const Npc *n = char_template(map, nrs[0]);
    std::string s = n ? n->name : "?";

    if (nrs.size() > 1) {
        s += " and " + std::to_string(nrs.size() - 1) + " more";
    }
    return s;
}

/* the mine walls written back into slots 3..9, the list closed by a 0 */
void set_walls(TomlTable &item, const std::vector<std::pair<int, int>> &walls)
{
    for (size_t slot = 3; slot < ITEM_SLOTS; slot++) {
        const size_t i = slot - 3;

        set_item_slot(item, slot, i < walls.size() ? encode_position(walls[i].first, walls[i].second) : 0);
    }
}

} // namespace

/* the slots that say what appears */
bool spawner_spawn_fields(const MapData &map, const SpawnerKind &kind, TomlTable &fields)
{
    bool changed = false;

    for (int i = 0; i < kind.slot_count; i++) {
        const SpawnSlot &s = kind.slots[i];
        int v = (int)item_slot(fields, (size_t)s.slot);

        if (s.kind != SlotKind::CharTemplate) {
            continue;
        }
        ImGui::PushID(s.slot);
        ImGui::TextUnformatted(s.label);
        if (pick_template("##char", char_entries(map), v, "")) {
            set_item_slot(fields, (size_t)s.slot, v);
            /* a mine skull counts its group: take the one of what it spawns */
            if (const Npc *n = char_template(map, v); n && kind.driver == driver::SKULL) {
                set_item_slot(fields, 0, template_group(*n));
            }
            changed = true;
        }
        if (const Npc *n = char_template(map, v)) {
            ImGui::TextDisabled("group %d%s", template_group(*n),
                                n->on_map() ? "  (it also stands on the map and respawns)" : "");
        }
        ImGui::PopID();
    }
    if (!kind.choices) {
        return changed;
    }
    std::vector<int> picks = chosen_templates(fields);
    int remove = -1, added = 0;

    ImGui::Spacing();
    ImGui::TextUnformatted("What it spawns (one of these, at random)");
    if (picks.empty()) {
        ImGui::TextDisabled("built in:");
        for (int nr : spawned_templates(fields)) {
            const Npc *n = char_template(map, nr);

            ImGui::TextDisabled("  %s (%d)", n ? n->name.c_str() : "?", nr);
        }
        if (spawned_templates(fields).empty()) {
            ImGui::TextDisabled("  the server's own random monsters");
        }
    }
    const bool rows = !picks.empty() && begin_list("##choices", {{"Template", 0}, {"", 58}}, false);

    for (size_t c = 0; c < picks.size() && rows; c++) {
        ImGui::PushID(2000 + (int)c);
        ImGui::TableNextRow();
        box_cell();
        if (pick_template("##choice", char_entries(map), picks[c], "")) {
            set_chosen_templates(fields, picks);
            changed = true;
        }
        ImGui::TableNextColumn();
        if (ImGui::SmallButton("Remove")) {
            remove = (int)c;
        }
        ImGui::PopID();
    }
    if (rows) {
        end_list();
    }
    if (remove >= 0) {
        picks.erase(picks.begin() + remove);
        set_chosen_templates(fields, picks);
        changed = true;
    }
    if ((int)picks.size() < kind.choices &&
        pick_template("##addchoice", char_entries(map), added, "add a template...") && added) {
        picks.push_back(added);
        set_chosen_templates(fields, picks);
        changed = true;
    }
    return changed;
}

/* the other slots; `runtime`: the server's own too, as a placed spawner shows them */
bool spawner_option_fields(const MapData &map, const SpawnerKind &kind, TomlTable &fields, bool runtime)
{
    bool changed = false;
    bool any = false;

    for (int i = 0; i < kind.slot_count; i++) {
        const SpawnSlot &s = kind.slots[i];
        int v = (int)item_slot(fields, (size_t)s.slot);

        if (s.kind == SlotKind::CharTemplate || (s.kind == SlotKind::Runtime && !runtime)) {
            continue;
        }
        if (!any && !begin_settings("##options")) {
            return changed;
        }
        any = true;
        ImGui::PushID(s.slot);
        setting_row(s.label);
        switch (s.kind) {
        case SlotKind::ItemTemplate:
            if (pick_template("##item", item_entries(map), v, "none")) {
                set_item_slot(fields, (size_t)s.slot, v);
                changed = true;
            }
            break;
        case SlotKind::Guards: {
            int guards = v ? std::min(v, 3) : 3;

            if (ImGui::SliderInt("##guards", &guards, 1, 3)) {
                set_item_slot(fields, (size_t)s.slot, guards);
            }
            changed |= ImGui::IsItemDeactivatedAfterEdit();
            break;
        }
        case SlotKind::Group:
        case SlotKind::Count:
        case SlotKind::Kind:
        case SlotKind::Seconds:
            ImGui::InputInt("##n", &v, 1, 10);
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                set_item_slot(fields, (size_t)s.slot, std::max(v, 0));
                changed = true;
            }
            if (s.kind == SlotKind::Group) {
                int members = 0;

                for (const Npc &n : map.npcs) {
                    members += !n.deleted && template_group(n) == v && v != 0;
                }
                char hint[96];

                snprintf(hint, sizeof(hint), "%d character templates are in group %d", members, v);
                cell_hint(hint);
            }
            if (s.kind == SlotKind::Seconds) {
                char hint[96];

                if (v) {
                    snprintf(hint, sizeof(hint), "about %.1f minutes each, on average", v / 60.0);
                } else {
                    snprintf(hint, sizeof(hint), "0: the built-in pace, about %d minutes",
                             kind.driver == driver::SPIDERWEB ? 14 : 5);
                }
                cell_hint(hint);
            }
            break;
        case SlotKind::Runtime:
            ImGui::TextDisabled("%d", v);
            break;
        case SlotKind::CharTemplate:
            break;
        }
        ImGui::PopID();
    }
    if (any) {
        end_list();
    }
    return changed;
}

void spawner_list(Editor &ed, const MapData &map, ItemUi &ui, SpawnerUi &spawners)
{
    if (ImGui::Button("Add a new spawner...", ImVec2(-1, 0))) {
        spawners.wizard.frame.start();
    }
    spawner_wizard(ed, map, ui, spawners.wizard);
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
    ImGui::InputTextWithHint("##spawnfilter", "filter by name, number, place or what it spawns", ui.filter,
                             sizeof(ui.filter));
    ImGui::Checkbox("Only spawners with a problem", &spawners.problems_only);
    const std::string want = lower_text(ui.filter);
    int count = 0;
    const SpawnerKind *kinds = spawner_kinds(count);
    size_t total = 0;

    for (const PlacedItem &p : map.items) {
        total += !p.deleted && family_of(p.table) == ItemFamily::Spawner;
    }
    ImGui::TextDisabled("%zu spawners", total);
    ImGui::BeginChild("##spawners");
    for (int k = 0; k < count; k++) {
        std::vector<int> rows;

        for (size_t i = 0; i < map.items.size(); i++) {
            const PlacedItem &p = map.items[i];

            if (p.deleted || table_int(p.table, "driver") != kinds[k].driver) {
                continue;
            }
            if (spawners.problems_only && spawner_problems(map, p.table).empty()) {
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
        if (!begin_list("##rows", {{"Name", -2}, {"At", 70}, {"Makes", 0}}, false)) {
            continue;
        }
        ImGuiListClipper clip;

        clip.Begin((int)rows.size());
        while (clip.Step()) {
            for (int r = clip.DisplayStart; r < clip.DisplayEnd; r++) {
                const PlacedItem &p = map.items[(size_t)rows[(size_t)r]];
                const bool bad = !spawner_problems(map, p.table).empty();
                char label[220], at[32];

                snprintf(label, sizeof(label), "%s%s", bad ? "! " : "", p.name.c_str());
                snprintf(at, sizeof(at), "(%d,%d)", p.x, p.y);
                ImGui::PushID(p.number);
                if (bad) {
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 0.4f, 0.3f, 1));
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

ItemPanelResult spawner_form(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui, SpawnerUi &spawners)
{
    ItemPanelResult out;

    if (ui.selected >= (int)map.items.size() || (ui.selected >= 0 && map.items[(size_t)ui.selected].deleted)) {
        ui.selected = -1;
    }
    if (ui.armed >= 0 && ui.armed < (int)map.item_templates.size()) {
        const ItemTemplate &t = map.item_templates[(size_t)ui.armed];

        ImGui::TextColored(ImVec4(0.5f, 1, 0.5f, 1), "Click the map to place: %s (%d)", t.name.c_str(), t.number);
        same_line_if_fits("Stop");
        if (ImGui::SmallButton("Stop")) {
            ui.armed = -1;
        }
    }
    if (ui.selected < 0) {
        spawners.picking_slot = -1;
        ImGui::TextWrapped("Click a spawner on the map or in the list.");
        return out;
    }
    PlacedItem &it = map.items[(size_t)ui.selected];
    const SpawnerKind *kind = spawner_kind((int)table_int(it.table, "driver"));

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
        bool edited = spawner_spawn_fields(map, *kind, ui.form);

        edited |= spawner_option_fields(map, *kind, ui.form, true);
        if (edited) {
            apply();
        }
        if (kind->position_slot >= 0) {
            std::vector<std::pair<int, int>> walls = mine_wall_tiles(ui.form);
            int remove = -1;

            ImGui::Spacing();
            ImGui::TextUnformatted("Mine walls that must stand for it to spawn");
            for (size_t w = 0; w < walls.size(); w++) {
                const bool stands = mine_wall_stands(map, walls[w].first, walls[w].second);
                const int slot = (int)w + kind->position_slot;

                ImGui::PushID(1000 + slot);
                ImGui::TextColored(stands ? ImVec4(0.5f, 1, 0.5f, 1) : ImVec4(1, 0.5f, 0.4f, 1), "%d, %d%s",
                                   walls[w].first, walls[w].second, stands ? "" : "  (gone)");
                ImGui::SameLine();
                if (ImGui::SmallButton(spawners.picking_slot == slot ? "click the map..." : "Pick")) {
                    spawners.picking_slot = spawners.picking_slot == slot ? -1 : slot;
                }
                same_line_if_fits("Remove");
                if (ImGui::SmallButton("Remove")) {
                    remove = (int)w;
                }
                ImGui::PopID();
            }
            if (remove >= 0) {
                walls.erase(walls.begin() + remove);
                set_walls(ui.form, walls);
                spawners.picking_slot = -1;
                apply();
            }
            if (walls.size() < ITEM_SLOTS - (size_t)kind->position_slot && ImGui::SmallButton("Add a mine wall")) {
                walls.push_back({it.x, it.y}); /* a place holder until the click says where */
                set_walls(ui.form, walls);
                spawners.picking_slot = (int)walls.size() - 1 + kind->position_slot;
                apply();
            }
        }
    }
    for (const std::string &why : spawner_problems(map, it.table)) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 0.5f, 0.4f, 1));
        ImGui::TextWrapped("%s", why.c_str());
        ImGui::PopStyleColor();
    }
    int px, py;

    if (spawn_place(map, it.table, px, py)) {
        ImGui::Spacing();
        ImGui::TextDisabled("It appears at %d, %d (the character's own place).", px, py);
    }
    ImGui::Spacing();
    form_preview(store, ui.form, form_sprite(ui.form));
    if (ImGui::CollapsingHeader("All fields") && item_fields(map, ui)) {
        apply();
    }
    return out;
}

void spawner_overlay(const MapData &map, int selected_item, MapView &view)
{
    for (size_t i = 0; i < map.items.size(); i++) {
        const PlacedItem &p = map.items[i];
        const int d = (int)table_int(p.table, "driver");

        if (p.deleted || family_of(p.table) != ItemFamily::Spawner) {
            continue;
        }
        const bool chosen = (int)i == selected_item;
        const bool few = d == driver::SPAWN || d == driver::SKULL || d == driver::CRYSTAL || d == driver::PRISONER;

        if (few || chosen) {
            view.tags.push_back({p.x, p.y, summary(map, p), 255, 170, 90});
        }
        if (!chosen) { /* lines only for the selected one */
            continue;
        }
        int x, y;

        if (spawn_place(map, p.table, x, y)) {
            view.wires.push_back({p.x, p.y, x, y, 255, 170, 90, true});
            view.rings.push_back({x, y, 255, 170, 90});
        }
        for (const auto &w : mine_wall_tiles(p.table)) {
            const bool stands = mine_wall_stands(map, w.first, w.second);
            const Uint8 r = stands ? 120 : 255, g = stands ? 220 : 90, b = stands ? 120 : 80;

            view.wires.push_back({p.x, p.y, w.first, w.second, r, g, b, true});
            view.rings.push_back({w.first, w.second, r, g, b});
        }
    }
}
