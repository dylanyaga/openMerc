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
 * A look at a character, a shop, a body or the depot as framed messages: the
 * LookAt (what SV_LOOK1-5 carried) and the slots of the window (SV_LOOK6).
 * The players who logged in with the 16-byte login still get the packets.
 */
#ifndef OPENMERC_LOOK_MESSAGE_H
#define OPENMERC_LOOK_MESSAGE_H

#include "Common/proto/gen/merc.pb.h"

/* the player's connection speaks the framed messages */
bool look_is_framed(int nr);

/* one LookAt, then `count` slots from slot 0 in messages of up to 12 */
void send_look_message(int nr, const merc_LookAt &look);
void send_look_slots(int nr, const unsigned short *sprite, const unsigned *price, int count);

#endif
