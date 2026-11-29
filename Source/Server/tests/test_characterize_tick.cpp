/*
 * Characterisation test for the tick's own upkeep of characters
 * (game/tick.cpp), which the golden scenarios never reach: a lagging
 * player turned to stone and back (with the companion), the character
 * sanity checks (invalid position, not on its tile, items, depot, worn
 * and spell slots that point at items not theirs, a stoned NPC without a
 * master), the inactive-player expiry rule (it only logs), old NPC bodies
 * removed, and the bad-word and say counters running down.
 */
#include "testutil.h"

#include <fcntl.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include <vector>

#include "core/server.h"
#include "core/funcs.h"
#include "core/chardata.h"
#include "app/game.h"
#include "app/app.h"

#include "characterize.h"

/* tick.cpp, not in a header */
int check_valid(int cn);
void check_expire(int cn);
void stone_gc(int cn, int mode);

namespace {

void fold_log(Digest &d, const std::string &file)
{
    std::string text = read_file(file);
    size_t pos = 0;
    int lines = 0;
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
        lines++;
        pos = end + 1;
    }
    d.add(lines);
}

int free_char_slot(void)
{
    for (int cn = MAXCHARS - 1; cn > 0; cn--) {
        if (world.chars[cn].used == USE_EMPTY) {
            return cn;
        }
    }
    FAIL("no free character slot");
    return 0;
}

/* a copy of NPC npc standing near x, y */
int npc_copy(int npc, int x, int y)
{
    int cn = free_char_slot();
    world.chars[cn] = world.chars[npc];
    memset(world.chars[cn].item, 0, sizeof(world.chars[cn].item));
    memset(world.chars[cn].worn, 0, sizeof(world.chars[cn].worn));
    memset(world.chars[cn].spell, 0, sizeof(world.chars[cn].spell));
    world.chars[cn].citem = 0;
    stand(cn, x, y);
    return cn;
}

template <typename T> void fold_records(Digest &d, const Records<T> &rec)
{
    fold_bytes(d, rec.data(), rec.count() * sizeof(T));
}

} // namespace

TEST_CASE("characterize: the tick's checks of a character")
{
    OpenWorld w;
    srandom(3);
    game().item_pool.init();
    ensure_see_map();
    game().clock.set_mode(Clock::Mode::simulated);
    std::string file = (w.dir.path / "checks.log").string();
    LogTo log(file);
    Digest d;
    Rng r(3);
    int npc = first_npc();

    /* at an invalid position: dies */
    for (int bad = 0; bad < 4; bad++) {
        int cn = npc_copy(npc, 400, 400 + 3 * bad);
        int m = world.chars[cn].x + world.chars[cn].y * MAPX;
        world.map[m].ch = 0;
        const int xs[] = {0, MAPX - 1, 300, 300}, ys[] = {300, 300, 0, MAPY - 1};
        world.chars[cn].x = xs[bad];
        world.chars[cn].y = ys[bad];
        d.add(check_valid(cn));
        fold_char(d, cn);
    }
    /* not on its tile: put back, or dropped elsewhere when someone else stands there */
    for (int other = 0; other < 2; other++) {
        int cn = npc_copy(npc, 420, 400 + 3 * other);
        int m = world.chars[cn].x + world.chars[cn].y * MAPX;
        world.map[m].ch = other ? npc : 0;
        d.add(check_valid(cn));
        fold_char(d, cn);
        d.add(world.map[m].ch);
    }
    /* slots pointing at items that are not theirs (another owner, unused), some fine */
    for (int building = 0; building < 2; building++) {
        int cn = npc_copy(npc, 440, 400 + 3 * building);
        struct character &c = world.chars[cn];
        for (int n = 0; n < 40; n++) {
            int in = STATS_ITEM1 + 100 * building + n;
            craft_item(in, r, 10, IF_TAKE);
            world.items[in].carried = (n > 0 && r.next(3)) ? cn : npc;
            if (r.next(5) == 0) {
                world.items[in].used = USE_EMPTY;
            }
            if (n < 20) {
                c.worn[n] = in;
                c.spell[n] = (n % 3) ? in : 0;
            }
            c.item[n] = in;
            if (n < 30) {
                c.depot[n] = in;
            }
        }
        if (building) {
            c.flags |= CF_BUILDMODE;
        }
        d.add(check_valid(cn));
        fold_char(d, cn);
    }
    /* stoned NPCs: without a master, with an inactive one, with an active one */
    for (int k = 0; k < 3; k++) {
        int cn = npc_copy(npc, 460, 400 + 3 * k);
        world.chars[cn].flags |= CF_STONED;
        world.chars[cn].data[CHD_MASTER] = k == 0 ? 0 : k == 1 ? free_char_slot() : npc;
        d.add(check_valid(cn));
        d.add((long long)world.chars[cn].flags);
    }

    /* a stoned player's companion is stoned too (and freed): only an active
       companion that has him as its master */
    {
        int pl = the_players()[0];
        for (int k = 0; k < 6; k++) {
            int comp = npc_copy(npc, 480, 400 + 3 * k);
            world.chars[comp].data[CHD_MASTER] = k == 4 ? npc : pl;
            if (k == 3) {
                world.chars[comp].used = USE_NONACTIVE;
            }
            int who = k == 1 ? npc : pl;
            world.chars[who].data[CHD_COMPANION] = k == 2 ? 0 : comp;
            for (int mode : {1, 0, 1}) {
                stone_gc(who, mode);
                d.add((long long)world.chars[comp].flags);
            }
            world.chars[who].data[CHD_COMPANION] = 0;
        }
    }

    /* the expiry rule: by experience and time since the last login */
    const int points[] = {0, 1, 9999, 10000, 99999, 100000, 999999, 1000000, 5000000};
    const int days[] = {0, 2, 3, 4, 6, 7, 8, 13, 14, 15, 27, 28, 29, 41, 42, 43};
    int cn = the_players()[0];
    for (int p : points) {
        for (int day : days) {
            world.chars[cn].points_tot = p;
            for (int off = -1; off <= 1; off++) {
                world.chars[cn].login_date = (int)(merc_time() - day * 24 * 60 * 60 + off);
                check_expire(cn);
            }
        }
    }
    fold_log(d, file);
    CHECK(d.h == 5608617583063468967ULL);
}

TEST_CASE("characterize: the tick's upkeep: lag, old bodies, counters")
{
    OpenWorld w;
    srandom(4);
    ensure_see_map(); /* the tick runs every character: set up as serve does */
    game().pathfinder.init();
    game().riddles.init();
    game().item_pool.init();
    game().clock.set_mode(Clock::Mode::simulated);
    std::string file = (w.dir.path / "upkeep.log").string();
    LogTo log(file);
    Digest d;
    int npc = first_npc();
    Rng r(4);

    /* Litan playing on a connection whose other end the test reads */
    const int litan = 1344;
    stand(litan, 500, 500);
    struct character &me = world.chars[litan];
    me.data[CHD_LAG] = 30;
    me.data[CHD_BADWORDS] = 40;
    me.data[CHD_SAYCOUNT] = 25;
    int sv[2];
    REQUIRE(socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0);
    fcntl(sv[0], F_SETFL, O_NONBLOCK);
    fcntl(sv[1], F_SETFL, O_NONBLOCK);
    const int nr = MAXPLAYER - 1;
    Connection &c = game().net.connection(nr);
    if (!c.tbuf) {
        c.allocate();
    }
    REQUIRE(c.open(sv[0], 0x0100007f));
    c.state = LoginState::normal;
    c.usnr = litan;
    me.player = nr;

    /* his companion, and NPC bodies about to be old, a player's body */
    int comp = npc_copy(npc, 505, 500);
    world.chars[comp].data[CHD_MASTER] = litan;
    me.data[CHD_COMPANION] = comp;
    std::vector<int> bodies;
    for (int k = 0; k < 3; k++) {
        int b = npc_copy(npc, 510, 500 + 3 * k);
        world.chars[b].flags |= CF_BODY;
        world.chars[b].used = USE_NONACTIVE;
        if (k == 2) {
            world.chars[b].flags |= CF_PLAYER;
        }
        world.chars[b].data[CHD_BODY_AGE] = TICKS * 60 * 30 - 5 + 3 * k;
        bodies.push_back(b);
    }
    /* a second player on a connection, lag control off: never stoned */
    int other = free_char_slot();
    world.chars[other] = me;
    world.chars[other].player = 0;
    world.chars[other].data[CHD_LAG] = 0;
    world.chars[other].data[CHD_COMPANION] = 0;
    memset(world.chars[other].item, 0, sizeof(world.chars[other].item));
    memset(world.chars[other].worn, 0, sizeof(world.chars[other].worn));
    memset(world.chars[other].spell, 0, sizeof(world.chars[other].spell));
    memset(world.chars[other].depot, 0, sizeof(world.chars[other].depot));
    world.chars[other].citem = 0;
    stand(other, 520, 500);
    int sv2[2];
    REQUIRE(socketpair(AF_UNIX, SOCK_STREAM, 0, sv2) == 0);
    fcntl(sv2[0], F_SETFL, O_NONBLOCK);
    fcntl(sv2[1], F_SETFL, O_NONBLOCK);
    Connection &c2 = game().net.connection(nr - 1);
    if (!c2.tbuf) {
        c2.allocate();
    }
    REQUIRE(c2.open(sv2[0], 0x0200007f));
    c2.state = LoginState::normal;
    c2.usnr = other;
    world.chars[other].player = nr - 1;

    /* the sanity check of a character runs when ticker & 1023 matches its number */
    world.globals->ticker = (litan & 1023) - 20;
    /* an inactive player due for the expiry check during the run (a number above 1023) */
    int sleeper = 0;
    for (int n = 1024 + (litan & 1023) + 10; n < MAXCHARS; n += 1024) {
        if (world.chars[n].used == USE_EMPTY) {
            sleeper = n;
            break;
        }
    }
    REQUIRE(sleeper);
    world.chars[sleeper] = world.chars[other];
    world.chars[sleeper].used = USE_NONACTIVE;
    world.chars[sleeper].player = 0;
    world.chars[sleeper].x = world.chars[sleeper].y = 0;
    world.chars[sleeper].login_date = 1;
    /* an NPC with an item slot not its own, checked at another tick */
    int messy = npc_copy(npc, 530, 500);
    world.chars[messy].item[5] = STATS_ITEM1 + 7;
    craft_item(STATS_ITEM1 + 7, r, 10, IF_TAKE);
    world.items[STATS_ITEM1 + 7].carried = npc;

    char sink[65536];
    for (int t = 0; t < 140; t++) {
        /* the client answers ticks only now and then: lag comes and goes */
        if (t < 40 || t > 101) {
            c.rtick = c.ltick;
        } else if (t == 101) { /* exactly at the edge: still stoned */
            c.rtick = c.ltick + 1 - (me.data[CHD_LAG] - TICKS);
        }
        c.lasttick = c.lasttick2 = world.globals->ticker; /* not idle */
        c2.lasttick = c2.lasttick2 = world.globals->ticker;
        if (t > 50) { /* the second player lags too */
            c2.rtick = 0;
        } else {
            c2.rtick = c2.ltick;
        }
        game().step();
        while (read(sv[1], sink, sizeof(sink)) > 0) {
        }
        while (read(sv2[1], sink, sizeof(sink)) > 0) {
        }
        d.add(world.globals->character_cnt);
        d.add(world.globals->awake);
        d.add(world.globals->body);
        d.add(world.globals->players_online);
        d.add((long long)world.chars[other].flags);
        d.add(t);
        d.add((long long)me.flags);
        d.add((long long)world.chars[comp].flags);
        d.add(me.data[CHD_BADWORDS]);
        d.add(me.data[CHD_SAYCOUNT]);
        for (int b : bodies) {
            d.add(world.chars[b].used);
            d.add(world.chars[b].data[CHD_BODY_AGE]);
        }
    }
    me.player = 0;
    c.usnr = 0;
    close(c.sock);
    c.sock = 0;
    deflateEnd(&c.zs);
    close(sv[1]);
    world.chars[other].player = 0;
    c2.usnr = 0;
    close(c2.sock);
    c2.sock = 0;
    deflateEnd(&c2.zs);
    close(sv2[1]);
    fold_records(d, world.chars);
    fold_log(d, file);
    CHECK(d.h == 16130841614085136747ULL);
}
