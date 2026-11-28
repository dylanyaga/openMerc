/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include <string>
#include <vector>
#include <stdio.h>
#include <sys/stat.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include <fcntl.h>
#include <unistd.h>

#include "core/server.h"
#include "storage/storage.h"
#include "app/app.h"
#include "game/npc/driver.h"
#include "app/game.h"

static char *mkp(void)
{
    static char buf[40];
    static const char *syl1[] = {"thi",  "ar",  "an",  "un",  "iss", "ish", "urs", "ur",  "ent", "esh", "ash", "jey",
                                 "jay",  "dur", "lon", "lan", "len", "lun", "so",  "lur", "gar", "cry", "au",  "dau",
                                 "dei",  "zir", "zil", "sol", "luc", "ni",  "bus", "mid", "err", "doo", "do",  "al",
                                 "ea",   "jac", "ta",  "bi",  "vae", "rif", "tol", "nim", "ru",  "li",  "fro", "sam",
                                 "beut", "bil", "ga",  "nee", "ara", "rho", "dan", "va",  "lan", "cec", "cic", "cac",
                                 "cuc",  "ix",  "vea", "cya", "hie", "bo",  "ni",  "do",  "sar", "phe", "ho",  "cos",
                                 "sin",  "tan", "mul", "har", "gur", "tar", "a",   "e",   "i",   "o",   "u",   "je",
                                 "ho",   "if",  "jai", "coy", "ya",  "pa",  "pul", "pil", "rez", "rel", "rar", "dom",
                                 "rom",  "tom", "ar",  "ur",  "ir",  "er",  "yr",  "li",  "la",  "lu",  "lo"};
    static const char *syl2[] = {"tar", "tur", "kar", "kur", "kan", "tan", "gar", "gur", "run"};
    static const char *syl3[] = {"a", "e", "i", "o", "u"};

    int n;

    buf[0] = 0;

    n = random() % (sizeof(syl1) / sizeof(char *));
    strcat(buf, syl1[n]);
    buf[0] = toupper(buf[0]);

    n = random() % (sizeof(syl2) / sizeof(char *));
    strcat(buf, syl2[n]);

    if (random() % 2) {
        return buf;
    }

    n = random() % (sizeof(syl3) / sizeof(char *));
    strcat(buf, syl3[n]);

    return buf;
}

int god_create_item(int temp)
{
    int n, m;
    unsigned long long prof;

    if (!IS_SANEITEMPLATE(temp)) {
        return 0;
    }

    prof = game().profiler.start();

    if (world.item_templates[temp].used == USE_EMPTY) {
        xlog("god_create_item(): unused template.");
        game().profiler.stop(23, prof);
        return 0;
    }

    n = game().item_pool.take().nr();
    if (!n) {
        xlog("god_create_item (god.cpp): MAXITEM reached");
        game().profiler.stop(23, prof);
        return 0;
    }

    if (world.item_templates[temp].flags & IF_UNIQUE) {
        for (m = 1; m < MAXITEM; m++) {
            if (world.items[m].used != USE_EMPTY && world.items[m].temp == temp) {
                break;
            }
        }

        if (m < MAXITEM) {
            game().profiler.stop(23, prof);
            return 0;
        }
    }

    world.items[n] = world.item_templates[temp];
    world.items[n].temp = temp;

    game().profiler.stop(23, prof);

    return n;
}

int god_create_char(int temp, int withitems)
{
    int n, m, tmp, flag = 0;

    for (n = 1; n < MAXCHARS; n++) {
        if (world.chars[n].used == USE_EMPTY) {
            break;
        }
    }

    if (n == MAXCHARS) {
        xlog("god_create_char (god.cpp): MAXCHARS reached!");
        return 0;
    }

    world.chars[n] = world.char_templates[temp];
    world.chars[n].pass1 = RANDOM(0x3fffffff);
    world.chars[n].pass2 = RANDOM(0x3fffffff);
    world.chars[n].temp = temp;

    while (1) {
        strcpy(world.chars[n].name, mkp());
        for (m = 1; m < MAXCHARS; m++) {
            if (m == n) {
                continue;
            }
            if (!strcmp(world.chars[n].name, world.chars[m].name)) {
                break;
            }
        }
        if (m == MAXCHARS) {
            break;
        }
    }
    strcpy(world.chars[n].reference, world.chars[n].name);

    sprintf(world.chars[n].description, "%s is a %s%s%s%s%s. %s%s%s looks somewhat nondescript.", world.chars[n].name,
            (world.chars[n].kindred & KIN_TEMPLAR) ? "Templar" : "",
            (world.chars[n].kindred & KIN_HARAKIM) ? "Harakim" : "",
            (world.chars[n].kindred & KIN_MERCENARY) ? "Mercenary" : "",
            (world.chars[n].kindred & KIN_SEYAN_DU) ? "Seyan'Du" : "",
            !(world.chars[n].kindred & (KIN_TEMPLAR | KIN_HARAKIM | KIN_MERCENARY | KIN_SEYAN_DU)) ? "Monster" : "",
            (world.chars[n].kindred & KIN_MALE) ? "He" : "", (world.chars[n].kindred & KIN_FEMALE) ? "She" : "",
            (world.chars[n].kindred & KIN_MONSTER) ? "It" : "");

    for (m = 0; m < 100; m++) {
        world.chars[n].data[m] = 0;
    }
    world.chars[n].attack_cn = 0;
    world.chars[n].skill_nr = 0;
    world.chars[n].goto_x = 0;
    world.chars[n].use_nr = 0;
    world.chars[n].misc_action = 0;
    world.chars[n].stunned = 0;
    world.chars[n].retry = 0;
    world.chars[n].dir = DX_DOWN;

    for (m = 0; m < 40; m++) {
        if ((tmp = world.chars[n].item[m]) != 0) {
            if (withitems) {
                tmp = god_create_item(tmp);
                if (!tmp) {
                    flag = 1;
                }
                world.items[tmp].carried = n;
            } else {
                tmp = 0;
            }
            world.chars[n].item[m] = tmp;
        }
    }

    for (m = 0; m < 20; m++) {
        if ((tmp = world.chars[n].worn[m]) != 0) {
            if (withitems) {
                tmp = god_create_item(tmp);
                if (!tmp) {
                    flag = 1;
                }
                world.items[tmp].carried = n;
            } else {
                tmp = 0;
            }
            world.chars[n].worn[m] = tmp;
        }
    }

    for (m = 0; m < 20; m++) {
        if (world.chars[n].spell[m] != 0) {
            world.chars[n].spell[m] = 0;
        }
    }

    if ((tmp = world.chars[n].citem) != 0) {
        if (withitems) {
            tmp = god_create_item(tmp);
            if (!tmp) {
                flag = 1;
            }
            world.items[tmp].carried = n;
        } else {
            tmp = 0;
        }
        world.chars[n].citem = tmp;
    }

    if (flag) {
        god_destroy_items(n);
        world.chars[n].used = USE_EMPTY;
        return 0;
    }

    world.chars[n].a_end = 1000000;
    world.chars[n].a_hp = 1000000;
    world.chars[n].a_mana = 1000000;

    Character(n).update();

    return n;
}

int god_change_pass(int cn, int co, char *pass)
{
    int hash, n;

    if (co < 1 || co >= MAXCHARS) {
        Character(cn).log(0, "Character out of bounds.\n");
        return 0;
    }
    if (!pass || !*pass) {
        if (cn != co) {
            Character(cn).log(1, "Removed %s's password.\n", world.chars[co].name);
        } else {
            Character(cn).log(1, "Removed password.\n");
        }
        chlog(cn, "Removed password");
        world.chars[co].flags &= ~CF_PASSWD;
        bzero(world.chars[co].passwd, sizeof(world.chars[co].passwd));
        return 1;
    }
    memcpy(world.chars[co].passwd, pass, 15);
    world.chars[co].passwd[15] = 0;

    if (cn != co) {
        Character(cn).log(1, "Set %s's password to \"%s\".\n", world.chars[co].name, world.chars[co].passwd);
    } else {
        Character(cn).log(1, "Set your password to \"%s\".\n", world.chars[co].passwd);
    }

    for (n = hash = 0; n < 15 && world.chars[co].passwd[n]; n++) {
        hash ^= (world.chars[co].passwd[n] << (n * 2));
    }

    chlog(cn, "Set %s's (%d) password to hash %u", world.chars[co].name, co, hash);

    world.chars[co].flags |= CF_PASSWD;

    return 1;
}

int god_drop_item(int nr, int x, int y)
{
    int m;

    if (!SANEXY(x, y)) {
        return 0;
    }
    m = XY2M(x, y);
    if (world.map[m].ch || world.map[m].to_ch || world.map[m].it ||
        (world.map[m].flags & (MF_MOVEBLOCK | MF_DEATHTRAP)) || world.map[m].fsprite) {
        return 0;
    }

    world.map[m].it = nr;

    world.items[nr].x = (short)x;
    world.items[nr].y = (short)y;
    world.items[nr].carried = 0;

    if (world.items[nr].active) {
        if (world.items[nr].light[1]) {
            game().map.add_light(x, y, world.items[nr].light[1]);
        }
    } else {
        if (world.items[nr].light[0]) {
            game().map.add_light(x, y, world.items[nr].light[0]);
        }
    }

    return 1;
}

int god_remove_item(int cn, int nr)
{
    int in;

    in = world.chars[cn].worn[nr];
    if (!in) {
        return 0;
    }

    world.items[in].x = 0;
    world.items[in].y = 0;
    world.items[in].carried = 0;

    world.chars[cn].worn[nr] = 0;

    Character(cn).update();

    return in;
}

int god_drop_item_fuzzy(int nr, int x, int y)
{
    if (god_drop_item(nr, x, y)) {
        return 1;
    }

    if (game().visibility.can_go(x, y, x + 1, y) && god_drop_item(nr, x + 1, y)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x - 1, y) && god_drop_item(nr, x - 1, y)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x, y + 1) && god_drop_item(nr, x, y + 1)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x, y - 1) && god_drop_item(nr, x, y - 1)) {
        return 1;
    }

    if (game().visibility.can_go(x, y, x + 1, y + 1) && god_drop_item(nr, x + 1, y + 1)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x + 1, y - 1) && god_drop_item(nr, x + 1, y - 1)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x - 1, y + 1) && god_drop_item(nr, x - 1, y + 1)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x - 1, y - 1) && god_drop_item(nr, x - 1, y - 1)) {
        return 1;
    }

    if (game().visibility.can_go(x, y, x + 2, y - 2) && god_drop_item(nr, x + 2, y - 2)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x + 2, y - 1) && god_drop_item(nr, x + 2, y - 1)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x + 2, y + 0) && god_drop_item(nr, x + 2, y + 0)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x + 2, y + 1) && god_drop_item(nr, x + 2, y + 1)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x + 2, y + 2) && god_drop_item(nr, x + 2, y + 2)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x - 2, y - 2) && god_drop_item(nr, x - 2, y - 2)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x - 2, y - 1) && god_drop_item(nr, x - 2, y - 1)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x - 2, y + 0) && god_drop_item(nr, x - 2, y + 0)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x - 2, y + 1) && god_drop_item(nr, x - 2, y + 1)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x - 2, y + 2) && god_drop_item(nr, x - 2, y + 2)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x - 1, y + 2) && god_drop_item(nr, x - 1, y + 2)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x + 0, y + 2) && god_drop_item(nr, x + 0, y + 2)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x + 1, y + 2) && god_drop_item(nr, x + 1, y + 2)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x - 1, y - 2) && god_drop_item(nr, x - 1, y - 2)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x + 0, y - 2) && god_drop_item(nr, x + 0, y - 2)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x + 1, y - 2) && god_drop_item(nr, x + 1, y - 2)) {
        return 1;
    }

    return 0;
}

int god_drop_char(int cn, int x, int y)
{
    int m, in;

    if (x < 1 || x > MAPX - 2 || y < 1 || y > MAPY - 2) {
        return 0;
    }

    m = x + y * MAPX;
    if (world.map[m].ch || world.map[m].to_ch ||
        ((in = world.map[m].it) != 0 && (world.items[in].flags & IF_MOVEBLOCK)) ||
        (world.map[m].flags & MF_MOVEBLOCK) || (world.map[m].flags & MF_TAVERN) ||
        (world.map[m].flags & MF_DEATHTRAP)) {
        return 0;
    }

    world.chars[cn].x = (unsigned short)x;
    world.chars[cn].y = (unsigned short)y;
    world.chars[cn].tox = (unsigned short)x;
    world.chars[cn].toy = (unsigned short)y;

    game().map.place(Character(cn));

    return 1;
}

int god_drop_char_fuzzy(int nr, int x, int y)
{
    if (god_drop_char(nr, x, y)) {
        return 1;
    }

    if (game().visibility.can_go(x, y, x + 1, y) && god_drop_char(nr, x + 1, y)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x - 1, y) && god_drop_char(nr, x - 1, y)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x, y + 1) && god_drop_char(nr, x, y + 1)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x, y - 1) && god_drop_char(nr, x, y - 1)) {
        return 1;
    }

    if (game().visibility.can_go(x, y, x + 1, y + 1) && god_drop_char(nr, x + 1, y + 1)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x + 1, y - 1) && god_drop_char(nr, x + 1, y - 1)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x - 1, y + 1) && god_drop_char(nr, x - 1, y + 1)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x - 1, y - 1) && god_drop_char(nr, x - 1, y - 1)) {
        return 1;
    }

    if (game().visibility.can_go(x, y, x + 2, y - 2) && god_drop_char(nr, x + 2, y - 2)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x + 2, y - 1) && god_drop_char(nr, x + 2, y - 1)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x + 2, y + 0) && god_drop_char(nr, x + 2, y + 0)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x + 2, y + 1) && god_drop_char(nr, x + 2, y + 1)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x + 2, y + 2) && god_drop_char(nr, x + 2, y + 2)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x - 2, y - 2) && god_drop_char(nr, x - 2, y - 2)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x - 2, y - 1) && god_drop_char(nr, x - 2, y - 1)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x - 2, y + 0) && god_drop_char(nr, x - 2, y + 0)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x - 2, y + 1) && god_drop_char(nr, x - 2, y + 1)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x - 2, y + 2) && god_drop_char(nr, x - 2, y + 2)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x - 1, y + 2) && god_drop_char(nr, x - 1, y + 2)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x + 0, y + 2) && god_drop_char(nr, x + 0, y + 2)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x + 1, y + 2) && god_drop_char(nr, x + 1, y + 2)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x - 1, y - 2) && god_drop_char(nr, x - 1, y - 2)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x + 0, y - 2) && god_drop_char(nr, x + 0, y - 2)) {
        return 1;
    }
    if (game().visibility.can_go(x, y, x + 1, y - 2) && god_drop_char(nr, x + 1, y - 2)) {
        return 1;
    }

    return 0;
}

int god_drop_char_fuzzy_large(int nr, int x, int y, int xs, int ys)
{
    if (game().visibility.can_go(xs, ys, x, y) && god_drop_char(nr, x, y)) {
        return 1;
    }

    if (game().visibility.can_go(xs, ys, x + 1, y) && god_drop_char(nr, x + 1, y)) {
        return 1;
    }
    if (game().visibility.can_go(xs, ys, x - 1, y) && god_drop_char(nr, x - 1, y)) {
        return 1;
    }
    if (game().visibility.can_go(xs, ys, x, y + 1) && god_drop_char(nr, x, y + 1)) {
        return 1;
    }
    if (game().visibility.can_go(xs, ys, x, y - 1) && god_drop_char(nr, x, y - 1)) {
        return 1;
    }

    if (game().visibility.can_go(xs, ys, x + 1, y + 1) && god_drop_char(nr, x + 1, y + 1)) {
        return 1;
    }
    if (game().visibility.can_go(xs, ys, x + 1, y - 1) && god_drop_char(nr, x + 1, y - 1)) {
        return 1;
    }
    if (game().visibility.can_go(xs, ys, x - 1, y + 1) && god_drop_char(nr, x - 1, y + 1)) {
        return 1;
    }
    if (game().visibility.can_go(xs, ys, x - 1, y - 1) && god_drop_char(nr, x - 1, y - 1)) {
        return 1;
    }

    if (game().visibility.can_go(xs, ys, x + 2, y - 2) && god_drop_char(nr, x + 2, y - 2)) {
        return 1;
    }
    if (game().visibility.can_go(xs, ys, x + 2, y - 1) && god_drop_char(nr, x + 2, y - 1)) {
        return 1;
    }
    if (game().visibility.can_go(xs, ys, x + 2, y + 0) && god_drop_char(nr, x + 2, y + 0)) {
        return 1;
    }
    if (game().visibility.can_go(xs, ys, x + 2, y + 1) && god_drop_char(nr, x + 2, y + 1)) {
        return 1;
    }
    if (game().visibility.can_go(xs, ys, x + 2, y + 2) && god_drop_char(nr, x + 2, y + 2)) {
        return 1;
    }
    if (game().visibility.can_go(xs, ys, x - 2, y - 2) && god_drop_char(nr, x - 2, y - 2)) {
        return 1;
    }
    if (game().visibility.can_go(xs, ys, x - 2, y - 1) && god_drop_char(nr, x - 2, y - 1)) {
        return 1;
    }
    if (game().visibility.can_go(xs, ys, x - 2, y + 0) && god_drop_char(nr, x - 2, y + 0)) {
        return 1;
    }
    if (game().visibility.can_go(xs, ys, x - 2, y + 1) && god_drop_char(nr, x - 2, y + 1)) {
        return 1;
    }
    if (game().visibility.can_go(xs, ys, x - 2, y + 2) && god_drop_char(nr, x - 2, y + 2)) {
        return 1;
    }
    if (game().visibility.can_go(xs, ys, x - 1, y + 2) && god_drop_char(nr, x - 1, y + 2)) {
        return 1;
    }
    if (game().visibility.can_go(xs, ys, x + 0, y + 2) && god_drop_char(nr, x + 0, y + 2)) {
        return 1;
    }
    if (game().visibility.can_go(xs, ys, x + 1, y + 2) && god_drop_char(nr, x + 1, y + 2)) {
        return 1;
    }
    if (game().visibility.can_go(xs, ys, x - 1, y - 2) && god_drop_char(nr, x - 1, y - 2)) {
        return 1;
    }
    if (game().visibility.can_go(xs, ys, x + 0, y - 2) && god_drop_char(nr, x + 0, y - 2)) {
        return 1;
    }
    if (game().visibility.can_go(xs, ys, x + 1, y - 2) && god_drop_char(nr, x + 1, y - 2)) {
        return 1;
    }

    return 0;
}

int god_give_char(int in, int cn)
{
    int n;

    if (!IS_SANEITEM(in) || !IS_LIVINGCHAR(cn)) {
        return 0;
    }
    for (n = 0; n < 40; n++) {
        if (!world.chars[cn].item[n]) {
            break;
        }
    }
    if (n == 40) {
        return 0;
    }

    world.chars[cn].item[n] = in;

    world.items[in].x = 0;
    world.items[in].y = 0;
    world.items[in].carried = cn;

    Character(cn).update();

    return 1;
}

int god_take_from_char(int in, int cn)
{
    int n;

    if (world.chars[cn].citem == (unsigned int)in) {
        world.chars[cn].citem = 0;
    } else {
        for (n = 0; n < 40; n++) {
            if (world.chars[cn].item[n] == (unsigned int)in) {
                break;
            }
        }
        if (n < 40) {
            world.chars[cn].item[n] = 0;
        } else {
            for (n = 0; n < 20; n++) {
                if (world.chars[cn].worn[n] == (unsigned int)in) {
                    break;
                }
            }
            if (n == 20) {
                return 0;
            }
            world.chars[cn].worn[n] = 0;
        }
    }

    world.items[in].x = 0;
    world.items[in].y = 0;
    world.items[in].carried = 0;

    Character(cn).update();

    return 1;
}

int god_transfer_char(int cn, int x, int y)
{
    if (!IS_SANECHAR(cn) || !SANEXY(x, y)) {
        return 0;
    }

    world.chars[cn].status = 0;
    world.chars[cn].attack_cn = 0;
    world.chars[cn].skill_nr = 0;
    world.chars[cn].goto_x = 0;

    game().map.remove(Character(cn));

    if (god_drop_char_fuzzy_large(cn, x, y, x, y)) {
        return 1;
    }
    if (god_drop_char_fuzzy_large(cn, x + 3, y, x, y)) {
        return 1;
    }
    if (god_drop_char_fuzzy_large(cn, x - 3, y, x, y)) {
        return 1;
    }
    if (god_drop_char_fuzzy_large(cn, x, y + 3, x, y)) {
        return 1;
    }
    if (god_drop_char_fuzzy_large(cn, x, y - 3, x, y)) {
        return 1;
    }

    game().map.place(Character(cn));

    return 0;
}

/* CS, 991128: GOTO n|e|s|w <nnn> */
void god_goto(int cn, int co, const char *cx, const char *cy)
{
    int xo, yo;

    xo = world.chars[co].x;
    yo = world.chars[co].y;

    if (!*cy) // GOTO to a character
    {
        int who = dbatoi(cx);
        if (!IS_SANECHAR(who) || ((world.chars[who].flags & CF_GOD) && !(world.chars[cn].flags & CF_GOD))) {
            Character(cn).log(0, "Bad character: %s!\n", cx);
            return;
        } else if (god_transfer_char(co, world.chars[who].x, world.chars[who].y)) {
            chlog(cn, "IMP: transferred %s to %s (%s).", world.chars[co].name, world.chars[who].name,
                  get_area_m(world.chars[who].x, world.chars[who].y, 0));
            if (!(world.chars[co].flags & CF_INVISIBLE)) {
                fx_add_effect(FX_TELEPORTMIST, 0, xo, yo, 0);
                fx_add_effect(FX_TELEPORTMIST, 0, world.chars[co].x, world.chars[co].y, 0);
            }
            return;
        }
    } else // x,y coordinates
    {
        int x, y;

        x = world.chars[co].x;
        y = world.chars[co].y;
        if (!strcasecmp(cx, "n")) {
            x -= atoi(cy);
        } else if (!strcasecmp(cx, "e")) {
            y += atoi(cy);
        } else if (!strcasecmp(cx, "s")) {
            x += atoi(cy);
        } else if (!strcasecmp(cx, "w")) {
            y -= atoi(cy);
        } else {
            x = atoi(cx);
            y = atoi(cy);
        }
        if (!SANEXY(x, y)) {
            Character(cn).log(0, "Bad coordinates(%d %d)\n", x, y);
            return;
        }
        if (god_transfer_char(co, x, y)) {
            chlog(cn, "IMP: transferred %s to %d,%d (%s).", world.chars[co].name, x, y, get_area_m(x, y, 0));
            if (!(world.chars[co].flags & CF_INVISIBLE)) {
                fx_add_effect(FX_TELEPORTMIST, 0, xo, yo, 0);
                fx_add_effect(FX_TELEPORTMIST, 0, world.chars[co].x, world.chars[co].y, 0);
            }
            return;
        }
    }
    Character(cn).log(0, "GOTO failed. Dykstra was right (Elrac will explain this comment if you ask nicely).\n");
    return;
}

void god_info(int cn, int co)
{
    int t;
    /* CS, 991128: Support for different levels of #INFO */
    char cnum_str[20], pos_str[30], temp_str[20], need_str[20];
    int pos_x, pos_y;
    int pts;

    if (!IS_SANECHAR(co)) {
        Character(cn).log(0, "There's no such character.\n");
        return;
    }

    if (IS_SANENPC(co) && !(IS_GOD(cn) | IS_IMP(cn) | IS_USURP(cn))) {
        Character(cn).log(0, "Access denied.\n");
        return;
    }

    if ((world.chars[co].flags & CF_GOD) && !(world.chars[cn].flags & CF_GOD)) {
        Character(cn).log(0, "Access denied.\n");
        return;
    }

    char_info(cn, co);
    /* CS, 991127: No position for invis Imps, no char num to staff */
    if (IS_IMP(cn) || IS_USURP(cn)) {
        sprintf(cnum_str, " (%d)", co);
    } else {
        cnum_str[0] = '\0';
    }
    pos_x = world.chars[co].x;
    pos_y = world.chars[co].y;
    if (!IS_IMP(cn) && !IS_USURP(cn) &&
        ((world.chars[co].flags & (CF_INVISIBLE | CF_NOWHO)) &&
         Character(co).invis_level() > Character(cn).invis_level())) {
        pos_x = pos_y = 0;
    }
    if (pos_x != 0 || pos_y != 0) {
        sprintf(pos_str, " Pos=%d,%d.", pos_x, pos_y);
    } else {
        pos_str[0] = '\0';
    }
    /* CS, 991127: Display exp/exp to next level or template number */
    pts = world.chars[co].points_tot;
    strcpy(need_str, int2str(Ranks::to_next(pts)));
    if (IS_PLAYER(co)) {
        Character(cn).log(2, "%s %s%s%s Pts/need=%s/%s.\n", who_rank_name[Ranks::rank_of(pts)], world.chars[co].name,
                          cnum_str, pos_str, int2str(pts), need_str);
    } else {
        if (IS_IMP(cn) || IS_USURP(cn)) {
            sprintf(temp_str, " Temp=%d", world.chars[co].temp);
        } else {
            temp_str[0] = '\0';
        }
        Character(cn).log(2, "%s %s%s%s%s.\n", who_rank_name[Ranks::rank_of(pts)], world.chars[co].name, cnum_str,
                          pos_str, temp_str);
    }
    Character(cn).log(2, "HP=%d/%d, End=%d/%d, Mana=%d/%d.\n", world.chars[co].a_hp / 1000, world.chars[co].hp[5],
                      world.chars[co].a_end / 1000, world.chars[co].end[5], world.chars[co].a_mana / 1000,
                      world.chars[co].mana[5]);
    Character(cn).log(2, "Speed=%d. Gold=%d.%02dG (%d.%02dG).\n", world.chars[co].speed, world.chars[co].gold / 100,
                      world.chars[co].gold % 100, world.chars[co].data[CHD_BANK] / 100,
                      world.chars[co].data[CHD_BANK] % 100);
    if (IS_PLAYER(co) && IS_PURPLE(co) && world.chars[co].data[CHD_ATTACKTIME]) {
        if (IS_IMP(cn) && IS_SANEPLAYER(world.chars[co].data[CHD_ATTACKVICT])) {
            Character(cn).log(0, "Last PvP attack: %s, against %s.\n",
                              ago_string(world.globals->ticker - world.chars[co].data[CHD_ATTACKTIME]),
                              world.chars[world.chars[co].data[CHD_ATTACKVICT]].name);
        } else {
            Character(cn).log(0, "Last PvP attack: %s.\n",
                              ago_string(world.globals->ticker - world.chars[co].data[CHD_ATTACKTIME]));
        }
    }
    if (IS_IMP(cn) || IS_USURP(cn)) {
        if (IS_PLAYER(co)) {
            Character(cn).log(3, "Killed %d NPCs below rank, %d NPCs at rank, %d NPCs above rank.\n",
                              world.chars[co].data[CHD_KILLS_BELOW], world.chars[co].data[CHD_KILLS_AT],
                              world.chars[co].data[CHD_KILLS_ABOVE]);
            Character(cn).log(3, "Killed %d players outside arena, killed %d shopkeepers.\n",
                              world.chars[co].data[CHD_PLAYERKILLS], world.chars[co].data[CHD_SHOPKILLS]);
            Character(cn).log(
                    3, "BS: Killed %d NPCs below rank, %d NPCs at rank, %d NPCs above rank, %d candles returned.\n",
                    world.chars[co].data[CHD_BSKILLS_BELOW], world.chars[co].data[CHD_BSKILLS_AT],
                    world.chars[co].data[CHD_BSKILLS_ABOVE], world.chars[co].data[CHD_CANDLES]);
        }
        Character(cn).log(3, "Armor=%d, Weapon=%d. Alignment=%d.\n", world.chars[co].armor, world.chars[co].weapon,
                          world.chars[co].alignment);
        Character(cn).log(3, "Group=%d (%d), Single Awake=%d, Spells=%d.\n", world.chars[co].data[CHD_GROUP],
                          group_active(co), world.chars[co].data[CHD_AWAKE], world.chars[co].data[CHD_QUEUEDSPELLS]);
        Character(cn).log(3, "Luck=%d, Gethit_Dam=%d.\n", world.chars[co].luck, world.chars[co].gethit_dam);
        Character(cn).log(3, "Current Online Time: %dd %dh %dm %ds, Total Online Time: %dd %dh %dm %ds.\n",
                          world.chars[co].current_online_time / (TICKS * 60 * 60 * 24),
                          world.chars[co].current_online_time / (TICKS * 60 * 60) % 24,
                          world.chars[co].current_online_time / (TICKS * 60) % 60,
                          world.chars[co].current_online_time / (TICKS) % 60,
                          world.chars[co].total_online_time / (TICKS * 60 * 60 * 24),
                          world.chars[co].total_online_time / (TICKS * 60 * 60) % 24,
                          world.chars[co].total_online_time / (TICKS * 60) % 60,
                          world.chars[co].total_online_time / (TICKS) % 60);

        if (IS_SANENPC(co) && world.chars[co].data[NPD_DIEAT]) {
            t = world.chars[co].data[NPD_DIEAT] - world.globals->ticker;
            t /= TICKS;
            Character(cn).log(3, "Will self destruct in %dm %ds.\n", t / 60, t % 60);
        }
    }
    return;
}

void god_iinfo(int cn, int in)
{
    if (!IS_SANEITEM(in)) {
        Character(cn).log(0, "Argument out of bounds.\n");
        return;
    }
    if (!IS_USEDITEM(in)) {
        Character(cn).log(0, "There's no such item.\n");
        return;
    }

    item_info(cn, in, 0);
    Character(cn).log(1, "Owner: %s (%d), Position %d,%d.\n", world.chars[world.items[in].carried].name,
                      world.items[in].carried, world.items[in].x, world.items[in].y);
    return;
}

void god_tinfo(int cn, int temp)
{
    int in;

    if (!IS_SANEITEMPLATE(temp) || !world.item_templates[temp].used) {
        Character(cn).log(0, "There's no such item.\n");
        return;
    }

    for (in = 1; in < MAXITEM; in++) {
        if (world.items[in].used == USE_EMPTY) {
            continue;
        }
        if (world.items[in].temp == temp) {
            break;
        }
    }

    if (in == MAXITEM) {
        Character(cn).log(1, "No %s is in the game.\n", world.item_templates[temp].name);
        return;
    }

    item_info(cn, in, 0);
    Character(cn).log(1, "Owner: %s (%d), Position %d,%d (%d).\n", world.chars[world.items[in].carried].name,
                      world.items[in].carried, world.items[in].x, world.items[in].y, in);
}

void god_unique(int cn)
{
    static int unique[60] = {280, 281, 282, 283, 284, 285, 286, 287, 288, 289, 290, 291, 292, 525, 526,
                             527, 528, 529, 530, 531, 532, 533, 534, 535, 536, 537, 538, 539, 540, 541,
                             542, 543, 544, 545, 546, 547, 548, 549, 550, 551, 552, 553, 554, 555, 556,
                             572, 573, 574, 575, 576, 577, 578, 579, 580, 581, 582, 583, 584, 585, 586};
    int owner[60];
    int n, in;

    for (n = 0; n < 60; n++) {
        owner[n] = 0;
    }

    for (in = 1; in < MAXITEM; in++) {
        if (world.items[in].used == USE_EMPTY) {
            continue;
        }
        for (n = 0; n < 60; n++) {
            if (world.items[in].temp == unique[n]) {
                owner[n] = world.items[in].carried;
            }
        }
    }

    for (n = 0; n < 60; n++) {
        Character(cn).log(2, "%-25.25s: %.10s (%d)\n", world.item_templates[unique[n]].name, world.chars[owner[n]].name,
                          owner[n]);
    }
}

char *int2str(int val)
{
    static char buf[256];

    if (val < 99 * 1000) {
        sprintf(buf, "%d", val);
    } else if (val < 99 * 1000 * 1000) {
        sprintf(buf, "%dK", val / 1000);
    } else {
        sprintf(buf, "%dM", val / 1000000);
    }

    return buf;
}

void god_who(int cn)
{
    int n, players, font, showarea;

    players = 0;
    Character(cn).log(3, "-----------------------------------------------\n");
    for (n = 1; n < MAXCHARS; n++) {
        if (!IS_ACTIVECHAR(n)) {
            continue;
        } else if (!IS_PLAYER(n)) {
            if (!IS_USURP(n)) {
                continue;
            }
            if (!(IS_GOD(cn) || IS_IMP(cn))) {
                continue;
            }
            font = 3; // Usurped mobs are blue for imps
        } else if (IS_INVISIBLE(n)) {
            if (Character(cn).invis_level() < Character(n).invis_level()) {
                continue;
            }
            font = 0; // Invisible chars are red for highers
        } else if (world.chars[n].flags & CF_NOWHO) {
            if (!(world.chars[cn].flags & (CF_IMP | CF_GOD))) {
                continue;
            }
            // only imps below this point
            font = 3; // NOWHO'd chars are blue for imps
        } else if (IS_STAFF(n) || IS_GOD(n)) {
            // staff and gods are green for everyone
            font = 2;
        } else {
            font = 1; // all others yellow
        }
        players++;

        showarea = 1;
        if ((world.chars[n].flags & CF_GOD) && !(world.chars[cn].flags & CF_GOD)) {
            showarea = 0;
        }
        if ((world.chars[n].kindred & KIN_PURPLE) && !(world.chars[cn].flags & (CF_GOD | CF_IMP | CF_USURP))) {
            showarea = 0;
        }

        Character(cn).log(font, "%4d: %-10.10s%c%c%c %-8.8s %.18s\n", n, world.chars[n].name, IS_PURPLE(n) ? '*' : ' ',
                          (world.chars[n].flags & CF_POH) ? '+' : ' ',
                          (world.chars[n].flags & CF_POH_LEADER) ? '+' : ' ', int2str(world.chars[n].points_tot),
                          !showarea ? "--------" : get_area(n, 0));
    }
    /* list player's GC and thralls, if any */
    for (n = 1; n < MAXCHARS; n++) {
        if (world.chars[n].flags & (CF_PLAYER)) {
            continue;
        }
        if (world.chars[n].data[CHD_MASTER] != cn) {
            continue;
        }
        Character(cn).log(3, "%.5s %-10.10s%c%c%c %.23s\n", who_rank_name[Character(n).rank()], world.chars[n].name,
                          IS_PURPLE(n) ? '*' : ' ', (world.chars[n].flags & CF_POH) ? '+' : ' ',
                          (world.chars[n].flags & CF_POH_LEADER) ? '+' : ' ', get_area(n, 0));
    }
    Character(cn).log(3, "-----------------------------------------------\n");
    Character(cn).log(1, "%3d player%s online.\n", players, (players > 1) ? "s" : "");
}

void god_implist(int cn)
{
    int n, players, showarea;

    players = 0;
    Character(cn).log(3, "-----------------------------------------------\n");
    for (n = 1; n < MAXCHARS; n++) {
        if (!IS_USEDCHAR(n)) {
            continue;
        }
        if (!IS_PLAYER(n)) {
            continue;
        }
        if (!IS_IMP(n)) {
            continue;
        }
        players++;

        showarea = 1;
        if ((world.chars[n].flags & CF_GOD) && !(world.chars[cn].flags & CF_GOD)) {
            showarea = 0;
        }
        if ((world.chars[n].kindred & KIN_PURPLE) && !(world.chars[cn].flags & (CF_GOD | CF_IMP | CF_USURP))) {
            showarea = 0;
        }

        Character(cn).log(1, "%4d: %-10.10s%c%c%c %-8.8s %.18s\n", n, world.chars[n].name, IS_PURPLE(n) ? '*' : ' ',
                          (world.chars[n].flags & CF_POH) ? '+' : ' ',
                          (world.chars[n].flags & CF_POH_LEADER) ? '+' : ' ', int2str(world.chars[n].points_tot),
                          !showarea ? "--------" : get_area(n, 0));
    }
    Character(cn).log(3, "-----------------------------------------------\n");
    Character(cn).log(1, "%3d imp%s.\n", players, (players > 1) ? "s" : "");
}

void user_who(int cn)
{
    int n, players, gc, font, showarea;

    Character(cn).log(1, "-----------------------------------------------\n");
    players = 0;
    /* list players */
    for (n = 1; n < MAXCHARS; n++) {
        if (!(world.chars[n].flags & (CF_PLAYER))) {
            continue;
        }
        if (world.chars[n].used != USE_ACTIVE || (world.chars[n].flags & (CF_INVISIBLE | CF_NOWHO))) {
            continue;
        }
        players++;
        /* color staff and gods green */
        font = (IS_STAFF(n) || IS_GOD(n)) ? 2 : 1;

        showarea = 1;
        if ((world.chars[n].flags & CF_GOD) && !(world.chars[cn].flags & CF_GOD)) {
            showarea = 0;
        }
        if ((world.chars[n].kindred & KIN_PURPLE) && !(world.chars[cn].flags & (CF_GOD | CF_IMP | CF_USURP))) {
            showarea = 0;
        }

        Character(cn).log(font, "%.5s %-10.10s%c%c%c %.23s\n", who_rank_name[Character(n).rank()], world.chars[n].name,
                          IS_PURPLE(n) ? '*' : ' ', (world.chars[n].flags & CF_POH) ? '+' : ' ',
                          (world.chars[n].flags & CF_POH_LEADER) ? '+' : ' ', !showarea ? "--------" : get_area(n, 0));
    }
    if ((gc = world.chars[cn].data[CHD_COMPANION]) && IS_SANECHAR(gc)) {
        Character(cn).log(3, "%4d: %-10.10s@ %-8.8s %.20s\n", gc, world.chars[gc].name,
                          int2str(world.chars[gc].points_tot), get_area(gc, 0));
    }
    Character(cn).log(1, "-----------------------------------------------\n");
    Character(cn).log(1, "%3d player%s online.\n", players, (players > 1) ? "s" : "");
}

void god_top(int cn)
{
    Character(cn).log(1, "Only partially implemented.\n");

    Character(cn).log(1, "Today is the %d%s%s%s%s day of the Year %d. It is %d:%02d Astonian Standard Time.\n",
                      world.globals->mdday, world.globals->mdday == 1 ? "st" : "",
                      world.globals->mdday == 2 ? "nd" : "", world.globals->mdday == 3 ? "rd" : "",
                      world.globals->mdday > 3 ? "th" : "", world.globals->mdyear, world.globals->mdtime / 3600,
                      (world.globals->mdtime / 60) % 60);

    if ((world.globals->mdday % 28) + 1 == 1) {
        Character(cn).log(1, "New Moon tonight!\n");
    } else if ((world.globals->mdday % 28) + 1 < 14) {
        Character(cn).log(1, "The Moon is growing.\n");
    } else if ((world.globals->mdday % 28) + 1 == 15) {
        Character(cn).log(1, "Full Moon tonight!\n");
    } else {
        Character(cn).log(1, "The moon is dwindling.\n");
    }
}

void god_create(int cn, int x)
{
    int in;

    if (x == 0) {
        Character(cn).log(0, "No such item.\n");
        return;
    } else if (!IS_SANEITEM(x)) {
        Character(cn).log(0, "Bad item number: %d.\n", x);
        return;
    }
    if (!(world.item_templates[x].flags & IF_TAKE)) {
        Character(cn).log(0, "item is not take-able.\n");
        return;
    }
    in = god_create_item(x);
    if (in == 0) {
        Character(cn).log(0, "god_create_item() failed.\n");
        return;
    }
    if (!god_give_char(in, cn)) {
        Character(cn).log(0, "Your inventory is full!\n");
        return;
    }
    Character(cn).log(1, "created one %s.\n", world.items[in].name);
    chlog(cn, "IMP: created one %s.", world.items[in].name);
    return;
}

int find_next_char(int startcn, char *spec1, char *spec2)
{
    int n;
    int rank;

    if (isdigit(*spec2)) {
        rank = atoi(spec2);
    } else {
        rank = -1;
    }
    for (n = startcn + 1; n < MAXCHARS; n++) {
        if (!IS_USEDCHAR(n)) {
            continue;
        }
        if (!strstr(world.chars[n].name, spec1)) {
            continue;
        }
        if (rank == -1) {
            if (strstr(world.chars[n].name, spec2)) {
                return n;
            }
        } else {
            if (Character(n).rank() == rank) {
                return n;
            }
        }
    }
    return 0;
}

int invis(int looker, int target)
{
    if (!(world.chars[target].flags & CF_INVISIBLE)) {
        return 0;
    }
    if (Character(looker).invis_level() >= Character(target).invis_level()) {
        return 0;
    }

    return 1;
}

void god_summon(int cn, char *spec1, char *spec2, char *spec3)
{
    int co;
    int x, y, xo, yo;
    int which = 1, count = 0;

    if (!*spec1) // no arguments
    {
        Character(cn).log(0, "summon whom?\n");
        return;
    }
    if (!*spec2) // only one arg
    {
        co = dbatoi(spec1);
        if (!IS_SANEUSEDCHAR(co) || invis(cn, co)) // bad character number
        {
            Character(cn).log(0, "No such character.\n");
            return;
        }
        if (world.chars[co].flags & CF_BODY) // dead character
        {
            Character(cn).log(0, "Character recently deceased; try %d.\n", world.chars[co].data[CHD_CORPSEOWNER]);
            return;
        }
        if (co == cn) // self
        {
            Character(cn).log(0, "You can't summon yourself!\n");
            return;
        }
    } else // at least 2 args
    {
        co = 0;
        if (isdigit(*spec2)) {
            if (atoi(spec2) < 0 || atoi(spec2) >= RANKS) {
                Character(cn).log(0, "No such rank: %s\n", spec2);
                return;
            }
        } else {
            titlecase_str(spec2);
        }
        titlecase_str(spec1);
        if (*spec3) // 3 args
        {
            which = max(atoi(spec3), 1);
        }
        while (count < which) {
            co = find_next_char(co, spec1, spec2);
            if (co == 0) {
                break;
            }
            if (co == cn) {
                continue; // ignore self
            }
            if (world.chars[co].flags & CF_BODY) {
                continue; // ignore bodies
            }
            if (IS_PLAYER(co) && !IS_ACTIVECHAR(co)) {
                continue; // ignore sleeping players
            }
            if (invis(cn, co)) {
                continue; // ignore whom we cant see
            }
            count++;
        }
        if (co == 0) {
            if (!isdigit(*spec2)) {
                if (count == 0) {
                    Character(cn).log(0, "Couldn't find a %s %s.\n", spec1, spec2);
                } else {
                    Character(cn).log(0, "Only found %d %s %s.\n", count, spec1, spec2);
                }
            } else {
                if (count == 0) {
                    Character(cn).log(0, "Couldn't find a %s %s.\n", spec1, rank_name[atoi(spec2)]);
                } else {
                    Character(cn).log(0, "Only found %d %s %s.\n", count, spec1, rank_name[atoi(spec2)]);
                }
            }
            return;
        }
    }

    x = world.chars[cn].x;
    y = world.chars[cn].y;
    /* try to transfer char to in front of summoner */
    switch (world.chars[cn].dir) {
    case DX_RIGHT:
        x++;
        break;
    case DX_RIGHTUP:
        x++;
        y--;
        break;
    case DX_UP:
        y--;
        break;
    case DX_LEFTUP:
        x--;
        y--;
        break;
    case DX_LEFT:
        x--;
        break;
    case DX_LEFTDOWN:
        x--;
        y++;
        break;
    case DX_DOWN:
        y++;
        break;
    case DX_RIGHTDOWN:
        y++;
        x++;
        break;
    }

    xo = world.chars[co].x;
    yo = world.chars[co].y;

    if (!god_transfer_char(co, x, y)) {
        Character(cn).log(0, "god_transfer_char() failed.\n");

        fx_add_effect(FX_TELEPORTMIST, 0, xo, yo, 0);
        fx_add_effect(FX_TELEPORTMIST, 0, world.chars[co].x, world.chars[co].y, 0);

        return;
    }
    Character(cn).log(1, "%s was summoned.\n", world.chars[co].name);
    chlog(cn, "IMP: summoned %s.", world.chars[co].name);
    return;
}

/*   creates a mirror-enemy in front of the target (*spec1) with the skills of target
     with a skillbonus of (*spec2) , no equipment, same spells active              */

void god_mirror(int cn, char *spec1, char *spec2)
{
    int cc, co, i, bonus = 0;

    co = dbatoi(spec1);
    if (!*spec1) // no arguments
    {
        Character(cn).log(0, "create mirror-enemy of whom?\n");
        return;
    }
    if (!*spec2) // only one arg
    {
        bonus = 0;
        if (!IS_SANEUSEDCHAR(co)) // bad character number
        {
            Character(cn).log(0, "No such character.\n");
            return;
        }
        if (world.chars[co].flags & CF_BODY) // dead character
        {
            Character(cn).log(0, "Character recently deceased. \n");
            return;
        }
        if (!IS_PLAYER(co)) // only mirror players (should we allow usurps?)
        {
            Character(cn).log(0, "%s is not a player, and you can't mirror monsters!\n", world.chars[co].name);
            return;
        }
        if (co == cn) // self
        {
            Character(cn).log(0, "You want an enemy? Here it is...!\n");
        }
    } else if (isdigit(*spec2)) {
        bonus = atoi(spec2);
    };
    ; // 2 arguments

    //	cc=pop_create_char(968,0);
    if (!(cc = god_create_char(968, 0))) {
        Character(cn).log(0, "god_create_char() failed.\n");
        return;
    }

    strcpy(world.chars[cc].name, world.chars[co].name);
    world.chars[cc].sprite = world.chars[co].sprite;
    for (i = 0; i < 5; i++) {
        world.chars[cc].attrib[i][0] = world.chars[co].attrib[i][0];
    }
    world.chars[cc].hp[0] = world.chars[co].hp[0];
    world.chars[cc].end[0] = world.chars[co].end[0];
    world.chars[cc].mana[0] = world.chars[co].mana[0];
    for (i = 1; i < 35; i++) {
        world.chars[cc].skill[i][0] = world.chars[co].skill[i][0];
    }

    if (world.chars[co].kindred & (KIN_TEMPLAR | KIN_ARCHTEMPLAR | KIN_SEYAN_DU)) // TH -> hand2hand (str,str,agi)
    {
        world.chars[co].skill[SK_HAND][0] =
                world.chars[co].skill[SK_TWOHAND][0] + bonus +
                (world.chars[co].attrib[AT_STREN][0] - world.chars[co].attrib[AT_BRAVE][0]) / 5;
    } else if (world.chars[co].kindred & (KIN_HARAKIM | KIN_ARCHHARAKIM)) // Dag-> hand2hand (wil,agi,int)
    {
        world.chars[co].skill[SK_HAND][0] =
                world.chars[co].skill[SK_DAGGER][0] + bonus +
                (world.chars[co].attrib[AT_INT][0] - world.chars[co].attrib[AT_STREN][0]) / 5;
    } else if (world.chars[co].kindred & (KIN_MERCENARY | KIN_SORCERER | KIN_WARRIOR)) // Swo-> hand2hand (wil,agi,str)
    {
        world.chars[co].skill[SK_HAND][0] = world.chars[co].skill[SK_SWORD][0] + bonus;
    }

    world.chars[co].weapon = world.chars[cn].weapon;
    world.chars[co].armor = world.chars[cn].armor;
    Character(cc).update();

    god_drop_char_fuzzy(cc, world.chars[cn].x,
                        world.chars[cn].y); // to be replaced later by: _fuzzy(cc,world.chars[co].x,world.chars[co].y);
    //        if (!god_transfer_char(cc, world.chars[cn].x, world.chars[cn].y))  {
    //                do_char_log(cn,0,"god_transfer_char() failed.\n");
    //                return;
    //        }

    npc_add_enemy(cc, co, 1);
    Character(cn).log(0, "Mirror of %s active (bonus: %s) \n", spec1, spec2);
    chlog(cn, "IMP: created mirror against %s.", world.chars[co].name);
    return;
}

int god_thrall(int cn, char *spec1, char *spec2)
{
    int co, ct, x, y, n, in;

    if (!*spec1) // no arguments
    {
        Character(cn).log(0, "enthrall whom?\n");
        return 0;
    }
    if (!*spec2) // only one arg
    {
        co = dbatoi(spec1);
        if (!IS_SANEUSEDCHAR(co)) // bad character number
        {
            Character(cn).log(0, "No such character.\n");
            return 0;
        }
        if (world.chars[co].flags & CF_BODY) // dead character
        {
            Character(cn).log(0, "Character recently deceased; try %d.\n", world.chars[co].data[CHD_CORPSEOWNER]);
            return 0;
        }
        if (co == cn) // self
        {
            Character(cn).log(0, "You can't enthrall yourself!\n");
            return 0;
        }
    } else // at least 2 args
    {
        co = 0;
        if (isdigit(*spec2)) {
            if (atoi(spec2) < 0 || atoi(spec2) >= RANKS) {
                Character(cn).log(0, "No such rank: %s\n", spec2);
                return 0;
            }
        } else {
            titlecase_str(spec2);
        }
        titlecase_str(spec1);
        while (1) {
            co = find_next_char(co, spec1, spec2);
            if (co == 0) {
                break;
            }
            if (co == cn) {
                continue; // ignore self
            }
            if (world.chars[co].flags & CF_BODY) {
                continue; // ignore bodies
            }
            break;
        }
        if (co == 0) {
            if (!isdigit(*spec2)) {
                Character(cn).log(0, "Couldn't find a %s %s.\n", spec1, spec2);
            } else {
                Character(cn).log(0, "Couldn't find a %s %s.\n", spec1, rank_name[atoi(spec2)]);
            }
            return 0;
        }
    }

    if (IS_PLAYER(co)) {
        Character(cn).log(0, "%s is a player, and you can't enthrall players!\n", world.chars[co].name);
        return 0;
    }

    if (IS_COMPANION(co)) {
        Character(cn).log(0, "%s is a companion/thrall, and you can't enthrall them!\n", world.chars[co].name);
        return 0;
    }

    x = world.chars[cn].x;
    y = world.chars[cn].y;
    /* try to transfer char to in front of summoner */
    switch (world.chars[cn].dir) {
    case DX_RIGHT:
        x++;
        break;
    case DX_RIGHTUP:
        x++;
        y--;
        break;
    case DX_UP:
        y--;
        break;
    case DX_LEFTUP:
        x--;
        y--;
        break;
    case DX_LEFT:
        x--;
        break;
    case DX_LEFTDOWN:
        x--;
        y++;
        break;
    case DX_DOWN:
        y++;
        break;
    case DX_RIGHTDOWN:
        y++;
        x++;
        break;
    }

    if (!(ct = god_create_char(world.chars[co].temp, 1))) {
        Character(cn).log(0, "god_create_char() failed.\n");
        return 0;
    }

    strcpy(world.chars[ct].name, world.chars[co].name);
    strcpy(world.chars[ct].reference, world.chars[co].reference);
    strcpy(world.chars[ct].description, world.chars[co].description);

    /* tricky: make thrall act like a ghost companion */
    world.chars[ct].temp = CT_COMPANION;
    world.chars[ct].data[NPD_DIEAT] = world.globals->ticker + 7 * 24 * 3600 * TICKS; // die in one week if not otherwise
    world.chars[ct].data[CHD_GROUP] = 65536 + cn;                                    // set group
    world.chars[ct].data[NPD_HELPGROUP] = 65536 + cn; // protect all other members of this group

    /* make thrall harmless */
    world.chars[ct].data[NPD_FIGHTMODE] = 0;      // do not interfere in fights
    world.chars[ct].data[NPD_FRUST] = 0;          // no walking around
    world.chars[ct].data[NPD_ATTACKGROUP1ST] = 0; // don't attack anyone
    world.chars[ct].data[CHD_ENEMY1ST] = 0;       // no enemies
    world.chars[ct].data[CHD_MASTER] = cn;        // obey and protect enthraller

    world.chars[ct].flags |= CF_SHUTUP | CF_THRALL;

    for (n = 0; n < 20; n++) {
        if ((in = world.chars[ct].worn[n]) && (world.items[in].flags & IF_LABYDESTROY)) {
            world.items[in].used = 0;
            world.chars[ct].worn[n] = 0;
        }
    }

    for (n = 0; n < 40; n++) {
        if ((in = world.chars[ct].item[n]) && (world.items[in].flags & IF_LABYDESTROY)) {
            world.items[in].used = 0;
            world.chars[ct].item[n] = 0;
        }
    }

    if ((in = world.chars[ct].citem) && (world.items[in].flags & IF_LABYDESTROY)) {
        world.items[in].used = 0;
        world.chars[ct].citem = 0;
    }

    if (!god_drop_char_fuzzy(ct, x, y)) {
        Character(cn).log(0, "god_drop_char_fuzzy() called from god_thrall() failed.\n");
        god_destroy_items(ct);
        world.chars[ct].used = USE_EMPTY;
        return 0;
    }
    Character(cn).log(1, "%s was enthralled.\n", world.chars[co].name);
    chlog(cn, "IMP: enthralled %s.", world.chars[co].name);
    return ct;
}

void god_tavern(int cn)
{
    // DB: tavern does nothing to NPCs... But better be safe than sorry ;-)
    if (IS_USURP(cn)) {
        Character(cn).log(0, "Not with NPCs!\n");
        return;
    }
    if (IS_BUILDING(cn)) {
        god_build(cn, 0);
    }
    world.chars[cn].tavern_x = world.chars[cn].x;
    world.chars[cn].tavern_y = world.chars[cn].y;
    chlog(cn, "Entered tavern");
    plr_logout(cn, world.chars[cn].player, LO_TAVERN);
}

int god_build_start(int cn)
{
    int co, n, in;

    if ((co = world.chars[cn].data[CHD_COMPANION])) {
        Character(cn).log(0, "Get rid of %s first.\n", world.chars[co].name);
        return 0;
    }
    /* Create char to hold inventory */
    co = god_create_char(1, 0);
    if (!co) {
        Character(cn).log(0, "Could not create item holder for you.\n");
        return 0;
    }
    world.chars[cn].data[CHD_COMPANION] = co;

    /* Transfer inventory */
    for (n = 0; n < 40; n++) {
        in = world.chars[cn].item[n];
        if (in) {
            world.chars[co].item[n] = in;
            world.chars[cn].item[n] = 0;
            world.items[in].carried = co;
        }
    }
    world.chars[co].citem = world.chars[cn].citem;
    world.chars[cn].citem = 0;

    {
        // was sprintf, which ran past name[40] into reference for names over
        // 30 chars; the same for shorter names, cut to 30 chars otherwise
        char owner[sizeof(world.chars[cn].name) + 1];

        snprintf(owner, sizeof(owner), "%.*s", (int)sizeof(world.chars[cn].name), world.chars[cn].name);
        snprintf(world.chars[co].name, sizeof(world.chars[co].name), "%.30s's holder", owner);
    }
    god_drop_char(co, 10, 10);

    /* Set build mode flag */
    world.chars[cn].flags |= CF_BUILDMODE;
    Character(cn).update();

    return 1;
}

void god_build_stop(int cn)
{
    int co, n, in;

    /* Empty builder's inventory */
    for (n = 0; n < 40; n++) {
        world.chars[cn].item[n] = 0;
    }
    world.chars[cn].citem = 0;

    /* Reset build mode */
    world.chars[cn].flags &= ~(CF_BUILDMODE);
    world.chars[cn].misc_action = DR_IDLE;
    Character(cn).log(3, "Now out of build mode.\n");

    /* Retrieve inventory from item holder */
    co = world.chars[cn].data[CHD_COMPANION];
    if (!co) {
        Character(cn).log(0, "Could not find your item holder!\n");
        return;
    }

    /* Transfer inventory */
    for (n = 0; n < 40; n++) {
        in = world.chars[co].item[n];
        if (in) {
            world.chars[cn].item[n] = in;
            world.chars[co].item[n] = 0;
            world.items[in].carried = cn;
        }
    }
    world.chars[cn].citem = world.chars[co].citem;
    world.chars[co].citem = 0;

    /* Destroy item holder */
    game().map.remove(Character(co));
    world.chars[co].used = USE_EMPTY;
    world.chars[cn].data[CHD_COMPANION] = 0;

    Character(cn).update();
}

void god_build_equip(int cn, int x)
{
    int n, m;

    m = 0;
    switch (x) {
    case 0:
        world.chars[cn].item[m++] = 0x40000000 | MF_MOVEBLOCK;
        world.chars[cn].item[m++] = 0x40000000 | MF_SIGHTBLOCK;
        world.chars[cn].item[m++] = 0x40000000 | MF_INDOORS;
        world.chars[cn].item[m++] = 0x40000000 | MF_ARENA;
        world.chars[cn].item[m++] = 0x40000000 | MF_NOMONST;
        world.chars[cn].item[m++] = 0x40000000 | MF_BANK;
        world.chars[cn].item[m++] = 0x40000000 | MF_TAVERN;
        world.chars[cn].item[m++] = 0x40000000 | MF_NOMAGIC;
        world.chars[cn].item[m++] = 0x40000000 | MF_DEATHTRAP;
        world.chars[cn].item[m++] = 0x40000000 | MF_UWATER;
        world.chars[cn].item[m++] = 0x40000000 | MF_NOLAG;
        world.chars[cn].item[m++] = 0x40000000 | MF_NOFIGHT;
        world.chars[cn].item[m++] = 0x40000000 | MF_NOEXPIRE;

        world.chars[cn].item[m++] = 0x20000000 | SPR_TUNDRA_GROUND;
        world.chars[cn].item[m++] = 0x20000000 | SPR_DESERT_GROUND;
        world.chars[cn].item[m++] = 0x20000000 | SPR_GROUND1;
        world.chars[cn].item[m++] = 0x20000000 | SPR_WOOD_GROUND;
        world.chars[cn].item[m++] = 0x20000000 | SPR_TAVERN_GROUND;
        world.chars[cn].item[m++] = 0x20000000 | SPR_STONE_GROUND1;
        world.chars[cn].item[m++] = 0x20000000 | SPR_STONE_GROUND2;
        world.chars[cn].item[m++] = 0x20000000 | 1100;
        world.chars[cn].item[m++] = 0x20000000 | 1099;
        world.chars[cn].item[m++] = 0x20000000 | 1109;
        world.chars[cn].item[m++] = 0x20000000 | 1118;
        world.chars[cn].item[m++] = 0x20000000 | 1141;
        world.chars[cn].item[m++] = 0x20000000 | 1158;
        world.chars[cn].item[m++] = 0x20000000 | 1145;
        world.chars[cn].item[m++] = 0x20000000 | 1014;
        world.chars[cn].item[m++] = 0x20000000 | 1003;
        world.chars[cn].item[m++] = 0x20000000 | 1005;
        world.chars[cn].item[m++] = 0x20000000 | 1006;
        world.chars[cn].item[m++] = 0x20000000 | 1007;
        world.chars[cn].item[m++] = 0x20000000 | 402;
        world.chars[cn].item[m++] = 0x20000000 | 500;
        world.chars[cn].item[m++] = 0x20000000 | 558;
        world.chars[cn].item[m++] = 0x20000000 | 596;
        break;
    case 1:
        world.chars[cn].item[m++] = 0x20000000 | 520;
        world.chars[cn].item[m++] = 0x20000000 | 521;
        world.chars[cn].item[m++] = 0x20000000 | 522;
        world.chars[cn].item[m++] = 0x20000000 | 523;
        world.chars[cn].item[m++] = 0x20000000 | 524;
        world.chars[cn].item[m++] = 0x20000000 | 525;
        world.chars[cn].item[m++] = 0x20000000 | 526;
        world.chars[cn].item[m++] = 0x20000000 | 527;
        world.chars[cn].item[m++] = 0x20000000 | 528;
        world.chars[cn].item[m++] = 0x20000000 | 529;
        world.chars[cn].item[m++] = 0x20000000 | 530;
        world.chars[cn].item[m++] = 0x20000000 | 531;
        world.chars[cn].item[m++] = 0x20000000 | 532;
        world.chars[cn].item[m++] = 0x20000000 | 533;
        world.chars[cn].item[m++] = 0x20000000 | 534;
        world.chars[cn].item[m++] = 0x20000000 | 535;
        world.chars[cn].item[m++] = 0x20000000 | 536;
        world.chars[cn].item[m++] = 0x20000000 | 537;
        world.chars[cn].item[m++] = 0x20000000 | 538;
        world.chars[cn].item[m++] = 0x20000000 | 539;
        world.chars[cn].item[m++] = 0x20000000 | 540;
        world.chars[cn].item[m++] = 0x20000000 | 541;
        break;
    case 2:
        world.chars[cn].item[m++] = 0x20000000 | 542;
        world.chars[cn].item[m++] = 0x20000000 | 543;
        world.chars[cn].item[m++] = 0x20000000 | 544;
        world.chars[cn].item[m++] = 0x20000000 | 545;
        world.chars[cn].item[m++] = 0x20000000 | 546;
        world.chars[cn].item[m++] = 0x20000000 | 547;
        world.chars[cn].item[m++] = 0x20000000 | 548;
        world.chars[cn].item[m++] = 0x20000000 | 549;
        world.chars[cn].item[m++] = 0x20000000 | 550;
        world.chars[cn].item[m++] = 0x20000000 | 551;
        world.chars[cn].item[m++] = 0x20000000 | 552;
        world.chars[cn].item[m++] = 0x20000000 | 553;
        world.chars[cn].item[m++] = 0x20000000 | 554;
        break;
    case 3:
        world.chars[cn].item[m++] = 0x20000000 | 130;
        world.chars[cn].item[m++] = 0x20000000 | 131;
        world.chars[cn].item[m++] = 0x20000000 | 132;
        world.chars[cn].item[m++] = 0x20000000 | 133;
        world.chars[cn].item[m++] = 0x20000000 | 134;
        world.chars[cn].item[m++] = 0x20000000 | 135;
        world.chars[cn].item[m++] = 0x20000000 | 136;
        world.chars[cn].item[m++] = 0x20000000 | 137;
        world.chars[cn].item[m++] = 0x20000000 | 138;
        world.chars[cn].item[m++] = 0x20000000 | 139;
        world.chars[cn].item[m++] = 0x20000000 | 140;
        world.chars[cn].item[m++] = 0x20000000 | 141;
        world.chars[cn].item[m++] = 0x20000000 | 142;
        world.chars[cn].item[m++] = 0x20000000 | 143;
        world.chars[cn].item[m++] = 0x20000000 | 144;
        world.chars[cn].item[m++] = 0x20000000 | 145;
        break;
    case 4:
        world.chars[cn].item[m++] = 0x20000000 | 170;
        world.chars[cn].item[m++] = 0x20000000 | 171;
        world.chars[cn].item[m++] = 0x20000000 | 172;
        world.chars[cn].item[m++] = 0x20000000 | 173;
        world.chars[cn].item[m++] = 0x20000000 | 174;
        world.chars[cn].item[m++] = 0x20000000 | 175;
        break;
    case 331:
        world.chars[cn].item[m++] = 0x40000000 | MF_INDOORS;
        world.chars[cn].item[m++] = 0x20000000 | 116;
        world.chars[cn].item[m++] = 0x20000000 | 117;
        world.chars[cn].item[m++] = 0x20000000 | 118;

        world.chars[cn].item[m++] = 0x20000000 | 704;
        /*world.chars[cn].item[m++]=0x20000000|705;
		   world.chars[cn].item[m++]=0x20000000|706;
		   world.chars[cn].item[m++]=0x20000000|707;
		   world.chars[cn].item[m++]=0x20000000|708;
		   world.chars[cn].item[m++]=0x20000000|709;
		   world.chars[cn].item[m++]=0x20000000|710;
		   world.chars[cn].item[m++]=0x20000000|711;
		   world.chars[cn].item[m++]=0x20000000|712;
		   world.chars[cn].item[m++]=0x20000000|713;
		   world.chars[cn].item[m++]=0x20000000|714;
		   world.chars[cn].item[m++]=0x20000000|715;
		   world.chars[cn].item[m++]=0x20000000|716;
		   world.chars[cn].item[m++]=0x20000000|717;
		   world.chars[cn].item[m++]=0x20000000|718;
		   world.chars[cn].item[m++]=0x20000000|719;
		   world.chars[cn].item[m++]=0x20000000|720;
		   world.chars[cn].item[m++]=0x20000000|721;
		   world.chars[cn].item[m++]=0x20000000|722;
		   world.chars[cn].item[m++]=0x20000000|723;
		   world.chars[cn].item[m++]=0x20000000|724;
		   world.chars[cn].item[m++]=0x20000000|725;
		   world.chars[cn].item[m++]=0x20000000|726;
		   world.chars[cn].item[m++]=0x20000000|727;
		   world.chars[cn].item[m++]=0x20000000|728;*/
        break;
    case 700: // black stronghold
        world.chars[cn].item[m++] = 0x40000000 | MF_INDOORS;
        world.chars[cn].item[m++] = 0x20000000 | 950;
        world.chars[cn].item[m++] = 0x20000000 | 959;
        world.chars[cn].item[m++] = 0x20000000 | 16652;
        world.chars[cn].item[m++] = 0x20000000 | 16653;
        world.chars[cn].item[m++] = 0x20000000 | 16654;
        world.chars[cn].item[m++] = 0x20000000 | 16655;
        break;
    case 701:
        for (n = 0; n < 40; n++) {
            world.chars[cn].item[m++] = 0x20000000 | (n + 16430);
        }
        break;
    case 702:
        for (n = 40; n < 78; n++) {
            world.chars[cn].item[m++] = 0x20000000 | (n + 16430);
        }
        break;
    case 703:
        for (n = 16584; n < 16599; n++) {
            world.chars[cn].item[m++] = 0x20000000 | n;
        }
        break;
    case 704:
        for (n = 985; n < 989; n++) {
            world.chars[cn].item[m++] = 0x20000000 | n;
        }
        break;
    case 705:
        world.chars[cn].item[m++] = 0x20000000 | 1118;
        world.chars[cn].item[m++] = 0x20000000 | 989;
        for (n = 16634; n < 16642; n++) {
            world.chars[cn].item[m++] = 0x20000000 | n;
        }
        break;
    case 819:
        world.chars[cn].item[m++] = 0x40000000 | MF_INDOORS;
        world.chars[cn].item[m++] = 0x20000000 | 16728;
        break;
    case 900:                                           // graveyard quest
        world.chars[cn].item[m++] = 0x20000000 | 16933; // lost souls tile
        world.chars[cn].item[m++] = 0x20000000 | 16934; // grave
        world.chars[cn].item[m++] = 0x20000000 | 16937; // grave, other dir
        break;
    case 1000:
        world.chars[cn].item[m++] = 0x40000000 | MF_INDOORS;
        world.chars[cn].item[m++] = 0x20000000 | 1014;
        world.chars[cn].item[m++] = 0x20000000 | 704;
        //world.chars[cn].item[m++]=150;
        //world.chars[cn].item[m++]=171;
        //world.chars[cn].item[m++]=152;
        //world.chars[cn].item[m++]=153;
        //world.chars[cn].item[m++]=154;
        //world.chars[cn].item[m++]=155;
        //world.chars[cn].item[m++]=156;
        //world.chars[cn].item[m++]=157;
        //world.chars[cn].item[m++]=520;
        //world.chars[cn].item[m++]=521;
        //world.chars[cn].item[m++]=504;
        //world.chars[cn].item[m++]=505;
        //world.chars[cn].item[m++]=506;
        //world.chars[cn].item[m++]=507;
        world.chars[cn].item[m++] = 508;
        world.chars[cn].item[m++] = 509;
        world.chars[cn].item[m++] = 510;
        world.chars[cn].item[m++] = 511;
        world.chars[cn].item[m++] = 512;
        world.chars[cn].item[m++] = 513;
        world.chars[cn].item[m++] = 514;
        world.chars[cn].item[m++] = 515;
        world.chars[cn].item[m++] = 516;
        world.chars[cn].item[m++] = 517;
        world.chars[cn].item[m++] = 518;
        world.chars[cn].item[m++] = 519;
        world.chars[cn].item[m++] = 522;
        break;
    case 1001:
        world.chars[cn].item[m++] = 0x40000000 | MF_INDOORS;
        world.chars[cn].item[m++] = 0x20000000 | 1118;
        world.chars[cn].item[m++] = 16;
        world.chars[cn].item[m++] = 17;
        world.chars[cn].item[m++] = 45;
        world.chars[cn].item[m++] = 47;
        world.chars[cn].item[m++] = 19;
        world.chars[cn].item[m++] = 20;
        world.chars[cn].item[m++] = 48;
        world.chars[cn].item[m++] = 49;
        world.chars[cn].item[m++] = 606;
        world.chars[cn].item[m++] = 607;
        world.chars[cn].item[m++] = 608;
        world.chars[cn].item[m++] = 609;
        world.chars[cn].item[m++] = 611;
        break;
    case 1002: // ice penta
        world.chars[cn].item[m++] = 0x40000000 | MF_INDOORS;
        world.chars[cn].item[m++] = 0x20000000 | 16670;
        world.chars[cn].item[m++] = 800;
        world.chars[cn].item[m++] = 801;
        world.chars[cn].item[m++] = 802;
        world.chars[cn].item[m++] = 803;
        world.chars[cn].item[m++] = 804;
        world.chars[cn].item[m++] = 805;
        world.chars[cn].item[m++] = 806;
        world.chars[cn].item[m++] = 807;
        world.chars[cn].item[m++] = 808;
        world.chars[cn].item[m++] = 809;
        world.chars[cn].item[m++] = 810;
        world.chars[cn].item[m++] = 811;
        world.chars[cn].item[m++] = 812;
        break;
    case 1003:
        world.chars[cn].item[m++] = 0x20000000 | 16980;
        break;
    case 1140:
        world.chars[cn].item[m++] = 0x20000000 | 17064;
        world.chars[cn].item[m++] = 0x20000000 | 17065;
        world.chars[cn].item[m++] = 0x20000000 | 17066;
        world.chars[cn].item[m++] = 0x20000000 | 17067;
        break;
    }

    if (x < 1) {
        x = 1;
    }

    /* fill inventory with other stuff upward from last item */
    for (n = x; n < MAXTITEM && m < 40; n++) {
        if (world.item_templates[n].used == USE_EMPTY) {
            continue;
        }
        if (world.item_templates[n].flags & IF_TAKE) {
            continue;
        }
        if (world.item_templates[n].driver == IDR_MINEWALL && world.item_templates[n].data[IDD_MINE_REBUILD] == 0) {
            continue;
        }
        if (world.item_templates[n].driver == IDR_STONEPILE) {
            continue;
        }
        world.chars[cn].item[m] = n;
        m++;
    }

    chlog(cn, "Now in build mode %d", x);
    Character(cn).log(3, "Build mode %d\n", x);
}

void god_build(int cn, int x)
{
    if (!IS_BUILDING(cn)) {
        // build from non-build mode: start
        if (god_build_start(cn)) {
            god_build_equip(cn, x);
        }
    } else if (!x) {
        // build 0 from build mode: stop
        god_build_stop(cn);
    } else {
        // switch to mode x
        god_build_equip(cn, x);
    }
}

void god_raise_char(int cn, int co, int v)
{
    if (co == 0) {
        Character(cn).log(0, "No such character.\n");
        return;
    } else if (!IS_SANECHAR(co)) {
        Character(cn).log(0, "Bad character number: %d\n", co);
        return;
    } else if (v < 0) {
        Character(cn).log(0, "Raising by a negative amount??\n");
        return;
    }
    world.chars[co].points += v;
    world.chars[co].points_tot += v;

    Character(cn).log(1, "Raised %s by %d.\n", world.chars[co].name, v);
    chlog(cn, "IMP: Raised %s by %d.", world.chars[co].name, v);
    Character(co).log(0, "You have been rewarded by the gods. You received %d experience points.\n", v);

    Character(co).check_new_level();
}

void god_lower_char(int cn, int co, int v)
{
    if (co == 0) {
        Character(cn).log(0, "No such character.\n");
        return;
    } else if (!IS_SANECHAR(co)) {
        Character(cn).log(0, "Bad character number: %d\n", co);
        return;
    } else if (v < 0) {
        Character(cn).log(0, "Lowering by a negative amount??\n");
    }
    world.chars[co].points_tot -= v;
    world.chars[co].points -= v;

    Character(cn).log(1, "Lowered %s by %d.\n", world.chars[co].name, v);
    chlog(cn, "IMP: Lowered %s by %d.", world.chars[co].name, v);
    Character(co).log(0, "You have been punished by the gods. You lost %d experience points.\n", v);
}

/* CS, 991127: Now takes either <silver> or <gold> <silver> */
void god_gold_char(int cn, int co, int v, char *silver)
{
    if (co == 0) {
        Character(cn).log(0, "No such character.\n");
        return;
    } else if (!IS_SANECHAR(co)) {
        Character(cn).log(0, "Bad character number: %d\n", co);
        return;
    } else if (v < 0) {
        Character(cn).log(0, "Handing out negative gold?\n");
        return;
    } else if (*silver && (atoi(silver) < 0)) {
        Character(cn).log(0, "Handing out negative silver?\n");
        return;
    }
    if (*silver) {
        v = v * 100 + atoi(silver);
    }
    world.chars[co].gold += v;

    Character(cn).log(1, "Added %dG %dS to %s.\n", v / 100, v % 100, world.chars[co].name);
    chlog(cn, "IMP: Added %dG %dS to %s.", v / 100, v % 100, world.chars[co].name);
    Character(co).log(0, "You have been rewarded by the gods. You received %dG %dS.\n", v / 100, v % 100);

    Character(co).update();
}

void god_erase(int cn, int co, int erase_player)
{
    if (co == 0) {
        Character(cn).log(0, "No such character.\n");
        return;
    } else if (!IS_SANECHAR(co)) {
        Character(cn).log(0, "Bad character number: %d\n", co);
        return;
    } else if (!IS_USEDCHAR(co)) {
        Character(cn).log(0, "Character %d is unused anyway.\n", co);
        return;
    }

    if ((world.chars[co].flags & (CF_PLAYER | CF_USURP)) && !erase_player) {
        Character(cn).log(0, "%-.20s is a player or QM; use #PERASE if you insist.\n", world.chars[co].name);
        return;
    }
    if (erase_player && !(world.chars[co].flags & (CF_PLAYER | CF_USURP))) {
        Character(cn).log(0, "%-.20s is not a player; use #ERASE for NPCs.\n", world.chars[co].name);
        return;
    }
    if (erase_player) {
        if (world.chars[co].player) {
            plr_logout(co, world.chars[co].player, LO_SHUTDOWN);
        }
        world.chars[co].used = USE_EMPTY;
        chlog(cn, "IMP: Erased player %d (%-.20s).", co, world.chars[co].name);
        Character(cn).log(1, "Player %d (%-.20s) is no more.\n", co, world.chars[co].name);
    } else {
        Character(co).die(Character());
        chlog(cn, "IMP: Erased NPC %d (%-.20s).", co, world.chars[co].name);
        Character(cn).log(1, "NPC %d (%-.20s) is no more.\n", co, world.chars[co].name);
    }
}

void god_kick(int cn, int co)
{
    if (co == 0) {
        Character(cn).log(0, "No such character.\n");
        return;
    } else if (!IS_SANECHAR(co)) {
        Character(cn).log(0, "Bad character number: %d\n", co);
        return;
    } else if (!IS_USEDCHAR(co) || !IS_PLAYER(co)) {
        Character(cn).log(0, "Character %d is not a player!\n", co);
        return;
    }
    plr_logout(co, world.chars[co].player, LO_IDLE);
    Character(cn).log(1, "Kicked %s.\n", world.chars[co].name);
    chlog(cn, "IMP: kicked %s (%d)", world.chars[co].name, co);
    world.chars[co].flags |= CF_KICKED;
}

void god_skill(int cn, int co, int n, int val)
{
    if (n == -1) // bad skill number
    {
        return;
    } else if (co == 0) {
        Character(cn).log(0, "No such character.\n");
        return;
    } else if (!IS_SANECHAR(co)) {
        Character(cn).log(0, "Bad character number: %d\n", co);
        return;
    } else if (!IS_USEDCHAR(co)) {
        Character(cn).log(0, "Character %d is not in the game!\n", co);
        return;
    } else if (!SANESKILL(n)) {
        Character(cn).log(0, "Skill number %d out of range.\n", n);
        return;
    } else if (val < 0 || val > 199) {
        Character(cn).log(0, "Skill amount %d out of range.\n", val);
        return;
    }
    world.chars[co].skill[n][0] = val;
    Character(co).update();

    Character(cn).log(1, "Set %s of %s to %d.\n", skilltab[n].name, world.chars[co].name, val);
    chlog(cn, "IMP: Set %s of %s to %d.", skilltab[n].name, world.chars[co].name, val);
}

void god_donate_item(int in, int place)
{
    static int don_x[] = {497, 560}; // Temple of Skua
    static int don_y[] = {512, 542}; // Temple of the Purple One
    int x, y;

    if (!IS_SANEUSEDITEM(in)) {
        xlog("Attempt to god_donate_item %d", in);
        return;
    }
    if (place < 1 || place > 2) {
        place = RANDOM(2) + 1;
    }

    x = don_x[place - 1];
    y = don_y[place - 1];

    if (!god_drop_item_fuzzy(in, x, y)) {
        world.items[in].used = USE_EMPTY;
    }
}

void god_set_flag(int cn, int co, unsigned long long flag)
{
    const char *ptr = "unknown";

    if (!co || !IS_SANECHAR(co)) {
        Character(cn).log(0, "Character %d does not exist, dude!\n", co);
        return;
    }

    world.chars[co].flags ^= flag;

    switch (flag) {
    case CF_IMMORTAL:
        ptr = "immortal";
        break;
    case CF_GOD:
        ptr = "god";
        break;
    case CF_CREATOR:
        ptr = "creator";
        break;
    case CF_BUILDMODE:
        ptr = "buildmode";
        break;
    case CF_RESPAWN:
        ptr = "respawn";
        break;
    case CF_PLAYER:
        ptr = "player";
        break;
    case CF_CCP:
        ptr = "ccp";
        break;
    case CF_NEWUSER:
        ptr = "newuser";
        break;
    case CF_NOTELL:
        ptr = "notell";
        break;
    case CF_NOSHOUT:
        ptr = "noshout";
        break;
    case CF_MERCHANT:
        ptr = "merchant";
        break;
    case CF_STAFF:
        ptr = "staff";
        break;
    case CF_NOHPREG:
        ptr = "nohpreg";
        break;
    case CF_NOENDREG:
        ptr = "noendreg";
        break;
    case CF_NOMANAREG:
        ptr = "nomanareg";
        break;
    case CF_INVISIBLE:
        ptr = "invisible";
        fx_add_effect(FX_TELEPORTMIST, 0, world.chars[co].x, world.chars[co].y, 0);
        break;
    case CF_INFRARED:
        ptr = "infrared";
        break;
    case CF_BODY:
        ptr = "body";
        break;
    case CF_UNDEAD:
        ptr = "undead";
        break;
    case CF_NOMAGIC:
        ptr = "nomagic";
        break;
    case CF_STONED:
        ptr = "stoned";
        break;
    case CF_USURP:
        ptr = "usurp";
        break;
    case CF_IMP:
        ptr = "imp";
        break;
    case CF_SHUTUP:
        ptr = "shutup";
        break;
    case CF_NODESC:
        ptr = "nodesc";
        break;
    case CF_PROF:
        ptr = "prof";
        break;
    case CF_NOLIST:
        ptr = "nolist";
        break;
    case CF_NOWHO:
        ptr = "nowho";
        break;
    case CF_SAFE:
        ptr = "safe";
        break;
    case CF_POH:
        ptr = "purple of honor";
        break;
    case CF_POH_LEADER:
        ptr = "poh leader";
        break;
    case CF_GOLDEN:
        ptr = "golden list";
        break;
    case CF_BLACK:
        ptr = "black list";
        break;
    case CF_GREATERGOD:
        ptr = "greater god";
        break;
    case CF_GREATERINV:
        ptr = "greater inv";
        if (world.chars[cn].flags & CF_GREATERINV) {
            world.chars[cn].flags |= CF_INVISIBLE;
            ptr = "greater inv & invisible";
        }
        break;

    default:
        ptr = "unknown";
        break;
    }

    chlog(cn, "IMP: set %s (%llX) on %s (%d) to %s", ptr, flag, world.chars[co].name, co,
          (world.chars[co].flags & flag) ? "on" : "off");
    Character(cn).log(3, "Set %s on %s to %s.\n", ptr, world.chars[co].name,
                      (world.chars[co].flags & flag) ? "on" : "off");

    if (flag == CF_STAFF) {
        if (world.chars[co].kindred & KIN_PURPLE) {
            world.chars[co].temple_x = world.chars[co].tavern_x = 558;
            world.chars[co].temple_y = world.chars[co].tavern_y = 542;
        } else if (world.chars[co].flags & CF_STAFF) {
            world.chars[co].temple_x = world.chars[co].tavern_x = 813;
            world.chars[co].temple_y = world.chars[co].tavern_y = 165;
        } else {
            world.chars[co].temple_x = world.chars[co].tavern_x = 512;
            world.chars[co].temple_y = world.chars[co].tavern_y = 512;
        }
    }
}

void god_set_gflag(int cn, int flag)
{
    const char *ptr = "unknown";

    world.globals->flags ^= flag;

    switch (flag) {
    case GF_LOOTING:
        ptr = "looting";
        break;
    case GF_MAYHEM:
        ptr = "mayhem";
        break;
    case GF_CAP:
        ptr = "cap";
        break;
    case GF_SPEEDY:
        ptr = "speedy";
        break;

    default:
        ptr = "unknown";
        break;
    }

    chlog(cn, "IMP: set %s (%X) to %s", ptr, flag, (world.globals->flags & flag) ? "on" : "off");
    Character(cn).log(3, "Set %s to %s.\n", ptr, (world.globals->flags & flag) ? "on" : "off");
}

/* toggle purple (PK) status */
void god_set_purple(int cn, int co)
{
    if (co == 0) {
        Character(cn).log(0, "No such character.\n");
        return;
    } else if (!IS_SANECHAR(co)) {
        Character(cn).log(0, "Bad character number: %d\n", co);
        return;
    }
    world.chars[co].kindred ^= KIN_PURPLE;
    Character(cn).log(1, "%s purple: %s.\n", world.chars[co].name, (IS_PURPLE(co)) ? "on" : "off");
    chlog(cn, "IMP: Set purple status of %s to %s.", world.chars[co].name, (IS_PURPLE(co)) ? "on" : "off");
    /* CS, 000209: Reset last kill time and victim */
    if (!IS_PURPLE(co)) {
        world.chars[co].data[CHD_ATTACKTIME] = 0;
        world.chars[co].data[CHD_ATTACKVICT] = 0;
        world.chars[co].temple_x = 512;
        world.chars[co].temple_y = 512;
    } else {
        world.chars[co].temple_x = 558;
        world.chars[co].temple_y = 542;
    }
}

void god_destroy_items(int cn)
{
    int n, in;

    for (n = 0; n < 40; n++) {
        if ((in = world.chars[cn].item[n]) != 0) {
            world.chars[cn].item[n] = 0;
            if (in > 0 && in < MAXITEM) {
                world.items[in].used = USE_EMPTY;
            }
        }
    }
    for (n = 0; n < 20; n++) {
        if ((in = world.chars[cn].worn[n]) != 0) {
            world.chars[cn].worn[n] = 0;
            if (in > 0 && in < MAXITEM) {
                world.items[in].used = USE_EMPTY;
            }
        }
        if ((in = world.chars[cn].spell[n]) != 0) {
            world.chars[cn].spell[n] = 0;
            if (in > 0 && in < MAXITEM) {
                world.items[in].used = USE_EMPTY;
            }
        }
    }
    if ((in = world.chars[cn].citem) != 0) {
        world.chars[cn].citem = 0;
        if (in > 0 && in < MAXITEM) {
            world.items[in].used = USE_EMPTY;
        }
    }
    if (world.chars[cn].flags & CF_PLAYER) {
        for (n = 0; n < 62; n++) {
            if ((in = world.chars[cn].depot[n]) != 0) {
                world.chars[cn].depot[n] = 0;
                if (in > 0 && in < MAXITEM) {
                    world.items[in].used = USE_EMPTY;
                }
            }
        }
    }
    Character(cn).update();
}

void god_racechange(int co, int temp)
{
    int n;
    struct character old;

    if (!IS_SANEUSEDCHAR(co) || !IS_PLAYER(co)) {
        return;
    }

    god_destroy_items(co);

    old = world.chars[co];

    world.chars[co] = world.char_templates[temp];

    world.chars[co].temp = temp;
    world.chars[co].pass1 = old.pass1;
    world.chars[co].pass2 = old.pass2;
    world.chars[co].gold = old.gold;

    strcpy(world.chars[co].name, old.name);
    strcpy(world.chars[co].reference, old.name);
    strcpy(world.chars[co].description, old.description);

    world.chars[co].dir = old.dir;

    world.chars[co].temple_x = world.chars[co].tavern_x = HOME_MERCENARY_X;
    world.chars[co].temple_y = world.chars[co].tavern_y = HOME_MERCENARY_Y;

    world.chars[co].creation_date = old.creation_date;
    world.chars[co].login_date = old.login_date;
    world.chars[co].flags = old.flags;
    if (old.kindred & KIN_PURPLE) {
        world.chars[co].kindred |= KIN_PURPLE;
        world.chars[co].temple_x = 558;
        world.chars[co].temple_y = 542;
    }
    world.chars[co].total_online_time = old.total_online_time;
    world.chars[co].current_online_time = old.current_online_time;
    world.chars[co].comp_volume = old.comp_volume;
    world.chars[co].raw_volume = old.raw_volume;
    world.chars[co].idle = old.idle;

    world.chars[co].a_end = 1000000;
    world.chars[co].a_hp = 1000000;
    world.chars[co].a_mana = 1000000;

    world.chars[co].x = old.x;
    world.chars[co].y = old.y;
    world.chars[co].tox = old.tox;
    world.chars[co].toy = old.toy;
    world.chars[co].frx = old.frx;
    world.chars[co].fry = old.fry;

    world.chars[co].mode = old.mode;
    world.chars[co].used = USE_ACTIVE;
    world.chars[co].player = old.player;
    world.chars[co].alignment = 0;
    world.chars[co].luck = old.luck;
    world.chars[co].light = old.light;
    world.chars[co].status = old.status;
    world.chars[co].status2 = old.status2;

    for (n = 0; n < 40; n++) {
        world.chars[co].item[n] = 0;
    }

    for (n = 0; n < 20; n++) {
        world.chars[co].worn[n] = 0;
    }

    for (n = 0; n < 20; n++) {
        world.chars[co].spell[n] = 0;
    }

    for (n = 0; n < 100; n++) {
        world.chars[co].data[n] = old.data[n];
    }

    world.chars[co].data[CHD_PENTEXP] = 0;      // pentagram experience
    world.chars[co].data[CHD_GORGE] = 0;        // highest gorge solved
    world.chars[co].data[CHD_SEYANSHRINES] = 0; // seyan'du sword bits
    world.chars[co].data[CHD_ARENAMONSTER] = 0; // arena monster reset
    world.chars[co].data[CHD_RANKBONUS] = 0;    // current rank

    for (n = 0; n < 62; n++) {
        world.chars[co].depot[n] = old.depot[n];
    }

    Character(co).update();
}

/* #save <player>: export the player's login file <export_dir>/<name>.moa
   (export_dir in server.conf, default .save), the file the client loads
   with "Load" - for account recovery */
int god_save(int cn, int co)
{
    int handle;
    char buf[300];
    const char *dir = app().config.get("export_dir", ".save");

    if (co == 0) {
        Character(cn).log(0, "No such character.\n");
        return 0;
    } else if (!IS_SANECHAR(co)) {
        Character(cn).log(0, "Bad character number: %d\n", co);
        return 0;
    } else if (!IS_PLAYER(co)) {
        Character(cn).log(0, "Character %d is not a player.\n", co);
        return 0;
    }

    if (mkdir(dir, 0700) == -1 && errno != EEXIST) {
        Character(cn).log(0, "Could not create the export directory.\n");
        xlog("god_save: mkdir(%s): %s", dir, strerror(errno));
        return 0;
    }
    snprintf(buf, sizeof(buf), "%s/%.40s.moa", dir, world.chars[co].name);
    handle = open(buf, O_WRONLY | O_TRUNC | O_CREAT, 0600);
    if (handle == -1) {
        Character(cn).log(0, "Could not open file.\n");
        perror(buf);
        return 0;
    }
    xwrite(handle, &co, 4);
    xwrite(handle, &world.chars[co].pass1, 4);
    xwrite(handle, &world.chars[co].pass2, 4);
    xwrite(handle, world.chars[co].name, 40);
    xwrite(handle, (char *)&world.chars[co] + offsetof(struct character, temp),
           4); // 2-byte temp + next 2 bytes, as the file always had
    close(handle);
    Character(cn).log(1, "Saved as %s.\n", buf);
    chlog(cn, "IMP: Saved %s as %s.", world.chars[co].name, buf);

    return 1;
}

void god_slap(int cn, int co)
{
    // DB: why else ... else .. else ?
    if (co == 0) {
        Character(cn).log(0, "No such character.\n");
        return;
    } else if (!IS_SANECHAR(co)) {
        Character(cn).log(0, "Bad character number: %d\n", co);
        return;
    } else if (!IS_USEDCHAR(co)) {
        Character(cn).log(0, "Character %d is not active.\n", co);
        return;
    } else if (!IS_ACTIVECHAR(co) || IS_GOD(co)) {
        Character(cn).log(0, "%s is not available to feel your punishment.\n", world.chars[co].name);
        return;
    }

    if (world.chars[co].a_hp > 10000) {
        world.chars[co].a_hp -= 5000;
    }
    if (world.chars[co].a_end > 10000) {
        world.chars[co].a_end -= 5000;
    }
    if (world.chars[co].a_mana > 10000) {
        world.chars[co].a_mana -= 5000;
    }

    if (cn) {
        Character(cn).log(1, "Slapped %s.\n", world.chars[co].reference);
    }
    Character(co).log(0, "A god reaches down and slaps you in the face.\n");
    game().map.area_log(Character(cn), Character(co), world.chars[co].x, world.chars[co].y, 1,
                        "A god reaches down and slaps %s in the face.\n", world.chars[co].reference);
    chlog(cn, "IMP: slapped %s (%d)", world.chars[co].name, co);
}

void god_spritechange(int cn, int co, int sprite)
{
    if (co == 0) {
        Character(cn).log(0, "No such character.\n");
        return;
    } else if (!IS_SANECHAR(co)) {
        Character(cn).log(0, "Bad character number: %d\n", co);
        return;
    } else if (!IS_USEDCHAR(co)) {
        Character(cn).log(0, "Character %d is not active.\n", co);
        return;
    } else if (sprite > 31 || sprite < 0) {
        Character(cn).log(0, "Sprite base out of bounds.\n");
        return;
    } else if (sprite == 14) {
        // set 14's image block (16336-17359) is world graphics (mine walls,
        // doors, furniture), not a character: docs/original-notes/README.md
        Character(cn).log(0, "Sprite base 14 is not a character (world graphics).\n");
        return;
    } else if ((world.chars[co].flags & CF_PLAYER) && !(world.chars[cn].flags & CF_GOD)) {
        Character(cn).log(0, "Sorry, you cannot change a player's sprite.\n");
        return;
    }

    chlog(cn, "IMP: changed sprite of %s (%d) from %d to %d", world.chars[co].name, co,
          (world.chars[co].sprite - 2000) / 1024, sprite);
    Character(cn).log(0, "%s former sprite base was %d.\n", world.chars[co].name,
                      (world.chars[co].sprite - 2000) / 1024);
    world.chars[co].sprite = sprite * 1024 + 2000;
}

void god_luck(int cn, int co, int val)
{
    if (co == 0) {
        Character(cn).log(0, "No such character.\n");
        return;
    } else if (!IS_SANECHAR(co)) {
        Character(cn).log(0, "Bad character number: %d\n", co);
        return;
    } else if (!IS_PLAYER(co)) {
        Character(cn).log(0, "Character %d is not a player.\n", co);
        return;
    }
    world.chars[co].luck = val;

    Character(cn).log(2, "Set %s luck to %d.\n", world.chars[co].name, val);
    chlog(cn, "IMP: Set %s luck to %d.", world.chars[co].name, val);
}

void god_reset_description(int cn, int co)
{
    char old_desc[LENDESC];

    if (co == 0) {
        Character(cn).log(0, "No such character.\n");
        return;
    } else if (!IS_SANECHAR(co)) {
        Character(cn).log(0, "Bad character number: %d\n", co);
        return;
    } else if (!IS_PLAYER(co) && !IS_USURP(co)) {
        Character(cn).log(0, "Character %d is not a player.\n", co);
        return;
    }

    if (world.chars[co].flags & CF_NODESC) // is currently hindered from describing self
    {
        world.chars[co].flags &= ~CF_NODESC;
        Character(cn).log(2, "%s is again able to change his/her description.\n", world.chars[co].name);
        Character(co).log(0, "The gods have restored your ability to describe yourself.\n");
        chlog(cn, "IMP: reset NODESC flag on %s", world.chars[co].name);
    } else {
        strncpy(old_desc, world.chars[co].description, LENDESC);
        sprintf(world.chars[co].description, "%s chose an indecent description and it was removed by the gods.",
                world.chars[co].name);
        world.chars[co].flags |= CF_NODESC;
        Character(cn).log(2, "Reset description of %s (%d).\n", world.chars[co].name, co);
        Character(co).log(0, "A god has removed your inappropriate description.\n");
        chlog(cn, "IMP: reset description of %s (%d)", world.chars[co].name, co);
        chlog(co, "previous description: %-.*s", LENDESC, old_desc);
    }
}

void god_set_name(int cn, int co, char *name)
{
    if (co == 0) {
        Character(cn).log(0, "No such character.\n");
        return;
    } else if (!IS_SANECHAR(co)) {
        Character(cn).log(0, "Bad character number: %d\n", co);
        return;
    } else if (!IS_GOD(cn) && world.chars[co].data[CHD_MASTER] != cn) {
        Character(cn).log(0, "Character %d isn't one of your thralls.\n", co);
        return;
    }

    if (!name || strlen(name) < 3 || strlen(name) > 35) {
        Character(cn).log(0, "Name too short or long.\n");
        return;
    }
    //titlecase_str(name);

    chlog(cn, "IMP: changed name %s (%d) to %s", world.chars[co].name, co, name);

    strcpy(world.chars[co].name, name);
    strcpy(world.chars[co].reference, name);
    Character(cn).log(1, "Done.\n");

    Character(co).update();
}

void god_usurp(int cn, int co)
{
    int nr;

    if (co == 0) {
        Character(cn).log(0, "No such character.\n");
        return;
    } else if (!IS_SANECHAR(co)) {
        Character(cn).log(0, "Bad character number: %d\n", co);
        return;
    } else if (!IS_USEDCHAR(co) || !IS_SANENPC(co)) {
        Character(cn).log(0, "Character %d is not an NPC.\n", co);
        return;
    }

    chlog(cn, "IMP: Usurping %s (%d, t=%d)", world.chars[co].name, co, world.chars[co].temp);

    world.chars[co].flags |= CF_USURP;
    nr = world.chars[cn].player;

    world.chars[co].player = nr;
    player[nr].usnr = co;

    if (world.chars[cn].flags & CF_USURP) {
        world.chars[co].data[CHD_USURP] = world.chars[cn].data[CHD_USURP];
        world.chars[cn].data[CHD_USURP] = 0;
    } else {
        world.chars[co].data[CHD_USURP] = cn;
        world.chars[cn].flags |= CF_CCP;
    }

    if (world.chars[cn].flags & (CF_PLAYER)) {
        world.chars[cn].tavern_x = world.chars[cn].x;
        world.chars[cn].tavern_y = world.chars[cn].y;
        god_transfer_char(cn, 10, 10);
        if (!world.chars[cn].data[CHD_AFK]) {
            do_afk(cn, NULL);
        }
    }
    plr_logout(cn, nr, LO_USURP);

    Character(co).update();
}

void god_exit_usurp(int cn)
{
    int co, nr;

    world.chars[cn].flags &= ~(CF_USURP | CF_STAFF | CF_IMMORTAL | CF_GOD | CF_CREATOR);
    co = world.chars[cn].data[CHD_USURP];
    world.chars[co].flags &= ~CF_CCP;

    nr = world.chars[cn].player;

    world.chars[co].player = nr;
    player[nr].usnr = co;
    god_transfer_char(co, 512, 512); // simulate recall
    do_afk(co, NULL);

    Character(cn).update();
}

void god_grolm(int cn)
{
    int co;

    co = pop_create_char(CT_GROLM, 1);
    if (co) {
        chlog(cn, "IMP: is now playing %s (%d)", world.chars[co].name, co);
        god_usurp(cn, co);
    }
}

void god_grolm_info(int cn)
{
    static const char *states[3] = {"at_home", "moving_out", "moving_in"};
    int co;

    for (co = 1; co < MAXCHARS; co++) {
        if (world.chars[co].temp == CT_GROLMY) {
            break;
        }
    }

    if (co == MAXCHARS || world.chars[co].used != USE_ACTIVE || (world.chars[co].flags & CF_BODY)) {
        Character(cn).log(1, "Grolmy is dead.\n");
        return;
    }

    Character(cn).log(2, "Current state=%s, runs=%d, timer=%2.2fm, id=%d.\n",
                      (world.chars[co].data[SR_STATE] >= 0 || world.chars[co].data[SR_STATE] <= 2)
                              ? states[world.chars[co].data[SR_STATE]]
                              : "unknown",
                      world.chars[co].data[SR_RUNS],
                      (double)(world.globals->ticker - world.chars[co].data[SR_HOMETIME]) / (TICKS * 60.0), co);
}

void god_grolm_start(int cn)
{
    int co;

    for (co = 1; co < MAXCHARS; co++) {
        if (world.chars[co].temp == CT_GROLMY) {
            break;
        }
    }

    if (co == MAXCHARS || world.chars[co].used != USE_ACTIVE || (world.chars[co].flags & CF_BODY)) {
        Character(cn).log(1, "Grolmy is dead.\n");
        return;
    }

    if (world.chars[co].data[SR_STATE] != 0) {
        Character(cn).log(1, "Grolmy is already moving.\n");
        return;
    }

    world.chars[co].data[SR_STATE] = 1;
}

void god_gargoyle(int cn)
{
    int co;

    co = pop_create_char(CT_GARGOYLE, 1);
    if (co) {
        chlog(cn, "is now playing %s (%d)", world.chars[co].name, co);
        god_usurp(cn, co);
    }
}

void god_minor_racechange(int cn, int t) // note: cannot deal with values which are already higher than the new max!
{
    int n;

    if (!IS_SANECHAR(cn) || !IS_SANECTEMPLATE(t)) {
        return;
    }

    chlog(cn, "Changed into %s", world.char_templates[t].name);

    world.chars[cn].hp[1] = world.char_templates[t].hp[1];
    world.chars[cn].hp[2] = world.char_templates[t].hp[2];
    world.chars[cn].hp[3] = world.char_templates[t].hp[3];

    world.chars[cn].end[1] = world.char_templates[t].end[1];
    world.chars[cn].end[2] = world.char_templates[t].end[2];
    world.chars[cn].end[3] = world.char_templates[t].end[3];

    world.chars[cn].mana[1] = world.char_templates[t].mana[1];
    world.chars[cn].mana[2] = world.char_templates[t].mana[2];
    world.chars[cn].mana[3] = world.char_templates[t].mana[3];

    world.chars[cn].sprite = world.char_templates[t].sprite;

    if (world.chars[cn].kindred & KIN_PURPLE) {
        world.chars[cn].kindred = world.char_templates[t].kindred | KIN_PURPLE;
    } else {
        world.chars[cn].kindred = world.char_templates[t].kindred;
    }

    world.chars[cn].temp = t;
    world.chars[cn].weapon_bonus = world.char_templates[t].weapon_bonus;
    world.chars[cn].armor_bonus = world.char_templates[t].armor_bonus;
    world.chars[cn].gethit_bonus = world.char_templates[t].gethit_bonus;

    // character flags??

    for (n = 0; n < 5; n++) {
        world.chars[cn].attrib[n][1] = world.char_templates[t].attrib[n][1];
        world.chars[cn].attrib[n][2] = world.char_templates[t].attrib[n][2];
        world.chars[cn].attrib[n][3] = world.char_templates[t].attrib[n][3];
    }

    for (n = 0; n < 50; n++) {
        if (world.chars[cn].skill[n][0] == 0 && world.char_templates[t].skill[n][0]) {
            world.chars[cn].skill[n][0] = world.char_templates[t].skill[n][0];
            xlog("added %s to %s", skilltab[n].name, world.chars[cn].name);
        }
        world.chars[cn].skill[n][1] = world.char_templates[t].skill[n][1];
        world.chars[cn].skill[n][2] = world.char_templates[t].skill[n][2];
        world.chars[cn].skill[n][3] = world.char_templates[t].skill[n][3];
    }

    world.chars[cn].data[CHD_RANKBONUS] = 0; // reset level
    Character(cn).check_new_level();
}

void god_force(int cn, char *whom, char *text)
{
    int co;

    if (cn <= 0) {
        return;
    }

    if (!*whom) {
        Character(cn).log(0, "#FORCE whom?\n");
        return;
    }
    co = dbatoi_self(cn, whom);
    if (co <= 0) {
        Character(cn).log(0, "No such character.\n");
        return;
    }
    if (!IS_USEDCHAR(co)) {
        Character(cn).log(0, "Character is not active.\n");
        return;
    }
    if (IS_PLAYER(co) && !IS_GOD(cn)) {
        Character(cn).log(0, "Not allowed to #FORCE players.\n");
        return;
    }
    if (!text || !*text) {
        Character(cn).log(0, "#FORCE %s to what?\n", world.chars[co].name);
        return;
    }
    chlog(cn, "IMP: Forced %s (%d) to \"%s\"", world.chars[co].name, co, text);
    do_say(co, text);
    Character(cn).log(2, "%s was forced.\n", world.chars[co].name);
}

/* CS, 991205: #ENEMY <NPC> <char> */
void do_enemy(int cn, char *npc, char *victim)
{
    int co, cv;

    if (!*npc) {
        Character(cn).log(0, "Make whom the enemy of whom?\n");
        return;
    }
    co = dbatoi(npc);
    if (co == 0) {
        Character(cn).log(0, "No such character: '%s'.\n", npc);
        return;
    }
    if (!IS_USEDCHAR(co)) {
        Character(cn).log(0, "That character is currently not in use.\n");
        return;
    }
    if (IS_PLAYER(co)) {
        Character(cn).log(0, "#ENEMY only works on NPCs; %s is a player.\n", world.chars[co].name);
        return;
    }
    if (!*victim) {
        npc_list_enemies(co, cn);
        return;
    }
    cv = dbatoi(victim);
    if (cv == 0) {
        Character(cn).log(0, "No such character: '%s'.\n", victim);
        return;
    }
    if (!IS_USEDCHAR(cv)) {
        Character(cn).log(0, "That character is currently not in use.\n");
        return;
    }
    if (npc_is_enemy(co, cv)) {
        if (!npc_remove_enemy(co, cv)) {
            Character(cn).log(0, "Can't remove %s from %s's enemy list!\n", world.chars[cv].name, world.chars[co].name);
            xlog("#ENEMY failed to remove %s from %s's enemy list.", world.chars[cv].name, world.chars[co].name);
        } else {
            Character(cn).log(0, "Removed %s from %s's enemy list.\n", world.chars[cv].name, world.chars[co].name);
            chlog(cn, "IMP: Removed %s from %s's enemy list.\n", world.chars[cv].name, world.chars[co].name);
        }
        return;
    }
    if (world.chars[co].data[CHD_GROUP] == world.chars[cv].data[CHD_GROUP]) {
        Character(cn).log(0, "%s refuses to fight %s.\n", world.chars[co].name, world.chars[cv].name);
        return;
    }
    if (!npc_add_enemy(co, cv, 1)) {
        Character(cn).log(0, "%s can't handle any more enemies.\n", world.chars[co].name);
        return;
    }
    if (world.chars[cn].text[1][0]) {
        do_sayx(co, world.chars[co].text[1], world.chars[cv].name);
    }
    chlog(cn, "IMP: Made %s an enemy of %s", world.chars[cv].name, world.chars[co].name);
    chlog(co, "Added %s to kill list (#ENEMY by %s)", world.chars[cv].name, world.chars[cn].name);
    Character(cn).log(2, "%s is now an enemy of %s.\n", world.chars[cv].name, world.chars[co].name);
}

int god_add_single_ban(int cn, int co, unsigned int addr)
{
    BanList &bans = game().bans;
    int n;

    for (n = 0; n < bans.size(); n++) {
        if ((bans.at(n).addr & 0x00ffffff) == (addr & 0x00ffffff)) {
            Character(cn).log(2, "%s is already banned\n", world.chars[co].name);
            return 1;
        }
    }
    for (n = 0; n < bans.size(); n++) {
        if (!bans.at(n).addr) {
            break;
        }
    }
    if (n + 1 == MAXBAN) {
        Character(cn).log(2, "Sorry, ban list is full.\n");
        return 1;
    }
    bans.set(n, world.chars[cn].name, world.chars[co].name, addr);

    Character(cn).log(2, "Banned %s (%d.%d.%d.%d)\n", world.chars[co].name, addr & 255, (addr >> 8) & 255,
                      (addr >> 16) & 255, addr >> 24);

    return 1;
}

void god_add_ban(int cn, int co)
{
    int n;

    for (n = 80; n < 90; n++) {
        if (world.chars[co].data[n]) {
            if (!god_add_single_ban(cn, co, world.chars[co].data[n])) {
                break;
            }
        }
    }

    chlog(cn, "IMP: banned %s (%d)", world.chars[co].name, co);

    storage().save_bans();
}

void god_del_ban(int cn, int nr)
{
    BanList &bans = game().bans;

    if (nr > bans.size() || !bans.at(nr).addr) {
        Character(cn).log(2, "Number out of bounds.\n");
        return;
    }
    bans.unban(nr);
    Character(cn).log(2, "Done.\n");

    storage().save_bans();
}

void god_list_ban(int cn)
{
    const BanList &bans = game().bans;
    int n;

    for (n = 0; n < bans.size(); n++) {
        const struct ban &b = bans.at(n);

        if (!b.addr) {
            continue;
        }
        Character(cn).log(2, "%03d: %-10.10s %d.%d.%d.%d (%s)\n", n, b.victim, b.addr & 255, (b.addr >> 8) & 255,
                          (b.addr >> 16) & 255, b.addr >> 24, b.creator);
    }
}

/* ---- the ban list for the server console (the god commands above talk to
   a god character instead) ---- */

static std::string ban_addr_str(unsigned int addr)
{
    char buf[32];

    snprintf(buf, sizeof(buf), "%u.%u.%u.%u", addr & 255, (addr >> 8) & 255, (addr >> 16) & 255, addr >> 24);
    return buf;
}

/* ban every class C net character co was seen logging in from */
int ban_character(const char *creator, int co, std::string &msg)
{
    int n, added = 0, r;

    msg.clear();
    for (n = CHD_NET1ST; n <= CHD_NETLAST; n++) {
        if (!world.chars[co].data[n]) {
            continue;
        }
        r = game().bans.add(creator, world.chars[co].name, (unsigned int)world.chars[co].data[n]);
        if (r < 0) {
            msg += "The ban list is full. ";
            break;
        }
        if (r > 0) {
            msg += "Banned " + ban_addr_str((unsigned int)world.chars[co].data[n]) + " (class C). ";
            added++;
        }
    }
    if (!added && msg.empty()) {
        msg = std::string(world.chars[co].name) + ": no new networks to ban (none known, or all banned already).";
    }
    storage().save_bans();
    return added;
}

/* ban the class C net of an address */
int ban_address(const char *creator, unsigned int addr, std::string &msg)
{
    int r = game().bans.add(creator, "(address)", addr);

    msg = r > 0    ? "Banned " + ban_addr_str(addr) + " (class C)."
          : r == 0 ? ban_addr_str(addr) + " is already banned."
                   : std::string("The ban list is full.");
    storage().save_bans();
    return r > 0;
}

bool ban_remove(int nr)
{
    BanList &bans = game().bans;

    if (nr < 0 || nr >= bans.size() || !bans.at(nr).addr) {
        return false;
    }
    bans.unban(nr);
    storage().save_bans();
    return true;
}

std::vector<std::string> ban_list(void)
{
    const BanList &bans = game().bans;
    std::vector<std::string> out;
    char buf[300];
    int n;

    for (n = 0; n < bans.size(); n++) {
        const struct ban &b = bans.at(n);

        if (b.addr) {
            snprintf(buf, sizeof(buf), "%3d: %-20.20s %-15.15s (by %.79s)", n, b.victim, ban_addr_str(b.addr).c_str(),
                     b.creator);
            out.push_back(buf);
        }
    }
    return out;
}

void god_shutup(int cn, int co)
{
    god_set_flag(cn, co, CF_SHUTUP);
    if (world.chars[cn].flags & (CF_IMP | CF_GOD)) {
        return;
    }

    game().announcer.imps(2, "%s set %s %s shutup (just for info).\n", world.chars[cn].name, world.chars[co].name,
                          (world.chars[co].flags & CF_SHUTUP) ? "on" : "off");
}

// DEBUG ADDED: JC 07/11/2001
void god_look_depot(Character cn, const char *cv)
{
    int in, m;
    int count = 0;

    Character co(dbatoi(cv));
    if (!co.sane()) {
        cn.log(0, "Bad character: %s!\n", cv);
        return;
    }
    cn.log(1, "Depot contents for : %s\n", co->name);
    cn.log(1, "-----------------------------------\n");

    for (m = 0; m < 62; m++) {
        if ((in = co->depot[m]) != 0) {
            cn.log(1, "%6d: %s\n", in, Item(in)->name);
            count++;
        }
    }

    cn.log(1, " \n");
    cn.log(1, "Total : %d items.\n", count);
}

void god_look_inventory(Character cn, const char *cv)
{
    int n, in;
    int count = 0;

    Character co(dbatoi(cv));
    if (!co.sane()) {
        cn.log(0, "Bad character: %s!\n", cv);
        return;
    }
    cn.log(1, "Inventory contents for : %s\n", co->name);
    cn.log(1, "-----------------------------------\n");

    for (n = 0; n < 40; n++) {
        if ((in = co->item[n]) != 0) {
            cn.log(1, "%6d: %s\n", in, Item(in)->name);
            count++;
        }
    }

    cn.log(1, " \n");
    cn.log(1, "Total : %d items.\n", count);
}

void god_look_equipment(Character cn, const char *cv)
{
    int n, in;
    int count = 0;

    Character co(dbatoi(cv));
    if (!co.sane()) {
        cn.log(0, "Bad character: %s!\n", cv);
        return;
    }
    cn.log(1, "Equipment for : %s\n", co->name);
    cn.log(1, "-----------------------------------\n");

    for (n = 0; n < 20; n++) {
        if ((in = co->worn[n]) != 0) {
            cn.log(1, "%6d: %s\n", in, Item(in)->name);
            count++;
        }
    }

    cn.log(1, " \n");
    cn.log(1, "Total : %d items.\n", count);
}

void god_steal(Character cn, const char *cv, const char *ci)
{
    int n;
    int i_index = 0;
    char found_i = 0;
    char found_d = 0;
    char found_e = 0;

    Character co(dbatoi(cv));
    int in = atoi(ci);

    if (!co.sane()) {
        cn.log(0, "Bad character: %s!\n", cv);
        return;
    } else if (in == 0) {
        return;
    }

    //look through depot and inventory for this item
    for (n = 0; n < 40; n++) {
        if ((unsigned int)in == co->item[n]) {
            i_index = n;
            found_i = !(0);
            break;
        }
    }

    if (!found_i) {
        for (n = 0; n < 62; n++) {
            if ((unsigned int)in == co->depot[n]) {
                i_index = n;
                found_d = !(0);
                break;
            }
        }
    }

    if (!found_i && !found_d) {
        for (n = 0; n < 20; n++) {
            if ((unsigned int)in == co->worn[n]) {
                i_index = n;
                found_e = !(0);
                break;
            }
        }
    }

    if (found_i | found_d | found_e) {
        if (god_give_char(in, cn.nr())) {
            if (found_i) {
                co->item[i_index] = 0;
            } else if (found_d) {
                co->depot[i_index] = 0;
            } else if (found_e) {
                co->worn[i_index] = 0;
            }

            cn.log(1, "You stole %s from %s.", Item(in)->reference, co->name);
        } else {
            cn.log(0, "You cannot take the %s because your inventory is full.\n", Item(in)->reference);
        }
    } else {
        cn.log(0, "Item not found.\n");
    }
}
