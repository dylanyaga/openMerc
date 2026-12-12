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
 * Packet field access for the wire protocol: little-endian fields at any
 * alignment. These replace the pointer casts the packet code used
 * (*(unsigned short *)(buf + 1) = x etc.), which relied on an x86 CPU
 * and broke the aliasing rules. The bytes on the wire are unchanged.
 *
 * put_*: the value is truncated to the field's width, as the assignment
 * through a cast did (put_s16/put_s32 write the same bits as put_u16/
 * put_u32; they say that the field is signed). get_*: the unsigned reads
 * return the field zero-extended, the signed ones sign-extended (the
 * 16-bit ones promote to int in any expression, as the client's old
 * int-returning helpers did).
 *
 * Shared by the server and the client.
 */
#ifndef OPENMERC_COMMON_PACKET_H
#define OPENMERC_COMMON_PACKET_H

#include <cstdint>

static inline void put_u8(void *p, uint8_t v)
{
    *(unsigned char *)p = v;
}

static inline void put_u16(void *p, uint16_t v)
{
    unsigned char *b = (unsigned char *)p;

    b[0] = (unsigned char)v;
    b[1] = (unsigned char)(v >> 8);
}

static inline void put_s16(void *p, int16_t v)
{
    put_u16(p, (uint16_t)v);
}

static inline void put_u32(void *p, uint32_t v)
{
    unsigned char *b = (unsigned char *)p;

    b[0] = (unsigned char)v;
    b[1] = (unsigned char)(v >> 8);
    b[2] = (unsigned char)(v >> 16);
    b[3] = (unsigned char)(v >> 24);
}

static inline void put_s32(void *p, int32_t v)
{
    put_u32(p, (uint32_t)v);
}

static inline void put_u64(void *p, uint64_t v)
{
    put_u32(p, (uint32_t)v);
    put_u32((unsigned char *)p + 4, (uint32_t)(v >> 32));
}

static inline uint8_t get_u8(const void *p)
{
    return *(const unsigned char *)p;
}

static inline uint16_t get_u16(const void *p)
{
    const unsigned char *b = (const unsigned char *)p;

    return (uint16_t)(b[0] | (b[1] << 8));
}

static inline int16_t get_s16(const void *p)
{
    return (int16_t)get_u16(p);
}

static inline uint32_t get_u32(const void *p)
{
    const unsigned char *b = (const unsigned char *)p;

    return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}

static inline int32_t get_s32(const void *p)
{
    return (int32_t)get_u32(p);
}

static inline uint64_t get_u64(const void *p)
{
    return (uint64_t)get_u32(p) | ((uint64_t)get_u32((const unsigned char *)p + 4) << 32);
}

#endif
