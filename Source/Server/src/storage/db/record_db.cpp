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
 * Records <-> database rows (record_db.h).
 */
#include <algorithm>
#include <map>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "storage/db/db.h"
#include "storage/db/record_db.h"
#include "core/server.h"
#include "app/game_log.h"

size_t elem_size(Elem e)
{
    switch (e) {
    case Elem::u8:
    case Elem::i8:
        return 1;
    case Elem::u16:
    case Elem::i16:
        return 2;
    case Elem::u32:
    case Elem::i32:
        return 4;
    case Elem::u64:
    case Elem::i64:
        return 8;
    }
    return 1;
}

int64_t get_elem(const unsigned char *p, Elem e)
{
    switch (e) {
    case Elem::u8: {
        uint8_t v;
        memcpy(&v, p, 1);
        return v;
    }
    case Elem::i8: {
        int8_t v;
        memcpy(&v, p, 1);
        return v;
    }
    case Elem::u16: {
        uint16_t v;
        memcpy(&v, p, 2);
        return v;
    }
    case Elem::i16: {
        int16_t v;
        memcpy(&v, p, 2);
        return v;
    }
    case Elem::u32: {
        uint32_t v;
        memcpy(&v, p, 4);
        return v;
    }
    case Elem::i32: {
        int32_t v;
        memcpy(&v, p, 4);
        return v;
    }
    case Elem::u64: {
        uint64_t v;
        memcpy(&v, p, 8);
        return (int64_t)v;
    } /* the bit pattern */
    case Elem::i64: {
        int64_t v;
        memcpy(&v, p, 8);
        return v;
    }
    }
    return 0;
}

void put_elem(unsigned char *p, Elem e, int64_t value)
{
    switch (e) {
    case Elem::u8: {
        uint8_t v = (uint8_t)value;
        memcpy(p, &v, 1);
        break;
    }
    case Elem::i8: {
        int8_t v = (int8_t)value;
        memcpy(p, &v, 1);
        break;
    }
    case Elem::u16: {
        uint16_t v = (uint16_t)value;
        memcpy(p, &v, 2);
        break;
    }
    case Elem::i16: {
        int16_t v = (int16_t)value;
        memcpy(p, &v, 2);
        break;
    }
    case Elem::u32: {
        uint32_t v = (uint32_t)value;
        memcpy(p, &v, 4);
        break;
    }
    case Elem::i32: {
        int32_t v = (int32_t)value;
        memcpy(p, &v, 4);
        break;
    }
    case Elem::u64: {
        uint64_t v = (uint64_t)value;
        memcpy(p, &v, 8);
        break;
    }
    case Elem::i64: {
        memcpy(p, &value, 8);
        break;
    }
    }
}

/* [1,2,3], or [[1,2],[3,4]] for a two-dimensional array */
static std::string encode_array(const unsigned char *rec, const Field &f)
{
    size_t es = elem_size(f.elem), n = f.size / es, per = f.row_bytes ? f.row_bytes / es : n;
    std::string out = "[";
    char buf[24];

    for (size_t i = 0; i < n; i++) {
        if (per < n && i % per == 0) {
            out += i ? ",[" : "[";
        } else if (i) {
            out += ",";
        }
        snprintf(buf, sizeof(buf), "%lld", (long long)get_elem(rec + f.offset + i * es, f.elem));
        out += buf;
        if (per < n && (i + 1) % per == 0) {
            out += "]";
        }
    }
    return out + "]";
}

/* the numbers of a JSON array (nesting ignored), exactly as many as the
   field has elements */
static bool decode_array(const std::string &s, unsigned char *rec, const Field &f)
{
    size_t es = elem_size(f.elem), n = f.size / es, i = 0;
    const char *p = s.c_str();

    while (*p) {
        if (*p == '-' || (*p >= '0' && *p <= '9')) {
            char *end;
            long long v = strtoll(p, &end, 10);

            if (i >= n) {
                return false;
            }
            put_elem(rec + f.offset + i * es, f.elem, v);
            i++;
            p = end;
        } else if (*p == '[' || *p == ']' || *p == ',' || *p == ' ') {
            p++;
        } else {
            return false;
        }
    }
    return i == n;
}

/* the columns of one field: a string has a second one, <column>_tail */
static void columns_of(const Field &f, std::vector<std::string> &out)
{
    out.push_back(f.column);
    if (f.kind == Kind::str) {
        out.push_back(std::string(f.column) + "_tail");
    }
}

static std::vector<std::string> columns(const Field *fs, size_t n)
{
    std::vector<std::string> out;

    for (size_t i = 0; i < n; i++) {
        columns_of(fs[i], out);
    }
    return out;
}

std::string column_list(const Field *fs, size_t n)
{
    std::string out;

    for (const std::string &c : columns(fs, n)) {
        out += (out.empty() ? "\"" : ", \"") + c + "\"";
    }
    return out;
}

std::string placeholders(const Field *fs, size_t n)
{
    std::string out;

    for (size_t i = 0, cols = columns(fs, n).size(); i < cols; i++) {
        out += i ? ", ?" : "?";
    }
    return out;
}

std::string update_list(const Field *fs, size_t n)
{
    std::string out;

    for (const std::string &c : columns(fs, n)) {
        out += (out.empty() ? "\"" : ", \"") + c + "\"=excluded.\"" + c + "\"";
    }
    return out;
}

/* the bytes after a string's NUL, without the trailing zeros (empty: none) */
static size_t tail_length(const unsigned char *s, size_t size, size_t len)
{
    size_t end = size;

    if (len + 1 >= size) {
        return 0;
    }
    while (end > len + 1 && s[end - 1] == 0) {
        end--;
    }
    return end - (len + 1);
}

void bind_fields(Stmt &st, int first, const unsigned char *rec, const Field *fs, size_t n)
{
    int k = first;

    for (size_t i = 0; i < n; i++) {
        const Field &f = fs[i];
        const unsigned char *p = rec + f.offset;

        switch (f.kind) {
        case Kind::num:
            st.bind(k++, get_elem(p, f.elem));
            break;
        case Kind::arr:
            st.bind(k++, encode_array(rec, f));
            break;
        case Kind::str: {
            size_t len = strnlen((const char *)p, f.size), tail = tail_length(p, f.size, len);

            st.bind(k++, std::string((const char *)p, len));
            if (tail) {
                st.bind_blob(k++, p + len + 1, tail);
            } else {
                st.bind_null(k++);
            }
            break;
        }
        case Kind::raw:
            st.bind_blob(k++, p, f.size);
            break;
        }
    }
}

void stored_bytes(const unsigned char *rec, const Field *fs, size_t n, std::string &out)
{
    /* in record order: the fields by offset (a table lists them in its own order) */
    static std::map<const Field *, std::vector<size_t>> order;
    std::vector<size_t> &o = order[fs];

    if (o.size() != n) {
        o.resize(n);
        for (size_t i = 0; i < n; i++) {
            o[i] = i;
        }
        std::sort(o.begin(), o.end(), [fs](size_t a, size_t b) { return fs[a].offset < fs[b].offset; });
    }
    for (size_t i : o) {
        const Field &f = fs[i];
        const char *p = (const char *)rec + f.offset;
        /* a text counts up to its NUL: what lies after it is not data (a text field's rows are texts too) */
        const size_t unit = f.kind == Kind::str ? f.size : (f.kind == Kind::raw && f.row_bytes ? f.row_bytes : 0);

        if (!unit) {
            out.append(p, f.size);
            continue;
        }
        for (size_t at = 0; at < f.size; at += unit) {
            const size_t len = strnlen(p + at, unit);

            out.append(p + at, len);
            out.append(unit - len, '\0');
        }
    }
}

bool read_fields(Db &db, Stmt &st, int first, unsigned char *rec, const Field *fs, size_t n)
{
    int k = first;

    for (size_t i = 0; i < n; i++) {
        const Field &f = fs[i];
        unsigned char *p = rec + f.offset;

        switch (f.kind) {
        case Kind::num:
            put_elem(p, f.elem, st.int64(k++));
            break;
        case Kind::arr:
            if (!decode_array(st.text(k++), rec, f)) {
                xlog("ERROR: database %s: column %s: not an array of %zu numbers", db.path().c_str(), f.column,
                     f.size / elem_size(f.elem));
                return false;
            }
            break;
        case Kind::str: {
            std::string s = st.text(k++);
            size_t len = s.size() < f.size ? s.size() : f.size, tail = st.bytes(k);

            memset(p, 0, f.size);
            memcpy(p, s.data(), len);
            if (tail) {
                if (len + 1 + tail > f.size) {
                    xlog("ERROR: database %s: column %s_tail: %zu bytes do not fit after %zu", db.path().c_str(),
                         f.column, tail, len);
                    return false;
                }
                memcpy(p + len + 1, st.blob(k), tail);
            }
            k++;
            break;
        }
        case Kind::raw:
            if (st.bytes(k) != f.size) {
                xlog("ERROR: database %s: column %s: %zu bytes, expected %zu", db.path().c_str(), f.column, st.bytes(k),
                     f.size);
                return false;
            }
            memcpy(p, st.blob(k++), f.size);
            break;
        }
    }
    return true;
}

static bool all_zero(const unsigned char *p, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (p[i]) {
            return false;
        }
    }
    return true;
}

RecordTable::RecordTable(const char *table, const Field *fs, size_t nfields, size_t record_size, size_t count,
                         void *(*base)(void))
    : table_(table), fs_(fs), nfields_(nfields), size_(record_size), count_(count), base_(base),
      copy_(record_size * count)
{
    upsert_ = "INSERT INTO " + table_ + " (id, " + column_list(fs, nfields) + ") VALUES (?, " +
              placeholders(fs, nfields) + ") ON CONFLICT(id) DO UPDATE SET " + update_list(fs, nfields);
    delete_ = "DELETE FROM " + table_ + " WHERE id=?";
    select_ = "SELECT id, " + column_list(fs, nfields) + " FROM " + table_;
}

bool RecordTable::write(Db &db, const Change *begin, const Change *end) const
{
    Stmt upsert(db, upsert_.c_str()), del(db, delete_.c_str());

    for (const Change *c = begin; c < end; c++) {
        if (c->bytes.empty()) {
            del.reset();
            if (!del.bind(1, (int64_t)c->id).run()) {
                return false;
            }
            continue;
        }
        upsert.reset();
        upsert.bind(1, (int64_t)c->id);
        bind_fields(upsert, 2, c->bytes.data(), fs_, nfields_);
        if (!upsert.run()) {
            return false;
        }
    }
    return true;
}

bool RecordTable::save_all(Db &db)
{
    const unsigned char *b = (const unsigned char *)base_();
    std::vector<Change> all;

    if (!db.exec(("DELETE FROM " + table_).c_str())) {
        return false;
    }
    for (size_t i = 0; i < count_; i++) {
        const unsigned char *rec = b + i * size_;

        if (!all_zero(rec, size_)) {
            all.push_back({this, i, std::vector<unsigned char>(rec, rec + size_)});
        }
    }
    if (!write(db, all.data(), all.data() + all.size())) {
        return false;
    }
    memcpy(copy_.data(), b, size_ * count_);
    return true;
}

int RecordTable::load_all(Db &db, size_t *rows)
{
    unsigned char *b = (unsigned char *)base_();
    std::vector<unsigned char> rec(size_);
    size_t n = 0;

    {
        Stmt c(db, ("SELECT count(*) FROM " + table_).c_str());

        if (!c.step()) {
            return -1;
        }
        if (c.int64(0) == 0) {
            return 0;
        }
    }
    Stmt st(db, select_.c_str());
    memset(b, 0, size_ * count_);
    while (st.step()) {
        int64_t i = st.int64(0);

        if (i < 0 || (size_t)i >= count_) {
            xlog("ERROR: database %s: %s row %lld out of range (max %zu)", db.path().c_str(), table_.c_str(),
                 (long long)i, count_ - 1);
            return -1;
        }
        memset(rec.data(), 0, size_);
        if (!read_fields(db, st, 1, rec.data(), fs_, nfields_)) {
            return -1;
        }
        memcpy(b + i * size_, rec.data(), size_);
        n++;
    }
    if (st.failed()) {
        return -1;
    }
    memcpy(copy_.data(), b, size_ * count_);
    if (rows) {
        *rows = n;
    }
    return 1;
}

size_t RecordTable::diff(std::vector<Change> &out)
{
    const unsigned char *b = (const unsigned char *)base_();
    size_t n = 0;

    for (size_t i = 0; i < count_; i++) {
        const unsigned char *rec = b + i * size_;
        unsigned char *old = copy_.data() + i * size_;

        if (memcmp(rec, old, size_) == 0) {
            continue;
        }
        memcpy(old, rec, size_);
        if (all_zero(rec, size_)) {
            out.push_back({this, i, {}});
        } else {
            out.push_back({this, i, std::vector<unsigned char>(rec, rec + size_)});
        }
        n++;
    }
    return n;
}
