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
 */
#include "fuzz_world.h"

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
    while (size > 0 && c.sock) {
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
