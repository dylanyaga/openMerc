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

/* what the loop calls in engine.cpp */
static int drawn, flipped;
void eng_display(int)
{
    drawn++;
}
void eng_flip(unsigned int)
{
    flipped++;
}
void reset_skill_order(void)
{}

namespace {

/* a platform whose clock is the test's */
struct ClockPlatform : NullPlatform {
    unsigned int now = 0;
    unsigned int ticks_ms(void) override
    {
        return now;
    }
};

/* the client's state as a fresh session has it, a clock at `now`, a socket that records */
struct LoopScene {
    ClockPlatform clock;
    Platform *old = app().platform;
    WithSocket net;
    WithSound sound;
    FrameLoop loop;
    LoopScene()
    {
        app().platform = &clock;
        static struct cmap tiles[TILEX * TILEY];
        client().world = WorldCopy{};
        client().world.map = tiles;
        client().frames = FrameStats{};
        client().logout = Logout{};
        client().screen = ScreenState{};
        client().input.xmove = 0;
        client().settings.pdata.changed = 0;
        client().net.opt_step = 0;
        client().net.t_size = 0;
        app().quit = 0;
        drawn = flipped = 0;
    }
    ~LoopScene()
    {
        app().platform = old;
    }
    /* the codes of what was sent since the last call */
    std::vector<int> sent()
    {
        std::vector<int> codes;
        for (const auto &p : net.sent) {
            codes.push_back(p[0]);
        }
        net.sent.clear();
        return codes;
    }
};

} // namespace

TEST_CASE("frame loop: the clock goes on by a tick, or by the tick's share of what is queued")
{
    LoopScene s;
    s.loop.clock();
    CHECK(s.loop.t == (unsigned)TICK);
    CHECK(client().frames.ttime == TICK);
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
    CHECK(drawn == 1);
    CHECK(flipped == 1);
    s.clock.now = 200; /* behind */
    for (int i = 0; i < 101; i++) {
        s.loop.draw();
    }
    CHECK(drawn == 1);
    CHECK(s.loop.skip == 101);
    CHECK(s.loop.skipinrow == 101);
    s.loop.draw(); /* more than 100 in a row: draw anyway */
    CHECK(drawn == 2);
    CHECK(s.loop.skipinrow == 0);
}

TEST_CASE("frame loop: the tick count goes to the server on every 16th tick")
{
    LoopScene s;
    for (int ticker : {0, 1, 15, 16, 17, 32}) {
        client().world.ticker = ticker;
        s.loop.heartbeat();
        CHECK(s.sent() == (ticker % 16 ? std::vector<int>{} : std::vector<int>{CL_CMD_CTICK}));
    }
}

TEST_CASE("frame loop: the autowalk moves towards its edge once in four frames")
{
    LoopScene s;
    client().frames.xtime = 1; /* the loop has been running */
    client().input.xmove = 1;
    s.loop.autowalk();
    CHECK(s.sent() == std::vector<int>{CL_CMD_MOVE});
    CHECK(s.loop.xtimer == 4);
    for (int i = 0; i < 3; i++) {
        s.loop.autowalk();
        CHECK(s.sent().empty());
    }
    s.loop.autowalk(); /* xtimer ran down to 0 */
    CHECK(s.sent() == std::vector<int>{CL_CMD_MOVE});
    client().input.xmove = 0;
    for (int i = 0; i < 5; i++) {
        s.loop.autowalk();
    }
    CHECK(s.sent().empty());
}

TEST_CASE("frame loop: changed settings go out in three pieces, one every fifth frame")
{
    LoopScene s;
    for (int i = 0; i < 20; i++) {
        s.loop.user_data();
    }
    CHECK(s.sent().empty()); /* nothing changed */
    client().settings.pdata.changed = 1;
    s.loop.optstep = 0;
    std::vector<int> codes;
    for (int i = 0; i < 4; i++) { /* the first four frames wait */
        s.loop.user_data();
        CHECK(s.sent().empty());
    }
    for (int i = 0; i < 11; i++) {
        s.loop.user_data();
        for (int c : s.sent()) {
            codes.push_back(c);
        }
    }
    CHECK(codes == std::vector<int>{CL_CMD_SETUSER, CL_CMD_SETUSER, CL_CMD_SETUSER});
    CHECK(client().net.opt_step == 3);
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
    CHECK(s.sent() == std::vector<int>{CL_CMD_EXIT});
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
