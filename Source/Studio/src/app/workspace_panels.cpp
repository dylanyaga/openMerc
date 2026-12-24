/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The workspace rail and the strip over the map. */
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "app/icon_button.h"
#include "app/colours.h"
#include "imgui.h"
#include "app/panels.h"
#include "app/workspace.h"
#include "view/map_view.h"
#include "world/map_flags.h"

namespace {

/* each workspace's picture in the box p0 - p1 */
void draw_glyph(ImDrawList *d, Workspace w, ImVec2 p0, ImVec2 p1, ImU32 c)
{
    const float sx = p1.x - p0.x, sy = p1.y - p0.y;
    auto at = [&](float fx, float fy) {
        return ImVec2(p0.x + sx * fx, p0.y + sy * fy);
    };

    switch (w) {
    case Workspace::Terrain: /* a floor tile and a wall */
        d->AddQuadFilled(at(0.1f, 0.7f), at(0.4f, 0.55f), at(0.7f, 0.7f), at(0.4f, 0.85f), c);
        d->AddQuad(at(0.3f, 0.45f), at(0.6f, 0.3f), at(0.9f, 0.45f), at(0.6f, 0.6f), c, 2);
        d->AddLine(at(0.3f, 0.45f), at(0.3f, 0.2f), c, 2);
        d->AddLine(at(0.6f, 0.3f), at(0.6f, 0.08f), c, 2);
        break;
    case Workspace::Move: /* four arrows */
        d->AddLine(at(0.5f, 0.1f), at(0.5f, 0.9f), c, 2);
        d->AddLine(at(0.1f, 0.5f), at(0.9f, 0.5f), c, 2);
        d->AddTriangleFilled(at(0.5f, 0.05f), at(0.38f, 0.22f), at(0.62f, 0.22f), c);
        d->AddTriangleFilled(at(0.5f, 0.95f), at(0.38f, 0.78f), at(0.62f, 0.78f), c);
        d->AddTriangleFilled(at(0.05f, 0.5f), at(0.22f, 0.38f), at(0.22f, 0.62f), c);
        d->AddTriangleFilled(at(0.95f, 0.5f), at(0.78f, 0.38f), at(0.78f, 0.62f), c);
        break;
    case Workspace::Flags: /* a flag on a pole */
        d->AddLine(at(0.3f, 0.1f), at(0.3f, 0.9f), c, 3);
        d->AddTriangleFilled(at(0.3f, 0.12f), at(0.8f, 0.3f), at(0.3f, 0.5f), c);
        break;
    case Workspace::Zones: /* a cloud */
        d->AddCircleFilled(at(0.35f, 0.55f), sx * 0.2f, c);
        d->AddCircleFilled(at(0.58f, 0.42f), sx * 0.24f, c);
        d->AddCircleFilled(at(0.75f, 0.6f), sx * 0.17f, c);
        d->AddRectFilled(at(0.3f, 0.55f), at(0.78f, 0.77f), c);
        break;
    case Workspace::Areas: /* a box with handles */
        d->AddRect(at(0.2f, 0.25f), at(0.8f, 0.75f), c, 0.f, 0, 2.f);
        for (float fx : {0.2f, 0.5f, 0.8f}) {
            for (float fy : {0.25f, 0.5f, 0.75f}) {
                if (fx != 0.5f || fy != 0.5f) {
                    d->AddRectFilled(at(fx - 0.06f, fy - 0.06f), at(fx + 0.06f, fy + 0.06f), c);
                }
            }
        }
        break;
    case Workspace::Items: /* a crate */
        draw_crate(d, p0, p1, c);
        break;
    case Workspace::Pentagrams: /* a five-pointed star */
        for (int i = 0; i < 5; i++) {
            const float a0 = -1.5708f + 1.2566f * (float)i * 2, a1 = -1.5708f + 1.2566f * (float)((i + 1) % 5) * 2;

            d->AddLine(at(0.5f + 0.4f * std::cos(a0), 0.52f + 0.4f * std::sin(a0)),
                       at(0.5f + 0.4f * std::cos(a1), 0.52f + 0.4f * std::sin(a1)), c, 2.f);
        }
        break;
    case Workspace::Portals: /* a ladder: two rails and rungs */
        d->AddLine(at(0.32f, 0.1f), at(0.32f, 0.9f), c, 2.f);
        d->AddLine(at(0.68f, 0.1f), at(0.68f, 0.9f), c, 2.f);
        for (float fy : {0.22f, 0.4f, 0.58f, 0.76f}) {
            d->AddLine(at(0.32f, fy), at(0.68f, fy), c, 2.f);
        }
        break;
    case Workspace::Spawners: /* a skull */
        d->AddCircle(at(0.5f, 0.42f), sx * 0.3f, c, 20, 2.f);
        d->AddCircleFilled(at(0.38f, 0.4f), sx * 0.07f, c);
        d->AddCircleFilled(at(0.62f, 0.4f), sx * 0.07f, c);
        d->AddLine(at(0.38f, 0.82f), at(0.62f, 0.82f), c, 2.f);
        d->AddLine(at(0.43f, 0.7f), at(0.43f, 0.82f), c, 2.f);
        d->AddLine(at(0.57f, 0.7f), at(0.57f, 0.82f), c, 2.f);
        break;
    case Workspace::Loot: /* a chest */
        d->AddRect(at(0.18f, 0.45f), at(0.82f, 0.85f), c, 2.f, 0, 2.f);
        d->AddLine(at(0.18f, 0.6f), at(0.82f, 0.6f), c, 2.f);
        d->AddRect(at(0.18f, 0.2f), at(0.82f, 0.45f), c, 4.f, 0, 2.f);
        d->AddRectFilled(at(0.45f, 0.55f), at(0.55f, 0.68f), c);
        break;
    case Workspace::Poles: /* a pole with a pennant */
        d->AddLine(at(0.4f, 0.08f), at(0.4f, 0.92f), c, 3.f);
        d->AddTriangleFilled(at(0.4f, 0.1f), at(0.85f, 0.25f), at(0.4f, 0.4f), c);
        d->AddLine(at(0.25f, 0.92f), at(0.55f, 0.92f), c, 3.f);
        break;
    case Workspace::Shrines: /* an altar with a flame */
        d->AddRect(at(0.2f, 0.55f), at(0.8f, 0.9f), c, 0.f, 0, 2.f);
        d->AddLine(at(0.12f, 0.55f), at(0.88f, 0.55f), c, 3.f);
        d->AddTriangleFilled(at(0.5f, 0.1f), at(0.38f, 0.45f), at(0.62f, 0.45f), c);
        break;
    case Workspace::Npcs: /* a person */
        d->AddCircleFilled(at(0.5f, 0.28f), sx * 0.15f, c);
        d->AddTriangleFilled(at(0.5f, 0.45f), at(0.22f, 0.85f), at(0.78f, 0.85f), c);
        break;
    case Workspace::Quests: /* a sheet with an exclamation mark */
        d->AddRect(at(0.2f, 0.1f), at(0.8f, 0.9f), c, 0.f, 0, 2.f);
        d->AddLine(at(0.5f, 0.25f), at(0.5f, 0.6f), c, 4.f);
        d->AddCircleFilled(at(0.5f, 0.74f), sx * 0.05f, c);
        break;
    case Workspace::Talk: /* a speech bubble */
        d->AddRect(at(0.12f, 0.15f), at(0.88f, 0.65f), c, 6.f, 0, 2.f);
        d->AddTriangleFilled(at(0.28f, 0.65f), at(0.5f, 0.65f), at(0.28f, 0.9f), c);
        for (const float x : {0.32f, 0.5f, 0.68f}) {
            d->AddCircleFilled(at(x, 0.4f), sx * 0.05f, c);
        }
        break;
    case Workspace::Recipes: /* a flask */
        d->AddRect(at(0.42f, 0.1f), at(0.58f, 0.4f), c, 0.f, 0, 2.f);
        d->AddTriangle(at(0.42f, 0.4f), at(0.58f, 0.4f), at(0.82f, 0.85f), c, 2.f);
        d->AddLine(at(0.42f, 0.4f), at(0.18f, 0.85f), c, 2.f);
        d->AddLine(at(0.18f, 0.85f), at(0.82f, 0.85f), c, 2.f);
        break;
    case Workspace::Art: /* a framed picture: a hill and a sun */
        d->AddRect(at(0.1f, 0.15f), at(0.9f, 0.85f), c, 0.f, 0, 2.f);
        d->AddTriangleFilled(at(0.2f, 0.75f), at(0.45f, 0.4f), at(0.7f, 0.75f), c);
        d->AddCircleFilled(at(0.7f, 0.35f), sx * 0.08f, c);
        break;
    case Workspace::Players: /* two people */
        for (const float dx : {-0.18f, 0.18f}) {
            d->AddCircleFilled(at(0.5f + dx, 0.32f), sx * 0.13f, c);
            d->AddTriangleFilled(at(0.5f + dx, 0.48f), at(0.3f + dx, 0.82f), at(0.7f + dx, 0.82f), c);
        }
        break;
    }
}

/* a button that shows whether it is on */
bool toggle(const char *label, bool &on, const char *tip)
{
    ImGui::PushStyleColor(ImGuiCol_Button, on ? ImVec4(0.55f, 0.42f, 0.1f, 1) : ImVec4(0.16f, 0.17f, 0.22f, 1));
    const bool hit = ImGui::SmallButton(label);

    ImGui::PopStyleColor();
    if (hit) {
        on = !on;
    }
    if (tip && ImGui::IsItemHovered()) {
        ImGui::SetTooltip("%s", tip);
    }
    return hit;
}

} // namespace

bool workspace_rail(Workspace &current, float height, const ToolIcons &icons)
{
    bool changed = false;
    /* in a low window the buttons get lower, not narrower: the names keep their room. Their letters shrink only when
       the picture above them would have no place left */
    const float wide = 56.f,
                high = std::clamp((height - 20.f) / WORKSPACES - ImGui::GetStyle().ItemSpacing.y, 14.f, wide);
    const float letters = std::clamp(high * 0.36f, 8.f, ImGui::GetFontSize());

    ImGui::SetNextWindowPos(ImVec2(0, ImGui::GetFrameHeight()));
    ImGui::SetNextWindowSize(ImVec2(wide + 12, height));
    if (ImGui::Begin("##rail", nullptr,
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoTitleBar |
                             ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus |
                             ImGuiWindowFlags_NoScrollbar)) {
        for (int i = 0; i < WORKSPACES; i++) {
            const WorkspaceInfo &w = workspace_info(workspace_at(i));
            const bool active = current == w.id;

            ImGui::PushID(i);
            if (ImGui::InvisibleButton("##ws", ImVec2(wide, high))) {
                if (!active) {
                    current = w.id;
                    changed = true;
                }
            }
            const ImVec2 p0 = ImGui::GetItemRectMin(), p1 = ImGui::GetItemRectMax();
            ImDrawList *d = ImGui::GetWindowDrawList();
            const bool hot = ImGui::IsItemHovered();
            const ImU32 ink = icon_button_frame(active);

            const float text_y = p1.y - letters - 3, side = text_y - 1 - (p0.y + 3); /* the picture is a square */
            const ImVec2 at((p0.x + p1.x - side) / 2, p0.y + 3), to(at.x + side, at.y + side);

            if (side >= 6) {
                if (icons.workspace((int)w.id)) { /* a picture from the icons folder, tinted like the drawn ones */
                    d->AddImage((ImTextureID)(uintptr_t)icons.workspace((int)w.id), at, to, ImVec2(0, 0), ImVec2(1, 1),
                                ink);
                } else {
                    draw_glyph(d, w.id, ImVec2(at.x + 2, at.y + 1), ImVec2(to.x - 2, to.y - 1), ink);
                }
            }
            const float room = ImGui::GetFont()->CalcTextSizeA(letters, 1000, 0, w.rail).x;

            d->AddText(ImGui::GetFont(), letters, ImVec2((p0.x + p1.x - room) / 2, text_y), ink, w.rail);
            if (hot) {
                if (w.key >= 0) {
                    ImGui::SetTooltip("%s (Ctrl+%d)\n%s", w.name, w.key, w.what);
                } else {
                    ImGui::SetTooltip("%s\n%s", w.name, w.what);
                }
            }
            ImGui::PopID();
        }
    }
    ImGui::End();
    return changed;
}

std::string mode_line(Workspace ws, const Editor &ed, const MapData &map, const SelectUi &sel, const ItemUi &items,
                      const NpcUi &npcs)
{
    const Brush &b = ed.brush;
    std::string s = std::string(workspace_info(ws).name) + "  -  " + tool_name(b.tool);
    const bool painting = b.tool == Tool::Pencil || b.tool == Tool::Rect || b.tool == Tool::Fill;
    const bool selecting = b.tool == Tool::Select || b.tool == Tool::Region || b.tool == Tool::Wand;

    if (ws == Workspace::Quests) {
        return std::string(workspace_info(ws).name) + "  -  choose a quest, edit its form";
    }
    if (ws == Workspace::Talk) {
        return std::string(workspace_info(ws).name) + "  -  choose a topic, edit its answers";
    }
    if (ws == Workspace::Recipes) {
        return std::string(workspace_info(ws).name) + "  -  choose a book, edit its rows";
    }
    if (ws == Workspace::Art) {
        return std::string(workspace_info(ws).name) + "  -  add new pictures, or look at the ones added";
    }
    if (ws == Workspace::Areas) {
        return s + "  -  click an area's name, then drag its handles";
    }
    if (b.tool == Tool::Item && ws == Workspace::Portals) {
        return s + "  -  click the map for the first end, then again for where it leads";
    }
    if (b.tool == Tool::Item && ws == Workspace::Poles) {
        return s + "  -  click the map to put a new pole there";
    }
    if (b.tool == Tool::Item && ws == Workspace::Shrines) {
        return s + "  -  click the map where the shrine goes: the whole room is built round it";
    }
    if (b.tool == Tool::Item) {
        if (ws == Workspace::Npcs) {
            return s + (npcs.armed >= 0 ? "  -  click the map to put " + armed_npc_name(map, npcs) + " there"
                                        : "  -  pick a kind in the list");
        }
        return s + (items.armed >= 0 ? "  -  click the map to place " + map.item_templates[(size_t)items.armed].name
                                     : "  -  pick a kind in the list");
    }
    if (painting) {
        char buf[128];

        if (b.layer == Layer::Flags) {
            const char *name = "?";

            for (const FlagInfo &f : map_flag_table()) {
                if (f.bit == b.flag_bit) {
                    name = f.name;
                }
            }
            snprintf(buf, sizeof(buf), "  -  %s %s", b.flag_on ? "set" : "clear", name);
        } else if (b.layer == Layer::Zone) {
            snprintf(buf, sizeof(buf), "  -  zone %d", b.zone);
        } else {
            snprintf(buf, sizeof(buf), "  -  %s %d", b.layer == Layer::Floor ? "background" : "foreground", b.sprite);
        }
        s += buf;
        if (b.tool == Tool::Pencil && b.size > 1) {
            s += "  -  brush " + std::to_string(b.size);
        }
        return s;
    }
    if (selecting) {
        std::string what;

        for (const auto &l : {std::make_pair(sel.mask.tiles, "tiles"), std::make_pair(sel.mask.items, "items"),
                              std::make_pair(sel.mask.npcs, "NPCs")}) {
            if (l.first) {
                what += (what.empty() ? "" : ", ") + std::string(l.second);
            }
        }
        s += "  -  selects " + (what.empty() ? std::string("nothing") : what);
        if (sel.mask.flags) {
            s += " with a chosen flag";
        }
    } else if (b.tool == Tool::Pick) {
        s += "  -  click a tile to take its value into the brush";
    }
    return s;
}

void map_bar(Workspace ws, ViewOptions &o, bool &zone_tint, bool &area_label, const std::string &mode, float x, float y)
{
    ImGui::SetNextWindowPos(ImVec2(x + 6, y + 6));
    ImGui::SetNextWindowBgAlpha(0.8f);
    if (ImGui::Begin("##mapbar", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                             ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoBringToFrontOnFocus)) {
        ImGui::TextColored(NOTE, "%s", mode.c_str());
        toggle("Background", o.show_floors, "draw the background: the ground tiles (a tile's sprite)");
        ImGui::SameLine();
        toggle("Foreground", o.show_fsprites,
               "draw the foreground: walls, trees and other objects (a tile's fsprite; off: none of them)");
        ImGui::SameLine();
        toggle("Decoration", o.show_decor, "draw what hangs on the walls and lies on the tables (a tile's decor)");
        ImGui::SameLine();
        toggle("Items", o.show_items, "draw the placed items");
        ImGui::SameLine();
        toggle("NPCs", o.show_npcs, "draw the NPCs (C)");
        ImGui::SameLine(0, 16);
        toggle("Hide walls", o.hide_walls,
               "draw each wall and tree as its shorter hidden sprite, as the game does (H)");
        ImGui::SameLine();
        toggle("See-through", o.transparent_walls, "draw walls see-through (T)");
        ImGui::SameLine();
        toggle("Light", o.light_radius, "the light the items give (O)");
        ImGui::SameLine(0, 16);
        toggle("Grid", o.grid, "tile grid, at zoom 1 and up (G)");
        if (ws == Workspace::Areas) {
            ImGui::SameLine(0, 16);
            toggle("Area names", area_label, "the area names (N)");
        }
        if (ws == Workspace::Zones) {
            ImGui::SameLine(0, 16);
            toggle("Zone tint", zone_tint, "tint the weather zones");
        }
    }
    ImGui::End();
}
