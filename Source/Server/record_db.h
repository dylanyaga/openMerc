/*
 * Records <-> database rows (Phase 5): a table of the fields of an on-disk
 * struct (column name, offset, size, kind, element type) drives binding a
 * record to statement parameters and reading it back from columns. Used
 * by player_db.cpp (characters, items) and globals_db.cpp (global, bans).
 *
 * Kinds: num = INTEGER; arr = a JSON array of numbers (a two-dimensional
 * array as rows of row_bytes); str = TEXT up to the NUL (the bytes after
 * it are zero on reading); raw = the bytes as a BLOB.
 */
#ifndef OPENMERC_RECORD_DB_H
#define OPENMERC_RECORD_DB_H

#include <cstddef>
#include <string>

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

/* the number of fields in a table */
template<size_t N>
constexpr size_t count(const Field (&)[N])
{
	return(N);
}

/* "a", "b", ... (quoted) and ?, ?, ... for <n> fields */
std::string column_list(const Field *fs, size_t n);
std::string placeholders(size_t n);

/* binds the fields of <rec> to parameters first, first+1, ... */
void bind_fields(Stmt &st, int first, const unsigned char *rec, const Field *fs, size_t n);

/* reads columns first, first+1, ... into the fields of <rec>; false (logged)
   if an array or blob has the wrong size */
bool read_fields(Db &db, Stmt &st, int first, unsigned char *rec, const Field *fs, size_t n);

#endif
