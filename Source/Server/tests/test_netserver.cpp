/*
 * The listening socket and the poll() I/O loop (netserver.cpp), with a
 * real TCP client on localhost.
 */
#include "testutil.h"

#include <cstring>
#include <vector>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include "net/netserver.h"
#include "core/server.h"

/* player[] slots need their buffers (init_world allocates them in serve) */
struct Slots {
    Slots()
    {
        for (int n = 1; n < MAXPLAYER; n++) {
            player[n].sock = 0;
            player[n].allocate();
        }
    }
    ~Slots()
    {
        for (int n = 1; n < MAXPLAYER; n++) {
            if (player[n].sock) {
                close(player[n].sock);
                deflateEnd(&player[n].zs);
                player[n].sock = 0;
            }
            free(player[n].tbuf);
            free(player[n].obuf);
            player[n].tbuf = player[n].obuf = nullptr;
        }
    }
};

static int connect_to(int port)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a = {};

    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    REQUIRE(connect(fd, (struct sockaddr *)&a, sizeof(a)) == 0);
    return fd;
}

/* run io() until cond() holds (or give up after ~2 s) */
template <typename F> static bool io_until(Server &net, F cond)
{
    for (int i = 0; i < 200; i++) {
        net.io();
        if (cond()) {
            return true;
        }
        usleep(10000);
    }
    return false;
}

TEST_CASE("netserver: accept, receive, send, and a client hanging up")
{
    OpenWorld w;
    Slots slots;
    Server net;

    REQUIRE(net.listen(0));
    REQUIRE(net.port() > 0);

    int fd = connect_to(net.port());
    REQUIRE(io_until(net, [] { return player[1].connected(); }));
    CHECK(player[1].state == LoginState::connect);
    CHECK(player[1].addr == htonl(INADDR_LOOPBACK));

    /* a 16-byte client command arrives in the connection's input buffer */
    unsigned char cmd[16] = {CL_CMD_CTICK, 1, 2, 3};
    REQUIRE(write(fd, cmd, 16) == 16);
    REQUIRE(io_until(net, [] { return player[1].in_len == 16; }));
    CHECK(memcmp(player[1].inbuf, cmd, 16) == 0);

    /* bytes in the outgoing ring reach the client */
    unsigned char out[5] = {9, 8, 7, 6, 5}, got[5] = {};
    REQUIRE(player[1].send_raw(out, 5) == 0);
    REQUIRE(io_until(net, [] { return player[1].iptr == player[1].optr; }));
    REQUIRE(read(fd, got, 5) == 5);
    CHECK(memcmp(out, got, 5) == 0);

    /* the client hangs up: poll() reports it, recv() sees it, the slot drops */
    close(fd);
    CHECK(io_until(net, [] { return !player[1].connected(); }));
}

TEST_CASE("netserver: several clients get separate slots")
{
    OpenWorld w;
    Slots slots;
    Server net;
    std::vector<int> fds;

    REQUIRE(net.listen(0));
    for (int i = 0; i < 3; i++) {
        fds.push_back(connect_to(net.port()));
    }
    REQUIRE(io_until(net, [] { return player[1].connected() && player[2].connected() && player[3].connected(); }));
    CHECK(player[1].sock != player[2].sock);
    net.close_clients();
    for (int fd : fds) {
        close(fd);
    }
    for (int n = 1; n <= 3; n++) {
        deflateEnd(&player[n].zs);
        player[n].sock = 0; /* close_clients closed the sockets */
    }
}

TEST_CASE("netserver: a port in use is refused")
{
    OpenWorld w;
    Server a, b;

    REQUIRE(a.listen(0));
    CHECK_FALSE(b.listen(a.port()));
}
