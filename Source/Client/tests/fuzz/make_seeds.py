#!/usr/bin/env python3
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

"""Seeds for the server-packet fuzzer (tests/fuzz/fuzz_packets.cpp, make fuzz).

  make_seeds.py CAPTURE OUTDIR [MAX]

Writes one seed per tick of the recorded session (tests/session/capture.bin:
records "#<slot> <len>\\n" + bytes, what the server sent to each scripted
player), decompressed: the bytes tick_do() parses, and one filled-in framed message of every kind. The login before
the ticks (framed messages up to the LoginResult, or 16-byte packets ending with
SV_NEWPLAYER or SV_LOGIN_OK) is skipped;
a connection's ticks end where the stream stops making sense, and the next
login is looked for from there. Also one 16-byte packet
for every command byte (the rest zero). MAX (default 400) limits the tick
seeds, taken evenly from the whole session.
"""
import os
import sys
import zlib

SV_NEWPLAYER, SV_LOGIN_OK = 2, 34  # core/common.h
SV_PROTO = 127  # Common/protocol_codes.h: a framed message (marker, u16 length, an encoded Envelope)
LOGIN_RESULT = 4  # its Envelope tag


def varint(n):
    out = bytearray()
    n &= (1 << 64) - 1
    while True:
        b = n & 0x7f
        n >>= 7
        out.append(b | (0x80 if n else 0))
        if not n:
            return bytes(out)


def field(num, value):
    """a varint field, or a length-delimited one for bytes"""
    if isinstance(value, (bytes, bytearray)):
        return varint(num << 3 | 2) + varint(len(value)) + bytes(value)
    return varint(num << 3) + varint(value)


def message(tag, body=b''):
    """a framed server message: its Envelope tag and the encoded body"""
    payload = field(tag, body)
    return bytes([SV_PROTO]) + len(payload).to_bytes(2, 'little') + payload


def message_seeds():
    """one of every framed server message, filled in (what the client's sv_message applies)"""
    packed = lambda num, values: field(num, b''.join(varint(v) for v in values))
    tile_full = (field(1, 700) + field(2, 1234) + field(3, 0x80000001) + field(4, 0xffffffff) + field(5, 77) +
                 field(6, 3) + field(7, field(1, 777) + field(2, 3) + field(3, 99)) +
                 field(8, field(1, 1344) + field(2, 28339) + field(3, 25)) + field(9, 90) + field(11, 15) +
                 field(26, 1242) + field(27, field(1, 16554) + field(2, 31) + field(3, 16)) + field(28, 5) + field(29, 39))
    return {
        'log': message(26, field(1, 2) + field(2, b'Hello there.\n')),
        'log_more': message(26, field(1, 1) + field(2, b'a' * 120) + field(3, 1)),
        'look_at': message(27, packed(1, [0, 0, 1525, 0, 0, 0, 0, 0, 1500, 0, 0, 0, 0, 0]) + field(2, 5072) +
                           field(3, 1000) + field(4, 50) + field(5, 50) + field(6, 50) + field(7, 10) +
                           field(8, 50) + field(9, 50) + field(10, 1344) + field(11, 1) + field(12, 28339) +
                           field(13, b'Litan') + field(14, 0) + field(15, 1) + field(16, 99)),
        'look_at_many': message(27, packed(1, [35] * 14) + field(10, 0x7fff) + field(13, b'x' * 15)),
        'look_slots': message(28, field(1, 48) + b''.join(field(2, field(1, 100 + n) + field(2, 1000 + n))
                                                          for n in range(12))),
        'look_slots_far': message(28, field(1, 61) + field(2, field(1, 5)) + field(2, field(1, 6))),
        'char_name': message(29, field(1, b'Litan') + field(2, 2)),
        'char_mode': message(30, field(1, 2)),
        'stats_skill': message(31, field(1, 1) + b''.join(
            field(2, field(1, n) + packed(2, [10, 0, 5, 1, 2, 3])) for n in range(10))),
        'stats_attrib': message(31, field(1, 0) + field(2, field(1, 4) + packed(2, [90, 5, 7, 255, 1, 2]))),
        'stats_hp': message(31, field(1, 2) + field(2, field(1, 0) + packed(2, [100, 65535, 7, 3, 1, 2]))),
        'stats_short': message(31, field(1, 1) + field(2, field(1, 3) + packed(2, [1, 2]))),
        'slots_backpack': message(32, field(1, 0) + b''.join(
            field(2, field(1, n) + field(2, 4000 + n) + field(3, 2)) for n in range(16))),
        'slots_worn': message(32, field(1, 1) + field(2, field(1, 19) + field(2, 3) + field(3, 4))),
        'slots_spell': message(32, field(1, 2) + field(2, field(1, 19) + field(2, 3) + field(3, 16))),
        'slots_far': message(32, field(1, 2) + field(2, field(1, 4000000000) + field(2, 1))),
        'hand': message(33, field(1, 121) + field(2, 0)),
        'status': message(34, field(1, 100) + field(2, 90) + field(3, 80) + field(4, 3) + field(5, 12) +
                          field(6, field(1, 5) + field(2, 600) + field(3, 7)) +
                          field(7, field(1, 99999) + field(2, 12) + field(3, 7)) +
                          field(8, b''.join(field(n + 1, 1000 * n + 7) for n in range(6)))),
        'sound': message(35, field(1, 7) + field(2, 4294966000) + field(3, 1000)),
        'tiles': message(36, field(1, tile_full) + field(1, field(1, 1) + field(19, 9))),
        'tile_lights': message(49, packed(1, [3, 2, 0x4f, 0, 1, 7, 4000, 88, 255])),
        'tile_lights_far': message(49, packed(1, [4095, 2, 1, 1, 4294967295, 1])),
        'tiles_far': message(36, field(1, field(1, 4000000000) + field(2, 1))),
        'scroll': message(37, field(1, 7)),
        'scroll_bad': message(37, field(1, 99)),
        'quest_mark': message(36, field(1, field(1, 700) + field(8, field(1, 1344)) + field(30, 4))),
        'quest_list': message(43, field(1, 1344) + field(2, b'Jamil') + b''.join(
            field(3, field(1, n) + field(2, b'x' * 40) + field(3, 99) + field(4, n)) for n in range(16))),
        'quest_list_none': message(43, field(1, 1344)),
        'quest_page': message(44, field(1, 7) + field(2, 1344) + field(3, b'Jamil') + field(4, b'Rats') + field(5, 999) +
                              field(6, 4) + b''.join(field(7, field(1, b'Killed') + field(2, 4294967295) + field(3, 0))
                                                     for n in range(8))) +
                      message(45, field(1, 7) + b''.join(
                          field(2, field(1, n) + field(2, 4294967295) + field(3, b'Potion') + field(4, 4294967295) +
                                field(5, n & 1)) for n in range(8))) +
                      message(46, field(1, 7) + field(2, b'a b\n\n' * 80) + field(3, 1)) +
                      message(46, field(1, 7) + field(2, b'y' * 500)),
        'quest_log_entry': message(47, field(1, 7) + field(3, b'Rats') + field(4, 999) + field(5, 1) +
                                   field(6, field(1, b'Killed') + field(2, 3) + field(3, 8))) +
                           message(47, field(1, 7) + field(2, 1)),
        'sprite_names': message(51, field(1, field(1, 9) + field(2, b'ground/grass.2')) +
                                field(1, field(1, 9) + field(2, b'characters/ghost')) +
                                field(1, field(1, 65535) + field(2, b'things/gone')) +
                                field(1, field(1, 4294967295) + field(2, b'x' * 63))) +
                        message(36, field(1, field(1, 700) + field(2, 9) + field(7, field(1, 9)) + field(5, 65535))),
        'sprite_names_many': message(51, b''.join(field(1, field(1, n + 1)) for n in range(24))),
        'origin': message(38, field(1, 4294967293) + field(2, 700)),
    }


def streams(capture):
    data, pos, out = open(capture, 'rb').read(), 0, {}
    while pos < len(data):
        end = data.index(b'\n', pos)
        slot, length = data[pos + 1:end].split()
        start = end + 1
        out.setdefault(int(slot), bytearray()).extend(data[start:start + int(length)])
        pos = start + int(length)
    return out


def ticks(stream):
    """every tick of every connection in one slot's stream"""
    pos = 0
    while pos + 16 <= len(stream):
        while pos + 16 <= len(stream):  # a connection's login: framed messages up to its result, or 16-byte packets
            kind = stream[pos]
            if kind == SV_PROTO:
                size = 3 + (stream[pos + 1] | stream[pos + 2] << 8)
                done = stream[pos + 3] >> 3 == LOGIN_RESULT
                pos += size
                if done:
                    break
                continue
            pos += 16
            if kind in (SV_NEWPLAYER, SV_LOGIN_OK):
                break
        else:
            return
        z = zlib.decompressobj()
        while pos + 2 <= len(stream):  # its ticks, until they stop making sense (the next login)
            head = stream[pos] | stream[pos + 1] << 8
            length = head & 0x7fff
            if length < 2 or pos + length > len(stream):
                break
            body = bytes(stream[pos + 2:pos + length])
            if head & 0x8000:
                try:
                    body = z.decompress(body)
                except zlib.error:
                    break
            pos += length
            if body:
                yield body


def main():
    capture, outdir = sys.argv[1], sys.argv[2]
    limit = int(sys.argv[3]) if len(sys.argv) > 3 else 400
    os.makedirs(outdir, exist_ok=True)
    all_ticks = [t for s in streams(capture).values() for t in ticks(s)]
    step = max(1, len(all_ticks) // limit)
    for n, t in enumerate(all_ticks[::step][:limit]):
        open(os.path.join(outdir, 'tick%04d' % n), 'wb').write(t)
    for c in range(256):
        open(os.path.join(outdir, 'cmd%03d' % c), 'wb').write(bytes([c]) + bytes(15))
    messages = message_seeds()
    for name, data in messages.items():
        open(os.path.join(outdir, 'msg_' + name), 'wb').write(data)
    print('make_seeds: %d of %d ticks, 256 packets, %d messages' %
          (min(limit, len(all_ticks[::step])), len(all_ticks), len(messages)))


main()
