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
 * Networking for Windows (Winsock; see platform/socket.h and net_common.h).
 */
#include "core/compat.h"
#include <winsock2.h>
#include "platform/net_common.h"

namespace {

struct Winsock {
    using Handle = SOCKET;
    static constexpr Handle none = INVALID_SOCKET;
    static constexpr int send_flags = 0;

    static bool start()
    {
        static bool started = false;
        WSADATA dummy;

        started = started || !WSAStartup((1 << 8) + 1, &dummy);
        return started;
    }
    static int last_error()
    {
        return WSAGetLastError();
    }
    static bool later(int err)
    {
        return err == WSAEWOULDBLOCK || err == WSAEINTR || err == WSAEINPROGRESS;
    }
    static bool parse_ip(const char *text, uint32_t *addr)
    {
        const unsigned long a = inet_addr(text);

        *addr = (uint32_t)a;
        return a != INADDR_NONE;
    }
    static bool lookup(const char *host, uint32_t *addr)
    {
        struct hostent *he = gethostbyname(host);

        if (he) {
            memcpy(addr, he->h_addr_list[0], 4); /* network byte order */
        }
        return he != nullptr;
    }
    static void set_nonblocking(Handle sock)
    {
        u_long one = 1;

        ioctlsocket(sock, FIONBIO, &one);
    }
    static void close(Handle sock)
    {
        closesocket(sock);
    }
};

} // namespace

std::unique_ptr<Socket> make_os_socket(void)
{
    return std::make_unique<BsdSocket<Winsock>>();
}
