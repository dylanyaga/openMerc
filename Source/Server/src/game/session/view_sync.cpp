/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What a client is shown (game/session/view_sync.h): moved from tick.cpp with the
   bodies unchanged; ch_base_status() is shared with stats.cpp. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app/game.h"
#include "game/quests/quest_rules.h"
#include "game/quests/quest_view.h"
#include <bit>
#include "core/server.h"
#include "net/connection.h"
#include "game/session/view_sync.h"
#include "game/actions/action.h"
#include "game/motions/motion.h"
#include "Common/envelope.h"
#include <pb_encode.h>

#define TMIDDLEX (TILEX / 2)
#define TMIDDLEY (TILEY / 2)

/* to the client this tick (what xsend() does for a connection number) */
static void to_client(Connection &c, unsigned char *buf, int len)
{
    if (!c.connected()) {
        return;
    }
    c.queue(buf, len);
}

int ch_base_status(int n)
{
    if (n < 4) {
        return n;
    }

    if (n < 16) {
        return n; // unassigned!!
    }
    if (n < 24) {
        return 16; // walk up
    }
    if (n < 32) {
        return 24; // walk down
    }
    if (n < 40) {
        return 32; // walk left
    }
    if (n < 48) {
        return 40; // walk right
    }
    if (n < 60) {
        return 48; // walk left+up
    }
    if (n < 72) {
        return 60; // walk left+down
    }
    if (n < 84) {
        return 72; // walk right+up
    }
    if (n < 96) {
        return 84; // walk right+down
    }
    if (n < 100) {
        return 96;
    }
    if (n < 104) {
        return 100; // turn up to left
    }
    if (n < 108) {
        return 104; // turn up to right
    }
    if (n < 112) {
        return 108;
    }
    if (n < 116) {
        return 112;
    }
    if (n < 120) {
        return 116; // turn down to left
    }
    if (n < 124) {
        return 120;
    }
    if (n < 128) {
        return 124; // turn down to right
    }
    if (n < 132) {
        return 128;
    }
    if (n < 136) {
        return 132; // turn left to up
    }
    if (n < 140) {
        return 136;
    }
    if (n < 144) {
        return 140; // turn left to down
    }
    if (n < 148) {
        return 144;
    }
    if (n < 152) {
        return 148; // turn right to up
    }
    if (n < 156) {
        return 152;
    }
    if (n < 160) {
        return 156; // turn right to down
    }
    if (n < 164) {
        return 160;
    }

    if (n < 168) {
        return 160; // attack up
    }
    if (n < 176) {
        return 168; // attack down
    }
    if (n < 184) {
        return 176; // attack left
    }
    if (n < 192) {
        return 184; // attack right
    }
    if (n < 200) {
        return 192; // misc up
    }
    if (n < 208) {
        return 200; // misc down
    }
    if (n < 216) {
        return 208; // misc left
    }
    if (n < 224) {
        return 216; // misc right
    }
    // remainder is unassigned

    return n;
}

static inline int it_base_status(int n)
{
    if (n == 0) {
        return 0;
    }
    if (n == 1) {
        return 1;
    }

    if (n < 6) {
        return 2;
    }
    if (n < 8) {
        return 6;
    }
    if (n < 16) {
        return 8;
    }
    if (n < 21) {
        return 16;
    }

    return n;
}

namespace {

/* what one call of send_changes sends to one client: the changes of what the client
   has (cpl, cmap) against what it should see, each found as before and put into its
   message */
struct Delta {
    Connection &c;
    Character ch;
    struct cplayer *cpl;
    struct cmap *cmap;
    struct cmap *smap;
    explicit Delta(Connection &conn) : c(conn), ch(conn.usnr), cpl(&conn.cpl), cmap(conn.cmap), smap(conn.smap)
    {}

    merc_Envelope stats_env = merc_Envelope_init_zero;
    merc_Envelope slots_env = merc_Envelope_init_zero;
    merc_Status status = merc_Status_init_zero;
    bool status_used = false;

    void post(const merc_Envelope &e)
    {
        unsigned char frame[ENVELOPE_HEADER + ENVELOPE_MAX];
        size_t n = envelope_encode(e, SV_PROTO, frame, sizeof(frame));

        if (n) {
            to_client(c, frame, (int)n);
        }
    }
    void flush_stats()
    {
        if (stats_env.body.stats.stat_count) {
            post(stats_env);
        }
        stats_env = merc_Envelope_init_zero;
    }
    void flush_slots()
    {
        if (slots_env.body.slots.slot_count) {
            post(slots_env);
        }
        slots_env = merc_Envelope_init_zero;
    }
    void add_stat(merc_Stats_Kind kind, int index, const unsigned *values)
    {
        merc_Stats &s = stats_env.body.stats;

        if (s.stat_count && (s.kind != kind || s.stat_count >= 10)) {
            flush_stats();
        }
        stats_env.which_body = merc_Envelope_stats_tag;
        stats_env.body.stats.kind = kind;
        merc_StatValue &v = stats_env.body.stats.stat[stats_env.body.stats.stat_count++];
        v.index = index;
        v.value_count = STAT_PARTS;
        for (int k = 0; k < STAT_PARTS; k++) {
            v.value[k] = values[k];
        }
    }
    void add_slot(merc_Slots_Kind kind, int index, int sprite, int placement, unsigned ticks_left = 0,
                  unsigned duration = 0, bool permanent = false)
    {
        merc_Slots &s = slots_env.body.slots;

        if (s.slot_count && (s.kind != kind || s.slot_count >= 16)) {
            flush_slots();
        }
        slots_env.which_body = merc_Envelope_slots_tag;
        slots_env.body.slots.kind = kind;
        merc_Slot &v = slots_env.body.slots.slot[slots_env.body.slots.slot_count++];
        v.index = index;
        v.sprite = sprite;
        v.placement = placement;
        v.ticks_left = ticks_left;
        v.duration = duration;
        v.permanent = permanent;
    }

    /* a message already encoded, under its field's number */
    void post_body(uint32_t tag, const unsigned char *body, size_t len)
    {
        unsigned char frame[ENVELOPE_HEADER + ENVELOPE_MAX];
        const size_t n = envelope_of_body(tag, body, len, SV_PROTO, frame, sizeof(frame));

        if (n) {
            to_client(c, frame, (int)n);
        }
    }

    /* the tiles that wait to be sent, each encoded once, as they stand in the message */
    unsigned char tiles[ENVELOPE_BODY_MAX];
    size_t tiles_len = 0;
    int tile_count = 0;

    void flush_tiles()
    {
        if (tile_count) {
            post_body(merc_Envelope_tiles_tag, tiles, tiles_len);
        }
        tiles_len = 0;
        tile_count = 0;
    }
    /* into the batch; one that would become too long goes out first */
    void add_tile(const merc_Tile &tile)
    {
        constexpr int tiles_max = (int)(sizeof(merc_Tiles::tile) / sizeof(merc_Tile));
        unsigned char one[ENVELOPE_BODY_MAX];

        for (int tries = 0; tries < 2; tries++) {
            pb_ostream_t out = pb_ostream_from_buffer(one, sizeof(one));

            if (tile_count >= tiles_max || !pb_encode_tag(&out, PB_WT_STRING, merc_Tiles_tile_tag) ||
                !pb_encode_submessage(&out, merc_Tile_fields, &tile) || tiles_len + out.bytes_written > sizeof(tiles)) {
                flush_tiles();
                continue;
            }
            memcpy(tiles + tiles_len, one, out.bytes_written);
            tiles_len += out.bytes_written;
            tile_count++;
            return;
        }
    }
    /* what lies over each weather zone: after login, and again when the ground got wetter or drier */
    void zones()
    {
        if (c.zones_sent && c.zones_version == game().weather_version()) {
            return;
        }
        c.zones_sent = true;
        c.zones_version = game().weather_version();
        for (const Zone &z : game().zones.list) {
            merc_Envelope e = merc_Envelope_init_zero;
            merc_ZoneWeather &w = e.body.zone_weather;

            e.which_body = merc_Envelope_zone_weather_tag;
            w.zone = (uint32_t)z.id;
            w.indoors = z.indoors;
            for (const ZoneEffectName &k : zone_effect_names) {
                const int strength = game().zone_strength(z, k.kind);

                if (strength > 0 && w.effect_count < sizeof(w.effect) / sizeof(w.effect[0])) {
                    w.effect[w.effect_count++] = {(uint32_t)k.kind, (uint32_t)strength};
                }
            }
            for (const ZoneGround *g : {&game().wetness, &game().snow_cover}) {
                if (g->percent(z.id) > 0 && w.effect_count < sizeof(w.effect) / sizeof(w.effect[0])) {
                    w.effect[w.effect_count++] = {(uint32_t)g->told_as(), (uint32_t)g->percent(z.id)};
                }
            }
            post(e);
        }
    }
    /* the wind: after login, and again when it has changed enough */
    void wind()
    {
        if (c.wind_sent && c.wind_version == game().weather.wind_version()) {
            return;
        }
        merc_Envelope e = merc_Envelope_init_zero;
        const Weather::Wind w = game().weather.wind();

        c.wind_sent = true;
        c.wind_version = game().weather.wind_version();
        e.which_body = merc_Envelope_wind_tag;
        e.body.wind = {(uint32_t)w.direction, (uint32_t)w.strength};
        post(e);
    }
    void flush_all()
    {
        flush_tiles();
        flush_stats();
        flush_slots();
        if (status_used) {
            merc_Envelope e = merc_Envelope_init_zero;

            e.which_body = merc_Envelope_status_tag;
            e.body.status = status;
            post(e);
            status = merc_Status_init_zero;
            status_used = false;
        }
    }

    /* ---- the character's changes: several changes of a kind go into one message ---- */
    /* attribute or skill n, when its values changed */
    void stat_changed(unsigned char *a, unsigned char *b, merc_Stats_Kind kind, unsigned char n)
    {
        if (memcmp(a, b, STAT_PARTS)) {
            unsigned v[STAT_PARTS];

            for (int k = 0; k < STAT_PARTS; k++) {
                v[k] = b[k];
            }
            add_stat(kind, n, v);
            memcpy(a, b, STAT_PARTS);
        }
    }

    /* hitpoints, endurance or mana */
    void power_changed(unsigned short *a, const void *bp, merc_Stats_Kind kind)
    {
        unsigned short b[STAT_PARTS];

        memcpy(b, bp, sizeof(b)); // bp points into the packed struct character

        if (memcmp(a, b, sizeof(b))) {
            unsigned v[STAT_PARTS];

            for (int k = 0; k < STAT_PARTS; k++) {
                v[k] = b[k];
            }
            add_stat(kind, 0, v);
            memcpy(a, b, sizeof(b));
        }
    }

    /* the name and the mode, when they changed */
    void name_and_mode()
    {
        if (strcmp(cpl->name, ch->name)) {
            merc_Envelope e = merc_Envelope_init_zero;
            char name[40] = {}; /* the name up to its end, zeros after it */

            memcpy(name, ch->name, strnlen(ch->name, sizeof name));
            e.which_body = merc_Envelope_char_name_tag;
            memcpy(e.body.char_name.name, name, strnlen(name, 40));
            e.body.char_name.race = ch->temp;
            post(e);
            memcpy(cpl->name, name, 40);
        }
        if (cpl->mode != ch->mode) {
            merc_Envelope e = merc_Envelope_init_zero;

            e.which_body = merc_Envelope_char_mode_tag;
            e.body.char_mode.mode = ch->mode;
            post(e);

            cpl->mode = ch->mode;
        }
    }

    /* attributes, hitpoints, endurance, mana and skills */
    void attributes_and_skills()
    {
        int n;
        for (n = 0; n < MAXATTRIB; n++) {
            stat_changed(cpl->attrib[n], ch->attrib[n], merc_Stats_Kind_ATTRIBUTE, n);
        }

        power_changed(cpl->hp, ch->hp, merc_Stats_Kind_HP);
        power_changed(cpl->end, ch->end, merc_Stats_Kind_ENDURANCE);
        power_changed(cpl->mana, ch->mana, merc_Stats_Kind_MANA);

        for (n = 0; n < MAXSKILL; n++) {
            stat_changed(cpl->skill[n], ch->skill[n], merc_Stats_Kind_SKILL, n);
        }
    }

    /* the inventory slots */
    void inventory()
    {
        int n, in;
        for (n = 0; n < MAXINV; n++) {
            if (cpl->item[n] != (in = ch->item[n]) || (Item(in)->flags & IF_UPDATE)) {
                short sprite = 0, placement = 0;

                if (in) {
                    sprite = Item(in)->active ? Item(in)->sprite[1] : Item(in)->sprite[0];
                    placement = Item(in)->placement;

                    Item(in)->flags &= ~IF_UPDATE;
                }
                add_slot(merc_Slots_Kind_BACKPACK, n, sprite, placement);

                cpl->item[n] = in;
            }
        }
    }

    /* the worn items */
    void worn_items()
    {
        int n, in;
        for (n = 0; n < MAXWORN; n++) {
            if (cpl->worn[n] != (in = ch->worn[n]) || (Item(in)->flags & IF_UPDATE)) {
                short sprite = 0, placement = 0;

                if (in) {
                    sprite = Item(in)->active ? Item(in)->sprite[1] : Item(in)->sprite[0];
                    placement = Item(in)->placement;
                }
                add_slot(merc_Slots_Kind_WORN, n, sprite, placement);

                cpl->worn[n] = in;
                Item(in)->flags &= ~IF_UPDATE;
            }
        }
    }

    /* the spells and their exact time: the tick each ends at moves only when something
       other than time passing changes it (a new cast, a hit on a magic shield) */
    void spells()
    {
        int n, in;
        for (n = 0; n < MAXSPELL; n++) {
            in = ch->spell[n];
            bool permanent = in && (Item(in)->flags & IF_PERMSPELL);
            int end = !in ? 0 : permanent ? -1 : (int)globals()->ticker + (int)Item(in)->active;
            unsigned duration = in ? Item(in)->duration : 0;

            if (cpl->spell[n] != in || cpl->spell_end[n] != end || cpl->spell_duration[n] != duration ||
                (Item(in)->flags & IF_UPDATE)) {
                short sprite = 0;
                unsigned ticks_left = 0;

                if (in) {
                    sprite = Item(in)->sprite[1];
                    ticks_left = permanent ? 0 : Item(in)->active;
                    Item(in)->flags &= ~IF_UPDATE;
                }
                cpl->spell[n] = in;
                cpl->spell_end[n] = end;
                cpl->spell_duration[n] = duration;
                add_slot(merc_Slots_Kind_SPELL, n, sprite, 0, ticks_left, duration, permanent);
            }
        }
    }

    /* the mouse cursor: money or an item */
    void hand()
    {
        int in;
        if (cpl->citem != (in = ch.hand().raw()) || (!(in & 0x80000000) && Item(in)->flags & IF_UPDATE)) {
            short sprite = 0, placement = 0;
            unsigned money = 0;

            if (in & 0x80000000) {
                money = in & 0x7fffffff;
                if ((in & 0x7fffffff) > 999999) {
                    sprite = 121;
                } else if ((in & 0x7fffffff) > 99999) {
                    sprite = 120;
                } else if ((in & 0x7fffffff) > 9999) {
                    sprite = 41;
                } else if ((in & 0x7fffffff) > 999) {
                    sprite = 40;
                } else if ((in & 0x7fffffff) > 99) {
                    sprite = 39;
                } else if ((in & 0x7fffffff) > 9) {
                    sprite = 38;
                } else {
                    sprite = 37;
                }
            } else if (in) {
                sprite = Item(in)->active ? Item(in)->sprite[1] : Item(in)->sprite[0];
                placement = Item(in)->placement;

                Item(in)->flags &= ~IF_UPDATE;
            }
            merc_Envelope e = merc_Envelope_init_zero;

            e.which_body = merc_Envelope_hand_tag;
            e.body.hand.sprite = sprite;
            e.body.hand.placement = placement;
            e.body.hand.money = money;
            post(e);

            cpl->citem = in;
        }
    }

    /* current hitpoints, endurance and mana */
    void pools()
    {
        if (cpl->a_hp != from_milli(ch->a_hp)) {
            status.has_a_hp = true;
            status.a_hp = (unsigned short)(from_milli(ch->a_hp));
            status_used = true;

            cpl->a_hp = from_milli(ch->a_hp);
        }

        if (cpl->a_end != from_milli(ch->a_end)) {
            status.has_a_end = true;
            status.a_end = (unsigned short)(from_milli(ch->a_end));
            status_used = true;

            cpl->a_end = from_milli(ch->a_end);
        }

        if (cpl->a_mana != from_milli(ch->a_mana)) {
            status.has_a_mana = true;
            status.a_mana = (unsigned short)(from_milli(ch->a_mana));
            status_used = true;

            cpl->a_mana = from_milli(ch->a_mana);
        }
    }

    /* the way it faces */
    void direction()
    {
        if (cpl->dir != ch->dir) {
            status.has_dir = true;
            status.dir = (unsigned char)ch->dir;
            status_used = true;

            cpl->dir = ch->dir;
        }
    }

    /* experience and kindred */
    void points()
    {
        if (cpl->points != ch->points || cpl->points_tot != ch->points_tot || cpl->kindred != ch->kindred) {
            status.has_points = true;
            status.points = {(uint32_t)ch->points, (uint32_t)ch->points_tot, (uint32_t)ch->kindred};
            status_used = true;

            cpl->points = ch->points;
            cpl->points_tot = ch->points_tot;
            cpl->kindred = ch->kindred;
        }
    }

    /* gold, armour and weapon values */
    void gold_armor_weapon()
    {
        if (cpl->gold != ch->gold || cpl->armor != ch->armor || cpl->weapon != ch->weapon) {
            status.has_wealth = true;
            status.wealth = {(uint32_t)ch->gold, (uint32_t)ch->armor, (uint32_t)ch->weapon};
            status_used = true;

            cpl->gold = ch->gold;
            cpl->weapon = ch->weapon;
            cpl->armor = ch->armor;
        }
    }

    /* the server load, to a god, every 32 ticks */
    void load()
    {
        if (ch.is_god() && (globals()->ticker & 31) == 0) {
            status.has_load = true;
            status.load = (uint32_t)globals()->load;
            status_used = true;
        }
    }

    /* the window moves one step (the client's copy of the map moves with it) */
    void scroll(unsigned direction)
    {
        merc_Envelope e = merc_Envelope_init_zero;

        flush_tiles();
        e.which_body = merc_Envelope_scroll_tag;
        e.body.scroll.direction = direction;
        post(e);
    }

    /* the map scrolls with the character, and the new origin */
    void scroll_map()
    {
        if (cpl->x != ch->x || cpl->y != ch->y) {
            // the directions are those of the client's table: right, left, down, up, leftup, leftdown, rightup, rightdown
            if (cpl->x == ch->x - 1 && cpl->y == ch->y) {
                scroll(0);

                memmove(cmap, cmap + 1, sizeof(struct cmap) * (TILEX * TILEY - 1));
            } else if (cpl->x == ch->x + 1 && cpl->y == ch->y) {
                scroll(1);

                memmove(cmap + 1, cmap, sizeof(struct cmap) * (TILEX * TILEY - 1));
            } else if (cpl->x == ch->x && cpl->y == ch->y - 1) {
                scroll(2);

                memmove(cmap, cmap + TILEX, sizeof(struct cmap) * (TILEX * TILEY - TILEX));
            } else if (cpl->x == ch->x && cpl->y == ch->y + 1) {
                scroll(3);

                memmove(cmap + TILEX, cmap, sizeof(struct cmap) * (TILEX * TILEY - TILEX));
            } else if (cpl->x == ch->x + 1 && cpl->y == ch->y + 1) {
                scroll(4);

                memmove(cmap + TILEX + 1, cmap, sizeof(struct cmap) * (TILEX * TILEY - TILEX - 1));
            } else if (cpl->x == ch->x + 1 && cpl->y == ch->y - 1) {
                scroll(5);

                memmove(cmap, cmap + TILEX - 1, sizeof(struct cmap) * (TILEX * TILEY - TILEX + 1));
            } else if (cpl->x == ch->x - 1 && cpl->y == ch->y + 1) {
                scroll(6);

                memmove(cmap + TILEX - 1, cmap, sizeof(struct cmap) * (TILEX * TILEY - TILEX + 1));
            } else if (cpl->x == ch->x - 1 && cpl->y == ch->y - 1) {
                scroll(7);

                memmove(cmap, cmap + TILEX + 1, sizeof(struct cmap) * (TILEX * TILEY - TILEX - 1));
            }

            cpl->x = ch->x;
            cpl->y = ch->y;
            c.made.set(); /* the client's tiles have moved under the view */

            merc_Envelope e = merc_Envelope_init_zero;

            flush_tiles();
            e.which_body = merc_Envelope_origin_tag;
            e.body.origin = {(short)(ch->x - TMIDDLEX), (short)(ch->y - TMIDDLEY)};
            post(e);
        }
    }

    /* the tile's two light levels as TileLights has them */
    static unsigned level_of(const struct cmap &m)
    {
        return m.light | (unsigned)m.lamp << 4;
    }

    /* how bright the tiles are that got brighter or darker, as runs; those in between that have the same level anyway
       do not end one */
    void lights()
    {
        merc_Envelope e = merc_Envelope_init_zero;
        merc_TileLights &l = e.body.tile_lights;
        constexpr size_t runs_max = sizeof(l.run) / sizeof(l.run[0]) / 3;
        int told = 0;  /* the tiles before this one are dealt with */
        int first = 0; /* the run being made: from here up to told */

        e.which_body = merc_Envelope_tile_lights_tag;
        const auto end_run = [&] {
            if (l.run_count) {
                l.run[l.run_count - 2] = (uint32_t)(told - first);
            }
        };
        for (int n = (int)c.made._Find_first(); n < TILEX * TILEY; n = (int)c.made._Find_next((size_t)n)) {
            const unsigned level = level_of(smap[n]);

            if (level_of(cmap[n]) == level) {
                continue;
            }
            cmap[n].light = smap[n].light;
            cmap[n].lamp = smap[n].lamp;
            bool goes_on = l.run_count && l.run[l.run_count - 1] == level && n - told <= 8;
            for (int between = told; goes_on && between < n; between++) {
                goes_on = level_of(smap[between]) == level;
            }
            if (!goes_on) {
                end_run();
                int skip = n - told;
                if (l.run_count == runs_max * 3) {
                    post(e);
                    l.run_count = 0;
                    skip = n;
                }
                l.run[l.run_count++] = (uint32_t)skip;
                l.run[l.run_count++] = 0;
                l.run[l.run_count++] = level;
                first = n;
            }
            told = n + 1;
        }
        end_run();
        if (l.run_count) {
            post(e);
        }
    }

    /* every other tile that differs from what the client has */
    void changed_tiles()
    {
        for (size_t n = c.made._Find_first(); n < c.made.size(); n = c.made._Find_next(n)) {
            if (memcmp(&cmap[n], &smap[n], sizeof(struct cmap)) != 0) {
                changed_tile((int)n);
            }
        }
        c.made.reset();
    }

    void changed_tile(int n)
    {
        merc_Tile t = merc_Tile_init_zero;
        bool any = false;

        if (cmap[n].ba_sprite != smap[n].ba_sprite) {
            t.has_ba_sprite = any = true;
            t.ba_sprite = (unsigned short)smap[n].ba_sprite;
        }
        if (cmap[n].flags != smap[n].flags) {
            t.has_flags = any = true;
            t.flags = smap[n].flags;
        }
        if (cmap[n].injured != smap[n].injured) {
            t.has_injured = any = true;
            t.injured = smap[n].injured;
        }
        if (cmap[n].tomb != smap[n].tomb) {
            t.has_tomb = any = true;
            t.tomb = smap[n].tomb;
        }
        if (cmap[n].death != smap[n].death) {
            t.has_death = any = true;
            t.death = smap[n].death;
        }
        if (cmap[n].spell != smap[n].spell) {
            t.has_spell = any = true;
            t.spell = smap[n].spell;
        }
        if (cmap[n].zone != smap[n].zone) {
            t.has_zone = any = true;
            t.zone = smap[n].zone;
        }
        if (cmap[n].it_sprite != smap[n].it_sprite) {
            t.has_it_sprite = any = true;
            t.it_sprite = (unsigned short)smap[n].it_sprite;
        }
        if (cmap[n].it_status != smap[n].it_status &&
            it_base_status(cmap[n].it_status) != it_base_status(smap[n].it_status)) {
            t.has_it_status = any = true;
            t.it_status = (unsigned char)smap[n].it_status;
        }
        if (cmap[n].ch_sprite != smap[n].ch_sprite ||
            (cmap[n].ch_status != smap[n].ch_status &&
             ch_base_status(cmap[n].ch_status) != ch_base_status(smap[n].ch_status)) ||
            cmap[n].ch_status2 != smap[n].ch_status2) {
            t.has_character = any = true;
            t.character = {(unsigned short)smap[n].ch_sprite, (unsigned char)smap[n].ch_status,
                           (unsigned char)smap[n].ch_status2};
        }
        if (cmap[n].ch_speed != smap[n].ch_speed || cmap[n].ch_nr != smap[n].ch_nr || cmap[n].ch_id != smap[n].ch_id) {
            t.has_who = any = true;
            t.who = {(unsigned short)smap[n].ch_nr, (unsigned short)smap[n].ch_id, (unsigned char)smap[n].ch_speed};
        }
        if (cmap[n].ch_proz != smap[n].ch_proz) {
            t.has_ch_proz = any = true;
            t.ch_proz = (unsigned char)smap[n].ch_proz;
        }
        if (cmap[n].ch_mark != smap[n].ch_mark) {
            t.has_ch_mark = any = true;
            t.ch_mark = (merc_QuestMark)smap[n].ch_mark;
        }
        if (cmap[n].it_alpha != smap[n].it_alpha) {
            t.has_it_alpha = any = true;
            t.it_alpha = smap[n].it_alpha;
        }
        if (cmap[n].it_tint != smap[n].it_tint) {
            t.has_it_tint = any = true;
            t.it_tint = smap[n].it_tint;
        }
        if (cmap[n].it_x != smap[n].it_x) {
            t.has_item_x = any = true;
            t.item_x = smap[n].it_x;
        }
        if (cmap[n].it_y != smap[n].it_y) {
            t.has_item_y = any = true;
            t.item_y = smap[n].it_y;
        }
        if (cmap[n].fg_sprite != smap[n].fg_sprite) {
            t.has_fg_sprite = any = true;
            t.fg_sprite = smap[n].fg_sprite;
        }
        if (cmap[n].decor != smap[n].decor || cmap[n].decor_x != smap[n].decor_x ||
            cmap[n].decor_y != smap[n].decor_y) {
            t.has_decor = any = true;
            t.decor = {smap[n].decor, smap[n].decor_x, smap[n].decor_y};
        }
        if (cmap[n].ch_alpha != smap[n].ch_alpha) {
            t.has_ch_alpha = any = true;
            t.ch_alpha = smap[n].ch_alpha;
        }
        if (cmap[n].ch_tint != smap[n].ch_tint) {
            t.has_ch_tint = any = true;
            t.ch_tint = smap[n].ch_tint;
        }
        if (cmap[n].ch_noshadow != smap[n].ch_noshadow) {
            t.has_ch_noshadow = any = true;
            t.ch_noshadow = smap[n].ch_noshadow != 0;
        }

        /* an animation went on by itself: nothing to tell */
        if (any) {
            t.index = (uint32_t)n;
            add_tile(t);
        }
        cmap[n] = smap[n];
    }

    /* what it is doing: attack target, walk target, misc action */
    void target()
    {
        if (ch->attack_cn != cpl->attack_cn || ch->goto_x != cpl->goto_x || ch->goto_y != cpl->goto_y ||
            ch->misc_action != cpl->misc_action || ch->misc_target1 != cpl->misc_target1 ||
            ch->misc_target2 != cpl->misc_target2) {
            /* cpl keeps the 16-bit values sent (as the old chained casts did) */
            cpl->attack_cn = (unsigned short)ch->attack_cn;
            cpl->goto_x = (unsigned short)ch->goto_x;
            cpl->goto_y = (unsigned short)ch->goto_y;
            cpl->misc_action = (unsigned short)ch->misc_action;
            cpl->misc_target1 = (unsigned short)ch->misc_target1;
            cpl->misc_target2 = (unsigned short)ch->misc_target2;
            status.has_target = true;
            status.target = {(unsigned short)cpl->attack_cn,    (unsigned short)cpl->goto_x,
                             (unsigned short)cpl->goto_y,       (unsigned short)cpl->misc_action,
                             (unsigned short)cpl->misc_target1, (unsigned short)cpl->misc_target2};
            status_used = true;
        }
    }
};
} // namespace

// check for any changed values in player data and send them to the client
void ViewSync::send_changes(Connection &c)
{
    Delta d(c);

    if (d.ch.has(CF_UPDATE) || (c.usnr & 15) == (globals()->ticker & 15)) {
        d.name_and_mode();
        d.attributes_and_skills();
        d.inventory();
        d.worn_items();
        d.spells();
        d.hand();
    }
    d.pools();
    d.direction();
    d.points();
    d.gold_armor_weapon();
    d.load();
    d.zones();
    d.wind();
    d.scroll_map();
    d.lights();
    d.changed_tiles();
    d.target();
    d.flush_all();
    sync_quests(c);
}

/* a brightness (0 dark .. 64+ bright) as the level the client draws with: 0 brightest .. 15 darkest */
static int light_level(int light)
{
    static const int above[] = {64, 52, 40, 32, 28, 24, 20, 16, 14, 12, 10, 8, 6, 4, 2};

    for (int level = 0; level < 15; level++) {
        if (light > above[level]) {
            return level;
        }
    }
    return 15;
}

/* a graphics counter of the tile's map flags: the bits under the mask, as a number */
static unsigned gfx_field(unsigned long long flags, unsigned long long mask)
{
    return (unsigned)((flags & mask) >> std::countr_zero(mask));
}

/* whether somebody can stand north, south, east or west of tile m, from where alone it can be used */
static bool beside_free(int m)
{
    for (const int to : {m - 1, m + 1, m - MAPX, m + MAPX}) {
        if (to >= 0 && to < MAPX * MAPY && !Tile(to).has(MF_MOVEBLOCK)) {
            return true;
        }
    }
    return false;
}

/* What he does, as the client pictures it: to take something and to put it down he bends to the ground, but at a table
   he reaches out as he does to use something. */
static int action_shown(Character c)
{
    const int action = c->status2;
    int x, y;

    if ((action == ACT_PICKUP || action == ACT_DROP) && motion_at(c->status) == misc_motion(c->dir) &&
        c.tile_in_front(x, y) && Tile::at(x, y).has(MF_SURFACE)) {
        return ACT_USE;
    }
    return action;
}

static void inline empty_field(struct cmap *smap, int n)
{
    smap[n].ba_sprite = SPR_EMPTY;
    smap[n].flags = 0;
    smap[n].injured = smap[n].tomb = smap[n].death = 0;
    smap[n].spell = 0;
    smap[n].zone = 0;
    smap[n].light = 0;
    smap[n].lamp = 15;

    smap[n].ch_sprite = 0;
    smap[n].ch_status = 0;
    smap[n].ch_status2 = 0;
    smap[n].ch_speed = 0;
    smap[n].ch_nr = 0;
    smap[n].ch_id = 0;
    smap[n].ch_proz = 0;
    smap[n].ch_alpha = 0;
    smap[n].ch_tint = 0;
    smap[n].ch_noshadow = 0;
    smap[n].ch_mark = 0;

    smap[n].it_sprite = 0;
    smap[n].it_status = 0;
    smap[n].it_alpha = 0;
    smap[n].it_tint = 0;
    smap[n].it_x = smap[n].it_y = 0;

    smap[n].fg_sprite = 0;
    smap[n].decor = 0;
    smap[n].decor_x = smap[n].decor_y = 0;
}

/* the map area a view covers: the tiles around the character, less a margin
   at each edge (rows at the top and bottom, columns at the left and right) */
struct ViewArea {
    int top_cut, bottom_cut, left_cut, right_cut;
    /* the tiles around c's character into c.smap */
    void update(Connection &c) const;
};

/* the complete view: all of the grid, the margin around the window too (VIEW_MARGIN: it must be there already when
   the window scrolls onto it; the original cut 3 rows at the top, 1 at the bottom and 2 columns at each side) */
constexpr ViewArea full_view{.top_cut = 0, .bottom_cut = 0, .left_cut = 0, .right_cut = 0};

/* under heavy load: three rows fewer at the top, three columns fewer at the right (the margin there, not the window) */
constexpr ViewArea speed_saving_view{.top_cut = 3, .bottom_cut = 0, .left_cut = 0, .right_cut = 3};

void ViewArea::update(Connection &c) const
{
    const int top = top_cut, bottom = bottom_cut, left = left_cut, right = right_cut;
    int cn, co, light, tmp, visible, infra = 0;
    int x, y, n, m;
    int ys, ye, xs, xe;
    unsigned char do_all = 0;
    struct cmap *smap;

    cn = c.usnr;
    Character ch(cn);
    smap = c.smap;

    ys = ch->y - (TILEY / 2) + top;
    ye = ch->y + (TILEY / 2) - bottom;
    xs = ch->x - (TILEX / 2) + left;
    xe = ch->x + (TILEX / 2) - right;

    // trigger recomputation of visibility map
    game().visibility.can_see(ch, ch->x, ch->y, ch->x + 1, ch->y + 1, game().visibility.sight_range() + 1);
    const Visibility::View &view = game().visibility.view(ch);

    // check if visibility changed
    if (c.vx != view.x || c.vy != view.y || memcmp(c.visi, view.vis, Visibility::SIZE * Visibility::SIZE)) {
        memcpy(c.visi, view.vis, Visibility::SIZE * Visibility::SIZE);
        c.vx = view.x;
        c.vy = view.y;
        do_all = 1;
    }

    /* what he sees of the whole window: his sight map reaches 16 tiles, the window 32, so a wider one (the same
       rings, for players only, used for nothing else) is filled when anything he sees changed (reset_go forgets it
       when a door far off opens) */
    if (do_all || c.wide.x != ch->x || c.wide.y != ch->y) {
        game().visibility.fill_wide(c.wide, ch->x, ch->y);
        do_all = 1;
    }

    /* every tile looks different by another daylight, or with eyes that make more or less of it (light_seen) */
    const int seen_by = globals()->dlight << 10 | ch->skill[SK_PERCEPT][ST_TOTAL] << 1 | (ch.has(CF_INFRARED) ? 1 : 0);

    if (c.seen_by != seen_by) {
        c.seen_by = seen_by;
        do_all = 1;
    }

    if (do_all) {
        c.made.set();
    }

    for (n = top * TILEX + left, m = XY2M(xs, ys), y = ys; y < ye;
         y++, m += MAPX - TILEX + left + right, n += left + right) {
        for (x = xs; x < xe; x++, n++, m++) {
            // above the map's first row or below its last there is nothing to compare
            // with (the old code read past the map there; left and right of it, m is
            // a tile of the next or previous row, and the legacy compare stays)
            if (m < 0 || m >= MAPX * MAPY) {
                empty_field(smap, n);
                continue;
            }
            if (do_all || Tile(m)->it || Tile(m)->ch ||
                memcmp(&c.xmap[n], &Tile(m).rec(), sizeof(struct map))) // any change on map data?
            {
                memcpy(&c.xmap[n], &Tile(m).rec(), sizeof(struct map)); // remember changed values
            } else {
                continue;
            }

            c.made.set((size_t)n);

            // field outside of map? then display empty one.
            if (x < 0 || y < 0 || x >= MAPX || y >= MAPY) {
                empty_field(smap, n);
                continue;
            }

            // calculate light
            tmp = Tile(m).daylight();

            light = max(Tile(m)->light, tmp);
            light = ch.light_seen(light);
            if (light <= 5 && ch.has(CF_INFRARED)) {
                infra = 1;
            } else {
                infra = 0;
            }

            // everybody sees himself
            if (light == 0 && Tile(m)->ch == (unsigned int)cn) {
                light = 1;
            }

            // no light, nothing visible
            if (light == 0) {
                empty_field(smap, n);
                continue;
            }

            // --- Begin of Flags -----
            smap[n].flags = 0;
            smap[n].injured = smap[n].tomb = smap[n].death = 0;
            smap[n].spell = 0;

            if (Tile(m)->flags & (MF_GFX_INJURED | MF_GFX_INJURED1 | MF_GFX_INJURED2 | MF_GFX_DEATH | MF_GFX_TOMB |
                                  MF_GFX_SPELL | MF_UWATER)) {
                /* how hurt the ground is: the three bits 1, 3, 5, 7 mean the levels 1..4 (the others show nothing) */
                const unsigned hurt = (Tile(m)->flags & MF_GFX_INJURED ? 1u : 0u) |
                                      (Tile(m)->flags & MF_GFX_INJURED1 ? 2u : 0u) |
                                      (Tile(m)->flags & MF_GFX_INJURED2 ? 4u : 0u);

                smap[n].injured = hurt & 1 ? (unsigned char)(hurt / 2 + 1) : 0;
                smap[n].death = (unsigned char)gfx_field(Tile(m)->flags, MF_GFX_DEATH);
                smap[n].tomb = (unsigned char)gfx_field(Tile(m)->flags, MF_GFX_TOMB);
                smap[n].spell = (unsigned char)gfx_field(Tile(m)->flags, MF_GFX_SPELL);

                if (Tile(m)->flags & MF_UWATER) {
                    smap[n].flags |= UWATER;
                }
            }

            if (Tile(m)->flags & MF_INDOORS) {
                smap[n].flags |= ROOFED;
            }

            if (infra) {
                smap[n].flags |= INFRARED;
            }

            smap[n].zone = Tile(m)->zone;

            visible = c.wide.sees(x, y);
            /* what the character cannot see is not sent, except the ground outdoors (roads, grass: the world
               seen from a distance); the floor of rooms, walls, scenery, items and people appear when he sees them */
            const bool secret = !visible;

            if (!visible) {
                smap[n].flags |= INVIS;
            }

            // --- End of Flags ----- - more flags set in character part further down

            // --- Begin of Light -----
            smap[n].light = (unsigned char)light_level(light);
            /* what the tile's own light (a lamp, a spell) makes of it, without the day: the client keeps
               a lit tile out of a cloud's shade */
            smap[n].lamp = (unsigned char)light_level(ch.light_seen(Tile(m)->light));
            // --- End of Flags -----

            // --- Begin of ba_sprite  -----
            smap[n].ba_sprite = secret ? SPR_EMPTY : Tile(m)->sprite;
            // --- End of ba_sprite -----

            // --- Begin of Character ----- - also sets flags
            if (visible && (co = Tile(m)->ch) != 0 && (tmp = ch.sees(Character(co))) != 0) {
                if (!Character(co)->sprite_override) {
                    smap[n].ch_sprite = Character(co)->sprite;
                } else {
                    smap[n].ch_sprite = Character(co)->sprite_override;
                }
                smap[n].ch_status = Character(co)->status;
                smap[n].ch_status2 = action_shown(Character(co));
                smap[n].ch_speed = Character(co)->speed;
                smap[n].ch_nr = co;
                smap[n].ch_id = (unsigned short)Character(co).identity();
                smap[n].ch_alpha = Character(co)->alpha;
                smap[n].ch_tint = Character(co)->tint;
                smap[n].ch_noshadow = Character(co).has(CF_NOSHADOW) ? 1 : 0;
                smap[n].ch_mark = (unsigned char)quest_mark(ch, Character(co));
                if (tmp <= 75 && Character(co)->hp[ST_TOTAL] > 0) {
                    smap[n].ch_proz = ((Character(co)->a_hp + 5) / 10) / Character(co)->hp[ST_TOTAL];
                } else {
                    smap[n].ch_proz = 0;
                }
                smap[n].flags |= ISCHAR;
                if (Character(co)->stunned) {
                    smap[n].flags |= STUNNED;
                }
                if (Character(co).has(CF_STONED)) {
                    smap[n].flags |= STUNNED | STONED;
                }
            } else {
                smap[n].ch_sprite = 0;
                smap[n].ch_status = 0;
                smap[n].ch_status2 = 0;
                smap[n].ch_speed = 0;
                smap[n].ch_nr = 0;
                smap[n].ch_id = 0;
                smap[n].ch_proz = 0;
                smap[n].ch_alpha = 0;
                smap[n].ch_tint = 0;
                smap[n].ch_noshadow = 0;
                smap[n].ch_mark = 0;
            }
            // --- End of Character -----

            // --- Begin of scenery -----
            smap[n].fg_sprite = visible ? Tile(m)->fsprite : 0;
            smap[n].decor = visible ? Tile(m)->decor : 0;
            smap[n].decor_x = smap[n].decor ? Tile(m)->decor_x : 0;
            smap[n].decor_y = smap[n].decor ? Tile(m)->decor_y : 0;
            const bool wall = smap[n].fg_sprite != 0 && Tile(m).has(MF_SIGHTBLOCK);
            if (wall) {
                smap[n].flags |= ISWALL;
            }
            if (visible && Tile(m).has(MF_SURFACE)) {
                smap[n].flags |= ISSURFACE;
                if (!beside_free(m)) {
                    smap[n].flags |= ISNOREACH;
                }
            }
            // --- End of scenery -----

            // --- Begin of Item ----- (a hidden one inside a wall stays hidden from everybody)
            if (visible && (co = Tile(m)->it) != 0 && !(wall && (Item(co)->flags & IF_HIDDEN)) &&
                (!(Item(co)->flags & (IF_TAKE | IF_HIDDEN)) || ch.sees(Item(co)))) {
                if (Item(co)->active) {
                    smap[n].it_sprite = Item(co)->sprite[1];
                    smap[n].it_status = Item(co)->status[1];
                } else {
                    smap[n].it_sprite = Item(co)->sprite[0];
                    smap[n].it_status = Item(co)->status[0];
                }
                if (Item(co)->light[Item(co)->active ? 1 : 0] > 0) {
                    smap[n].flags |= WARM;
                }
                if ((Item(co)->flags & IF_LOOK) || (Item(co)->flags & IF_LOOKSPECIAL)) {
                    smap[n].flags |= ISITEM;
                }
                if (!(Item(co)->flags & IF_TAKE) && Item(co)->flags & (IF_USE | IF_USESPECIAL)) {
                    smap[n].flags |= ISUSABLE;
                }
            } else {
                smap[n].it_sprite = 0;
                smap[n].it_status = 0;
            }
            smap[n].it_alpha = 0;
            smap[n].it_tint = 0;
            smap[n].it_x = visible ? Tile(m)->item_x : 0;
            smap[n].it_y = visible ? Tile(m)->item_y : 0;
            if (smap[n].it_sprite != 0 && (co = Tile(m)->it) != 0) {
                smap[n].it_alpha = Item(co)->alpha;
                smap[n].it_tint = Item(co)->tint;
            }
            // --- Begin of Item -----
        }
    }
    c.vx = view.x;
    c.vy = view.y;
}

void ViewSync::clear_all(void)
{
    int n;

    for (n = 1; n < MAXPLAYER; n++) {
        bzero(game().net.connection(n).smap, sizeof(game().net.connection(n).smap));
        game().net.connection(n).vx = 0; // force do_all in update()
    }
}

void ViewSync::update(Connection &c)
{
    if (globals()->load_avg > 8000 && speed_mode_ == 0 && (globals()->flags & GF_SPEEDY)) {
        speed_mode_ = 1;
        clear_all();
        game().announcer.announce(Character(), Character(), "Entered speed savings mode. Display will be imperfect.\n");
    }
    if ((!(globals()->flags & GF_SPEEDY) || globals()->load_avg < 6500) && speed_mode_ != 0) {
        speed_mode_ = 0;
        game().announcer.announce(Character(), Character(), "Left speed savings mode.\n");
    }

    if (speed_mode_ == 0) {
        full_view.update(c);
    } else {
        speed_saving_view.update(c);
    }
}
