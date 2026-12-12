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
 * The admin app's accounts and audit log (world.db schema
 * version 7). Passwords are hashed with yescrypt (libcrypt's preferred
 * method, salted from the OS); a hash is checked in constant time.
 *
 * Roles: admin (everything, accounts too), builder (templates, content),
 * moderator (players, bans). Names: 3-32 of A-Z a-z 0-9 _ . -, compared
 * without case. Passwords: at least 10 characters.
 */
#ifndef OPENMERC_ADMIN_USERS_H
#define OPENMERC_ADMIN_USERS_H

#include <string>
#include <vector>

class Db;

struct AdminUser {
    std::string name, role, created, last_login;
};

bool admin_role_valid(const std::string &role);
bool admin_name_valid(const std::string &name);

bool admin_password_hash(const std::string &password, std::string &hash);
bool admin_password_check(const std::string &password, const std::string &hash);

/* each returns false with a message for people in <err> */
bool admin_user_add(Db &db, const std::string &name, const std::string &role, const std::string &password,
                    std::string &err);
bool admin_user_password(Db &db, const std::string &name, const std::string &password, std::string &err);
bool admin_user_role(Db &db, const std::string &name, const std::string &role, std::string &err);
bool admin_user_remove(Db &db, const std::string &name, std::string &err);
std::vector<AdminUser> admin_user_list(Db &db);
/* the account and its hash; false if there is none */
bool admin_user_find(Db &db, const std::string &name, AdminUser &user, std::string &hash);
void admin_user_logged_in(Db &db, const std::string &name);

/* one line of the audit log (before/after: JSON or empty) */
bool audit_write(Db &db, const std::string &user, const std::string &action, const std::string &target,
                 const std::string &before, const std::string &after);

#endif
