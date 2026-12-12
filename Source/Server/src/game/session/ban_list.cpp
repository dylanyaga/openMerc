/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include <vector>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "game/session/ban_list.h"
#include "core/server.h"
#include "core/helper.h"
#include "app/game.h"
#include "app/game_log.h"
#include "storage/storage.h"

bool BanList::is_banned(int addr) const
{
    int n;

    for (n = 0; n < max_; n++) {
        if ((list_[n].addr & 0x00ffffff) == (addr & 0x00ffffff)) {
            return true;
        }
    }

    return false;
}

int BanList::add(const char *creator, const char *victim, unsigned int addr)
{
    int n;

    for (n = 0; n < max_; n++) {
        if (list_[n].addr && (list_[n].addr & 0x00ffffff) == (addr & 0x00ffffff)) {
            return 0;
        }
    }
    for (n = 0; n < max_ && list_[n].addr; n++) {
    }
    if (n + 1 >= MAXBAN) {
        return -1;
    }
    set(n, creator, victim, addr);
    return 1;
}

void BanList::set(int n, const char *creator, const char *victim, unsigned int addr)
{
    snprintf(list_[n].creator, sizeof(list_[n].creator), "%s", creator);
    snprintf(list_[n].victim, sizeof(list_[n].victim), "%s", victim);
    list_[n].addr = addr;
    if (n >= max_) {
        max_ = n + 1;
    }
}

void BanList::clear(void)
{
    memset(list_, 0, sizeof(list_));
    max_ = 0;
}

bool BanList::read_old_file(void)
{
    int handle;

    handle = open("banlist.dat", O_RDONLY);
    if (handle == -1) {
        return false;
    }

    xread(handle, &max_, sizeof(max_));
    xread(handle, list_, sizeof(list_));

    close(handle);

    return true;
}

std::vector<unsigned char> BanList::bytes(void) const
{
    std::vector<unsigned char> out(sizeof(int) + sizeof(list_));

    memcpy(out.data(), &max_, sizeof(int));
    memcpy(out.data() + sizeof(int), list_, sizeof(list_));
    return out;
}

/* ---- the god commands that change the list (they tell a god character) ---- */

static int god_add_single_ban(Character cn, Character co, unsigned int addr)
{
    BanList &bans = game().bans;
    int n;

    for (n = 0; n < bans.size(); n++) {
        if ((bans.at(n).addr & 0x00ffffff) == (addr & 0x00ffffff)) {
            cn.log(2, "%s is already banned\n", co->name);
            return 1;
        }
    }
    for (n = 0; n < bans.size(); n++) {
        if (!bans.at(n).addr) {
            break;
        }
    }
    if (n + 1 == MAXBAN) {
        cn.log(2, "Sorry, ban list is full.\n");
        return 1;
    }
    bans.set(n, cn->name, co->name, addr);

    cn.log(2, "Banned %s (%d.%d.%d.%d)\n", co->name, addr & 255, (addr >> 8) & 255, (addr >> 16) & 255, addr >> 24);

    return 1;
}

void god_add_ban(Character cn, Character co)
{
    int n;

    for (n = 80; n < 90; n++) {
        if (co->data[n]) {
            if (!god_add_single_ban(cn, co, co->data[n])) {
                break;
            }
        }
    }

    chlog(cn.nr(), "IMP: banned %s (%d)", co->name, co.nr());

    storage().save_bans();
}

void god_del_ban(Character cn, int nr)
{
    BanList &bans = game().bans;

    if (nr > bans.size() || !bans.at(nr).addr) {
        cn.log(2, "Number out of bounds.\n");
        return;
    }
    bans.unban(nr);
    cn.log(2, "Done.\n");

    storage().save_bans();
}

void god_list_ban(Character cn)
{
    const BanList &bans = game().bans;
    int n;

    for (n = 0; n < bans.size(); n++) {
        const struct ban &b = bans.at(n);

        if (!b.addr) {
            continue;
        }
        cn.log(2, "%03d: %-10.10s %d.%d.%d.%d (%s)\n", n, b.victim, b.addr & 255, (b.addr >> 8) & 255,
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
        if (!Character(co)->data[n]) {
            continue;
        }
        r = game().bans.add(creator, Character(co)->name, (unsigned int)Character(co)->data[n]);
        if (r < 0) {
            msg += "The ban list is full. ";
            break;
        }
        if (r > 0) {
            msg += "Banned " + ban_addr_str((unsigned int)Character(co)->data[n]) + " (class C). ";
            added++;
        }
    }
    if (!added && msg.empty()) {
        msg = std::string(Character(co)->name) + ": no new networks to ban (none known, or all banned already).";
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
