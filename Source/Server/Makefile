# openMerc server build
#
#   make                 build everything locally (no sudo, nothing installed)
#   make asan            AddressSanitizer build of the server (.obj/asan/server-asan)
#   make run             run the server in the foreground from ./run (a local copy
#                        of the world, created from .dat on first use)
#   make install         deploy binaries, CGIs, scripts and website (sudo);
#                        never overwrites existing world data in $(SERVERDIR)/.dat
#   make install-data    copy the repo's .dat world snapshot to $(SERVERDIR) (overwrites!)
#
# The build is native x86_64 but must keep the original i386 data layout and
# wire protocol: see the note at the top of data.h.

CC      = gcc
DEBUG   = -g
# -std=gnu99 -fgnu89-inline -fcommon -fwrapv keep the semantics the legacy code
# was written against (gnu89 inline, common symbols, wrapping signed overflow).
LEGACY  = -std=gnu99 -fgnu89-inline -fcommon -fwrapv -fno-strict-aliasing
CFLAGS  = -Wall -Wshadow -Wno-pointer-sign -O3 $(DEBUG) $(LEGACY) $(EXTRA_CFLAGS)
LDFLAGS = $(DEBUG) $(EXTRA_LDFLAGS)
LIBS    = -lm -lz -lcrypt

OBJDIR     = .obj
SERVER_BIN = server

SERVER_SRCS = server.c svr_disk.c svr_tick.c svr_act.c driver.c svr_god.c \
	svr_do.c svr_glob.c build.c use_driver.c look_driver.c svr_effect.c \
	driver_etc.c driver_generic.c populate.c helper.c skill.c skill_driver.c \
	talk.c area.c path.c stunrun.c cityattack.c npc_malte.c lab9.c rdtsc.c \
	ccp_driver.c sim.c
SERVER_OBJS = $(SERVER_SRCS:%.c=$(OBJDIR)/%.o)

HEADERS = client.h data.h funcs.h gendefs.h globals.h server.h driver.h \
	lab9.h macros.h numbers.h npc.h

CGILIB_OBJS = $(OBJDIR)/cgilib/cgi-lib.o $(OBJDIR)/cgilib/html-lib.o \
	$(OBJDIR)/cgilib/list-lib.o
CGILIB      = $(OBJDIR)/cgilib/cgi-lib.a

SERVERDIR = /home/merc
CGIIMP    = /usr/lib/cgi-imp
CGIBIN    = /usr/lib/cgi-bin
WEB       = /var/www/html/
USERNAME := $(shell logname 2>/dev/null || id -un)

.PHONY: all clean asan run install install-data

all: $(SERVER_BIN) respawn password info.cgi acct.cgi

$(SERVER_BIN): $(SERVER_OBJS)
	$(CC) $(LDFLAGS) -o $@ $(SERVER_OBJS) $(LIBS)

$(OBJDIR)/%.o: %.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -o $@ -c $<

respawn: respawn.c $(HEADERS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ respawn.c $(LIBS)

password: password.c $(HEADERS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ password.c $(LIBS)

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

# AddressSanitizer build of the server
asan:
	$(MAKE) $(OBJDIR)/asan/server-asan OBJDIR=$(OBJDIR)/asan SERVER_BIN=$(OBJDIR)/asan/server-asan \
		EXTRA_CFLAGS="-fsanitize=address -fno-omit-frame-pointer" EXTRA_LDFLAGS="-fsanitize=address"

# local dev server: ./run keeps its own world data between runs
RUNDIR = run
run: $(SERVER_BIN)
	@mkdir -p $(RUNDIR)/.dat $(RUNDIR)/.save $(RUNDIR)/.tmp
	@if [ ! -f $(RUNDIR)/.dat/char.dat ]; then echo "Creating $(RUNDIR)/ from the repo's .dat snapshot"; \
		cp --reflink=auto .dat/*.dat $(RUNDIR)/.dat/; fi
	cp badnames.txt badwords.txt $(RUNDIR)/
	cd $(RUNDIR) && exec ../$(SERVER_BIN) console

clean:
	rm -rf $(OBJDIR) server respawn password info.cgi acct.cgi

# ---------------------------------------------------------------- deployment

install: all
	sudo mkdir -p $(SERVERDIR)/.dat $(SERVERDIR)/.save $(SERVERDIR)/.tmp $(CGIIMP) $(CGIBIN)
	sudo chmod a+rwx $(SERVERDIR)/.dat $(SERVERDIR)/.save $(SERVERDIR)/.tmp
	sudo cp server respawn password start.sh shutdown.sh badnames.txt badwords.txt $(SERVERDIR)/
	sudo chmod a+x $(SERVERDIR)/start.sh $(SERVERDIR)/shutdown.sh
	sudo touch $(SERVERDIR)/server.log $(SERVERDIR)/server.pid
	sudo cp acct.cgi $(CGIIMP)/acct.cgi
	sudo cp info.cgi $(CGIBIN)/info.cgi
	sudo chmod a+rx $(CGIIMP)/acct.cgi $(CGIBIN)/info.cgi
	sudo cp -R Web/* $(WEB)
	@if [ ! -f $(SERVERDIR)/.dat/char.dat ]; then $(MAKE) install-data; \
	else echo "Keeping existing world data in $(SERVERDIR)/.dat (run 'make install-data' to replace it)"; fi
	sudo chown -R $(USERNAME):$(USERNAME) $(SERVERDIR)

install-data:
	sudo mkdir -p $(SERVERDIR)/.dat
	sudo cp .dat/*.dat $(SERVERDIR)/.dat/
	sudo chmod -R a+rw $(SERVERDIR)/.dat/
	sudo chown -R $(USERNAME):$(USERNAME) $(SERVERDIR)/.dat
