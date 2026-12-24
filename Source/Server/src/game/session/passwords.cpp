/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include <crypt.h>
#include <string.h>
#include <unistd.h>

#include "core/server.h"
#include "game/session/passwords.h"

namespace {

bool random_bytes(void *buf, size_t size)
{
    if (!game().clock.simulated()) {
        return getentropy(buf, size) == 0;
    }
    for (size_t n = 0; n < size; n++) {
        static_cast<unsigned char *>(buf)[n] = (unsigned char)RANDOM(256);
    }
    return true;
}

} // namespace

std::string hash_password(const char *text)
{
    static constexpr char letters[] = "./0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    unsigned char bytes[16];

    if (!random_bytes(bytes, sizeof(bytes))) {
        return "";
    }
    /* SHA-512: a few milliseconds, so that a login does not hold up the tick */
    std::string setting = "$6$";
    for (unsigned char b : bytes) {
        setting += letters[b & 63];
    }
    setting += '$';

    const char *hash = crypt(text, setting.c_str());
    return hash && hash[0] != '*' ? hash : "";
}

bool password_fits(const char *text, const char *hash)
{
    if (!*hash) {
        return false;
    }
    const char *res = crypt(text, hash);
    return res && res[0] != '*' && strcmp(res, hash) == 0;
}

bool make_login_keys(Character c)
{
    unsigned int keys[2];

    if (!random_bytes(keys, sizeof(keys))) {
        return false;
    }
    c->pass1 = keys[0] & 0x7fffffff; /* same range as random() */
    c->pass2 = keys[1] & 0x7fffffff;
    return true;
}
