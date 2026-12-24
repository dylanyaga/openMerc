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
 * Networking for Windows (Winsock): the one TCP connection to the server
 * (see platform.h). Moved unchanged from the old Win32 backend
 * (platform_win32.c); net_posix.cpp is the POSIX counterpart.
 */
#include "core/compat.h"
#include <winsock2.h>
#include "platform/socket.h"

namespace {

class Win32Socket final : public Socket {
  public:
    int init(void) override;
    int parse_ip(const char *text, uint32_t *addr) override;
    int lookup(const char *host, uint32_t *addr) override;
    int connect(uint32_t addr, int port) override;
    int send(const void *buf, int len) override;
    int recv(void *buf, int len) override;
    void set_nonblocking(void) override;
    void close(void) override;
    int last_error(void) override;

  private:
    SOCKET sock = INVALID_SOCKET;
    int err = 0;
    int started = 0; /* WSAStartup done */

    int fail(void);
};

/* same split as the original non_critical_socket_error() */
int Win32Socket::fail(void)
{
    err = WSAGetLastError();
    switch (err) {
    case 0:
    case WSAEWOULDBLOCK:
    case WSAEINTR:
    case WSAEINPROGRESS:
        return again;
    default:
        return error;
    }
}

int Win32Socket::init(void)
{
    WSADATA dummy;

    if (started) {
        return 0;
    }
    if (WSAStartup((1 << 8) + 1, &dummy)) {
        return -1;
    }
    started = 1;
    return 0;
}

int Win32Socket::parse_ip(const char *text, uint32_t *addr)
{
    unsigned long a = inet_addr(text);

    if (a == INADDR_NONE) {
        return -1;
    }
    *addr = (uint32_t)a;
    return 0;
}

int Win32Socket::lookup(const char *host, uint32_t *addr)
{
    struct hostent *he = gethostbyname(host);

    if (!he) {
        return -1;
    }
    memcpy(addr, he->h_addr_list[0], 4); /* network byte order */
    return 0;
}

int Win32Socket::connect(uint32_t addr, int port)
{
    struct sockaddr_in sa;

    sock = ::socket(PF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCKET) {
        err = WSAGetLastError();
        return -1;
    }
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port = htons(port);
    sa.sin_addr.s_addr = addr;
    if (::connect(sock, (struct sockaddr *)&sa, sizeof(sa))) {
        err = WSAGetLastError();
        return -1;
    }
    /* a click goes out at once, it does not wait until the last one has arrived */
    const int on = 1;
    setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, (const char *)&on, sizeof(on));
    return 0;
}

int Win32Socket::send(const void *buf, int len)
{
    int ret = ::send(sock, (const char *)buf, len, 0);

    return ret < 0 ? fail() : ret;
}

int Win32Socket::recv(void *buf, int len)
{
    int ret = ::recv(sock, (char *)buf, len, 0);

    return ret < 0 ? fail() : ret;
}

void Win32Socket::set_nonblocking(void)
{
    u_long one = 1;

    ioctlsocket(sock, FIONBIO, &one);
}

void Win32Socket::close(void)
{
    if (sock != INVALID_SOCKET) {
        closesocket(sock);
        sock = INVALID_SOCKET;
    }
}

int Win32Socket::last_error(void)
{
    return err;
}

} // namespace

std::unique_ptr<Socket> make_os_socket(void)
{
    return std::make_unique<Win32Socket>();
}
