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
 * Networking for POSIX systems (see platform/socket.h and net_common.h).
 */
#include "core/compat.h"
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include "platform/net_common.h"

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

namespace {

struct Posix {
    using Handle = int;
    static constexpr Handle none = -1;
    static constexpr int send_flags = MSG_NOSIGNAL; /* a dropped connection is an error return, not SIGPIPE */

    static bool start()
    {
        return true;
    }
    static int last_error()
    {
        return errno;
    }
    static bool later(int err)
    {
        return err == EAGAIN || err == EWOULDBLOCK || err == EINTR || err == EINPROGRESS;
    }
    static bool parse_ip(const char *text, uint32_t *addr)
    {
        struct in_addr a;

        if (inet_pton(AF_INET, text, &a) != 1) {
            return false;
        }
        *addr = (uint32_t)a.s_addr;
        return true;
    }
    static bool lookup(const char *host, uint32_t *addr)
    {
        struct addrinfo hints, *res = NULL;

        memset(&hints, 0, sizeof(hints));
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        if (getaddrinfo(host, NULL, &hints, &res) || !res) {
            return false;
        }
        *addr = (uint32_t)((struct sockaddr_in *)res->ai_addr)->sin_addr.s_addr; /* network byte order */
        freeaddrinfo(res);
        return true;
    }
    static void set_nonblocking(Handle sock)
    {
        fcntl(sock, F_SETFL, fcntl(sock, F_GETFL, 0) | O_NONBLOCK);
    }
    static void close(Handle sock)
    {
        ::close(sock);
    }
};

} // namespace

std::unique_ptr<Socket> make_os_socket(void)
{
    return std::make_unique<BsdSocket<Posix>>();
}
