/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "view/map_view.h"

#include <algorithm>
#include <cmath>
#include "Common/areas.h"
#include "imgui.h"
#include "world/map_flags.h"

namespace {

const double ZOOMS[] = {1.0 / 16, 1.0 / 8, 1.0 / 4, 1.0 / 2, 1, 2, 3, 4};
const int ZOOM_COUNT = (int)(sizeof(ZOOMS) / sizeof(ZOOMS[0]));
const double OVERVIEW_BELOW = 0.5; /* drawing every sprite is too much below this */
const double TALLEST = 320;        /* world pixels: the tallest sprite stands this far above its anchor */

Vec middle_of(SDL_FRect a)
{
    return {a.x + a.w / 2, a.y + a.h / 2};
}

/* quads gathered per texture and drawn together */
struct Batch {
    SDL_Renderer *renderer;
    SDL_Texture *texture = nullptr;
    std::vector<SDL_Vertex> verts;
    std::vector<int> indices;

    explicit Batch(SDL_Renderer *r) : renderer(r)
    {}
    void flush()
    {
        if (!verts.empty()) {
            SDL_RenderGeometry(renderer, texture, verts.data(), (int)verts.size(), indices.data(), (int)indices.size());
        }
        verts.clear();
        indices.clear();
    }
    void quad(SDL_Texture *t, float x, float y, float w, float h, float alpha = 1)
    {
        if (t != texture || verts.size() > 60000) {
            flush();
            texture = t;
        }
        const int base = (int)verts.size();
        const SDL_FColor white = {1, 1, 1, alpha};

        verts.push_back({{x, y}, white, {0, 0}});
        verts.push_back({{x + w, y}, white, {1, 0}});
        verts.push_back({{x + w, y + h}, white, {1, 1}});
        verts.push_back({{x, y + h}, white, {0, 1}});
        for (int i : {0, 1, 2, 0, 2, 3}) {
            indices.push_back(base + i);
        }
    }
};

} // namespace

void MapView::centre_on(int x, int y)
{
    camera.centre = tile_centre(x, y);
}

bool MapView::showing_overview() const
{
    return options.force_overview || camera.zoom < OVERVIEW_BELOW;
}

void MapView::zoom_by(int steps, Vec cursor, Vec area_middle)
{
    int at = 0;

    for (int i = 0; i < ZOOM_COUNT; i++) {
        if (std::fabs(ZOOMS[i] - camera.zoom) < std::fabs(ZOOMS[at] - camera.zoom)) {
            at = i;
        }
    }
    const int to = std::clamp(at + steps, 0, ZOOM_COUNT - 1);

    if (to == at) {
        return;
    }
    const Vec under = camera.to_world(cursor, area_middle); /* stays under the cursor */

    camera.zoom = ZOOMS[to];
    camera.centre.x = under.x - (cursor.x - area_middle.x) / camera.zoom;
    camera.centre.y = under.y - (cursor.y - area_middle.y) / camera.zoom;
}

void MapView::update(SDL_FRect area, bool mouse_free, float dt)
{
    ImGuiIO &io = ImGui::GetIO();
    const Vec mid = middle_of(area);
    const Vec mouse = {io.MousePos.x, io.MousePos.y};
    const bool inside =
            mouse.x >= area.x && mouse.y >= area.y && mouse.x < area.x + area.w && mouse.y < area.y + area.h;

    grabbing = ImGui::IsKeyDown(ImGuiKey_Space) || ImGui::IsMouseDown(ImGuiMouseButton_Middle) ||
               ImGui::IsMouseDown(ImGuiMouseButton_Right);
    if (mouse_free && inside) {
        if (io.MouseWheel != 0) {
            zoom_by(io.MouseWheel > 0 ? 1 : -1, mouse, mid);
        }
        const bool grab = ImGui::IsMouseDragging(ImGuiMouseButton_Middle, 0) ||
                          ImGui::IsMouseDragging(ImGuiMouseButton_Right, 0) ||
                          (ImGui::IsKeyDown(ImGuiKey_Space) && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0));

        if (grab && (io.MouseDelta.x != 0 || io.MouseDelta.y != 0)) {
            camera.centre.x -= io.MouseDelta.x / camera.zoom;
            camera.centre.y -= io.MouseDelta.y / camera.zoom;
            dragging = true;
        }
    }
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left) && !ImGui::IsMouseDown(ImGuiMouseButton_Middle) &&
        !ImGui::IsMouseDown(ImGuiMouseButton_Right)) {
        dragging = false;
    }
    if (!io.WantTextInput) {
        const double speed = 900 * dt / camera.zoom * (io.KeyShift ? 3 : 1); /* 900 screen pixels a second */

        if (ImGui::IsKeyDown(ImGuiKey_A) || ImGui::IsKeyDown(ImGuiKey_LeftArrow)) {
            camera.centre.x -= speed;
        }
        if (ImGui::IsKeyDown(ImGuiKey_D) || ImGui::IsKeyDown(ImGuiKey_RightArrow)) {
            camera.centre.x += speed;
        }
        if (ImGui::IsKeyDown(ImGuiKey_W) || ImGui::IsKeyDown(ImGuiKey_UpArrow)) {
            camera.centre.y -= speed;
        }
        if (ImGui::IsKeyDown(ImGuiKey_S) || ImGui::IsKeyDown(ImGuiKey_DownArrow)) {
            camera.centre.y += speed;
        }
    }
    /* the map's corners bound the camera */
    clamp_camera(camera, MAP_SIZE);

    hover_x = hover_y = -1;
    if (mouse_free && inside) {
        int tx, ty;

        world_to_tile(camera.to_world(mouse, mid), tx, ty);
        if (MapData::inside(tx, ty)) {
            hover_x = tx;
            hover_y = ty;
            if (select_on_click && ImGui::IsMouseReleased(ImGuiMouseButton_Left) && !ImGui::IsKeyDown(ImGuiKey_Space) &&
                ImGui::GetMouseDragDelta(ImGuiMouseButton_Left).x == 0 && !dragging) {
                selected_x = tx;
                selected_y = ty;
            }
        }
    }
}

void MapView::draw(SDL_Renderer *r, SDL_FRect area)
{
    SDL_SetRenderDrawColor(r, 18, 18, 24, 255);
    SDL_RenderFillRect(r, &area);
    if (!overview_texture && overview.done()) {
        overview_texture = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, MAP_SIZE, MAP_SIZE);
        if (overview_texture) {
            SDL_UpdateTexture(overview_texture, nullptr, overview.pixels().data(), MAP_SIZE * 4);
            uploaded_version = overview.version();
            SDL_SetTextureScaleMode(overview_texture, SDL_SCALEMODE_LINEAR);
        }
    }
    if (overview_texture && overview.version() != uploaded_version) {
        SDL_UpdateTexture(overview_texture, nullptr, overview.pixels().data(), MAP_SIZE * 4);
        uploaded_version = overview.version();
    }
    if (showing_overview()) {
        draw_overview(r, area);
    } else {
        draw_tiles(r, area);
    }
    draw_marks(r, area);
}

void MapView::draw_tiles(SDL_Renderer *r, SDL_FRect area)
{
    const Vec mid = middle_of(area);
    const Vec w0 = camera.to_world({area.x, area.y}, mid),
              w1 = camera.to_world({area.x + area.w, area.y + area.h}, mid);
    /* the tiles whose sprites can reach the area */
    const Vec corners[4] = {
            {w0.x - 64, w0.y - 16}, {w1.x + 64, w0.y - 16}, {w0.x - 64, w1.y + TALLEST}, {w1.x + 64, w1.y + TALLEST}};
    int x0 = MAP_SIZE, y0 = MAP_SIZE, x1 = -1, y1 = -1;

    for (const Vec &c : corners) {
        int tx, ty;

        world_to_tile(c, tx, ty);
        x0 = std::min(x0, tx);
        x1 = std::max(x1, tx);
        y0 = std::min(y0, ty);
        y1 = std::max(y1, ty);
    }
    x0 = std::max(x0, 0);
    y0 = std::max(y0, 0);
    x1 = std::min(x1, MAP_SIZE - 1);
    y1 = std::min(y1, MAP_SIZE - 1);

    const double z = camera.zoom;
    Batch batch(r);

    /* the game's order: floors, then objects, each from the highest y down and from the lowest x up */
    for (int pass = 0; pass < 2; pass++) {
        for (int y = y1; y >= y0; y--) {
            for (int x = x0; x <= x1; x++) {
                const Tile &t = map.at(x, y);
                int nr = pass == 0 ? t.sprite : t.fsprite;
                float alpha = 1;

                if (pass == 0) {
                    nr = options.show_floors ? nr : 0;
                } else if (nr) { /* the tile's object, unless hidden; an item shows only where there is none */
                    if (!options.show_objects || (options.hide_walls && is_wall(nr, t.flags))) {
                        nr = 0;
                    } else if (options.transparent_walls && is_wall(nr, t.flags)) {
                        alpha = 0.3f;
                    }
                } else if (options.show_items) {
                    const int it = map.item_at(x, y);

                    nr = it >= 0 ? map.items[(size_t)it].sprite : 0;
                }
                auto put = [&](int sprite, float a) {
                    const Sprite *s = sprite ? store.get(sprite) : nullptr;

                    if (!s) {
                        return;
                    }
                    const Vec an = camera.to_screen(tile_anchor(x, y), mid);
                    const float w = (float)(s->w * z), h = (float)(s->h * z);
                    const float sx = (float)an.x - w / 2, sy = (float)an.y - h;

                    if (sx > area.x + area.w || sy > area.y + area.h || sx + w < area.x || sy + h < area.y) {
                        return;
                    }
                    SDL_SetTextureScaleMode(s->texture, z >= 1 ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR);
                    SDL_SetTextureBlendMode(s->texture, SDL_BLENDMODE_BLEND);
                    batch.quad(s->texture, sx, sy, w, h, a);
                };

                put(nr, alpha);
                if (pass == 1 && options.show_npcs && !map.npc_at.empty()) {
                    const int n = map.npc_at[(size_t)x + (size_t)y * MAP_SIZE];

                    if (n >= 0 && map.npcs[(size_t)n].sprite) {
                        put(map.npcs[(size_t)n].sprite + idle_sprite_offset(map.npcs[(size_t)n].dir), 1);
                    }
                }
            }
        }
        batch.flush();
    }

    if (options.light_radius) {
        draw_light(r, mid, x0, y0, x1, y1);
    }

    /* tints per tile: the flags (each its colour, several as nested diamonds) and the zones */
    if (options.flag_mask || options.zone_overlay) {
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        std::vector<SDL_Vertex> verts;
        std::vector<int> idx;
        const double hw = DIAMOND_HALF_W * z, hh = DIAMOND_HALF_H * z;
        auto diamond = [&](const Vec &m, double k, SDL_FColor c) {
            const int base = (int)verts.size();

            verts.push_back({{(float)m.x, (float)(m.y - hh * k)}, c, {0, 0}});
            verts.push_back({{(float)(m.x + hw * k), (float)m.y}, c, {0, 0}});
            verts.push_back({{(float)m.x, (float)(m.y + hh * k)}, c, {0, 0}});
            verts.push_back({{(float)(m.x - hw * k), (float)m.y}, c, {0, 0}});
            for (int i : {0, 1, 2, 0, 2, 3}) {
                idx.push_back(base + i);
            }
        };

        for (int y = y0; y <= y1; y++) {
            for (int x = x0; x <= x1; x++) {
                const Tile &t = map.at(x, y);
                const uint32_t shown = t.flags & options.flag_mask;

                if (!shown && !(options.zone_overlay && t.zone)) {
                    continue;
                }
                const Vec m = camera.to_screen(tile_centre(x, y), mid);

                if (!shown) {
                    const float h = (float)((t.zone * 47) % 360) / 60.f;

                    diamond(m, 1,
                            {0.5f + 0.5f * std::sin(h), 0.5f + 0.5f * std::sin(h + 2.1f),
                             0.5f + 0.5f * std::sin(h + 4.2f), 0.4f});
                } else {
                    /* the shown flags, the first as the outer diamond, each next one smaller on top */
                    int count = 0;

                    for (const FlagInfo &f : map_flag_table()) {
                        count += shown >> f.bit & 1;
                    }
                    int i = 0;

                    for (const FlagInfo &f : map_flag_table()) {
                        if (shown >> f.bit & 1) {
                            diamond(m, 1.0 - (double)i++ / (double)count,
                                    {f.r / 255.f, f.g / 255.f, f.b / 255.f, 0.55f});
                        }
                    }
                }
                if (verts.size() > 60000) {
                    SDL_RenderGeometry(r, nullptr, verts.data(), (int)verts.size(), idx.data(), (int)idx.size());
                    verts.clear();
                    idx.clear();
                }
            }
        }
        if (!verts.empty()) {
            SDL_RenderGeometry(r, nullptr, verts.data(), (int)verts.size(), idx.data(), (int)idx.size());
        }
    }

    if (selected_tiles && !selected_tiles->empty()) { /* the selected tiles: a pale diamond with an outline */
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        const float hw = (float)(DIAMOND_HALF_W * z), hh = (float)(DIAMOND_HALF_H * z);

        for (int y = y0; y <= y1; y++) {
            for (int x = x0; x <= x1; x++) {
                if (!selected_tiles->count(y * MAP_SIZE + x)) {
                    continue;
                }
                const Vec m = camera.to_screen(tile_centre(x, y), mid);
                const SDL_FColor c = {0.4f, 0.9f, 1.f, 0.3f};
                const SDL_Vertex v[4] = {{{(float)m.x, (float)m.y - hh}, c, {0, 0}},
                                         {{(float)m.x + hw, (float)m.y}, c, {0, 0}},
                                         {{(float)m.x, (float)m.y + hh}, c, {0, 0}},
                                         {{(float)m.x - hw, (float)m.y}, c, {0, 0}}};
                const int idx[6] = {0, 1, 2, 0, 2, 3};
                const SDL_FPoint p[5] = {
                        {v[0].position}, {v[1].position}, {v[2].position}, {v[3].position}, {v[0].position}};

                SDL_RenderGeometry(r, nullptr, v, 4, idx, 6);
                SDL_SetRenderDrawColor(r, 90, 230, 255, 200);
                SDL_RenderLines(r, p, 5);
            }
        }
    }
    if (options.grid && z >= 1) {
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(r, 255, 255, 255, 40);
        for (int y = y0; y <= y1; y++) {
            for (int x = x0; x <= x1; x++) {
                const Vec m = camera.to_screen(tile_centre(x, y), mid);
                const float hw = (float)(DIAMOND_HALF_W * z), hh = (float)(DIAMOND_HALF_H * z);
                const SDL_FPoint p[5] = {{(float)m.x, (float)m.y - hh},
                                         {(float)m.x + hw, (float)m.y},
                                         {(float)m.x, (float)m.y + hh},
                                         {(float)m.x - hw, (float)m.y},
                                         {(float)m.x, (float)m.y - hh}};

                SDL_RenderLines(r, p, 5);
            }
        }
    }
}

/* the light each tile gets from the placed items, as the server works it out: it follows sight, so walls stop it */
void MapView::draw_light(SDL_Renderer *r, Vec mid, int x0, int y0, int x1, int y1)
{
    light.compute(map, x0, y0, x1, y1);
    std::vector<SDL_Vertex> verts;
    std::vector<int> idx;
    const double z = camera.zoom, hw = DIAMOND_HALF_W * z, hh = DIAMOND_HALF_H * z;

    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    for (int y = light.y0; y < light.y0 + light.h; y++) {
        for (int x = light.x0; x < light.x0 + light.w; x++) {
            const int v = light.at(x, y);

            if (v <= 0) {
                continue;
            }
            const SDL_FColor c = {1.f, 0.9f, 0.35f, std::min(0.6f, 0.15f + (float)v / 160.f)};
            const Vec m = camera.to_screen(tile_centre(x, y), mid);
            const int base = (int)verts.size();

            verts.push_back({{(float)m.x, (float)(m.y - hh)}, c, {0, 0}});
            verts.push_back({{(float)(m.x + hw), (float)m.y}, c, {0, 0}});
            verts.push_back({{(float)m.x, (float)(m.y + hh)}, c, {0, 0}});
            verts.push_back({{(float)(m.x - hw), (float)m.y}, c, {0, 0}});
            for (int i : {0, 1, 2, 0, 2, 3}) {
                idx.push_back(base + i);
            }
            if (verts.size() > 60000) {
                SDL_RenderGeometry(r, nullptr, verts.data(), (int)verts.size(), idx.data(), (int)idx.size());
                verts.clear();
                idx.clear();
            }
        }
    }
    if (!verts.empty()) {
        SDL_RenderGeometry(r, nullptr, verts.data(), (int)verts.size(), idx.data(), (int)idx.size());
    }
}

void MapView::draw_area_names(SDL_FRect area)
{
    if (!options.area_names) {
        return;
    }
    struct Label {
        const AreaDef *def;
        float x, y, w;
    };
    const Vec mid = middle_of(area);
    std::vector<Label> labels;
    const double z = camera.zoom;
    ImDrawList *dl = ImGui::GetBackgroundDrawList();
    const float h = ImGui::GetTextLineHeight();

    for (const AreaDef &a : areas) {
        /* the area's picture on screen is a diamond (w + h) * 16 * zoom wide: a name that does not fit is left out */
        const double span = ((a.x2 - a.x1 + 1) + (a.y2 - a.y1 + 1)) * 16 * z;
        const float tw = ImGui::CalcTextSize(a.name).x;

        if (span < tw * 1.1) {
            continue;
        }
        const Vec s = camera.to_screen(tile_centre((a.x1 + a.x2) / 2.0, (a.y1 + a.y2) / 2.0), mid);

        if (s.x < area.x - tw || s.x > area.x + area.w + tw || s.y < area.y || s.y > area.y + area.h) {
            continue;
        }
        labels.push_back({&a, (float)s.x - tw / 2, (float)s.y - h / 2, tw});
    }
    /* the smaller areas first: they are the more precise, and a label that would cover one drawn is left out */
    std::stable_sort(labels.begin(), labels.end(), [](const Label &a, const Label &b) {
        return (a.def->x2 - a.def->x1) * (a.def->y2 - a.def->y1) < (b.def->x2 - b.def->x1) * (b.def->y2 - b.def->y1);
    });
    std::vector<Label> drawn;

    for (const Label &l : labels) {
        bool free = true;

        for (const Label &d : drawn) {
            if (l.x < d.x + d.w + 4 && d.x < l.x + l.w + 4 && l.y < d.y + h && d.y < l.y + h) {
                free = false;
                break;
            }
        }
        if (!free) {
            continue;
        }
        drawn.push_back(l);
        dl->AddText(ImVec2(l.x + 1, l.y + 1), IM_COL32(0, 0, 0, 255), l.def->name);
        dl->AddText(ImVec2(l.x - 1, l.y), IM_COL32(0, 0, 0, 255), l.def->name);
        dl->AddText(ImVec2(l.x, l.y), IM_COL32(255, 235, 150, 255), l.def->name);
    }
}

void MapView::draw_overview(SDL_Renderer *r, SDL_FRect area)
{
    if (!overview_texture) {
        return; /* still being made: the caller shows the progress */
    }
    const Vec mid = middle_of(area);
    /* the picture's corners: tile (-0.5, -0.5) ... (MAP_SIZE - 0.5, MAP_SIZE - 0.5) */
    const double lo = -0.5, hi = MAP_SIZE - 0.5;
    const double tx[4] = {lo, hi, hi, lo}, ty[4] = {lo, lo, hi, hi};
    SDL_Vertex v[4];

    for (int i = 0; i < 4; i++) {
        const Vec s = camera.to_screen(tile_centre(tx[i], ty[i]), mid);

        v[i].position = {(float)s.x, (float)s.y};
        v[i].color = {1, 1, 1, 1};
        v[i].tex_coord = {(float)((tx[i] - lo) / (hi - lo)), (float)((ty[i] - lo) / (hi - lo))};
    }
    const int idx[6] = {0, 1, 2, 0, 2, 3};

    SDL_SetTextureScaleMode(overview_texture, camera.zoom >= 1.0 / 8 ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR);
    SDL_RenderGeometry(r, overview_texture, v, 4, idx, 6);
}

/* the outlines of the hovered and the selected tile */
void MapView::draw_marks(SDL_Renderer *r, SDL_FRect area)
{
    const Vec mid = middle_of(area);
    auto outline = [&](int x, int y, Uint8 cr, Uint8 cg, Uint8 cb) {
        if (!MapData::inside(x, y)) {
            return;
        }
        const double z = std::max(camera.zoom, 0.25);
        const Vec m = camera.to_screen(tile_centre(x, y), mid);
        const float hw = (float)(DIAMOND_HALF_W * z), hh = (float)(DIAMOND_HALF_H * z);
        const SDL_FPoint p[5] = {{(float)m.x, (float)m.y - hh},
                                 {(float)m.x + hw, (float)m.y},
                                 {(float)m.x, (float)m.y + hh},
                                 {(float)m.x - hw, (float)m.y},
                                 {(float)m.x, (float)m.y - hh}};

        SDL_SetRenderDrawColor(r, cr, cg, cb, 255);
        SDL_RenderLines(r, p, 5);
    };

    outline(selected_x, selected_y, 255, 220, 0);
    outline(hover_x, hover_y, 255, 255, 255);
    for (const Marker &m : markers) { /* the rectangle's outline: the four corners of the block of diamonds */
        const double lx = std::min(m.x0, m.x1) - 0.5, hx = std::max(m.x0, m.x1) + 0.5;
        const double ly = std::min(m.y0, m.y1) - 0.5, hy = std::max(m.y0, m.y1) + 0.5;
        const double cx[5] = {lx, hx, hx, lx, lx}, cy[5] = {ly, ly, hy, hy, ly};
        SDL_FPoint p[5];

        for (int i = 0; i < 5; i++) {
            const Vec s = camera.to_screen(tile_centre(cx[i], cy[i]), mid);

            p[i] = {(float)s.x, (float)s.y};
        }
        SDL_SetRenderDrawColor(r, m.r, m.g, m.b, 255);
        SDL_RenderLines(r, p, 5);
    }
}
