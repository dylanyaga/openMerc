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
#include "web/web_internal.h"
#include "core/server.h"
#include "app/app.h"
#include "web/web.h"

namespace {

struct Job {
    std::function<ApiReply(void)> fn;
    std::promise<ApiReply> reply;
};

std::unique_ptr<httplib::Server> server;
std::thread thread;
std::mutex queue_mutex;
std::deque<std::shared_ptr<Job>> queue;
int listening = 0;
int timeout_ms = 3000;

void json(httplib::Response &res, int status, const std::string &body)
{
    res.status = status;
    res.set_header("Cache-Control", "no-store");
    res.set_content(body, "application/json");
}

void api(const httplib::Request &req, httplib::Response &res)
{
    std::string what = req.matches[1];
    std::map<std::string, std::string> params;
    ApiReply r;

    for (const auto &p : req.params) {
        params[p.first] = p.second;
    }
    web_in_game([what, params] { return web_api(what, params); }, r);
    json(res, r.status, r.json);
}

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

} // namespace

bool web_in_game(std::function<ApiReply(void)> fn, ApiReply &out)
{
    auto job = std::make_shared<Job>();
    std::future<ApiReply> answer = job->reply.get_future();

    job->fn = std::move(fn);
    {
        std::lock_guard<std::mutex> lock(queue_mutex);

        queue.push_back(job);
    }
    if (answer.wait_for(std::chrono::milliseconds(timeout_ms)) != std::future_status::ready) {
        out = {503, "{\"error\":\"the game server is busy; try again\"}"};
        return false;
    }
    out = answer.get();
    return true;
}

void web_json(httplib::Response &res, int status, const std::string &body)
{
    json(res, status, body);
}

bool web_start(void)
{
    int port = atoi(app().config.get("web_port", "8080"));
    std::string bind = app().config.get("web_bind", "127.0.0.1"), root = app().config.get("web_root", "web");

    timeout_ms = atoi(app().config.get("web_timeout_ms", "3000"));
    if (port <= 0) {
        xlog("Web: off (web_port = 0)");
        return true;
    }
    server = std::make_unique<httplib::Server>();
    server->Get(R"(/api/(.+))", api);
    server->Get("/cgi-bin/info.cgi", old_info);
    admin_web_setup(*server);
    server->set_default_headers({{"X-Content-Type-Options", "nosniff"}});
    /* SO_REUSEADDR only: httplib's default adds SO_REUSEPORT, which would let
	   a second server share the port and take half the requests */
    server->set_socket_options([](socket_t sock) {
        int yes = 1;

        setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    });
    bool files = server->set_mount_point("/", root);
    if (!server->bind_to_port(bind, port)) {
        xlog("WARNING: web: cannot listen on %s:%d (in use?); running without the web port", bind.c_str(), port);
        server.reset();
        return false;
    }
    listening = port;
    thread = std::thread([] { server->listen_after_bind(); });
    xlog("Web: http://%s:%d/ (API under /api/%s%s)", bind.c_str(), port, files ? ", files from " : "; no ",
         files ? root.c_str() : "web_root directory, so no site");
    return true;
}

int web_port(void)
{
    return listening;
}

void web_poll(void)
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

void web_stop(void)
{
    if (!server) {
        return;
    }
    server->stop();
    if (thread.joinable()) {
        thread.join();
    }
    {
        std::lock_guard<std::mutex> lock(queue_mutex);

        for (auto &job : queue) {
            job->reply.set_value({503, "{\"error\":\"the game server is shutting down\"}"});
        }
        queue.clear();
    }
    server.reset();
    admin_web_stop();
    listening = 0;
    xlog("Web: stopped");
}
