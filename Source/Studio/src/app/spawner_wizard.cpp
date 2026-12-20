/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/spawner_wizard.h"

#include <cstdio>
#include "imgui.h"
#include "app/spawner_panel.h"
#include "world/spawner_draft.h"

namespace {

const char *const STEPS[] = {"Type", "Look and name", "What it spawns", "Settings", "Finish"};
constexpr int STEP_COUNT = (int)(sizeof(STEPS) / sizeof(STEPS[0]));

/* starts the new template over from template `base`: its look and texts too */
void take_base(const MapData &map, SpawnerWizard &w, int base)
{
    w.base = base;
    w.fields = spawner_draft(map, base);
    snprintf(w.name, sizeof(w.name), "%s", table_string(w.fields, "name").c_str());
    snprintf(w.description, sizeof(w.description), "%s", table_string(w.fields, "description").c_str());
}

void choose_type(const MapData &map, SpawnerWizard &w)
{
    int count = 0;
    const SpawnerKind *kinds = spawner_kinds(count);

    ImGui::TextUnformatted("What should it do?");
    for (int k = 0; k < count; k++) {
        const std::vector<int> bases = spawner_bases(map, kinds[k].driver);

        ImGui::PushID(k);
        ImGui::BeginDisabled(bases.empty()); /* nothing to take the rest of its fields from */
        if (ImGui::RadioButton(kinds[k].name, w.kind == k)) {
            w.kind = k;
            take_base(map, w, bases[0]);
        }
        ImGui::Indent();
        ImGui::TextDisabled("%s", kinds[k].what);
        ImGui::Unindent();
        ImGui::EndDisabled();
        ImGui::PopID();
    }
}

void choose_look(const MapData &map, const ItemUi &ui, SpawnerWizard &w)
{
    const ItemTemplate &now = map.item_templates[(size_t)w.base];

    ImGui::TextUnformatted("Start from");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##base", (std::to_string(now.number) + "  " + now.name).c_str())) {
        for (int i : spawner_bases(map, (int)table_int(w.fields, "driver"))) {
            const ItemTemplate &t = map.item_templates[(size_t)i];

            if (ImGui::Selectable((std::to_string(t.number) + "  " + t.name).c_str(), i == w.base)) {
                take_base(map, w, i);
            }
        }
        ImGui::EndCombo();
    }
    ImGui::Spacing();
    ImGui::TextUnformatted("Picture: keep it, pick another, or import a new one");
    if (const TomlValue *sprite = toml_find(w.fields, "sprite");
        sprite && sprite->type == TomlValue::Type::array && !sprite->array.empty()) {
        TomlValue all = *sprite, first = *sprite;

        first.array.resize(1);
        if (sprite_field(first, ui.choice)) {
            all.array[0] = first.array[0];
            if (all.array.size() > 1 && all.array[1].integer) { /* the picture while it is in use */
                all.array[1] = first.array[0];
            }
            table_set(w.fields, "sprite", all);
        }
    }
    ImGui::Spacing();
    ImGui::TextUnformatted("Name");
    ImGui::SetNextItemWidth(-1);
    ImGui::InputText("##name", w.name, sizeof(w.name));
    ImGui::TextUnformatted("Description, as a player reads it");
    ImGui::SetNextItemWidth(-1);
    ImGui::InputText("##description", w.description, sizeof(w.description));
    set_draft_text(w.fields, w.name, w.description);
    bool blocks = draft_blocks(w.fields);

    if (ImGui::Checkbox("Blocks the way", &blocks)) {
        set_draft_blocks(w.fields, blocks);
    }
}

void summary_step(const MapData &map, const SpawnerWizard &w, const SpawnerKind &kind)
{
    ImGui::Text("%s  (%s)", w.name, kind.name);
    ImGui::TextDisabled("%s", w.description);
    ImGui::Spacing();
    ImGui::TextUnformatted("Spawns:");
    for (int nr : spawned_templates(w.fields)) {
        const Npc *n = char_template(map, nr);

        ImGui::BulletText("%s (%d)", n ? n->name.c_str() : "?", nr);
    }
    if (spawned_templates(w.fields).empty()) {
        ImGui::BulletText("the server's own random monsters");
    }
    ImGui::Spacing();
    ImGui::TextUnformatted("\"Create and place\" adds it to the templates. Then click the map to put one there "
                           "(Esc stops).");
    if (kind.position_slot >= 0) {
        ImGui::TextUnformatted("Mine walls it needs are set on each placed one, in the panel on the right.");
    }
    if (kind.driver == driver::CRYSTAL) {
        ImGui::TextUnformatted("Each placed crystal gets a group of its own.");
    }
}

} // namespace

void spawner_wizard(Editor &ed, const MapData &map, ItemUi &ui, SpawnerWizard &w)
{
    if (w.frame.opening) {
        w.kind = w.base = -1;
    }
    if (!wizard_begin(w.frame, "Add a new spawner", STEPS, STEP_COUNT)) {
        return;
    }
    int count = 0;
    const SpawnerKind *kind = w.kind >= 0 ? &spawner_kinds(count)[w.kind] : nullptr;
    const int step = w.frame.step;

    if (step == 0 || !kind) {
        choose_type(map, w);
    } else if (step == 1) {
        choose_look(map, ui, w);
    } else if (step == 2) {
        ImGui::TextDisabled("%s.", kind->what);
        spawner_spawn_fields(map, *kind, w.fields);
        if (kind->choices) {
            ImGui::Spacing();
            ImGui::TextDisabled("Leave the list empty to keep the built-in creatures.");
        }
    } else if (step == 3) {
        spawner_option_fields(map, *kind, w.fields, false);
    } else {
        summary_step(map, w, *kind);
    }
    /* what stops the next step: nothing chosen yet, or, at the end, anything still wrong */
    std::string why;

    if (w.kind < 0) {
        why = "choose a type";
    } else if (step == 1 && !w.name[0]) {
        why = "it needs a name";
    } else if (step >= 2) {
        const std::vector<std::string> problems = draft_problems(map, w.fields);

        if (!problems.empty()) {
            why = problems[0];
        }
    }
    if (wizard_end(w.frame, STEP_COUNT, "Create and place", why.empty() ? nullptr : why.c_str()) ==
        WizardEnd::Finished) {
        std::string err;
        const int made = ed.add_item_template(w.fields, err);

        if (made >= 0) {
            ui.armed = made;
            ui.placed = false;
            ui.selected = -1;
            ed.brush.tool = Tool::Item;
        }
    }
}
