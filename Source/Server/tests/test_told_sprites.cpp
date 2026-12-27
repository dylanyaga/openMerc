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
 * A client is told a sprite's name before the first message that shows it (app/game_net.cpp), and no message with a
 * sprite is forgotten (Common/wire_sprites.h).
 */
#include "testutil.h"

#include <fstream>
#include <map>
#include <regex>
#include <set>
#include <sstream>

#include "core/server.h"
#include "net/connection.h"
#include "app/game.h"
#include "app/game_net.h"
#include "game/session/view_sync.h"
#include "Common/envelope.h"
#include "Common/wire_sprites.h"

#include "client_player.h"
#include "fixture.h"

namespace {

/* what a client knows after these messages: every sprite with a name was told before it was shown, and once */
struct Knows {
    std::map<uint32_t, std::string> names;
    int shown = 0;

    void read(const std::vector<merc_Envelope> &all)
    {
        for (merc_Envelope e : all) {
            if (e.which_body == merc_Envelope_sprite_names_tag) {
                for (pb_size_t n = 0; n < e.body.sprite_names.sprite_count; n++) {
                    const merc_SpriteName &one = e.body.sprite_names.sprite[n];

                    INFO(one.number, " ", one.name);
                    CHECK(names.emplace(one.number, one.name).second);
                    CHECK(game().sprites.name((int)one.number) == one.name);
                }
                continue;
            }
            each_sprite(e, [&](uint32_t number, bool) {
                if (!game().sprites.name((int)number).empty()) {
                    INFO(number, " in message ", e.which_body);
                    CHECK(names.contains(number));
                    shown++;
                }
            });
        }
    }
};

merc_Envelope hand_with(int sprite)
{
    merc_Envelope e = merc_Envelope_init_zero;

    e.which_body = merc_Envelope_hand_tag;
    e.body.hand.sprite = (uint32_t)sprite;
    return e;
}

std::string wire_name(pb_size_t tag)
{
    return tag == merc_Envelope_sprite_names_tag ? "names" : tag == merc_Envelope_hand_tag ? "hand" : "other";
}

/* the kinds of the messages in their order, and the names in them */
std::string kinds(const std::vector<merc_Envelope> &all)
{
    std::string s;

    for (const merc_Envelope &e : all) {
        s += (s.empty() ? "" : " ") + wire_name(e.which_body);
        for (pb_size_t n = 0; e.which_body == merc_Envelope_sprite_names_tag && n < e.body.sprite_names.sprite_count;
             n++) {
            s += std::string(":") + e.body.sprite_names.sprite[n].name;
        }
    }
    return s;
}

/* a field of a message in merc.proto */
struct ProtoField {
    std::string type, name;
    unsigned number;
};

std::map<std::string, std::vector<ProtoField>> proto_messages()
{
    std::ifstream f(source_dir() / "../Common/proto/merc.proto");
    std::map<std::string, std::vector<ProtoField>> all;
    std::string line, in;
    const std::regex opens(R"(^\s*message (\w+))"), field(R"((\w+) (\w+) = (\d+)[;\s\[])");

    REQUIRE(f.good());
    while (std::getline(f, line)) {
        std::smatch m;

        line = line.substr(0, line.find("//"));
        if (std::regex_search(line, m, opens)) {
            in = m[1];
        }
        for (std::sregex_iterator at(line.begin(), line.end(), field), end; at != end; ++at) {
            all[in].push_back({(*at)[1], (*at)[2], (unsigned)std::stoul((*at)[3])});
        }
    }
    return all;
}

std::string varint(uint64_t n)
{
    std::string s;

    for (; n > 127; n >>= 7) {
        s += (char)((n & 127) | 128);
    }
    return s + (char)n;
}

} // namespace

TEST_CASE("told sprites: the name comes before the first message with the sprite, and once")
{
    BlankWorld w;
    ClientPlayer me;
    const int nr = me.ear.nr;
    const auto sent = [&](int sprite) {
        xsend_message(nr, hand_with(sprite));
        return kinds(messages(me.ear));
    };

    REQUIRE(game().sprites.add(700, "things/lamp.lit.2"));
    REQUIRE(game().sprites.add(65535, "items/last"));
    CHECK(sent(700) == "names:things/lamp.lit.2 hand");
    CHECK(sent(700) == "hand");
    CHECK(sent(65535) == "names:items/last hand");
    CHECK(sent(0) == "hand");
    CHECK(sent(701) == "hand"); /* it has no name: the client says that it does not know it */
    CHECK(sent(65536) == "hand");
    CHECK(sent(700) == "hand");

    forget_told_sprites(); /* names have changed */
    CHECK(sent(700) == "names:things/lamp.lit.2 hand");
    xsend_message(MAXPLAYER, hand_with(700)); /* nobody */
    xsend_message(0, hand_with(700));
    CHECK(messages(me.ear).empty());
}

TEST_CASE("told sprites: more names than a message holds are told in several")
{
    BlankWorld w;
    ClientPlayer me;
    const auto names_of =
            [&](size_t length,
                int first) { /* the names in each message, for 50 sprites shown in one */
                             merc_Envelope e = merc_Envelope_init_zero;
                             Knows knows;
                             std::vector<int> counts;

                             e.which_body = merc_Envelope_tiles_tag;
                             for (int n = 0; n < 50; n++) {
                                 const std::string number = std::to_string(first + n);
                                 merc_Tile &t = e.body.tiles.tile[n / 2];

                                 REQUIRE(game().sprites.add(
                                         first + n, "ground/" + std::string(length - 7 - number.size(), 'x') + number));
                                 e.body.tiles.tile_count = (pb_size_t)(n / 2 + 1);
                                 (n % 2 ? t.has_it_sprite : t.has_ba_sprite) = true;
                                 (n % 2 ? t.it_sprite : t.ba_sprite) = (uint32_t)(first + n);
                             }
                             xsend_message(me.ear.nr, e);
                             const auto all = messages(me.ear);

                             for (const merc_Envelope &one : all) {
                                 if (one.which_body == merc_Envelope_sprite_names_tag) {
                                     counts.push_back(one.body.sprite_names.sprite_count);
                                 }
                             }
                             knows.read(all);
                             CHECK(all.back().which_body == merc_Envelope_tiles_tag);
                             CHECK(knows.names.size() == 50);
                             CHECK(knows.shown == 50);
                             return counts;
            };

    CHECK(names_of(12, 1000) == std::vector<int>{24, 24, 2}); /* as many as it has places for */
    CHECK(names_of(SPRITE_NAME_MAX, 2000).size() == 50 / (ENVELOPE_BODY_MAX / (SPRITE_NAME_MAX + 8)) + 1); /* bytes */
}

TEST_CASE("told sprites: of a whole screen of floors each is told before it is shown, and none twice")
{
    BlankWorld w;
    ClientPlayer me;
    Knows knows;
    std::set<int> floors;
    const std::string longest = "ground/" + std::string(SPRITE_NAME_MAX - 7 - 4, 'x');

    for (int y = -20; y <= 20; y++) { /* every tile he can see has a floor of its own */
        for (int x = -20; x <= 20; x++) {
            const int sprite = 2000 + (y + 20) * 41 + x + 20;

            REQUIRE(game().sprites.add(sprite, longest + std::to_string(sprite)));
            Tile::at(me.c->x + x, me.c->y + y)->sprite = (unsigned short)sprite;
        }
    }
    me.c->flags |= CF_UPDATE;
    game().view.update(me.ear.c);
    game().view.send_changes(me.ear.c);
    knows.read(messages(me.ear));
    CHECK(knows.names.size() > 200);
    for (const auto &[number, name] : knows.names) {
        if (number < 60000) {
            CHECK(name.size() == SPRITE_NAME_MAX);
        }
    }
    const size_t so_far = knows.names.size();

    game().view.update(me.ear.c); /* nothing is told twice */
    game().view.send_changes(me.ear.c);
    knows.read(messages(me.ear));
    CHECK(knows.names.size() == so_far);
}

TEST_CASE("told sprites: what he carries, wears, holds, sees and looks at")
{
    BlankWorld w;
    int next = 700;
    const auto named = [&next](const std::string &name) {
        REQUIRE(game().sprites.add(++next, name));
        return next;
    };
    const auto knows_it = [](const Knows &k, const char *name) {
        return k.names.contains((uint32_t)game().sprites.number(name));
    };
    ClientPlayer me;
    Knows knows;

    game().sprites.add(PLAIN_GROUND, "ground/plain");
    carry_item(me.c, Carried::pack, 3, {.sprite = named("items/in_the_pack")});
    carry_item(me.c, Carried::worn, WN_HEAD, {.sprite = named("items/on_the_head")});
    carry_item(me.c, Carried::hand, 0, {.sprite = named("items/in_the_hand")});
    Character other = make_npc({.name = "Other", .x = ARENA_X + 1, .y = ARENA_Y});
    other->sprite = (unsigned short)named("characters/other");
    carry_item(other, Carried::worn, WN_BODY, {.sprite = named("items/on_the_other")});
    Tile here = Tile::at(ARENA_X + 1, ARENA_Y + 1);
    here->fsprite = (unsigned short)named("scenery/walls/wall");
    here->decor = (unsigned short)named("things/on_the_wall");

    for (int n = 0; n < 20; n++) { /* the slots are looked at one tick in sixteen */
        me.c->flags |= CF_UPDATE;
        game().view.update(me.ear.c);
        game().view.send_changes(me.ear.c);
        globals()->ticker++;
    }
    knows.read(messages(me.ear));
    for (const char *name : {"items/in_the_pack", "items/on_the_head", "items/in_the_hand", "characters/other",
                             "ground/plain", "scenery/walls/wall", "things/on_the_wall"}) {
        INFO(name);
        CHECK(knows_it(knows, name));
    }
    CHECK_FALSE(knows_it(knows, "items/on_the_other")); /* not before he looks */
    knows.read(me.answers(ask_look((unsigned)other.nr())));
    CHECK(knows_it(knows, "items/on_the_other"));
    CHECK(knows.shown > 100);
}

TEST_CASE("told sprites: every sprite in a message is found, whichever message merc.proto has")
{
    const auto messages = proto_messages();
    int fields = 0;
    std::string way; /* to the field, for the failure */

    /* the bytes of an envelope with one sprite in it, by way of these fields */
    const auto found = [&](const std::vector<unsigned> &tags) {
        std::string bytes = varint(tags.back() << 3) + varint(777);
        merc_Envelope e = merc_Envelope_init_zero;
        int times = 0;

        for (size_t n = tags.size() - 1; n-- > 0;) {
            bytes = varint(tags[n] << 3 | 2) + varint(bytes.size()) + bytes;
        }
        REQUIRE(envelope_decode((const unsigned char *)bytes.data(), bytes.size(), e));
        each_sprite(e, [&times](uint32_t &sprite, bool) { times += sprite == 777; });
        return times == 1;
    };
    const auto look = [&](const auto &self, const std::string &message, const std::vector<unsigned> &tags) -> void {
        const auto at = messages.find(message);

        for (const ProtoField &f : at == messages.end() ? std::vector<ProtoField>{} : at->second) {
            std::vector<unsigned> here = tags;

            here.push_back(f.number);
            if (messages.contains(f.type)) {
                self(self, f.type, here);
            } else if (f.name == "sprite" || f.name.ends_with("_sprite") || (f.name == "worn" && f.type == "uint32")) {
                INFO(message, ".", f.name);
                CHECK(found(here));
                fields++;
            }
        }
    };

    REQUIRE(messages.contains("Envelope"));
    look(look, "Envelope", {});
    CHECK(fields >= 12);
}
