/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/goto_panel.h"
#include "imgui.h"

bool goto_popup(GotoUi &ui, const MapData &map, GotoHit &out)
{
    bool chosen = false;

    if (ui.want_open) {
        ImGui::OpenPopup("Go to");
        ui.want_open = false;
        ui.query[0] = 0;
    }
    ImGui::SetNextWindowSize(ImVec2(480, 360), ImGuiCond_Appearing);
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopup("Go to")) {
        return false;
    }
    if (ImGui::IsWindowAppearing()) {
        ImGui::SetKeyboardFocusHere();
    }
    ImGui::SetNextItemWidth(-1);
    const bool enter = ImGui::InputTextWithHint("##goto", "x,y or the name or number of an area, item or NPC", ui.query,
                                                sizeof(ui.query), ImGuiInputTextFlags_EnterReturnsTrue);
    const std::vector<GotoHit> hits = goto_find(map, ui.query);

    ImGui::BeginChild("##hits");
    for (size_t i = 0; i < hits.size(); i++) {
        ImGui::PushID((int)i);
        if (ImGui::Selectable(hits[i].label.c_str()) || (enter && i == 0)) {
            out = hits[i];
            chosen = true;
        }
        ImGui::PopID();
    }
    if (hits.empty() && ui.query[0]) {
        ImGui::TextDisabled("Nothing found");
    }
    ImGui::EndChild();
    if (chosen) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
    return chosen;
}
