# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

"""Coverage snapshots and the report for tests/coverage.sh (gcov's JSON output).

  coverage_report.py snapshot OBJDIR OUT.json SRC...   what the .gcda files say now
  coverage_report.py report GOLDEN.json ALL.json REPORT UNRUN

Only the lines and functions of each source file itself count (not the
inline functions of the headers it includes).
"""
import json
import os
import subprocess
import sys


def snapshot(objdir, out, srcs):
    data = {}
    for src in srcs:
        obj = os.path.join(objdir, os.path.splitext(src)[0] + ".o")
        entry = {"lines": 0, "run": 0, "functions": []}
        if os.path.exists(os.path.splitext(obj)[0] + ".gcda"):
            res = subprocess.run(["gcov", "--json-format", "--stdout", "-o", os.path.dirname(obj), src],
                                 capture_output=True, text=True, check=False)
            for line in res.stdout.splitlines():
                if not line.startswith("{"):
                    continue
                for f in json.loads(line)["files"]:
                    if f["file"] != src:
                        continue
                    lines = {}
                    for ln in f["lines"]:
                        lines[ln["line_number"]] = max(lines.get(ln["line_number"], 0), ln["count"])
                    entry["lines"] = len(lines)
                    entry["run"] = sum(1 for c in lines.values() if c)
                    for fn in f.get("functions", []):
                        entry["functions"].append({
                            "name": fn["demangled_name"], "line": fn["start_line"],
                            "size": fn["end_line"] - fn["start_line"] + 1, "count": fn["execution_count"]})
        data[src] = entry
    with open(out, "w") as fh:
        json.dump(data, fh)


def report(golden_file, all_file, report_file, unrun_file):
    with open(golden_file) as fh:
        golden = json.load(fh)
    with open(all_file) as fh:
        everything = json.load(fh)

    def pct(a, b):
        return 100 * a // b if b else 0

    rows = ["%-44s %16s %16s" % ("file", "golden", "golden+unit")]
    tg = ta = tn = 0
    for src in sorted(everything):
        g, a = golden.get(src, {"run": 0}), everything[src]
        n = a["lines"]
        rows.append("%-44s %6d/%-5d %3d%% %6d/%-5d %3d%%" % (src, g["run"], n, pct(g["run"], n), a["run"], n,
                                                           pct(a["run"], n)))
        tg += g["run"]
        ta += a["run"]
        tn += n
    rows.append("%-44s %6d/%-5d %3d%% %6d/%-5d %3d%%" % ("total", tg, tn, pct(tg, tn), ta, tn, pct(ta, tn)))
    with open(report_file, "w") as fh:
        fh.write("\n".join(rows) + "\n")

    unrun = []
    for src in sorted(everything):
        if not (src.startswith("src/game/") or src == "src/core/helper.cpp"):
            continue
        for fn in everything[src]["functions"]:
            if fn["count"] == 0:
                unrun.append("%s:%d %s (%d lines)" % (src, fn["line"], fn["name"], fn["size"]))
    with open(unrun_file, "w") as fh:
        fh.write("\n".join(unrun) + ("\n" if unrun else ""))
    print("\n".join(rows))
    print("coverage: %d game functions run by nothing: %s" % (len(unrun), unrun_file))


if __name__ == "__main__":
    if len(sys.argv) >= 4 and sys.argv[1] == "snapshot":
        snapshot(sys.argv[2], sys.argv[3], sys.argv[4:])
    elif len(sys.argv) == 6 and sys.argv[1] == "report":
        report(*sys.argv[2:])
    else:
        sys.exit(__doc__)
