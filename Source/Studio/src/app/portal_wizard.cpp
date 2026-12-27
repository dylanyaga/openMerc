/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/portal_wizard.h"

#include <string>
#include "imgui.h"
#include "app/portal_panel.h"
#include "world/item_draft.h"
#include "world/kind_draft.h"

namespace {

const char *const TWO_WAY[] = {"Recipe", "First end", "Second end", "Finish"};
const char *const ONE_WAY[] = {"Recipe", "The portal", "Finish"};

/* the end as the recipe has it to begin with */
void start_end(const MapData &map, PortalEnd &end, int driver_nr, int number)
{
    end = PortalEnd();
    end.tmpl = driver_nr ? default_template(map, driver_nr, number) : -1;
}

void start_recipe(const MapData &map, PortalWizard &w, int recipe)
{
    const PortalRecipe &r = PORTAL_RECIPES[recipe];

    w.recipe = recipe;
    start_end(map, w.a, r.driver_a, r.default_a);
    start_end(map, w.b, r.driver_b, r.default_b);
}

void choose_recipe(const MapData &map, PortalWizard &w)
{
    std::vector<TypeChoice> types;

    for (int i = 0; i < PORTAL_RECIPE_COUNT; i++) {
        const PortalRecipe &r = PORTAL_RECIPES[i];

        types.push_back({r.name, r.what,
                         !portal_templates(map, r.driver_a).empty() &&
                                 (!r.driver_b || !portal_templates(map, r.driver_b).empty())});
    }
    const int picked = choose_type(types, w.recipe);

    if (picked >= 0) {
        start_recipe(map, w, picked);
    }
}

void end_step(const MapData &map, const ItemUi &ui, PortalEnd &end, int driver_nr)
{
    const auto take = [&](int tmpl) {
        take_base(end.draft, tmpl, map.item_templates[(size_t)tmpl].table);
    };

    ImGui::TextUnformatted("Which portal is it?");
    ImGui::SetNextItemWidth(-1);
    if (template_combo("##end", map, driver_nr, end.tmpl) && end.new_look) {
        take(end.tmpl);
    }
    ImGui::Spacing();
    if (ImGui::Checkbox("Give it its own look or name", &end.new_look) && end.new_look) {
        take(end.tmpl);
    }
    if (end.new_look) {
        ImGui::Separator();
        choose_item_look(
                map, ui, end.draft, portal_templates(map, driver_nr),
                [&](int tmpl) {
                    end.tmpl = tmpl;
                    take(tmpl);
                },
                true);
    }
}

std::string end_name(const MapData &map, const PortalEnd &end)
{
    if (end.new_look) {
        return std::string(end.draft.name) + (kind_for_draft(map, end.draft.fields) < 0 ? " (a new kind)" : "");
    }
    return map.item_templates[(size_t)end.tmpl].name;
}

void summary_step(const MapData &map, const PortalWizard &w)
{
    const PortalRecipe &r = PORTAL_RECIPES[w.recipe];

    ImGui::TextUnformatted(r.name);
    ImGui::TextDisabled("%s", r.what);
    ImGui::Spacing();
    ImGui::BulletText("%s: %s", r.driver_b ? "First end" : "Portal", end_name(map, w.a).c_str());
    if (r.driver_b) {
        ImGui::BulletText("Second end: %s", end_name(map, w.b).c_str());
    }
    ImGui::Spacing();
    ImGui::TextUnformatted(r.driver_b ? "Choose \"Create and place\", then click the map for the first end and again "
                                        "for the second. They lead to each other (Esc to start over)."
                                      : "Choose \"Create and place\", then click the map for the portal and again for "
                                        "where it leads (Esc to start over).");
}

/* The end's kind to place, and what is the end's own: a new kind is made first when there is none of its look. */
int made_end(Editor &ed, const MapData &map, const PortalEnd &end, TomlTable &own, std::string &err)
{
    own.clear();
    if (!end.new_look) {
        return end.tmpl;
    }
    if (const int kind = kind_for_draft(map, end.draft.fields); kind >= 0) {
        own = end.draft.fields;
        return kind;
    }
    return ed.add_item_template(end.draft.fields, err);
}

} // namespace

void portal_wizard(Editor &ed, const MapData &map, ItemUi &ui, PortalUi &portals, PortalWizard &w)
{
    if (w.frame.opening) {
        start_recipe(map, w, 0);
    }
    const bool two_way = PORTAL_RECIPES[w.recipe].driver_b != 0;
    const char *const *steps = two_way ? TWO_WAY : ONE_WAY;
    const int count = two_way ? 4 : 3;

    if (!wizard_begin(w.frame, "New portal", steps, count)) {
        return;
    }
    const PortalRecipe &r = PORTAL_RECIPES[w.recipe];
    const int step = w.frame.step;
    PortalEnd *end = step == 1 ? &w.a : step == 2 && two_way ? &w.b : nullptr;
    std::string why;

    if (step == 0) {
        choose_recipe(map, w);
    } else if (end) {
        ImGui::PushID(step); /* the two ends' widgets keep their own states */
        end_step(map, ui, *end, step == 1 ? r.driver_a : r.driver_b);
        ImGui::PopID();
    } else {
        summary_step(map, w);
    }
    /* choosing a recipe on the first step may have changed the ends */
    if (w.a.tmpl < 0 || (PORTAL_RECIPES[w.recipe].driver_b && w.b.tmpl < 0)) {
        why = "There is no kind of portal to start from.";
    } else if (end && end->new_look && !end->draft.name[0]) {
        why = "Enter a name.";
    }
    if (wizard_end(w.frame, count, "Create and place", why.empty() ? nullptr : why.c_str()) == WizardEnd::Finished) {
        std::string err;
        const int a = made_end(ed, map, w.a, portals.own_a, err);
        const int b = two_way ? made_end(ed, map, w.b, portals.own_b, err) : -1;

        if (a >= 0 && (!two_way || b >= 0)) {
            portals.recipe = w.recipe;
            portals.tmpl_a = a;
            portals.tmpl_b = b;
            portals.second = false;
            ui.arm(-1);
            ed.brush.tool = Tool::Item;
        }
    }
}
