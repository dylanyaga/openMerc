#!/usr/bin/env python3
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

"""The admin app on a running server (see admin_reference.sh).

    admin_reference.py <data-dir> <web-port> [--record]

tests/web/admin_reference.json holds every list the old acct.cgi had (six
character template lists, item templates, players, items) and the item
drivers, as the admin API answers them on the test world (.obj/testworld:
the fresh world after the golden script). The lists were checked against
acct.cgi itself on the old .dat world (commit 368cdc0c,
tests/web/admin_parity.py, retired with acct.cgi) and re-recorded once on
the fresh world when the .dat files went. Re-record (--record) only
after a deliberate change to the lists or the world data.

The rest needs no reference: an edit must reach world.db (saved within a
second) and the audit log; bad edits must change nothing; copy and delete
must do what acct.cgi did; the .moa download must be the bytes #save
writes; roles and CSRF must hold.
"""
import http.cookiejar
import json
import os
import sqlite3
import struct
import sys
import time
import urllib.error
import urllib.request

data, port = sys.argv[1], int(sys.argv[2])
record = "--record" in sys.argv[3:]
base = "http://127.0.0.1:%d/admin/api/" % port
HERE = os.path.dirname(os.path.abspath(__file__))
REF = os.path.join(HERE, "admin_reference.json")
fails = []



def check(what, want, got):
    if want != got:
        fails.append("%s:\n  expected: %r\n  got:      %r" % (what, want, got))


def column(table, nr, field, size=0):
    """a field of record <nr> as saved in world.db: an integer, or for a
    string (size > 0) its <size> bytes in the record: text, NUL, the tail"""
    db = sqlite3.connect("file:%s?mode=ro" % os.path.join(data, "world.db"), uri=True)
    try:
        cols = '"%s"' % field + (', "%s_tail"' % field if size else "")
        row = db.execute("SELECT %s FROM %s WHERE id=?" % (cols, table), (nr,)).fetchone()
    finally:
        db.close()
    if not size:
        return row[0] if row else 0
    b = (row[0].encode("latin-1") + b"\0" + (row[1] or b"")) if row else b""
    return (b + b"\0" * size)[:size]


def saved(want, table, nr, field, size=0):
    """the value once the server has saved it (a snapshot within a second)"""
    for _ in range(30):
        got = column(table, nr, field, size)
        if got == want:
            break
        time.sleep(0.1)
    return got


def tchar(nr, field, size=0):
    return column("char_templates", nr, field, size)


class Session:
    def __init__(self, name, password):
        self.op = urllib.request.build_opener(urllib.request.HTTPCookieProcessor(http.cookiejar.CookieJar()))
        self.csrf = ""
        st, me = self.call("POST", "login", {"name": name, "password": password})
        assert st == 200, (name, st, me)
        self.csrf = me["csrf"]

    def call(self, method, path, body=None, raw=False):
        req = urllib.request.Request(base + path, method=method,
                                     data=None if body is None else json.dumps(body).encode(),
                                     headers={"Content-Type": "application/json", "X-CSRF-Token": self.csrf})
        try:
            with self.op.open(req) as r:
                b = r.read()
                return r.status, (b if raw else json.loads(b))
        except urllib.error.HTTPError as e:
            return e.code, json.loads(e.read() or b"{}")


admin = Session("boss", "the boss's password")
builder = Session("maker", "the maker's password")
mod = Session("mod", "the mod's password")


def pages(s, path):
    out, offset = [], 0
    while True:
        st, j = s.call("GET", path + ("&" if "?" in path else "?") + "limit=5000&offset=%d" % offset)
        assert st == 200, (path, st, j)
        out.append([r["id"] for r in j["rows"]])
        offset += len(j["rows"])
        if offset >= j["total"]:
            return out


def ids(s, path):
    return [i for page in pages(s, path) for i in page]


lists = {"char-templates?filter=" + f: ids(builder, "char-templates?filter=" + f)
         for f in ("", "good", "named", "nonmonster", "monsters", "new")}
lists["item-templates"] = ids(builder, "item-templates")
lists["players"] = ids(mod, "players")
item_pages = pages(mod, "items")
lists["items"] = [i for page in item_pages for i in page]
drivers = {str(d["driver"]): [t["id"] for t in d["templates"]] for d in builder.call("GET", "item-drivers")[1]["drivers"]}
if record:
    with open(REF, "w") as f:
        json.dump({"lists": lists, "drivers": drivers}, f, sort_keys=True)
        f.write("\n")
    print("admin_reference: recorded %d lists and %d drivers in %s" % (len(lists), len(drivers), REF))
    sys.exit(0)
ref = json.load(open(REF))
for k in sorted(ref["lists"]):
    if k == "items":
        # every item in use in the live world: while the server runs, NPCs
        # respawn and cast spells (a "Spell Exhaustion" comes and goes), so a
        # few may come or go after the start; the selection itself must match.
        # The list comes in pages by offset, and an item that comes or goes
        # between two requests shifts the next page (one id twice at a page
        # border, or one skipped): so each page is checked on its own
        got, want = set(lists[k]), set(ref["lists"][k])
        check("list items (each page sorted, no doubles)", True,
              all(page == sorted(set(page)) for page in item_pages))
        check("list items (at most a few changed since the start)", True,
              len(got ^ want) <= 50 and len(want - got) <= 25)
    else:
        check("list " + k, ref["lists"][k], lists.get(k))
check("item drivers", ref["drivers"], drivers)

# each driver is named from itemdrivers.h, with what its data[] slots mean
# and how many of its items are in the world
full = builder.call("GET", "item-drivers")[1]
by = {d["driver"]: d for d in full["drivers"]}
check("driver 23's name", "IDR_TELEPORTSCROLL", by[23]["name"])
check("driver 23's note", "tavern scroll etc.", by[23]["note"])
check("driver 23's first slot", {"slot": 0, "name": "IDD_TSCROLL_X", "note": "destination"}, by[23]["slots"][0])
check("every driver 1-70 named", True, all(by.get(n, {}).get("name") for n in range(1, 71)))
check("doors counted in the world", True, by[2]["items"] > 0)
check("a slot of no single driver", True,
      any(g["slot"] == 9 and g["name"] == "IDD_HIDDEN_DIFFICULTY" and "IF_HIDDEN" in g["applies"] for g in full["general"]))

# an edit reaches world.db and the audit log
st, r = builder.call("PUT", "char-templates/364", {"fields": {"alignment": -1300, "name": "Grolm Boss"}})
check("edit", 200, st)
check("edit in world.db", (-1300, b"Grolm Boss\0"),
      (saved(-1300, "char_templates", 364, "alignment"), tchar(364, "name", 11)))
last = admin.call("GET", "audit")[1]["rows"][0]
check("audit", ("maker", "update", {"alignment": -1250, "name": "Grolm"}, {"alignment": -1300, "name": "Grolm Boss"}),
      (last["user"], last["action"], last["before"], last["after"]))
# the bytes after a string's NUL stay, as strcpy left them
check("leftover bytes kept", b"Grolm Boss\0e\0uard", tchar(364, "name", 17))

# bad edits change nothing
check("unknown field", 400, builder.call("PUT", "char-templates/364", {"fields": {"nmae": "x"}})[0])
check("out of range", 400, builder.call("PUT", "char-templates/364", {"fields": {"alignment": 99999}})[0])
check("too long", 400, builder.call("PUT", "char-templates/364", {"fields": {"name": "x" * 40}})[0])
check("not Latin-1", 400, builder.call("PUT", "char-templates/364", {"fields": {"name": "\u20ac"}})[0])
check("unchanged", -1300, tchar(364, "alignment"))

# gender and race are radio groups: the schema says so, and two of one group are refused
schema = builder.call("GET", "schema/char-templates")[1]
kin = next(f for f in schema["fields"] if f["name"] == "kindred")
check("kindred groups", [("Gender", [7, 8]), ("Race", [0, 1, 4, 5, 6, 9, 10, 11])],
      [(g["name"], g["bits"]) for g in kin.get("groups", [])])
k364 = builder.call("GET", "char-templates/364")[1]["fields"]["kindred"]
both_sexes = (k364 | 1 << 7 | 1 << 8)
two_races = (k364 & ~(1 << 7 | 1 << 8)) | 1 << 4 | 1 << 6        # templar and harakim
for what, v in (("two genders", both_sexes), ("two races", two_races)):
    st, j = builder.call("PUT", "char-templates/364", {"fields": {"kindred": v}})
    check(what + " refused", (400, True), (st, "only one" in j.get("error", "")))
check("kindred unchanged", k364, tchar(364, "kindred"))

# copy into the first free number; delete clears used
st, copy = builder.call("POST", "char-templates/364/copy")
check("copy", (200, "Grolm Boss"), (st, copy["fields"]["name"]))
check("copy in world.db", b"Grolm Boss\0", saved(b"Grolm Boss\0", "char_templates", copy["id"], "name", 11))
check("delete", 200, builder.call("DELETE", "char-templates/%d" % copy["id"])[0])
check("deleted", (404, 0), (builder.call("GET", "char-templates/%d" % copy["id"])[0],
                            saved(0, "char_templates", copy["id"], "used")))

# the .moa: cn, pass1, pass2, name[40], and 4 bytes from temp on (#save's
# bytes: temp is 2, then attrib[0][0..1])
if lists["players"]:
    cn = lists["players"][0]
    st, moa = mod.call("GET", "players/%d/moa" % cn, raw=True)
    u32 = lambda field: struct.pack("<I", column("characters", cn, field) & 0xffffffff)
    attrib = json.loads(column("characters", cn, "attrib"))      # an array column: JSON text
    check("moa bytes", struct.pack("<i", cn) + u32("pass1") + u32("pass2") + column("characters", cn, "name", 40) +
          struct.pack("<HBB", column("characters", cn, "temp"), attrib[0][0], attrib[0][1]), moa)

# roles and CSRF
check("builder may not see players", 403, builder.call("GET", "players")[0])
check("moderator may not edit templates", 403, mod.call("PUT", "char-templates/364", {"fields": {"alignment": 0}})[0])
check("only admin reads the audit", 403, mod.call("GET", "audit")[0])
check("items are read only", 405, admin.call("PUT", "items/%d" % lists["items"][0], {"fields": {}})[0])
bad = Session("maker", "the maker's password")
bad.csrf = "wrong"
check("CSRF", 403, bad.call("PUT", "char-templates/364", {"fields": {"alignment": 0}})[0])

if fails:
    print("admin_reference: FAIL\n" + "\n".join(fails))
    sys.exit(1)
print("admin_reference: OK - %d lists and the item drivers as recorded; edit, audit, copy, delete, .moa, roles, CSRF"
      % len(lists))
