# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# openMerc server build
#
#   make                 build everything locally (no sudo, nothing installed;
#                        on every core: make -j1 for one at a time)
#   make clean           remove the build (keeps the two vendored libraries'
#                        objects, .obj/third_party; make distclean removes them too)
#   make asan            AddressSanitizer build of the server (.obj/asan/merc-server-asan)
#   make test            build and run the unit tests (tests/, doctest)
#   make test-asan       the same under AddressSanitizer
#   make check           all checks before a commit (tests/README.MD)
#   make coverage        what the unit tests reach (.obj/coverage/report.txt)
#   make format          format the code (../.clang-format; make check fails on
#                        unformatted code: check-format)
#   make run             run the server in the foreground from ./run (a local
#                        world, kept between runs: the first time a fresh one
#                        from content/); the web
#                        site at http://127.0.0.1:8080/ (web_port in server.conf)
#   make site            build the web site (site/) into .obj/web
#   make deps            install the packages needed to build, run and test (apt, sudo)
#   make install         deploy the server, the systemd service, the website and
#                        Caddy in front of it (sudo). The world: an existing
#                        $(SERVERDIR)/world.db stays; else the fresh world
#                        (.obj/seed). SITE_ADDRESS=merc.example.org for HTTPS
#                        (default :80, plain HTTP)
#   make install-data    replace $(SERVERDIR)/world.db with the fresh world (the old
#                        one is kept as world.db.replaced-<time>)
#
# The build is native x86_64: the records are laid out as the compiler
# does it (data.h).

CC      = gcc
CXX     = g++
DEBUG   = -g
# The server is C++20. -fwrapv -fno-strict-aliasing keep the semantics the
# legacy code was written against (wrapping signed overflow, type punning).
OPT     = -O3
# WERROR: the checks and test builds set it to -Werror; a plain make only shows a warning (another compiler may have
# more of them)
WERROR   =
CXXFLAGS = -std=gnu++20 -Wall -Wshadow -Wformat=2 $(WERROR) $(OPT) $(DEBUG) -fwrapv -fno-strict-aliasing -Isrc -I.. -isystem ../Common/third_party/nanopb -isystem $(SQLITE_DIR) -isystem $(HTTPLIB_GEN) $(EXTRA_CXXFLAGS)
LDFLAGS = $(DEBUG) $(EXTRA_LDFLAGS)
LIBS    = -lm -lz -lcrypt -pthread

OBJDIR     = .obj

# every core unless -j is given (NPROC is also used by make check)
NPROC := $(shell nproc 2>/dev/null || echo 4)
ifeq ($(filter -j%,$(MAKEFLAGS)),)
MAKEFLAGS += -j$(NPROC)
endif
# without make's built-in rules (none is used here): it tried them all on each of the 15000 files of content/, 6 seconds
# before a test world was known to be up to date
MAKEFLAGS += -r

# The vendored libraries are compiled once into THIRD_OBJ, shared by every
# variant (normal, ASan, tests): the path doesn't follow OBJDIR, and
# it is third-party code, so no -g, no sanitizer, no warnings. make clean
# keeps them (they only change when the vendored sources do).
THIRD_OBJ    = .obj/third_party
# SQLite (../third_party/sqlite/README.md)
SQLITE_DIR   = ../third_party/sqlite
SQLITE_OBJ   = $(THIRD_OBJ)/sqlite3.o
# cpp-httplib (../third_party/httplib/README.md) is one header with all of
# its code inline, which took ~30 s to compile in each of the three files
# that include it. It is split the way upstream's split.py does (the part
# between the two border lines becomes httplib.cc, without "inline"), and
# the server includes the generated declarations header instead.
HTTPLIB_SRC  = ../third_party/httplib/httplib.h
HTTPLIB_GEN  = $(THIRD_OBJ)/httplib
HTTPLIB_H    = $(HTTPLIB_GEN)/httplib.h
HTTPLIB_OBJ  = $(THIRD_OBJ)/httplib.o
THIRD_OBJS   = $(SQLITE_OBJ) $(HTTPLIB_OBJ)
SQLITE_FLAGS = -DSQLITE_DQS=0 -DSQLITE_THREADSAFE=1 -DSQLITE_DEFAULT_MEMSTATUS=0 \
	-DSQLITE_OMIT_DEPRECATED -DSQLITE_OMIT_SHARED_CACHE -DSQLITE_OMIT_LOAD_EXTENSION \
	-DSQLITE_LIKE_DOESNT_MATCH_BLOBS -DSQLITE_DEFAULT_FOREIGN_KEYS=1
SERVER_BIN = merc-server

# in link order (kept from the flat layout)
SERVER_SRCS = src/app/serve.cpp src/app/game_log.cpp src/core/world.cpp src/game/world/tick.cpp src/game/session/view_sync.cpp src/game/commands/command_parser.cpp src/game/session/login_flow.cpp src/game/session/passwords.cpp src/game/characters/act.cpp src/game/motions/motion.cpp src/game/actions/action.cpp \
	src/game/npc/driver.cpp src/game/god/god.cpp src/game/god/god_info.cpp src/game/god/god_creatures.cpp src/game/characters/do.cpp src/game/commands/commands.cpp src/game/commands/chat_command.cpp src/game/commands/command_steps.cpp src/game/commands/player.cpp src/game/commands/staff.cpp src/game/commands/imp.cpp src/game/commands/god.cpp src/game/commands/god_debug.cpp src/game/commands/greater_god.cpp src/game/commands/creator.cpp src/game/commands/poh_leader.cpp src/game/commands/command_help.cpp src/game/world/global_tick.cpp src/game/world/weather.cpp \
	src/game/items/item_use.cpp src/game/items/kinds/item_kind.cpp src/game/items/kinds/families.cpp src/game/items/kinds/floor.cpp src/game/items/kinds/doors.cpp src/game/items/kinds/teleport.cpp src/game/items/kinds/shrines.cpp src/game/items/kinds/create.cpp src/game/items/kinds/mines.cpp src/game/items/kinds/pentagram.cpp src/game/items/kinds/spawn.cpp src/game/items/kinds/magic.cpp src/game/items/kinds/crafting.cpp src/game/items/item_doors.cpp \
	src/game/items/item_create.cpp src/game/items/item_info.cpp \
	src/game/items/item_teleport.cpp \
	src/game/items/item_pentagram.cpp \
	src/game/items/item_tick.cpp src/game/items/item_step.cpp src/game/items/item_look.cpp \
	src/game/effects/effect_kind.cpp src/game/effects/effects.cpp src/game/effects/graves.cpp src/game/npc/npc_actions.cpp src/game/npc/orders.cpp src/game/npc/driver_generic.cpp \
	src/game/world/populate.cpp src/core/helper.cpp src/game/skills/skill_driver.cpp src/game/skills/spell_steps.cpp src/game/skills/identify.cpp src/game/skills/targeted.cpp src/game/skills/targeted_spells.cpp src/game/skills/hostile.cpp src/game/skills/hostile_spells.cpp src/game/skills/spells.cpp src/game/skills/skills.cpp \
	src/game/npc/conversation.cpp src/game/world/area.cpp src/game/world/sprite_table.cpp src/game/world/path.cpp src/game/world/visibility.cpp src/game/world/map.cpp src/game/session/messages.cpp src/game/characters/stats.cpp src/game/characters/character_rules.cpp src/game/characters/player_rules.cpp src/game/characters/stat.cpp src/game/world/sight.cpp src/game/characters/lookup.cpp src/game/characters/combat.cpp src/game/characters/inventory.cpp src/game/characters/look.cpp src/game/characters/shop.cpp src/game/characters/depot.cpp src/game/characters/creation.cpp src/game/world/placement.cpp src/game/world/tick_counters.cpp src/game/npc/brains/stunrun_brain.cpp \
	src/game/npc/brains/city_attack_brain.cpp src/game/npc/brains/malte_brain.cpp src/game/npc/lab9.cpp src/core/rdtsc.cpp \
	src/app/sim.cpp src/app/config.cpp src/app/app.cpp src/app/log.cpp src/app/main.cpp src/app/cli.cpp \
	src/app/admin_commands.cpp src/app/player_commands.cpp src/app/console.cpp src/storage/checkpoint.cpp src/app/attach.cpp \
	src/app/lineedit.cpp src/net/connection.cpp src/net/packet_stats.cpp src/app/profiler.cpp src/game/session/motd.cpp src/net/netserver.cpp src/app/game_net.cpp src/app/game.cpp src/app/content_commands.cpp \
	src/game/npc/brains/npc_brain.cpp src/game/npc/brains/unknown_brain.cpp src/game/npc/brains/brain_base.cpp src/game/npc/brains/generic_brain.cpp src/game/npc/looting.cpp src/game/npc/brains/scripted_brain.cpp src/game/npc/sights/npc_sight.cpp src/game/npc/sights/city_guard_sight.cpp src/storage/storage.cpp \
	src/storage/db/db.cpp src/storage/db/db_schema.cpp src/storage/db/record_db.cpp src/storage/db/globals_db.cpp src/storage/db/recipes_db.cpp src/storage/db/zones_db.cpp src/storage/db/areas_db.cpp src/storage/db/sprites_db.cpp src/storage/db/quests_db.cpp src/storage/db/text_files_db.cpp \
	src/game/quests/quest_book.cpp src/game/quests/quest_log.cpp src/game/quests/quest_goals.cpp src/game/quests/quest_items.cpp src/game/quests/quest_gifts.cpp src/game/quests/quest_rules.cpp src/game/quests/quest_view.cpp \
	src/storage/db/record_fields.cpp src/storage/db/slot_split.cpp src/storage/db/map_db.cpp src/storage/db/world_db.cpp \
	src/storage/snapshot.cpp src/storage/content.cpp src/storage/content_files.cpp src/storage/record_toml.cpp src/web/web.cpp \
	src/web/web_api.cpp src/web/json.cpp \
	src/game/items/item_pool.cpp \
	src/game/session/ban_list.cpp src/game/session/name_filter.cpp
# objects under .obj/src/ (.obj/web/ is the built site)
# the code both programs share (Common/): the protocol's framing, the
# generated messages and the nanopb runtime (third-party and generated files
# are built as they are, warnings off)
COMMON_OBJS  = $(addprefix $(OBJDIR)/common/,envelope.o toml.o quote.o sprite_book.o sprite_numbers.o sprite_ids.o sprite_change.o area_text.o content_text.o content_read.o placed.o placed_item.o placed_npc.o zone_text.o recipe_text.o quest_text.o knowledge_text.o knowledge_talk.o game_tables.o merc.pb.o pb_common.o pb_decode.o pb_encode.o)
SERVER_OBJS = $(SERVER_SRCS:%.cpp=$(OBJDIR)/%.o) $(COMMON_OBJS)

# header dependencies: each compile writes <object>.d (-MMD -MP: the headers
# that object includes), read back below. An object without its .d is
# rebuilt (the empty rule for the .d files), so a build from before this or
# a lost .d never misses a header change.
DEPFLAGS = -MMD -MP

SERVERDIR = /home/merc
# the web site's address for Caddy (a domain name = HTTPS) and merc-server's web port
# (Caddy forwards to it and a new server.conf gets it as web_port; 8080 taken
# on this machine? make install WEB_PORT=8090)
SITE_ADDRESS ?= :80
WEB_PORT  ?= 8080
# what the old make install copied there (cp -R Web/*), removed by make install
OLD_WEB   = /var/www/html
OLD_WEB_FILES = bugs.html changes.html contact.html creators.html download.html favicon.ico index.html \
	links.html manual.html privacy.html terms.html \
	gfx/back4.gif gfx/barsmall.gif gfx/bullet.gif gfx/garg3.gif gfx/god.png gfx/logo.gif
USERNAME := $(shell logname 2>/dev/null || id -un)

.PHONY: format check-format check-headers all clean distclean asan san-bin test-san fuzz-bin fuzz test-deep play run deps install install-data test test-serial test-asan check seed testworld \
	check-unit check-site check-smoke check-smoke-asan check-bans check-shake check-shake-after \
	site coverage

all: $(SERVER_BIN)

$(SERVER_BIN): $(SERVER_OBJS) $(THIRD_OBJS)
	$(CXX) $(LDFLAGS) -o $@ $(SERVER_OBJS) $(THIRD_OBJS) $(LIBS)

$(SQLITE_OBJ): $(SQLITE_DIR)/sqlite3.c $(SQLITE_DIR)/sqlite3.h
	@mkdir -p $(dir $@)
	$(CC) -O2 -w $(SQLITE_FLAGS) -o $@ -c $<

# the split header and httplib.cc are written together
$(HTTPLIB_H): $(HTTPLIB_SRC)
	@mkdir -p $(HTTPLIB_GEN)
	awk -v H=$(HTTPLIB_GEN)/httplib.h.tmp -v C=$(HTTPLIB_GEN)/httplib.cc \
		'BEGIN { print "// generated by the Makefile from $(HTTPLIB_SRC)" > C; \
		         print "#include \"httplib.h\"\nnamespace httplib {" > C } \
		 /^\/\/ -{20,}$$/ { n++; impl = !impl; next } \
		 impl { gsub(/inline /, ""); print > C; next } \
		 { print > H } \
		 END { print "} // namespace httplib" > C; if (n != 2) exit 1 }' $< || \
		{ echo "$<: expected the two border lines of upstream's split layout"; exit 1; }
	mv $(HTTPLIB_GEN)/httplib.h.tmp $@

$(HTTPLIB_OBJ): $(HTTPLIB_H)
	$(CXX) -std=gnu++20 -O2 -w -I$(HTTPLIB_GEN) -o $@ -c $(HTTPLIB_GEN)/httplib.cc

# (their headers are read from the .d files too: a list written by hand had missed one)
$(OBJDIR)/common/%.o: ../Common/%.cpp $(OBJDIR)/common/%.d
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(DEPFLAGS) -o $@ -c $<
	@touch $@

$(OBJDIR)/common/merc.pb.o: ../Common/proto/gen/merc.pb.c ../Common/proto/gen/merc.pb.h
	@mkdir -p $(dir $@)
	$(CC) -O2 $(DEBUG) -w $(EXTRA_CXXFLAGS) -I../Common/third_party/nanopb -o $@ -c $<

$(OBJDIR)/common/%.o: ../Common/third_party/nanopb/%.c
	@mkdir -p $(dir $@)
	$(CC) -O2 $(DEBUG) -w $(EXTRA_CXXFLAGS) -o $@ -c $<

$(OBJDIR)/src/%.o: src/%.cpp $(OBJDIR)/src/%.d $(HTTPLIB_H)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(DEPFLAGS) -o $@ -c $<
	@touch $@

# unit tests (tests/*.cpp, doctest from ../third_party/doctest): every
# server object except main.o, linked into one runner; make test runs each
# test case in its own process, side by side (tests/run_unit.py)
TEST_SRCS = $(wildcard tests/*.cpp)
TEST_OBJS = $(TEST_SRCS:tests/%.cpp=$(OBJDIR)/tests/%.o)
TEST_BIN  = $(OBJDIR)/tests/run-tests

# the tests' own code is not optimized: that took 17 of the 21 seconds a changed test file needed. The server's code in
# the runner is the same as in merc-server
# (their expected texts may be formats made at run time)
TEST_CXXFLAGS = $(filter-out $(OPT),$(CXXFLAGS)) -Werror -Wno-format-nonliteral -O0

# (the rules look at the whole world after every tick of a random game)
$(OBJDIR)/tests/world_rules.o $(OBJDIR)/tests/test_random_play.o $(OBJDIR)/tests/test_random_world.o: TEST_CXXFLAGS += -O2

# the worlds the tests start from (there are no .dat files any more):
#   seed       merc-server init: content/ loaded into an empty world.db and
#              populated (the NPCs come 10 s after the start). The smoke tests
#              start from it; make install-data installs it.
#   shakeworld a test world from slightly edited content/, for check-shake
#   testworld  the seed after the test world script's ten game minutes (NPCs up,
#              two players): the unit tests and the web tests
CONTENT_FILES := $(shell find content -name '*.toml' 2>/dev/null)
# the names of the sprites: a folder is newer than the worlds when a picture was added, renamed or removed
SPRITE_NAMES := $(shell find ../../Resources/Sprites -name '.*' -prune -o -type d -print 2>/dev/null)
SEED_DIR      = ./$(OBJDIR)/seed
TESTWORLD_DIR = ./$(OBJDIR)/testworld
SEED      = $(SEED_DIR)/world.db
TESTWORLD = $(TESTWORLD_DIR)/world.db
SHAKEWORLD = ./$(OBJDIR)/shake/testworld/world.db
seed: $(SEED)
testworld: $(TESTWORLD)
$(SEED): $(SERVER_BIN) $(CONTENT_FILES) $(SPRITE_NAMES) data/badnames.txt data/badwords.txt deploy/server.conf.example
	rm -rf $(SEED_DIR)
	./$(SERVER_BIN) init $(SEED_DIR) --from . > $(OBJDIR)/seed.log 2>&1 || { cat $(OBJDIR)/seed.log; exit 1; }
$(TESTWORLD): $(SEED) tests/world/testworld.sim
	rm -rf $(TESTWORLD_DIR)
	cp -r $(SEED_DIR) $(TESTWORLD_DIR)
	cd $(TESTWORLD_DIR) && $(CURDIR)/$(SERVER_BIN) simulate --ticks 10800 --seed 1 \
		--script $(CURDIR)/tests/world/testworld.sim > sim.log 2>&1 || { tail -20 sim.log; exit 1; }

# (after the worlds are named: a prerequisite is read where it stands)
test: $(TEST_BIN) $(TESTWORLD)
	tests/run_unit.py $(TEST_BIN)

# the same cases one after another in one process (doctest's own runner;
# options in ARGS, e.g. ARGS='-tc="saying: *"')
test-serial: $(TEST_BIN) $(TESTWORLD)
	$(TEST_BIN) $(ARGS) </dev/null

$(SHAKEWORLD): $(SERVER_BIN) $(CONTENT_FILES) $(SPRITE_NAMES) data/badnames.txt data/badwords.txt deploy/server.conf.example \
		tests/world/testworld.sim tests/content_shake.py
	python3 -I tests/content_shake.py --world-only

# everything to run before a commit: unit tests and a
# real login over the network, also under AddressSanitizer. Needs gdb and
# python3. The builds (normal, unit tests, ASan) and the two test worlds first,
# then the checks side by side; each check's output is printed in one piece
# when it finishes. The smoke tests use different ports.
# the vendored objects first (shared by the variants' sub-makes), then all the
# builds, then the checks side by side (each check also names what it runs
# on, so it works alone; starting the checks while the ASan build still
# compiles saved nothing: the machine is busy either way)
check:
	$(MAKE) $(THIRD_OBJS)
	$(MAKE) $(TEST_BIN) $(SERVER_BIN) asan WERROR=-Werror
	$(MAKE) $(TESTWORLD) $(SHAKEWORLD)
	$(MAKE) --output-sync=target check-unit check-site check-smoke \
		check-smoke-asan check-format check-headers check-proto check-bans check-shake-after
	@echo "check: all passed"

# the code style (../.clang-format), with the pinned clang-format
CLANG_FORMAT = ../tools/clang-format
FORMAT_FILES = $(shell find src tests ../Common -not -path '*/third_party/*' -not -path '*/proto/gen/*' \( -name '*.cpp' -o -name '*.h' -o -name '*.c' \) | sort)
format:
	$(CLANG_FORMAT) -i $(FORMAT_FILES)
check-headers:
	@python3 -I ../tools/headers.py --check && echo "check-headers: OK"

# the protocol's generated files (Common/proto/gen/) are committed; `make proto`
# regenerates them from merc.proto (needs python3 venv + network once)
.PHONY: proto check-proto
proto:
	@../Common/proto/generate.sh
check-proto:
	@../Common/proto/generate.sh --check && echo "check-proto: OK"

check-format:
	@$(CLANG_FORMAT) --dry-run --Werror $(FORMAT_FILES) && echo "check-format: OK" || \
		{ echo "check-format: run make format"; exit 1; }

# every case alone in its process; that none depends on the ones before it
# is check-shake's part
check-unit: $(TEST_BIN) $(TESTWORLD)
	tests/run_unit.py $(TEST_BIN)
check-site: $(SERVER_BIN)
	tests/web/site_test.sh ./$(SERVER_BIN)
check-smoke: $(SERVER_BIN) $(SEED)
	SMOKE_PORT=15555 tests/smoke/smoke_test.sh ./$(SERVER_BIN)
check-smoke-asan: asan $(SEED)
	SMOKE_PORT=15556 tests/smoke/smoke_test.sh $(OBJDIR)/asan/merc-server-asan
# the unit tests outside the content suite once more, shuffled, on a world made from slightly edited content/: none may
# depend on content/ or on the cases before it (tests/content_shake.py); after check-unit: two sets of unit tests
# at once do not fit in memory
check-shake: $(TEST_BIN) $(SHAKEWORLD)
	python3 -I tests/content_shake.py --tests-only
# in make check: after the unit tests, while the smoke tests, which mostly wait, go on
check-shake-after: check-unit
	$(MAKE) check-shake

# what the code may not contain (tests/bans.toml)
check-bans:
	python3 -I ../tools/bans.py ../tools/bans.toml tests/bans.toml

# what the unit tests reach (tests/coverage.sh)
coverage:
	tests/coverage.sh

# the unit tests under AddressSanitizer
test-asan:
	$(MAKE) test OBJDIR=$(OBJDIR)/asan \
		EXTRA_CXXFLAGS="-fsanitize=address -fno-omit-frame-pointer" EXTRA_LDFLAGS="-fsanitize=address"

# (the server's objects first: of an inline function both have, the linker keeps the first one, the optimized)
$(TEST_BIN): $(filter-out $(OBJDIR)/src/app/main.o,$(SERVER_OBJS)) $(TEST_OBJS) $(THIRD_OBJS)
	$(CXX) $(LDFLAGS) -o $@ $^ $(LIBS)

$(OBJDIR)/tests/%.o: tests/%.cpp $(OBJDIR)/tests/%.d $(HTTPLIB_H)
	@mkdir -p $(dir $@)
	$(CXX) $(TEST_CXXFLAGS) $(DEPFLAGS) -I. -I../third_party/doctest -DMERC_SOURCE_DIR='"$(CURDIR)"' -o $@ -c $<
	@touch $@

PB_OBJS  = $(addprefix $(OBJDIR)/common/,merc.pb.o pb_common.o pb_decode.o pb_encode.o)
DEPFILES = $(patsubst %.o,%.d,$(filter-out $(PB_OBJS),$(SERVER_OBJS)) $(TEST_OBJS))
$(DEPFILES):
include $(wildcard $(DEPFILES))

# the memory-safety builds (tests/README.MD): ASan + UBSan (incl. array bounds
# inside records) + the checked build's index asserts, zero-initialised locals
# san-bin the server (test-deep runs the unit tests under it), test-san the
# unit tests.
SAN_CXXFLAGS = -fsanitize=address,undefined -fsanitize=bounds-strict -fsanitize-recover=undefined,bounds-strict \
	-fno-omit-frame-pointer -DMERC_CHECKED -ftrivial-auto-var-init=zero
SAN_LDFLAGS = -fsanitize=address,undefined
san-bin:
	$(MAKE) $(OBJDIR)/san/merc-server WERROR=-Werror OBJDIR=$(OBJDIR)/san SERVER_BIN=$(OBJDIR)/san/merc-server \
		EXTRA_CXXFLAGS="$(SAN_CXXFLAGS)" EXTRA_LDFLAGS="$(SAN_LDFLAGS)"
test-san:
	$(MAKE) test OBJDIR=$(OBJDIR)/san EXTRA_CXXFLAGS="$(SAN_CXXFLAGS)" EXTRA_LDFLAGS="$(SAN_LDFLAGS)"

# libFuzzer over what clients send (tests/README.MD, "Fuzzing"): the server's
# objects built with clang, ASan + UBSan and the checked build into .obj/fuzz,
# one target per kind of input (FUZZ_TARGET): client = the command packets of
# a logged-in player (tests/fuzz/fuzz_client.cpp), login = a connection from
# its first packet (fuzz_login.cpp). make fuzz runs one FUZZ_TIME seconds on
# FUZZ_JOBS processes, seeded by tests/fuzz/make_seeds.py; its corpus grows in
# .obj/fuzz/<target>/corpus, crashes land in .obj/fuzz/<target>/crash/
# (replay one from .obj/fuzz: ./fuzz_<target> FILE; that prints the file and
# line: the run itself doesn't symbolize, since a job symbolizing a report
# under load can be caught by the hang alarm mid-report and deadlock).
FUZZ_OBJ     = $(OBJDIR)/fuzz
FUZZ_SAN     = -fsanitize=address,undefined -fno-omit-frame-pointer
FUZZ_CXXFLAGS = -fsanitize=fuzzer-no-link $(FUZZ_SAN) -DMERC_CHECKED
FUZZ_TARGETS = client login
FUZZ_TARGET ?= client
FUZZ_TIME   ?= 600
FUZZ_JOBS   ?= 8
fuzz-bin: $(TESTWORLD)
	$(MAKE) $(FUZZ_OBJ)/merc-server $(FUZZ_TARGETS:%=$(FUZZ_OBJ)/fuzz_%) OBJDIR=$(FUZZ_OBJ) WERROR=-Werror \
		SERVER_BIN=$(FUZZ_OBJ)/merc-server CXX=clang++ CC=clang EXTRA_CXXFLAGS="$(FUZZ_CXXFLAGS)" \
		EXTRA_LDFLAGS="$(FUZZ_SAN)"
# (inside that make: OBJDIR is the fuzz folder)
$(OBJDIR)/fuzz_%: tests/fuzz/fuzz_%.cpp tests/fuzz/fuzz_world.h $(filter-out $(OBJDIR)/src/app/main.o,$(SERVER_OBJS)) $(THIRD_OBJS)
	clang++ -std=gnu++20 -Wall -Wshadow -Wformat=2 -Werror -O1 -g -fwrapv -fno-strict-aliasing $(FUZZ_SAN) -fsanitize=fuzzer -DMERC_CHECKED \
		-Isrc -I.. -isystem ../Common/third_party/nanopb -isystem $(SQLITE_DIR) -isystem $(HTTPLIB_GEN) -DMERC_SOURCE_DIR='"$(CURDIR)"' \
		-o $@ $< $(filter %.o,$^) $(LIBS)
fuzz: fuzz-bin
	@mkdir -p $(FUZZ_OBJ)/$(FUZZ_TARGET)/corpus $(FUZZ_OBJ)/$(FUZZ_TARGET)/crash
	python3 tests/fuzz/make_seeds.py $(FUZZ_TARGET) $(FUZZ_OBJ)/$(FUZZ_TARGET)/seeds
	cd $(FUZZ_OBJ)/$(FUZZ_TARGET) && UBSAN_OPTIONS=halt_on_error=1:symbolize=0 ASAN_OPTIONS=detect_leaks=0:symbolize=0 \
		../fuzz_$(FUZZ_TARGET) -fork=$(FUZZ_JOBS) -ignore_crashes=1 -max_len=1024 -rss_limit_mb=4096 \
		-max_total_time=$(FUZZ_TIME) -timeout=30 -artifact_prefix=crash/ corpus seeds

# random play (tests/random_play.sh) for as long as one likes: make play
# [FIRST=seed] [GAMES=N] [ACTIONS=N]
GAMES   ?= 100
ACTIONS ?= 150
play: $(TEST_BIN)
	tests/random_play.sh $(TEST_BIN) $(GAMES) $(ACTIONS) $(FIRST)

# the memory-safety checks too slow for make check (tests/README.MD, user's
# choice 2026-12-04: run before a push or a milestone): the san build over
# every unit test, stopping at the first sanitizer
# report, then a FUZZ_DEEP-second run of each fuzz target, which must leave
# no new crash file (tests/fuzz/check_fuzz.sh); between them random play with
# PLAY_DEEP new seeds
FUZZ_DEEP ?= 120
PLAY_DEEP ?= 30
DEEP_ENV   = UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 ASAN_OPTIONS=detect_leaks=0
test-deep: san-bin $(TESTWORLD) $(SEED)
	$(MAKE) $(OBJDIR)/san/tests/run-tests WERROR=-Werror OBJDIR=$(OBJDIR)/san EXTRA_CXXFLAGS="$(SAN_CXXFLAGS)" EXTRA_LDFLAGS="$(SAN_LDFLAGS)"
	$(DEEP_ENV) tests/run_unit.py -j 6 $(OBJDIR)/san/tests/run-tests
	$(DEEP_ENV) tests/random_play.sh $(OBJDIR)/san/tests/run-tests $(PLAY_DEEP) $(ACTIONS)
	tests/fuzz/check_fuzz.sh $(FUZZ_DEEP) $(FUZZ_TARGETS)
	@echo "test-deep: all passed"

# AddressSanitizer build of the server (.obj/asan/merc-server-asan)
asan:
	$(MAKE) $(OBJDIR)/asan/merc-server-asan OBJDIR=$(OBJDIR)/asan SERVER_BIN=$(OBJDIR)/asan/merc-server-asan OPT="-O1 -Wno-stringop-overread" \
		EXTRA_CXXFLAGS="-fsanitize=address -fno-omit-frame-pointer" EXTRA_LDFLAGS="-fsanitize=address"

# local dev server: ./run keeps its own world data between runs
RUNDIR = run
# the public web site (site/: Markdown pages + static files), served by
# merc-server from web_root (site/build.py fails on broken links)
SITE_OUT = $(OBJDIR)/web
SITE_SRC = $(wildcard site/pages/*.md site/static/* site/static/*/*) site/layout.html site/build.py
site: $(SITE_OUT)/index.html
$(SITE_OUT)/index.html: $(SITE_SRC)
	python3 -I site/build.py site $(SITE_OUT)

# The first time: a new world from content/. An old server.conf's
# "storage = dat" is commented out (it would stop the server).
run: $(SERVER_BIN) site
	@if [ ! -f $(RUNDIR)/world.db ]; then ./$(SERVER_BIN) init $(RUNDIR); fi
	@[ ! -f $(RUNDIR)/server.conf ] || \
		sed -i 's/^storage *= *dat *$$/# storage = dat (gone: the world is in world.db)/' $(RUNDIR)/server.conf
	cp data/badnames.txt data/badwords.txt $(RUNDIR)/
	rm -rf $(RUNDIR)/web && cp -r $(SITE_OUT) $(RUNDIR)/web
	cd $(RUNDIR) && exec $(CURDIR)/$(SERVER_BIN) serve

clean:
	find $(OBJDIR) -mindepth 1 -maxdepth 1 ! -name third_party -exec rm -rf {} + 2>/dev/null || true
	rm -f $(SERVER_BIN)

distclean: clean
	rm -rf $(OBJDIR)

# ---------------------------------------------------------------- deployment

# build tools and libraries; python3 builds the web site; caddy serves it (HTTPS
# in front of merc-server's web port); gdb is only for make check
DEPS = gcc g++ make zlib1g-dev libcrypt-dev python3 python3-venv caddy gdb
deps:
	sudo apt-get install -y $(DEPS)

install: site all seed
	sudo mkdir -p $(SERVERDIR)/.save $(SERVERDIR)/.tmp
	sudo chmod a+rwx $(SERVERDIR)/.save $(SERVERDIR)/.tmp
	@# install, not cp: it replaces the file, so this works while the server runs
	sudo install -m 755 $(SERVER_BIN) $(SERVERDIR)/
	sudo cp data/badnames.txt data/badwords.txt $(SERVERDIR)/
	sudo rm -rf $(SERVERDIR)/web && sudo cp -r $(SITE_OUT) $(SERVERDIR)/web
	@# merc-server replaces the old server, respawn and password programs and the scripts
	sudo rm -f $(SERVERDIR)/server $(SERVERDIR)/respawn $(SERVERDIR)/password $(SERVERDIR)/start.sh $(SERVERDIR)/shutdown.sh
	sudo cp deploy/server.conf.example $(SERVERDIR)/
	@# a new server.conf gets web_port = WEB_PORT, the port Caddy is pointed at
	@# below; an existing one is never changed, only checked
	@if [ ! -f $(SERVERDIR)/server.conf ]; then \
		sed 's/^web_port *=.*/web_port = $(WEB_PORT)/' deploy/server.conf.example \
			| sudo install -m 600 /dev/stdin $(SERVERDIR)/server.conf; \
	else \
		port=$$(sudo sed -n 's/^web_port *= *\([0-9]*\).*/\1/p' $(SERVERDIR)/server.conf | tail -n 1); \
		if [ "$${port:-8080}" != "$(WEB_PORT)" ]; then \
			echo "WARNING: $(SERVERDIR)/server.conf has web_port = $${port:-8080}, but Caddy is set up for $(WEB_PORT):"; \
			echo "         change one (make install WEB_PORT=$${port:-8080}, or web_port in server.conf)"; fi; \
	fi
	@# the old example's "storage = dat" would stop the server now
	sudo sed -i 's/^storage *= *dat *$$/# storage = dat (removed by make install: the world is in world.db now)/' \
		$(SERVERDIR)/server.conf
	@# the systemd service (not enabled or started here)
	@if [ -d /run/systemd/system ]; then \
		sed -e 's|@SERVERDIR@|$(SERVERDIR)|g' -e 's|@USER@|$(USERNAME)|g' deploy/merc.service.in \
			| sudo tee /etc/systemd/system/merc.service >/dev/null && sudo systemctl daemon-reload; \
		echo "Installed merc.service: sudo systemctl enable --now merc (start now and at boot)"; \
	else echo "No systemd here: run $(SERVERDIR)/merc-server serve yourself"; fi
	@# bash completion for merc-server
	./$(SERVER_BIN) completion bash | sudo tee /usr/share/bash-completion/completions/merc-server >/dev/null
	sudo touch $(SERVERDIR)/server.log $(SERVERDIR)/server.pid
	@# Caddy in front of merc-server's web port (merc.caddy.in); the stock
	@# Caddyfile (Debian's placeholder site) is kept as Caddyfile.dist
	@if command -v caddy >/dev/null 2>&1 && [ -d /etc/caddy ]; then \
		sed -e 's|@SITE_ADDRESS@|$(SITE_ADDRESS)|g' -e 's|@WEB_PORT@|$(WEB_PORT)|g' deploy/merc.caddy.in \
			| sudo tee /etc/caddy/merc.caddy >/dev/null; \
		if grep -qs 'root \* /usr/share/caddy' /etc/caddy/Caddyfile; then \
			sudo mv /etc/caddy/Caddyfile /etc/caddy/Caddyfile.dist; fi; \
		grep -qs 'import /etc/caddy/merc.caddy' /etc/caddy/Caddyfile || \
			echo 'import /etc/caddy/merc.caddy' | sudo tee -a /etc/caddy/Caddyfile >/dev/null; \
		caddy validate --config /etc/caddy/Caddyfile --adapter caddyfile >/dev/null 2>&1 || \
			{ echo "ERROR: /etc/caddy/Caddyfile does not validate: caddy validate --config /etc/caddy/Caddyfile"; exit 1; }; \
		if systemctl is-active -q apache2 2>/dev/null; then \
			sudo systemctl disable --now apache2 && echo "Apache stopped and disabled: Caddy serves the site now"; fi; \
		sudo systemctl reload caddy 2>/dev/null || sudo systemctl restart caddy; \
		echo "Caddy serves $(SITE_ADDRESS) from merc-server's web port $(WEB_PORT) (web_port in server.conf)"; \
	else echo "No Caddy here (make deps installs it): the site is only at http://127.0.0.1:$(WEB_PORT)/"; fi
	@# the old CGIs (acct.cgi, info.cgi) and their Apache config are retired
	sudo rm -f /usr/lib/cgi-imp/acct.cgi /usr/lib/cgi-bin/info.cgi
	@if [ -f /etc/apache2/conf-available/merc-cgi.conf ]; then \
		sudo a2disconf -q merc-cgi 2>/dev/null; sudo rm -f /etc/apache2/conf-available/merc-cgi.conf; fi
	@# the old static pages (Web/, now site/) Apache served; only those files,
	@# then the folders if nothing else is left in them
	@if [ -d $(OLD_WEB) ]; then \
		cd $(OLD_WEB) && sudo rm -f $(OLD_WEB_FILES) && \
		{ sudo rmdir gfx 2>/dev/null; sudo rmdir $(OLD_WEB) 2>/dev/null; true; }; fi
	sudo chown -R $(USERNAME):$(USERNAME) $(SERVERDIR)
	@# the world: world.db stays; else the fresh world
	@if [ -f $(SERVERDIR)/world.db ]; then \
		echo "Keeping the world in $(SERVERDIR)/world.db (make install-data replaces it)"; \
	else $(MAKE) install-data; fi

# the fresh world (content/, populated) as the server's world; a world.db
# already there is kept as world.db.replaced-<time>. Not while it runs.
install-data: seed
	@if [ -x $(SERVERDIR)/merc-server ] && (cd $(SERVERDIR) && ./merc-server status >/dev/null 2>&1); then \
		echo "ERROR: the server in $(SERVERDIR) is running; stop it first"; exit 1; fi
	@if [ -f $(SERVERDIR)/world.db ]; then t=$$(date +%Y%m%d-%H%M%S); \
		for f in world.db world.db-wal world.db-shm; do \
			[ ! -f $(SERVERDIR)/$$f ] || sudo mv $(SERVERDIR)/$$f $(SERVERDIR)/$$f.replaced-$$t; done; \
		echo "The old world is in $(SERVERDIR)/world.db.replaced-$$t"; fi
	sudo install -m 600 -o $(USERNAME) -g $(USERNAME) $(SEED) $(SERVERDIR)/world.db
