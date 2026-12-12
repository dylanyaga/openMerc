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
 * Messages to groups of characters wherever they are: the staff, the imps,
 * the admins (staff and imps, minding who may know of an invisible
 * source), and announcements and cautions to every player. Messages to one
 * character are Character::log, messages around a place game().map.area_*
 * (game/session/messages.cpp has them all).
 *
 * Who counts as a player here: a character with a connection (its
 * `player`), and for announcements also the lord guards (CT_LGUARD; they
 * have no connection, so nothing reaches them).
 *
 * One Announcer belongs to the Game (game().announcer). It holds no state.
 */
#ifndef OPENMERC_ANNOUNCER_H
#define OPENMERC_ANNOUNCER_H

class Character; /* core/entity.h */

class Announcer {
  public:
    /* to every staff member, imp and usurper online, but not those who
	   turned staff messages off (CF_NOSTAFF) (was do_staff_log) */
    void staff(int font, const char *format, ...) const __attribute__((format(printf, 3, 4)));
    /* to every imp and usurper online (was do_imp_log) */
    void imps(int font, const char *format, ...) const __attribute__((format(printf, 3, 4)));
    /* to staff, imps and usurpers online, in font 2; when <source> is
	   invisible or hidden from #who, only to those of its invisibility
	   level or above (was do_admin_log) */
    void admins(Character source, const char *format, ...) const __attribute__((format(printf, 3, 4)));
    /* to every player, in font 2 (announce) / font 0 (caution); prefixed
	   "[author] " for those who may know who <source> is (a source of 0:
	   nobody); hidden from those below an invisible source's level; an
	   empty format says nothing (were do_announce / do_caution) */
    void announce(Character source, Character author, const char *format, ...) const
            __attribute__((format(printf, 4, 5)));
    void caution(Character source, Character author, const char *format, ...) const
            __attribute__((format(printf, 4, 5)));
};

#endif
