#!/usr/bin/env python3
"""The admin app on a running server (see admin_reference.sh).

    admin_reference.py <data-dir> <web-port> [--record]

tests/web/admin_reference.json holds every list the old acct.cgi had (six
character template lists, item templates, players, items) and the item
drivers, as the admin API answered them on the repo's world when they had
just been checked against acct.cgi itself (commit 773a6d52,
tests/web/admin_parity.py, retired with acct.cgi). Re-record (--record)
only after a deliberate change to the lists or the world data.

The rest needs no reference: an edit must reach the live files (read here
with the field offsets of tests/layout/i386.ref) and the audit log; bad
edits must change nothing; copy and delete must do what acct.cgi did; the
.moa download must be the bytes #save writes; roles and CSRF must hold.
"""
import http.cookiejar
import json
import os
import struct
import sys
import urllib.error
import urllib.request

data, port = sys.argv[1], int(sys.argv[2])
record = "--record" in sys.argv[3:]
base = "http://127.0.0.1:%d/admin/api/" % port
HERE = os.path.dirname(os.path.abspath(__file__))
REF = os.path.join(HERE, "admin_reference.json")
fails = []

layout = {}
for line in open(os.path.join(HERE, "..", "layout", "i386.ref")):
    p = line.split()
    if len(p) == 4 and not line.startswith("#") and p[2].isdigit():
        layout[(p[0], p[1])] = (int(p[2]), int(p[3]))
CHAR_SIZE = 3605


def check(what, want, got):
    if want != got:
        fails.append("%s:\n  expected: %r\n  got:      %r" % (what, want, got))


def tchar(nr, field, fmt):
    off, _ = layout[("character", field)]
    with open(os.path.join(data, ".dat", "tchar.dat"), "rb") as f:
        f.seek(nr * CHAR_SIZE + off)
        return struct.unpack("<" + fmt, f.read(struct.calcsize(fmt)))[0]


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


def ids(s, path):
    out, offset = [], 0
    while True:
        st, j = s.call("GET", path + ("&" if "?" in path else "?") + "limit=5000&offset=%d" % offset)
        assert st == 200, (path, st, j)
        out += [r["id"] for r in j["rows"]]
        offset += len(j["rows"])
        if offset >= j["total"]:
            return out


lists = {"char-templates?filter=" + f: ids(builder, "char-templates?filter=" + f)
         for f in ("", "good", "named", "nonmonster", "monsters", "new")}
lists["item-templates"] = ids(builder, "item-templates")
lists["players"] = ids(mod, "players")
lists["items"] = ids(mod, "items")
drivers = {str(d["driver"]): [t["id"] for t in d["templates"]] for d in builder.call("GET", "item-drivers")[1]["drivers"]}
if record:
    with open(REF, "w") as f:
        json.dump({"lists": lists, "drivers": drivers}, f, sort_keys=True)
        f.write("\n")
    print("admin_reference: recorded %d lists and %d drivers in %s" % (len(lists), len(drivers), REF))
    sys.exit(0)
ref = json.load(open(REF))
for k in sorted(ref["lists"]):
    check("list " + k, ref["lists"][k], lists.get(k))
check("item drivers", ref["drivers"], drivers)

# an edit reaches the live files and the audit log
st, r = builder.call("PUT", "char-templates/364", {"fields": {"alignment": -1300, "name": "Grolm Boss"}})
check("edit", 200, st)
check("edit in tchar.dat", (-1300, b"Grolm Boss\0"), (tchar(364, "alignment", "h"), tchar(364, "name", "11s")))
last = admin.call("GET", "audit")[1]["rows"][0]
check("audit", ("maker", "update", {"alignment": -1250, "name": "Grolm"}, {"alignment": -1300, "name": "Grolm Boss"}),
      (last["user"], last["action"], last["before"], last["after"]))
# the bytes after a string's NUL stay, as strcpy left them
check("leftover bytes kept", b"Grolm Boss\0e\0uard", tchar(364, "name", "17s"))

# bad edits change nothing
check("unknown field", 400, builder.call("PUT", "char-templates/364", {"fields": {"nmae": "x"}})[0])
check("out of range", 400, builder.call("PUT", "char-templates/364", {"fields": {"alignment": 99999}})[0])
check("too long", 400, builder.call("PUT", "char-templates/364", {"fields": {"name": "x" * 40}})[0])
check("not Latin-1", 400, builder.call("PUT", "char-templates/364", {"fields": {"name": "\u20ac"}})[0])
check("unchanged", -1300, tchar(364, "alignment", "h"))

# copy into the first free number; delete clears used
st, copy = builder.call("POST", "char-templates/364/copy")
check("copy", (200, "Grolm Boss"), (st, copy["fields"]["name"]))
check("copy in tchar.dat", b"Grolm Boss\0", tchar(copy["id"], "name", "11s"))
check("delete", 200, builder.call("DELETE", "char-templates/%d" % copy["id"])[0])
check("deleted", (404, 0), (builder.call("GET", "char-templates/%d" % copy["id"])[0], tchar(copy["id"], "used", "B")))

# the .moa: cn, pass1, pass2, name[40], and 4 bytes from temp on (#save's bytes)
if lists["players"]:
    cn = lists["players"][0]
    st, moa = mod.call("GET", "players/%d/moa" % cn, raw=True)
    with open(os.path.join(data, ".dat", "char.dat"), "rb") as f:
        f.seek(cn * CHAR_SIZE)
        rec = f.read(CHAR_SIZE)
    at = lambda field, n: rec[layout[("character", field)][0]:layout[("character", field)][0] + n]
    check("moa bytes", struct.pack("<i", cn) + at("pass1", 4) + at("pass2", 4) + at("name", 40) + at("temp", 4), moa)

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
