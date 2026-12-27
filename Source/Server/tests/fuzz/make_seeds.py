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

An input is one set-up byte followed by pieces: a length byte and an encoded
Envelope (Common/proto/merc.proto).
client: the set-up byte picks Tomtane's role (0..5); one piece of every client
        message, and all of them in a row, per role.
login:  the set-up byte's bits turn on the player cap and the ban; the
        messages a real client sends (new character, login of an existing
        one) and refusals. A challenge answer of 0 and a Hello with
        pass1 = pass2 = 0 are filled in by the harness (fuzz_login.cpp).
"""
import os
import pathlib
import re
import sys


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
    """every client message (Common/proto/merc.proto's Envelope tags 5-25 and 41), plain and at the edges"""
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
        'look': command(13, field(1, 1352)),
        'look_depot': command(13, field(1, 1352) + field(2, 1)),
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
        'shop_depot': command(21, field(1, 1352) + field(2, 1) + field(3, 7)),
        'stat': command(22, field(1, 3) + field(2, 2)),
        'stat_skill': command(22, field(1, 12) + field(2, 99)),
        'skill': command(23, field(1, 5) + field(2, 1)),
        'say': command(24, field(1, b'Hello there!')),
        'say_command': command(24, field(1, b'#help')),
        'say_long': command(24, field(1, b'a' * 120)),
        'user_data': command(25, field(1, b'Zorbazan') + field(2, b'Zorbazan is a person of some note.')),
        'user_data_long': command(25, field(1, b'n' * 78) + field(2, b'd' * 156)),
        'describe_pack': command(41, field(1, 0) + field(2, 3) + field(7, 1)),
        'describe_depot': command(41, field(1, 3) + field(2, 0) + field(5, 1) + field(6, 1) + field(7, 2)),
        'describe_ground': command(41, field(1, 2) + field(3, 588) + field(4, 503) + field(7, 3)),
        'huge_numbers': command(5, xy(4000000000, 4000000000)),
        'huge_cn': command(11, field(1, 4000000000)) + command(13, field(1, 40000)),
        'unknown': command(60, field(1, 1)),
        'login_in_play': command(1, field(1, 1)),
    }


def client_seeds(outdir):
    for role in range(6):
        for name, data in client_messages().items():
            write(outdir, 'm%d_%s' % (role, name), bytes([role]) + data)
        write(outdir, 'm%d_all' % role, bytes([role]) + b''.join(client_messages().values()))


def login_seeds(outdir):
    # Hello is oneof field 1 (protocol_version 1, new_character 3, race 4, cn 5),
    # ChallengeAnswer field 3 (an empty one: the harness fills it)
    def piece(env):
        return bytes([len(env)]) + env
    proto = pathlib.Path(__file__).resolve().parents[3] / 'Common/proto/merc.proto'
    version = int(re.search(r'PROTOCOL_VERSION = (\d+);', proto.read_text())[1])  # another one is refused at once
    new_hello = piece(bytes([0x0a, 0x06, 0x08, version, 0x18, 0x01, 0x20, 0x03]))
    old_hello = piece(bytes([0x0a, 0x04, 0x08, version, 0x28, 0x01]))
    old_protocol = piece(bytes([0x0a, 0x04, 0x08, 0x00, 0x28, 0x01]))
    framed_answer = piece(bytes([0x1a, 0x00]))
    wrong_answer = piece(bytes([0x1a, 0x03, 0x08, 0xb9, 0x60]))
    sequences = {
        'new': [new_hello, framed_answer],
        'login_dorun': [old_hello, framed_answer],
        'old_protocol': [old_protocol, framed_answer],
        'wrong_answer': [new_hello, wrong_answer],
        'answer_first': [framed_answer, new_hello],
    }
    for setup in range(4):
        for name, pieces in sequences.items():
            write(outdir, '%s_%d' % (name, setup), bytes([setup]) + b''.join(pieces))


def main():
    target, outdir = sys.argv[1], sys.argv[2]
    os.makedirs(outdir, exist_ok=True)
    {'client': client_seeds, 'login': login_seeds}[target](outdir)


main()
