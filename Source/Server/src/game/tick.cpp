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
                game().view.update(player[n]);
                game().profiler.stop(10, prof);
                prof = game().profiler.start();
                game().view.send_changes(player[n]);
                game().profiler.stop(11, prof);
            }
        }
#else
        prof = game().profiler.start();
        game().view.update(player[n]);
        game().profiler.stop(10, prof);
        prof = game().profiler.start();
        game().view.send_changes(player[n]);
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
