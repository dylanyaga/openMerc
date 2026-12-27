# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

"""The content shake: tests of a mechanism must not depend on what content/ holds, nor on the tests before them.

Copies content/ to .obj/shake, makes a few harmless edits (rewords descriptions,
changes template values, moves a placed item one tile, adds a zone with a painted
patch, adds a character and an item template), builds a seed and a test world
from the copy (init + tests/world/testworld.sim, as the Makefile does) and runs
the unit tests outside the "content" suite on it (MERC_TEST_WORLD), shuffled into
12 groups, each group in one process (tests/run_unit.py --groups).

  tests/content_shake.py                 make check runs this
  tests/content_shake.py --world-only    only the edited world (the Makefile does, when content/ or the server changed)
  tests/content_shake.py --tests-only    only the tests, on the world made before
  tests/content_shake.py --seed N        other edits (default 1)
  tests/content_shake.py --order-seed N  the order of an earlier run (it is printed)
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
    # the kinds of characters and the placed NPCs share their numbers
    for kind, sharing in (('char_templates', ['npcs']), ('item_templates', [])):
        directory = root + '/content/' + kind
        names = sorted(os.listdir(directory))
        taken = names + [name for other in sharing for name in os.listdir(root + '/content/' + other)]
        number = max(int(name.split('-')[0]) for name in taken) + 1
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
    os.symlink(os.path.abspath('../../Resources/Sprites'), root + '/from/sprites')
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


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--seed', type=int, default=1, help='other edits')
    ap.add_argument('--order-seed', type=int, default=None, help='the order of the cases (default: a new one)')
    ap.add_argument('--world-only', action='store_true')
    ap.add_argument('--tests-only', action='store_true')
    args = ap.parse_args()
    if not args.tests_only:
        build(WORK, args.seed)
    if args.world_only:
        return 0
    run = [sys.executable, '-I', 'tests/run_unit.py', '--exclude-suite=content', '--groups', '12']
    if args.order_seed is not None:
        run += ['--seed', str(args.order_seed)]
    env = dict(os.environ, MERC_TEST_WORLD=os.path.abspath(WORK + '/testworld/world.db'))
    p = subprocess.run(run + [TESTS], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                       errors='replace')
    print(p.stdout, end='')
    if p.returncode:
        print('content shake: a test above depends on what content/ holds, or on the cases before it. The last line '
              'names the command that\nruns the same order on the ordinary world: if it fails too, it is the order.')
    return 1 if p.returncode else 0


if __name__ == '__main__':
    sys.exit(main())
