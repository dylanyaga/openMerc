#!/usr/bin/env python3
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

"""Scripted game client for the smoke test.

Speaks the original wire protocol (16-byte little-endian command packets,
length-prefixed zlib tick frames) the way the Windows client does:
new-character login, challenge/response, then receives ticks and answers
with CL_CMD_CTICK. Unused bytes of a 16-byte packet are uninitialised stack
memory in the original server too, so only the defined fields are checked;
over-wide writes into the packet buffers are caught by the ASan smoke run.
"""
import socket, struct, sys, time, zlib

CL_NEWLOGIN, CL_LOGIN, CL_CHALLENGE, CL_CMD_EXIT, CL_CMD_CTICK = 1, 2, 3, 31, 255
SV_CHALLENGE, SV_NEWPLAYER, SV_TICK, SV_LOGIN_OK, SV_MOD1 = 1, 2, 27, 34, 58
VERSION, MAXCHARS = 0x020E07, 8192

# copied from tick.cpp (svr_tick.c in the original; xcrypt key); trailing '\' in the C source are line continuations
SECRET = (
    "Ifhjf64hH8sa,-#39ddj843tvxcv0434dvsdc40G#34Trefc349534Y5#34trecerr943"
    "5#erZt#eA534#5erFtw#Trwec,9345mwrxm gerte-534lMIZDN(/dn8sfn8&DBDB/D&s"
    "8efnsd897)DDzD'D'D''Dofs,t0943-rg-gdfg-gdf.t,e95.34u.5retfrh.wretv.56"
    "9v4#asf.59m(D)/ND/DDLD;gd+dsa,fw9r,x  OD(98snfsfa"
).encode()
SECRET = SECRET + b"\0" * (256 - len(SECRET))


def xcrypt(val):
    res = 0
    for shift in (0, 8, 16, 24):
        res += SECRET[(val >> shift) & 255] << shift
    return (res ^ 0x5A7CE52E) & 0xFFFFFFFF


def fail(msg):
    print(f"smoke_client: FAIL - {msg}", file=sys.stderr)
    sys.exit(1)


class Conn:
    def __init__(self, port):
        deadline = time.time() + 60
        while True:
            try:
                self.s = socket.create_connection(("127.0.0.1", port), timeout=10)
                break
            except OSError:
                if time.time() > deadline:
                    fail(f"could not connect to port {port}")
                time.sleep(0.25)
        self.buf = b""

    def send(self, code, payload=b""):
        pkt = bytes([code]) + payload
        assert len(pkt) <= 16
        self.s.sendall(pkt + b"\0" * (16 - len(pkt)))

    def read(self, n):
        while len(self.buf) < n:
            chunk = self.s.recv(65536)
            if not chunk:
                fail("server closed the connection")
            self.buf += chunk
        out, self.buf = self.buf[:n], self.buf[n:]
        return out


def handshake(c, first_packet, first_payload=b""):
    """Send the opening packet, read SV_CHALLENGE + 8 x SV_MOD (raw), answer the challenge."""
    c.send(first_packet, first_payload)
    pkt = c.read(16)
    if pkt[0] != SV_CHALLENGE:
        fail(f"expected SV_CHALLENGE, got {pkt[0]}")
    challenge, = struct.unpack_from("<I", pkt, 1)
    for n in range(8):
        mod = c.read(16)
        if mod[0] != SV_MOD1 + n:
            fail(f"expected SV_MOD{n + 1}, got {mod[0]}")
    # challenge response: xcrypt(challenge), client version, race
    c.send(CL_CHALLENGE, struct.pack("<III", xcrypt(challenge), VERSION, 2))


TICKS_PER_SECOND = 18
# the most a session may take: only a hung server needs this long (a slow
# one, like the ASan build beside the unit tests, still gets there)
SESSION_TIMEOUT = 120


def tick_stream(c, seconds):
    """Read a session's tick frames (2-byte length, bit 15 = zlib), answering
    each with CL_CMD_CTICK: as many as the server sends in `seconds` at full
    speed, however long a busy machine takes to send them (a count, not a
    rate: the rate depends on the machine's load, not on the server)."""
    z = zlib.decompressobj()
    ticks = compressed = raw_bytes = 0
    want = int(seconds * TICKS_PER_SECOND)
    end = time.time() + SESSION_TIMEOUT
    while ticks < want:
        if time.time() > end:
            fail(f"only {ticks} of {want} tick frames in {SESSION_TIMEOUT}s: the server stopped sending")
        hdr, = struct.unpack("<H", c.read(2))
        length = (hdr & 0x7FFF) - 2
        if length < 0:
            fail(f"bad tick frame header 0x{hdr:04X}")
        data = c.read(length)
        if hdr & 0x8000:
            try:
                data = z.decompress(data)
            except zlib.error as e:
                fail(f"tick {ticks}: zlib stream corrupt: {e}")
            compressed += 1
        if ticks == 0 and (not data or data[0] != SV_TICK):
            fail(f"first tick frame does not start with SV_TICK: {data[:16].hex()}")
        raw_bytes += len(data)
        ticks += 1
        c.send(CL_CMD_CTICK, struct.pack("<I", ticks))

    if compressed == 0:
        fail("no compressed tick frames received")
    return ticks, compressed, raw_bytes


def main():
    port = int(sys.argv[1])
    seconds = float(sys.argv[2]) if len(sys.argv) > 2 else 5

    # session 1: create a new character
    c = Conn(port)
    handshake(c, CL_NEWLOGIN)
    pkt = c.read(16)
    if pkt[0] != SV_NEWPLAYER:
        fail(f"expected SV_NEWPLAYER, got {pkt[0]} (challenge rejected?)")
    cn, pass1, pass2 = struct.unpack_from("<III", pkt, 1)
    ver = pkt[13] | pkt[14] << 8 | pkt[15] << 16
    if not 0 < cn < MAXCHARS:
        fail(f"SV_NEWPLAYER character number out of range: {cn}")
    if ver != VERSION:
        fail(f"SV_NEWPLAYER version bytes 0x{ver:06X} != 0x{VERSION:06X}")
    t1 = tick_stream(c, seconds)
    c.send(CL_CMD_EXIT)
    c.s.close()
    print(f"smoke_client: new login OK - cn={cn}, {t1[0]} ticks ({t1[1]} compressed, {t1[2]} bytes decoded)")

    # session 2: log back in to the same character with its 32-bit passwords
    time.sleep(1)
    c = Conn(port)
    handshake(c, CL_LOGIN, struct.pack("<III", cn, pass1, pass2))
    pkt = c.read(16)
    if pkt[0] != SV_LOGIN_OK:
        fail(f"expected SV_LOGIN_OK on re-login, got {pkt[0]} (passwords not round-tripped?)")
    if struct.unpack_from("<I", pkt, 1)[0] != VERSION:
        fail(f"SV_LOGIN_OK payload wrong: {pkt.hex()}")
    t2 = tick_stream(c, seconds)
    c.send(CL_CMD_EXIT)
    c.s.close()
    print(f"smoke_client: re-login OK - cn={cn}, {t2[0]} ticks ({t2[1]} compressed, {t2[2]} bytes decoded)")


if __name__ == "__main__":
    main()
