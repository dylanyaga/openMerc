#!/usr/bin/env python3
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

"""Run the unit tests (the doctest runner) with every test case in its own
process, several at a time.

The cases run one after another in a single process take about two
minutes; side by side they take the time of the slowest few. Each case runs
alone (stdin /dev/null, a fresh process, its own temporary world), so a case
that depends on an earlier one in the same process fails here: keep cases
independent. The slowest cases start first, using the times of the last run
(kept next to the runner as unit-times.txt).

    tests/run_unit.py .obj/tests/run-tests [-j N] [doctest options...]

Prints the output of every failed case and a summary; exit status 1 if any
case failed. The plain single-process run is `make test-serial`.

    tests/run_unit.py --groups N [--seed S] .obj/tests/run-tests

checks instead that no case depends on what ran before it (make
check-shake does it, on edited content): the cases shuffled (seed S, a new one each run when not
given; printed, so a failure can be rerun with it) and dealt into N groups
of about equal time, each group in one process in a random order. Every
case starts from a fresh state (testutil.cpp), so the order must not
matter.
"""
import argparse
import os
import random
import re
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor


def case_names(binary, exclude_suite=None):
    extra = ['-tse=' + exclude_suite] if exclude_suite else []
    out = subprocess.run([binary, '-ltc'] + extra, stdin=subprocess.DEVNULL, capture_output=True, text=True, check=True).stdout
    names = []
    for line in out.splitlines():
        if line.startswith('[doctest]') or not line.strip() or set(line) == {'='}:
            continue
        names.append(line)
    return names


def pattern(name):
    # doctest's -tc separates patterns with commas; a backslash escapes one.
    # '*' and '?' are wildcards, but a name still matches itself.
    return name.replace('\\', '\\\\').replace(',', '\\,')


def run_groups(args):
    names = case_names(args.binary, args.exclude_suite)
    last = {}
    try:
        for line in open(os.path.join(os.path.dirname(args.binary), 'unit-times.txt')):
            t, _, name = line.rstrip('\n').partition(' ')
            last[name] = float(t)
    except (OSError, ValueError):
        pass
    seed = args.seed if args.seed is not None else random.SystemRandom().randrange(1, 1 << 31)
    rng = random.Random(seed)
    order = names[:]
    rng.shuffle(order)
    groups = [[] for _ in range(args.groups)]
    load = [0.0] * args.groups
    for name in order:  # each to the group with the least time so far
        g = load.index(min(load))
        groups[g].append(name)
        load[g] += last.get(name, 1.0)
    groups = [g for g in groups if g]

    def run(k):
        g = groups[k]
        cmd = [args.binary, '-tc=' + ','.join(pattern(n) for n in g), '--order-by=rand',
               '--rand-seed=%d' % (seed + k)] + args.extra
        p = subprocess.run(cmd, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                           text=True, errors='replace')
        want = r'test cases: *%d \| *%d passed \| *0 failed' % (len(g), len(g))
        return k, p.returncode == 0 and re.search(want, p.stdout) is not None, p.stdout

    t0 = time.time()
    failed = []
    with ThreadPoolExecutor(max_workers=min(args.j, len(groups))) as pool:
        for k, ok, out in pool.map(run, range(len(groups))):
            if not ok:
                failed.append((k, out))
    for k, out in failed:
        print('=' * 79)
        print('order: FAILED: group %d (doctest --rand-seed=%d), in this order of the names:' % (k, seed + k))
        for n in groups[k]:
            print('  ' + n)
        print(out)
    print('order: %d groups of shuffled cases (seed %d), %d failed, in %.0f s%s' %
          (len(groups), seed, len(failed), time.time() - t0,
           '' if not failed else '; rerun: tests/run_unit.py --groups %d --seed %d %s' % (args.groups, seed, args.binary)))
    return 1 if failed else 0


def main():
    ap = argparse.ArgumentParser(description='Run the unit test cases in parallel processes.')
    ap.add_argument('binary')
    ap.add_argument('-j', type=int, default=os.cpu_count() or 4, help='processes at a time (default: the CPUs)')
    ap.add_argument('--exclude-suite', default=None, help='leave out the cases of this doctest test suite')
    ap.add_argument('--groups', type=int, default=0, help='check the order: N shuffled groups, one process each')
    ap.add_argument('--seed', type=int, default=None, help='--groups: the shuffle seed (default: a new one)')
    ap.add_argument('extra', nargs=argparse.REMAINDER, help='more doctest options for every case')
    args = ap.parse_args()
    if args.groups:
        return run_groups(args)

    names = case_names(args.binary, args.exclude_suite)
    times_file = os.path.join(os.path.dirname(args.binary), 'unit-times.txt')
    last = {}
    try:
        for line in open(times_file):
            t, _, name = line.rstrip('\n').partition(' ')
            last[name] = float(t)
    except (OSError, ValueError):
        pass
    order = sorted(names, key=lambda n: -last.get(n, 1e9))

    def run(name):
        t0 = time.time()
        p = subprocess.run([args.binary, '-tc=' + pattern(name)] + args.extra, stdin=subprocess.DEVNULL,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
        took = time.time() - t0
        # exactly this case ran (a name the pattern doesn't match would run none)
        ok = p.returncode == 0 and re.search(r'test cases: *1 \| *1 passed \| *0 failed', p.stdout) is not None
        return name, ok, took, p.stdout

    t0 = time.time()
    failed = []
    times = {}
    with ThreadPoolExecutor(max_workers=args.j) as pool:
        for name, ok, took, out in pool.map(run, order):
            times[name] = took
            if not ok:
                failed.append((name, out))
    wall = time.time() - t0

    try:
        with open(os.devnull if args.exclude_suite else times_file, 'w') as f:
            for name in names:
                f.write('%.3f %s\n' % (times[name], name))
    except OSError:
        pass

    for name, out in failed:
        print('=' * 79)
        print('unit: FAILED: %s' % name)
        print(out)
    slowest = sorted(times.items(), key=lambda kv: -kv[1])[:3]
    print('unit: %d of %d test cases passed in %.0f s (%d at a time; slowest: %s)' %
          (len(names) - len(failed), len(names), wall, args.j,
           ', '.join('%.0f s %s' % (t, n[:40]) for n, t in slowest)))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
