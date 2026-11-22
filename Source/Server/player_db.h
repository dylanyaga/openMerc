/*
 * Players in world.db (Phase 5, P5.2): struct character and the items a
 * player owns, to and from the `characters` and `items` tables (schema
 * version 2, db_schema.cpp).
 *
 * Every field of the record has a column (player_db.cpp's field tables):
 * numbers as INTEGER, arrays as JSON arrays of numbers, the four strings
 * (name, reference, description, passwd) as TEXT up to their NUL (the
 * bytes after it, leftovers of longer old strings, are not kept: a round
 * trip zeroes them), text[] raw as a BLOB (some drivers keep numbers in
 * it). The item arrays (item[], worn[], spell[], depot[] and an item in
 * the hand) become rows in `items` with their place and position;
 * item.carried is not stored (it is the owner). Money in the hand stays
 * in characters.citem.
 *
 * A character row is keyed by its slot (the character number); items
 * remember the item number they had (slot) and get it back on load when
 * it is free.
 *
 * All functions log their errors. The callers handle transactions.
 */
#ifndef OPENMERC_PLAYER_DB_H
#define OPENMERC_PLAYER_DB_H

#include <string>

class Db;

/* is world.chars[cn] a player character the database keeps? (used, a
   player, not a body) */
bool player_db_wanted(int cn);

/* writes world.chars[cn] and its items (replacing what the database had
   for that slot) */
bool player_db_save(Db &db, int cn);

/* puts the player stored for slot <cn> into world.chars[cn], freeing the
   items the slot held and allocating its own; false if there is none
   (or on error) */
bool player_db_load(Db &db, int cn);

/* merc-server import-dat: every player of the world into the database,
   replacing all players there (one transaction) */
bool player_db_import(Db &db, std::string &msg);

/* merc-server export-dat: every player in the database into the world
   (one slot after the other; the world is the mapped .dat files) */
bool player_db_export(Db &db, std::string &msg);

#endif
