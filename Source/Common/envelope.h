/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

// The framing of the protocol-buffers messages (Common/proto/merc.proto), the
// same on both sides: a marker byte (SV_PROTO from the server, CL_PROTO from
// the client), a little-endian u16 length, then that many bytes of one encoded
// Envelope.

#ifndef MERC_COMMON_ENVELOPE_H
#define MERC_COMMON_ENVELOPE_H

#include <string.h>
#include <stddef.h>
#include <stdint.h>

#include "Common/proto/gen/merc.pb.h"

constexpr size_t ENVELOPE_HEADER = 3; // marker + u16 length
constexpr size_t ENVELOPE_MAX =
        1024; // the longest payload, in both directions: the server's input buffer holds a header and one payload

// Writes marker, length and the encoded message into out (cap bytes). Returns
// the number of bytes written, or 0 when the message does not fit
// ENVELOPE_MAX or cap.
size_t envelope_encode(const merc_Envelope &message, uint8_t marker, uint8_t *out, size_t cap);

// The same for a body that is encoded already: tag is its field in Envelope (merc_Envelope_..._tag), at most
// ENVELOPE_BODY_MAX bytes.
constexpr size_t ENVELOPE_BODY_MAX = ENVELOPE_MAX - 4; // the field's number and the length, two bytes each at most
size_t envelope_of_body(uint32_t tag, const uint8_t *body, size_t len, uint8_t marker, uint8_t *out, size_t cap);

// Reads one Envelope from exactly len payload bytes (no header). False when
// the bytes are not a valid message of this schema; message is then unusable.
bool envelope_decode(const uint8_t *payload, size_t len, merc_Envelope &message);

// The framing alone: how many bytes the message at the start of data takes
// (header included). 0 = more bytes are needed to know; -1 = a length that
// can never be valid (longer than ENVELOPE_MAX).
int envelope_frame_size(const uint8_t *data, size_t have);

/* a field of an enum type as the number that arrived: nanopb stores whatever
   was sent, and reading a value the enum does not name through its type is
   undefined (the sanitizers report it) */
template <class E> inline int sent_value(const E &field)
{
    int v;

    memcpy(&v, &field, sizeof(v));
    return v;
}

#endif
