/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The square buttons of the tools and of the workspace rail: the same frame, and the drawings both use. */
#ifndef STUDIO_ICON_BUTTON_H
#define STUDIO_ICON_BUTTON_H

#include "imgui.h"

/* the frame of the button just made (an InvisibleButton): lit when chosen, lighter under the mouse; returns the colour
   its picture is drawn in */
inline ImU32 icon_button_frame(bool chosen, bool off = false)
{
    const ImVec2 p0 = ImGui::GetItemRectMin(), p1 = ImGui::GetItemRectMax();
    ImDrawList *d = ImGui::GetWindowDrawList();

    d->AddRectFilled(p0, p1,
                     chosen                   ? IM_COL32(150, 110, 20, 255)
                     : ImGui::IsItemHovered() ? IM_COL32(60, 60, 80, 255)
                                              : IM_COL32(35, 35, 48, 255));
    d->AddRect(p0, p1, chosen ? IM_COL32(255, 210, 90, 255) : IM_COL32(90, 90, 110, 255));
    return off ? IM_COL32(95, 95, 105, 255) : chosen ? IM_COL32(255, 240, 200, 255) : IM_COL32(210, 210, 225, 255);
}

/* a crate (the Items workspace, the Place tool) in the box p0 - p1 */
inline void draw_crate(ImDrawList *d, ImVec2 p0, ImVec2 p1, ImU32 c)
{
    auto at = [&](float fx, float fy) {
        return ImVec2(p0.x + (p1.x - p0.x) * fx, p0.y + (p1.y - p0.y) * fy);
    };

    d->AddRect(at(0.22f, 0.25f), at(0.78f, 0.78f), c, 0.f, 0, 2.f);
    d->AddLine(at(0.22f, 0.45f), at(0.78f, 0.45f), c, 2);
    d->AddLine(at(0.5f, 0.45f), at(0.5f, 0.78f), c, 2);
}

#endif
