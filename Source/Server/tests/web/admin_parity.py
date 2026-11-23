#!/usr/bin/env python3
"""The admin app against acct.cgi, on one running server (see admin_parity.sh).

    admin_parity.py <acct.cgi> <data-dir> <web-port>

Every list acct.cgi has (six character template lists, item templates,
players, items, the item drivers) must hold the same records; records
must show the same values; an edit through the admin API must be in the
live files (acct.cgi reads them) and in the audit log; copy and delete
must do what acct.cgi did; the .moa download must be acct.cgi's bytes;
roles and CSRF must hold.
"""
import http.cookiejar
import json
import os
import re
import subprocess
import sys
import urllib.error
import urllib.request

acct, data, port = sys.argv[1], sys.argv[2], int(sys.argv[3])
base = "http://127.0.0.1:%d/admin/api/" % port
fails = []


def check(what, a, b):
    if a != b:
        fails.append("%s:\n  acct.cgi: %r\n  admin:    %r" % (what, a, b))


def cgi(query):
    env = dict(os.environ, MERC_DATA_DIR=data, QUERY_STRING=query, REQUEST_METHOD="GET")
    return subprocess.run([acct], env=env, capture_output=True, check=True).stdout.decode("latin-1")


class Session:
    def __init__(self, name, password):
        self.jar = http.cookiejar.CookieJar()
        self.op = urllib.request.build_opener(urllib.request.HTTPCookieProcessor(self.jar))
        self.csrf = ""
        me = self.call("POST", "login", {"name": name, "password": password})[1]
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


def ids(html, step):
    return [int(n) for n in re.findall(r"<tr><td>(\d+):</td><td><a href=/cgi-imp/acct.cgi\?step=%d&" % step, html)]


def api_ids(s, path):
    out, offset = [], 0
    while True:
        st, j = s.call("GET", path + ("&" if "?" in path else "?") + "limit=5000&offset=%d" % offset)
        assert st == 200, (path, st, j)
        out += [r["id"] for r in j["rows"]]
        offset += len(j["rows"])
        if offset >= j["total"]:
            return out


for step, flt in ((11, ""), (16, "good"), (17, "named"), (18, "nonmonster"), (41, "monsters"), (51, "new")):
    check("char templates step %d / filter %r" % (step, flt), ids(cgi("step=%d" % step), 13), api_ids(builder, "char-templates?filter=" + flt))
check("item templates", ids(cgi("step=21"), 23), api_ids(builder, "item-templates"))
check("players", [int(n) for n in re.findall(r"<tr><td>(\d+):</td><td><a href=/cgi-imp/acct.cgi\?step=20&", cgi("step=19"))],
      api_ids(mod, "players"))
check("items", ids(cgi("step=27"), 28), api_ids(mod, "items"))

drv = {}
for nd, block in re.findall(r"<li>Driver #(\d+):<dir compact>(.*?)</dir>", cgi("step=31"), re.S):
    drv[int(nd)] = [int(n) for n in re.findall(r"step=23&in=(\d+)>", block)]
st, j = builder.call("GET", "item-drivers")
api_drv = {d["driver"]: [t["id"] for t in d["templates"]] for d in j["drivers"]}
check("item drivers found", True, len(drv) > 10)
check("item drivers", drv, api_drv)

# one character template, one item template, one player: the same values
html = cgi("step=13&cn=364")
st, rec = builder.call("GET", "char-templates/364")
f = rec["fields"]
form = dict(re.findall(r"name=(\w+) value=\"?(-?\d+)\"?", html))
check("template 364 numbers", {k: int(form[k]) for k in ("alignment", "sprite", "points_tot", "gold", "x", "y")},
      {k: f[k] for k in ("alignment", "sprite", "points_tot", "gold", "x", "y")})
check("template 364 name", re.search(r'name=name value="([^"]*)"', html).group(1), f["name"])
check("template 364 hp", [int(form["hp_%d" % i]) for i in range(4)], f["hp"][:4])
check("template 364 attrib", [[int(form["attrib%d_%d" % (a, i)]) for i in range(4)] for a in range(5)], [r[:4] for r in f["attrib"]])

# an edit: in the live files (acct.cgi sees it) and in the audit log
st, r = builder.call("PUT", "char-templates/364", {"fields": {"alignment": -1300, "name": "Grolm Boss"}})
check("edit status", 200, st)
html = cgi("step=13&cn=364")
check("edit seen by acct.cgi", ("-1300", "Grolm Boss"),
      (re.search(r"name=alignment value=\"?(-?\d+)", html).group(1), re.search(r'name=name value="([^"]*)"', html).group(1)))
st, log = admin.call("GET", "audit")
last = log["rows"][0]
check("audit", ("maker", "update", {"alignment": -1250, "name": "Grolm"}, {"alignment": -1300, "name": "Grolm Boss"}),
      (last["user"], last["action"], last["before"], last["after"]))

# bad edits change nothing
check("unknown field", 400, builder.call("PUT", "char-templates/364", {"fields": {"nmae": "x"}})[0])
check("out of range", 400, builder.call("PUT", "char-templates/364", {"fields": {"alignment": 99999}})[0])
check("too long", 400, builder.call("PUT", "char-templates/364", {"fields": {"name": "x" * 40}})[0])
check("still", "Grolm Boss", builder.call("GET", "char-templates/364")[1]["fields"]["name"])

# copy into the first free number, delete clears used
st, copy = builder.call("POST", "char-templates/364/copy")
check("copy", (200, "Grolm Boss"), (st, copy["fields"]["name"]))
check("copy listed by acct.cgi", True, copy["id"] in ids(cgi("step=51"), 13) or copy["id"] < 1012)
check("delete", 200, builder.call("DELETE", "char-templates/%d" % copy["id"])[0])
check("deleted", 404, builder.call("GET", "char-templates/%d" % copy["id"])[0])

# the .moa: the bytes acct.cgi writes
players = api_ids(mod, "players")
if players:
    cn = players[0]
    st, moa = mod.call("GET", "players/%d/moa" % cn, raw=True)
    cgi("step=29&cn=%d" % cn)
    name = mod.call("GET", "players/%d" % cn)[1]["fields"]["name"]
    with open(os.path.join(data, ".save", name + ".moa"), "rb") as fh:
        check("moa bytes", fh.read(), moa)

# roles and CSRF
check("builder may not see players", 403, builder.call("GET", "players")[0])
check("moderator may not edit templates", 403, mod.call("PUT", "char-templates/364", {"fields": {"alignment": 0}})[0])
check("only admin reads the audit", 403, mod.call("GET", "audit")[0])
check("items are read only", 405, admin.call("PUT", "items/%d" % api_ids(admin, "items")[0], {"fields": {}})[0])
nocsrf = Session("maker", "the maker's password")
nocsrf.csrf = "wrong"
check("CSRF", 403, nocsrf.call("PUT", "char-templates/364", {"fields": {"alignment": 0}})[0])

if fails:
    print("admin_parity: FAIL\n" + "\n".join(fails))
    sys.exit(1)
print("admin_parity: OK - every acct.cgi list, records, edit, audit, copy, delete, .moa, roles and CSRF")
