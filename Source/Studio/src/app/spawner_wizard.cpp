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
#include "world/item_draft.h"
#include "world/spawner_draft.h"

namespace {

const char *const STEPS[] = {"Type", "Look and name", "What it spawns", "Settings", "Finish"};
constexpr int STEP_COUNT = (int)(sizeof(STEPS) / sizeof(STEPS[0]));

void take_spawner_base(const MapData &map, SpawnerWizard &w, int base)
{
    take_base(w.draft, base, spawner_draft(map, base));
}

void choose_spawner_type(const MapData &map, SpawnerWizard &w)
{
    int count = 0;
    const SpawnerKind *kinds = spawner_kinds(count);
    std::vector<TypeChoice> types;

    for (int k = 0; k < count; k++) {
        types.push_back({kinds[k].name, kinds[k].what, !bases_of_driver(map, kinds[k].driver).empty()});
    }
    const int picked = choose_type(types, w.kind);

    if (picked >= 0) {
        w.kind = picked;
        take_spawner_base(map, w, bases_of_driver(map, kinds[picked].driver)[0]);
    }
}

void summary_step(const MapData &map, const SpawnerWizard &w, const SpawnerKind &kind)
{
    ImGui::Text("%s  (%s)", w.draft.name, kind.name);
    ImGui::TextDisabled("%s", w.draft.description);
    ImGui::Spacing();
    ImGui::TextUnformatted("Spawns:");
    for (int nr : spawned_templates(w.draft.fields)) {
        const Npc *n = char_template(map, nr);

        ImGui::BulletText("%s (%d)", n ? n->name.c_str() : "?", nr);
    }
    if (spawned_templates(w.draft.fields).empty()) {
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
        w.kind = w.draft.base = -1;
    }
    if (!wizard_begin(w.frame, "Add a new spawner", STEPS, STEP_COUNT)) {
        return;
    }
    int count = 0;
    const SpawnerKind *kind = w.kind >= 0 ? &spawner_kinds(count)[w.kind] : nullptr;
    const int step = w.frame.step;

    if (step == 0 || !kind) {
        choose_spawner_type(map, w);
    } else if (step == 1) {
        choose_item_look(
                map, ui, w.draft, bases_of_driver(map, kind->driver),
                [&](int base) { take_spawner_base(map, w, base); }, true);
    } else if (step == 2) {
        ImGui::TextDisabled("%s.", kind->what);
        spawner_spawn_fields(map, *kind, w.draft.fields);
        if (kind->choices) {
            ImGui::Spacing();
            ImGui::TextDisabled("Leave the list empty to keep the built-in creatures.");
        }
    } else if (step == 3) {
        spawner_option_fields(map, *kind, w.draft.fields, false);
    } else {
        summary_step(map, w, *kind);
    }
    /* what stops the next step: nothing chosen yet, or, at the end, anything still wrong */
    std::string why;

    if (w.kind < 0) {
        why = "choose a type";
    } else if (step == 1 && !w.draft.name[0]) {
        why = "it needs a name";
    } else if (step >= 2) {
        const std::vector<std::string> problems = draft_problems(map, w.draft.fields);

        if (!problems.empty()) {
            why = problems[0];
        }
    }
    if (wizard_end(w.frame, STEP_COUNT, "Create and place", why.empty() ? nullptr : why.c_str()) ==
        WizardEnd::Finished) {
        create_and_arm(ed, ui, w.draft.fields);
    }
}
