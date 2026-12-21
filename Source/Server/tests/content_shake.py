# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

"""The content shake: tests of a mechanism must not depend on what content/ holds.

Copies content/ to .obj/shake, makes a few harmless edits (rewords descriptions,
changes template values, moves a placed item one tile, adds a zone with a painted
patch, adds a character and an item template), builds a seed and a test world
from the copy (init + tests/world/testworld.sim, as the Makefile does) and runs
the unit tests outside the "content" suite on it (MERC_TEST_WORLD). A test that
fails there leans on content.

  tests/content_shake.py            compare with tests/shake_allow.txt (make check)
  tests/content_shake.py --update   write the failing tests to tests/shake_allow.txt
  tests/content_shake.py --seed N   other edits (default 1)

A test may fail only if shake_allow.txt names it, and the list may only shrink:
a listed test that passes again fails the check until --update removes it.
"""
import argparse
import os
import random
import re
import shutil
import subprocess
import sys

SERVER = './merc-server'
TESTS = '.obj/tests/run-tests'
WORK = '.obj/shake'
ALLOW = 'tests/shake_allow.txt'


def edit_descriptions(rng, root, n):
    files = sorted(os.listdir(root + '/content/item_templates'))
    for name in rng.sample(files, n):
        path = root + '/content/item_templates/' + name
        text = open(path).read()
        text = re.sub(r'^(description\s*=\s*")(.*)(")$', r'\1\2 (shaken)\3', text, count=1, flags=re.M)
        open(path, 'w').write(text)


def edit_values(rng, root, n):
    files = sorted(os.listdir(root + '/content/item_templates'))
    done = 0
    for name in rng.sample(files, len(files)):
        path = root + '/content/item_templates/' + name
        text = open(path).read()
        m = re.search(r'^(value\s*=\s*)(\d+)$', text, flags=re.M)
        if m:
            text = text[:m.start()] + m.group(1) + str(int(m.group(2)) + 1) + text[m.end():]
            open(path, 'w').write(text)
            done += 1
            if done == n:
                return


def move_items(rng, root, n):
    directory = root + '/content/items'
    taken = set()
    entries = []
    for name in sorted(os.listdir(directory)):
        text = open(directory + '/' + name).read()
        mx = re.search(r'^x\s*=\s*(\d+)$', text, flags=re.M)
        my = re.search(r'^y\s*=\s*(\d+)$', text, flags=re.M)
        if mx and my:
            taken.add((int(mx.group(1)), int(my.group(1))))
            entries.append((name, int(mx.group(1)), int(my.group(1))))
    done = 0
    for name, x, y in rng.sample(entries, len(entries)):
        if (x + 1, y) in taken:
            continue
        path = directory + '/' + name
        text = open(path).read()
        text = re.sub(r'^(x\s*=\s*)\d+$', lambda m: m.group(1) + str(x + 1), text, count=1, flags=re.M)
        open(path, 'w').write(text)
        taken.add((x + 1, y))
        done += 1
        if done == n:
            return


def add_zone(root):
    open(root + '/content/zones/00777-shaken.toml', 'w').write('name = "Shaken"\neffects = [["fog", 10]]\n')
    row = '[' + ', '.join(['777' if i < 8 else '0' for i in range(32)]) + ']'
    blank = '[' + ', '.join(['0'] * 32) + ']'
    layer = 'zone = [\n' + ',\n'.join('  ' + (row if r < 8 else blank) for r in range(32)) + ',\n]\n'
    path = root + '/content/map/00-00.toml'
    text = open(path).read()
    assert 'zone = [' not in text
    open(path, 'w').write(text + layer)


def add_templates(root):
    for kind, last in (('char_templates', None), ('item_templates', None)):
        directory = root + '/content/' + kind
        names = sorted(os.listdir(directory))
        number = int(names[-1].split('-')[0]) + 1
        src = open(directory + '/' + names[len(names) // 2]).read()
        src = re.sub(r'^(name\s*=\s*").*(")$', r'\1Shaken\2', src, count=1, flags=re.M)
        open('%s/%04d-shaken.toml' % (directory, number), 'w').write(src)


def build(root, seed):
    rng = random.Random(seed)
    shutil.rmtree(root, ignore_errors=True)
    os.makedirs(root + '/from')
    shutil.copytree('content', root + '/from/content')
    for d in ('data', 'deploy'):
        os.symlink(os.path.abspath(d), root + '/from/' + d)
    edit_descriptions(rng, root + '/from', 20)
    edit_values(rng, root + '/from', 20)
    move_items(rng, root + '/from', 20)
    add_zone(root + '/from')
    add_templates(root + '/from')
    for cmd, log in (([SERVER, 'init', root + '/seed', '--from', root + '/from'], 'seed.log'),):
        with open(root + '/' + log, 'w') as f:
            if subprocess.run(cmd, stdout=f, stderr=subprocess.STDOUT).returncode:
                print(open(root + '/' + log).read()[-2000:])
                sys.exit('content shake: the edited content was refused: init failed')
    shutil.copytree(root + '/seed', root + '/testworld')
    with open(root + '/sim.log', 'w') as f:
        r = subprocess.run([os.path.abspath(SERVER), 'simulate', '--ticks', '10800', '--seed', '1', '--script',
                            os.path.abspath('tests/world/testworld.sim')],
                           cwd=root + '/testworld', stdout=f, stderr=subprocess.STDOUT)
    if r.returncode:
        print(open(root + '/sim.log').read()[-2000:])
        sys.exit('content shake: the test world script failed on the edited content')


def failing():
    env = dict(os.environ, MERC_TEST_WORLD=os.path.abspath(WORK + '/testworld/world.db'))
    p = subprocess.run([sys.executable, '-I', 'tests/run_unit.py', '--exclude-suite=content', TESTS], env=env,
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
    names = sorted(set(re.findall(r'^unit: FAILED: (.*)$', p.stdout, flags=re.M)))
    if p.returncode and not names:
        print(p.stdout[-3000:])
        sys.exit('content shake: the unit tests failed without naming a case')
    return names


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--update', action='store_true')
    ap.add_argument('--seed', type=int, default=1)
    args = ap.parse_args()
    build(WORK, args.seed)
    names = failing()
    if args.update:
        with open(ALLOW, 'w') as f:
            f.write('# tests/content_shake.py --update: test cases that still depend on content/ (only goes down)\n')
            f.writelines(n + '\n' for n in names)
        print('content shake: %d cases listed in %s' % (len(names), ALLOW))
        return 0
    allowed = set(l.rstrip('\n') for l in open(ALLOW) if not l.startswith('#')) if os.path.exists(ALLOW) else set()
    new = [n for n in names if n not in allowed]
    fixed = sorted(allowed - set(names))
    for n in new:
        print('content shake: depends on content/: %s' % n)
    for n in fixed:
        print('content shake: passes now, remove it from %s (--update): %s' % (ALLOW, n))
    return 1 if new or fixed else 0


if __name__ == '__main__':
    sys.exit(main())
