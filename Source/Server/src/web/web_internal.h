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
 * Between the web port's parts (admin_web.cpp, admin_editor.cpp); not for game code.
 */
#ifndef OPENMERC_WEB_INTERNAL_H
#define OPENMERC_WEB_INTERNAL_H

namespace httplib {
class Server;
} // namespace httplib

/* the admin editors' routes (admin_editor.cpp; AdminSessions::setup adds them) */
void admin_editor_setup(httplib::Server &server);

#endif
