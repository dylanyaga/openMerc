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
 * The one TCP connection to the server. The OS versions are PosixSocket
 * (net_posix.cpp) and Win32Socket (net_win32.cpp), made by make_os_socket();
 * the program's entry installs one as app().socket. The screen replay, the
 * fuzzer and the unit tests install their own.
 */
#ifndef OPENMERC_SOCKET_H
#define OPENMERC_SOCKET_H

#include <stdint.h>
#include <memory>

class Socket {
  public:
    static constexpr int again = -1; /* would block / interrupted: try again later */
    static constexpr int error = -2; /* the connection is broken */

    virtual ~Socket() = default;

    virtual int init(void) = 0;                                 /* 0 = ok */
    virtual int parse_ip(const char *text, uint32_t *addr) = 0; /* dotted IP; 0 = ok */
    virtual int lookup(const char *host, uint32_t *addr) = 0;   /* DNS; 0 = ok */
    virtual int connect(uint32_t addr, int port) = 0;           /* addr in network order; 0 = ok */
    virtual int send(const void *buf, int len) = 0;             /* bytes sent, or again/error */
    virtual int recv(void *buf, int len) = 0;                   /* bytes received (0 = closed), or again/error */
    virtual void set_nonblocking(void) = 0;
    virtual void close(void) = 0;
    virtual int last_error(void) = 0; /* OS error code, for messages */
};

/* this OS's socket (net_posix.cpp or net_win32.cpp) */
std::unique_ptr<Socket> make_os_socket(void);

#endif
