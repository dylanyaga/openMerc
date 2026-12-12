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
 * The SQLite layer (db.h).
 */
#include <cstdio>
#include <cstring>

#include "sqlite3.h"

#include "storage/db/db.h"
#include "core/server.h"
#include "app/game_log.h"

bool Db::open(const char *path, bool create)
{
    int flags = SQLITE_OPEN_READWRITE | (create ? SQLITE_OPEN_CREATE : 0);

    close();
    path_ = path;
    if (sqlite3_open_v2(path, &db_, flags, nullptr) != SQLITE_OK) {
        fail("open");
        close();
        return false;
    }
    sqlite3_busy_timeout(db_, 5000);
    if (!exec("PRAGMA journal_mode=WAL; PRAGMA synchronous=NORMAL; PRAGMA foreign_keys=ON;")) {
        close();
        return false;
    }
    return true;
}

void Db::close()
{
    if (db_) {
        sqlite3_close_v2(db_);
        db_ = nullptr;
    }
}

void Db::fail(const char *what)
{
    error_ = std::string(what) + ": " + (db_ ? sqlite3_errmsg(db_) : "out of memory");
    xlog("ERROR: database %s: %s", path_.c_str(), error_.c_str());
}

bool Db::exec(const char *sql)
{
    char *msg = nullptr;

    if (sqlite3_exec(db_, sql, nullptr, nullptr, &msg) != SQLITE_OK) {
        error_ = msg ? msg : sqlite3_errmsg(db_);
        sqlite3_free(msg);
        xlog("ERROR: database %s: %s", path_.c_str(), error_.c_str());
        return false;
    }
    return true;
}

int Db::user_version()
{
    Stmt st(*this, "PRAGMA user_version");

    return st.step() ? st.integer(0) : -1;
}

bool Db::set_user_version(int version)
{
    char buf[64];

    snprintf(buf, sizeof(buf), "PRAGMA user_version=%d", version);
    return exec(buf);
}

int64_t Db::last_insert_id() const
{
    return sqlite3_last_insert_rowid(db_);
}

int Db::changes() const
{
    return sqlite3_changes(db_);
}

Stmt::Stmt(Db &db, const char *sql) : db_(db)
{
    if (sqlite3_prepare_v2(db.handle(), sql, -1, &st_, nullptr) != SQLITE_OK) {
        db_.fail("prepare");
        st_ = nullptr;
        failed_ = true;
    }
}

Stmt::~Stmt()
{
    sqlite3_finalize(st_);
}

static void check_bind(Db &db, int rc, bool &failed)
{
    if (rc != SQLITE_OK) {
        db.fail("bind");
        failed = true;
    }
}

Stmt &Stmt::bind(int i, int64_t value)
{
    if (st_) {
        check_bind(db_, sqlite3_bind_int64(st_, i, value), failed_);
    }
    return *this;
}

Stmt &Stmt::bind(int i, const char *text)
{
    if (st_) {
        check_bind(db_, text ? sqlite3_bind_text(st_, i, text, -1, SQLITE_TRANSIENT) : sqlite3_bind_null(st_, i),
                   failed_);
    }
    return *this;
}

Stmt &Stmt::bind(int i, const std::string &text)
{
    if (st_) {
        check_bind(db_, sqlite3_bind_text(st_, i, text.data(), (int)text.size(), SQLITE_TRANSIENT), failed_);
    }
    return *this;
}

Stmt &Stmt::bind_blob(int i, const void *data, size_t bytes)
{
    if (st_) {
        check_bind(db_, sqlite3_bind_blob(st_, i, data, (int)bytes, SQLITE_TRANSIENT), failed_);
    }
    return *this;
}

Stmt &Stmt::bind_null(int i)
{
    if (st_) {
        check_bind(db_, sqlite3_bind_null(st_, i), failed_);
    }
    return *this;
}

bool Stmt::step()
{
    int rc;

    if (!st_ || failed_) {
        return false;
    }
    rc = sqlite3_step(st_);
    if (rc == SQLITE_ROW) {
        return true;
    }
    if (rc != SQLITE_DONE) {
        db_.fail("step");
        failed_ = true;
    }
    return false;
}

bool Stmt::run()
{
    while (step()) {
    }
    return !failed_;
}

void Stmt::reset()
{
    if (st_) {
        sqlite3_reset(st_);
    }
    failed_ = (st_ == nullptr);
}

int64_t Stmt::int64(int col) const
{
    return sqlite3_column_int64(st_, col);
}

std::string Stmt::text(int col) const
{
    const unsigned char *p = sqlite3_column_text(st_, col);

    return p ? std::string((const char *)p, (size_t)sqlite3_column_bytes(st_, col)) : std::string();
}

const void *Stmt::blob(int col) const
{
    return sqlite3_column_blob(st_, col);
}

size_t Stmt::bytes(int col) const
{
    return (size_t)sqlite3_column_bytes(st_, col);
}

bool Stmt::is_null(int col) const
{
    return sqlite3_column_type(st_, col) == SQLITE_NULL;
}

Transaction::Transaction(Db &db) : db_(db)
{
    open_ = db_.exec("BEGIN IMMEDIATE");
}

Transaction::~Transaction()
{
    if (open_) {
        db_.exec("ROLLBACK");
    }
}

bool Transaction::commit()
{
    if (!open_) {
        return false;
    }
    if (!db_.exec("COMMIT")) {
        return false; /* still open: the destructor rolls back */
    }
    open_ = false;
    return true;
}
