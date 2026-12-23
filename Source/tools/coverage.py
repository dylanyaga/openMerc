#!/usr/bin/env python3
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

"""What the tests of a program reach, from gcov's counts.

    coverage.py REPORT UNRUN NAME=DIR... -- SRC...      (from the program's folder)

DIR holds the objects (.gcno) and counts (.gcda) of a set of runs, NAME is what the report calls it. A line counts as
run when any set ran it. REPORT gets a line per source file, UNRUN the lines and functions nothing ran. Only a file's
own lines count, not those of the headers it includes.
"""
import collections
import concurrent.futures
import json
import os
import pathlib
import subprocess
import sys


def gcov(gcno):
    """What gcov says of one object: a list of files with their lines and functions."""
    res = subprocess.run(["gcov", "--json-format", "--stdout", "-o", str(gcno.parent), str(gcno)],
                         capture_output=True, text=True, check=False)
    return [f for line in res.stdout.splitlines() if line.startswith("{") for f in json.loads(line)["files"]]


def counts(folder, srcs):
    """{src: ({line: count}, {(line, name): count})} of one set of runs."""
    out = {s: (collections.Counter(), collections.Counter()) for s in srcs}
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
        for files in pool.map(gcov, sorted(pathlib.Path(folder).rglob("*.gcno"))):
            for f in files:
                if f["file"] not in out:
                    continue
                lines, functions = out[f["file"]]
                for ln in f["lines"]:
                    lines[ln["line_number"]] += ln["count"]
                for fn in f.get("functions", []):
                    functions[(fn["start_line"], fn["demangled_name"])] += fn["execution_count"]
    return out


def ranges(nums):
    parts, nums = [], sorted(nums)
    for n in nums:
        if parts and parts[-1][1] == n - 1:
            parts[-1][1] = n
        else:
            parts.append([n, n])
    return ", ".join(str(a) if a == b else f"{a}-{b}" for a, b in parts)


def cell(run, of):
    return f"{run:6d}/{of:<5d} {100 * run // of:3d}%"


def main():
    if "--" not in sys.argv or len(sys.argv) < 6:
        sys.exit(__doc__)
    report, unrun = sys.argv[1:3]
    sep = sys.argv.index("--")
    srcs = sys.argv[sep + 1:]
    sets = {a.split("=")[0]: counts(a.split("=")[1], srcs) for a in sys.argv[3:sep]}
    wide = max(len(s) for s in srcs) + 1
    columns = list(sets) + (["all"] if len(sets) > 1 else [])
    rows, missed, total = ["file".ljust(wide) + "".join(f"{c:>18s}" for c in columns)], [], collections.Counter()

    for src in srcs:
        lines = {name: s[src][0] for name, s in sets.items()}
        every = set().union(*lines.values())
        if not every:
            continue
        ran = {name: {n for n, c in counted.items() if c} for name, counted in lines.items()}
        ran["all"] = set().union(*ran.values())
        rows.append(src.ljust(wide) + "".join(f"{cell(len(ran[c]), len(every)):>18s}" for c in columns))
        total["lines"] += len(every)
        for c in columns:
            total[c] += len(ran[c])
        if every - ran["all"]:
            missed.append(f"{src}: {len(every - ran['all'])} lines: {ranges(every - ran['all'])}")
            called = sum((s[src][1] for s in sets.values()), collections.Counter())
            known = set().union(*(s[src][1] for s in sets.values()))
            missed += [f"    never called: {name} (line {line})" for line, name in sorted(known) if not called[(line, name)]]
    if not total["lines"]:
        sys.exit("coverage: no counts: were the tests built with --coverage and run?")
    rows.append("total".ljust(wide) + "".join(f"{cell(total[c], total['lines']):>18s}" for c in columns))
    pathlib.Path(report).write_text("\n".join(rows) + "\n")
    pathlib.Path(unrun).write_text("\n".join(missed) + "\n")
    print(rows[0], rows[-1], f"coverage: {report}, {unrun}", sep="\n")


if __name__ == "__main__":
    main()
