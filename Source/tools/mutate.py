#!/usr/bin/env python3
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

"""Mutation check: do the tests notice a change in the code?

Changes the code under test one small way at a time (a comparison, && and
||, += and -=, a return value, a number) and runs the program's tests on
each mutant: a mutant the tests don't notice ("MISSED") shows a gap in the
tests, unless it is equivalent (changes nothing a test could see).
remove_statements.py beside this file takes out whole statements instead,
all with one build: quicker for the many lines a big change touched.

One tool for all programs (--program):
  server  the doctest cases named by --tc (Source/Server)
  client  the unit tests, then the picture tests (tests/picture/)
  studio, spritestudio  the unit tests, or the cases named by --tc

Fast by design: the tests are built at -O1, each run stops at its first
difference (doctest --abort-after=1), and several
git worktrees work in parallel from one queue. The worktrees start from
HEAD plus the uncommitted changes under the program's folder (so a test
being written is the one checked); they are made under $TMPDIR (default
/tmp) and removed at the end. A client worktree builds into build/obj/mut*,
never build/linux.

Run from anywhere; files are relative to the program's folder:
  Source/tools/mutate.py --program server --tc 'characterize: generic NPCs*' src/game/npc/driver.cpp
  Source/tools/mutate.py --program server --tc '...' --function 'GenericBrain::high' --per-function 30 src/...
  Source/tools/mutate.py --program client src/game/input.cpp src/game/chat.cpp
  Source/tools/mutate.py --program spritestudio --tc '*spider*' src/figure/skeleton.cpp
  Source/tools/mutate.py --program client --only src/game/input.cpp:120:8,... src/game/input.cpp   (rerun some)

Prints one line per finished worker and a summary (counts, then every
MISSED mutant as file:line:column function | the mutated line); --results
keeps all results as JSON (rerun the survivors with --only after
improving the tests; --only picks from all candidates, whatever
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

SOURCE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# (pattern, replacement); None = the matched number plus one
PATTERNS = [
    (r' < ', ' <= '), (r' > ', ' >= '), (r' <= ', ' < '), (r' >= ', ' > '),
    (r' == ', ' != '), (r' != ', ' == '),
    (r' \+= ', ' -= '), (r' -= ', ' += '),
    (r'return 1;', 'return 0;'), (r'return 0;', 'return 1;'),
    (r' && ', ' || '), (r' \|\| ', ' && '),
    (r'(?<![\w\[])(\d+)(?![\w\]x])', None),
]

# a function definition: its name (group 1); the body runs from the "{" line to the next "}" line
SERVER_FUNCTION = re.compile(
    r'^(?:static )?(?:int|void|unsigned|bool|char|long|Character|Item|Effect)\s+\**((?:\w+::)?\w+)\([^;{]*\)(?: const)?\n\{',
    re.M)
# C and C-style C++ (the client): any return type at column 0 ("static void x(...)", "char *lookup(...)",
# "unsigned short f(...)"), a trailing // comment allowed
C_FUNCTION = re.compile(r'^(?:\w+[ \t]+)+\**[ \t]*(?:\w+::)?(\w+)\([^;{]*\)[ \t]*(?://[^\n]*)?\n\{', re.M)

# the C++ of the two Studios: any return type at column 0, templates and all; a member function may be const
CXX_FUNCTION = re.compile(r'^(?:[\w:<>,&*]+[ \t]+)+[&*]*(?:\w+::)?(\w+)\([^;{]*\)(?: const)?\n\{', re.M)


class Program:
    """what differs between the programs"""

    def __init__(self, name, folder, function, skip, build, tests, timeout, prepare=None, link=()):
        self.name = name
        self.root = os.path.join(SOURCE, folder)
        self.function = function
        self.skip = skip          # a line holding one of these is never mutated
        self.build = build        # jobs -> shell command, run in the worktree's program folder
        self.tests = tests        # args -> [commands]; the first that fails catches the mutant
        self.timeout = timeout
        self.prepare = prepare    # shell command run once in the real program folder
        self.link = link          # paths shared from the real program folder by a symlink


def client_build(jobs):
    return ('make -s -j%d PLATFORM=linux BUILD=build/obj/mut TEST_DIR=build/obj/mut-test EXTRA_CFLAGS=-O1 '
            'build/obj/mut-test/run-tests build/obj/mut-test/picture-tests' % jobs)


def studio(name, folder):
    return Program(
        name, folder, CXX_FUNCTION, ('"',),
        lambda jobs: 'make -s -j%d PLATFORM=linux BUILD=build/obj/mut OPT=-O1 build/obj/mut/run-tests' % jobs,
        lambda args: [['build/obj/mut/run-tests', '--abort-after=1'] + (['-tc=' + args.tc] if args.tc else [])],
        120)


PROGRAMS = {
    'server': Program(
        'server', 'Server', SERVER_FUNCTION, ('"', 'xlog', 'chlog'),
        lambda jobs: 'make -s -j%d OBJDIR=.obj/mut1 EXTRA_CXXFLAGS=-O1 .obj/mut1/tests/run-tests' % jobs,
        lambda args: [['.obj/mut1/tests/run-tests', '-tc=' + args.tc, '--abort-after=1']],
        120, prepare='make -s testworld', link=('.obj/testworld', '.obj/seed')),
    'client': Program(
        'client', 'Client', C_FUNCTION, ('"', 'xlog', 'tlog'), client_build,
        lambda args: [['build/obj/mut-test/run-tests', '--abort-after=1'],
                      ['tests/picture/run.sh', 'build/obj/mut-test/picture-tests']],
        120),
    'studio': studio('studio', 'Studio'),
    'spritestudio': studio('spritestudio', 'SpriteStudio'),
}


def run(cmd, cwd, **kw):
    return subprocess.run(cmd, cwd=cwd, shell=isinstance(cmd, str), **kw)


def make_mutants(prog, files, functions, per_function, seed):
    """[(id, file, function, line index, start, end, new text)] in a seeded order"""
    rng = random.Random(seed)
    out = []
    for f in files:
        text = open(os.path.join(prog.root, f)).read()
        lines = text.split('\n')
        for m in prog.function.finditer(text):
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
                if any(w in s for w in prog.skip) or t.startswith(('//', '/*', '*')):
                    continue
                for pat, rep in PATTERNS:
                    for mm in re.finditer(pat, s):
                        new = str(int(mm.group(1)) + 1) if rep is None else rep
                        cands.append((ln, mm.start(), mm.end(), new))
            rng.shuffle(cands)
            for ln, a, b, new in cands[:per_function]:
                out.append(('%s:%d:%d' % (f, ln + 1, a), f, name, ln, a, b, new))
    return out


def toplevel(prog):
    return run(['git', 'rev-parse', '--show-toplevel'], prog.root, capture_output=True, text=True,
               check=True).stdout.strip()


def local_changes(prog):
    """paths under the program folder (relative to it) changed or new in the working tree, and deleted ones"""
    prefix = os.path.relpath(prog.root, toplevel(prog)) + '/'
    st = run(['git', 'status', '--porcelain', '-uall', '--', '.'], prog.root, capture_output=True, text=True,
             check=True).stdout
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


def make_tree(prog, base, k, changed, deleted):
    """a worktree of HEAD with the uncommitted changes in it: (its folder, the program's folder in it)"""
    wt = os.path.join(base, 'wt%d' % k)
    with WORKTREE_LOCK:  # git's worktree bookkeeping is not safe for parallel adds
        run(['git', 'worktree', 'add', '-q', '--detach', wt, 'HEAD'], prog.root, check=True)
    root = os.path.join(wt, os.path.relpath(prog.root, toplevel(prog)))
    for rel in changed:
        dst = os.path.join(root, rel)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copy2(os.path.join(prog.root, rel), dst)
    for rel in deleted:
        if os.path.exists(os.path.join(root, rel)):
            os.remove(os.path.join(root, rel))
    for rel in prog.link:
        os.makedirs(os.path.dirname(os.path.join(root, rel)), exist_ok=True)
        os.symlink(os.path.join(prog.root, rel), os.path.join(root, rel))
    return wt, root


def setup_tree(prog, base, k, changed, deleted, build):
    wt, root = make_tree(prog, base, k, changed, deleted)
    r = run(build, root, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
    if r.returncode:
        sys.exit('mutate: the worktree %s does not build:\n%s' % (root, r.stderr[-2000:]))
    return wt, root


def run_tests(prog, args, root):
    """'caught', 'caught (hang)' or 'MISSED'"""
    # a crashed or hung mutant leaves its files behind: give each run its own
    # TMPDIR and empty it afterwards; beside the worktree, not in it: Studio's
    # tests look for a project in the folders above
    tmp = root[:-len(os.path.relpath(prog.root, toplevel(prog))) - 1] + '-tmp'
    shutil.rmtree(tmp, ignore_errors=True)
    os.makedirs(tmp)
    res = 'MISSED'
    try:
        for cmd in prog.tests(args):
            r = run(cmd, root, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                    timeout=args.timeout, env=dict(os.environ, TMPDIR=tmp))
            if r.returncode:
                res = 'caught'
                break
    except subprocess.TimeoutExpired:
        res = 'caught (hang)'
    shutil.rmtree(tmp, ignore_errors=True)
    return res


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('files', nargs='+', help="source files to mutate, relative to the program's folder")
    ap.add_argument('--program', required=True, choices=sorted(PROGRAMS))
    ap.add_argument('--tc', help="server and the Studios: doctest -tc pattern(s) of the tests to run, e.g. "
                    "'characterize: x*' (a comma separates patterns: write '*the special answers', not "
                    "'chat, the special*')")
    ap.add_argument('--function', action='append', default=[], help='only these functions (repeatable)')
    ap.add_argument('--per-function', type=int, default=3, help='mutants per function (default 3)')
    ap.add_argument('--sample', type=int, default=0, help='at most this many mutants in all (0 = no limit)')
    ap.add_argument('--seed', type=int, default=1234)
    ap.add_argument('--workers', type=int, default=4, help='parallel worktrees (default 4; /tmp space limits it)')
    ap.add_argument('--timeout', type=int, help='seconds per test command; longer counts as caught (default 120)')
    ap.add_argument('--only', default='', help='comma-separated mutant ids to run (from an earlier summary)')
    ap.add_argument('--results', help='JSON file to keep all results in')
    ap.add_argument('--list', action='store_true', help='only list the mutants')
    args = ap.parse_args()
    prog = PROGRAMS[args.program]
    if prog.name == 'server' and not args.tc:
        ap.error('the server needs --tc')
    if args.timeout is None:
        args.timeout = prog.timeout
    if args.results:
        args.results = os.path.abspath(args.results)

    # --only picks from every candidate, not from the sample --per-function would draw
    muts = make_mutants(prog, args.files, set(args.function), 10**9 if args.only else args.per_function, args.seed)
    if args.only:
        only = set(args.only.split(','))
        muts = [m for m in muts if m[0] in only]
        missing = only - {m[0] for m in muts}
        if missing:
            sys.exit('mutate: no such mutant: ' + ', '.join(sorted(missing)))
    if args.sample:  # from all over the files, not the first ones
        random.Random(args.seed).shuffle(muts)
        muts = muts[:args.sample]
    if args.list or not muts:
        for m in muts:
            print(m[0], m[2], '|', open(os.path.join(prog.root, m[1])).read().split('\n')[m[3]].strip())
        print('%d mutants' % len(muts))
        return

    if prog.prepare:
        run(prog.prepare, prog.root, check=True)
    jobs = max(1, (os.cpu_count() or 4) // args.workers)
    build = prog.build(jobs)
    base = tempfile.mkdtemp(prefix='merc-mutate-')
    free = shutil.disk_usage(base).free
    if free < args.workers * 800 * 1024 * 1024:
        print('mutate: warning: %.1f GB free in %s, each worktree needs ~0.4 GB (server) or ~0.7 GB (client)'
              % (free / 2**30, base), flush=True)
    changed, deleted = local_changes(prog)
    print('mutate: %d mutants, %d worktrees in %s (building at -O1)' % (len(muts), args.workers, base), flush=True)
    trees = []
    results = {}
    t0 = time.time()
    try:
        threads = []
        lock = threading.Lock()

        def setup(k):
            t = setup_tree(prog, base, k, changed, deleted, build)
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
        for wt, root in trees:
            if run_tests(prog, args, root) != 'MISSED':
                sys.exit('mutate: the tests fail without a mutant (in %s): fix them first' % root)

        todo = queue.Queue()
        for m in muts:
            todo.put(m)
        t0 = time.time()

        def worker(root):
            originals = {}
            while True:
                try:
                    mid, f, name, ln, a, b, new = todo.get_nowait()
                except queue.Empty:
                    break
                path = os.path.join(root, f)
                if f not in originals:
                    originals[f] = open(path).read()
                lines = originals[f].split('\n')
                old = lines[ln]
                lines[ln] = old[:a] + new + old[b:]
                try:
                    open(path, 'w').write('\n'.join(lines))
                    if run(build, root, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode:
                        res = 'nobuild'
                    else:
                        res = run_tests(prog, args, root)
                finally:
                    open(path, 'w').write(originals[f])
                with lock:
                    results[mid] = {'res': res, 'function': name, 'old': old.strip(), 'new': lines[ln].strip()}
                    if args.results:
                        json.dump(results, open(args.results, 'w'), indent=1)
            print('mutate: a worker is done (%d/%d mutants, %.0f s)' % (len(results), len(muts), time.time() - t0),
                  flush=True)
        threads = [threading.Thread(target=worker, args=(root,)) for wt, root in trees]
        for th in threads:
            th.start()
        for th in threads:
            th.join()
    finally:
        for wt, root in trees:
            run(['git', 'worktree', 'remove', '--force', wt], prog.root)
        run(['git', 'worktree', 'prune'], prog.root)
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
