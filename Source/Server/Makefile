# openMerc server build
#
#   make                 build everything locally (no sudo, nothing installed)
#   make asan            AddressSanitizer build of the server (.obj/asan/merc-server-asan)
#   make test            build and run the unit tests (tests/, doctest)
#   make test-asan       the same under AddressSanitizer
#   make check           all checks before a commit (tests/README.md)
#   make run             run the server in the foreground from ./run (a local copy
#                        of the world, created from .dat on first use); the web
#                        site at http://127.0.0.1:8080/
#   make site            build the web site (site/) into .obj/web
#   make deps            install the packages needed to build, run and test (apt, sudo)
#   make install         deploy the server, the systemd service, the CGIs (with their
#                        Apache config) and the website (sudo); never overwrites
#                        existing world data in $(SERVERDIR)/.dat
#   make install-data    copy the repo's .dat world snapshot to $(SERVERDIR) (overwrites!)
#   make editor-password set the web world editor's password (/cgi-imp/; sudo)
#
# The build is native x86_64 but must keep the original i386 data layout and
# wire protocol: see the note at the top of data.h.

CC      = gcc
CXX     = g++
DEBUG   = -g
# The server is C++20. -fwrapv -fno-strict-aliasing keep the semantics the
# legacy code was written against (wrapping signed overflow, type punning).
CXXFLAGS = -std=gnu++20 -Wall -Wshadow -O3 $(DEBUG) -fwrapv -fno-strict-aliasing -isystem $(SQLITE_DIR) -isystem ../third_party/httplib $(EXTRA_CXXFLAGS)
# The C tools (web CGIs) share data.h with the server.
# -std=gnu99 -fgnu89-inline -fcommon -fwrapv keep their legacy semantics.
LEGACY  = -std=gnu99 -fgnu89-inline -fcommon -fwrapv -fno-strict-aliasing
CFLAGS  = -Wall -Wshadow -Wno-pointer-sign -O3 $(DEBUG) $(LEGACY) $(EXTRA_CFLAGS)
LDFLAGS = $(DEBUG) $(EXTRA_LDFLAGS)
LIBS    = -lm -lz -lcrypt -pthread

OBJDIR     = .obj

# SQLite, vendored (../third_party/sqlite/README.md). One object shared by
# every variant (normal, golden, ASan, tests): its path doesn't follow
# OBJDIR, and it is third-party code, so no -g, no sanitizer, no warnings.
SQLITE_DIR   = ../third_party/sqlite
SQLITE_OBJ   = .obj/sqlite/sqlite3.o
SQLITE_FLAGS = -DSQLITE_DQS=0 -DSQLITE_THREADSAFE=1 -DSQLITE_DEFAULT_MEMSTATUS=0 \
	-DSQLITE_OMIT_DEPRECATED -DSQLITE_OMIT_SHARED_CACHE -DSQLITE_OMIT_LOAD_EXTENSION \
	-DSQLITE_LIKE_DOESNT_MATCH_BLOBS -DSQLITE_DEFAULT_FOREIGN_KEYS=1
SERVER_BIN = merc-server

SERVER_SRCS = server.cpp world.cpp svr_tick.cpp svr_act.cpp driver.cpp svr_god.cpp \
	svr_do.cpp svr_glob.cpp build.cpp use_driver.cpp item_doors.cpp item_create.cpp item_spawn.cpp item_potions.cpp \
	item_crafting.cpp item_teleport.cpp item_magic.cpp item_mines.cpp item_pentagram.cpp item_shrines.cpp \
	item_tick.cpp item_step.cpp look_driver.cpp svr_effect.cpp \
	driver_etc.cpp driver_generic.cpp populate.cpp helper.cpp skill.cpp skill_driver.cpp \
	talk.cpp area.cpp path.cpp stunrun.cpp cityattack.cpp npc_malte.cpp lab9.cpp rdtsc.cpp \
	ccp_driver.cpp sim.cpp config.cpp main.cpp cli.cpp admin.cpp console.cpp checkpoint.cpp attach.cpp lineedit.cpp connection.cpp netserver.cpp game.cpp item_behaviour.cpp npc_special.cpp storage.cpp db.cpp db_schema.cpp  record_db.cpp globals_db.cpp record_fields.cpp map_db.cpp world_db.cpp snapshot.cpp toml.cpp content.cpp web.cpp web_api.cpp json.cpp admin_users.cpp admin_web.cpp admin_editor.cpp admin_labels.cpp
SERVER_OBJS = $(SERVER_SRCS:%.cpp=$(OBJDIR)/%.o)

HEADERS = admin_labels.h admin_web.h web_internal.h json.h admin_users.h web.h web_api.h toml.h content.h snapshot.h world_db.h map_db.h record_fields.h bans.h globals_db.h record_db.h db.h db_schema.h storage.h effect_behaviour.h skills.h npc_special.h items.h item_behaviour.h game.h netserver.h connection.h protocol.h lineedit.h logfile.h checkpoint.h console.h entity.h chardata.h itemdrivers.h effects.h world.h cli.h client.h config.h data.h funcs.h gendefs.h globals.h server.h driver.h \
	lab9.h macros.h numbers.h npc.h

CGILIB_OBJS = $(OBJDIR)/cgilib/cgi-lib.o $(OBJDIR)/cgilib/html-lib.o \
	$(OBJDIR)/cgilib/list-lib.o
CGILIB      = $(OBJDIR)/cgilib/cgi-lib.a

SERVERDIR = /home/merc
CGIIMP    = /usr/lib/cgi-imp
CGIBIN    = /usr/lib/cgi-bin
WEB       = /var/www/html/
USERNAME := $(shell logname 2>/dev/null || id -un)

.PHONY: all clean asan run deps install install-data editor-password test test-asan check \
	check-unit check-golden check-golden-sqlite check-layout check-editor check-api check-site check-admin check-smoke check-smoke-sqlite check-smoke-asan golden-bin site

all: $(SERVER_BIN) info.cgi acct.cgi

$(SERVER_BIN): $(SERVER_OBJS) $(SQLITE_OBJ)
	$(CXX) $(LDFLAGS) -o $@ $(SERVER_OBJS) $(SQLITE_OBJ) $(LIBS)

$(SQLITE_OBJ): $(SQLITE_DIR)/sqlite3.c $(SQLITE_DIR)/sqlite3.h
	@mkdir -p $(dir $@)
	$(CC) -O2 -w $(SQLITE_FLAGS) -o $@ -c $<

$(OBJDIR)/%.o: %.cpp $(HEADERS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -o $@ -c $<

info.cgi: info.c gendefs.h data.h
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ info.c

acct.cgi: acct.c gendefs.h data.h funcs.h $(OBJDIR)/skill.o $(CGILIB)
	$(CC) $(CFLAGS) $(LDFLAGS) -Icgilib -o $@ acct.c $(OBJDIR)/skill.o $(CGILIB)

# third-party CGI library, built from source (was a prebuilt 32-bit archive)
$(OBJDIR)/cgilib/%.o: cgilib/%.c cgilib/*.h
	@mkdir -p $(dir $@)
	$(CC) -O2 $(DEBUG) -w -std=gnu89 -fcommon $(EXTRA_CFLAGS) -o $@ -c $<

$(CGILIB): $(CGILIB_OBJS)
	ar rcs $@ $(CGILIB_OBJS)

# unit tests (tests/*.cpp, doctest from ../third_party/doctest): every
# server object except main.o, linked into one runner; make test runs it
TEST_SRCS = $(wildcard tests/*.cpp)
TEST_OBJS = $(TEST_SRCS:tests/%.cpp=$(OBJDIR)/tests/%.o)
TEST_BIN  = $(OBJDIR)/tests/run-tests

test: $(TEST_BIN)
	$(TEST_BIN) </dev/null

# everything to run before a commit: unit tests, the golden run (behaviour
# identical to the original server), the on-disk layout, and a real login
# over the network, also under AddressSanitizer. Needs gdb and python3.
# First all four builds in parallel (normal, unit tests, golden, ASan), then
# the eleven checks side by side; each check's output is printed in one piece
# when it finishes. The smoke tests use different ports.
NPROC := $(shell nproc 2>/dev/null || echo 4)
check:
	$(MAKE) $(SQLITE_OBJ)
	$(MAKE) -j$(NPROC) $(TEST_BIN) $(SERVER_BIN) acct.cgi info.cgi golden-bin asan
	$(MAKE) -j11 --output-sync=target check-unit check-golden check-golden-sqlite check-layout check-editor check-api check-site check-admin check-smoke check-smoke-sqlite check-smoke-asan
	@echo "check: all passed"

check-unit:
	$(TEST_BIN) </dev/null
check-golden:
	tests/golden/golden.sh
check-golden-sqlite:
	tests/golden/golden.sh --sqlite
check-api:
	tests/web/api_parity.sh ./$(SERVER_BIN) ./info.cgi
check-admin:
	tests/web/admin_parity.sh ./$(SERVER_BIN) ./acct.cgi
check-site:
	tests/web/site_test.sh ./$(SERVER_BIN)
check-editor:
	tests/web/editor_test.sh ./acct.cgi
check-layout:
	tests/layout/check_layout.sh
check-smoke:
	SMOKE_PORT=15555 tests/smoke/smoke_test.sh ./$(SERVER_BIN)
check-smoke-sqlite:
	SMOKE_PORT=15557 SMOKE_STORAGE=sqlite tests/smoke/smoke_test.sh ./$(SERVER_BIN)
check-smoke-asan:
	SMOKE_PORT=15556 tests/smoke/smoke_test.sh $(OBJDIR)/asan/merc-server-asan

# the deterministic build the golden run uses (tests/golden/golden.sh)
GOLDEN_OBJ = $(OBJDIR)/golden
golden-bin:
	$(MAKE) $(GOLDEN_OBJ)/merc-server OBJDIR=$(GOLDEN_OBJ) SERVER_BIN=$(GOLDEN_OBJ)/merc-server \
		EXTRA_CFLAGS=-ftrivial-auto-var-init=zero EXTRA_CXXFLAGS=-ftrivial-auto-var-init=zero

# the unit tests under AddressSanitizer
test-asan:
	$(MAKE) test OBJDIR=$(OBJDIR)/asan \
		EXTRA_CXXFLAGS="-fsanitize=address -fno-omit-frame-pointer" EXTRA_LDFLAGS="-fsanitize=address"

$(TEST_BIN): $(TEST_OBJS) $(filter-out $(OBJDIR)/main.o,$(SERVER_OBJS)) $(SQLITE_OBJ)
	$(CXX) $(LDFLAGS) -o $@ $^ $(LIBS)

$(OBJDIR)/tests/%.o: tests/%.cpp tests/testutil.h $(HEADERS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -I. -I../third_party/doctest -DMERC_SOURCE_DIR='"$(CURDIR)"' -o $@ -c $<

# AddressSanitizer build of the server (.obj/asan/merc-server-asan)
asan:
	$(MAKE) $(OBJDIR)/asan/merc-server-asan OBJDIR=$(OBJDIR)/asan SERVER_BIN=$(OBJDIR)/asan/merc-server-asan \
		EXTRA_CXXFLAGS="-fsanitize=address -fno-omit-frame-pointer" EXTRA_LDFLAGS="-fsanitize=address"

# local dev server: ./run keeps its own world data between runs
RUNDIR = run
# the public web site (site/: Markdown pages + static files), served by
# merc-server from web_root (site/build.py fails on broken links)
SITE_OUT = $(OBJDIR)/web
SITE_SRC = $(wildcard site/pages/*.md site/static/* site/static/gfx/*) site/layout.html site/build.py
site: $(SITE_OUT)/index.html
$(SITE_OUT)/index.html: $(SITE_SRC)
	python3 -I site/build.py site $(SITE_OUT)

run: $(SERVER_BIN) site
	@[ -f $(RUNDIR)/.dat/char.dat ] || ./$(SERVER_BIN) init $(RUNDIR)
	cp badnames.txt badwords.txt $(RUNDIR)/
	rm -rf $(RUNDIR)/web && cp -r $(SITE_OUT) $(RUNDIR)/web
	cd $(RUNDIR) && exec ../$(SERVER_BIN) serve --allow-dirty

clean:
	rm -rf $(OBJDIR) $(SERVER_BIN) info.cgi acct.cgi

# ---------------------------------------------------------------- deployment

# build tools and libraries; apache2 serves the web world editor; gdb and
# python3 are only for make check
DEPS = gcc g++ make zlib1g-dev libcrypt-dev apache2 apache2-utils gdb python3
deps:
	sudo apt-get install -y $(DEPS)

install: site all
	sudo mkdir -p $(SERVERDIR)/.dat $(SERVERDIR)/.save $(SERVERDIR)/.tmp $(CGIIMP) $(CGIBIN)
	sudo chmod a+rwx $(SERVERDIR)/.dat $(SERVERDIR)/.save $(SERVERDIR)/.tmp
	@# install, not cp: it replaces the file, so this works while the server runs
	sudo install -m 755 $(SERVER_BIN) $(SERVERDIR)/
	sudo cp badnames.txt badwords.txt $(SERVERDIR)/
	sudo rm -rf $(SERVERDIR)/web && sudo cp -r $(SITE_OUT) $(SERVERDIR)/web
	@# merc-server replaces the old server, respawn and password programs and the scripts
	sudo rm -f $(SERVERDIR)/server $(SERVERDIR)/respawn $(SERVERDIR)/password $(SERVERDIR)/start.sh $(SERVERDIR)/shutdown.sh
	sudo cp server.conf.example $(SERVERDIR)/
	[ -f $(SERVERDIR)/server.conf ] || sudo install -m 600 server.conf.example $(SERVERDIR)/server.conf
	@# the systemd service (not enabled or started here)
	@if [ -d /run/systemd/system ]; then \
		sed -e 's|@SERVERDIR@|$(SERVERDIR)|g' -e 's|@USER@|$(USERNAME)|g' merc.service.in \
			| sudo tee /etc/systemd/system/merc.service >/dev/null && sudo systemctl daemon-reload; \
		echo "Installed merc.service: sudo systemctl enable --now merc (start now and at boot)"; \
	else echo "No systemd here: run $(SERVERDIR)/merc-server serve yourself"; fi
	@# bash completion for merc-server
	./$(SERVER_BIN) completion bash | sudo tee /usr/share/bash-completion/completions/merc-server >/dev/null
	sudo touch $(SERVERDIR)/server.log $(SERVERDIR)/server.pid
	sudo cp acct.cgi $(CGIIMP)/acct.cgi
	sudo cp info.cgi $(CGIBIN)/info.cgi
	sudo chmod a+rx $(CGIIMP)/acct.cgi $(CGIBIN)/info.cgi
	@# Apache: /cgi-imp/ for acct.cgi, CGI turned on (a2enmod/a2enconf: safe to repeat)
	@if command -v a2enconf >/dev/null 2>&1; then \
		sudo cp merc-cgi.conf /etc/apache2/conf-available/merc-cgi.conf && \
		sudo a2enmod -q cgi auth_basic authn_file authz_user && sudo a2enconf -q merc-cgi || exit 1; \
		sudo systemctl reload apache2 || echo "Apache is not running: start it to use the web editor"; \
		if grep -qs cgi-imp /etc/apache2/conf-available/serve-cgi-bin.conf; then \
			echo "WARNING: the old setup.sh put /cgi-imp/ in /etc/apache2/conf-available/serve-cgi-bin.conf"; \
			echo "         with 'Require all granted', which overrides the editor's password (Apache reads it"; \
			echo "         after merc-cgi.conf): remove that block there, then sudo systemctl reload apache2."; fi; \
		[ -f $(EDITOR_HTPASSWD) ] || echo "The web world editor (/cgi-imp/) is locked until you set its password: make editor-password"; \
	else echo "No Apache (a2enconf) here: the web world editor is not set up (make deps installs it)"; fi
	sudo cp -R Web/* $(WEB)
	@if [ ! -f $(SERVERDIR)/.dat/char.dat ]; then $(MAKE) install-data; \
	else echo "Keeping existing world data in $(SERVERDIR)/.dat (run 'make install-data' to replace it)"; fi
	sudo chown -R $(USERNAME):$(USERNAME) $(SERVERDIR)

# the world editor's password (/cgi-imp/, HTTP basic auth; see merc-cgi.conf):
# make editor-password [EDITOR_USER=name] adds or changes that user
EDITOR_USER ?= $(USERNAME)
EDITOR_HTPASSWD = /etc/apache2/merc-editor.htpasswd
editor-password:
	@command -v htpasswd >/dev/null || { echo "htpasswd is missing: sudo apt-get install apache2-utils"; exit 1; }
	@if [ -f $(EDITOR_HTPASSWD) ]; then sudo htpasswd -B $(EDITOR_HTPASSWD) $(EDITOR_USER); \
	else sudo htpasswd -B -c $(EDITOR_HTPASSWD) $(EDITOR_USER); fi
	sudo chown root:www-data $(EDITOR_HTPASSWD)
	sudo chmod 640 $(EDITOR_HTPASSWD)

install-data:
	sudo mkdir -p $(SERVERDIR)/.dat
	sudo cp .dat/*.dat $(SERVERDIR)/.dat/
	sudo chmod -R a+rw $(SERVERDIR)/.dat/
	sudo chown -R $(USERNAME):$(USERNAME) $(SERVERDIR)/.dat
