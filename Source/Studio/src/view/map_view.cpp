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
    /* tint = 0xRRGGBB the sprite is multiplied by (0 = none) */
    void quad(SDL_Texture *t, float x, float y, float w, float h, float alpha = 1, unsigned tint = 0)
    {
        if (t != texture || verts.size() > 60000) {
            flush();
            texture = t;
        }
        const int base = (int)verts.size();
        const SDL_FColor white = tint ? SDL_FColor{(float)(tint >> 16 & 255) / 255.f, (float)(tint >> 8 & 255) / 255.f,
                                                   (float)(tint & 255) / 255.f, alpha}
                                      : SDL_FColor{1, 1, 1, alpha};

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

MapView::~MapView()
{
    for (auto &m : masks) {
        if (m.second) {
            SDL_DestroyTexture(m.second);
        }
    }
}

void MapView::update(SDL_FRect area, bool mouse_free, float dt)
{
    ImGuiIO &io = ImGui::GetIO();
    const Vec mid = middle_of(area);
    const Vec mouse = {io.MousePos.x, io.MousePos.y};
    const bool inside =
            mouse.x >= area.x && mouse.y >= area.y && mouse.x < area.x + area.w && mouse.y < area.y + area.h;

    /* the wheel zooms; the middle or the right button drags the map (a right click that hardly moved is the menu) */
    const bool pan_buttons = ImGui::IsMouseDown(ImGuiMouseButton_Middle) || ImGui::IsMouseDown(ImGuiMouseButton_Right);

    grabbing = pan_buttons && (ImGui::IsMouseDragging(ImGuiMouseButton_Middle, 0) ||
                               ImGui::IsMouseDragging(ImGuiMouseButton_Right, 4));
    if (mouse_free && inside) {
        if (io.MouseWheel != 0) {
            zoom_by(io.MouseWheel > 0 ? 1 : -1, mouse, mid);
        }
    }
    if (grabbing && (mouse_free || dragging) && (io.MouseDelta.x != 0 || io.MouseDelta.y != 0)) {
        camera.centre.x -= io.MouseDelta.x / camera.zoom;
        camera.centre.y -= io.MouseDelta.y / camera.zoom;
        dragging = true;
    }
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left) && !pan_buttons) {
        dragging = false;
    }
    /* the map's corners bound the camera */
    clamp_camera(camera, MAP_SIZE);

    hover_x = hover_y = cursor_x = cursor_y = -1;
    hover_object = false;
    found = Found::None;
    edge_scrolling = edge_drag && !inside && ImGui::IsMouseDown(ImGuiMouseButton_Left);
    if (edge_scrolling) {
        /* past the map's edge the camera creeps toward the cursor: the farther out, the faster, up to 400 screen
           pixels a second at 100 pixels out */
        auto past = [](double v, double lo, double hi) {
            return v < lo ? v - lo : v >= hi ? v - hi : 0.0;
        };
        const double ox = std::clamp(past(mouse.x, area.x, area.x + area.w) / 100, -1.0, 1.0);
        const double oy = std::clamp(past(mouse.y, area.y, area.y + area.h) / 100, -1.0, 1.0);

        camera.centre.x += ox * 400 * dt / camera.zoom;
        camera.centre.y += oy * 400 * dt / camera.zoom;
        clamp_camera(camera, MAP_SIZE);
        int tx, ty;

        world_to_tile(camera.to_world(mouse, mid), tx, ty);
        hover_x = cursor_x = std::clamp(tx, 0, MAP_SIZE - 1);
        hover_y = cursor_y = std::clamp(ty, 0, MAP_SIZE - 1);
    } else if (mouse_free && inside) {
        int tx, ty;

        world_to_tile(camera.to_world(mouse, mid), tx, ty);
        if (MapData::inside(tx, ty)) {
            hover_x = cursor_x = tx;
            hover_y = cursor_y = ty;
            Visible shown;

            shown.npc = options.show_npcs;
            shown.item = options.show_items;
            shown.fsprite = options.show_fsprites;
            shown.floor = options.show_floors;
            found = pick_under(targets, shown, [&](Found kind) {
                /* the floor is the tile itself; the others are sprites found by their opaque pixels (not zoomed out) */
                return kind == Found::Floor || (!showing_overview() && find_sprite_under(kind, mouse, mid));
            });
            if (select_on_click && ImGui::IsMouseReleased(ImGuiMouseButton_Left) &&
                ImGui::GetMouseDragDelta(ImGuiMouseButton_Left).x == 0 && !dragging) {
                selected_x = hover_x;
                selected_y = hover_y;
            }
        }
    }
}

/* the sprite of kind `kind` (an NPC, an item or an fsprite) the cursor is on: of the tiles around the one under the cursor, those
   whose sprite covers the cursor with an opaque pixel; the one the map draws last (in front) wins */
bool MapView::find_sprite_under(Found kind, Vec mouse, Vec mid)
{
    const double z = camera.zoom;
    int best_x = -1, best_y = -1;
    SDL_FRect best_box = {0, 0, 0, 0};
    int best_sprite = 0;

    for (int y = hover_y - 2; y <= hover_y + 8; y++) {
        for (int x = hover_x - 8; x <= hover_x + 2; x++) {
            if (!MapData::inside(x, y)) {
                continue;
            }
            const Tile &t = map.at(x, y);
            int nr = 0;

            if (kind == Found::Fsprite) {
                nr = options.show_fsprites ? t.fsprite : 0;
                if (nr && options.hide_walls && hides_with_walls(nr, t.flags)) {
                    nr = hidden_wall_sprite(nr);
                }
            } else if (kind == Found::Item) {
                const int it = options.show_items && !t.fsprite ? map.item_at(x, y) : -1;

                if (it >= 0 && item_family >= 0 && (int)family_of(map.items[(size_t)it].table) != item_family) {
                    continue;
                }

                nr = it >= 0 ? map.items[(size_t)it].sprite : 0;
            } else if (options.show_npcs && !map.npc_at.empty()) {
                const int n = map.npc_at[(size_t)x + (size_t)y * MAP_SIZE];

                nr = n >= 0 && map.npcs[(size_t)n].sprite
                             ? map.npcs[(size_t)n].sprite + idle_sprite_offset(map.npcs[(size_t)n].standing_dir())
                             : 0;
            }
            const Sprite *s = nr ? store.get(nr) : nullptr;

            if (!s) {
                continue;
            }
            const Vec an = camera.to_screen(tile_anchor(x, y), mid);
            const float w = (float)(s->w * z), h = (float)(s->h * z);
            const float sx = (float)an.x - w / 2, sy = (float)an.y - h;

            if (mouse.x < sx || mouse.y < sy || mouse.x >= sx + w || mouse.y >= sy + h ||
                !s->opaque_at((int)((mouse.x - sx) / z), (int)((mouse.y - sy) / z))) {
                continue;
            }
            /* later in the draw order = nearer: lower y, then higher x */
            if (best_x < 0 || y < best_y || (y == best_y && x > best_x)) {
                best_x = x;
                best_y = y;
                best_box = {sx, sy, w, h};
                best_sprite = nr;
            }
        }
    }
    if (best_x >= 0) {
        if (snap_to_object) {
            hover_x = best_x;
            hover_y = best_y;
        }
        hover_box = best_box;
        hover_sprite = best_sprite;
        hover_object = true;
    }
    return best_x >= 0;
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
    draw_ghosts(r, area);
    draw_marks(r, area);
}

void MapView::draw_ghosts(SDL_Renderer *r, SDL_FRect area)
{
    const Vec mid = middle_of(area);
    const double z = camera.zoom;

    for (const Ghost &g : ghosts) {
        const Sprite *s = g.sprite ? store.get(g.sprite) : nullptr;

        if (!s) {
            continue;
        }
        const Vec an = camera.to_screen(tile_anchor(g.x, g.y), mid);
        const SDL_FRect to = {(float)(an.x - s->w * z / 2), (float)(an.y - s->h * z), (float)(s->w * z),
                              (float)(s->h * z)};

        if (to.x > area.x + area.w || to.y > area.y + area.h || to.x + to.w < area.x || to.y + to.h < area.y) {
            continue;
        }
        SDL_SetTextureBlendMode(s->texture, SDL_BLENDMODE_BLEND);
        SDL_SetTextureAlphaMod(s->texture, 150);
        SDL_SetTextureScaleMode(s->texture, z >= 1 ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR);
        SDL_RenderTexture(r, s->texture, nullptr, &to);
        SDL_SetTextureAlphaMod(s->texture, 255);
    }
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
                unsigned look_tint = 0; /* the item's or NPC's own tint (0 = none) */

                if (pass == 0) {
                    nr = options.show_floors ? nr : 0;
                } else if (nr) { /* the tile's object, unless hidden; an item shows only where there is none */
                    if (!options.show_fsprites) {
                        nr = 0;
                    } else if (options.hide_walls && hides_with_walls(nr, t.flags)) {
                        nr = hidden_wall_sprite(nr); /* the game draws object + 1 when it hides walls */
                    } else if (options.transparent_walls && is_wall(nr, t.flags)) {
                        alpha = 0.3f;
                    }
                } else if (options.show_items) {
                    const int it = map.item_at(x, y);

                    nr = it >= 0 ? map.items[(size_t)it].sprite : 0;
                    if (it >= 0) { /* the item's own alpha and tint, as the game would draw them */
                        const TomlTable &tb = map.items[(size_t)it].table;

                        if (const int64_t av = table_int(tb, "alpha"); av > 0 && av < 255) {
                            alpha = (float)av / 255.f;
                        }
                        look_tint = (unsigned)table_int(tb, "tint") & 0xFFFFFF;
                    }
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
                    batch.quad(s->texture, sx, sy, w, h, a, look_tint);
                };

                put(nr, alpha);
                look_tint = 0;
                if (pass == 1 && options.show_npcs && !map.npc_at.empty()) {
                    const int n = map.npc_at[(size_t)x + (size_t)y * MAP_SIZE];

                    if (n >= 0 && map.npcs[(size_t)n].sprite) {
                        const TomlTable &tb = map.npcs[(size_t)n].table;
                        const int64_t av = table_int(tb, "alpha");

                        look_tint = (unsigned)table_int(tb, "tint") & 0xFFFFFF;
                        put(map.npcs[(size_t)n].sprite + idle_sprite_offset(map.npcs[(size_t)n].standing_dir()),
                            av > 0 && av < 255 ? (float)av / 255.f : 1.f);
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

const Area *MapView::edited_area() const
{
    if (selected_area < 0 || selected_area >= (int)map.areas.size()) {
        return nullptr;
    }
    return area_override ? area_override : &map.areas[(size_t)selected_area];
}

namespace {

/* the eight handles of an area's box: which edge each moves (-1 the first coordinate's, +1 the second's, 0 neither) */
constexpr int HANDLE_SIDES[8][2] = {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}};

} // namespace

int MapView::area_handle_sx(int handle)
{
    return HANDLE_SIDES[handle][0];
}

int MapView::area_handle_sy(int handle)
{
    return HANDLE_SIDES[handle][1];
}

void MapView::draw_wires(SDL_FRect area)
{
    if (showing_overview()) {
        return;
    }
    const Vec mid = middle_of(area);
    ImDrawList *dl = ImGui::GetBackgroundDrawList();
    const float z = (float)camera.zoom;
    auto at = [&](int x, int y) {
        const Vec s = camera.to_screen(tile_centre(x, y), mid);

        return ImVec2((float)s.x, (float)s.y);
    };
    auto visible = [&](ImVec2 a, ImVec2 b) {
        return std::max(a.x, b.x) >= area.x && std::min(a.x, b.x) <= area.x + area.w && std::max(a.y, b.y) >= area.y &&
               std::min(a.y, b.y) <= area.y + area.h;
    };

    dl->PushClipRect(ImVec2(area.x, area.y), ImVec2(area.x + area.w, area.y + area.h), true);
    for (const Wire &w : wires) {
        ImVec2 a = at(w.x0, w.y0), b = at(w.x1, w.y1);
        const ImU32 c = IM_COL32(w.r, w.g, w.b, w.thick ? 255 : 130);
        float dx = b.x - a.x, dy = b.y - a.y;
        const float len = std::sqrt(dx * dx + dy * dy);

        if (len < 1) {
            continue;
        }
        dx /= len;
        dy /= len;
        if (std::abs(w.x1 - w.x0) > 80 || std::abs(w.y1 - w.y0) > 80) { /* far away: a stub that points the way */
            b = ImVec2(a.x + dx * 36, a.y + dy * 36);
        }
        if (!visible(a, b)) {
            continue;
        }
        const float thickness = w.thick ? 3.f : 1.5f, head = (w.thick ? 11.f : 8.f);

        dl->AddLine(a, b, IM_COL32(0, 0, 0, 160), thickness + 2);
        dl->AddLine(a, b, c, thickness);
        dl->AddTriangleFilled(b, ImVec2(b.x - dx * head - dy * head * 0.5f, b.y - dy * head + dx * head * 0.5f),
                              ImVec2(b.x - dx * head + dy * head * 0.5f, b.y - dy * head - dx * head * 0.5f), c);
    }
    for (const Ring &r : rings) {
        const ImVec2 p = at(r.x, r.y);

        if (p.x < area.x - 20 || p.x > area.x + area.w + 20 || p.y < area.y - 20 || p.y > area.y + area.h + 20) {
            continue;
        }
        dl->AddCircle(p, std::max(6.f, 12.f * z), IM_COL32(0, 0, 0, 200), 24, 4.f);
        dl->AddCircle(p, std::max(6.f, 12.f * z), IM_COL32(r.r, r.g, r.b, 255), 24, 2.f);
    }
    dl->PopClipRect();
}

void MapView::draw_tags(SDL_FRect area)
{
    if (showing_overview()) { /* zoomed out the texts would be a smear */
        return;
    }
    const Vec mid = middle_of(area);
    ImDrawList *dl = ImGui::GetBackgroundDrawList();

    for (const Tag &t : tags) {
        const Vec s = camera.to_screen(tile_centre(t.x, t.y), mid);
        const ImVec2 size = ImGui::CalcTextSize(t.text.c_str());
        const float x = (float)s.x - size.x / 2, y = (float)s.y - size.y - (float)(14 * camera.zoom);

        if (x < area.x - size.x || x > area.x + area.w || y < area.y - size.y || y > area.y + area.h) {
            continue;
        }
        dl->AddRectFilled(ImVec2(x - 2, y - 1), ImVec2(x + size.x + 2, y + size.y + 1), IM_COL32(0, 0, 0, 160));
        dl->AddText(ImVec2(x, y), IM_COL32(t.r, t.g, t.b, 255), t.text.c_str());
    }
}

void MapView::draw_area_names(SDL_FRect area)
{
    area_labels.clear();
    area_handles_valid = false;
    const Vec mid = middle_of(area);
    const double z = camera.zoom;
    ImDrawList *dl = ImGui::GetBackgroundDrawList();
    const float h = ImGui::GetTextLineHeight();

    if (options.area_names) {
        struct Label {
            int index;
            float x, y, w;
            int size;
        };
        std::vector<Label> labels;

        for (int i = 0; i < (int)map.areas.size(); i++) {
            const Area &a = i == selected_area && edited_area() ? *edited_area() : map.areas[(size_t)i];
            /* the area's picture on screen is a diamond (w + h) * 16 * zoom wide: a name that does not fit is left
               out (the selected one is always there, so it can be found) */
            const double span = ((a.x2 - a.x1 + 1) + (a.y2 - a.y1 + 1)) * 16 * z;
            const float tw = ImGui::CalcTextSize(a.name.c_str()).x;

            if (span < tw * 1.1 && i != selected_area) {
                continue;
            }
            const Vec s = camera.to_screen(tile_centre((a.x1 + a.x2) / 2.0, (a.y1 + a.y2) / 2.0), mid);

            if (s.x < area.x - tw || s.x > area.x + area.w + tw || s.y < area.y || s.y > area.y + area.h) {
                continue;
            }
            labels.push_back({i, (float)s.x - tw / 2, (float)s.y - h / 2, tw, (a.x2 - a.x1) * (a.y2 - a.y1)});
        }
        /* the smaller areas first: they are the more precise, and a label that would cover one drawn is left out */
        std::stable_sort(labels.begin(), labels.end(), [&](const Label &a, const Label &b) {
            return a.index == selected_area ? b.index != selected_area : (b.index != selected_area && a.size < b.size);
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
            const Area &a = l.index == selected_area && edited_area() ? *edited_area() : map.areas[(size_t)l.index];
            const bool sel = l.index == selected_area;

            if (sel) { /* the chosen name sits on a plate */
                dl->AddRectFilled(ImVec2(l.x - 3, l.y - 1), ImVec2(l.x + l.w + 3, l.y + h + 1),
                                  IM_COL32(20, 60, 90, 220));
            }
            dl->AddText(ImVec2(l.x + 1, l.y + 1), IM_COL32(0, 0, 0, 255), a.name.c_str());
            dl->AddText(ImVec2(l.x - 1, l.y), IM_COL32(0, 0, 0, 255), a.name.c_str());
            dl->AddText(ImVec2(l.x, l.y), sel ? IM_COL32(150, 235, 255, 255) : IM_COL32(255, 235, 150, 255),
                        a.name.c_str());
            area_labels.push_back({l.x - 2, l.y, l.w + 4, h, l.index});
        }
    }
    if (const Area *a = edited_area()) { /* the box of the chosen area and its eight handles */
        const double x1 = a->x1 - 0.5, y1 = a->y1 - 0.5, x2 = a->x2 + 0.5, y2 = a->y2 + 0.5;
        const Vec c[4] = {camera.to_screen(tile_centre(x1, y1), mid), camera.to_screen(tile_centre(x2, y1), mid),
                          camera.to_screen(tile_centre(x2, y2), mid), camera.to_screen(tile_centre(x1, y2), mid)};

        dl->AddQuad(ImVec2((float)c[0].x, (float)c[0].y), ImVec2((float)c[1].x, (float)c[1].y),
                    ImVec2((float)c[2].x, (float)c[2].y), ImVec2((float)c[3].x, (float)c[3].y),
                    IM_COL32(90, 230, 255, 255), 2);
        for (int i = 0; i < 8; i++) {
            const double hx = HANDLE_SIDES[i][0] < 0 ? x1 : HANDLE_SIDES[i][0] > 0 ? x2 : (x1 + x2) / 2;
            const double hy = HANDLE_SIDES[i][1] < 0 ? y1 : HANDLE_SIDES[i][1] > 0 ? y2 : (y1 + y2) / 2;
            const Vec p = camera.to_screen(tile_centre(hx, hy), mid);

            area_handle_pos[i][0] = (float)p.x;
            area_handle_pos[i][1] = (float)p.y;
            dl->AddRectFilled(ImVec2((float)p.x - 5, (float)p.y - 5), ImVec2((float)p.x + 5, (float)p.y + 5),
                              i == active_handle ? IM_COL32(255, 210, 90, 255) : IM_COL32(255, 255, 255, 255));
            dl->AddRect(ImVec2((float)p.x - 5, (float)p.y - 5), ImVec2((float)p.x + 5, (float)p.y + 5),
                        IM_COL32(20, 60, 90, 255));
        }
        area_handles_valid = true;
    }
}

int MapView::area_label_at(float x, float y) const
{
    for (const AreaLabel &l : area_labels) {
        if (x >= l.x && x <= l.x + l.w && y >= l.y && y <= l.y + l.h) {
            return l.index;
        }
    }
    return -1;
}

int MapView::area_handle_at(float x, float y) const
{
    for (int i = 0; area_handles_valid && i < 8; i++) {
        if (std::abs(x - area_handle_pos[i][0]) <= 7 && std::abs(y - area_handle_pos[i][1]) <= 7) {
            return i;
        }
    }
    return -1;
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
    if (hover_object) { /* the sprite under the cursor, lightened by a white mask of its own shape (as the game does) */
        const Sprite *s = store.get(hover_sprite);
        SDL_Texture *&mask = masks[hover_sprite];

        if (s && !mask && s->alpha.size() == (size_t)s->w * (size_t)s->h) {
            if (SDL_Surface *surf = SDL_CreateSurface(s->w, s->h, SDL_PIXELFORMAT_RGBA32)) {
                for (int y = 0; y < s->h; y++) {
                    uint8_t *row = (uint8_t *)surf->pixels + (size_t)y * (size_t)surf->pitch;

                    for (int x = 0; x < s->w; x++) {
                        row[x * 4 + 0] = row[x * 4 + 1] = row[x * 4 + 2] = 255;
                        row[x * 4 + 3] = s->alpha[(size_t)y * (size_t)s->w + (size_t)x];
                    }
                }
                mask = SDL_CreateTextureFromSurface(r, surf);
                SDL_DestroySurface(surf);
            }
        }
        if (mask) {
            SDL_SetTextureBlendMode(mask, SDL_BLENDMODE_BLEND);
            SDL_SetTextureAlphaMod(mask, 110);
            SDL_SetTextureScaleMode(mask, camera.zoom >= 1 ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR);
            SDL_RenderTexture(r, mask, nullptr, &hover_box);
        }
    } else if (found == Found::Floor) { /* the floor under the cursor is what a click takes: the tile is lightened */
        if (MapData::inside(hover_x, hover_y)) { /* the tile is lightened, as a sprite is */
            const double z = std::max(camera.zoom, 0.25);
            const Vec m = camera.to_screen(tile_centre(hover_x, hover_y), mid);
            const float hw = (float)(DIAMOND_HALF_W * z), hh = (float)(DIAMOND_HALF_H * z);
            const SDL_FColor c = {1, 1, 1, 0.22f};
            const SDL_Vertex v[4] = {{{(float)m.x, (float)m.y - hh}, c, {0, 0}},
                                     {{(float)m.x + hw, (float)m.y}, c, {0, 0}},
                                     {{(float)m.x, (float)m.y + hh}, c, {0, 0}},
                                     {{(float)m.x - hw, (float)m.y}, c, {0, 0}}};
            const int idx[6] = {0, 1, 2, 0, 2, 3};

            SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
            SDL_RenderGeometry(r, nullptr, v, 4, idx, 6);
        }
        outline(hover_x, hover_y, 255, 255, 255);
    }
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
