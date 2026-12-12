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
 * The first byte of every message in either direction: a framed message
 * (Common/envelope.h): this marker, a u16 length, then the encoded Envelope.
 * SV_PROTO goes from the server to the client, CL_PROTO the other way.
 */
#ifndef OPENMERC_COMMON_PROTOCOL_CODES_H
#define OPENMERC_COMMON_PROTOCOL_CODES_H

#include <cstdint>

enum ClientMarker : uint8_t {
    CL_PROTO = 254,
};

enum ServerMarker : uint8_t {
    SV_PROTO = 127,
};

#endif
