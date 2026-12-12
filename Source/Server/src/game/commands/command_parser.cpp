/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The client's commands (game/commands/command_parser.h): the handlers moved from
   tick.cpp with their bodies unchanged; plr_cmd's switches are the table
   at the end. */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app/game.h"
#include "core/server.h"
#include "game/characters/character_rules.h"
#include "core/helper.h"
#include "net/connection.h"
#include "game/commands/command_parser.h"
#include "game/characters/shop.h"
#include "game/characters/depot.h"
#include "storage/storage.h"
#include "app/game_log.h"
#include "Common/envelope.h"
#include "game/session/login_flow.h"
#include "game/characters/do.h"

static void perf_report(Connection &c)
{
    [[maybe_unused]] int ticksize, _idle, skip; // fields of the client's perf report (debug log below is disabled)
                                                //      float kbps;

    ticksize = get_u16(c.inbuf + 1);
    skip = get_u16(c.inbuf + 3);
    _idle = get_u16(c.inbuf + 5);
    //      kbps=*(float *)(c.inbuf+7);

    c.lasttick = globals()->ticker; // update timeout

    //      plog(c.nr(),"ticksize=%3d, %2d%% skip, %2d%% idle, %2.2fkBps",
    //              ticksize,skip,_idle,kbps);

    /*      cn=c.usnr;
        if (cn) {
                chlog(cn,"HP=%d/%d End=%d/%d, Mana=%d/%d, Exp=%d/%d, TS=%d, SK=%d%% ID=%d%%",
                        Character(cn)->a_hp/1000,Character(cn)->hp[5],
                        Character(cn)->a_end/1000,Character(cn)->end[5],
                        Character(cn)->a_mana/1000,Character(cn)->mana[5],
                        Character(cn)->points,Character(cn)->points_tot,
                        ticksize,skip,_idle);
        }*/
}

static void unique_id(Connection &c)
{
    game().login.set_unique(c, get_u64(c.inbuf + 1));
}

static void password(Connection &c)
{
    game().login.set_password(c, (const char *)c.inbuf + 1);
}

static void do_move(Connection &c, int arg_x, int arg_y)
{
    int x, y;
    int cn;

    x = arg_x;
    y = arg_y;

    cn = c.usnr;
    Character ch(cn);

    ch->attack_cn = 0;
    ch->goto_x = x;
    ch->goto_y = y;
    ch->misc_action = 0;
    ch->cerrno = 0;
    ch->data[CHD_FOLLOWSUSPEND] = globals()->ticker;
}

static void cmd_move(Connection &c)
{
    do_move(c, get_u16(c.inbuf + 1), get_u16(c.inbuf + 3));
}

static void do_reset(Connection &c)
{
    int cn;

    cn = c.usnr;
    Character ch(cn);

    ch->use_nr = 0;
    ch->skill_nr = 0;
    ch->attack_cn = 0;
    ch->goto_x = 0;
    ch->goto_y = 0;
    ch->misc_action = 0;
    ch->cerrno = 0;
    ch->data[CHD_FOLLOWSUSPEND] = globals()->ticker;
}

static void cmd_reset(Connection &c)
{
    do_reset(c);
}

static void do_turn(Connection &c, int arg_x, int arg_y)
{
    int x, y;
    int cn;

    x = arg_x;
    y = arg_y;

    cn = c.usnr;
    Character ch(cn);

    if (ch.is_building() && x < MAPX && y < MAPY) { // the tile's values, if it is on the map
        ch.log(3, "x=%d, y=%d, m=%d,light=%d, indoors=%lld, dlight=%d.\n", x, y, XY2M(x, y), Tile::at(x, y)->light,
               Tile::at(x, y)->flags & MF_INDOORS, Tile::at(x, y)->dlight);

        ch.log(3, "ch=%d, to_ch=%d, it=%d.\n", Tile::at(x, y)->ch, Tile::at(x, y)->to_ch, Tile::at(x, y)->it);
        ch.log(3, "flags=%04X %04X\n", (unsigned int)(Tile::at(x, y)->flags >> 32),
               (unsigned int)(Tile::at(x, y)->flags & 0xFFFF));

        ch.log(3, "sprite=%d, fsprite=%d\n", Tile::at(x, y)->sprite, Tile::at(x, y)->fsprite);
    }

    ch->attack_cn = 0;
    ch->goto_x = 0;
    ch->misc_action = DR_TURN;
    ch->misc_target1 = x;
    ch->misc_target2 = y;
    ch->cerrno = 0;
    ch->data[CHD_FOLLOWSUSPEND] = globals()->ticker;
}

static void cmd_turn(Connection &c)
{
    do_turn(c, get_u16(c.inbuf + 1), get_u16(c.inbuf + 3));
}

// inventory manipulation... moves the hand from/to item or worn - will be done at once
static void do_inv(Connection &c, int what, int n, int arg_co)
{
    int co = arg_co, tmp, cn, in;

    cn = c.usnr;
    Character ch(cn);

    if (co < 1 || co >= MAXCHARS) {
        co = 0;
    }

    if (what == 0) // normal inventory
    {
        if (n < 0 || n >= MAXINV) {
            return; // sanity check
        }
        if (ch->stunned) {
            return;
        }

        tmp = ch->item[n];

        if (Item(tmp).sane() && Item(tmp)->temp == IT_LAGSCROLL) {
            return;
        }

        ch.update();
        if (ch.hand().holds_money()) {
            tmp = ch.hand().money();
            if (tmp > 0) {
                ch->gold += tmp;
            }
            ch.hand().clear();
            return;
        } else {
            if (!ch.is_building()) {
                ch->item[n] = ch.hand().item().nr();
            } else {
                ch->misc_action = DR_SINGLEBUILD;
                ch.log(3, "Single mode\n");
            }
        }
        if (ch.is_building()) {
            ch.hand().hold_marker(tmp);
        } else {
            ch.hand().hold(Item(tmp));
        }
        return;
    }
    if (what == 1) // big inventory
    {
        if (ch->stunned || ch.is_building()) { // build mode: the hand holds no item
            return;
        }

        ch.swap_worn(n);
        return;
    }
    if (what == 2) {
        if (ch->stunned) {
            return;
        }

        if (!ch.hand().empty()) {
            return;
        }
        if (n > ch->gold) {
            return;
        }
        if (n <= 0) {
            return;
        }
        ch.hand().hold_money(n);
        ch->gold -= n;

        ch.update();
        return;
    }
    if (what == 5) {
        if (n < 0 || n >= MAXWORN || ch.is_building()) {
            return; // sanity check
        }
        ch->use_nr = n;
        ch->skill_target1 = co;
        return;
    }
    if (what == 6) {
        if (n < 0 || n >= MAXINV || ch.is_building()) {
            return; // sanity check
        }
        ch->use_nr = n + MAXWORN;
        ch->skill_target1 = co;
        return;
    }
    if (what == 7) {
        if (n < 0 || n >= MAXWORN || ch.is_building()) {
            return; // sanity check
        }
        if ((in = ch->worn[n]) != 0) {
            ch.look_at(Item(in));
        }
        return;
    }
    if (what == 8) {
        if (n < 0 || n >= MAXINV || ch.is_building()) {
            return; // sanity check
        }
        if ((in = ch->item[n]) != 0) {
            ch.look_at(Item(in));
        }
        return;
    }
    plog(c.nr(), "Unknown CMD-INV-what %d", what);
}

static void do_inv_look(Connection &c, int n)
{
    int cn, in;

    cn = c.usnr;
    Character ch(cn);

    if (n < 0 || n >= MAXINV) {
        return; // sanity check
    }
    if (ch.is_building()) {
        ch.hand().hold_marker(ch->item[n]);
        ch.log(3, "Area mode\n");
        ch->misc_action = DR_AREABUILD1;
        return;
    }
    if ((in = ch->item[n]) != 0) {
        ch.look_at(Item(in));
    }
}

static void do_mode(Connection &c, int arg_mode) // speed change, done at once
{
    int cn, mode;
    static const char *speedname[3] = {"Slow", "Normal", "Fast"};

    cn = c.usnr;
    Character ch(cn);

    mode = arg_mode;
    if (mode < 0 || mode > 2) {
        return;
    }

    ch->mode = (unsigned char)mode;

    ch.update();

    plog(c.nr(), "Speed mode: %d (%s)", mode, speedname[mode]);
}

static void cmd_mode(Connection &c)
{
    do_mode(c, get_u16(c.inbuf + 1));
}

static void do_drop(Connection &c, int arg_x, int arg_y)
{
    int x, y, xs, ys, xe, ye;
    int cn;

    x = arg_x;
    y = arg_y;

    cn = c.usnr;
    Character ch(cn);

    if (ch.is_building()) {
        if (ch->misc_action == DR_AREABUILD2) {
            ch.log(3, "Areaend: %d,%d\n", x, y);
            xs = x;
            ys = y;
            xe = ch->misc_target1;
            ye = ch->misc_target2;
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
            /* the corners come from the client: only the part on the map
               (the loop below refused off-map tiles one by one, up to
               65536 x 65536 of them in a single tick) */
            xs = max(xs, 0), ys = max(ys, 0);
            xe = min(xe, MAPX - 1), ye = min(ye, MAPY - 1);
            ch.log(3, "Area: %d,%d - %d,%d\n", xs, ys, xe, ye);

            for (x = xs; x <= xe; x++) {
                for (y = ys; y <= ye; y++) {
                    game().builder.drop(x, y, ch.hand().marker());
                }
            }

            ch->misc_action = DR_AREABUILD1;
        } else if (ch->misc_action == DR_AREABUILD1) {
            ch->misc_action = DR_AREABUILD2;
            ch->misc_target1 = x;
            ch->misc_target2 = y;
            ch.log(3, "Areastart: %d,%d\n", x, y);
        } else if (ch->misc_action == DR_SINGLEBUILD) {
            game().builder.drop(x, y, ch.hand().marker());
        }
        return;
    }

    ch->attack_cn = 0;
    ch->goto_x = 0;
    ch->misc_action = DR_DROP;
    ch->misc_target1 = x;
    ch->misc_target2 = y;
    ch->cerrno = 0;
    ch->data[CHD_FOLLOWSUSPEND] = globals()->ticker;
}

static void cmd_drop(Connection &c)
{
    do_drop(c, get_u16(c.inbuf + 1), get_u16(c.inbuf + 3));
}

static void do_give(Connection &c, int arg_co)
{
    int cn, co;

    co = arg_co;

    if (co < 0 || co >= MAXCHARS) {
        return;
    }

    cn = c.usnr;
    Character ch(cn);

    ch->attack_cn = 0;
    ch->goto_x = 0;
    ch->misc_action = DR_GIVE;
    ch->misc_target1 = co;
    ch->cerrno = 0;
    ch->data[CHD_FOLLOWSUSPEND] = globals()->ticker;
}

static void cmd_give(Connection &c)
{
    do_give(c, get_u32(c.inbuf + 1));
}

static void do_pickup(Connection &c, int arg_x, int arg_y)
{
    int x, y;
    int cn;

    x = arg_x;
    y = arg_y;

    cn = c.usnr;
    Character ch(cn);

    if (ch.is_building()) {
        game().builder.remove(x, y);
        return;
    }

    ch->attack_cn = 0;
    ch->goto_x = 0;
    ch->misc_action = DR_PICKUP;
    ch->misc_target1 = x;
    ch->misc_target2 = y;
    ch->cerrno = 0;
    ch->data[CHD_FOLLOWSUSPEND] = globals()->ticker;
}

static void cmd_pickup(Connection &c)
{
    do_pickup(c, get_u16(c.inbuf + 1), get_u16(c.inbuf + 3));
}

static void do_use(Connection &c, int arg_x, int arg_y)
{
    int x, y;
    int cn;

    cn = c.usnr;
    Character ch(cn);

    x = arg_x;
    y = arg_y;

    ch->attack_cn = 0;
    ch->goto_x = 0;
    ch->misc_action = DR_USE;
    ch->misc_target1 = x;
    ch->misc_target2 = y;
    ch->cerrno = 0;
    ch->data[CHD_FOLLOWSUSPEND] = globals()->ticker;
}

static void cmd_use(Connection &c)
{
    do_use(c, get_u16(c.inbuf + 1), get_u16(c.inbuf + 3));
}

static void do_attack(Connection &c, int arg_co)
{
    int cn, co;

    co = arg_co;
    if (co < 0 || co >= MAXCHARS) {
        return;
    }

    cn = c.usnr;
    Character ch(cn);

    ch->attack_cn = co;
    ch->goto_x = 0;
    ch->misc_action = 0;
    ch->cerrno = 0;
    ch->data[CHD_FOLLOWSUSPEND] = globals()->ticker;

    plog(c.nr(), "Trying to attack %s (%d)", Character(co)->name, co);
    ch.remember_pvp(Character(co));
}

static void cmd_attack(Connection &c)
{
    do_attack(c, get_u32(c.inbuf + 1));
}

static void do_look(Connection &c, int arg_co, int autoflag)
{
    int cn, co;

    co = arg_co;

    cn = c.usnr;
    Character ch(cn);

    if (co & 0x8000) {
        Depot(Character(co & 0x7fff)).show(ch);
    } else {
        ch.look_at(Character(co), 0, autoflag, 0);
    }
}

static void do_shop(Connection &c, int arg_co, int n)
{
    int co = arg_co, cn;

    cn = c.usnr;
    Character ch(cn);

    if (ch.is_building()) { // the hand holds a build marker or template, not an item
        return;
    }

    if (co & 0x8000) {
        Depot(Character(co & 0x7fff)).use(ch, n);
        storage().transfer(cn, co & 0x7fff);
    } else {
        Shop(Character(co)).trade(ch, n);
        storage().transfer(cn, co);
    }
}

static void do_look_item(Connection &c, int arg_x, int arg_y)
{
    int cn, in, x, y;

    x = arg_x;
    y = arg_y;

    if (x < 0 || x >= MAPX || y < 0 || y >= MAPY) {
        return;
    }

    in = Tile::at(x, y)->it;

    cn = c.usnr;
    Character ch(cn);

    ch.look_at(Item(in));
}

static void cmd_look_item(Connection &c)
{
    do_look_item(c, get_u16(c.inbuf + 1), get_u16(c.inbuf + 3));
}

static void do_stat(Connection &c, int n, int v)
{
    int cn;

    cn = c.usnr;
    Character ch(cn);

    /* 0-4 attributes, 5 hp, 6 endurance, 7 mana, 8.. the skills (the
       protocol's range went to 107, past the 50 skills: raise_skill then
       raised bytes after the skill array, paid for with points) */
    if (n < 0 || n > 7 + MAXSKILL) {
        return;
    }
    if (v < 0 || v > 99) {
        return; // sanity checks
    }
    if (n < 5) {
        while (v--) {
            ch.as_played().raise_attrib(n); /* the connection's character: always played */
        }
    } else if (n == 5) {
        while (v--) {
            ch.as_played().raise_hp(); /* the connection's character: always played */
        }
    } else if (n == 6) {
        while (v--) {
            ch.as_played().raise_end(); /* the connection's character: always played */
        }
    } else if (n == 7) {
        while (v--) {
            ch.as_played().raise_mana(); /* the connection's character: always played */
        }
    } else {
        while (v--) {
            ch.as_played().raise_skill(n - 8); /* the connection's character: always played */
        }
    }

    ch.update();
}

static void do_skill(Connection &c, int n, int arg_co)
{
    int co = arg_co, cn;

    cn = c.usnr;
    Character ch(cn);

    /* the protocol's range went to 99, past the 50 skills (skill[n][0]
       was then read from the fields after the skill array) */
    if (n < 0 || n >= MAXSKILL) {
        return; // sanity checks
    }
    if (co < 0 || co >= MAXCHARS) {
        return;
    }
    if (!ch->skill[n][ST_BARE]) {
        return;
    }

    ch->skill_nr = n;
    ch->skill_target1 = co;
}

static void cmd_inv(Connection &c)
{
    do_inv(c, get_u32(c.inbuf + 1), get_u32(c.inbuf + 5), get_u32(c.inbuf + 9));
}

static void cmd_inv_look(Connection &c)
{
    do_inv_look(c, get_u16(c.inbuf + 1));
}

static void cmd_shop(Connection &c)
{
    do_shop(c, get_u16(c.inbuf + 1), get_u16(c.inbuf + 3));
}

static void cmd_stat(Connection &c)
{
    do_stat(c, get_u16(c.inbuf + 1), get_u16(c.inbuf + 3));
}

static void cmd_skill(Connection &c)
{
    do_skill(c, get_u32(c.inbuf + 1), get_u32(c.inbuf + 5));
}

static void cmd_input1(Connection &c)
{
    int n;

    for (n = 0; n < 15; n++) {
        c.input[n] = c.inbuf[n + 1];
    }
}

static void cmd_input2(Connection &c)
{
    int n;

    for (n = 0; n < 15; n++) {
        c.input[n + 15] = c.inbuf[n + 1];
    }
}

static void cmd_input3(Connection &c)
{
    int n;

    for (n = 0; n < 15; n++) {
        c.input[n + 30] = c.inbuf[n + 1];
    }
}

static void cmd_input4(Connection &c)
{
    int n;

    for (n = 0; n < 15; n++) {
        c.input[n + 45] = c.inbuf[n + 1];
    }
}

static void cmd_input5(Connection &c)
{
    int n;

    for (n = 0; n < 15; n++) {
        c.input[n + 60] = c.inbuf[n + 1];
    }
}

static void cmd_input6(Connection &c)
{
    int n;

    for (n = 0; n < 15; n++) {
        c.input[n + 75] = c.inbuf[n + 1];
    }
}

static void cmd_input7(Connection &c)
{
    int n;

    for (n = 0; n < 15; n++) {
        c.input[n + 90] = c.inbuf[n + 1];
    }
}

static void cmd_input8(Connection &c)
{
    int n;

    for (n = 0; n < 15; n++) {
        c.input[n + 105] = c.inbuf[n + 1];
    }

    c.input[105 + 14] = 0;

    Character(c.usnr).say(c.input);
}

/* the settings have arrived whole: the wanted name (a new character only) and
   the description are checked */
static void finish_user_data(Connection &c, Character ch)
{
    int n, flag;
    const char *reason = NULL;
    const char *race_name;

    if (strlen(ch->text[0]) > 3 && strlen(ch->text[0]) < 38 && ch.has(CF_NEWUSER)) {
        flag = 0;

        for (n = 0; ch->text[0][n]; n++) {
            if (!isalpha(ch->text[0][n])) {
                flag = 1;
                break;
            }
            ch->text[0][n] = tolower(ch->text[0][n]);
        }
        if (flag == 1) {
            reason = "contains non-letters. Please choose a more normal-looking name.";
        }

        // check for bad names here when the string is all lowercase
        if (game().names.is_bad_name(ch->text[0])) {
            flag = 3;
        }

        ch->text[0][0] = toupper(ch->text[0][0]);

        /* CS, 991030: Reserve "Self" for self-reference. */
        if (!strcmp(ch->text[0], "Self")) {
            flag = 2;
        }
        for (n = 1; !flag && n < MAXCHARS; n++) {
            if (Character(n)->used != USE_EMPTY && strcmp(ch->text[0], Character(n)->name) == 0) {
                flag = 2;
                break;
            }
        }
        /* CS, 000301: Check for names of mobs in templates */
        for (n = 1; !flag && n < MAXTCHARS; n++) {
            if (!strcmp(ch->text[0], CharTemplate(n)->name)) {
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
            ch.log(0, "The name \"%s\" you have chosen for your character %s\n", ch->text[0], reason);
        } else {
            copy_text(ch->name, ch->text[0]);
            copy_text(ch->reference, ch->text[0]);
            ch->flags &= ~CF_NEWUSER;
        }
    }
    /* text[1], then text[2] if text[1] fills its 78 bytes: at most 156 of
       the description's 200 (a text that didn't end used to run on into
       the old bytes after it, past the description) */
    {
        size_t len1 = strnlen(ch->text[1], 78), len2 = len1 == 78 ? strnlen(ch->text[2], 78) : 0;
        memcpy(ch->description, ch->text[1], len1);
        memcpy(ch->description + len1, ch->text[2], len2);
        ch->description[len1 + len2] = 0;
    }
    reason = NULL;
    if (strlen(ch->description) < 10) {
        reason = "is too short";
    } else if (strstr(ch->description, ch->name) == NULL) {
        reason = "does not contain your name";
    } else if (strchr(ch->description, '\"')) {
        reason = "contains a double quote";
    } else if (ch.has(CF_NODESC)) {
        reason = "was blocked because you have been known to enter inappropriate descriptions";
    }
    if (reason != NULL) {
        if (ch->kindred & KIN_TEMPLAR) {
            race_name = "a Templar";
        } else if (ch->kindred & KIN_HARAKIM) {
            race_name = "a Harakim";
        } else if (ch->kindred & KIN_MERCENARY) {
            race_name = "a Mercenary";
        } else if (ch->kindred & KIN_SEYAN_DU) {
            race_name = "a Seyan'Du";
        } else if (ch->kindred & KIN_ARCHHARAKIM) {
            race_name = "an Arch Harakim";
        } else if (ch->kindred & KIN_ARCHTEMPLAR) {
            race_name = "an Arch Templar";
        } else if (ch->kindred & KIN_WARRIOR) {
            race_name = "a Warrior";
        } else if (ch->kindred & KIN_SORCERER) {
            race_name = "a Sorcerer";
        } else {
            race_name = "a strange figure";
        }
        ch.log(0, "The description you entered for your character %s, so it has been rejected.\n", reason);
        format_text(ch->description, "%s is %s. %s looks somewhat nondescript.", ch->name, race_name,
                    ch.he_she_capital());
    }

    ch.log(1, "Account data received.\n");
    plog(c.nr(), "Account data received");
    ch.update();
}

static void cmd_setuser(Connection &c)
{
    int n, cn, pos;

    cn = c.usnr;
    Character ch(cn);

    pos = c.inbuf[2];
    if (pos < 0 || pos > 65) {
        return;
    }

    switch (c.inbuf[1]) {
    case 0:
        for (n = 0; n < 13; n++) {
            ch->text[0][n + pos] = c.inbuf[n + 3];
        }
        ch->text[0][78] = 0; /* the client fills bytes 0..77; old text may follow */
        break;
    case 1:
        for (n = 0; n < 13; n++) {
            ch->text[1][n + pos] = c.inbuf[n + 3];
        }
        ch->text[1][78] = 0; /* the client fills bytes 0..77; old text may follow */
        break;
    case 2:
        for (n = 0; n < 13; n++) {
            ch->text[2][n + pos] = c.inbuf[n + 3];
        }
        ch->text[2][78] = 0; /* the client fills bytes 0..77; old text may follow */
        if (pos == 65) {
            finish_user_data(c, ch);
        }
        break;
    default:
        plog(c.nr(), "Unknown setuser subtype %d", c.inbuf[1]);
        break;
    }
}

/* a line of chat (the connection's buffer keeps what follows its end, as the pieces left it) */
static void do_say(Connection &c, const char *text)
{
    size_t len = strnlen(text, 119);

    memcpy(c.input, text, len);
    c.input[len] = 0;
    Character(c.usnr).say(c.input);
}

/* the settings in one message: the same checks as when the last of the pieces arrived */
static void do_user_data(Connection &c, const char *name, const char *description)
{
    Character ch(c.usnr);
    size_t len = strnlen(description, 156);

    memset(ch->text[0], 0, 79);
    memcpy(ch->text[0], name, strnlen(name, 78));
    memset(ch->text[1], 0, 79);
    memcpy(ch->text[1], description, min(len, (size_t)78));
    memset(ch->text[2], 0, 79);
    if (len > 78) {
        memcpy(ch->text[2], description + 78, len - 78);
    }
    finish_user_data(c, ch);
}

static void do_exit(Connection &c)
{
    plog(c.nr(), "Pressed F12");
    game().login.log_out(Character(c.usnr), c.nr(), LO_EXIT);
}

static void cmd_exit(Connection &c)
{
    do_exit(c);
}

static void do_ctick(Connection &c, unsigned int ticker)
{
    c.rtick = ticker;
    c.lasttick = globals()->ticker;
}

static void cmd_ctick(Connection &c)
{
    do_ctick(c, get_u32(c.inbuf + 1));
}

/* the look command, from a click (cmd_look) or the client's own (cmd_autolook) */
static void cmd_autolook(Connection &c)
{
    do_look(c, get_u16(c.inbuf + 1), 1);
}

static void cmd_look_click(Connection &c)
{
    do_look(c, get_u16(c.inbuf + 1), 0);
}

/* the login commands (LoginFlow) */
static void login_new(Connection &c)
{
    game().login.ask_new(c);
}

static void login_challenge(Connection &c)
{
    game().login.answer(c);
}

static void login_existing(Connection &c)
{
    game().login.ask_existing(c);
}

namespace {

/* when a command runs (see command_parser.h) */
enum class Stage {
    any_state_stop,
    any_state,
    playing,
    acting,
    not_stunned,
};

struct Row {
    unsigned char cmd;
    Stage stage;
    bool activity; /* counts for the idle timeout (lasttick2) */
    void (*handler)(Connection &c);
};

/* in the order plr_cmd's switches had them */
const Row rows[] = {
        {CL_NEWLOGIN, Stage::any_state, true, login_new},
        {CL_CHALLENGE, Stage::any_state, true, login_challenge},
        {CL_LOGIN, Stage::any_state, true, login_existing},
        {CL_CMD_UNIQUE, Stage::any_state_stop, true, unique_id},
        {CL_PASSWD, Stage::any_state, true, password},

        {CL_PERF_REPORT, Stage::playing, false, perf_report},
        {CL_CMD_LOOK, Stage::playing, true, cmd_look_click},
        {CL_CMD_AUTOLOOK, Stage::playing, false, cmd_autolook},
        {CL_CMD_SETUSER, Stage::playing, true, cmd_setuser},
        {CL_CMD_STAT, Stage::playing, true, cmd_stat},
        {CL_CMD_INPUT1, Stage::playing, true, cmd_input1},
        {CL_CMD_INPUT2, Stage::playing, true, cmd_input2},
        {CL_CMD_INPUT3, Stage::playing, true, cmd_input3},
        {CL_CMD_INPUT4, Stage::playing, true, cmd_input4},
        {CL_CMD_INPUT5, Stage::playing, true, cmd_input5},
        {CL_CMD_INPUT6, Stage::playing, true, cmd_input6},
        {CL_CMD_INPUT7, Stage::playing, true, cmd_input7},
        {CL_CMD_INPUT8, Stage::playing, true, cmd_input8},
        {CL_CMD_CTICK, Stage::playing, false, cmd_ctick},

        {CL_CMD_LOOK_ITEM, Stage::acting, true, cmd_look_item},
        {CL_CMD_GIVE, Stage::acting, true, cmd_give},
        {CL_CMD_TURN, Stage::acting, true, cmd_turn},
        {CL_CMD_DROP, Stage::acting, true, cmd_drop},
        {CL_CMD_PICKUP, Stage::acting, true, cmd_pickup},
        {CL_CMD_ATTACK, Stage::acting, true, cmd_attack},
        {CL_CMD_MODE, Stage::acting, true, cmd_mode},
        {CL_CMD_MOVE, Stage::acting, true, cmd_move},
        {CL_CMD_RESET, Stage::acting, true, cmd_reset},
        {CL_CMD_SKILL, Stage::acting, true, cmd_skill},
        {CL_CMD_INV_LOOK, Stage::acting, true, cmd_inv_look},
        {CL_CMD_USE, Stage::acting, true, cmd_use},
        {CL_CMD_INV, Stage::acting, true, cmd_inv},
        {CL_CMD_EXIT, Stage::acting, true, cmd_exit},

        {CL_CMD_SHOP, Stage::not_stunned, true, cmd_shop},
};

const Row *find_row(unsigned char cmd)
{
    for (const Row &row : rows) {
        if (row.cmd == cmd) {
            return &row;
        }
    }
    return nullptr;
}

} // namespace

namespace {

/* what decides when a command runs: found in a table at all, its Stage and
   whether it counts as activity (an unknown one does) */
struct Gate {
    bool known;
    Stage stage;
    bool activity;
};

/* the stages of a command that is not a login command, shared by the 16-byte
   packets and the framed messages: call() runs the handler */
template <class Call> void run_stages(Connection &c, const Gate &gate, int code, Call call)
{
    int cn;

    if (gate.known && (gate.stage == Stage::any_state || gate.stage == Stage::any_state_stop)) {
        call();
        if (gate.stage == Stage::any_state_stop) {
            return;
        }
    }
    if (c.state != LoginState::normal) {
        return;
    }

    if (!gate.known || gate.activity) {
        c.lasttick2 = globals()->ticker;
    }

    if (gate.known && gate.stage == Stage::playing) {
        call();
        return;
    }

    cn = c.usnr;
    Character ch(cn);
    if (ch->stunned) {
        ch.log(2, "You have been stunned. You cannot move.\n");
    }

    if (gate.known && gate.stage == Stage::acting) {
        call();
        return;
    }

    if (ch->stunned) {
        return;
    }

    if (gate.known && gate.stage == Stage::not_stunned) {
        call();
        return;
    }
    // a byte without a row, or a login command from a playing client
    plog(c.nr(), "Unknown CL: %d", code);
}

/* a framed message: the same stages as the 16-byte command with the old code */
struct MessageRow {
    pb_size_t tag;
    unsigned char code; /* the CL_ code it replaces: counted in the statistics */
    Stage stage;
    bool activity;
    void (*handler)(Connection &c, const merc_Envelope &m);
};

/* a position the old packet carried in 16 bits each */
bool fits(unsigned int x, unsigned int y)
{
    return x <= 0xffff && y <= 0xffff;
}

const MessageRow message_rows[] = {
        {merc_Envelope_stat_tag, CL_CMD_STAT, Stage::playing, true,
         [](Connection &c, const merc_Envelope &m) { do_stat(c, (int)m.body.stat.which, (int)m.body.stat.times); }},
        {merc_Envelope_skill_tag, CL_CMD_SKILL, Stage::acting, true,
         [](Connection &c, const merc_Envelope &m) { do_skill(c, (int)m.body.skill.skill, (int)m.body.skill.cn); }},
        {merc_Envelope_inv_look_tag, CL_CMD_INV_LOOK, Stage::acting, true,
         [](Connection &c, const merc_Envelope &m) { do_inv_look(c, (int)m.body.inv_look.slot); }},
        {merc_Envelope_inv_tag, CL_CMD_INV, Stage::acting, true,
         [](Connection &c, const merc_Envelope &m) {
             do_inv(c, (int)m.body.inv.action, (int)m.body.inv.slot, (int)m.body.inv.cn);
         }},
        {merc_Envelope_shop_tag, CL_CMD_SHOP, Stage::not_stunned, true,
         [](Connection &c, const merc_Envelope &m) {
             if (m.body.shop.cn < 0x8000) {
                 do_shop(c, m.body.shop.cn | (m.body.shop.depot ? 0x8000 : 0), (int)m.body.shop.slot);
             }
         }},
        {merc_Envelope_say_tag, CL_CMD_INPUT8, Stage::playing, true,
         [](Connection &c, const merc_Envelope &m) { do_say(c, m.body.say.text); }},
        {merc_Envelope_user_data_tag, CL_CMD_SETUSER, Stage::playing, true,
         [](Connection &c, const merc_Envelope &m) {
             do_user_data(c, m.body.user_data.name, m.body.user_data.description);
         }},
        {merc_Envelope_tick_reply_tag, CL_CMD_CTICK, Stage::playing, false,
         [](Connection &c, const merc_Envelope &m) { do_ctick(c, m.body.tick_reply.ticker); }},
        {merc_Envelope_look_tag, CL_CMD_LOOK, Stage::playing, true,
         [](Connection &c, const merc_Envelope &m) {
             if (m.body.look.cn < 0x8000) {
                 do_look(c, m.body.look.cn | (m.body.look.depot ? 0x8000 : 0), 0);
             }
         }},
        {merc_Envelope_auto_look_tag, CL_CMD_AUTOLOOK, Stage::playing, false,
         [](Connection &c, const merc_Envelope &m) {
             if (m.body.auto_look.cn < 0x8000) {
                 do_look(c, m.body.auto_look.cn | (m.body.auto_look.depot ? 0x8000 : 0), 1);
             }
         }},

        {merc_Envelope_look_item_tag, CL_CMD_LOOK_ITEM, Stage::acting, true,
         [](Connection &c, const merc_Envelope &m) {
             if (fits(m.body.look_item.x, m.body.look_item.y)) {
                 do_look_item(c, m.body.look_item.x, m.body.look_item.y);
             }
         }},
        {merc_Envelope_give_tag, CL_CMD_GIVE, Stage::acting, true,
         [](Connection &c, const merc_Envelope &m) { do_give(c, (int)m.body.give.cn); }},
        {merc_Envelope_turn_tag, CL_CMD_TURN, Stage::acting, true,
         [](Connection &c, const merc_Envelope &m) {
             if (fits(m.body.turn.x, m.body.turn.y)) {
                 do_turn(c, m.body.turn.x, m.body.turn.y);
             }
         }},
        {merc_Envelope_drop_tag, CL_CMD_DROP, Stage::acting, true,
         [](Connection &c, const merc_Envelope &m) {
             if (fits(m.body.drop.x, m.body.drop.y)) {
                 do_drop(c, m.body.drop.x, m.body.drop.y);
             }
         }},
        {merc_Envelope_pickup_tag, CL_CMD_PICKUP, Stage::acting, true,
         [](Connection &c, const merc_Envelope &m) {
             if (fits(m.body.pickup.x, m.body.pickup.y)) {
                 do_pickup(c, m.body.pickup.x, m.body.pickup.y);
             }
         }},
        {merc_Envelope_attack_tag, CL_CMD_ATTACK, Stage::acting, true,
         [](Connection &c, const merc_Envelope &m) { do_attack(c, (int)m.body.attack.cn); }},
        {merc_Envelope_mode_tag, CL_CMD_MODE, Stage::acting, true,
         [](Connection &c, const merc_Envelope &m) { do_mode(c, (int)m.body.mode.speed); }},
        {merc_Envelope_move_tag, CL_CMD_MOVE, Stage::acting, true,
         [](Connection &c, const merc_Envelope &m) {
             if (fits(m.body.move.x, m.body.move.y)) {
                 do_move(c, m.body.move.x, m.body.move.y);
             }
         }},
        {merc_Envelope_reset_tag, CL_CMD_RESET, Stage::acting, true,
         [](Connection &c, const merc_Envelope &) { do_reset(c); }},
        {merc_Envelope_use_tag, CL_CMD_USE, Stage::acting, true,
         [](Connection &c, const merc_Envelope &m) {
             if (fits(m.body.use.x, m.body.use.y)) {
                 do_use(c, m.body.use.x, m.body.use.y);
             }
         }},
        {merc_Envelope_exit_tag, CL_CMD_EXIT, Stage::acting, true,
         [](Connection &c, const merc_Envelope &) { do_exit(c); }},
};

const MessageRow *find_message_row(pb_size_t tag)
{
    for (const MessageRow &row : message_rows) {
        if (row.tag == tag) {
            return &row;
        }
    }
    return nullptr;
}

} // namespace

void CommandParser::run(Connection &c) const
{
    const Row *row = find_row(c.inbuf[0]);

    game().command_stats.count(c.inbuf[0]);

    run_stages(c, {row != nullptr, row ? row->stage : Stage::playing, row ? row->activity : true}, c.inbuf[0],
               [&] { row->handler(c); });
}

void CommandParser::run_message(Connection &c, const unsigned char *payload, size_t len) const
{
    merc_Envelope message;

    if (c.state != LoginState::normal) { /* a playing connection keeps the form it logged in with */
        c.proto = true;
    }
    if (!envelope_decode(payload, len, message)) {
        plog(c.nr(), "Sent a message that is not valid");
        game().login.log_out(Character(0), c.nr(), LO_PARAMS);
        return;
    }
    game().command_stats.count(CL_PROTO);

    if (message.which_body == merc_Envelope_hello_tag && c.state != LoginState::normal && c.state != LoginState::exit) {
        game().login.hello(c, message.body.hello);
    } else if (message.which_body == merc_Envelope_challenge_answer_tag) {
        game().login.answer_message(c, message.body.challenge_answer.answer);
    } else if (const MessageRow *row = find_message_row(message.which_body)) {
        game().command_stats.count(row->code);
        run_stages(c, {true, row->stage, row->activity}, row->code, [&] { row->handler(c, message); });
    } else {
        plog(c.nr(), "Unknown message %d in state %d", (int)message.which_body, (int)c.state);
    }
}

void CommandParser::read_input(Connection &c) const
{
    for (;;) {
        if (c.in_len > 0 && c.inbuf[0] == CL_PROTO) { /* a framed message */
            int size = envelope_frame_size(c.inbuf, c.in_len);

            if (size < 0) {
                plog(c.nr(), "Sent a message that is too long");
                game().login.log_out(Character(0), c.nr(), LO_PARAMS);
                c.in_len = 0;
                return;
            }
            if (size == 0 || size > c.in_len) {
                return;
            }
            run_message(c, c.inbuf + ENVELOPE_HEADER, size - ENVELOPE_HEADER);
            c.in_len -= size;
            memmove(c.inbuf, c.inbuf + size, 256 - size);
        } else if (c.in_len >= 16) {
            run(c);
            c.in_len -= 16;
            memmove(c.inbuf, c.inbuf + 16, 240);
        } else {
            return;
        }
    }
}
