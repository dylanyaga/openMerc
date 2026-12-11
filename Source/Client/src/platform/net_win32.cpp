/*
 * Networking for Windows (Winsock): the one TCP connection to the server
 * (see platform.h). Moved unchanged from the old Win32 backend
 * (platform_win32.c); net_posix.cpp is the POSIX counterpart.
 */
#include "core/compat.h"
#include <winsock2.h>
#include "platform/platform.h"

static SOCKET net_sock = INVALID_SOCKET;
static int net_err = 0;

/* same split as the original non_critical_socket_error() */
static int net_fail(void)
{
    net_err = WSAGetLastError();
    switch (net_err) {
    case 0:
    case WSAEWOULDBLOCK:
    case WSAEINTR:
    case WSAEINPROGRESS:
        return PLAT_NET_AGAIN;
    default:
        return PLAT_NET_ERROR;
    }
}

int plat_net_init(void)
{
    static int done = 0;
    WSADATA dummy;

    if (done) {
        return 0;
    }
    if (WSAStartup((1 << 8) + 1, &dummy)) {
        return -1;
    }
    done = 1;
    return 0;
}

int plat_net_parse_ip(const char *text, uint32_t *addr)
{
    unsigned long a = inet_addr(text);

    if (a == INADDR_NONE) {
        return -1;
    }
    *addr = (uint32_t)a;
    return 0;
}

int plat_net_lookup(const char *host, uint32_t *addr)
{
    struct hostent *he = gethostbyname(host);

    if (!he) {
        return -1;
    }
    memcpy(addr, he->h_addr_list[0], 4); /* network byte order */
    return 0;
}

int plat_net_connect(uint32_t addr, int port)
{
    struct sockaddr_in sa;

    net_sock = socket(PF_INET, SOCK_STREAM, 0);
    if (net_sock == INVALID_SOCKET) {
        net_err = WSAGetLastError();
        return -1;
    }
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port = htons(port);
    sa.sin_addr.s_addr = addr;
    if (connect(net_sock, (struct sockaddr *)&sa, sizeof(sa))) {
        net_err = WSAGetLastError();
        return -1;
    }
    return 0;
}

int plat_net_send(const void *buf, int len)
{
    int ret = send(net_sock, (const char *)buf, len, 0);

    return ret < 0 ? net_fail() : ret;
}

int plat_net_recv(void *buf, int len)
{
    int ret = recv(net_sock, (char *)buf, len, 0);

    return ret < 0 ? net_fail() : ret;
}

void plat_net_set_nonblocking(void)
{
    u_long one = 1;

    ioctlsocket(net_sock, FIONBIO, &one);
}

void plat_net_close(void)
{
    if (net_sock != INVALID_SOCKET) {
        closesocket(net_sock);
        net_sock = INVALID_SOCKET;
    }
}

int plat_net_last_error(void)
{
    return net_err;
}
