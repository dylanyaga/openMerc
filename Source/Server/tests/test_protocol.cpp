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
 * Packet field helpers (protocol.h): little-endian, any alignment, the
 * same bytes the old pointer casts wrote on x86.
 */
#include "testutil.h"

#include <cstring>

#include "core/server.h"

TEST_CASE("protocol: little-endian fields at any offset")
{
    unsigned char b[16] = {};

    put_u16(b + 1, 0x1234);
    CHECK(b[1] == 0x34);
    CHECK(b[2] == 0x12);
    put_u32(b + 3, 0xdeadbeef); /* unaligned */
    CHECK(b[3] == 0xef);
    CHECK(b[6] == 0xde);
    put_u64(b + 7, 0x0102030405060708ull);
    CHECK(b[7] == 0x08);
    CHECK(b[14] == 0x01);
    put_u8(b + 15, 0xab);
    CHECK(b[15] == 0xab);

    CHECK(get_u16(b + 1) == 0x1234);
    CHECK(get_u32(b + 3) == 0xdeadbeefu);
    CHECK(get_u64(b + 7) == 0x0102030405060708ull);
    CHECK(get_u8(b + 15) == 0xab);
}

TEST_CASE("protocol: truncation and sign like the casts")
{
    unsigned char b[8] = {};
    int big = 0x12345;

    put_u16(b, big); /* the low 16 bits */
    CHECK(get_u16(b) == 0x2345);
    put_s16(b, -2);
    CHECK(b[0] == 0xfe);
    CHECK(b[1] == 0xff);
    CHECK(get_u16(b) == 0xfffe); /* unsigned read: zero-extended */
    CHECK(get_s16(b) == -2);     /* signed read: sign-extended */
    put_s32(b, -1);
    CHECK(get_u32(b) == 0xffffffffu);
    CHECK(get_s32(b) == -1);
}

TEST_CASE("protocol: the same bytes as a store through a pointer cast (x86)")
{
    unsigned char a[16], c[16];
    unsigned short s = 0xbeef;
    unsigned int i = 0xcafebabe;
    unsigned long long l = 0x1122334455667788ull;

    memset(a, 0, sizeof(a));
    memset(c, 0, sizeof(c));
    memcpy(a + 1, &s, 2); /* what *(unsigned short *)(a + 1) = s stored */
    memcpy(a + 3, &i, 4);
    memcpy(a + 7, &l, 8);
    put_u16(c + 1, s);
    put_u32(c + 3, i);
    put_u64(c + 7, l);
    CHECK(memcmp(a, c, sizeof(a)) == 0);
}
