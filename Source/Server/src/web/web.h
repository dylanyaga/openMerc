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
 * merc-server's web port: HTTP on its own thread (cpp-httplib,
 * vendored in ../third_party/httplib), meant to sit behind a reverse proxy
 * (Caddy) that does HTTPS.
 *
 *   /api/...   the JSON API (web_api.h). The HTTP thread never touches the
 *              game: it queues the request and waits; the game loop answers
 *              it between ticks (WebServer::poll), as the console's commands are.
 *              No answer within web_timeout_ms -> 503.
 *   /...       static files from web_root (the public site).
 *
 * server.conf: web_port (8080; 0 = off), web_bind (127.0.0.1: only the
 * proxy on this machine), web_root (web, in the data directory),
 * web_timeout_ms (3000).
 *
 * One WebServer belongs to the application (app().web); it owns the admin
 * app's sessions (app().web.admin, admin_web.h).
 */
#ifndef OPENMERC_WEB_H
#define OPENMERC_WEB_H

#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "web/web_api.h"
#include "web/admin/admin_web.h"

class WebServer {
  public:
    WebServer();
    ~WebServer(); /* stops the port if it is still open (exit) */

    /* starts listening as server.conf says; false (logged) if the port
       can't be used (the game runs on without it) */
    bool start(void);
    int port(void) const; /* the port listened on; 0 = off */
    void poll(void);      /* game loop, between ticks: answer the queued API requests */
    void stop(void);      /* stop listening, answer what is still queued with 503 */

    /* for the handlers (any HTTP thread): runs <fn> on the game loop's
       thread between ticks (poll) and waits for it; false (out = 503) if
       it isn't answered within web_timeout_ms */
    bool in_game(std::function<ApiReply(void)> fn, ApiReply &out);

    /* a JSON answer (no caching) */
    static void json(httplib::Response &res, int status, const std::string &body);

    AdminSessions admin;

  private:
    struct Job;

    void api(const httplib::Request &req, httplib::Response &res);

    std::unique_ptr<httplib::Server> server;
    std::thread thread;
    std::mutex queue_mutex;
    std::deque<std::shared_ptr<Job>> queue;
    int listening = 0;
    int timeout_ms = 3000;
};

#endif
