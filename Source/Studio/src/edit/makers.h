/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What a workflow makes at one click although it is several things: a pole or a shrine with a template and a bit of its
   own (the shrine with its room), a pair of portals. Each is one undo step; refused, nothing is changed and `err` says
   why. */
#ifndef STUDIO_MAKERS_H
#define STUDIO_MAKERS_H

#include <string>
#include "edit/editor.h"
#include "world/shrines.h"

/* a portal from item template `ta` on (ax, ay), leading to (bx, by); with tb >= 0 also a portal from template tb on
   (bx, by), the two leading to a free tile next to each other. `own_a`, `own_b`: a record whose name, texts and slots
   the end has of its own (empty: as its kind). The first one's index, or -1. */
int add_portal(Editor &ed, int ta, int ax, int ay, int tb, int bx, int by, std::string &err,
               const TomlTable &own_a = {}, const TomlTable &own_b = {});

/* a new experience pole on tile (x, y): with the next free bit, the legacy name and `exp` as the average experience of its
   own. Its index, or -1. */
int add_pole(Editor &ed, int x, int y, int64_t exp, std::string &err);

/* what a pole looks like; 0: the content has none */
int pole_sprite(const MapData &map);

/* what a shrine, its room and the things in it look like: the kinds the content has, and the room's two sprites */
ShrineLook shrine_look(const MapData &map, const NumberedSprites &sprites);

/* a new shrine of Kwai with its room: the room's tiles (background, foreground, flags) on the ground round (x, y), the
   shrine on (x, y) with the next free bit and `name` of its own, the door and the two candles.
   Refused when an item or a character stands in the room, it leaves the map, or the sprites it is built of are missing.
   The shrine's index, or -1. */
int add_shrine(Editor &ed, Facing facing, int x, int y, const std::string &name, std::string &err);

/* builds the standard room (see add_shrine) round the shrine `item`, which stays where it is with its bit: the Seyan'Du
   doors and black candles standing in the room's footprint are replaced by the standard door and two candles. Refused
   when anything else (an item, a character) stands in the footprint or it leaves the map. */
bool rebuild_shrine_room(Editor &ed, int item, Facing facing, std::string &err);

/* gives the pole or shrine `item` the next free bit, for a bit another one shares */
bool give_free_bit(Editor &ed, int item, std::string &err);

#endif
