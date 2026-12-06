#!/usr/bin/env python3
"""Mutation check of a characterisation test.

Changes the code under test one small way at a time (a comparison, && and
||, += and -=, a return value, a number) and runs the given test cases on
each mutant: a mutant the tests don't notice ("MISSED") shows a gap in the
test, unless it is equivalent (changes nothing a test could see).

Fast by design (CLAUDE.md, Tests): the test binary is built at -O1, the
tests run with --abort-after=1 (so a test should check each digest as soon
as it has it), and several git worktrees work in parallel from one queue.
The worktrees start from HEAD plus the uncommitted changes under
Source/Server (so a test being written is the one checked); they are made
under $TMPDIR (default /tmp) and removed at the end.

Run from Source/Server:
  tests/mutate.py --tc 'characterize: generic NPCs*' src/game/npc/driver.cpp
  tests/mutate.py --tc '...' --function 'GenericBrain::high' --per-function 30 src/game/npc/driver.cpp
  tests/mutate.py --tc '...' --only src/game/foo.cpp:120:8,... src/game/foo.cpp   (rerun some)

Prints one line per finished worker and a summary (counts, then every
MISSED mutant as file:line:column function | the mutated line); --results
keeps all results as JSON (rerun the survivors with --only after
improving the test; --only picks from all candidates, whatever
--per-function says).
"""
import argparse
import json
import os
import queue
import random
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time

SRV = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# (pattern, replacement); None = the matched number plus one
PATTERNS = [
    (r' < ', ' <= '), (r' > ', ' >= '), (r' <= ', ' < '), (r' >= ', ' > '),
    (r' == ', ' != '), (r' != ', ' == '),
    (r' \+= ', ' -= '), (r' -= ', ' += '),
    (r'return 1;', 'return 0;'), (r'return 0;', 'return 1;'),
    (r' && ', ' || '), (r' \|\| ', ' && '),
    (r'(?<![\w\[])(\d+)(?![\w\]x])', None),
]
FUNCTION = re.compile(r'^(?:static )?(?:int|void|unsigned|bool|char|long|Character|Item|Effect)\s+\**((?:\w+::)?\w+)\([^;{]*\)(?: const)?\n\{',
                      re.M)


def run(cmd, cwd, **kw):
    return subprocess.run(cmd, cwd=cwd, shell=isinstance(cmd, str), **kw)


def make_mutants(files, functions, per_function, seed):
    """[(id, file, function, line index, start, end, new text)] in a seeded order"""
    rng = random.Random(seed)
    out = []
    for f in files:
        text = open(os.path.join(SRV, f)).read()
        lines = text.split('\n')
        for m in FUNCTION.finditer(text):
            name = m.group(1)
            if functions and name not in functions and name.split('::')[-1] not in functions:
                continue
            first = text[:m.end()].count('\n')
            last = first
            while last < len(lines) and lines[last] != '}':
                last += 1
            cands = []
            for ln in range(first + 1, last):
                s = lines[ln]
                t = s.strip()
                if '"' in s or 'xlog' in s or 'chlog' in s or t.startswith(('//', '/*', '*')):
                    continue
                for pat, rep in PATTERNS:
                    for mm in re.finditer(pat, s):
                        new = str(int(mm.group(1)) + 1) if rep is None else rep
                        cands.append((ln, mm.start(), mm.end(), new))
            rng.shuffle(cands)
            for ln, a, b, new in cands[:per_function]:
                out.append(('%s:%d:%d' % (f, ln + 1, a), f, name, ln, a, b, new))
    return out


def local_changes():
    """paths under Source/Server (relative to it) changed or new in the working tree, and deleted ones"""
    top = run(['git', 'rev-parse', '--show-toplevel'], SRV, capture_output=True, text=True, check=True).stdout.strip()
    prefix = os.path.relpath(SRV, top) + '/'
    st = run(['git', 'status', '--porcelain', '-uall', '--', '.'], SRV, capture_output=True, text=True, check=True).stdout
    changed, deleted = [], []
    for line in st.splitlines():
        code, path = line[:2], line[3:]
        if ' -> ' in path:
            path = path.split(' -> ')[1]
        if not path.startswith(prefix):
            continue
        rel = path[len(prefix):]
        (deleted if 'D' in code else changed).append(rel)
    return changed, deleted


WORKTREE_LOCK = threading.Lock()


def setup_tree(base, k, changed, deleted, build):
    wt = os.path.join(base, 'wt%d' % k)
    with WORKTREE_LOCK:  # git's worktree bookkeeping is not safe for parallel adds
        run(['git', 'worktree', 'add', '-q', '--detach', wt, 'HEAD'], SRV, check=True)
    srv = os.path.join(wt, os.path.relpath(SRV, run(['git', 'rev-parse', '--show-toplevel'], SRV, capture_output=True,
                                                     text=True, check=True).stdout.strip()))
    for rel in changed:
        dst = os.path.join(srv, rel)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copy2(os.path.join(SRV, rel), dst)
    for rel in deleted:
        if os.path.exists(os.path.join(srv, rel)):
            os.remove(os.path.join(srv, rel))
    os.makedirs(os.path.join(srv, '.obj'), exist_ok=True)
    for w in ('testworld', 'seed'):
        os.symlink(os.path.join(SRV, '.obj', w), os.path.join(srv, '.obj', w))
    r = run(build, srv, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
    if r.returncode:
        sys.exit('mutate: the worktree %s does not build:\n%s' % (srv, r.stderr[-2000:]))
    return wt, srv


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('files', nargs='+', help='source files to mutate, relative to Source/Server')
    ap.add_argument('--tc', required=True, help="doctest -tc pattern(s) of the tests to run, e.g. 'characterize: x*' (a comma separates patterns: "
                    "write '*the special answers', not 'chat, the special*')")
    ap.add_argument('--function', action='append', default=[], help='only these functions (repeatable)')
    ap.add_argument('--per-function', type=int, default=3, help='mutants per function (default 3)')
    ap.add_argument('--sample', type=int, default=0, help='at most this many mutants in all (0 = no limit)')
    ap.add_argument('--seed', type=int, default=1234)
    ap.add_argument('--workers', type=int, default=4, help='parallel worktrees (default 4; /tmp space limits it)')
    ap.add_argument('--timeout', type=int, default=120, help='seconds per test run; longer counts as caught')
    ap.add_argument('--only', default='', help='comma-separated mutant ids to run (from an earlier summary)')
    ap.add_argument('--results', help='JSON file to keep all results in')
    ap.add_argument('--list', action='store_true', help='only list the mutants')
    args = ap.parse_args()

    # --only picks from every candidate, not from the sample --per-function would draw
    muts = make_mutants(args.files, set(args.function), 10**9 if args.only else args.per_function, args.seed)
    if args.only:
        only = set(args.only.split(','))
        muts = [m for m in muts if m[0] in only]
        missing = only - {m[0] for m in muts}
        if missing:
            sys.exit('mutate: no such mutant: ' + ', '.join(sorted(missing)))
    if args.sample:
        muts = muts[:args.sample]
    if args.list or not muts:
        for m in muts:
            print(m[0], m[2], '|', open(os.path.join(SRV, m[1])).read().split('\n')[m[3]].strip())
        print('%d mutants' % len(muts))
        return

    if not os.path.exists(os.path.join(SRV, '.obj', 'testworld')):
        run('make -s testworld', SRV, check=True)
    jobs = max(1, (os.cpu_count() or 4) // args.workers)
    build = 'make -s -j%d OBJDIR=.obj/mut1 EXTRA_CXXFLAGS=-O1 .obj/mut1/tests/run-tests' % jobs
    test = ['.obj/mut1/tests/run-tests', '-tc=' + args.tc, '--abort-after=1']
    base = tempfile.mkdtemp(prefix='merc-mutate-')
    free = shutil.disk_usage(base).free
    if free < args.workers * 500 * 1024 * 1024:
        print('mutate: warning: %.1f GB free in %s, each worktree needs ~0.4 GB' % (free / 2**30, base), flush=True)
    changed, deleted = local_changes()
    print('mutate: %d mutants, %d worktrees in %s (building at -O1)' % (len(muts), args.workers, base), flush=True)
    trees = []
    try:
        threads = []
        lock = threading.Lock()

        def setup(k):
            t = setup_tree(base, k, changed, deleted, build)
            with lock:
                trees.append(t)
        for k in range(args.workers):
            th = threading.Thread(target=setup, args=(k,))
            th.start()
            threads.append(th)
        for th in threads:
            th.join()
        if len(trees) < args.workers:
            sys.exit('mutate: setting up the worktrees failed')
        for wt, srv in trees:
            r = run(test, srv, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            if r.returncode:
                sys.exit('mutate: the tests fail without a mutant (in %s): fix them first' % srv)

        todo = queue.Queue()
        for m in muts:
            todo.put(m)
        results = {}
        t0 = time.time()

        def worker(srv):
            originals = {}
            while True:
                try:
                    mid, f, name, ln, a, b, new = todo.get_nowait()
                except queue.Empty:
                    break
                path = os.path.join(srv, f)
                if f not in originals:
                    originals[f] = open(path).read()
                lines = originals[f].split('\n')
                old = lines[ln]
                lines[ln] = old[:a] + new + old[b:]
                try:
                    open(path, 'w').write('\n'.join(lines))
                    if run(build, srv, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode:
                        res = 'nobuild'
                    else:
                        # a crashed or hung mutant leaves its test worlds behind: give each run
                        # its own TMPDIR inside the worktree and empty it afterwards
                        tmp = os.path.join(srv, '.mutate-tmp')
                        shutil.rmtree(tmp, ignore_errors=True)
                        os.makedirs(tmp)
                        try:
                            r = run(test, srv, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                                    stderr=subprocess.DEVNULL, timeout=args.timeout,
                                    env=dict(os.environ, TMPDIR=tmp))
                            res = 'caught' if r.returncode else 'MISSED'
                        except subprocess.TimeoutExpired:
                            res = 'caught (hang)'
                        shutil.rmtree(tmp, ignore_errors=True)
                finally:
                    open(path, 'w').write(originals[f])
                with lock:
                    results[mid] = {'res': res, 'function': name, 'old': old.strip(), 'new': lines[ln].strip()}
                    if args.results:
                        json.dump(results, open(args.results, 'w'), indent=1)
            print('mutate: a worker is done (%d/%d mutants, %.0f s)' % (len(results), len(muts), time.time() - t0),
                  flush=True)
        threads = [threading.Thread(target=worker, args=(srv,)) for wt, srv in trees]
        for th in threads:
            th.start()
        for th in threads:
            th.join()
    finally:
        for wt, srv in trees:
            run(['git', 'worktree', 'remove', '--force', wt], SRV)
        run(['git', 'worktree', 'prune'], SRV)
        shutil.rmtree(base, ignore_errors=True)

    counts = {}
    for v in results.values():
        counts[v['res']] = counts.get(v['res'], 0) + 1
    print('mutate: %s in %.0f s' % (', '.join('%s %d' % kv for kv in sorted(counts.items())), time.time() - t0))
    for mid, v in sorted(results.items()):
        if v['res'] == 'MISSED':
            print('MISSED %s %s | %s' % (mid, v['function'], v['new']))


if __name__ == '__main__':
    main()
