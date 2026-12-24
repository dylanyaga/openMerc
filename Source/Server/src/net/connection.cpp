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
 * Client connections (connection.h): the bodies of the old new_player()
 * slot set-up (Connection::open; accepting is Server::accept_new), xsend(), csend(), send_player(), rec_player() and the per-player
 * part of compress_ticks(), now methods of Connection.
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>

#include "core/server.h"
#include "net/connection.h"
#include "Common/envelope.h"
#include "app/game_log.h"

void Connection::allocate(void)
{
    tbuf = (unsigned char *)malloc(TBUFSIZE);
    obuf = (unsigned char *)malloc(OBUFSIZE);
}

bool Connection::open(int fd, unsigned int address)
{
    int m;

    zs.zalloc = Z_NULL;
    zs.zfree = Z_NULL;
    zs.opaque = Z_NULL;
    if (deflateInit(&zs, 6)) {
        close(fd);
        return false;
    }

    sock = fd;
    addr = address;

    inbuf[0] = 0;
    in_len = 0;
    iptr = 0;
    optr = 0;
    tptr = 0;
    challenge = 0;
    describe_from = describe_count = 0;
    usnr = 0;
    pass1 = 0;
    pass2 = 0;
    state = LoginState::connect;
    lasttick = server->events().now();
    lasttick2 = server->events().now();
    prio = 0;
    ticker_started = 0;
    zones_sent = false;
    wind_sent = false;
    sky_sent = -1;
    zones_version = 0;
    quests_shown.clear();
    quest_npc = 0;

    memset(&cpl, 0, sizeof(struct cplayer));
    memset(cmap, 0, sizeof(struct cmap) * TILEX * TILEY);
    memset(smap, 0, sizeof(smap)); /* and nothing of the player the slot had before */
    memset(xmap, 0, sizeof(xmap));
    memset(visi, 0, sizeof(visi));
    vx = vy = 0;
    seen_by = -1;
    wide = {};
    memset(passwd, 0, sizeof(passwd));

    for (m = 0; m < TILEX * TILEY; m++) {
        cmap[m].ba_sprite = SPR_EMPTY;
        smap[m].ba_sprite = SPR_EMPTY;
    }
    return true;
}

void Connection::drop(const char *why)
{
    server->events().dropping(*this, why);
    close(sock);
    sock = 0;
    ltick = 0;
    rtick = 0;
    deflateEnd(&zs);
}

void Connection::queue(const unsigned char *buf, int len)
{
    if (tptr + len >= TBUFSIZE) {
        drop("#INTERNAL ERROR# ticksize too large, terminated");
        return;
    }

    memcpy(tbuf + tptr, buf, len);
    tptr += len;

    /* a message is counted under its tag (the first field's number), anything else under its first byte */
    unsigned char type = buf[0];
    if (type == SV_PROTO && len > (int)ENVELOPE_HEADER) {
        const unsigned char *key = buf + ENVELOPE_HEADER; /* number * 8 + wire type, in groups of seven bits */

        type = (unsigned char)((key[0] & 0x7f) >> 3 | (key[0] & 0x80 ? key[1] << 4 : 0));
    }
    server->events().queued(type, len);
}

int Connection::send_raw(const unsigned char *buf, int len)
{
    int tmp;

    while (len) {
        tmp = iptr + 1;
        if (tmp == OBUFSIZE) {
            tmp = 0;
        }

        if (tmp == optr) {
            drop("Connection to too slow, terminated");
            return -1;
        }

        obuf[iptr] = *buf++;
        iptr = tmp;
        len--;
    }
    return 0;
}

void Connection::end_tick(unsigned char *scratch, int scratchsize)
{
    unsigned char head[2];
    int ilen, olen, csize, ret;

    if (usnr >= MAXCHARS) {
        usnr = 0;
    }

    ilen = tptr;
    olen = tptr + 2;

    if (olen > 16) {
        zs.next_in = tbuf;
        zs.avail_in = ilen;

        zs.next_out = scratch;
        zs.avail_out = scratchsize;

        ret = deflate(&zs, Z_SYNC_FLUSH);
        if (ret != Z_OK || zs.avail_in) { /* the client could not read on after a tick with a piece missing */
            drop("#INTERNAL ERROR# a tick could not be compressed, terminated");
            return;
        }

        csize = scratchsize - zs.avail_out;

        olen = (csize + 2) | 0x8000; /* bit 15: compressed */
        put_u16(head, olen);
        olen = csize + 2;
        send_raw(head, 2);
        send_raw(scratch, csize);
    } else {
        put_u16(head, olen);
        send_raw(head, 2);
        if (ilen) {
            send_raw(tbuf, ilen);
        }
    }

    server->events().framed(*this, olen, ilen);
    tptr = 0;
}

int Connection::pending(unsigned char **data) const
{
    *data = obuf + optr;
    if (iptr < optr) {
        return OBUFSIZE - optr;
    }
    return iptr - optr;
}

void Connection::sent(int len)
{
    optr += len;
    if (optr == OBUFSIZE) {
        optr = 0;
    }
}

void Connection::flush(void)
{
    unsigned char *ptr;
    int ret, len;
    char why[128];

    len = pending(&ptr);
    ret = send(sock, ptr, len, 0);
    if (ret == -1) // send failure
    {
        snprintf(why, sizeof(why), "Connection closed (send, %s)", strerror(errno));
        drop(why);
        return;
    }
    server->events().sent(ret);
    sent(ret);
}

void Connection::receive(void)
{
    int len;
    char why[128];

    len = recv(sock, (char *)inbuf + in_len, INBUFSIZE - in_len, 0);

    if (len == 0) { // the other side closed (recv sets no errno then)
        drop("Connection closed (recv, closed by the client)");
        return;
    }
    if (len < 0) { // receive failure, unless there is just nothing to read
        if (errno != EWOULDBLOCK) {
            snprintf(why, sizeof(why), "Connection closed (recv, %s)", strerror(errno));
            drop(why);
        }
        return;
    }
    in_len += len;
    server->events().received(len);
}
