/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/kind_family.h"

#include "imgui.h"
#include "app/colours.h"
#include "app/item_list.h"
#include "world/item_draft.h"
#include "world/kind_draft.h"
#include "world/list_order.h"
#include "world/mine_walls.h"
#include "world/record_file.h"
#include "world/text_search.h"

namespace {

constexpr int STEP_COUNT = 5;

void choose_kind(const KindFamily &family, const MapData &map, KindUi &w)
{
    std::vector<TypeChoice> types;

    for (const KindName &k : family.kinds) {
        types.push_back({k.name, k.what, !bases_of_driver(map, k.driver).empty()});
    }
    if (const int picked = choose_type(types, w.kind); picked >= 0) {
        const int base = bases_of_driver(map, family.kinds[(size_t)picked].driver)[0];

        w.kind = picked;
        take_base(w.draft, base, kind_draft(map, base));
    }
}

void summary_step(const KindFamily &family, const MapData &map, const KindUi &w, const KindName &kind)
{
    ImGui::Text("%s  (%s)", w.draft.name, kind.name);
    ImGui::TextDisabled("%s", w.draft.description);
    ImGui::Spacing();
    ImGui::TextUnformatted(family.contents_title);
    for (const std::string &line : family.contents(map, w.draft.fields)) {
        ImGui::BulletText("%s", line.c_str());
    }
    ImGui::Spacing();
    kind_note(map, w.draft.fields);
    ImGui::TextUnformatted("Choose \"Create and place\", then click the map to place one (Esc to stop).");
    if (mine_walls_slot(kind.driver) >= 0) {
        ImGui::TextUnformatted("The mine walls it needs are set on each placed one, in the panel on the right.");
    }
    if (const char *note = family.note(kind.driver)) {
        ImGui::TextUnformatted(note);
    }
}

void kind_wizard(const KindFamily &family, Editor &ed, const MapData &map, ItemUi &ui, KindUi &w)
{
    const char *const steps[STEP_COUNT] = {"Type", "Look and name", family.content_step, "Settings", "Finish"};

    if (w.frame.opening) {
        w.kind = w.draft.base = -1;
    }
    if (!wizard_begin(w.frame, family.wizard_title, steps, STEP_COUNT)) {
        return;
    }
    const KindName *kind = w.kind >= 0 ? &family.kinds[(size_t)w.kind] : nullptr;
    const int step = w.frame.step;

    if (step == 0 || !kind) {
        choose_kind(family, map, w);
    } else if (step == 1) {
        choose_item_look(
                map, ui, w.draft, bases_of_driver(map, kind->driver),
                [&](int base) { take_base(w.draft, base, kind_draft(map, base)); }, true);
    } else if (step == KIND_STEP_CONTENT) {
        ImGui::TextDisabled("%s.", kind->what);
        family.content(map, kind->driver, w.draft.fields);
    } else if (step == KIND_STEP_SETTINGS) {
        family.settings(map, kind->driver, w.draft.fields);
    } else {
        summary_step(family, map, w, *kind);
    }
    /* what stops the next step: nothing chosen yet, or anything still wrong */
    std::string why;

    if (w.kind < 0) {
        why = "Choose a type.";
    } else if (step == 1 && !w.draft.name[0]) {
        why = "Enter a name.";
    } else if (step >= family.checked_from) {
        const std::vector<std::string> problems = kind_draft_problems(map, w.draft.fields);

        if (!problems.empty()) {
            why = problems[0];
        }
    }
    if (wizard_end(w.frame, STEP_COUNT, "Create and place", why.empty() ? nullptr : why.c_str()) ==
        WizardEnd::Finished) {
        arm_draft(ed, map, ui, w.draft.fields);
    }
}

} // namespace

void kind_list(const KindFamily &family, Editor &ed, const MapData &map, ItemUi &ui, KindUi &state)
{
    if (ImGui::Button(family.add, ImVec2(-1, 0))) {
        state.frame.start();
    }
    kind_wizard(family, ed, map, ui, state);
    if (!placed_or_templates(ed, map, ui)) {
        return;
    }
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##kindfilter", family.filter_hint, ui.filter, sizeof(ui.filter));
    ImGui::Checkbox(family.problems_only, &state.problems_only);
    const std::string want = lower_text(ui.filter);
    std::vector<std::vector<int>> rows(family.kinds.size());
    size_t total = 0;

    for (size_t i = 0; i < map.items.size(); i++) {
        const PlacedItem &it = map.items[i];

        if (it.deleted) {
            continue;
        }
        const int64_t driver = table_int(it.table, "driver");

        for (size_t k = 0; k < family.kinds.size(); k++) {
            if (driver != family.kinds[k].driver) {
                continue;
            }
            total++;
            if ((!state.problems_only || !family.problems(map, it.table).empty()) &&
                (want.empty() ||
                 filter_passes(want, it, {it.name, family.summary(map, it)}, {std::to_string(it.number)}))) {
                rows[k].push_back((int)i);
            }
        }
    }
    ImGui::TextDisabled("%zu %s", total, family.plural);
    ImGui::BeginChild("##kinds");
    for (size_t k = 0; k < family.kinds.size(); k++) {
        const KindName &kind = family.kinds[k];
        std::vector<int> &shown = rows[k];

        if (shown.empty()) {
            continue;
        }
        sort_rows_by_name(map.items, shown);
        if (!want.empty()) {
            ImGui::SetNextItemOpen(true);
        }
        const std::string title = std::string(kind.name) + " (" + std::to_string(shown.size()) + ")###" + kind.name;

        if (!ImGui::CollapsingHeader(title.c_str())) {
            continue;
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", kind.what);
        }
        ImGui::PushID((int)k);
        item_rows("##rows", {{"Name", -2}, {"At", 70}, {family.summary_title, 0}}, false, map, ui, shown.size(),
                  [&](size_t n) {
                      const PlacedItem &it = map.items[(size_t)shown[n]];
                      const std::vector<std::string> wrong = family.problems(map, it.table);
                      ItemRow row = {shown[n], {it.name, place_text(it), family.summary(map, it)}, "", {}};

                      if (!wrong.empty()) {
                          row.cells[0] = "! " + it.name;
                          row.tip = wrong[0];
                          row.colour = BAD;
                      }
                      return row;
                  });
        ImGui::PopID();
    }
    ImGui::EndChild();
}
