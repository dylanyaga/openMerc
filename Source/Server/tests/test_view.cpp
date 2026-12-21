/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * What a client is shown at the map's top edge (ViewSync::update):
 * fields above the map's first row are drawn empty without being
 * compared with the map (the old code read before the map's start
 * there; see test_characterize_view.cpp for everything else).
 */
#include "testutil.h"

#include <string.h>

#include <string>
#include <vector>

#include "core/server.h"
#include "net/connection.h"
#include "app/game.h"
#include "game/world/zones.h"
#include "Common/envelope.h"

#include "characterize.h"

namespace {

/* the window's fields above the map (y < 0) that a variant visits: rows
   from ys_cut on, columns xs_cut .. TILEX - xe_cut - 1 */
void check_above(Connection &c, int cy, int ys_cut, int xs_cut, int xe_cut, const char *what)
{
    int count = 0;
    for (int row = ys_cut; row < TILEY; row++) {
        if (cy - TILEY / 2 + row >= 0) {
            break;
        }
        for (int col = xs_cut; col < TILEX - xe_cut; col++) {
            INFO(std::string(what), " row ", row, " col ", col);
            CHECK(v(c.smap[row * TILEX + col].ba_sprite) == SPR_EMPTY);
            count++;
        }
    }
    CHECK(count > 0);
}

void scribble_above(Connection &c, int cy)
{
    for (int row = 0; row < TILEY && cy - TILEY / 2 + row < 0; row++) {
        for (int col = 0; col < TILEX; col++) {
            c.smap[row * TILEX + col].ba_sprite = 4321;
        }
    }
}

} // namespace

TEST_CASE("view: fields above the map are drawn empty, in both variants")
{
    OpenWorld w;
    ensure_see_map();
    const int litan = 1352, x = 500, y = 3;

    Listener ear(MAXPLAYER - 1);
    ear.attach(litan);
    Connection &c = ear.c;
    memset(&c.cpl, 0, sizeof(c.cpl));
    memset(c.smap, 0, sizeof(c.smap));
    memset(c.xmap, 0, sizeof(c.xmap));
    c.vx = c.vy = 0;
    c.state = LoginState::normal;

    world.chars[litan].used = USE_ACTIVE;
    world.chars[litan].x = world.chars[litan].tox = x;
    world.chars[litan].y = world.chars[litan].toy = y;
    world.chars[litan].flags &= ~CF_BUILDMODE;
    world.globals->load_avg = 0;

    /* the complete variant: once to see everything, then again with nothing
       changed: the fields above the map are redrawn empty anyway */
    game().view.update(ear.c);
    REQUIRE(c.vx == x);
    scribble_above(c, y);
    game().view.update(ear.c);
    check_above(c, y, 3, 2, 2, "complete");

    /* the speed-saving variant (load above 8000 with GF_SPEEDY): it clears
       every view on the way in, so draw once, then again */
    world.globals->flags |= GF_SPEEDY;
    world.globals->load_avg = 9000;
    game().view.update(ear.c);
    scribble_above(c, y);
    game().view.update(ear.c);
    check_above(c, y, 6, 2, 5, "fast");

    world.globals->load_avg = 0; /* leave the speed-saving mode again */
    game().view.update(ear.c);
    ear.c.tptr = 0;
}

namespace {

/* every message a client was sent so far, then forgotten */
std::vector<merc_Envelope> sent_messages(Listener &ear)
{
    std::vector<merc_Envelope> all;
    Connection &c = ear.c;
    int p = 0;

    while (p < c.tptr) {
        int size = c.tbuf[p] == SV_PROTO ? envelope_frame_size(c.tbuf + p, c.tptr - p) : 0;
        merc_Envelope e;

        if (size <= 0) {
            break;
        }
        if (envelope_decode(c.tbuf + p + ENVELOPE_HEADER, size - ENVELOPE_HEADER, e)) {
            all.push_back(e);
        }
        p += size;
    }
    c.tptr = 0;
    c.iptr = c.optr = 0;
    return all;
}

} // namespace

TEST_CASE("view: the zones' weather goes out once, and a tile's zone with the tiles that have one")
{
    OpenWorld w;
    ensure_see_map();
    const int litan = 1352, x = 484, y = 320; /* the forest's western edge is x 480 */

    Listener ear(MAXPLAYER - 1);
    ear.attach(litan);
    Connection &c = ear.c;
    memset(&c.cpl, 0, sizeof(c.cpl));
    memset(c.cmap, 0, sizeof(c.cmap));
    memset(c.smap, 0, sizeof(c.smap));
    memset(c.xmap, 0, sizeof(c.xmap));
    memset(c.visi, 0, sizeof(c.visi));
    c.vx = c.vy = 0;
    c.state = LoginState::normal;
    c.zones_sent = false;

    world.chars[litan].used = USE_ACTIVE;
    world.chars[litan].x = world.chars[litan].tox = x;
    world.chars[litan].y = world.chars[litan].toy = y;
    world.chars[litan].flags &= ~CF_BUILDMODE;
    world.globals->load_avg = 0;
    world.globals->dlight = 255;
    game().zones.list.push_back({9, "Second", {}}); /* a zone with no effects is told too */
    game().wetness.clear(); /* the test world kept the ground it had: only the zones' own effects here */
    game().snow_cover.clear();

    game().view.update(c);
    game().view.send_changes(c);
    std::vector<merc_Envelope> first = sent_messages(ear);
    int weather = 0, with_zone = 0, bad = 0;
    for (const merc_Envelope &e : first) {
        if (e.which_body == merc_Envelope_zone_weather_tag) {
            const merc_ZoneWeather &z = e.body.zone_weather;

            weather++;
            if (z.zone == 1) {
                REQUIRE(z.effect_count == 1);
                CHECK(z.effect[0].kind == ZE_FOG);
                CHECK(z.effect[0].strength == 60);
            } else if (z.zone == 2) { /* Aston: no weather at the start of a test */
                CHECK(z.effect_count == 0);
            } else if (z.zone == 3) { /* the Gargoyle Pents */
                REQUIRE(z.effect_count == 1);
                CHECK(z.effect[0].kind == ZE_ASH);
                CHECK(z.effect[0].strength == 20);
                CHECK(z.indoors);
            } else if (z.zone == 4) { /* the Ice Pents */
                REQUIRE(z.effect_count == 2);
                CHECK(z.effect[0].kind == ZE_FOG);
                CHECK(z.effect[1].kind == ZE_DUST);
                CHECK(z.indoors);
            } else {
                CHECK(z.zone == 9);
                CHECK(z.effect_count == 0);
            }
        } else if (e.which_body == merc_Envelope_tiles_tag) {
            for (unsigned k = 0; k < e.body.tiles.tile_count; k++) {
                const merc_Tile &t = e.body.tiles.tile[k];

                if (!t.has_zone) {
                    continue;
                }
                int mx = x - TILEX / 2 + (int)t.index % TILEX, my = y - TILEY / 2 + (int)t.index / TILEX;

                with_zone++;
                bad += t.zone != 1 || mx < 480 || mx > 634 || my < 234 || my > 405;
            }
        }
    }
    CHECK(weather == 5);    /* the forest, Aston, the two pents and the added one */
    CHECK(with_zone > 100); /* the forest's half of the window */
    CHECK(bad == 0);

    /* nothing changed: neither the weather nor the zones are sent again */
    game().view.update(c);
    game().view.send_changes(c);
    for (const merc_Envelope &e : sent_messages(ear)) {
        CHECK(e.which_body != merc_Envelope_zone_weather_tag);
        if (e.which_body == merc_Envelope_tiles_tag) {
            for (unsigned k = 0; k < e.body.tiles.tile_count; k++) {
                CHECK_FALSE(e.body.tiles.tile[k].has_zone);
            }
        }
    }

    /* a client that logs in again is told again */
    c.zones_sent = false;
    game().view.send_changes(c);
    weather = 0;
    for (const merc_Envelope &e : sent_messages(ear)) {
        weather += e.which_body == merc_Envelope_zone_weather_tag;
    }
    CHECK(weather == 5); /* the forest, Aston, the two pents and the added one */
}

TEST_CASE("view: a zone's wetness is told with its weather, and again when it changes")
{
    OpenWorld w;
    ensure_see_map();
    const int litan = 1352, x = 484, y = 320;

    Listener ear(MAXPLAYER - 1);
    ear.attach(litan);
    Connection &c = ear.c;
    memset(&c.cpl, 0, sizeof(c.cpl));
    memset(c.cmap, 0, sizeof(c.cmap));
    memset(c.smap, 0, sizeof(c.smap));
    memset(c.xmap, 0, sizeof(c.xmap));
    memset(c.visi, 0, sizeof(c.visi));
    c.vx = c.vy = 0;
    c.state = LoginState::normal;
    c.zones_sent = false;
    world.chars[litan].used = USE_ACTIVE;
    world.chars[litan].x = world.chars[litan].tox = x;
    world.chars[litan].y = world.chars[litan].toy = y;
    world.chars[litan].flags &= ~CF_BUILDMODE;
    world.globals->load_avg = 0;
    world.globals->dlight = 255;

    std::vector<merc_Envelope> round; /* the messages of the round, to ask what each zone was told */
    auto wetness_of = [&](int zone) { /* the ZE_WET strength told for a zone, 0 when none, -1 if not told at all */
                                      int found = -1;

                                      for (const merc_Envelope &e : round) {
                                          if (e.which_body != merc_Envelope_zone_weather_tag ||
                                              e.body.zone_weather.zone != (unsigned)zone) {
                                              continue;
                                          }
                                          found = 0;
                                          for (unsigned k = 0; k < e.body.zone_weather.effect_count; k++) {
                                              if (e.body.zone_weather.effect[k].kind == ZE_WET) {
                                                  found = (int)e.body.zone_weather.effect[k].strength;
                                              }
                                          }
                                      }
                                      return found;
    };

    game().view.update(c);
    game().view.send_changes(c);
    round = sent_messages(ear);
    CHECK(wetness_of(2) == 0); /* told, dry */

    game().view.update(c);
    game().view.send_changes(c);
    round = sent_messages(ear);
    CHECK(wetness_of(2) == -1); /* nothing changed: not told again */

    for (Zone &z : game().zones.list) { /* it rains over Aston */
        if (z.id == 2) {
            z.effects = {{ZE_RAIN, 80}};
        }
    }
    for (int s = 0; s < 50; s++) { /* Aston's rain wets the ground */
        game().wetness.advance(game().zones.list);
    }
    game().view.update(c);
    game().view.send_changes(c);
    round = sent_messages(ear);
    CHECK(wetness_of(2) == 40);
    CHECK(wetness_of(1) == 0); /* every zone is told again, the forest dry */
}

TEST_CASE("view: the wind goes out once after login and again when it has changed")
{
    OpenWorld w;
    ensure_see_map();
    const int litan = 1352, x = 484, y = 320;

    Listener ear(MAXPLAYER - 1);
    ear.attach(litan);
    Connection &c = ear.c;
    memset(&c.cpl, 0, sizeof(c.cpl));
    memset(c.cmap, 0, sizeof(c.cmap));
    memset(c.smap, 0, sizeof(c.smap));
    memset(c.xmap, 0, sizeof(c.xmap));
    memset(c.visi, 0, sizeof(c.visi));
    c.vx = c.vy = 0;
    c.state = LoginState::normal;
    c.zones_sent = false;
    c.wind_sent = false;

    world.chars[litan].used = USE_ACTIVE;
    world.chars[litan].x = world.chars[litan].tox = x;
    world.chars[litan].y = world.chars[litan].toy = y;
    world.chars[litan].flags &= ~CF_BUILDMODE;
    world.globals->load_avg = 0;
    world.globals->dlight = 255;

    auto winds = [&]() {
        int n = 0;

        for (const merc_Envelope &e : sent_messages(ear)) {
            if (e.which_body == merc_Envelope_wind_tag) {
                n++;
                CHECK(e.body.wind.direction < 360);
                CHECK(e.body.wind.strength <= 100);
            }
        }
        return n;
    };
    std::vector<Zone> none;

    game().weather.advance(none, Season::spring, 1); /* a wind to tell */
    game().view.update(c);
    game().view.send_changes(c);
    CHECK(winds() == 1);

    game().view.update(c);
    game().view.send_changes(c);
    CHECK(winds() == 0); /* not told again */

    for (int s = 2; s < 400; s++) {
        game().weather.advance(none, Season::spring, (uint64_t)s);
    }
    game().view.update(c);
    game().view.send_changes(c);
    CHECK(winds() == 1); /* it moved by more than 5 */
}

TEST_CASE("view: a tile indoors is sent with the roofed flag, one outdoors without")
{
    OpenWorld w;
    ensure_see_map();
    const int litan = 1352, x = 500, y = 500;

    Listener ear(MAXPLAYER - 1);
    ear.attach(litan);
    Connection &c = ear.c;
    memset(&c.cpl, 0, sizeof(c.cpl));
    memset(c.cmap, 0, sizeof(c.cmap));
    memset(c.smap, 0, sizeof(c.smap));
    memset(c.xmap, 0, sizeof(c.xmap));
    memset(c.visi, 0, sizeof(c.visi));
    c.vx = c.vy = 0;
    c.state = LoginState::normal;

    world.chars[litan].used = USE_ACTIVE;
    world.chars[litan].x = world.chars[litan].tox = x;
    world.chars[litan].y = world.chars[litan].toy = y;
    world.chars[litan].flags &= ~CF_BUILDMODE;
    world.globals->load_avg = 0;
    world.globals->dlight = 255;

    const int indoors = XY2M(x + 2, y), outdoors = XY2M(x - 2, y);

    world.map[indoors].flags |= MF_INDOORS;
    world.map[outdoors].flags &= ~MF_INDOORS;
    world.map[indoors].dlight = world.map[outdoors].dlight = 256;
    game().view.update(c);
    const int ni = (2 + TILEX / 2) + (TILEY / 2) * TILEX, no = (-2 + TILEX / 2) + (TILEY / 2) * TILEX;

    CHECK((c.smap[ni].flags & ROOFED) != 0);
    CHECK((c.smap[no].flags & ROOFED) == 0);
}

TEST_CASE("view: an item that gives light is sent with the warm flag, one that does not without")
{
    OpenWorld w;
    ensure_see_map();
    const int litan = 1352, x = 500, y = 500;

    Listener ear(MAXPLAYER - 1);
    ear.attach(litan);
    Connection &c = ear.c;
    memset(&c.cpl, 0, sizeof(c.cpl));
    memset(c.cmap, 0, sizeof(c.cmap));
    memset(c.smap, 0, sizeof(c.smap));
    memset(c.xmap, 0, sizeof(c.xmap));
    memset(c.visi, 0, sizeof(c.visi));
    c.vx = c.vy = 0;
    c.state = LoginState::normal;

    world.chars[litan].used = USE_ACTIVE;
    world.chars[litan].x = world.chars[litan].tox = x;
    world.chars[litan].y = world.chars[litan].toy = y;
    world.chars[litan].flags &= ~CF_BUILDMODE;
    world.globals->load_avg = 0;
    world.globals->dlight = 255;

    /* a torch (light when lit, none when out) and a sign, in daylight on open ground, east of the character */
    const int lamp_at = XY2M(x + 2, y), sign_at = XY2M(x + 3, y);
    Item lamp = Item::create(IT_BLANK), sign = Item::create(IT_BLANK);

    for (int m : {lamp_at, sign_at}) {
        world.map[m].flags &= ~(MF_INDOORS | MF_SIGHTBLOCK | MF_MOVEBLOCK);
        world.map[m].fsprite = 0;
        world.map[m].dlight = 256;
    }
    lamp->sprite[0] = lamp->sprite[1] = sign->sprite[0] = sign->sprite[1] = 20000;
    lamp->light[0] = 0;
    lamp->light[1] = 9;
    sign->light[0] = sign->light[1] = 0;
    lamp->flags &= ~IF_TAKE;
    sign->flags &= ~IF_TAKE;
    world.map[lamp_at].it = (unsigned)lamp.nr();
    world.map[sign_at].it = (unsigned)sign.nr();

    const int nl = (2 + TILEX / 2) + (TILEY / 2) * TILEX, ns = (3 + TILEX / 2) + (TILEY / 2) * TILEX;

    lamp->active = 0; /* out */
    game().view.update(c);
    CHECK((c.smap[nl].flags & WARM) == 0);
    lamp->active = 1; /* lit */
    game().view.update(c);
    CHECK((c.smap[nl].flags & WARM) != 0);
    CHECK((c.smap[ns].flags & WARM) == 0);
    CHECK(v(c.smap[nl].it_sprite) == 20000);

    /* the graphics counters of the map flags are fields of their own, not bits of the flags word */
    world.map[lamp_at].flags |= MF_GFX_INJURED | MF_GFX_INJURED2; /* the pattern 1 + 4 = level 3 */
    world.map[lamp_at].flags |= (3ULL << 35) | (21ULL << 40) | (5ULL << 45) | (6ULL << 48) | (2ULL << 51);
    game().view.update(c);
    CHECK(c.smap[nl].injured == 3);
    CHECK(c.smap[nl].tomb == 3);
    CHECK(c.smap[nl].death == 21);
    CHECK(c.smap[nl].emagic == 5);
    CHECK(c.smap[nl].gmagic == 6);
    CHECK(c.smap[nl].cmagic == 2);
    CHECK(c.smap[nl].spell == 0);
    world.map[lamp_at].flags |= 1ULL << 54;
    game().view.update(c);
    CHECK(c.smap[nl].spell == 1);
    world.map[lamp_at].flags &= ~MF_GFX_SPELL;
    CHECK((c.smap[nl].flags & ~(WARM | INFRARED)) == 0);
    world.map[lamp_at].flags &= ~(MF_GFX_INJURED | MF_GFX_INJURED2 | MF_GFX_TOMB | MF_GFX_DEATH | MF_GFX_EMAGIC |
                                  MF_GFX_GMAGIC | MF_GFX_CMAGIC);
    game().view.update(c);
    CHECK(c.smap[nl].injured == 0);
    CHECK(c.smap[nl].tomb == 0);

    /* the tile's own light, apart from the day, is sent too (the lamp level, apart from the light level) */
    world.map[lamp_at].light = 40;
    game().view.update(c);
    CHECK(c.smap[nl].lamp == 3);
    CHECK(c.smap[ns].lamp == 15);
    CHECK(c.smap[nl].light == 0); /* in full daylight the lamp adds nothing to what is drawn */
}

TEST_CASE("view: what the character cannot see is not sent")
{
    OpenWorld w;
    ensure_see_map();
    const int litan = 1352, x = 550, y = 320; /* open forest */

    Listener ear(MAXPLAYER - 1);
    ear.attach(litan);
    Connection &c = ear.c;
    memset(&c.cpl, 0, sizeof(c.cpl));
    memset(c.cmap, 0, sizeof(c.cmap));
    memset(c.smap, 0, sizeof(c.smap));
    memset(c.xmap, 0, sizeof(c.xmap));
    memset(c.visi, 0, sizeof(c.visi));
    c.vx = c.vy = 0;
    c.state = LoginState::normal;

    world.chars[litan].used = USE_ACTIVE;
    world.chars[litan].x = world.chars[litan].tox = x;
    world.chars[litan].y = world.chars[litan].toy = y;
    world.chars[litan].flags &= ~CF_BUILDMODE;
    world.globals->load_avg = 0;
    world.globals->dlight = 255;
    for (int dy = -TILEY / 2; dy < TILEY / 2; dy++) { /* open ground in daylight everywhere in the window */
        for (int dx = -TILEX / 2; dx < TILEX / 2; dx++) {
            const int m = XY2M(x + dx, y + dy);

            world.map[m].flags &= ~(MF_INDOORS | MF_SIGHTBLOCK | MF_MOVEBLOCK);
            world.map[m].it = 0;
            world.map[m].ch = dx == 0 && dy == 0 ? (unsigned)litan : 0;
            world.map[m].sprite = 4321;
            world.map[m].fsprite = 0;
            world.map[m].dlight = 256;
        }
    }
    /* beyond the sight map (it reaches 17 tiles), 25 and 26 tiles east, in two rows: a room's floor and wall and
       open ground with a wall; the second row lies behind a wall */
    const int rows[2] = {-12, 0};

    for (int dy : rows) {
        world.map[XY2M(x + 25, y + dy)].flags |= MF_INDOORS;
        world.map[XY2M(x + 25, y + dy)].fsprite = 777;
        world.map[XY2M(x + 26, y + dy)].fsprite = 777;
    }
    for (int dy = -8; dy <= 8;
         dy++) { /* a wall 20 tiles east, 17 long: the sight spreads round its ends, not through it */
        world.map[XY2M(x + 20, y + dy)].flags |= MF_SIGHTBLOCK;
    }
    game().view.update(c);
    auto at = [&](int dx, int dy) -> const cmap & {
        return c.smap[(TILEX / 2 + dx) + (TILEY / 2 + dy) * TILEX];
    };

    /* nothing in the way: seen, the room's floor and both walls are sent */
    CHECK(at(25, -12).ba_sprite == 4321);
    CHECK(at(25, -12).it_sprite == 777);
    CHECK(at(26, -12).ba_sprite == 4321);
    CHECK(at(26, -12).it_sprite == 777);
    CHECK((at(25, -12).flags & INVIS) == 0);
    /* behind the wall: nothing at all, floor or wall */
    CHECK(at(25, 0).ba_sprite == SPR_EMPTY);
    CHECK(at(25, 0).it_sprite == 0);
    CHECK(at(26, 0).ba_sprite == SPR_EMPTY);
    CHECK(at(26, 0).it_sprite == 0);
    CHECK((at(26, 0).flags & INVIS) != 0);
    /* nobody is shown beyond sight either way */
    int beyond = 0;
    for (int ty = 3; ty < TILEY - 1; ty++) {
        for (int tx = 2; tx < TILEX - 2; tx++) {
            const int dx = tx - TILEX / 2, dy = ty - TILEY / 2;

            if (dx < -19 || dx > 18 || dy < -19 || dy > 18) {
                beyond++;
                CHECK(v(c.smap[tx + ty * TILEX].ch_sprite) == 0);
            }
        }
    }
    CHECK(beyond > 1000); /* the window is wider than the sight map */
}

/* the margin around the window (VIEW_MARGIN) is sent too, to its outermost row and column on every side: it has to
   be there when the window scrolls onto it (the original left rows and columns at the edges empty) */
TEST_CASE("view: the whole grid is sent, to its outermost row and column")
{
    OpenWorld w;
    ensure_see_map();
    const int litan = 1352, x = 550, y = 320; /* open forest */

    Listener ear(MAXPLAYER - 1);
    ear.attach(litan);
    Connection &c = ear.c;
    memset(&c.cpl, 0, sizeof(c.cpl));
    memset(c.cmap, 0, sizeof(c.cmap));
    memset(c.smap, 0, sizeof(c.smap));
    memset(c.xmap, 0, sizeof(c.xmap));
    memset(c.visi, 0, sizeof(c.visi));
    c.vx = c.vy = 0;
    c.state = LoginState::normal;

    world.chars[litan].used = USE_ACTIVE;
    world.chars[litan].x = world.chars[litan].tox = x;
    world.chars[litan].y = world.chars[litan].toy = y;
    world.chars[litan].flags &= ~CF_BUILDMODE;
    world.globals->load_avg = 0;
    world.globals->dlight = 255;
    for (int dy = -TILEY / 2; dy < TILEY / 2; dy++) {
        for (int dx = -TILEX / 2; dx < TILEX / 2; dx++) {
            const int m = XY2M(x + dx, y + dy);

            world.map[m].flags &= ~(MF_INDOORS | MF_SIGHTBLOCK | MF_MOVEBLOCK);
            world.map[m].it = 0;
            world.map[m].ch = dx == 0 && dy == 0 ? (unsigned)litan : 0;
            world.map[m].sprite = 4321;
            world.map[m].fsprite = 0;
            world.map[m].dlight = 256;
        }
    }
    game().view.update(c);

    int missing = 0;
    for (int ty = 0; ty < TILEY; ty++) {
        for (int tx = 0; tx < TILEX; tx++) {
            if (c.smap[tx + ty * TILEX].ba_sprite != 4321) {
                missing++;
            }
        }
    }
    CHECK(missing == 0);

    /* and the first update of all of it fits the tick's buffer, with room left for what else the tick tells */
    c.tptr = 0;
    game().view.send_changes(c);
    MESSAGE("a full grid is ", c.tptr, " bytes of ", TBUFSIZE);
    CHECK(c.tptr > 0);
    CHECK(c.tptr < TBUFSIZE / 2);
}

TEST_CASE("view: a spell goes out with its exact time once, not again while it counts down")
{
    OpenWorld w;
    ensure_see_map();
    const int litan = 1352, x = 484, y = 320;

    Listener ear(MAXPLAYER - 1);
    ear.attach(litan);
    Connection &c = ear.c;
    memset(&c.cpl, 0, sizeof(c.cpl));
    memset(c.cmap, 0, sizeof(c.cmap));
    memset(c.smap, 0, sizeof(c.smap));
    memset(c.xmap, 0, sizeof(c.xmap));
    memset(c.visi, 0, sizeof(c.visi));
    c.vx = c.vy = 0;
    c.state = LoginState::normal;

    world.chars[litan].used = USE_ACTIVE;
    world.chars[litan].x = world.chars[litan].tox = x;
    world.chars[litan].y = world.chars[litan].toy = y;
    world.chars[litan].flags &= ~CF_BUILDMODE;
    world.globals->load_avg = 0;
    world.globals->dlight = 255;

    Item spell = Item::create(IT_BLANK);
    spell->sprite[1] = 777;
    spell->flags &= ~IF_PERMSPELL;
    spell->flags |= IF_SPELL;
    spell->duration = 1000;
    spell->active = 1000;
    world.chars[litan].spell[2] = (unsigned)spell.nr();

    /* the slots sent to the client since the last call */
    auto sent = [&]() {
        std::vector<merc_Slot> out;

        for (const merc_Envelope &e : sent_messages(ear)) {
            if (e.which_body == merc_Envelope_slots_tag && e.body.slots.kind == merc_Slots_Kind_SPELL) {
                for (pb_size_t k = 0; k < e.body.slots.slot_count; k++) {
                    out.push_back(e.body.slots.slot[k]);
                }
            }
        }
        return out;
    };
    /* the spells are looked at every 16th tick of a client, or when its character is flagged */
    auto send = [&]() {
        world.chars[litan].flags |= CF_UPDATE;
        game().view.update(c);
        game().view.send_changes(c);
    };
    auto tick = [&]() {
        world.globals->ticker++;
        spell->active--; /* the character's spells count down by one every tick */
        send();
    };

    send();
    std::vector<merc_Slot> first = sent();
    REQUIRE(first.size() == 1);
    CHECK(first[0].index == 2);
    CHECK(first[0].sprite == 777);
    CHECK(first[0].ticks_left == 1000);
    CHECK(first[0].duration == 1000);
    CHECK(!first[0].permanent);

    for (int n = 0; n < 5; n++) {
        tick();
    }
    CHECK(sent().empty()); /* the client counts it down itself */

    spell->active = 3000; /* cast again */
    spell->duration = 3000;
    send();
    std::vector<merc_Slot> again = sent();
    REQUIRE(again.size() == 1);
    CHECK(again[0].ticks_left == 3000);
    CHECK(again[0].duration == 3000);

    spell->active -= 700; /* a hit on a magic shield takes some of it */
    send();
    again = sent();
    REQUIRE(again.size() == 1);
    CHECK(again[0].ticks_left == 2300);

    spell->flags |= IF_PERMSPELL; /* one that does not run out: no time, marked */
    send();
    again = sent();
    REQUIRE(again.size() == 1);
    CHECK(again[0].permanent);
    CHECK(again[0].ticks_left == 0);
    tick();
    CHECK(sent().empty());

    world.chars[litan].spell[2] = 0; /* gone */
    send();
    again = sent();
    REQUIRE(again.size() == 1);
    CHECK(again[0].sprite == 0);
    CHECK(again[0].duration == 0);
}
