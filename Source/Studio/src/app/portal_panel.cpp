/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/portal_panel.h"

#include <algorithm>
#include <cctype>
#include "imgui.h"
#include "app/label_above.h"
#include "app/list_table.h"
#include "app/sprite_label.h"
#include "world/area_names.h"
#include "world/list_order.h"

namespace {

std::string lower_text(std::string s)
{
    for (char &c : s) {
        c = (char)std::tolower((unsigned char)c);
    }
    return s;
}

struct Colour {
    Uint8 r, g, b;
};

Colour colour_of(const Link &l)
{
    if (l.problem == LinkProblem::OffMap || l.problem == LinkProblem::Blocked) {
        return {255, 80, 80};
    }
    if (l.problem == LinkProblem::NoReturn) {
        return {255, 190, 60};
    }
    if (l.group == LinkGroup::OneWay) {
        return {110, 170, 255};
    }
    return {90, 220, 120};
}

const char *problem_text(LinkProblem p)
{
    switch (p) {
    case LinkProblem::OffMap:
        return "leads off the map (or to 0,0)";
    case LinkProblem::Blocked:
        return "the tile it leads to blocks the way";
    case LinkProblem::NoReturn:
        return "a portal stands there, but it does not lead back";
    case LinkProblem::None:
        break;
    }
    return "";
}

std::string where_text(const Link &l)
{
    if (l.dest.kind == DestKind::LabExam) {
        return "lab exam room";
    }
    if (!l.dest.editable()) {
        return "decided by the server";
    }
    return std::to_string(l.dest.x) + "," + std::to_string(l.dest.y);
}

} // namespace

const Link *link_of(const PortalUi &ui, int item)
{
    for (const Link &l : ui.links) {
        if (l.item == item) {
            return &l;
        }
    }
    return nullptr;
}

void refresh_links(const MapData &map, PortalUi &portals, int selected_item)
{
    const bool clicked = ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsMouseReleased(ImGuiMouseButton_Left);
    const double now = ImGui::GetTime();

    if (!clicked && portals.links_at >= 0 && now - portals.links_at < 0.5 && portals.links_for == selected_item &&
        portals.links_items == map.items.size()) {
        return;
    }
    portals.links = portal_links(map, selected_item);
    portals.links_for = selected_item;
    portals.links_items = map.items.size();
    portals.links_at = now;
}

void portal_list(Editor &ed, const MapData &map, ItemUi &ui, PortalUi &portals)
{
    (void)ed;
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##portalfilter", "filter by name, number, place or destination", ui.filter,
                             sizeof(ui.filter));
    ImGui::Checkbox("Only links with a problem", &portals.problems_only);
    ImGui::Checkbox("Also draw the way back", &portals.show_back);
    ImGui::TextDisabled("Alt+click a portal: go to where it leads. Alt+click where it leads: go to the portal.");
    const std::string want = lower_text(ui.filter);
    int problems = 0;

    for (const Link &l : portals.links) {
        problems += l.problem != LinkProblem::None;
    }
    ImGui::TextDisabled("%zu portals, %d with a problem", portals.links.size(), problems);
    ImGui::BeginChild("##portals");
    const Link *chosen = ui.selected >= 0 ? link_of(portals, ui.selected) : nullptr;

    for (int g = 0; g < LINK_GROUPS; g++) {
        std::vector<const Link *> rows;

        for (const Link &l : portals.links) {
            const PlacedItem &p = map.items[(size_t)l.item];

            if ((int)l.group != g || (portals.problems_only && l.problem == LinkProblem::None)) {
                continue;
            }
            if (!want.empty() && lower_text(p.name).find(want) == std::string::npos &&
                std::to_string(p.number) != want && (std::to_string(p.x) + "," + std::to_string(p.y)) != want &&
                where_text(l) != want) {
                continue;
            }
            rows.push_back(&l);
        }
        if (rows.empty()) {
            continue;
        }
        std::stable_sort(rows.begin(), rows.end(), [&](const Link *a, const Link *b) {
            return name_first(map.items[(size_t)a->item], map.items[(size_t)b->item]);
        });
        const std::string title = std::string(link_group_name((LinkGroup)g)) + " (" + std::to_string(rows.size()) + ")";

        if (!want.empty() || (chosen && (int)chosen->group == g && portals.opened_for != chosen->item)) {
            ImGui::SetNextItemOpen(true);
        }
        if (!ImGui::CollapsingHeader((title + "###group" + std::to_string(g)).c_str())) {
            continue;
        }
        if (!begin_list("##rows", {{"Name", -2}, {"At", 70}, {"Leads to", 0}}, false)) {
            continue;
        }
        for (const Link *l : rows) {
            const PlacedItem &p = map.items[(size_t)l->item];
            char label[220], at[32];

            snprintf(label, sizeof(label), "%s%s", l->problem != LinkProblem::None ? "! " : "", p.name.c_str());
            snprintf(at, sizeof(at), "(%d,%d)", p.x, p.y);
            ImGui::PushID(p.number);
            if (l->problem != LinkProblem::None) {
                const Colour c = colour_of(*l);

                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(c.r / 255.f, c.g / 255.f, c.b / 255.f, 1));
            }
            if (list_row(label, ui.selected == l->item)) {
                ui.selected = l->item;
                ui.go_to = true;
            }
            if (l->problem != LinkProblem::None && ImGui::IsItemHovered()) {
                ImGui::SetTooltip("%s", problem_text(l->problem));
            }
            list_cell(at);
            list_cell(where_text(*l).c_str());
            if (l->problem != LinkProblem::None) {
                ImGui::PopStyleColor();
            }
            ImGui::PopID();
        }
        end_list();
    }
    portals.opened_for = chosen ? chosen->item : -1;
    ImGui::EndChild();
}

/* the templates (indices) of the portal family that have this driver and a destination that can be set */
std::vector<int> portal_templates(const MapData &map, int driver_nr)
{
    std::vector<int> out;

    for (size_t i = 0; i < map.item_templates.size(); i++) {
        const ItemTemplate &t = map.item_templates[i];

        if (!t.deleted && table_int(t.table, "driver") == driver_nr && destination_of(t.table, 0, 0).editable()) {
            out.push_back((int)i);
        }
    }
    return out;
}

/* the recipe's own template number if it exists, else the first with the driver, else -1 */
int default_template(const MapData &map, int driver_nr, int number)
{
    const std::vector<int> all = portal_templates(map, driver_nr);

    for (int i : all) {
        if (map.item_templates[(size_t)i].number == number) {
            return i;
        }
    }
    return all.empty() ? -1 : all[0];
}

bool template_combo(const char *label, const MapData &map, int driver_nr, int &chosen)
{
    bool changed = false;
    const std::string shown = chosen >= 0 && chosen < (int)map.item_templates.size()
                                      ? std::to_string(map.item_templates[(size_t)chosen].number) + "  " +
                                                map.item_templates[(size_t)chosen].name
                                      : "none";

    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo(label, shown.c_str())) {
        for (int i : portal_templates(map, driver_nr)) {
            const ItemTemplate &t = map.item_templates[(size_t)i];
            const std::string row = std::to_string(t.number) + "  " + t.name;

            if (ImGui::Selectable(row.c_str(), chosen == i)) {
                chosen = i;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

int template_sprite(const MapData &map, int tmpl)
{
    if (tmpl < 0 || tmpl >= (int)map.item_templates.size()) {
        return 0;
    }
    const TomlValue *sp = table_find(map.item_templates[(size_t)tmpl].table, "sprite");

    return sp && !sp->array.empty() ? (int)sp->array[0].integer : 0;
}

void portal_place_panel(const MapData &map, PortalUi &portals)
{
    const PortalRecipe &now = PORTAL_RECIPES[portals.recipe];

    /* the Place tool picked without the wizard: the recipe's own portals */
    if (portals.tmpl_a < 0) {
        portals.tmpl_a = default_template(map, now.driver_a, now.default_a);
        portals.tmpl_b = now.driver_b ? default_template(map, now.driver_b, now.default_b) : -1;
    }
    const auto name = [&map](int t) {
        return t >= 0 && t < (int)map.item_templates.size() ? map.item_templates[(size_t)t].name.c_str() : "?";
    };

    ImGui::TextUnformatted(now.name);
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", now.what);
    ImGui::PopStyleColor();
    ImGui::BulletText("%s: %s", now.driver_b ? "first end" : "portal", name(portals.tmpl_a));
    if (now.driver_b) {
        ImGui::BulletText("second end: %s", name(portals.tmpl_b));
    }
    ImGui::Separator();
    if (!portals.second) {
        ImGui::TextWrapped("Click the map where the %s goes.", now.driver_b ? "first end" : "portal");
    } else {
        ImGui::TextColored(ImVec4(0.5f, 1, 0.5f, 1), "The first end is at %d, %d.", portals.first_x, portals.first_y);
        ImGui::TextWrapped(now.driver_b ? "Now click where the second end goes: they will lead to each other."
                                        : "Now click where it leads.");
        if (ImGui::SmallButton("Start again (Esc)")) {
            portals.second = false;
        }
    }
}

ItemPanelResult portal_form(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui, PortalUi &portals)
{
    ItemPanelResult out;

    if (ui.selected >= (int)map.items.size() || (ui.selected >= 0 && map.items[(size_t)ui.selected].deleted)) {
        ui.selected = -1;
    }
    if (ui.selected < 0) {
        portals.picking = false;
        ImGui::TextWrapped("Click a portal on the map or in the list. Alt+click jumps to where it leads.");
        return out;
    }
    PlacedItem &it = map.items[(size_t)ui.selected];
    const Link *link = link_of(portals, ui.selected);

    follow_item(ui, it);
    ImGui::Text("%s", it.name.c_str());
    ImGui::TextDisabled("item %d at %d, %d  %s", it.number, it.x, it.y, area_names_at(map.areas, it.x, it.y).c_str());
    if (link) {
        ImGui::TextDisabled("%s", link_group_name(link->group));
    }
    if (ImGui::Button("Delete")) {
        ed.delete_item(ui.selected);
        return out;
    }
    same_line_if_fits("Go to");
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
    if (link && link->dest.editable()) {
        int dx = link->dest.x, dy = link->dest.y;
        bool edited = false;

        ImGui::TextUnformatted("Leads to");
        if (begin_list("##dest", {{"x", 0}, {"y", 0}}, false)) {
            ImGui::TableNextRow();
            box_cell();
            ImGui::InputInt("##x", &dx, 0);
            edited |= ImGui::IsItemDeactivatedAfterEdit();
            box_cell();
            ImGui::InputInt("##y", &dy, 0);
            edited |= ImGui::IsItemDeactivatedAfterEdit();
            end_list();
        }
        if (edited) {
            set_destination(ui.form, it.x, it.y, dx, dy);
            apply();
        }
        ImGui::TextDisabled("%s", area_names_at(map.areas, link->dest.x, link->dest.y).c_str());
        if (link->dest.kind == DestKind::Relative) {
            ImGui::TextDisabled("(a ladder keeps it as a step from itself)");
        }
        if (ImGui::Button(portals.picking ? "Click the map... (Esc cancels)" : "Pick on the map")) {
            portals.picking = !portals.picking;
        }
        same_line_if_fits("Go to where it leads");
        if (ImGui::Button("Go to where it leads")) {
            portals.go_destination = true;
        }
        if (link->problem != LinkProblem::None) {
            const Colour c = colour_of(*link);

            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(c.r / 255.f, c.g / 255.f, c.b / 255.f, 1));
            ImGui::TextWrapped("%s", problem_text(link->problem));
            ImGui::PopStyleColor();
        }
    } else if (link && link->dest.kind == DestKind::LabExam) {
        ImGui::TextWrapped("This portal solves a lab when taken: the server sends the player to the lab's exam "
                           "room, so where it leads is not set here.");
    } else {
        ImGui::TextWrapped("Where this leads is decided by the server's code (the labyrinth entrance, a gate), so "
                           "there is nothing to set here.");
    }
    if (link && !link->partners.empty()) {
        ImGui::Spacing();
        ImGui::TextUnformatted("Near where it leads");
        for (int partner : link->partners) {
            const PlacedItem &o = map.items[(size_t)partner];
            const bool back = std::find(link->returns.begin(), link->returns.end(), partner) != link->returns.end();
            char label[200];

            snprintf(label, sizeof(label), "%s  (%d,%d)##p%d", o.name.c_str(), o.x, o.y, partner);
            if (ImGui::Selectable(label)) {
                ui.selected = partner;
                ui.go_to = true;
            }
            ImGui::TextDisabled("    %s", back ? "leads back" : "does not lead back");
        }
    }
    if (link && !link->round.empty()) {
        ImGui::Spacing();
        ImGui::TextUnformatted("The way back, taken in turn");
        for (int step : link->round) {
            const PlacedItem &o = map.items[(size_t)step];
            char label[200];

            snprintf(label, sizeof(label), "%s  (%d,%d)##r%d", o.name.c_str(), o.x, o.y, step);
            if (ImGui::Selectable(label)) {
                ui.selected = step;
                ui.go_to = true;
            }
        }
    }
    ImGui::Spacing();
    form_preview(store, ui.form, form_sprite(ui.form));
    if (ImGui::CollapsingHeader("All fields") && item_fields(map, ui)) {
        apply();
    }
    return out;
}

void portal_overlay(const MapData &map, const PortalUi &portals, int selected_item, MapView &view)
{
    view.wires.clear();
    view.rings.clear();
    /* only the selected portal draws its line (and, when asked, those of its way back): every link at once is a tangle */
    const Link *picked = selected_item >= 0 ? link_of(portals, selected_item) : nullptr;
    for (const Link &l : portals.links) {
        const PlacedItem &p = map.items[(size_t)l.item];
        const bool chosen = l.item == selected_item;

        /* every portal is labelled with its name; the lines are for the selected one */
        if (!l.dest.editable()) {
            const char *how = l.dest.kind == DestKind::LabExam ? "lab" : "server";

            view.tags.push_back({p.x, p.y, p.name + " (" + how + ")", 170, 170, 190});
            continue;
        }
        if (l.problem == LinkProblem::OffMap) {
            view.tags.push_back({p.x, p.y, p.name + " (leads nowhere)", 255, 80, 80});
            continue;
        }
        view.tags.push_back({p.x, p.y, p.name, 230, 230, 230});
        const auto holds = [&](const std::vector<int> &v) {
            return std::find(v.begin(), v.end(), l.item) != v.end();
        };
        const bool back = portals.show_back && picked && (holds(picked->returns) || holds(picked->round));

        if (!chosen && !back) {
            continue;
        }
        const Colour c = colour_of(l);

        view.wires.push_back({p.x, p.y, l.dest.x, l.dest.y, c.r, c.g, c.b, chosen});
        view.rings.push_back({l.dest.x, l.dest.y, c.r, c.g, c.b});
    }
}

bool portal_jump(const MapData &map, PortalUi &portals, int x, int y, int &to_x, int &to_y)
{
    const int item = MapData::inside(x, y) ? map.item_at(x, y) : -1;

    if (item >= 0) {
        const Link *l = link_of(portals, item);

        if (l && l->dest.editable() && MapData::inside(l->dest.x, l->dest.y)) {
            to_x = l->dest.x;
            to_y = l->dest.y;
            return true;
        }
    }
    const std::vector<int> leading = links_leading_to(portals.links, x, y, 0);

    if (leading.empty()) {
        return false;
    }
    const Link &l = portals.links[(size_t)leading[(size_t)(std::max(portals.jump_cycle, 0) % (int)leading.size())]];

    portals.jump_cycle++;
    to_x = map.items[(size_t)l.item].x;
    to_y = map.items[(size_t)l.item].y;
    return true;
}
