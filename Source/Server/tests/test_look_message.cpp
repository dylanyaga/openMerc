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
 * A look as framed messages: 400 looks (a player, a shop's owner, a body, the
 * depot) are made from a fixed state and what a client would make of them (the
 * look window, the shop window, the log lines) is folded into a digest.
 */
#include "testutil.h"

#include <string>

#include "core/server.h"
#include "net/connection.h"
#include "Common/envelope.h"
#include "Common/packet.h"
#include "app/game.h"
#include "game/characters/depot.h"

#include "characterize.h"
#include "Common/legacy_codes.h"

namespace {

/* the client's view: what it keeps from the look packets (its struct look) */
struct SeenLook {
    unsigned char autoflag = 0, extended = 0;
    unsigned short worn[20] = {}, sprite = 0, nr = 0, id = 0, item[MAXSHOP] = {};
    unsigned points = 0, hp = 0, end = 0, mana = 0, a_hp = 0, a_end = 0, a_mana = 0, pl_price = 0, price[MAXSHOP] = {};
    char name[16] = {};

    std::string text() const
    {
        std::string s = std::to_string(autoflag) + "/" + std::to_string(extended) + " " + name + " nr" +
                        std::to_string(nr) + " id" + std::to_string(id) + " spr" + std::to_string(sprite) + " pts" +
                        std::to_string(points) + " hp" + std::to_string(hp) + "/" + std::to_string(a_hp) + " end" +
                        std::to_string(end) + "/" + std::to_string(a_end) + " mana" + std::to_string(mana) + "/" +
                        std::to_string(a_mana) + " pl" + std::to_string(extended ? pl_price : 0) + " worn";
        for (int n = 0; n < 14; n++) {
            s += " " + std::to_string(worn[n]);
        }
        s += " items";
        for (int n = 0; n < MAXSHOP; n++) {
            s += " " + std::to_string(item[n]) + ":" + std::to_string(price[n]);
        }
        return s;
    }
};

/* everything the client would show from what the connection was told: the log lines and the windows */
struct Seen {
    std::vector<std::string> events;
    SeenLook tmp;
    std::string line;

    void log_piece(const char *piece, int size, int font, bool end)
    {
        line.append(piece, size);
        size_t nl = line.find('\n');
        if (nl != std::string::npos) {
            events.push_back("log" + std::to_string(font) + " " + line.substr(0, nl));
            line.clear();
        } else if (end) {
            events.push_back("log" + std::to_string(font) + " " + line);
            line.clear();
        }
    }
    void look_shown()
    {
        if (!tmp.extended && !tmp.autoflag) {
            events.push_back("look " + tmp.text());
        }
        if (!tmp.extended) {
            events.push_back("name " + std::to_string(tmp.nr) + " " + tmp.name + " " + std::to_string(tmp.id));
        }
    }
    void slots_done(int end)
    {
        if (end == MAXSHOP) {
            events.push_back("shop " + tmp.text());
        }
    }
};

/* the framed messages: what the client's sv_message does */
Seen from_messages(Connection &c)
{
    Seen s;
    int p = 0;
    while (p < c.tptr) {
        REQUIRE(c.tbuf[p] == SV_PROTO);
        int size = envelope_frame_size(c.tbuf + p, c.tptr - p);
        REQUIRE(size > 0);
        merc_Envelope e;
        REQUIRE(envelope_decode(c.tbuf + p + ENVELOPE_HEADER, size - ENVELOPE_HEADER, e));
        p += size;
        SeenLook &t = s.tmp;
        if (e.which_body == merc_Envelope_log_tag) {
            s.log_piece(e.body.log.text, (int)strlen(e.body.log.text), (int)e.body.log.font, !e.body.log.more);
        } else if (e.which_body == merc_Envelope_look_at_tag) {
            const merc_LookAt &l = e.body.look_at;
            for (unsigned w = 0; w < l.worn_count; w++) {
                t.worn[w] = (unsigned short)l.worn[w];
            }
            t.autoflag = l.quiet;
            t.sprite = (unsigned short)l.sprite;
            t.points = l.points;
            t.hp = l.hp;
            t.end = (unsigned short)l.end;
            t.a_hp = (unsigned short)l.a_hp;
            t.a_end = (unsigned short)l.a_end;
            t.nr = (unsigned short)(l.cn | (l.depot ? 0x8000 : 0));
            t.id = (unsigned short)l.id;
            t.mana = (unsigned short)l.mana;
            t.a_mana = (unsigned short)l.a_mana;
            t.extended = l.extended;
            t.pl_price = l.pl_price;
            memset(t.name, 0, sizeof(t.name));
            memcpy(t.name, l.name, strnlen(l.name, 15));
            s.look_shown();
        } else if (e.which_body == merc_Envelope_look_slots_tag) {
            const merc_LookSlots &l = e.body.look_slots;
            unsigned n = l.first;
            for (unsigned k = 0; k < l.slot_count; k++, n++) {
                t.item[n] = (unsigned short)l.slot[k].sprite;
                t.price[n] = l.slot[k].price;
            }
            s.slots_done((int)n);
        } else {
            FAIL("unexpected message ", (int)e.which_body);
        }
    }
    c.tptr = 0;
    return s;
}

bool is_merchant(int cn)
{
    return (world.chars[cn].flags & CF_MERCHANT) && !(world.chars[cn].flags & CF_PLAYER);
}

} // namespace

TEST_CASE("look: players, shops, bodies and the depot are shown from messages")
{
    OpenWorld w;
    Rng r(0x7007);

    ensure_see_map();
    game().item_pool.init();
    srandom(5);
    std::vector<int> pl = the_players();
    REQUIRE(pl.size() >= 2);
    int pa = pl[0], pb = pl[1];
    std::vector<int> npcs = chars_where(is_npc, 300);
    std::vector<int> merchants = chars_where(is_merchant, 10);
    REQUIRE(!merchants.empty());
    std::vector<unsigned> wares; /* real items: what the merchants sell */
    for (int m : merchants) {
        for (int n = 0; n < MAXINV; n++) {
            if (world.chars[m].item[n]) {
                wares.push_back(world.chars[m].item[n]);
            }
        }
    }
    REQUIRE(wares.size() > 10);
    int shown = 0, shops = 0, depots = 0, bodies = 0;
    Digest d;

    capture_stderr([&] {
        Listener ear(MAXPLAYER - 1);
        ear.attach(pa);
        ear.c.state = LoginState::normal;
        stand(pa, world.chars[npcs[5]].x, world.chars[npcs[5]].y);
        stand(pb, world.chars[npcs[5]].x, world.chars[npcs[5]].y);
        for (int round = 0; round < 400; round++) {
            int kind = r.next(4), co = pb;
            bool body = false;
            struct character &p = world.chars[pa];
            p.flags = (p.flags & ~(CF_GOD | CF_IMP | CF_INVISIBLE)) | (r.next(5) == 0 ? CF_GOD : 0);
            if (kind == 1) {
                co = merchants[r.next((int)merchants.size())];
                move_next_to(pa, co);
            } else if (kind == 2) {
                co = npcs[r.next(300)];
                move_next_to(pa, co);
                world.chars[co].flags |= CF_BODY;
                for (int n = 0; n < 6; n++) {
                    world.chars[co].item[r.next(MAXINV)] = wares[r.next((int)wares.size())];
                }
                world.chars[co].gold = r.range(0, 2000000);
                body = true;
            } else if (kind == 0 && r.next(2)) {
                move_next_to(pb, pa);
            }
            int seed = r.range(1, 100000);
            int god = r.next(5) == 0, autoflag = r.next(4) == 0, loot = r.next(2);
            std::string a;
            {
                ear.c.tptr = 0;
                srandom(seed);
                world.chars[pa].data[CHD_SAYCOUNT] = 0;
                if (kind == 3) {
                    for (int n = 0; n < MAXDEPOT; n++) {
                        world.chars[pa].depot[n] = n % 3 ? wares[n % wares.size()] : 0;
                    }
                    world.chars[pa].flags |= CF_GOD;
                    Depot(Character(pa)).show(Character(pa));
                } else {
                    Character(pa).look_at(Character(co), god, autoflag, loot);
                }
                Seen s = from_messages(ear.c);
                std::string all;
                for (const std::string &e : s.events) {
                    all += e + "\n";
                }
                a = all;
            }
            for (char ch : a) {
                d.add(ch);
            }
            if (a.find("look ") != std::string::npos) {
                shown++;
            }
            shops += a.find("shop ") != std::string::npos && kind == 1;
            bodies += a.find("shop ") != std::string::npos && body;
            depots += a.find("shop ") != std::string::npos && kind == 3;
            if (body) {
                world.chars[co].flags &= ~CF_BODY;
            }
        }
    });
    CHECK(shown > 20);
    CHECK(shops > 5);
    CHECK(bodies > 5);
    CHECK(depots > 5);
    MESSAGE("looks digest ", d.h);
    CHECK(d.h == 8707655430759083078ULL);
}
