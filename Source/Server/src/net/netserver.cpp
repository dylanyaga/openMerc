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
 * The listening socket and the socket I/O loop (netserver.h).
 */
#include <vector>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/ioctl.h>
#include <sys/socket.h>

#include "core/server.h"
#include "net/connection.h"
#include "net/netserver.h"
#include "app/game_log.h"

static NetEvents quiet;

Server::Server(NetEvents *events) : events_(events ? events : &quiet)
{
    /* calloc: zero pages that stay untouched until used, as the old global array's did */
    conns_ = (Connection *)calloc(MAXPLAYER, sizeof(Connection));
    if (!conns_) {
        abort();
    }
    for (int n = 0; n < MAXPLAYER; n++) {
        conns_[n].slot_nr = n;
        conns_[n].server = this;
    }
}

Server::~Server()
{
    close_listener();
    for (int n = 0; n < MAXPLAYER; n++) {
        free(conns_[n].tbuf);
        free(conns_[n].obuf);
    }
    free(conns_);
}

void Server::close_listener(void)
{
    if (sock >= 0) {
        close(sock);
        sock = -1;
    }
}

bool Server::listen(int port)
{
    int one = 1;
    struct sockaddr_in addr;

    sock = socket(PF_INET, SOCK_STREAM, 0);
    if (sock == -1) {
        xlog("socket() failed.\n");
        return false;
    }

    ioctl(sock, FIONBIO, (u_long *)&one); // non-blocking mode
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, (const char *)&one, sizeof(int));

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = 0;

    if (bind(sock, (struct sockaddr *)&addr, sizeof(addr))) {
        xlog("bind() to port %d failed: %s", port, strerror(errno));
        return false;
    }

    if (::listen(sock, 5)) {
        xlog("listen() failed.\n");
        return false;
    }
    xlog("Listening on port %d", port);
    return true;
}

int Server::port(void) const
{
    struct sockaddr_in addr;
    socklen_t len = sizeof(addr);

    if (sock < 0 || getsockname(sock, (struct sockaddr *)&addr, &len)) {
        return 0;
    }
    return ntohs(addr.sin_port);
}

void Server::accept_new(void)
{
    int n, nsock, one = 1, onek = 65536;
    socklen_t len = sizeof(struct sockaddr_in);
    struct sockaddr_in addr;

    nsock = accept(sock, (struct sockaddr *)&addr, &len);
    if (nsock == -1) {
        xlog("new_player (server.c): accept() failed");
        return;
    }
    ioctl(nsock, FIONBIO, (u_long *)&one); // non-blocking mode

    /* a tick goes out when it is made, not when the client has confirmed the one before */
    setsockopt(nsock, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof(int));
    setsockopt(nsock, SOL_SOCKET, SO_SNDBUF, (const char *)&onek, sizeof(int));
    setsockopt(nsock, SOL_SOCKET, SO_RCVBUF, (const char *)&onek, sizeof(int));
    setsockopt(nsock, SOL_SOCKET, SO_KEEPALIVE, (const char *)&one, sizeof(int));

    for (n = 1; n < MAXPLAYER; n++) {
        if (!conns_[n].sock) {
            break;
        }
    }
    if (n == MAXPLAYER) {
        close(nsock);
        xlog("new_player (server.c): MAXPLAYER reached");
        return;
    }

    if (!conns_[n].open(nsock, addr.sin_addr.s_addr)) {
        xlog("new_player (server.c): could not init compressor");
        return;
    }

    events_->connected(conns_[n]);
}

void Server::io(int max_rounds)
{
    int round, n;
    unsigned long long prof;

    for (round = 0; round < max_rounds; round++) {
        prof = events_->timer_start();

        /* what to watch: the listening socket, every connection that has
		   room for input, and every one with output waiting */
        fds.clear();
        slot.clear();
        fds.push_back({sock, POLLIN, 0});
        slot.push_back(0);
        for (n = 1; n < MAXPLAYER; n++) {
            short events = 0;

            if (!conns_[n].sock) {
                continue;
            }
            if (conns_[n].in_len < INBUFSIZE) {
                events |= POLLIN;
            }
            if (conns_[n].iptr != conns_[n].optr) {
                events |= POLLOUT;
            }
            if (events) {
                fds.push_back({conns_[n].sock, events, 0});
                slot.push_back(n);
            }
        }

        events_->timer_stop(NetEvents::TASK_IO, prof);

        prof = events_->timer_start();
        n = poll(fds.data(), fds.size(), 0);
        events_->timer_stop(NetEvents::TASK_POLL, prof);

        if (n < 1) {
            break;
        }

        prof = events_->timer_start();

        if (fds[0].revents & POLLIN) {
            accept_new();
        }

        for (size_t i = 1; i < fds.size(); i++) {
            Connection &c = conns_[slot[i]];
            short ev = fds[i].revents;

            /* like select(): an error or hang-up counts as ready, so the
			   recv()/send() that follows reports it and the connection drops */
            if (!c.connected() || c.sock != fds[i].fd) {
                continue;
            }
            if ((fds[i].events & POLLIN) && (ev & (POLLIN | POLLHUP | POLLERR))) {
                c.receive();
            }
            if (c.connected() && (fds[i].events & POLLOUT) && (ev & (POLLOUT | POLLHUP | POLLERR))) {
                c.flush();
            }
        }
        events_->timer_stop(NetEvents::TASK_IO, prof);
    }
}

void Server::close_clients(void)
{
    int n;

    for (n = 1; n < MAXPLAYER; n++) {
        if (conns_[n].sock) {
            close(conns_[n].sock);
        }
    }
}
