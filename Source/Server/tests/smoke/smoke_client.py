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

Speaks the wire protocol the way the client does: framed messages (a marker
byte, a u16 length and a protobuf Envelope: Hello, Challenge,
ChallengeAnswer, LoginResult, TickReply, Exit) and length-prefixed zlib tick
frames. New-character login, challenge/response, then receives ticks and
answers each with a TickReply; over-wide writes into the packet buffers are
caught by the ASan smoke run.
"""
import pathlib, re, socket, struct, sys, time, zlib

CL_PROTO, SV_PROTO = 254, 127
VERSION, MAXCHARS = 0x021000, 8192
STATUS_OK, STATUS_NEW_CHARACTER = 1, 2
PROTO = pathlib.Path(__file__).resolve().parents[3] / "Common/proto/merc.proto"
PROTOCOL = int(re.search(r"PROTOCOL_VERSION = (\d+);", PROTO.read_text())[1])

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


def varint(n):
    out = bytearray()
    while True:
        b = n & 0x7F
        n >>= 7
        out.append(b | (0x80 if n else 0))
        if not n:
            return bytes(out)


def field(num, value):
    if isinstance(value, (bytes, bytearray)):
        return varint(num << 3 | 2) + varint(len(value)) + bytes(value)
    return varint(num << 3) + varint(value)


def envelope(tag, body=b""):
    """a message as it goes on the wire: CL_PROTO, u16 length, the Envelope"""
    payload = field(tag, body)
    return bytes([CL_PROTO]) + struct.pack("<H", len(payload)) + payload


def parse(data):
    """the fields of an encoded message as {number: value} (varints and bytes)"""
    out, at = {}, 0
    while at < len(data):
        key, at = read_varint(data, at)
        if key & 7 == 0:
            out[key >> 3], at = read_varint(data, at)
        elif key & 7 == 2:
            n, at = read_varint(data, at)
            out[key >> 3] = data[at:at + n]
            at += n
        else:
            fail(f"unexpected wire type {key & 7}")
    return out


def read_varint(data, at):
    value = shift = 0
    while True:
        b = data[at]
        at += 1
        value |= (b & 0x7F) << shift
        shift += 7
        if not b & 0x80:
            return value, at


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

    def send(self, tag, body=b""):
        self.s.sendall(envelope(tag, body))

    def read(self, n):
        while len(self.buf) < n:
            chunk = self.s.recv(65536)
            if not chunk:
                fail("server closed the connection")
            self.buf += chunk
        out, self.buf = self.buf[:n], self.buf[n:]
        return out

    def message(self):
        """the next framed message from the server: (tag, {fields})"""
        hdr = self.read(3)
        if hdr[0] != SV_PROTO:
            fail(f"expected a framed message, got byte {hdr[0]}")
        length, = struct.unpack_from("<H", hdr, 1)
        body = parse(self.read(length))
        (tag, content), = body.items()
        return tag, parse(content)


HELLO, CHALLENGE, CHALLENGE_ANSWER, LOGIN_RESULT, EXIT, TICK_REPLY, SPRITE_NAMES = 1, 2, 3, 4, 17, 18, 51


def handshake(c, hello):
    """Send the Hello, read the Challenge, answer it."""
    c.send(HELLO, hello)
    tag, challenge = c.message()
    if tag != CHALLENGE:
        fail(f"expected a Challenge, got message {tag}")
    c.send(CHALLENGE_ANSWER, field(1, xcrypt(challenge[1])))


def hello(**fields):
    body = field(1, PROTOCOL) + field(2, VERSION)  # the protocol, the client's build
    for num, key in ((3, "new_character"), (4, "race"), (5, "cn"), (6, "pass1"), (7, "pass2")):
        if fields.get(key):
            body += field(num, int(fields[key]))
    return body


TICKS_PER_SECOND = 18
# the most a session may take: only a hung server needs this long (a slow
# one, like the ASan build beside the unit tests, still gets there)
SESSION_TIMEOUT = 120


def tags(tick):
    """the Envelope tags of a tick's messages"""
    at = 0
    while at < len(tick):
        if tick[at] != SV_PROTO:
            fail(f"a tick holds something else than messages: {tick[at:at + 16].hex()}")
        length, = struct.unpack_from("<H", tick, at + 1)
        yield read_varint(tick, at + 3)[0] >> 3
        at += 3 + length


def tick_stream(c, seconds):
    """Read a session's tick frames (2-byte length, bit 15 = zlib), answering
    each with CL_CMD_CTICK: as many as the server sends in `seconds` at full
    speed, however long a busy machine takes to send them (a count, not a
    rate: the rate depends on the machine's load, not on the server)."""
    z = zlib.decompressobj()
    ticks = compressed = raw_bytes = names = 0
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
        if ticks == 0 and (not data or data[0] != SV_PROTO):
            fail(f"first tick frame does not start with a message: {data[:16].hex()}")
        raw_bytes += len(data)
        names += sum(tag == SPRITE_NAMES for tag in tags(data))
        ticks += 1
        c.send(TICK_REPLY, field(1, ticks))

    if compressed == 0:
        fail("no compressed tick frames received")
    if names == 0:
        fail("the server named no sprite")
    return ticks, compressed, raw_bytes


def main():
    port = int(sys.argv[1])
    seconds = float(sys.argv[2]) if len(sys.argv) > 2 else 5

    # session 1: create a new character
    c = Conn(port)
    handshake(c, hello(new_character=1, race=2))
    tag, result = c.message()
    if tag != LOGIN_RESULT or result.get(1) != STATUS_NEW_CHARACTER:
        fail(f"expected a new-character LoginResult, got message {tag} {result} (challenge rejected?)")
    cn, pass1, pass2 = result.get(2, 0), result.get(3, 0), result.get(4, 0)
    if not 0 < cn < MAXCHARS:
        fail(f"LoginResult character number out of range: {cn}")
    if result.get(9) != VERSION:
        fail(f"LoginResult server version 0x{result.get(9, 0):06X} != 0x{VERSION:06X}")
    t1 = tick_stream(c, seconds)
    c.send(EXIT)
    c.s.close()
    print(f"smoke_client: new login OK - cn={cn}, {t1[0]} ticks ({t1[1]} compressed, {t1[2]} bytes decoded)")

    # session 2: log back in to the same character with its 32-bit passwords
    time.sleep(1)
    c = Conn(port)
    handshake(c, hello(cn=cn, pass1=pass1, pass2=pass2))
    tag, result = c.message()
    if tag != LOGIN_RESULT or result.get(1) != STATUS_OK:
        fail(f"expected an OK LoginResult on re-login, got message {tag} {result} (passwords not round-tripped?)")
    if result.get(9) != VERSION:
        fail(f"LoginResult payload wrong: {result}")
    t2 = tick_stream(c, seconds)
    c.send(EXIT)
    c.s.close()
    print(f"smoke_client: re-login OK - cn={cn}, {t2[0]} ticks ({t2[1]} compressed, {t2[2]} bytes decoded)")


if __name__ == "__main__":
    main()
