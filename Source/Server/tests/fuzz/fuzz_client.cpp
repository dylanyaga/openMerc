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
 * libFuzzer target: the client command packets (CL_*), the server's main
 * untrusted input (tests/README.md, "Fuzzing"; make fuzz).
 *
 * Once: the test world is loaded (fuzz_world.h), Litan stands on the map,
 * logged in on a socketpair connection, and every record array is saved.
 * Per input: the arrays are put back; the first byte picks what Litan is (a
 * plain player, a god, a builder, staff, shut up, dead); the rest is cut
 * into 16-byte packets, each run by the command parser as the tick does,
 * followed by Litan's own part of a tick twice (act, recompute, regenerate);
 * one whole world tick at the end. What the server sends is read off the
 * other end and dropped. Nothing is saved (a storage that does nothing).
 */
#include <algorithm>

#include "fuzz_world.h"
#include "game/characters/character_rules.h"

namespace {

const int litan = 1344, slot = MAXPLAYER - 1;

void stand(int cn, int x, int y)
{
    for (int r = 0; r < 30; r++) {
        for (int yy = y - r; yy <= y + r; yy++) {
            for (int xx = x - r; xx <= x + r; xx++) {
                Tile t = Tile::at(xx, yy);
                if (!t->ch && !t->to_ch && !t->it && !(t->flags & (MF_MOVEBLOCK | MF_TAVERN | MF_DEATHTRAP))) {
                    Character c(cn);
                    c->used = USE_ACTIVE;
                    c->x = c->tox = xx;
                    c->y = c->toy = yy;
                    t->ch = cn;
                    return;
                }
            }
        }
    }
    fprintf(stderr, "fuzz_client: no free tile\n");
    abort();
}

} // namespace

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
    /* the login and Litan's place first: they are part of what gets saved */
    srandom(1);
    fuzz::load_world();
    Connection &c = fuzz::open_connection(slot, 0x0100007f);
    c.state = LoginState::normal;
    c.usnr = litan;
    stand(litan, 512, 512);
    Character(litan)->player = slot;
    fuzz::saved.clear();
    for (RecordRegion *r : fuzz::parts) {
        const char *p = (const char *)r->data_ptr();
        fuzz::saved.emplace_back(p, p + r->bytes());
    }
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const unsigned char *data, size_t size)
{
    if (size < 1) {
        return 0;
    }
    fuzz::restore_world();
    Connection &c = game().net.connection(slot);
    c.state = LoginState::normal;
    c.usnr = litan;
    c.in_len = 0;
    c.tptr = c.iptr = c.optr = 0;
    c.lasttick = c.lasttick2 = globals()->ticker;
    Character me(litan);

    static const unsigned long long kinds[] = {
            0, CF_GOD | CF_IMMORTAL, CF_BUILDMODE | CF_GOD, CF_STAFF | CF_IMP, CF_SHUTUP, 0,
    };
    bool framed = data[0] & 0x80; /* the commands as messages: each piece is a length byte and the encoded Envelope */
    int kind = (data[0] & 0x7f) % 6;
    me->flags |= kinds[kind];
    if (kind == 5) {
        me->a_hp = 0; /* about to die */
    }
    data++;
    size--;

    /* each packet as the tick reads it, then Litan's own part of a tick
       (act, recompute, regenerate) twice; one whole world tick at the end */
    while (size > 0 && c.sock) {
        size_t n = size < 16 ? size : 16;
        if (framed) {
            n = std::min<size_t>(data[0], size - 1);
            c.lasttick = c.lasttick2 = globals()->ticker;
            game().client_commands.run_message(c, data + 1, n);
            data += n + 1;
            size -= n + 1;
        } else {
            memset(c.inbuf, 0, 16);
            memcpy(c.inbuf, data, n);
            c.in_len = 16;
            data += n;
            size -= n;
            c.lasttick = c.lasttick2 = globals()->ticker;
            game().client_commands.run(c);
            c.in_len = 0;
        }
        for (int t = 0; t < 2 && me->used == USE_ACTIVE; t++) {
            me.act();
            if (me->flags & CF_UPDATE) {
                me.recompute();
            }
            me.regenerate();
            globals()->ticker++;
        }
        fuzz::drain();
    }
    if (c.sock) {
        c.lasttick = c.lasttick2 = globals()->ticker;
        game().step();
        fuzz::drain();
    }
    if (!c.sock) { /* closed by the server: open it again for the next input */
        fuzz::open_connection(slot, 0x0100007f);
    }
    return 0;
}
