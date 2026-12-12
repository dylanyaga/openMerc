# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

"""Writes tests/golden/golden2.sim, the second golden scenario, from the fresh
world. Run tests/golden/make_golden2.sh, which does both steps:

  python3 -I tests/golden/make_golden2.py SEED.db [PROBE.db] > tests/golden/golden2.sim

SEED.db is the fresh world (.obj/seed/world.db: make seed): the item
templates, placed items and map come from it. PROBE.db is the world a short
run (400 ticks) of the script made without it left behind: the numbers of
the NPCs the script talks to, shops at or attacks (they appear ~10 s after
the start, so their numbers follow from the two logins before then). After a
change to content/ or to this script: make_golden2.sh, then golden.sh
--record --only golden2.

The scenario reaches as much game code as a script can (tests/coverage.sh
shows how much):
  slot 1, a god (the creator password of tests/golden/golden2.conf): the god
    and staff commands; one takeable item of every item driver created,
    looked at, used and dropped; worn items put on and used; one placed item
    of every other driver visited, looked at and used; every spell learned
    and cast; build mode; usurping an NPC.
  slot 2, a normal player, moved around by the god (#send): talks to
    merchants and guards, shops, uses the depot in the bank, raises stats,
    groups with the god, is attacked by thieves (#enemy) and dies, comes
    back, and logs out in the tavern.
"""
import sqlite3
import sys

IF_TAKE = 1 << 2
MF_MOVEBLOCK = 1 << 0
MF_BANK = 1 << 6
MF_TAVERN = 1 << 7
# placement bit -> worn slot (gendefs.h PL_ / WN_)
PLACE_TO_WORN = [(1, 0), (2, 1), (4, 2), (8, 3), (32, 4), (64, 5), (128, 6), (512, 7), (256, 8), (2048, 8),
                 (1024, 9), (4096, 10)]
# skill numbers (Source/Common/skill_table.h) of the spells and the skills used actively
SPELLS = [("Light", 14), ("Recall", 15), ("Enhance", 16), ("Protection", 17), ("Magic", 11), ("Stun", 19),
          ("Curse", 20), ("Bless", 21), ("Identify", 22), ("Blast", 24), ("Heal", 26), ("Ghost", 27),
          ("Warcry", 35)]

GOD, PLAYER = 1, 2  # slots
GOD_CN = 1          # the first new character with seed 1
GOD_NAME, PLAYER_NAME = "Dorun", "Sorun"  # the names the fresh world gives them

# NPCs whose numbers don't depend on what the script does (the others respawn
# or move, so their numbers or the nearest one change from run to run)
STABLE = {"Sandra", "Jamil", "Thief"}

# takeable item templates tried per item driver
PER_DRIVER = 3
# the scenario's length (golden.sh reads the "# golden-ticks" line)
TICKS = 14400

# a player may say about one line a second (CHD_SAYCOUNT: +18 a line, -1 a tick, at most 126)
SAY_GAP = 19


class Script:
    def __init__(self):
        self.t = 0
        self.lines = []

    def at(self, tick):
        self.t = max(self.t, tick)

    def cmd(self, text, gap=4):
        self.lines.append("%-6d %s" % (self.t, text))
        self.t += gap

    def note(self, text):
        self.lines.append("# " + text)

    def god(self, text, gap=SAY_GAP):
        self.cmd("say " + text, max(gap, SAY_GAP))

    def player(self, text, gap=SAY_GAP):
        self.cmd("sayto %d %s" % (PLAYER, text), max(gap, SAY_GAP))

    def pcmd(self, text, gap=4):
        self.cmd("%s %d" % (text, PLAYER), gap)


class Probe:
    """NPC numbers from an earlier run's world.db"""

    def __init__(self, path):
        self.db = sqlite3.connect(path) if path else None

    def npc(self, name, x, y):
        if not self.db:
            return 0
        rows = self.db.execute("select id, x, y from characters where used = 1 and name = ?", (name,)).fetchall()
        if not rows:
            return 0
        return min(rows, key=lambda r: abs(r[1] - x) + abs(r[2] - y))[0]

    def cn(self, name):
        if not self.db:
            return 0
        row = self.db.execute("select id from characters where name = ? and flags & 32", (name,)).fetchone()
        return row[0] if row else 0

    def keys(self, name):
        if not self.db:
            return 0, 0
        row = self.db.execute("select pass1, pass2 from characters where name = ? and flags & 32",
                              (name,)).fetchone()
        return row if row else (0, 0)


def flag_tile(db, flag, near=(512, 512)):
    """the tile nearest to <near> with a map flag (MF_)"""
    best = None
    for cx, cy, flags in db.execute("select cx, cy, flags from map_chunks"):
        size = len(flags) // 1024
        for i in range(1024):
            f = int.from_bytes(flags[i * size:(i + 1) * size], "little")
            if f & flag and not f & MF_MOVEBLOCK:
                x, y = cx * 32 + i % 32, cy * 32 + i // 32
                d = abs(x - near[0]) + abs(y - near[1])
                if best is None or d < best[0]:
                    best = (d, x, y)
    return best[1], best[2]


def open_strip(db, length, near=(512, 512)):
    """(x, y, length): the start of the nearest row of <length> + 2 tiles with no
    flags and no item, with three such rows below it: room to drop one item
    per tile"""
    flags, items = {}, {}
    for cx, cy, f, it in db.execute("select cx, cy, flags, it from map_chunks"):
        fs, isz = len(f) // 1024, len(it) // 1024
        for i in range(1024):
            m = (cy * 32 + i // 32) * 1024 + cx * 32 + i % 32
            flags[m] = int.from_bytes(f[i * fs:(i + 1) * fs], "little")
            items[m] = int.from_bytes(it[i * isz:(i + 1) * isz], "little")
    free = lambda x, y: not flags.get(y * 1024 + x, 1) and not items.get(y * 1024 + x, 1)
    best = None
    for y in range(near[1] - 100, near[1] + 100):
        run = 0
        for x in range(near[0] - 200, near[0] + 200):
            run = run + 1 if all(free(x, y + d) for d in range(4)) else 0
            if run == length + 2:
                sx = x - length - 1
                d = abs(sx - near[0]) + abs(y - near[1])
                if best is None or d < best[0]:
                    best = (d, sx, y)
                run = 0
    return best[1], best[2], length


def god_commands(s):
    s.note("the god: commands")
    for c in ["#who", "#top", "#time", "#info", "#help", "#npclist", "#npclist Guard", "#listban", "#listimps",
              "#listgolden", "#listblack", "#effect", "#init", "#diffi", "#iinfo 5", "#tinfo 17", "#tinfo 1",
              "#seen Guard", "#info Guard", "#look Guard", "#lookinv Guard", "#lookequip Guard",
              "#lookdepot Guard", "#infrared", "#infrared", "#invisible", "#invisible", "#safe", "#safe",
              "#immortal", "#immortal", "#speedy", "#speedy", "#luck %s 10" % GOD_NAME, "#gold 1",
              "#ggold %s 100" % GOD_NAME, "#raise %s 50000" % GOD_NAME, "#lower %s 1000" % GOD_NAME,
              "#mark %s tested" % GOD_NAME, "#noluck %s" % GOD_NAME, "#nodesc %s" % GOD_NAME,
              "#nodesc %s" % GOD_NAME, "#nolist %s" % GOD_NAME, "#nolist %s" % GOD_NAME, "#nowho", "#nowho",
              "#notell", "#notell", "#noshout", "#noshout", "#nostaff", "#nostaff", "#sprite %s 2" % GOD_NAME,
              "#sprite %s 0" % GOD_NAME, "#purple", "#closenemey", "#closenemey", "#looting", "#looting",
              "#mayhem", "#mayhem", "#cap 100", "#cap 0", "#announce golden test", "#caution be careful",
              "#itell hello imps", "#stell hello staff", "#shout hello all", "#emote waves", "#me grins",
              "#bow", "#wave", "#afk away", "#afk", "#lag 5", "#lag 0", "#sort", "#sort a", "#spellignore",
              "#spellignore", "#fightback", "#fightback", "#write a note", "#unique", "#temple", "#recall",
              "#goto 512 512", "#goto n 3", "#goto Guard", "#goto 512 512", "#ipshow", "#greaterinv",
              "#greaterinv", "#respawn 17", "#save %s" % GOD_NAME, "#tell Guard hello",
              "#thrall Guard", "#summon Guard", "#summon Thief 0 2", "#slap Guard", "#force Guard hello",
              "#enemy Guard Thief", "#grolminfo", "#shutup Guard", "#seen %s" % GOD_NAME, "#leave", "#enter",
              "#usurp Guard", "#who", "#exit", "#goto 512 512"]:
        s.god(c)


def god_items(s, templates, strip):
    s.note("the god: one takeable item of every driver: create, look, use, drop")
    sx, sy, length = strip
    spot = [0]
    s.god("#goto %d %d" % (sx + 1, sy))

    def drop():
        # onto the next free tile of the strip (the god walks there)
        s.cmd("drop %d %d" % (sx + 1 + spot[0] % length, sy + 1 + spot[0] // length), 12)
        spot[0] += 1

    for slot in range(2):                        # empty the first slots (#write's note and such)
        s.cmd("inv 0 %d 0" % slot, 3)
        drop()
    seen = {}
    worn = {}
    for tid, name, driver, flags, placement in templates:
        if not flags & IF_TAKE:
            continue
        if placement:
            for pl, wn in PLACE_TO_WORN:
                if placement & pl and wn not in worn:
                    worn[wn] = tid
                    break
        if seen.get(driver, 0) >= PER_DRIVER:
            continue
        seen[driver] = seen.get(driver, 0) + 1
        s.god("#create %d" % tid)                # into the first free slot (0)
        s.cmd("inv 8 0 0", 3)                    # look at it
        s.cmd("invlook 0", 3)
        s.cmd("inv 6 0 %d" % GOD_CN, 12)         # use it (on oneself)
        s.cmd("inv 0 0 0", 3)                    # what is left of it: into the hand
        drop()                                   # and onto the floor
    s.note("the god: items used with another in the hand (mixing potions, joining parts, keys)")
    by_driver = {}
    for tid, name, driver, flags, placement in templates:
        if flags & IF_TAKE and driver:
            by_driver.setdefault(driver, []).append(tid)
    for driver, tids in sorted(by_driver.items()):
        if len(tids) < 2:
            continue
        for a, b in list(zip(tids, tids[1:]))[:1]:
            s.god("#create %d" % a)              # slot 0
            s.god("#create %d" % b)              # slot 1
            s.cmd("inv 0 1 0", 3)                # b into the hand
            s.cmd("inv 6 0 %d" % GOD_CN, 12)     # use a with b in the hand
            drop()                               # what is in the hand
            s.cmd("inv 0 0 0", 3)
            drop()
            s.cmd("inv 0 1 0", 3)
            drop()
    s.god("#goto 512 512")
    s.note("the god: wear things")
    for wn, tid in sorted(worn.items()):
        s.god("#create %d" % tid)
        s.cmd("inv 0 0 0", 3)                    # into the hand
        s.cmd("inv 1 %d 0" % wn, 6)              # swap with the worn slot
        s.cmd("inv 7 %d 0" % wn, 3)              # look at the worn item
        s.cmd("inv 5 %d %d" % (wn, GOD_CN), 8)   # use it
    s.cmd("mode 2", 3)
    s.cmd("mode 0", 3)
    s.cmd("mode 1", 3)


def god_places(s, placed):
    s.note("the god: one placed item of every driver: go there, look, use")
    seen = set()
    for iid, name, driver, x, y in placed:
        if driver in seen or not x:
            continue
        seen.add(driver)
        s.god("#goto %d %d" % (x + 1, y))
        s.cmd("lookitem %d %d" % (x, y), 3)
        s.cmd("use %d %d" % (x, y), 20)
        s.cmd("turn %d %d" % (x, y), 4)
    s.god("#goto 512 512")


def god_spells(s, probe):
    s.note("the god: learn and cast every spell")
    for name, nr in SPELLS:
        s.god("#skill %s %s 60" % (GOD_NAME, name))
    for name, nr in SPELLS:
        s.cmd("skill %d %d" % (nr, GOD_CN), 30)
    s.note("the god: the same spells at a thief")
    thief = probe.npc("Thief", 524, 549)
    s.god("#goto 523 548")
    for name, nr in SPELLS:
        if name not in ("Recall", "Identify"):
            s.cmd("skill %d %d" % (nr, thief), 30)
    s.cmd("attack %d" % thief, 200)
    s.god("#goto 512 512")
    s.note("the god: build mode")
    s.god("#build 1")
    s.cmd("drop 514 514", 6)
    s.cmd("pickup 514 514", 6)
    s.cmd("turn 514 514", 6)
    s.god("#build")


def player_session(s, probe, bank):
    s.note("slot 2: a normal player")
    s.at(120)
    s.cmd("newlogin %d" % PLAYER, 2)
    s.cmd("challenge 0x020E06 1 %d" % PLAYER, 30)
    for c in ["hello", "#who", "#help", "#time", "#seen %s" % GOD_NAME, "#allow %s" % GOD_NAME,
              "#ignore %s" % GOD_NAME, "#ignore %s" % GOD_NAME, "#iignore %s" % GOD_NAME,
              "#iignore %s" % GOD_NAME, "#follow self", "#gold 1", "#balance", "#tell %s hello" % GOD_NAME,
              "#shout hello", "#bow", "#wave", "#afk", "#afk", "#sort", "#spellignore", "#spellignore",
              "#fightback", "#fightback", "#noshout", "#noshout", "#notell", "#notell"]:
        s.player(c)
    s.note("slot 2: raise attributes and skills with the starting points")
    for n in range(12):
        s.pcmd("stat %d 1" % n, 3)


def player_town(s, probe, bank):
    """the god sends the player around; the player talks, shops, uses the depot"""
    s.note("slot 2: merchants, guards, the bank, the tavern (the god sends the player there)")
    sandra = probe.npc("Sandra", 525, 533)
    for (x, y, name, words) in [(525, 532, "Sandra", ["hello", "what's up", "buy", "sell", "list", "help"]),
                                (545, 529, "Jamil", ["hello", "buy"]),
                                (548, 513, "Ruth", ["hello", "buy"]),
                                (549, 501, "Geoffrey", ["hello", "who are you"]),
                                (513, 512, "Guard", ["hello", "pass", "who are you"]),
                                (508, 484, "Barkeeper", ["hello", "beer", "rest"])]:
        s.god("#send %s %d %d" % (PLAYER_NAME, x, y))
        if name in STABLE:
            s.pcmd("look %d" % probe.npc(name, x, y), 4)
        for w in words:
            s.player(w)
    s.god("#send %s %d %d" % (PLAYER_NAME, 525, 532))
    s.pcmd("inv 0 0 0", 3)                     # the gold taken out with #gold back into the purse
    s.pcmd("shop %d 0" % sandra, 6)            # buy what is in the first slot
    s.pcmd("shop %d 1" % sandra, 6)
    s.pcmd("shop %d 62" % sandra, 6)           # sell (62 and up: the player's items)
    s.pcmd("shop %d 63" % sandra, 6)
    s.god("#ggold %s 1000" % PLAYER_NAME)
    s.pcmd("shop %d 0" % sandra, 6)
    s.pcmd("inv 0 0 0", 3)                     # bought item into the hand
    s.pcmd("inv 1 8 0", 6)                     # wield it
    s.god("#send %s %d %d" % (PLAYER_NAME, bank[0], bank[1]))
    for c in ["#depot", "#deposit 1 0", "#balance", "#withdraw 1 0"]:
        s.player(c)
    s.pcmd("shop %d 0" % (0x8000 | 0), 6)      # (depot of the char under the cursor: none)
    s.pcmd("inv 2 10 0", 4)                    # money into the hand
    s.pcmd("give %d" % GOD_CN, 20)             # to the god
    s.god("#group %s" % PLAYER_NAME)
    s.player("#group %s" % GOD_NAME)
    s.player("#gtell hi group")
    s.player("#group")
    s.player("#follow %s" % GOD_NAME)
    s.player("#follow self")


def player_fight(s, probe, tavern):
    s.note("slot 2: thieves attack the player (#enemy) until the player dies; back at the temple")
    thief = probe.npc("Thief", 503, 528)
    s.god("#luck %s 0" % PLAYER_NAME)          # no rescue from the killing blow
    s.god("#send %s %d %d" % (PLAYER_NAME, 503, 526))
    s.pcmd("attack %d" % thief, 4)
    s.god("#enemy %d %s" % (thief, PLAYER_NAME), 300)
    for (x, y) in [(503, 535), (500, 543), (524, 543)]:
        co = probe.npc("Thief", x, y)
        s.god("#enemy %d %s" % (co, PLAYER_NAME), 200)
    s.pcmd("reset", 300)
    s.player("#who")
    # a clean logout: walk onto a tavern tile (a teleport can't land on one, act.cpp)
    s.god("#send %s %d %d" % (PLAYER_NAME, tavern[0], tavern[1]))
    s.pcmd("move %d %d" % (tavern[0], tavern[1]), 80)
    s.note("slot 2: log in again with the keys the character got")
    p1, p2 = probe.keys(PLAYER_NAME)
    s.cmd("login %d %d %d %d" % (probe.cn(PLAYER_NAME), p1, p2, PLAYER), 2)
    s.cmd("challenge 0x020E06 1 %d" % PLAYER, 30)
    s.player("hello again")
    s.pcmd("exit", 40)


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    db = sqlite3.connect(sys.argv[1])
    probe = Probe(sys.argv[2] if len(sys.argv) > 2 else None)
    templates = db.execute(
        "select id, name, driver, flags, placement from item_templates where used != 0 order by id").fetchall()
    placed = db.execute("select id, name, driver, x, y from items where used != 0 and carried = 0 "
                        "and driver != 0 order by id").fetchall()
    bank = flag_tile(db, MF_BANK)
    tavern = flag_tile(db, MF_TAVERN)

    s = Script()
    print("# The second golden scenario (tests/golden/golden.sh golden2), written by")
    print("# tests/golden/make_golden2.py from the fresh world: regenerate rather than edit.")
    print("# Runs with tests/golden/golden2.conf (the god's password).")
    print("# golden-ticks %d" % TICKS)
    s.note("slot 1: the god")
    s.cmd("newlogin", 2)
    s.cmd("challenge", 30)
    s.god("golden-creator", 10)
    s.god("#nowho")                            # (a toggle: back on below)
    player_session(s, probe, bank)
    god_commands(s)
    player_town(s, probe, bank)
    player_fight(s, probe, tavern)
    god_items(s, templates, open_strip(db, 80))
    god_places(s, placed)
    god_spells(s, probe)
    s.god("#tavern")                           # the god leaves at once
    s.note("ends at tick %d" % (s.t + 40))
    if s.t + 40 > TICKS:
        sys.exit("make_golden2: the script (%d ticks) is longer than TICKS (%d)" % (s.t + 40, TICKS))
    print("\n".join(s.lines))


if __name__ == "__main__":
    main()
