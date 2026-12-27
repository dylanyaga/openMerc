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

#include <algorithm>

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
    std::string unlisted;
    const std::vector<GameCharacter> listed = characters_of_game(graphics, unlisted);
    const auto at = std::ranges::find(listed, first, &GameCharacter::first);

    original = std::move(loaded);
    compared = first;
    name = at == listed.end() ? "Character" : at->name;
    return true;
}

bool Comparison::panel(Textures &textures, std::string &err)
{
    ImGui::SeparatorText("Compare with");
    if (!compared) {
        return ImGui::Button("Choose a game character...");
    }
    bool another = picture_button("##compared", textures.sprite(compared).id, ImVec2(96, 124), false, NARROW);

    ImGui::SameLine();
    ImGui::BeginGroup();
    ImGui::TextUnformatted(name.c_str());
    ImGui::TextDisabled("Picture %d", compared); /* the commands go by this number */
    another |= ImGui::Button("Change...");
    if (ImGui::Button("None")) {
        with(0, err);
    }
    ImGui::EndGroup();
    return another;
}

void Comparison::begin()
{
    problem.clear();
    all = characters_of_game(graphics, problem);
    if (all.empty() && problem.empty()) {
        problem = "There are no characters in " + graphics;
    }
}

void Comparison::choose(Textures &textures, std::string &err)
{
    constexpr int IN_ROW = 8;
    int shown = 0;

    if (ImGui::BeginChild("all", ImVec2(IN_ROW * 78 + ImGui::GetStyle().ScrollbarSize, 460))) {
        for (const GameCharacter &a : all) {
            const Textures::Loaded t = textures.sprite(a.first);

            if (!t.id) {
                continue;
            }
            if (shown++ % IN_ROW) {
                ImGui::SameLine();
            }
            if (picture_button(std::to_string(a.first).c_str(), t.id, ImVec2(70, 96), a.first == compared, NARROW)) {
                err.clear();
                with(a.first, err);
                ImGui::CloseCurrentPopup();
            }
            help(a.name.c_str());
        }
    }
    ImGui::EndChild();
    show_problem(problem);
    if (ImGui::Button("Cancel")) {
        ImGui::CloseCurrentPopup();
    }
}
