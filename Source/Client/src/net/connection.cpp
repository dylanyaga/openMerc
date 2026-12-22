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
#include "Common/envelope.h"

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

bool Connection::send_message(const merc_Envelope &message)
{
    unsigned char buf[ENVELOPE_HEADER + ENVELOPE_MAX];
    int n = (int)envelope_encode(message, CL_PROTO, buf, sizeof(buf));

    return n > 0 && app().socket->send(buf, n) == n;
}

bool Connection::recv_message(merc_Envelope &message)
{
    unsigned char buf[ENVELOPE_HEADER + ENVELOPE_MAX];
    int size;

    if (recv_exact(buf, ENVELOPE_HEADER) < (int)ENVELOPE_HEADER || buf[0] != SV_PROTO) {
        return false;
    }
    size = envelope_frame_size(buf, ENVELOPE_HEADER);
    if (size < 0 || recv_exact(buf + ENVELOPE_HEADER, size - ENVELOPE_HEADER) < size - (int)ENVELOPE_HEADER) {
        return false;
    }
    return envelope_decode(buf + ENVELOPE_HEADER, size - ENVELOPE_HEADER, message);
}

int Connection::login_message(const merc_Envelope &message)
{
    char xbuf[128];

    if (message.which_body == merc_Envelope_challenge_tag) { // answer challenges at once
        setup_status("STATUS: Login Part I");

        strncpy(client().net.mod, message.body.challenge.motd, sizeof(client().net.mod) - 1);
        setup_motd(client().net.mod);

        merc_Envelope answer = merc_Envelope_init_zero;
        answer.which_body = merc_Envelope_challenge_answer_tag;
        answer.body.challenge_answer.answer = xcrypt(message.body.challenge.challenge);
        send_message(answer);

        client().net.capcnt = 0;

        return 0;
    }
    if (message.which_body != merc_Envelope_login_result_tag) {
        return 0;
    }

    const merc_LoginResult &result = message.body.login_result;

    if (result.unique_id && !client().net.unique1 && !client().net.unique2) { // the server gave this machine its ID
        client().net.unique1 = (int)(unsigned int)result.unique_id;
        client().net.unique2 = (int)(unsigned int)(result.unique_id >> 32);
        client().net.save_unique();
    }

    if (sent_value(result.status) == merc_LoginResult_Status_STATUS_NEW_CHARACTER ||
        sent_value(result.status) == merc_LoginResult_Status_STATUS_OK) {
        /* where the server is in its 20-tick cycle (the column of engine.cpp's speedtab); the first tick
           frame moves it on by one before it is used */
        client().world.ctick = result.tick_cycle > 19 ? 19 : (int)(result.tick_cycle + 19) % 20;
        client().world.zones.clear(); /* the server tells every zone again */
    }

    switch (sent_value(result.status)) {
    case merc_LoginResult_Status_STATUS_NEW_CHARACTER: // answer newplayer at once
        setup_status("STATUS: Login as New Player OK");
        client().settings.okey.usnr = result.cn;
        client().settings.okey.pass1 = result.pass1;
        client().settings.okey.pass2 = result.pass2;
        client().net.ser_ver = (int)result.server_version;
        client().settings.save();
        return 1;
    case merc_LoginResult_Status_STATUS_OK:
        client().net.ser_ver = (int)result.server_version;
        setup_status("STATUS: Login OK");
        return 1;
    case merc_LoginResult_Status_STATUS_REFUSED: {
        const unsigned reason = (unsigned)sent_value(result.exit_reason); /* whatever number the message held */

        if (reason < (unsigned)merc_LoginResult_ExitReason_EXIT_CHALLENGE ||
            reason > (unsigned)merc_LoginResult_ExitReason_EXIT_KICKED) { /* logout_reason[] has 15 */
            sprintf(xbuf, "STATUS: Server demands exit:\nunknown reason");
        } else {
            sprintf(xbuf, "STATUS: Server demands exit:\n%s", logout_reason[reason]);
        }
        setup_status(xbuf);
        return -1;
    }
    case merc_LoginResult_Status_STATUS_QUEUED:
        client().net.capcnt++;
        sprintf(xbuf, "STATUS: Player limit reached. Your place in queue: %d. Priority: %d. Try: %d",
                (int)result.queue_place, (int)result.queue_priority, client().net.capcnt);
        setup_status(xbuf);
        return 0;
    default:
        return 0;
    }
}

void Connection::connect_thread(void *unused)
{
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

    client().net.load_unique();

    merc_Envelope hello = merc_Envelope_init_zero;
    hello.which_body = merc_Envelope_hello_tag;
    hello.body.hello.protocol_version = merc_Protocol_PROTOCOL_VERSION;
    hello.body.hello.client_build = VERSION;
    hello.body.hello.new_character = client().settings.okey.usnr == 0;
    hello.body.hello.race = client().login.race_template;
    hello.body.hello.cn = client().settings.okey.usnr;
    hello.body.hello.pass1 = client().settings.okey.pass1;
    hello.body.hello.pass2 = client().settings.okey.pass2;
    snprintf(hello.body.hello.password, sizeof(hello.body.hello.password), "%.15s", client().login.passwd);
    hello.body.hello.unique_id =
            (uint64_t)(unsigned int)client().net.unique1 | (uint64_t)(unsigned int)client().net.unique2 << 32;

    setup_status("STATUS: Sending Login Info");
    if (!client().net.send_message(hello)) {
        setup_status("STATUS: ERROR: Server closed connection (1).");
        client().net.status = 0;
        return;
    }
    setup_status("STATUS: Waiting for reply");

    do {
        merc_Envelope message;

        if (!client().net.recv_message(message)) {
            setup_status("STATUS: ERROR: Server closed connection (2).");
            client().net.status = 0;
            return;
        }
        tmp = client().net.login_message(message);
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

void Connection::send_bytes(const unsigned char *buf, int total)
{
    int len = 0, ret;

    while (len < total) {
        ret = app().socket->send(buf + len, total - len);
        if (ret < 0) {
            if (ret == Socket::error) {
                fail("transmit buffer overflow");
            }
            do_msg();
            continue;
        }
        len += ret;
        if (len < total) {
            do_msg();
        }
    }
}

void Connection::post(const merc_Envelope &message)
{
    unsigned char buf[ENVELOPE_HEADER + ENVELOPE_MAX];
    int n = (int)envelope_encode(message, CL_PROTO, buf, sizeof(buf));

    if (n > 0) {
        send_bytes(buf, n);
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

    if (client().net.ticksize < 2) { /* not even the tick's length is here yet */
        return 0;
    }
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
        client().net.zs.avail_out = MAX_TICK_BYTES;

        ret = inflate(&client().net.zs, Z_SYNC_FLUSH);
        if (ret != Z_OK) {
            xlog(0, "uncompress error %d!", ret);
        }

        if (client().net.zs.avail_in) {
            xlog(0, "uncompress: avail is %d!!\n", client().net.zs.avail_in);
        }

        csize = MAX_TICK_BYTES - client().net.zs.avail_out;
    } else {
        csize = len - 2;
        if (csize) {
            memcpy(client().net.inflated, client().net.tickbuf + 2, csize);
        }
    }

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
