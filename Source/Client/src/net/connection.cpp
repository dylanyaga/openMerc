/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "core/compat.h"
#include "platform/system.h"
#include "app/app.h"
#include "platform/sound.h"
#include <stdio.h>
#include <fcntl.h>
#include <stdlib.h>
#include <ctype.h>
#include <zlib.h>
#include "platform/platform.h"
#include "platform/socket.h"
#include "app/setup_screen.h"
#include "app/app.h"

#pragma hdrstop
#include "core/common.h"
#include "Common/packet.h"
#include "core/client.h"
#include "gfx/render.h"
#include "app/client_root.h"
//#include "minilzo.h"

#define DEBUG(a)
//printf("%d: %s\n",__cnt++,a); fflush(stdout)
//static int __cnt=0;
#define DEBUG2(a)
//xlog(1,a)

#include "net/server_packets.h"

unsigned int xcrypt(unsigned int val);

int Connection::recv_exact(unsigned char *buf, int len)
{
    int ret, size = 0;

    while (size < len) {
        ret = app().socket->recv(buf + size, len - size);
        if (ret < 1) {
            return size;
        }
        size += ret;
    }

    return size;
}

void Connection::fail(const char *err)
{
    char buf[250];

    app().renderer->deinit();

    client().settings.save();

    if (!client().logout.do_exit) {
        sprintf(buf, "Error: %s (%d)", err, app().socket->last_error());
        app().platform->message("Irregular Exit", buf, 1);
    }

    app().system->exit(0);
}

int Connection::login_packet(unsigned char *buf)
{
    unsigned int tmp, prio;
    unsigned char obuf[16] = {0};
    char xbuf[128];

    if (buf[0] == SV_CHALLENGE) // answer challenges at once
    {
        setup_status("STATUS: Login Part I");

        tmp = get_u32(buf + 1);
        tmp = xcrypt(tmp);

        obuf[0] = CL_CHALLENGE;
        put_u32(obuf + 1, tmp);
        put_u32(obuf + 5, VERSION);
        put_u32(obuf + 9, client().login.race_template);
        app().socket->send(obuf, 16);

        client().net.load_unique();

        obuf[0] = CL_CMD_UNIQUE;
        put_u32(obuf + 1, client().net.unique1);
        put_u32(obuf + 5, client().net.unique2);
        app().socket->send(obuf, 16);

        client().net.capcnt = 0;

        return 0;
    }
    if (buf[0] == SV_NEWPLAYER) // answer newplayer at once
    {
        setup_status("STATUS: Login as New Player OK");
        client().settings.okey.usnr = get_u32(buf + 1);
        client().settings.okey.pass1 = get_u32(buf + 5);
        client().settings.okey.pass2 = get_u32(buf + 9);
        client().net.ser_ver = *(unsigned char *)(buf + 13);
        client().net.ser_ver += (int)(*(unsigned char *)(buf + 14)) << 8;
        client().net.ser_ver += (int)(*(unsigned char *)(buf + 15)) << 16;
        client().settings.save();
        return 1;
    }
    if (buf[0] == SV_LOGIN_OK) {
        client().net.ser_ver = get_u32(buf + 1);
        setup_status("STATUS: Login OK");
        return 1;
    }

    if (buf[0] == SV_EXIT) {
        tmp = get_u32(buf + 1);
        if (tmp < 1 || tmp > 14) { /* logout_reason[] has 15 */
            sprintf(xbuf, "STATUS: Server demands exit:\nunknown reason");
        } else {
            sprintf(xbuf, "STATUS: Server demands exit:\n%s", logout_reason[tmp]);
        }
        setup_status(xbuf);
        return -1;
    }

    if (buf[0] == SV_CAP) {
        tmp = get_u32(buf + 1);
        prio = get_u32(buf + 5);
        client().net.capcnt++;
        sprintf(xbuf, "STATUS: Player limit reached. Your place in queue: %d. Priority: %d. Try: %d", tmp, prio,
                client().net.capcnt);
        setup_status(xbuf);
        return 0;
    }

    if (buf[0] == SV_MOD1) {
        memcpy(client().net.mod, buf + 1, 15);
        return 0;
    }
    if (buf[0] == SV_MOD2) {
        memcpy(client().net.mod + 15, buf + 1, 15);
        return 0;
    }
    if (buf[0] == SV_MOD3) {
        memcpy(client().net.mod + 30, buf + 1, 15);
        return 0;
    }
    if (buf[0] == SV_MOD4) {
        memcpy(client().net.mod + 45, buf + 1, 15);
        return 0;
    }
    if (buf[0] == SV_MOD5) {
        memcpy(client().net.mod + 60, buf + 1, 15);
        return 0;
    }
    if (buf[0] == SV_MOD6) {
        memcpy(client().net.mod + 75, buf + 1, 15);
        return 0;
    }
    if (buf[0] == SV_MOD7) {
        memcpy(client().net.mod + 90, buf + 1, 15);
        return 0;
    }
    if (buf[0] == SV_MOD8) {
        memcpy(client().net.mod + 105, buf + 1, 15);
        setup_motd(client().net.mod);
        return 0;
    }

    return 0;
}

void Connection::connect_thread(void *unused)
{
    unsigned char buf[16] = {0};
    uint32_t haddr;
    int tmp;

    if (client().net.status) {
        return;
    }
    client().net.status = 1;

    if (!client().net.net_ready) {
        setup_status("STATUS: Windows Sockets");
        if (app().socket->init()) {
            setup_status("STATUS: ERROR: Could not init Windows Sockets");
            client().net.status = 0;
        }
        client().net.net_ready = true;
    }

    setup_status("STATUS: Initialising socket");

    if (isdigit(app().server.host[0])) {
        if (app().socket->parse_ip(app().server.host, &haddr)) {
            setup_status("STATUS: ERROR: Illegal IP Address");
            client().net.status = 0;
            return;
        }
    } else {
        setup_status("STATUS: Getting server address");
        if (app().socket->lookup(app().server.host, &haddr)) {
            setup_status("STATUS: ERROR: Server unknown");
            client().net.status = 0;
            return;
        }
    }

    setup_status("STATUS: Connecting to server");
    if (app().socket->connect(haddr, app().server.port)) {
        setup_status("STATUS: ERROR: Could not establish connection");
        client().net.status = 0;
        return;
    }

    if (client().login.passwd[0]) {
        buf[0] = CL_PASSWD;
        memcpy(buf + 1, client().login.passwd, 15);
        setup_status("STATUS: Sending Password");
        if (app().socket->send(buf, 16) < 16) {
            setup_status("STATUS: ERROR: Server closed connection (1).");
            client().net.status = 0;
            return;
        }
    }

    if (client().settings.okey.usnr) {
        buf[0] = CL_LOGIN;
        put_u32(buf + 1, client().settings.okey.usnr);
        put_u32(buf + 5, client().settings.okey.pass1);
        put_u32(buf + 9, client().settings.okey.pass2);
    } else {
        buf[0] = CL_NEWLOGIN;
    }

    setup_status("STATUS: Sending Login Info");
    if (app().socket->send(buf, 16) < 16) {
        setup_status("STATUS: ERROR: Server closed connection (1).");
        client().net.status = 0;
        return;
    }
    setup_status("STATUS: Waiting for reply");

    do {
        if (client().net.recv_exact(buf, 16) < 16) {
            setup_status("STATUS: ERROR: Server closed connection (2).");
            client().net.status = 0;
            return;
        }
        tmp = client().net.login_packet(buf);
        if (tmp == -1) {
            client().net.status = 0;
            app().socket->close();
            return;
        }
    } while (!tmp);

    app().platform->sleep(500);

    app().socket->set_nonblocking();

    client().net.zs.zalloc = Z_NULL;
    client().net.zs.zfree = Z_NULL;
    client().net.zs.opaque = Z_NULL;
    if (inflateInit(&client().net.zs)) {
        setup_status("STATUS: ERROR: Compressor failure.");
        client().net.status = 0;
        return;
    }

    setup_close();

    return;
}

// ---------------------------------

/* 256 characters (and the terminator C++ needs room for); xcrypt() reads secret[0..255] */
static const char secret[257] = {"\
Ifhjf64hH8sa,-#39ddj843tvxcv0434dvsdc40G#34Trefc349534Y5#34trecerr943\
5#erZt#eA534#5erFtw#Trwec,9345mwrxm gerte-534lMIZDN(/dn8sfn8&DBDB/D&s\
8efnsd897)DDzD'D'D''Dofs,t0943-rg-gdfg-gdf.t,e95.34u.5retfrh.wretv.56\
9v4#asf.59m(D)/ND/DDLD;gd+dsa,fw9r,x  OD(98snfsfa"};

unsigned int xcrypt(unsigned int val)
{
    unsigned int res = 0;

    res += (unsigned int)(secret[val & 255]);
    res += (unsigned int)(secret[(val >> 8) & 255]) << 8;
    res += (unsigned int)(secret[(val >> 16) & 255]) << 16;
    res += (unsigned int)(secret[(val >> 24) & 255]) << 24;

    res ^= 0x5a7ce52e;

    return res;
}

void Connection::send(unsigned char *buf)
{
    int len = 0, ret;

    while (len < 16) {
        ret = app().socket->send(buf + len, 16 - len);
        if (ret < 0) {
            if (ret == Socket::error) {
                fail("transmit buffer overflow");
            }
            do_msg();
            continue;
        }
        if (ret != 16) {
            do_msg();
        }
        len += ret;
    }
}

//#define TRANS 1024

#ifdef TRANS
int tmptime = 0, tmpsize = 0;
#endif

int Connection::receive(void)
{
    int ret, tmp;

#ifdef TRANS
    if (tmptime != (tmp = time(NULL))) {
        xlog(2, "tmpsize=%d", tmpsize);
        tmptime = tmp;
        tmpsize = 0;
    }
#endif

    while (1) {
#ifdef TRANS
        ret = app().socket->recv(client().net.tickbuf + client().net.ticksize,
                                 min(TRANS - tmpsize, TSIZE - client().net.ticksize));
#else
        ret = app().socket->recv(client().net.tickbuf + client().net.ticksize, TSIZE - client().net.ticksize);
#endif
        if (ret < 0) {
            if (ret == Socket::error) {
                fail("receive error");
            }
            ret = 0;
        }
#ifdef TRANS
        tmpsize += ret;
#endif
        client().net.ticksize += ret;

        if (client().net.ticksize >= client().net.tickstart + 2) {
            tmp = get_u16(client().net.tickbuf + client().net.tickstart);
            tmp &= 0x7fff;
            if (tmp < 2) {
                fail("transmission corrupt");
            }
            client().net.tickstart += tmp;
            client().net.t_size++;
        } else {
            break;
        }
        do_msg();
    }

    return 0; // no more work
}

int Connection::apply_tick(void)
{
    int len, idx = 0, ret, csize, comp;

    len = get_u16(client().net.tickbuf);
    comp = len & 0x8000;
    len &= 0x7fff;
    if (len > client().net.ticksize) {
        return 0;
    }

    if (comp) {
        client().net.zs.next_in = client().net.tickbuf + 2;
        client().net.zs.avail_in = len - 2;

        client().net.zs.next_out = client().net.inflated;
        client().net.zs.avail_out = 65536;

        ret = inflate(&client().net.zs, Z_SYNC_FLUSH);
        if (ret != Z_OK) {
            xlog(0, "uncompress error %d!", ret);
        }

        if (client().net.zs.avail_in) {
            xlog(0, "uncompress: avail is %d!!\n", client().net.zs.avail_in);
        }

        csize = 65536 - client().net.zs.avail_out;
    } else {
        csize = len - 2;
        if (csize) {
            memcpy(client().net.inflated, client().net.tickbuf + 2, csize);
        }
    }

    client().net.lastn = -1; // reset sv_setmap
    client().world.ctick++;
    if (client().world.ctick > 19) {
        client().world.ctick = 0;
    }

    while (idx < csize) {
        ret = sv_cmd(client().net.inflated + idx);
        if (ret == -1) {
            xlog(1, "Warning: syntax error in server data");
            DEBUG("Warning: syntax error in server data");
            app().system->exit(1);
        }
        idx += ret;
    }

    client().net.ticksize -= len;
    client().net.tickstart -= len;
    client().net.t_size--;
    if (client().net.ticksize) {
        memmove(client().net.tickbuf, client().net.tickbuf + len, client().net.ticksize);
    }

    engine_tick();

    return 1;
}

void Connection::save_unique(void)
{
    app().system->save_unique(client().net.unique1, client().net.unique2);
}

void Connection::load_unique(void)
{
    app().system->load_unique((unsigned int *)&client().net.unique1, (unsigned int *)&client().net.unique2);
}
