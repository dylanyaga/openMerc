# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

"""Prints what the scripted players of a simulation were told: the text lines
of a --capture file, with the slot and the frame (tick) they came in.

  python3 tests/golden/capture_text.py capture.bin [--all]

--all also lists every packet type per frame. Useful while writing a golden
script (does the player get where the script thinks?) and to see how two
runs' output differs: diff the text of both captures.

The capture holds, per slot, "#<slot> <len>\\n" and the bytes the server sent:
16-byte packets until SV_NEWPLAYER or SV_LOGIN_OK, then frames (2-byte length, bit 15 =
zlib-compressed, one zlib stream per connection) of variable-length packets
(the lengths as the client's sv_cmd() in Source/Client/src/net/protocol.c).
"""
import struct
import sys
import zlib

SV_CHALLENGE, SV_NEWPLAYER, SV_LOGIN_OK, SV_EXIT, SV_TICK, SV_LOG0, SV_IGNORE, SV_SETMAP = 1, 2, 34, 48, 27, 52, 73, 128
FIXED = {6: 2, 7: 8, 8: 8, 12: 13, 13: 13, 14: 13, 20: 3, 69: 3, 70: 3, 71: 2, 21: 13, 22: 13, 23: 9, 24: 9,
         46: 9, 25: 5, 44: 5, 27: 2, 30: 1, 31: 1, 32: 1, 33: 1, 35: 1, 36: 1, 37: 1, 38: 1, 42: 13, 47: 13,
         56: 5, 72: 9}
SIXTEEN = {3, 4, 5, 52, 53, 54, 55, 29, 39, 40, 41, 50, 51, 48}  # (and the MOD lines, the login packets)
SETMAP3 = {45: 26, 66: 0, 67: 2, 68: 6}


def setmap_len(buf, i):
    off = buf[i] & 0x7f
    flags = buf[i + 1]
    p = 2 if off else 4
    for bit, size in ((1, 2), (2, 4), (4, 4), (8, 2), (16, 1), (32, 4), (64, 5), (128, 1)):
        if flags & bit:
            p += size
    return p


def packets(buf):
    """(type, bytes) of one frame's packets"""
    i = 0
    while i < len(buf):
        t = buf[i]
        if t & SV_SETMAP:
            n = setmap_len(buf, i)
        elif t in SETMAP3:
            n = 3 + (SETMAP3[t] // 2)
        elif t in FIXED:
            n = FIXED[t]
        elif t == SV_IGNORE:
            n = struct.unpack_from("<I", buf, i + 1)[0]
        else:
            n = 16
        yield t, buf[i:i + n]
        i += n


class Slot:
    def __init__(self, nr):
        self.nr = nr
        self.data = b""
        self.framed = False
        self.exited = False
        self.z = None
        self.frame = 0
        self.text = ["", "", "", ""]


def run(path, show_all):
    raw = open(path, "rb").read()
    slots = {}
    i = 0
    while i < len(raw):
        nl = raw.index(b"\n", i)
        slot, length = (int(x) for x in raw[i + 1:nl].split())
        s = slots.setdefault(slot, Slot(slot))
        s.data += raw[nl + 1:nl + 1 + length]
        i = nl + 1 + length
        parse(s, show_all)


def say(s, font, text):
    print("slot %d frame %6d [%d] %s" % (s.nr, s.frame, font, text))


def parse(s, show_all):
    while True:
        if not s.framed:
            if len(s.data) < 16:
                return
            pkt, s.data = s.data[:16], s.data[16:]
            if pkt[0] == SV_LOGIN_OK:
                say(s, 0, "<login ok>")
            elif pkt[0] == SV_NEWPLAYER:
                cn, p1, p2 = struct.unpack_from("<III", pkt, 1)
                say(s, 0, "<new player: cn %d, pass1 0x%08x, pass2 0x%08x>" % (cn, p1, p2))
            else:
                continue
            # the frames start after either
            s.framed = True
            s.exited = False
            s.z = zlib.decompressobj()
            s.frame = 0
            continue
        if len(s.data) < 2:
            return
        if s.exited and s.data[0] == SV_CHALLENGE:
            # the capture doesn't mark connections: after SV_EXIT, a challenge
            # is the next connection's first packet
            s.framed = s.exited = False
            continue
        hdr = struct.unpack_from("<H", s.data)[0]
        size = (hdr & 0x7fff) - 2
        if len(s.data) < 2 + size:
            return
        body = s.data[2:2 + size]
        if hdr & 0x8000:
            try:
                body = s.z.decompress(body)
            except zlib.error:
                if not s.exited:
                    raise
                # the capture doesn't mark connections: after SV_EXIT, what
                # isn't a frame of the old stream is the next connection
                s.framed = s.exited = False
                continue
        s.data = s.data[2 + size:]
        s.frame += 1
        kinds = []
        for t, p in packets(body):
            kinds.append(t)
            if SV_LOG0 <= t <= SV_LOG0 + 3:
                font = t - SV_LOG0
                s.text[font] += p[1:16].decode("latin-1")
                if "\n" in s.text[font]:
                    line, _, _ = s.text[font].partition("\n")
                    say(s, font, line.rstrip("\0"))
                    s.text[font] = ""
            elif t == SV_EXIT:
                say(s, 0, "<exit %d>" % struct.unpack_from("<I", p, 1)[0])
                s.exited = True
        if show_all and kinds:
            say(s, 9, "packets " + " ".join(str(k) for k in kinds))


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    run(sys.argv[1], "--all" in sys.argv[2:])
