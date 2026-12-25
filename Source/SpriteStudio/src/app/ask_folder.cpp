/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/ask_folder.h"

#include <cstdio>
#include <vector>

#include "app/colours.h"
#include "imgui.h"

std::string settings_file()
{
    char *const own = SDL_GetPrefPath("openMerc", "Sprite Studio");
    const std::string out = own ? std::string(own) + "settings.toml" : "";

    SDL_free(own);
    return out;
}

AskFolder::AskFolder(SDL_Window *over) : window(over)
{}

void AskFolder::look()
{
    found = resources_in(folder, problem);
}

void AskFolder::frame()
{
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    char text[1024];

    if (std::vector<std::string> chosen; dialog.chosen(chosen)) {
        folder = chosen[0];
        look();
    }
    ImGui::SetNextWindowPos(ImVec2(screen.x / 2, screen.y / 2), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    if (ImGui::Begin("Where is the Resources folder?", nullptr,
                     ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse)) {
        ImGui::TextUnformatted(
                "Sprite Studio could not find it. The characters are in there (Figures), and the game's\n"
                "pictures (Graphics). It is in the top folder of openMerc. Your answer is remembered.");
        snprintf(text, sizeof(text), "%s", folder.c_str());
        ImGui::SetNextItemWidth(460);
        const bool enter = ImGui::InputText("##folder", text, sizeof(text), ImGuiInputTextFlags_EnterReturnsTrue);

        folder = text;
        ImGui::SameLine();
        if (ImGui::Button("Browse...")) {
            dialog.folder(window);
        }
        if (!problem.empty()) {
            ImGui::TextColored(BAD, "%s", problem.c_str());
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
