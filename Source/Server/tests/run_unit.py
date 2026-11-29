#!/usr/bin/env python3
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
"""
import argparse
import os
import re
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor


def case_names(binary):
    out = subprocess.run([binary, '-ltc'], stdin=subprocess.DEVNULL, capture_output=True, text=True, check=True).stdout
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


def main():
    ap = argparse.ArgumentParser(description='Run the unit test cases in parallel processes.')
    ap.add_argument('binary')
    ap.add_argument('-j', type=int, default=os.cpu_count() or 4, help='processes at a time (default: the CPUs)')
    ap.add_argument('extra', nargs=argparse.REMAINDER, help='more doctest options for every case')
    args = ap.parse_args()

    names = case_names(args.binary)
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
        with open(times_file, 'w') as f:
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
