/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/sprite_label.h"
#include <algorithm>
#include <cstdint>
#include "imgui.h"
#include "world/record_file.h"
#include "world/sprite_names.h"

void sprite_preview(const Sprite *s, float box, int alpha, unsigned tint)
{
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImDrawList *d = ImGui::GetWindowDrawList();
    const float square = 8;

    ImGui::Dummy(ImVec2(box, box));
    for (float y = 0; y < box; y += square) { /* a checker board shows how clear the sprite is */
        for (float x = 0; x < box; x += square) {
            const bool dark = ((int)(x / square) + (int)(y / square)) % 2 == 0;

            d->AddRectFilled(ImVec2(p0.x + x, p0.y + y),
                             ImVec2(p0.x + std::min(x + square, box), p0.y + std::min(y + square, box)),
                             dark ? IM_COL32(70, 70, 78, 255) : IM_COL32(110, 110, 120, 255));
        }
    }
    if (!s) {
        return;
    }
    float c[4];

    look_colour(alpha, tint, c);
    const float k = std::min({box / (float)s->w, box / (float)s->h, 2.f});
    const float w = (float)s->w * k, h = (float)s->h * k;
    const ImVec2 a(p0.x + (box - w) / 2, p0.y + (box - h) / 2); /* centred in the square */

    d->AddImage((ImTextureID)(uintptr_t)s->texture, a, ImVec2(a.x + w, a.y + h), ImVec2(0, 0), ImVec2(1, 1),
                ImGui::ColorConvertFloat4ToU32(ImVec4(c[0], c[1], c[2], c[3])));
}

int form_sprite(const TomlTable &form)
{
    const TomlValue *sp = toml_find(form, "sprite");

    if (!sp) {
        return 0;
    }
    return sp->array.empty() ? (int)sp->integer : (int)sp->array[0].integer;
}

void form_preview(SpriteStore &store, const TomlTable &form, int sprite, int name_sprite, float box)
{
    const Sprite *s = sprite > 0 ? store.get(sprite) : nullptr;
    const int alpha = (int)table_int(form, "alpha");
    const unsigned tint = (unsigned)table_int(form, "tint");

    sprite_preview(s, box, alpha, tint);
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("How the game draws it with this form's alpha and tint (not applied yet)");
    }
    ImGui::SameLine();
    ImGui::BeginGroup();
    const std::string name = sprite_names().of(name_sprite >= 0 ? name_sprite : sprite);

    ImGui::TextUnformatted(sprite_name(store.known(), sprite).c_str());
    if (!name.empty()) {
        ImGui::TextDisabled("%s", name.c_str());
    }
    if (alpha > 0 || tint) {
        ImGui::TextDisabled("Alpha %s, tint %s", alpha > 0 ? std::to_string(alpha).c_str() : "opaque",
                            tint ? "set" : "none");
    }
    ImGui::EndGroup();
}

bool picture_row(const Sprite *s, const std::string &text, bool chosen, float row)
{
    const bool clicked = ImGui::Selectable(("##" + text).c_str(), chosen, 0, ImVec2(0, row));
    const ImVec2 at = ImGui::GetItemRectMin();
    ImDrawList *d = ImGui::GetWindowDrawList();

    if (s) {
        const float k = std::min({row / (float)s->w, row / (float)s->h, 2.f});

        d->AddImage((ImTextureID)(uintptr_t)s->texture, at, ImVec2(at.x + (float)s->w * k, at.y + (float)s->h * k));
    }
    d->AddText(ImVec2(at.x + row + 8, at.y + (row - ImGui::GetTextLineHeight()) / 2), ImGui::GetColorU32(ImGuiCol_Text),
               text.c_str());
    return clicked;
}

void sprite_chip(SpriteStore &store, int sprite, const char *fallback, float box)
{
    const Sprite *s = sprite > 0 ? store.get(sprite) : nullptr;

    sprite_preview(s, box, 0, 0);
    ImGui::SameLine();
    const std::string name = sprite_names().of(sprite);

    ImGui::BeginGroup();
    if (!name.empty() || *fallback) {
        ImGui::TextUnformatted(name.empty() ? fallback : name.c_str());
    }
    ImGui::TextDisabled("%s", sprite_name(store.known(), sprite).c_str());
    ImGui::EndGroup();
}
