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
 * Records <-> database rows: a table of the fields of an on-disk
 * struct (column name, offset, size, kind, element type) drives binding a
 * record to statement parameters and reading it back from columns. Used
 * by player_db.cpp (characters, items) and globals_db.cpp (global, bans).
 *
 * Kinds: num = INTEGER; arr = a JSON array of numbers (a two-dimensional
 * array as rows of row_bytes; a raw field's row_bytes only shapes the text
 * files of content.h); str = TEXT up to the NUL plus a second
 * column <column>_tail: the bytes after the NUL (leftovers of older, longer
 * strings, which some packets send), trailing zeros dropped, NULL if none,
 * so the record comes back byte for byte; raw = the bytes as a BLOB.
 */
#ifndef OPENMERC_RECORD_DB_H
#define OPENMERC_RECORD_DB_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class Db;
class Stmt;

enum class Kind {
    num,
    arr,
    str,
    raw
};
enum class Elem {
    u8,
    i8,
    u16,
    i16,
    u32,
    i32,
    u64,
    i64
};

/* one record field = one column. row_bytes: for a two-dimensional array,
   the size of one row (it is stored as a JSON array of rows); else 0 */
struct Field {
    const char *column;
    size_t offset, size;
    Kind kind;
    Elem elem;
    size_t row_bytes;
};

/* the bytes of a record's fields, in table order, appended to out: a record
   without whatever lies between its fields (tests digest records with it) */
void stored_bytes(const unsigned char *rec, const Field *fs, size_t n, std::string &out);

/* bytes per element; one element at <p> as a number, and back */
size_t elem_size(Elem e);
int64_t get_elem(const unsigned char *p, Elem e);
void put_elem(unsigned char *p, Elem e, int64_t value);

/* the number of fields in a table */
template <size_t N> constexpr size_t count(const Field (&)[N])
{
    return N;
}

/* for <n> fields: their columns "a", "b", ... (quoted; a string field also
   has "<column>_tail"), as many ?, ?, ..., and "a"=excluded."a", ... */
std::string column_list(const Field *fs, size_t n);
std::string placeholders(const Field *fs, size_t n);
std::string update_list(const Field *fs, size_t n);

/* binds the fields of <rec> to parameters first, first+1, ... */
void bind_fields(Stmt &st, int first, const unsigned char *rec, const Field *fs, size_t n);

/* reads columns first, first+1, ... into the fields of <rec>; false (logged)
   if an array or blob has the wrong size */
bool read_fields(Db &db, Stmt &st, int first, unsigned char *rec, const Field *fs, size_t n);

class SlotTable;

/* one record (or map chunk) that changed, taken from the world on the main
   thread and written by the snapshot writer (snapshot.h); bytes empty = the
   record became all zeros (its row is deleted) */
struct Change {
    const SlotTable *table;
    size_t id;
    std::vector<unsigned char> bytes;
};

/* A part of the world kept in a table of world.db (world_db.h lists them):
   the records of one array, the map chunks, the globals, the bans. The
   table remembers the state as last saved or loaded; diff() (main thread,
   between ticks) returns what differs now and takes it as saved, write()
   (the snapshot writer's thread, inside its transaction) writes a run of
   its changes. Nothing else in a SlotTable changes after construction, so
   write() may run on another thread while diff() runs on the main one. */
class SlotTable {
  public:
    virtual ~SlotTable() = default;
    virtual const char *name() const = 0;

    /* replaces the table with the world's state, which becomes the copy */
    virtual bool save_all(Db &db) = 0;
    /* the table into the world (and the copy): 1 = loaded, 0 = the table is
	   empty (nothing changed), -1 = error (logged) */
    virtual int load_all(Db &db, size_t *rows) = 0;
    /* appends what changed since the last save/load/diff; returns how many */
    virtual size_t diff(std::vector<Change> &out) = 0;
    /* writes changes [begin, end) (all of this table) */
    virtual bool write(Db &db, const Change *begin, const Change *end) const = 0;
};

/* An array of records (characters, items, effects, templates) as a table:
   one row per record that isn't all zeros, id = its index, a column per
   field (and a _tail per string). <base> returns the array (the world's
   mapping, looked up when used). */
class RecordTable : public SlotTable {
  public:
    RecordTable(const char *table, const Field *fs, size_t nfields, size_t record_size, size_t count,
                void *(*base)(void));

    const char *name() const override
    {
        return table_.c_str();
    }
    bool save_all(Db &db) override;
    int load_all(Db &db, size_t *rows) override;
    size_t diff(std::vector<Change> &out) override;
    bool write(Db &db, const Change *begin, const Change *end) const override;

  private:
    std::string table_;
    const Field *fs_;
    size_t nfields_, size_, count_;
    void *(*base_)(void);
    std::string upsert_, delete_, select_;
    std::vector<unsigned char> copy_;
};

#endif
