/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/template_picker.h"
#include "Common/monster_classes.h"
#include "world/text_search.h"
#include "world/npc_kinds.h"

#include <cctype>
#include <map>
#include "imgui.h"

/* a combo that lists `all` by name, with a filter; `number` is what is chosen (0 may mean none) */
bool pick_template(const char *id, const std::vector<PickEntry> &all, int &number, const char *none)
{
    bool changed = false;
    std::string shown = none;

    for (const PickEntry &e : all) {
        if (e.number == number) {
            shown = *e.name + " (" + std::to_string(number) + ")";
        }
    }
    if (number && shown == none) {
        shown = "Unknown number " + std::to_string(number);
    }
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo(id, shown.c_str(), ImGuiComboFlags_HeightLarge)) {
        static char filter[64];

        if (ImGui::IsWindowAppearing()) {
            filter[0] = 0;
            ImGui::SetKeyboardFocusHere();
        }
        ImGui::InputTextWithHint("##pickfilter", "Filter by name or number", filter, sizeof(filter));
        const std::string want = lower_text(filter);
        std::vector<const PickEntry *> rows;

        if (none[0] && ImGui::Selectable(none, number == 0)) {
            number = 0;
            changed = true;
        }
        for (const PickEntry &e : all) {
            if (e.offered && (want.empty() || has_text(*e.name, want) || std::to_string(e.number) == want)) {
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

std::vector<PickEntry> char_entries(const MapData &map)
{
    const std::map<int, int> placed = placed_counts(map);
    std::vector<PickEntry> out;

    for (const Npc &n : map.npcs) {
        if (!n.deleted) {
            out.push_back({n.number, &n.name, !placed.contains(n.number)});
        }
    }
    return out;
}

std::vector<PickEntry> spawn_entries(const MapData &map)
{
    std::vector<PickEntry> out;

    for (const Npc &n : map.npcs) {
        if (!n.deleted) {
            out.push_back({n.number, &n.name, !n.kind()});
        }
    }
    return out;
}

std::vector<PickEntry> item_entries(const MapData &map)
{
    std::vector<PickEntry> out;

    for (const ItemTemplate &t : map.item_templates) {
        if (!t.deleted) {
            out.push_back({t.number, &t.name});
        }
    }
    return out;
}

bool pick_monster_class(const char *id, int &nr)
{
    const auto words = [](int n) {
        const char *name = monster_class_name(n);

        return n == 0 ? "(No class)" : std::to_string(n) + "  " + (name ? name : "does not exist");
    };
    const int was = nr;

    if (ImGui::BeginCombo(id, words(nr).c_str(), ImGuiComboFlags_HeightLarge)) {
        for (int n = 0; n < MONSTER_CLASS_COUNT; n++) {
            if (ImGui::Selectable(words(n).c_str(), n == nr)) {
                nr = n;
            }
        }
        ImGui::EndCombo();
    }
    return nr != was;
}
