/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/sprite_cell.h"
#include <algorithm>
#include <cstdint>
#include "imgui.h"
#include "world/sprite_names.h"

namespace {
const float CELL_W = 64, CELL_H = 96; /* at zoom 1 */
}

float &sprite_zoom()
{
    static float zoom = 1;

    return zoom;
}

void sprite_zoom_slider()
{
    ImGui::SetNextItemWidth(120);
    ImGui::SliderFloat("##spritezoom", &sprite_zoom(), 0.5f, 2.5f, "Zoom %.1fx");
    sprite_zoom() = std::clamp(sprite_zoom(), 0.5f, 2.5f);
}

float sprite_cell_width()
{
    return CELL_W * sprite_zoom();
}

float sprite_cell_height()
{
    return CELL_H * sprite_zoom();
}

int sprite_cell_columns()
{
    return std::max(1, (int)((ImGui::GetContentRegionAvail().x + ImGui::GetStyle().ItemSpacing.x) /
                             (sprite_cell_width() + ImGui::GetStyle().ItemSpacing.x)));
}

void sprite_cell_grid(int count, int columns, float below, const std::function<void(int)> &cell)
{
    ImGuiListClipper clip;

    clip.Begin((count + columns - 1) / columns, sprite_cell_height() + below + ImGui::GetStyle().ItemSpacing.y);
    while (clip.Step()) {
        for (int i = clip.DisplayStart * columns; i < std::min(clip.DisplayEnd * columns, count); i++) {
            if (i % columns) {
                ImGui::SameLine();
            }
            cell(i);
        }
    }
}

bool sprite_cell(const Sprite *s, bool current)
{
    const float cw = sprite_cell_width(), ch = sprite_cell_height();
    const bool hit = ImGui::InvisibleButton("##cell", ImVec2(cw, ch));
    const ImVec2 p0 = ImGui::GetItemRectMin(), p1 = ImGui::GetItemRectMax();
    ImDrawList *d = ImGui::GetWindowDrawList();

    d->AddRectFilled(p0, p1, ImGui::IsItemHovered() ? IM_COL32(60, 75, 110, 255) : IM_COL32(40, 55, 90, 255));
    if (s) { /* the game's scale (the zoom), or smaller when it does not fit; standing on the bottom middle */
        const float k = std::min({sprite_zoom(), (cw - 6) / (float)s->w, (ch - 6) / (float)s->h});
        const float w = (float)s->w * k, h = (float)s->h * k;
        const ImVec2 a(p0.x + (cw - w) / 2, p1.y - 3 - h);

        d->AddImage((ImTextureID)(uintptr_t)s->texture, a, ImVec2(a.x + w, a.y + h));
    } else {
        d->AddText(ImVec2(p0.x + cw / 2 - 4, p0.y + ch / 2 - 7), IM_COL32(200, 200, 200, 255), "?");
    }
    d->AddRect(p0, p1, current ? IM_COL32(255, 200, 60, 255) : IM_COL32(25, 30, 50, 255), 0, 0, current ? 3.f : 1.f);
    return hit;
}

void sprite_cell_tooltip(SpriteStore &store, int nr)
{
    const Sprite *const s = store.get(nr);
    const std::string called = sprite_names().of(nr);

    ImGui::BeginTooltip();
    ImGui::TextUnformatted(sprite_name(store.known(), nr).c_str());
    if (!called.empty()) {
        ImGui::TextDisabled("%s", called.c_str());
    }
    if (s) {
        ImGui::TextDisabled("%d x %d pixels", s->w, s->h);
        ImGui::Image((ImTextureID)(uintptr_t)s->texture, ImVec2((float)s->w, (float)s->h));
    }
    ImGui::EndTooltip();
}
