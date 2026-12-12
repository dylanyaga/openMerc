#!/usr/bin/env python3
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

"""Seeds for the server fuzz targets (make fuzz FUZZ_TARGET=...).

  make_seeds.py client|login OUTDIR

An input is one set-up byte followed by 16-byte client packets.
client: the set-up byte picks Litan's role (0..5); one packet of every
        command byte per role, the rest zero.
login:  the set-up byte's bits turn on the player cap and the ban; the
        packet sequences a real client sends (new character, login of an
        existing one, with and without a password) plus each command byte
        alone. A challenge answer of 0 and a login with pass1 = pass2 = 0
        are filled in by the harness (fuzz_login.cpp).
"""
import os
import struct
import sys

CL_NEWLOGIN, CL_LOGIN, CL_CHALLENGE, CL_CMD_UNIQUE, CL_PASSWD = 1, 2, 3, 32, 33  # src/net/client.h
VERSION = 0x020E07  # src/core/gendefs.h
CT_MERCENARY_M = 2  # race the client sends for a new male mercenary


def packet(kind, *fields):
    """a 16-byte packet: kind, then little-endian u32 fields"""
    body = bytes([kind]) + b''.join(struct.pack('<I', f & 0xffffffff) for f in fields)
    return (body + bytes(16))[:16]


def text_packet(kind, text):
    return (bytes([kind]) + text.encode() + bytes(16))[:16]


def write(outdir, name, data):
    with open(os.path.join(outdir, name), 'wb') as f:
        f.write(data)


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
    if isinstance(value, (bytes, bytearray)):
        return varint(num << 3 | 2) + varint(len(value)) + bytes(value)
    return varint(num << 3) + varint(value)


def command(tag, body=b''):
    """a client message as the fuzzer reads it: a length byte, then the encoded Envelope"""
    payload = field(tag, body)
    return bytes([len(payload)]) + payload


def client_messages():
    """every client message (Common/proto/merc.proto's Envelope tags 5-25), plain and at the edges"""
    xy = lambda x, y: field(1, x) + field(2, y)
    return {
        'move': command(5, xy(588, 503)),
        'pickup': command(6, xy(589, 503)),
        'drop': command(7, xy(589, 504)),
        'use': command(8, xy(590, 503)),
        'turn': command(9, xy(587, 503)),
        'look_item': command(10, xy(588, 502)),
        'attack': command(11, field(1, 1)),
        'give': command(12, field(1, 1)),
        'look': command(13, field(1, 1344)),
        'look_depot': command(13, field(1, 1344) + field(2, 1)),
        'auto_look': command(14, field(1, 1) + field(2, 1)),
        'mode': command(15, field(1, 2)),
        'reset': command(16),
        'exit': command(17),
        'tick_reply': command(18, field(1, 4800)),
        'inv': command(19, field(1, 0) + field(2, 5) + field(3, 0)),
        'inv_worn': command(19, field(1, 1) + field(2, 3)),
        'inv_use': command(19, field(1, 6) + field(2, 3) + field(3, 1)),
        'inv_look': command(20, field(1, 4)),
        'shop': command(21, field(1, 1) + field(3, 5)),
        'shop_depot': command(21, field(1, 1344) + field(2, 1) + field(3, 7)),
        'stat': command(22, field(1, 3) + field(2, 2)),
        'stat_skill': command(22, field(1, 12) + field(2, 99)),
        'skill': command(23, field(1, 5) + field(2, 1)),
        'say': command(24, field(1, b'Hello there!')),
        'say_command': command(24, field(1, b'#help')),
        'say_long': command(24, field(1, b'a' * 120)),
        'user_data': command(25, field(1, b'Zorbazan') + field(2, b'Zorbazan is a person of some note.')),
        'user_data_long': command(25, field(1, b'n' * 78) + field(2, b'd' * 156)),
        'huge_numbers': command(5, xy(4000000000, 4000000000)),
        'huge_cn': command(11, field(1, 4000000000)) + command(13, field(1, 40000)),
        'unknown': command(60, field(1, 1)),
        'login_in_play': command(1, field(1, 1)),
    }


def client_seeds(outdir):
    for role in range(6):
        for cmd in list(range(34)) + [255]:
            write(outdir, 'r%dc%d' % (role, cmd), bytes([role, cmd]) + bytes(15))
        for name, data in client_messages().items():
            write(outdir, 'm%d_%s' % (role, name), bytes([0x80 | role]) + data)
        write(outdir, 'm%d_all' % role, bytes([0x80 | role]) + b''.join(client_messages().values()))


def login_seeds(outdir):
    unique = packet(CL_CMD_UNIQUE, 0, 0)
    answer = packet(CL_CHALLENGE, 0, VERSION, CT_MERCENARY_M)
    sequences = {
        'new': [packet(CL_NEWLOGIN), answer, unique],
        'new_passwd': [text_packet(CL_PASSWD, 'secret'), packet(CL_NEWLOGIN), answer, unique],
        'new_old_client': [packet(CL_NEWLOGIN), packet(CL_CHALLENGE, 0, 0x020000, 0)],
        'new_wrong_answer': [packet(CL_NEWLOGIN), packet(CL_CHALLENGE, 12345, VERSION, 0)],
        'login_dorun': [packet(CL_LOGIN, 1, 0, 0), answer, unique],
        'login_litan': [packet(CL_LOGIN, 1344, 0, 0), answer, unique],
        'login_npc': [packet(CL_LOGIN, 100, 0, 0), answer, unique],
        'login_empty_slot': [packet(CL_LOGIN, 8000, 0, 0), answer],
        'login_wrong_pass': [packet(CL_LOGIN, 1344, 1, 2), answer],
        'login_bad_cn': [packet(CL_LOGIN, 0x7fffffff, 0, 0), answer],
        'login_then_play': [packet(CL_LOGIN, 1344, 0, 0), answer, unique, packet(5, 0x00020002), packet(9, 0)],
    }
    for setup in range(4):
        for name, packets in sequences.items():
            write(outdir, '%s_%d' % (name, setup), bytes([setup]) + b''.join(packets))
    for cmd in list(range(34)) + [255]:
        write(outdir, 'cmd%d' % cmd, bytes([0, cmd]) + bytes(15))

    # the framed login (set-up bit 2): each piece is a length byte and an
    # encoded Envelope; Hello is oneof field 1 (protocol_version 1, new_character
    # 3, race 4, cn 5), ChallengeAnswer field 3 (an empty one: the harness fills it)
    def piece(env):
        return bytes([len(env)]) + env
    new_hello = piece(bytes([0x0a, 0x06, 0x08, 0x01, 0x18, 0x01, 0x20, 0x03]))
    old_hello = piece(bytes([0x0a, 0x04, 0x08, 0x01, 0x28, 0x01]))
    old_protocol = piece(bytes([0x0a, 0x04, 0x08, 0x00, 0x28, 0x01]))
    framed_answer = piece(bytes([0x1a, 0x00]))
    wrong_answer = piece(bytes([0x1a, 0x03, 0x08, 0xb9, 0x60]))
    framed = {
        'framed_new': [new_hello, framed_answer],
        'framed_login_dorun': [old_hello, framed_answer],
        'framed_old_protocol': [old_protocol, framed_answer],
        'framed_wrong_answer': [new_hello, wrong_answer],
        'framed_answer_first': [framed_answer, new_hello],
    }
    for setup in range(4, 8):
        for name, pieces in framed.items():
            write(outdir, '%s_%d' % (name, setup), bytes([setup]) + b''.join(pieces))


def main():
    target, outdir = sys.argv[1], sys.argv[2]
    os.makedirs(outdir, exist_ok=True)
    {'client': client_seeds, 'login': login_seeds}[target](outdir)


main()
