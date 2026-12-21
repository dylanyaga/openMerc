/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* A small raised "?" after a caption; hovering it shows a longer explanation. For the engine's jargon. */
#ifndef STUDIO_HELP_MARKER_H
#define STUDIO_HELP_MARKER_H

#include "imgui.h"

/* A "?" in a smaller size, raised, on the line of the widget before it; hovering shows `tip` (several lines are fine).
   Draws nothing when `tip` is empty. */
inline void help_marker(const char *tip)
{
    if (!tip || !tip[0]) {
        return;
    }
    const float size = ImGui::GetFontSize() * 0.72f;

    ImGui::SameLine(0, 3);
    ImGui::PushID(tip);
    ImGui::InvisibleButton("##help", ImVec2(size * 0.8f, ImGui::GetTextLineHeight()));
    const ImVec2 p = ImGui::GetItemRectMin();
    const bool hot = ImGui::IsItemHovered();

    ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(), size, ImVec2(p.x, p.y - size * 0.25f),
                                        hot ? IM_COL32(255, 220, 120, 255) : IM_COL32(150, 160, 190, 255), "?");
    if (hot && ImGui::BeginTooltip()) {
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 24);
        ImGui::TextUnformatted(tip);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
    ImGui::PopID();
}

/* a caption with its "?" */
inline void caption_with_help(const char *caption, const char *tip)
{
    ImGui::TextUnformatted(caption);
    help_marker(tip);
}

#endif
