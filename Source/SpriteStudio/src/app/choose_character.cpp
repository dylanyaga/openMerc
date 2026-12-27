/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/choose_character.h"

#include <filesystem>

#include "app/widgets.h"

std::string choose_character(const std::vector<CharacterFile> &characters, const std::string &open, Textures &textures)
{
    constexpr int IN_ROW = 5;
    std::string chosen;
    int shown = 0;

    for (const auto &[path, picture] : characters) {
        ImGui::BeginGroup();
        if (picture_button(path.c_str(), textures.in_place(path, picture), ImVec2(96, 128), path == open,
                           cut_between(8, 0, 56, PICTURE_SIZE))) {
            chosen = path;
        }
        ImGui::TextUnformatted(std::filesystem::path(path).stem().string().c_str());
        ImGui::EndGroup();
        if (++shown % IN_ROW) {
            ImGui::SameLine();
        }
    }
    ImGui::NewLine();
    if (ImGui::Button("Cancel") || !chosen.empty()) {
        ImGui::CloseCurrentPopup();
    }
    return chosen;
}
