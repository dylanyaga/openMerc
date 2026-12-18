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
#include "app/sprite_label.h"
#include "world/area_names.h"

namespace {

std::string lower_text(std::string s)
{
    for (char &c : s) {
        c = (char)std::tolower((unsigned char)c);
    }
    return s;
}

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

struct Entry {
    int number;
    const std::string *name;
};

/* a combo that lists `all` by name, with a filter; `number` is what is chosen (0 may mean none) */
bool picker(const char *id, const std::vector<Entry> &all, int &number, const char *none)
{
    bool changed = false;
    std::string shown = none;

    for (const Entry &e : all) {
        if (e.number == number) {
            shown = *e.name + " (" + std::to_string(number) + ")";
        }
    }
    if (number && shown == none) {
        shown = "no template " + std::to_string(number);
    }
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo(id, shown.c_str(), ImGuiComboFlags_HeightLarge)) {
        static char filter[64];

        if (ImGui::IsWindowAppearing()) {
            filter[0] = 0;
            ImGui::SetKeyboardFocusHere();
        }
        ImGui::InputTextWithHint("##pickfilter", "filter by name or number", filter, sizeof(filter));
        const std::string want = lower_text(filter);
        std::vector<const Entry *> rows;

        if (none[0] && ImGui::Selectable(none, number == 0)) {
            number = 0;
            changed = true;
        }
        for (const Entry &e : all) {
            if (want.empty() || lower_text(*e.name).find(want) != std::string::npos ||
                std::to_string(e.number) == want) {
                rows.push_back(&e);
            }
        }
        ImGuiListClipper clip;

        clip.Begin((int)rows.size());
        while (clip.Step()) {
            for (int i = clip.DisplayStart; i < clip.DisplayEnd; i++) {
                const std::string row = std::to_string(rows[(size_t)i]->number) + "  " + *rows[(size_t)i]->name;

                if (ImGui::Selectable(row.c_str(), rows[(size_t)i]->number == number)) {
                    number = rows[(size_t)i]->number;
                    changed = true;
                }
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

std::vector<Entry> char_entries(const MapData &map)
{
    std::vector<Entry> out;

    for (const Npc &n : map.npcs) {
        if (!n.deleted) {
            out.push_back({n.number, &n.name});
        }
    }
    return out;
}

std::vector<Entry> item_entries(const MapData &map)
{
    std::vector<Entry> out;

    for (const ItemTemplate &t : map.item_templates) {
        if (!t.deleted) {
            out.push_back({t.number, &t.name});
        }
    }
    return out;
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

void spawner_list(Editor &ed, const MapData &map, ItemUi &ui, SpawnerUi &spawners)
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
        const std::string title = std::string(kinds[k].name) + " (" + std::to_string(rows.size()) + ")";

        ImGui::SetNextItemOpen(!want.empty() || rows.size() <= 12, ImGuiCond_Once);
        if (!ImGui::CollapsingHeader(title.c_str())) {
            continue;
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", kinds[k].what);
        }
        ImGuiListClipper clip;

        clip.Begin((int)rows.size());
        while (clip.Step()) {
            for (int r = clip.DisplayStart; r < clip.DisplayEnd; r++) {
                const PlacedItem &p = map.items[(size_t)rows[(size_t)r]];
                const bool bad = !spawner_problems(map, p.table).empty();
                char label[220];

                snprintf(label, sizeof(label), "%s%s  (%d,%d)  %s", bad ? "! " : "", p.name.c_str(), p.x, p.y,
                         summary(map, p).c_str());
                ImGui::PushID(p.number);
                if (bad) {
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 0.4f, 0.3f, 1));
                }
                if (ImGui::Selectable(label, ui.selected == rows[(size_t)r])) {
                    ui.selected = rows[(size_t)r];
                    ui.go_to = true;
                }
                if (bad) {
                    ImGui::PopStyleColor();
                }
                ImGui::PopID();
            }
        }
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
        ImGui::SameLine();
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
    ImGui::SameLine();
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
        for (int i = 0; i < kind->slot_count; i++) {
            const SpawnSlot &s = kind->slots[i];
            int v = (int)item_slot(ui.form, (size_t)s.slot);

            ImGui::PushID(s.slot);
            ImGui::TextUnformatted(s.label);
            switch (s.kind) {
            case SlotKind::CharTemplate:
                if (picker("##char", char_entries(map), v, "")) {
                    set_item_slot(ui.form, (size_t)s.slot, v);
                    apply();
                }
                if (const Npc *n = char_template(map, v)) {
                    ImGui::TextDisabled("group %d%s", template_group(*n),
                                        n->on_map() ? "  (it also stands on the map and respawns)" : "");
                }
                break;
            case SlotKind::ItemTemplate:
                if (picker("##item", item_entries(map), v, "none")) {
                    set_item_slot(ui.form, (size_t)s.slot, v);
                    apply();
                }
                break;
            case SlotKind::Group:
            case SlotKind::Count:
            case SlotKind::Kind:
                ImGui::SetNextItemWidth(110);
                ImGui::InputInt("##n", &v, 1, 10);
                if (ImGui::IsItemDeactivatedAfterEdit()) {
                    set_item_slot(ui.form, (size_t)s.slot, std::max(v, 0));
                    apply();
                }
                if (s.kind == SlotKind::Group) {
                    int members = 0;

                    for (const Npc &n : map.npcs) {
                        members += !n.deleted && template_group(n) == v && v != 0;
                    }
                    ImGui::TextDisabled("%d character templates are in group %d", members, v);
                }
                break;
            case SlotKind::Runtime:
                ImGui::TextDisabled("%d", v);
                break;
            }
            ImGui::PopID();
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
                ImGui::SameLine();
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
        int x, y;

        if (spawn_place(map, p.table, x, y)) {
            view.wires.push_back({p.x, p.y, x, y, 255, 170, 90, chosen});
            view.rings.push_back({x, y, 255, 170, 90});
        }
        if (few || chosen) {
            for (const auto &w : mine_wall_tiles(p.table)) {
                const bool stands = mine_wall_stands(map, w.first, w.second);

                view.wires.push_back({p.x, p.y, w.first, w.second, (Uint8)(stands ? 120 : 255),
                                      (Uint8)(stands ? 220 : 90), (Uint8)(stands ? 120 : 80), chosen});
                view.rings.push_back({w.first, w.second, (Uint8)(stands ? 120 : 255), (Uint8)(stands ? 220 : 90),
                                      (Uint8)(stands ? 120 : 80)});
            }
        }
    }
}
