/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* A button for one of several things to choose from: it stays bright while it is the chosen one. */
#ifndef FIGURES_CHOICE_H
#define FIGURES_CHOICE_H

#include "imgui.h"

inline bool choice(const char *name, bool chosen, ImVec2 size = {0, 0})
{
    ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(chosen ? ImGuiCol_ButtonActive : ImGuiCol_Button));
    const bool clicked = ImGui::Button(name, size);

    ImGui::PopStyleColor();
    return clicked;
}

#endif
