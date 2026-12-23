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
 * that saves nothing, every record array saved and put back before each
 * input, and a connection on a socketpair whose far end is read and dropped.
 * Included by one .cpp each: everything here is file-local.
 */
#ifndef MERC_FUZZ_WORLD_H
#define MERC_FUZZ_WORLD_H

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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

inline NoStorage no_storage;
inline std::vector<std::string> saved;
inline std::vector<RecordRegion *> parts;
inline int other_end = -1;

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

    parts = {&game().world.map,    &game().world.chars,          &game().world.char_templates,
             &game().world.items,  &game().world.item_templates, &game().world.effects,
             &game().world.globals};
    for (RecordRegion *r : parts) {
        const char *p = (const char *)r->data_ptr();
        saved.emplace_back(p, p + r->bytes());
    }
}

/* every record array as it was after load_world() */
inline void restore_world(void)
{
    for (size_t n = 0; n < parts.size(); n++) {
        memcpy(parts[n]->data_ptr(), saved[n].data(), parts[n]->bytes());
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
