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

float &sprite_cell_size()
{
    static float size = 56;

    return size;
}

void sprite_zoom_slider()
{
    ImGui::SetNextItemWidth(120);
    ImGui::SliderFloat("##spritezoom", &sprite_cell_size(), 32, 160, "zoom %.0f");
    sprite_cell_size() = std::clamp(sprite_cell_size(), 32.f, 160.f);
}

int sprite_cell_columns()
{
    return std::max(1,
                    (int)(ImGui::GetContentRegionAvail().x / (sprite_cell_size() + ImGui::GetStyle().ItemSpacing.x)));
}

bool sprite_cell(const Sprite *s, bool current)
{
    const float side = sprite_cell_size();
    const bool hit = ImGui::InvisibleButton("##cell", ImVec2(side, side));
    const ImVec2 p0 = ImGui::GetItemRectMin(), p1 = ImGui::GetItemRectMax();
    ImDrawList *d = ImGui::GetWindowDrawList();

    d->AddRectFilled(p0, p1, ImGui::IsItemHovered() ? IM_COL32(60, 75, 110, 255) : IM_COL32(40, 55, 90, 255));
    if (s) {
        const float k = std::min((side - 6) / (float)s->w, (side - 6) / (float)s->h);
        const float w = (float)s->w * k, h = (float)s->h * k;
        const ImVec2 a(p0.x + (side - w) / 2, p0.y + (side - h) / 2);

        d->AddImage((ImTextureID)(uintptr_t)s->texture, a, ImVec2(a.x + w, a.y + h));
    } else {
        d->AddText(ImVec2(p0.x + side / 2 - 4, p0.y + side / 2 - 7), IM_COL32(200, 200, 200, 255), "?");
    }
    d->AddRect(p0, p1, current ? IM_COL32(255, 200, 60, 255) : IM_COL32(25, 30, 50, 255), 0, 0, current ? 3.f : 1.f);
    return hit;
}
