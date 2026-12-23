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
#include "game/iso.h"
#include "gfx/fx_bits.h"
#include "game/layout.h"
#include "game/sway.h"
#include "game/panel_draw.h"
#include "app/client_root.h"

void DrawList::clear(void)
{
    items.clear();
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

/* the rock of a mine that can be dug away is an item, so Hide does not take it: it is drawn as low rubble instead.
   Its pictures come in eights, one for each side it is seen from; the last of each is low already. 0 = no such rock */
int low_rock(int sprite)
{
    static const struct {
        int last, low;
    } kinds[] = {{16357, 457}, {16365, 456}, {16373, 455}, {16381, 466}, {16389, 459},
                 {16397, 458}, {16405, 468}, {16413, 467}, {16421, 467}};

    if (sprite < 16336) {
        return 0;
    }
    for (const auto &kind : kinds) {
        if (sprite <= kind.last) {
            return sprite == kind.last ? 0 : kind.low;
        }
    }
    return 0;
}

/* a few floor tiles twinkle: the sprite moves on for a moment (by position and time) */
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
    bool snowy = false;               /* snow lies somewhere in the view: the sprites carry how much in their effect */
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

    tile = t.back;
    if (tile == 16980) {
        tile += mapxy_rand(t.x, t.y, 10) / 2;
    }
    DrawItem &it = add(DrawItem::Floor, tile, t.light | tmp, x, y, client().screen.xoff, client().screen.yoff);

    const FloorLight &light = client().world.floor_light;

    it.corner[0] = light.at(x, y, t.light & 15);
    it.corner[1] = light.at(x, y + 1, t.light & 15);
    it.corner[2] = light.at(x + 1, y, t.light & 15);
    it.corner[3] = light.at(x + 1, y + 1, t.light & 15);

    if (client().world.pl.goto_x == t.x && client().world.pl.goto_y == t.y) {
        sprite(31, 0, x, y, client().screen.xoff, client().screen.yoff);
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

/* the foreground (a wall, a tree, a table). Hide lowers what stands in front of the player: the picture after a wall's
   is the low one. What hangs on a lowered wall is gone with it (on_top); a table's low picture is the table, so what
   lies on it stays. */
void Gatherer::scenery(const cmap &t, int effect, int x, int y)
{
    const int xo = client().screen.xoff, yo = client().screen.yoff;
    const bool low = client().settings.pdata.hide && !autohide(x, y);

    if (t.fg_sprite) {
        const ScreenState &screen = client().screen;
        const bool lit = client().input.hightlight == HL_MAP && screen.tile_type == 3 && screen.tile_x == x &&
                         screen.tile_y == y; /* the table the held thing would go on */

        effect |= lit ? FX_LIT : 0;
        sprite(t.fg_sprite + (low ? 1 : 0), t.light | effect | (int)sway_bits(t.fg_sprite, t.x, t.y), x, y, xo, yo);
    }
}

void Gatherer::item_marks(const cmap &t, int x, int y)
{
    const auto &pl = client().world.pl;

    if (pl.misc_target1 != t.x || pl.misc_target2 != t.y) {
        return;
    }
    if (pl.misc_action == DR_DROP) {
        item_mark(32, t, x, y);
    } else if (pl.misc_action == DR_PICKUP) {
        item_mark(33, t, x, y);
    } else if (pl.misc_action == DR_USE) {
        item_mark(45, t, x, y);
    }
}

void Gatherer::on_top(int x, int y)
{
    const int m = x + y * MAPX;
    const cmap &t = client().world.map[m];
    const int xo = client().screen.xoff, yo = client().screen.yoff;
    const bool low_walls = client().settings.pdata.hide && !autohide(x, y);
    const int tmp = object_effect(m) | (int)sway_bits(t.obj1, t.x, t.y); /* plants move in the wind */

    if (t.decor && !(low_walls && (t.flags & ISWALL))) {
        DrawItem &it = sprite(t.decor, t.light | tile_tint(t), x, y, xo, yo);

        it.shift_x = t.decor_x;
        it.shift_y = t.decor_y;
    }

    // object
    const size_t first_object = list.items.size();
    if (client().settings.pdata.hide == 0 || (t.flags & ISITEM) || autohide(x, y)) {
        const int hl = (client().input.hightlight == HL_MAP && client().screen.tile_type == 1 &&
                        client().screen.tile_x == x && client().screen.tile_y == y)
                               ? FX_LIT
                               : 0;

        const int low = client().settings.pdata.hide && !facing(x, y, client().world.pl.dir) && !autohide(x, y)
                                ? low_rock(t.obj1)
                                : 0;

        if (t.obj1) {
            sprite(low ? low : t.obj1, t.light | hl | tmp, x, y, xo, yo);
        }
    } else if (t.obj1) {
        sprite(t.obj1 + 1, t.light | tmp, x, y, xo, yo);
    }
    for (size_t i = first_object; i < list.items.size(); i++) { /* what the item was told to look like */
        list.items[i].alpha = t.it_alpha;
        list.items[i].tint = t.it_tint;
        list.items[i].shift_x = t.it_x;
        list.items[i].shift_y = t.it_y;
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

    if (t.obj2 && client().settings.do_shadow && !t.ch_noshadow) {
        cadd(DrawItem::Shadow, t.obj2, 0, x, y, cxo, cyo + 4);
    }
    if (t.obj2) {
        DrawItem &who = csprite(t.obj2, t.light | tmp, x, y, cxo, cyo);

        who.alpha = t.ch_alpha;
        who.tint = t.ch_tint;
        who.walks = true;
    }
    if (t.obj2 && t.ch_nr && client().world.puddles.at(m) > 8 && !(t.flags & ROOFED)) {
        DrawItem &image = cadd(DrawItem::Reflection, t.obj2, t.light | tmp, x, y, cxo, cyo);

        image.wet = client().world.puddles.at(m);
        image.walks = true;
    }

    if (spell_kind >= 0) {
        spell(spell_kind, spell_age, true, t, x, y, cxo, cyo);
    }

    if (client().world.pl.attack_cn && client().world.pl.attack_cn == t.ch_nr) {
        csprite(34, 0, x, y, cxo, cyo);
    }

    if (client().world.pl.misc_action == DR_GIVE && client().world.pl.misc_target1 == t.ch_id) {
        csprite(45, 0, x, y, cxo, cyo);
    }

    if ((client().settings.pdata.show_names | client().settings.pdata.show_proz) && t.ch_nr) {
        list.names.push_back(client().world.names.label(t.ch_nr, t.ch_id, t.ch_proz,
                                                        client().settings.pdata.show_names != 0,
                                                        client().settings.pdata.show_proz != 0));
        cadd(DrawItem::Name, 0, 0, x, y, cxo, cyo).name = (int)list.names.size() - 1;
        names.push_back(list.items.back());
        list.items.pop_back();
    }

    if (!(t.flags & ISSURFACE)) {
        item_marks(t, x, y);
    }

    // effects
    static const struct {
        unsigned flag;
        int sprite;
    } marks[] = {{MF_MOVEBLOCK, 55}, {MF_SIGHTBLOCK, 84}, {MF_INDOORS, 56}, {MF_UWATER, 75},    {MF_NOMONST, 59},
                 {MF_BANK, 60},      {MF_TAVERN, 61},     {MF_NOMAGIC, 62}, {MF_DEATHTRAP, 73}, {MF_NOLAG, 57},
                 {MF_ARENA, 76},     {MF_NOEXPIRE, 82},   {0x80000000u, 72}};
    for (const auto &mark : marks) {
        if (t.build_flags & mark.flag) {
            sprite(mark.sprite, 0, x, y, xo, yo);
        }
    }

    if (t.injured) {
        csprite(1078 + t.injured, 0, x, y, cxo, cyo);
    }

    if (t.death) {
        if (t.obj2) {
            csprite(280 + t.death - 1, 0, x, y, cxo, cyo);
        } else {
            sprite(280 + t.death - 1, 0, x, y, xo, yo);
        }
    }
    if (t.tomb) {
        sprite(240 + t.tomb - 1, t.light, x, y, xo, yo);
    }
}

} // namespace

void gather_world(DrawList &list, int init)
{
    Gatherer g{list};

    g.snowy = client().world.snowcover.any();
    int x, y;

    list.clear();
    if (!init) {
        for (y = TILEY - 1; y >= 0; y--) {
            for (x = 0; x < TILEX; x++) {
                g.sprite(SPR_EMPTY, 0, x, y, WORLD_XOFF, 0);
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

void light_walkers(DrawList &list, int xoff, int yoff)
{
    for (DrawItem &it : list.items) {
        if (it.walks) {
            /* how far he is from the middle of his tile, in tiles (game/iso.h the other way round) */
            const float across = (float)(it.xoff - xoff) / 32.0f, down = (float)(it.yoff - yoff) / 16.0f;
            const float level = client().world.floor_light.between((float)it.x + 0.5f + across + down,
                                                                   (float)it.y + 0.5f + across - down, it.effect & 15);
            const int sixteenths = min(15 * 16, (int)(level * 16.0f + 0.5f));

            it.effect = (it.effect & ~15) | sixteenths >> 4 | (sixteenths & 15) << FX_LIGHT_PART_AT;
        }
    }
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
    renderer.begin_world(view);
    for (const DrawItem &it : list.items) {
        const ui_point at = iso_foot(layout, it.x, it.y, it.xoff, it.yoff);
        const Foot foot = {at.x, at.y};
        const WorldSprite sprite = {it.nr, (unsigned)it.effect, it.alpha, it.tint, it.shift_x, it.shift_y};

        switch (it.kind) {
        case DrawItem::Sprite:
            renderer.sprite(sprite, foot);
            break;
        case DrawItem::Floor:
            renderer.floor(it.nr, (unsigned)it.effect, it.corner, foot);
            break;
        case DrawItem::Shadow:
            renderer.shadow(it.nr, foot);
            break;
        case DrawItem::Spell:
            renderer.spell(it.spell, it.age16, it.front, foot, it.nr);
            break;
        case DrawItem::Name:
            renderer.name(list.names[(size_t)it.name].c_str(), foot);
            break;
        case DrawItem::Weather:
            if (weather_moves(it.weather)) {
                renderer.wind(world.wind.direction, world.wind.strength);
            }
            renderer.weather(it.weather, layer_of(it.weather).grid(), foot);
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
