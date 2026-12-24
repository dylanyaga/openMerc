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
 * A part of the world small enough to be written as a whole (the globals, the bans, the recipes, the areas, the zones
 * and their weather) as a SlotTable: its state is encoded as bytes on the main thread, compared with the last ones,
 * and when it changed the snapshot writer decodes them into rows. So writing needs nothing from the game.
 */
#ifndef OPENMERC_ENCODED_TABLE_H
#define OPENMERC_ENCODED_TABLE_H

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

#include "storage/db/record_db.h"

class ByteWriter {
  public:
    void raw(const void *data, size_t size)
    {
        bytes_.insert(bytes_.end(), (const unsigned char *)data, (const unsigned char *)data + size);
    }
    void integer(int64_t v)
    {
        raw(&v, sizeof(v));
    }
    void text(const std::string &s)
    {
        integer((int64_t)s.size());
        raw(s.data(), s.size());
    }
    std::vector<unsigned char> take()
    {
        return std::move(bytes_);
    }

  private:
    std::vector<unsigned char> bytes_;
};

/* reads back what a ByteWriter wrote, in the same order; more than was written is a mistake in the code and throws */
class ByteReader {
  public:
    explicit ByteReader(const std::vector<unsigned char> &bytes) : at_(bytes.data()), left_(bytes.size())
    {}
    void raw(void *data, size_t size)
    {
        if (size > left_) {
            throw std::out_of_range("ByteReader: read past the end");
        }
        if (size) {
            memcpy(data, at_, size);
            at_ += size;
            left_ -= size;
        }
    }
    int64_t integer()
    {
        int64_t v;

        raw(&v, sizeof(v));
        return v;
    }
    std::string text()
    {
        const int64_t size = integer();

        if (size < 0 || (size_t)size > left_) {
            throw std::out_of_range("ByteReader: a text past the end");
        }
        std::string s((size_t)size, 0);

        raw(s.data(), s.size());
        return s;
    }

  private:
    const unsigned char *at_;
    size_t left_;
};

class EncodedTable final : public SlotTable {
  public:
    struct Parts {
        const char *name;
        /* the state in the world (main thread) */
        std::function<void(ByteWriter &out)> encode;
        /* the rows replaced by what encode() wrote; on the snapshot writer's thread, so nothing from the game */
        std::function<bool(Db &db, ByteReader in)> write;
        /* the rows into the world, as SlotTable::load_all: 1, 0 = there are none (the world stays as it is), -1 */
        std::function<int(Db &db, size_t &rows)> load;
    };

    explicit EncodedTable(Parts parts) : p_(std::move(parts)), copy_(encoded())
    {}
    const char *name() const override
    {
        return p_.name;
    }
    bool save_all(Db &db) override
    {
        copy_ = encoded();
        return p_.write(db, ByteReader(copy_));
    }
    int load_all(Db &db, size_t *rows) override
    {
        size_t n = 0;
        const int loaded = p_.load(db, n);

        if (loaded == 1) {
            copy_ = encoded();
            if (rows) {
                *rows = n;
            }
        }
        return loaded;
    }
    size_t diff(std::vector<Change> &out) override
    {
        std::vector<unsigned char> now = encoded();

        if (now == copy_) {
            return 0;
        }
        copy_ = now;
        out.push_back({this, 0, std::move(now)});
        return 1;
    }
    bool write(Db &db, const Change *begin, const Change *end) const override
    {
        for (const Change *c = begin; c < end; c++) {
            if (!p_.write(db, ByteReader(c->bytes))) {
                return false;
            }
        }
        return true;
    }

  private:
    std::vector<unsigned char> encoded() const
    {
        ByteWriter out;

        p_.encode(out);
        return out.take();
    }

    Parts p_;
    std::vector<unsigned char> copy_;
};

#endif
