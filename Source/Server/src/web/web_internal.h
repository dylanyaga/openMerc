/*
 * Between the web port's parts (web.cpp, admin_web.cpp); not for game code
 * (std headers: include before server.h).
 */
#ifndef OPENMERC_WEB_INTERNAL_H
#define OPENMERC_WEB_INTERNAL_H

#include <functional>
#include <string>

#include "web/web_api.h"

namespace httplib {
class Server;
struct Response;
} // namespace httplib

/* runs <fn> on the game loop's thread between ticks (web_poll) and waits
   for it; false (out = 503) if it isn't answered within web_timeout_ms */
bool web_in_game(std::function<ApiReply(void)> fn, ApiReply &out);

/* a JSON answer (no caching) */
void web_json(httplib::Response &res, int status, const std::string &body);

/* the admin app's routes (/admin/api/...), and its end */
void admin_web_setup(httplib::Server &server);
void admin_web_stop(void);
void admin_editor_setup(httplib::Server &server); /* admin_editor.cpp */

#endif
