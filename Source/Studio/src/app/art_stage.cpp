/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/art_stage.h"
#include <cmath>
#include <cstdint>

void art_stage(const StageScene &scene, ImVec2 size, float zoom)
{
    constexpr int REACH = 4; /* tiles drawn each way from the middle */
    const ImVec2 p0 = ImGui::GetCursorScreenPos(), p1(p0.x + size.x, p0.y + size.y);
    /* on whole pixels, or seams show between the tiles */
    const ImVec2 middle(std::floor(p0.x + size.x / 2), std::floor(p0.y + size.y * 0.68f));
    ImDrawList *d = ImGui::GetWindowDrawList();
    /* a picture stands on its anchor, bottom middle; tile (x, y) is at (16 (x + y), 8 (x - y)) from the middle */
    const auto draw = [&](const Sprite *s, int x, int y) {
        if (!s || !s->texture) {
            return;
        }
        const ImVec2 at(middle.x + zoom * 16 * (float)(x + y), middle.y + zoom * 8 * (float)(x - y));
        const float w = zoom * (float)s->w, h = zoom * (float)s->h;

        d->AddImage((ImTextureID)(uintptr_t)s->texture, ImVec2(at.x - w / 2, at.y - h), ImVec2(at.x + w / 2, at.y));
    };

    ImGui::Dummy(size);
    d->PushClipRect(p0, p1, true);
    /* sharp pixels, as the map is drawn: blended edges leave dark lines between the tiles */
    d->AddCallback(ImGui::GetPlatformIO().DrawCallback_SetSamplerNearest, nullptr);
    d->AddRectFilled(p0, p1, IM_COL32(12, 12, 18, 255));
    for (int y = REACH; y >= -REACH; y--) {
        for (int x = -REACH; x <= REACH; x++) {
            const unsigned pick = (unsigned)((x + REACH) * 7 + (y + REACH) * 13 + (x + REACH) * (y + REACH));

            draw(scene.mix.empty() ? scene.ground : scene.mix[pick % scene.mix.size()], x, y);
        }
    }
    if (scene.row) {
        draw(scene.thing, 0, 1); /* back to front */
    }
    draw(scene.person, 1, 1); /* two tiles' width to the right of the thing */
    draw(scene.thing, 0, 0);
    if (scene.row) {
        draw(scene.thing, 0, -1);
    }
    d->AddCallback(ImGui::GetPlatformIO().DrawCallback_SetSamplerLinear, nullptr);
    d->PopClipRect();
    d->AddRect(p0, p1, IM_COL32(90, 90, 110, 255));
}
