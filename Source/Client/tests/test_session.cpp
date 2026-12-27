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
 * A whole session as a real server sent it (tests/session/capture.bin: a new
 * character logs in, walks, talks, asks who is there and leaves), taken in by
 * the client's own connection: the login, the compressed ticks and every
 * message in them, each frame drawn.
 */
#include "doctest.h"
#include "game_scene.h"
#include "known_sprites.h"
#include "temp_folder.h"

#include <filesystem>
#include <fstream>
#include <set>

#include "net/connection.h"
#include "platform/system.h"

namespace {

/* the bytes the player of `slot` got: records "#<slot> <length>\n" and the bytes */
std::string recorded(int slot)
{
    std::ifstream in(MERC_CLIENT_DIR "/tests/session/capture.bin", std::ios::binary);
    std::string line, all;

    REQUIRE(in);
    while (std::getline(in, line)) {
        int whose = 0, length = 0;
        REQUIRE(sscanf(line.c_str(), "#%d %d", &whose, &length) == 2);
        std::string bytes((size_t)length, 0);
        REQUIRE(in.read(bytes.data(), length));
        if (whose == slot) {
            all += bytes;
        }
    }
    return all;
}

struct NoSystem final : System {
    NoSystem()
    {
        app().system = this;
    }
    ~NoSystem() override
    {
        app().system = nullptr;
    }
    int instance_check(void) override
    {
        return 0;
    }
    void load_unique(unsigned int *u1, unsigned int *u2) override
    {
        *u1 = *u2 = 0;
    }
    void save_unique(unsigned int, unsigned int) override
    {}
};

} // namespace

TEST_CASE("session: a recorded one is taken in from the login to the goodbye")
{
    const TempFolder folder; /* a new character's keys are saved */
    GameScene s;
    NoSystem system;
    KnownSprites sprites; /* those the code names, the one who logs in among them */
    std::set<std::string> said;
    std::set<std::pair<int, int>> places;
    int ticks = 0;

    sprites.own().read();
    s.rr.visible = true;
    client().net = Connection{};
    client().logout = Logout{};
    client().settings.okey = key{};
    client().world.start();
    s.net.inbound = recorded(1);
    Connection::connect_thread(nullptr);
    REQUIRE(client().net.status == 1);
    client().net.begin_game();
    CHECK(client().settings.okey.usnr != 0);

    for (int quiet = 0; quiet < 2 && !client().logout.do_exit;) {
        client().net.receive();
        if (!client().net.apply_tick()) {
            quiet++;
            continue;
        }
        quiet = 0;
        ticks++;
        const cmap &me = client().world.map[(TILEX / 2) + (TILEY / 2) * MAPX];
        places.insert({me.x, me.y});
        for (const auto &line : client().chat.logtext) {
            said.insert(line);
        }
        draw_frame(true);
        s.rr.forget();
    }
    CHECK(ticks > 300);
    CHECK(client().logout.do_exit == 1); /* the server said goodbye */
    const std::string name = client().world.pl.name;
    CHECK(name != "");
    CHECK(said.count(name + ": \"hello there\"") == 1);
    CHECK(places.size() > 10); /* he walked */
    CHECK(client().world.pl.hp[ST_TOTAL] > 0);
    CHECK(app().sprites.is_character(client().world.map[(TILEX / 2) + (TILEY / 2) * MAPX].ch_sprite));

    free(&client().world.map[0]);
}
