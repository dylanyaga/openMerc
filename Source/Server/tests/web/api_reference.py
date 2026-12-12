#!/usr/bin/env python3
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

"""The public web API against its recorded answers on the test world.

    api_reference.py <merc-server> <data-dir> [--record]

tests/web/api_reference.json holds what `merc-server api` answered for
every page (status, who, gods, staff, top, xtop/dtop by rank, hog, effects,
every listed player's page, a non-player) on .obj/testworld (the fresh
world after the golden script). The API was checked against the old
info.cgi page by page on the old .dat world (commit 6c445019,
tests/web/api_parity.py, retired with info.cgi); the answers were
re-recorded once on the fresh world when the .dat files went.
Re-record (--record) only after a deliberate change to the API or the
world data.
The status's traffic_allowed_gb / traffic_percent depend on the clock and
are not compared.
"""
import json
import os
import subprocess
import sys

server, data = sys.argv[1], sys.argv[2]
record = "--record" in sys.argv[3:]
REF = os.path.join(os.path.dirname(os.path.abspath(__file__)), "api_reference.json")
CLOCK = ("traffic_allowed_gb", "traffic_percent")


def api(path):
    out = subprocess.run([server, "--data-dir", data, "api", path], capture_output=True)
    j = json.loads(out.stdout.decode())
    for k in CLOCK:
        j.pop(k, None)
    return j


paths = ["status", "who", "gods", "staff", "top", "hog", "effects", "char/1"]
paths += ["%s?rank=%d" % (p, r) for p in ("xtop", "dtop") for r in (0, 1, 7)]
players = sorted(set(p["cn"] for page in ("top", "gods", "staff") for p in api(page)["players"]))
paths += ["char/%d" % cn for cn in players]
now = {p: api(p) for p in paths}

if record:
    with open(REF, "w") as f:
        json.dump(now, f, indent=1, sort_keys=True)
        f.write("\n")
    print("api_reference: recorded %d answers in %s" % (len(now), REF))
    sys.exit(0)

ref = json.load(open(REF))
fails = [p for p in sorted(set(ref) | set(now)) if ref.get(p) != now.get(p)]
if fails:
    for p in fails:
        print("api_reference: %s differs:\n  recorded: %s\n  now:      %s" % (p, json.dumps(ref.get(p))[:400], json.dumps(now.get(p))[:400]))
    sys.exit(1)
print("api_reference: OK - %d API answers match the recorded ones" % len(now))
