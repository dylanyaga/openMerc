#!/usr/bin/env python3
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

"""What the code of a program may not contain, and what to use instead.

    bans.py RULES.toml...     (from the program's folder; the files are relative to it)

Each RULES.toml is a list of rules (../tools/bans.toml: those of every program):

    [[rule]]
    name    = "milli"
    files   = ["src/**/*.cpp", "src/**/*.h"]
    pattern = '...'                 a Python regular expression, looked for in each line
    instead = "to_milli(), from_milli() (core/gendefs.h)"
    home    = ["src/x.h"]           where it belongs: not looked at
    allowed = { "src/x.cpp" = 2 }   the places left, with how many there are

More than allowed fails, and so does fewer: then the number comes down, so that it cannot rise again unnoticed.
"""
import pathlib
import re
import sys
import tomllib


def count(pattern, path):
    return sum(len(pattern.findall(line)) for line in path.read_text(errors="replace").splitlines())


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    rules = [(book, rule) for book in sys.argv[1:] for rule in tomllib.loads(pathlib.Path(book).read_text())["rule"]]
    wrong = 0

    for book, rule in rules:
        pattern, allowed = re.compile(rule["pattern"]), dict(rule.get("allowed", {}))
        files = sorted({f for glob in rule["files"] for f in pathlib.Path().glob(glob)}
                       - {f for glob in rule.get("home", []) for f in pathlib.Path().glob(glob)})

        for f in files:
            name = f.as_posix()
            found, most = count(pattern, f), allowed.pop(name, 0)

            if found > most:
                print(f"bans: {name}: {rule['name']}: {found}, allowed {most}; use {rule['instead']}")
                wrong += 1
            elif found < most:
                print(f"bans: {name}: {rule['name']}: only {found} left: lower it in {book}")
                wrong += 1
        for name in allowed:
            print(f"bans: {name}: {rule['name']}: no such file: take it out of {book}")
            wrong += 1
    if wrong:
        return 1
    print(f"bans: OK ({len(rules)} rule{'s' if len(rules) != 1 else ''})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
