/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/char_grid.h"
#include <SDL3/SDL_timer.h>
#include <algorithm>
#include <cstdint>
#include <string>
#include "imgui.h"
#include "world/anim.h"

namespace {

/* the client's pictures step about ten times a second */
constexpr int STEP_MS = 100;

/* how large the figures are drawn; what does not fit its box is cut off */
float grid_zoom = 2;

} // namespace

void draw_figure(const Sprite &s, ImVec2 p0, ImVec2 p1)
{
    const float w = (float)s.w * grid_zoom, h = (float)s.h * grid_zoom, x = (p0.x + p1.x - w) / 2;
    ImDrawList *d = ImGui::GetWindowDrawList();

    d->PushClipRect(p0, p1, true);
    d->AddImage((ImTextureID)(uintptr_t)s.texture, ImVec2(x, p1.y - h), ImVec2(x + w, p1.y));
    d->PopClipRect();
}

namespace {

bool cell(const CharFrames &frame, int index, ImVec2 size, bool current)
{
    const FrameRun &r = character_runs()[(size_t)index];
    int missing = 0;

    for (int i = 0; i < r.count; i++) {
        missing += !frame(r.offset + i);
    }
    ImGui::PushID(index);
    const bool hit = ImGui::InvisibleButton("##run", size);
    const ImVec2 p0 = ImGui::GetItemRectMin(), p1 = ImGui::GetItemRectMax();
    ImDrawList *d = ImGui::GetWindowDrawList();

    ImGui::PopID();
    d->AddRectFilled(p0, p1, ImGui::IsItemHovered() ? IM_COL32(95, 100, 110, 255) : IM_COL32(72, 76, 84, 255));
    if (const Sprite *s = frame(r.offset + (int)(SDL_GetTicks() / STEP_MS) % r.count)) {
        draw_figure(*s, p0, p1);
    }
    if (missing) {
        const std::string text = std::to_string(missing) + " missing";

        d->AddText(ImVec2(p0.x + 3, p0.y + 2), IM_COL32(255, 110, 90, 255), text.c_str());
    }
    d->AddRect(p0, p1,
               current   ? IM_COL32(255, 200, 60, 255)
               : missing ? IM_COL32(220, 80, 60, 255)
                         : IM_COL32(40, 40, 50, 255),
               0, 0, current ? 3.f : 1.f);
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("%s, facing %s", r.action, r.direction.c_str());
    }
    return hit;
}

} // namespace

bool char_grid(const CharFrames &frame, int &selected)
{
    /* round the compass as it looks on screen */
    static const char *const FACING[8] = {"down", "down-left", "left",  "up-left",
                                          "up",   "up-right",  "right", "down-right"};
    static const char *const DOING[10] = {"stand",        "walk", "attack", "pick up or drop", "surround attack",
                                          "other attack", "bow",  "wave",   "give or use",     "skill"};
    const std::vector<FrameRun> &runs = character_runs();
    const int before = selected;
    const float label = 78;
    const float cw =
            std::max(48.f, (ImGui::GetContentRegionAvail().x - label - 24 * ImGui::GetStyle().CellPadding.x) / 10);
    const ImVec2 size(cw, 50 * grid_zoom);

    ImGui::SetNextItemWidth(160);
    ImGui::SliderFloat("size", &grid_zoom, 1, 3, "%.1fx");
    if (ImGui::BeginTable("##runs", 11, ImGuiTableFlags_SizingFixedFit)) {
        ImGui::TableSetupColumn("facing", ImGuiTableColumnFlags_WidthFixed, label);
        for (const char *d : DOING) {
            ImGui::TableSetupColumn(d, ImGuiTableColumnFlags_WidthFixed, cw);
        }
        ImGui::TableNextRow();
        for (int c = 0; c < 10; c++) {
            ImGui::TableSetColumnIndex(c + 1);
            ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + cw);
            ImGui::TextUnformatted(DOING[c]);
            ImGui::PopTextWrapPos();
        }
        for (const char *facing : FACING) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(facing);
            for (int i = 0; i < (int)runs.size(); i++) {
                const FrameRun &r = runs[(size_t)i];

                if (r.direction != facing) {
                    continue;
                }
                for (int c = 0; c < 10; c++) {
                    if (std::string(r.action) == DOING[c]) {
                        ImGui::TableSetColumnIndex(c + 1);
                        if (cell(frame, i, size, selected == i)) {
                            selected = i;
                        }
                    }
                }
            }
        }
        ImGui::EndTable();
    }
    ImGui::SeparatorText("Turning");
    int column = 0;

    for (int i = 0; i < (int)runs.size(); i++) {
        if (std::string(runs[(size_t)i].action) != "turn") {
            continue;
        }
        if (column) {
            ImGui::SameLine();
        }
        ImGui::BeginGroup();
        if (cell(frame, i, size, selected == i)) {
            selected = i;
        }
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + cw);
        ImGui::TextUnformatted(runs[(size_t)i].direction.c_str());
        ImGui::PopTextWrapPos();
        ImGui::EndGroup();
        column = (column + 1) % 8;
    }
    return selected != before;
}
