/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * world.db migrations (db_schema.h).
 */
#include <cstdio>

#include "storage/db/db.h"
#include "storage/db/db_schema.h"
#include "storage/db/slot_split.h"
#include "core/server.h"
#include "app/app.h"
#include "app/game_log.h"

/* migration n+1 is migrations[n] */
static const char *const migrations[] = {
        /* 1: the database itself */
        "CREATE TABLE meta ("
        "  key   TEXT PRIMARY KEY,"
        "  value TEXT NOT NULL"
        ") STRICT;"
        "INSERT INTO meta (key, value) VALUES ('created', strftime('%Y-%m-%dT%H:%M:%SZ', 'now'));",

        /* 2: players: one row per player character, one per item it
	   owns. Columns = the struct fields (player_db.cpp's tables); arrays
	   as JSON arrays, strings cut at their NUL, text[] raw. slot = the
	   character / item number in the world when last saved. */
        "CREATE TABLE characters ("
        "  id   INTEGER PRIMARY KEY,"
        "  slot INTEGER NOT NULL UNIQUE,"
        "  \"used\" INTEGER NOT NULL,"
        "  \"name\" TEXT NOT NULL,"
        "  \"reference\" TEXT NOT NULL,"
        "  \"description\" TEXT NOT NULL,"
        "  \"kindred\" INTEGER NOT NULL,"
        "  \"player\" INTEGER NOT NULL,"
        "  \"pass1\" INTEGER NOT NULL,"
        "  \"pass2\" INTEGER NOT NULL,"
        "  \"sprite\" INTEGER NOT NULL,"
        "  \"sound\" INTEGER NOT NULL,"
        "  \"flags\" INTEGER NOT NULL,"
        "  \"alignment\" INTEGER NOT NULL,"
        "  \"temple_x\" INTEGER NOT NULL,"
        "  \"temple_y\" INTEGER NOT NULL,"
        "  \"tavern_x\" INTEGER NOT NULL,"
        "  \"tavern_y\" INTEGER NOT NULL,"
        "  \"temp\" INTEGER NOT NULL,"
        "  \"attrib\" TEXT NOT NULL,"
        "  \"hp\" TEXT NOT NULL,"
        "  \"endurance\" TEXT NOT NULL,"
        "  \"mana\" TEXT NOT NULL,"
        "  \"skill\" TEXT NOT NULL,"
        "  \"weapon_bonus\" INTEGER NOT NULL,"
        "  \"armor_bonus\" INTEGER NOT NULL,"
        "  \"a_hp\" INTEGER NOT NULL,"
        "  \"a_end\" INTEGER NOT NULL,"
        "  \"a_mana\" INTEGER NOT NULL,"
        "  \"light\" INTEGER NOT NULL,"
        "  \"mode\" INTEGER NOT NULL,"
        "  \"speed\" INTEGER NOT NULL,"
        "  \"points\" INTEGER NOT NULL,"
        "  \"points_tot\" INTEGER NOT NULL,"
        "  \"armor\" INTEGER NOT NULL,"
        "  \"weapon\" INTEGER NOT NULL,"
        "  \"x\" INTEGER NOT NULL,"
        "  \"y\" INTEGER NOT NULL,"
        "  \"tox\" INTEGER NOT NULL,"
        "  \"toy\" INTEGER NOT NULL,"
        "  \"frx\" INTEGER NOT NULL,"
        "  \"fry\" INTEGER NOT NULL,"
        "  \"status\" INTEGER NOT NULL,"
        "  \"status2\" INTEGER NOT NULL,"
        "  \"dir\" INTEGER NOT NULL,"
        "  \"gold\" INTEGER NOT NULL,"
        "  \"citem\" INTEGER NOT NULL,"
        "  \"creation_date\" INTEGER NOT NULL,"
        "  \"login_date\" INTEGER NOT NULL,"
        "  \"addr\" INTEGER NOT NULL,"
        "  \"current_online_time\" INTEGER NOT NULL,"
        "  \"total_online_time\" INTEGER NOT NULL,"
        "  \"comp_volume\" INTEGER NOT NULL,"
        "  \"raw_volume\" INTEGER NOT NULL,"
        "  \"idle\" INTEGER NOT NULL,"
        "  \"attack_cn\" INTEGER NOT NULL,"
        "  \"skill_nr\" INTEGER NOT NULL,"
        "  \"skill_target1\" INTEGER NOT NULL,"
        "  \"skill_target2\" INTEGER NOT NULL,"
        "  \"goto_x\" INTEGER NOT NULL,"
        "  \"goto_y\" INTEGER NOT NULL,"
        "  \"use_nr\" INTEGER NOT NULL,"
        "  \"misc_action\" INTEGER NOT NULL,"
        "  \"misc_target1\" INTEGER NOT NULL,"
        "  \"misc_target2\" INTEGER NOT NULL,"
        "  \"cerrno\" INTEGER NOT NULL,"
        "  \"escape_timer\" INTEGER NOT NULL,"
        "  \"enemy\" TEXT NOT NULL,"
        "  \"current_enemy\" INTEGER NOT NULL,"
        "  \"retry\" INTEGER NOT NULL,"
        "  \"stunned\" INTEGER NOT NULL,"
        "  \"speed_mod\" INTEGER NOT NULL,"
        "  \"last_action\" INTEGER NOT NULL,"
        "  \"unused\" INTEGER NOT NULL,"
        "  \"depot_sold\" INTEGER NOT NULL,"
        "  \"gethit_dam\" INTEGER NOT NULL,"
        "  \"gethit_bonus\" INTEGER NOT NULL,"
        "  \"light_bonus\" INTEGER NOT NULL,"
        "  \"passwd\" TEXT NOT NULL,"
        "  \"lastattack\" INTEGER NOT NULL,"
        "  \"future1\" TEXT NOT NULL,"
        "  \"sprite_override\" INTEGER NOT NULL,"
        "  \"future2\" TEXT NOT NULL,"
        "  \"depot_cost\" INTEGER NOT NULL,"
        "  \"luck\" INTEGER NOT NULL,"
        "  \"unreach\" INTEGER NOT NULL,"
        "  \"unreachx\" INTEGER NOT NULL,"
        "  \"unreachy\" INTEGER NOT NULL,"
        "  \"monster_class\" INTEGER NOT NULL,"
        "  \"future3\" TEXT NOT NULL,"
        "  \"logout_date\" INTEGER NOT NULL,"
        "  \"data\" TEXT NOT NULL,"
        "  \"text_slots\" BLOB NOT NULL,"
        "  CHECK (slot>0)"
        ") STRICT;"
        "CREATE TABLE items ("
        "  id    INTEGER PRIMARY KEY,"
        "  owner INTEGER NOT NULL REFERENCES characters(id) ON DELETE CASCADE,"
        "  place TEXT NOT NULL CHECK (place IN ('inventory', 'worn', 'spell', 'depot', 'hand')),"
        "  pos   INTEGER NOT NULL,"
        "  slot  INTEGER NOT NULL,"
        "  \"used\" INTEGER NOT NULL,"
        "  \"name\" TEXT NOT NULL,"
        "  \"reference\" TEXT NOT NULL,"
        "  \"description\" TEXT NOT NULL,"
        "  \"flags\" INTEGER NOT NULL,"
        "  \"value\" INTEGER NOT NULL,"
        "  \"placement\" INTEGER NOT NULL,"
        "  \"temp\" INTEGER NOT NULL,"
        "  \"damage_state\" INTEGER NOT NULL,"
        "  \"max_age\" TEXT NOT NULL,"
        "  \"current_age\" TEXT NOT NULL,"
        "  \"max_damage\" INTEGER NOT NULL,"
        "  \"current_damage\" INTEGER NOT NULL,"
        "  \"attrib\" TEXT NOT NULL,"
        "  \"hp\" TEXT NOT NULL,"
        "  \"endurance\" TEXT NOT NULL,"
        "  \"mana\" TEXT NOT NULL,"
        "  \"skill\" TEXT NOT NULL,"
        "  \"armor\" TEXT NOT NULL,"
        "  \"weapon\" TEXT NOT NULL,"
        "  \"light\" TEXT NOT NULL,"
        "  \"duration\" INTEGER NOT NULL,"
        "  \"cost\" INTEGER NOT NULL,"
        "  \"power\" INTEGER NOT NULL,"
        "  \"active\" INTEGER NOT NULL,"
        "  \"x\" INTEGER NOT NULL,"
        "  \"y\" INTEGER NOT NULL,"
        "  \"sprite_override\" INTEGER NOT NULL,"
        "  \"sprite\" TEXT NOT NULL,"
        "  \"status\" TEXT NOT NULL,"
        "  \"gethit_dam\" TEXT NOT NULL,"
        "  \"min_rank\" INTEGER NOT NULL,"
        "  \"future\" TEXT NOT NULL,"
        "  \"future3\" TEXT NOT NULL,"
        "  \"t_bought\" INTEGER NOT NULL,"
        "  \"t_sold\" INTEGER NOT NULL,"
        "  \"driver\" INTEGER NOT NULL,"
        "  \"data\" TEXT NOT NULL,"
        "  UNIQUE (owner, place, pos)"
        ") STRICT;",

        /* 3: the global counters and settings (struct global, one row; the
	   i386 padding is not stored) and the ban list. A ban keeps its
	   position in the list: the god commands number them. */
        "CREATE TABLE globals ("
        "  id INTEGER PRIMARY KEY CHECK (id=1),"
        "  \"mdtime\" INTEGER NOT NULL,"
        "  \"mdday\" INTEGER NOT NULL,"
        "  \"mdyear\" INTEGER NOT NULL,"
        "  \"dlight\" INTEGER NOT NULL,"
        "  \"players_created\" INTEGER NOT NULL,"
        "  \"npcs_created\" INTEGER NOT NULL,"
        "  \"players_died\" INTEGER NOT NULL,"
        "  \"npcs_died\" INTEGER NOT NULL,"
        "  \"character_cnt\" INTEGER NOT NULL,"
        "  \"item_cnt\" INTEGER NOT NULL,"
        "  \"effect_cnt\" INTEGER NOT NULL,"
        "  \"expire_cnt\" INTEGER NOT NULL,"
        "  \"expire_run\" INTEGER NOT NULL,"
        "  \"gc_cnt\" INTEGER NOT NULL,"
        "  \"gc_run\" INTEGER NOT NULL,"
        "  \"lost_cnt\" INTEGER NOT NULL,"
        "  \"lost_run\" INTEGER NOT NULL,"
        "  \"reset_char\" INTEGER NOT NULL,"
        "  \"reset_item\" INTEGER NOT NULL,"
        "  \"ticker\" INTEGER NOT NULL,"
        "  \"total_online_time\" INTEGER NOT NULL,"
        "  \"online_per_hour\" TEXT NOT NULL,"
        "  \"flags\" INTEGER NOT NULL,"
        "  \"uptime\" INTEGER NOT NULL,"
        "  \"uptime_per_hour\" TEXT NOT NULL,"
        "  \"awake\" INTEGER NOT NULL,"
        "  \"body\" INTEGER NOT NULL,"
        "  \"players_online\" INTEGER NOT NULL,"
        "  \"queuesize\" INTEGER NOT NULL,"
        "  \"recv\" INTEGER NOT NULL,"
        "  \"send\" INTEGER NOT NULL,"
        "  \"transfer_reset_time\" INTEGER NOT NULL,"
        "  \"load_avg\" INTEGER NOT NULL,"
        "  \"load\" INTEGER NOT NULL,"
        "  \"max_online\" INTEGER NOT NULL,"
        "  \"max_online_per_hour\" TEXT NOT NULL,"
        "  \"fullmoon\" INTEGER NOT NULL,"
        "  \"newmoon\" INTEGER NOT NULL,"
        "  \"unique\" INTEGER NOT NULL,"
        "  \"cap\" INTEGER NOT NULL"
        ") STRICT;"
        "CREATE TABLE bans ("
        "  pos     INTEGER PRIMARY KEY CHECK (pos>=0),"
        "  creator TEXT NOT NULL,"
        "  victim  TEXT NOT NULL,"
        "  addr    INTEGER NOT NULL"
        ") STRICT;",

        /* 4: the character and item templates: every slot of tchar.dat /
	   titem.dat that isn't all zeros, id = the template number, a column per
	   field (all of them: a template's item[]/worn[] hold template numbers,
	   and unused slots keep whatever data they had). A string column has a
	   <name>_tail BLOB with the bytes after its NUL (NULL: none), here and,
	   added, in the player tables: some packets send those bytes. */
        "ALTER TABLE characters ADD COLUMN name_tail BLOB;"
        "ALTER TABLE characters ADD COLUMN reference_tail BLOB;"
        "ALTER TABLE characters ADD COLUMN description_tail BLOB;"
        "ALTER TABLE characters ADD COLUMN passwd_tail BLOB;"
        "ALTER TABLE items ADD COLUMN name_tail BLOB;"
        "ALTER TABLE items ADD COLUMN reference_tail BLOB;"
        "ALTER TABLE items ADD COLUMN description_tail BLOB;"
        "CREATE TABLE char_templates ("
        "  id INTEGER PRIMARY KEY CHECK (id>=0),"
        "  \"used\" INTEGER NOT NULL,"
        "  \"name\" TEXT NOT NULL,"
        "  \"name_tail\" BLOB,"
        "  \"reference\" TEXT NOT NULL,"
        "  \"reference_tail\" BLOB,"
        "  \"description\" TEXT NOT NULL,"
        "  \"description_tail\" BLOB,"
        "  \"kindred\" INTEGER NOT NULL,"
        "  \"player\" INTEGER NOT NULL,"
        "  \"pass1\" INTEGER NOT NULL,"
        "  \"pass2\" INTEGER NOT NULL,"
        "  \"sprite\" INTEGER NOT NULL,"
        "  \"sound\" INTEGER NOT NULL,"
        "  \"flags\" INTEGER NOT NULL,"
        "  \"alignment\" INTEGER NOT NULL,"
        "  \"temple_x\" INTEGER NOT NULL,"
        "  \"temple_y\" INTEGER NOT NULL,"
        "  \"tavern_x\" INTEGER NOT NULL,"
        "  \"tavern_y\" INTEGER NOT NULL,"
        "  \"temp\" INTEGER NOT NULL,"
        "  \"attrib\" TEXT NOT NULL,"
        "  \"hp\" TEXT NOT NULL,"
        "  \"endurance\" TEXT NOT NULL,"
        "  \"mana\" TEXT NOT NULL,"
        "  \"skill\" TEXT NOT NULL,"
        "  \"weapon_bonus\" INTEGER NOT NULL,"
        "  \"armor_bonus\" INTEGER NOT NULL,"
        "  \"a_hp\" INTEGER NOT NULL,"
        "  \"a_end\" INTEGER NOT NULL,"
        "  \"a_mana\" INTEGER NOT NULL,"
        "  \"light\" INTEGER NOT NULL,"
        "  \"mode\" INTEGER NOT NULL,"
        "  \"speed\" INTEGER NOT NULL,"
        "  \"points\" INTEGER NOT NULL,"
        "  \"points_tot\" INTEGER NOT NULL,"
        "  \"armor\" INTEGER NOT NULL,"
        "  \"weapon\" INTEGER NOT NULL,"
        "  \"x\" INTEGER NOT NULL,"
        "  \"y\" INTEGER NOT NULL,"
        "  \"tox\" INTEGER NOT NULL,"
        "  \"toy\" INTEGER NOT NULL,"
        "  \"frx\" INTEGER NOT NULL,"
        "  \"fry\" INTEGER NOT NULL,"
        "  \"status\" INTEGER NOT NULL,"
        "  \"status2\" INTEGER NOT NULL,"
        "  \"dir\" INTEGER NOT NULL,"
        "  \"gold\" INTEGER NOT NULL,"
        "  \"item\" TEXT NOT NULL,"
        "  \"worn\" TEXT NOT NULL,"
        "  \"spell\" TEXT NOT NULL,"
        "  \"citem\" INTEGER NOT NULL,"
        "  \"creation_date\" INTEGER NOT NULL,"
        "  \"login_date\" INTEGER NOT NULL,"
        "  \"addr\" INTEGER NOT NULL,"
        "  \"current_online_time\" INTEGER NOT NULL,"
        "  \"total_online_time\" INTEGER NOT NULL,"
        "  \"comp_volume\" INTEGER NOT NULL,"
        "  \"raw_volume\" INTEGER NOT NULL,"
        "  \"idle\" INTEGER NOT NULL,"
        "  \"attack_cn\" INTEGER NOT NULL,"
        "  \"skill_nr\" INTEGER NOT NULL,"
        "  \"skill_target1\" INTEGER NOT NULL,"
        "  \"skill_target2\" INTEGER NOT NULL,"
        "  \"goto_x\" INTEGER NOT NULL,"
        "  \"goto_y\" INTEGER NOT NULL,"
        "  \"use_nr\" INTEGER NOT NULL,"
        "  \"misc_action\" INTEGER NOT NULL,"
        "  \"misc_target1\" INTEGER NOT NULL,"
        "  \"misc_target2\" INTEGER NOT NULL,"
        "  \"cerrno\" INTEGER NOT NULL,"
        "  \"escape_timer\" INTEGER NOT NULL,"
        "  \"enemy\" TEXT NOT NULL,"
        "  \"current_enemy\" INTEGER NOT NULL,"
        "  \"retry\" INTEGER NOT NULL,"
        "  \"stunned\" INTEGER NOT NULL,"
        "  \"speed_mod\" INTEGER NOT NULL,"
        "  \"last_action\" INTEGER NOT NULL,"
        "  \"unused\" INTEGER NOT NULL,"
        "  \"depot_sold\" INTEGER NOT NULL,"
        "  \"gethit_dam\" INTEGER NOT NULL,"
        "  \"gethit_bonus\" INTEGER NOT NULL,"
        "  \"light_bonus\" INTEGER NOT NULL,"
        "  \"passwd\" TEXT NOT NULL,"
        "  \"passwd_tail\" BLOB,"
        "  \"lastattack\" INTEGER NOT NULL,"
        "  \"future1\" TEXT NOT NULL,"
        "  \"sprite_override\" INTEGER NOT NULL,"
        "  \"future2\" TEXT NOT NULL,"
        "  \"depot\" TEXT NOT NULL,"
        "  \"depot_cost\" INTEGER NOT NULL,"
        "  \"luck\" INTEGER NOT NULL,"
        "  \"unreach\" INTEGER NOT NULL,"
        "  \"unreachx\" INTEGER NOT NULL,"
        "  \"unreachy\" INTEGER NOT NULL,"
        "  \"monster_class\" INTEGER NOT NULL,"
        "  \"future3\" TEXT NOT NULL,"
        "  \"logout_date\" INTEGER NOT NULL,"
        "  \"data\" TEXT NOT NULL,"
        "  \"text_slots\" BLOB NOT NULL"
        ") STRICT;"
        "CREATE TABLE item_templates ("
        "  id INTEGER PRIMARY KEY CHECK (id>=0),"
        "  \"used\" INTEGER NOT NULL,"
        "  \"name\" TEXT NOT NULL,"
        "  \"name_tail\" BLOB,"
        "  \"reference\" TEXT NOT NULL,"
        "  \"reference_tail\" BLOB,"
        "  \"description\" TEXT NOT NULL,"
        "  \"description_tail\" BLOB,"
        "  \"flags\" INTEGER NOT NULL,"
        "  \"value\" INTEGER NOT NULL,"
        "  \"placement\" INTEGER NOT NULL,"
        "  \"temp\" INTEGER NOT NULL,"
        "  \"damage_state\" INTEGER NOT NULL,"
        "  \"max_age\" TEXT NOT NULL,"
        "  \"current_age\" TEXT NOT NULL,"
        "  \"max_damage\" INTEGER NOT NULL,"
        "  \"current_damage\" INTEGER NOT NULL,"
        "  \"attrib\" TEXT NOT NULL,"
        "  \"hp\" TEXT NOT NULL,"
        "  \"endurance\" TEXT NOT NULL,"
        "  \"mana\" TEXT NOT NULL,"
        "  \"skill\" TEXT NOT NULL,"
        "  \"armor\" TEXT NOT NULL,"
        "  \"weapon\" TEXT NOT NULL,"
        "  \"light\" TEXT NOT NULL,"
        "  \"duration\" INTEGER NOT NULL,"
        "  \"cost\" INTEGER NOT NULL,"
        "  \"power\" INTEGER NOT NULL,"
        "  \"active\" INTEGER NOT NULL,"
        "  \"x\" INTEGER NOT NULL,"
        "  \"y\" INTEGER NOT NULL,"
        "  \"carried\" INTEGER NOT NULL,"
        "  \"sprite_override\" INTEGER NOT NULL,"
        "  \"sprite\" TEXT NOT NULL,"
        "  \"status\" TEXT NOT NULL,"
        "  \"gethit_dam\" TEXT NOT NULL,"
        "  \"min_rank\" INTEGER NOT NULL,"
        "  \"future\" TEXT NOT NULL,"
        "  \"future3\" TEXT NOT NULL,"
        "  \"t_bought\" INTEGER NOT NULL,"
        "  \"t_sold\" INTEGER NOT NULL,"
        "  \"driver\" INTEGER NOT NULL,"
        "  \"data\" TEXT NOT NULL"
        ") STRICT;",

        /* 5: the map: one row per 32x32 chunk of tiles that isn't all
	   zeros; cx, cy = the chunk (tiles cx*32.., cy*32..). Each field of
	   struct map is a column with the chunk's 1024 values in row order
	   (x first), little-endian, as many bytes each as the field has. */
        "CREATE TABLE map_chunks ("
        "  cx      INTEGER NOT NULL CHECK (cx>=0),"
        "  cy      INTEGER NOT NULL CHECK (cy>=0),"
        "  sprite  BLOB NOT NULL,"
        "  fsprite BLOB NOT NULL,"
        "  ch      BLOB NOT NULL,"
        "  to_ch   BLOB NOT NULL,"
        "  it      BLOB NOT NULL,"
        "  dlight  BLOB NOT NULL,"
        "  light   BLOB NOT NULL,"
        "  flags   BLOB NOT NULL,"
        "  PRIMARY KEY (cx, cy)"
        ") STRICT;",

        /* 6: the live world: every character (players and NPCs), item and
	   effect slot that isn't all zeros, id = its number, all fields, like
	   the templates; saved by the snapshot writer with everything else in
	   one transaction. Replaces the player-shaped tables of migration 2
	   (their players are taken from char.dat/item.dat again the next time
	   the server starts with storage = sqlite). is_player / is_body are
	   computed from the flags, for queries. */
        "DROP TABLE items;"
        "DROP TABLE characters;"
        "CREATE TABLE characters ("
        "  id INTEGER PRIMARY KEY CHECK (id>=0),"
        "  \"used\" INTEGER NOT NULL,"
        "  \"name\" TEXT NOT NULL,"
        "  \"name_tail\" BLOB,"
        "  \"reference\" TEXT NOT NULL,"
        "  \"reference_tail\" BLOB,"
        "  \"description\" TEXT NOT NULL,"
        "  \"description_tail\" BLOB,"
        "  \"kindred\" INTEGER NOT NULL,"
        "  \"player\" INTEGER NOT NULL,"
        "  \"pass1\" INTEGER NOT NULL,"
        "  \"pass2\" INTEGER NOT NULL,"
        "  \"sprite\" INTEGER NOT NULL,"
        "  \"sound\" INTEGER NOT NULL,"
        "  \"flags\" INTEGER NOT NULL,"
        "  \"alignment\" INTEGER NOT NULL,"
        "  \"temple_x\" INTEGER NOT NULL,"
        "  \"temple_y\" INTEGER NOT NULL,"
        "  \"tavern_x\" INTEGER NOT NULL,"
        "  \"tavern_y\" INTEGER NOT NULL,"
        "  \"temp\" INTEGER NOT NULL,"
        "  \"attrib\" TEXT NOT NULL,"
        "  \"hp\" TEXT NOT NULL,"
        "  \"endurance\" TEXT NOT NULL,"
        "  \"mana\" TEXT NOT NULL,"
        "  \"skill\" TEXT NOT NULL,"
        "  \"weapon_bonus\" INTEGER NOT NULL,"
        "  \"armor_bonus\" INTEGER NOT NULL,"
        "  \"a_hp\" INTEGER NOT NULL,"
        "  \"a_end\" INTEGER NOT NULL,"
        "  \"a_mana\" INTEGER NOT NULL,"
        "  \"light\" INTEGER NOT NULL,"
        "  \"mode\" INTEGER NOT NULL,"
        "  \"speed\" INTEGER NOT NULL,"
        "  \"points\" INTEGER NOT NULL,"
        "  \"points_tot\" INTEGER NOT NULL,"
        "  \"armor\" INTEGER NOT NULL,"
        "  \"weapon\" INTEGER NOT NULL,"
        "  \"x\" INTEGER NOT NULL,"
        "  \"y\" INTEGER NOT NULL,"
        "  \"tox\" INTEGER NOT NULL,"
        "  \"toy\" INTEGER NOT NULL,"
        "  \"frx\" INTEGER NOT NULL,"
        "  \"fry\" INTEGER NOT NULL,"
        "  \"status\" INTEGER NOT NULL,"
        "  \"status2\" INTEGER NOT NULL,"
        "  \"dir\" INTEGER NOT NULL,"
        "  \"gold\" INTEGER NOT NULL,"
        "  \"item\" TEXT NOT NULL,"
        "  \"worn\" TEXT NOT NULL,"
        "  \"spell\" TEXT NOT NULL,"
        "  \"citem\" INTEGER NOT NULL,"
        "  \"creation_date\" INTEGER NOT NULL,"
        "  \"login_date\" INTEGER NOT NULL,"
        "  \"addr\" INTEGER NOT NULL,"
        "  \"current_online_time\" INTEGER NOT NULL,"
        "  \"total_online_time\" INTEGER NOT NULL,"
        "  \"comp_volume\" INTEGER NOT NULL,"
        "  \"raw_volume\" INTEGER NOT NULL,"
        "  \"idle\" INTEGER NOT NULL,"
        "  \"attack_cn\" INTEGER NOT NULL,"
        "  \"skill_nr\" INTEGER NOT NULL,"
        "  \"skill_target1\" INTEGER NOT NULL,"
        "  \"skill_target2\" INTEGER NOT NULL,"
        "  \"goto_x\" INTEGER NOT NULL,"
        "  \"goto_y\" INTEGER NOT NULL,"
        "  \"use_nr\" INTEGER NOT NULL,"
        "  \"misc_action\" INTEGER NOT NULL,"
        "  \"misc_target1\" INTEGER NOT NULL,"
        "  \"misc_target2\" INTEGER NOT NULL,"
        "  \"cerrno\" INTEGER NOT NULL,"
        "  \"escape_timer\" INTEGER NOT NULL,"
        "  \"enemy\" TEXT NOT NULL,"
        "  \"current_enemy\" INTEGER NOT NULL,"
        "  \"retry\" INTEGER NOT NULL,"
        "  \"stunned\" INTEGER NOT NULL,"
        "  \"speed_mod\" INTEGER NOT NULL,"
        "  \"last_action\" INTEGER NOT NULL,"
        "  \"unused\" INTEGER NOT NULL,"
        "  \"depot_sold\" INTEGER NOT NULL,"
        "  \"gethit_dam\" INTEGER NOT NULL,"
        "  \"gethit_bonus\" INTEGER NOT NULL,"
        "  \"light_bonus\" INTEGER NOT NULL,"
        "  \"passwd\" TEXT NOT NULL,"
        "  \"passwd_tail\" BLOB,"
        "  \"lastattack\" INTEGER NOT NULL,"
        "  \"future1\" TEXT NOT NULL,"
        "  \"sprite_override\" INTEGER NOT NULL,"
        "  \"future2\" TEXT NOT NULL,"
        "  \"depot\" TEXT NOT NULL,"
        "  \"depot_cost\" INTEGER NOT NULL,"
        "  \"luck\" INTEGER NOT NULL,"
        "  \"unreach\" INTEGER NOT NULL,"
        "  \"unreachx\" INTEGER NOT NULL,"
        "  \"unreachy\" INTEGER NOT NULL,"
        "  \"monster_class\" INTEGER NOT NULL,"
        "  \"future3\" TEXT NOT NULL,"
        "  \"logout_date\" INTEGER NOT NULL,"
        "  \"data\" TEXT NOT NULL,"
        "  \"text_slots\" BLOB NOT NULL,"
        "  is_player INTEGER GENERATED ALWAYS AS ((flags >> 5) & 1) VIRTUAL,"
        "  is_body   INTEGER GENERATED ALWAYS AS ((flags >> 17) & 1) VIRTUAL"
        ") STRICT;"
        "CREATE TABLE items ("
        "  id INTEGER PRIMARY KEY CHECK (id>=0),"
        "  \"used\" INTEGER NOT NULL,"
        "  \"name\" TEXT NOT NULL,"
        "  \"name_tail\" BLOB,"
        "  \"reference\" TEXT NOT NULL,"
        "  \"reference_tail\" BLOB,"
        "  \"description\" TEXT NOT NULL,"
        "  \"description_tail\" BLOB,"
        "  \"flags\" INTEGER NOT NULL,"
        "  \"value\" INTEGER NOT NULL,"
        "  \"placement\" INTEGER NOT NULL,"
        "  \"temp\" INTEGER NOT NULL,"
        "  \"damage_state\" INTEGER NOT NULL,"
        "  \"max_age\" TEXT NOT NULL,"
        "  \"current_age\" TEXT NOT NULL,"
        "  \"max_damage\" INTEGER NOT NULL,"
        "  \"current_damage\" INTEGER NOT NULL,"
        "  \"attrib\" TEXT NOT NULL,"
        "  \"hp\" TEXT NOT NULL,"
        "  \"endurance\" TEXT NOT NULL,"
        "  \"mana\" TEXT NOT NULL,"
        "  \"skill\" TEXT NOT NULL,"
        "  \"armor\" TEXT NOT NULL,"
        "  \"weapon\" TEXT NOT NULL,"
        "  \"light\" TEXT NOT NULL,"
        "  \"duration\" INTEGER NOT NULL,"
        "  \"cost\" INTEGER NOT NULL,"
        "  \"power\" INTEGER NOT NULL,"
        "  \"active\" INTEGER NOT NULL,"
        "  \"x\" INTEGER NOT NULL,"
        "  \"y\" INTEGER NOT NULL,"
        "  \"carried\" INTEGER NOT NULL,"
        "  \"sprite_override\" INTEGER NOT NULL,"
        "  \"sprite\" TEXT NOT NULL,"
        "  \"status\" TEXT NOT NULL,"
        "  \"gethit_dam\" TEXT NOT NULL,"
        "  \"min_rank\" INTEGER NOT NULL,"
        "  \"future\" TEXT NOT NULL,"
        "  \"future3\" TEXT NOT NULL,"
        "  \"t_bought\" INTEGER NOT NULL,"
        "  \"t_sold\" INTEGER NOT NULL,"
        "  \"driver\" INTEGER NOT NULL,"
        "  \"data\" TEXT NOT NULL"
        ") STRICT;"
        "CREATE TABLE effects ("
        "  id       INTEGER PRIMARY KEY CHECK (id>=0),"
        "  used     INTEGER NOT NULL,"
        "  flags    INTEGER NOT NULL,"
        "  type     INTEGER NOT NULL,"
        "  duration INTEGER NOT NULL,"
        "  data     TEXT NOT NULL"
        ") STRICT;",

        /* 7: the admin app: staff accounts (name, yescrypt hash, role:
	   admin = everything incl. accounts, builder = templates and content,
	   moderator = players and bans) and the audit log of every change made
	   through it (who, when, what, the record before and after, as JSON). */
        "CREATE TABLE admin_users ("
        "  name       TEXT PRIMARY KEY COLLATE NOCASE,"
        "  hash       TEXT NOT NULL,"
        "  role       TEXT NOT NULL CHECK (role IN ('admin', 'builder', 'moderator')),"
        "  created    TEXT NOT NULL,"
        "  last_login TEXT"
        ") STRICT;"
        "CREATE TABLE audit_log ("
        "  id     INTEGER PRIMARY KEY,"
        "  at     TEXT NOT NULL,"
        "  user   TEXT NOT NULL,"
        "  action TEXT NOT NULL,"
        "  target TEXT NOT NULL,"
        "  before TEXT,"
        "  after  TEXT"
        ") STRICT;"
        "CREATE INDEX audit_log_at ON audit_log (at);",

        /* 8: the crafting recipes (game/world/recipes.h), content like the templates:
	   a book per kind of craft (its miss text and font), its rows (base +
	   ingredient -> result, or a refusal text instead; ingredient 0 = nothing
	   in the hand) and what a soulstone enhances. Filled with the values the
	   code held until now, so an existing world keeps its recipes. */
        "CREATE TABLE recipe_books ("
        "  book TEXT PRIMARY KEY,"
        "  miss TEXT NOT NULL,"
        "  font INTEGER NOT NULL"
        ") STRICT;"
        "CREATE TABLE recipes ("
        "  book       TEXT NOT NULL REFERENCES recipe_books (book),"
        "  base       INTEGER NOT NULL CHECK (base>0),"
        "  ingredient INTEGER NOT NULL CHECK (ingredient>=0),"
        "  result     INTEGER NOT NULL CHECK (result>=0),"
        "  refusal    TEXT,"
        "  PRIMARY KEY (book, base, ingredient),"
        "  CHECK ((result>0) <> (refusal IS NOT NULL))"
        ") STRICT;"
        "CREATE TABLE soulstone_equipment ("
        "  temp INTEGER PRIMARY KEY CHECK (temp>0)"
        ") STRICT;"
        "INSERT INTO recipe_books (book, miss, font) VALUES "
        "('potion', 'Sorry?\n', 0), ('ring', '', 0), ('polish', '', 0), ('amulet', 'That doesn''t fit.\n', 1);"
        "INSERT INTO recipes (book, base, ingredient, result, refusal) VALUES"
        "('potion',100,18,101,NULL),('potion',100,46,102,NULL),('potion',100,141,145,NULL),('potion',100,140,144,NULL),"
        "('potion',100,142,143,NULL),('potion',100,197,219,NULL),"
        "('potion',100,198,220,NULL),('potion',100,199,218,NULL),('potion',100,294,295,NULL),('potion',143,18,146,NULL)"
        ",('potion',143,46,146,NULL),('potion',143,140,147,NULL),"
        "('potion',143,141,146,NULL),('potion',143,142,146,NULL),('potion',143,197,146,NULL),('potion',143,198,146,"
        "NULL),('potion',143,199,146,NULL),('potion',143,294,146,NULL),"
        "('potion',144,18,146,NULL),('potion',144,46,146,NULL),('potion',144,140,146,NULL),('potion',144,141,146,NULL),"
        "('potion',144,142,147,NULL),('potion',144,197,146,NULL),"
        "('potion',144,198,146,NULL),('potion',144,199,146,NULL),('potion',144,294,146,NULL),('potion',145,18,146,NULL)"
        ",('potion',145,46,146,NULL),('potion',145,140,146,NULL),"
        "('potion',145,141,146,NULL),('potion',145,142,146,NULL),('potion',145,197,146,NULL),('potion',145,198,146,"
        "NULL),('potion',145,199,146,NULL),('potion',145,294,146,NULL),"
        "('potion',146,18,146,NULL),('potion',146,46,146,NULL),('potion',146,140,146,NULL),('potion',146,141,146,NULL),"
        "('potion',146,142,146,NULL),('potion',146,197,146,NULL),"
        "('potion',146,198,146,NULL),('potion',146,199,146,NULL),('potion',146,294,146,NULL),('potion',147,18,146,NULL)"
        ",('potion',147,46,146,NULL),('potion',147,141,148,NULL),"
        "('potion',147,140,146,NULL),('potion',147,142,146,NULL),('potion',147,197,146,NULL),('potion',147,198,146,"
        "NULL),('potion',147,199,146,NULL),('potion',147,294,146,NULL),"
        "('potion',218,18,146,NULL),('potion',218,46,146,NULL),('potion',218,141,146,NULL),('potion',218,140,146,NULL),"
        "('potion',218,142,146,NULL),('potion',218,197,223,NULL),"
        "('potion',218,198,221,NULL),('potion',218,199,146,NULL),('potion',218,294,146,NULL),('potion',219,18,146,NULL)"
        ",('potion',219,46,146,NULL),('potion',219,141,146,NULL),"
        "('potion',219,140,146,NULL),('potion',219,142,146,NULL),('potion',219,197,146,NULL),('potion',219,198,222,"
        "NULL),('potion',219,199,223,NULL),('potion',219,294,146,NULL),"
        "('potion',220,18,146,NULL),('potion',220,46,146,NULL),('potion',220,141,146,NULL),('potion',220,140,146,NULL),"
        "('potion',220,142,146,NULL),('potion',220,197,222,NULL),"
        "('potion',220,198,146,NULL),('potion',220,199,221,NULL),('potion',220,294,146,NULL),('potion',221,18,146,NULL)"
        ",('potion',221,46,146,NULL),('potion',221,141,146,NULL),"
        "('potion',221,140,146,NULL),('potion',221,142,146,NULL),('potion',221,197,224,NULL),('potion',221,198,146,"
        "NULL),('potion',221,199,146,NULL),('potion',221,294,146,NULL),"
        "('potion',222,18,146,NULL),('potion',222,46,146,NULL),('potion',222,141,146,NULL),('potion',222,140,146,NULL),"
        "('potion',222,142,146,NULL),('potion',222,197,146,NULL),"
        "('potion',222,198,146,NULL),('potion',222,199,224,NULL),('potion',222,294,146,NULL),('potion',223,18,146,NULL)"
        ",('potion',223,46,146,NULL),('potion',223,141,146,NULL),"
        "('potion',223,140,146,NULL),('potion',223,142,146,NULL),('potion',223,197,146,NULL),('potion',223,198,224,"
        "NULL),('potion',223,199,146,NULL),('potion',223,294,146,NULL),"
        "('potion',295,18,146,NULL),('potion',295,46,146,NULL),('potion',295,141,146,NULL),('potion',295,140,146,NULL),"
        "('potion',295,142,146,NULL),('potion',295,197,146,NULL),"
        "('potion',295,198,146,NULL),('potion',295,199,146,NULL),('potion',295,294,146,NULL),('ring',337,339,362,NULL),"
        "('ring',337,340,363,NULL),('ring',337,341,364,NULL),"
        "('ring',337,342,365,NULL),('ring',337,343,366,NULL),('ring',337,344,367,NULL),('ring',337,345,368,NULL),('"
        "ring',337,346,369,NULL),('ring',337,347,370,NULL),"
        "('ring',337,487,490,NULL),('ring',337,488,491,NULL),('ring',337,489,492,NULL),('ring',338,339,348,NULL),('"
        "ring',338,340,349,NULL),('ring',338,341,350,NULL),"
        "('ring',338,342,351,NULL),('ring',338,343,352,NULL),('ring',338,344,353,NULL),('ring',338,345,354,NULL),('"
        "ring',338,346,355,NULL),('ring',338,347,356,NULL),"
        "('ring',338,487,0,'This stone is too powerful for a silver ring.\n'),('ring',338,488,0,'This stone is too "
        "powerful for a silver ring.\n'),('ring',338,489,0,'This stone is too powerful for a silver "
        "ring.\n'),('polish',360,0,337,NULL),('polish',361,0,338,NULL),('amulet',471,472,476,NULL),"
        "('amulet',472,471,476,NULL),('amulet',471,473,474,NULL),('amulet',473,471,474,NULL),('amulet',472,473,475,"
        "NULL),('amulet',473,472,475,NULL),('amulet',471,475,466,NULL),"
        "('amulet',475,471,466,NULL),('amulet',472,474,466,NULL),('amulet',474,472,466,NULL),('amulet',473,476,466,"
        "NULL),('amulet',476,473,466,NULL);"
        "INSERT INTO soulstone_equipment (temp) VALUES"
        "(27),(28),(29),(30),(31),(32),(33),(34),(35),(36),(37),(38),(39),(40),"
        "(41),(42),(43),(44),(51),(52),(53),(54),(55),(56),(57),(58),(59),(60),"
        "(61),(62),(63),(64),(65),(66),(67),(68),(69),(70),(71),(72),(73),(74),"
        "(75),(76),(77),(78),(79),(80),(94),(95),(96),(97),(98),(99),(116),(125),"
        "(158),(501),(502),(503),(523),(524),(813),(981),(982),(983),(984),(985),(986);",

        /* 9: a weather zone per map tile: a column with the chunk's 1024
	   values like the other fields (2 bytes each, all zero = no zone).
	   ALTER cannot add a NOT NULL blob without a default, so the old rows
	   are filled with zeros right after. */
        "ALTER TABLE map_chunks ADD COLUMN zone BLOB;"
        "UPDATE map_chunks SET zone = zeroblob(2048);",

        /* 10: the weather zones (game/world/zones.h), content like the
	   templates: one row per zone number painted on the map. fog = how
	   thick the fog normally lies, in percent. */
        "CREATE TABLE zones ("
        "  id   INTEGER PRIMARY KEY CHECK (id>0 AND id<65536),"
        "  name TEXT NOT NULL,"
        "  fog  INTEGER NOT NULL CHECK (fog>=0 AND fog<=100)"
        ") STRICT;",

        /* 11: a zone has a list of effects, not one fog column: one row per
	   effect (kind = its name in game/world/zones.h, strength in
	   percent), a zone's fog becomes its "fog" effect. */
        "CREATE TABLE zone_effects ("
        "  zone     INTEGER NOT NULL REFERENCES zones(id) ON DELETE CASCADE,"
        "  kind     TEXT NOT NULL,"
        "  strength INTEGER NOT NULL CHECK (strength>=0 AND strength<=100),"
        "  PRIMARY KEY (zone, kind)"
        ") STRICT;"
        "INSERT INTO zone_effects (zone, kind, strength) SELECT id, 'fog', fog FROM zones WHERE fog>0;"
        "ALTER TABLE zones DROP COLUMN fog;",

        /* 12: the state of each zone's ground (game/world/zones.h ZoneGround:
	   the puddles and the snow cover), kept between runs. kind = the
	   effect number it is told as (Common/zone_effects.h ZE_WET,
	   ZE_SNOWCOVER), milli = thousandths of a percent. Not content:
	   load-content leaves it alone. */
        "CREATE TABLE zone_ground ("
        "  zone INTEGER NOT NULL,"
        "  kind INTEGER NOT NULL,"
        "  milli INTEGER NOT NULL CHECK (milli>0 AND milli<=100000),"
        "  PRIMARY KEY (zone, kind)"
        ") STRICT;",

        /* 13: the weather a zone may have in each season (content, with the
	   zone): season 0..3 = spring..winter (game/world/calendar.h), one row
	   per weather (entry counts up from 0) and one per effect of it, kind
	   = its name (game/world/zones.h), lo..hi the percent it gets. */
        "CREATE TABLE zone_climate ("
        "  zone     INTEGER NOT NULL REFERENCES zones(id) ON DELETE CASCADE,"
        "  season   INTEGER NOT NULL CHECK (season>=0 AND season<4),"
        "  entry    INTEGER NOT NULL CHECK (entry>=0),"
        "  weight   INTEGER NOT NULL CHECK (weight>=1),"
        "  hours_lo INTEGER NOT NULL CHECK (hours_lo>=1),"
        "  hours_hi INTEGER NOT NULL CHECK (hours_hi>=hours_lo),"
        "  PRIMARY KEY (zone, season, entry)"
        ") STRICT;"
        "CREATE TABLE zone_climate_effects ("
        "  zone     INTEGER NOT NULL,"
        "  season   INTEGER NOT NULL,"
        "  entry    INTEGER NOT NULL,"
        "  kind     TEXT NOT NULL,"
        "  lo       INTEGER NOT NULL CHECK (lo>=0 AND lo<=100),"
        "  hi       INTEGER NOT NULL CHECK (hi>=lo AND hi<=100),"
        "  PRIMARY KEY (zone, season, entry, kind),"
        "  FOREIGN KEY (zone, season, entry) REFERENCES zone_climate(zone, season, entry) ON DELETE CASCADE"
        ") STRICT;",

        /* 14: the weather that lies over the zones now (game/world/weather.h),
	   kept between runs: per zone and effect kind where it is (milli,
	   thousandths of a percent) and where it is heading (target, percent);
	   remaining = the seconds this weather has left. A zone with weather
	   but no effect (clear) has one row with kind 0. Not content. */
        "CREATE TABLE zone_weather ("
        "  zone      INTEGER NOT NULL,"
        "  kind      INTEGER NOT NULL,"
        "  milli     INTEGER NOT NULL CHECK (milli>=0 AND milli<=100000),"
        "  target    INTEGER NOT NULL CHECK (target>=0 AND target<=100),"
        "  remaining INTEGER NOT NULL CHECK (remaining>=0),"
        "  PRIMARY KEY (zone, kind)"
        ") STRICT;",

        /* 15: the map's named areas (game/world/area.h), content like the zones: one row per area, seq = the order
	   they are told in; how = 0 in, 1 in the, 2 on, 3 at */
        "CREATE TABLE areas ("
        "  seq  INTEGER PRIMARY KEY,"
        "  x1   INTEGER NOT NULL CHECK (x1>=0),"
        "  y1   INTEGER NOT NULL CHECK (y1>=0),"
        "  x2   INTEGER NOT NULL CHECK (x2>=x1),"
        "  y2   INTEGER NOT NULL CHECK (y2>=y1),"
        "  name TEXT NOT NULL CHECK (length(name)>0),"
        "  how  INTEGER NOT NULL CHECK (how>=0 AND how<=3)"
        ") STRICT;",

        /* 16: how opaque a character or an item is drawn (alpha 1..255, 0 = not set = opaque): a template's value is
	   the default of every one made from it */
        "ALTER TABLE characters ADD COLUMN alpha INTEGER NOT NULL DEFAULT 0;"
        "ALTER TABLE items ADD COLUMN alpha INTEGER NOT NULL DEFAULT 0;"
        "ALTER TABLE char_templates ADD COLUMN alpha INTEGER NOT NULL DEFAULT 0;"
        "ALTER TABLE item_templates ADD COLUMN alpha INTEGER NOT NULL DEFAULT 0;",

        /* 17: a colour (0xRRGGBB, 0 = none) a character's or an item's sprite is multiplied by */
        "ALTER TABLE characters ADD COLUMN tint INTEGER NOT NULL DEFAULT 0;"
        "ALTER TABLE items ADD COLUMN tint INTEGER NOT NULL DEFAULT 0;"
        "ALTER TABLE char_templates ADD COLUMN tint INTEGER NOT NULL DEFAULT 0;"
        "ALTER TABLE item_templates ADD COLUMN tint INTEGER NOT NULL DEFAULT 0;",

        /* 18: a text is its characters up to the end and nothing after it: the leftover bytes some old records kept
	   behind a name, a reference, a description or a password are not stored any more */
        "ALTER TABLE characters DROP COLUMN name_tail;"
        "ALTER TABLE characters DROP COLUMN reference_tail;"
        "ALTER TABLE characters DROP COLUMN description_tail;"
        "ALTER TABLE characters DROP COLUMN passwd_tail;"
        "ALTER TABLE char_templates DROP COLUMN name_tail;"
        "ALTER TABLE char_templates DROP COLUMN reference_tail;"
        "ALTER TABLE char_templates DROP COLUMN description_tail;"
        "ALTER TABLE char_templates DROP COLUMN passwd_tail;"
        "ALTER TABLE items DROP COLUMN name_tail;"
        "ALTER TABLE items DROP COLUMN reference_tail;"
        "ALTER TABLE items DROP COLUMN description_tail;"
        "ALTER TABLE item_templates DROP COLUMN name_tail;"
        "ALTER TABLE item_templates DROP COLUMN reference_tail;"
        "ALTER TABLE item_templates DROP COLUMN description_tail;",

        /* 19: the fields kept "for future expansion" and never used: the character's unused byte, future1, future2 and
	   future3, the item's future and future3 */
        "ALTER TABLE characters DROP COLUMN unused;"
        "ALTER TABLE characters DROP COLUMN future1;"
        "ALTER TABLE characters DROP COLUMN future2;"
        "ALTER TABLE characters DROP COLUMN future3;"
        "ALTER TABLE char_templates DROP COLUMN unused;"
        "ALTER TABLE char_templates DROP COLUMN future1;"
        "ALTER TABLE char_templates DROP COLUMN future2;"
        "ALTER TABLE char_templates DROP COLUMN future3;"
        "ALTER TABLE items DROP COLUMN future;"
        "ALTER TABLE items DROP COLUMN future3;"
        "ALTER TABLE item_templates DROP COLUMN future;"
        "ALTER TABLE item_templates DROP COLUMN future3;",

        /* 20: the game's counters nothing read (what was created, what died, how often the item and map checks ran, the
	   hours' online and uptime tallies, the bodies counted last tick) and the traffic quota's start, which was never
	   set */
        "ALTER TABLE globals DROP COLUMN players_created;"
        "ALTER TABLE globals DROP COLUMN npcs_created;"
        "ALTER TABLE globals DROP COLUMN players_died;"
        "ALTER TABLE globals DROP COLUMN npcs_died;"
        "ALTER TABLE globals DROP COLUMN expire_cnt;"
        "ALTER TABLE globals DROP COLUMN expire_run;"
        "ALTER TABLE globals DROP COLUMN gc_cnt;"
        "ALTER TABLE globals DROP COLUMN gc_run;"
        "ALTER TABLE globals DROP COLUMN lost_cnt;"
        "ALTER TABLE globals DROP COLUMN lost_run;"
        "ALTER TABLE globals DROP COLUMN body;"
        "ALTER TABLE globals DROP COLUMN transfer_reset_time;"
        "ALTER TABLE globals DROP COLUMN online_per_hour;"
        "ALTER TABLE globals DROP COLUMN uptime_per_hour;"
        "ALTER TABLE globals DROP COLUMN max_online_per_hour;",

        /* 21: a stat has five parts, not six: the unused fifth (the "dynamic" one, always 0) is taken out of the
	   attributes, skills, hitpoints, endurance and mana of the characters and the character templates (the total
	   was the sixth, it is the fifth now) */
        "UPDATE characters SET attrib = (SELECT json_group_array(json_array(json_extract(v, '$[0]'), json_extract(v, "
        "'$[1]'), "
        "json_extract(v, '$[2]'), json_extract(v, '$[3]'), json_extract(v, '$[5]'))) "
        "FROM (SELECT value AS v FROM json_each(characters.attrib) ORDER BY key));"
        "UPDATE characters SET skill = (SELECT json_group_array(json_array(json_extract(v, '$[0]'), json_extract(v, "
        "'$[1]'), "
        "json_extract(v, '$[2]'), json_extract(v, '$[3]'), json_extract(v, '$[5]'))) "
        "FROM (SELECT value AS v FROM json_each(characters.skill) ORDER BY key));"
        "UPDATE characters SET hp = json_array(json_extract(hp, '$[0]'), json_extract(hp, '$[1]'), "
        "json_extract(hp, '$[2]'), json_extract(hp, '$[3]'), json_extract(hp, '$[5]'));"
        "UPDATE characters SET endurance = json_array(json_extract(endurance, '$[0]'), json_extract(endurance, "
        "'$[1]'), "
        "json_extract(endurance, '$[2]'), json_extract(endurance, '$[3]'), json_extract(endurance, '$[5]'));"
        "UPDATE characters SET mana = json_array(json_extract(mana, '$[0]'), json_extract(mana, '$[1]'), "
        "json_extract(mana, '$[2]'), json_extract(mana, '$[3]'), json_extract(mana, '$[5]'));"
        "UPDATE char_templates SET attrib = (SELECT json_group_array(json_array(json_extract(v, '$[0]'), "
        "json_extract(v, '$[1]'), "
        "json_extract(v, '$[2]'), json_extract(v, '$[3]'), json_extract(v, '$[5]'))) "
        "FROM (SELECT value AS v FROM json_each(char_templates.attrib) ORDER BY key));"
        "UPDATE char_templates SET skill = (SELECT json_group_array(json_array(json_extract(v, '$[0]'), "
        "json_extract(v, '$[1]'), "
        "json_extract(v, '$[2]'), json_extract(v, '$[3]'), json_extract(v, '$[5]'))) "
        "FROM (SELECT value AS v FROM json_each(char_templates.skill) ORDER BY key));"
        "UPDATE char_templates SET hp = json_array(json_extract(hp, '$[0]'), json_extract(hp, '$[1]'), "
        "json_extract(hp, '$[2]'), json_extract(hp, '$[3]'), json_extract(hp, '$[5]'));"
        "UPDATE char_templates SET endurance = json_array(json_extract(endurance, '$[0]'), json_extract(endurance, "
        "'$[1]'), "
        "json_extract(endurance, '$[2]'), json_extract(endurance, '$[3]'), json_extract(endurance, '$[5]'));"
        "UPDATE char_templates SET mana = json_array(json_extract(mana, '$[0]'), json_extract(mana, '$[1]'), "
        "json_extract(mana, '$[2]'), json_extract(mana, '$[3]'), json_extract(mana, '$[5]'));",

        /* 22: a character's data[] and text slots are fields of their own (core/char_layout.h): the columns are
	   added and filled by split_character_slots (storage/db/slot_split.cpp) right after this statement, since
	   what a slot means depends on the kind of character; `data` and `text_slots` are dropped there */
        "UPDATE meta SET value = value WHERE 0;",

        /* 23: a zone's weather may reach indoor tiles (game/world/zones.h Zone::indoors) */
        "ALTER TABLE zones ADD COLUMN indoors INTEGER NOT NULL DEFAULT 0;",

        /* 24: the web admin app is gone (players are changed with merc-server player-set, templates in Studio), and with
           it its accounts and its audit log */
        "DROP TABLE IF EXISTS admin_users; DROP TABLE IF EXISTS audit_log;",

        /* 25: a tile may have a decoration (its sprite, and how far it is moved from its place) and moves what item lies on
           it (up, on a table) */
        "ALTER TABLE map_chunks ADD COLUMN decor BLOB;"
        "ALTER TABLE map_chunks ADD COLUMN decor_x BLOB;"
        "ALTER TABLE map_chunks ADD COLUMN decor_y BLOB;"
        "ALTER TABLE map_chunks ADD COLUMN item_x BLOB;"
        "ALTER TABLE map_chunks ADD COLUMN item_y BLOB;"
        "UPDATE map_chunks SET decor = zeroblob(2048), decor_x = zeroblob(1024), decor_y = zeroblob(1024), "
        "item_x = zeroblob(1024), item_y = zeroblob(1024);",

        /* 26: which values a placed item has of its own; the others are its template's (Common/placed_item.h).
           load-content fills it in */
        "ALTER TABLE items ADD COLUMN own INTEGER NOT NULL DEFAULT 0;"
        "ALTER TABLE item_templates ADD COLUMN own INTEGER NOT NULL DEFAULT 0;",

        /* 27: the same for a placed NPC's template (Common/placed_npc.h) */
        "ALTER TABLE characters ADD COLUMN own INTEGER NOT NULL DEFAULT 0;"
        "ALTER TABLE char_templates ADD COLUMN own INTEGER NOT NULL DEFAULT 0;",

        /* 28: the quests (content: each with its file's text, Common/quest_text.h) and what each player has to do with
           them: under way with a count for each objective ("3 0 12"), how often it was done and when last */
        "CREATE TABLE quests ("
        "  id   INTEGER PRIMARY KEY CHECK (id>0),"
        "  toml TEXT NOT NULL"
        ") STRICT;"
        "CREATE TABLE player_quests ("
        "  player     INTEGER NOT NULL CHECK (player>0),"
        "  quest      INTEGER NOT NULL CHECK (quest>0),"
        "  underway   INTEGER NOT NULL CHECK (underway IN (0, 1)),"
        "  times_done INTEGER NOT NULL CHECK (times_done>=0),"
        "  last_done  INTEGER NOT NULL,"
        "  counts     TEXT NOT NULL,"
        "  PRIMARY KEY (player, quest)"
        ") STRICT;",

        /* 29: what an NPC teaches is part of a quest, not of the NPC: its columns for that go. Done in code right after
           this statement (drop_teaching_columns, storage/db/slot_split.cpp): not every world has them */
        "UPDATE meta SET value = value WHERE 0;",

        /* 30: a password is kept as its hash only (game/session/passwords.h). The ones there were go: whoever had one
           (flag 42) has none until they set it again */
        "ALTER TABLE characters DROP COLUMN passwd;"
        "ALTER TABLE char_templates DROP COLUMN passwd;"
        "ALTER TABLE characters ADD COLUMN passwd_hash TEXT NOT NULL DEFAULT '';"
        "ALTER TABLE char_templates ADD COLUMN passwd_hash TEXT NOT NULL DEFAULT '';"
        "UPDATE characters SET flags = flags & ~(1 << 42);",

        /* 31: fields that were written and never read: whether a player fights in the arena, what the shops bought and
           sold of each item. Done in code right after this statement (drop_unread_columns, storage/db/slot_split.cpp) */
        "UPDATE meta SET value = value WHERE 0;",

        /* 32: what the NPCs know (content: each file of content/knowledge/ with its text, Common/knowledge_text.h) */
        "CREATE TABLE knowledge ("
        "  name TEXT PRIMARY KEY CHECK (length(name)>0),"
        "  toml TEXT NOT NULL"
        ") STRICT;",

        /* 33: shopkeepers and quest givers have a flag (48, innocent); it was an alignment of 10000 */
        "UPDATE characters SET flags = flags | (1 << 48) WHERE alignment = 10000;"
        "UPDATE char_templates SET flags = flags | (1 << 48) WHERE alignment = 10000;",

        /* 34: how many minutes an NPC stays away after its death. Done in code right after this statement
           (add_respawn_columns, storage/db/slot_split.cpp) */
        "UPDATE meta SET value = value WHERE 0;",

        /* 35: the small tables (content: each file of content/tables/ with its text, Common/game_tables.h) */
        "CREATE TABLE game_tables ("
        "  name TEXT PRIMARY KEY CHECK (length(name)>0),"
        "  toml TEXT NOT NULL"
        ") STRICT;",

        /* 36: the colour of an item's light (0xRRGGBB, 0 = as a flame) */
        "ALTER TABLE items ADD COLUMN light_colour INTEGER NOT NULL DEFAULT 0;"
        "ALTER TABLE item_templates ADD COLUMN light_colour INTEGER NOT NULL DEFAULT 0;",

        /* 37: what the sprites are called whose numbers the records and the map have (game/world/sprite_table.h).
           load-content fills it in */
        "CREATE TABLE sprites ("
        "  id   INTEGER PRIMARY KEY CHECK (id BETWEEN 1 AND 65535),"
        "  name TEXT NOT NULL UNIQUE CHECK (length(name)>0)"
        ") STRICT;",

        /* 38: whether a character walks. Until now goto_x 0 said that it does not, and goto_y kept its last value */
        "ALTER TABLE characters ADD COLUMN walking INTEGER NOT NULL DEFAULT 0;"
        "ALTER TABLE char_templates ADD COLUMN walking INTEGER NOT NULL DEFAULT 0;"
        "UPDATE characters SET walking = 1 WHERE goto_x <> 0;"
        "UPDATE characters SET goto_y = 0 WHERE goto_x = 0;"
        "UPDATE char_templates SET walking = 1 WHERE goto_x <> 0;"
        "UPDATE char_templates SET goto_y = 0 WHERE goto_x = 0;",
};

int db_schema_version(void)
{
    return (int)(sizeof(migrations) / sizeof(migrations[0]));
}

static bool split_slots_of_both_tables(Db &db)
{
    return split_character_slots(db, "char_templates") && split_character_slots(db, "characters");
}

bool db_migrate(Db &db, std::string &msg)
{
    const int have = db.user_version(), want = db_schema_version();
    const std::string from = std::to_string(have), to = std::to_string(want);

    if (have < 0) {
        msg = "cannot read the schema version: " + db.error();
        return false;
    }
    if (have > want) {
        msg = db.path() + " is at schema version " + from + "; this merc-server knows only up to " + to;
        return false;
    }
    for (int v = have; v < want; v++) {
        Transaction tx(db);

        if (!tx.ok() || !db.exec(migrations[v]) || (v == 21 && !split_slots_of_both_tables(db)) ||
            (v == 28 && !drop_teaching_columns(db)) || (v == 30 && !drop_unread_columns(db)) ||
            (v == 33 && !add_respawn_columns(db)) || !db.set_user_version(v + 1) || !tx.commit()) {
            msg = "migration " + std::to_string(v + 1) + " failed: " + db.error();
            return false;
        }
        xlog("Database %s: migrated to schema version %d", db.path().c_str(), v + 1);
    }
    if (have == want) {
        msg = db.path() + " is at schema version " + to + " (up to date)";
    } else {
        msg = db.path() + " migrated from schema version " + from + " to " + to;
    }
    return true;
}

const char *db_file(void)
{
    return app().config.get("db_file", "world.db");
}

int db_world_dirty(void)
{
    Db db;

    if (!db.open(db_file(), false)) {
        return -1;
    }
    Stmt st(db, "SELECT \"flags\" FROM globals WHERE id=1");

    if (!st.step()) {
        return -1;
    }
    return (st.int64(0) & GF_DIRTY) ? 1 : 0;
}
