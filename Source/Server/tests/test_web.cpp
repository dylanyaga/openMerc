/*
 * The web port (web.h): API requests are answered by the game loop's
 * web_poll() through the queue, static files come from web_root, a request
 * nobody answers gets 503, unknown APIs 404.
 */
#include "testutil.h"

#include "httplib.h"

#include <chrono>
#include <future>
#include <unistd.h>

#include "core/server.h"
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
            web_poll();
        }
    }
    return f.get();
}

} // namespace

TEST_CASE("web: the API through the game loop's queue, files, 503 and 404")
{
    OpenWorld w;
    int port = 18000 + (int)(getpid() % 2000);

    fs::create_directory("site");
    write_file("site/index.html", "<h1>openMerc</h1>\n");
    write_file("server.conf", "web_port = " + std::to_string(port) + "\nweb_root = site\nweb_timeout_ms = 300\n");
    app().config.load_quiet();
    REQUIRE(web_start());
    REQUIRE(web_port() == port);

    auto r = get_polled(port, "/api/top");
    REQUIRE(r);
    CHECK(r->status == 200);
    CHECK(r->get_header_value("Content-Type") == "application/json");
    CHECK(r->body.find("{\"players\":[") == 0);

    r = get_polled(port, "/api/char/1"); /* the test world's first player */
    REQUIRE(r);
    CHECK(r->status == 200);
    r = get_polled(port, ("/api/char/" + std::to_string(first_npc())).c_str());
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
    web_poll(); /* the late answer goes nowhere, harmlessly */

    web_stop();
    CHECK(web_port() == 0);
    write_file("server.conf", "");
    app().config.load_quiet();
}

TEST_CASE("web: web_port = 0 is off; a taken port is a warning, not a failure to start")
{
    OpenWorld w;
    int port = 20000 + (int)(getpid() % 2000);

    write_file("server.conf", "web_port = 0\n");
    app().config.load_quiet();
    CHECK(web_start());
    CHECK(web_port() == 0);

    httplib::Server other;
    other.set_socket_options([](socket_t sock) {
        int yes = 1;

        setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    });
    REQUIRE(other.bind_to_port("127.0.0.1", port));
    write_file("server.conf", "web_port = " + std::to_string(port) + "\n");
    app().config.load_quiet();
    CHECK_FALSE(web_start());
    CHECK(web_port() == 0);
    web_stop();
    write_file("server.conf", "");
    app().config.load_quiet();
}
