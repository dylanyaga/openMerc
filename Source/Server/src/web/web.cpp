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
 * The web port (web.h).
 */
#include "httplib.h"

#include <chrono>
#include <deque>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "web/web_api.h"
#include "core/server.h"
#include "app/app.h"
#include "web/json.h"
#include "web/web.h"
#include "app/game_log.h"

struct WebServer::Job {
    std::function<ApiReply(void)> fn;
    std::promise<ApiReply> reply;
};

namespace {

/* the old info.cgi's addresses (bookmarks, links elsewhere) to the new
   pages: ?cn=N a character, ?who/top/xtop/dtop/gods/staff/hog/effects a
   list, nothing the status */
void old_info(const httplib::Request &req, httplib::Response &res)
{
    static const std::map<std::string, std::string> pages = {
            {"who", "/who.html"},
            {"top", "/rankings.html#top"},
            {"xtop", "/rankings.html#xtop"},
            {"dtop", "/rankings.html#dtop"},
            {"gods", "/rankings.html#gods"},
            {"staff", "/rankings.html#staff"},
            {"hog", "/internals.html"},
            {"effects", "/internals.html"},
    };
    std::string to = "/status.html";

    if (req.has_param("cn")) {
        to = "/character.html?cn=" + std::to_string(atoi(req.get_param_value("cn").c_str()));
    } else {
        for (const auto &p : req.params) {
            auto it = pages.find(p.first);

            if (it != pages.end()) {
                to = it->second;
            }
        }
    }
    res.set_redirect(to, 301);
}

ApiReply shutting_down(void)
{
    return {503, JsonObject().text("error", "the game server is shutting down").str()};
}

} // namespace

WebServer::WebServer() = default;

WebServer::~WebServer()
{
    stop();
}

void WebServer::api(const httplib::Request &req, httplib::Response &res)
{
    std::string what = req.matches[1];
    ApiParams params;

    for (const auto &p : req.params) {
        params[p.first] = p.second;
    }
    const ApiReply r = in_game([what, params] { return web_api(what, params); });

    res.status = r.status;
    res.set_header("Cache-Control", "no-store");
    res.set_content(r.json, "application/json");
}

ApiReply WebServer::in_game(std::function<ApiReply(void)> fn)
{
    auto job = std::make_shared<Job>();
    std::future<ApiReply> answer = job->reply.get_future();

    job->fn = std::move(fn);
    {
        std::lock_guard<std::mutex> lock(queue_mutex);

        if (stopping) {
            return shutting_down();
        }
        queue.push_back(job);
    }
    if (answer.wait_for(std::chrono::milliseconds(timeout_ms)) != std::future_status::ready) {
        return {503, JsonObject().text("error", "the game server is busy; try again").str()};
    }
    return answer.get();
}

bool WebServer::start(void)
{
    int want = app().config.get_int("web_port", 8080);
    std::string bind = app().config.get("web_bind", "127.0.0.1"), root = app().config.get("web_root", "web");

    timeout_ms = app().config.get_int("web_timeout_ms", 3000);
    if (want <= 0) {
        xlog("Web: off (web_port = 0)");
        return true;
    }
    stopping = false;
    server = std::make_unique<httplib::Server>();
    server->Get(R"(/api/(.+))", [this](const httplib::Request &req, httplib::Response &res) { api(req, res); });
    server->Get("/cgi-bin/info.cgi", old_info);
    server->set_default_headers({{"X-Content-Type-Options", "nosniff"}});
    /* SO_REUSEADDR only: httplib's default adds SO_REUSEPORT, which would let
	   a second server share the port and take half the requests */
    server->set_socket_options([](socket_t sock) {
        int yes = 1;

        setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    });
    bool files = server->set_mount_point("/", root);
    if (!server->bind_to_port(bind, want)) {
        xlog("WARNING: web: cannot listen on %s:%d (in use?); running without the web port", bind.c_str(), want);
        server.reset();
        return false;
    }
    listening = want;
    thread = std::thread([this] { server->listen_after_bind(); });
    xlog("Web: http://%s:%d/ (API under /api/%s%s)", bind.c_str(), want, files ? ", files from " : "; no ",
         files ? root.c_str() : "web_root directory, so no site");
    return true;
}

int WebServer::port(void) const
{
    return listening;
}

void WebServer::poll(void)
{
    std::deque<std::shared_ptr<Job>> jobs;

    {
        std::lock_guard<std::mutex> lock(queue_mutex);

        jobs.swap(queue);
    }
    for (auto &job : jobs) {
        job->reply.set_value(job->fn());
    }
}

void WebServer::stop(void)
{
    if (!server) {
        return;
    }
    {
        /* first: the server's end waits for the requests in flight, and they for this answer */
        std::lock_guard<std::mutex> lock(queue_mutex);

        stopping = true;
        for (auto &job : queue) {
            job->reply.set_value(shutting_down());
        }
        queue.clear();
    }
    server->stop();
    if (thread.joinable()) {
        thread.join();
    }
    server.reset();
    listening = 0;
    xlog("Web: stopped");
}
