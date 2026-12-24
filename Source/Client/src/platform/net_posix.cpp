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
 * Networking for POSIX systems (BSD sockets): the one TCP connection to the
 * server (see platform.h). Same behaviour as the Winsock code in
 * net_win32.cpp.
 */
#include "core/compat.h"
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include "platform/socket.h"

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

namespace {

class PosixSocket final : public Socket {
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
    int sock = -1;
    int err = 0;

    int fail(void);
};

/* same split as the original non_critical_socket_error() */
int PosixSocket::fail(void)
{
    err = errno;
    switch (err) {
    case 0:
    case EAGAIN:
#if EWOULDBLOCK != EAGAIN
    case EWOULDBLOCK:
#endif
    case EINTR:
    case EINPROGRESS:
        return again;
    default:
        return error;
    }
}

int PosixSocket::init(void)
{
    return 0;
}

int PosixSocket::parse_ip(const char *text, uint32_t *addr)
{
    struct in_addr a;

    if (inet_pton(AF_INET, text, &a) != 1) {
        return -1;
    }
    *addr = (uint32_t)a.s_addr;
    return 0;
}

int PosixSocket::lookup(const char *host, uint32_t *addr)
{
    struct addrinfo hints, *res = NULL;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host, NULL, &hints, &res) || !res) {
        return -1;
    }
    *addr = (uint32_t)((struct sockaddr_in *)res->ai_addr)->sin_addr.s_addr; /* network byte order */
    freeaddrinfo(res);
    return 0;
}

int PosixSocket::connect(uint32_t addr, int port)
{
    struct sockaddr_in sa;

    sock = ::socket(PF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        err = errno;
        return -1;
    }
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port = htons(port);
    sa.sin_addr.s_addr = addr;
    if (::connect(sock, (struct sockaddr *)&sa, sizeof(sa))) {
        err = errno;
        return -1;
    }
    /* a click goes out at once, it does not wait until the last one has arrived */
    const int on = 1;
    setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, &on, sizeof(on));
    return 0;
}

int PosixSocket::send(const void *buf, int len)
{
    /* MSG_NOSIGNAL: a dropped connection is an error return, not SIGPIPE */
    int ret = (int)::send(sock, buf, len, MSG_NOSIGNAL);

    return ret < 0 ? fail() : ret;
}

int PosixSocket::recv(void *buf, int len)
{
    int ret = (int)::recv(sock, buf, len, 0);

    return ret < 0 ? fail() : ret;
}

void PosixSocket::set_nonblocking(void)
{
    int fl = fcntl(sock, F_GETFL, 0);

    fcntl(sock, F_SETFL, fl | O_NONBLOCK);
}

void PosixSocket::close(void)
{
    if (sock >= 0) {
        ::close(sock);
        sock = -1;
    }
}

int PosixSocket::last_error(void)
{
    return err;
}

} // namespace

std::unique_ptr<Socket> make_os_socket(void)
{
    return std::make_unique<PosixSocket>();
}
