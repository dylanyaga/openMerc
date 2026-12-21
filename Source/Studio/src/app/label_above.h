/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Helpers for narrow panels. A caption above a box instead of beside it, so the box is never squeezed and the
   caption never cut off. Use it as the widget's label: ImGui::InputInt(label_above("number", 110), &n). */
#ifndef STUDIO_LABEL_ABOVE_H
#define STUDIO_LABEL_ABOVE_H

#include <algorithm>
#include <cfloat>
#include <cstdio>

#include "imgui.h"
#include "app/help_marker.h"

/* Draws `label` (wrapped) and sets the next widget's width: `width` or what is left of the line, whichever is
   smaller (0 = all of it). Returns the hidden id the widget takes; valid until the next call. */
inline const char *label_above(const char *label, float width = 0, const char *help = nullptr)
{
    static char id[256];

    if (help) {
        caption_with_help(label, help);
    } else {
        ImGui::TextWrapped("%s", label);
    }
    snprintf(id, sizeof(id), "##%s", label);
    const float room = ImGui::GetContentRegionAvail().x;

    ImGui::SetNextItemWidth(width > 0 ? std::min(width, room) : -FLT_MIN);
    return id;
}

/* Call before a button that may share the line with the previous widget: puts it there when it fits, else it stays
   on its own line (a row of buttons wraps instead of running off the panel). `label` is the button's text. */
inline void same_line_if_fits(const char *label)
{
    const ImGuiStyle &st = ImGui::GetStyle();
    const float right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
    const float need = ImGui::CalcTextSize(label, nullptr, true).x + 2 * st.FramePadding.x;

    if (ImGui::GetItemRectMax().x + st.ItemSpacing.x + need <= right) {
        ImGui::SameLine();
    }
}

#endif
