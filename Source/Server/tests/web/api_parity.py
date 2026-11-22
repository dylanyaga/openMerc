#!/usr/bin/env python3
"""Compare merc-server's web API with info.cgi on one stopped world.

    api_parity.py <merc-server> <info.cgi> <data-dir>

Every list (who, gods, staff, top, xtop, dtop, hog), the effects, every
listed player's page and the status numbers must say the same.
"""
import json
import os
import re
import subprocess
import sys

server, info, data = sys.argv[1:4]
fails = []


def cgi(args, query=""):
    env = dict(os.environ, MERC_DATA_DIR=data, QUERY_STRING=query, REQUEST_METHOD="GET")
    out = subprocess.run([info] + args, env=env, capture_output=True, check=True).stdout
    return out.decode("latin-1")


def api(path):
    out = subprocess.run([server, "--data-dir", data, "api", path], capture_output=True)
    return json.loads(out.stdout.decode())


def check(what, a, b):
    if a != b:
        fails.append("%s:\n  info.cgi: %r\n  api:      %r" % (what, a, b))


ROW = re.compile(r'<tr><td><a href="/cgi-bin/info.cgi\?cn=(\d+)">(.*?)</a> &nbsp; &nbsp; </td>'
                 r'<td>(.*?) &nbsp; &nbsp; </td><td>(.*?) &nbsp; &nbsp; </td><td>(Yes|No)(?: &nbsp; &nbsp; )?</td>'
                 r'(?:<td>(-?\d+)</td>)?</tr>')


def rows(html):
    return [(int(cn), name, race, rank, act == "Yes") + ((int(v),) if v else ())
            for cn, name, race, rank, act, v in ROW.findall(html)]


def entries(j, extra=None):
    return [(p["cn"], p["name"], p["race"], p["rank"], p["active"]) + ((p[extra],) if extra else ())
            for p in j["players"]]


for page in ("who", "gods", "staff", "top"):
    check(page, rows(cgi([page])), entries(api(page)))
for rank in (0, 1, 7):
    check("xtop rank %d" % rank, rows(cgi(["xtop"], "rank=%d" % rank)), entries(api("xtop?rank=%d" % rank), "ppm"))
    check("dtop rank %d" % rank, rows(cgi(["dtop"], "rank=%d" % rank)),
          entries(api("dtop?rank=%d" % rank), "deaths_saves"))

hog = re.findall(r"<tr><td>(\d+) &nbsp; &nbsp; </td><td>(.*?) &nbsp; &nbsp; </td><td>(-?\d+) &nbsp; &nbsp; </td></tr>",
                 cgi(["hog"]))
check("hog", [(int(a), b, int(c)) for a, b, c in hog], [(c["cn"], c["name"], c["time"]) for c in api("hog")["characters"]])

fx = re.findall(r"(\d+): Type=(\d+), Dur=(\d+), Data=(-?\d+),(-?\d+),(-?\d+)<br>", cgi(["effects"]))
check("effects", [tuple(int(x) for x in f) for f in fx],
      [(e["nr"], e["type"], e["duration"], *e["data"]) for e in api("effects")["effects"]])

players = set(p[0] for page in ("top", "gods", "staff") for p in entries(api(page)))
for cn in sorted(players):
    html = cgi([], "cn=%d" % cn)
    j = api("char/%d" % cn)
    m = re.search(r"<table width=60%><tr><td>\n(.*?) <b>(.*?)</b><br><br>(.*?)<br><br>", html, re.S)
    check("char %d head" % cn, m.groups() if m else None, (j["rank"], j["name"], j["description"]))
    if not j["god"]:
        d = re.search(r"died (\d+) times, was saved by the gods (\d+) times and\nsolved (\d+) parts", html)
        check("char %d numbers" % cn, tuple(int(x) for x in d.groups()), (j["deaths"], j["saves"], j["labyrinth"]))
        b = re.search(r"is said to be (very brave|brave|cautious)\.", html)
        check("char %d bravery" % cn, b.group(1), j["bravery"])
        w = re.search(r"Rumor has it .* is (extremely rich|very rich|rich|fairly rich)\.", html)
        check("char %d wealth" % cn, w.group(1) if w else None, j["wealth"])
        k = re.search(r"follower of the Purple One and killed (\d+)", html)
        check("char %d purple" % cn, int(k.group(1)) if k else None, j.get("purple_kills"))
check("not a player", "Access denied!" in cgi([], "cn=1"), api("char/1").get("error") is not None)

html = cgi([])
s = api("status")


def num(label):
    return int(re.search(re.escape(label) + r" </td><td> (-?\d+)", html).group(1))


check("status counts", (num("Characters:"), num("Awake:"), num("Items:"), num("Effects:"), num("Players online:")),
      (s["characters"], s["awake"], s["items"], s["effects"], s["players_online"]))
up = re.search(r"Uptime: </td><td>(\d+)h (\d+)m (\d+)s", html).groups()
check("uptime", int(up[0]) * 3600 + int(up[1]) * 60 + int(up[2]), s["uptime_seconds"])
date = re.search(r"Today is the (\d+)\w+ day of the Year (\d+)\. It is (\d+:\d+) Astonian", html).groups()
check("date", (int(date[0]), int(date[1]), date[2]), (s["day"], s["year"], s["time"]))
moon = {"New Moon tonight!": "new", "The Moon is growing.": "growing", "Full Moon tonight!": "full",
        "The moon is dwindling.": "dwindling"}
check("moon", [v for k, v in moon.items() if k in html], [s["moon"]])

if fails:
    print("api_parity: FAIL\n" + "\n".join(fails))
    sys.exit(1)
print("api_parity: OK - %d players' pages, all lists, effects and status match info.cgi" % len(players))
