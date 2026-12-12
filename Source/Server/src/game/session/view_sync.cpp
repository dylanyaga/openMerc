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
#include "core/server.h"
#include "net/connection.h"
#include "game/session/view_sync.h"
#include "Common/envelope.h"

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

/* the helpers below compared and copied 4 bytes at a time through cast
   pointers, misaligned where a and b were (undefined behaviour, though
   x86 doesn't mind); the library calls do the same work, aligned or not */
static inline unsigned int _mcmp(const unsigned char *a, const unsigned char *b, unsigned int len)
{
    return memcmp(a, b, len) != 0;
}

// some magic to avoid a lot of casts
static inline unsigned int mcmp(const void *a, const void *b, unsigned int len)
{
    return _mcmp((const unsigned char *)a, (const unsigned char *)b, len);
}

static inline void *_fdiff(unsigned char *a, unsigned char *b, unsigned int len)
{
    for (unsigned int n = 0; n < len; n++) {
        if (a[n] != b[n]) {
            return a + n;
        }
    }
    return 0;
}

// some magic to avoid a lot of casts
static inline void *fdiff(void *a, void *b, unsigned int len)
{
    return _fdiff((unsigned char *)a, (unsigned char *)b, len);
}

static inline unsigned int _mcpy(unsigned char *a, const unsigned char *b, unsigned int len)
{
    memcpy(a, b, len);
    return 0;
}

// some magic to avoid a lot of casts
static inline unsigned int mcpy(void *a, const void *b, unsigned int len)
{
    return _mcpy((unsigned char *)a, (const unsigned char *)b, len);
}

template <class Sender>
static void change_stat(Sender &c, unsigned char *a, unsigned char *b, unsigned char code, unsigned char n)
{
    unsigned char buf[16] = {};

    //if (a[0]!=b[0] || a[1]!=b[1] || a[2]!=b[2] || a[3]!=b[3] || a[4]!=b[4] || a[5]!=b[5]) {
    if (memcmp(a, b, 6)) {
        buf[0] = code;
        buf[1] = n;

        buf[2] = b[0];
        buf[3] = b[1];
        buf[4] = b[2];
        buf[5] = b[3];
        buf[6] = b[4];
        buf[7] = b[5];

        c.send(buf, 8);
        mcpy(a, b, 6);
    }
}

template <class Sender> static void change_power(Sender &c, unsigned short *a, const void *bp, unsigned char code)
{
    unsigned char buf[16] = {};
    unsigned short b[6];

    memcpy(b, bp, sizeof(b)); // bp points into the packed struct character

    if (mcmp(a, b, 12)) {
        buf[0] = code;
        put_u16(buf + 1, b[0]);
        put_u16(buf + 3, b[1]);
        put_u16(buf + 5, b[2]);
        put_u16(buf + 7, b[3]);
        put_u16(buf + 9, b[4]);
        put_u16(buf + 11, b[5]);

        c.send(buf, 13);
        mcpy(a, b, 12);
    }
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
        return 160; // turn right to down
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

/* a light packet: the light of a run of tiles from n, two 4-bit values a
   byte after the first (SV_SETMAP3..6); the view picks the size that sends
   the most changed tiles per byte */
struct LightRun {
    /* how many tiles one packet covers */
    int tiles;
    unsigned char packet;
    int bytes;
    /* how worth it this size is at n: changed tiles per byte, times 50 */
    int score(int n, const struct cmap *cmap, const struct cmap *smap) const;
    /* sends it and marks those tiles' light as sent */
    void send(int n, Connection &to, struct cmap *cmap, const struct cmap *smap) const;
};

int LightRun::score(int n, const struct cmap *cmap, const struct cmap *smap) const
{
    int m, l = 0;

    for (m = n; m < n + tiles && m < TILEX * TILEY; m++) {
        if (cmap[m].light != smap[m].light) {
            l++;
        }
    }
    return 50 * l / bytes;
}

void LightRun::send(int n, Connection &to, struct cmap *cmap, const struct cmap *smap) const
{
    char buf[16] = {}, p;
    int m;

    buf[0] = packet;
    put_u16(buf + 1, (unsigned short)(n | ((unsigned short)(smap[n].light) << 12)));
    cmap[n].light = smap[n].light;

    for (m = n + 2, p = 3; m < min(n + tiles + 1, TILEX * TILEY); m += 2, p++) {
        put_u8(buf + p, smap[m].light | (smap[m - 1].light << 4));
        cmap[m].light = smap[m].light;
        cmap[m - 1].light = smap[m - 1].light;
    }
    to_client(to, (unsigned char *)buf, bytes);
}

/* the sizes, tried in this order (on a tie the later one wins) */
constexpr LightRun light_run1{1, SV_SETMAP4, 3};
constexpr LightRun light_run3{3, SV_SETMAP5, 4};
constexpr LightRun light_run7{7, SV_SETMAP6, 6};
constexpr LightRun light_run27{27, SV_SETMAP3, 16};
const LightRun *const light_runs[] = {&light_run1, &light_run3, &light_run7, &light_run27};

namespace {

/* the sprite of a builder's terrain marker (the item slot holds a map flag) */
int marker_sprite(int flag)
{
    switch (flag) {
    case MF_MOVEBLOCK:
        return 47;
    case MF_SIGHTBLOCK:
        return 83;
    case MF_INDOORS:
        return 48;
    case MF_UWATER:
        return 50;
    case MF_NOMONST:
        return 51;
    case MF_BANK:
        return 52;
    case MF_TAVERN:
        return 53;
    case MF_NOMAGIC:
        return 54;
    case MF_DEATHTRAP:
        return 74;
    case MF_ARENA:
        return 78;
    case MF_NOEXPIRE:
        return 81;
    case MF_NOLAG:
        return 49;
    default:
        return 0;
    }
}

/* what one call of send_changes sends to one client; the packet buffer is shared by
   all its parts (bytes a packet doesn't set stay what the one before left: the
   client's packets must stay byte for byte as they were) */
struct Delta {
    Connection &c;
    Character ch;
    struct cplayer *cpl;
    struct cmap *cmap;
    struct cmap *smap;
    unsigned char buf[256] = {};

    explicit Delta(Connection &conn) : c(conn), ch(conn.usnr), cpl(&conn.cpl), cmap(conn.cmap), smap(conn.smap)
    {}

    /* ---- the character's changes for a player on the framed login: the packet each
       change makes below is turned into the message that carries it, several
       changes of a kind to a message ---- */
    char name_part[40] = {};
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
        v.value_count = 6;
        for (int k = 0; k < 6; k++) {
            v.value[k] = values[k];
        }
    }
    void add_slot(merc_Slots_Kind kind, int index, int sprite, int extra)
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
        v.extra = extra;
    }
    merc_Envelope tiles_env = merc_Envelope_init_zero;

    void flush_tiles()
    {
        if (tiles_env.body.tiles.tile_count) {
            post(tiles_env);
        }
        tiles_env = merc_Envelope_init_zero;
    }
    /* a tile of the window: put into the batch; a message that would not fit goes first */
    merc_Tile &next_tile(int index)
    {
        merc_Tiles &t = tiles_env.body.tiles;

        tiles_env.which_body = merc_Envelope_tiles_tag;
        if (t.tile_count >= 12) {
            flush_tiles();
            tiles_env.which_body = merc_Envelope_tiles_tag;
        }
        merc_Tile &tile = tiles_env.body.tiles.tile[tiles_env.body.tiles.tile_count++];
        tile = merc_Tile_init_zero;
        tile.index = index;
        return tile;
    }
    /* the tile just filled is complete: when the batch does not fit a message, it goes without it */
    void tile_done()
    {
        unsigned char frame[ENVELOPE_HEADER + ENVELOPE_MAX];
        merc_Tiles &t = tiles_env.body.tiles;

        if (!envelope_encode(tiles_env, SV_PROTO, frame, sizeof(frame)) && t.tile_count > 1) {
            merc_Tile last = t.tile[t.tile_count - 1];

            t.tile_count--;
            flush_tiles();
            tiles_env.which_body = merc_Envelope_tiles_tag;
            tiles_env.body.tiles.tile[0] = last;
            tiles_env.body.tiles.tile_count = 1;
        }
    }
    /* the packet of tile n (flags in buf[1], its fields from `at`) as a Tile */
    void tile_from_packet(int n, const unsigned char *b, int at)
    {
        merc_Tile &t = next_tile(n);
        int q = at;

        if (b[1] & 1) {
            t.has_ba_sprite = true;
            t.ba_sprite = get_u16(b + q);
            q += 2;
        }
        if (b[1] & 2) {
            t.has_flags = true;
            t.flags = get_u32(b + q);
            q += 4;
        }
        if (b[1] & 4) {
            t.has_flags2 = true;
            t.flags2 = get_u32(b + q);
            q += 4;
        }
        if (b[1] & 8) {
            t.has_it_sprite = true;
            t.it_sprite = get_u16(b + q);
            q += 2;
        }
        if (b[1] & 16) {
            t.has_it_status = true;
            t.it_status = b[q];
            q += 1;
        }
        if (b[1] & 32) {
            t.has_character = true;
            t.character = {get_u16(b + q), b[q + 2], b[q + 3]};
            q += 4;
        }
        if (b[1] & 64) {
            t.has_who = true;
            t.who = {get_u16(b + q), get_u16(b + q + 2), b[q + 4]};
            q += 5;
        }
        if (b[1] & 128) {
            t.has_ch_proz = true;
            t.ch_proz = b[q];
        }
        tile_done();
    }
    void tile_light(int n, int light)
    {
        merc_Tile &t = next_tile(n);

        t.has_light = true;
        t.light = light;
        tile_done();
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

    /* the packet of a character change, as a packet or as its message */
    void send(unsigned char *p, int len)
    {
        if (!c.proto) {
            to_client(c, p, len);
            return;
        }
        merc_Status &st = status;
        unsigned v[6];

        switch (p[0]) {
        case SV_SCROLL_RIGHT:
        case SV_SCROLL_LEFT:
        case SV_SCROLL_DOWN:
        case SV_SCROLL_UP:
        case SV_SCROLL_LEFTUP:
        case SV_SCROLL_LEFTDOWN:
        case SV_SCROLL_RIGHTUP:
        case SV_SCROLL_RIGHTDOWN: {
            static const unsigned char order[] = {SV_SCROLL_RIGHT,   SV_SCROLL_LEFT,     SV_SCROLL_DOWN,
                                                  SV_SCROLL_UP,      SV_SCROLL_LEFTUP,   SV_SCROLL_LEFTDOWN,
                                                  SV_SCROLL_RIGHTUP, SV_SCROLL_RIGHTDOWN};
            merc_Envelope e = merc_Envelope_init_zero;

            flush_tiles();
            e.which_body = merc_Envelope_scroll_tag;
            for (unsigned k = 0; k < sizeof(order); k++) {
                if (order[k] == p[0]) {
                    e.body.scroll.direction = k;
                }
            }
            post(e);
            break;
        }
        case SV_SETORIGIN: {
            merc_Envelope e = merc_Envelope_init_zero;

            flush_tiles();
            e.which_body = merc_Envelope_origin_tag;
            e.body.origin = {get_s16(p + 1), get_s16(p + 3)};
            post(e);
            break;
        }
        case SV_SETCHAR_NAME1:
            memcpy(name_part, p + 1, 15);
            break;
        case SV_SETCHAR_NAME2:
            memcpy(name_part + 15, p + 1, 15);
            break;
        case SV_SETCHAR_NAME3: {
            merc_Envelope e = merc_Envelope_init_zero;

            memcpy(name_part + 30, p + 1, 10);
            e.which_body = merc_Envelope_char_name_tag;
            memcpy(e.body.char_name.name, name_part, strnlen(name_part, 40));
            e.body.char_name.race = get_u32(p + 11);
            post(e);
            break;
        }
        case SV_SETCHAR_MODE: {
            merc_Envelope e = merc_Envelope_init_zero;

            e.which_body = merc_Envelope_char_mode_tag;
            e.body.char_mode.mode = p[1];
            post(e);
            break;
        }
        case SV_SETCHAR_ATTRIB:
        case SV_SETCHAR_SKILL:
            for (int k = 0; k < 6; k++) {
                v[k] = p[2 + k];
            }
            add_stat(p[0] == SV_SETCHAR_ATTRIB ? merc_Stats_Kind_ATTRIBUTE : merc_Stats_Kind_SKILL, p[1], v);
            break;
        case SV_SETCHAR_HP:
        case SV_SETCHAR_ENDUR:
        case SV_SETCHAR_MANA:
            for (int k = 0; k < 6; k++) {
                v[k] = get_u16(p + 1 + k * 2);
            }
            add_stat(p[0] == SV_SETCHAR_HP      ? merc_Stats_Kind_HP
                     : p[0] == SV_SETCHAR_ENDUR ? merc_Stats_Kind_ENDURANCE
                                                : merc_Stats_Kind_MANA,
                     0, v);
            break;
        case SV_SETCHAR_ITEM:
            add_slot(merc_Slots_Kind_BACKPACK, get_u32(p + 1), get_s16(p + 5), get_s16(p + 7));
            break;
        case SV_SETCHAR_WORN:
            add_slot(merc_Slots_Kind_WORN, get_u32(p + 1), get_s16(p + 5), get_s16(p + 7));
            break;
        case SV_SETCHAR_SPELL:
            add_slot(merc_Slots_Kind_SPELL, get_u32(p + 1), get_s16(p + 5), get_s16(p + 7));
            break;
        case SV_SETCHAR_OBJ: {
            merc_Envelope e = merc_Envelope_init_zero;

            e.which_body = merc_Envelope_hand_tag;
            e.body.hand.sprite = get_s16(p + 1);
            e.body.hand.extra = get_s16(p + 3);
            post(e);
            break;
        }
        case SV_SETCHAR_AHP:
            st.has_a_hp = true;
            st.a_hp = get_u16(p + 1);
            status_used = true;
            break;
        case SV_SETCHAR_AEND:
            st.has_a_end = true;
            st.a_end = get_u16(p + 1);
            status_used = true;
            break;
        case SV_SETCHAR_AMANA:
            st.has_a_mana = true;
            st.a_mana = get_u16(p + 1);
            status_used = true;
            break;
        case SV_SETCHAR_DIR:
            st.has_dir = true;
            st.dir = p[1];
            status_used = true;
            break;
        case SV_SETCHAR_PTS:
            st.has_points = true;
            st.points = {get_u32(p + 1), get_u32(p + 5), get_u32(p + 9)};
            status_used = true;
            break;
        case SV_SETCHAR_GOLD:
            st.has_wealth = true;
            st.wealth = {get_u32(p + 1), get_u32(p + 5), get_u32(p + 9)};
            status_used = true;
            break;
        case SV_LOAD:
            st.has_load = true;
            st.load = get_u32(p + 1);
            status_used = true;
            break;
        case SV_SETTARGET:
            st.has_target = true;
            st.target = {get_u16(p + 1), get_u16(p + 3), get_u16(p + 5),
                         get_u16(p + 7), get_u16(p + 9), get_u16(p + 11)};
            status_used = true;
            break;
        default:
            to_client(c, p, len);
            break;
        }
    }

    /* the name and the mode, when they changed */
    void name_and_mode()
    {
        if (strcmp(cpl->name, ch->name)) {
            buf[0] = SV_SETCHAR_NAME1;
            mcpy(buf + 1, ch->name, 15);
            send(buf, 16);
            buf[0] = SV_SETCHAR_NAME2;
            mcpy(buf + 1, ch->name + 15, 15);
            send(buf, 16);
            buf[0] = SV_SETCHAR_NAME3;
            mcpy(buf + 1, ch->name + 30, 10);
            put_u32(buf + 11, ch->temp);
            send(buf, 16);
            mcpy(cpl->name, ch->name, 40);
        }
        if (cpl->mode != ch->mode) {
            buf[0] = SV_SETCHAR_MODE;
            buf[1] = ch->mode;
            send(buf, 2);

            cpl->mode = ch->mode;
        }
    }

    /* attributes, hitpoints, endurance, mana and skills */
    void attributes_and_skills()
    {
        int n;
        for (n = 0; n < MAXATTRIB; n++) {
            change_stat(*this, cpl->attrib[n], ch->attrib[n], SV_SETCHAR_ATTRIB, n);
        }

        change_power(*this, cpl->hp, ch->hp, SV_SETCHAR_HP);
        change_power(*this, cpl->end, ch->end, SV_SETCHAR_ENDUR);
        change_power(*this, cpl->mana, ch->mana, SV_SETCHAR_MANA);

        for (n = 0; n < MAXSKILL; n++) {
            change_stat(*this, cpl->skill[n], ch->skill[n], SV_SETCHAR_SKILL, n);
        }
    }

    /* the inventory slots (a builder sees his markers and templates) */
    void inventory()
    {
        int n, in;
        for (n = 0; n < MAXINV; n++) {
            if (cpl->item[n] != (in = ch->item[n]) || (!ch.is_building() && Item(in)->flags & IF_UPDATE)) {
                buf[0] = SV_SETCHAR_ITEM;
                put_u32(buf + 1, n);
                if (in) {
                    if (ch.is_building()) {
                        if (in & 0x40000000) {
                            put_s16(buf + 5, marker_sprite(in & 0xfffffff));
                            put_s16(buf + 7, 0);
                        } else if (in & 0x20000000) {
                            put_s16(buf + 5, in & 0xfffffff);
                            put_s16(buf + 7, 0);
                        } else {
                            put_s16(buf + 5, ItemTemplate(in)->sprite[0]);
                            put_s16(buf + 7, 0);
                        }
                    } else {
                        if (Item(in)->active) {
                            put_s16(buf + 5, Item(in)->sprite[1]);
                        } else {
                            put_s16(buf + 5, Item(in)->sprite[0]);
                        }
                        put_s16(buf + 7, Item(in)->placement);

                        Item(in)->flags &= ~IF_UPDATE;
                    }
                } else {
                    put_s16(buf + 5, 0);
                    put_s16(buf + 7, 0);
                }
                send(buf, 9);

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
                buf[0] = SV_SETCHAR_WORN;
                put_u32(buf + 1, n);
                if (in) {
                    if (Item(in)->active) {
                        put_s16(buf + 5, Item(in)->sprite[1]);
                    } else {
                        put_s16(buf + 5, Item(in)->sprite[0]);
                    }
                    put_s16(buf + 7, Item(in)->placement);
                } else {
                    put_s16(buf + 5, 0);
                    put_s16(buf + 7, 0);
                }
                send(buf, 9);

                cpl->worn[n] = in;
                Item(in)->flags &= ~IF_UPDATE;
            }
        }
    }

    /* the spells and how much of each is left */
    void spells()
    {
        int n, in;
        for (n = 0; n < MAXSPELL; n++) {
            if (cpl->spell[n] != (in = ch->spell[n]) ||
                ((unsigned int)cpl->active[n] != Item(in)->active * 16 / max(1u, Item(in)->duration)) ||
                (Item(in)->flags & IF_UPDATE)) {
                buf[0] = SV_SETCHAR_SPELL;
                put_u32(buf + 1, n);
                if (in) {
                    put_s16(buf + 5, Item(in)->sprite[1]);
                    put_s16(buf + 7, Item(in)->active * 16 / max(1u, Item(in)->duration));
                    cpl->spell[n] = in;
                    cpl->active[n] = (Item(in)->active * 16 / max(1u, Item(in)->duration));
                    Item(in)->flags &= ~IF_UPDATE;
                } else {
                    put_s16(buf + 5, 0);
                    put_s16(buf + 7, 0);
                    cpl->spell[n] = 0;
                    cpl->active[n] = 0;
                }
                send(buf, 9);
            }
        }
    }

    /* the mouse cursor: money, a marker or an item */
    void hand()
    {
        int in;
        if (cpl->citem != (in = ch.hand().raw()) ||
            (!ch.is_building() && !(in & 0x80000000) && Item(in)->flags & IF_UPDATE)) {
            buf[0] = SV_SETCHAR_OBJ;
            if (in & 0x80000000) {
                if ((in & 0x7fffffff) > 999999) {
                    put_s16(buf + 1, 121);
                } else if ((in & 0x7fffffff) > 99999) {
                    put_s16(buf + 1, 120);
                } else if ((in & 0x7fffffff) > 9999) {
                    put_s16(buf + 1, 41);
                } else if ((in & 0x7fffffff) > 999) {
                    put_s16(buf + 1, 40);
                } else if ((in & 0x7fffffff) > 99) {
                    put_s16(buf + 1, 39);
                } else if ((in & 0x7fffffff) > 9) {
                    put_s16(buf + 1, 38);
                } else {
                    put_s16(buf + 1, 37);
                }
                put_s16(buf + 3, 0);
            } else if (in) {
                if (ch.is_building()) {
                    put_s16(buf + 1, 46);
                    put_s16(buf + 3, 0);
                } else {
                    if (Item(in)->active) {
                        put_s16(buf + 1, Item(in)->sprite[1]);
                    } else {
                        put_s16(buf + 1, Item(in)->sprite[0]);
                    }
                    put_s16(buf + 3, Item(in)->placement);

                    Item(in)->flags &= ~IF_UPDATE;
                }
            } else {
                put_s16(buf + 1, 0);
                put_s16(buf + 3, 0);
            }
            send(buf, 5);

            cpl->citem = in;
        }
    }

    /* current hitpoints, endurance and mana */
    void pools()
    {
        if (cpl->a_hp != from_milli(ch->a_hp)) {
            buf[0] = SV_SETCHAR_AHP;
            put_u16(buf + 1, (unsigned short)(from_milli(ch->a_hp)));
            send(buf, 3);

            cpl->a_hp = from_milli(ch->a_hp);
        }

        if (cpl->a_end != from_milli(ch->a_end)) {
            buf[0] = SV_SETCHAR_AEND;
            put_u16(buf + 1, (unsigned short)(from_milli(ch->a_end)));
            send(buf, 3);

            cpl->a_end = from_milli(ch->a_end);
        }

        if (cpl->a_mana != from_milli(ch->a_mana)) {
            buf[0] = SV_SETCHAR_AMANA;
            put_u16(buf + 1, (unsigned short)(from_milli(ch->a_mana)));
            send(buf, 3);

            cpl->a_mana = from_milli(ch->a_mana);
        }
    }

    /* the way it faces */
    void direction()
    {
        if (cpl->dir != ch->dir) {
            buf[0] = SV_SETCHAR_DIR;
            put_u8(buf + 1, ch->dir);
            send(buf, 2);

            cpl->dir = ch->dir;
        }
    }

    /* experience and kindred */
    void points()
    {
        if (cpl->points != ch->points || cpl->points_tot != ch->points_tot || cpl->kindred != ch->kindred) {
            buf[0] = SV_SETCHAR_PTS;
            put_u32(buf + 1, ch->points);
            put_u32(buf + 5, ch->points_tot);
            put_u32(buf + 9, ch->kindred);
            send(buf, 13);

            cpl->points = ch->points;
            cpl->points_tot = ch->points_tot;
            cpl->kindred = ch->kindred;
        }
    }

    /* gold, armour and weapon values */
    void gold_armor_weapon()
    {
        if (cpl->gold != ch->gold || cpl->armor != ch->armor || cpl->weapon != ch->weapon) {
            buf[0] = SV_SETCHAR_GOLD;
            put_u32(buf + 1, ch->gold);
            put_u32(buf + 5, ch->armor);
            put_u32(buf + 9, ch->weapon);
            send(buf, 13);

            cpl->gold = ch->gold;
            cpl->weapon = ch->weapon;
            cpl->armor = ch->armor;
        }
    }

    /* the server load, to a god, every 32 ticks */
    void load()
    {
        if (ch.is_god() && (globals()->ticker & 31) == 0) {
            buf[0] = SV_LOAD;
            put_u32(buf + 1, globals()->load);
            send(buf, 5);
        }
    }

    /* the map scrolls with the character, and the new origin */
    void scroll_map()
    {
        if (cpl->x != ch->x || cpl->y != ch->y) {
            if (cpl->x == ch->x - 1 && cpl->y == ch->y) {
                buf[0] = SV_SCROLL_RIGHT;
                send(buf, 1);

                memmove(cmap, cmap + 1, sizeof(struct cmap) * (TILEX * TILEY - 1));
            } else if (cpl->x == ch->x + 1 && cpl->y == ch->y) {
                buf[0] = SV_SCROLL_LEFT;
                send(buf, 1);

                memmove(cmap + 1, cmap, sizeof(struct cmap) * (TILEX * TILEY - 1));
            } else if (cpl->x == ch->x && cpl->y == ch->y - 1) {
                buf[0] = SV_SCROLL_DOWN;
                send(buf, 1);

                memmove(cmap, cmap + TILEX, sizeof(struct cmap) * (TILEX * TILEY - TILEX));
            } else if (cpl->x == ch->x && cpl->y == ch->y + 1) {
                buf[0] = SV_SCROLL_UP;
                send(buf, 1);

                memmove(cmap + TILEX, cmap, sizeof(struct cmap) * (TILEX * TILEY - TILEX));
            } else if (cpl->x == ch->x + 1 && cpl->y == ch->y + 1) {
                buf[0] = SV_SCROLL_LEFTUP;
                send(buf, 1);

                memmove(cmap + TILEX + 1, cmap, sizeof(struct cmap) * (TILEX * TILEY - TILEX - 1));
            } else if (cpl->x == ch->x + 1 && cpl->y == ch->y - 1) {
                buf[0] = SV_SCROLL_LEFTDOWN;
                send(buf, 1);

                memmove(cmap, cmap + TILEX - 1, sizeof(struct cmap) * (TILEX * TILEY - TILEX + 1));
            } else if (cpl->x == ch->x - 1 && cpl->y == ch->y + 1) {
                buf[0] = SV_SCROLL_RIGHTUP;
                send(buf, 1);

                memmove(cmap + TILEX - 1, cmap, sizeof(struct cmap) * (TILEX * TILEY - TILEX + 1));
            } else if (cpl->x == ch->x - 1 && cpl->y == ch->y - 1) {
                buf[0] = SV_SCROLL_RIGHTDOWN;
                send(buf, 1);

                memmove(cmap, cmap + TILEX + 1, sizeof(struct cmap) * (TILEX * TILEY - TILEX - 1));
            }

            cpl->x = ch->x;
            cpl->y = ch->y;

            buf[0] = SV_SETORIGIN;
            put_s16(buf + 1, ch->x - TMIDDLEX); //smap[0].x;
            put_s16(buf + 3, ch->y - TMIDDLEY); //smap[0].y;
            send(buf, 5);
        }
    }

    /* light changes, sent several tiles at once by the best run */
    void lights()
    {
        int n;
        // light as special case which sends multiple tiles at once
        for (n = 0; n < TILEX * TILEY; n++) {
            if (cmap[n].light != smap[n].light) {
                int bp = 0, pe;
                const LightRun *best = light_runs[0];

                for (const LightRun *run : light_runs) {
                    pe = run->score(n, cmap, smap);
                    if (pe >= bp) {
                        bp = pe;
                        best = run;
                    }
                }

                if (c.proto) {
                    tile_light(n, smap[n].light);
                    cmap[n].light = smap[n].light;
                } else {
                    best->send(n, c, cmap, smap);
                }
            }
        }
    }

    /* every other tile that differs from what the client has */
    void changed_tiles()
    {
        int n, p, lastn = -1;
        n = 0;
        while (1) {
            unsigned char *tmp;

            tmp = (unsigned char *)fdiff(cmap + n, smap + n,
                                         sizeof(struct cmap) * (TILEX * TILEY - n)); // find address of first difference
            if (!tmp) {
                break; // no difference found? then we're done
            }
            // calculate index of difference found
            n = (tmp - (unsigned char *)(cmap + n)) / sizeof(struct cmap) + n;

            //for (f=0; (n=c.changed_field[f])!=-1; f++) {
            if (n > lastn && n - lastn < 127) {
                buf[0] = SV_SETMAP | (n - lastn);
                buf[1] = 0;
                p = 2;
            } else {
                buf[0] = SV_SETMAP;
                buf[1] = 0;
                put_u16(buf + 2, (short)n);
                p = 4;
            }
            const int hdr = p; // where the tile's fields start

            if (cmap[n].ba_sprite != smap[n].ba_sprite) {
                buf[1] |= 1;
                put_u16(buf + p, smap[n].ba_sprite);
                p += 2;
            }
            if (cmap[n].flags != smap[n].flags) {
                buf[1] |= 2;
                put_u32(buf + p, smap[n].flags);
                p += 4;
            }
            if (cmap[n].flags2 != smap[n].flags2) {
                buf[1] |= 4;
                put_u32(buf + p, smap[n].flags2);
                p += 4;
            }
            if (cmap[n].it_sprite != smap[n].it_sprite) {
                buf[1] |= 8;
                put_u16(buf + p, smap[n].it_sprite);
                p += 2;
            }
            if (cmap[n].it_status != smap[n].it_status &&
                it_base_status(cmap[n].it_status) != it_base_status(smap[n].it_status)) {
                buf[1] |= 16;
                put_u8(buf + p, smap[n].it_status);
                p += 1;
            }
            if (cmap[n].ch_sprite != smap[n].ch_sprite ||
                (cmap[n].ch_status != smap[n].ch_status &&
                 ch_base_status(cmap[n].ch_status) != ch_base_status(smap[n].ch_status)) ||
                cmap[n].ch_status2 != smap[n].ch_status2) {
                buf[1] |= 32;
                put_u16(buf + p, smap[n].ch_sprite);
                p += 2;
                put_u8(buf + p, smap[n].ch_status);
                p += 1;
                put_u8(buf + p, smap[n].ch_status2);
                p += 1;
            }
            if (cmap[n].ch_speed != smap[n].ch_speed || cmap[n].ch_nr != smap[n].ch_nr ||
                cmap[n].ch_id != smap[n].ch_id) {
                buf[1] |= 64;
                put_u16(buf + p, smap[n].ch_nr);
                p += 2;
                put_u16(buf + p, smap[n].ch_id);
                p += 2;
                put_u8(buf + p, smap[n].ch_speed);
                p += 1;
            }

            if (cmap[n].ch_proz != smap[n].ch_proz) {
                buf[1] |= 128;
                put_u8(buf + p, smap[n].ch_proz);
                p += 1;
            }

            if (buf[1]) // we found a change (no change found can happen since it_status & ch_status are not transmitted all the time)
            {
                if (c.proto) {
                    tile_from_packet(n, buf, hdr);
                } else {
                    to_client(c, buf, p);
                }
                lastn = n;
            }
            mcpy(&cmap[n], &smap[n], sizeof(struct cmap));

            n++; // done with this field
            if (n >= TILEX * TILEY) {
                break; // finished?
            }
        }
    }

    /* what it is doing: attack target, walk target, misc action */
    void target()
    {
        if (ch->attack_cn != cpl->attack_cn || ch->goto_x != cpl->goto_x || ch->goto_y != cpl->goto_y ||
            ch->misc_action != cpl->misc_action || ch->misc_target1 != cpl->misc_target1 ||
            ch->misc_target2 != cpl->misc_target2) {
            buf[0] = SV_SETTARGET;
            /* cpl keeps the 16-bit values sent (as the old chained casts did) */
            put_u16(buf + 1, ch->attack_cn);
            cpl->attack_cn = get_u16(buf + 1);
            put_u16(buf + 3, ch->goto_x);
            cpl->goto_x = get_u16(buf + 3);
            put_u16(buf + 5, ch->goto_y);
            cpl->goto_y = get_u16(buf + 5);
            put_u16(buf + 7, ch->misc_action);
            cpl->misc_action = get_u16(buf + 7);
            put_u16(buf + 9, ch->misc_target1);
            cpl->misc_target1 = get_u16(buf + 9);
            put_u16(buf + 11, ch->misc_target2);
            cpl->misc_target2 = get_u16(buf + 11);
            send(buf, 13);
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
    d.scroll_map();
    d.lights();
    d.changed_tiles();
    d.target();
    d.flush_all();
}

static void inline empty_field(struct cmap *smap, int n)
{
    smap[n].ba_sprite = SPR_EMPTY;
    smap[n].flags = 0;
    smap[n].flags2 = 0;
    smap[n].light = 0;

    smap[n].ch_sprite = 0;
    smap[n].ch_status = 0;
    smap[n].ch_status2 = 0;
    smap[n].ch_speed = 0;
    smap[n].ch_nr = 0;
    smap[n].ch_id = 0;
    smap[n].ch_proz = 0;

    smap[n].it_sprite = 0;
    smap[n].it_status = 0;
}

/* static int inline tmp_vis(int x,int y)
   {
        int in;

        if (Tile(x+y*MAPX)->flags&MF_SIGHTBLOCK) return 0;
        if ((in=Tile(x+y*MAPX)->it) && (Item(in)->flags&IF_SIGHTBLOCK)) return 0;
        if (Tile(x+y*MAPX)->ch) return 0;

        return 1;
   }

   static int tmp_see(int frx,int fry,int tox,int toy)
   {
        long long fx,fy,tx,ty,x,y;
        long long dx,dy,panic=0;
        //long long visi=16384;

        x=fx=(((long long)(frx))<<16)+32768; y=fy=(((long long)(fry))<<16)+32768;
        tx=(((long long)(tox))<<16)+32768; ty=(((long long)(toy))<<16)+32768;

        dx=tox-frx;
        dy=toy-fry;

        if (!dx && !dy) return 65536;

        if (abs(dx)>abs(dy)) { dy*=65536; dy/=abs(dx); if (dx>0) dx=65536; else dx=-65536; }
        else { dx*=65536; dx/=abs(dy); if (dy>0) dy=65536; else dy=-65536; }

        while (1) {
                x+=dx; y+=dy;
                if ((x>>16)==(tx>>16) && (y>>16)==(ty>>16)) return 65536; //return visi;
                //if (!tmp_vis(x>>16,y>>16)) visi-=abs(32768-(x&0xffff))+abs(32768-(y&0xffff));
                //if (visi<0) return 0;

                if (!tmp_vis(x>>16,y>>16)) return 0;

                if (panic++>25) {
                        xlog("f=%d,%d t=%d,%d (%d,%d) d=%d,%d",(int)(fx>>16),(int)(fy>>16),(int)(tx>>16),(int)(ty>>16),(int)(x>>16),(int)(y>>16),(int)dx,(int)dy);
                        return 1;
                }
        }
   }


   static int tmp_see1(int frx,int fry,int tox,int toy)
   {
        long long fx,fy,tx,ty,x,y;
        long long dx,dy,panic=0;

        x=fx=(((long long)(frx))<<16)+60000; y=fy=(((long long)(fry))<<16)+60000;
        tx=(((long long)(tox))<<16)+60000; ty=(((long long)(toy))<<16)+60000;

        dx=tox-frx;
        dy=toy-fry;

        if (!dx && !dy) return 1;

        if (abs(dx)>abs(dy)) { dy*=65536; dy/=abs(dx); if (dx>0) dx=65536; else dx=-65536; }
        else { dx*=65536; dx/=abs(dy); if (dy>0) dy=65536; else dy=-65536; }

        while (1) {
                x+=dx; y+=dy;
                if ((x>>16)==(tx>>16) && (y>>16)==(ty>>16)) return 1;
                if (!tmp_vis(x>>16,y>>16)) return 0;

                if (panic++>25) {
                        xlog("f=%d,%d t=%d,%d (%d,%d) d=%d,%d",(int)(fx>>16),(int)(fy>>16),(int)(tx>>16),(int)(ty>>16),(int)(x>>16),(int)(y>>16),(int)dx,(int)dy);
                        return 1;
                }
        }
   }

   static int tmp_see2(int frx,int fry,int tox,int toy)
   {
        long long fx,fy,tx,ty,x,y;
        long long dx,dy,panic=0;

        x=fx=(((long long)(frx))<<16)+5000; y=fy=(((long long)(fry))<<16)+5000;
        tx=(((long long)(tox))<<16)+5000; ty=(((long long)(toy))<<16)+5000;

        dx=tox-frx;
        dy=toy-fry;

        if (!dx && !dy) return 1;

        if (abs(dx)>abs(dy)) { dy*=65536; dy/=abs(dx); if (dx>0) dx=65536; else dx=-65536; }
        else { dx*=65536; dx/=abs(dy); if (dy>0) dy=65536; else dy=-65536; }

        while (1) {
                x+=dx; y+=dy;
                if ((x>>16)==(tx>>16) && (y>>16)==(ty>>16)) return 1;
                if (!tmp_vis(x>>16,y>>16)) return 0;

                if (panic++>25) {
                        xlog("f=%d,%d t=%d,%d (%d,%d) d=%d,%d",(int)(fx>>16),(int)(fy>>16),(int)(tx>>16),(int)(ty>>16),(int)(x>>16),(int)(y>>16),(int)dx,(int)dy);
                        return 1;
                }
        }
   }*/

/* the map area a view covers: the tiles around the character, less a margin
   at each edge (rows at the top and bottom, columns at the left and right) */
struct ViewArea {
    int top_cut, bottom_cut, left_cut, right_cut;
    /* the tiles around c's character into c.smap */
    void update(Connection &c) const;
};

/* the complete view */
constexpr ViewArea full_view{.top_cut = 3, .bottom_cut = 1, .left_cut = 2, .right_cut = 2};

/* under heavy load: three rows fewer at the top, three columns fewer at the right */
constexpr ViewArea speed_saving_view{.top_cut = 3 + 3, .bottom_cut = 1, .left_cut = 2, .right_cut = 2 + 3};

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
    game().visibility.can_see(ch, ch->x, ch->y, ch->x + 1, ch->y + 1, 16);
    const Visibility::View &view = game().visibility.view(ch);

    // check if visibility changed
    if (c.vx != view.x || c.vy != view.y || mcmp(c.visi, view.vis, 40 * 40)) {
        mcpy(c.visi, view.vis, 40 * 40);
        c.vx = view.x;
        c.vy = view.y;
        do_all = 1;
    }

    if (ch.is_building()) {
        do_all = 1;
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
                mcmp(&c.xmap[n], &Tile(m).rec(), sizeof(struct map))) // any change on map data?
            {
                mcpy(&c.xmap[n], &Tile(m).rec(), sizeof(struct map)); // remember changed values
            } else {
                continue;
            }

            //c.changed_field[p++]=n;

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

            if (Tile(m)->flags & (MF_GFX_INJURED | MF_GFX_INJURED1 | MF_GFX_INJURED2 | MF_GFX_DEATH | MF_GFX_TOMB |
                                  MF_GFX_EMAGIC | MF_GFX_GMAGIC | MF_GFX_CMAGIC | MF_UWATER)) {
                if (Tile(m)->flags & MF_GFX_INJURED) {
                    smap[n].flags |= INJURED;
                }
                if (Tile(m)->flags & MF_GFX_INJURED1) {
                    smap[n].flags |= INJURED1;
                }
                if (Tile(m)->flags & MF_GFX_INJURED2) {
                    smap[n].flags |= INJURED2;
                }

                if (Tile(m)->flags & MF_GFX_DEATH) {
                    smap[n].flags |= (Tile(m)->flags & MF_GFX_DEATH) >> 23;
                }
                if (Tile(m)->flags & MF_GFX_TOMB) {
                    smap[n].flags |= (Tile(m)->flags & MF_GFX_TOMB) >> 23;
                }
                if (Tile(m)->flags & MF_GFX_EMAGIC) {
                    smap[n].flags |= (Tile(m)->flags & MF_GFX_EMAGIC) >> 23;
                }
                if (Tile(m)->flags & MF_GFX_GMAGIC) {
                    smap[n].flags |= (Tile(m)->flags & MF_GFX_GMAGIC) >> 23;
                }
                if (Tile(m)->flags & MF_GFX_CMAGIC) {
                    smap[n].flags |= (Tile(m)->flags & MF_GFX_CMAGIC) >> 23;
                }

                if (Tile(m)->flags & MF_UWATER) {
                    smap[n].flags |= UWATER;
                }
            }

            if (infra) {
                smap[n].flags |= INFRARED;
            }

            if (ch.is_building()) {
                smap[n].flags2 = (unsigned int)Tile(m)->flags;
            } else {
                smap[n].flags2 = 0;
            }

            tmp = (x - ch->x + 20) + (y - ch->y + 20) * 40;

            if (view.vis[tmp + 0 + 0] || view.vis[tmp + 0 + 40] || view.vis[tmp + 0 - 40] || view.vis[tmp + 1 + 0] ||
                view.vis[tmp + 1 + 40] || view.vis[tmp + 1 - 40] || view.vis[tmp - 1 + 0] || view.vis[tmp - 1 + 40] ||
                view.vis[tmp - 1 - 40]) {
                visible = 1;
            } else {
                visible = 0;
            }

            if (!visible) {
                smap[n].flags |= INVIS;
            }

            // --- End of Flags ----- - more flags set in character part further down

            // --- Begin of Light -----
            if (light > 64) {
                smap[n].light = 0;
            } else if (light > 52) {
                smap[n].light = 1;
            } else if (light > 40) {
                smap[n].light = 2;
            } else if (light > 32) {
                smap[n].light = 3;
            } else if (light > 28) {
                smap[n].light = 4;
            } else if (light > 24) {
                smap[n].light = 5;
            } else if (light > 20) {
                smap[n].light = 6;
            } else if (light > 16) {
                smap[n].light = 7;
            } else if (light > 14) {
                smap[n].light = 8;
            } else if (light > 12) {
                smap[n].light = 9;
            } else if (light > 10) {
                smap[n].light = 10;
            } else if (light > 8) {
                smap[n].light = 11;
            } else if (light > 6) {
                smap[n].light = 12;
            } else if (light > 4) {
                smap[n].light = 13;
            } else if (light > 2) {
                smap[n].light = 14;
            } else {
                smap[n].light = 15;
            }
            // --- End of Flags -----

            // --- Begin of ba_sprite  -----
            smap[n].ba_sprite = Tile(m)->sprite;
            // --- End of ba_sprite -----

            // --- Begin of Character ----- - also sets flags
            if (visible && (co = Tile(m)->ch) != 0 && (tmp = ch.sees(Character(co))) != 0) {
                if (!Character(co)->sprite_override) {
                    smap[n].ch_sprite = Character(co)->sprite;
                } else {
                    smap[n].ch_sprite = Character(co)->sprite_override;
                }
                smap[n].ch_status = Character(co)->status;
                smap[n].ch_status2 = Character(co)->status2;
                smap[n].ch_speed = Character(co)->speed;
                smap[n].ch_nr = co;
                smap[n].ch_id = (unsigned short)Character(co).identity();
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
            }
            // --- End of Character -----

            // --- Begin of Item -----
            if (Tile(m)->fsprite) {
                smap[n].it_sprite = Tile(m)->fsprite;
                smap[n].it_status = 0;
            } else if ((co = Tile(m)->it) != 0 &&
                       (!(Item(co)->flags & (IF_TAKE | IF_HIDDEN)) || (visible && ch.sees(Item(co))))) {
                if (Item(co)->active) {
                    smap[n].it_sprite = Item(co)->sprite[1];
                    smap[n].it_status = Item(co)->status[1];
                } else {
                    smap[n].it_sprite = Item(co)->sprite[0];
                    smap[n].it_status = Item(co)->status[0];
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
            // --- Begin of Item -----
        }
    }
    //c.changed_field[p++]=-1;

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
