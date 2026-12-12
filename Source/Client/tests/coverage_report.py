# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

"""Coverage report for tests/coverage.sh (gcov's JSON output).

  coverage_report.py REPORT UNRUN NAME=DIR... -- SRC...

Each NAME=DIR is a set of runs (NAME: "replay" or "unit") whose objects and
.gcda files are in DIR (or in several DIRs: NAME=DIR1:DIR2). A source file's
lines count as run when any set ran them. REPORT gets one line per file (lines
run by each set and by all); UNRUN lists the lines and functions nothing ran.
Only the lines of each source file itself count (not the headers it includes).
"""
import json
import os
import subprocess
import sys


def lines_run(dirs, src):
    """{line: count} of src in the objects of the dirs (counts added up)."""
    out = {}
    base = os.path.splitext(os.path.basename(src))[0]
    for d in dirs:
        for root, _, files in os.walk(d):
            if base + ".gcno" not in files:
                continue
            res = subprocess.run(["gcov", "--json-format", "--stdout", "-o", root, os.path.join(root, base + ".o")],
                                 capture_output=True, text=True, check=False)
            for text in res.stdout.splitlines():
                if not text.startswith("{"):
                    continue
                for f in json.loads(text)["files"]:
                    if f["file"] != src:
                        continue
                    for ln in f["lines"]:
                        out[ln["line_number"]] = out.get(ln["line_number"], 0) + ln["count"]
    return out


def functions(dirs, src):
    out = {}
    base = os.path.splitext(os.path.basename(src))[0]
    for d in dirs:
        for root, _, files in os.walk(d):
            if base + ".gcno" not in files:
                continue
            res = subprocess.run(["gcov", "--json-format", "--stdout", "-o", root, os.path.join(root, base + ".o")],
                                 capture_output=True, text=True, check=False)
            for text in res.stdout.splitlines():
                if not text.startswith("{"):
                    continue
                for f in json.loads(text)["files"]:
                    if f["file"] != src:
                        continue
                    for fn in f.get("functions", []):
                        key = (fn["start_line"], fn["name"])
                        out[key] = out.get(key, 0) + fn["execution_count"]
    return out


def ranges(nums):
    nums = sorted(nums)
    parts, i = [], 0
    while i < len(nums):
        j = i
        while j + 1 < len(nums) and nums[j + 1] == nums[j] + 1:
            j += 1
        parts.append(str(nums[i]) if i == j else "%d-%d" % (nums[i], nums[j]))
        i = j + 1
    return ",".join(parts)


def main():
    report_file, unrun_file = sys.argv[1], sys.argv[2]
    sep = sys.argv.index("--")
    sets = [(a.split("=")[0], a.split("=")[1].split(":")) for a in sys.argv[3:sep]]
    srcs = sys.argv[sep + 1:]
    names = [n for n, _ in sets]
    rows = ["%-28s" % "file" + "".join("%18s" % n for n in names) + "%18s" % "all"]
    unrun = []
    tot = [0] * (len(sets) + 1)
    totn = 0
    for src in srcs:
        per = [lines_run(d, src) for _, d in sets]
        every = set()
        for p in per:
            every |= set(p)
        n = len(every)
        if not n:
            continue
        ran = [{l for l, c in p.items() if c} for p in per]
        allran = set().union(*ran)
        cells = ["%6d/%-5d %3d%%" % (len(r), n, 100 * len(r) // n) for r in ran]
        cells.append("%6d/%-5d %3d%%" % (len(allran), n, 100 * len(allran) // n))
        rows.append("%-28s" % src.replace("src/", "") + "".join("%18s" % c for c in cells))
        for i, r in enumerate(ran):
            tot[i] += len(r)
        tot[-1] += len(allran)
        totn += n
        missed = every - allran
        if missed:
            unrun.append("%s: %d lines: %s" % (src, len(missed), ranges(missed)))
            fns = {}
            for _, d in sets:
                for k, c in functions(d, src).items():
                    fns[k] = fns.get(k, 0) + c
            for (line, name), c in sorted(fns.items()):
                if not c:
                    unrun.append("    never called: %s (line %d)" % (name, line))
    rows.append("%-28s" % "total" + "".join("%18s" % ("%d%%" % (100 * t // totn)) for t in tot))
    open(report_file, "w").write("\n".join(rows) + "\n")
    open(unrun_file, "w").write("\n".join(unrun) + "\n")
    print("\n".join(rows))


main()
