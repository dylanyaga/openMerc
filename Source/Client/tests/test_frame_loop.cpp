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
 * The frame loop (game/frame_loop.cpp) and the exit button (game/logout.cpp)
 * on a clock the test sets: which command each step sends and when, the
 * draw-or-skip rule, the shop and look timers. The drawing itself is a stub
 * that counts the frames asked for.
 */
#include "doctest.h"
#include "interface_doubles.h"
#include "null_platform.h"
#include "game/frame_loop.h"

#include <cmath>
#include <functional>

namespace {

/* a platform whose clock is the test's: it stands still but for the waiting */
struct ClockPlatform : NullPlatform {
    unsigned int now = 0;
    void sleep(int ms) override
    {
        now += (unsigned)ms;
    }
    unsigned int ticks_ms(void) override
    {
        return now;
    }
};

/* counts the frames shown */
struct CountRenderer : NullRenderer {
    int flipped = 0;
    bool paced = false;            /* by the display */
    std::vector<float> between;    /* how far between the ticks each frame shown was */
    std::function<void()> on_flip; /* time goes by */
    Renderer *old = app().renderer;
    CountRenderer()
    {
        app().renderer = this;
    }
    ~CountRenderer() override
    {
        app().renderer = old;
    }
    bool seen = true; /* the window is not minimized */
    int isvisible(void) override
    {
        return seen;
    }
    void flip(void) override
    {
        flipped++;
        between.push_back(client().screen.interp_f);
        if (on_flip) {
            on_flip();
        }
    }
    bool smooth(void) override
    {
        return paced;
    }
};

/* the client's state as a fresh session has it, a clock at `now`, a socket that records */
struct LoopScene {
    ClockPlatform clock;
    Platform *old = app().platform;
    CountRenderer shows;
    WithSocket net;
    WithSound sound;
    FrameLoop loop;
    LoopScene()
    {
        app().platform = &clock;
        static struct cmap tiles[TILEX * TILEY];
        fresh_world();
        client().world.map = tiles;
        client().frames = FrameStats{};
        client().logout = Logout{};
        client().screen = ScreenState{};
        client().input.xmove = 0;
        client().settings.pdata.changed = 0;
        client().net.t_size = 0;
        app().quit = 0;
    }
    ~LoopScene()
    {
        app().platform = old;
    }
    std::string sent()
    {
        return net.sent();
    }
};

} // namespace

TEST_CASE("frame loop: the clock goes on by a tick, or by the tick's share of what is queued")
{
    LoopScene s;
    s.loop.clock();
    CHECK(s.loop.t == (unsigned)TICK);
    CHECK(client().frames.xtime == TICK);
    CHECK(client().frames.xtime == TICK);
    client().net.t_size = 4; /* four ticks queued: each frame is a quarter shorter... */
    s.loop.clock();
    CHECK(s.loop.t == (unsigned)(TICK + TICK * QSIZE / 4));
    client().net.t_size = 0;
}

TEST_CASE("frame loop: a frame is drawn while the clock is ahead, skipped when it is behind, and drawn after 100 skips")
{
    LoopScene s;
    s.loop.t = 100;
    s.clock.now = 50; /* time to spare */
    s.loop.draw();
    CHECK(s.shows.flipped == 1);
    CHECK(s.clock.now == 100); /* shown when its time had come */
    CHECK(client().frames.idle == 50);
    s.clock.now = 200; /* behind */
    for (int i = 0; i < 101; i++) {
        s.loop.draw();
    }
    CHECK(s.shows.flipped == 1);
    CHECK(s.loop.skip == 101);
    CHECK(s.loop.skipinrow == 101);
    s.loop.draw(); /* more than 100 in a row: draw anyway */
    CHECK(s.shows.flipped == 2);
    CHECK(s.loop.skipinrow == 0);
}

/* a display that shows a picture `hz` times a second: flip() returns when it has taken one */
struct Display {
    LoopScene &s;
    double hz;
    int pictures = 0;          /* it has taken since the clock was at 0 */
    std::vector<double> world; /* the time of the world each picture showed, in ticks */
    explicit Display(LoopScene &scene, double rate) : s(scene), hz(rate)
    {
        s.shows.paced = true;
        s.shows.on_flip = [this] {
            world.push_back(client().world.ticker + (double)client().screen.interp_f - 1.0);
            do {
                pictures++;
            } while (std::lround(pictures * 1000.0 / hz) <= (long)s.clock.now);
            s.clock.now = (unsigned)std::lround(pictures * 1000.0 / hz);
        };
        s.loop.init = 1;
        s.clock.now = s.loop.t = 10000;
        s.loop.clock();
    }
    /* `count` ticks, each applied (or none came) and drawn as frame() does it */
    void play(int count, bool came = true)
    {
        for (int n = 0; n < count; n++) {
            s.loop.fresh = came;
            client().world.ticker += came;
            s.loop.draw();
            s.loop.clock();
        }
    }
};

TEST_CASE("frame loop: between the ticks the world moves on evenly, whatever the display's pace")
{
    for (double hz : {60.0, 75.0, 120.0, 144.0}) {
        CAPTURE(hz);
        LoopScene s;
        Display d(s, hz);
        const double even = 1000.0 / hz / TICK;

        d.play(40);
        REQUIRE(d.world.size() > 100);
        for (size_t n = 1; n < d.world.size(); n++) {
            const double step = d.world[n] - d.world[n - 1];

            CAPTURE(n);
            CHECK(std::abs(step - even) < 1.6 / TICK); /* (the clock tells whole milliseconds) */
        }
    }
}

TEST_CASE("frame loop: while no tick comes the picture stands still, it does not play the last movement again")
{
    LoopScene s;
    Display d(s, 60.0);

    d.play(2);
    const size_t before = d.world.size();
    const double at = client().world.ticker;

    d.play(3, false);
    REQUIRE(d.world.size() > before + 5);
    for (size_t n = before; n < d.world.size(); n++) {
        CHECK(d.world[n] == at);
    }
    d.play(1); /* and goes on from there */
    CHECK(d.world.back() > at);
}

TEST_CASE("frame loop: nothing is drawn or shown while the window is minimized, and the time is slept away")
{
    for (bool paced : {false, true}) {
        LoopScene s;

        s.shows.paced = paced;
        s.shows.seen = false;
        s.loop.init = 1;
        s.loop.fresh = true;
        s.clock.now = 1000;
        s.loop.t = 1000 + TICK;
        s.loop.draw();
        CHECK(s.shows.flipped == 0);
        CHECK(s.clock.now == 1000 + TICK);
        CHECK(s.loop.skip == 0);
        s.shows.seen = true;
        s.shows.on_flip = [&] {
            s.clock.now += 10;
        };
        s.loop.t += TICK;
        s.loop.draw();
        CHECK(s.shows.flipped > 0);
    }
}

TEST_CASE("frame loop: a queue near its usual length changes the clock's pace gently, a long one at once")
{
    LoopScene s;
    int least = 1000, most = 0;

    for (int n = 0; n < 60; n++) { /* the queue is one short every seventh tick, as it is on a quiet network */
        client().net.t_size = n % 7 ? QSIZE : QSIZE - 1;
        s.loop.clock();
        least = min(least, s.loop.tick_ms), most = max(most, s.loop.tick_ms);
    }
    CHECK(least >= TICK - 1);
    CHECK(most <= TICK + 2);
    for (int n = 0; n < 60; n++) { /* one short all the time: it slows down until the queue has filled up */
        client().net.t_size = QSIZE - 1;
        s.loop.clock();
    }
    CHECK(s.loop.tick_ms >= TICK * QSIZE / (QSIZE - 1));
    client().net.t_size = QSIZE * 2;
    s.loop.clock();
    CHECK(s.loop.tick_ms <= TICK / 2 + 1);
    client().net.t_size = 0;
}

TEST_CASE("frame loop: the tick count goes to the server on every 16th tick")
{
    LoopScene s;
    for (int ticker : {0, 1, 15, 16, 17, 32}) {
        client().world.ticker = ticker;
        s.loop.heartbeat();
        CHECK(s.sent() == (ticker % 16 ? "" : "tick " + std::to_string(ticker)));
    }
}

TEST_CASE("frame loop: the autowalk moves towards its edge once in four frames")
{
    LoopScene s;
    client().frames.xtime = 1; /* the loop has been running */
    client().input.xmove = 1;
    s.loop.autowalk();
    CHECK(s.sent().starts_with("move "));
    CHECK(s.loop.xtimer == 4);
    for (int i = 0; i < 3; i++) {
        s.loop.autowalk();
        CHECK(s.sent().empty());
    }
    s.loop.autowalk(); /* xtimer ran down to 0 */
    CHECK(s.sent().starts_with("move "));
    client().input.xmove = 0;
    for (int i = 0; i < 5; i++) {
        s.loop.autowalk();
    }
    CHECK(s.sent().empty());
}

TEST_CASE("frame loop: changed settings go out once, with the fifth frame")
{
    LoopScene s;
    for (int i = 0; i < 20; i++) {
        s.loop.user_data();
    }
    CHECK(s.sent().empty()); /* nothing changed */
    client().settings.pdata.changed = 1;
    s.loop.optstep = 0;
    for (int i = 0; i < 4; i++) { /* the first four frames wait */
        s.loop.user_data();
        CHECK(s.sent().empty());
    }
    for (int i = 0; i < 11; i++) {
        s.loop.user_data();
    }
    REQUIRE(s.net.raw.size() == 1);
    CHECK(s.sent().starts_with("I am "));
}

TEST_CASE("frame loop: the shop stays shut while noshop counts down, the look text goes when its timer ends")
{
    LoopScene s;
    client().screen.noshop = 2;
    client().world.show_shop = 1;
    s.loop.shop_timer();
    CHECK(client().screen.noshop == 1);
    CHECK(client().world.show_shop == 0);
    client().world.show_shop = 1;
    s.loop.shop_timer();
    s.loop.shop_timer();
    CHECK(client().screen.noshop == 0);
    CHECK(client().world.show_shop == 0);

    client().world.show_look = 1;
    client().screen.look_timer = 2;
    s.loop.look_timers();
    s.loop.look_timers();
    CHECK(client().world.show_look == 1);
    s.loop.look_timers();
    CHECK(client().world.show_look == 0);
}

TEST_CASE("frame loop: the exit countdown runs once the player has asked the server")
{
    LoopScene s;
    s.loop.pump();
    CHECK(client().logout.maynotquit == TICKS * 5); /* not asked: it keeps */
    client().logout.wantquit = 1;
    s.loop.pump();
    CHECK(client().logout.maynotquit == TICKS * 5 - 1);
    client().logout.maynotquit = 0;
    s.loop.pump();
    CHECK(client().logout.maynotquit == 0);
}

TEST_CASE("frame loop: percentages are worked out every 17th frame")
{
    LoopScene s;
    client().frames.xtime = 200;
    client().frames.idle = 50;
    for (int i = 0; i < 17; i++) {
        s.loop.statistics();
    }
    CHECK(client().frames.frame == 17);
    s.loop.skip = 4;
    s.loop.statistics(); /* the 18th: step was 17 > 16; 17 frames had been counted */
    CHECK(client().frames.pskip == (int)(100.0f * 4.0f / 17.0f));
    CHECK(client().frames.pidle == 25);
    CHECK(client().frames.frame == 1);
    CHECK(s.loop.skip == 0);
}

TEST_CASE("exit button: a warning, then the server's leave, then quit")
{
    LoopScene s;
    client().logout.request_exit();
    CHECK(client().logout.firstquit == 1);
    CHECK(s.sent().empty());
    client().logout.request_exit();
    CHECK(s.sent() == "leave");
    CHECK(client().logout.wantquit == 1);
    client().logout.request_exit(); /* asked already: nothing more */
    CHECK(s.sent().empty());
    CHECK(app().quit == 0);
    client().logout.do_exit = 1; /* the server ended the session */
    client().logout.request_exit();
    CHECK(app().quit == 1);
    app().quit = 0;
    client().logout = Logout{};
    client().logout.maynotquit = 0; /* the countdown ran out */
    client().logout.request_exit();
    CHECK(app().quit == 1);
    app().quit = 0;
}

TEST_CASE("frame loop: each autowalk direction moves to its own tile at the view's edge")
{
    LoopScene s;
    for (int n = 0; n < TILEX * TILEY; n++) {
        client().world.map[n].x = (unsigned short)(1000 + n % TILEX);
        client().world.map[n].y = (unsigned short)(2000 + n / TILEX);
    }
    client().frames.xtime = 1;
    const int c = TILEX / 2;
    const int tile[5] = {0, c - 7 + TILEX * c, c + TILEX * (c - 7), c + 7 + TILEX * c,
                         c + TILEX * (c + 7)}; /* xmove 1..4 */
    for (int dir = 1; dir <= 4; dir++) {
        client().input.xmove = dir;
        s.loop.xtimer = 0;
        s.loop.autowalk();
        const cmap &there = client().world.map[tile[dir]];
        CHECK(s.sent() == "move " + std::to_string(there.x) + "," + std::to_string(there.y));
    }
    client().input.xmove = 5; /* no such direction */
    s.loop.xtimer = 0;
    s.loop.autowalk();
    CHECK(s.sent().empty());
    client().input.xmove = 0;
}

TEST_CASE("frame loop: the user data goes out as one message with the name and the description")
{
    LoopScene s;
    for (int n = 0; n < 40; n++) {
        client().settings.pdata.cname[n] = (char)('A' + n % 26);
    }
    client().settings.pdata.cname[40] = 0;
    snprintf(client().settings.pdata.desc, sizeof(client().settings.pdata.desc), "Name is a person.");
    client().settings.pdata.changed = 1;
    s.loop.optstep = 4;
    s.loop.user_data(); /* the fifth frame sends and starts counting again */
    CHECK(s.loop.optstep == 0);
    CHECK(client().settings.pdata.changed == 0);
    CHECK(s.sent() == std::string("I am ") + client().settings.pdata.cname + ": Name is a person.");
}

TEST_CASE("frame loop: the look request waits 24 frames, is skipped for a name already known, then starts over")
{
    LoopScene s;
    KnownNames &names = client().world.names;

    names.wanted = 5;
    for (int i = 0; i < 24; i++) {
        s.loop.look_timers();
    }
    CHECK(s.sent().empty());
    CHECK(names.wanted == 5);
    s.loop.look_timers(); /* the 25th frame: the name is not known yet */
    CHECK(s.sent() == "ask the name of 5");
    CHECK(names.wanted == 0);
    CHECK(s.loop.lookstep == 0);

    names.wanted = 5;
    names.told(5, "Joe", 1); /* the answer to another question has come meanwhile: no need to ask */
    s.loop.lookstep = 24;
    s.loop.look_timers();
    CHECK(s.sent().empty());
    CHECK(names.wanted == 0);
}

TEST_CASE("frame loop: an open shop is looked at again every 9th frame")
{
    LoopScene s;
    client().world.show_shop = 1;
    client().world.shop.nr = 7;
    s.loop.lookstep = 0;
    for (int i = 0; i < 8; i++) {
        s.loop.look_timers();
    }
    CHECK(s.sent().empty());
    s.loop.look_timers();
    CHECK(s.sent() == "refresh 7"); /* not a click's look: the server would ask "shop or quests" again */
    CHECK(s.loop.lookstep == 0);
    client().world.show_shop = 0;
}

TEST_CASE("frame loop: the skip percentage is a share of the frames, and the idle counts start again")
{
    LoopScene s;
    s.loop.step = 17;
    s.loop.skip = 10;
    client().frames.frame = 10;
    client().frames.xtime = 100;
    client().frames.idle = 40;
    s.loop.statistics();
    CHECK(client().frames.pskip == 100);
    CHECK(client().frames.pidle == 40);
    CHECK(client().frames.idle == 0);
    CHECK(client().frames.xtime == 0);

    s.loop.step = 17;
    s.loop.skip = 11;
    client().frames.frame = 367; /* 2.997 percent of a hundred: 2, not 3 */
    client().frames.xtime = 100;
    s.loop.statistics();
    CHECK(client().frames.pskip == 2);
}
