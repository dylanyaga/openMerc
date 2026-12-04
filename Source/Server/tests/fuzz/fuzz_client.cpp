/*
 * libFuzzer target: the client command packets (CL_*), the server's main
 * untrusted input (tests/README.md, "Fuzzing"; make fuzz).
 *
 * Once: the test world (.obj/testworld/world.db, or MERC_FUZZ_WORLD) is
 * loaded into memory, the subsystems serve sets up are set up, Litan
 * stands on the map, logged in on a socketpair connection, and every
 * record array is saved. Per input: the arrays are put back; the first
 * byte picks what Litan is (a plain player, a god, a builder, staff, shut
 * up, dead); the rest is cut into 16-byte packets, each run by the
 * command parser as the tick does, followed by Litan's own part of a tick
 * twice (act, recompute, regenerate); one whole world tick at the end. What the server sends is read off the other end and
 * dropped. Nothing is saved (a storage that does nothing).
 */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include <string>
#include <vector>

#include "core/server.h"
#include "app/app.h"
#include "storage/storage.h"
#include "storage/db/db.h"
#include "storage/db/world_db.h"

namespace {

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
    void close() override
    {}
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

NoStorage no_storage;
std::vector<std::string> saved;
std::vector<RecordRegion *> parts;
int other_end = -1;
const int litan = 1344, slot = MAXPLAYER - 1;

void stand(int cn, int x, int y)
{
    for (int r = 0; r < 30; r++) {
        for (int yy = y - r; yy <= y + r; yy++) {
            for (int xx = x - r; xx <= x + r; xx++) {
                Tile t = Tile::at(xx, yy);
                if (!t->ch && !t->to_ch && !t->it && !(t->flags & (MF_MOVEBLOCK | MF_TAVERN | MF_DEATHTRAP))) {
                    Character c(cn);
                    c->used = USE_ACTIVE;
                    c->x = c->tox = xx;
                    c->y = c->toy = yy;
                    t->ch = cn;
                    return;
                }
            }
        }
    }
    fprintf(stderr, "fuzz_client: no free tile\n");
    abort();
}

void drain(void)
{
    char buf[65536];
    while (read(other_end, buf, sizeof(buf)) > 0) {
    }
}

} // namespace

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
    const char *world_file = getenv("MERC_FUZZ_WORLD");
    std::string path = world_file ? world_file : MERC_SOURCE_DIR "/.obj/testworld/world.db";
    std::string msg;
    Db db;

    app().log.open("/dev/null", false);
    storage_override(&no_storage);
    if (!game().world.create() || !db.open(path.c_str(), true)) {
        fprintf(stderr, "fuzz_client: can't open %s\n", path.c_str());
        abort();
    }
    WorldTables tables = world_tables();
    if (!world_db_load(db, tables, msg)) {
        fprintf(stderr, "fuzz_client: %s\n", msg.c_str());
        abort();
    }
    srandom(1);
    game().clock.set_mode(Clock::Mode::simulated);
    game().visibility.init();
    game().riddles.init();
    game().pathfinder.init();
    game().item_pool.init();

    int sv[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) != 0) {
        abort();
    }
    fcntl(sv[0], F_SETFL, O_NONBLOCK);
    fcntl(sv[1], F_SETFL, O_NONBLOCK);
    other_end = sv[1];
    Connection &c = game().net.connection(slot);
    if (!c.tbuf) {
        c.allocate();
    }
    if (!c.open(sv[0], 0x0100007f)) {
        abort();
    }
    c.state = LoginState::normal;
    c.usnr = litan;
    stand(litan, 512, 512);
    Character(litan)->player = slot;

    parts = {&game().world.map,    &game().world.chars,          &game().world.char_templates,
             &game().world.items,  &game().world.item_templates, &game().world.effects,
             &game().world.globals};
    for (RecordRegion *r : parts) {
        const char *p = (const char *)r->data_ptr();
        saved.emplace_back(p, p + r->bytes());
    }
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const unsigned char *data, size_t size)
{
    if (size < 1) {
        return 0;
    }
    for (size_t n = 0; n < parts.size(); n++) {
        memcpy(parts[n]->data_ptr(), saved[n].data(), parts[n]->bytes());
    }
    Connection &c = game().net.connection(slot);
    c.state = LoginState::normal;
    c.usnr = litan;
    c.in_len = 0;
    c.tptr = c.iptr = c.optr = 0;
    c.lasttick = c.lasttick2 = globals()->ticker;
    Character me(litan);

    static const unsigned long long kinds[] = {
            0, CF_GOD | CF_IMMORTAL, CF_BUILDMODE | CF_GOD, CF_STAFF | CF_IMP, CF_SHUTUP, 0,
    };
    int kind = data[0] % 6;
    me->flags |= kinds[kind];
    if (kind == 5) {
        me->a_hp = 0; /* about to die */
    }
    data++;
    size--;

    /* each packet as the tick reads it, then Litan's own part of a tick
       (act, recompute, regenerate) twice; one whole world tick at the end */
    while (size > 0 && c.sock) {
        size_t n = size < 16 ? size : 16;
        memset(c.inbuf, 0, 16);
        memcpy(c.inbuf, data, n);
        c.in_len = 16;
        data += n;
        size -= n;
        c.lasttick = c.lasttick2 = globals()->ticker;
        game().client_commands.run(c);
        c.in_len = 0;
        for (int t = 0; t < 2 && me->used == USE_ACTIVE; t++) {
            me.act();
            if (me->flags & CF_UPDATE) {
                me.recompute();
            }
            me.regenerate();
            globals()->ticker++;
        }
        drain();
    }
    if (c.sock) {
        c.lasttick = c.lasttick2 = globals()->ticker;
        game().step();
        drain();
    }
    if (!c.sock) {
        /* closed by the server: open it again for the next input */
        int sv[2];
        if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) != 0) {
            abort();
        }
        fcntl(sv[0], F_SETFL, O_NONBLOCK);
        fcntl(sv[1], F_SETFL, O_NONBLOCK);
        close(other_end);
        other_end = sv[1];
        if (!c.open(sv[0], 0x0100007f)) {
            abort();
        }
    }
    return 0;
}
