/*
 * Client connections (connection.cpp): set-up, the frame format, the
 * outgoing ring, dropping. A connection on /dev/null stands in for a
 * socket, as in the simulation.
 */
#include "testutil.h"

#include <cstring>
#include <fcntl.h>
#include <unistd.h>

#include "core/server.h"
#include "app/game.h"

/* a connected player[] slot on /dev/null; freed afterwards */
struct TestConnection {
    int n;

    explicit TestConnection(int slot = 7) : n(slot)
    {
        game().net.connection(n).allocate();
        REQUIRE(game().net.connection(n).open(open("/dev/null", O_RDWR), 0x0100007f));
    }
    ~TestConnection()
    {
        if (game().net.connection(n).connected()) {
            close(game().net.connection(n).sock);
            deflateEnd(&game().net.connection(n).zs);
            game().net.connection(n).sock = 0;
        }
        free(game().net.connection(n).tbuf);
        free(game().net.connection(n).obuf);
        game().net.connection(n).tbuf = game().net.connection(n).obuf = nullptr;
    }
    Connection &operator*()
    {
        return game().net.connection(n);
    }
    Connection *operator->()
    {
        return &game().net.connection(n);
    }
};

/* everything waiting in the ring, taken out */
static std::string take_all(Connection &c)
{
    std::string out;
    unsigned char *data;

    while (c.iptr != c.optr) {
        int len = c.pending(&data);

        out.append((const char *)data, len);
        c.sent(len);
    }
    return out;
}

TEST_CASE("connection: open resets the slot")
{
    OpenWorld w;
    TestConnection c;

    CHECK(c->connected());
    CHECK(c->nr() == 7);
    CHECK(c->state == LoginState::connect);
    CHECK(c->addr == 0x0100007fu);
    CHECK(c->in_len == 0);
    CHECK(c->iptr == c->optr);
    CHECK(v(c->cmap[0].ba_sprite) == SPR_EMPTY);
    CHECK(v(c->smap[TILEX * TILEY - 1].ba_sprite) == SPR_EMPTY);
    CHECK(c->lasttick == (unsigned)v(world.globals->ticker));
}

TEST_CASE("connection: a small tick is one plain frame")
{
    OpenWorld w;
    TestConnection c;
    unsigned char pkt[5] = {SV_TICK, 1, 2, 3, 4};
    static unsigned char scratch[OBUFSIZE];

    c->queue(pkt, 5);
    CHECK(c->tptr == 5);
    c->end_tick(scratch, OBUFSIZE);
    CHECK(c->tptr == 0);

    std::string f = take_all(*c);
    REQUIRE(f.size() == 7);
    CHECK(get_u16(f.data()) == 7); /* length incl. itself, bit 15 clear */
    CHECK(f.compare(2, 5, std::string((const char *)pkt, 5)) == 0);

    c->end_tick(scratch, OBUFSIZE); /* an empty tick: just the length */
    CHECK(take_all(*c) == std::string("\x02\x00", 2));
}

TEST_CASE("connection: a larger tick is compressed")
{
    OpenWorld w;
    TestConnection c;
    unsigned char pkt[16];
    static unsigned char scratch[OBUFSIZE];
    std::string sent_raw;

    for (int i = 0; i < 20; i++) {
        memset(pkt, 0, sizeof(pkt));
        pkt[0] = SV_LOG;
        put_u32(pkt + 1, i);
        c->queue(pkt, 16);
        sent_raw.append((const char *)pkt, 16);
    }
    c->end_tick(scratch, OBUFSIZE);

    std::string f = take_all(*c);
    REQUIRE(f.size() > 2);
    unsigned int head = get_u16(f.data());
    CHECK((head & 0x8000) != 0); /* compressed */
    CHECK((head & 0x7fff) == f.size());

    z_stream in = {};
    unsigned char out[1024];
    REQUIRE(inflateInit(&in) == Z_OK);
    in.next_in = (unsigned char *)f.data() + 2;
    in.avail_in = f.size() - 2;
    in.next_out = out;
    in.avail_out = sizeof(out);
    CHECK(inflate(&in, Z_SYNC_FLUSH) == Z_OK);
    CHECK(sizeof(out) - in.avail_out == sent_raw.size());
    CHECK(memcmp(out, sent_raw.data(), sent_raw.size()) == 0);
    inflateEnd(&in);
}

TEST_CASE("connection: the outgoing ring wraps around")
{
    OpenWorld w;
    TestConnection c;
    unsigned char *data;
    unsigned char bytes[10] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};

    c->iptr = c->optr = OBUFSIZE - 4;
    REQUIRE(c->send_raw(bytes, 10) == 0);
    CHECK(c->iptr == 6);
    CHECK(c->pending(&data) == 4); /* up to the end first */
    CHECK(data[0] == 0);
    c->sent(4);
    CHECK(c->optr == 0);
    CHECK(c->pending(&data) == 6);
    CHECK(data[0] == 4);
    c->sent(6);
    CHECK(c->iptr == c->optr);
}

TEST_CASE("connection: a full ring drops the connection")
{
    OpenWorld w;
    TestConnection c;
    unsigned char b = 0;

    c->iptr = 10;
    c->optr = 11; /* one byte left: the ring is full */
    CHECK(c->send_raw(&b, 1) == -1);
    CHECK_FALSE(c->connected());
    CHECK(c->ltick == 0);
}

TEST_CASE("connection: the old entry points check the slot")
{
    OpenWorld w;
    TestConnection c;
    unsigned char pkt[3] = {SV_TICK, 0, 0};

    xsend(0, pkt, 3); /* slot 0 is never used */
    xsend(MAXPLAYER, pkt, 3);
    xsend(c.n, pkt, 3);
    CHECK(c->tptr == 3);
    CHECK(csend(MAXPLAYER, pkt, 3) == -1);
    CHECK(csend(c.n + 1, pkt, 3) == -1); /* not connected */
    CHECK(csend(c.n, pkt, 3) == 0);
    CHECK(c->iptr == 3);
}
