/*
 * Records <-> database rows (Phase 5): a table of the fields of an on-disk
 * struct (column name, offset, size, kind, element type) drives binding a
 * record to statement parameters and reading it back from columns. Used
 * by player_db.cpp (characters, items) and globals_db.cpp (global, bans).
 *
 * Kinds: num = INTEGER; arr = a JSON array of numbers (a two-dimensional
 * array as rows of row_bytes); str = TEXT up to the NUL plus a second
 * column <column>_tail: the bytes after the NUL (leftovers of older, longer
 * strings, which some packets send), trailing zeros dropped, NULL if none,
 * so the record comes back byte for byte; raw = the bytes as a BLOB.
 */
#ifndef OPENMERC_RECORD_DB_H
#define OPENMERC_RECORD_DB_H

#include <cstddef>
#include <string>
#include <vector>

class Db;
class Stmt;

enum class Kind { num, arr, str, raw };
enum class Elem { u8, i8, u16, i16, u32, i32, u64, i64 };

/* one record field = one column. row_bytes: for a two-dimensional array,
   the size of one row (it is stored as a JSON array of rows); else 0 */
struct Field
{
	const char *column;
	size_t offset, size;
	Kind kind;
	Elem elem;
	size_t row_bytes;
};

/* bytes per element */
size_t elem_size(Elem e);

/* the number of fields in a table */
template<size_t N>
constexpr size_t count(const Field (&)[N])
{
	return(N);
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

/* An array of records (e.g. all character templates) as a table: one row
   per record that isn't all zeros, id = its index. RecordTable remembers
   the array as last saved or loaded; save_changed() writes only the
   records that differ from that copy (an upsert, or a delete when a record
   became all zeros). The caller holds the transaction and then calls
   committed() (the written records become the copy) or rolled_back()
   (they stay changed, so the next save writes them again). */
class RecordTable
{
public:
	RecordTable(const char *table, const Field *fs, size_t nfields, size_t record_size, size_t count);

	/* replaces the table with the array (all non-zero records) */
	bool save_all(Db &db, const void *base);
	/* the table into the array (records without a row become zeros); rows = how many */
	bool load_all(Db &db, void *base, size_t *rows);
	/* the records changed since the last save/load; written = how many */
	bool save_changed(Db &db, const void *base, size_t *written);
	void committed();
	void rolled_back();
	/* take the array as saved (after loading it some other way) */
	void remember(const void *base);
	size_t rows_in(Db &db) const;

private:
	bool write(Db &db, Stmt &upsert, Stmt &del, const unsigned char *rec, size_t i);

	std::string table_;
	const Field *fs_;
	size_t nfields_, size_, count_;
	std::string upsert_, select_;
	std::vector<unsigned char> copy_;
	std::vector<size_t> pending_;               /* written, not yet committed */
	std::vector<unsigned char> pending_bytes_;  /* what was written */
};

#endif
