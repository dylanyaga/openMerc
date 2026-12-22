/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/minimap_window.h"

#include <algorithm>
#include "imgui.h"
#include "view/minimap.h"

void MinimapWindow::draw(MapView &view, const SDL_FRect &area)
{
    if (!shown || !view.overview_picture()) {
        return;
    }
    const ImGuiIO &io = ImGui::GetIO();
    const float mw = 256, mh = iso ? 128.f : 256.f;
    const double last_tile = MAP_SIZE - 1;
    MiniMap mm;

    mm.iso = iso;
    mm.size = mw;
    mm.map_size = MAP_SIZE;
    mm.zoom = zoom;
    mm.centre_on(view.camera.centre);
    ImGui::SetNextWindowPos(ImVec2(area.x + area.w - mw - 12, area.y + area.h - mh - 12));
    ImGui::SetNextWindowSize(ImVec2(mw + 4, mh + 4));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(2, 2));
    if (ImGui::Begin("##minimap", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_NoScrollbar)) {
        const ImVec2 p0 = ImGui::GetCursorScreenPos();
        const ImTextureID picture = (ImTextureID)(uintptr_t)view.overview_picture();
        const float edge = 0.5f / (float)MAP_SIZE, f = 1.f - edge; /* the texture's first and last pixel centres */
        ImDrawList *d = ImGui::GetWindowDrawList();
        const auto on_screen = [&](Vec at) { /* a place on the zoomed picture */
                                             return ImVec2(p0.x + (float)at.x, p0.y + (float)at.y);
        };
        const auto to_mini = [&](Vec world) {
            return on_screen(mm.to_picture(world));
        };

        ImGui::SetNextItemAllowOverlap(); /* the buttons drawn over it take their own clicks */
        ImGui::InvisibleButton("##minimapbutton", ImVec2(mw, mh));
        const bool dragging = ImGui::IsItemActive();

        if (ImGui::IsItemHovered() && io.MouseWheel != 0) {
            zoom = MiniMap::step(zoom, io.MouseWheel > 0 ? 1 : -1);
        }
        d->PushClipRect(p0, ImVec2(p0.x + mw, p0.y + mh), true);
        if (iso) {
            const auto corner = [&](double x, double y) {
                return to_mini(tile_centre(x, y));
            };
            const ImVec2 a = corner(0, 0), b = corner(last_tile, 0), c = corner(last_tile, last_tile),
                         e = corner(0, last_tile);

            d->AddImageQuad(picture, a, b, c, e, ImVec2(edge, edge), ImVec2(f, edge), ImVec2(f, f), ImVec2(edge, f));
            d->AddQuad(a, b, c, e, IM_COL32(120, 120, 140, 255));
        } else {
            /* the main view turned a quarter (not skewed): y runs across, x runs down; the picture is x across, so it is
               drawn transposed */
            const auto at = [&](double x, double y) { /* a place of the unzoomed picture */
                                                      return on_screen({(x - mm.origin.x) * mm.zoom,
                                                                        (y - mm.origin.y) * mm.zoom});
            };
            const ImVec2 a = at(0, 0), b = at(mw, 0), c = at(mw, mh), e = at(0, mh);

            d->AddImageQuad(picture, a, b, c, e, ImVec2(edge, edge), ImVec2(edge, f), ImVec2(f, f), ImVec2(f, edge));
            d->AddQuad(a, b, c, e, IM_COL32(120, 120, 140, 255));
        }
        /* what the main view shows: a rectangle in world pixels (turned, on the grid) */
        const double hw = area.w / 2 / view.camera.zoom, hh = area.h / 2 / view.camera.zoom;
        const Vec c = view.camera.centre;
        const ImVec2 q[4] = {to_mini({c.x - hw, c.y - hh}), to_mini({c.x + hw, c.y - hh}),
                             to_mini({c.x + hw, c.y + hh}), to_mini({c.x - hw, c.y + hh})};

        d->AddQuad(q[0], q[1], q[2], q[3], IM_COL32(0, 0, 0, 255), 4.f);
        d->AddQuad(q[0], q[1], q[2], q[3], IM_COL32(255, 220, 60, 255), 2.f);
        d->PopClipRect();
        if (dragging) {
            int x, y;

            world_to_tile(mm.from_picture({io.MousePos.x - p0.x, io.MousePos.y - p0.y}), x, y);
            view.centre_on(std::clamp(x, 0, MAP_SIZE - 1), std::clamp(y, 0, MAP_SIZE - 1));
        }
        ImGui::SetCursorScreenPos(ImVec2(p0.x + 4, p0.y + 4));
        buttons();
    }
    ImGui::End();
    ImGui::PopStyleVar();
}

void MinimapWindow::buttons()
{
    for (const bool side : {false, true}) { /* a two-sided switch: the chosen side is lit */
        if (side) {
            ImGui::SameLine(0, 0);
        }
        ImGui::PushStyleColor(ImGuiCol_Button,
                              iso == side ? ImVec4(0.75f, 0.55f, 0.1f, 1) : ImVec4(0.12f, 0.14f, 0.2f, 0.85f));
        if (ImGui::SmallButton(side ? "Isometric" : "Grid")) {
            iso = side;
        }
        ImGui::PopStyleColor();
    }
    ImGui::SameLine(0, 6);
    if (ImGui::SmallButton("-")) {
        zoom = MiniMap::step(zoom, -1);
    }
    ImGui::SameLine(0, 2);
    if (ImGui::SmallButton("+")) {
        zoom = MiniMap::step(zoom, 1);
    }
    ImGui::SameLine(0, 4);
    ImGui::Text("x%d", (int)zoom);
}
