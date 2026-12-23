/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/scenery_panel.h"

#include <algorithm>
#include "app/help_marker.h"
#include "app/label_above.h"
#include "imgui.h"

namespace {

constexpr int TABLE_TOP = 28;   /* the middle of a table's top is this far above its tile's foot */
constexpr int GROUND = 8;       /* and the middle of the tile's floor this far */
constexpr int FACE_MIDDLE = 32; /* a good height for what hangs on a wall */
constexpr int FACE_ASIDE = 8;   /* the middle of each of its two faces is this far beside the wall's own */

/* the first of the tiles that has what the form is about, -1 for none */
template <class Has> int first_of(const MapData &map, const std::set<int> &tiles, Has has)
{
    const auto at = std::find_if(tiles.begin(), tiles.end(), [&](int i) { return has(map.tiles[(size_t)i]); });

    return at == tiles.end() ? -1 : *at;
}

} // namespace

void hang(const Sprite *s, HangOn where, int &right, int &down)
{
    /* what is there of the picture, seen from the middle of its lower edge: left, right, top, bottom */
    int x0 = 0, x1 = 0, y0 = -16, y1 = 0;

    if (s && s->w > 0) {
        int l = s->w, r = -1, t = s->h, b = -1;

        for (int y = 0; y < s->h; y++) {
            for (int x = 0; x < s->w; x++) {
                if (s->opaque_at(x, y)) {
                    l = std::min(l, x), r = std::max(r, x + 1);
                    t = std::min(t, y), b = std::max(b, y + 1);
                }
            }
        }
        if (r >= 0) {
            x0 = l - s->w / 2, x1 = r - s->w / 2;
            y0 = t - s->h, y1 = b - s->h;
        }
    }
    right = -(x0 + x1) / 2 + (where == HangOn::LeftFace ? -FACE_ASIDE : where == HangOn::RightFace ? FACE_ASIDE : 0);
    /* on a table it stands in front of the middle, a little less deep than its foot is on the floor */
    down = where == HangOn::Table ? -y1 - (TABLE_TOP - GROUND / 2) : -(y0 + y1) / 2 - FACE_MIDDLE;
}

bool shift_boxes(const Sprite *s, int &right, int &down)
{
    static const struct {
        const char *label, *tip;
        HangOn where;
    } places[] = {{"Left face", "on the wall's face that looks down and left", HangOn::LeftFace},
                  {"Right face", "on the wall's face that looks down and right", HangOn::RightFace},
                  {"Table", "on the top of a table", HangOn::Table}};
    bool changed = false;

    changed = ImGui::InputInt(label_above("Pixels right", 120,
                                          "how far the picture is moved from the tile's own place; "
                                          "less than nothing: to the left"),
                              &right, 1, 8);
    changed = ImGui::InputInt(label_above("Pixels down", 120, "less than nothing: up"), &down, 1, 8) || changed;
    for (const auto &p : places) {
        if (&p != places) {
            same_line_if_fits(p.label);
        }
        if (ImGui::SmallButton(p.label)) {
            hang(s, p.where, right, down);
            changed = true;
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", p.tip);
        }
    }
    same_line_if_fits("Its own place");
    if (ImGui::SmallButton("Its own place")) {
        right = down = 0;
        changed = true;
    }
    right = std::clamp(right, -Editor::MAX_SHIFT, Editor::MAX_SHIFT);
    down = std::clamp(down, -Editor::MAX_SHIFT, Editor::MAX_SHIFT);
    return changed;
}

void decor_form(Editor &ed, const MapData &map, SpriteStore &store, const std::set<int> &tiles)
{
    const int first = first_of(map, tiles, [](const Tile &t) { return t.decor != 0; });

    if (!ImGui::CollapsingHeader("Decoration", ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }
    if (first < 0) {
        ImGui::TextDisabled("Click a decoration on the map with the Select tool to move it.");
        return;
    }
    const Tile &t = map.tiles[(size_t)first];
    int right = t.decor_x, down = t.decor_y;

    ImGui::TextDisabled("Drag it on the map, press the arrow keys (with Shift: 8 pixels), or:");
    ImGui::PushID("decor");
    if (shift_boxes(store.get(t.decor), right, down)) {
        ed.place_decor(tiles, right, down);
    }
    ImGui::PopID();
}

void table_form(Editor &ed, const MapData &map, const std::set<int> &tiles)
{
    const int first = first_of(map, tiles, [](const Tile &t) { return t.fsprite != 0; });

    if (first < 0 || !ImGui::CollapsingHeader("Things on it", ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }
    const Tile &t = map.tiles[(size_t)first];
    bool table = (t.flags & MF_SURFACE) != 0;
    int right = t.item_x, up = -t.item_y;
    std::set<int> with; /* only the tiles that have a foreground */

    for (int i : tiles) {
        if (map.tiles[(size_t)i].fsprite) {
            with.insert(i);
        }
    }
    bool changed = ImGui::Checkbox("Things can be put on it", &table);

    help_marker("a table: players can put things on it and take them again, though they cannot walk there");
    if (changed && table && !right && !up) {
        up = TABLE_TOP - GROUND;
    }
    changed = ImGui::InputInt(label_above("Height in pixels", 120,
                                          "how much higher than on the floor an item on this "
                                          "tile is drawn: the height of the table's top"),
                              &up, 1, 8) ||
              changed;
    changed = ImGui::InputInt(label_above("To the right", 120, "how far to the right an item on this tile is drawn"),
                              &right, 1, 8) ||
              changed;
    if (changed) {
        ed.set_table(with, table, right, -up);
    }
}
