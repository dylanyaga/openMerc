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
#include <array>
#include "Common/daylight.h"
#include "Common/envelope.h"
#include "Common/wire_sprites.h"
#include "Common/packet.h"
#include "Common/speed_table.h"
#include "Common/spell_visuals.h"
#include "core/common.h"
#include "core/client.h"
#include "platform/sound.h"
#include "app/app.h"
#include "app/client_root.h"
#include "game/quest_marks.h"
#include "net/server_packets.h"

const char *const logout_reason[15] = {
        "unknown",                                                                              //0
        "Client failed challenge.",                                                             //1
        "Client was idle too long.",                                                            //2
        "No room to drop character.",                                                           //3
        "Invalid parameters.",                                                                  //4
        "Character already active or no player character.",                                     //5
        "Invalid password.",                                                                    //6
        "Client too slow.",                                                                     //7
        "Receive failure.",                                                                     //8
        "Server is being shutdown.",                                                            //9
        "You entered a Tavern.",                                                                //10
        "Client version too old. Update needed.",                                               //11
        "Aborting on user request.",                                                            //12
        "this should never show up",                                                            //13
        "You have been banned for an hour. Enhance your social behaviour before you come back." //14
};

const char *exit_reason(unsigned reason)
{
    return reason >= (unsigned)merc_LoginResult_ExitReason_EXIT_CHALLENGE &&
                           reason <= (unsigned)merc_LoginResult_ExitReason_EXIT_KICKED
                   ? logout_reason[reason]
                   : nullptr;
}

namespace {

/* a message's field that is only there when it has changed */
template <typename Field, typename Value> void set_if(bool there, Field &field, Value value)
{
    if (there) {
        field = (Field)value;
    }
}

/* ---- the end of the session ---- */

void on_login_result(const merc_LoginResult &result)
{
    if (sent_value(result.status) != merc_LoginResult_Status_STATUS_REFUSED) {
        return;
    }
    const char *reason = exit_reason((unsigned)sent_value(result.exit_reason));

    xlog(1, " ");
    xlog(1, "EXIT: %s", reason ? reason : "Reason unknown.");
    client().logout.do_exit = 1;
}

/* ---- the world ---- */

/* the tile has a new spell kind: its picture starts, on the tile or on whoever stands there */
void start_spell(const cmap &m, int kind)
{
    /* the kinds that stay on the tile, and the picture each shows */
    static constexpr int on_tile[][2] = {
            {SPELL_VISUAL_BLAST_KILL, SPELL_VISUAL_BLAST},
            {SPELL_VISUAL_CANDLE, SPELL_VISUAL_PROTECT | SPELL_VISUAL_CASTER},
            {SPELL_VISUAL_UNDEAD_KILL, SPELL_VISUAL_UNDEAD_HIT},
            {SPELL_VISUAL_TELEPORT_LEAVE, SPELL_VISUAL_RECALL},
            {SPELL_VISUAL_GHOST_LEAVE, SPELL_VISUAL_GHOST_LEAVE},
    };
    WorldCopy &w = client().world;

    for (const auto &k : on_tile) {
        if (kind == k[0]) {
            w.spell_fx.start_at(m.x, m.y, k[1], w.ticker);
            return;
        }
    }
    if (m.ch_nr) {
        w.spell_fx.start(m.ch_nr, kind, w.ticker);
    }
}

/* what the server says about one tile: only the fields that changed */
void apply_tile(cmap &m, const merc_Tile &t)
{
    const int spell_before = m.spell;

    set_if(t.has_ba_sprite, m.ba_sprite, t.ba_sprite);
    set_if(t.has_flags, m.flags, t.flags);
    set_if(t.has_injured, m.injured, std::min<uint32_t>(t.injured, 4));
    set_if(t.has_tomb, m.tomb, t.tomb & 31);
    set_if(t.has_death, m.death, t.death & 31);
    set_if(t.has_spell, m.spell, t.spell & 255);
    set_if(t.has_zone && t.zone <= 0xffff, m.zone, t.zone);

    set_if(t.has_it_sprite, m.it_sprite, t.it_sprite);
    set_if(t.has_it_status, m.it_status, t.it_status);
    set_if(t.has_it_alpha, m.it_alpha, std::min<uint32_t>(t.it_alpha, 255));
    set_if(t.has_it_tint, m.it_tint, t.it_tint & 0xFFFFFF);
    set_if(t.has_it_light, m.it_light, std::min<uint32_t>(t.it_light, 255));
    set_if(t.has_it_light_colour, m.it_light_colour, t.it_light_colour & 0xFFFFFF);
    set_if(t.has_item_x, m.it_x, t.item_x);
    set_if(t.has_item_y, m.it_y, t.item_y);

    set_if(t.has_fg_sprite, m.fg_sprite, t.fg_sprite);
    set_if(t.has_decor, m.decor, t.decor.sprite);
    set_if(t.has_decor, m.decor_x, t.decor.x);
    set_if(t.has_decor, m.decor_y, t.decor.y);

    set_if(t.has_character, m.ch_sprite, t.character.sprite);
    set_if(t.has_character, m.ch_status, t.character.status);
    set_if(t.has_character, m.ch_stat_off, (unsigned char)t.character.status2 <= 10 ? t.character.status2 : 0);
    set_if(t.has_who, m.ch_nr, t.who.cn);
    set_if(t.has_who, m.ch_id, t.who.id);
    set_if(t.has_who, m.ch_speed, (unsigned char)t.who.speed < SPEEDS ? t.who.speed : 0);
    set_if(t.has_ch_proz, m.ch_proz, t.ch_proz);
    set_if(t.has_ch_alpha, m.ch_alpha, std::min<uint32_t>(t.ch_alpha, 255));
    set_if(t.has_ch_tint, m.ch_tint, t.ch_tint & 0xFFFFFF);
    set_if(t.has_ch_noshadow, m.ch_noshadow, t.ch_noshadow ? 1 : 0);
    set_if(t.has_ch_light, m.ch_light, std::min<uint32_t>(t.ch_light, 255));
    set_if(t.has_ch_mark, m.ch_mark, (unsigned char)quest_mark_sent(t.ch_mark));

    if (m.spell && !spell_before) {
        start_spell(m, m.spell);
    }
}

void on_tiles(const merc_Tiles &tiles)
{
    for (unsigned k = 0; k < tiles.tile_count; k++) {
        if (tiles.tile[k].index >= (unsigned)(TILEX * TILEY)) {
            xlog(0, "corrupt tile!");
            continue;
        }
        apply_tile(client().world.map[(int)tiles.tile[k].index], tiles.tile[k]);
    }
}

/* how bright the tiles are that changed: runs of (tiles to leave, tiles to set, level) */
void on_tile_lights(const merc_TileLights &lights)
{
    size_t n = 0;

    for (unsigned k = 0; k + 2 < lights.run_count; k += 3) {
        const uint32_t leave = lights.run[k], set = lights.run[k + 1], level = lights.run[k + 2];

        if (leave > TILEX * TILEY - n || set > TILEX * TILEY - n - leave) {
            xlog(0, "corrupt light!");
            return;
        }
        n += leave;
        for (const size_t end = n + set; n < end; n++) {
            cmap &m = client().world.map[(int)n];

            m.light = level & 15;
            m.lamp = level >> 4 & 15;
        }
    }
}

/* Scroll: the map moves one tile, one row or both: where its tiles
   go to and come from, and how many move (the map less the edge) */
struct Scroll {
    int to, from, count;
};
constexpr Scroll scrolls[] = {
        {0, 1, TILEX *TILEY - 1},                 // right
        {1, 0, TILEX *TILEY - 1},                 // left
        {0, TILEX, TILEX *TILEY - TILEX},         // down
        {TILEX, 0, TILEX *TILEY - TILEX},         // up
        {TILEX + 1, 0, TILEX *TILEY - TILEX - 1}, // leftup
        {0, TILEX - 1, TILEX *TILEY - TILEX + 1}, // leftdown
        {TILEX - 1, 0, TILEX *TILEY - TILEX + 1}, // rightup
        {0, TILEX + 1, TILEX *TILEY - TILEX - 1}, // rightdown
};

void on_scroll(const merc_Scroll &message)
{
    if (message.direction < std::size(scrolls)) {
        const Scroll &s = scrolls[message.direction];

        memmove(&client().world.map[s.to], &client().world.map[s.from], sizeof(struct cmap) * (size_t)s.count);
    }
}

/* the map position of the window's first tile */
void on_origin(const merc_Origin &origin)
{
    for (int y = 0; y < TILEY; y++) {
        for (int x = 0; x < TILEX; x++) {
            cmap &m = client().world.map[x + y * TILEX];

            m.x = (unsigned short)(x + origin.x);
            m.y = (unsigned short)(y + origin.y);
        }
    }
}

void on_zone_weather(const merc_ZoneWeather &w)
{
    std::array<unsigned char, ZE_KINDS> strengths = {};

    for (unsigned k = 0; k < w.effect_count; k++) {
        if (w.effect[k].kind > 0 && w.effect[k].kind < ZE_KINDS) { /* kinds this client does not know are left out */
            strengths[w.effect[k].kind] = (unsigned char)std::min<uint32_t>(w.effect[k].strength, 100);
        }
    }
    if (w.zone >= 1 && w.zone <= 0xffff) {
        client().world.zones.set((int)w.zone, strengths, w.indoors);
    }
}

void on_sky(const merc_Sky &sky)
{
    client().world.lights.time = (int)(sky.time % SKY_DAY);
    client().world.lights.moon = (int)std::min<uint32_t>(sky.moon, 14);
}

void on_wind(const merc_Wind &wind)
{
    client().world.wind.direction = (int)(wind.direction % 360);
    client().world.wind.strength = (int)std::min<uint32_t>(wind.strength, 100);
}

/* ---- the player's character ---- */

void on_char_name(const merc_CharName &n)
{
    cplayer &pl = client().world.pl;
    key &okey = client().settings.okey;

    memset(pl.name, 0, sizeof(pl.name)); /* no rest of an older name: the .moa file stores the whole field */
    memset(okey.name, 0, sizeof(okey.name));
    snprintf(pl.name, sizeof(pl.name), "%.39s", n.name);
    snprintf(okey.name, sizeof(okey.name), "%.39s", n.name);
    okey.race = (int)n.race;
    client().settings.save();
}

void on_char_mode(const merc_CharMode &mode)
{
    client().world.pl.mode = (unsigned char)mode.mode;
}

/* the parts of the stat a message means, nullptr when there is none of that number */
int *stat_parts(int kind, unsigned n)
{
    cplayer &pl = client().world.pl;

    switch (kind) {
    case merc_Stats_Kind_ATTRIBUTE:
        return n < (unsigned)MAXATTRIB ? pl.attrib[n] : nullptr;
    case merc_Stats_Kind_SKILL:
        return n < (unsigned)MAXSKILL ? pl.skill[n] : nullptr;
    case merc_Stats_Kind_HP:
        return pl.hp;
    case merc_Stats_Kind_ENDURANCE:
        return pl.end;
    case merc_Stats_Kind_MANA:
        return pl.mana;
    default:
        return nullptr;
    }
}

void on_stats(const merc_Stats &stats)
{
    const int kind = sent_value(stats.kind);
    /* attributes and skills are bytes, the pools 16 bits: a number past that is none the interface can show */
    const uint32_t mask = kind == merc_Stats_Kind_ATTRIBUTE || kind == merc_Stats_Kind_SKILL ? 0xff : 0xffff;

    client().item_tip.forget(); /* what an item asks of the player may be met now */
    for (unsigned k = 0; k < stats.stat_count; k++) {
        const merc_StatValue &v = stats.stat[k];
        int *parts = v.value_count == STAT_PARTS ? stat_parts(kind, v.index) : nullptr;

        for (int m = 0; parts && m < STAT_PARTS; m++) {
            parts[m] = (int)(v.value[m] & mask);
        }
    }
    if (kind == merc_Stats_Kind_SKILL) {
        client().stats.sort();
    }
}

void on_slots(const merc_Slots &slots)
{
    cplayer &pl = client().world.pl;
    const uint32_t day = 24u * 3600u * TICKS; /* a spell's count too long for a day is cut */
    const int kind = sent_value(slots.kind);

    client().item_tip.forget();
    for (unsigned k = 0; k < slots.slot_count; k++) {
        const merc_Slot &v = slots.slot[k];
        const unsigned n = v.index;

        if (kind == merc_Slots_Kind_BACKPACK && n < (unsigned)MAXINV) {
            pl.item[n] = (int)v.sprite;
            pl.item_p[n] = (short)v.placement;
        } else if (kind == merc_Slots_Kind_WORN && n < (unsigned)MAXWORN) {
            pl.worn[n] = (int)v.sprite;
            pl.worn_p[n] = (short)v.placement;
        } else if (kind == merc_Slots_Kind_SPELL && n < (unsigned)MAXSPELL) {
            pl.spell[n] = (int)v.sprite;
            pl.spell_end[n] = client().world.ticker + (int)std::min(v.ticks_left, day); /* the server counts from now */
            pl.spell_duration[n] = (int)std::min(v.duration, day);
            pl.spell_perm[n] = v.permanent;
        } else {
            xlog(0, "Invalid slot in a message");
        }
    }
}

void on_hand(const merc_Hand &hand)
{
    cplayer &pl = client().world.pl;

    client().item_tip.forget();
    pl.citem = (int)hand.sprite;
    pl.citem_p = (short)hand.placement;
    pl.citem_money = hand.money;
}

void on_status(const merc_Status &st)
{
    cplayer &pl = client().world.pl;

    set_if(st.has_a_hp, pl.a_hp, (unsigned short)st.a_hp);
    set_if(st.has_a_end, pl.a_end, (unsigned short)st.a_end);
    set_if(st.has_a_mana, pl.a_mana, (unsigned short)st.a_mana);
    set_if(st.has_dir, pl.dir, (unsigned char)st.dir);
    set_if(st.has_load, client().world.load, st.load);
    if (st.has_points) {
        pl.points = (int)st.points.points;
        pl.points_tot = (int)st.points.total;
        pl.kindred = (int)st.points.kindred;
    }
    if (st.has_wealth) {
        pl.gold = (int)st.wealth.gold;
        pl.armor = (int)st.wealth.armor;
        pl.weapon = (int)st.wealth.weapon;
    }
    if (st.has_target) {
        pl.attack_cn = (unsigned short)st.target.attack_cn;
        pl.walking = st.target.has_walk;
        pl.goto_x = (unsigned short)st.target.walk.x;
        pl.goto_y = (unsigned short)st.target.walk.y;
        pl.misc_action = (unsigned short)st.target.misc_action;
        pl.misc_target1 = (unsigned short)st.target.misc_target1;
        pl.misc_target2 = (unsigned short)st.target.misc_target2;
    }
}

/* ---- what the player looks at ---- */

/* somebody's window. A plain one is shown; a shop's, body's or depot's waits for its slots (on_look_slots) */
void on_look_at(const merc_LookAt &l)
{
    look &t = client().net.tmplook;

    for (unsigned w = 0; w < l.worn_count && w < (unsigned)MAXWORN; w++) {
        t.worn[w] = (int)l.worn[w];
    }
    t.autoflag = l.quiet;
    t.sprite = (int)l.sprite;
    t.points = l.points;
    t.hp = l.hp;
    t.end = (unsigned short)l.end;
    t.mana = (unsigned short)l.mana;
    t.a_hp = (unsigned short)l.a_hp;
    t.a_end = (unsigned short)l.a_end;
    t.a_mana = (unsigned short)l.a_mana;
    t.nr = (unsigned short)(l.cn | (l.depot ? 0x8000 : 0));
    t.id = (unsigned short)l.id;
    t.extended = l.extended;
    t.pl_price = l.pl_price;
    snprintf(t.name, sizeof(t.name), "%.15s", l.name);

    if (t.extended) {
        return;
    }
    if (!t.autoflag) {
        client().world.show_look = 1;
        client().world.look = t;
        client().screen.look_timer = 10 * TICKS;
    }
    client().world.names.told(t.nr, t.name, t.id);
}

/* a piece of a shop's, body's or depot's slots: the last one opens the window */
void on_look_slots(const merc_LookSlots &l)
{
    look &t = client().net.tmplook;
    unsigned n = l.first;

    client().item_tip.forget(); /* the window has new contents */
    for (unsigned k = 0; k < l.slot_count && n < (unsigned)MAXSHOP; k++, n++) {
        t.item[n] = (int)l.slot[k].sprite;
        t.price[n] = l.slot[k].price;
    }
    if (n == (unsigned)MAXSHOP) {
        client().world.show_shop = 1;
        client().world.shop = t;
    }
}

void on_item_info(const merc_ItemInfo &info)
{
    client().item_tip.received(info);
}

/* ---- quests ---- */

template <class Message> void on_quest_window(const Message &m)
{
    client().quest_page.received(m);
}

void on_quest_log_entry(const merc_QuestLogEntry &m)
{
    client().quest_log.received(m);
    client().quest_page.log_changed(m.quest);
}

/* ---- sounds and the chat ---- */

void on_play_sound(const merc_PlaySound &ps)
{
    char name[80];

    snprintf(name, sizeof(name), "sfx/%d.wav", (int)ps.sample);
    app().sound->play(name, ps.volume, -ps.pan);
}

/* a piece of a log line: the line is complete at its newline (or, in a
   message, at the piece without `more`) */
void log_piece(const char *piece, int size, int font, bool end)
{
    Connection &net = client().net;
    int n;

    if (net.log_cnt + size >= (int)sizeof(net.log_text)) {
        net.log_cnt = 0;
        return;
    }
    memcpy(net.log_text + net.log_cnt, piece, size);

    for (n = net.log_cnt; n < net.log_cnt + size; n++) {
        if (net.log_text[n] == 10) {
            net.log_text[n] = 0;
            client().chat.add(net.log_text, (char)font);
            net.log_cnt = 0;
            return;
        }
    }
    net.log_cnt += size;

    if (end) {
        net.log_text[net.log_cnt] = 0;
        client().chat.add(net.log_text, (char)font);
        net.log_cnt = 0;
        return;
    }
    if (net.log_cnt > 500) {
        xlog(0, "The server sent a line without an end:");

        net.log_text[net.log_cnt] = 0;
        client().chat.add(net.log_text, 1);
        net.log_cnt = 0;
    }
}

void on_log(const merc_Log &log)
{
    log_piece(log.text, (int)strnlen(log.text, sizeof(log.text)), (int)log.font & 3, !log.more);
}

void on_sprite_names(const merc_SpriteNames &names)
{
    client().net.sprites.told(names);
}

/* what each message does: its tag in the envelope and the function that takes its body */
struct MessageKind {
    pb_size_t tag;
    void (*apply)(const merc_Envelope &message);
};

#define MESSAGE(name, handler)                                                                                         \
    {merc_Envelope_##name##_tag, [](const merc_Envelope &message) { handler(message.body.name); }}

constexpr MessageKind message_kinds[] = {
        MESSAGE(sprite_names, on_sprite_names),
        MESSAGE(tiles, on_tiles),
        MESSAGE(tile_lights, on_tile_lights),
        MESSAGE(scroll, on_scroll),
        MESSAGE(origin, on_origin),
        MESSAGE(status, on_status),
        MESSAGE(log, on_log),
        MESSAGE(play_sound, on_play_sound),
        MESSAGE(slots, on_slots),
        MESSAGE(hand, on_hand),
        MESSAGE(stats, on_stats),
        MESSAGE(char_name, on_char_name),
        MESSAGE(char_mode, on_char_mode),
        MESSAGE(look_at, on_look_at),
        MESSAGE(look_slots, on_look_slots),
        MESSAGE(item_info, on_item_info),
        MESSAGE(quest_list, on_quest_window),
        MESSAGE(quest_page, on_quest_window),
        MESSAGE(quest_gifts, on_quest_window),
        MESSAGE(quest_text, on_quest_window),
        MESSAGE(quest_log_entry, on_quest_log_entry),
        MESSAGE(zone_weather, on_zone_weather),
        MESSAGE(sky, on_sky),
        MESSAGE(wind, on_wind),
        MESSAGE(login_result, on_login_result),
};

#undef MESSAGE

} // namespace

int sv_cmd(unsigned char *buf)
{
    if (buf[0] != SV_PROTO) {
        xlog(0, "Unknown SV: %d", buf[0]);
        return -1;
    }
    merc_Envelope message;
    const int size = envelope_frame_size(buf, ENVELOPE_HEADER);

    if (size < 0 || !envelope_decode(buf + ENVELOPE_HEADER, size - ENVELOPE_HEADER, message)) {
        return -1;
    }
    each_sprite(message, [](uint32_t &sprite, bool is_somebody) {
        sprite = (uint32_t)client().net.sprites.ours(sprite, is_somebody);
    });
    for (const MessageKind &kind : message_kinds) {
        if (kind.tag == message.which_body) {
            kind.apply(message);
            break;
        }
    }
    return size;
}
