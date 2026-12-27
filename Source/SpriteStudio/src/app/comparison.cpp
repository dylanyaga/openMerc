/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/comparison.h"

#include "app/widgets.h"
#include "fit/compare.h"

namespace {

constexpr CutOut NARROW = {{0.12f, 0}, {0.88f, 1}}; /* most of them are, the way they stand first */

} // namespace

bool Comparison::with(int first, std::string &err)
{
    if (!first) {
        original.clear();
        compared = 0;
        return true;
    }
    PictureSet loaded;

    if (!load_original(graphics, first, loaded, err)) {
        return false;
    }
    original = std::move(loaded);
    compared = first;
    return true;
}

bool Comparison::panel(Textures &textures, std::string &err)
{
    ImGui::SeparatorText("Compare with");
    if (!compared) {
        return ImGui::Button("A character of the game...");
    }
    bool another = picture_button("##compared", textures.sprite(compared).id, ImVec2(96, 124), false, NARROW);

    ImGui::SameLine();
    ImGui::BeginGroup();
    ImGui::Text("character %d", compared);
    another |= ImGui::Button("Another...");
    if (ImGui::Button("Nobody")) {
        with(0, err);
    }
    ImGui::EndGroup();
    return another;
}

void Comparison::choose(Textures &textures, std::string &err)
{
    constexpr int IN_ROW = 8;
    int shown = 0;

    if (ImGui::BeginChild("all", ImVec2(IN_ROW * 78, 460))) {
        for (int first = 2000; first < 65000; first += 1024) {
            const Textures::Loaded t = textures.sprite(first);

            if (!t.id) {
                continue;
            }
            if (shown++ % IN_ROW) {
                ImGui::SameLine();
            }
            if (picture_button(std::to_string(first).c_str(), t.id, ImVec2(70, 96), first == compared, NARROW)) {
                err.clear();
                with(first, err);
                ImGui::CloseCurrentPopup();
            }
        }
    }
    ImGui::EndChild();
    if (ImGui::Button("Cancel")) {
        ImGui::CloseCurrentPopup();
    }
}
