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
#include "app/sprite_label.h"
#include "world/area_names.h"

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

void portal_list(Editor &ed, const MapData &map, ItemUi &ui, PortalUi &portals)
{
    (void)ed;
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##portalfilter", "filter by name, number, place or destination", ui.filter,
                             sizeof(ui.filter));
    ImGui::Checkbox("Only links with a problem", &portals.problems_only);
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
        const std::string title = std::string(link_group_name((LinkGroup)g)) + " (" + std::to_string(rows.size()) + ")";

        ImGui::SetNextItemOpen(!want.empty() || (chosen && (int)chosen->group == g) || rows.size() <= 30,
                               ImGuiCond_Once);
        if (!ImGui::CollapsingHeader(title.c_str())) {
            continue;
        }
        for (const Link *l : rows) {
            const PlacedItem &p = map.items[(size_t)l->item];
            char label[220];

            snprintf(label, sizeof(label), "%s%s  (%d,%d) -> %s", l->problem != LinkProblem::None ? "! " : "",
                     p.name.c_str(), p.x, p.y, where_text(*l).c_str());
            ImGui::PushID(p.number);
            if (l->problem != LinkProblem::None) {
                const Colour c = colour_of(*l);

                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(c.r / 255.f, c.g / 255.f, c.b / 255.f, 1));
            }
            if (ImGui::Selectable(label, ui.selected == l->item)) {
                ui.selected = l->item;
                ui.go_to = true;
            }
            if (l->problem != LinkProblem::None) {
                ImGui::PopStyleColor();
                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("%s", problem_text(l->problem));
                }
            }
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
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
    ImGui::SameLine();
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
        ImGui::SetNextItemWidth(90);
        ImGui::InputInt("x", &dx, 0);
        edited |= ImGui::IsItemDeactivatedAfterEdit();
        ImGui::SameLine();
        ImGui::SetNextItemWidth(90);
        ImGui::InputInt("y", &dy, 0);
        edited |= ImGui::IsItemDeactivatedAfterEdit();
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
        ImGui::SameLine();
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

            snprintf(label, sizeof(label), "%s  (%d,%d)  %s##p%d", o.name.c_str(), o.x, o.y,
                     back ? "leads back" : "no way back", partner);
            if (ImGui::Selectable(label)) {
                ui.selected = partner;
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
    for (const Link &l : portals.links) {
        const PlacedItem &p = map.items[(size_t)l.item];

        if (!l.dest.editable()) {
            view.tags.push_back({p.x, p.y, l.dest.kind == DestKind::LabExam ? "lab" : "server", 170, 170, 190});
            continue;
        }
        if (l.problem == LinkProblem::OffMap) {
            view.tags.push_back({p.x, p.y, "leads nowhere", 255, 80, 80});
            continue;
        }
        const Colour c = colour_of(l);

        view.wires.push_back({p.x, p.y, l.dest.x, l.dest.y, c.r, c.g, c.b, l.item == selected_item});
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
