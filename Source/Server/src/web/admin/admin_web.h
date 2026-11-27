/*
 * The admin app's logins and sessions (admin_web.cpp says how they work).
 * One AdminSessions belongs to the web port (app().web.admin); the
 * editors (admin_editor.cpp) ask it who makes a request and write the
 * audit log through it.
 */
#ifndef OPENMERC_ADMIN_WEB_H
#define OPENMERC_ADMIN_WEB_H

#include <chrono>
#include <deque>
#include <map>
#include <mutex>
#include <string>

#include "storage/db/db.h"

namespace httplib {
class Server;
struct Request;
struct Response;
} // namespace httplib

struct AdminSession {
    std::string name, role, csrf;
};

class AdminSessions {
  public:
    /* the signed-in staff member making <req>; otherwise answers 401 (not
       signed in), 403 (<changes> without the right X-CSRF-Token, or a role
       not in <roles>: space-separated, "" = any; admin may do everything)
       and returns false */
    bool check(const httplib::Request &req, httplib::Response &res, const std::string &roles, bool changes,
               AdminSession &who);

    /* one line of the audit log */
    bool audit(const std::string &user, const std::string &action, const std::string &target, const std::string &before,
               const std::string &after);

    /* the audit log, newest first, as {"total", "rows": [...]} */
    std::string audit_list(int offset, int limit);

    void setup(httplib::Server &server); /* the admin app's routes (/admin/api/...) */
    void stop(void);                     /* everyone signed out, the accounts database closed */

  private:
    using Clock = std::chrono::steady_clock;

    struct Session {
        AdminSession who;
        Clock::time_point started, seen;
    };

    bool accounts(void);
    bool blocked(const std::string &key, Clock::time_point now);
    void login(const httplib::Request &req, httplib::Response &res);
    void logout(const httplib::Request &req, httplib::Response &res);
    void me(const httplib::Request &req, httplib::Response &res);

    std::mutex state_mutex; /* everything below */
    std::map<std::string, Session> sessions;
    std::map<std::string, std::deque<Clock::time_point>> failures; /* "ip:..." / "name:..." */
    Db db;
    bool db_ready = false;
};

#endif
