/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What the panels' coloured lines mean, and lines drawn in them. */
#ifndef STUDIO_COLOURS_H
#define STUDIO_COLOURS_H

#include <string>
#include "imgui.h"

inline constexpr ImVec4 GOOD(0.5f, 1, 0.5f, 1);  /* done, or ready to click */
inline constexpr ImVec4 BAD(1, 0.5f, 0.4f, 1);   /* wrong, or refused */
inline constexpr ImVec4 WARN(1, 0.55f, 0.3f, 1); /* works, but is hardly meant */
inline constexpr ImVec4 NOTE(1, 0.8f, 0.35f, 1); /* worth a look: not applied yet, not saved, a hint */

/* a line in a colour, wrapped at the panel's edge */
inline void coloured_text(const ImVec4 &colour, const std::string &text)
{
    ImGui::PushStyleColor(ImGuiCol_Text, colour);
    ImGui::TextWrapped("%s", text.c_str());
    ImGui::PopStyleColor();
}

/* an explanation: dim and wrapped (ImGui::TextDisabled runs off the panel's edge) */
inline void dim_text(const std::string &text)
{
    coloured_text(ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled), text);
}

#endif
