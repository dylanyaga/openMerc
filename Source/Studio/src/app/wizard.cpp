/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/wizard.h"

#include "imgui.h"
#include "app/label_above.h"

bool wizard_begin(Wizard &w, const char *title, const char *const *steps, int count, float width, float height)
{
    if (w.opening) {
        ImGui::OpenPopup(title);
        w.opening = false;
        w.open = true;
    }
    if (!w.open) {
        return false;
    }
    const ImVec2 screen = ImGui::GetIO().DisplaySize;

    ImGui::SetNextWindowPos(ImVec2(screen.x / 2, screen.y / 2), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(width, height), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_NoSavedSettings)) {
        w.open = false;
        return false;
    }
    for (int i = 0; i < count; i++) {
        if (i) {
            ImGui::SameLine();
            ImGui::TextDisabled(">");
            ImGui::SameLine();
        }
        if (i == w.step) {
            ImGui::TextColored(ImVec4(1, 0.85f, 0.4f, 1), "%s", steps[i]);
        } else {
            ImGui::TextDisabled("%s", steps[i]);
        }
    }
    ImGui::Separator();
    /* the step scrolls; the buttons below stay where they are */
    ImGui::BeginChild("##step", ImVec2(0, -ImGui::GetFrameHeightWithSpacing() * 2));
    ImGui::PushTextWrapPos(0.0f);
    return true;
}

WizardEnd wizard_end(Wizard &w, int count, const char *finish, const char *blocker)
{
    WizardEnd out = WizardEnd::None;

    ImGui::PopTextWrapPos();
    ImGui::EndChild();
    ImGui::Separator();
    ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1), "%s", blocker ? blocker : "");
    ImGui::BeginDisabled(w.step == 0);
    if (ImGui::Button("Back")) {
        w.step--;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(blocker != nullptr);
    if (ImGui::Button(w.step + 1 < count ? "Next" : finish)) {
        if (w.step + 1 < count) {
            w.step++;
        } else {
            out = WizardEnd::Finished;
        }
    }
    ImGui::EndDisabled();
    same_line_if_fits("Cancel");
    if (ImGui::Button("Cancel")) {
        out = WizardEnd::Cancelled;
    }
    if (out != WizardEnd::None) {
        ImGui::CloseCurrentPopup();
        w.open = false;
    }
    ImGui::EndPopup();
    return out;
}
