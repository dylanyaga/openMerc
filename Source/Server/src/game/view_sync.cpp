/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* What a client is shown (game/view_sync.h): moved from tick.cpp with the
   bodies unchanged; ch_base_status() is shared with stats.cpp. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app/game.h"
#include "core/server.h"
#include "game/view_sync.h"

#define TMIDDLEX (TILEX / 2)
#define TMIDDLEY (TILEY / 2)

/* to the client this tick (what xsend() does for a connection number) */
static void to_client(Connection &c, unsigned char *buf, int len)
{
    if (!c.connected()) {
        return;
    }
    c.queue(buf, len);
}

static inline unsigned int _mcmp(const unsigned char *a, const unsigned char *b, unsigned int len)
{
    // align a
    while (len > 0 && ((uintptr_t)(a) & 3)) {
        if (*a != *b) {
            return 1;
        }
        a++;
        b++;
        len--;
    }
    // compare as much as possible with 32 bit cmds
    while (len > 3) {
        if (*(const uint32_t *)a != *(const uint32_t *)b) {
            return 1;
        }
        a += 4;
        b += 4;
        len -= 4;
    }
    // compare remaining 0-3 bytes
    while (len > 0) {
        if (*a != *b) {
            return 1;
        }
        a++;
        b++;
        len--;
    }
    return 0;
}

// some magic to avoid a lot of casts
static inline unsigned int mcmp(const void *a, const void *b, unsigned int len)
{
    return _mcmp((const unsigned char *)a, (const unsigned char *)b, len);
}

static inline void *_fdiff(unsigned char *a, unsigned char *b, unsigned int len)
{
    // align a
    while (len > 0 && ((uintptr_t)(a) & 3)) {
        if (*a != *b) {
            return a;
        }
        a++;
        b++;
        len--;
    }
    // compare as much as possible with 32 bit cmds
    while (len > 3) {
        if (*(uint32_t *)a != *(uint32_t *)b) {
            while (*a == *b) {
                a++;
                b++;
            }
            return a;
        }
        a += 4;
        b += 4;
        len -= 4;
    }
    // compare remaining 0-3 bytes
    while (len > 0) {
        if (*a != *b) {
            return a;
        }
        a++;
        b++;
        len--;
    }
    return 0;
}

// some magic to avoid a lot of casts
static inline void *fdiff(void *a, void *b, unsigned int len)
{
    return _fdiff((unsigned char *)a, (unsigned char *)b, len);
}

static inline unsigned int _mcpy(unsigned char *a, const unsigned char *b, unsigned int len)
{
    // align a
    while (len > 0 && ((uintptr_t)(a) & 3)) {
        *a = *b;
        a++;
        b++;
        len--;
    }
    // compare as much as possible with 32 bit cmds
    while (len > 3) {
        *(uint32_t *)a = *(const uint32_t *)b;
        a += 4;
        b += 4;
        len -= 4;
    }
    // compare remaining 0-3 bytes
    while (len > 0) {
        *a = *b;
        a++;
        b++;
        len--;
    }
    return 0;
}

// some magic to avoid a lot of casts
static inline unsigned int mcpy(void *a, const void *b, unsigned int len)
{
    return _mcpy((unsigned char *)a, (const unsigned char *)b, len);
}

static void change_stat(Connection &c, unsigned char *a, unsigned char *b, unsigned char code, unsigned char n)
{
    unsigned char buf[16] = {};

    //if (a[0]!=b[0] || a[1]!=b[1] || a[2]!=b[2] || a[3]!=b[3] || a[4]!=b[4] || a[5]!=b[5]) {
    if (*(uint32_t *)a != *(uint32_t *)b || *(unsigned short *)(a + 4) != *(unsigned short *)(b + 4)) {
        buf[0] = code;
        buf[1] = n;

        buf[2] = b[0];
        buf[3] = b[1];
        buf[4] = b[2];
        buf[5] = b[3];
        buf[6] = b[4];
        buf[7] = b[5];

        to_client(c, buf, 8);
        mcpy(a, b, 6);
    }
}

static void change_power(Connection &c, unsigned short *a, const void *bp, unsigned char code)
{
    unsigned char buf[16] = {};
    unsigned short b[6];

    memcpy(b, bp, sizeof(b)); // bp points into the packed struct character

    if (mcmp(a, b, 12)) {
        buf[0] = code;
        put_u16(buf + 1, b[0]);
        put_u16(buf + 3, b[1]);
        put_u16(buf + 5, b[2]);
        put_u16(buf + 7, b[3]);
        put_u16(buf + 9, b[4]);
        put_u16(buf + 11, b[5]);

        to_client(c, buf, 13);
        mcpy(a, b, 12);
    }
}

int ch_base_status(int n)
{
    if (n < 4) {
        return n;
    }

    if (n < 16) {
        return n; // unassigned!!
    }
    if (n < 24) {
        return 16; // walk up
    }
    if (n < 32) {
        return 24; // walk down
    }
    if (n < 40) {
        return 32; // walk left
    }
    if (n < 48) {
        return 40; // walk right
    }
    if (n < 60) {
        return 48; // walk left+up
    }
    if (n < 72) {
        return 60; // walk left+down
    }
    if (n < 84) {
        return 72; // walk right+up
    }
    if (n < 96) {
        return 84; // walk right+down
    }
    if (n < 100) {
        return 96;
    }
    if (n < 104) {
        return 100; // turn up to left
    }
    if (n < 108) {
        return 104; // turn up to right
    }
    if (n < 112) {
        return 108;
    }
    if (n < 116) {
        return 112;
    }
    if (n < 120) {
        return 116; // turn down to left
    }
    if (n < 124) {
        return 120;
    }
    if (n < 128) {
        return 124; // turn down to right
    }
    if (n < 132) {
        return 128;
    }
    if (n < 136) {
        return 132; // turn left to up
    }
    if (n < 140) {
        return 136;
    }
    if (n < 144) {
        return 140; // turn left to down
    }
    if (n < 148) {
        return 144;
    }
    if (n < 152) {
        return 148; // turn right to up
    }
    if (n < 156) {
        return 152;
    }
    if (n < 160) {
        return 160; // turn right to down
    }
    if (n < 164) {
        return 160;
    }

    if (n < 168) {
        return 160; // attack up
    }
    if (n < 176) {
        return 168; // attack down
    }
    if (n < 184) {
        return 176; // attack left
    }
    if (n < 192) {
        return 184; // attack right
    }
    if (n < 200) {
        return 192; // misc up
    }
    if (n < 208) {
        return 200; // misc down
    }
    if (n < 216) {
        return 208; // misc left
    }
    if (n < 224) {
        return 216; // misc right
    }
    // remainder is unassigned

    return n;
}

static inline int it_base_status(int n)
{
    if (n == 0) {
        return 0;
    }
    if (n == 1) {
        return 1;
    }

    if (n < 6) {
        return 2;
    }
    if (n < 8) {
        return 6;
    }
    if (n < 16) {
        return 8;
    }
    if (n < 21) {
        return 16;
    }

    return n;
}

static int cl_light_26(int n, Connection *to, struct cmap *cmap, struct cmap *smap)
{
    char buf[16] = {}, p;
    int m, l = 0;

    if (!to) {
        for (m = n; m < n + 27 && m < TILEX * TILEY; m++) {
            if (cmap[m].light != smap[m].light) {
                l++;
            }
        }
        return 50 * l / 16;
    } else {
        buf[0] = SV_SETMAP3;
        put_u16(buf + 1, (unsigned short)(n | ((unsigned short)(smap[n].light) << 12)));
        cmap[n].light = smap[n].light;

        for (m = n + 2, p = 3; m < min(n + 26 + 2, TILEX * TILEY); m += 2, p++) {
            put_u8(buf + p, smap[m].light | (smap[m - 1].light << 4));
            cmap[m].light = smap[m].light;
            cmap[m - 1].light = smap[m - 1].light;
        }
        to_client(*to, (unsigned char *)buf, 16);
        return 1;
    }
}
static int cl_light_one(int n, Connection *to, struct cmap *cmap, struct cmap *smap)
{
    char buf[16] = {};

    if (!to) {
        return 50 * 1 / 3;
    } else {
        buf[0] = SV_SETMAP4;
        put_u16(buf + 1, (unsigned short)(n | ((unsigned short)(smap[n].light) << 12)));
        cmap[n].light = smap[n].light;
        to_client(*to, (unsigned char *)buf, 3);
        return 1;
    }
}
static int cl_light_three(int n, Connection *to, struct cmap *cmap, struct cmap *smap)
{
    char buf[16] = {}, p;
    int m, l = 0;

    if (!to) {
        for (m = n; m < n + 3 && m < TILEX * TILEY; m++) {
            if (cmap[m].light != smap[m].light) {
                l++;
            }
        }
        return 50 * l / 4;
    } else {
        buf[0] = SV_SETMAP5;
        put_u16(buf + 1, (unsigned short)(n | ((unsigned short)(smap[n].light) << 12)));
        cmap[n].light = smap[n].light;

        for (m = n + 2, p = 3; m < min(n + 2 + 2, TILEX * TILEY); m += 2, p++) {
            put_u8(buf + p, smap[m].light | (smap[m - 1].light << 4));
            cmap[m].light = smap[m].light;
            cmap[m - 1].light = smap[m - 1].light;
        }
        to_client(*to, (unsigned char *)buf, 4);
        return 1;
    }
    return 0;
}
static int cl_light_seven(int n, Connection *to, struct cmap *cmap, struct cmap *smap)
{
    char buf[16] = {}, p;
    int m, l = 0;

    if (!to) {
        for (m = n; m < n + 7 && m < TILEX * TILEY; m++) {
            if (cmap[m].light != smap[m].light) {
                l++;
            }
        }
        return 50 * l / 6;
    } else {
        buf[0] = SV_SETMAP6;
        put_u16(buf + 1, (unsigned short)(n | ((unsigned short)(smap[n].light) << 12)));
        cmap[n].light = smap[n].light;

        for (m = n + 2, p = 3; m < min(n + 6 + 2, TILEX * TILEY); m += 2, p++) {
            put_u8(buf + p, smap[m].light | (smap[m - 1].light << 4));
            cmap[m].light = smap[m].light;
            cmap[m - 1].light = smap[m - 1].light;
        }
        to_client(*to, (unsigned char *)buf, 6);
        return 1;
    }
}

// check for any changed values in player data and send them to the client
void ViewSync::send_changes(Connection &c)
{
    int cn, n, in, p, lastn = -1;
    struct cplayer *cpl;
    struct cmap *cmap;
    struct cmap *smap;
    unsigned char buf[256] = {};

    cn = c.usnr;
    cpl = &c.cpl;
    cmap = c.cmap;
    smap = c.smap;

    if ((world.chars[cn].flags & CF_UPDATE) || (cn & 15) == (world.globals->ticker & 15)) {
        // cplayer - stats
        if (strcmp(cpl->name, world.chars[cn].name)) {
            buf[0] = SV_SETCHAR_NAME1;
            mcpy(buf + 1, world.chars[cn].name, 15);
            to_client(c, buf, 16);
            buf[0] = SV_SETCHAR_NAME2;
            mcpy(buf + 1, world.chars[cn].name + 15, 15);
            to_client(c, buf, 16);
            buf[0] = SV_SETCHAR_NAME3;
            mcpy(buf + 1, world.chars[cn].name + 30, 10);
            put_u32(buf + 11, world.chars[cn].temp);
            to_client(c, buf, 16);
            mcpy(cpl->name, world.chars[cn].name, 40);
        }
        if (cpl->mode != world.chars[cn].mode) {
            buf[0] = SV_SETCHAR_MODE;
            buf[1] = world.chars[cn].mode;
            to_client(c, buf, 2);

            cpl->mode = world.chars[cn].mode;
        }
        for (n = 0; n < 5; n++) {
            change_stat(c, cpl->attrib[n], world.chars[cn].attrib[n], SV_SETCHAR_ATTRIB, n);
        }

        change_power(c, cpl->hp, world.chars[cn].hp, SV_SETCHAR_HP);
        change_power(c, cpl->end, world.chars[cn].end, SV_SETCHAR_ENDUR);
        change_power(c, cpl->mana, world.chars[cn].mana, SV_SETCHAR_MANA);

        for (n = 0; n < 50; n++) {
            change_stat(c, cpl->skill[n], world.chars[cn].skill[n], SV_SETCHAR_SKILL, n);
        }

        for (n = 0; n < 40; n++) {
            if (cpl->item[n] != (in = world.chars[cn].item[n]) ||
                (!Character(cn).is_building() && world.items[in].flags & IF_UPDATE)) {
                buf[0] = SV_SETCHAR_ITEM;
                put_u32(buf + 1, n);
                if (in) {
                    if (Character(cn).is_building()) {
                        if (in & 0x40000000) {
                            switch (in & 0xfffffff) {
                            case MF_MOVEBLOCK:
                                put_s16(buf + 5, 47);
                                break;
                            case MF_SIGHTBLOCK:
                                put_s16(buf + 5, 83);
                                break;
                            case MF_INDOORS:
                                put_s16(buf + 5, 48);
                                break;
                            case MF_UWATER:
                                put_s16(buf + 5, 50);
                                break;
                            case MF_NOMONST:
                                put_s16(buf + 5, 51);
                                break;
                            case MF_BANK:
                                put_s16(buf + 5, 52);
                                break;
                            case MF_TAVERN:
                                put_s16(buf + 5, 53);
                                break;
                            case MF_NOMAGIC:
                                put_s16(buf + 5, 54);
                                break;
                            case MF_DEATHTRAP:
                                put_s16(buf + 5, 74);
                                break;
                            case MF_ARENA:
                                put_s16(buf + 5, 78);
                                break;
                            case MF_NOEXPIRE:
                                put_s16(buf + 5, 81);
                                break;
                            case MF_NOLAG:
                                put_s16(buf + 5, 49);
                                break;
                            default:
                                put_s16(buf + 5, 0);
                                break;
                            }
                            put_s16(buf + 7, 0);
                        } else if (in & 0x20000000) {
                            put_s16(buf + 5, in & 0xfffffff);
                            put_s16(buf + 7, 0);
                        } else {
                            put_s16(buf + 5, world.item_templates[in].sprite[0]);
                            put_s16(buf + 7, 0);
                        }
                    } else {
                        if (world.items[in].active) {
                            put_s16(buf + 5, world.items[in].sprite[1]);
                        } else {
                            put_s16(buf + 5, world.items[in].sprite[0]);
                        }
                        put_s16(buf + 7, world.items[in].placement);

                        world.items[in].flags &= ~IF_UPDATE;
                    }
                } else {
                    put_s16(buf + 5, 0);
                    put_s16(buf + 7, 0);
                }
                to_client(c, buf, 9);

                cpl->item[n] = in;
            }
        }

        for (n = 0; n < 20; n++) {
            if (cpl->worn[n] != (in = world.chars[cn].worn[n]) || (world.items[in].flags & IF_UPDATE)) {
                buf[0] = SV_SETCHAR_WORN;
                put_u32(buf + 1, n);
                if (in) {
                    if (world.items[in].active) {
                        put_s16(buf + 5, world.items[in].sprite[1]);
                    } else {
                        put_s16(buf + 5, world.items[in].sprite[0]);
                    }
                    put_s16(buf + 7, world.items[in].placement);
                } else {
                    put_s16(buf + 5, 0);
                    put_s16(buf + 7, 0);
                }
                to_client(c, buf, 9);

                cpl->worn[n] = in;
                world.items[in].flags &= ~IF_UPDATE;
            }
        }

        for (n = 0; n < 20; n++) {
            if (cpl->spell[n] != (in = world.chars[cn].spell[n]) ||
                ((unsigned int)cpl->active[n] != world.items[in].active * 16 / max(1u, world.items[in].duration)) ||
                (world.items[in].flags & IF_UPDATE)) {
                buf[0] = SV_SETCHAR_SPELL;
                put_u32(buf + 1, n);
                if (in) {
                    put_s16(buf + 5, world.items[in].sprite[1]);
                    put_s16(buf + 7, world.items[in].active * 16 / max(1u, world.items[in].duration));
                    cpl->spell[n] = in;
                    cpl->active[n] = (world.items[in].active * 16 / max(1u, world.items[in].duration));
                    world.items[in].flags &= ~IF_UPDATE;
                } else {
                    put_s16(buf + 5, 0);
                    put_s16(buf + 7, 0);
                    cpl->spell[n] = 0;
                    cpl->active[n] = 0;
                }
                to_client(c, buf, 9);
            }
        }

        if (cpl->citem != (in = world.chars[cn].citem) ||
            (!Character(cn).is_building() && !(in & 0x80000000) && world.items[in].flags & IF_UPDATE)) {
            buf[0] = SV_SETCHAR_OBJ;
            if (in & 0x80000000) {
                if ((in & 0x7fffffff) > 999999) {
                    put_s16(buf + 1, 121);
                } else if ((in & 0x7fffffff) > 99999) {
                    put_s16(buf + 1, 120);
                } else if ((in & 0x7fffffff) > 9999) {
                    put_s16(buf + 1, 41);
                } else if ((in & 0x7fffffff) > 999) {
                    put_s16(buf + 1, 40);
                } else if ((in & 0x7fffffff) > 99) {
                    put_s16(buf + 1, 39);
                } else if ((in & 0x7fffffff) > 9) {
                    put_s16(buf + 1, 38);
                } else {
                    put_s16(buf + 1, 37);
                }
                put_s16(buf + 3, 0);
            } else if (in) {
                if (Character(cn).is_building()) {
                    put_s16(buf + 1, 46);
                    put_s16(buf + 3, 0);
                } else {
                    if (world.items[in].active) {
                        put_s16(buf + 1, world.items[in].sprite[1]);
                    } else {
                        put_s16(buf + 1, world.items[in].sprite[0]);
                    }
                    put_s16(buf + 3, world.items[in].placement);

                    world.items[in].flags &= ~IF_UPDATE;
                }
            } else {
                put_s16(buf + 1, 0);
                put_s16(buf + 3, 0);
            }
            to_client(c, buf, 5);

            cpl->citem = in;
        }
    }

    if (cpl->a_hp != (world.chars[cn].a_hp + 500) / 1000) {
        buf[0] = SV_SETCHAR_AHP;
        put_u16(buf + 1, (unsigned short)((world.chars[cn].a_hp + 500) / 1000));
        to_client(c, buf, 3);

        cpl->a_hp = (world.chars[cn].a_hp + 500) / 1000;
    }

    if (cpl->a_end != (world.chars[cn].a_end + 500) / 1000) {
        buf[0] = SV_SETCHAR_AEND;
        put_u16(buf + 1, (unsigned short)((world.chars[cn].a_end + 500) / 1000));
        to_client(c, buf, 3);

        cpl->a_end = (world.chars[cn].a_end + 500) / 1000;
    }

    if (cpl->a_mana != (world.chars[cn].a_mana + 500) / 1000) {
        buf[0] = SV_SETCHAR_AMANA;
        put_u16(buf + 1, (unsigned short)((world.chars[cn].a_mana + 500) / 1000));
        to_client(c, buf, 3);

        cpl->a_mana = (world.chars[cn].a_mana + 500) / 1000;
    }

    if (cpl->dir != world.chars[cn].dir) {
        buf[0] = SV_SETCHAR_DIR;
        put_u8(buf + 1, world.chars[cn].dir);
        to_client(c, buf, 2);

        cpl->dir = world.chars[cn].dir;
    }

    if (cpl->points != world.chars[cn].points || cpl->points_tot != world.chars[cn].points_tot ||
        cpl->kindred != world.chars[cn].kindred) {
        buf[0] = SV_SETCHAR_PTS;
        put_u32(buf + 1, world.chars[cn].points);
        put_u32(buf + 5, world.chars[cn].points_tot);
        put_u32(buf + 9, world.chars[cn].kindred);
        to_client(c, buf, 13);

        cpl->points = world.chars[cn].points;
        cpl->points_tot = world.chars[cn].points_tot;
        cpl->kindred = world.chars[cn].kindred;
    }

    if (cpl->gold != world.chars[cn].gold || cpl->armor != world.chars[cn].armor ||
        cpl->weapon != world.chars[cn].weapon) {
        buf[0] = SV_SETCHAR_GOLD;
        put_u32(buf + 1, world.chars[cn].gold);
        put_u32(buf + 5, world.chars[cn].armor);
        put_u32(buf + 9, world.chars[cn].weapon);
        to_client(c, buf, 13);

        cpl->gold = world.chars[cn].gold;
        cpl->weapon = world.chars[cn].weapon;
        cpl->armor = world.chars[cn].armor;
    }

    if ((world.chars[cn].flags & CF_GOD) && (world.globals->ticker & 31) == 0) {
        buf[0] = SV_LOAD;
        put_u32(buf + 1, world.globals->load);
        to_client(c, buf, 5);
    }

    // cplayer - map

    if (cpl->x != world.chars[cn].x || cpl->y != world.chars[cn].y) {
        if (cpl->x == world.chars[cn].x - 1 && cpl->y == world.chars[cn].y) {
            buf[0] = SV_SCROLL_RIGHT;
            to_client(c, buf, 1);

            memmove(cmap, cmap + 1, sizeof(struct cmap) * (TILEX * TILEY - 1));
        } else if (cpl->x == world.chars[cn].x + 1 && cpl->y == world.chars[cn].y) {
            buf[0] = SV_SCROLL_LEFT;
            to_client(c, buf, 1);

            memmove(cmap + 1, cmap, sizeof(struct cmap) * (TILEX * TILEY - 1));
        } else if (cpl->x == world.chars[cn].x && cpl->y == world.chars[cn].y - 1) {
            buf[0] = SV_SCROLL_DOWN;
            to_client(c, buf, 1);

            memmove(cmap, cmap + TILEX, sizeof(struct cmap) * (TILEX * TILEY - TILEX));
        } else if (cpl->x == world.chars[cn].x && cpl->y == world.chars[cn].y + 1) {
            buf[0] = SV_SCROLL_UP;
            to_client(c, buf, 1);

            memmove(cmap + TILEX, cmap, sizeof(struct cmap) * (TILEX * TILEY - TILEX));
        } else if (cpl->x == world.chars[cn].x + 1 && cpl->y == world.chars[cn].y + 1) {
            buf[0] = SV_SCROLL_LEFTUP;
            to_client(c, buf, 1);

            memmove(cmap + TILEX + 1, cmap, sizeof(struct cmap) * (TILEX * TILEY - TILEX - 1));
        } else if (cpl->x == world.chars[cn].x + 1 && cpl->y == world.chars[cn].y - 1) {
            buf[0] = SV_SCROLL_LEFTDOWN;
            to_client(c, buf, 1);

            memmove(cmap, cmap + TILEX - 1, sizeof(struct cmap) * (TILEX * TILEY - TILEX + 1));
        } else if (cpl->x == world.chars[cn].x - 1 && cpl->y == world.chars[cn].y + 1) {
            buf[0] = SV_SCROLL_RIGHTUP;
            to_client(c, buf, 1);

            memmove(cmap + TILEX - 1, cmap, sizeof(struct cmap) * (TILEX * TILEY - TILEX + 1));
        } else if (cpl->x == world.chars[cn].x - 1 && cpl->y == world.chars[cn].y - 1) {
            buf[0] = SV_SCROLL_RIGHTDOWN;
            to_client(c, buf, 1);

            memmove(cmap, cmap + TILEX + 1, sizeof(struct cmap) * (TILEX * TILEY - TILEX - 1));
        }

        cpl->x = world.chars[cn].x;
        cpl->y = world.chars[cn].y;

        buf[0] = SV_SETORIGIN;
        put_s16(buf + 1, world.chars[cn].x - TMIDDLEX); //smap[0].x;
        put_s16(buf + 3, world.chars[cn].y - TMIDDLEY); //smap[0].y;
        to_client(c, buf, 5);
    }

    // light as special case which sends multiple tiles at once
    for (n = 0; n < TILEX * TILEY; n++) {
        if (cmap[n].light != smap[n].light) {
            int bp = 0, l, bl = 0, pe;
            static int (*lfunc[])(int, Connection *, struct cmap *, struct cmap *) = {cl_light_one, cl_light_three,
                                                                                      cl_light_seven, cl_light_26};

            for (l = 0; l < (int)(sizeof(lfunc) / sizeof(int *)); l++) {
                pe = lfunc[l](n, nullptr, cmap, smap);
                if (pe >= bp) {
                    bp = pe;
                    bl = l;
                }
            }

            lfunc[bl](n, &c, cmap, smap);
        }
    }

    // everything else
    //for (n=0; n<TILEX*TILEY; n++) {
    //      if (!fdiff(&cmap[n],&smap[n],sizeof(struct cmap))) continue;

    n = 0;
    while (1) {
        unsigned char *tmp;

        tmp = (unsigned char *)fdiff(cmap + n, smap + n,
                                     sizeof(struct cmap) * (TILEX * TILEY - n)); // find address of first difference
        if (!tmp) {
            break; // no difference found? then we're done
        }
        // calculate index of difference found
        n = (tmp - (unsigned char *)(cmap + n)) / sizeof(struct cmap) + n;

        //for (f=0; (n=c.changed_field[f])!=-1; f++) {
        if (n > lastn && n - lastn < 127) {
            buf[0] = SV_SETMAP | (n - lastn);
            buf[1] = 0;
            p = 2;
        } else {
            buf[0] = SV_SETMAP;
            buf[1] = 0;
            put_u16(buf + 2, (short)n);
            p = 4;
        }

        if (cmap[n].ba_sprite != smap[n].ba_sprite) {
            buf[1] |= 1;
            put_u16(buf + p, smap[n].ba_sprite);
            p += 2;
        }
        if (cmap[n].flags != smap[n].flags) {
            buf[1] |= 2;
            put_u32(buf + p, smap[n].flags);
            p += 4;
        }
        if (cmap[n].flags2 != smap[n].flags2) {
            buf[1] |= 4;
            put_u32(buf + p, smap[n].flags2);
            p += 4;
        }
        if (cmap[n].it_sprite != smap[n].it_sprite) {
            buf[1] |= 8;
            put_u16(buf + p, smap[n].it_sprite);
            p += 2;
        }
        if (cmap[n].it_status != smap[n].it_status &&
            it_base_status(cmap[n].it_status) != it_base_status(smap[n].it_status)) {
            buf[1] |= 16;
            put_u8(buf + p, smap[n].it_status);
            p += 1;
        }
        if (cmap[n].ch_sprite != smap[n].ch_sprite ||
            (cmap[n].ch_status != smap[n].ch_status &&
             ch_base_status(cmap[n].ch_status) != ch_base_status(smap[n].ch_status)) ||
            cmap[n].ch_status2 != smap[n].ch_status2) {
            buf[1] |= 32;
            put_u16(buf + p, smap[n].ch_sprite);
            p += 2;
            put_u8(buf + p, smap[n].ch_status);
            p += 1;
            put_u8(buf + p, smap[n].ch_status2);
            p += 1;
        }
        if (cmap[n].ch_speed != smap[n].ch_speed || cmap[n].ch_nr != smap[n].ch_nr || cmap[n].ch_id != smap[n].ch_id) {
            buf[1] |= 64;
            put_u16(buf + p, smap[n].ch_nr);
            p += 2;
            put_u16(buf + p, smap[n].ch_id);
            p += 2;
            put_u8(buf + p, smap[n].ch_speed);
            p += 1;
        }

        if (cmap[n].ch_proz != smap[n].ch_proz) {
            buf[1] |= 128;
            put_u8(buf + p, smap[n].ch_proz);
            p += 1;
        }

        if (buf[1]) // we found a change (no change found can happen since it_status & ch_status are not transmitted all the time)
        {
            to_client(c, buf, p);
            lastn = n;
        }
        mcpy(&cmap[n], &smap[n], sizeof(struct cmap));

        n++; // done with this field
        if (n >= TILEX * TILEY) {
            break; // finished?
        }
    }

    if (world.chars[cn].attack_cn != cpl->attack_cn || world.chars[cn].goto_x != cpl->goto_x ||
        world.chars[cn].goto_y != cpl->goto_y || world.chars[cn].misc_action != cpl->misc_action ||
        world.chars[cn].misc_target1 != cpl->misc_target1 || world.chars[cn].misc_target2 != cpl->misc_target2) {
        buf[0] = SV_SETTARGET;
        /* cpl keeps the 16-bit values sent (as the old chained casts did) */
        put_u16(buf + 1, world.chars[cn].attack_cn);
        cpl->attack_cn = get_u16(buf + 1);
        put_u16(buf + 3, world.chars[cn].goto_x);
        cpl->goto_x = get_u16(buf + 3);
        put_u16(buf + 5, world.chars[cn].goto_y);
        cpl->goto_y = get_u16(buf + 5);
        put_u16(buf + 7, world.chars[cn].misc_action);
        cpl->misc_action = get_u16(buf + 7);
        put_u16(buf + 9, world.chars[cn].misc_target1);
        cpl->misc_target1 = get_u16(buf + 9);
        put_u16(buf + 11, world.chars[cn].misc_target2);
        cpl->misc_target2 = get_u16(buf + 11);
        to_client(c, buf, 13);
    }
}

static void inline empty_field(struct cmap *smap, int n)
{
    smap[n].ba_sprite = SPR_EMPTY;
    smap[n].flags = 0;
    smap[n].flags2 = 0;
    smap[n].light = 0;

    smap[n].ch_sprite = 0;
    smap[n].ch_status = 0;
    smap[n].ch_status2 = 0;
    smap[n].ch_speed = 0;
    smap[n].ch_nr = 0;
    smap[n].ch_id = 0;
    smap[n].ch_proz = 0;

    smap[n].it_sprite = 0;
    smap[n].it_status = 0;
}

/* static int inline tmp_vis(int x,int y)
   {
        int in;

        if (world.map[x+y*MAPX].flags&MF_SIGHTBLOCK) return 0;
        if ((in=world.map[x+y*MAPX].it) && (world.items[in].flags&IF_SIGHTBLOCK)) return 0;
        if (world.map[x+y*MAPX].ch) return 0;

        return 1;
   }

   static int tmp_see(int frx,int fry,int tox,int toy)
   {
        long long fx,fy,tx,ty,x,y;
        long long dx,dy,panic=0;
        //long long visi=16384;

        x=fx=(((long long)(frx))<<16)+32768; y=fy=(((long long)(fry))<<16)+32768;
        tx=(((long long)(tox))<<16)+32768; ty=(((long long)(toy))<<16)+32768;

        dx=tox-frx;
        dy=toy-fry;

        if (!dx && !dy) return 65536;

        if (abs(dx)>abs(dy)) { dy*=65536; dy/=abs(dx); if (dx>0) dx=65536; else dx=-65536; }
        else { dx*=65536; dx/=abs(dy); if (dy>0) dy=65536; else dy=-65536; }

        while (1) {
                x+=dx; y+=dy;
                if ((x>>16)==(tx>>16) && (y>>16)==(ty>>16)) return 65536; //return visi;
                //if (!tmp_vis(x>>16,y>>16)) visi-=abs(32768-(x&0xffff))+abs(32768-(y&0xffff));
                //if (visi<0) return 0;

                if (!tmp_vis(x>>16,y>>16)) return 0;

                if (panic++>25) {
                        xlog("f=%d,%d t=%d,%d (%d,%d) d=%d,%d",(int)(fx>>16),(int)(fy>>16),(int)(tx>>16),(int)(ty>>16),(int)(x>>16),(int)(y>>16),(int)dx,(int)dy);
                        return 1;
                }
        }
   }


   static int tmp_see1(int frx,int fry,int tox,int toy)
   {
        long long fx,fy,tx,ty,x,y;
        long long dx,dy,panic=0;

        x=fx=(((long long)(frx))<<16)+60000; y=fy=(((long long)(fry))<<16)+60000;
        tx=(((long long)(tox))<<16)+60000; ty=(((long long)(toy))<<16)+60000;

        dx=tox-frx;
        dy=toy-fry;

        if (!dx && !dy) return 1;

        if (abs(dx)>abs(dy)) { dy*=65536; dy/=abs(dx); if (dx>0) dx=65536; else dx=-65536; }
        else { dx*=65536; dx/=abs(dy); if (dy>0) dy=65536; else dy=-65536; }

        while (1) {
                x+=dx; y+=dy;
                if ((x>>16)==(tx>>16) && (y>>16)==(ty>>16)) return 1;
                if (!tmp_vis(x>>16,y>>16)) return 0;

                if (panic++>25) {
                        xlog("f=%d,%d t=%d,%d (%d,%d) d=%d,%d",(int)(fx>>16),(int)(fy>>16),(int)(tx>>16),(int)(ty>>16),(int)(x>>16),(int)(y>>16),(int)dx,(int)dy);
                        return 1;
                }
        }
   }

   static int tmp_see2(int frx,int fry,int tox,int toy)
   {
        long long fx,fy,tx,ty,x,y;
        long long dx,dy,panic=0;

        x=fx=(((long long)(frx))<<16)+5000; y=fy=(((long long)(fry))<<16)+5000;
        tx=(((long long)(tox))<<16)+5000; ty=(((long long)(toy))<<16)+5000;

        dx=tox-frx;
        dy=toy-fry;

        if (!dx && !dy) return 1;

        if (abs(dx)>abs(dy)) { dy*=65536; dy/=abs(dx); if (dx>0) dx=65536; else dx=-65536; }
        else { dx*=65536; dx/=abs(dy); if (dy>0) dy=65536; else dy=-65536; }

        while (1) {
                x+=dx; y+=dy;
                if ((x>>16)==(tx>>16) && (y>>16)==(ty>>16)) return 1;
                if (!tmp_vis(x>>16,y>>16)) return 0;

                if (panic++>25) {
                        xlog("f=%d,%d t=%d,%d (%d,%d) d=%d,%d",(int)(fx>>16),(int)(fy>>16),(int)(tx>>16),(int)(ty>>16),(int)(x>>16),(int)(y>>16),(int)dx,(int)dy);
                        return 1;
                }
        }
   }*/

#define YSCUT 3 //3
#define YECUT 1 //1
#define XSCUT 2 //2
#define XECUT 2 //2

void ViewSync::update_complete(Connection &c)
{
    int cn, co, light, tmp, visible, infra = 0;
    int x, y, n, m;
    int ys, ye, xs, xe;
    unsigned char do_all = 0;
    struct cmap *smap;

    cn = c.usnr;
    smap = c.smap;

    ys = world.chars[cn].y - (TILEY / 2) + YSCUT;
    ye = world.chars[cn].y + (TILEY / 2) - YECUT;
    xs = world.chars[cn].x - (TILEX / 2) + XSCUT;
    xe = world.chars[cn].x + (TILEX / 2) - XECUT;

    // trigger recomputation of visibility map
    game().visibility.can_see(Character(cn), world.chars[cn].x, world.chars[cn].y, world.chars[cn].x + 1,
                              world.chars[cn].y + 1, 16);
    const Visibility::View &view = game().visibility.view(Character(cn));

    // check if visibility changed
    if (c.vx != view.x || c.vy != view.y || mcmp(c.visi, view.vis, 40 * 40)) {
        mcpy(c.visi, view.vis, 40 * 40);
        c.vx = view.x;
        c.vy = view.y;
        do_all = 1;
    }

    if (Character(cn).is_building()) {
        do_all = 1;
    }

    for (n = YSCUT * TILEX + XSCUT, m = xs + ys * MAPX, y = ys; y < ye;
         y++, m += MAPX - TILEX + XSCUT + XECUT, n += XSCUT + XECUT) {
        for (x = xs; x < xe; x++, n++, m++) {
            // above the map's first row or below its last there is nothing to compare
            // with (the old code read past the map there; left and right of it, m is
            // a tile of the next or previous row, and the legacy compare stays)
            if (m < 0 || m >= MAPX * MAPY) {
                empty_field(smap, n);
                continue;
            }
            if (do_all || world.map[m].it || world.map[m].ch ||
                mcmp(&c.xmap[n], &world.map[m], sizeof(struct map))) // any change on map data?
            {
                mcpy(&c.xmap[n], &world.map[m], sizeof(struct map)); // remember changed values
            } else {
                continue;
            }

            //c.changed_field[p++]=n;

            // field outside of map? then display empty one.
            if (x < 0 || y < 0 || x >= MAPX || y >= MAPY) {
                empty_field(smap, n);
                continue;
            }

            // calculate light
            tmp = Tile(m).daylight();

            light = max(world.map[m].light, tmp);
            light = Character(cn).light_seen(light);
            if (light <= 5 && (world.chars[cn].flags & CF_INFRARED)) {
                infra = 1;
            } else {
                infra = 0;
            }

            // everybody sees himself
            if (light == 0 && world.map[m].ch == (unsigned int)cn) {
                light = 1;
            }

            // no light, nothing visible
            if (light == 0) {
                empty_field(smap, n);
                continue;
            }

            // --- Begin of Flags -----
            smap[n].flags = 0;

            if (world.map[m].flags & (MF_GFX_INJURED | MF_GFX_INJURED1 | MF_GFX_INJURED2 | MF_GFX_DEATH | MF_GFX_TOMB |
                                      MF_GFX_EMAGIC | MF_GFX_GMAGIC | MF_GFX_CMAGIC | MF_UWATER)) {
                if (world.map[m].flags & MF_GFX_INJURED) {
                    smap[n].flags |= INJURED;
                }
                if (world.map[m].flags & MF_GFX_INJURED1) {
                    smap[n].flags |= INJURED1;
                }
                if (world.map[m].flags & MF_GFX_INJURED2) {
                    smap[n].flags |= INJURED2;
                }

                if (world.map[m].flags & MF_GFX_DEATH) {
                    smap[n].flags |= (world.map[m].flags & MF_GFX_DEATH) >> 23;
                }
                if (world.map[m].flags & MF_GFX_TOMB) {
                    smap[n].flags |= (world.map[m].flags & MF_GFX_TOMB) >> 23;
                }
                if (world.map[m].flags & MF_GFX_EMAGIC) {
                    smap[n].flags |= (world.map[m].flags & MF_GFX_EMAGIC) >> 23;
                }
                if (world.map[m].flags & MF_GFX_GMAGIC) {
                    smap[n].flags |= (world.map[m].flags & MF_GFX_GMAGIC) >> 23;
                }
                if (world.map[m].flags & MF_GFX_CMAGIC) {
                    smap[n].flags |= (world.map[m].flags & MF_GFX_CMAGIC) >> 23;
                }

                if (world.map[m].flags & MF_UWATER) {
                    smap[n].flags |= UWATER;
                }
            }

            if (infra) {
                smap[n].flags |= INFRARED;
            }

            if (Character(cn).is_building()) {
                smap[n].flags2 = (unsigned int)world.map[m].flags;
            } else {
                smap[n].flags2 = 0;
            }

            tmp = (x - world.chars[cn].x + 20) + (y - world.chars[cn].y + 20) * 40;

            if (view.vis[tmp + 0 + 0] || view.vis[tmp + 0 + 40] || view.vis[tmp + 0 - 40] || view.vis[tmp + 1 + 0] ||
                view.vis[tmp + 1 + 40] || view.vis[tmp + 1 - 40] || view.vis[tmp - 1 + 0] || view.vis[tmp - 1 + 40] ||
                view.vis[tmp - 1 - 40]) {
                visible = 1;
            } else {
                visible = 0;
            }

            if (!visible) {
                smap[n].flags |= INVIS;
            }

            // --- End of Flags ----- - more flags set in character part further down

            // --- Begin of Light -----
            if (light > 64) {
                smap[n].light = 0;
            } else if (light > 52) {
                smap[n].light = 1;
            } else if (light > 40) {
                smap[n].light = 2;
            } else if (light > 32) {
                smap[n].light = 3;
            } else if (light > 28) {
                smap[n].light = 4;
            } else if (light > 24) {
                smap[n].light = 5;
            } else if (light > 20) {
                smap[n].light = 6;
            } else if (light > 16) {
                smap[n].light = 7;
            } else if (light > 14) {
                smap[n].light = 8;
            } else if (light > 12) {
                smap[n].light = 9;
            } else if (light > 10) {
                smap[n].light = 10;
            } else if (light > 8) {
                smap[n].light = 11;
            } else if (light > 6) {
                smap[n].light = 12;
            } else if (light > 4) {
                smap[n].light = 13;
            } else if (light > 2) {
                smap[n].light = 14;
            } else {
                smap[n].light = 15;
            }
            // --- End of Flags -----

            // --- Begin of ba_sprite  -----
            smap[n].ba_sprite = world.map[m].sprite;
            // --- End of ba_sprite -----

            // --- Begin of Character ----- - also sets flags
            if (visible && (co = world.map[m].ch) != 0 && (tmp = Character(cn).sees(Character(co))) != 0) {
                if (!world.chars[co].sprite_override) {
                    smap[n].ch_sprite = world.chars[co].sprite;
                } else {
                    smap[n].ch_sprite = world.chars[co].sprite_override;
                }
                smap[n].ch_status = world.chars[co].status;
                smap[n].ch_status2 = world.chars[co].status2;
                smap[n].ch_speed = world.chars[co].speed;
                smap[n].ch_nr = co;
                smap[n].ch_id = (unsigned short)Character(co).identity();
                if (tmp <= 75 && world.chars[co].hp[5] > 0) {
                    smap[n].ch_proz = ((world.chars[co].a_hp + 5) / 10) / world.chars[co].hp[5];
                } else {
                    smap[n].ch_proz = 0;
                }
                smap[n].flags |= ISCHAR;
                if (world.chars[co].stunned) {
                    smap[n].flags |= STUNNED;
                }
                if (world.chars[co].flags & CF_STONED) {
                    smap[n].flags |= STUNNED | STONED;
                }
            } else {
                smap[n].ch_sprite = 0;
                smap[n].ch_status = 0;
                smap[n].ch_status2 = 0;
                smap[n].ch_speed = 0;
                smap[n].ch_nr = 0;
                smap[n].ch_id = 0;
                smap[n].ch_proz = 0;
            }
            // --- End of Character -----

            // --- Begin of Item -----
            if (world.map[m].fsprite) {
                smap[n].it_sprite = world.map[m].fsprite;
                smap[n].it_status = 0;
            } else if ((co = world.map[m].it) != 0 && (!(world.items[co].flags & (IF_TAKE | IF_HIDDEN)) ||
                                                       (visible && Character(cn).sees(Item(co))))) {
                if (world.items[co].active) {
                    smap[n].it_sprite = world.items[co].sprite[1];
                    smap[n].it_status = world.items[co].status[1];
                } else {
                    smap[n].it_sprite = world.items[co].sprite[0];
                    smap[n].it_status = world.items[co].status[0];
                }
                if ((world.items[co].flags & IF_LOOK) || (world.items[co].flags & IF_LOOKSPECIAL)) {
                    smap[n].flags |= ISITEM;
                }
                if (!(world.items[co].flags & IF_TAKE) && world.items[co].flags & (IF_USE | IF_USESPECIAL)) {
                    smap[n].flags |= ISUSABLE;
                }
            } else {
                smap[n].it_sprite = 0;
                smap[n].it_status = 0;
            }
            // --- Begin of Item -----
        }
    }
    //c.changed_field[p++]=-1;

    c.vx = view.x;
    c.vy = view.y;
}

#define YSCUTF (YSCUT + 3) //3
#define YECUTF (YECUT)     //1
#define XSCUTF (XSCUT)     //2
#define XECUTF (XECUT + 3) //2

void ViewSync::update_fast(Connection &c)
{
    int cn, co, light, tmp, visible, infra = 0;
    int x, y, n, m;
    int ys, ye, xs, xe;
    unsigned char do_all = 0;
    struct cmap *smap;

    cn = c.usnr;
    smap = c.smap;

    ys = world.chars[cn].y - (TILEY / 2) + YSCUTF;
    ye = world.chars[cn].y + (TILEY / 2) - YECUTF;
    xs = world.chars[cn].x - (TILEX / 2) + XSCUTF;
    xe = world.chars[cn].x + (TILEX / 2) - XECUTF;

    // trigger recomputation of visibility map
    game().visibility.can_see(Character(cn), world.chars[cn].x, world.chars[cn].y, world.chars[cn].x + 1,
                              world.chars[cn].y + 1, 16);
    const Visibility::View &view = game().visibility.view(Character(cn));

    // check if visibility changed
    if (c.vx != view.x || c.vy != view.y || mcmp(c.visi, view.vis, 40 * 40)) {
        mcpy(c.visi, view.vis, 40 * 40);
        c.vx = view.x;
        c.vy = view.y;
        do_all = 1;
    }

    if (Character(cn).is_building()) {
        do_all = 1;
    }

    for (n = YSCUTF * TILEX + XSCUTF, m = xs + ys * MAPX, y = ys; y < ye;
         y++, m += MAPX - TILEX + XSCUTF + XECUTF, n += XSCUTF + XECUTF) {
        for (x = xs; x < xe; x++, n++, m++) {
            // above the map's first row or below its last there is nothing to compare
            // with (the old code read past the map there; left and right of it, m is
            // a tile of the next or previous row, and the legacy compare stays)
            if (m < 0 || m >= MAPX * MAPY) {
                empty_field(smap, n);
                continue;
            }
            if (do_all || world.map[m].it || world.map[m].ch ||
                mcmp(&c.xmap[n], &world.map[m], sizeof(struct map))) // any change on map data?
            {
                mcpy(&c.xmap[n], &world.map[m], sizeof(struct map)); // remember changed values
            } else {
                continue;
            }

            // field outside of map? then display empty one.
            if (x < 0 || y < 0 || x >= MAPX || y >= MAPY) {
                empty_field(smap, n);
                continue;
            }

            // calculate light
            tmp = Tile(m).daylight();

            light = max(world.map[m].light, tmp);
            light = Character(cn).light_seen(light);
            if (light <= 5 && (world.chars[cn].flags & CF_INFRARED)) {
                infra = 1;
            } else {
                infra = 0;
            }

            // everybody sees himself
            if (light == 0 && world.map[m].ch == (unsigned int)cn) {
                light = 1;
            }

            // no light, nothing visible
            if (light == 0) {
                empty_field(smap, n);
                continue;
            }

            // Flags
            smap[n].flags = 0;
            smap[n].flags2 = 0;

            if (world.map[m].flags & (MF_GFX_INJURED | MF_GFX_INJURED1 | MF_GFX_INJURED2 | MF_GFX_DEATH | MF_GFX_TOMB |
                                      MF_GFX_EMAGIC | MF_GFX_GMAGIC | MF_GFX_CMAGIC)) {
                if (world.map[m].flags & MF_GFX_INJURED) {
                    smap[n].flags |= INJURED;
                }
                if (world.map[m].flags & MF_GFX_INJURED1) {
                    smap[n].flags |= INJURED1;
                }
                if (world.map[m].flags & MF_GFX_INJURED2) {
                    smap[n].flags |= INJURED2;
                }

                if (world.map[m].flags & MF_GFX_DEATH) {
                    smap[n].flags |= (world.map[m].flags & MF_GFX_DEATH) >> 23;
                }
                if (world.map[m].flags & MF_GFX_TOMB) {
                    smap[n].flags |= (world.map[m].flags & MF_GFX_TOMB) >> 23;
                }
                if (world.map[m].flags & MF_GFX_EMAGIC) {
                    smap[n].flags |= (world.map[m].flags & MF_GFX_EMAGIC) >> 23;
                }
                if (world.map[m].flags & MF_GFX_GMAGIC) {
                    smap[n].flags |= (world.map[m].flags & MF_GFX_GMAGIC) >> 23;
                }
                if (world.map[m].flags & MF_GFX_CMAGIC) {
                    smap[n].flags |= (world.map[m].flags & MF_GFX_CMAGIC) >> 23;
                }
            }

            if (world.map[m].flags & MF_UWATER) {
                smap[n].flags |= UWATER;
            }

            if (infra) {
                smap[n].flags |= INFRARED;
            }

            if (Character(cn).is_building()) {
                smap[n].flags2 = (unsigned int)world.map[m].flags;
            }

            tmp = (x - world.chars[cn].x + 20) + (y - world.chars[cn].y + 20) * 40;

            if (view.vis[tmp + 0 + 0] || view.vis[tmp + 0 + 40] || view.vis[tmp + 0 - 40] || view.vis[tmp + 1 + 0] ||
                view.vis[tmp + 1 + 40] || view.vis[tmp + 1 - 40] || view.vis[tmp - 1 + 0] || view.vis[tmp - 1 + 40] ||
                view.vis[tmp - 1 - 40]) {
                visible = 1;
            } else {
                visible = 0;
            }

            if (!visible) {
                smap[n].flags |= INVIS;
            }

            if (light > 64) {
                smap[n].light = 0;
            } else if (light > 52) {
                smap[n].light = 1;
            } else if (light > 40) {
                smap[n].light = 2;
            } else if (light > 32) {
                smap[n].light = 3;
            } else if (light > 28) {
                smap[n].light = 4;
            } else if (light > 24) {
                smap[n].light = 5;
            } else if (light > 20) {
                smap[n].light = 6;
            } else if (light > 16) {
                smap[n].light = 7;
            } else if (light > 14) {
                smap[n].light = 8;
            } else if (light > 12) {
                smap[n].light = 9;
            } else if (light > 10) {
                smap[n].light = 10;
            } else if (light > 8) {
                smap[n].light = 11;
            } else if (light > 6) {
                smap[n].light = 12;
            } else if (light > 4) {
                smap[n].light = 13;
            } else if (light > 2) {
                smap[n].light = 14;
            } else {
                smap[n].light = 15;
            }

            // background
            smap[n].ba_sprite = world.map[m].sprite;

            // character
            if (visible && (co = world.map[m].ch) != 0 && (tmp = Character(cn).sees(Character(co))) != 0) {
                if (!world.chars[co].sprite_override) {
                    smap[n].ch_sprite = world.chars[co].sprite;
                } else {
                    smap[n].ch_sprite = world.chars[co].sprite_override;
                }
                smap[n].ch_status = world.chars[co].status;
                smap[n].ch_status2 = world.chars[co].status2;
                smap[n].ch_speed = world.chars[co].speed;
                smap[n].ch_nr = co;
                smap[n].ch_id = (unsigned short)Character(co).identity();
                if (tmp <= 75 && world.chars[co].hp[5] > 0) {
                    smap[n].ch_proz = ((world.chars[co].a_hp + 5) / 10) / world.chars[co].hp[5];
                } else {
                    smap[n].ch_proz = 0;
                }
                smap[n].flags |= ISCHAR;
                if (world.chars[co].stunned) {
                    smap[n].flags |= STUNNED;
                }
                if (world.chars[co].flags & CF_STONED) {
                    smap[n].flags |= STUNNED | STONED;
                }
            } else {
                smap[n].ch_sprite = 0;
                smap[n].ch_status = 0;
                smap[n].ch_status2 = 0;
                smap[n].ch_speed = 0;
                smap[n].ch_nr = 0;
                smap[n].ch_id = 0;
                smap[n].ch_proz = 0;
            }

            // item
            if (world.map[m].fsprite) {
                smap[n].it_sprite = world.map[m].fsprite;
                smap[n].it_status = 0;
            } else if ((co = world.map[m].it) != 0 && (!(world.items[co].flags & (IF_TAKE | IF_HIDDEN)) ||
                                                       (visible && Character(cn).sees(Item(co))))) {
                if (world.items[co].active) {
                    smap[n].it_sprite = world.items[co].sprite[1];
                    smap[n].it_status = world.items[co].status[1];
                } else {
                    smap[n].it_sprite = world.items[co].sprite[0];
                    smap[n].it_status = world.items[co].status[0];
                }
                if ((world.items[co].flags & IF_LOOK) || (world.items[co].flags & IF_LOOKSPECIAL)) {
                    smap[n].flags |= ISITEM;
                }
                if (!(world.items[co].flags & IF_TAKE) && world.items[co].flags & (IF_USE | IF_USESPECIAL)) {
                    smap[n].flags |= ISUSABLE;
                }
            } else {
                smap[n].it_sprite = 0;
                smap[n].it_status = 0;
            }
        }
    }
    c.vx = view.x;
    c.vy = view.y;
}

void ViewSync::clear_all(void)
{
    int n;

    for (n = 1; n < MAXPLAYER; n++) {
        bzero(game().net.connection(n).smap, sizeof(game().net.connection(n).smap));
        game().net.connection(n).vx = 0; // force do_all in update()
    }
}

void ViewSync::update(Connection &c)
{
    if (world.globals->load_avg > 8000 && speed_mode_ == 0 && (world.globals->flags & GF_SPEEDY)) {
        speed_mode_ = 1;
        clear_all();
        game().announcer.announce(Character(), Character(), "Entered speed savings mode. Display will be imperfect.\n");
    }
    if ((!(world.globals->flags & GF_SPEEDY) || world.globals->load_avg < 6500) && speed_mode_ != 0) {
        speed_mode_ = 0;
        game().announcer.announce(Character(), Character(), "Left speed savings mode.\n");
    }

    if (speed_mode_ == 0) {
        update_complete(c);
    } else {
        update_fast(c);
    }
}
