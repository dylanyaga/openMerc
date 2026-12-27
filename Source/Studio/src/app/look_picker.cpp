/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/look_picker.h"

#include <algorithm>
#include <string>
#include <vector>
#include "imgui.h"
#include "app/sprite_label.h"
#include "world/looks.h"

bool look_list(const SpriteChoice &choice, TomlValue &sprite, float height)
{
    constexpr float ROW = 58;
    bool changed = false;
    char *filter = choice.chooser->look_filter;

    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##lookfilter", "Filter by name or wearer", filter, sizeof(choice.chooser->look_filter));
    ImGui::BeginChild("##looks", ImVec2(0, height), ImGuiChildFlags_Borders);
    const bool opened = ImGui::IsWindowAppearing();

    for (const Look &look : looks(*choice.map, *choice.art)) {
        if (!look_matches(look, filter)) {
            continue;
        }
        const bool now = look.sprite == sprite.integer;

        ImGui::PushID(look.sprite);
        if (picture_row(choice.store->get(look.sprite), look.name, now, ROW)) {
            sprite.integer = look.sprite;
            changed = !now;
        }
        if (now && opened) {
            ImGui::SetScrollHereY();
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", look_wearers(look).c_str());
        }
        ImGui::PopID();
    }
    ImGui::EndChild();
    return changed;
}

bool look_field(const SpriteChoice &choice, TomlValue &sprite, const char *none)
{
    constexpr float BUTTON = 48;
    const std::vector<Look> all = looks(*choice.map, *choice.art);
    const auto now =
            std::find_if(all.begin(), all.end(), [&](const Look &look) { return look.sprite == sprite.integer; });
    const char *const label = now != all.end()     ? now->name.c_str()
                              : sprite.integer > 0 ? "Not a character. Choose a look..."
                              : none               ? none
                                                   : "Choose a look...";
    bool changed = false;

    ImGui::BeginChild("##look", ImVec2(0, BUTTON + 2 * ImGui::GetStyle().FramePadding.y), ImGuiChildFlags_FrameStyle,
                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    if (picture_row(sprite.integer > 0 ? choice.store->get((int)sprite.integer) : nullptr, label, false, BUTTON)) {
        choice.chooser->look_filter[0] = 0;
        ImGui::OpenPopup("##choose");
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Click to choose another look%s",
                          now == all.end() ? "" : ("\n" + look_wearers(*now)).c_str());
    }
    ImGui::SetNextWindowSize(ImVec2(320, 0));
    if (ImGui::BeginPopup("##choose")) {
        if (none && ImGui::Button(none)) {
            changed = sprite.integer != 0;
            sprite.integer = 0;
            ImGui::CloseCurrentPopup();
        }
        changed |= look_list(choice, sprite, 460);
        if (changed) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::EndChild();
    return changed;
}
