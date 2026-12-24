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
 * The protocol's framing (Common/envelope.h): every login message survives
 * encode and decode, the frame size reads the length, a message that is too
 * big is not written, and bytes that are not a message are refused.
 */
#include "testutil.h"

#include <string.h>

#include "Common/envelope.h"
#include "Common/packet.h"
#include "Common/protocol_codes.h"
#include <pb_encode.h>
#include <vector>

namespace {

merc_Envelope hello()
{
    merc_Envelope e = merc_Envelope_init_zero;
    e.which_body = merc_Envelope_hello_tag;
    e.body.hello.protocol_version = merc_Protocol_PROTOCOL_VERSION;
    e.body.hello.client_build = 0x021000;
    e.body.hello.new_character = false;
    e.body.hello.race = 3;
    e.body.hello.cn = 4711;
    e.body.hello.pass1 = 0xdeadbeef;
    e.body.hello.pass2 = 0x12345678;
    strcpy(e.body.hello.password, "secret");
    e.body.hello.unique_id = 0x1122334455667788ull;
    return e;
}

} // namespace

TEST_CASE("envelope: a Hello is framed with its marker and length and reads back")
{
    merc_Envelope in = hello();
    uint8_t buf[300];
    size_t n = envelope_encode(in, CL_PROTO, buf, sizeof(buf));

    REQUIRE(n > ENVELOPE_HEADER);
    CHECK(buf[0] == CL_PROTO);
    CHECK(get_u16(buf + 1) == n - ENVELOPE_HEADER);
    CHECK(envelope_frame_size(buf, n) == (int)n);

    merc_Envelope out;
    REQUIRE(envelope_decode(buf + ENVELOPE_HEADER, n - ENVELOPE_HEADER, out));
    CHECK(out.which_body == merc_Envelope_hello_tag);
    CHECK(out.body.hello.protocol_version == (unsigned)merc_Protocol_PROTOCOL_VERSION);
    CHECK(out.body.hello.client_build == 0x021000);
    CHECK(out.body.hello.new_character == false);
    CHECK(out.body.hello.race == 3);
    CHECK(out.body.hello.cn == 4711);
    CHECK(out.body.hello.pass1 == 0xdeadbeef);
    CHECK(out.body.hello.pass2 == 0x12345678);
    CHECK(std::string(out.body.hello.password) == "secret");
    CHECK(out.body.hello.unique_id == 0x1122334455667788ull);
}

TEST_CASE("envelope: every message of the login reads back")
{
    uint8_t buf[300];
    merc_Envelope e = merc_Envelope_init_zero, out;

    e.which_body = merc_Envelope_challenge_tag;
    e.body.challenge.challenge = 0x3fffffff;
    memset(e.body.challenge.motd, 'm', 120);
    size_t n = envelope_encode(e, SV_PROTO, buf, sizeof(buf));
    REQUIRE(n);
    CHECK(buf[0] == SV_PROTO);
    REQUIRE(envelope_decode(buf + 3, n - 3, out));
    CHECK(out.which_body == merc_Envelope_challenge_tag);
    CHECK(out.body.challenge.challenge == 0x3fffffff);
    CHECK(strlen(out.body.challenge.motd) == 120);

    e = merc_Envelope_init_zero;
    e.which_body = merc_Envelope_challenge_answer_tag;
    e.body.challenge_answer.answer = 0xfedcba98;
    n = envelope_encode(e, CL_PROTO, buf, sizeof(buf));
    REQUIRE(n);
    REQUIRE(envelope_decode(buf + 3, n - 3, out));
    CHECK(out.which_body == merc_Envelope_challenge_answer_tag);
    CHECK(out.body.challenge_answer.answer == 0xfedcba98);

    e = merc_Envelope_init_zero;
    e.which_body = merc_Envelope_login_result_tag;
    e.body.login_result.status = merc_LoginResult_Status_STATUS_QUEUED;
    e.body.login_result.cn = 7;
    e.body.login_result.pass1 = 8;
    e.body.login_result.pass2 = 9;
    e.body.login_result.queue_place = 10;
    e.body.login_result.queue_priority = 11;
    e.body.login_result.exit_reason = merc_LoginResult_ExitReason_EXIT_EXIT;
    strcpy(e.body.login_result.text, "wait");
    e.body.login_result.server_version = 0x021000;
    e.body.login_result.unique_id = 99;
    n = envelope_encode(e, SV_PROTO, buf, sizeof(buf));
    REQUIRE(n);
    REQUIRE(envelope_decode(buf + 3, n - 3, out));
    CHECK(out.which_body == merc_Envelope_login_result_tag);
    CHECK(out.body.login_result.status == merc_LoginResult_Status_STATUS_QUEUED);
    CHECK(out.body.login_result.cn == 7);
    CHECK(out.body.login_result.pass1 == 8);
    CHECK(out.body.login_result.pass2 == 9);
    CHECK(out.body.login_result.queue_place == 10);
    CHECK(out.body.login_result.queue_priority == 11);
    CHECK(out.body.login_result.exit_reason == merc_LoginResult_ExitReason_EXIT_EXIT);
    CHECK(std::string(out.body.login_result.text) == "wait");
    CHECK(out.body.login_result.server_version == 0x021000);
    CHECK(out.body.login_result.unique_id == 99);
}

TEST_CASE("envelope: a message that does not fit is not written")
{
    merc_Envelope in = hello();
    uint8_t buf[300];
    size_t full = envelope_encode(in, CL_PROTO, buf, sizeof(buf));

    CHECK(envelope_encode(in, CL_PROTO, buf, ENVELOPE_HEADER) == 0);
    CHECK(envelope_encode(in, CL_PROTO, buf, full - 1) == 0);
    CHECK(envelope_encode(in, CL_PROTO, buf, 2) == 0);
    CHECK(envelope_encode(in, CL_PROTO, buf, full) == full);
}

TEST_CASE("envelope: a payload of more than 253 bytes travels")
{
    merc_Envelope in = merc_Envelope_init_zero;
    merc_Envelope out;
    uint8_t buf[ENVELOPE_HEADER + ENVELOPE_MAX];

    in.which_body = merc_Envelope_tiles_tag;
    in.body.tiles.tile_count = 12;
    for (int k = 0; k < 12; k++) {
        merc_Tile &t = in.body.tiles.tile[k];

        t.index = 3000 + (unsigned)k;
        t.has_ba_sprite = t.has_it_sprite = t.has_flags = true;
        t.has_it_alpha = t.has_it_tint = true;
        t.ba_sprite = 60000 + (unsigned)k;
        t.it_sprite = 59000 + (unsigned)k;
        t.flags = 0x7fffffff;
        t.it_alpha = t.it_tint = 0xfffffff;
    }
    size_t n = envelope_encode(in, SV_PROTO, buf, sizeof(buf));
    REQUIRE(n);
    CHECK(n - ENVELOPE_HEADER > 253);
    CHECK(envelope_frame_size(buf, ENVELOPE_HEADER) == (int)n);
    REQUIRE(envelope_decode(buf + ENVELOPE_HEADER, n - ENVELOPE_HEADER, out));
    CHECK(out.body.tiles.tile_count == 12);
    CHECK(out.body.tiles.tile[11].ba_sprite == 60011);
    CHECK(envelope_encode(in, SV_PROTO, buf, ENVELOPE_HEADER + 253) == 0); /* a smaller buffer still refuses it */
}

TEST_CASE(
        "envelope: a body encoded beforehand makes the same frame as the message it is of, up to the longest that fits")
{
    merc_Envelope in = merc_Envelope_init_zero;
    uint8_t whole[ENVELOPE_HEADER + ENVELOPE_MAX], parts[ENVELOPE_HEADER + ENVELOPE_MAX];
    std::vector<uint8_t> body(ENVELOPE_BODY_MAX + 1);

    in.which_body = merc_Envelope_tiles_tag;
    in.body.tiles.tile_count = 2;
    in.body.tiles.tile[0].index = 3000;
    in.body.tiles.tile[1].has_zone = true;
    in.body.tiles.tile[1].zone = 5;
    pb_ostream_t out = pb_ostream_from_buffer(body.data(), body.size());
    REQUIRE(pb_encode(&out, merc_Tiles_fields, &in.body.tiles));
    const size_t n = envelope_encode(in, SV_PROTO, whole, sizeof(whole));
    REQUIRE(n > 0);
    REQUIRE(envelope_of_body(merc_Envelope_tiles_tag, body.data(), out.bytes_written, SV_PROTO, parts, sizeof(parts)) ==
            n);
    CHECK(memcmp(whole, parts, n) == 0);

    CHECK(envelope_of_body(merc_Envelope_tiles_tag, body.data(), ENVELOPE_BODY_MAX, SV_PROTO, parts, sizeof(parts)) ==
          sizeof(parts));
    CHECK(envelope_of_body(merc_Envelope_tiles_tag, body.data(), ENVELOPE_BODY_MAX + 1, SV_PROTO, parts,
                           sizeof(parts)) == 0);
    CHECK(envelope_of_body(merc_Envelope_tiles_tag, body.data(), 100, SV_PROTO, parts, 100) == 0);
    CHECK(envelope_of_body(merc_Envelope_tiles_tag, body.data(), 0, SV_PROTO, parts, 2) == 0);
}

TEST_CASE("envelope: the frame size needs the header and refuses an absurd length")
{
    uint8_t buf[4] = {CL_PROTO, 0, 0, 0};

    CHECK(envelope_frame_size(buf, 0) == 0);
    CHECK(envelope_frame_size(buf, 2) == 0);
    CHECK(envelope_frame_size(buf, 3) == 3);
    put_u16(buf + 1, ENVELOPE_MAX);
    CHECK(envelope_frame_size(buf, 3) == (int)(ENVELOPE_HEADER + ENVELOPE_MAX));
    put_u16(buf + 1, ENVELOPE_MAX + 1);
    CHECK(envelope_frame_size(buf, 3) == -1);
    put_u16(buf + 1, 65535);
    CHECK(envelope_frame_size(buf, 3) == -1);
}

TEST_CASE("envelope: truncated, damaged and oversize payloads are refused or harmless")
{
    merc_Envelope in = hello();
    uint8_t buf[300];
    size_t n = envelope_encode(in, CL_PROTO, buf, sizeof(buf));
    merc_Envelope out;

    for (size_t cut = 1; cut < n - ENVELOPE_HEADER; cut++) {
        bool ok = envelope_decode(buf + ENVELOPE_HEADER, cut, out); // may fail; must not crash
        if (ok) {
            CHECK(out.which_body <= merc_Envelope_login_result_tag);
        }
    }

    // a string longer than its maximum (password: 16) is refused
    merc_Envelope big = merc_Envelope_init_zero;
    big.which_body = merc_Envelope_login_result_tag;
    memset(big.body.login_result.text, 'x', 79);
    size_t m = envelope_encode(big, SV_PROTO, buf, sizeof(buf));
    REQUIRE(m);
    // the same bytes read as a Hello's field 8 (password): field 8 of LoginResult
    // is a string of 79 bytes, so the Hello is wrong about it only through the tag
    // numbers; build the long password by hand: oneof tag 1 (Hello), field 8
    uint8_t raw[120];
    size_t p = 0;
    raw[p++] = 0x0a;   // Envelope.hello, length-delimited
    raw[p++] = 2 + 40; // the Hello's length
    raw[p++] = 0x42;   // Hello.password (field 8, wire type 2)
    raw[p++] = 40;
    memset(raw + p, 'p', 40);
    p += 40;
    CHECK_FALSE(envelope_decode(raw, p, out));

    // garbage never crashes
    uint32_t seed = 12345;
    for (int i = 0; i < 2000; i++) {
        uint8_t junk[64];
        for (auto &b : junk) {
            seed = seed * 1664525u + 1013904223u;
            b = (uint8_t)(seed >> 24);
        }
        envelope_decode(junk, 1 + (i % 64), out);
    }
}
