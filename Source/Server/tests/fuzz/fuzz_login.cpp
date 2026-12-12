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
 * libFuzzer target: a connection from its first packet, before anyone has
 * logged in (tests/README.md, "Fuzzing"; make fuzz FUZZ_TARGET=login). Anyone
 * who can reach the port can send these.
 *
 * Once: the test world is loaded (fuzz_world.h). Per input: the records are
 * put back and a fresh connection opened (state connect). The first byte
 * sets up the server: bit 0 the player cap on (with room for nobody), bit 1
 * the connection's address banned. The rest is cut into 16-byte packets;
 * each runs through the command parser, then the login state machine
 * (LoginFlow::step) and the clock moves one tick; one whole world tick at
 * the end.
 *
 * Two answers can't be guessed, so the harness supplies them where the
 * input says 0: a CL_CHALLENGE whose answer is 0 gets xcrypt() of the
 * challenge, and a CL_LOGIN whose pass1 and pass2 are both 0 gets that
 * character's own (any character number: players, NPCs, empty slots). Any
 * other value goes through as sent, so the refusals are fuzzed too.
 *
 * With bit 2 of the first byte the rest is framed messages instead
 * (Common/envelope.h): each piece is a length byte (1..64) and that many
 * bytes, read as an Envelope when it is one (the same two answers are
 * filled in) and else sent as a frame of garbage; they go through
 * read_input like the tick's reads.
 */
#include "fuzz_world.h"

#include "Common/envelope.h"
#include "game/session/login_flow.h"

namespace {

const int slot = MAXPLAYER - 1;
const unsigned int home = 0x0100007f; /* 127.0.0.1 in network order */

} // namespace

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
    fuzz::load_world();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const unsigned char *data, size_t size)
{
    if (size < 1) {
        return 0;
    }
    fuzz::restore_world();
    game().bans.clear();
    unsigned char setup = data[0];
    if (setup & 1) {
        globals()->flags |= GF_CAP;
        globals()->cap = 0;
    }
    if (setup & 2) {
        game().bans.add("fuzz", "fuzz", home);
    }
    data++;
    size--;

    Connection &c = fuzz::open_connection(slot, home);
    memset(c.passwd, 0, sizeof(c.passwd));
    while ((setup & 4) && size > 1 && c.sock) {
        size_t n = 1 + data[0] % 64;
        unsigned char frame[ENVELOPE_HEADER + ENVELOPE_MAX];
        size_t len = 0;
        merc_Envelope e;

        data++;
        size--;
        if (n > size) {
            n = size;
        }
        if (envelope_decode(data, n, e)) {
            if (e.which_body == merc_Envelope_challenge_answer_tag && e.body.challenge_answer.answer == 0) {
                e.body.challenge_answer.answer = xcrypt(c.challenge);
            }
            if (e.which_body == merc_Envelope_hello_tag && e.body.hello.pass1 == 0 && e.body.hello.pass2 == 0 &&
                e.body.hello.cn > 0 && e.body.hello.cn < MAXCHARS) {
                e.body.hello.pass1 = Character(e.body.hello.cn)->pass1;
                e.body.hello.pass2 = Character(e.body.hello.cn)->pass2;
            }
            len = envelope_encode(e, CL_PROTO, frame, sizeof(frame));
        }
        if (!len) {
            frame[0] = CL_PROTO;
            put_u16(frame + 1, (uint16_t)n);
            memcpy(frame + ENVELOPE_HEADER, data, n);
            len = ENVELOPE_HEADER + n;
        }
        data += n;
        size -= n;
        memcpy(c.inbuf, frame, len);
        c.in_len = (int)len;
        game().client_commands.read_input(c);
        c.in_len = 0;
        if (c.sock) {
            game().login.step(c);
        }
        globals()->ticker++;
        fuzz::drain();
    }
    while (size > 0 && c.sock && !(setup & 4)) {
        size_t n = size < 16 ? size : 16;
        memset(c.inbuf, 0, 16);
        memcpy(c.inbuf, data, n);
        data += n;
        size -= n;

        if (c.inbuf[0] == CL_CHALLENGE && get_u32(c.inbuf + 1) == 0) {
            put_u32(c.inbuf + 1, xcrypt(c.challenge));
        }
        if (c.inbuf[0] == CL_LOGIN && get_u32(c.inbuf + 5) == 0 && get_u32(c.inbuf + 9) == 0) {
            int cn = (int)get_u32(c.inbuf + 1);
            if (cn > 0 && cn < MAXCHARS) {
                put_u32(c.inbuf + 5, Character(cn)->pass1);
                put_u32(c.inbuf + 9, Character(cn)->pass2);
            }
        }
        c.in_len = 16;
        game().client_commands.run(c);
        c.in_len = 0;
        if (c.sock) {
            game().login.step(c);
        }
        globals()->ticker++;
        fuzz::drain();
    }
    if (c.sock) {
        game().step();
        fuzz::drain();
    }
    return 0;
}
