/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Logging in and out (game/session/login_flow.h): moved from tick.cpp (and the
   queue, cap/set_cap, from helper.cpp) with the bodies unchanged. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "app/game.h"
#include "core/server.h"
#include "game/items/item_data.h"
#include "net/connection.h"
#include "game/session/login_flow.h"
#include "storage/storage.h"
#include "app/game_log.h"
#include "game/god/god.h"
#include "Common/envelope.h"
#include "app/game_net.h"

static const char intro_msg1[] = {
        "Welcome to openMerc, based on the Mercenaries of Astonia engine by Daniel Brockhaus, my friend!\n"};
static const char intro_msg2[] = {"May your visit here be... interesting.\n"};

static const char intro_msg3[] = {"\n"};
static const char intro_msg4[] = {"Use #help (or /help) to get a listing of the text commands.\n"};
//static char intro_msg4[]={"WARNING: Lag scrolls will only work if used not later than four minutes after lagging out!\n"};

static char secret[257] = {"\
Ifhjf64hH8sa,-#39ddj843tvxcv0434dvsdc40G#34Trefc349534Y5#34trecerr943\
5#erZt#eA534#5erFtw#Trwec,9345mwrxm gerte-534lMIZDN(/dn8sfn8&DBDB/D&s\
8efnsd897)DDzD'D'D''Dofs,t0943-rg-gdfg-gdf.t,e95.34u.5retfrh.wretv.56\
9v4#asf.59m(D)/ND/DDLD;gd+dsa,fw9r,x  OD(98snfsfa"};

unsigned int xcrypt(unsigned int val)
{
    unsigned int res = 0;

    res += (unsigned int)(secret[val & 255]);
    res += (unsigned int)(secret[(val >> 8) & 255]) << 8;
    res += (unsigned int)(secret[(val >> 16) & 255]) << 16;
    res += (unsigned int)(secret[(val >> 24) & 255]) << 24;

    res ^= 0x5a7ce52e;

    return res;
}

namespace {

/* one framed message to the client: as it is before the game has started,
   in the tick's frame while the client plays */
void send_message(Connection &c, const merc_Envelope &e, bool in_frame)
{
    unsigned char buf[ENVELOPE_HEADER + ENVELOPE_MAX];
    size_t n = envelope_encode(e, SV_PROTO, buf, sizeof(buf));

    if (!n) {
        plog(c.nr(), "A message does not fit the frame");
        return;
    }
    if (in_frame) {
        xsend(c.nr(), buf, (int)n);
    } else {
        csend(c.nr(), buf, (int)n);
    }
}

merc_Envelope result_message(merc_LoginResult_Status status, const Connection &c)
{
    merc_Envelope e = merc_Envelope_init_zero;

    e.which_body = merc_Envelope_login_result_tag;
    e.body.login_result.status = status;
    e.body.login_result.unique_id = c.unique;
    return e;
}

/* the challenge (the framed one carries the message of the day) */
void send_challenge(Connection &c)
{
    if (!c.proto) {
        unsigned char buf[16] = {};

        buf[0] = SV_CHALLENGE;
        put_u32(buf + 1, c.challenge);
        csend(c.nr(), buf, 16);
        return;
    }
    merc_Envelope e = merc_Envelope_init_zero;
    size_t n = strnlen(game().motd.get(), sizeof(e.body.challenge.motd) - 1);

    e.which_body = merc_Envelope_challenge_tag;
    e.body.challenge.challenge = c.challenge;
    memcpy(e.body.challenge.motd, game().motd.get(), n);
    send_message(c, e, false);
}

/* the message of the day as eight packets after the challenge (the framed
   login has it in the challenge) */
void send_motd(Connection &c)
{
    if (!c.proto) {
        game().motd.send(c.nr());
    }
}

/* the server is full: the place in the queue */
void send_queued(Connection &c, int place)
{
    if (!c.proto) {
        unsigned char buf[16] = {};

        buf[0] = SV_CAP;
        put_u32(buf + 1, place);
        put_u32(buf + 5, c.prio);
        csend(c.nr(), buf, 16);
        return;
    }
    merc_Envelope e = result_message(merc_LoginResult_Status_STATUS_QUEUED, c);

    e.body.login_result.queue_place = place;
    e.body.login_result.queue_priority = c.prio;
    send_message(c, e, false);
}

/* a new character was made */
void send_new_player(Connection &c, int character, unsigned int pass1, unsigned int pass2)
{
    if (!c.proto) {
        unsigned char buf[16] = {};

        buf[0] = SV_NEWPLAYER;
        put_u32(buf + 1, character);
        put_u32(buf + 5, pass1);
        put_u32(buf + 9, pass2);
        put_u8(buf + 13, VERSION & 255);
        put_u8(buf + 14, (VERSION >> 8) & 255);
        put_u8(buf + 15, VERSION >> 16);
        csend(c.nr(), buf, 16);
        return;
    }
    merc_Envelope e = result_message(merc_LoginResult_Status_STATUS_NEW_CHARACTER, c);

    e.body.login_result.cn = character;
    e.body.login_result.pass1 = pass1;
    e.body.login_result.pass2 = pass2;
    e.body.login_result.server_version = VERSION;
    send_message(c, e, false);
}

/* an existing character is logged in */
void send_login_ok(Connection &c)
{
    if (!c.proto) {
        unsigned char buf[16] = {};

        buf[0] = SV_LOGIN_OK;
        put_u32(buf + 1, VERSION);
        csend(c.nr(), buf, 16);
        return;
    }
    merc_Envelope e = result_message(merc_LoginResult_Status_STATUS_OK, c);

    e.body.login_result.cn = c.usnr;
    e.body.login_result.server_version = VERSION;
    send_message(c, e, false);
}

/* the client is sent away (while it plays, inside the tick's frame) */
void send_exit(Connection &c, int reason)
{
    bool playing = c.state == LoginState::normal;

    if (!c.proto) {
        unsigned char buf[16] = {};

        buf[0] = SV_EXIT;
        put_u32(buf + 1, reason);
        if (playing) {
            xsend(c.nr(), buf, 16);
        } else {
            csend(c.nr(), buf, 16);
        }
        return;
    }
    merc_Envelope e = result_message(merc_LoginResult_Status_STATUS_REFUSED, c);

    e.body.login_result.exit_reason = reason;
    send_message(c, e, playing);
}

} // namespace

void LoginFlow::ask_new(Connection &c) const
{
    int tmp;

    tmp = RANDOM(0x3fffffff);
    if (tmp == 0) {
        tmp = 42;
    }

    c.challenge = tmp;
    c.state = LoginState::new_challenge;
    c.lasttick = globals()->ticker;

    send_challenge(c);
    send_motd(c);
}

void LoginFlow::ask_existing(Connection &c) const
{
    ask_existing(c, get_u32(c.inbuf + 1), get_u32(c.inbuf + 5), get_u32(c.inbuf + 9));
}

void LoginFlow::ask_existing(Connection &c, int number, unsigned int pass1, unsigned int pass2) const
{
    int tmp, cn = number;

    plog(c.nr(), "challenge_login");

    tmp = RANDOM(0x3fffffff);
    if (tmp == 0) {
        tmp = 42;
    }

    c.challenge = tmp;
    c.state = LoginState::login_challenge;
    c.lasttick = globals()->ticker;

    send_challenge(c);

    if (cn < 1 || cn >= MAXCHARS) {
        plog(c.nr(), "sent wrong cn %d in challenge login", cn);
        log_out(Character(0), c.nr(), LO_CHALLENGE);
        return;
    }
    c.usnr = cn;
    c.pass1 = pass1;
    c.pass2 = pass2;

    send_motd(c);
}

void LoginFlow::answer(Connection &c) const
{
    answer(c, get_u32(c.inbuf + 1), get_u32(c.inbuf + 5), get_u32(c.inbuf + 9));
}

void LoginFlow::answer(Connection &c, unsigned int tmp, unsigned int version, unsigned int race) const
{
    c.version = version;
    c.race = race;

    if (tmp != xcrypt(c.challenge)) {
        plog(c.nr(), "Challenge failed");
        log_out(Character(c.usnr), c.nr(), LO_CHALLENGE);
        return;
    }
    if (const LoginStep *s = login_step(c.state)) {
        s->answered(c);
    } else {
        plog(c.nr(), "Challenge reply at unexpected state");
    }

    plog(c.nr(), "Challenge ok");
}

void LoginFlow::answer_message(Connection &c, unsigned int answer_value) const
{
    answer(c, answer_value, c.version, c.race);
}

void LoginFlow::set_password(Connection &c, const char *text15) const
{
    int n, hash;

    memcpy(c.passwd, text15, 15);
    c.passwd[15] = 0;

    for (n = hash = 0; n < 15 && c.passwd[n]; n++) {
        hash ^= (c.passwd[n] << (n * 2));
    }

    plog(c.nr(), "Received passwd hash %u", hash);
}

void LoginFlow::set_unique(Connection &c, unsigned long long unique) const
{
    c.unique = unique;
    plog(c.nr(), "received unique %llX", c.unique);

    if (!c.unique) {
        globals()->unique++;
        c.unique = globals()->unique;

        if (!c.proto) { /* the framed login returns it in its result */
            char buf[16] = {};

            buf[0] = SV_UNIQUE;
            put_u64(buf + 1, c.unique);
            xsend(c.nr(), (unsigned char *)buf, 9);
        }

        plog(c.nr(), "sent unique %llX", c.unique);
    }
}

void LoginFlow::hello(Connection &c, const merc_Hello &h) const
{
    char password[15] = {};

    c.proto = true;
    if (h.protocol_version != (unsigned int)merc_Protocol_PROTOCOL_VERSION) {
        plog(c.nr(), "Client speaks protocol %u, not %d. Logout demanded", h.protocol_version,
             (int)merc_Protocol_PROTOCOL_VERSION);
        log_out(Character(0), c.nr(), LO_VERSION);
        return;
    }
    c.version = VERSION;
    c.race = h.race;

    if (h.password[0]) {
        memcpy(password, h.password, strnlen(h.password, sizeof(password)));
        set_password(c, password);
    }
    set_unique(c, h.unique_id);

    if (h.new_character) {
        ask_new(c);
    } else {
        ask_existing(c, h.cn, h.pass1, h.pass2);
    }
}

void LoginFlow::check_idle(Connection &c) const
{
    if (globals()->ticker - c.lasttick > minutes(1)) {
        plog(c.nr(), "Idle too long (protocol level)");
        log_out(Character(c.usnr), c.nr(), LO_IDLE);
    }
    if (c.state == LoginState::exit) {
        return;
    }

    if (globals()->ticker - c.lasttick2 > minutes(15)) {
        plog(c.nr(), "Idle too long (player level)");
        log_out(Character(c.usnr), c.nr(), LO_IDLE);
    }
}

void Player::add_net(unsigned int net) const
{
    Character cn = *this;
    int n, m;

    for (n = 80; n < 89; n++) {
        if ((cn->data[n] & 0x00ffffff) == (net & 0x00ffffff)) {
            break;
        }
    }

    for (m = n; m > 80; m--) {
        cn->data[m] = cn->data[m - 1];
    }

    cn->data[CHD_NET1ST] = net;
}

void LoginFlow::create_character(Connection &c) const
{
    int cn, temp, tmp;
    unsigned char buf[16] = {};

    if (c.version < MINVERSION) {
        plog(c.nr(), "Client too old (%X). Logout demanded", c.version);
        log_out(Character(0), c.nr(), LO_VERSION);
        return;
    }
    if (game().bans.is_banned(c.addr)) {
        plog(c.nr(), "Banned, sent away");
        log_out(Character(0), c.nr(), LO_KICKED);
        return;
    }
    if ((tmp = queue_place(Character(), c))) {
        plog(c.nr(), "Reached player cap, returned queue place %d, prio=%d", tmp, c.prio);

        send_queued(c, tmp);

        c.state = LoginState::newcap;
        c.lasttick = globals()->ticker;
        c.lasttick2 = globals()->ticker;
        return;
    }
    temp = c.race;
    if (temp != CT_MERCENARY_M && temp != CT_TEMPLAR_M && temp != CT_HARAKIM_M && temp != CT_MERCENARY_F &&
        temp != CT_TEMPLAR_F && temp != CT_HARAKIM_F) {
        temp = 2;
    }

    cn = Character::create(temp, 1).nr();
    Character ch(cn);
    ch->player = c.nr();

    ch->temple_x = ch->tavern_x = HOME_MERCENARY_X;
    ch->temple_y = ch->tavern_y = HOME_MERCENARY_Y;

    ch->points = 0;
    ch->points_tot = 0;
    ch->luck = 205;

    globals()->players_created++;

    if (!ch.place_near(ch->temple_x, ch->temple_y, ch->temple_x, ch->temple_y)) {
        if (!ch.place_near(ch->temple_x + 3, ch->temple_y, ch->temple_x, ch->temple_y)) {
            if (!ch.place_near(ch->temple_x, ch->temple_y + 3, ch->temple_x, ch->temple_y)) {
                plog(c.nr(), "plr_newlogin(): could not drop new character");
                log_out(ch, c.nr(), LO_NOROOM);
                ch->used = 0;
                return;
            }
        }
    }

    ch->creation_date = merc_time();
    ch->login_date = merc_time();
    ch->flags |= CF_NEWUSER | CF_PLAYER;
    ch->addr = c.addr;
    ch.as_player().add_net(ch->addr); /* a player logging in */
    ch->mode = 1;
    ch.update();

    c.usnr = cn;
    c.pass1 = ch->pass1;
    c.pass2 = ch->pass2;

    send_new_player(c, cn, ch->pass1, ch->pass2);

    c.state = LoginState::normal;
    c.lasttick = globals()->ticker;
    c.ltick = 0;
    c.ticker_started = 1;

    buf[0] = SV_TICK;
    put_u8(buf + 1, (unsigned char)game().tick_counters.cycle());
    xsend(c.nr(), buf, 2);

    plog(c.nr(), "Created new character");

    ch.log(1, "%s", intro_msg1);
    ch.log(1, " \n");
    ch.log(1, "%s", intro_msg2);
    ch.log(1, " \n");
    ch.log(1, "%s", intro_msg3);
    ch.log(1, " \n");
    ch.log(1, "%s", intro_msg4);
    ch.log(1, " \n");

    if (c.passwd[0] && !ch.has(CF_PASSWD)) {
        god_change_pass(Character(cn), Character(cn), c.passwd);
    }

    // do_staff_log(2,"New player %s entered the game!\n",ch->name);
    game().announcer.announce(ch, Character(), "A new player has entered the game.\n");
    storage().player_login(cn);
}

void LoginFlow::log_in(Connection &c) const
{
    int cn, tmp;
    unsigned char buf[16] = {};

    if (c.version < MINVERSION) {
        plog(c.nr(), "Client too old (%X). Logout demanded", c.version);
        log_out(Character(0), c.nr(), LO_VERSION);
        return;
    }

    cn = c.usnr;

    if (cn <= 0 || cn >= MAXCHARS) {
        plog(c.nr(), "Login as %d denied (illegal cn)", cn);
        log_out(Character(0), c.nr(), LO_PARAMS);
        return;
    }
    Character ch(cn);

    // legacy quirk, kept on purpose: only pass1 is checked. The original
    // compared ch->pass2 with itself (always equal), so pass2 never counted.
    if (ch->pass1 != c.pass1) {
        plog(c.nr(), "Login as %s denied (pass1/pass2)", ch->name);
        log_out(Character(0), c.nr(), LO_PASSWORD);
        return;
    }
    if (ch.has(CF_PASSWD) && strcmp(ch->passwd, c.passwd)) {
        plog(c.nr(), "Login as %s denied (password)", ch->name);
        log_out(Character(0), c.nr(), LO_PASSWORD);
        return;
    }

    if (ch->used == USE_EMPTY) {
        plog(c.nr(), "Login as %s denied (deleted)", ch->name);
        log_out(Character(0), c.nr(), LO_PASSWORD);
        return;
    }
    if (!ch.is_player()) { /* an NPC's number and pass1 took it over; told like a wrong password */
        plog(c.nr(), "Login as %s denied (not a player)", ch->name);
        log_out(Character(0), c.nr(), LO_PASSWORD);
        return;
    }

    if (ch->used != USE_NONACTIVE && !ch.is_ccp()) {
        plog(c.nr(), "Login as %s who is already active", ch->name);
        log_out(ch, ch->player, LO_IDLE);
    }

    if (ch.has(CF_KICKED)) {
        plog(c.nr(), "Login as %s denied (kicked)", ch->name);
        log_out(Character(0), c.nr(), LO_KICKED);
        return;
    }

    if (!ch.has(CF_GOLDEN | CF_GOD) && game().bans.is_banned(c.addr)) {
        chlog(cn, "Banned, sent away");
        log_out(Character(0), c.nr(), LO_KICKED);
        return;
    }

    if ((tmp = queue_place(ch, c))) {
        chlog(cn, "Reached player cap, returned queue place %d, prio=%d", tmp, c.prio);

        send_queued(c, tmp);

        c.state = LoginState::cap;
        c.lasttick = globals()->ticker;
        c.lasttick2 = globals()->ticker;
        return;
    }

    ch->player = c.nr();

    if (!ch.is_ccp() && ch.is_god()) {
        ch->flags |= CF_INVISIBLE;
    }

    c.state = LoginState::normal;
    c.lasttick = globals()->ticker;
    c.ltick = 0;
    c.ticker_started = 1;

    send_login_ok(c);

    buf[0] = SV_TICK;
    put_u8(buf + 1, (unsigned char)game().tick_counters.cycle());
    xsend(c.nr(), buf, 2);

    ch->used = USE_ACTIVE;
    ch->login_date = merc_time();
    ch->addr = c.addr;
    ch.as_player().add_net(ch->addr); /* a player logging in */
    ch->current_online_time = 0;

    c.cpl.mode = -1; // "impossible" client default will force change

    if (!ch.is_ccp()) {
        if (!ch.place_near(ch->tavern_x, ch->tavern_y, ch->tavern_x, ch->tavern_y)) {
            if (!ch.place_near(ch->tavern_x + 3, ch->tavern_y, ch->tavern_x, ch->tavern_y)) {
                if (!ch.place_near(ch->tavern_x, ch->tavern_y + 3, ch->tavern_x, ch->tavern_y)) {
                    plog(c.nr(), "plr_login(): could not drop new character");
                    log_out(ch, c.nr(), LO_NOROOM);
                    return;
                }
            }
        }
    }

    for (auto [slot, it] : ch.spells()) {
        if (it->temp == SK_RECALL) {
            it->used = 0;
            ch->spell[slot] = 0;
            chlog(cn, "CHEATER: removed active teleport");
        }
    }

    ch.update();
    ch->tavern_x = ch->temple_x;
    ch->tavern_y = ch->temple_y;

    plog(c.nr(), "Login successful");

    ch.log(1, "%s", intro_msg1);
    ch.log(1, " \n");
    ch.log(1, "%s", intro_msg2);
    ch.log(1, " \n");
    ch.log(1, "%s", intro_msg3);
    ch.log(1, " \n");
    ch.log(1, "%s", intro_msg4);
    ch.log(1, " \n");

    if (c.passwd[0] && !ch.has(CF_PASSWD)) {
        god_change_pass(Character(cn), Character(cn), c.passwd);
    }

    if (!ch.is_ccp() && ch.is_god()) {
        ch.log(0, "Remember, you are invisible!\n");
    }

    game().announcer.announce(ch, Character(), "%s entered the game.\n", ch->name);
    storage().player_login(cn);
}

void LoginFlow::log_out(Character who, int nr, int reason) const
{
    if (nr < 0 || nr >= MAXPLAYER) {
        nr = 0;
    }

    if (Played p = who.as_played()) { /* nobody else has anything to leave */
        p.log_out(nr, reason);
    }

    if (nr && reason && reason != LO_USURP) {
        send_exit(game().net.connection(nr), reason);

        leave(nr);
    }
}

void Played::log_out(int nr, int reason) const
{
    Character who = *this;
    int cn = who.nr();
    int n, in, co;

    if (cn > 0 && cn < MAXCHARS && (who->player == nr || nr == 0) && who.is_usurp()) {
        who->flags &= ~(CF_CCP | CF_USURP | CF_STAFF | CF_IMMORTAL | CF_GOD | CF_CREATOR);
        co = who->data[CHD_USURP];
        if (Played body = Character(co).as_played()) { /* the usurping god's own body */
            body.log_out(0, LO_SHUTDOWN);
        }
    }

    if (cn > 0 && cn < MAXCHARS && (who->player == nr || nr == 0) && who.is_player() && !who.is_ccp()) {
        if (reason == LO_EXIT) {
            chlog(cn, "Punished for leaving the game by means of F12");

            who.log(0, " \n");
            who.log(0, "You are being punished for leaving the game without entering a tavern:\n");
            who.log(0, " \n");
            who.log(0, "You have been hit by a demon. You lost %d HP.\n", who->hp[ST_TOTAL] * 8 / 10);
            who->a_hp -= who->hp[ST_TOTAL] * 800;
            if (who->a_hp < 500) {
                who.log(0, "The demon killed you.\n");
                who.log(0, " \n");
                who.die(Character());
            } else {
                who.log(0, " \n");
                if (who->gold / 10 > 0) {
                    who.log(0, "A demon grabs your purse and removes %dG, %dS.\n", (who->gold / 10) / 100,
                            (who->gold / 10) % 100);
                }
                who->gold -= who->gold / 10;
                if (who.hand().holds_money()) {
                    who.log(0, "The demon also takes the money in your hand.\n");
                    who.hand().clear();
                }
            }
            game().map.area_log(who, Character(), who->x, who->y, 2,
                                "%s left the game without saying goodbye and was punished by the gods.\n", who->name);
        }

        if (Tile::at(who->x, who->y)->ch == (unsigned int)cn) {
            Tile::at(who->x, who->y)->ch = 0;
            if (who->light) {
                game().map.add_light(who->x, who->y, -who->light);
            }
        }
        if (Tile::at(who->tox, who->toy)->to_ch == (unsigned int)cn) {
            Tile::at(who->tox, who->toy)->to_ch = 0;
        }
        who.forget_as_enemy();

        if (reason == LO_IDLE || reason == LO_SHUTDOWN || reason == 0) // give lag scroll to player
        {
            if (abs(who->x - who->temple_x) + abs(who->y - who->temple_y) > 10 &&
                !(Tile::at(who->x, who->y)->flags & MF_NOLAG)) {
                in = Item::create(IT_LAGSCROLL).nr();
                TeleScrollData(Item(in)).set_x(who->x);
                TeleScrollData(Item(in)).set_y(who->y);
                TeleScrollData(Item(in)).set_lagtime(globals()->ticker);
                if (in) {
                    who.take(Item(in));
                }
            }
        }

        who->x = who->y = who->tox = who->toy = who->frx = who->fry = 0;

        who->player = 0;
        who->status = 0;
        who->status2 = 0;
        who->dir = 1;
        who->escape_timer = 0;
        for (n = 0; n < 4; n++) {
            who->enemy[n] = 0;
        }
        who->attack_cn = 0;
        who->skill_nr = 0;
        who->goto_x = 0;
        who->use_nr = 0;
        who->misc_action = 0;
        who->stunned = 0;
        who->retry = 0;
        for (n = 0; n < 13; n++) // reset afk, group and follow
        {
            if (n == 11) {
                continue; // leave fightback set
            }
            who->data[n] = 0;
        }
        who->data[CHD_QUEUEDSPELLS] = 0;

        who->used = USE_NONACTIVE;
        who->logout_date = merc_time();

        who->flags |= CF_SAVEME;

        who.leave_build_mode();

        game().announcer.announce(who, Character(), "%s left the game.\n", who->name);
        storage().player_logout(cn);
    }
}

void LoginFlow::step(Connection &c) const
{
    if (globals()->ticker - c.lasttick > seconds(15) && c.state == LoginState::exit) {
        close(c.sock);
        plog(c.nr(), "Connection closed (LoginState::exit)");
        c.sock = 0;
        deflateEnd(&c.zs);
    }

    if (globals()->ticker - c.lasttick > minutes(1)) {
        plog(c.nr(), "Idle timeout");
        log_out(Character(0), c.nr(), LO_IDLE);
    }

    if (const LoginStep *s = login_step(c.state)) {
        s->tick(c);
    } else {
        plog(c.nr(), "UNKNOWN ST: %d", (int)c.state);
    }
}

void LoginStep::answered(Connection &c) const
{
    plog(c.nr(), "Challenge reply at unexpected state");
}

void LoginStep::tick(Connection &) const
{}

namespace {

/* a challenge was sent: the right answer moves on to `next` */
class ChallengeSent final : public LoginStep {
  public:
    constexpr explicit ChallengeSent(LoginState next_state) : next(next_state)
    {}
    void answered(Connection &c) const override
    {
        c.state = next;
        c.lasttick = globals()->ticker;
    }

  private:
    LoginState next;
};

/* no login step: the state isn't one step() expects (it is never
   called for a playing connection) */
static void no_login_step(Connection &c)
{
    plog(c.nr(), "UNKNOWN ST: %d", (int)c.state);
}

/* (unused) an answered challenge lets the connection play */
class PlayAfterChallenge final : public LoginStep {
  public:
    void answered(Connection &c) const override
    {
        c.state = LoginState::normal;
        c.lasttick = globals()->ticker;
        c.ltick = 0;
    }
    void tick(Connection &c) const override
    {
        no_login_step(c);
    }
};

/* playing */
class Playing final : public LoginStep {
  public:
    void tick(Connection &c) const override
    {
        no_login_step(c);
    }
};

/* create the new character */
class CreateCharacter final : public LoginStep {
  public:
    void tick(Connection &c) const override
    {
        game().login.create_character(c);
    }
};

/* log the character in */
class LogIn final : public LoginStep {
  public:
    void tick(Connection &c) const override
    {
        game().login.log_in(c);
    }
};

/* the server was full: try `next` again after 10 seconds */
class Queued final : public LoginStep {
  public:
    constexpr explicit Queued(LoginState next_state) : next(next_state)
    {}
    void tick(Connection &c) const override
    {
        if (globals()->ticker - c.lasttick > seconds(10)) {
            c.state = next;
        }
    }

  private:
    LoginState next;
};

/* nothing to do (connected and waiting, closing) */
class Waiting final : public LoginStep {};

const Waiting waiting;
const Playing playing;
const ChallengeSent new_challenge_sent(LoginState::newlogin);
const ChallengeSent login_challenge_sent(LoginState::login);
const CreateCharacter create;
const LogIn log_in_step;
const Queued new_queued(LoginState::newlogin);
const Queued login_queued(LoginState::login);
const PlayAfterChallenge play_after_challenge;

/* by LoginState number; nullptr: no state */
const LoginStep *const steps[] = {
        /* connect 0 */ &waiting,
        /* new_challenge 1 */ &new_challenge_sent,
        /* login_challenge 2 */ &login_challenge_sent,
        /* newlogin 3 */ &create,
        /* login 4 */ &log_in_step,
        /* newcap 5 */ &new_queued,
        /* cap 6 */ &login_queued,
        /* 7-9 */ nullptr,
        nullptr,
        nullptr,
        /* normal 10 */ &playing,
        /* challenge 11 */ &play_after_challenge,
        /* exit 12 */ &waiting,
};
static_assert((int)LoginState::connect == 0 && (int)LoginState::cap == 6 && (int)LoginState::normal == 10 &&
                      (int)LoginState::challenge == 11 && (int)LoginState::exit == 12,
              "steps[] follows the LoginState numbers");

} // namespace

const LoginStep *login_step(LoginState state)
{
    unsigned int n = (unsigned int)state;

    return n < ARRAYSIZE(steps) ? steps[n] : nullptr;
}

#define CAP (globals()->cap)

void LoginFlow::set_limit(Character who, int limit) const
{
    if (!limit) {
        globals()->flags &= ~GF_CAP;
        who.log(2, "Removed cap, old setting was at %d\n", CAP);
    } else {
        globals()->flags |= GF_CAP;
        globals()->cap = limit;
        who.log(2, "Enabled cap, setting to %d\n", CAP);
    }
}

int LoginFlow::queue_place(Character who, Connection &c) const
{
    int cn = who.nr();
    int n, place, qsize = 0;

    if (!(globals()->flags & GF_CAP)) {
        return 0; // no cap if feature is turned off
    }
    if (cn && who.is_god()) {
        return 0; // always allow gods to come in all the time
    }
    if (cn) {
        for (Character co : Character::all()) { // find body for possible grave retrieval
            if (!co.is_body()) {
                continue;
            }

            if (co->data[CHD_CORPSEOWNER] == cn) {
                return 0; // always allow corpse retrieval
            }
        }
    }

    c.prio += 10;

    if (cn && who.is_imp()) {
        c.prio += 25;
    }; // imps are preferred a lot

    if (cn && who.is_staff()) {
        c.prio += 10;
    }; // staff is preferred

    if (cn && who.has(CF_GOLDEN)) {
        c.prio += 10; // golden list players are preferred
    }
    if (cn && who.has(CF_BLACK)) {
        c.prio -= 5; // not blacklisted player get disadvantage
    }
    for (n = place = 1; n < MAXPLAYER; n++) {
        if (!game().net.connection(n).sock) {
            continue;
        }
        if (n == c.nr()) {
            continue;
        }
        if (game().net.connection(n).state == LoginState::normal ||
            game().net.connection(n).state == LoginState::exit) {
            continue;
        }
        if (game().net.connection(n).prio >= c.prio) {
            place++;
        }
        qsize++;
    }

    globals()->queuesize = qsize + globals()->players_online - CAP;

    if (globals()->players_online + place <= CAP) {
        return 0;
    }

    return place;
}

void LoginFlow::leave(int nr) const
{
    int cn;

    game().net.connection(nr).state = LoginState::exit;
    game().net.connection(nr).lasttick = globals()->ticker;

    cn = game().net.connection(nr).usnr;
    if (cn && cn > 0 && cn < MAXCHARS && Character(cn)->player == nr) {
        Character(cn)->player = 0;
    }
}
