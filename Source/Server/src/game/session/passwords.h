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
 * Passwords and login keys. Only the crypt() hash of a password is kept
 * (character.passwd_hash), never what was typed. The login keys (pass1, pass2:
 * what the client's saved login holds) and the salts come from the system's
 * random source; a simulated run takes the game's own dice instead, so that
 * the same run gives the same world.
 */
#ifndef OPENMERC_PASSWORDS_H
#define OPENMERC_PASSWORDS_H

#include <string>

class Character;

/* the most characters of a password that count */
#define MAXPASSWORD 15

/* text's hash with a salt of its own, "" if the system cannot make one */
std::string hash_password(const char *text);
/* text is what hash (any form crypt() knows) was made from; an empty hash fits nothing */
bool password_fits(const char *text, const char *hash);
/* new login keys: the old ones no longer let anyone in; false (nothing changed) if there is no random source */
bool make_login_keys(Character c);

#endif
