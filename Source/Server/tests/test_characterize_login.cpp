/*
 * Characterisation test for logging in (tick.cpp: the challenge
 * commands, plr_state's login steps plr_newlogin and plr_login, the
 * full-server queue cap()/set_cap() in helper.cpp, plr_logout and the
 * timeouts; now LoginFlow, game/login_flow.cpp). Four connections, opened as simulate opens them, ask for a
 * new character or log one in, answer the challenge right or wrong, with
 * an old or a current client, any race, a wrong character number or
 * password, a deleted, kicked, banned or already playing character, a
 * god, a player whose body still lies somewhere, while the server is
 * full and others queue with their priorities; they idle, time out, log
 * out for any reason. Everything sent, the connections' fields, the
 * characters and the log are folded into a digest. Recorded on the code
 * before it moved into classes; see test_characterize.cpp for the idea.
 */
#include "testutil.h"

#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <string>
#include <vector>

#include "core/server.h"
#include "net/connection.h"
#include "net/protocol.h"
#include "app/game.h"
#include "app/app.h"

#include "characterize.h"
#include "game/god/god.h"

namespace {

void fold_log_lines(Digest &d, const std::string &file)
{
    std::string text = read_file(file);
    size_t pos = 0;
    while (pos < text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) {
            end = text.size();
        }
        std::string line = text.substr(pos, end - pos);
        size_t cut = line.find(": "); /* after the time */
        line = cut == std::string::npos ? line : line.substr(cut + 2);
        for (char ch : line) {
            d.add(ch);
        }
        d.add('\n');
        pos = end + 1;
    }
}

/* everything waiting for the client: this tick's packets and the ring */
void fold_sent(Digest &d, Connection &c)
{
    for (int i = 0; i < c.tptr; i++) {
        d.add(c.tbuf[i]);
    }
    c.tptr = 0;
    while (c.iptr != c.optr) {
        unsigned char *data;
        int len = c.pending(&data);
        for (int i = 0; i < len; i++) {
            d.add(data[i]);
        }
        c.sent(len);
    }
}

void fold_conn(Digest &d, const Connection &c)
{
    d.add(c.sock != 0);
    d.add((unsigned)c.state);
    d.add(c.usnr);
    d.add(c.pass1);
    d.add(c.pass2);
    d.add(c.challenge);
    d.add(c.lasttick);
    d.add(c.lasttick2);
    d.add(c.prio);
    d.add(c.version);
    d.add(c.race);
    d.add(c.ticker_started);
    d.add(c.ltick);
    d.add(c.unique);
    d.add(c.cpl.mode);
}

void packet(Connection &c, unsigned char cmd, unsigned a, unsigned b, unsigned e)
{
    memset(c.inbuf, 0, 16);
    c.inbuf[0] = cmd;
    put_u32(c.inbuf + 1, a);
    put_u32(c.inbuf + 5, b);
    put_u32(c.inbuf + 9, e);
}

} // namespace

TEST_CASE("characterize: logging in")
{
    OpenWorld w;
    srandom(5);
    game().item_pool.init();
    ensure_see_map();
    LogTo log("login.log");
    struct SimulatedClock { /* logins and logouts read the clock */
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
    const int known[] = {litan, dorun};
    for (int cn : known) {
        REQUIRE(v(world.chars[cn].used) == USE_NONACTIVE);
    }
    /* addresses as the socket gives them (network order): bans and the net history compare the first three bytes */
    const unsigned homes[] = {0x0100007f, 0x0102000a, 0x05040302}, banned = 0x010010ac;
    game().bans.add("test", "somebody", banned);

    const int conns[] = {MAXPLAYER - 1, MAXPLAYER - 2, MAXPLAYER - 3, MAXPLAYER - 4};
    for (int nr : conns) {
        if (!game().net.connection(nr).tbuf) {
            game().net.connection(nr).allocate();
        }
        game().net.connection(nr).sock = 0;
    }
    const unsigned long long flags_kept = ~(unsigned long long)(CF_KICKED | CF_GOD | CF_GOLDEN | CF_IMP | CF_STAFF |
                                                                CF_BLACK | CF_PASSWD | CF_INVISIBLE);

    Rng r(808);
    Digest d;
    const int rounds = 900;
    static const unsigned long long checkpoints[] = {5383453280456968216ULL, 15127981693297213139ULL,
                                                     17247090758230534989ULL};
    int body = 0, recall = STATS_ITEM1 + 10;
    std::vector<int> made; /* characters made by new logins here */

    for (int round = 0; round < rounds; round++) {
        int nr = conns[r.next(4)];
        Connection &c = game().net.connection(nr);

        /* a new connection in the slot */
        if (c.sock) {
            close(c.sock);
            deflateEnd(&c.zs);
            c.sock = 0;
            if (c.usnr && c.usnr < MAXCHARS && world.chars[c.usnr].player == nr) {
                world.chars[c.usnr].player = 0;
            }
        }
        REQUIRE(c.open(open("/dev/null", O_RDWR), r.next(6) == 0 ? banned : homes[r.next(3)]));
        memset(c.passwd, 0, sizeof(c.passwd));

        /* the world around: the full-server queue */
        if (r.next(3) == 0) {
            game().login.set_limit(Character(), r.next(4) == 0 ? 0 : r.range(1, 4));
        }
        world.globals->players_online = r.range(0, 4);
        for (int other : conns) { /* the others wait with some priority */
            if (other != nr && game().net.connection(other).sock &&
                game().net.connection(other).state != LoginState::normal) {
                game().net.connection(other).prio = r.range(0, 60);
            }
        }

        /* the character to log in as: an old player (his bodies let him past the queue) or a new one */
        int cn = !made.empty() && r.next(2) ? made[r.next((int)made.size())] : known[r.next(2)];
        struct character &ch = world.chars[cn];
        bool emptied = false;
        if (ch.used != USE_ACTIVE) {
            ch.flags &= flags_kept;
            static const unsigned long long extra[] = {CF_KICKED, CF_GOD,   CF_GOLDEN, CF_IMP,
                                                       CF_STAFF,  CF_BLACK, CF_PASSWD};
            for (unsigned long long f : extra) {
                if (r.next(7) == 0) {
                    ch.flags |= f;
                }
            }
            snprintf(ch.passwd, sizeof(ch.passwd), "secret");
            if (r.next(12) == 0) {
                ch.used = USE_EMPTY;
                emptied = true;
            }
            if (r.next(5) == 0) { /* an active teleport, which a login removes */
                Rng ir(round);
                craft_item(recall, ir, SK_RECALL, IF_SPELL);
                world.items[recall].carried = cn;
                ch.spell[r.next(20)] = recall;
            }
        }
        if (body) { /* a body of his lies somewhere, or not */
            world.chars[body].used = USE_EMPTY;
            body = 0;
        }
        if (r.next(6) == 0) {
            for (int b = MAXCHARS - 1; b > 1 && !body; b--) {
                if (world.chars[b].used == USE_EMPTY) {
                    body = b;
                }
            }
            world.chars[body].used = USE_ACTIVE;
            world.chars[body].flags = CF_BODY;
            world.chars[body].data[CHD_CORPSEOWNER] = cn;
        }

        /* before the login: a unique id, a password */
        if (r.next(4) == 0) {
            packet(c, CL_CMD_UNIQUE, r.next(2) ? 0 : 0x55, 0, 0);
            game().client_commands.run(game().net.connection(nr));
        }
        if (r.next(3) == 0) {
            packet(c, CL_PASSWD, 0, 0, 0);
            snprintf((char *)c.inbuf + 1, 15, "%s", r.next(2) ? "secret" : "wrong");
            game().client_commands.run(game().net.connection(nr));
        }
        d.add(round);
        fold_conn(d, c);
        fold_sent(d, c);

        /* the login request */
        bool fresh = r.next(3) == 0;
        if (fresh) {
            packet(c, CL_NEWLOGIN, 0, 0, 0);
        } else {
            static const int wrong[] = {0, -1, MAXCHARS, 5}; /* 5: an NPC, refused (it used to be taken over) */
            int who = r.next(8) == 0 ? wrong[r.next(4)] : cn;
            unsigned p1 = who > 0 && who < MAXCHARS ? world.chars[who].pass1 : 0;
            unsigned p2 = who > 0 && who < MAXCHARS ? world.chars[who].pass2 : 0;
            if (r.next(8) == 0) {
                p1 ^= 1;
            }
            if (r.next(4) == 0) {
                p2 ^= 7;
            }
            packet(c, CL_LOGIN, (unsigned)who, p1, p2);
        }
        game().client_commands.run(game().net.connection(nr));
        fold_conn(d, c);
        fold_sent(d, c);

        /* the challenge's answer: right or wrong, an old or a current client, a race */
        if (c.sock && r.next(10)) {
            static const int races[] = {
                    CT_MERCENARY_M, CT_TEMPLAR_M, CT_HARAKIM_M, CT_MERCENARY_F, CT_TEMPLAR_F, CT_HARAKIM_F, 7, 0};
            unsigned answer = xcrypt(c.challenge) ^ (r.next(10) == 0 ? 1 : 0);
            if (r.next(20) == 0) { /* a state no code sets any more */
                c.state = LoginState::challenge;
            }
            packet(c, CL_CHALLENGE, answer, r.next(8) == 0 ? MINVERSION - 1 : VERSION, (unsigned)races[r.next(8)]);
            game().client_commands.run(game().net.connection(nr));
            fold_conn(d, c);
            fold_sent(d, c);
        }

        /* some ticks of the login phase: waiting in the queue, timeouts */
        int steps = r.range(1, 5);
        for (int s = 0; s < steps && c.sock; s++) {
            static const int waits[] = {
                    1,          TICKS * 9,      TICKS * 11, TICKS * 16,    TICKS * 61, TICKS * 10, TICKS * 10 + 1,
                    TICKS * 15, TICKS * 15 + 1, TICKS * 60, TICKS * 60 + 1};
            bool queued = c.state == LoginState::cap || c.state == LoginState::newcap;
            world.globals->ticker += queued && r.next(2) ? TICKS * 10 + r.range(0, 1) : waits[r.next(11)];
            if (r.next(4) == 0) {
                game().login.set_limit(Character(), 0);
            }
            game().login.step(c);
            d.add(s);
            fold_conn(d, c);
            fold_sent(d, c);
        }
        if (int u = (int)c.usnr; u > 0 && u < MAXCHARS) {
            fold_char(d, u);
            if (fresh && c.state == LoginState::normal && made.size() < 6) {
                made.push_back(u);
            }
        }

        /* leave again (or stay, and be logged in twice next time) */
        if (c.sock && c.state == LoginState::normal && r.next(3)) {
            static const int reasons[] = {LO_EXIT, LO_IDLE, LO_SHUTDOWN, LO_TAVERN, 0, LO_KICKED};
            int u = (int)c.usnr;
            if (u > 0 && u < MAXCHARS) {
                struct character &me = world.chars[u];
                me.a_hp = me.hp[5] * 1000;
                if (r.next(3) == 0) { /* away from the temple: an idle logout leaves a lag scroll */
                    int m = me.x + me.y * MAPX;
                    if (world.map[m].ch == (unsigned)u) {
                        world.map[m].ch = 0;
                    }
                    stand(u, me.temple_x + r.range(8, 30), me.temple_y + r.range(-3, 3));
                }
                if (r.next(4) == 0) { /* half a step done */
                    me.tox = me.x + 1;
                    me.toy = me.y;
                    world.map[me.tox + me.toy * MAPX].to_ch = u;
                }
                me.light = r.next(4) == 0 ? r.range(1, 50) : 0;
                if (r.next(4) == 0) {
                    me.citem = 0x80000000 | (unsigned)r.range(1, 900);
                }
                if (r.next(10) == 0) {
                    god_build(Character(u), 0);
                }
            }
            game().login.log_out(Character(u), nr, reasons[r.next(6)]);
            fold_conn(d, c);
            fold_sent(d, c);
            if (u > 0 && u < MAXCHARS) {
                fold_char(d, u);
            }
        }
        if (emptied && ch.used == USE_EMPTY) {
            ch.used = USE_NONACTIVE;
        }
        d.add(world.globals->queuesize);
        d.add(world.globals->players_created);
        d.add((unsigned long long)(world.globals->flags & GF_CAP));

        if ((round + 1) % (rounds / 3) == 0) {
            int at = (round + 1) / (rounds / 3) - 1;
            MESSAGE("login digest after ", round + 1, ": ", d.h);
            REQUIRE(d.h == checkpoints[at]); /* stop at the first difference (mutation checks) */
        }
    }

    for (int nr : conns) { /* close what is still open */
        if (game().net.connection(nr).sock) {
            close(game().net.connection(nr).sock);
            deflateEnd(&game().net.connection(nr).zs);
            game().net.connection(nr).sock = 0;
        }
    }
    game().login.set_limit(Character(), 0);
    fold_log_lines(d, log.file);
    MESSAGE("login digest ", d.h);
    CHECK(d.h == 4569290169641797653ULL);
}

TEST_CASE("logging in: only as a player character")
{
    /* log_in() checked the number and pass1 but not that the character is
       a player: with an NPC's number and its pass1 a client took that NPC
       over. It is refused now like a wrong password. */
    OpenWorld w;
    game().item_pool.init();
    ensure_see_map();
    game().clock.set_mode(Clock::Mode::simulated);
    const int litan = 1344;
    int npc = 0;
    for (int cn = 2; cn < MAXCHARS && !npc; cn++) {
        if (world.chars[cn].used == USE_ACTIVE && !(world.chars[cn].flags & (CF_PLAYER | CF_BODY))) {
            npc = cn;
        }
    }
    REQUIRE(npc);
    /* a place to put it (an NPC's tavern is 0,0, where placing it fails) */
    world.chars[npc].tavern_x = HOME_MERCENARY_X;
    world.chars[npc].tavern_y = HOME_MERCENARY_Y;
    const int nr = MAXPLAYER - 1;
    Connection &c = game().net.connection(nr);
    if (!c.tbuf) {
        c.allocate();
    }
    auto login = [&](int cn) {
        if (c.sock) {
            close(c.sock);
            deflateEnd(&c.zs);
            c.sock = 0;
        }
        REQUIRE(c.open(open("/dev/null", O_RDWR), 0x0100007f));
        memset(c.passwd, 0, sizeof(c.passwd));
        c.usnr = cn;
        c.pass1 = world.chars[cn].pass1;
        c.pass2 = world.chars[cn].pass2;
        c.version = VERSION;
        c.state = LoginState::login;
        capture_stderr([&] { game().login.step(c); }); /* the login state runs log_in() */
        return c.state;
    };
    const unsigned npc_player = world.chars[npc].player;
    CHECK(login(npc) != LoginState::normal);
    CHECK(v(world.chars[npc].player) == npc_player);
    CHECK(login(litan) == LoginState::normal); /* a player with the right key still comes in */
    CHECK(v(world.chars[litan].player) == (unsigned)nr);
    world.chars[litan].player = 0;
    if (c.sock) {
        close(c.sock);
        deflateEnd(&c.zs);
        c.sock = 0;
    }
    game().clock.set_mode(Clock::Mode::real);
}
