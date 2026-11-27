/*
 * Between the web port's parts (admin_web.cpp, admin_editor.cpp); not for game code.
 */
#ifndef OPENMERC_WEB_INTERNAL_H
#define OPENMERC_WEB_INTERNAL_H

namespace httplib {
class Server;
} // namespace httplib

/* the admin editors' routes (admin_editor.cpp; AdminSessions::setup adds them) */
void admin_editor_setup(httplib::Server &server);

#endif
