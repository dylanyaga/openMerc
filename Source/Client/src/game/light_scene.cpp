/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The light over the view: see light_scene.h. */
#include "core/compat.h"
#include <math.h>
#include <algorithm>
#include <cstring>
#include "Common/tile_flags.h"
#include "game/draw_list.h"
#include "game/light_scene.h"
#include "gfx/fx_bits.h"
#include "gfx/spell_pictures.h"

namespace {

constexpr int SKY_STEP = 60; /* ticks after which the sun has moved on */
constexpr float FULL = (float)LIGHT_UNIT;
constexpr float UNDER_ROOF = 2.1f; /* the highest a light is in a room (ROOF in light.glsl is 2.3) */
constexpr float PIXELS_HIGH = (float)TILE_HIGH;
constexpr color_t CARRIED = 0xFFE2B8; /* what people carry */
constexpr float SPELL_BY_DAY = 0.4f;  /* what is left of a spell's light where the sun shines (LAMP_BY_DAY) */
constexpr float ROOM_PART = 0.45f;    /* the most of the daylight that gets under a roof without the sun */

/* the least light the server's level stands for (light_level, view_sync.cpp) */
float light_of(int level)
{
    static constexpr float least[] = {64, 52, 40, 32, 28, 24, 20, 16, 14, 12, 10, 8, 6, 4, 2, 0};

    return least[level & 15];
}

color_t blended(color_t a, color_t b, float f)
{
    auto part = [&](int at) {
        return (int)((float)(a >> at & 255) * (1 - f) + (float)(b >> at & 255) * f);
    };
    return rgb(part(16), part(8), part(0));
}

/* a lamp or a fire on a tile of the window, where its flame is */
LightSource lamp_of(const cmap &t, int n, const SpriteShape &item, const ArtForms &art)
{
    const bool roof = t.flags & ROOFED;
    const Caster lamp = art.caster(t.it_sprite);
    const float high = (float)(item.height - 8 + lamp.stand_y - art.flame(t.it_sprite, item) - t.it_y) / PIXELS_HIGH;
    /* over the lamp's own foot, but in its tile: a wall may stand on the next one */
    const float across = (float)lamp.stand_x / 32.0f, down = (float)lamp.stand_y / 16.0f;
    const float off_x = std::clamp(across + down, -0.35f, 0.35f), off_y = std::clamp(across - down, -0.35f, 0.35f);

    return {(float)(n % TILEX) + 0.5f + off_x,
            (float)(n / TILEX) + 0.5f + off_y,
            std::clamp(high, 0.3f, roof ? UNDER_ROOF : 8.0f),
            (float)t.it_light,
            t.it_light_colour ? t.it_light_colour : 0xFFD9A0,
            roof ? 1 : (float)LAMP_BY_DAY};
}

/* the light from everywhere in smooth steps; what is not seen, and what is filled (below 0), has what is round it */
float smoothed(const ClientMap &map, const float *around, int n)
{
    float sum = 0, weight = 0;
    bool open = false; /* a wall's top is as light as the open ground beside it, if there is some */

    for (int dy = -1; around[n] < 0 && dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
            const int x = n % TILEX + dx, y = n / TILEX + dy;

            open |= x >= 0 && y >= 0 && x < TILEX && y < TILEY && around[x + y * TILEX] >= 0 &&
                    !(map[x + y * TILEX].flags & ROOFED);
        }
    }
    for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
            const int x = n % TILEX + dx, y = n / TILEX + dy;

            if (x >= 0 && y >= 0 && x < TILEX && y < TILEY && around[x + y * TILEX] >= 0 &&
                (around[n] < 0 ? !open || !(map[x + y * TILEX].flags & ROOFED)
                               : !((map[n].flags ^ map[x + y * TILEX].flags) & ROOFED))) {
                const float w = (float)((dx ? 1 : 2) * (dy ? 1 : 2));

                sum += around[x + y * TILEX] * w;
                weight += w;
            }
        }
    }
    return weight > 0 ? sum / weight : 0.0f;
}

} // namespace

/* no wall between two places of the window */
bool LightScene::open_way(float x, float y, float tx, float ty) const
{
    const float dx = tx - x, dy = ty - y;
    const int steps = (int)(std::max(fabsf(dx), fabsf(dy)) * 3) + 1;
    const int from = (int)x + (int)y * TILEX, to = (int)tx + (int)ty * TILEX;

    for (int n = 1; n < steps; n++) {
        const int at = (int)(x + dx * (float)n / (float)steps) + (int)(y + dy * (float)n / (float)steps) * TILEX;

        if (at != from && at != to && at >= 0 && at < TILEX * TILEY && solid_[at]) {
            return false;
        }
    }
    return true;
}

/* the light a source gives there (falloff() in light.glsl) */
float LightScene::reaches(float x, float y, const LightSource &s) const
{
    const float d2 = (s.x - x) * (s.x - x) + (s.y - y) * (s.y - y), spread = (float)LIGHT_SPREAD * s.height * s.height;
    const float e = s.strength * (1 + 0.25f * spread) / (d2 + 1 + spread);

    return e < 0.6f || d2 > 110 || !open_way(x, y, s.x, s.y) ? 0 : e;
}

/* what stops light, and the lamps and fires; of too many the strongest */
void LightScene::read_tiles(const ClientMap &map, const ArtForms &art, Renderer &renderer, Tiles &tiles,
                            std::vector<LightSource> &sources)
{
    for (int n = 0; n < TILEX * TILEY; n++) {
        const cmap &t = map[n];
        const SpriteShape wall = t.fg_sprite ? renderer.shape(t.fg_sprite) : SpriteShape();
        const SpriteShape item = t.obj1 ? renderer.shape(t.obj1) : SpriteShape();
        const bool roof = t.flags & ROOFED;
        /* of a room nobody sees into it is not known what stands there: the sun does not shine out of it */
        const bool hidden = !t.seen() && roof;
        const int block = hidden ? 44 : std::max(art.box(t.fg_sprite, wall), art.box(t.obj1, item));

        const ArtForm of_item = t.obj1 ? art.form(t.it_sprite) : ArtForm::Thing;
        const ArtForm of_wall = t.fg_sprite ? art.form(t.fg_sprite) : ArtForm::Thing;
        const int hole = of_wall == ArtForm::Window ? TILE_WINDOW | TILE_HOLE
                         : of_wall == ArtForm::Arch ? TILE_WINDOW
                                                    : 0;
        const int shut = of_item == ArtForm::DoorX ? TILE_DOOR_X : of_item == ArtForm::DoorY ? TILE_DOOR_Y : 0;

        solid_[n] = (block > 30 && !hole) || shut;
        tiles[n * 4 + 1] = (unsigned char)std::min(255.0f, (float)block / PIXELS_HIGH / (float)HEIGHT_UNIT * 255.0f);
        tiles[n * 4 + 3] = (unsigned char)((roof ? TILE_ROOF : 0) | (hidden ? TILE_HIDDEN : 0) | hole | shut);
        if (t.it_light) {
            sources.push_back(lamp_of(t, n, item, art));
        }
    }
    if (sources.size() > LIGHTS_MOST - 12) {
        std::stable_sort(sources.begin(), sources.end(),
                         [](const LightSource &a, const LightSource &b) { return a.strength > b.strength; });
        sources.resize(LIGHTS_MOST - 12);
    }
}

void LightScene::add_carried(const ClientMap &map, std::vector<LightSource> &sources)
{
    carriers_.clear();
    for (int n = 0; n < TILEX * TILEY && (int)sources.size() < LIGHTS_MOST - 1; n++) {
        if (map[n].ch_light && map[n].obj2) {
            sources.push_back({(float)(n % TILEX) + 0.5f, (float)(n / TILEX) + 0.5f, 1.4f, (float)map[n].ch_light,
                               CARRIED, map[n].flags & ROOFED ? 1 : (float)LAMP_BY_DAY});
            carriers_.push_back(map[n].ch_nr);
        }
    }
}

/* the light the source gives to each tile, on top of that of others; what is fully lit needs no more */
void LightScene::add_known(const LightSource &s, Levels &known) const
{
    const int sx = (int)s.x, sy = (int)s.y;

    for (int y = std::max(0, sy - 10); y <= std::min(TILEY - 1, sy + 10); y++) {
        for (int x = std::max(0, sx - 10); x <= std::min(TILEX - 1, sx + 10); x++) {
            if (known[x + y * TILEX] < FULL) {
                known[x + y * TILEX] += reaches((float)x + 0.5f, (float)y + 0.5f, s);
            }
        }
    }
}

/* the light from everywhere, what there is beyond the sources; -1 on a tile that is not seen or is filled */
void LightScene::light_around(const ClientMap &map, const WeatherLayer &clouds, const Levels &known, Tiles &tiles,
                              Levels &around) const
{
    const float day = std::min(sky_.strength, FULL);

    for (int n = 0; n < TILEX * TILEY; n++) {
        const cmap &t = map[n];
        const bool roof = t.flags & ROOFED;
        const float covered = (float)clouds.at(n) / 255.0f;
        /* the daylight in a doorway comes from the open sky only: the sun is a source of its own */
        const float told =
                roof ? std::max(light_of(t.lamp), std::min(light_of(t.light), day * ROOM_PART)) : light_of(t.lamp);
        /* of a lamp nobody knows of it is not known where the sun shines beside it */
        const float shows = roof ? 1 : 1 - (1 - (float)LAMP_BY_DAY) * day / FULL;

        around[n] = !t.seen() || tiles[n * 4 + 1] > 12 ? -1 : std::max(0.0f, told - known[n]) * shows;
        if (!roof && around[n] >= 0) {
            around[n] += day * ((float)SKY_PART + 0.45f * covered);
        }
        tiles[n * 4 + 2] = (unsigned char)(255.0f * (1 - 0.9f * covered));
    }
}

void LightScene::update(const ClientMap &map, const WeatherLayer &clouds, const ArtForms &art, Renderer &renderer)
{
    Tiles tiles;
    Levels known, around;
    std::vector<LightSource> sources;
    unsigned char solid_before[sizeof(solid_)];
    const int still_before = still_;

    memcpy(solid_before, solid_, sizeof(solid_));
    sky_ = sky_light((float)(time / SKY_STEP) * (float)SKY_STEP / (float)SKY_HOUR, moon);
    read_tiles(map, art, renderer, tiles, sources);
    still_ = (int)sources.size();
    const bool still_same = still_ == still_before &&
                            (!still_ || !memcmp(sources.data(), sources_.data(), sizeof(LightSource) * (size_t)still_));

    if (!still_same || memcmp(solid_before, solid_, sizeof(solid_))) { /* by far the most work, and rarely needed */
        memset(still_known_, 0, sizeof(still_known_));
        for (const LightSource &s : sources) {
            add_known(s, still_known_);
        }
    }
    memcpy(known, still_known_, sizeof(known));
    add_carried(map, sources);
    for (size_t n = (size_t)still_; n < sources.size(); n++) {
        add_known(sources[n], known);
    }
    light_around(map, clouds, known, tiles, around);
    for (int n = 0; n < TILEX * TILEY; n++) {
        tiles[n * 4] = (unsigned char)std::min(255.0f, smoothed(map, around, n) / FULL * 255.0f);
    }
    const bool same = still_same && !memcmp(tiles, tiles_, sizeof(tiles_));
    const bool sun_same = sky_ == sky_before_;

    if (!same || !version_ || !sun_same) {
        sky_before_ = sky_;
        for (Chosen &c : chosen_) {
            c.known = false;
        }
        memcpy(tiles_, tiles, sizeof(tiles_));
        version_++;
    }
    sources_ = std::move(sources);
    carried_ = (int)carriers_.size();
}

void LightScene::place(DrawList &list, int xoff, int yoff, const ArtForms &art, Renderer &renderer)
{
    auto tile_x = [&](const DrawItem &it) {
        return (float)it.x + 0.5f + (float)(it.xoff - xoff) / 32.0f + (float)(it.yoff - yoff) / 16.0f;
    };
    auto tile_y = [&](const DrawItem &it) {
        return (float)it.y + 0.5f + (float)(it.xoff - xoff) / 32.0f - (float)(it.yoff - yoff) / 16.0f;
    };

    /* the spells of this frame instead of those of the last one */
    sources_.resize((size_t)(still_ + carried_));
    carriers_.resize((size_t)carried_);
    for (const DrawItem &it : list.items) {
        for (size_t c = 0; it.kind == DrawItem::Sprite && it.ch && c < carriers_.size(); c++) {
            if (carriers_[c] == it.ch) {
                sources_[(size_t)still_ + c].x = tile_x(it);
                sources_[(size_t)still_ + c].y = tile_y(it);
            }
        }
    }
    for (const DrawItem &it : list.items) {
        if (it.kind != DrawItem::Spell || it.front || (int)sources_.size() >= LIGHTS_MOST - 1) {
            continue;
        }
        const SpellLight l = SpellPictures::light(it.spell, it.age16);
        const bool roof = tiles_[(it.x + it.y * TILEX) * 4 + 3] & TILE_ROOF;

        if (l.strength > 0.5f) {
            sources_.push_back({tile_x(it), tile_y(it), roof ? std::min(l.height, UNDER_ROOF) : l.height, l.strength,
                                l.colour, roof ? 1 : SPELL_BY_DAY});
            /* not on who has it: the light would wash out his colours and the glowing edge round him */
            for (DrawItem &who : list.items) {
                if (const size_t own = sources_.size() - (size_t)still_;
                    it.ch && who.ch == it.ch && (who.kind == DrawItem::Sprite || who.kind == DrawItem::Reflection) &&
                    (who.effect & (int)FX_LIGHTED) && own <= FX_OWN_LIGHT) {
                    who.effect |= (int)(own << FX_OWN_LIGHT_AT);
                }
            }
            carriers_.push_back(it.ch ? it.ch : -1); /* (0 is what is no character) */
        }
    }
    list.shadows.clear();
    list.on_walls.clear();
    for (const DrawItem &it : list.items) {
        if (!it.casts || (it.alpha > 0 && it.alpha < 255)) { /* what can be seen through throws none */
            continue;
        }
        const Caster thing = art.caster(it.casts);

        if (!thing.fence && art.form(it.casts) != ArtForm::Thing) {
            continue; /* walls and doors throw theirs in the light map */
        }
        const SpriteShape s = renderer.shape(it.casts);

        if (s.bottom - s.top < 12) {
            continue;
        }
        const float x = tile_x(it), y = tile_y(it);
        const int n = it.x + it.y * TILEX;
        const float sun = tiles_[n * 4 + 3] & TILE_ROOF ? 0
                                                        : (float)tiles_[n * 4 + 2] / 255.0f *
                                                                  std::min(sky_.strength, FULL) * (1 - (float)SKY_PART);
        /* of what stays, the lights that stay are chosen once */
        const bool stays = !it.ch;
        Chosen fresh, &kept = stays ? chosen_[n] : fresh;

        if (!kept.known) {
            kept = Chosen();
            kept.known = true;
            kept.all = sun + (float)tiles_[n * 4] / 255.0f * FULL;
            if (sun > 0.5f) {
                kept.most[0] = {sun, -1};
            }
            choose(kept, x, y, 0, still_, -1);
        }
        Chosen now = kept;
        choose(now, x, y, still_, (int)sources_.size(), it.ch);
        for (const Light &l : now.most) {
            if (l.e > 0 && l.e > now.all * 0.05f) {
                list.shadows.push_back({thing, it.x, it.y, it.xoff, it.yoff, l.source});
                up_walls(list, x + (float)thing.stand_x / 32.0f + (float)thing.stand_y / 16.0f,
                         y + (float)thing.stand_x / 32.0f - (float)thing.stand_y / 16.0f,
                         (float)(s.height - 8 + thing.stand_y - s.top) / PIXELS_HIGH,
                         thing.fence ? 0.9f : (float)(s.right + 1 - s.left) / 2 / (float)TILE_WIDE + 0.25f);
            }
        }
    }
    /* as the walls are drawn */
    std::stable_sort(list.on_walls.begin(), list.on_walls.end(), [](const WallShadow &a, const WallShadow &b) {
        return std::pair(a.wall_y, a.wall_x) < std::pair(b.wall_y, b.wall_x);
    });
}

/* the last of the shadows, of a thing so high and with so much to each side that stands there: the walls it goes up
   (DrawList::on_walls) */
void LightScene::up_walls(DrawList &list, float x, float y, float high, float wide) const
{
    constexpr float STEP = 0.4f;
    const CastShadow shadow = list.shadows.back();
    const LightSource *const from = shadow.source < 0 ? nullptr : &sources_[(size_t)shadow.source];
    const float tx = from ? from->x - x : sky_.x, ty = from ? from->y - y : sky_.y;
    const float far = std::max(0.05f, hypotf(tx, ty)), dx = -tx / far, dy = -ty / far;
    const size_t before = list.on_walls.size();
    /* where the shadow's end comes down to the ground */
    float reach = (float)SHADOW_REACH;

    if (!from) {
        reach = std::min(reach, high / sky_.slope);
    } else if (from->height > high) {
        reach = std::min(reach, far * high / (from->height - high));
    }
    /* side by side; away from a lamp they part, but never so far that a tile is between them */
    const int rays = std::clamp((int)(2 * wide * (from ? (reach + far) / far : 1) / 0.6f) + 2, 3, 24);
    int last_x = -1, last_y = -1; /* the wall the ray before came to; -1: none */
    /* a door is none, and a low one hardly has sides */
    const auto is_wall = [&](int wx, int wy) {
        return tiles_[(wx + wy * TILEX) * 4 + 1] >= 60;
    };
    const auto goes_up = [&](int wx, int wy) {
        for (const bool to_x : {false, true}) { /* the two sides that are seen */
            const bool turned = to_x ? x > (float)wx + 1 : y < (float)wy;
            const auto same = [&](const WallShadow &w) {
                return w.wall_x == wx && w.wall_y == wy && w.to_x == to_x;
            };

            if (turned && !(to_x ? is_wall(wx + 1, wy) : is_wall(wx, wy - 1)) &&
                std::none_of(list.on_walls.begin() + (std::ptrdiff_t)before, list.on_walls.end(), same)) {
                list.on_walls.push_back({shadow, wx, wy, to_x});
            }
        }
    };

    for (int ray = 0; ray < rays; ray++) {
        const float side = wide * ((float)ray / (float)(rays - 1) * 2 - 1);
        int came_x = -1, came_y = -1;

        for (float along = STEP; along < reach; along += STEP) {
            const float beside = from ? side * (along + far) / far : side;
            const int wx = (int)(x + dx * along - dy * beside), wy = (int)(y + dy * along + dx * beside);

            if (wx < 0 || wy < 1 || wx >= TILEX - 1 || wy >= TILEY) {
                break;
            }
            if (!is_wall(wx, wy)) {
                continue;
            }
            goes_up(wx, wy);
            if (last_x == wx || last_y == wy) { /* light that only grazes a wall: the rays come to it tiles apart */
                for (int n = std::min(wx, last_x) + 1; n < std::max(wx, last_x); n++) {
                    if (is_wall(n, wy)) {
                        goes_up(n, wy);
                    }
                }
                for (int n = std::min(wy, last_y) + 1; n < std::max(wy, last_y); n++) {
                    if (is_wall(wx, n)) {
                        goes_up(wx, n);
                    }
                }
            }
            came_x = wx, came_y = wy;
            break;
        }
        last_x = came_x, last_y = came_y;
    }
}

/* the strongest of the sources from..to at a place, but not his own */
void LightScene::choose(Chosen &c, float x, float y, int from, int to, int own) const
{
    for (int k = from; k < to; k++) {
        const LightSource &l = sources_[(size_t)k];
        const float away = hypotf(l.x - x, l.y - y);

        if (away < 0.55f || (k >= still_ && carriers_[(size_t)(k - still_)] == own)) {
            continue; /* its own light */
        }
        if (const float e = reaches(x, y, l); e > 0) {
            Light &least = *std::min_element(std::begin(c.most), std::end(c.most),
                                             [](const Light &a, const Light &b) { return a.e < b.e; });

            c.all += e;
            if (e > least.e) {
                least = {e, k};
            }
        }
    }
}

WorldLight LightScene::light(void) const
{
    const float low = std::max(0.0f, 1 - sky_.slope / 0.8f); /* near the horizon it is redder */
    const color_t sun = blended(0xFFF6E4, 0xFFB070, low);

    return {tiles_,
            version_,
            sky_.x,
            sky_.y,
            sky_.slope,
            std::min(sky_.strength, FULL) * (1 - (float)SKY_PART),
            sky_.moon ? 0xB8CCFF : sun,
            sources_.data(),
            (int)sources_.size(),
            still_};
}
