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
 * What the server fuzz targets share (tests/README.MD, "Fuzzing"): the test
 * world loaded into memory once with the subsystems serve sets up, a storage
 * that saves nothing, every record array put back before each
 * input, and a connection on a socketpair whose far end is read and dropped.
 * Included by one .cpp each: everything here is file-local.
 */
#ifndef MERC_FUZZ_WORLD_H
#define MERC_FUZZ_WORLD_H

#include <fcntl.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <unistd.h>

#include <string>
#include <vector>

#include "core/server.h"
#include "net/connection.h"
#include "app/app.h"
#include "storage/storage.h"
#include "storage/db/db.h"
#include "storage/db/world_db.h"

namespace fuzz {

class NoStorage : public Storage {
  public:
    const char *name() const override
    {
        return "none";
    }
    void describe(char *buf, size_t size) const override
    {
        snprintf(buf, size, "none (fuzzing)");
    }
    bool open() override
    {
        return true;
    }
    void sync(bool) override
    {}
    bool close() override
    {
        return true;
    }
    void player_login(int) override
    {}
    void player_logout(int) override
    {}
    void transfer(int, int) override
    {}
    void save_soon() override
    {}
    void tick() override
    {}
    void load_bans() override
    {}
    void save_bans() override
    {}
};

/* A stretch of memory that can be put back as it was. Its whole pages lie on a private map of a file in memory: what is
   written to them goes to copies of this process's own, and dropping those brings the saved ones back. An input touches
   few pages of the world, copying all of it each time took most of the run. */
class Snapshot {
  public:
    Snapshot(void *at, size_t bytes) : at_((char *)at), bytes_(bytes)
    {
        const size_t page = (size_t)sysconf(_SC_PAGESIZE), first = (page - (uintptr_t)at % page) % page;

        pages_ = bytes > first + page ? at_ + first : at_;
        length_ = bytes > first + page ? (bytes - first) / page * page : 0;
        before_.assign(at_, pages_);
        after_.assign(pages_ + length_, at_ + bytes_);
        if (!length_) {
            return;
        }
        const int file = memfd_create("fuzz", 0);
        size_t done = 0;

        for (ssize_t n; done < length_ && (n = write(file, pages_ + done, length_ - done)) > 0;) {
            done += (size_t)n;
        }
        if (done < length_ ||
            mmap(pages_, length_, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_FIXED, file, 0) == MAP_FAILED) {
            perror("fuzz: saving the world");
            abort();
        }
        close(file);
    }
    void restore() const
    {
        memcpy(at_, before_.data(), before_.size());
        memcpy(pages_ + length_, after_.data(), after_.size());
        if (length_ && madvise(pages_, length_, MADV_DONTNEED) != 0) {
            abort();
        }
    }

  private:
    char *at_, *pages_;          /* all of it, its whole pages */
    size_t bytes_, length_;      /* of these */
    std::string before_, after_; /* what is not on them */
};

inline NoStorage no_storage;
inline std::vector<Snapshot> saved;
inline int other_end = -1;

/* the record arrays as they are now: what each input starts from */
inline void save_world(void)
{
    World &w = game().world;

    saved.clear();
    for (RecordRegion *r : std::initializer_list<RecordRegion *>{&w.map, &w.chars, &w.char_templates, &w.items,
                                                                 &w.item_templates, &w.effects, &w.globals}) {
        saved.emplace_back(r->data_ptr(), r->bytes());
    }
}

/* the test world (.obj/testworld/world.db, or MERC_FUZZ_WORLD) into memory,
   set up as serve does, the record arrays saved */
inline void load_world(void)
{
    const char *world_file = getenv("MERC_FUZZ_WORLD");
    std::string path = world_file ? world_file : MERC_SOURCE_DIR "/.obj/testworld/world.db";
    std::string msg;
    Db db;

    app().log.open("/dev/null", false);
    storage_override(&no_storage);
    if (!game().world.create() || !db.open(path.c_str(), true)) {
        fprintf(stderr, "fuzz: can't open %s\n", path.c_str());
        abort();
    }
    WorldTables tables = world_tables();
    if (!world_db_load(db, tables, msg)) {
        fprintf(stderr, "fuzz: %s\n", msg.c_str());
        abort();
    }
    srandom(1);
    game().clock.set_mode(Clock::Mode::simulated);
    game().visibility.init();
    game().riddles.init();
    game().pathfinder.init();
    game().item_pool.init();

    save_world();
}

inline void restore_world(void)
{
    for (const Snapshot &s : saved) {
        s.restore();
    }
}

/* connection slot nr opened on a new socketpair (the old far end closed) */
inline Connection &open_connection(int nr, unsigned int addr)
{
    int sv[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) != 0) {
        abort();
    }
    fcntl(sv[0], F_SETFL, O_NONBLOCK);
    fcntl(sv[1], F_SETFL, O_NONBLOCK);
    if (other_end >= 0) {
        close(other_end);
    }
    other_end = sv[1];
    Connection &c = game().net.connection(nr);
    if (!c.tbuf) {
        c.allocate();
    }
    if (c.sock) { /* still open from the last input */
        close(c.sock);
        deflateEnd(&c.zs);
        c.sock = 0;
    }
    if (!c.open(sv[0], addr)) {
        abort();
    }
    return c;
}

/* what the server sent, read and dropped */
inline void drain(void)
{
    char buf[65536];
    while (read(other_end, buf, sizeof(buf)) > 0) {
    }
}

} // namespace fuzz

#endif
