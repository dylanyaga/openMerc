/*
 * Packet field access. The wire protocol is little-endian with unaligned
 * 16- and 32-bit fields; these replace the old pointer casts
 * (*(unsigned short *)(buf + 1) etc.), which assumed an x86 CPU and a
 * 32-bit long. The wire format is unchanged.
 *
 * Return types keep the C promotion rules of the casts they replace:
 * 16-bit reads return int, unsigned 32-bit reads return unsigned int.
 */
#ifndef OPENMERC_PROTO_H
#define OPENMERC_PROTO_H

static inline int get_u16(const void *p)
{
    const unsigned char *b = (const unsigned char *)p;

    return b[0] | (b[1] << 8);
}

static inline int get_s16(const void *p)
{
    return (short)get_u16(p);
}

static inline unsigned int get_u32(const void *p)
{
    const unsigned char *b = (const unsigned char *)p;

    return b[0] | (b[1] << 8) | (b[2] << 16) | ((unsigned int)b[3] << 24);
}

static inline int get_s32(const void *p)
{
    return (int)get_u32(p);
}

static inline void put_u16(void *p, unsigned int v)
{
    unsigned char *b = (unsigned char *)p;

    b[0] = v & 255;
    b[1] = (v >> 8) & 255;
}

static inline void put_u32(void *p, unsigned int v)
{
    unsigned char *b = (unsigned char *)p;

    b[0] = v & 255;
    b[1] = (v >> 8) & 255;
    b[2] = (v >> 16) & 255;
    b[3] = (v >> 24) & 255;
}

#endif
