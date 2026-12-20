/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/loot_wizard.h"

#include <string>
#include "imgui.h"
#include "app/loot_panel.h"
#include "world/item_draft.h"
#include "world/loot_draft.h"

namespace {

const char *const STEPS[] = {"Type", "Look and name", "What it gives", "Settings", "Finish"};
constexpr int STEP_COUNT = (int)(sizeof(STEPS) / sizeof(STEPS[0]));

void take_loot_base(const MapData &map, LootWizard &w, int base)
{
    take_base(w.draft, base, loot_draft(map, base));
}

void choose_loot_type(const MapData &map, LootWizard &w)
{
    int count = 0;
    const LootKind *kinds = loot_kinds(count);
    std::vector<TypeChoice> types;

    for (int k = 0; k < count; k++) {
        types.push_back({kinds[k].name, kinds[k].what, !bases_of_driver(map, kinds[k].driver).empty()});
    }
    const int picked = choose_type(types, w.kind);

    if (picked >= 0) {
        w.kind = picked;
        take_loot_base(map, w, bases_of_driver(map, kinds[picked].driver)[0]);
    }
}

void summary_step(const MapData &map, const LootWizard &w, const LootKind &kind)
{
    ImGui::Text("%s  (%s)", w.draft.name, kind.name);
    ImGui::TextDisabled("%s", w.draft.description);
    ImGui::Spacing();
    ImGui::TextUnformatted("Gives:");
    for (const Prize &p : prizes(w.draft.fields)) {
        if (p.type == Prize::Type::Item) {
            const ItemTemplate *t = item_template_of(map, p.item);

            ImGui::BulletText("%.0f%%  %s (%d)", p.chance * 100, t ? t->name.c_str() : "?", p.item);
        } else if (p.type == Prize::Type::Gold) {
            ImGui::BulletText("%d gold", p.gold);
        } else {
            ImGui::BulletText("%.0f%%  nothing", p.chance * 100);
        }
    }
    ImGui::Spacing();
    ImGui::TextUnformatted("\"Create and place\" adds it to the templates. Then click the map to put one there "
                           "(Esc stops).");
    if (kind.walls_slot >= 0) {
        ImGui::TextUnformatted("Mine walls it needs are set on each placed one, in the panel on the right.");
    }
}

} // namespace

void loot_wizard(Editor &ed, const MapData &map, ItemUi &ui, LootWizard &w)
{
    if (w.frame.opening) {
        w.kind = w.draft.base = -1;
    }
    if (!wizard_begin(w.frame, "Add new loot", STEPS, STEP_COUNT)) {
        return;
    }
    int count = 0;
    const LootKind *kind = w.kind >= 0 ? &loot_kinds(count)[w.kind] : nullptr;
    const int step = w.frame.step;

    if (step == 0 || !kind) {
        choose_loot_type(map, w);
    } else if (step == 1) {
        choose_item_look(
                map, ui, w.draft, bases_of_driver(map, kind->driver), [&](int base) { take_loot_base(map, w, base); },
                true);
    } else if (step == 2) {
        ImGui::TextDisabled("%s.", kind->what);
        loot_give_fields(map, *kind, w.draft.fields);
    } else if (step == 3) {
        if (kind->needs_slot < 0 && kind->personal_slot < 0) {
            ImGui::TextDisabled("This kind has nothing more to set.");
        }
        loot_option_fields(map, *kind, w.draft.fields);
    } else {
        summary_step(map, w, *kind);
    }
    /* what stops the next step: nothing chosen yet, or, from what it gives on, anything still wrong */
    std::string why;

    if (w.kind < 0) {
        why = "choose a type";
    } else if (step == 1 && !w.draft.name[0]) {
        why = "it needs a name";
    } else if (step >= 3) {
        const std::vector<std::string> problems = loot_draft_problems(map, w.draft.fields);

        if (!problems.empty()) {
            why = problems[0];
        }
    }
    if (wizard_end(w.frame, STEP_COUNT, "Create and place", why.empty() ? nullptr : why.c_str()) ==
        WizardEnd::Finished) {
        create_and_arm(ed, ui, w.draft.fields);
    }
}
