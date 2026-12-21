/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/item_wizard.h"

#include <string>
#include <algorithm>
#include "imgui.h"
#include "app/list_table.h"
#include "app/template_picker.h"
#include "Common/flags.h"
#include "Common/labels.h"
#include "Common/skill_table.h"
#include "world/item_draft.h"
#include "world/item_types.h"
#include "world/record_file.h"

namespace {

const char *const STEPS[] = {"Type", "Look and name", "Settings", "Finish"};
constexpr int STEP_COUNT = (int)(sizeof(STEPS) / sizeof(STEPS[0]));
constexpr int64_t TAKE_BIT = 1 << 2; /* IF_TAKE: something that can be picked up never blocks the way */

void take_item_base(const MapData &map, ItemWizard &w, int base)
{
    TomlTable fields = plain_draft(map, base);

    if (w.art.first) {
        apply_art(fields, w.art);
    }
    take_base(w.draft, base, std::move(fields));
}

void choose_item_type(const MapData &map, ItemWizard &w)
{
    std::vector<TypeChoice> types;

    for (size_t k = 0; k < item_types().size(); k++) {
        types.push_back({item_types()[k].name, item_types()[k].what, !w.bases[k].empty()});
    }
    const int picked = choose_type(types, w.type);

    if (picked >= 0) {
        w.type = picked;
        take_item_base(map, w, w.bases[(size_t)picked][0]);
    }
}

/* a combo of names whose index is the value kept in the slot */
void name_combo(TomlTable &fields, int slot, const std::vector<const char *> &names)
{
    const int v = (int)item_slot(fields, (size_t)slot);
    const bool known = v >= 0 && v < (int)names.size();

    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##v", known ? names[(size_t)v] : "?")) {
        for (int i = 0; i < (int)names.size(); i++) {
            if (names[(size_t)i][0] && ImGui::Selectable(names[(size_t)i], i == v)) {
                set_item_slot(fields, (size_t)slot, i);
            }
        }
        ImGui::EndCombo();
    }
}

void door_key_widget(const MapData &map, TomlTable &fields, int slot)
{
    constexpr int NEVER = 65500; /* Server/src/core/itemdrivers.h DOOR_KEY_NEVER */
    int v = (int)item_slot(fields, (size_t)slot);
    bool never = v >= NEVER;

    if (ImGui::Checkbox("No key opens it", &never)) {
        set_item_slot(fields, (size_t)slot, never ? NEVER : 0);
        v = (int)item_slot(fields, (size_t)slot);
    }
    if (!never) {
        ImGui::SetNextItemWidth(-1);
        if (pick_template("##key", item_entries(map), v, "no lock")) {
            set_item_slot(fields, (size_t)slot, v);
        }
    }
}

void slot_widget(const MapData &map, TomlTable &fields, const TypeSlot &s)
{
    ImGui::PushID(s.slot);
    setting_row(s.label);
    switch (s.kind) {
    case TypeSlotKind::Skill: {
        std::vector<const char *> names;

        for (int i = 0; i < MAXSKILL; i++) {
            names.push_back(skill_table[i].name);
        }
        name_combo(fields, s.slot, names);
        break;
    }
    case TypeSlotKind::Attrib:
        name_combo(fields, s.slot, std::vector<const char *>(label_attrib, label_attrib + MAXATTRIB));
        break;
    case TypeSlotKind::Number: {
        int v = (int)item_slot(fields, (size_t)s.slot);

        if (ImGui::InputInt("##v", &v)) {
            set_item_slot(fields, (size_t)s.slot, v < 0 ? 0 : v);
        }
        break;
    }
    case TypeSlotKind::Flag: {
        bool v = item_slot(fields, (size_t)s.slot) != 0;

        if (ImGui::Checkbox("yes", &v)) {
            set_item_slot(fields, (size_t)s.slot, v);
        }
        break;
    }
    case TypeSlotKind::DoorKey:
        door_key_widget(map, fields, s.slot);
        break;
    }
    ImGui::PopID();
}

void placement_widget(TomlTable &fields)
{
    const int v = (int)table_int(fields, "placement");
    const char *now = "?";

    for (const Placement &p : placements()) {
        if (p.value == v) {
            now = p.name;
        }
    }
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##placement", now)) {
        for (const Placement &p : placements()) {
            if (ImGui::Selectable(p.name, p.value == v)) {
                table_set(fields, "placement", int_value(p.value));
            }
        }
        ImGui::EndCombo();
    }
}

void settings_step(const MapData &map, const ItemUi &ui, ItemWizard &w, const ItemType &type)
{
    const auto bonus = [](const std::string &key) {
        return key == "attrib" || key == "skill";
    };
    const bool plain =
            std::any_of(type.fields.begin(), type.fields.end(), [&](const TypeField &f) { return !bonus(f.key); });

    if ((!type.slots.empty() || plain) && begin_settings("##settings")) {
        for (const TypeSlot &s : type.slots) {
            slot_widget(map, w.draft.fields, s);
        }
        for (const TypeField &f : type.fields) {
            const std::string key = f.key;

            if (bonus(key)) {
                continue;
            }
            setting_row(f.label);
            if (key == "placement") {
                placement_widget(w.draft.fields);
            } else {
                record_field(map, RecordKind::Item, key, w.draft.fields, &ui.choice);
            }
        }
        end_list();
    }
    for (const TypeField &f : type.fields) {
        /* the bonuses are long tables: closed until asked for */
        if (bonus(f.key) && ImGui::CollapsingHeader(f.label)) {
            record_field(map, RecordKind::Item, f.key, w.draft.fields, &ui.choice);
        }
    }
    if (std::string(type.name) == "Key") {
        ImGui::TextDisabled("A new key opens nothing until a door names it: set that on the door.");
    } else if (type.slots.empty() && type.fields.empty()) {
        ImGui::TextDisabled("This kind has nothing more to set.");
    }
}

void summary_step(const ItemWizard &w, const ItemType &type)
{
    ImGui::Text("%s  (%s)", w.draft.name, type.name);
    ImGui::TextDisabled("%s", w.draft.description);
    ImGui::Spacing();
    ImGui::TextUnformatted("\"Create and place\" adds it to the templates. Then click the map to put one there "
                           "(Esc stops). Everything else it has is taken over from the one it started from, and can "
                           "be changed in the template's form.");
}

} // namespace

void item_wizard(Editor &ed, const MapData &map, ItemUi &ui, ItemWizard &w)
{
    if (w.frame.opening) {
        w.type = w.draft.base = -1;
        w.bases = item_type_bases(map);
        w.art = w.next;
        w.next = Art();
    }
    if (!wizard_begin(w.frame, "Add a new item", STEPS, STEP_COUNT)) {
        return;
    }
    const ItemType *type = w.type >= 0 ? &item_types()[(size_t)w.type] : nullptr;
    const int step = w.frame.step;

    if (step == 0 || !type) {
        choose_item_type(map, w);
    } else if (step == 1) {
        choose_item_look(
                map, ui, w.draft, w.bases[(size_t)w.type], [&](int base) { take_item_base(map, w, base); },
                !(table_int(w.draft.fields, "flags") & TAKE_BIT));
    } else if (step == 2) {
        ImGui::TextDisabled("%s.", type->what);
        settings_step(map, ui, w, *type);
    } else {
        summary_step(w, *type);
    }
    std::string why;

    if (w.type < 0) {
        why = "choose a type";
    } else if (step == 1 && !w.draft.name[0]) {
        why = "it needs a name";
    } else if (step >= 2) {
        const std::vector<std::string> problems = plain_problems(map, *type, w.draft.fields);

        if (!problems.empty()) {
            why = problems[0];
        }
    }
    if (wizard_end(w.frame, STEP_COUNT, "Create and place", why.empty() ? nullptr : why.c_str()) ==
        WizardEnd::Finished) {
        create_and_arm(ed, ui, w.draft.fields);
    }
}
