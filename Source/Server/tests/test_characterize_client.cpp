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
 * Characterisation test for the client's commands (tick.cpp plr_cmd and
 * the plr_cmd_* handlers it dispatches to): every command byte a playing
 * client sends (and some it never sends), with arguments at and past
 * their limits, from a player who is stunned or not, in build mode or
 * not, holding money or an item, new or named, not playing at all. What
 * the player and a bystander are told, the records, the connection's
 * fields, the tiles around and the log are folded into a digest.
 * The login commands (new login, login, challenge) are in
 * test_characterize_login.cpp. Recorded on the code before it moved into
 * classes; see test_characterize.cpp for the idea.
 */
#include "testutil.h"

#include <stddef.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>

#include <string>
#include <vector>

#include "core/server.h"
#include "Common/packet.h"
#include "Common/envelope.h"
#include "app/game.h"
#include "app/app.h"

#include "characterize.h"

namespace {

void lift(int cn)
{
    int m = world.chars[cn].x + world.chars[cn].y * MAPX;
    if (m >= 0 && m < MAPX * MAPY && world.map[m].ch == (unsigned)cn) {
        world.map[m].ch = 0;
    }
}

const unsigned char commands[] = {CL_EMPTY,
                                  CL_PERF_REPORT,
                                  CL_CMD_MOVE,
                                  CL_CMD_PICKUP,
                                  CL_CMD_ATTACK,
                                  CL_CMD_MODE,
                                  CL_CMD_INV,
                                  CL_CMD_STAT,
                                  CL_CMD_DROP,
                                  CL_CMD_GIVE,
                                  CL_CMD_LOOK,
                                  CL_CMD_INPUT1,
                                  CL_CMD_INPUT2,
                                  CL_CMD_INV_LOOK,
                                  CL_CMD_LOOK_ITEM,
                                  CL_CMD_USE,
                                  CL_CMD_SETUSER,
                                  CL_CMD_TURN,
                                  CL_CMD_AUTOLOOK,
                                  CL_CMD_INPUT3,
                                  CL_CMD_INPUT4,
                                  CL_CMD_RESET,
                                  CL_CMD_SHOP,
                                  CL_CMD_SKILL,
                                  CL_CMD_INPUT5,
                                  CL_CMD_INPUT6,
                                  CL_CMD_INPUT7,
                                  CL_CMD_INPUT8,
                                  CL_CMD_EXIT,
                                  CL_CMD_UNIQUE,
                                  CL_PASSWD,
                                  CL_CMD_CTICK,
                                  34,
                                  100,
                                  254};

const char *const words[] = {"hello", "Litan", "buy", "Hi there ", "what", "is", "a", "!", "\"q\"", "x1", "Self", "b"};

/* the same command as a framed message, where there is one (the commands
   that moved to messages); false = not one of them, send the packet */
bool run_as_message(Connection &c)
{
    const unsigned char *in = c.inbuf;
    merc_Envelope e = merc_Envelope_init_zero;
    unsigned int x = get_u16(in + 1), y = get_u16(in + 3);

    switch (in[0]) {
    case CL_CMD_MOVE:
        e.which_body = merc_Envelope_move_tag;
        e.body.move = {x, y};
        break;
    case CL_CMD_PICKUP:
        e.which_body = merc_Envelope_pickup_tag;
        e.body.pickup = {x, y};
        break;
    case CL_CMD_DROP:
        e.which_body = merc_Envelope_drop_tag;
        e.body.drop = {x, y};
        break;
    case CL_CMD_USE:
        e.which_body = merc_Envelope_use_tag;
        e.body.use = {x, y};
        break;
    case CL_CMD_TURN:
        e.which_body = merc_Envelope_turn_tag;
        e.body.turn = {x, y};
        break;
    case CL_CMD_LOOK_ITEM:
        e.which_body = merc_Envelope_look_item_tag;
        e.body.look_item = {x, y};
        break;
    case CL_CMD_ATTACK:
        e.which_body = merc_Envelope_attack_tag;
        e.body.attack.cn = get_u32(in + 1);
        break;
    case CL_CMD_GIVE:
        e.which_body = merc_Envelope_give_tag;
        e.body.give.cn = get_u32(in + 1);
        break;
    case CL_CMD_LOOK:
        e.which_body = merc_Envelope_look_tag;
        e.body.look = {x & 0x7fff, (x & 0x8000) != 0};
        break;
    case CL_CMD_AUTOLOOK:
        e.which_body = merc_Envelope_auto_look_tag;
        e.body.auto_look = {x & 0x7fff, (x & 0x8000) != 0};
        break;
    case CL_CMD_MODE:
        e.which_body = merc_Envelope_mode_tag;
        e.body.mode.speed = x;
        break;
    case CL_CMD_RESET:
        e.which_body = merc_Envelope_reset_tag;
        break;
    case CL_CMD_EXIT:
        e.which_body = merc_Envelope_exit_tag;
        break;
    case CL_CMD_INV:
        e.which_body = merc_Envelope_inv_tag;
        e.body.inv = {get_u32(in + 1), get_u32(in + 5), get_u32(in + 9)};
        break;
    case CL_CMD_INV_LOOK:
        e.which_body = merc_Envelope_inv_look_tag;
        e.body.inv_look.slot = x;
        break;
    case CL_CMD_SHOP:
        e.which_body = merc_Envelope_shop_tag;
        e.body.shop = {x & 0x7fff, (x & 0x8000) != 0, y};
        break;
    case CL_CMD_STAT:
        e.which_body = merc_Envelope_stat_tag;
        e.body.stat = {x, y};
        break;
    case CL_CMD_SKILL:
        e.which_body = merc_Envelope_skill_tag;
        e.body.skill = {get_u32(in + 1), get_u32(in + 5)};
        break;
    case CL_CMD_INPUT8: { /* the last piece: the whole line (the message does not keep the bytes after its end) */
        char old[sizeof(c.input)];
        memcpy(old, c.input, sizeof(old));
        memcpy(old + 105, in + 1, 15);
        old[105 + 14] = 0;
        e.which_body = merc_Envelope_say_tag;
        snprintf(e.body.say.text, sizeof(e.body.say.text), "%.119s", old);
        unsigned char sbuf[ENVELOPE_HEADER + ENVELOPE_MAX];
        size_t sn = envelope_encode(e, CL_PROTO, sbuf, sizeof(sbuf));
        REQUIRE(sn);
        bool was = c.proto;
        char first = c.input[0];
        c.input[0] = 1; /* the line always writes its first byte: tells whether it was run */
        game().client_commands.run_message(c, sbuf + ENVELOPE_HEADER, sn - ENVELOPE_HEADER);
        c.proto = was;
        if (c.input[0] == 1) {
            c.input[0] = first; /* refused (stunned, not playing): the pieces were not stored either */
        } else {
            if (strnlen(old, 119) < 105) { /* the pieces wrote their bytes even after the line's end */
                memcpy(c.input + 105, old + 105, 15);
            }
            c.input[119] = 0;
        }
        return true;
    }
    case CL_CMD_CTICK:
        e.which_body = merc_Envelope_tick_reply_tag;
        e.body.tick_reply.ticker = get_u32(in + 1);
        break;
    default:
        return false;
    }
    unsigned char buf[ENVELOPE_HEADER + ENVELOPE_MAX];
    size_t n = envelope_encode(e, CL_PROTO, buf, sizeof(buf));
    REQUIRE(n);
    bool proto = c.proto;

    game().client_commands.run_message(c, buf + ENVELOPE_HEADER, n - ENVELOPE_HEADER);
    c.proto = proto; /* the test puts the player back into play after a log out: in the form it had */
    return true;
}

void characterize_client_commands(bool framed);

} // namespace

TEST_CASE("characterize: client commands")
{
    characterize_client_commands(false);
}

TEST_CASE("characterize: client commands as framed messages")
{
    characterize_client_commands(true); /* the same digest: the messages do what the packets did */
}

namespace {

void characterize_client_commands(bool framed)
{
    OpenWorld w;
    srandom(11);
    game().item_pool.init();
    ensure_see_map();
    LogTo log("client.log");
    struct SimulatedClock { /* logouts and deaths read the clock */
        SimulatedClock()
        {
            game().clock.set_mode(Clock::Mode::simulated);
        }
        ~SimulatedClock()
        {
            game().clock.set_mode(Clock::Mode::real);
        }
    } clock;

    const int litan = 1344, dorun = 1;
    std::vector<int> npcs = chars_where(is_npc, 400);
    REQUIRE(npcs.size() >= 20);
    int merchant = 0;
    for (int cn = 1; cn < MAXCHARS && !merchant; cn++) {
        if (world.chars[cn].used == USE_ACTIVE && (world.chars[cn].flags & CF_MERCHANT) &&
            !(world.chars[cn].flags & CF_PLAYER)) {
            merchant = cn;
        }
    }
    REQUIRE(merchant);
    const int npc = npcs[5];
    int named = 0; /* an NPC with a one-word name a player might pick */
    for (int cn : npcs) {
        const char *nm = world.chars[cn].name;
        bool word = strlen(nm) > 3 && strlen(nm) < 15 && isupper(nm[0]);
        for (int k = 1; nm[k]; k++) {
            word = word && islower(nm[k]);
        }
        if (word && !named) {
            named = cn;
        }
    }
    REQUIRE(named);
    int tname = 0; /* a monster's name from the templates that no character has */
    for (int t = 1; t < MAXTCHARS && !tname; t++) {
        const char *nm = world.char_templates[t].name;
        bool word = strlen(nm) > 3 && strlen(nm) < 15 && isupper(nm[0]);
        for (int k = 1; nm[k]; k++) {
            word = word && islower(nm[k]);
        }
        for (int cn = 1; word && cn < MAXCHARS; cn++) {
            if (world.chars[cn].used != USE_EMPTY && !strcmp(world.chars[cn].name, nm)) {
                word = false;
            }
        }
        if (word) {
            tname = t;
        }
    }
    REQUIRE(tname);

    int m0 = 0; /* a free tile well inside the map, with room and light around */
    for (int m = 200 * MAPX; m < (MAPY - 80) * MAPX && !m0; m++) {
        if (m % MAPX >= 200 && m % MAPX < MAPX - 80 && free_tile(m)) {
            m0 = m;
        }
    }
    REQUIRE(m0);
    const int x0 = m0 % MAPX, y0 = m0 / MAPX;
    for (int y = y0 - 14; y <= y0 + 14; y++) {
        for (int x = x0 - 14; x <= x0 + 14; x++) {
            world.map[x + y * MAPX].light = 200;
        }
    }
    int corpse = 0; /* a body lying around (a look at it is the loot view) */
    for (int cn = MAXCHARS - 1; cn > 0 && !corpse; cn--) {
        if (world.chars[cn].used == USE_EMPTY) {
            corpse = cn;
        }
    }
    world.chars[corpse] = world.chars[npc];
    world.chars[corpse].flags = CF_BODY;
    world.chars[corpse].data[CHD_CORPSEOWNER] = npc;
    const int who[] = {litan, dorun, merchant, npc, corpse};
    for (int cn : who) {
        lift(cn);
    }
    stand(litan, x0, y0);
    stand(dorun, x0 + 2, y0);
    stand(merchant, x0, y0 + 1);
    stand(npc, x0 - 2, y0 + 1);
    stand(corpse, x0 - 1, y0); /* next to Litan: a look at it is the loot view */
    memset(world.chars[litan].text, 0, sizeof(world.chars[litan].text));

    Listener ear(MAXPLAYER - 1), ear2(MAXPLAYER - 2);
    ear.attach(litan);
    ear2.attach(dorun);
    Connection &c = ear.c;
    c.state = LoginState::normal;
    ear2.c.state = LoginState::normal;
    memset(c.input, 0, sizeof(c.input));

    std::vector<struct character> saved;
    for (int cn : who) {
        saved.push_back(world.chars[cn]);
    }
    std::vector<struct map> tiles; /* the area around, as it was */
    for (int y = y0 - 14; y <= y0 + 14; y++) {
        for (int x = x0 - 14; x <= x0 + 14; x++) {
            tiles.push_back(world.map[x + y * MAPX]);
        }
    }

    const int slot = STATS_ITEM1 + 500;
    Rng r(4242);
    Digest d;
    const int rounds = 6000;
    static const unsigned long long checkpoints[] = {3943843064357209844ULL, 9790270632532589541ULL,
                                                     16979577493295012251ULL, 16770956420163999094ULL};

    for (int round = 0; round < rounds; round++) {
        for (size_t k = 0; k < std::size(who); k++) {
            world.chars[who[k]] = saved[k];
        }
        {
            size_t k = 0;
            for (int y = y0 - 14; y <= y0 + 14; y++) {
                for (int x = x0 - 14; x <= x0 + 14; x++) {
                    world.map[x + y * MAPX] = tiles[k++];
                }
            }
        }
        for (int n = 1; n < MAXEFFECT; n++) {
            world.effects[n].used = USE_EMPTY;
        }
        world.globals->ticker += r.range(1, 30);

        struct character &me = world.chars[litan];
        c.state = r.next(12) == 0 ? LoginState::connect : LoginState::normal;
        c.lasttick = world.globals->ticker - r.range(0, 100);
        c.lasttick2 = world.globals->ticker - r.range(0, 100);
        c.rtick = 0;
        c.unique = r.next(3) ? 0 : 0x1234;

        /* the player's state */
        if (r.next(5) == 0) {
            me.stunned = 1;
        }
        bool building = r.next(6) == 0;
        if (building) {
            me.flags |= CF_BUILDMODE;
            memset(me.item, 0, sizeof(me.item));
            for (int n = 0; n < 40; n++) {
                switch (r.next(4)) {
                case 0:
                    me.item[n] = 0x40000000 | (unsigned)(1u << r.next(16));
                    break;
                case 1:
                    me.item[n] = 0x20000000 | (unsigned)r.range(1, 20000);
                    break;
                case 2:
                    me.item[n] = r.range(1, MAXTITEM - 1);
                    break;
                default:
                    break;
                }
            }
            me.citem = me.item[r.next(40)];
            static const int modes[] = {0, DR_SINGLEBUILD, DR_AREABUILD1, DR_AREABUILD2};
            me.misc_action = modes[r.next(4)];
            me.misc_target1 = x0 + r.range(-3, 3);
            me.misc_target2 = y0 + r.range(-3, 3);
        } else {
            for (int n = 0; n < 40; n++) {
                if (r.next(5) == 0) {
                    int in = slot + n;
                    craft_item(in, r, r.next(8) == 0 ? IT_LAGSCROLL : r.range(1, 400), IF_TAKE | IF_LOOK);
                    world.items[in].carried = litan;
                    world.items[in].x = world.items[in].y = 0;
                    me.item[n] = in;
                } else if (r.next(3) == 0) {
                    me.item[n] = 0;
                }
            }
            for (int n = 0; n < 20; n++) {
                if (r.next(n == 0 ? 2 : 8) == 0) {
                    int in = slot + 40 + n;
                    craft_item(in, r, r.range(1, 400), IF_TAKE | IF_LOOK | IF_ARMOR);
                    world.items[in].carried = litan;
                    me.worn[n] = in;
                }
            }
            switch (r.next(4)) {
            case 0:
                me.citem = 0x80000000 | (unsigned)(r.next(3) == 0 ? r.range(0, 2) : r.range(0, 5000));
                break;
            case 1: {
                int in = slot + 70;
                craft_item(in, r, r.range(1, 400), IF_TAKE | IF_LOOK);
                world.items[in].carried = litan;
                me.citem = in;
                break;
            }
            default:
                me.citem = 0;
                break;
            }
        }
        me.gold = r.next(3) == 0 ? 0 : r.range(0, 100000);
        me.points = r.next(3) == 0 ? 0 : r.range(0, 2000000);
        if (r.next(4) == 0) {
            me.skill[r.next(50)][0] = 0;
        }
        if (r.next(3) == 0) {
            me.flags |= CF_NEWUSER;
        }
        if (r.next(8) == 0) {
            me.flags |= CF_NODESC;
        }
        if (r.next(3) == 0) {
            static const int races[] = {KIN_TEMPLAR,  KIN_HARAKIM,     KIN_MERCENARY,
                                        KIN_SEYAN_DU, KIN_ARCHHARAKIM, KIN_ARCHTEMPLAR,
                                        KIN_WARRIOR,  KIN_SORCERER,    0};
            me.kindred = races[r.next(9)] | (r.next(2) ? KIN_FEMALE : 0);
        }
        if (r.next(2) == 0) { /* parts of a name and a description already sent */
            static const char *const names[] = {"rolf",    "Ro",    "abcdefghijklmnopqrstuvwxyzabcdefghijk",
                                                "litan",   "self",  "a1",
                                                "jamil",   "dorun", "ishtaron",
                                                "Bertram", "ab1cd"};
            snprintf(me.text[0], 40, "%.38s", names[r.next(11)]);
            switch (r.next(8)) {
            case 0: /* the name of someone in the world */
                snprintf(me.text[0], 40, "%.38s", world.chars[named].name);
                me.text[0][0] = (char)tolower(me.text[0][0]);
                break;
            case 1: /* the name of a monster nobody is now */
                snprintf(me.text[0], 40, "%.38s", world.char_templates[tname].name);
                break;
            case 3: /* the first template's name */
                snprintf(me.text[0], 40, "%.38s", world.char_templates[1].name);
                break;
            case 2: /* just too long to be looked at */
                memset(me.text[0], 'a', 38);
                me.text[0][38] = 0;
                break;
            default:
                break;
            }
            snprintf(me.text[1], 80, r.next(2) ? "%s is a tall %s" : "short", me.name, r.next(2) ? "man" : "\"x\"");
            if (r.next(3) == 0) {
                memset(me.text[1], 'a', 78);
                me.text[1][78] = 0;
                snprintf(me.text[2], 40, "and %.30s", me.name);
            }
        }

        /* the command */
        unsigned char cmd = r.next(6) == 0   ? CL_CMD_SETUSER
                            : r.next(6) == 0 ? CL_CMD_INV
                            : r.next(8) == 0 ? CL_CMD_STAT
                                             : commands[r.next((int)std::size(commands))];
        if (cmd == CL_CMD_EXIT && r.next(4)) {
            cmd = CL_CMD_RESET;
        }
        if (building && r.next(6) == 0) {
            cmd = CL_CMD_TURN;
        }
        unsigned char *in = c.inbuf;
        memset(in, 0, 16);
        in[0] = cmd;
        for (int k = 1; k < 16; k++) {
            in[k] = (unsigned char)r.next(256);
        }
        auto near_x = [&] {
            return r.next(6) == 0 ? r.range(0, 65535) : x0 + r.range(-10, 10);
        };
        auto near_y = [&] {
            return r.next(6) == 0 ? r.range(0, 65535) : y0 + r.range(-10, 10);
        };
        auto someone = [&] {
            static const int extra[] = {0, -1, MAXCHARS, MAXCHARS - 1, 0x7fff};
            if (r.next(6) == 0) {
                return extra[r.next(5)];
            }
            return who[r.next(5)];
        };
        switch (cmd) {
        case CL_CMD_MOVE:
        case CL_CMD_PICKUP:
        case CL_CMD_DROP:
        case CL_CMD_USE:
        case CL_CMD_LOOK_ITEM:
        case CL_CMD_TURN: {
            int x = near_x(), y = near_y();
            if (building && (cmd != CL_CMD_TURN || r.next(2))) { /* an area build covers the rectangle */
                x = x0 + r.range(-4, 4);
                y = y0 + r.range(-4, 4);
            } else if (building && r.next(2)) { /* a turn at the map's last column or row, or past it */
                x = r.next(2) ? MAPX - r.range(0, 1) : x0;
                y = r.next(2) ? MAPY - r.range(1, 2) : y0;
            }
            put_u16(in + 1, (unsigned short)x);
            put_u16(in + 3, (unsigned short)y);
            break;
        }
        case CL_CMD_ATTACK:
        case CL_CMD_GIVE:
            put_u32(in + 1, (unsigned)someone());
            break;
        case CL_CMD_LOOK:
        case CL_CMD_AUTOLOOK: {
            int co = someone() & 0x7fff;
            put_u16(in + 1, (unsigned short)(r.next(3) == 0 ? (co | 0x8000) : co));
            break;
        }
        case CL_CMD_SHOP: {
            int co = r.next(3) ? merchant : someone() & 0x7fff;
            if (r.next(4) == 0) {
                co = litan | 0x8000;
            }
            put_u16(in + 1, (unsigned short)co);
            put_u16(in + 3, (unsigned short)(r.next(5) == 0 ? r.range(0, 65535) : r.range(0, 125)));
            break;
        }
        case CL_CMD_INV:
            put_u32(in + 1, (unsigned)((me.citem & 0x80000000) && r.next(2) ? 0 : r.range(-1, 9)));
            {
                static const int edges[] = {-1, 0, 1, 19, 20, 39, 40};
                int n = r.next(4) == 0 ? r.range(-1000, 200000) : r.next(2) ? edges[r.next(7)] : r.range(-1, 41);
                if (r.next(6) == 0) { /* all his gold, or one more */
                    n = me.gold + r.range(0, 1);
                }
                put_u32(in + 5, (unsigned)n);
            }
            put_u32(in + 9, (unsigned)someone());
            break;
        case CL_CMD_INV_LOOK: {
            static const int edges[] = {0, 38, 39, 40};
            int n = r.next(6) == 0 ? r.range(0, 65535) : r.next(2) ? edges[r.next(4)] : r.range(0, 41);
            put_u16(in + 1, (unsigned short)n);
        } break;
        case CL_CMD_MODE:
            put_u16(in + 1, (unsigned short)r.range(0, 3));
            break;
        case CL_CMD_STAT: {
            static const int edges[] = {0, 4, 5, 6, 7, 8, 57, 106, 107, 108};
            int n = r.next(3) == 0 ? edges[r.next(10)] : r.next(3) == 0 ? r.range(0, 8) : r.range(0, 110);
            put_u16(in + 1, (unsigned short)n);
        }
            put_u16(in + 3, (unsigned short)(r.next(4) == 0 ? r.range(0, 65535) : r.range(0, 101)));
            break;
        case CL_CMD_SKILL: {
            static const int edges[] = {-1, 0, 49, 50, 98, 99, 100};
            int n = r.next(3) == 0 ? edges[r.next(7)] : r.range(-1, 101);
            if (r.next(3) == 0) { /* one he has */
                for (int k = 0; k < 50; k++) {
                    if (me.skill[(n = r.next(50))][0]) {
                        break;
                    }
                }
            }
            put_u32(in + 1, (unsigned)n);
            put_u32(in + 5, (unsigned)(r.next(5) == 0 ? 0 : someone()));
        } break;
        case CL_CMD_INPUT1:
        case CL_CMD_INPUT2:
        case CL_CMD_INPUT3:
        case CL_CMD_INPUT4:
        case CL_CMD_INPUT5:
        case CL_CMD_INPUT6:
        case CL_CMD_INPUT7:
        case CL_CMD_INPUT8: {
            std::string text;
            while (text.size() < 15) {
                text += words[r.next((int)std::size(words))];
                text += ' ';
            }
            memcpy(in + 1, text.data(), 15);
            if (r.next(4) == 0) {
                in[1 + r.next(15)] = 0;
            }
            if (cmd == CL_CMD_INPUT8 && r.next(2)) {
                memset(c.input, 0, sizeof(c.input));
                snprintf(c.input, sizeof(c.input), "%s %s", words[r.next(12)], words[r.next(12)]);
                memset(in + 1, 0, 15);
            }
            break;
        }
        case CL_CMD_SETUSER: {
            in[1] = (unsigned char)r.range(0, 3);
            static const int poss[] = {0, 13, 26, 39, 52, 65, 66, 255};
            in[2] = (unsigned char)poss[r.next(8)];
            if (r.next(2)) { /* the last part: the name and description are checked */
                in[1] = 2;
                in[2] = 65;
                if (r.next(2)) {
                    me.flags |= CF_NEWUSER;
                }
            }
            static const char *const parts[] = {"Rolfoo",        "Ro",    "Bad1",          "Self",
                                                "Litan is here", "jamil", "aaaaaaaaaaaaa", ""};
            memset(in + 3, 0, 13);
            snprintf((char *)in + 3, 13, "%s", parts[r.next(8)]);
            break;
        }
        case CL_CMD_UNIQUE:
            if (r.next(2)) {
                memset(in + 1, 0, 8);
            }
            break;
        case CL_PASSWD:
            if (r.next(3) == 0) {
                in[1 + r.next(15)] = 0;
            }
            break;
        default:
            break;
        }

        if (!framed || !run_as_message(ear.c)) {
            game().client_commands.run(ear.c);
        }
        if (r.next(4) == 0) { /* the idle checks after the commands */
            if (r.next(3) == 0) {
                c.lasttick = world.globals->ticker - r.range(TICKS * 60 - 2, TICKS * 60 + 2);
            }
            if (r.next(3) == 0) {
                c.lasttick2 = world.globals->ticker - r.range(TICKS * 60 * 15 - 2, TICKS * 60 * 15 + 2);
            }
            game().login.check_idle(ear.c);
        }

        d.add(round);
        d.add(cmd);
        for (int cn : who) {
            fold_char(d, cn);
        }
        d.add((unsigned)c.state);
        d.add(c.lasttick);
        d.add(c.lasttick2);
        d.add(c.usnr);
        d.add(c.unique);
        d.add(c.rtick);
        fold_bytes(d, c.passwd, sizeof(c.passwd));
        fold_bytes(d, c.input, sizeof(c.input));
        d.add(world.globals->unique);
        for (int y = y0 - 14; y <= y0 + 14; y++) {
            fold_bytes(d, &world.map[x0 - 14 + y * MAPX], sizeof(struct map) * 29);
        }
        for (int k = 0; k <= 70; k++) {
            fold_bytes(d, &world.items[slot + k], sizeof(struct item));
        }
        for (int n = 1; n < MAXEFFECT; n++) {
            if (world.effects[n].used) {
                fold_bytes(d, &world.effects[n], sizeof(world.effects[n]));
            }
        }
        ear.fold(d);
        ear2.fold(d);
        if (c.state != LoginState::normal) { /* logged out (F12): playing again */
            world.chars[litan].player = ear.nr;
            c.usnr = litan;
        }

        if ((round + 1) % (rounds / 4) == 0) {
            int at = (round + 1) / (rounds / 4) - 1;
            MESSAGE("client commands digest after ", round + 1, ": ", d.h);
            REQUIRE(d.h == checkpoints[at]); /* stop at the first difference (mutation checks) */
        }
    }
    fold_log_lines(d, log.file);
    MESSAGE("client commands digest ", d.h);
    CHECK(d.h == 3544738234368815206ULL);
}

} // namespace

TEST_CASE("client commands: the stat command raises the 50 skills and nothing past them")
{
    OpenWorld w;
    const int litan = 1344;
    Listener ear(MAXPLAYER - 1);
    ear.attach(litan);
    Connection &c = ear.c;
    c.state = LoginState::normal;
    world.chars[litan].points = 5000000;

    /* the bytes where skills 50..99 would be (weapon_bonus, a_hp, ...): a
       "level" of 1 below a "maximum" of 10 each, as raise_skill reads them */
    unsigned char *past = (unsigned char *)&world.chars[litan] + offsetof(struct character, skill) + 50 * 6;
    for (int sk = 0; sk < 50; sk++) {
        past[sk * 6] = 1;
        past[sk * 6 + 2] = 10;
    }
    auto stat = [&](int n, int v) {
        memset(c.inbuf, 0, 16);
        c.inbuf[0] = CL_CMD_STAT;
        put_u16(c.inbuf + 1, (unsigned short)n);
        put_u16(c.inbuf + 3, (unsigned short)v);
        c.in_len = 16;
        game().client_commands.run(c);
        c.in_len = 0;
        Digest told; /* what he is told: not checked here */
        ear.fold(told);
    };

    std::vector<unsigned char> before(past, past + 50 * 6);
    int points = world.chars[litan].points;
    for (int n = 8 + 50; n <= 107; n++) {
        stat(n, 1);
    }
    CHECK(std::vector<unsigned char>(past, past + 50 * 6) == before);
    CHECK(v(world.chars[litan].points) == points);

    /* the last real skill still goes up (one it has, below its maximum) */
    world.chars[litan].skill[49][0] = 1;
    world.chars[litan].skill[49][2] = 10;
    stat(8 + 49, 1);
    CHECK(v(world.chars[litan].skill[49][0]) == 2);
    CHECK(v(world.chars[litan].points) < points);
}

TEST_CASE("client commands: the skill command takes only the 50 skills")
{
    OpenWorld w;
    const int litan = 1344;
    Listener ear(MAXPLAYER - 1);
    ear.attach(litan);
    Connection &c = ear.c;
    c.state = LoginState::normal;

    /* nonzero "levels" where skills 50..99 would be (the fields after the skill array) */
    unsigned char *past = (unsigned char *)&world.chars[litan] + offsetof(struct character, skill) + 50 * 6;
    for (int sk = 0; sk < 50; sk++) {
        past[sk * 6] = 1;
    }
    auto skill = [&](int n, int co) {
        memset(c.inbuf, 0, 16);
        c.inbuf[0] = CL_CMD_SKILL;
        put_u32(c.inbuf + 1, (unsigned)n);
        put_u32(c.inbuf + 5, (unsigned)co);
        c.in_len = 16;
        game().client_commands.run(c);
        c.in_len = 0;
        Digest told; /* what he is told: not checked here */
        ear.fold(told);
    };

    world.chars[litan].skill_nr = 0;
    world.chars[litan].skill_target1 = 0;
    for (int n = 50; n <= 99; n++) {
        skill(n, 1);
    }
    CHECK(v(world.chars[litan].skill_nr) == 0);
    CHECK(v(world.chars[litan].skill_target1) == 0);

    /* the last real skill, one he has, is still taken */
    world.chars[litan].skill[49][0] = 1;
    skill(49, 1);
    CHECK(v(world.chars[litan].skill_nr) == 49);
    CHECK(v(world.chars[litan].skill_target1) == 1);
}

TEST_CASE("client commands: the account data never writes past the description")
{
    /* the player templates' text slots hold old bytes after the first 78
       (what the client fills); with no NUL in those 78, text[1] and text[2]
       ran on into them, and for template 77 (female Templar) the description
       came out 212 characters long: strcat wrote past description[200] into
       kindred, player and pass1 */
    OpenWorld w;
    const int litan = 1344;
    Listener ear(MAXPLAYER - 1);
    ear.attach(litan);
    Connection &c = ear.c;
    c.state = LoginState::normal;
    memcpy(world.chars[litan].text, CharTemplate(CT_TEMPLAR_F)->text, sizeof(world.chars[litan].text));
    const struct character before = world.chars[litan];

    for (int slot = 0; slot < 3; slot++) {
        for (int pos = 0; pos <= 65; pos += 13) {
            memset(c.inbuf, 0, 16);
            c.inbuf[0] = CL_CMD_SETUSER;
            c.inbuf[1] = (unsigned char)slot;
            c.inbuf[2] = (unsigned char)pos;
            memset(c.inbuf + 3, slot == 0 ? 'q' : 'x', 13); /* no NUL anywhere */
            c.in_len = 16;
            game().client_commands.run(c);
            c.in_len = 0;
            Digest told;
            ear.fold(told);
        }
    }
    CHECK(strlen(world.chars[litan].description) < LENDESC);
    CHECK(v(world.chars[litan].kindred) == v(before.kindred));
    CHECK(v(world.chars[litan].player) == v(before.player));
    CHECK(v(world.chars[litan].pass1) == v(before.pass1));
    CHECK(v(world.chars[litan].pass2) == v(before.pass2));
}

TEST_CASE("client commands: the settings message sets the name and the description when it arrives")
{
    OpenWorld w;
    game().item_pool.init();
    LogTo log("userdata.log");

    const int litan = 1344;
    Listener ear(MAXPLAYER - 1);
    ear.attach(litan);
    ear.c.state = LoginState::normal;
    struct character &me = world.chars[litan];
    me.flags |= CF_NEWUSER;

    auto send = [&](const char *name, const char *description) {
        merc_Envelope e = merc_Envelope_init_zero;
        e.which_body = merc_Envelope_user_data_tag;
        snprintf(e.body.user_data.name, sizeof(e.body.user_data.name), "%s", name);
        snprintf(e.body.user_data.description, sizeof(e.body.user_data.description), "%s", description);
        unsigned char buf[ENVELOPE_HEADER + ENVELOPE_MAX];
        size_t n = envelope_encode(e, CL_PROTO, buf, sizeof(buf));
        REQUIRE(n);
        game().client_commands.run_message(ear.c, buf + ENVELOPE_HEADER, n - ENVELOPE_HEADER);
    };

    /* a description without the name is rejected and replaced */
    send("Zorbazan", "Quite a tall person indeed.");
    CHECK(strcmp(me.name, "Zorbazan") == 0);
    CHECK((me.flags & CF_NEWUSER) == 0);
    CHECK(strstr(me.description, "nondescript") != nullptr);

    /* one with the name stays; the second 78 characters follow the first */
    std::string long_text = "Zorbazan is " + std::string(66, 'a') + " " + std::string(60, 'b');
    send("Ignored", long_text.c_str());
    CHECK(strcmp(me.name, "Zorbazan") == 0); /* a named character keeps its name */
    CHECK(std::string(me.description) == long_text);

    /* a name that is not a name is refused for a new character */
    me.flags |= CF_NEWUSER;
    send("Bad1", "Bad1 is here for a while.");
    CHECK(strcmp(me.name, "Zorbazan") == 0);
}
