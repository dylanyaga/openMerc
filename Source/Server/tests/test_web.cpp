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
 * The web port (web.h): API requests are answered by the game loop's
 * app().web.poll() through the queue, static files come from web_root, a request
 * nobody answers gets 503, unknown APIs 404.
 */
#include "testutil.h"

#include "httplib.h"

#include <chrono>
#include <future>
#include <unistd.h>

#include "core/server.h"
#include "fixture.h"
#include "app/app.h"
#include "web/web.h"

namespace {

/* GET <path> on another thread while this one polls like the game loop */
httplib::Result get_polled(int port, const std::string &path, bool poll = true)
{
    auto f = std::async(std::launch::async, [port, path] {
        httplib::Client c("127.0.0.1", port);
        c.set_read_timeout(5, 0);
        return c.Get(path);
    });
    while (f.wait_for(std::chrono::milliseconds(5)) != std::future_status::ready) {
        if (poll) {
            app().web.poll();
        }
    }
    return f.get();
}

} // namespace

TEST_CASE("web: the API through the game loop's queue, files, 503 and 404")
{
    BlankWorld w;
    Character ann = make_player({.name = "Ann"}), rat = make_npc({.name = "Rat", .x = ARENA_X + 1});
    int port = 18000 + (int)(getpid() % 2000);

    fs::create_directory("site");
    write_file("site/index.html", "<h1>openMerc</h1>\n");
    write_file("server.conf", "web_port = " + std::to_string(port) + "\nweb_root = site\nweb_timeout_ms = 300\n");
    app().config.load_quiet();
    REQUIRE(app().web.start());
    REQUIRE(app().web.port() == port);

    auto r = get_polled(port, "/api/top");
    REQUIRE(r);
    CHECK(r->status == 200);
    CHECK(r->get_header_value("Content-Type") == "application/json");
    CHECK(r->body.find("{\"players\":[") == 0);

    r = get_polled(port, "/api/char/" + num(ann));
    REQUIRE(r);
    CHECK(r->status == 200);
    r = get_polled(port, "/api/char/" + num(rat));
    REQUIRE(r);
    CHECK(r->status == 404); /* not a player */
    r = get_polled(port, "/api/nothing");
    REQUIRE(r);
    CHECK(r->status == 404);

    /* static files need no game loop */
    r = get_polled(port, "/index.html", false);
    REQUIRE(r);
    CHECK(r->status == 200);
    CHECK(r->body == "<h1>openMerc</h1>\n");

    /* nobody polls: 503 after web_timeout_ms */
    r = get_polled(port, "/api/status", false);
    REQUIRE(r);
    CHECK(r->status == 503);
    app().web.poll(); /* the late answer goes nowhere, harmlessly */

    app().web.stop();
    CHECK(app().web.port() == 0);
    write_file("server.conf", "");
    app().config.load_quiet();
}

TEST_CASE("web: web_port = 0 is off; a taken port is a warning, not a failure to start")
{
    BlankWorld w;
    int port = 20000 + (int)(getpid() % 2000);

    write_file("server.conf", "web_port = 0\n");
    app().config.load_quiet();
    CHECK(app().web.start());
    CHECK(app().web.port() == 0);

    httplib::Server other;
    other.set_socket_options([](socket_t sock) {
        int yes = 1;

        setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    });
    REQUIRE(other.bind_to_port("127.0.0.1", port));
    write_file("server.conf", "web_port = " + std::to_string(port) + "\n");
    app().config.load_quiet();
    CHECK_FALSE(app().web.start());
    CHECK(app().web.port() == 0);
    app().web.stop();
    write_file("server.conf", "");
    app().config.load_quiet();
}

TEST_CASE("web: destroying a WebServer that still listens stops it")
{
    BlankWorld w;
    int port = 24000 + (int)(getpid() % 2000);

    write_file("server.conf", "web_port = " + std::to_string(port) + "\n");
    app().config.load_quiet();
    {
        LogTo log("web.log");
        auto web = std::make_unique<WebServer>();

        REQUIRE(web->start());
        REQUIRE(web->port() == port);
        web.reset(); /* no stop() first */
    }
    CHECK(read_file("web.log").find("Web: stopped") != std::string::npos);

    httplib::Server again; /* the port is free again */
    again.set_socket_options([](socket_t sock) {
        int yes = 1;

        setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    });
    CHECK(again.bind_to_port("127.0.0.1", port));
    write_file("server.conf", "");
    app().config.load_quiet();
}

TEST_CASE("web: a request in flight is answered when the server stops, and does not hold it up")
{
    BlankWorld w;
    const int port = 26000 + (int)(getpid() % 2000);

    write_file("server.conf", "web_port = " + std::to_string(port) + "\nweb_timeout_ms = 20000\n");
    app().config.load_quiet();
    REQUIRE(app().web.start());

    auto answer = std::async(std::launch::async, [port] {
        httplib::Client c("127.0.0.1", port);
        c.set_read_timeout(30, 0);
        return c.Get("/api/status");
    });
    CHECK(answer.wait_for(std::chrono::milliseconds(200)) == std::future_status::timeout); /* nobody polls */

    const auto began = std::chrono::steady_clock::now();

    app().web.stop();
    CHECK(std::chrono::steady_clock::now() - began < std::chrono::seconds(10));
    auto r = answer.get();
    REQUIRE(r);
    CHECK(r->status == 503);
    CHECK(has(r->body, "shutting down"));
    write_file("server.conf", "");
    app().config.load_quiet();
}
