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
 * The admin app's HTTP side: logins, sessions, roles.
 *
 *   POST /admin/api/login   {"name", "password"} -> {"name", "role", "csrf"}
 *                           and the session cookie; 401 wrong, 429 too many
 *                           failures (5 per address or account in 15 min)
 *   POST /admin/api/logout  (CSRF)
 *   GET  /admin/api/me      who is signed in (401 if nobody)
 *
 * Sessions live in memory (a server restart signs everyone out): a random
 * 256-bit token in an HttpOnly, SameSite=Strict cookie (Secure when the
 * proxy says the request came over HTTPS), 2 hours idle / 12 hours at
 * most. Every request that changes something needs the session's CSRF
 * token in the X-CSRF-Token header. Passwords are checked on the HTTP
 * thread (yescrypt takes a while), never on the game's.
 *
 * The accounts and the audit log are in world.db (admin_users.h), one
 * connection here, used under a mutex (httplib answers on several
 * threads).
 */
#include "httplib.h"

#include <chrono>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <sys/random.h>

#include "storage/db/db.h"
#include "storage/db/db_schema.h"
#include "web/json.h"
#include "web/admin/admin_users.h"
#include "web/admin/admin_web.h"
#include "web/web.h"
#include "web/web_internal.h"
#include "core/server.h"
#include "app/game_log.h"

namespace {

const std::chrono::minutes IDLE(120), MAX_AGE(720), WINDOW(15);
const size_t MAX_FAILURES = 5;
const char *const COOKIE = "merc_admin";

std::string random_hex(size_t bytes)
{
    unsigned char buf[64];
    std::string out;
    char hex[3];

    if (bytes > sizeof(buf) || getentropy(buf, bytes)) {
        return "";
    }
    for (size_t i = 0; i < bytes; i++) {
        snprintf(hex, sizeof(hex), "%02x", buf[i]);
        out += hex;
    }
    return out;
}

std::string cookie_token(const httplib::Request &req)
{
    std::string c = req.get_header_value("Cookie"), key = std::string(COOKIE) + "=";
    size_t at = 0;

    while ((at = c.find(key, at)) != std::string::npos) {
        if (at == 0 || c[at - 1] == ' ' || c[at - 1] == ';') {
            size_t end = c.find(';', at);

            return c.substr(at + key.size(), end == std::string::npos ? std::string::npos : end - at - key.size());
        }
        at += key.size();
    }
    return "";
}

/* the client's address: behind the proxy on this machine (Caddy) every
   request comes from loopback, so then the first X-Forwarded-For address
   counts (only then: from anywhere else the header could be made up) */
std::string client_addr(const httplib::Request &req)
{
    std::string fwd = req.get_header_value("X-Forwarded-For");

    if ((req.remote_addr == "127.0.0.1" || req.remote_addr == "::1") && !fwd.empty()) {
        fwd = fwd.substr(0, fwd.find(','));
        fwd.erase(0, fwd.find_first_not_of(' '));
        return fwd.substr(0, fwd.find_last_not_of(' ') + 1);
    }
    return req.remote_addr;
}

std::string me_json(const AdminSession &s)
{
    return "{\"name\":" + json_quote(s.name) + ",\"role\":" + json_quote(s.role) + ",\"csrf\":" + json_quote(s.csrf) +
           "}";
}

} // namespace

/* the accounts database (locked by the caller) */
bool AdminSessions::accounts(void)
{
    std::string msg;

    if (!db_ready) {
        db_ready = db.open(db_file(), true) && db_migrate(db, msg);
        if (!db_ready) {
            xlog("ERROR: admin: cannot open %s for the accounts: %s", db_file(),
                 msg.empty() ? db.error().c_str() : msg.c_str());
            db.close();
        }
    }
    return db_ready;
}

/* too many recent failures for <key>? (locked; old ones forgotten) */
bool AdminSessions::blocked(const std::string &key, Clock::time_point now)
{
    auto &q = failures[key];

    while (!q.empty() && now - q.front() > WINDOW) {
        q.pop_front();
    }
    return q.size() >= MAX_FAILURES;
}

void AdminSessions::login(const httplib::Request &req, httplib::Response &res)
{
    Json body;
    std::string err, hash;
    AdminUser user;
    auto now = Clock::now();
    std::string addr = client_addr(req), ip = "ip:" + addr;

    if (!json_parse(req.body, body, err) || body.type != Json::Type::object) {
        WebServer::json(res, 400, "{\"error\":\"expected {\\\"name\\\": ..., \\\"password\\\": ...}\"}");
        return;
    }
    std::string name = body.str("name"), password = body.str("password"), key = "name:" + name;
    {
        std::lock_guard<std::mutex> lock(state_mutex);

        if (blocked(ip, now) || blocked(key, now)) {
            res.set_header("Retry-After", "900");
            WebServer::json(res, 429, "{\"error\":\"too many failed logins; wait 15 minutes\"}");
            return;
        }
        if (!accounts() || !admin_user_find(db, name, user, hash)) {
            hash.clear();
        }
    }
    /* the slow part without the lock; an unknown name costs as much as a
	   wrong password (checked against a hash of nothing anyone knows) */
    static const std::string nobody = [] {
        std::string h;

        admin_password_hash(random_hex(32), h);
        return h;
    }();
    bool ok = admin_password_check(password, hash.empty() ? nobody : hash) && !hash.empty();

    std::lock_guard<std::mutex> lock(state_mutex);
    if (!ok) {
        failures[ip].push_back(now);
        failures[key].push_back(now);
        xlog("Admin: failed login for \"%s\" from %s", name.c_str(), addr.c_str());
        WebServer::json(res, 401, "{\"error\":\"wrong name or password\"}");
        return;
    }
    failures.erase(key);
    Session s;
    std::string token = random_hex(32);
    s.who = {user.name, user.role, random_hex(16)};
    s.started = s.seen = now;
    if (token.empty() || s.who.csrf.empty()) {
        WebServer::json(res, 500, "{\"error\":\"no randomness\"}");
        return;
    }
    sessions[token] = s;
    admin_user_logged_in(db, user.name);
    audit_write(db, user.name, "login", addr, "", "");
    xlog("Admin: %s (%s) logged in from %s", user.name.c_str(), user.role.c_str(), addr.c_str());
    res.set_header("Set-Cookie", std::string(COOKIE) + "=" + token + "; Path=/; HttpOnly; SameSite=Strict" +
                                         (req.get_header_value("X-Forwarded-Proto") == "https" ? "; Secure" : ""));
    WebServer::json(res, 200, me_json(s.who));
}

void AdminSessions::logout(const httplib::Request &req, httplib::Response &res)
{
    AdminSession who;

    if (!check(req, res, "", true, who)) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(state_mutex);

        sessions.erase(cookie_token(req));
    }
    res.set_header("Set-Cookie", std::string(COOKIE) + "=; Path=/; HttpOnly; SameSite=Strict; Max-Age=0");
    WebServer::json(res, 200, "{\"ok\":true}");
}

void AdminSessions::me(const httplib::Request &req, httplib::Response &res)
{
    AdminSession who;

    if (check(req, res, "", false, who)) {
        WebServer::json(res, 200, me_json(who));
    }
}

bool AdminSessions::check(const httplib::Request &req, httplib::Response &res, const std::string &roles, bool changes,
                          AdminSession &who)
{
    std::lock_guard<std::mutex> lock(state_mutex);
    auto now = Clock::now();
    auto it = sessions.find(cookie_token(req));

    if (it == sessions.end() || now - it->second.seen > IDLE || now - it->second.started > MAX_AGE) {
        if (it != sessions.end()) {
            sessions.erase(it);
        }
        WebServer::json(res, 401, "{\"error\":\"please sign in\"}");
        return false;
    }
    Session &s = it->second;
    if (changes && req.get_header_value("X-CSRF-Token") != s.who.csrf) {
        WebServer::json(res, 403, "{\"error\":\"missing or wrong X-CSRF-Token\"}");
        return false;
    }
    if (!roles.empty() && s.who.role != "admin" &&
        (" " + roles + " ").find(" " + s.who.role + " ") == std::string::npos) {
        WebServer::json(res, 403, "{\"error\":\"your role (" + s.who.role + ") may not do this\"}");
        return false;
    }
    s.seen = now;
    who = s.who;
    return true;
}

bool AdminSessions::audit(const std::string &user, const std::string &action, const std::string &target,
                          const std::string &before, const std::string &after)
{
    std::lock_guard<std::mutex> lock(state_mutex);

    return accounts() && audit_write(db, user, action, target, before, after);
}

std::string AdminSessions::audit_list(int offset, int limit)
{
    std::lock_guard<std::mutex> lock(state_mutex);
    std::string rows;
    long total = 0;

    if (!accounts()) {
        return "{\"total\":0,\"rows\":[]}";
    }
    {
        Stmt n(db, "SELECT count(*) FROM audit_log");

        total = n.step() ? (long)n.int64(0) : 0;
    }
    Stmt st(db, "SELECT id, at, user, action, target, coalesce(before, ''), coalesce(after, '') FROM audit_log "
                "ORDER BY id DESC LIMIT ? OFFSET ?");
    st.bind(1, (int64_t)limit).bind(2, (int64_t)offset);
    while (st.step()) {
        rows += (rows.empty() ? "" : ",") + std::string("{\"id\":") + std::to_string(st.int64(0)) +
                ",\"at\":" + json_quote(st.text(1)) + ",\"user\":" + json_quote(st.text(2)) +
                ",\"action\":" + json_quote(st.text(3)) + ",\"target\":" + json_quote(st.text(4)) +
                ",\"before\":" + (st.text(5).empty() ? "null" : st.text(5)) +
                ",\"after\":" + (st.text(6).empty() ? "null" : st.text(6)) + "}";
    }
    return "{\"total\":" + std::to_string(total) + ",\"rows\":[" + rows + "]}";
}

void AdminSessions::setup(httplib::Server &server)
{
    server.Post("/admin/api/login", [this](const httplib::Request &req, httplib::Response &res) { login(req, res); });
    server.Post("/admin/api/logout", [this](const httplib::Request &req, httplib::Response &res) { logout(req, res); });
    server.Get("/admin/api/me", [this](const httplib::Request &req, httplib::Response &res) { me(req, res); });
    admin_editor_setup(server);
}

void AdminSessions::stop(void)
{
    std::lock_guard<std::mutex> lock(state_mutex);

    sessions.clear();
    failures.clear();
    db.close();
    db_ready = false;
}
