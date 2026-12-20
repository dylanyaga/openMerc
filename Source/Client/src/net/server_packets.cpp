/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "Common/spell_visuals.h"
#include "core/compat.h"
#include "platform/system.h"
#include "app/app.h"
#include "platform/sound.h"
#include <stdio.h>
#include <fcntl.h>
#include <stdlib.h>
#include <ctype.h>
#include <zlib.h>
#include "Common/envelope.h"
#include "platform/platform.h"
#include "platform/socket.h"
#include "app/setup_screen.h"
#include "app/app.h"

#pragma hdrstop
#include "core/common.h"
#include "Common/packet.h"
#include "core/client.h"
#include "gfx/render.h"
#include "app/client_root.h"
//#include "minilzo.h"

#define DEBUG(a)
//printf("%d: %s\n",__cnt++,a); fflush(stdout)
//static int __cnt=0;
#define DEBUG2(a)
//xlog(1,a)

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

static void set_origin(int xp, int yp)
{
    int x, y, n;

    for (y = n = 0; y < TILEY; y++) {
        for (x = 0; x < TILEX; x++, n++) {
            client().world.map[n].x = (unsigned short)(x + xp);
            client().world.map[n].y = (unsigned short)(y + yp);
        }
    }
}

/* a piece of a log line: the line is complete at its newline (or, in a
   message, at the piece without `more`) */
static void log_piece(const char *piece, int size, int font, bool end)
{
    int n;

    if (client().net.log_cnt + size >= (int)sizeof(client().net.log_text)) {
        client().net.log_cnt = 0;
        return;
    }
    memcpy(client().net.log_text + client().net.log_cnt, piece, size);

    for (n = client().net.log_cnt; n < client().net.log_cnt + size; n++) {
        if (client().net.log_text[n] == 10) {
            client().net.log_text[n] = 0;
            tlog(client().net.log_text, font);
            client().net.log_cnt = 0;
            return;
        }
    }
    client().net.log_cnt += size;

    if (end) {
        client().net.log_text[client().net.log_cnt] = 0;
        tlog(client().net.log_text, font);
        client().net.log_cnt = 0;
        return;
    }
    if (client().net.log_cnt > 500) {
        xlog(0, "sv_log(): client().net.log_cnt too big!");

        client().net.log_text[client().net.log_cnt] = 0;
        xlog(1, "%s", client().net.log_text); /* the server's client().net.log_text: never the format */
        client().net.log_cnt = 0;
    }
}

/* SV_SCROLL_*: the map moves one tile, one row or both: where its tiles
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

void sv_scroll(int dir)
{
    DEBUG("SV SCROLL");

    const Scroll &s = scrolls[dir];
    memmove(&client().world.map[s.to], &client().world.map[s.from], sizeof(struct cmap) * s.count);
}

static void look_shown(void);
static void look_slots_done(int end);

/* the look is complete (SV_LOOK5 ends it): a plain one is shown, a shop's, body's or depot's waits for its slots */
static void look_shown(void)
{
    if (!client().net.tmplook.extended) {
        if (!client().net.tmplook.autoflag) {
            client().world.show_look = 1;
            client().world.look = client().net.tmplook;
            client().screen.look_timer = 10 * TICKS;
        }
        add_look(client().net.tmplook.nr, client().net.tmplook.name, client().net.tmplook.id);
    }
}

/* the slots up to `end` have arrived: the last of the window opens the shop */
static void look_slots_done(int end)
{
    if (end == MAXSHOP) {
        client().world.show_shop = 1;
        client().world.shop = client().net.tmplook;
    }
}

static void exit_for(int reason)
{
    xlog(1, " ");
    if (reason < 1 || reason > 12) {
        xlog(1, "EXIT: Reason unknown.");
    } else {
        xlog(1, "EXIT: %s", logout_reason[reason]);
    }

    client().logout.do_exit = 1;
}

/* a framed message while playing (Common/envelope.h): only the server's
   refusal, so far; its length, -1 when it is broken */
static int sv_message(unsigned char *buf)
{
    merc_Envelope message;
    int size = envelope_frame_size(buf, ENVELOPE_HEADER);

    if (size < 0 || !envelope_decode(buf + ENVELOPE_HEADER, size - ENVELOPE_HEADER, message)) {
        return -1;
    }
    if (message.which_body == merc_Envelope_login_result_tag &&
        sent_value(message.body.login_result.status) == merc_LoginResult_Status_STATUS_REFUSED) {
        exit_for(sent_value(message.body.login_result.exit_reason));
    } else if (message.which_body == merc_Envelope_tiles_tag) {
        const merc_Tiles &ts = message.body.tiles;

        for (unsigned k = 0; k < ts.tile_count; k++) {
            const merc_Tile &t = ts.tile[k];

            if (t.index >= (unsigned)(TILEX * TILEY)) {
                xlog(0, "corrupt tile!");
                continue;
            }
            struct cmap &m = client().world.map[t.index];
            int starts = 0;

            if (t.has_ba_sprite) {
                m.ba_sprite = (unsigned short)t.ba_sprite;
            }
            if (t.has_flags) {
                m.flags = t.flags;
            }
            if (t.has_build_flags) {
                m.build_flags = t.build_flags;
            }
            if (t.has_injured) {
                m.injured = (unsigned char)std::min<uint32_t>(t.injured, 4);
            }
            if (t.has_tomb) {
                m.tomb = (unsigned char)(t.tomb & 31);
            }
            if (t.has_death) {
                m.death = (unsigned char)(t.death & 31);
            }
            if (t.has_emagic) {
                m.emagic = (unsigned char)(t.emagic & 7);
            }
            if (t.has_gmagic) {
                m.gmagic = (unsigned char)(t.gmagic & 7);
            }
            if (t.has_cmagic) {
                m.cmagic = (unsigned char)(t.cmagic & 7);
            }
            if (t.has_spell) {
                const unsigned char kind = (unsigned char)(t.spell & 255);
                if (kind && !m.spell) { /* a kind appears: the picture starts on whoever stands there */
                    starts = kind;
                }
                m.spell = kind;
            }
            if (t.has_zone && t.zone <= 0xffff) {
                m.zone = (unsigned short)t.zone;
            }
            if (t.has_it_sprite) {
                m.it_sprite = (unsigned short)t.it_sprite;
            }
            if (t.has_it_status) {
                m.it_status = (unsigned char)t.it_status;
            }
            if (t.has_character) {
                m.ch_sprite = (unsigned short)t.character.sprite;
                m.ch_status = (unsigned char)t.character.status;
                m.ch_stat_off = (unsigned char)t.character.status2;
                if (m.ch_stat_off > 10) { /* engine.cpp's stattab has 11 (the server sends 0..10) */
                    m.ch_stat_off = 0;
                }
            }
            if (t.has_who) {
                m.ch_nr = (unsigned short)t.who.cn;
                m.ch_id = (unsigned short)t.who.id;
                m.ch_speed = (unsigned char)t.who.speed;
                if (m.ch_speed > 19) { /* engine.cpp's speedtab has 20 rows (the server sends 0..19) */
                    m.ch_speed = 0;
                }
            }
            if (t.has_ch_proz) {
                m.ch_proz = (unsigned char)t.ch_proz;
            }
            if (t.has_it_alpha) {
                m.it_alpha = (unsigned char)std::min<uint32_t>(t.it_alpha, 255);
            }
            if (t.has_it_tint) {
                m.it_tint = t.it_tint & 0xFFFFFF;
            }
            if (t.has_ch_alpha) {
                m.ch_alpha = (unsigned char)std::min<uint32_t>(t.ch_alpha, 255);
            }
            if (t.has_ch_tint) {
                m.ch_tint = t.ch_tint & 0xFFFFFF;
            }
            if (t.has_ch_noshadow) {
                m.ch_noshadow = t.ch_noshadow ? 1 : 0;
            }
            if (t.has_light) {
                m.light = (unsigned char)(t.light & 15);
            }
            if (t.has_lamp) {
                m.lamp = (unsigned char)(t.lamp & 15);
            }
            if (starts == SPELL_VISUAL_BLAST_KILL) {
                client().world.spell_fx.start_at(m.x, m.y, SPELL_VISUAL_BLAST, client().world.ticker);
            } else if (starts == SPELL_VISUAL_CANDLE) {
                client().world.spell_fx.start_at(m.x, m.y, SPELL_VISUAL_PROTECT | SPELL_VISUAL_CASTER,
                                                 client().world.ticker);
            } else if (starts == SPELL_VISUAL_UNDEAD_KILL) {
                client().world.spell_fx.start_at(m.x, m.y, SPELL_VISUAL_UNDEAD_HIT, client().world.ticker);
            } else if (starts == SPELL_VISUAL_TELEPORT_LEAVE) {
                client().world.spell_fx.start_at(m.x, m.y, SPELL_VISUAL_RECALL, client().world.ticker);
            } else if (starts == SPELL_VISUAL_GHOST_LEAVE) {
                client().world.spell_fx.start_at(m.x, m.y, starts, client().world.ticker);
            } else if (starts && m.ch_nr) {
                client().world.spell_fx.start(m.ch_nr, starts, client().world.ticker);
            }
        }
    } else if (message.which_body == merc_Envelope_scroll_tag) {
        if (message.body.scroll.direction < 8) {
            sv_scroll((int)message.body.scroll.direction);
        }
    } else if (message.which_body == merc_Envelope_zone_weather_tag) {
        const merc_ZoneWeather &w = message.body.zone_weather;
        std::array<unsigned char, ZE_KINDS> strengths = {};

        for (unsigned k = 0; k < w.effect_count; k++) {
            if (w.effect[k].kind > 0 &&
                w.effect[k].kind < ZE_KINDS) { /* kinds this client does not know are left out */
                strengths[w.effect[k].kind] = (unsigned char)(w.effect[k].strength > 100 ? 100 : w.effect[k].strength);
            }
        }
        if (w.zone >= 1 && w.zone <= 0xffff) {
            client().world.zones.set((int)w.zone, strengths, w.indoors);
        }
    } else if (message.which_body == merc_Envelope_wind_tag) {
        client().world.wind.direction = (int)(message.body.wind.direction % 360);
        client().world.wind.strength = (int)(message.body.wind.strength > 100 ? 100 : message.body.wind.strength);
    } else if (message.which_body == merc_Envelope_origin_tag) {
        set_origin(message.body.origin.x, message.body.origin.y);
    } else if (message.which_body == merc_Envelope_char_name_tag) {
        const merc_CharName &n = message.body.char_name;

        memset(client().world.pl.name, 0, 40);
        memcpy(client().world.pl.name, n.name, strnlen(n.name, 39));
        strcpy(client().settings.okey.name, client().world.pl.name);
        client().settings.okey.race = n.race;
        client().settings.save();
    } else if (message.which_body == merc_Envelope_char_mode_tag) {
        client().world.pl.mode = (unsigned char)message.body.char_mode.mode;
    } else if (message.which_body == merc_Envelope_stats_tag) {
        const merc_Stats &st = message.body.stats;

        client().item_tip.forget(); /* what an item asks of the player may be met now */
        for (unsigned k = 0; k < st.stat_count; k++) {
            const merc_StatValue &v = st.stat[k];
            unsigned n = v.index;

            if (v.value_count != STAT_PARTS) {
                continue;
            }
            switch (sent_value(st.kind)) {
            case merc_Stats_Kind_ATTRIBUTE:
                if (n < 5) {
                    for (int m = 0; m < STAT_PARTS; m++) {
                        client().world.pl.attrib[n][m] = (unsigned char)v.value[m];
                    }
                }
                break;
            case merc_Stats_Kind_SKILL:
                if (n < (unsigned)MAXSKILL) {
                    for (int m = 0; m < STAT_PARTS; m++) {
                        client().world.pl.skill[n][m] = (unsigned char)v.value[m];
                    }
                    sort_skills();
                }
                break;
            case merc_Stats_Kind_HP:
                for (int m = 0; m < STAT_PARTS; m++) {
                    client().world.pl.hp[m] = (unsigned short)v.value[m];
                }
                break;
            case merc_Stats_Kind_ENDURANCE:
                for (int m = 0; m < STAT_PARTS; m++) {
                    client().world.pl.end[m] = (short)v.value[m];
                }
                break;
            case merc_Stats_Kind_MANA:
                for (int m = 0; m < STAT_PARTS; m++) {
                    client().world.pl.mana[m] = (short)v.value[m];
                }
                break;
            }
        }
    } else if (message.which_body == merc_Envelope_slots_tag) {
        const merc_Slots &sl = message.body.slots;

        client().item_tip.forget();
        for (unsigned k = 0; k < sl.slot_count; k++) {
            const merc_Slot &v = sl.slot[k];
            unsigned n = v.index;

            if (sent_value(sl.kind) == merc_Slots_Kind_BACKPACK && n < (unsigned)MAXINV) {
                client().world.pl.item[n] = (short)v.sprite;
                client().world.pl.item_p[n] = (short)v.placement;
            } else if (sent_value(sl.kind) == merc_Slots_Kind_WORN && n < (unsigned)MAXWORN) {
                client().world.pl.worn[n] = (short)v.sprite;
                client().world.pl.worn_p[n] = (short)v.placement;
            } else if (sent_value(sl.kind) == merc_Slots_Kind_SPELL && n < (unsigned)MAXSPELL) {
                client().world.pl.spell[n] = (short)v.sprite;
                /* the server counts: this many ticks from now (a count too long for a day is cut) */
                client().world.pl.spell_end[n] = client().world.ticker + (int)min(v.ticks_left, 24u * 3600u * TICKS);
                client().world.pl.spell_duration[n] = (int)min(v.duration, 24u * 3600u * TICKS);
                client().world.pl.spell_perm[n] = v.permanent;
            } else {
                xlog(0, "Invalid slot in a message");
            }
        }
    } else if (message.which_body == merc_Envelope_hand_tag) {
        client().item_tip.forget();
        client().world.pl.citem = (short)message.body.hand.sprite;
        client().world.pl.citem_p = (short)message.body.hand.placement;
        client().world.pl.citem_money = message.body.hand.money;
    } else if (message.which_body == merc_Envelope_status_tag) {
        const merc_Status &st = message.body.status;

        if (st.has_a_hp) {
            client().world.pl.a_hp = (unsigned short)st.a_hp;
        }
        if (st.has_a_end) {
            client().world.pl.a_end = (unsigned short)st.a_end;
        }
        if (st.has_a_mana) {
            client().world.pl.a_mana = (unsigned short)st.a_mana;
        }
        if (st.has_dir) {
            client().world.pl.dir = (unsigned char)st.dir;
        }
        if (st.has_load) {
            client().world.load = st.load;
        }
        if (st.has_points) {
            client().world.pl.points = st.points.points;
            client().world.pl.points_tot = st.points.total;
            client().world.pl.kindred = st.points.kindred;
        }
        if (st.has_wealth) {
            client().world.pl.gold = st.wealth.gold;
            client().world.pl.armor = st.wealth.armor;
            client().world.pl.weapon = st.wealth.weapon;
        }
        if (st.has_target) {
            client().world.pl.attack_cn = (unsigned short)st.target.attack_cn;
            client().world.pl.goto_x = (unsigned short)st.target.goto_x;
            client().world.pl.goto_y = (unsigned short)st.target.goto_y;
            client().world.pl.misc_action = (unsigned short)st.target.misc_action;
            client().world.pl.misc_target1 = (unsigned short)st.target.misc_target1;
            client().world.pl.misc_target2 = (unsigned short)st.target.misc_target2;
        }
    } else if (message.which_body == merc_Envelope_play_sound_tag) {
        char name[80];
        const merc_PlaySound &ps = message.body.play_sound;

        snprintf(name, sizeof(name), "sfx/%d.wav", (int)ps.sample);
        app().sound->play(name, ps.volume, -ps.pan);
    } else if (message.which_body == merc_Envelope_look_at_tag) {
        const merc_LookAt &l = message.body.look_at;
        look &t = client().net.tmplook;

        for (unsigned w = 0; w < l.worn_count && w < 14; w++) {
            t.worn[w] = (unsigned short)l.worn[w];
        }
        t.autoflag = l.quiet;
        t.sprite = (unsigned short)l.sprite;
        t.points = l.points;
        t.hp = l.hp;
        t.end = (unsigned short)l.end;
        t.a_hp = (unsigned short)l.a_hp;
        t.a_end = (unsigned short)l.a_end;
        t.nr = (unsigned short)(l.cn | (l.depot ? 0x8000 : 0));
        t.id = (unsigned short)l.id;
        t.mana = (unsigned short)l.mana;
        t.a_mana = (unsigned short)l.a_mana;
        t.extended = l.extended;
        t.pl_price = l.pl_price;
        memset(t.name, 0, 16);
        memcpy(t.name, l.name, strnlen(l.name, 15));
        look_shown();
    } else if (message.which_body == merc_Envelope_look_slots_tag) {
        const merc_LookSlots &l = message.body.look_slots;
        unsigned n = l.first;

        client().item_tip.forget(); /* the shop, loot or depot window has new contents */
        for (unsigned k = 0; k < l.slot_count && n < (unsigned)MAXSHOP; k++, n++) {
            client().net.tmplook.item[n] = (unsigned short)l.slot[k].sprite;
            client().net.tmplook.price[n] = l.slot[k].price;
        }
        look_slots_done((int)n);
    } else if (message.which_body == merc_Envelope_item_info_tag) {
        client().item_tip.received(message.body.item_info);
    } else if (message.which_body == merc_Envelope_log_tag) {
        const merc_Log &log = message.body.log;

        log_piece(log.text, (int)strnlen(log.text, sizeof(log.text)), (int)log.font & 3, !log.more);
    }
    return size;
}

int sv_cmd(unsigned char *buf)
{
    if (buf[0] != SV_PROTO) {
        xlog(0, "Unknown SV: %d", buf[0]);
        return -1;
    }
    return sv_message(buf);
}
