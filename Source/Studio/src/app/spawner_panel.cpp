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
#include "app/spawner_panel.h"

#include <algorithm>
#include "imgui.h"
#include "app/item_form.h"
#include "app/list_table.h"
#include "app/sprite_label.h"
#include "app/template_picker.h"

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

std::vector<KindName> kind_names()
{
    int count = 0;
    const SpawnerKind *kinds = spawner_kinds(count);
    std::vector<KindName> out;

    for (int k = 0; k < count; k++) {
        out.push_back({kinds[k].driver, kinds[k].name, kinds[k].what});
    }
    return out;
}

void content_step(const MapData &map, int driver, TomlTable &fields)
{
    const SpawnerKind &kind = *spawner_kind(driver);

    spawner_spawn_fields(map, kind, fields);
    if (kind.choices) {
        ImGui::Spacing();
        ImGui::TextDisabled("Leave the list empty to keep the built-in creatures.");
    }
}

void settings_step(const MapData &map, int driver, TomlTable &fields)
{
    spawner_option_fields(map, *spawner_kind(driver), fields, false);
}

std::vector<std::string> contents(const MapData &map, const TomlTable &fields)
{
    std::vector<std::string> out;

    for (int nr : spawned_templates(fields)) {
        const Npc *n = char_template(map, nr);

        out.push_back((n ? n->name : "?") + " (" + std::to_string(nr) + ")");
    }
    if (out.empty()) {
        out.push_back("the server's own random monsters");
    }
    return out;
}

const char *note(int nr)
{
    return nr == driver::CRYSTAL ? "Each placed crystal gets a group of its own." : nullptr;
}

} // namespace

const KindFamily SPAWNER_FAMILY = {
        .kinds = kind_names(),
        .summary = summary,
        .problems = spawner_problems,
        .add = "Add a new spawner...",
        .filter_hint = "filter by name, number, place or what it spawns",
        .problems_only = "Only spawners with a problem",
        .plural = "spawners",
        .summary_title = "Makes",
        .wizard_title = "Add a new spawner",
        .content_step = "What it spawns",
        .content = content_step,
        .settings = settings_step,
        .contents_title = "Spawns:",
        .contents = contents,
        .note = note,
        .checked_from = KIND_STEP_CONTENT,
};

ItemPanelResult spawner_form(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui)
{
    ItemForm form(ed, map, store, ui);

    armed_template(map, ui);
    if (!form.selected("Click a spawner on the map or in the list.")) {
        return form.out;
    }
    const PlacedItem &it = form.item();
    const SpawnerKind *kind = spawner_kind((int)table_int(it.table, "driver"));

    if (!form.heading(kind ? kind->name : "")) {
        return form.out;
    }
    if (kind) {
        dim_text(std::string(kind->what) + ".");
        ImGui::Spacing();
        bool edited = spawner_spawn_fields(map, *kind, ui.form);

        edited |= spawner_option_fields(map, *kind, ui.form, true);
        if (edited) {
            form.apply();
        }
        form.walls("Mine walls that must stand for it to spawn");
    }
    for (const std::string &why : spawner_problems(map, it.table)) {
        coloured_text(BAD, why);
    }
    int px, py;

    if (spawn_place(map, it.table, px, py)) {
        ImGui::Spacing();
        ImGui::TextDisabled("It appears at %d, %d (the character's own place).", px, py);
    }
    form.look_and_fields();
    return form.out;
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
        mine_wall_wires(map, p, view);
    }
}
