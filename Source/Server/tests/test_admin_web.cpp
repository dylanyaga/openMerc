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
 * The admin app's accounts (admin_users.h) and logins (admin_web.cpp):
 * yescrypt hashes, sessions in a cookie, CSRF for changes, roles, the
 * failed-login limit, the audit log.
 */
#include "testutil.h"

#include "httplib.h"

#include <unistd.h>

#include "storage/db/db.h"
#include "storage/db/db_schema.h"
#include "web/admin/admin_users.h"
#include "core/server.h"
#include "fixture.h"
#include "app/app.h"
#include "web/web.h"

TEST_CASE("admin accounts: hashes, validation, roles")
{
    TempDir d;
    Cwd cwd(d.path);
    Db db;
    std::string msg, err, hash;
    AdminUser u;

    REQUIRE(db.open("world.db", true));
    REQUIRE(db_migrate(db, msg));

    REQUIRE(admin_password_hash("correct horse battery", hash));
    CHECK(hash.rfind("$y$", 0) == 0);
    CHECK(admin_password_check("correct horse battery", hash));
    CHECK_FALSE(admin_password_check("correct horse batterY", hash));
    std::string again;
    REQUIRE(admin_password_hash("correct horse battery", again));
    CHECK(again != hash); /* salted */

    CHECK_FALSE(admin_user_add(db, "x", "admin", "long enough pw", err));
    CHECK_FALSE(admin_user_add(db, "bob", "king", "long enough pw", err));
    CHECK_FALSE(admin_user_add(db, "bob", "builder", "short", err));
    REQUIRE(admin_user_add(db, "Bob", "builder", "long enough pw", err));
    CHECK_FALSE(admin_user_add(db, "bob", "admin", "long enough pw", err)); /* names ignore case */
    REQUIRE(admin_user_find(db, "BOB", u, hash));
    CHECK(u.name == "Bob");
    CHECK(u.role == "builder");
    REQUIRE(admin_user_role(db, "bob", "moderator", err));
    REQUIRE(admin_user_password(db, "bob", "another long one", err));
    REQUIRE(admin_user_find(db, "bob", u, hash));
    CHECK(admin_password_check("another long one", hash));
    CHECK(admin_user_list(db).size() == 1);
    REQUIRE(admin_user_remove(db, "bob", err));
    CHECK_FALSE(admin_user_remove(db, "bob", err));
}

namespace {

struct Web {
    int port;

    Web()
    {
        Db db;
        std::string msg, err;

        port = 22000 + (int)(getpid() % 2000);
        REQUIRE(db.open("world.db", true));
        REQUIRE(db_migrate(db, msg));
        REQUIRE(admin_user_add(db, "boss", "admin", "the boss's password", err));
        REQUIRE(admin_user_add(db, "mod", "moderator", "the mod's password", err));
        write_file("server.conf", "web_port = " + std::to_string(port) + "\n");
        app().config.load_quiet();
        REQUIRE(app().web.start());
    }
    ~Web()
    {
        app().web.stop();
        write_file("server.conf", "");
        app().config.load_quiet();
    }
};

httplib::Result login(httplib::Client &c, const std::string &name, const std::string &pw)
{
    return c.Post("/admin/api/login", "{\"name\":\"" + name + "\",\"password\":\"" + pw + "\"}", "application/json");
}

std::string cookie_of(const httplib::Result &r)
{
    std::string c = r->get_header_value("Set-Cookie");

    return c.substr(0, c.find(';'));
}

} // namespace

TEST_CASE("admin logins: session cookie, me, CSRF on logout, audit")
{
    BlankWorld w;
    Web web;
    httplib::Client c("127.0.0.1", web.port);

    auto r = login(c, "boss", "wrong password!!");
    REQUIRE(r);
    CHECK(r->status == 401);
    r = login(c, "nobody", "whatever it is");
    CHECK(r->status == 401);
    r = c.Post("/admin/api/login", "not json", "application/json");
    CHECK(r->status == 400);

    r = login(c, "BOSS", "the boss's password");
    REQUIRE(r);
    REQUIRE(r->status == 200);
    std::string cookie = cookie_of(r), set = r->get_header_value("Set-Cookie");
    CHECK(cookie.rfind("merc_admin=", 0) == 0);
    CHECK(cookie.size() == 11 + 64);
    CHECK(set.find("HttpOnly") != std::string::npos);
    CHECK(set.find("SameSite=Strict") != std::string::npos);
    CHECK(set.find("Secure") == std::string::npos); /* plain HTTP here */
    CHECK(r->body.find("\"name\":\"boss\"") != std::string::npos);
    size_t at = r->body.find("\"csrf\":\"") + 8;
    std::string csrf = r->body.substr(at, 32);

    CHECK(c.Get("/admin/api/me")->status == 401);
    auto me = c.Get("/admin/api/me", httplib::Headers{{"Cookie", cookie}});
    CHECK(me->status == 200);
    CHECK(me->body.find("\"role\":\"admin\"") != std::string::npos);

    CHECK(c.Post("/admin/api/logout", httplib::Headers{{"Cookie", cookie}}, "", "application/json")->status == 403);
    CHECK(c.Post("/admin/api/logout", httplib::Headers{{"Cookie", cookie}, {"X-CSRF-Token", "nope"}}, "",
                 "application/json")
                  ->status == 403);
    CHECK(c.Post("/admin/api/logout", httplib::Headers{{"Cookie", cookie}, {"X-CSRF-Token", csrf}}, "",
                 "application/json")
                  ->status == 200);
    CHECK(c.Get("/admin/api/me", httplib::Headers{{"Cookie", cookie}})->status == 401);

    /* behind an HTTPS proxy the cookie is Secure */
    r = c.Post("/admin/api/login", httplib::Headers{{"X-Forwarded-Proto", "https"}},
               "{\"name\":\"mod\",\"password\":\"the mod's password\"}", "application/json");
    REQUIRE(r->status == 200);
    CHECK(r->get_header_value("Set-Cookie").find("; Secure") != std::string::npos);

    Db db;
    REQUIRE(db.open("world.db", false));
    Stmt st(db, "SELECT count(*) FROM audit_log WHERE action='login'");
    REQUIRE(st.step());
    CHECK(st.integer(0) == 2);
}

TEST_CASE("admin logins: five failures block the account and the address for a while")
{
    BlankWorld w;
    Web web;
    httplib::Client c("127.0.0.1", web.port);

    for (int i = 0; i < 5; i++) {
        CHECK(login(c, "mod", "not the password")->status == 401);
    }
    auto r = login(c, "mod", "the mod's password");
    CHECK(r->status == 429);
    CHECK(r->get_header_value("Retry-After") == "900");
    CHECK(login(c, "boss", "the boss's password")->status == 429); /* the address too */
}

TEST_CASE("admin logins: behind the local proxy the forwarded address counts")
{
    BlankWorld w;
    Web web;
    httplib::Client c("127.0.0.1", web.port);
    auto as = [&](const char *addr, const char *pw) {
        return c.Post("/admin/api/login", httplib::Headers{{"X-Forwarded-For", addr}},
                      std::string("{\"name\":\"mod\",\"password\":\"") + pw + "\"}", "application/json");
    };

    for (int i = 0; i < 5; i++) {
        CHECK(as("203.0.113.7", "not the password")->status == 401);
    }
    CHECK(as("203.0.113.7", "the mod's password")->status == 429); /* that visitor is blocked */
    auto r = c.Post("/admin/api/login", httplib::Headers{{"X-Forwarded-For", "198.51.100.9, 10.0.0.1"}},
                    "{\"name\":\"boss\",\"password\":\"the boss's password\"}", "application/json");
    CHECK(r->status == 200); /* another one is not */

    Db db;
    REQUIRE(db.open("world.db", false));
    Stmt st(db, "SELECT target FROM audit_log WHERE action='login'");
    REQUIRE(st.step());
    CHECK(st.text(0) == "198.51.100.9");
}
