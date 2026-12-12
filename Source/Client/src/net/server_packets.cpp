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

/* SV_SETCHAR_NAME1..3: the name in 15, 15 and 10 bytes; the last also
   tells the race and keeps the name and race in merc.dat */
void sv_setchar_name(unsigned char *buf, int part)
{
    DEBUG("SV SETCHAR NAME");
    if (part < 2) {
        memcpy(client().world.pl.name + part * 15, buf + 1, 15);
        return;
    }
    memcpy(client().world.pl.name + 30, buf + 1, 10);
    strcpy(client().settings.okey.name, client().world.pl.name);
    client().settings.okey.race = get_u32(buf + 11);
    client().settings.save();
}

void sv_setchar_mode(unsigned char *buf)
{
    DEBUG("SV SETCHAR MODE");
    client().world.pl.mode = buf[1];
}

void sv_setchar_hp(unsigned char *buf)
{
    DEBUG("SV SETCHAR HP");
    client().world.pl.hp[0] = get_u16(buf + 1);
    client().world.pl.hp[1] = get_u16(buf + 3);
    client().world.pl.hp[2] = get_u16(buf + 5);
    client().world.pl.hp[3] = get_u16(buf + 7);
    client().world.pl.hp[4] = get_u16(buf + 9);
    client().world.pl.hp[5] = get_u16(buf + 11);
}

void sv_setchar_endur(unsigned char *buf)
{
    DEBUG("SV SETCHAR ENDUR");
    client().world.pl.end[0] = get_s16(buf + 1);
    client().world.pl.end[1] = get_s16(buf + 3);
    client().world.pl.end[2] = get_s16(buf + 5);
    client().world.pl.end[3] = get_s16(buf + 7);
    client().world.pl.end[4] = get_s16(buf + 9);
    client().world.pl.end[5] = get_s16(buf + 11);
}

void sv_setchar_mana(unsigned char *buf)
{
    DEBUG("SV SETCHAR MANA");
    client().world.pl.mana[0] = get_s16(buf + 1);
    client().world.pl.mana[1] = get_s16(buf + 3);
    client().world.pl.mana[2] = get_s16(buf + 5);
    client().world.pl.mana[3] = get_s16(buf + 7);
    client().world.pl.mana[4] = get_s16(buf + 9);
    client().world.pl.mana[5] = get_s16(buf + 11);
}

void sv_setchar_attrib(unsigned char *buf)
{
    int n;
    DEBUG("SV SETCHAR ATTRIB");

    n = buf[1];
    if (n < 0 || n > 4) {
        return;
    }

    client().world.pl.attrib[n][0] = buf[2];
    client().world.pl.attrib[n][1] = buf[3];
    client().world.pl.attrib[n][2] = buf[4];
    client().world.pl.attrib[n][3] = buf[5];
    client().world.pl.attrib[n][4] = buf[6];
    client().world.pl.attrib[n][5] = buf[7];
}

void sv_setchar_skill(unsigned char *buf)
{
    int n;

    DEBUG("SV SETCHAR SKILL");

    n = buf[1];
    if (n < 0 || n >= MAXSKILL) {
        return;
    }

    client().world.pl.skill[n][0] = buf[2];
    client().world.pl.skill[n][1] = buf[3];
    client().world.pl.skill[n][2] = buf[4];
    client().world.pl.skill[n][3] = buf[5];
    client().world.pl.skill[n][4] = buf[6];
    client().world.pl.skill[n][5] = buf[7];

    sort_skills();
}

void sv_setchar_ahp(unsigned char *buf)
{
    DEBUG("SV SETCHAR AHP");
    client().world.pl.a_hp = get_u16(buf + 1);
}

void sv_setchar_aend(unsigned char *buf)
{
    DEBUG("SV SETCHAR AEND");
    client().world.pl.a_end = get_u16(buf + 1);
}

void sv_setchar_amana(unsigned char *buf)
{
    DEBUG("SV SETCHAR AMAANA");
    client().world.pl.a_mana = get_u16(buf + 1);
}

void sv_setchar_dir(unsigned char *buf)
{
    DEBUG("SV SETCHAR DIR");
    client().world.pl.dir = *(unsigned char *)(buf + 1);
}

void sv_setchar_pts(unsigned char *buf)
{
    DEBUG("SV SETCHAR PTS");
    client().world.pl.points = get_u32(buf + 1);
    client().world.pl.points_tot = get_u32(buf + 5);
    client().world.pl.kindred = get_u32(buf + 9);
}

void sv_setchar_gold(unsigned char *buf)
{
    DEBUG("SV SETCHAR GOLD");
    client().world.pl.gold = get_u32(buf + 1);
    client().world.pl.armor = get_u32(buf + 5);
    client().world.pl.weapon = get_u32(buf + 9);
}

void sv_setchar_item(unsigned char *buf)
{
    int n;
    DEBUG("SV SETCHAR ITEM");

    n = get_u32(buf + 1);
    if (n < 0 || n >= MAXINV) {
        xlog(0, "Invalid setchar item");
        return; /* the slot named a place outside pl.item[] */
    }
    client().world.pl.item[n] = get_s16(buf + 5);
    client().world.pl.item_p[n] = get_s16(buf + 7);

    //  xlog("SV SETCHAR ITEM (%d,%d,%d)",get_u32(buf+1),get_s16(buf+5),get_s16(buf+7));
}

void sv_setchar_worn(unsigned char *buf)
{
    int n;
    DEBUG("SV SETCHAR WORN");

    n = get_u32(buf + 1);
    if (n < 0 || n >= MAXWORN) {
        xlog(0, "Invalid setchar worn");
        return; /* the slot named a place outside pl.worn[] */
    }
    client().world.pl.worn[n] = get_s16(buf + 5);
    client().world.pl.worn_p[n] = get_s16(buf + 7);
}

void sv_setchar_spell(unsigned char *buf)
{
    int n;
    DEBUG("SV SETCHAR SPELL");

    n = get_u32(buf + 1);
    if (n < 0 || n >= MAXSPELL) {
        xlog(0, "Invalid setchar spell");
        return; /* the slot named a place outside pl.spell[] */
    }
    client().world.pl.spell[n] = get_s16(buf + 5);
    client().world.pl.active[n] = get_s16(buf + 7);
}

void sv_setchar_obj(unsigned char *buf)
{
    DEBUG("SV SETCHAR OBJ");

    client().world.pl.citem = get_s16(buf + 1);
    client().world.pl.citem_p = get_s16(buf + 3);

    //  xlog("SV SETCHAR OBJ (%d,%d)",get_s16(buf+1),get_s16(buf+3));
}

int sv_setmap(unsigned char *buf, int off)
{
    int n, p;

    DEBUG("SV SETMAP");

    if (off) {
        n = client().net.lastn + off;
        p = 2;
    } else {
        n = get_u16(buf + 2);
        p = 4;
    }

    if (n < 0 || n >= TILEX * TILEY) {
        xlog(0, "corrupt setmap!");
        return -1;
    }

    client().net.lastn = n;
    if (!buf[1]) {
        DEBUG("Warning: no flags in setmap!");
        return -1;
    }

    if (buf[1] & 1) {
        client().world.map[n].ba_sprite = get_u16(buf + p);
        p += 2;
    }
    if (buf[1] & 2) {
        client().world.map[n].flags = get_u32(buf + p);
        p += 4;
    }
    if (buf[1] & 4) {
        client().world.map[n].flags2 = get_u32(buf + p);
        p += 4;
    }
    if (buf[1] & 8) {
        client().world.map[n].it_sprite = get_u16(buf + p);
        p += 2;
    }
    if (buf[1] & 16) {
        client().world.map[n].it_status = *(unsigned char *)(buf + p);
        p += 1;
    }
    if (buf[1] & 32) {
        client().world.map[n].ch_sprite = get_u16(buf + p);
        p += 2;
        client().world.map[n].ch_status = *(unsigned char *)(buf + p);
        p += 1;
        client().world.map[n].ch_stat_off = *(unsigned char *)(buf + p);
        if (client().world.map[n].ch_stat_off > 10) { /* engine.cpp's stattab has 11 (the server sends 0..10) */
            client().world.map[n].ch_stat_off = 0;
        }
        p += 1;
    }
    if (buf[1] & 64) {
        client().world.map[n].ch_nr = get_u16(buf + p);
        p += 2;
        client().world.map[n].ch_id = get_u16(buf + p);
        p += 2;
        client().world.map[n].ch_speed = *(unsigned char *)(buf + p);
        if (client().world.map[n].ch_speed > 19) { /* engine.cpp's speedtab has 20 rows (the server sends 0..19) */
            client().world.map[n].ch_speed = 0;
        }
        p += 1;
    }
    if (buf[1] & 128) {
        client().world.map[n].ch_proz = *(unsigned char *)(buf + p);
        p += 1;
    }
    return p;
}

int sv_setmap3(unsigned char *buf, int cnt)
{
    int n, m, p;
    unsigned char tmp;

    //printf("cnt=%d, ",cnt);
    DEBUG("SV SETMAP3");

    n = (get_u16(buf + 1)) & 2047;
    tmp = (get_u16(buf + 1)) >> 12;
    if (n < 0 || n >= TILEX * TILEY) {
        xlog(0, "corrupt setmap3!");
        return -1;
    }

    client().world.map[n].light = tmp;

    for (m = n + 2, p = 3; m < n + cnt + 2; m += 2, p++) {
        if (m < TILEX * TILEY) {
            tmp = *(unsigned char *)(buf + p);

            client().world.map[m].light = (unsigned char)(tmp & 15);
            client().world.map[m - 1].light = (unsigned char)(tmp >> 4);
        }
    }

    return p;
}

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

void sv_setorigin(unsigned char *buf)
{
    DEBUG("SV SETORIGIN");

    set_origin(get_s16(buf + 1), get_s16(buf + 3));
}

void sv_tick(unsigned char *buf)
{
    DEBUG2("SV TICK");
    client().world.ctick = *(unsigned char *)(buf + 1);
    if (client().world.ctick > 19) { /* the column of engine.cpp's speedtab (the server counts 0..19) */
        client().world.ctick = 0;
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

void sv_log(unsigned char *buf, int font)
{
    DEBUG("SV LOG");

    log_piece((const char *)buf + 1, 15, font, false);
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

void sv_look1(unsigned char *buf)
{
    DEBUG("SV LOOK1");

    client().net.tmplook.worn[0] = get_u16(buf + 1);
    client().net.tmplook.worn[2] = get_u16(buf + 3);
    client().net.tmplook.worn[3] = get_u16(buf + 5);
    client().net.tmplook.worn[5] = get_u16(buf + 7);
    client().net.tmplook.worn[6] = get_u16(buf + 9);
    client().net.tmplook.worn[7] = get_u16(buf + 11);
    client().net.tmplook.worn[8] = get_u16(buf + 13);
    client().net.tmplook.autoflag = *(unsigned char *)(buf + 15);
}

void sv_look2(unsigned char *buf)
{
    DEBUG("SV LOOK2");

    client().net.tmplook.worn[9] = get_u16(buf + 1);   // 1 2
    client().net.tmplook.sprite = get_u16(buf + 3);    // 3 4
    client().net.tmplook.points = get_u32(buf + 5);    // 5 6 7 8
    client().net.tmplook.hp = get_u32(buf + 9);        //9 10 11 12
    client().net.tmplook.worn[10] = get_u16(buf + 13); // 13 14
}

void sv_look3(unsigned char *buf)
{
    DEBUG("SV LOOK3");

    client().net.tmplook.end = get_u16(buf + 1);
    client().net.tmplook.a_hp = get_u16(buf + 3);
    client().net.tmplook.a_end = get_u16(buf + 5);
    client().net.tmplook.nr = get_u16(buf + 7);
    client().net.tmplook.id = get_u16(buf + 9);
    client().net.tmplook.mana = get_u16(buf + 11);
    client().net.tmplook.a_mana = get_u16(buf + 13);
}

void sv_look4(unsigned char *buf)
{
    DEBUG("SV LOOK4");

    client().net.tmplook.worn[1] = get_u16(buf + 1);
    client().net.tmplook.worn[4] = get_u16(buf + 3);
    client().net.tmplook.extended = buf[5];
    client().net.tmplook.pl_price = get_u32(buf + 6);
    client().net.tmplook.worn[11] = get_u16(buf + 10);
    client().net.tmplook.worn[12] = get_u16(buf + 12);
    client().net.tmplook.worn[13] = get_u16(buf + 14);
}

void sv_look5(unsigned char *buf)
{
    int n;

    DEBUG("SV LOOK5");

    for (n = 0; n < 15; n++) {
        client().net.tmplook.name[n] = buf[n + 1];
    }
    client().net.tmplook.name[15] = 0;
    look_shown();
}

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

void sv_look6(unsigned char *buf)
{
    int n, s;

    DEBUG("SV LOOK6");

    s = buf[1];

    for (n = s; n < min(MAXSHOP, s + 2); n++) {
        client().net.tmplook.item[n] = get_u16(buf + 2 + (n - s) * 6);
        client().net.tmplook.price[n] = get_u32(buf + 4 + (n - s) * 6);
    }
    look_slots_done(n);
}

/* the slots up to `end` have arrived: the last of the window opens the shop */
static void look_slots_done(int end)
{
    if (end == MAXSHOP) {
        client().world.show_shop = 1;
        client().world.shop = client().net.tmplook;
    }
}

void sv_settarget(unsigned char *buf)
{
    DEBUG("SV SETTARGET");

    client().world.pl.attack_cn = get_u16(buf + 1);
    client().world.pl.goto_x = get_u16(buf + 3);
    client().world.pl.goto_y = get_u16(buf + 5);
    client().world.pl.misc_action = get_u16(buf + 7);
    client().world.pl.misc_target1 = get_u16(buf + 9);
    client().world.pl.misc_target2 = get_u16(buf + 11);
}

void sv_playsound(unsigned char *buf)
{
    int nr, vol, pan;
    char name[80];

    DEBUG("SV PLAYSOUND");

    nr = get_u32(buf + 1);
    vol = get_s32(buf + 5);
    pan = get_s32(buf + 9);

    //  xlog(1,"sample=%d, pan=%d, vol=%d",nr,pan,vol);

    sprintf(name, "sfx/%d.wav", nr);
    app().sound->play(name, vol, -pan); // add flag to reverse channels!!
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

void sv_exit(unsigned char *buf)
{
    DEBUG("SV EXIT");

    exit_for(get_u32(buf + 1));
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
        message.body.login_result.status == merc_LoginResult_Status_STATUS_REFUSED) {
        exit_for((int)message.body.login_result.exit_reason);
    } else if (message.which_body == merc_Envelope_tiles_tag) {
        const merc_Tiles &ts = message.body.tiles;

        for (unsigned k = 0; k < ts.tile_count; k++) {
            const merc_Tile &t = ts.tile[k];

            if (t.index >= (unsigned)(TILEX * TILEY)) {
                xlog(0, "corrupt tile!");
                continue;
            }
            struct cmap &m = client().world.map[t.index];

            if (t.has_ba_sprite) {
                m.ba_sprite = (unsigned short)t.ba_sprite;
            }
            if (t.has_flags) {
                m.flags = t.flags;
            }
            if (t.has_flags2) {
                m.flags2 = t.flags2;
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
            if (t.has_light) {
                m.light = (unsigned char)(t.light & 15);
            }
        }
    } else if (message.which_body == merc_Envelope_scroll_tag) {
        if (message.body.scroll.direction < 8) {
            sv_scroll((int)message.body.scroll.direction);
        }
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

        for (unsigned k = 0; k < st.stat_count; k++) {
            const merc_StatValue &v = st.stat[k];
            unsigned n = v.index;

            if (v.value_count != 6) {
                continue;
            }
            switch (st.kind) {
            case merc_Stats_Kind_ATTRIBUTE:
                if (n < 5) {
                    for (int m = 0; m < 6; m++) {
                        client().world.pl.attrib[n][m] = (unsigned char)v.value[m];
                    }
                }
                break;
            case merc_Stats_Kind_SKILL:
                if (n < (unsigned)MAXSKILL) {
                    for (int m = 0; m < 6; m++) {
                        client().world.pl.skill[n][m] = (unsigned char)v.value[m];
                    }
                    sort_skills();
                }
                break;
            case merc_Stats_Kind_HP:
                for (int m = 0; m < 6; m++) {
                    client().world.pl.hp[m] = (unsigned short)v.value[m];
                }
                break;
            case merc_Stats_Kind_ENDURANCE:
                for (int m = 0; m < 6; m++) {
                    client().world.pl.end[m] = (short)v.value[m];
                }
                break;
            case merc_Stats_Kind_MANA:
                for (int m = 0; m < 6; m++) {
                    client().world.pl.mana[m] = (short)v.value[m];
                }
                break;
            }
        }
    } else if (message.which_body == merc_Envelope_slots_tag) {
        const merc_Slots &sl = message.body.slots;

        for (unsigned k = 0; k < sl.slot_count; k++) {
            const merc_Slot &v = sl.slot[k];
            unsigned n = v.index;

            if (sl.kind == merc_Slots_Kind_BACKPACK && n < (unsigned)MAXINV) {
                client().world.pl.item[n] = (short)v.sprite;
                client().world.pl.item_p[n] = (short)v.extra;
            } else if (sl.kind == merc_Slots_Kind_WORN && n < (unsigned)MAXWORN) {
                client().world.pl.worn[n] = (short)v.sprite;
                client().world.pl.worn_p[n] = (short)v.extra;
            } else if (sl.kind == merc_Slots_Kind_SPELL && n < (unsigned)MAXSPELL) {
                client().world.pl.spell[n] = (short)v.sprite;
                client().world.pl.active[n] = (short)v.extra;
            } else {
                xlog(0, "Invalid slot in a message");
            }
        }
    } else if (message.which_body == merc_Envelope_hand_tag) {
        client().world.pl.citem = (short)message.body.hand.sprite;
        client().world.pl.citem_p = (short)message.body.hand.extra;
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

        for (unsigned k = 0; k < l.slot_count && n < (unsigned)MAXSHOP; k++, n++) {
            client().net.tmplook.item[n] = (unsigned short)l.slot[k].sprite;
            client().net.tmplook.price[n] = l.slot[k].price;
        }
        look_slots_done((int)n);
    } else if (message.which_body == merc_Envelope_log_tag) {
        const merc_Log &log = message.body.log;

        log_piece(log.text, (int)strnlen(log.text, sizeof(log.text)), (int)log.font & 3, !log.more);
    }
    return size;
}

void sv_load(unsigned char *buf)
{
    DEBUG("SV LOAD");

    client().world.load = get_u32(buf + 1);
}

void sv_unique(unsigned char *buf)
{
    DEBUG("SV UNIQUE");

    client().net.unique1 = get_u32(buf + 1);
    client().net.unique2 = get_u32(buf + 5);
    client().net.save_unique();
}

int sv_ignore(unsigned char *buf)
{
    int size, d;

    size = get_u32(buf + 1);
    if (size < 5) {
        /* shorter than its own head: the parser would stay in place (0:
           tick_do loops forever) or step back before the tick (negative) */
        return -1;
    }
    client().net.ignore_got += size;

    if (!client().net.ignore_start) {
        client().net.ignore_start = time(NULL);
    }

    if (client().net.ignore_cnt++ > 16) {
        client().net.ignore_cnt = 0;
        d = time(NULL) - client().net.ignore_start;
        if (d == 0) {
            d = 1;
        }

        xlog(3, "ignore=%d, client().net.ignore_got=%d, tps=%.2fK/s", size, client().net.ignore_got,
             (double)client().net.ignore_got / d / 1024.0);
    }

    return size;
}

namespace {

/* One kind of server packet: how long it is and what it does. A fixed
   length is what the parser steps over after apply; length 0 means apply
   returns it (-1: broken, the tick stops). arg tells packets that share a
   procedure apart (the name's part, the log's font, the scroll's direction,
   the light packet's tile count). */
struct PacketKind {
    int length;
    int (*apply)(unsigned char *buf, int arg);
};

template <void (*F)(unsigned char *)> int plain(unsigned char *buf, int)
{
    F(buf);
    return 0;
}

constexpr PacketKind setchar_name{16, [](unsigned char *buf, int part) {
                                      sv_setchar_name(buf, part);
                                      return 0;
                                  }};
constexpr PacketKind setchar_mode{2, plain<sv_setchar_mode>};
constexpr PacketKind setchar_attrib{8, plain<sv_setchar_attrib>};
constexpr PacketKind setchar_skill{8, plain<sv_setchar_skill>};
constexpr PacketKind setchar_hp{13, plain<sv_setchar_hp>};
constexpr PacketKind setchar_endur{13, plain<sv_setchar_endur>};
constexpr PacketKind setchar_mana{13, plain<sv_setchar_mana>};
constexpr PacketKind setchar_ahp{3, plain<sv_setchar_ahp>};
constexpr PacketKind setchar_aend{3, plain<sv_setchar_aend>};
constexpr PacketKind setchar_amana{3, plain<sv_setchar_amana>};
constexpr PacketKind setchar_dir{2, plain<sv_setchar_dir>};
constexpr PacketKind setchar_pts{13, plain<sv_setchar_pts>};
constexpr PacketKind setchar_gold{13, plain<sv_setchar_gold>};
constexpr PacketKind setchar_item{9, plain<sv_setchar_item>};
constexpr PacketKind setchar_worn{9, plain<sv_setchar_worn>};
constexpr PacketKind setchar_spell{9, plain<sv_setchar_spell>};
constexpr PacketKind setchar_obj{5, plain<sv_setchar_obj>};
constexpr PacketKind setorigin{5, plain<sv_setorigin>};
constexpr PacketKind tick{2, plain<sv_tick>};
constexpr PacketKind look1{16, plain<sv_look1>};
constexpr PacketKind look2{16, plain<sv_look2>};
constexpr PacketKind look3{16, plain<sv_look3>};
constexpr PacketKind look4{16, plain<sv_look4>};
constexpr PacketKind look5{16, plain<sv_look5>};
constexpr PacketKind look6{16, plain<sv_look6>};
constexpr PacketKind settarget{13, plain<sv_settarget>};
constexpr PacketKind playsound{13, plain<sv_playsound>};
constexpr PacketKind exit_packet{16, plain<sv_exit>};
constexpr PacketKind load{5, plain<sv_load>};
constexpr PacketKind unique{9, plain<sv_unique>};
constexpr PacketKind setmap3{0, [](unsigned char *buf, int cnt) { return sv_setmap3(buf, cnt); }};
constexpr PacketKind log_line{16, [](unsigned char *buf, int font) {
                                  sv_log(buf, font);
                                  return 0;
                              }};
constexpr PacketKind scroll{1, [](unsigned char *, int dir) {
                                sv_scroll(dir);
                                return 0;
                            }};
constexpr PacketKind ignore{0, [](unsigned char *buf, int) { return sv_ignore(buf); }};
constexpr PacketKind message{0, [](unsigned char *buf, int) { return sv_message(buf); }};

struct PacketEntry {
    uint8_t code;
    const PacketKind &kind;
    int arg;
};

/* every code the game loop applies (SV_SETMAP and its flag codes, 128 and
   up, are sv_setmap's; the login's packets are so_login's) */
constexpr PacketEntry packet_list[] = {
        {SV_SETCHAR_NAME1, setchar_name, 0},
        {SV_SETCHAR_NAME2, setchar_name, 1},
        {SV_SETCHAR_NAME3, setchar_name, 2},
        {SV_SETCHAR_MODE, setchar_mode, 0},
        {SV_SETCHAR_ATTRIB, setchar_attrib, 0},
        {SV_SETCHAR_SKILL, setchar_skill, 0},
        {SV_SETCHAR_HP, setchar_hp, 0},
        {SV_SETCHAR_ENDUR, setchar_endur, 0},
        {SV_SETCHAR_MANA, setchar_mana, 0},
        {SV_SETCHAR_AHP, setchar_ahp, 0},
        {SV_SETCHAR_AEND, setchar_aend, 0},
        {SV_SETCHAR_AMANA, setchar_amana, 0},
        {SV_SETCHAR_DIR, setchar_dir, 0},
        {SV_SETCHAR_PTS, setchar_pts, 0},
        {SV_SETCHAR_GOLD, setchar_gold, 0},
        {SV_SETCHAR_ITEM, setchar_item, 0},
        {SV_SETCHAR_WORN, setchar_worn, 0},
        {SV_SETCHAR_SPELL, setchar_spell, 0},
        {SV_SETCHAR_OBJ, setchar_obj, 0},
        {SV_SETMAP3, setmap3, 26},
        {SV_SETMAP4, setmap3, 0},
        {SV_SETMAP5, setmap3, 2},
        {SV_SETMAP6, setmap3, 6},
        {SV_SETORIGIN, setorigin, 0},
        {SV_TICK, tick, 0},
        {SV_LOG0, log_line, 0},
        {SV_LOG1, log_line, 1},
        {SV_LOG2, log_line, 2},
        {SV_LOG3, log_line, 3},
        {SV_SCROLL_RIGHT, scroll, 0},
        {SV_SCROLL_LEFT, scroll, 1},
        {SV_SCROLL_DOWN, scroll, 2},
        {SV_SCROLL_UP, scroll, 3},
        {SV_SCROLL_LEFTUP, scroll, 4},
        {SV_SCROLL_LEFTDOWN, scroll, 5},
        {SV_SCROLL_RIGHTUP, scroll, 6},
        {SV_SCROLL_RIGHTDOWN, scroll, 7},
        {SV_LOOK1, look1, 0},
        {SV_LOOK2, look2, 0},
        {SV_LOOK3, look3, 0},
        {SV_LOOK4, look4, 0},
        {SV_LOOK5, look5, 0},
        {SV_LOOK6, look6, 0},
        {SV_SETTARGET, settarget, 0},
        {SV_PLAYSOUND, playsound, 0},
        {SV_EXIT, exit_packet, 0},
        {SV_LOAD, load, 0},
        {SV_UNIQUE, unique, 0},
        {SV_IGNORE, ignore, 0},
        {SV_PROTO, message, 0},
};

/* the entries by code; a code nobody listed is null */
struct PacketTable {
    const PacketEntry *by_code[256] = {};
    constexpr PacketTable()
    {
        for (const PacketEntry &e : packet_list) {
            by_code[e.code] = &e;
        }
    }
};
constexpr PacketTable packet_table;

} // namespace

int sv_cmd(unsigned char *buf)
{
    if (buf[0] & SV_SETMAP) {
        return sv_setmap(buf, buf[0] & ~SV_SETMAP);
    }

    const PacketEntry *e = packet_table.by_code[buf[0]];
    if (!e) {
        xlog(0, "Unknown SV: %d", buf[0]);
        return -1;
    }
    const int ret = e->kind.apply(buf, e->arg);
    return e->kind.length ? e->kind.length : ret;
}
