/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/widgets.h"

#include <cstdio>
#include <vector>

#include "app/textures.h"

namespace {

constexpr ImU32 CHOSEN = IM_COL32(255, 210, 90, 255), HOVERED = IM_COL32(150, 160, 190, 255),
                FRAME = IM_COL32(60, 62, 78, 255);

} // namespace

void help(const char *tip)
{
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) {
        ImGui::SetTooltip("%s", tip);
    }
}

void show_problem(const std::string &problem)
{
    if (!problem.empty()) {
        ImGui::TextColored(BAD, "%s", problem.c_str());
    }
}

void label(const char *name, float at)
{
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(name);
    ImGui::SameLine(at);
}

bool choice(const char *name, bool chosen, ImVec2 size)
{
    ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(chosen ? ImGuiCol_ButtonActive : ImGuiCol_Button));
    const bool clicked = ImGui::Button(name, size);

    ImGui::PopStyleColor();
    return clicked;
}

bool picture_button(const char *id, ImTextureID picture, ImVec2 size, bool chosen, const CutOut &cut)
{
    const bool clicked = ImGui::InvisibleButton(id, size);
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    ImDrawList *d = ImGui::GetWindowDrawList();

    d->AddRectFilled(a, b, PICTURE_BACK, 4);
    if (picture) {
        const Sharp sharp(d);

        d->AddImage(picture, a, b, cut.from, cut.to);
    }
    d->AddRect(a, b, chosen ? CHOSEN : ImGui::IsItemHovered() ? HOVERED : FRAME, 4, chosen ? 2.f : 1.f);
    return clicked;
}

bool tile(size_t i, const std::string &name, ImTextureID picture, const CutOut &cut, bool chosen)
{
    constexpr float WIDE = 84, HIGH = 96;

    if (i % 3) {
        ImGui::SameLine(0, 6);
    }
    ImGui::BeginGroup();
    const float left = ImGui::GetCursorPosX(), top = ImGui::GetCursorPosY();
    const bool clicked = picture_button(name.c_str(), picture, ImVec2(WIDE, HIGH), chosen, cut);

    ImGui::PushTextWrapPos(left + WIDE);
    ImGui::TextWrapped("%s", name.c_str());
    ImGui::PopTextWrapPos();
    ImGui::SetCursorPos(ImVec2(left, top + HIGH + 2 * ImGui::GetTextLineHeight() + 6));
    ImGui::Dummy(ImVec2(WIDE, 1));
    ImGui::EndGroup();
    return clicked;
}

Typed text_box(const char *id, const char *hint, std::string &text, float width, size_t most)
{
    std::vector<char> typed(most);

    snprintf(typed.data(), typed.size(), "%s", text.c_str());
    ImGui::SetNextItemWidth(width);
    const bool entered =
            ImGui::InputTextWithHint(id, hint, typed.data(), typed.size(), ImGuiInputTextFlags_EnterReturnsTrue);

    text = typed.data();
    return entered ? Typed::Entered : ImGui::IsItemEdited() ? Typed::Changed : Typed::Nothing;
}
