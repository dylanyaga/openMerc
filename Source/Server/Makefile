# openMerc server build
#
#   make                 build everything locally (no sudo, nothing installed;
#                        on every core: make -j1 for one at a time)
#   make clean           remove the build (keeps the two vendored libraries'
#                        objects, .obj/third_party; make distclean removes them too)
#   make asan            AddressSanitizer build of the server (.obj/asan/merc-server-asan)
#   make test            build and run the unit tests (tests/, doctest)
#   make test-asan       the same under AddressSanitizer
#   make check           all checks before a commit (tests/README.md)
#   make coverage        what the golden runs and unit tests reach (.obj/coverage/report.txt)
#   make format          format the code (../.clang-format; make check fails on
#                        unformatted code: check-format)
#   make run             run the server in the foreground from ./run (a local
#                        world, kept between runs: the first time a fresh one
#                        from content/, or an old run/.dat imported); the web
#                        site at http://127.0.0.1:8080/ (web_port in server.conf)
#   make site            build the web site (site/) into .obj/web
#   make deps            install the packages needed to build, run and test (apt, sudo)
#   make install         deploy the server, the systemd service, the website and
#                        Caddy in front of it (sudo). The world: an existing
#                        $(SERVERDIR)/world.db stays; else an old server's
#                        $(SERVERDIR)/.dat is imported once; else the fresh world
#                        (.obj/seed). SITE_ADDRESS=merc.example.org for HTTPS
#                        (default :80, plain HTTP)
#   make install-data    replace $(SERVERDIR)/world.db with the fresh world (the old
#                        one is kept as world.db.replaced-<time>)
#
# The build is native x86_64 but must keep the original i386 data layout and
# wire protocol: see the note at the top of data.h.

CC      = gcc
CXX     = g++
DEBUG   = -g
# The server is C++20. -fwrapv -fno-strict-aliasing keep the semantics the
# legacy code was written against (wrapping signed overflow, type punning).
CXXFLAGS = -std=gnu++20 -Wall -Wshadow -O3 $(DEBUG) -fwrapv -fno-strict-aliasing -Isrc -I$(OBJDIR)/gen -isystem $(SQLITE_DIR) -isystem $(HTTPLIB_GEN) $(EXTRA_CXXFLAGS)
LDFLAGS = $(DEBUG) $(EXTRA_LDFLAGS)
LIBS    = -lm -lz -lcrypt -pthread

OBJDIR     = .obj

# every core unless -j is given (NPROC is also used by make check)
NPROC := $(shell nproc 2>/dev/null || echo 4)
ifeq ($(filter -j%,$(MAKEFLAGS)),)
MAKEFLAGS += -j$(NPROC)
endif

# The vendored libraries are compiled once into THIRD_OBJ, shared by every
# variant (normal, golden, ASan, tests): the path doesn't follow OBJDIR, and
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

# in link order (kept from the flat layout; the golden run proves the moves)
SERVER_SRCS = src/app/serve.cpp src/app/game_log.cpp src/core/world.cpp src/game/tick.cpp src/game/view_sync.cpp src/game/command_parser.cpp src/game/login_flow.cpp src/game/act.cpp src/game/motions/motion.cpp src/game/motions/walk/walk_motion.cpp src/game/motions/turn/turn_motion.cpp src/game/motions/misc/misc_motion.cpp src/game/actions/action.cpp src/game/actions/attack/attack_action.cpp src/game/actions/skill/skill_action.cpp src/game/actions/misc/misc_action.cpp src/game/actions/misc/go/go_action.cpp src/game/actions/misc/gesture/gesture_action.cpp src/game/actions/misc/go/pickup/pickup_action.cpp src/game/actions/misc/go/drop/drop_action.cpp src/game/actions/misc/go/give/give_action.cpp src/game/actions/misc/go/use/use_action.cpp src/game/actions/misc/gesture/bow/bow_action.cpp src/game/actions/misc/gesture/wave/wave_action.cpp \
	src/game/npc/driver.cpp src/game/god/god.cpp src/game/do.cpp src/game/commands.cpp src/game/commands/chat_command.cpp src/game/commands/command_steps.cpp src/game/commands/stop/stop_command.cpp src/game/commands/player/player_command.cpp src/game/commands/poh_leader/poh_leader_command.cpp src/game/commands/staff/staff_command.cpp src/game/commands/imp/imp_command.cpp src/game/commands/god/god_command.cpp src/game/commands/god_debug/god_debug_command.cpp src/game/commands/creator/creator_command.cpp src/game/commands/greater_god/greater_god_command.cpp src/game/commands/player/afk/afk_command.cpp src/game/commands/player/allow/allow_command.cpp src/game/commands/staff/announce/announce_command.cpp src/game/commands/imp/addban/addban_command.cpp src/game/commands/player/bow/bow_command.cpp src/game/commands/player/balance/balance_command.cpp src/game/commands/god/black/black_command.cpp src/game/commands/creator/build/build_command.cpp src/game/commands/god/cap/cap_command.cpp src/game/commands/staff/caution/caution_command.cpp src/game/commands/imp/ccp/ccp_command.cpp src/game/commands/god_debug/closenemey/closenemey_command.cpp src/game/commands/god/create/create_command.cpp src/game/commands/greater_god/creator_flag/creator_flag_command.cpp src/game/commands/player/deposit/deposit_command.cpp src/game/commands/player/depot/depot_command.cpp src/game/commands/imp/delban/delban_command.cpp src/game/commands/god_debug/diffi/diffi_command.cpp src/game/commands/god_debug/effect/effect_command.cpp src/game/commands/player/emote/emote_command.cpp src/game/commands/imp/enemy/enemy_command.cpp src/game/commands/imp/enter/enter_command.cpp src/game/commands/imp/exit/exit_command.cpp src/game/commands/god/erase/erase_command.cpp src/game/commands/player/fightback/fightback_command.cpp src/game/commands/player/follow/follow_command.cpp src/game/commands/imp/force/force_command.cpp src/game/commands/player/gtell/gtell_command.cpp src/game/commands/player/gold/gold_command.cpp src/game/commands/god/golden/golden_command.cpp src/game/commands/player/group/group_command.cpp src/game/commands/imp/gargoyle/gargoyle_command.cpp src/game/commands/god/ggold/ggold_command.cpp src/game/commands/imp/give/give_command.cpp src/game/commands/imp/goto/goto_command.cpp src/game/commands/god/god_flag/god_flag_command.cpp src/game/commands/greater_god/greatergod_flag/greatergod_flag_command.cpp src/game/commands/greater_god/greaterinv/greaterinv_command.cpp src/game/commands/imp/grolm/grolm_command.cpp src/game/commands/imp/grolminfo/grolminfo_command.cpp src/game/commands/god/grolmstart/grolmstart_command.cpp src/game/commands/player/help/help_command.cpp src/game/commands/player/ignore/ignore_command.cpp src/game/commands/player/iignore/iignore_command.cpp src/game/commands/god/iinfo/iinfo_command.cpp src/game/commands/imp/imp_immortal/imp_immortal_command.cpp src/game/commands/god/god_immortal/god_immortal_command.cpp src/game/commands/god/imp_flag/imp_flag_command.cpp src/game/commands/staff/info/info_command.cpp src/game/commands/god_debug/init/init_command.cpp src/game/commands/imp/infrared/infrared_command.cpp src/game/commands/imp/invisible/invisible_command.cpp src/game/commands/imp/ipshow/ipshow_command.cpp src/game/commands/imp/itell/itell_command.cpp src/game/commands/imp/kick/kick_command.cpp src/game/commands/player/lag/lag_command.cpp src/game/commands/imp/leave/leave_command.cpp src/game/commands/creator/light/light_command.cpp src/game/commands/staff/look/look_command.cpp src/game/commands/greater_god/lookdepot/lookdepot_command.cpp src/game/commands/greater_god/lookinv/lookinv_command.cpp src/game/commands/greater_god/lookequip/lookequip_command.cpp src/game/commands/god/looting/looting_command.cpp src/game/commands/god/lower/lower_command.cpp src/game/commands/imp/luck/luck_command.cpp src/game/commands/imp/listban/listban_command.cpp src/game/commands/imp/listimps/listimps_command.cpp src/game/commands/imp/listgolden/listgolden_command.cpp src/game/commands/imp/listblack/listblack_command.cpp src/game/commands/god/mayhem/mayhem_command.cpp src/game/commands/imp/mark/mark_command.cpp src/game/commands/player/me/me_command.cpp src/game/commands/imp/mirror/mirror_command.cpp src/game/commands/player/noshout/noshout_command.cpp src/game/commands/imp/nostaff/nostaff_command.cpp src/game/commands/player/notell/notell_command.cpp src/game/commands/imp/name/name_command.cpp src/game/commands/imp/nodesc/nodesc_command.cpp src/game/commands/imp/nolist/nolist_command.cpp src/game/commands/imp/noluck/noluck_command.cpp src/game/commands/imp/nowho/nowho_command.cpp src/game/commands/imp/npclist/npclist_command.cpp src/game/commands/god/god_password/god_password_command.cpp src/game/commands/player/player_password/player_password_command.cpp src/game/commands/poh_leader/poh/poh_command.cpp src/game/commands/poh_leader/pol/pol_command.cpp src/game/commands/god_debug/prof/prof_command.cpp src/game/commands/god/god_purple/god_purple_command.cpp src/game/commands/player/player_purple/player_purple_command.cpp src/game/commands/god/perase/perase_command.cpp src/game/commands/god_debug/pktcnt/pktcnt_command.cpp src/game/commands/god_debug/pktcl/pktcl_command.cpp src/game/commands/imp/raise/raise_command.cpp src/game/commands/imp/recall/recall_command.cpp src/game/commands/imp/respawn/respawn_command.cpp src/game/commands/player/shout/shout_command.cpp src/game/commands/god/safe/safe_command.cpp src/game/commands/god/save/save_command.cpp src/game/commands/player/seen/seen_command.cpp src/game/commands/god/send/send_command.cpp src/game/commands/staff/shutup/shutup_command.cpp src/game/commands/god/skill/skill_command.cpp src/game/commands/player/skua/skua_command.cpp src/game/commands/imp/slap/slap_command.cpp src/game/commands/player/sort/sort_command.cpp src/game/commands/god/soulstone/soulstone_command.cpp src/game/commands/god_debug/speedy/speedy_command.cpp src/game/commands/player/spellignore/spellignore_command.cpp src/game/commands/imp/sprite/sprite_command.cpp src/game/commands/staff/stell/stell_command.cpp src/game/commands/god_debug/stat/stat_command.cpp src/game/commands/god/staff_flag/staff_flag_command.cpp src/game/commands/greater_god/steal/steal_command.cpp src/game/commands/god/summon/summon_command.cpp src/game/commands/player/tell/tell_command.cpp src/game/commands/god/tavern/tavern_command.cpp src/game/commands/imp/temple/temple_command.cpp src/game/commands/imp/thrall/thrall_command.cpp src/game/commands/player/time/time_command.cpp src/game/commands/god/tinfo/tinfo_command.cpp src/game/commands/god/unique/unique_command.cpp src/game/commands/imp/usurp/usurp_command.cpp src/game/commands/staff/staff_who/staff_who_command.cpp src/game/commands/player/player_who/player_who_command.cpp src/game/commands/player/wave/wave_command.cpp src/game/commands/player/withdraw/withdraw_command.cpp src/game/commands/imp/write/write_command.cpp src/game/command_help.cpp src/game/global_tick.cpp \
	src/game/build.cpp src/game/items/item_use.cpp src/game/items/kinds/item_kind.cpp src/game/items/kinds/crystal/crystal_kind.cpp src/game/items/kinds/door/door_kind.cpp src/game/items/kinds/door/seyan_door/seyan_door_kind.cpp src/game/items/kinds/god_weapon/god_weapon_kind.cpp src/game/items/kinds/god_weapon/purple_weapon/purple_weapon_kind.cpp src/game/items/kinds/god_weapon/skua_weapon/skua_weapon_kind.cpp src/game/items/kinds/grave/grave_kind.cpp src/game/items/kinds/ice/ice_kind.cpp src/game/items/kinds/inert/floor/arena_gate/arena_gate_kind.cpp src/game/items/kinds/inert/floor/campfire/campfire_kind.cpp src/game/items/kinds/inert/floor/floor_kind.cpp src/game/items/kinds/inert/floor/floor_portal/floor_portal_kind.cpp src/game/items/kinds/inert/floor/lab13_gate1/lab13_gate1_kind.cpp src/game/items/kinds/inert/floor/lab13_gate2/lab13_gate2_kind.cpp src/game/items/kinds/inert/floor/trap/trap_kind.cpp src/game/items/kinds/inert/inert_kind.cpp src/game/items/kinds/lab9_door/lab9_door_kind.cpp src/game/items/kinds/lab9_switch/lab9_switch_kind.cpp src/game/items/kinds/lever/lever_kind.cpp src/game/items/kinds/pentagram/pentagram_kind.cpp src/game/items/kinds/raise_scroll/attrib_scroll/attrib_scroll_kind.cpp src/game/items/kinds/raise_scroll/pool_scroll/end_scroll/end_scroll_kind.cpp src/game/items/kinds/raise_scroll/pool_scroll/hp_scroll/hp_scroll_kind.cpp src/game/items/kinds/raise_scroll/pool_scroll/mana_scroll/mana_scroll_kind.cpp src/game/items/kinds/raise_scroll/pool_scroll/pool_scroll_kind.cpp src/game/items/kinds/raise_scroll/raise_scroll_kind.cpp src/game/items/kinds/raise_scroll/skill_scroll/skill_scroll_kind.cpp src/game/items/kinds/skull/skull_kind.cpp src/game/items/kinds/spawn/spawn_kind.cpp src/game/items/kinds/user/crafting/crafting_kind.cpp src/game/items/kinds/user/crafting/recipe/recipe_kind.cpp src/game/items/kinds/user/crafting/recipe/book/book_kind.cpp src/game/items/kinds/user/crafting/recipe/book/amulet_part/amulet_part_kind.cpp src/game/items/kinds/user/blood_penta/blood_penta_kind.cpp src/game/items/kinds/user/candle/candle_kind.cpp src/game/items/kinds/user/coin/coin_kind.cpp src/game/items/kinds/user/create_item/create_item_kind.cpp src/game/items/kinds/user/explorer_point/explorer_point_kind.cpp src/game/items/kinds/user/crafting/eye_collector/eye_collector_kind.cpp src/game/items/kinds/user/fast_mine_wall/fast_mine_wall_kind.cpp src/game/items/kinds/user/gold_chest/gold_chest_kind.cpp src/game/items/kinds/user/kill_undead/kill_undead_kind.cpp src/game/items/kinds/user/crafting/recipe/lab8_key/lab8_key_kind.cpp src/game/items/kinds/user/lab8_money_shrine/lab8_money_shrine_kind.cpp src/game/items/kinds/user/lab8_shrine/lab8_shrine_kind.cpp src/game/items/kinds/user/labyrinth/labyrinth_kind.cpp src/game/items/kinds/user/ladder/ladder_kind.cpp src/game/items/kinds/user/lockpick/lockpick_kind.cpp src/game/items/kinds/user/magic_portal/magic_portal_kind.cpp src/game/items/kinds/user/mine_wall/mine_wall_kind.cpp src/game/items/kinds/user/crafting/recipe/necklace/necklace_kind.cpp src/game/items/kinds/user/crafting/recipe/book/potion/potion_kind.cpp src/game/items/kinds/user/prisoner/prisoner_kind.cpp src/game/items/kinds/user/crafting/recipe/book/ring_part/ring_part_kind.cpp src/game/items/kinds/user/seyan_portal/seyan_portal_kind.cpp src/game/items/kinds/user/seyan_shrine/seyan_shrine_kind.cpp src/game/items/kinds/user/shrine/shrine_kind.cpp src/game/items/kinds/user/shrine_of_change/shrine_of_change_kind.cpp src/game/items/kinds/user/crafting/soulstone/soulstone_kind.cpp src/game/items/kinds/user/spell_scroll/spell_scroll_kind.cpp src/game/items/kinds/user/statue/statue_kind.cpp src/game/items/kinds/user/stone_pile/stone_pile_kind.cpp src/game/items/kinds/user/stone_sword/stone_sword_kind.cpp src/game/items/kinds/user/teleport/teleport_kind.cpp src/game/items/kinds/user/teleport_scroll/teleport_scroll_kind.cpp src/game/items/kinds/user/tomb/tomb_kind.cpp src/game/items/kinds/user/trash_can/trash_can_kind.cpp src/game/items/kinds/user/treasure_chest/treasure_chest_kind.cpp src/game/items/kinds/user/user_kind.cpp src/game/items/kinds/user/water_pot/water_pot_kind.cpp src/game/items/item_doors.cpp \
	src/game/items/item_create.cpp \
	src/game/items/item_teleport.cpp \
	src/game/items/item_mines.cpp src/game/items/item_pentagram.cpp \
	src/game/items/item_tick.cpp src/game/items/item_step.cpp src/game/items/item_look.cpp \
	src/game/effects/effect_kind.cpp src/game/effects/injured/injured_kind.cpp src/game/effects/respawn_timer/respawn_timer_kind.cpp src/game/effects/death_mist/death_mist_kind.cpp src/game/effects/tomb_rise/tomb_rise_kind.cpp src/game/effects/respawn_mist/respawn_mist_kind.cpp src/game/effects/item_anim/item_anim_kind.cpp src/game/effects/respawn_item/respawn_item_kind.cpp src/game/effects/unqueue_spell/unqueue_spell_kind.cpp src/game/effects/teleport_mist/teleport_mist_kind.cpp src/game/effects/magic/magic_kind.cpp src/game/npc/npc_actions.cpp src/game/npc/driver_generic.cpp src/game/npc/orders/order.cpp src/game/npc/orders/idle/idle_order.cpp src/game/npc/orders/turn/turn_order.cpp src/game/npc/orders/action/action_order.cpp src/game/npc/orders/action/drop/drop_order.cpp src/game/npc/orders/action/pickup/pickup_order.cpp src/game/npc/orders/action/give/give_order.cpp src/game/npc/orders/action/use/use_order.cpp src/game/npc/orders/action/bow/bow_order.cpp src/game/npc/orders/action/wave/wave_order.cpp \
	src/game/populate.cpp src/core/helper.cpp src/core/quote.cpp src/game/skills/skill_table.cpp src/game/skills/skill_driver.cpp src/game/skills/spell_steps.cpp src/game/skills/identify.cpp src/game/skills/skill/passive/casting/casting_skill.cpp src/game/skills/skill/passive/fighting/fighting_skill.cpp src/game/skills/skill/passive/immunity/immunity_skill.cpp src/game/skills/skill/passive/lock/lock_skill.cpp src/game/skills/skill/passive/passive_skill.cpp src/game/skills/skill/passive/still/still_skill.cpp src/game/skills/skill/repair/repair_skill.cpp src/game/skills/skill/warcry/warcry_skill.cpp src/game/skills/spell/dispel/dispel_spell.cpp src/game/skills/spell/ghost/ghost_spell.cpp src/game/skills/spell/hostile/affliction/affliction_spell.cpp src/game/skills/spell/hostile/affliction/curse/curse_spell.cpp src/game/skills/spell/hostile/affliction/stun/stun_spell.cpp src/game/skills/spell/hostile/blast/blast_spell.cpp src/game/skills/spell/hostile/hostile_spell.cpp src/game/skills/spell/identify/identify_spell.cpp src/game/skills/spell/recall/recall_spell.cpp src/game/skills/spell/spell.cpp src/game/skills/spell/targeted/buff/bless/bless_spell.cpp src/game/skills/spell/targeted/buff/buff_spell.cpp src/game/skills/spell/targeted/buff/enhance/enhance_spell.cpp src/game/skills/spell/targeted/buff/light/light_spell.cpp src/game/skills/spell/targeted/buff/magic_shield/magic_shield_spell.cpp src/game/skills/spell/targeted/buff/protect/protect_spell.cpp src/game/skills/spell/targeted/heal/heal_spell.cpp src/game/skills/spell/targeted/targeted_spell.cpp src/game/skills/spell/wimpy/wimpy_spell.cpp \
	src/game/npc/conversation.cpp src/game/area.cpp src/game/path.cpp src/game/visibility.cpp src/game/map.cpp src/game/messages.cpp src/game/stats.cpp src/game/characters/character_kind.cpp src/game/characters/played/played_kind.cpp src/game/characters/played/player/player_kind.cpp src/game/characters/played/usurped/usurped_kind.cpp src/game/characters/companion/companion_kind.cpp src/game/stat.cpp src/game/sight.cpp src/game/lookup.cpp src/game/combat.cpp src/game/inventory.cpp src/game/look.cpp src/game/shop.cpp src/game/depot.cpp src/game/creation.cpp src/game/placement.cpp src/game/tick_counters.cpp src/game/npc/brains/stunrun/stunrun_brain.cpp \
	src/game/npc/brains/base/scripted/city_attack/city_attack_brain.cpp src/game/npc/brains/base/scripted/malte/malte_brain.cpp src/game/npc/lab9.cpp src/core/rdtsc.cpp \
	src/app/sim.cpp src/app/config.cpp src/app/app.cpp src/app/log.cpp src/app/main.cpp src/app/cli.cpp \
	src/app/admin_commands.cpp src/app/console.cpp src/storage/checkpoint.cpp src/app/attach.cpp \
	src/app/lineedit.cpp src/net/connection.cpp src/net/packet_stats.cpp src/app/profiler.cpp src/game/motd.cpp src/net/netserver.cpp src/app/game_net.cpp src/app/game.cpp src/app/content_commands.cpp \
	src/game/npc/brains/npc_brain.cpp src/game/npc/brains/unknown/unknown_brain.cpp src/game/npc/brains/base/brain_base.cpp src/game/npc/brains/base/generic/generic_brain.cpp src/game/npc/brains/base/scripted/scripted_brain.cpp src/game/npc/sights/npc_sight.cpp src/game/npc/sights/city_guard/city_guard_sight.cpp src/storage/storage.cpp \
	src/storage/db/db.cpp src/storage/db/db_schema.cpp src/storage/db/record_db.cpp src/storage/db/globals_db.cpp src/storage/db/recipes_db.cpp \
	src/storage/db/record_fields.cpp src/storage/db/map_db.cpp src/storage/db/world_db.cpp \
	src/storage/snapshot.cpp src/storage/toml.cpp src/storage/content.cpp src/web/web.cpp \
	src/web/web_api.cpp src/web/json.cpp src/web/admin/admin_users.cpp src/web/admin/admin_web.cpp \
	src/web/admin/admin_editor.cpp src/web/admin/admin_labels.cpp src/game/items/item_pool.cpp \
	src/game/ban_list.cpp src/game/recipes.cpp src/game/name_filter.cpp
# objects under .obj/src/ (.obj/web/ is the built site)
SERVER_OBJS = $(SERVER_SRCS:%.cpp=$(OBJDIR)/%.o)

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

.PHONY: format check-format all clean distclean asan san-bin test-san pattern-bin fuzz-bin fuzz check-deep run deps install install-data test test-serial test-asan check seed testworld \
	check-unit check-golden check-layout check-api check-site check-admin check-smoke check-smoke-asan check-ratchet \
	golden-bin site coverage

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

# the admin app's item driver table, from itemdrivers.h's names and comments
DRIVER_INFO = $(OBJDIR)/gen/driver_info.inc
$(DRIVER_INFO): src/core/itemdrivers.h src/web/admin/driver_info.py
	@mkdir -p $(dir $@)
	python3 -I src/web/admin/driver_info.py $< $@
$(OBJDIR)/src/web/admin/admin_labels.o: $(DRIVER_INFO)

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

test: $(TEST_BIN) $(TESTWORLD)
	tests/run_unit.py $(TEST_BIN)

# the same cases one after another in one process (doctest's own runner;
# options in ARGS, e.g. ARGS='-tc="characterize: *"')
test-serial: $(TEST_BIN) $(TESTWORLD)
	$(TEST_BIN) $(ARGS) </dev/null

# the worlds the tests start from (there are no .dat files any more):
#   seed       merc-server init: content/ loaded into an empty world.db and
#              populated (the NPCs come 10 s after the start). The golden run
#              and the smoke tests start from it; make install-data installs it.
#   testworld  the seed after the golden script's ten game minutes (NPCs up,
#              two players): the unit tests and the web tests
CONTENT_FILES := $(shell find content -name '*.toml' 2>/dev/null)
SEED_DIR      = ./$(OBJDIR)/seed
TESTWORLD_DIR = ./$(OBJDIR)/testworld
SEED      = $(SEED_DIR)/world.db
TESTWORLD = $(TESTWORLD_DIR)/world.db
seed: $(SEED)
testworld: $(TESTWORLD)
$(SEED): $(SERVER_BIN) $(CONTENT_FILES) data/badnames.txt data/badwords.txt deploy/server.conf.example
	rm -rf $(SEED_DIR)
	./$(SERVER_BIN) init $(SEED_DIR) --from . > $(OBJDIR)/seed.log 2>&1 || { cat $(OBJDIR)/seed.log; exit 1; }
$(TESTWORLD): $(SEED) tests/golden/golden.sim
	rm -rf $(TESTWORLD_DIR)
	cp -r $(SEED_DIR) $(TESTWORLD_DIR)
	cd $(TESTWORLD_DIR) && $(CURDIR)/$(SERVER_BIN) simulate --ticks 10800 --seed 1 \
		--script $(CURDIR)/tests/golden/golden.sim > sim.log 2>&1 || { tail -20 sim.log; exit 1; }

# everything to run before a commit: unit tests, the golden run (behaviour
# identical to the original server), the on-disk layout, and a real login
# over the network, also under AddressSanitizer. Needs gdb and python3.
# First all four builds in parallel (normal, unit tests, golden, ASan) and the
# two test worlds, then the ten checks side by side; each check's output is
# printed in one piece when it finishes. The smoke tests use different ports.
# the vendored objects first (shared by the variants' sub-makes), then all the
# builds, then the checks side by side (each check also names what it runs
# on, so it works alone; starting the checks while the ASan build still
# compiles saved nothing: the machine is busy either way)
check:
	$(MAKE) $(THIRD_OBJS)
	$(MAKE) $(TEST_BIN) $(SERVER_BIN) golden-bin asan
	$(MAKE) $(TESTWORLD)
	$(MAKE) --output-sync=target check-unit check-golden check-layout check-api check-site check-admin check-smoke \
		check-smoke-asan check-format check-ratchet
	@echo "check: all passed"

# the code style (../.clang-format), with the pinned clang-format
CLANG_FORMAT = ../tools/clang-format
FORMAT_FILES = $(shell find src tests -name '*.cpp' -o -name '*.h' -o -name '*.c' | sort)
format:
	$(CLANG_FORMAT) -i $(FORMAT_FILES)
check-format:
	@$(CLANG_FORMAT) --dry-run --Werror $(FORMAT_FILES) && echo "check-format: OK" || \
		{ echo "check-format: run make format"; exit 1; }

# then no case may depend on the ones before it: shuffled groups, one
# process each (after the cases alone, never beside them: each test
# process holds a world of ~450 MB, and two sets of 12 at once filled the
# memory)
check-unit: $(TEST_BIN) $(TESTWORLD)
	tests/run_unit.py $(TEST_BIN)
	tests/run_unit.py --groups 12 $(TEST_BIN)
check-golden: golden-bin $(SEED)
	tests/golden/golden.sh
check-api: $(SERVER_BIN) $(TESTWORLD)
	tests/web/api_reference.sh ./$(SERVER_BIN)
check-admin: $(SERVER_BIN) $(TESTWORLD)
	tests/web/admin_reference.sh ./$(SERVER_BIN)
check-site: $(SERVER_BIN)
	tests/web/site_test.sh ./$(SERVER_BIN)
check-layout:
	tests/layout/check_layout.sh
check-smoke: $(SERVER_BIN) $(SEED)
	SMOKE_PORT=15555 tests/smoke/smoke_test.sh ./$(SERVER_BIN)
check-smoke-asan: asan $(SEED)
	SMOKE_PORT=15556 tests/smoke/smoke_test.sh $(OBJDIR)/asan/merc-server-asan
check-ratchet:
	tests/oo_ratchet.sh

# what the golden runs and unit tests reach (tests/coverage.sh)
coverage:
	tests/coverage.sh

# the deterministic build the golden run uses (tests/golden/golden.sh)
GOLDEN_OBJ = $(OBJDIR)/golden
golden-bin:
	$(MAKE) $(GOLDEN_OBJ)/merc-server OBJDIR=$(GOLDEN_OBJ) SERVER_BIN=$(GOLDEN_OBJ)/merc-server \
		EXTRA_CFLAGS=-ftrivial-auto-var-init=zero EXTRA_CXXFLAGS=-ftrivial-auto-var-init=zero

# the unit tests under AddressSanitizer
test-asan:
	$(MAKE) test OBJDIR=$(OBJDIR)/asan \
		EXTRA_CXXFLAGS="-fsanitize=address -fno-omit-frame-pointer" EXTRA_LDFLAGS="-fsanitize=address"

$(TEST_BIN): $(TEST_OBJS) $(filter-out $(OBJDIR)/src/app/main.o,$(SERVER_OBJS)) $(THIRD_OBJS)
	$(CXX) $(LDFLAGS) -o $@ $^ $(LIBS)

$(OBJDIR)/tests/%.o: tests/%.cpp $(OBJDIR)/tests/%.d $(HTTPLIB_H)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(DEPFLAGS) -I. -I../third_party/doctest -DMERC_SOURCE_DIR='"$(CURDIR)"' -o $@ -c $<
	@touch $@

DEPFILES = $(SERVER_OBJS:.o=.d) $(TEST_OBJS:.o=.d)
$(DEPFILES):
include $(wildcard $(DEPFILES))

# the memory-safety builds (tests/README.md): ASan + UBSan (incl. array bounds
# inside records) + the checked build's index asserts, zero-initialised locals
# like the golden build, so golden must match its reference under it;
# san-bin the server (golden.sh: GOLDEN_BIN=.obj/san/merc-server), test-san
# the unit tests. pattern-bin: locals filled with a pattern instead of zeros:
# its golden hashes differ from the reference where an uninitialised local
# reaches the world or a client.
SAN_CXXFLAGS = -fsanitize=address,undefined -fsanitize=bounds-strict -fsanitize-recover=undefined,bounds-strict \
	-fno-omit-frame-pointer -DMERC_CHECKED -ftrivial-auto-var-init=zero
SAN_LDFLAGS = -fsanitize=address,undefined
san-bin:
	$(MAKE) $(OBJDIR)/san/merc-server OBJDIR=$(OBJDIR)/san SERVER_BIN=$(OBJDIR)/san/merc-server \
		EXTRA_CFLAGS=-ftrivial-auto-var-init=zero EXTRA_CXXFLAGS="$(SAN_CXXFLAGS)" EXTRA_LDFLAGS="$(SAN_LDFLAGS)"
test-san:
	$(MAKE) test OBJDIR=$(OBJDIR)/san EXTRA_CXXFLAGS="$(SAN_CXXFLAGS)" EXTRA_LDFLAGS="$(SAN_LDFLAGS)"
pattern-bin:
	$(MAKE) $(OBJDIR)/pattern/merc-server OBJDIR=$(OBJDIR)/pattern SERVER_BIN=$(OBJDIR)/pattern/merc-server \
		EXTRA_CFLAGS=-ftrivial-auto-var-init=pattern EXTRA_CXXFLAGS=-ftrivial-auto-var-init=pattern

# libFuzzer over what clients send (tests/README.md, "Fuzzing"): the server's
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
	$(MAKE) $(FUZZ_OBJ)/merc-server $(FUZZ_TARGETS:%=$(FUZZ_OBJ)/fuzz_%) OBJDIR=$(FUZZ_OBJ) \
		SERVER_BIN=$(FUZZ_OBJ)/merc-server CXX=clang++ CC=clang EXTRA_CXXFLAGS="$(FUZZ_CXXFLAGS)" \
		EXTRA_LDFLAGS="$(FUZZ_SAN)"
# (inside that make: OBJDIR is the fuzz folder)
$(OBJDIR)/fuzz_%: tests/fuzz/fuzz_%.cpp tests/fuzz/fuzz_world.h $(filter-out $(OBJDIR)/src/app/main.o,$(SERVER_OBJS)) $(THIRD_OBJS)
	clang++ -std=gnu++20 -O1 -g -fwrapv -fno-strict-aliasing $(FUZZ_SAN) -fsanitize=fuzzer -DMERC_CHECKED \
		-Isrc -I$(OBJDIR)/gen -isystem $(SQLITE_DIR) -isystem $(HTTPLIB_GEN) -DMERC_SOURCE_DIR='"$(CURDIR)"' \
		-o $@ $< $(filter %.o,$^) $(LIBS)
fuzz: fuzz-bin
	@mkdir -p $(FUZZ_OBJ)/$(FUZZ_TARGET)/corpus $(FUZZ_OBJ)/$(FUZZ_TARGET)/crash
	python3 tests/fuzz/make_seeds.py $(FUZZ_TARGET) $(FUZZ_OBJ)/$(FUZZ_TARGET)/seeds
	cd $(FUZZ_OBJ)/$(FUZZ_TARGET) && UBSAN_OPTIONS=halt_on_error=1:symbolize=0 ASAN_OPTIONS=detect_leaks=0:symbolize=0 \
		../fuzz_$(FUZZ_TARGET) -fork=$(FUZZ_JOBS) -ignore_crashes=1 -max_len=1024 -rss_limit_mb=4096 \
		-max_total_time=$(FUZZ_TIME) -timeout=30 -artifact_prefix=crash/ corpus seeds

# the memory-safety checks too slow for make check (tests/README.md, user's
# choice 2026-12-04: run before a push or a milestone): the san build over
# both golden runs and every unit test, stopping at the first sanitizer
# report, then a FUZZ_DEEP-second run of each fuzz target, which must leave
# no new crash file (tests/fuzz/check_fuzz.sh)
FUZZ_DEEP ?= 120
DEEP_ENV   = UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 ASAN_OPTIONS=detect_leaks=0
check-deep: san-bin $(TESTWORLD) $(SEED)
	$(DEEP_ENV) GOLDEN_BIN=$(OBJDIR)/san/merc-server tests/golden/golden.sh
	$(MAKE) $(OBJDIR)/san/tests/run-tests OBJDIR=$(OBJDIR)/san EXTRA_CXXFLAGS="$(SAN_CXXFLAGS)" EXTRA_LDFLAGS="$(SAN_LDFLAGS)"
	$(DEEP_ENV) tests/run_unit.py -j 6 $(OBJDIR)/san/tests/run-tests
	tests/fuzz/check_fuzz.sh $(FUZZ_DEEP) $(FUZZ_TARGETS)
	@echo "check-deep: all passed"

# AddressSanitizer build of the server (.obj/asan/merc-server-asan)
asan:
	$(MAKE) $(OBJDIR)/asan/merc-server-asan OBJDIR=$(OBJDIR)/asan SERVER_BIN=$(OBJDIR)/asan/merc-server-asan \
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

# The first time: an old world's .dat files are brought in if all seven are
# there (they stay), else a new world from content/. An old server.conf's
# "storage = dat" is commented out (it would stop the server).
OLD_DAT = $(foreach f,map char tchar item titem effect global,$(RUNDIR)/.dat/$(f).dat)
run: $(SERVER_BIN) site
	@if [ ! -f $(RUNDIR)/world.db ]; then \
		if [ "$$(ls $(OLD_DAT) 2>/dev/null | wc -l)" = 7 ]; then \
			cd $(RUNDIR) && $(CURDIR)/$(SERVER_BIN) import-dat --yes; \
		else ./$(SERVER_BIN) init $(RUNDIR); fi; fi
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
	@# the world: world.db stays; an old server's .dat files are brought in
	@# once (import-dat; .dat/ stays as it was, unused); else the fresh world
	@if [ -f $(SERVERDIR)/world.db ]; then \
		echo "Keeping the world in $(SERVERDIR)/world.db (make install-data replaces it)"; \
	elif [ -f $(SERVERDIR)/.dat/char.dat ]; then \
		cd $(SERVERDIR) && ./merc-server import-dat --yes && \
		echo "The old world from $(SERVERDIR)/.dat is in world.db now; .dat/ is no longer used"; \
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
