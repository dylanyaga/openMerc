/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "core/compat.h"
#include <string.h>
#include <algorithm>
#include "gfx/render.h"
#include "core/common.h"
#include "core/client.h"
#include "game/draw_list.h"
#include "game/quest_marks.h"
#include "game/iso.h"
#include "gfx/fx_bits.h"
#include "game/layout.h"
#include "game/mirror.h"
#include "game/sway.h"
#include "game/panel_draw.h"
#include "app/client_root.h"

void DrawList::clear(void)
{
    items.clear();
    shadows.clear();
    on_walls.clear();
    names.clear();
    selected_visible = false;
}

namespace {

/* the original's hiding of what stands in front of the player (the "mine hack") */
int autohide(int x, int y)
{
    if (x >= (TILEX / 2) || (y <= TILEX / 2)) {
        return 0;
    }
    return 1;
}

/* Hide lowers this sprite on that tile of the screen: trees and walls (all else that has a low picture) have a switch
   each */
bool lowers(int nr, int x, int y)
{
    const Settings &set = client().settings;

    return (app().sprites.is_tree(nr) ? set.hide_trees : set.pdata.hide) && !autohide(x, y);
}

/* the tile the player looks at */
bool facing(int x, int y, int dir)
{
    const int dx = x - TILEX / 2, dy = y - TILEY / 2;

    switch (dir) {
    case 1:
        return dx == 1 && dy == 0;
    case 2:
        return dx == -1 && dy == 0;
    case 3:
        return dx == 0 && dy == -1;
    case 4:
        return dx == 0 && dy == 1;
    default:
        return false;
    }
}

/* a floor that twinkles runs through its pictures for a moment (by position and time) */
int mapxy_rand(int x, int y, int dur)
{
    int val, tim;

    val = (x * 43 + y * 77 + x * y + x * 17 + y * 39) % 666;
    tim = (client().world.ticker / dur) % 666;

    if (tim == val) {
        return client().world.ticker % dur;
    } else {
        return 0;
    }
}

/* the layer a weather is drawn from */
const WeatherLayer &layer_of(Weather what)
{
    const WorldCopy &w = client().world;

    switch (what) {
    case Weather::Fog:
        return w.fog;
    case Weather::Clouds:
        return w.clouds;
    case Weather::Puddles:
        return w.puddles;
    case Weather::Rain:
    case Weather::RainRings:
        return w.rain;
    case Weather::Snow:
        return w.snow;
    case Weather::SnowGround:
        return w.snowcover;
    case Weather::Embers:
        return w.ash;
    default:
        return w.dust;
    }
}

/* the wind carries it */
bool weather_moves(Weather what)
{
    return what == Weather::Clouds || what == Weather::Rain || what == Weather::Snow || what == Weather::Embers;
}

/* A table goes on over several tiles, and those in front are drawn later, their tops over what lies on this one. So a
   table's things are drawn with the last table tile in front of its own: the tile's number in the window. */
int table_holder(int x, int y)
{
    static constexpr int IN_FRONT[][2] = {{1, -1}, {0, -1}, {1, 0}}; /* the last drawn first */

    for (const auto &d : IN_FRONT) {
        const int fx = x + d[0], fy = y + d[1];

        if (fx < TILEX && fy >= 0 && (client().world.map[fx + fy * MAPX].flags & ISSURFACE)) {
            return fx + fy * MAPX;
        }
    }
    return x + y * MAPX;
}

struct Gatherer {
    DrawList &list;
    bool snowy = false; /* snow lies somewhere in the view: the sprites carry how much in their effect */
    const int unseen = picture(Picture::unseen_ground);   /* the floor of the tiles the player does not see */
    const int unknown = picture(Picture::unknown_ground); /* and of those this client has no picture for */
    std::vector<DrawItem> names = {}; /* the names over the characters: they come after the weather, or it hides them */
    int ch_now = 0; /* (add() leaves items to the tile) the character number of the tile object() is gathering */

    DrawItem &add(DrawItem::Kind kind, int nr, int effect, int x, int y, int xoff, int yoff)
    {
        DrawItem it;

        it.kind = kind;
        it.nr = nr;
        it.effect = effect;
        it.x = x;
        it.y = y;
        it.xoff = xoff;
        it.yoff = yoff;
        list.items.push_back(it);
        return list.items.back();
    }

    /* a weather over the whole view, where there is some */
    void weather(Weather what)
    {
        if (layer_of(what).any()) {
            add(DrawItem::Weather, 0, 0, 0, 0, client().screen.xoff, client().screen.yoff).weather = what;
        }
    }

    /* the character standing on the tile being gathered: what it draws moves with it (interp.h) */
    DrawItem &cadd(DrawItem::Kind kind, int nr, int effect, int x, int y, int xoff, int yoff)
    {
        DrawItem &it = add(kind, nr, effect, x, y, xoff, yoff);

        it.ch = ch_now;
        return it;
    }

    DrawItem &csprite(int nr, int effect, int x, int y, int xoff, int yoff)
    {
        return cadd(DrawItem::Sprite, nr, effect, x, y, xoff, yoff);
    }

    /* a spell's picture round the character standing there */
    void spell(int kind, int age16, bool front, const cmap &t, int x, int y, int xoff, int yoff)
    {
        DrawItem &it = cadd(DrawItem::Spell, t.obj2, 0, x, y, xoff, yoff);

        it.spell = kind;
        it.age16 = age16;
        it.front = front;
    }

    DrawItem &sprite(int nr, int effect, int x, int y, int xoff, int yoff)
    {
        return add(DrawItem::Sprite, nr, effect, x, y, xoff, yoff);
    }

    /* a mark on what the player is about to take, use or put down: where the item is drawn */
    void item_mark(int nr, const cmap &t, int x, int y)
    {
        DrawItem &it = sprite(nr, 0, x, y, client().screen.xoff, client().screen.yoff);

        it.shift_x = t.it_x;
        it.shift_y = t.it_y;
    }

    void floor(int x, int y);
    int object_effect(int m) const;
    void scenery(const cmap &t, int effect, int x, int y);
    /* the decoration and the item: what a table holds is drawn after the tables in front (table_holder) */
    void on_top(int x, int y);
    void item_marks(const cmap &t, int x, int y);
    void object(int x, int y);
};

/* the colour everything on the tile has: seen with infravision, or under water */
int tile_tint(const cmap &t)
{
    return (int)((t.flags & INFRARED ? FX_INFRARED : 0) | (t.flags & UWATER ? FX_UNDERWATER : 0));
}

void Gatherer::floor(int x, int y)
{
    const int m = x + y * MAPX;
    cmap &t = client().world.map[m];
    int tmp, tile;

    if (client().input.hightlight == HL_MAP && client().screen.tile_type == 0 && client().screen.tile_x == x &&
        client().screen.tile_y == y) {
        tmp = FX_LIT;
    } else {
        tmp = 0;
    }
    tmp |= tile_tint(t);

    tile = !t.back ? unseen : t.back == app().sprites.end() ? unknown : t.back; /* (the end: ToldSprites) */
    if (const NumberedSprites &sprites = app().sprites; sprites.facts(tile).twinkles) {
        const int pictures = sprites.book().sprites()[(size_t)sprites.picture(tile)->sprite].count;

        tile = sprites.after(tile, mapxy_rand(t.x, t.y, 2 * pictures) / 2); /* two ticks each */
    }
    add(DrawItem::Floor, tile, t.light | tmp | (int)FX_LIGHTED, x, y, client().screen.xoff, client().screen.yoff);

    /* he walks nowhere when goto_x is 0: goto_y keeps its last value then, and is no place at the map's edge */
    if (const cplayer &pl = client().world.pl; pl.goto_x && pl.goto_x == t.x && pl.goto_y == t.y) {
        sprite(picture(Picture::mark_goto), 0, x, y, client().screen.xoff, client().screen.yoff);
    }
}

int Gatherer::object_effect(int m) const
{
    const cmap &t = client().world.map[m];
    int tmp = tile_tint(t);

    /* snow settles on what stands outdoors and is cold: not under a roof, not on what gives light. The effect word
       carries how deep it lies; sprite.frag whitens the sprite's top. */
    if (snowy && !(t.flags & (ROOFED | WARM)) && client().world.snow_depth.at(m) >= 10) {
        tmp |= (int)(FX_SNOWY | ((unsigned)client().world.snow_depth.at(m) << FX_SNOW_DEPTH_AT));
    }
    return tmp;
}

/* the foreground (a wall, a tree, a table). Hide lowers what stands in front of the player: it has its sprite's low
   picture then, if there is one. What hangs on a lowered wall is gone with it (on_top); a table has none, so what
   lies on it stays. */
void Gatherer::scenery(const cmap &t, int effect, int x, int y)
{
    const int xo = client().screen.xoff, yo = client().screen.yoff;

    if (t.fg_sprite) {
        const ScreenState &screen = client().screen;
        const bool lit = client().input.hightlight == HL_MAP && screen.tile_type == 3 && screen.tile_x == x &&
                         screen.tile_y == y; /* the table the held thing would go on */

        effect |= lit ? FX_LIT : 0;
        const int nr = lowers(t.fg_sprite, x, y) ? app().sprites.low(t.fg_sprite) : t.fg_sprite;
        DrawItem &it = sprite(nr, t.light | effect | (int)(FX_LIGHTED | sway_bits(nr, t.x, t.y)), x, y, xo, yo);
        it.casts = t.fg_sprite; /* in full, lowered or not: no shadow comes and goes as he walks about */
    }
}

void Gatherer::item_marks(const cmap &t, int x, int y)
{
    const auto &pl = client().world.pl;

    if (pl.misc_target1 != t.x || pl.misc_target2 != t.y) {
        return;
    }
    if (pl.misc_action == DR_DROP) {
        item_mark(picture(Picture::mark_drop), t, x, y);
    } else if (pl.misc_action == DR_PICKUP) {
        item_mark(picture(Picture::mark_pick_up), t, x, y);
    } else if (pl.misc_action == DR_USE) {
        item_mark(picture(Picture::mark_use), t, x, y);
    }
}

void Gatherer::on_top(int x, int y)
{
    const int m = x + y * MAPX;
    const cmap &t = client().world.map[m];
    const int xo = client().screen.xoff, yo = client().screen.yoff;

    if (t.decor && !((t.flags & ISWALL) && lowers(t.fg_sprite, x, y))) {
        DrawItem &it = sprite(t.decor, t.light | tile_tint(t) | (int)FX_LIGHTED, x, y, xo, yo);

        it.on_wall = t.flags & ISWALL;
        it.shift_x = t.decor_x;
        it.shift_y = t.decor_y;
        if (const SpriteMirror &mirror = app().sprites.facts(t.decor).mirror; mirror.looks != SpriteMirror::None) {
            DrawItem &image = add(DrawItem::Mirror, 0, 0, x, y, xo, yo);

            image.mirror = &mirror;
            image.frame = t.decor;
            image.shift_x = t.decor_x;
            image.shift_y = t.decor_y;
        }
    }

    /* an item: lowered as the foreground is. One that can be looked at stays up, to be seen and used while the walls are
       down; but for the rock of a mine, which only does so when he turns to it */
    if (t.obj1) {
        const bool lit = client().input.hightlight == HL_MAP && client().screen.tile_type == 1 &&
                         client().screen.tile_x == x && client().screen.tile_y == y;
        const NumberedSprites &sprites = app().sprites;
        const bool stands =
                (t.flags & ISITEM) && (!sprites.facts(t.obj1).low_as_item || facing(x, y, client().world.pl.dir));
        const int nr = !stands && lowers(t.obj1, x, y) ? sprites.low(t.obj1) : t.obj1;
        DrawItem &it = sprite(nr, t.light | (lit ? FX_LIT : 0) | object_effect(m) | (int)sway_bits(nr, t.x, t.y), x, y,
                              xo, yo);

        it.item = t.flags & ISITEM;
        it.map_x = t.x;
        it.map_y = t.y;
        it.casts = t.obj1;            /* (in full too) */
        it.effect |= (int)FX_LIGHTED; /* and what it was told to look like */
        it.alpha = t.it_alpha;
        it.tint = t.it_tint;
        it.shift_x = t.it_x;
        it.shift_y = t.it_y;
    }
}

void Gatherer::object(int x, int y)
{
    const int m = x + y * MAPX;
    cmap &t = client().world.map[m];
    const int xo = client().screen.xoff, yo = client().screen.yoff;
    const int cxo = xo + t.obj_xoff, cyo = yo + t.obj_yoff; /* where the character stands */
    int tmp = object_effect(m);

    scenery(t, tmp, x, y);
    if (!(t.flags & ISSURFACE)) {
        on_top(x, y);
    }

    // character
    ch_now = t.ch_nr;
    if (client().screen.tile_type == 2 && client().screen.tile_x == x && client().screen.tile_y == y) {
        tmp = FX_LIT;
    } else {
        tmp = 0;
    }
    if (t.ch_nr == client().input.selected_char) {
        tmp |= FX_SELECTED;
        list.selected_visible = true;
    }
    if (t.flags & INVIS) {
        tmp |= FX_HIDDEN;
    }
    if (t.flags & STONED) {
        tmp |= FX_STONED;
    }
    tmp |= tile_tint(t);

    /* a spell's picture round the character */
    int spell_kind = -1, spell_age = 0;
    const SpellFx &fx = client().world.spell_fx;
    const int now = client().world.ticker;
    if (const SpellFx::Entry *here = fx.at(t.x, t.y)) { /* one that stays on the tile */
        spell_kind = here->kind;
        spell_age = SpellFx::age_of(*here, now, client().screen.interp_f);
    } else if (t.ch_nr) {
        spell_kind = fx.kind_of(t.ch_nr);
        spell_age = spell_kind >= 0 ? fx.age16(t.ch_nr, now, client().screen.interp_f) : 0;
    }
    if (spell_kind >= 0) {
        spell(spell_kind, spell_age, false, t, x, y, cxo, cyo);
    }

    if (t.obj2) {
        DrawItem &who = csprite(t.obj2, t.light | tmp | (int)FX_LIGHTED, x, y, cxo, cyo);

        who.alpha = t.ch_alpha;
        who.tint = t.ch_tint;
        who.casts = t.ch_noshadow ? 0 : t.obj2;
    }
    if (t.obj2 && t.ch_nr && client().world.puddles.at(m) > 8 && !(t.flags & ROOFED)) {
        DrawItem &image = cadd(DrawItem::Reflection, t.obj2, t.light | tmp | (int)FX_LIGHTED, x, y, cxo, cyo);

        image.wet = client().world.puddles.at(m);
    }

    if (spell_kind >= 0) {
        spell(spell_kind, spell_age, true, t, x, y, cxo, cyo);
    }

    if (client().world.pl.attack_cn && client().world.pl.attack_cn == t.ch_nr) {
        csprite(picture(Picture::mark_attack), 0, x, y, cxo, cyo);
    }

    if (client().world.pl.misc_action == DR_GIVE && client().world.pl.misc_target1 == t.ch_id) {
        csprite(picture(Picture::mark_use), 0, x, y, cxo, cyo);
    }

    if ((client().settings.pdata.show_names | client().settings.pdata.show_proz) && t.ch_nr) {
        list.names.push_back(client().world.names.label(t.ch_nr, t.ch_id, t.ch_proz,
                                                        client().settings.pdata.show_names != 0,
                                                        client().settings.pdata.show_proz != 0));
        cadd(DrawItem::Name, 0, 0, x, y, cxo, cyo).name = (int)list.names.size() - 1;
        names.push_back(list.items.back());
        list.items.pop_back();
    }

    if (t.ch_mark && t.ch_nr) {
        cadd(DrawItem::QuestMark, 0, 0, x, y, cxo, cyo).mark = t.ch_mark;
        names.push_back(list.items.back());
        list.items.pop_back();
    }

    if (!(t.flags & ISSURFACE)) {
        item_marks(t, x, y);
    }

    // effects
    if (t.injured) {
        csprite(picture(Picture::blood, t.injured - 1), 0, x, y, cxo, cyo);
    }

    if (t.death) {
        if (t.obj2) {
            csprite(picture(Picture::death_mist, t.death - 1), 0, x, y, cxo, cyo);
        } else {
            sprite(picture(Picture::death_mist, t.death - 1), 0, x, y, xo, yo);
        }
    }
    if (t.tomb) {
        sprite(picture(Picture::tomb_rising, t.tomb - 1), t.light | (int)FX_LIGHTED, x, y, xo, yo);
    }
}

} // namespace

void gather_world(DrawList &list, int init)
{
    Gatherer g{list};

    g.snowy = client().world.snowcover.any();
    int x, y;

    list.clear();
    if (!init) { /* nothing has been told yet */
        for (y = TILEY - 1; y >= 0; y--) {
            for (x = 0; x < TILEX; x++) {
                g.sprite(g.unseen, 0, x, y, WORLD_XOFF, 0);
            }
        }
        return;
    }

    for (y = TILEY - 1; y >= 0; y--) {
        for (x = 0; x < TILEX; x++) {
            g.floor(x, y);
        }
    }
    /* what lies on the ground, under what stands on it */
    g.weather(Weather::Puddles);
    g.weather(Weather::SnowGround);
    g.weather(Weather::RainRings);
    for (y = TILEY - 1; y >= 0; y--) {
        for (x = 0; x < TILEX; x++) {
            g.object(x, y);
            /* the things of the tables that are complete now, the farthest first */
            static constexpr int BEHIND[][2] = {{-1, 1}, {0, 1}, {-1, 0}, {0, 0}};

            for (const auto &d : BEHIND) {
                const int bx = x + d[0], by = y + d[1];

                if (bx >= 0 && by < TILEY && (client().world.map[bx + by * MAPX].flags & ISSURFACE) &&
                    table_holder(bx, by) == x + y * MAPX) {
                    g.on_top(bx, by);
                    g.item_marks(client().world.map[bx + by * MAPX], bx, by);
                }
            }
        }
    }
    for (Weather what :
         {Weather::Clouds, Weather::Fog, Weather::Rain, Weather::Embers, Weather::Glints, Weather::Snow}) {
        g.weather(what);
    }
    list.items.insert(list.items.end(), g.names.begin(), g.names.end());
    /* the window stays where the player is on the screen: the world's offset follows the player's step within
       his tile (screen.xoff has it taken off), so it is put back, and the window does not move with the world */
    const cmap &me = client().world.map[(TILEX / 2) + (TILEY / 2) * MAPX];

    g.add(DrawItem::Mask, 0, 0, 0, 0, client().screen.xoff + me.obj_xoff, client().screen.yoff + me.obj_yoff);
}

const DrawItem *thing_drawn_at(const DrawList &list, Renderer &renderer, int x, int y)
{
    static constexpr int BESIDE = 2; /* pixels */

    for (auto it = list.items.rbegin(); it != list.items.rend(); ++it) {
        if (it->kind != DrawItem::Sprite || it->ch || !it->casts) {
            continue;
        }
        const ui_point foot = iso_foot(client().layout, it->x, it->y, it->xoff + it->shift_x, it->yoff + it->shift_y);

        if (renderer.on_sprite(it->nr, x - foot.x, y - foot.y, it->item ? BESIDE : 0)) {
            return &*it;
        }
    }
    return nullptr;
}

void submit_draw_list(const DrawList &list, Renderer &renderer)
{
    const Layout &layout = client().layout;
    const WorldCopy &world = client().world;
    WorldView view;

    view.zoom = layout.world_zoom;
    ui_zoom_centre(&view.zoom_x, &view.zoom_y);
    if (world.map) {
        view.map_x = world.map[0].x;
        view.map_y = world.map[0].y;
    }
    const ui_point first = iso_foot(layout, 0, 0, list.xoff, list.yoff);
    view.first = {first.x, first.y};
    renderer.begin_world(view);
    renderer.light(world.lights.light());
    for (const CastShadow &s : list.shadows) {
        const ui_point at = iso_foot(layout, s.x, s.y, s.xoff, s.yoff);

        renderer.shadow(s.thing, {at.x, at.y}, s.source);
    }
    /* the shadows on a wall come after it and what hangs on it, before what stands in front */
    int wall_x = -1, wall_y = -1, wall_high = 0;
    auto finish_wall = [&] {
        const auto [from, to] =
                std::equal_range(list.on_walls.begin(), list.on_walls.end(), WallShadow{{}, wall_x, wall_y, false},
                                 [](const WallShadow &a, const WallShadow &b) {
                                     return std::pair(a.wall_y, a.wall_x) < std::pair(b.wall_y, b.wall_x);
                                 });

        for (auto s = from; s != to; ++s) {
            const ui_point foot = iso_foot(layout, s->shadow.x, s->shadow.y, s->shadow.xoff, s->shadow.yoff);

            renderer.shadow_on_wall(s->shadow.thing, {foot.x, foot.y}, s->shadow.source, wall_x, wall_y, s->to_x,
                                    wall_high);
        }
        wall_x = -1;
    };
    for (const DrawItem &it : list.items) {
        if (wall_x >= 0 && !(it.on_wall && it.x == wall_x && it.y == wall_y)) {
            finish_wall();
        }
        const ui_point at = iso_foot(layout, it.x, it.y, it.xoff, it.yoff);
        const Foot foot = {at.x, at.y};
        const WorldSprite sprite = {it.nr,
                                    (unsigned)it.effect,
                                    it.alpha,
                                    it.tint,
                                    it.shift_x,
                                    it.shift_y,
                                    it.on_wall                    ? 44
                                    : it.kind == DrawItem::Sprite ? client().forms.box(it.nr, renderer.shape(it.nr))
                                                                  : 0};

        switch (it.kind) {
        case DrawItem::Sprite:
            renderer.sprite(sprite, foot);
            if (sprite.block && !it.on_wall) {
                wall_x = it.x, wall_y = it.y, wall_high = sprite.block;
            }
            break;
        case DrawItem::Floor:
            renderer.floor(it.nr, (unsigned)it.effect, foot);
            break;
        case DrawItem::Spell:
            renderer.spell(it.spell, it.age16, it.front, foot, it.nr);
            break;
        case DrawItem::Name:
            renderer.name(list.names[(size_t)it.name].c_str(), foot);
            break;
        case DrawItem::QuestMark:
            renderer.mark(*quest_mark_text(it.mark), quest_mark_colour(it.mark), foot);
            break;
        case DrawItem::Weather:
            if (weather_moves(it.weather)) {
                renderer.wind(world.wind.direction, world.wind.strength);
            }
            renderer.weather(it.weather, layer_of(it.weather).grid(), foot);
            break;
        case DrawItem::Mirror:
            if (it.nr) {
                renderer.mirror(sprite, {foot.x + it.image_x, foot.y + it.image_y}, {it.frame, it.mirror->glass}, foot,
                                {foot.x + it.own_x, foot.y + it.own_y});
            }
            break;
        case DrawItem::Reflection:
            renderer.reflection(sprite, foot, it.wet);
            break;
        case DrawItem::Mask:
            renderer.view_mask(foot, layout.world.x, layout.world.y, layout.world.w, layout.world.h);
            break;
        }
    }
    renderer.end_world();
}

void colour_minimap(Renderer &renderer)
{
    WorldCopy &world = client().world;
    const cmap &me = world.map[(TILEX / 2) + (TILEY / 2) * MAPX];
    bool changed = false;
    auto paint = [&](const cmap &t, color_t colour) {
        color_t &cell = world.xmap[t.y + t.x * 1024];

        changed = changed || cell != colour;
        cell = colour;
    };

    for (int n = 0; n < TILEX * TILEY; n++) {
        const cmap &t = world.map[n];

        if (t.x >= 1024 || t.y >= 1024 || &t == &me) {
            continue;
        }
        const color_t cell = world.xmap[t.y + t.x * 1024];

        if (t.fg_sprite || t.obj1) {
            paint(t, renderer.get_avgcol(t.fg_sprite ? t.fg_sprite : t.obj1));
        } else if (!cell || cell == XMAP_PLAYER) { /* (a floor does not hide what was seen on it) */
            paint(t, renderer.get_avgcol(t.back));
        }
    }
    if (me.x < 1024 && me.y < 1024) { /* (the tile's position comes with the Origin message) */
        paint(me, XMAP_PLAYER);
    }
    world.xmap_version += changed;
}
