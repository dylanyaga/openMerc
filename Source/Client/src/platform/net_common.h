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
 * What the two OS sockets have in common (net_posix.cpp, net_win32.cpp): both are the BSD socket calls. What differs is
 * the type Os: the handle and its "none", the last error and which errors only mean "later", starting the library,
 * reading an address, and closing. Included after the OS's own socket headers.
 */
#ifndef OPENMERC_NET_COMMON_H
#define OPENMERC_NET_COMMON_H

#include <string.h>
#include "platform/socket.h"

template <class Os> class BsdSocket final : public Socket {
  public:
    int init(void) override
    {
        return Os::start() ? 0 : -1;
    }
    int parse_ip(const char *text, uint32_t *addr) override
    {
        return Os::parse_ip(text, addr) ? 0 : -1;
    }
    int lookup(const char *host, uint32_t *addr) override
    {
        return Os::lookup(host, addr) ? 0 : -1;
    }
    int connect(uint32_t addr, int port) override
    {
        struct sockaddr_in sa;

        sock = ::socket(PF_INET, SOCK_STREAM, 0);
        if (sock == Os::none) {
            err = Os::last_error();
            return -1;
        }
        memset(&sa, 0, sizeof(sa));
        sa.sin_family = AF_INET;
        sa.sin_port = htons((uint16_t)port);
        sa.sin_addr.s_addr = addr;
        if (::connect(sock, (struct sockaddr *)&sa, sizeof(sa))) {
            err = Os::last_error();
            return -1;
        }
        /* a click goes out at once, it does not wait until the last one has arrived */
        const int on = 1;
        setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, (const char *)&on, sizeof(on));
        return 0;
    }
    int send(const void *buf, int len) override
    {
        return done((int)::send(sock, (const char *)buf, len, Os::send_flags));
    }
    int recv(void *buf, int len) override
    {
        return done((int)::recv(sock, (char *)buf, len, 0));
    }
    void set_nonblocking(void) override
    {
        Os::set_nonblocking(sock);
    }
    void close(void) override
    {
        if (sock != Os::none) {
            Os::close(sock);
            sock = Os::none;
        }
    }
    int last_error(void) override
    {
        return err;
    }

  private:
    typename Os::Handle sock = Os::none;
    int err = 0;

    /* the bytes, or whether to try again later (same split as the original non_critical_socket_error()) */
    int done(int bytes)
    {
        if (bytes >= 0) {
            return bytes;
        }
        err = Os::last_error();
        return !err || Os::later(err) ? again : error;
    }
};

#endif
