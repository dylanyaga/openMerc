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
 * Admin accounts and the audit log (admin_users.h).
 */
#include <cstring>
#include <ctime>
#include <string>
#include <vector>
#include <crypt.h>

#include "storage/db/db.h"
#include "web/admin/admin_users.h"

namespace {

std::string now_utc(void)
{
    char buf[32];
    time_t t = time(NULL);
    struct tm tm;

    gmtime_r(&t, &tm);
    strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tm);
    return buf;
}

bool exists(Db &db, const std::string &name)
{
    Stmt st(db, "SELECT 1 FROM admin_users WHERE name=?");

    st.bind(1, name);
    return st.step();
}

} // namespace

bool admin_role_valid(const std::string &role)
{
    return role == "admin" || role == "builder" || role == "moderator";
}

bool admin_name_valid(const std::string &name)
{
    if (name.size() < 3 || name.size() > 32) {
        return false;
    }
    for (char c : name) {
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '.' ||
              c == '-')) {
            return false;
        }
    }
    return true;
}

bool admin_password_hash(const std::string &password, std::string &hash)
{
    char setting[CRYPT_GENSALT_OUTPUT_SIZE];
    struct crypt_data data;

    memset(&data, 0, sizeof(data));
    if (!crypt_gensalt_rn("$y$", 0, nullptr, 0, setting, sizeof(setting))) {
        return false;
    }
    const char *h = crypt_r(password.c_str(), setting, &data);

    if (!h || h[0] == '*') {
        return false;
    }
    hash = h;
    return true;
}

bool admin_password_check(const std::string &password, const std::string &hash)
{
    struct crypt_data data;

    memset(&data, 0, sizeof(data));
    const char *h = crypt_r(password.c_str(), hash.c_str(), &data);
    if (!h || h[0] == '*' || strlen(h) != hash.size()) {
        return false;
    }
    unsigned char diff = 0; /* the same time whichever byte differs */
    for (size_t i = 0; i < hash.size(); i++) {
        diff |= (unsigned char)(h[i] ^ hash[i]);
    }
    return diff == 0;
}

bool admin_user_add(Db &db, const std::string &name, const std::string &role, const std::string &password,
                    std::string &err)
{
    std::string hash;

    if (!admin_name_valid(name)) {
        err = "a name is 3 to 32 of A-Z a-z 0-9 _ . -";
        return false;
    }
    if (!admin_role_valid(role)) {
        err = "the role is admin, builder or moderator";
        return false;
    }
    if (password.size() < 10) {
        err = "the password needs at least 10 characters";
        return false;
    }
    if (exists(db, name)) {
        err = "there is already an account " + name;
        return false;
    }
    if (!admin_password_hash(password, hash)) {
        err = "cannot hash the password";
        return false;
    }
    Stmt st(db, "INSERT INTO admin_users (name, hash, role, created) VALUES (?, ?, ?, ?)");
    if (!st.bind(1, name).bind(2, hash).bind(3, role).bind(4, now_utc()).run()) {
        err = db.error();
        return false;
    }
    return true;
}

bool admin_user_password(Db &db, const std::string &name, const std::string &password, std::string &err)
{
    std::string hash;

    if (!exists(db, name)) {
        err = "there is no account " + name;
        return false;
    }
    if (password.size() < 10) {
        err = "the password needs at least 10 characters";
        return false;
    }
    if (!admin_password_hash(password, hash)) {
        err = "cannot hash the password";
        return false;
    }
    Stmt st(db, "UPDATE admin_users SET hash=? WHERE name=?");
    if (!st.bind(1, hash).bind(2, name).run()) {
        err = db.error();
        return false;
    }
    return true;
}

bool admin_user_role(Db &db, const std::string &name, const std::string &role, std::string &err)
{
    if (!admin_role_valid(role)) {
        err = "the role is admin, builder or moderator";
        return false;
    }
    Stmt st(db, "UPDATE admin_users SET role=? WHERE name=?");
    if (!st.bind(1, role).bind(2, name).run()) {
        err = db.error();
        return false;
    }
    if (db.changes() == 0) {
        err = "there is no account " + name;
        return false;
    }
    return true;
}

bool admin_user_remove(Db &db, const std::string &name, std::string &err)
{
    Stmt st(db, "DELETE FROM admin_users WHERE name=?");

    if (!st.bind(1, name).run()) {
        err = db.error();
        return false;
    }
    if (db.changes() == 0) {
        err = "there is no account " + name;
        return false;
    }
    return true;
}

std::vector<AdminUser> admin_user_list(Db &db)
{
    std::vector<AdminUser> out;
    Stmt st(db, "SELECT name, role, created, coalesce(last_login, '') FROM admin_users ORDER BY name");

    while (st.step()) {
        out.push_back({st.text(0), st.text(1), st.text(2), st.text(3)});
    }
    return out;
}

bool admin_user_find(Db &db, const std::string &name, AdminUser &user, std::string &hash)
{
    Stmt st(db, "SELECT name, role, created, coalesce(last_login, ''), hash FROM admin_users WHERE name=?");

    st.bind(1, name);
    if (!st.step()) {
        return false;
    }
    user = {st.text(0), st.text(1), st.text(2), st.text(3)};
    hash = st.text(4);
    return true;
}

void admin_user_logged_in(Db &db, const std::string &name)
{
    Stmt st(db, "UPDATE admin_users SET last_login=? WHERE name=?");

    st.bind(1, now_utc()).bind(2, name).run();
}

bool audit_write(Db &db, const std::string &user, const std::string &action, const std::string &target,
                 const std::string &before, const std::string &after)
{
    Stmt st(db, "INSERT INTO audit_log (at, user, action, target, before, after) VALUES (?, ?, ?, ?, ?, ?)");

    st.bind(1, now_utc()).bind(2, user).bind(3, action).bind(4, target);
    before.empty() ? st.bind_null(5) : st.bind(5, before);
    after.empty() ? st.bind_null(6) : st.bind(6, after);
    return st.run();
}
