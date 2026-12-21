/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/npc_wizard.h"

#include <algorithm>
#include <map>
#include <string>
#include "imgui.h"
#include "app/label_above.h"
#include "app/list_table.h"
#include "app/sprite_cell.h"
#include "world/npc_draft.h"
#include "world/record_file.h"

namespace {

const char *const STEPS[] = {"Role", "Look and name", "Strength", "What it does", "Finish"};
constexpr int STEP_COUNT = (int)(sizeof(STEPS) / sizeof(STEPS[0]));
constexpr int SOUTH = 4; /* the direction the pictures face */

void take_npc_base(const MapData &map, NpcWizard &w, int base)
{
    TomlTable fields = npc_draft(map, base);

    if (w.picture) {
        table_set(fields, "sprite", int_value(w.picture));
    }
    take_base(w.draft, base, std::move(fields));
    w.level = npc_level(w.draft.fields);
}

void choose_role(const MapData &map, NpcWizard &w)
{
    std::vector<TypeChoice> types;

    for (size_t k = 0; k < npc_roles().size(); k++) {
        types.push_back({npc_roles()[k].name, npc_roles()[k].what, !w.bases[k].empty()});
    }
    const int picked = choose_type(types, w.role);

    if (picked >= 0) {
        w.role = picked;
        take_npc_base(map, w, w.bases[(size_t)picked][0]);
    }
}

/* every character picture in use, with who wears it */
void picture_grid(const MapData &map, const SpriteChoice &choice, const ArtLibrary *library, TomlTable &fields)
{
    std::map<int, const std::string *> pictures;

    static const std::vector<Art> none;

    for (const Art &a : library ? library->entries : none) {
        if (a.kind == ArtKind::Character) {
            pictures.emplace(a.first, &a.name);
        }
    }

    for (const Npc &n : map.npcs) {
        if (!n.deleted && n.sprite > 0) {
            pictures.emplace(n.sprite, &n.name);
        }
    }
    const int now = (int)table_int(fields, "sprite");
    const int columns = std::max(sprite_cell_columns(), 1);
    int column = 0;

    ImGui::BeginChild("##pictures", ImVec2(0, sprite_cell_height() * 2 + 20), ImGuiChildFlags_Borders);
    for (const auto &[sprite, name] : pictures) {
        ImGui::PushID(sprite);
        if (column) {
            ImGui::SameLine();
        }
        if (sprite_cell(choice.store->get(sprite + idle_sprite_offset(SOUTH)), sprite == now)) {
            table_set(fields, "sprite", int_value(sprite));
        }
        if (sprite == now && ImGui::IsWindowAppearing()) {
            ImGui::SetScrollHereY(); /* an added character is at the far end */
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s  (%d)", name->c_str(), sprite);
        }
        ImGui::PopID();
        column = (column + 1) % columns;
    }
    ImGui::EndChild();
}

void choose_look(const MapData &map, const SpriteChoice &choice, NpcWizard &w)
{
    const auto label = [&map](int i) {
        const Npc &n = map.npcs[(size_t)i];

        return std::to_string(n.number) + "  " + n.name + "  (level " + std::to_string(npc_level(n.table)) + ")";
    };

    ImGui::TextUnformatted("Start from");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##base", label(w.draft.base).c_str())) {
        for (int i : w.bases[(size_t)w.role]) {
            if (ImGui::Selectable(label(i).c_str(), i == w.draft.base)) {
                take_npc_base(map, w, i);
            }
        }
        ImGui::EndCombo();
    }
    ImGui::Spacing();
    ImGui::TextUnformatted("Name");
    ImGui::SetNextItemWidth(-1);
    ImGui::InputText("##name", w.draft.name, sizeof(w.draft.name));
    ImGui::TextUnformatted("Description, as a player reads it");
    ImGui::SetNextItemWidth(-1);
    ImGui::InputText("##description", w.draft.description, sizeof(w.draft.description));
    set_npc_text(w.draft.fields, w.draft.name, w.draft.description);
    ImGui::Spacing();
    ImGui::TextUnformatted("Picture: keep it or pick another");
    picture_grid(map, choice, w.library, w.draft.fields);
}

/* one line of the before and after table */
void stat_row(const char *label, int64_t before, int64_t after)
{
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::TextUnformatted(label);
    ImGui::TableNextColumn();
    ImGui::Text("%lld", (long long)before);
    ImGui::TableNextColumn();
    ImGui::Text("%lld", (long long)after);
}

/* the first number of a field: itself, a pool's value, or the first attribute */
int64_t first_of(const TomlTable &t, const char *key)
{
    const TomlValue *v = table_find(t, key);

    while (v && v->type == TomlValue::Type::array && !v->array.empty()) {
        v = &v->array[0];
    }
    return v && v->type == TomlValue::Type::integer ? (int64_t)v->integer : 0;
}

void strength_step(NpcWizard &w)
{
    const int own = npc_level(w.draft.fields);

    ImGui::TextUnformatted("How strong? The level is the mean of its five attributes.");
    ImGui::SetNextItemWidth(-1);
    ImGui::SliderInt("##level", &w.level, 1, MAX_NPC_LEVEL, "level %d");
    ImGui::TextDisabled("the one it starts from is level %d", own);
    same_line_if_fits("Set it back");
    if (ImGui::SmallButton("Set it back")) {
        w.level = own;
    }
    const TomlTable now = scale_npc(w.draft.fields, w.level);

    ImGui::Spacing();
    if (ImGui::BeginTable("##stats", 3, ImGuiTableFlags_Borders)) {
        ImGui::TableSetupColumn("");
        ImGui::TableSetupColumn("before");
        ImGui::TableSetupColumn("after");
        ImGui::TableHeadersRow();
        const std::pair<const char *, const char *> rows[] = {
                {"attrib", "braveness"},          {"hp", "hitpoints"},
                {"endurance", "endurance"},       {"mana", "mana"},
                {"weapon_bonus", "weapon bonus"}, {"armor_bonus", "armour bonus"},
                {"points_tot", "experience"},
        };

        for (const auto &[key, label] : rows) {
            stat_row(label, first_of(w.draft.fields, key), first_of(now, key));
        }
        ImGui::EndTable();
    }
    ImGui::TextDisabled("The skills it has are scaled too.");
}

void behaviour_step(const MapData &map, const SpriteChoice &choice, NpcWizard &w, const NpcRole &role)
{
    if (!role.fields.empty() && begin_settings("##behaviour")) {
        for (const TypeField &f : role.fields) {
            setting_row(f.label);
            ImGui::PushID(f.key);
            record_field(map, RecordKind::Character, f.key, w.draft.fields, &choice);
            ImGui::PopID();
        }
        end_list();
    }
    ImGui::TextDisabled("Where it walks and which doors it looks after are set on each one placed.");
}

void summary_step(const NpcWizard &w, const NpcRole &role)
{
    ImGui::Text("%s  (%s, level %d)", w.draft.name, role.name, w.level);
    ImGui::TextDisabled("%s", w.draft.description);
    ImGui::Spacing();
    ImGui::TextUnformatted("\"Create and place\" adds it to the character templates. Then click the map to put one "
                           "there: it respawns on that tile (Esc stops). Everything else is taken over from the one "
                           "it started from, and can be changed in the form.");
}

} // namespace

void npc_wizard(Editor &ed, const MapData &map, NpcUi &ui, const SpriteChoice &choice, NpcWizard &w)
{
    if (w.frame.opening) {
        w.role = w.draft.base = -1;
        w.bases = npc_role_bases(map);
        w.picture = w.next;
        w.next = 0;
    }
    if (!wizard_begin(w.frame, "Add a new NPC", STEPS, STEP_COUNT)) {
        return;
    }
    const NpcRole *role = w.role >= 0 ? &npc_roles()[(size_t)w.role] : nullptr;
    const int step = w.frame.step;

    if (step == 0 || !role) {
        choose_role(map, w);
    } else if (step == 1) {
        choose_look(map, choice, w);
    } else if (step == 2) {
        strength_step(w);
    } else if (step == 3) {
        behaviour_step(map, choice, w, *role);
    } else {
        summary_step(w, *role);
    }
    std::string why;

    if (w.role < 0) {
        why = "choose a role";
    } else if (step == 1 && !w.draft.name[0]) {
        why = "it needs a name";
    } else if (step >= 3) {
        const std::vector<std::string> problems = npc_problems(*role, w.draft.fields);

        if (!problems.empty()) {
            why = problems[0];
        }
    }
    if (wizard_end(w.frame, STEP_COUNT, "Create and place", why.empty() ? nullptr : why.c_str()) ==
        WizardEnd::Finished) {
        std::string err;
        const int made = ed.add_char_template(scale_npc(w.draft.fields, w.level), err);

        if (made >= 0) {
            ui.armed = made;
            ui.templates = true;
            ui.selected = -1;
        }
    }
}
