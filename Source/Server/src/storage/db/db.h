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
 * A thin C++ layer over SQLite (vendored, ../third_party/sqlite) for the
 * server's database, world.db.
 *
 * Db: one connection (RAII). open() sets the pragmas every connection
 * needs: WAL journal, synchronous=NORMAL (a commit survives a crash of
 * the process; a power cut can lose the last commits but never corrupts
 * the file), foreign keys on, a busy timeout.
 * Stmt: a prepared statement (RAII); bind with 1-based indexes, read
 * columns 0-based, as in SQLite itself.
 * Transaction: BEGIN IMMEDIATE on creation, ROLLBACK at destruction unless
 * commit() succeeded.
 *
 * Errors are logged (xlog, which falls back to stderr when no log is open)
 * and returned as false; Db::error() has the last message.
 *
 * The schema and its versions: db_schema.h.
 */
#ifndef OPENMERC_DB_H
#define OPENMERC_DB_H

#include <cstdint>
#include <string>

struct sqlite3;
struct sqlite3_stmt;

class Db {
  public:
    Db() = default;
    ~Db()
    {
        close();
    }
    Db(const Db &) = delete;
    Db &operator=(const Db &) = delete;

    /* create: make the file if it doesn't exist (else it must exist) */
    bool open(const char *path, bool create);
    void close();
    bool is_open() const
    {
        return db_ != nullptr;
    }

    /* runs one or more statements without results */
    bool exec(const char *sql);

    /* PRAGMA user_version: the schema version (0 = empty database) */
    int user_version();
    bool set_user_version(int version);

    int64_t last_insert_id() const;
    int changes() const;
    const std::string &error() const
    {
        return error_;
    }
    const std::string &path() const
    {
        return path_;
    }
    sqlite3 *handle() const
    {
        return db_;
    }

    /* records the connection's current error (with <what>) and logs it */
    void fail(const char *what);

  private:
    sqlite3 *db_ = nullptr;
    std::string path_;
    std::string error_;
};

class Stmt {
  public:
    Stmt(Db &db, const char *sql);
    ~Stmt();
    Stmt(const Stmt &) = delete;
    Stmt &operator=(const Stmt &) = delete;

    bool ok() const
    {
        return st_ != nullptr;
    }

    Stmt &bind(int i, int64_t value);
    Stmt &bind(int i, const char *text); /* nullptr = NULL */
    Stmt &bind(int i, const std::string &text);
    Stmt &bind_blob(int i, const void *data, size_t bytes);
    Stmt &bind_null(int i);

    /* true: a row is ready; false: done or error (see failed()) */
    bool step();
    /* runs a statement without results to the end; false on error */
    bool run();
    bool failed() const
    {
        return failed_;
    }
    void reset(); /* to run it again (bindings kept) */

    int64_t int64(int col) const;
    int integer(int col) const
    {
        return (int)int64(col);
    }
    std::string text(int col) const;
    const void *blob(int col) const;
    size_t bytes(int col) const;
    bool is_null(int col) const;

  private:
    Db &db_;
    sqlite3_stmt *st_ = nullptr;
    bool failed_ = false;
};

class Transaction {
  public:
    explicit Transaction(Db &db);
    ~Transaction();
    Transaction(const Transaction &) = delete;
    Transaction &operator=(const Transaction &) = delete;

    bool ok() const
    {
        return open_;
    }
    bool commit();

  private:
    Db &db_;
    bool open_ = false;
};

#endif
