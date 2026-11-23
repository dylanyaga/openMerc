/*
 * For the admin app's editors (admin_web.cpp has the logins and sessions).
 * std headers: include before server.h.
 */
#ifndef OPENMERC_ADMIN_WEB_H
#define OPENMERC_ADMIN_WEB_H

#include <string>

namespace httplib {
struct Request;
struct Response;
} // namespace httplib

struct AdminSession {
    std::string name, role, csrf;
};

/* the signed-in staff member making <req>; otherwise answers 401 (not
   signed in), 403 (<changes> without the right X-CSRF-Token, or a role
   not in <roles>: space-separated, "" = any; admin may do everything) and
   returns false */
bool admin_session(const httplib::Request &req, httplib::Response &res, const std::string &roles, bool changes,
                   AdminSession &who);

/* the audit log, newest first, as {"total", "rows": [...]} */
std::string admin_audit_list(int offset, int limit);

/* one line of the audit log */
bool admin_audit(const std::string &user, const std::string &action, const std::string &target,
                 const std::string &before, const std::string &after);

#endif
