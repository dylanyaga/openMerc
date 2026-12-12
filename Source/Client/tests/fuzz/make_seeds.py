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

Writes one seed per tick of the recorded session (tests/screens/capture.bin:
records "#<slot> <len>\\n" + bytes, what the server sent to each scripted
player), decompressed: the bytes tick_do() parses. The login packets before
the ticks (16 bytes each, ending with SV_NEWPLAYER or SV_LOGIN_OK) are skipped;
a connection's ticks end where the stream stops making sense, and the next
login is looked for from there. Also one 16-byte packet
for every command byte (the rest zero). MAX (default 400) limits the tick
seeds, taken evenly from the whole session.
"""
import os
import sys
import zlib

SV_NEWPLAYER, SV_LOGIN_OK = 2, 34  # core/common.h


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
        while pos + 16 <= len(stream):  # a connection's login packets
            kind = stream[pos]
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
    print('make_seeds: %d of %d ticks, 256 packets' % (min(limit, len(all_ticks[::step])), len(all_ticks)))


main()
