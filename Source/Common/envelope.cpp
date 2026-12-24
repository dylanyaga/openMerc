/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "Common/envelope.h"

#include "Common/packet.h"
#include <pb_decode.h>
#include <pb_encode.h>

size_t envelope_encode(const merc_Envelope &message, uint8_t marker, uint8_t *out, size_t cap)
{
    if (cap < ENVELOPE_HEADER) {
        return 0;
    }
    size_t room = cap - ENVELOPE_HEADER;
    if (room > ENVELOPE_MAX) {
        room = ENVELOPE_MAX;
    }
    pb_ostream_t stream = pb_ostream_from_buffer(out + ENVELOPE_HEADER, room);
    if (!pb_encode(&stream, merc_Envelope_fields, &message)) {
        return 0;
    }
    out[0] = marker;
    put_u16(out + 1, (uint16_t)stream.bytes_written);
    return ENVELOPE_HEADER + stream.bytes_written;
}

size_t envelope_of_body(uint32_t tag, const uint8_t *body, size_t len, uint8_t marker, uint8_t *out, size_t cap)
{
    if (cap < ENVELOPE_HEADER || len > ENVELOPE_BODY_MAX) {
        return 0;
    }
    pb_ostream_t stream = pb_ostream_from_buffer(out + ENVELOPE_HEADER, cap - ENVELOPE_HEADER);
    if (!pb_encode_tag(&stream, PB_WT_STRING, tag) || !pb_encode_string(&stream, body, len)) {
        return 0;
    }
    out[0] = marker;
    put_u16(out + 1, (uint16_t)stream.bytes_written);
    return ENVELOPE_HEADER + stream.bytes_written;
}

bool envelope_decode(const uint8_t *payload, size_t len, merc_Envelope &message)
{
    message = merc_Envelope_init_zero;
    pb_istream_t stream = pb_istream_from_buffer(payload, len);
    return pb_decode(&stream, merc_Envelope_fields, &message);
}

int envelope_frame_size(const uint8_t *data, size_t have)
{
    if (have < ENVELOPE_HEADER) {
        return 0;
    }
    size_t len = get_u16(data + 1);
    if (len > ENVELOPE_MAX) {
        return -1;
    }
    return (int)(ENVELOPE_HEADER + len);
}
