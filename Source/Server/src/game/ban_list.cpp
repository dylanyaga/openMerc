/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include <vector>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "game/ban_list.h"
#include "core/server.h"
#include "core/helper.h"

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
