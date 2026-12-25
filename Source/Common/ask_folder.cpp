/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "Common/ask_folder.h"

#include <cstdio>
#include <utility>
#include <vector>

#include "Common/ui_frame.h"
#include "imgui.h"

namespace {

constexpr ImVec4 WRONG(1, 0.5f, 0.4f, 1);
constexpr float WIDTH = 600; /* of what is wrong, before it goes on in the next line */

} // namespace

AskFolder::AskFolder(SDL_Window *over, std::string asked, std::string explained, Good is_good)
    : window(over), title(std::move(asked)), text(std::move(explained)), good(std::move(is_good))
{}

void AskFolder::look()
{
    answered = good(folder, problem);
}

void AskFolder::frame()
{
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    char typed[1024];

    if (std::vector<std::string> chosen; dialog.chosen(chosen)) {
        folder = chosen[0];
        look();
    }
    ImGui::SetNextWindowPos(ImVec2(screen.x / 2, screen.y / 2), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    if (ImGui::Begin(title.c_str(), nullptr,
                     ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse)) {
        ImGui::TextUnformatted(text.c_str());
        snprintf(typed, sizeof(typed), "%s", folder.c_str());
        ImGui::SetNextItemWidth(460);
        const bool enter = ImGui::InputText("##folder", typed, sizeof(typed), ImGuiInputTextFlags_EnterReturnsTrue);

        folder = typed;
        ImGui::SameLine();
        if (ImGui::Button("Browse...")) {
            dialog.folder(window);
        }
        if (!problem.empty()) {
            ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + WIDTH);
            ImGui::TextColored(WRONG, "%s", problem.c_str());
            ImGui::PopTextWrapPos();
        }
        ImGui::BeginDisabled(folder.empty());
        if (ImGui::Button("Use this folder") || (enter && !folder.empty())) {
            look();
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        quit = ImGui::Button("Quit") || quit;
    }
    ImGui::End();
}

bool AskFolder::wait(SDL_Renderer *renderer, const std::string &screenshot)
{
    for (int frames = 0; !answered; frames++) {
        const bool save = !screenshot.empty() && frames >= SETTLED;

        if (asked_to_close() || quit) {
            return false;
        }
        show_frame(renderer, save ? screenshot : "", [this] { frame(); });
        if (save) {
            return false;
        }
    }
    return true;
}
