#!/usr/bin/env python3
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

"""Which statements can go without a test noticing?

Takes out whole statements (a call, an assignment, ++ or --), one at a time,
and runs the unit tests that reach it. One no test notices ("MISSED") does
something nobody checks, or does nothing: look at each. "not run" is one no
test reaches. mutate.py beside this file changes conditions and numbers and
builds each mutant; this tool builds once, with a switch round every
statement, so thousands take minutes.

After a change to many places, ask for the lines that changed:
  Source/tools/remove_statements.py --program server --since HEAD~3
  Source/tools/remove_statements.py --program client --since v1.2 src/net src/game/chat.cpp
or for all statements of some files:
  Source/tools/remove_statements.py --program studio src/content/quests.cpp
and, with better tests, for the ones that were missed:
  Source/tools/remove_statements.py --program server --only src/game/god/god.cpp:530,src/game/world/map.cpp:189

Files and folders are relative to the program's folder. The uncommitted changes count.
The work is done in a git worktree under $TMPDIR (default /tmp), removed at
the end. Each test case runs in a process of its own, or with others that
pass alone, so every case must pass alone. Run nothing big beside it.
"""
import argparse
import concurrent.futures
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time

from mutate import PROGRAMS, local_changes, make_tree, run

HEADER = 'remove_statements.h'
SWITCHES = 65536
SWITCH = r'''/* made by tools/remove_statements.py: statement N is left out when REMOVE=N; REMOVE_SEEN=FILE notes which ones ran */
#ifdef __cplusplus
#include <fcntl.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>
inline unsigned char *removal_seen_map()
{
    static unsigned char none[%(size)d];
    const char *file = getenv("REMOVE_SEEN");
    if (!file) return none;
    int fd = open(file, O_RDWR | O_CREAT, 0600);
    if (fd < 0 || ftruncate(fd, %(size)d)) return none;
    void *map = mmap(nullptr, %(size)d, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    return map == MAP_FAILED ? none : (unsigned char *)map;
}
inline unsigned char *removal_seen = removal_seen_map();
inline int removal_number = getenv("REMOVE") ? atoi(getenv("REMOVE")) : -1;
inline bool removal_keeps(int number)
{
    removal_seen[number] = 1;
    return number != removal_number;
}
#endif
''' % {'size': SWITCHES}

STUDIO = ('make -k -j%d PLATFORM=linux BUILD=build/obj/mut OPT=-O1 EXTRA_CXXFLAGS="-g0 -include %s" build/obj/mut/run-tests',
          'build/obj/mut/run-tests')
# the build of the unit tests (jobs, the header) and the program it makes
BUILDS = {
    'server': ('make -k -j%d OBJDIR=.obj/mut EXTRA_CXXFLAGS="-O1 -g0 -include %s" .obj/mut/tests/run-tests',
               '.obj/mut/tests/run-tests'),
    'client': ('make -k -j%d PLATFORM=linux BUILD=build/obj/mut TEST_DIR=build/obj/mut-test '
               'EXTRA_CFLAGS="-O1 -g0 -include %s" build/obj/mut-test/run-tests', 'build/obj/mut-test/run-tests'),
    'studio': STUDIO,
    'spritestudio': STUDIO,
}

# ---- the statements ----

NO_STATEMENT = re.compile(
    r'^(return|if|for|while|else|do|switch|case|default|break|continue|using|typedef|static_assert|delete|throw|goto|public|'
    r'private|protected|template|struct|class|enum|namespace|friend|extern|static|const|constexpr|auto)\b')
LOG_ONLY = re.compile(r'\b(xlog|chlog|plog|tlog|debug|assert)\(')
NAME = r'\**[\w:.>\x01\x02-]+'  # \x01 a pair of (), \x02 of [], \x03 of {}: see folded()
CALL = re.compile('^' + NAME + r'(?:<[\w:, ]*>)?\x01;$')
ASSIGNMENT = re.compile('^' + NAME + r' (?:=|\+=|-=|\*=|/=|%=|\|=|&=|\^=) .*;$')
STEP = re.compile(r'^(?:' + NAME + r'(?:\+\+|--)|(?:\+\+|--)' + NAME + r');$')
FUNCTION = re.compile(r'^(?:[\w:<>,&*]+ +)*[&*]*((?:\w+::)*~?\w+)\(')
LONGEST = 15  # lines


def masked(lines):
    """the code of each line, every character where it was: comments are blanks, texts in quotes underscores"""
    def quoted(m):
        return m[0][0] + '_' * (len(m[0]) - 2) + m[0][-1]

    out, inside = [], False
    for s in lines:
        if inside:
            end = s.find('*/')
            if end < 0:
                out.append('')
                continue
            s, inside = ' ' * (end + 2) + s[end + 2:], False
        s = re.sub(r'"(?:\\.|[^"\\])*"', quoted, s)
        s = re.sub(r"'(?:\\.|[^'\\])'", quoted, s)
        s = re.sub(r'/\*.*?\*/|//.*$', lambda m: ' ' * len(m[0]), s)
        begin = s.find('/*')
        if begin >= 0:
            s, inside = s[:begin], True
        out.append(s.rstrip())
    return out


def folded(code):
    """the brackets that belong together as one character each"""
    while True:
        new = re.sub(r'\([^()\[\]{}]*\)', '\x01', code)
        new = re.sub(r'\[[^()\[\]{}]*\]', '\x02', new)
        new = re.sub(r'\{[^()\[\]{}]*\}', '\x03', new)
        if new == code:
            return code
        code = new


def statements(text):
    """[(first line, last line, function, the statement)], lines counted from 0; at most one begins in a line"""
    lines = text.split('\n')
    code = masked(lines)
    out, function, before = [], '', ';'
    for n, s in enumerate(code):
        if m := FUNCTION.match(s):
            function = m.group(1)
        t = s.strip()
        if not t:
            continue
        previous, before = before, t
        if not s.startswith(' ') or t.startswith(('#', '.')) or NO_STATEMENT.match(t) or not previous.endswith((';', '{', '}', ':')):
            continue
        last, whole = n, t
        while last + 1 < len(code) and last - n < LONGEST - 1 and not (
                whole.endswith(';') and not any(c in folded(whole) for c in '([{')):
            last += 1
            whole += ' ' + code[last].strip()
        shape = folded(whole)
        if any(c in shape for c in ')]}'):  # it goes on into the end of an enum or a list
            continue
        if (CALL.match(shape) or ASSIGNMENT.match(shape) or STEP.match(shape)) and not LOG_ONLY.search(whole):
            out.append((n, last, function, ' '.join(x.strip() for x in lines[n:last + 1])))
    return out


def switched(text, numbered):
    """the text with a switch round each of [(number, first line, last line)]"""
    lines = text.split('\n')
    ends = [len(s) for s in masked(lines)]
    for number, first, last in numbered:
        begin = len(lines[first]) - len(lines[first].lstrip())
        lines[last] = lines[last][:ends[last]] + ' }' + lines[last][ends[last]:]
        lines[first] = lines[first][:begin] + 'if (removal_keeps(%d)) { ' % number + lines[first][begin:]
    return '\n'.join(lines)


def changed_lines(prog, since):
    """{file: the numbers (from 0) of its lines that differ from the commit}, the uncommitted ones too"""
    diff = run(['git', 'diff', '-U0', '-M', '--relative', since, '--', '.'], prog.root, capture_output=True, text=True,
               errors='replace', check=True).stdout
    out, lines = {}, None
    for s in diff.splitlines():
        if s.startswith('+++ '):
            lines = out.setdefault(s[6:], set()) if s.startswith('+++ b/') else set()
        elif m := re.match(r'@@ -\S+ \+(\d+)(?:,(\d+))? @@', s):
            first = int(m.group(1)) - 1
            lines.update(range(first, first + int(m.group(2) or 1)))
    for rel in local_changes(prog)[0]:
        if rel not in out and rel.endswith('.cpp'):  # a new file git does not know yet
            out[rel] = set(range(len(open(os.path.join(prog.root, rel)).read().split('\n'))))
    return out


def find(prog, files, since, only):
    """[(id, file, first line, last line, function, statement)]"""
    wanted = changed_lines(prog, since) if since else None
    if not files and only:
        files = sorted({i.rsplit(':', 1)[0] for i in only})
    named = []
    for f in files or ['src']:  # a folder stands for its files
        path = os.path.join(prog.root, f)
        if os.path.isdir(path):
            named += sorted(os.path.relpath(os.path.join(d, x), prog.root) for d, _, inside in os.walk(path) for x in inside
                            if x.endswith('.cpp'))
        elif os.path.exists(path):
            named.append(f)
        else:
            sys.exit('remove_statements: no file or folder ' + path)
    files = [f for f in named if wanted is None or f in wanted]
    out = []
    for f in files:
        for first, last, function, statement in statements(open(os.path.join(prog.root, f)).read()):
            if wanted is None or wanted.get(f, set()) & set(range(first, last + 1)):
                out.append(('%s:%d' % (f, first + 1), f, first, last, function, statement))
    if only:
        missing = set(only) - {x[0] for x in out}
        if missing:
            sys.exit('remove_statements: no statement begins at ' + ', '.join(sorted(missing)))
        out = [x for x in out if x[0] in only]
    return out


# ---- the build ----

def build(prog, root, found):
    """the unit tests with a switch round every statement; those that cannot have one (in an enum, in an initialiser) are
    left out. The statements that have one."""
    command, _ = BUILDS[prog.name]
    header = os.path.join(root, HEADER)
    original = {f: open(os.path.join(root, f)).read() for f in {x[1] for x in found}}
    written = {}

    open(header, 'w').write(SWITCH)
    kept = list(enumerate(found))
    while True:
        for f, text in original.items():
            new = switched(text, [(number, x[2], x[3]) for number, x in kept if x[1] == f])
            if written.get(f) != new:
                open(os.path.join(root, f), 'w').write(new)
                written[f] = new
        r = run(command % (os.cpu_count() or 4, header), root, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True,
                errors='replace')
        if not r.returncode:
            return kept
        wrong = set()
        for m in re.finditer(r'^(?:\S*/)?(src/\S+?):(\d+):\d+: error', r.stderr, re.M):
            wrong |= {number for number, x in kept if x[1] == m.group(1) and x[2] <= int(m.group(2)) - 1 <= x[3]}
        if not wrong:
            errors = [s for s in r.stderr.splitlines() if 'error' in s or '***' in s]
            sys.exit('remove_statements: the tests do not build:\n' + '\n'.join(errors[:20]))
        for number, x in kept:
            if number in wrong:
                print('remove_statements: left out, no switch fits there: %s | %s' % (x[0], x[5]), flush=True)
        kept = [k for k in kept if k[0] not in wrong]


# ---- the tests ----

def pattern(name):
    """a case's name for doctest's -tc"""
    return name.replace('\\', '\\\\').replace(',', '\\,')


class Tests:
    def __init__(self, prog, root, base, workers):
        self.program = os.path.join(root, BUILDS[prog.name][1])
        self.base = base  # for the cases' files: beside the worktree, Studio's tests look for a project in the folders above
        self.root = root
        self.workers = workers
        self.room = threading.Semaphore(workers)  # never more test processes than this
        self.rest = concurrent.futures.ThreadPoolExecutor(workers)
        self.seconds = {}  # of each case
        self.quarrels = set()  # cases that fail together with every statement in its place
        self.said = {}     # by one that failed
        self.of = {}       # statement: [(seconds weighed by what else the case runs, the case)]

    def passes(self, names, limit, **env):
        with self.room, tempfile.TemporaryDirectory(dir=self.base) as tmp:
            try:
                r = run([self.program, '-tc=' + ','.join(pattern(n) for n in names), '--abort-after=1'], self.root,
                        env=dict(os.environ, TMPDIR=tmp, **env), stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                        stderr=subprocess.STDOUT, timeout=limit)
            except subprocess.TimeoutExpired:
                self.said[names[0]] = 'longer than %d s' % limit
                return False
        ran = re.search(rb'test cases: *(\d+) \| *(\d+) passed \| *0 failed', r.stdout)
        # (a name with a * in it may run others too)
        good = r.returncode == 0 and ran is not None and int(ran.group(1)) >= len(names)
        if not good:
            self.said[names[0]] = 'exit status %d: ' % r.returncode + r.stdout.decode(errors='replace')[-600:].strip()
        return good

    def look(self):
        """runs every case alone and notes which statements it reaches"""
        listed = run([self.program, '-ltc'], self.root, stdin=subprocess.DEVNULL, capture_output=True, text=True,
                     check=True).stdout
        names = [s for s in listed.splitlines() if s.strip() and not s.startswith('[doctest]') and set(s) != {'='}]

        def one(k):
            seen, start = os.path.join(self.base, 'seen%d' % k), time.time()
            good = self.passes([names[k]], 300, REMOVE_SEEN=seen)
            seconds = time.time() - start
            reached = [n for n, v in enumerate(open(seen, 'rb').read()) if v] if os.path.exists(seen) else []
            if os.path.exists(seen):
                os.remove(seen)
            return names[k], good, seconds, reached
        with concurrent.futures.ThreadPoolExecutor(self.workers) as pool:
            results = list(pool.map(one, range(len(names))))
        bad = [name for name, good, _, _ in results if not good]
        if bad:
            sys.exit('remove_statements: these cases fail alone, with every statement in its place:\n' +
                     '\n'.join(name + '\n' + self.said[name] for name in bad))
        for name, _, seconds, reached in results:
            self.seconds[name] = seconds
            for number in reached:
                self.of.setdefault(number, []).append((seconds * (20 + len(reached)), name))
        return len(names)

    def without(self, number):
        """what the tests say when the statement is gone: the likeliest twelve cases one after the other, then the others side
        by side, forty in one process, the slow ones alone"""
        if number not in self.of:
            return 'not run'
        names = [name for _, name in sorted(self.of[number])]
        alone = [n for n in names if self.seconds[n] > 1 or '*' in n]
        quick = [n for n in names if n not in alone]
        caught = threading.Event()

        def notice(cases):
            limit = max(10, 12 * sum(self.seconds[n] for n in cases))
            if caught.is_set() or self.passes(cases, limit, REMOVE=str(number)):
                return
            if len(cases) > 1 and not self.passes(cases, limit):  # they pass alone, but not these together: one by one
                self.quarrels.add(tuple(cases))
                for n in cases:
                    notice([n])
            else:
                caught.set()

        for n in quick[:12]:
            notice([n])
        batches = [quick[k:k + 40] for k in range(12, len(quick), 40)] + [[n] for n in alone]
        if not caught.is_set():
            for job in [self.rest.submit(notice, cases) for cases in batches]:
                job.result()
        return 'caught' if caught.is_set() else 'MISSED'

    def cost(self, number):
        return sum(self.seconds[name] for _, name in self.of.get(number, []))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('files', nargs='*', help="source files or folders, relative to the program's folder (with --since: only "
                    "these)")
    ap.add_argument('--program', required=True, choices=sorted(PROGRAMS))
    ap.add_argument('--since', help='only statements on lines that changed since this commit')
    ap.add_argument('--only', default='', help='comma-separated statements (file:line, from an earlier summary)')
    ap.add_argument('--workers', type=int, default=min(10, os.cpu_count() or 4), help='tests side by side (default 10)')
    ap.add_argument('--results', help='JSON file to keep all results in')
    ap.add_argument('--list', action='store_true', help='only list the statements')
    args = ap.parse_args()
    prog = PROGRAMS[args.program]
    only = [i for i in args.only.split(',') if i]
    if not (args.files or args.since or only):
        ap.error('which statements? --since COMMIT, --only, or files')
    results_file = os.path.abspath(args.results) if args.results else None

    found = find(prog, args.files, args.since, only)
    if args.list or not found:
        for x in found:
            print(x[0], x[4], '|', x[5])
        print('%d statements' % len(found))
        return
    if len(found) > SWITCHES:
        sys.exit('remove_statements: more than %d statements: name some files' % SWITCHES)

    if prog.prepare:
        run(prog.prepare, prog.root, check=True)
    base = tempfile.mkdtemp(prefix='merc-remove-')
    results, begin = {}, time.time()
    try:
        _, root = make_tree(prog, base, 0, *local_changes(prog))
        print('remove_statements: %d statements in %d files, building' % (len(found), len({x[1] for x in found})), flush=True)
        kept = build(prog, root, found)
        tests = Tests(prog, root, base, args.workers)
        cases = tests.look()
        print('remove_statements: built, %d cases pass alone (%.0f s)' % (cases, time.time() - begin), flush=True)
        said = time.time()
        with concurrent.futures.ThreadPoolExecutor(args.workers) as pool:
            order = sorted(kept, key=lambda k: tests.cost(k[0]))
            jobs = {pool.submit(tests.without, number): x for number, x in order}
            for job in concurrent.futures.as_completed(jobs):
                x = jobs[job]
                results[x[0]] = {'res': job.result(), 'function': x[4], 'statement': x[5]}
                if time.time() - said > 60:
                    said = time.time()
                    print('remove_statements: %d of %d (%.0f s)' % (len(results), len(kept), said - begin), flush=True)
    finally:
        run(['git', 'worktree', 'remove', '--force', os.path.join(base, 'wt0')], prog.root)
        run(['git', 'worktree', 'prune'], prog.root)
        shutil.rmtree(base, ignore_errors=True)

    if tests.quarrels:
        print('remove_statements: %d groups of cases fail together though each passes alone (they were run one by one)'
              % len(tests.quarrels))
    if results_file:
        json.dump(results, open(results_file, 'w'), indent=1)
    count = {res: sum(v['res'] == res for v in results.values()) for res in ('caught', 'MISSED', 'not run')}
    print('remove_statements: %s in %.0f s' % (', '.join('%s %d' % kv for kv in count.items()), time.time() - begin))
    for x in found:
        v = results.get(x[0])
        if v and v['res'] != 'caught':
            print('%-7s %s %s | %s' % (v['res'], x[0], v['function'], v['statement']))


if __name__ == '__main__':
    main()
