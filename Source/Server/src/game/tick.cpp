/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#ifdef ONLINE
#include <crypt.h>
#endif

#define TMIDDLEX (TILEX / 2)
#define TMIDDLEY (TILEY / 2)

#include "app/game.h"
#include "core/server.h"
#include "game/shop.h"
#include "game/depot.h"
#include "storage/storage.h"

static const char intro_msg1[] = {
        "Welcome to openMerc, based on the Mercenaries of Astonia engine by Daniel Brockhaus, my friend!\n"};
static const char intro_msg2[] = {"May your visit here be... interesting.\n"};

static const char intro_msg3[] = {"\n"};
static const char intro_msg4[] = {"Use #help (or /help) to get a listing of the text commands.\n"};
//static char intro_msg4[]={"WARNING: Lag scrolls will only work if used not later than four minutes after lagging out!\n"};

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

static char secret[257] = {"\
Ifhjf64hH8sa,-#39ddj843tvxcv0434dvsdc40G#34Trefc349534Y5#34trecerr943\
5#erZt#eA534#5erFtw#Trwec,9345mwrxm gerte-534lMIZDN(/dn8sfn8&DBDB/D&s\
8efnsd897)DDzD'D'D''Dofs,t0943-rg-gdfg-gdf.t,e95.34u.5retfrh.wretv.56\
9v4#asf.59m(D)/ND/DDLD;gd+dsa,fw9r,x  OD(98snfsfa"};

unsigned int xcrypt(unsigned int val)
{
    unsigned int res = 0;

    res += (unsigned int)(secret[val & 255]);
    res += (unsigned int)(secret[(val >> 8) & 255]) << 8;
    res += (unsigned int)(secret[(val >> 16) & 255]) << 16;
    res += (unsigned int)(secret[(val >> 24) & 255]) << 24;

    res ^= 0x5a7ce52e;

    return res;
}

void plr_challenge_newlogin(int nr)
{
    unsigned char buf[16] = {};
    int tmp;

    tmp = RANDOM(0x3fffffff);
    if (tmp == 0) {
        tmp = 42;
    }

    player[nr].challenge = tmp;
    player[nr].state = LoginState::new_challenge;
    player[nr].lasttick = world.globals->ticker;

    buf[0] = SV_CHALLENGE;
    put_u32(buf + 1, tmp);

    csend(nr, buf, 16);

    game().motd.send(nr);
}

void plr_challenge_login(int nr)
{
    unsigned char buf[16] = {};
    int tmp, cn;

    plog(nr, "challenge_login");

    tmp = RANDOM(0x3fffffff);
    if (tmp == 0) {
        tmp = 42;
    }

    player[nr].challenge = tmp;
    player[nr].state = LoginState::login_challenge;
    player[nr].lasttick = world.globals->ticker;

    buf[0] = SV_CHALLENGE;
    put_u32(buf + 1, tmp);

    csend(nr, buf, 16);

    cn = get_u32(player[nr].inbuf + 1);
    if (cn < 1 || cn >= MAXCHARS) {
        plog(nr, "sent wrong cn %d in challenge login", cn);
        plr_logout(0, nr, LO_CHALLENGE);
        return;
    }
    player[nr].usnr = cn;
    player[nr].pass1 = get_u32(player[nr].inbuf + 5);
    player[nr].pass2 = get_u32(player[nr].inbuf + 9);

    game().motd.send(nr);
}

void plr_challenge(int nr)
{
    unsigned int tmp;

    tmp = get_u32(player[nr].inbuf + 1);
    player[nr].version = get_u32(player[nr].inbuf + 5);
    player[nr].race = get_u32(player[nr].inbuf + 9);

    if (tmp != xcrypt(player[nr].challenge)) {
        plog(nr, "Challenge failed");
        plr_logout(player[nr].usnr, nr, LO_CHALLENGE);
        return;
    }
    switch (player[nr].state) {
    case LoginState::new_challenge:
        player[nr].state = LoginState::newlogin;
        player[nr].lasttick = world.globals->ticker;
        break;
    case LoginState::login_challenge:
        player[nr].state = LoginState::login;
        player[nr].lasttick = world.globals->ticker;
        break;
    case LoginState::challenge:
        player[nr].state = LoginState::normal;
        player[nr].lasttick = world.globals->ticker;
        player[nr].ltick = 0;
        break;
    default:
        plog(nr, "Challenge reply at unexpected state");
    }

    plog(nr, "Challenge ok");
}

void plr_perf_report(int nr)
{
    [[maybe_unused]] int ticksize, _idle, skip; // fields of the client's perf report (debug log below is disabled)
                                                //      float kbps;

    ticksize = get_u16(player[nr].inbuf + 1);
    skip = get_u16(player[nr].inbuf + 3);
    _idle = get_u16(player[nr].inbuf + 5);
    //      kbps=*(float *)(player[nr].inbuf+7);

    player[nr].lasttick = world.globals->ticker; // update timeout

    //      plog(nr,"ticksize=%3d, %2d%% skip, %2d%% idle, %2.2fkBps",
    //              ticksize,skip,_idle,kbps);

    /*      cn=player[nr].usnr;
        if (cn) {
                chlog(cn,"HP=%d/%d End=%d/%d, Mana=%d/%d, Exp=%d/%d, TS=%d, SK=%d%% ID=%d%%",
                        world.chars[cn].a_hp/1000,world.chars[cn].hp[5],
                        world.chars[cn].a_end/1000,world.chars[cn].end[5],
                        world.chars[cn].a_mana/1000,world.chars[cn].mana[5],
                        world.chars[cn].points,world.chars[cn].points_tot,
                        ticksize,skip,_idle);
        }*/
}

void plr_unique(int nr)
{
    char buf[16] = {};

    player[nr].unique = get_u64(player[nr].inbuf + 1);
    plog(nr, "received unique %llX", player[nr].unique);

    if (!player[nr].unique) {
        world.globals->unique++;
        player[nr].unique = world.globals->unique;

        buf[0] = SV_UNIQUE;
        put_u64(buf + 1, player[nr].unique);
        xsend(nr, (unsigned char *)buf, 9);

        plog(nr, "sent unique %llX", player[nr].unique);
    }
}

void plr_passwd(int nr)
{
    int n, hash;

    memcpy(player[nr].passwd, player[nr].inbuf + 1, 15);
    player[nr].passwd[15] = 0;

    for (n = hash = 0; n < 15 && player[nr].passwd[n]; n++) {
        hash ^= (player[nr].passwd[n] << (n * 2));
    }

    plog(nr, "Received passwd hash %u", hash);
}

void plr_cmd_move(int nr)
{
    int x, y;
    int cn;

    x = get_u16(player[nr].inbuf + 1);
    y = get_u16(player[nr].inbuf + 3);

    cn = player[nr].usnr;

    world.chars[cn].attack_cn = 0;
    world.chars[cn].goto_x = x;
    world.chars[cn].goto_y = y;
    world.chars[cn].misc_action = 0;
    world.chars[cn].cerrno = 0;
    world.chars[cn].data[CHD_FOLLOWSUSPEND] = world.globals->ticker;
}

void plr_cmd_reset(int nr)
{
    int cn;

    cn = player[nr].usnr;

    world.chars[cn].use_nr = 0;
    world.chars[cn].skill_nr = 0;
    world.chars[cn].attack_cn = 0;
    world.chars[cn].goto_x = 0;
    world.chars[cn].goto_y = 0;
    world.chars[cn].misc_action = 0;
    world.chars[cn].cerrno = 0;
    world.chars[cn].data[CHD_FOLLOWSUSPEND] = world.globals->ticker;
}

void plr_cmd_turn(int nr)
{
    int x, y;
    int cn;

    x = get_u16(player[nr].inbuf + 1);
    y = get_u16(player[nr].inbuf + 3);

    cn = player[nr].usnr;

    if (IS_BUILDING(cn) && x < MAPX && y < MAPY) { // the tile's values, if it is on the map
        Character(cn).log(3, "x=%d, y=%d, m=%d,light=%d, indoors=%lld, dlight=%d.\n", x, y, x + y * MAPX,
                          world.map[x + y * MAPX].light, world.map[x + y * MAPX].flags & MF_INDOORS,
                          world.map[x + y * MAPX].dlight);

        Character(cn).log(3, "ch=%d, to_ch=%d, it=%d.\n", world.map[x + y * MAPX].ch, world.map[x + y * MAPX].to_ch,
                          world.map[x + y * MAPX].it);
        Character(cn).log(3, "flags=%04X %04X\n", (unsigned int)(world.map[x + y * MAPX].flags >> 32),
                          (unsigned int)(world.map[x + y * MAPX].flags & 0xFFFF));

        Character(cn).log(3, "sprite=%d, fsprite=%d\n", world.map[x + y * MAPX].sprite,
                          world.map[x + y * MAPX].fsprite);
    }

    world.chars[cn].attack_cn = 0;
    world.chars[cn].goto_x = 0;
    world.chars[cn].misc_action = DR_TURN;
    world.chars[cn].misc_target1 = x;
    world.chars[cn].misc_target2 = y;
    world.chars[cn].cerrno = 0;
    world.chars[cn].data[CHD_FOLLOWSUSPEND] = world.globals->ticker;
}

// inventory manipulation... moves citem from/to item or worn - will be done at once
void plr_cmd_inv(int nr)
{
    int what, n, tmp, cn, in, co;

    cn = player[nr].usnr;

    what = get_u32(player[nr].inbuf + 1);
    n = get_u32(player[nr].inbuf + 5);
    co = get_u32(player[nr].inbuf + 9);
    if (co < 1 || co >= MAXCHARS) {
        co = 0;
    }

    if (what == 0) // normal inventory
    {
        if (n < 0 || n > 39) {
            return; // sanity check
        }
        if (world.chars[cn].stunned) {
            return;
        }

        tmp = world.chars[cn].item[n];

        if (IS_SANEITEM(tmp) && world.items[tmp].temp == IT_LAGSCROLL) {
            return;
        }

        Character(cn).update();
        if (world.chars[cn].citem & 0x80000000) {
            tmp = world.chars[cn].citem & 0x7fffffff;
            if (tmp > 0) {
                world.chars[cn].gold += tmp;
            }
            world.chars[cn].citem = 0;
            return;
        } else {
            if (!IS_BUILDING(cn)) {
                world.chars[cn].item[n] = world.chars[cn].citem;
            } else {
                world.chars[cn].misc_action = DR_SINGLEBUILD;
                Character(cn).log(3, "Single mode\n");
            }
        }
        world.chars[cn].citem = tmp;
        return;
    }
    if (what == 1) // big inventory
    {
        if (world.chars[cn].stunned || IS_BUILDING(cn)) { // build mode: the hand holds no item
            return;
        }

        Character(cn).swap_worn(n);
        return;
    }
    if (what == 2) {
        if (world.chars[cn].stunned) {
            return;
        }

        if (world.chars[cn].citem) {
            return;
        }
        if (n > world.chars[cn].gold) {
            return;
        }
        if (n <= 0) {
            return;
        }
        world.chars[cn].citem = 0x80000000 | n;
        world.chars[cn].gold -= n;

        Character(cn).update();
        return;
    }
    if (what == 5) {
        if (n < 0 || n > 19 || IS_BUILDING(cn)) {
            return; // sanity check
        }
        world.chars[cn].use_nr = n;
        world.chars[cn].skill_target1 = co;
        return;
    }
    if (what == 6) {
        if (n < 0 || n > 39 || IS_BUILDING(cn)) {
            return; // sanity check
        }
        world.chars[cn].use_nr = n + 20;
        world.chars[cn].skill_target1 = co;
        return;
    }
    if (what == 7) {
        if (n < 0 || n > 19 || IS_BUILDING(cn)) {
            return; // sanity check
        }
        if ((in = world.chars[cn].worn[n]) != 0) {
            Character(cn).look_at(Item(in));
        }
        return;
    }
    if (what == 8) {
        if (n < 0 || n > 39 || IS_BUILDING(cn)) {
            return; // sanity check
        }
        if ((in = world.chars[cn].item[n]) != 0) {
            Character(cn).look_at(Item(in));
        }
        return;
    }
    plog(nr, "Unknown CMD-INV-what %d", what);
}

void plr_cmd_inv_look(int nr)
{
    int n, cn, in;

    cn = player[nr].usnr;

    n = get_u16(player[nr].inbuf + 1);

    if (n < 0 || n > 39) {
        return; // sanity check
    }
    if (IS_BUILDING(cn)) {
        world.chars[cn].citem = world.chars[cn].item[n];
        Character(cn).log(3, "Area mode\n");
        world.chars[cn].misc_action = DR_AREABUILD1;
        return;
    }
    if ((in = world.chars[cn].item[n]) != 0) {
        Character(cn).look_at(Item(in));
    }
}

void plr_cmd_mode(int nr) // speed change, done at once
{
    int cn, mode;
    static const char *speedname[3] = {"Slow", "Normal", "Fast"};

    cn = player[nr].usnr;

    mode = get_u16(player[nr].inbuf + 1);
    if (mode < 0 || mode > 2) {
        return;
    }

    world.chars[cn].mode = (unsigned char)mode;

    Character(cn).update();

    plog(nr, "Speed mode: %d (%s)", mode, speedname[mode]);
}

void plr_cmd_drop(int nr)
{
    int x, y, xs, ys, xe, ye;
    int cn;

    x = get_u16(player[nr].inbuf + 1);
    y = get_u16(player[nr].inbuf + 3);

    cn = player[nr].usnr;

    if (IS_BUILDING(cn)) {
        if (world.chars[cn].misc_action == DR_AREABUILD2) {
            Character(cn).log(3, "Areaend: %d,%d\n", x, y);
            xs = x;
            ys = y;
            xe = world.chars[cn].misc_target1;
            ye = world.chars[cn].misc_target2;
            if (xs > xe) {
                x = xe;
                xe = xs;
                xs = x;
            }
            if (ys > ye) {
                y = ye;
                ye = ys;
                ys = y;
            }
            Character(cn).log(3, "Area: %d,%d - %d,%d\n", xs, ys, xe, ye);

            for (x = xs; x <= xe; x++) {
                for (y = ys; y <= ye; y++) {
                    game().builder.drop(x, y, world.chars[cn].citem);
                }
            }

            world.chars[cn].misc_action = DR_AREABUILD1;
        } else if (world.chars[cn].misc_action == DR_AREABUILD1) {
            world.chars[cn].misc_action = DR_AREABUILD2;
            world.chars[cn].misc_target1 = x;
            world.chars[cn].misc_target2 = y;
            Character(cn).log(3, "Areastart: %d,%d\n", x, y);
        } else if (world.chars[cn].misc_action == DR_SINGLEBUILD) {
            game().builder.drop(x, y, world.chars[cn].citem);
        }
        return;
    }

    world.chars[cn].attack_cn = 0;
    world.chars[cn].goto_x = 0;
    world.chars[cn].misc_action = DR_DROP;
    world.chars[cn].misc_target1 = x;
    world.chars[cn].misc_target2 = y;
    world.chars[cn].cerrno = 0;
    world.chars[cn].data[CHD_FOLLOWSUSPEND] = world.globals->ticker;
}

void plr_cmd_give(int nr)
{
    int cn, co;

    co = get_u32(player[nr].inbuf + 1);

    if (co < 0 || co >= MAXCHARS) {
        return;
    }

    cn = player[nr].usnr;

    world.chars[cn].attack_cn = 0;
    world.chars[cn].goto_x = 0;
    world.chars[cn].misc_action = DR_GIVE;
    world.chars[cn].misc_target1 = co;
    world.chars[cn].cerrno = 0;
    world.chars[cn].data[CHD_FOLLOWSUSPEND] = world.globals->ticker;
}

void plr_cmd_pickup(int nr)
{
    int x, y;
    int cn;

    x = get_u16(player[nr].inbuf + 1);
    y = get_u16(player[nr].inbuf + 3);

    cn = player[nr].usnr;

    if (IS_BUILDING(cn)) {
        game().builder.remove(x, y);
        return;
    }

    world.chars[cn].attack_cn = 0;
    world.chars[cn].goto_x = 0;
    world.chars[cn].misc_action = DR_PICKUP;
    world.chars[cn].misc_target1 = x;
    world.chars[cn].misc_target2 = y;
    world.chars[cn].cerrno = 0;
    world.chars[cn].data[CHD_FOLLOWSUSPEND] = world.globals->ticker;
}

void plr_cmd_use(int nr)
{
    int x, y;
    int cn;

    cn = player[nr].usnr;

    x = get_u16(player[nr].inbuf + 1);
    y = get_u16(player[nr].inbuf + 3);

    world.chars[cn].attack_cn = 0;
    world.chars[cn].goto_x = 0;
    world.chars[cn].misc_action = DR_USE;
    world.chars[cn].misc_target1 = x;
    world.chars[cn].misc_target2 = y;
    world.chars[cn].cerrno = 0;
    world.chars[cn].data[CHD_FOLLOWSUSPEND] = world.globals->ticker;
}

void plr_cmd_attack(int nr)
{
    int cn, co;

    co = get_u32(player[nr].inbuf + 1);
    if (co < 0 || co >= MAXCHARS) {
        return;
    }

    cn = player[nr].usnr;

    world.chars[cn].attack_cn = co;
    world.chars[cn].goto_x = 0;
    world.chars[cn].misc_action = 0;
    world.chars[cn].cerrno = 0;
    world.chars[cn].data[CHD_FOLLOWSUSPEND] = world.globals->ticker;

    plog(nr, "Trying to attack %s (%d)", world.chars[co].name, co);
    Character(cn).remember_pvp(Character(co));
}

void plr_cmd_look(int nr, int autoflag)
{
    int cn, co;

    co = get_u16(player[nr].inbuf + 1);

    cn = player[nr].usnr;

    if (co & 0x8000) {
        Depot(Character(co & 0x7fff)).show(Character(cn));
    } else {
        Character(cn).look_at(Character(co), 0, autoflag, 0);
    }
}

void plr_cmd_shop(int nr)
{
    int cn, co, n;

    co = get_u16(player[nr].inbuf + 1);

    n = get_u16(player[nr].inbuf + 3);

    cn = player[nr].usnr;

    if (IS_BUILDING(cn)) { // the hand holds a build marker or template, not an item
        return;
    }

    if (co & 0x8000) {
        Depot(Character(co & 0x7fff)).use(Character(cn), n);
        storage().transfer(cn, co & 0x7fff);
    } else {
        Shop(Character(co)).trade(Character(cn), n);
        storage().transfer(cn, co);
    }
}

void plr_cmd_look_item(int nr)
{
    int cn, in, x, y;

    x = get_u16(player[nr].inbuf + 1);
    y = get_u16(player[nr].inbuf + 3);

    if (x < 0 || x >= MAPX || y < 0 || y >= MAPY) {
        return;
    }

    in = world.map[x + y * MAPX].it;

    cn = player[nr].usnr;

    Character(cn).look_at(Item(in));
}

void plr_cmd_stat(int nr)
{
    int n, v, cn;

    cn = player[nr].usnr;

    n = get_u16(player[nr].inbuf + 1);
    v = get_u16(player[nr].inbuf + 3);

    if (n < 0 || n > 107) {
        return;
    }
    if (v < 0 || v > 99) {
        return; // sanity checks
    }
    if (n < 5) {
        while (v--) {
            Character(cn).raise_attrib(n);
        }
    } else if (n == 5) {
        while (v--) {
            Character(cn).raise_hp();
        }
    } else if (n == 6) {
        while (v--) {
            Character(cn).raise_end();
        }
    } else if (n == 7) {
        while (v--) {
            Character(cn).raise_mana();
        }
    } else {
        while (v--) {
            Character(cn).raise_skill(n - 8);
        }
    }

    Character(cn).update();
}

void plr_cmd_skill(int nr)
{
    int n, cn, co;

    cn = player[nr].usnr;

    n = get_u32(player[nr].inbuf + 1);
    co = get_u32(player[nr].inbuf + 5);

    if (n < 0 || n > 99) {
        return; // sanity checks
    }
    if (co < 0 || co >= MAXCHARS) {
        return;
    }
    if (!world.chars[cn].skill[n][0]) {
        return;
    }

    world.chars[cn].skill_nr = n;
    world.chars[cn].skill_target1 = co;
}

void plr_cmd_input1(int nr)
{
    int n;

    for (n = 0; n < 15; n++) {
        player[nr].input[n] = player[nr].inbuf[n + 1];
    }
}

void plr_cmd_input2(int nr)
{
    int n;

    for (n = 0; n < 15; n++) {
        player[nr].input[n + 15] = player[nr].inbuf[n + 1];
    }
}

void plr_cmd_input3(int nr)
{
    int n;

    for (n = 0; n < 15; n++) {
        player[nr].input[n + 30] = player[nr].inbuf[n + 1];
    }
}

void plr_cmd_input4(int nr)
{
    int n;

    for (n = 0; n < 15; n++) {
        player[nr].input[n + 45] = player[nr].inbuf[n + 1];
    }
}

void plr_cmd_input5(int nr)
{
    int n;

    for (n = 0; n < 15; n++) {
        player[nr].input[n + 60] = player[nr].inbuf[n + 1];
    }
}

void plr_cmd_input6(int nr)
{
    int n;

    for (n = 0; n < 15; n++) {
        player[nr].input[n + 75] = player[nr].inbuf[n + 1];
    }
}

void plr_cmd_input7(int nr)
{
    int n;

    for (n = 0; n < 15; n++) {
        player[nr].input[n + 90] = player[nr].inbuf[n + 1];
    }
}

void plr_cmd_input8(int nr)
{
    int n;

    for (n = 0; n < 15; n++) {
        player[nr].input[n + 105] = player[nr].inbuf[n + 1];
    }

    player[nr].input[105 + 14] = 0;

    do_say(player[nr].usnr, player[nr].input);
}

void plr_cmd_setuser(int nr)
{
    int n, cn, pos, flag;
    const char *reason = NULL;
    const char *race_name;

    cn = player[nr].usnr;

    pos = player[nr].inbuf[2];
    if (pos < 0 || pos > 65) {
        return;
    }

    switch (player[nr].inbuf[1]) {
    case 0:
        for (n = 0; n < 13; n++) {
            world.chars[cn].text[0][n + pos] = player[nr].inbuf[n + 3];
        }
        break;
    case 1:
        for (n = 0; n < 13; n++) {
            world.chars[cn].text[1][n + pos] = player[nr].inbuf[n + 3];
        }
        break;
    case 2:
        for (n = 0; n < 13; n++) {
            world.chars[cn].text[2][n + pos] = player[nr].inbuf[n + 3];
        }
        if (pos != 65) {
            break;
        }
        if (strlen(world.chars[cn].text[0]) > 3 && strlen(world.chars[cn].text[0]) < 38 &&
            (world.chars[cn].flags & CF_NEWUSER)) {
            flag = 0;

            for (n = 0; world.chars[cn].text[0][n]; n++) {
                if (!isalpha(world.chars[cn].text[0][n])) {
                    flag = 1;
                    break;
                }
                world.chars[cn].text[0][n] = tolower(world.chars[cn].text[0][n]);
            }
            if (flag == 1) {
                reason = "contains non-letters. Please choose a more normal-looking name.";
            }

            // check for bad names here when the string is all lowercase
            if (game().names.is_bad_name(world.chars[cn].text[0])) {
                flag = 3;
            }

            world.chars[cn].text[0][0] = toupper(world.chars[cn].text[0][0]);

            /* CS, 991030: Reserve "Self" for self-reference. */
            if (!strcmp(world.chars[cn].text[0], "Self")) {
                flag = 2;
            }
            for (n = 1; !flag && n < MAXCHARS; n++) {
                if (world.chars[n].used != USE_EMPTY && strcmp(world.chars[cn].text[0], world.chars[n].name) == 0) {
                    flag = 2;
                    break;
                }
            }
            /* CS, 000301: Check for names of mobs in templates */
            for (n = 1; !flag && n < MAXTCHARS; n++) {
                if (!strcmp(world.chars[cn].text[0], world.char_templates[n].name)) {
                    flag = 2;
                    break;
                }
            }
            if (flag == 2) {
                reason = "is already in use. Please try to choose another name.";
            }
            if (flag == 3) {
                reason = "is deemed inapropriate. Please try to choose another name.";
            }

            if (flag) {
                Character(cn).log(0, "The name \"%s\" you have chosen for your character %s\n", world.chars[cn].text[0],
                                  reason);
            } else {
                strcpy(world.chars[cn].name, world.chars[cn].text[0]);
                strcpy(world.chars[cn].reference, world.chars[cn].text[0]);
                world.chars[cn].flags &= ~CF_NEWUSER;
            }
        }
        strcpy(world.chars[cn].description, world.chars[cn].text[1]);
        if (strlen(world.chars[cn].description) > 77) {
            strcat(world.chars[cn].description, world.chars[cn].text[2]);
        }
        reason = NULL;
        if (strlen(world.chars[cn].description) < 10) {
            reason = "is too short";
        } else if (strstr(world.chars[cn].description, world.chars[cn].name) == NULL) {
            reason = "does not contain your name";
        } else if (strchr(world.chars[cn].description, '\"')) {
            reason = "contains a double quote";
        } else if (world.chars[cn].flags & CF_NODESC) {
            reason = "was blocked because you have been known to enter inappropriate descriptions";
        }
        if (reason != NULL) {
            if (world.chars[cn].kindred & KIN_TEMPLAR) {
                race_name = "a Templar";
            } else if (world.chars[cn].kindred & KIN_HARAKIM) {
                race_name = "a Harakim";
            } else if (world.chars[cn].kindred & KIN_MERCENARY) {
                race_name = "a Mercenary";
            } else if (world.chars[cn].kindred & KIN_SEYAN_DU) {
                race_name = "a Seyan'Du";
            } else if (world.chars[cn].kindred & KIN_ARCHHARAKIM) {
                race_name = "an Arch Harakim";
            } else if (world.chars[cn].kindred & KIN_ARCHTEMPLAR) {
                race_name = "an Arch Templar";
            } else if (world.chars[cn].kindred & KIN_WARRIOR) {
                race_name = "a Warrior";
            } else if (world.chars[cn].kindred & KIN_SORCERER) {
                race_name = "a Sorcerer";
            } else {
                race_name = "a strange figure";
            }
            Character(cn).log(0, "The description you entered for your character %s, so it has been rejected.\n",
                              reason);
            sprintf(world.chars[cn].description, "%s is %s. %s looks somewhat nondescript.", world.chars[cn].name,
                    race_name, HE_SHE_CAPITAL(cn));
        }

        Character(cn).log(1, "Account data received.\n");
        plog(nr, "Account data received");
        Character(cn).update();
        break;
    default:
        plog(nr, "Unknown setuser subtype %d", player[nr].inbuf[1]);
        break;
    }
}

void plr_idle(int nr)
{
    if (world.globals->ticker - player[nr].lasttick > TICKS * 60) {
        plog(nr, "Idle too long (protocol level)");
        plr_logout(player[nr].usnr, nr, LO_IDLE);
    }
    if (player[nr].state == LoginState::exit) {
        return;
    }

    if (world.globals->ticker - player[nr].lasttick2 > TICKS * 60 * 15) {
        plog(nr, "Idle too long (player level)");
        plr_logout(player[nr].usnr, nr, LO_IDLE);
    }
}

void plr_cmd_exit(int nr)
{
    plog(nr, "Pressed F12");
    plr_logout(player[nr].usnr, nr, LO_EXIT);
}

void plr_cmd_ctick(int nr)
{
    player[nr].rtick = get_u32(player[nr].inbuf + 1);
    player[nr].lasttick = world.globals->ticker;
}

// dispatch command.
void plr_cmd(int nr)
{
    int cn;

    game().command_stats.count(player[nr].inbuf[0]);

    switch (player[nr].inbuf[0]) {
    case CL_NEWLOGIN:
        plr_challenge_newlogin(nr);
        break;
    case CL_CHALLENGE:
        plr_challenge(nr);
        break;
    case CL_LOGIN:
        plr_challenge_login(nr);
        break;
    case CL_CMD_UNIQUE:
        plr_unique(nr);
        return;
    case CL_PASSWD:
        plr_passwd(nr);
        break;
    }
    if (player[nr].state != LoginState::normal) {
        return;
    }

    if (player[nr].inbuf[0] != CL_CMD_AUTOLOOK && player[nr].inbuf[0] != CL_PERF_REPORT &&
        player[nr].inbuf[0] != CL_CMD_CTICK) {
        player[nr].lasttick2 = world.globals->ticker;
    }

    switch (player[nr].inbuf[0]) {
    case CL_PERF_REPORT:
        plr_perf_report(nr);
        return;
    case CL_CMD_LOOK:
        plr_cmd_look(nr, 0);
        return;
    case CL_CMD_AUTOLOOK:
        plr_cmd_look(nr, 1);
        return;
    case CL_CMD_SETUSER:
        plr_cmd_setuser(nr);
        return;
    case CL_CMD_STAT:
        plr_cmd_stat(nr);
        return;
    case CL_CMD_INPUT1:
        plr_cmd_input1(nr);
        return;
    case CL_CMD_INPUT2:
        plr_cmd_input2(nr);
        return;
    case CL_CMD_INPUT3:
        plr_cmd_input3(nr);
        return;
    case CL_CMD_INPUT4:
        plr_cmd_input4(nr);
        return;
    case CL_CMD_INPUT5:
        plr_cmd_input5(nr);
        return;
    case CL_CMD_INPUT6:
        plr_cmd_input6(nr);
        return;
    case CL_CMD_INPUT7:
        plr_cmd_input7(nr);
        return;
    case CL_CMD_INPUT8:
        plr_cmd_input8(nr);
        return;
    case CL_CMD_CTICK:
        plr_cmd_ctick(nr);
        return;
    }

    cn = player[nr].usnr;
    if (world.chars[cn].stunned) {
        Character(cn).log(2, "You have been stunned. You cannot move.\n");
    }

    switch (player[nr].inbuf[0]) {
    case CL_CMD_LOOK_ITEM:
        plr_cmd_look_item(nr);
        return;
    case CL_CMD_GIVE:
        plr_cmd_give(nr);
        return;
    case CL_CMD_TURN:
        plr_cmd_turn(nr);
        return;
    case CL_CMD_DROP:
        plr_cmd_drop(nr);
        return;
    case CL_CMD_PICKUP:
        plr_cmd_pickup(nr);
        return;
    case CL_CMD_ATTACK:
        plr_cmd_attack(nr);
        return;
    case CL_CMD_MODE:
        plr_cmd_mode(nr);
        return;
    case CL_CMD_MOVE:
        plr_cmd_move(nr);
        return;
    case CL_CMD_RESET:
        plr_cmd_reset(nr);
        return;
    case CL_CMD_SKILL:
        plr_cmd_skill(nr);
        return;
    case CL_CMD_INV_LOOK:
        plr_cmd_inv_look(nr);
        return;
    case CL_CMD_USE:
        plr_cmd_use(nr);
        return;
    case CL_CMD_INV:
        plr_cmd_inv(nr);
        return;
    case CL_CMD_EXIT:
        plr_cmd_exit(nr);
        return;
    }

    if (world.chars[cn].stunned) {
        return;
    }

    switch (player[nr].inbuf[0]) {
    case CL_CMD_SHOP:
        plr_cmd_shop(nr);
        break;
    default:
        plog(nr, "Unknown CL: %d", player[nr].inbuf[0]);
        break;
    }
}

void char_add_net(int cn, unsigned int net)
{
    int n, m;

    for (n = 80; n < 89; n++) {
        if ((world.chars[cn].data[n] & 0x00ffffff) == (net & 0x00ffffff)) {
            break;
        }
    }

    for (m = n; m > 80; m--) {
        world.chars[cn].data[m] = world.chars[cn].data[m - 1];
    }

    world.chars[cn].data[CHD_NET1ST] = net;
}

void plr_newlogin(int nr)
{
    int cn, temp, tmp;
    unsigned char buf[16] = {};

    if (player[nr].version < MINVERSION) {
        plog(nr, "Client too old (%X). Logout demanded", player[nr].version);
        plr_logout(0, nr, LO_VERSION);
        return;
    }
    if (game().bans.is_banned(player[nr].addr)) {
        plog(nr, "Banned, sent away");
        plr_logout(0, nr, LO_KICKED);
        return;
    }
    if ((tmp = cap(0, nr))) {
        plog(nr, "Reached player cap, returned queue place %d, prio=%d", tmp, player[nr].prio);

        buf[0] = SV_CAP;
        put_u32(buf + 1, tmp);
        put_u32(buf + 5, player[nr].prio);
        csend(nr, buf, 16);

        player[nr].state = LoginState::newcap;
        player[nr].lasttick = world.globals->ticker;
        player[nr].lasttick2 = world.globals->ticker;
        return;
    }
    temp = player[nr].race;
    if (temp != CT_MERCENARY_M && temp != CT_TEMPLAR_M && temp != CT_HARAKIM_M && temp != CT_MERCENARY_F &&
        temp != CT_TEMPLAR_F && temp != CT_HARAKIM_F) {
        temp = 2;
    }

    cn = Character::create(temp, 1).nr();
    world.chars[cn].player = nr;

    world.chars[cn].temple_x = world.chars[cn].tavern_x = HOME_MERCENARY_X;
    world.chars[cn].temple_y = world.chars[cn].tavern_y = HOME_MERCENARY_Y;

    world.chars[cn].points = 0;
    world.chars[cn].points_tot = 0;
    world.chars[cn].luck = 205;

    world.globals->players_created++;

    if (!Character(cn).place_near(world.chars[cn].temple_x, world.chars[cn].temple_y, world.chars[cn].temple_x,
                                  world.chars[cn].temple_y)) {
        if (!Character(cn).place_near(world.chars[cn].temple_x + 3, world.chars[cn].temple_y, world.chars[cn].temple_x,
                                      world.chars[cn].temple_y)) {
            if (!Character(cn).place_near(world.chars[cn].temple_x, world.chars[cn].temple_y + 3,
                                          world.chars[cn].temple_x, world.chars[cn].temple_y)) {
                plog(nr, "plr_newlogin(): could not drop new character");
                plr_logout(cn, nr, LO_NOROOM);
                world.chars[cn].used = 0;
                return;
            }
        }
    }

    world.chars[cn].creation_date = merc_time();
    world.chars[cn].login_date = merc_time();
    world.chars[cn].flags |= CF_NEWUSER | CF_PLAYER;
    world.chars[cn].addr = player[nr].addr;
    char_add_net(cn, world.chars[cn].addr);
    world.chars[cn].mode = 1;
    Character(cn).update();

    player[nr].usnr = cn;
    player[nr].pass1 = world.chars[cn].pass1;
    player[nr].pass2 = world.chars[cn].pass2;

    buf[0] = SV_NEWPLAYER;
    put_u32(buf + 1, cn);
    put_u32(buf + 5, world.chars[cn].pass1);
    put_u32(buf + 9, world.chars[cn].pass2);
    put_u8(buf + 13, VERSION & 255);
    put_u8(buf + 14, (VERSION >> 8) & 255);
    put_u8(buf + 15, VERSION >> 16);
    csend(nr, buf, 16);

    player[nr].state = LoginState::normal;
    player[nr].lasttick = world.globals->ticker;
    player[nr].ltick = 0;
    player[nr].ticker_started = 1;

    buf[0] = SV_TICK;
    put_u8(buf + 1, (unsigned char)game().tick_counters.cycle());
    xsend(nr, buf, 2);

    plog(nr, "Created new character");

    Character(cn).log(1, "%s", intro_msg1);
    Character(cn).log(1, " \n");
    Character(cn).log(1, "%s", intro_msg2);
    Character(cn).log(1, " \n");
    Character(cn).log(1, "%s", intro_msg3);
    Character(cn).log(1, " \n");
    Character(cn).log(1, "%s", intro_msg4);
    Character(cn).log(1, " \n");

    if (player[nr].passwd[0] && !(world.chars[cn].flags & CF_PASSWD)) {
        god_change_pass(cn, cn, player[nr].passwd);
    }

    // do_staff_log(2,"New player %s entered the game!\n",world.chars[cn].name);
    game().announcer.announce(Character(cn), Character(), "A new player has entered the game.\n");
    storage().player_login(cn);
}

void plr_login(int nr)
{
    int cn, tmp, in, n;
    unsigned char buf[16] = {};

    if (player[nr].version < MINVERSION) {
        plog(nr, "Client too old (%X). Logout demanded", player[nr].version);
        plr_logout(0, nr, LO_VERSION);
        return;
    }

    cn = player[nr].usnr;

    if (cn <= 0 || cn >= MAXCHARS) {
        plog(nr, "Login as %d denied (illegal cn)", cn);
        plr_logout(0, nr, LO_PARAMS);
        return;
    }

    // legacy quirk, kept on purpose: only pass1 is checked. The original
    // compared world.chars[cn].pass2 with itself (always equal), so pass2 never counted.
    if (world.chars[cn].pass1 != player[nr].pass1) {
        plog(nr, "Login as %s denied (pass1/pass2)", world.chars[cn].name);
        plr_logout(0, nr, LO_PASSWORD);
        return;
    }
    if ((world.chars[cn].flags & CF_PASSWD) && strcmp(world.chars[cn].passwd, player[nr].passwd)) {
        plog(nr, "Login as %s denied (password)", world.chars[cn].name);
        plr_logout(0, nr, LO_PASSWORD);
        return;
    }

    if (world.chars[cn].used == USE_EMPTY) {
        plog(nr, "Login as %s denied (deleted)", world.chars[cn].name);
        plr_logout(0, nr, LO_PASSWORD);
        return;
    }

    if (world.chars[cn].used != USE_NONACTIVE && !(world.chars[cn].flags & CF_CCP)) {
        plog(nr, "Login as %s who is already active", world.chars[cn].name);
        plr_logout(cn, world.chars[cn].player, LO_IDLE);
    }

    if (world.chars[cn].flags & CF_KICKED) {
        plog(nr, "Login as %s denied (kicked)", world.chars[cn].name);
        plr_logout(0, nr, LO_KICKED);
        return;
    }

    if (!(world.chars[cn].flags & (CF_GOLDEN | CF_GOD)) && game().bans.is_banned(player[nr].addr)) {
        chlog(cn, "Banned, sent away");
        plr_logout(0, nr, LO_KICKED);
        return;
    }

    if ((tmp = cap(cn, nr))) {
        chlog(cn, "Reached player cap, returned queue place %d, prio=%d", tmp, player[nr].prio);

        buf[0] = SV_CAP;
        put_u32(buf + 1, tmp);
        put_u32(buf + 5, player[nr].prio);
        csend(nr, buf, 16);

        player[nr].state = LoginState::cap;
        player[nr].lasttick = world.globals->ticker;
        player[nr].lasttick2 = world.globals->ticker;
        return;
    }

    world.chars[cn].player = nr;

    if (!(world.chars[cn].flags & CF_CCP) && (world.chars[cn].flags & CF_GOD)) {
        world.chars[cn].flags |= CF_INVISIBLE;
    }

    player[nr].state = LoginState::normal;
    player[nr].lasttick = world.globals->ticker;
    player[nr].ltick = 0;
    player[nr].ticker_started = 1;

    buf[0] = SV_LOGIN_OK;
    put_u32(buf + 1, VERSION);
    csend(nr, buf, 16);

    buf[0] = SV_TICK;
    put_u8(buf + 1, (unsigned char)game().tick_counters.cycle());
    xsend(nr, buf, 2);

    world.chars[cn].used = USE_ACTIVE;
    world.chars[cn].login_date = merc_time();
    world.chars[cn].addr = player[nr].addr;
    char_add_net(cn, world.chars[cn].addr);
    world.chars[cn].current_online_time = 0;

    player[nr].cpl.mode = -1; // "impossible" client default will force change

    if (!(world.chars[cn].flags & CF_CCP)) {
        if (!Character(cn).place_near(world.chars[cn].tavern_x, world.chars[cn].tavern_y, world.chars[cn].tavern_x,
                                      world.chars[cn].tavern_y)) {
            if (!Character(cn).place_near(world.chars[cn].tavern_x + 3, world.chars[cn].tavern_y,
                                          world.chars[cn].tavern_x, world.chars[cn].tavern_y)) {
                if (!Character(cn).place_near(world.chars[cn].tavern_x, world.chars[cn].tavern_y + 3,
                                              world.chars[cn].tavern_x, world.chars[cn].tavern_y)) {
                    plog(nr, "plr_login(): could not drop new character");
                    plr_logout(cn, nr, LO_NOROOM);
                    return;
                }
            }
        }
    }

    for (n = 0; n < 20; n++) {
        if ((in = world.chars[cn].spell[n])) {
            if (world.items[in].temp == SK_RECALL) {
                world.items[in].used = 0;
                world.chars[cn].spell[n] = 0;
                chlog(cn, "CHEATER: removed active teleport");
            }
        }
    }

    Character(cn).update();
    world.chars[cn].tavern_x = world.chars[cn].temple_x;
    world.chars[cn].tavern_y = world.chars[cn].temple_y;

    plog(nr, "Login successful");

    Character(cn).log(1, "%s", intro_msg1);
    Character(cn).log(1, " \n");
    Character(cn).log(1, "%s", intro_msg2);
    Character(cn).log(1, " \n");
    Character(cn).log(1, "%s", intro_msg3);
    Character(cn).log(1, " \n");
    Character(cn).log(1, "%s", intro_msg4);
    Character(cn).log(1, " \n");

    if (player[nr].passwd[0] && !(world.chars[cn].flags & CF_PASSWD)) {
        god_change_pass(cn, cn, player[nr].passwd);
    }

    if (!(world.chars[cn].flags & CF_CCP) && (world.chars[cn].flags & CF_GOD)) {
        Character(cn).log(0, "Remember, you are invisible!\n");
    }

    game().announcer.announce(Character(cn), Character(), "%s entered the game.\n", world.chars[cn].name);
    storage().player_login(cn);
}

void plr_logout(int cn, int nr, int reason)
{
    int n, in, co;
    unsigned char buf[16] = {};

    if (nr < 0 || nr >= MAXPLAYER) {
        nr = 0;
    }

    if (cn > 0 && cn < MAXCHARS && (world.chars[cn].player == nr || nr == 0) && (world.chars[cn].flags & CF_USURP)) {
        world.chars[cn].flags &= ~(CF_CCP | CF_USURP | CF_STAFF | CF_IMMORTAL | CF_GOD | CF_CREATOR);
        co = world.chars[cn].data[CHD_USURP];
        plr_logout(co, 0, LO_SHUTDOWN);
    }

    if (cn > 0 && cn < MAXCHARS && (world.chars[cn].player == nr || nr == 0) && (world.chars[cn].flags & (CF_PLAYER)) &&
        !(world.chars[cn].flags & CF_CCP)) {
        if (reason == LO_EXIT) {
            chlog(cn, "Punished for leaving the game by means of F12");

            Character(cn).log(0, " \n");
            Character(cn).log(0, "You are being punished for leaving the game without entering a tavern:\n");
            Character(cn).log(0, " \n");
            Character(cn).log(0, "You have been hit by a demon. You lost %d HP.\n", world.chars[cn].hp[5] * 8 / 10);
            world.chars[cn].a_hp -= world.chars[cn].hp[5] * 800;
            if (world.chars[cn].a_hp < 500) {
                Character(cn).log(0, "The demon killed you.\n");
                Character(cn).log(0, " \n");
                Character(cn).die(Character());
            } else {
                Character(cn).log(0, " \n");
                if (world.chars[cn].gold / 10 > 0) {
                    Character(cn).log(0, "A demon grabs your purse and removes %dG, %dS.\n",
                                      (world.chars[cn].gold / 10) / 100, (world.chars[cn].gold / 10) % 100);
                }
                world.chars[cn].gold -= world.chars[cn].gold / 10;
                if ((in = world.chars[cn].citem) && (in & 0x80000000)) {
                    Character(cn).log(0, "The demon also takes the money in your hand.\n");
                    world.chars[cn].citem = 0;
                }
            }
            game().map.area_log(Character(cn), Character(), world.chars[cn].x, world.chars[cn].y, 2,
                                "%s left the game without saying goodbye and was punished by the gods.\n",
                                world.chars[cn].name);
        }

        if (world.map[world.chars[cn].x + world.chars[cn].y * MAPX].ch == (unsigned int)cn) {
            world.map[world.chars[cn].x + world.chars[cn].y * MAPX].ch = 0;
            if (world.chars[cn].light) {
                game().map.add_light(world.chars[cn].x, world.chars[cn].y, -world.chars[cn].light);
            }
        }
        if (world.map[world.chars[cn].tox + world.chars[cn].toy * MAPX].to_ch == (unsigned int)cn) {
            world.map[world.chars[cn].tox + world.chars[cn].toy * MAPX].to_ch = 0;
        }
        Character(cn).forget_as_enemy();

        if (reason == LO_IDLE || reason == LO_SHUTDOWN || reason == 0) // give lag scroll to player
        {
            if (abs(world.chars[cn].x - world.chars[cn].temple_x) + abs(world.chars[cn].y - world.chars[cn].temple_y) >
                        10 &&
                !(world.map[world.chars[cn].x + world.chars[cn].y * MAPX].flags & MF_NOLAG)) {
                in = Item::create(IT_LAGSCROLL).nr();
                world.items[in].data[IDD_TSCROLL_X] = world.chars[cn].x;
                world.items[in].data[IDD_TSCROLL_Y] = world.chars[cn].y;
                world.items[in].data[IDD_TSCROLL_LAGTIME] = world.globals->ticker;
                if (in) {
                    Character(cn).take(Item(in));
                }
            }
        }

        world.chars[cn].x = world.chars[cn].y = world.chars[cn].tox = world.chars[cn].toy = world.chars[cn].frx =
                world.chars[cn].fry = 0;

        world.chars[cn].player = 0;
        world.chars[cn].status = 0;
        world.chars[cn].status2 = 0;
        world.chars[cn].dir = 1;
        world.chars[cn].escape_timer = 0;
        for (n = 0; n < 4; n++) {
            world.chars[cn].enemy[n] = 0;
        }
        world.chars[cn].attack_cn = 0;
        world.chars[cn].skill_nr = 0;
        world.chars[cn].goto_x = 0;
        world.chars[cn].use_nr = 0;
        world.chars[cn].misc_action = 0;
        world.chars[cn].stunned = 0;
        world.chars[cn].retry = 0;
        for (n = 0; n < 13; n++) // reset afk, group and follow
        {
            if (n == 11) {
                continue; // leave fightback set
            }
            world.chars[cn].data[n] = 0;
        }
        world.chars[cn].data[CHD_QUEUEDSPELLS] = 0;

        world.chars[cn].used = USE_NONACTIVE;
        world.chars[cn].logout_date = merc_time();

        world.chars[cn].flags |= CF_SAVEME;

        if (IS_BUILDING(cn)) {
            god_build(cn, 0);
        }

        game().announcer.announce(Character(cn), Character(), "%s left the game.\n", world.chars[cn].name);
        storage().player_logout(cn);
    }

    if (nr && reason && reason != LO_USURP) {
        buf[0] = SV_EXIT;
        put_u32(buf + 1, reason);
        if (player[nr].state == LoginState::normal) {
            xsend(nr, buf, 16);
        } else {
            csend(nr, buf, 16);
        }

        player_exit(nr);
    }
}

void plr_state(int nr)
{
    if (world.globals->ticker - player[nr].lasttick > TICKS * 15 && player[nr].state == LoginState::exit) {
        close(player[nr].sock);
        plog(nr, "Connection closed (LoginState::exit)");
        player[nr].sock = 0;
        deflateEnd(&player[nr].zs);
    }

    if (world.globals->ticker - player[nr].lasttick > TICKS * 60) {
        plog(nr, "Idle timeout");
        plr_logout(0, nr, LO_IDLE);
    }

    switch (player[nr].state) {
    case LoginState::newlogin:
        plr_newlogin(nr);
        break;
    case LoginState::login:
        plr_login(nr);
        break;

    case LoginState::newcap:
        if (world.globals->ticker - player[nr].lasttick > TICKS * 10) {
            player[nr].state = LoginState::newlogin;
        }
        break;
    case LoginState::cap:
        if (world.globals->ticker - player[nr].lasttick > TICKS * 10) {
            player[nr].state = LoginState::login;
        }
        break;

    case LoginState::new_challenge:
    case LoginState::login_challenge:
    case LoginState::connect:
        break;
    case LoginState::exit:
        break;

    default:
        plog(nr, "UNKNOWN ST: %d", (int)player[nr].state);
        break;
    }
}

void plr_change_stat(int nr, unsigned char *a, unsigned char *b, unsigned char code, unsigned char n)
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

        xsend(nr, buf, 8);
        mcpy(a, b, 6);
    }
}

void plr_change_power(int nr, unsigned short *a, const void *bp, unsigned char code)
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

        xsend(nr, buf, 13);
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

int cl_light_26(int n, int dosend, struct cmap *cmap, struct cmap *smap)
{
    char buf[16] = {}, p;
    int m, l = 0;

    if (!dosend) {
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
        xsend(dosend, (unsigned char *)buf, 16);
        return 1;
    }
}
int cl_light_one(int n, int dosend, struct cmap *cmap, struct cmap *smap)
{
    char buf[16] = {};

    if (!dosend) {
        return 50 * 1 / 3;
    } else {
        buf[0] = SV_SETMAP4;
        put_u16(buf + 1, (unsigned short)(n | ((unsigned short)(smap[n].light) << 12)));
        cmap[n].light = smap[n].light;
        xsend(dosend, (unsigned char *)buf, 3);
        return 1;
    }
}
int cl_light_three(int n, int dosend, struct cmap *cmap, struct cmap *smap)
{
    char buf[16] = {}, p;
    int m, l = 0;

    if (!dosend) {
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
        xsend(dosend, (unsigned char *)buf, 4);
        return 1;
    }
    return 0;
}
int cl_light_seven(int n, int dosend, struct cmap *cmap, struct cmap *smap)
{
    char buf[16] = {}, p;
    int m, l = 0;

    if (!dosend) {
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
        xsend(dosend, (unsigned char *)buf, 6);
        return 1;
    }
}

// check for any changed values in player data and send them to the client
void plr_change(int nr)
{
    int cn, n, in, p, lastn = -1;
    struct cplayer *cpl;
    struct cmap *cmap;
    struct cmap *smap;
    unsigned char buf[256] = {};

    cn = player[nr].usnr;
    cpl = &player[nr].cpl;
    cmap = player[nr].cmap;
    smap = player[nr].smap;

    if ((world.chars[cn].flags & CF_UPDATE) || (cn & 15) == (world.globals->ticker & 15)) {
        // cplayer - stats
        if (strcmp(cpl->name, world.chars[cn].name)) {
            buf[0] = SV_SETCHAR_NAME1;
            mcpy(buf + 1, world.chars[cn].name, 15);
            xsend(nr, buf, 16);
            buf[0] = SV_SETCHAR_NAME2;
            mcpy(buf + 1, world.chars[cn].name + 15, 15);
            xsend(nr, buf, 16);
            buf[0] = SV_SETCHAR_NAME3;
            mcpy(buf + 1, world.chars[cn].name + 30, 10);
            put_u32(buf + 11, world.chars[cn].temp);
            xsend(nr, buf, 16);
            mcpy(cpl->name, world.chars[cn].name, 40);
        }
        if (cpl->mode != world.chars[cn].mode) {
            buf[0] = SV_SETCHAR_MODE;
            buf[1] = world.chars[cn].mode;
            xsend(nr, buf, 2);

            cpl->mode = world.chars[cn].mode;
        }
        for (n = 0; n < 5; n++) {
            plr_change_stat(nr, cpl->attrib[n], world.chars[cn].attrib[n], SV_SETCHAR_ATTRIB, n);
        }

        plr_change_power(nr, cpl->hp, world.chars[cn].hp, SV_SETCHAR_HP);
        plr_change_power(nr, cpl->end, world.chars[cn].end, SV_SETCHAR_ENDUR);
        plr_change_power(nr, cpl->mana, world.chars[cn].mana, SV_SETCHAR_MANA);

        for (n = 0; n < 50; n++) {
            plr_change_stat(nr, cpl->skill[n], world.chars[cn].skill[n], SV_SETCHAR_SKILL, n);
        }

        for (n = 0; n < 40; n++) {
            if (cpl->item[n] != (in = world.chars[cn].item[n]) ||
                (!IS_BUILDING(cn) && world.items[in].flags & IF_UPDATE)) {
                buf[0] = SV_SETCHAR_ITEM;
                put_u32(buf + 1, n);
                if (in) {
                    if (IS_BUILDING(cn)) {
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
                xsend(nr, buf, 9);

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
                xsend(nr, buf, 9);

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
                xsend(nr, buf, 9);
            }
        }

        if (cpl->citem != (in = world.chars[cn].citem) ||
            (!IS_BUILDING(cn) && !(in & 0x80000000) && world.items[in].flags & IF_UPDATE)) {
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
                if (IS_BUILDING(cn)) {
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
            xsend(nr, buf, 5);

            cpl->citem = in;
        }
    }

    if (cpl->a_hp != (world.chars[cn].a_hp + 500) / 1000) {
        buf[0] = SV_SETCHAR_AHP;
        put_u16(buf + 1, (unsigned short)((world.chars[cn].a_hp + 500) / 1000));
        xsend(nr, buf, 3);

        cpl->a_hp = (world.chars[cn].a_hp + 500) / 1000;
    }

    if (cpl->a_end != (world.chars[cn].a_end + 500) / 1000) {
        buf[0] = SV_SETCHAR_AEND;
        put_u16(buf + 1, (unsigned short)((world.chars[cn].a_end + 500) / 1000));
        xsend(nr, buf, 3);

        cpl->a_end = (world.chars[cn].a_end + 500) / 1000;
    }

    if (cpl->a_mana != (world.chars[cn].a_mana + 500) / 1000) {
        buf[0] = SV_SETCHAR_AMANA;
        put_u16(buf + 1, (unsigned short)((world.chars[cn].a_mana + 500) / 1000));
        xsend(nr, buf, 3);

        cpl->a_mana = (world.chars[cn].a_mana + 500) / 1000;
    }

    if (cpl->dir != world.chars[cn].dir) {
        buf[0] = SV_SETCHAR_DIR;
        put_u8(buf + 1, world.chars[cn].dir);
        xsend(nr, buf, 2);

        cpl->dir = world.chars[cn].dir;
    }

    if (cpl->points != world.chars[cn].points || cpl->points_tot != world.chars[cn].points_tot ||
        cpl->kindred != world.chars[cn].kindred) {
        buf[0] = SV_SETCHAR_PTS;
        put_u32(buf + 1, world.chars[cn].points);
        put_u32(buf + 5, world.chars[cn].points_tot);
        put_u32(buf + 9, world.chars[cn].kindred);
        xsend(nr, buf, 13);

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
        xsend(nr, buf, 13);

        cpl->gold = world.chars[cn].gold;
        cpl->weapon = world.chars[cn].weapon;
        cpl->armor = world.chars[cn].armor;
    }

    if ((world.chars[cn].flags & CF_GOD) && (world.globals->ticker & 31) == 0) {
        buf[0] = SV_LOAD;
        put_u32(buf + 1, world.globals->load);
        xsend(nr, buf, 5);
    }

    // cplayer - map

    if (cpl->x != world.chars[cn].x || cpl->y != world.chars[cn].y) {
        if (cpl->x == world.chars[cn].x - 1 && cpl->y == world.chars[cn].y) {
            buf[0] = SV_SCROLL_RIGHT;
            xsend(nr, buf, 1);

            memmove(cmap, cmap + 1, sizeof(struct cmap) * (TILEX * TILEY - 1));
        } else if (cpl->x == world.chars[cn].x + 1 && cpl->y == world.chars[cn].y) {
            buf[0] = SV_SCROLL_LEFT;
            xsend(nr, buf, 1);

            memmove(cmap + 1, cmap, sizeof(struct cmap) * (TILEX * TILEY - 1));
        } else if (cpl->x == world.chars[cn].x && cpl->y == world.chars[cn].y - 1) {
            buf[0] = SV_SCROLL_DOWN;
            xsend(nr, buf, 1);

            memmove(cmap, cmap + TILEX, sizeof(struct cmap) * (TILEX * TILEY - TILEX));
        } else if (cpl->x == world.chars[cn].x && cpl->y == world.chars[cn].y + 1) {
            buf[0] = SV_SCROLL_UP;
            xsend(nr, buf, 1);

            memmove(cmap + TILEX, cmap, sizeof(struct cmap) * (TILEX * TILEY - TILEX));
        } else if (cpl->x == world.chars[cn].x + 1 && cpl->y == world.chars[cn].y + 1) {
            buf[0] = SV_SCROLL_LEFTUP;
            xsend(nr, buf, 1);

            memmove(cmap + TILEX + 1, cmap, sizeof(struct cmap) * (TILEX * TILEY - TILEX - 1));
        } else if (cpl->x == world.chars[cn].x + 1 && cpl->y == world.chars[cn].y - 1) {
            buf[0] = SV_SCROLL_LEFTDOWN;
            xsend(nr, buf, 1);

            memmove(cmap, cmap + TILEX - 1, sizeof(struct cmap) * (TILEX * TILEY - TILEX + 1));
        } else if (cpl->x == world.chars[cn].x - 1 && cpl->y == world.chars[cn].y + 1) {
            buf[0] = SV_SCROLL_RIGHTUP;
            xsend(nr, buf, 1);

            memmove(cmap + TILEX - 1, cmap, sizeof(struct cmap) * (TILEX * TILEY - TILEX + 1));
        } else if (cpl->x == world.chars[cn].x - 1 && cpl->y == world.chars[cn].y - 1) {
            buf[0] = SV_SCROLL_RIGHTDOWN;
            xsend(nr, buf, 1);

            memmove(cmap, cmap + TILEX + 1, sizeof(struct cmap) * (TILEX * TILEY - TILEX - 1));
        }

        cpl->x = world.chars[cn].x;
        cpl->y = world.chars[cn].y;

        buf[0] = SV_SETORIGIN;
        put_s16(buf + 1, world.chars[cn].x - TMIDDLEX); //smap[0].x;
        put_s16(buf + 3, world.chars[cn].y - TMIDDLEY); //smap[0].y;
        xsend(nr, buf, 5);
    }

    // light as special case which sends multiple tiles at once
    for (n = 0; n < TILEX * TILEY; n++) {
        if (cmap[n].light != smap[n].light) {
            int bp = 0, l, bl = 0, pe;
            static int (*lfunc[])(int, int, struct cmap *, struct cmap *) = {cl_light_one, cl_light_three,
                                                                             cl_light_seven, cl_light_26};

            for (l = 0; l < (int)(sizeof(lfunc) / sizeof(int *)); l++) {
                pe = lfunc[l](n, 0, cmap, smap);
                if (pe >= bp) {
                    bp = pe;
                    bl = l;
                }
            }

            lfunc[bl](n, nr, cmap, smap);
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

        //for (f=0; (n=player[nr].changed_field[f])!=-1; f++) {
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
            xsend(nr, buf, p);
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
        xsend(nr, buf, 13);
    }
}

void char_play_sound(int cn, int sound, int vol, int pan)
{
    unsigned char buf[16] = {};
    int nr;

    nr = world.chars[cn].player;

    if (!nr) {
        return;
    }

    buf[0] = SV_PLAYSOUND;
    put_s32(buf + 1, sound);
    put_s32(buf + 5, vol);
    put_s32(buf + 9, pan);

    xsend(nr, buf, 13);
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

void plr_getmap_complete(int nr)
{
    int cn, co, light, tmp, visible, infra = 0;
    int x, y, n, m;
    int ys, ye, xs, xe;
    unsigned char do_all = 0;
    struct cmap *smap;

    cn = player[nr].usnr;
    smap = player[nr].smap;

    ys = world.chars[cn].y - (TILEY / 2) + YSCUT;
    ye = world.chars[cn].y + (TILEY / 2) - YECUT;
    xs = world.chars[cn].x - (TILEX / 2) + XSCUT;
    xe = world.chars[cn].x + (TILEX / 2) - XECUT;

    // trigger recomputation of visibility map
    game().visibility.can_see(Character(cn), world.chars[cn].x, world.chars[cn].y, world.chars[cn].x + 1,
                              world.chars[cn].y + 1, 16);
    const Visibility::View &view = game().visibility.view(Character(cn));

    // check if visibility changed
    if (player[nr].vx != view.x || player[nr].vy != view.y || mcmp(player[nr].visi, view.vis, 40 * 40)) {
        mcpy(player[nr].visi, view.vis, 40 * 40);
        player[nr].vx = view.x;
        player[nr].vy = view.y;
        do_all = 1;
    }

    if (IS_BUILDING(cn)) {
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
                mcmp(&player[nr].xmap[n], &world.map[m], sizeof(struct map))) // any change on map data?
            {
                mcpy(&player[nr].xmap[n], &world.map[m], sizeof(struct map)); // remember changed values
            } else {
                continue;
            }

            //player[nr].changed_field[p++]=n;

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

            if (IS_BUILDING(cn)) {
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
    //player[nr].changed_field[p++]=-1;

    player[nr].vx = view.x;
    player[nr].vy = view.y;
}

#define YSCUTF (YSCUT + 3) //3
#define YECUTF (YECUT)     //1
#define XSCUTF (XSCUT)     //2
#define XECUTF (XECUT + 3) //2

void plr_getmap_fast(int nr)
{
    int cn, co, light, tmp, visible, infra = 0;
    int x, y, n, m;
    int ys, ye, xs, xe;
    unsigned char do_all = 0;
    struct cmap *smap;

    cn = player[nr].usnr;
    smap = player[nr].smap;

    ys = world.chars[cn].y - (TILEY / 2) + YSCUTF;
    ye = world.chars[cn].y + (TILEY / 2) - YECUTF;
    xs = world.chars[cn].x - (TILEX / 2) + XSCUTF;
    xe = world.chars[cn].x + (TILEX / 2) - XECUTF;

    // trigger recomputation of visibility map
    game().visibility.can_see(Character(cn), world.chars[cn].x, world.chars[cn].y, world.chars[cn].x + 1,
                              world.chars[cn].y + 1, 16);
    const Visibility::View &view = game().visibility.view(Character(cn));

    // check if visibility changed
    if (player[nr].vx != view.x || player[nr].vy != view.y || mcmp(player[nr].visi, view.vis, 40 * 40)) {
        mcpy(player[nr].visi, view.vis, 40 * 40);
        player[nr].vx = view.x;
        player[nr].vy = view.y;
        do_all = 1;
    }

    if (IS_BUILDING(cn)) {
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
                mcmp(&player[nr].xmap[n], &world.map[m], sizeof(struct map))) // any change on map data?
            {
                mcpy(&player[nr].xmap[n], &world.map[m], sizeof(struct map)); // remember changed values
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

            if (IS_BUILDING(cn)) {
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
    player[nr].vx = view.x;
    player[nr].vy = view.y;
}

void plr_clear_map(void)
{
    int n;

    for (n = 1; n < MAXPLAYER; n++) {
        bzero(player[n].smap, sizeof(player[n].smap));
        player[n].vx = 0; // force do_all in plr_getmap
    }
}

void plr_getmap(int nr)
{
    static int mode = 0;

    if (world.globals->load_avg > 8000 && mode == 0 && (world.globals->flags & GF_SPEEDY)) {
        mode = 1;
        plr_clear_map();
        game().announcer.announce(Character(), Character(), "Entered speed savings mode. Display will be imperfect.\n");
    }
    if ((!(world.globals->flags & GF_SPEEDY) || world.globals->load_avg < 6500) && mode != 0) {
        mode = 0;
        game().announcer.announce(Character(), Character(), "Left speed savings mode.\n");
    }

    if (mode == 0) {
        plr_getmap_complete(nr);
    } else {
        plr_getmap_fast(nr);
    }
}

void stone_gc(int cn, int mode)
{
    int co;

    if (!(world.chars[cn].flags & CF_PLAYER)) {
        return;
    }
    if (!(co = world.chars[cn].data[CHD_COMPANION])) {
        return;
    }
    if (!IS_ACTIVECHAR(co)) {
        return;
    }
    if (world.chars[co].data[CHD_MASTER] != cn) {
        return;
    }
    if (mode) {
        world.chars[co].flags |= CF_STONED;
    } else {
        world.chars[co].flags &= ~CF_STONED;
    }
}

void plr_tick(int nr)
{
    int cn;

    player[nr].ltick++;

    if (player[nr].state == LoginState::normal) {
        cn = player[nr].usnr;

        if (cn && world.chars[cn].data[CHD_LAG] && (world.chars[cn].flags & CF_PLAYER)) {
            if (player[nr].ltick > player[nr].rtick + world.chars[cn].data[CHD_LAG] &&
                !(world.chars[cn].flags & CF_STONED)) {
                chlog(cn, "Turned to stone due to lag (%.2fs)", (player[nr].ltick - player[nr].rtick) / 18.0);
                world.chars[cn].flags |= CF_STONED;
                stone_gc(cn, 1);
            } else if (player[nr].ltick < player[nr].rtick + world.chars[cn].data[CHD_LAG] - TICKS &&
                       (world.chars[cn].flags & CF_STONED)) {
                chlog(cn, "Unstoned, lag is gone");
                world.chars[cn].flags &= ~CF_STONED;
                stone_gc(cn, 0);
            }
        }
    }
}

int check_valid(int cn)
{
    int n, in;

    if (world.chars[cn].x < 1 || world.chars[cn].y < 1 || world.chars[cn].x > MAPX - 2 ||
        world.chars[cn].y > MAPY - 2) {
        chlog(cn, "Killed character %s (%d) for invalid data", world.chars[cn].name, cn);
        Character(cn).die(Character());
        return 0;
    }

    n = world.chars[cn].x + world.chars[cn].y * MAPX;
    if (world.map[n].ch != (unsigned int)cn) {
        chlog(cn, "Not on map (%d)!", world.map[n].ch);
        if (world.map[n].ch) {
            chlog(cn, "drop=%d", Character(cn).place_near(900, 900, 900, 900));
        } else {
            world.map[n].ch = cn;
        }
    }

    if (IS_BUILDING(cn)) {
        return 1;
    }

    for (n = 0; n < 40; n++) {
        if ((in = world.chars[cn].item[n]) != 0) {
            if (world.items[in].carried != cn || world.items[in].used != USE_ACTIVE) {
                xlog("Reset item %d (%s,%d) from char %d (%s)", in, world.items[in].name, world.items[in].used, cn,
                     world.chars[cn].name);
                world.chars[cn].item[n] = 0;
            }
        }
    }

    for (n = 0; n < 62; n++) {
        if ((in = world.chars[cn].depot[n]) != 0) {
            if (world.items[in].carried != cn || world.items[in].used != USE_ACTIVE) {
                xlog("Reset depot item %d (%s,%d) from char %d (%s)", in, world.items[in].name, world.items[in].used,
                     cn, world.chars[cn].name);
                world.chars[cn].depot[n] = 0;
            }
        }
    }

    for (n = 0; n < 20; n++) {
        if ((in = world.chars[cn].worn[n]) != 0) {
            if (world.items[in].carried != cn || world.items[in].used != USE_ACTIVE) {
                xlog("Reset worn item %d (%s,%d) from char %d (%s)", in, world.items[in].name, world.items[in].used, cn,
                     world.chars[cn].name);
                world.chars[cn].worn[n] = 0;
            }
        }
        if ((in = world.chars[cn].spell[n]) != 0) {
            if (world.items[in].carried != cn || world.items[in].used != USE_ACTIVE) {
                xlog("Reset spell item %d (%s,%d,%d) from char %d (%s)", in, world.items[in].name,
                     world.items[in].carried, world.items[in].used, cn, world.chars[cn].name);
                world.chars[cn].spell[n] = 0;
            }
        }
    }

    if ((world.chars[cn].flags & CF_STONED) && !(world.chars[cn].flags & CF_PLAYER)) {
        int co;

        if (!(co = world.chars[cn].data[CHD_MASTER]) || !IS_ACTIVECHAR(co)) {
            world.chars[cn].flags &= ~CF_STONED;
            chlog(cn, "oops, stoned removed");
        }
    }

    return 1;
}

void check_expire(int cn)
{
    int erase = 0, t, week = 60 * 60 * 24 * 7, day = 60 * 60 * 24;

    t = merc_time();

    if (world.chars[cn].points_tot == 0) {
        if (world.chars[cn].login_date + 3 * day < t) {
            erase = 1;
        }
    } else if (world.chars[cn].points_tot < 10000) {
        if (world.chars[cn].login_date + 1 * week < t) {
            erase = 1;
        }
    } else if (world.chars[cn].points_tot < 100000) {
        if (world.chars[cn].login_date + 2 * week < t) {
            erase = 1;
        }
    } else if (world.chars[cn].points_tot < 1000000) {
        if (world.chars[cn].login_date + 4 * week < t) {
            erase = 1;
        }
    } else {
        if (world.chars[cn].login_date + 6 * week < t) {
            erase = 1;
        }
    }
    if (erase) {
        xlog("Should have erased player %s, %d exp; however disabled during development", world.chars[cn].name,
             world.chars[cn].points_tot);
        //god_destroy_items(cn);
        //world.chars[cn].used=USE_EMPTY;
    }
}

int group_active(int cn)
{
    if ((world.chars[cn].flags & (CF_PLAYER | CF_USURP | CF_NOSLEEP)) && world.chars[cn].used == USE_ACTIVE) {
        return 1;
    }

    if (world.chars[cn].data[CHD_AWAKE]) {
        return 1;
    }

    return 0;
}

char *strnchr(char *ptr, char c, int len)
{
    while (len) {
        if (*ptr == c) {
            return ptr;
        }
        ptr++;
        len--;
    }
    return NULL;
}

/* ---- the tick, in phases (called in this order by tick()) ---- */

/* the game clock: ticker, uptime statistics, a player saved now and then */
static void tick_clock(int hour)
{
    world.globals->ticker++;
    world.globals->uptime++;

    world.globals->uptime_per_hour[hour]++;
}

/* send each playing (or leaving) client its tick, count who is online */
static void tick_send_ticks(int hour)
{
    int n, online = 0;

    // send tick to players
    for (n = 1; n < MAXPLAYER; n++) {
        if (!player[n].sock) {
            continue;
        }
        if (player[n].state != LoginState::normal && player[n].state != LoginState::exit) {
            continue;
        }
        plr_tick(n);
        if (player[n].state == LoginState::normal) {
            online++;
        }
    }

    if (online > world.globals->max_online) {
        world.globals->max_online = online;
    }
    if (online > world.globals->max_online_per_hour[hour]) {
        world.globals->max_online_per_hour[hour] = online;
    }
}

/* read the clients' commands and translate them to character commands;
   timeouts */
static void tick_read_commands(void)
{
    int n;

    // check for player commands and translate to character commands, also does timeout checking
    for (n = 1; n < MAXPLAYER; n++) {
        if (!player[n].sock) {
            continue;
        }
        while (player[n].in_len >= 16) {
            plr_cmd(n);
            player[n].in_len -= 16;
            memmove(player[n].inbuf, player[n].inbuf + 16, 240);
        }
        plr_idle(n);
    }
}

/* advance connections that are still logging in */
static void tick_logins(void)
{
    int n;

    // do login stuff
    for (n = 1; n < MAXPLAYER; n++) {
        if (!player[n].sock) {
            continue;
        }
        if (player[n].state == LoginState::normal) {
            continue;
        }
        plr_state(n);
    }
}

/* send each playing client what changed: map and character */
static void tick_send_changes(void)
{
    int n;
    unsigned long long prof;

    // send changes to players
    for (n = 1; n < MAXPLAYER; n++) {
        if (!player[n].sock) {
            continue;
        }
        if (player[n].state != LoginState::normal) {
            continue;
        }
//#define SPEEDTEST
#ifdef SPEEDTEST
        {
            int zz;

            for (zz = 0; zz < 80; zz++) {
                prof = game().profiler.start();
                plr_getmap(n);
                game().profiler.stop(10, prof);
                prof = game().profiler.start();
                plr_change(n);
                game().profiler.stop(11, prof);
            }
        }
#else
        prof = game().profiler.start();
        plr_getmap(n);
        game().profiler.stop(10, prof);
        prof = game().profiler.start();
        plr_change(n);
        game().profiler.stop(11, prof);
#endif
    }
}

/* let the characters act (players' commands, NPC drivers), regenerate,
   expire, remove old bodies; character statistics */
static void tick_characters(int hour)
{
    int n, cnt, awake, body, plon;
    unsigned long long prof;

    // let characters act
    cnt = awake = body = plon = 0;

    if ((world.globals->ticker & 63) == 0) {
        world.chars[game().tick_counters.next_to_wake()].data[CHD_AWAKE] = TICKS * 60;
    }

    for (n = 1; n < MAXCHARS; n++) {
        if (world.chars[n].used == USE_EMPTY) {
            continue;
        }
        cnt++;

        if (world.chars[n].flags & CF_UPDATE) {
            Character(n).recompute();
            world.chars[n].flags &= ~CF_UPDATE;
        }

        if (world.chars[n].used == USE_NONACTIVE && (n & 1023) == (world.globals->ticker & 1023)) {
            check_expire(n);
        }
        if (world.chars[n].flags & CF_BODY) {
            if (!(world.chars[n].flags & CF_PLAYER) && world.chars[n].data[CHD_BODY_AGE]++ > TICKS * 60 * 30) {
                chlog(n, "removing lost body");
                Character(n).destroy_items();
                world.chars[n].used = USE_EMPTY;
                continue;
            }
            body++;
            continue;
        }

        if (world.chars[n].data[CHD_AWAKE] > 0) {
            world.chars[n].data[CHD_AWAKE]--; // reduce single awake
        }
        if (world.chars[n].status < 8 && !group_active(n)) {
            continue;
        }

        awake++;

        if (world.chars[n].used == USE_ACTIVE) {
            if ((n & 1023) == (world.globals->ticker & 1023) && !check_valid(n)) {
                continue;
            }
            world.chars[n].current_online_time++;
            world.chars[n].total_online_time++;
            if (world.chars[n].flags & (CF_PLAYER | CF_USURP)) {
                world.globals->total_online_time++;
                world.globals->online_per_hour[hour]++;
                if ((world.chars[n].flags & CF_PLAYER) && world.chars[n].data[CHD_SAYCOUNT] > 0) {
                    world.chars[n].data[CHD_SAYCOUNT]--;
                }
                if ((world.chars[n].flags & CF_PLAYER) && world.chars[n].data[CHD_BADWORDS] > 0) {
                    world.chars[n].data[CHD_BADWORDS]--;
                }
                if ((world.chars[n].flags & CF_PLAYER) && !(world.chars[n].flags & CF_INVISIBLE)) {
                    plon++;
                }
            }
            prof = game().profiler.start();
            Character(n).act();
            game().profiler.stop(12, prof);
        }
        Character(n).regenerate();
    }
    world.globals->character_cnt = cnt;
    world.globals->awake = awake;
    world.globals->body = body;
    world.globals->players_online = plon;
}

/* the world: respawns, effects, items, time of day and weather */
static void tick_world(void)
{
    unsigned long long prof;

    prof = game().profiler.start();
    pop_tick();
    game().profiler.stop(13, prof);
    prof = game().profiler.start();
    effect_tick();
    game().profiler.stop(14, prof);
    prof = game().profiler.start();
    item_tick();
    game().profiler.stop(15, prof);

    // do global updates like time of day, weather etc.
    prof = game().profiler.start();
    global_tick();
    game().profiler.stop(26, prof);
}

/* one game tick (Game::step() calls it 18 times a second) */
void tick(void)
{
    int hour;
    time_t t;
    struct tm *tm;

    game().profiler.tick();

    t = merc_time();
    tm = localtime(&t);
    hour = tm->tm_hour;

    tick_clock(hour);
    tick_send_ticks(hour);
    tick_read_commands();
    tick_logins();
    tick_send_changes();
    tick_characters(hour);
    tick_world();
    game().tick_counters.advance(); /* the client tick counter, the server load */
}

void player_exit(int nr)
{
    int cn;

    player[nr].state = LoginState::exit;
    player[nr].lasttick = world.globals->ticker;

    cn = player[nr].usnr;
    if (cn && cn > 0 && cn < MAXCHARS && world.chars[cn].player == nr) {
        world.chars[cn].player = 0;
    }
}
