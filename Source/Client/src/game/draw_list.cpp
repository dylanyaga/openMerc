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
#include "gfx/smooth.h"
#include "core/common.h"
#include "core/client.h"
#include "game/draw_list.h"
#include "game/layout.h"
#include "game/sway.h"
#include "game/panel_draw.h"
#include "app/client_root.h"

void DrawList::clear(void)
{
    items.clear();
    colours.clear();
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

int facing(int x, int y, int dir)
{
    if (dir == 1 && x == TILEX / 2 + 1 && y == TILEY / 2) {
        return 1;
    }
    if (dir == 2 && x == TILEX / 2 - 1 && y == TILEY / 2) {
        return 1;
    }
    if (dir == 4 && x == TILEX / 2 && y == TILEY / 2 + 1) {
        return 1;
    }
    if (dir == 3 && x == TILEX / 2 && y == TILEY / 2 - 1) {
        return 1;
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

struct Gatherer {
    DrawList &list;
    bool swaying = false; /* plants move in the wind (GPU only: the sprites carry how in their effect) */
    bool snowy = false;   /* snow lies somewhere in the view (GPU only: the sprites carry how much in their effect) */
    int ch_now = 0;       /* (add() leaves items to the tile) the character number of the tile object() is gathering */

    void add(DrawItem::Kind kind, int nr, int effect, int x, int y, int xoff, int yoff)
    {
        DrawItem it;

        it.kind = kind;
        it.nr = nr;
        it.effect = effect;
        it.x = x * 32;
        it.y = y * 32;
        it.xoff = xoff;
        it.yoff = yoff;
        list.items.push_back(it);
    }

    /* the character standing on the tile being gathered: what it draws moves with it (interp.h) */
    void cadd(DrawItem::Kind kind, int nr, int effect, int x, int y, int xoff, int yoff)
    {
        add(kind, nr, effect, x, y, xoff, yoff);
        list.items.back().ch = ch_now;
    }

    void csprite(int nr, int effect, int x, int y, int xoff, int yoff)
    {
        cadd(DrawItem::Sprite, nr, effect, x, y, xoff, yoff);
    }

    void sprite(int nr, int effect, int x, int y, int xoff, int yoff)
    {
        add(DrawItem::Sprite, nr, effect, x, y, xoff, yoff);
    }

    void floor(int x, int y);
    void object(int x, int y);
};

void Gatherer::floor(int x, int y)
{
    const int m = x + y * MAPX;
    cmap &t = client().world.map[m];
    int tmp, tile;

    if (client().input.hightlight == HL_MAP && client().screen.tile_type == 0 && client().screen.tile_x == x &&
        client().screen.tile_y == y) {
        tmp = 16;
    } else {
        tmp = 0;
    }
    if (t.flags & INFRARED) {
        tmp |= 256;
    }
    if (t.flags & UWATER) {
        tmp |= 512;
    }

    tile = t.back;
    if (tile == 16980) {
        tile += mapxy_rand(t.x, t.y, 10) / 2;
    }
    sprite(tile, t.light | tmp, x, y, client().screen.xoff, client().screen.yoff);
    {
        /* the light at each corner of the tile is the average of the seen tiles that meet there, so the light runs
           smoothly from one tile to the next (over about three tiles, so the server's whole steps do not show) (GPU renderer; the others draw the tile's own level) */
        DrawItem &it = list.items.back();
        const int own = t.light & 15;
        auto corner = [&](int cx,
                          int cy) { /* the grid corner cx,cy: the 4 x 4 tiles around it, the middle ones weigh most */
                                    static const int weight[4] = {1, 2, 2, 1};
                                    int sum = 0, n = 0;

                                    for (int dy = -2; dy <= 1; dy++) {
                                        for (int dx = -2; dx <= 1; dx++) {
                                            const int tx = cx + dx, ty = cy + dy;

                                            if (tx < 0 || ty < 0 || tx >= TILEX || ty >= TILEY) {
                                                continue;
                                            }
                                            const cmap &o = client().world.map[tx + ty * MAPX];

                                            if (o.ba_sprite != SPR_EMPTY) {
                                                const int w = weight[dx + 2] * weight[dy + 2];

                                                sum += (o.light & 15) * w;
                                                n += w;
                                            }
                                        }
                                    }
                                    return (unsigned char)(n ? (sum * 2 + n) / (n * 2) : own);
        };
        it.lit = true;
        it.corner[0] = corner(x, y);
        it.corner[1] = corner(x, y + 1);
        it.corner[2] = corner(x + 1, y);
        it.corner[3] = corner(x + 1, y + 1);
    }

    if (t.x < 1024 && t.y < 1024) {
        list.colours.push_back({t.y + t.x * 1024, t.back, true});
    }

    if (client().world.pl.goto_x == t.x && client().world.pl.goto_y == t.y) {
        sprite(31, 0, x, y, client().screen.xoff, client().screen.yoff);
    }
}

void Gatherer::object(int x, int y)
{
    const int m = x + y * MAPX;
    cmap &t = client().world.map[m];
    const int xo = client().screen.xoff, yo = client().screen.yoff;
    const int cxo = xo + t.obj_xoff, cyo = yo + t.obj_yoff; /* where the character stands */
    int tmp;

    tmp = 0;
    if (t.flags & INFRARED) {
        tmp |= 256;
    }
    if (t.flags & UWATER) {
        tmp |= 512;
    }

    /* snow settles on what stands outdoors and is cold: not under a roof, not on what gives light. The effect word
       carries a flag (bit 10) and how deep the snow lies (bits 20..27); sprite.frag whitens the sprite's top. */
    if (snowy && !(t.flags & (ROOFED | WARM)) && client().world.snow_depth.at(m) >= 10) {
        tmp |= (1 << 10) | (client().world.snow_depth.at(m) << 20);
    }

    if (swaying) {
        tmp |= (int)sway_bits(t.obj1, t.x, t.y);
    }

    // object
    const size_t first_object = list.items.size();
    if (client().settings.pdata.hide == 0 || (t.flags & ISITEM) || autohide(x, y)) {
        const int hl = (client().input.hightlight == HL_MAP && client().screen.tile_type == 1 &&
                        client().screen.tile_x == x && client().screen.tile_y == y)
                               ? 16
                               : 0;

        if (t.obj1 > 16335 && t.obj1 < 16422 && t.obj1 != 16357 && t.obj1 != 16365 && t.obj1 != 16373 &&
            t.obj1 != 16381 && t.obj1 != 16357 && t.obj1 != 16389 && t.obj1 != 16397 && t.obj1 != 16405 &&
            t.obj1 != 16413 && t.obj1 != 16421 && !facing(x, y, client().world.pl.dir) && !autohide(x, y) &&
            client().settings.pdata.hide) // mine hack
        {
            int tmp2;

            if (t.obj1 < 16358) {
                tmp2 = 457;
            } else if (t.obj1 < 16366) {
                tmp2 = 456;
            } else if (t.obj1 < 16374) {
                tmp2 = 455;
            } else if (t.obj1 < 16382) {
                tmp2 = 466;
            } else if (t.obj1 < 16390) {
                tmp2 = 459;
            } else if (t.obj1 < 16398) {
                tmp2 = 458;
            } else if (t.obj1 < 16398) {
                tmp2 = 449;
            } else if (t.obj1 < 16406) {
                tmp2 = 468;
            } else {
                tmp2 = 467;
            }
            sprite(tmp2, t.light | hl | tmp, x, y, xo, yo);
        } else {
            sprite(t.obj1, t.light | hl | tmp, x, y, xo, yo);
        }
    } else if (t.obj1) {
        sprite(t.obj1 + 1, t.light | tmp, x, y, xo, yo);
    }
    for (size_t i = first_object; i < list.items.size(); i++) { /* what the item was told to look like */
        list.items[i].alpha = t.it_alpha;
        list.items[i].tint = t.it_tint;
    }

    if (t.obj1 && t.x < 1024 && t.y < 1024) {
        list.colours.push_back({t.y + t.x * 1024, t.obj1, false});
    }

    // character
    ch_now = t.ch_nr;
    if (client().screen.tile_type == 2 && client().screen.tile_x == x && client().screen.tile_y == y) {
        tmp = 16;
    } else {
        tmp = 0;
    }
    if (t.ch_nr == client().input.selected_char) {
        tmp |= 32;
        list.selected_visible = true;
    }
    if (t.flags & INVIS) {
        tmp |= 64;
    }
    if (t.flags & STONED) {
        tmp |= 128;
    }
    if (t.flags & INFRARED) {
        tmp |= 256;
    }
    if (t.flags & UWATER) {
        tmp |= 512;
    }

    /* a spell's picture round the character (a renderer that has none keeps the plain glow) */
    int spell_kind = -1, spell_age = 0;
    if (renderer_spell_visuals()) {
        const SpellFx &fx = client().world.spell_fx;
        const int now = client().world.ticker;
        if (const SpellFx::Entry *here = fx.at(t.x, t.y)) { /* one that stays on the tile */
            spell_kind = here->kind;
            spell_age = SpellFx::age_of(*here, now, client().screen.interp_f);
        } else if (t.ch_nr) {
            spell_kind = fx.kind_of(t.ch_nr);
            spell_age = spell_kind >= 0 ? fx.age16(t.ch_nr, now, client().screen.interp_f) : 0;
        }
    }
    if (spell_kind >= 0) {
        cadd(DrawItem::SpellFx, spell_kind, spell_age, x, y, cxo, cyo);
        list.items.back().body = t.obj2;
    }

    if (client().settings.do_shadow && !t.ch_noshadow) {
        cadd(DrawItem::Shadow, t.obj2, 0, x, y, cxo, cyo + 4);
    }
    csprite(t.obj2, t.light | tmp, x, y, cxo, cyo);
    list.items.back().alpha = t.ch_alpha;
    list.items.back().tint = t.ch_tint;
    if (t.obj2 && t.ch_nr && client().world.puddles.at(m) > 8 && !(t.flags & ROOFED)) {
        cadd(DrawItem::Reflect, t.obj2, t.light | tmp, x, y, cxo, cyo);
        list.items.back().wet = client().world.puddles.at(m);
    }

    if (spell_kind >= 0) {
        cadd(DrawItem::SpellFx, spell_kind, spell_age, x, y, cxo, cyo);
        list.items.back().wet = 1; /* in front */
        list.items.back().body = t.obj2;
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
        cadd(DrawItem::Name, (int)list.names.size() - 1, 0, x, y, cxo, cyo);
    }

    if (client().world.pl.misc_action == DR_DROP && client().world.pl.misc_target1 == t.x &&
        client().world.pl.misc_target2 == t.y) {
        sprite(32, 0, x, y, xo, yo);
    }
    if (client().world.pl.misc_action == DR_PICKUP && client().world.pl.misc_target1 == t.x &&
        client().world.pl.misc_target2 == t.y) {
        sprite(33, 0, x, y, xo, yo);
    }
    if (client().world.pl.misc_action == DR_USE && client().world.pl.misc_target1 == t.x &&
        client().world.pl.misc_target2 == t.y) {
        sprite(45, 0, x, y, xo, yo);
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

    int alpha = 0, alphastr = 0;

    /* the three plain glows: only for a renderer without the spells' own pictures, which replace them entirely */
    if (!renderer_spell_visuals()) {
        if (t.emagic) {
            alpha |= 1;
            alphastr = max(alphastr, (int)t.emagic);
        }
        if (t.gmagic) {
            alpha |= 2;
            alphastr = max(alphastr, (int)t.gmagic);
        }
        if (t.cmagic) {
            alpha |= 4;
            alphastr = max(alphastr, (int)t.cmagic);
        }
    }
    if (alpha) {
        cadd(DrawItem::Alpha, alpha, alphastr, x, y, cxo, cyo);
    }
}

} // namespace

void gather_world(DrawList &list, int init, bool with_margin)
{
    Gatherer g{list};

    g.swaying = with_margin;
    g.snowy = with_margin && client().world.snowcover.any();
    int x, y;
    const int lo = with_margin ? 0 : VIEW_MARGIN, hix = TILEX - lo, hiy = TILEY - lo;

    list.clear();
    if (!init) {
        for (y = hiy - 1; y >= lo; y--) {
            for (x = lo; x < hix; x++) {
                g.sprite(SPR_EMPTY, 0, x, y, -176, 0);
            }
        }
        return;
    }

    for (y = hiy - 1; y >= lo; y--) {
        for (x = lo; x < hix; x++) {
            g.floor(x, y);
        }
    }
    if (client().world.puddles.any()) { /* puddles lie on the ground, the rings of the rain on them */
        g.add(DrawItem::Puddles, 0, 0, 0, 0, client().screen.xoff, client().screen.yoff);
    }
    if (with_margin && client().world.snowcover.any()) { /* snow lies on the ground, under what stands on it */
        g.add(DrawItem::SnowGround, 0, 0, 0, 0, client().screen.xoff, client().screen.yoff);
    }
    if (client().world.rain.any()) { /* the rings where the rain lands lie on the ground, under what stands on it */
        g.add(DrawItem::Splash, 0, 0, 0, 0, client().screen.xoff, client().screen.yoff);
    }
    for (y = hiy - 1; y >= lo; y--) {
        for (x = lo; x < hix; x++) {
            g.object(x, y);
        }
    }
    if (client().world.clouds.any()) {
        g.add(DrawItem::Clouds, 0, 0, 0, 0, client().screen.xoff, client().screen.yoff);
    }
    if (client().world.fog.any()) {
        g.add(DrawItem::Fog, 0, 0, 0, 0, client().screen.xoff, client().screen.yoff);
    }
    if (client().world.rain.any()) {
        g.add(DrawItem::Rain, 0, 0, 0, 0, client().screen.xoff, client().screen.yoff);
    }
    if (with_margin && client().world.ash.any()) {
        g.add(DrawItem::Ash, 0, 0, 0, 0, client().screen.xoff, client().screen.yoff);
    }
    if (with_margin && client().world.dust.any()) {
        g.add(DrawItem::Dust, 0, 0, 0, 0, client().screen.xoff, client().screen.yoff);
    }
    if (with_margin && client().world.snow.any()) {
        g.add(DrawItem::Snow, 0, 0, 0, 0, client().screen.xoff, client().screen.yoff);
    }
    if (with_margin) {
        /* the window stays where the player is on the screen: the world's offset follows the player's step within
           his tile (screen.xoff has it taken off), so it is put back, and the window does not move with the world */
        const cmap &me = client().world.map[(TILEX / 2) + (TILEY / 2) * MAPX];

        g.add(DrawItem::Mask, 0, 0, 0, 0, client().screen.xoff + me.obj_xoff, client().screen.yoff + me.obj_yoff);
    }
}

void submit_draw_list(const DrawList &list, Renderer &renderer)
{
    int cx, cy;

    ui_zoom_centre(&cx, &cy);
    renderer.world_zoom(client().layout.world_zoom, cx, cy);
    for (const DrawItem &it : list.items) {
        switch (it.kind) {
        case DrawItem::Sprite:
            renderer.sprite_look(it.alpha, it.tint);
            if (it.lit) {
                renderer.copysprite_lit(it.nr, it.effect, it.x, it.y, it.xoff, it.yoff, it.corner);
            } else {
                renderer.copysprite(it.nr, it.effect, it.x, it.y, it.xoff, it.yoff);
            }
            renderer.sprite_look(0, 0);
            break;
        case DrawItem::Shadow:
            renderer.shadow(it.nr, it.x, it.y, it.xoff, it.yoff);
            break;
        case DrawItem::Alpha:
            renderer.alphaeffect_magic(it.nr, it.effect, it.x, it.y, it.xoff, it.yoff);
            break;
        case DrawItem::SpellFx:
            renderer.spell_visual(it.nr, it.effect, it.wet != 0, it.x, it.y, it.xoff, it.yoff, it.body);
            break;
        case DrawItem::Name:
            renderer.gputtext(it.x, it.y, 1, list.names[(size_t)it.nr].c_str(), it.xoff, it.yoff);
            break;
        case DrawItem::Clouds:
            renderer.wind(client().world.wind.direction, client().world.wind.strength);
            renderer.clouds(client().world.clouds.data(), client().world.clouds.light_data(),
                            client().world.clouds.sheltered_data(), it.xoff, it.yoff);
            break;
        case DrawItem::Rain:
            renderer.wind(client().world.wind.direction, client().world.wind.strength);
            renderer.rain(client().world.rain.data(), client().world.rain.light_data(),
                          client().world.rain.sheltered_data(), it.xoff, it.yoff, false);
            break;
        case DrawItem::Puddles:
            renderer.puddles(client().world.puddles.data(), client().world.puddles.light_data(),
                             client().world.puddles.sheltered_data(), it.xoff, it.yoff);
            break;
        case DrawItem::Snow:
            renderer.wind(client().world.wind.direction, client().world.wind.strength);
            renderer.snow(client().world.snow.data(), client().world.snow.light_data(),
                          client().world.snow.sheltered_data(), it.xoff, it.yoff);
            break;
        case DrawItem::Dust:
            renderer.glints(client().world.dust.data(), client().world.dust.light_data(),
                            client().world.dust.sheltered_data(), it.xoff, it.yoff);
            break;
        case DrawItem::Ash:
            renderer.wind(client().world.wind.direction, client().world.wind.strength);
            renderer.embers(client().world.ash.data(), client().world.ash.light_data(),
                            client().world.ash.sheltered_data(), it.xoff, it.yoff);
            break;
        case DrawItem::SnowGround:
            renderer.snow_ground(client().world.snowcover.data(), client().world.snowcover.light_data(),
                                 client().world.snowcover.sheltered_data(), it.xoff, it.yoff);
            break;
        case DrawItem::Reflect:
            renderer.reflect(it.nr, it.effect, it.x, it.y, it.xoff, it.yoff, it.wet);
            break;
        case DrawItem::Splash:
            renderer.rain(client().world.rain.data(), client().world.rain.light_data(),
                          client().world.rain.sheltered_data(), it.xoff, it.yoff, true);
            break;
        case DrawItem::Mask:
            renderer.view_mask(it.xoff, it.yoff, client().layout.world.x, client().layout.world.y,
                               client().layout.world.w, client().layout.world.h);
            break;
        case DrawItem::Fog:
            renderer.fog(client().world.fog.data(), client().world.fog.light_data(),
                         client().world.fog.sheltered_data(), it.xoff, it.yoff);
            break;
        }
    }
    renderer.world_zoom(1.0f, cx, cy); /* the panels and the rest are not zoomed */
}

void apply_map_colours(const DrawList &list, Renderer &renderer)
{
    for (const MapColour &c : list.colours) {
        color_t &cell = client().world.xmap[c.index];

        if (!c.only_if_unset || !cell || cell == XMAP_PLAYER) {
            cell = renderer.get_avgcol(c.sprite);
        }
    }
}
