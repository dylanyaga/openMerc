/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The structs of a character's own fields, generated from the lists in Common/char_layout.h (what each holds and
   where it came from is there). struct character holds one of each kind: c->any, c->connection, c->corpse, c->npc,
   c->npc_state. */
#ifndef OPENMERC_CORE_CHAR_LAYOUT_H
#define OPENMERC_CORE_CHAR_LAYOUT_H

#include <cstring>
#include <string>

#include "Common/char_layout.h"

namespace char_layout {

#define CHAR_LAYOUT_INT(name, slot)                 int name = 0;
#define CHAR_LAYOUT_ARRAY(name, first, count)       int name[count] = {};
#define CHAR_LAYOUT_TEXT(name, bytes, slot)         char name[bytes] = {};
#define CHAR_LAYOUT_INTS_IN_TEXT(name, count, slot) int name[count] = {};
#define CHAR_LAYOUT_LIST(list)                      list(CHAR_LAYOUT_INT, CHAR_LAYOUT_ARRAY, CHAR_LAYOUT_TEXT, CHAR_LAYOUT_INTS_IN_TEXT)

struct Any {
    CHAR_LAYOUT_LIST(CHAR_ANY_FIELDS)
};

struct Player {
    CHAR_LAYOUT_LIST(CHAR_PLAYER_FIELDS)
};

struct Corpse {
    CHAR_LAYOUT_LIST(CHAR_CORPSE_FIELDS)
};

struct Stunrun {
    CHAR_LAYOUT_LIST(CHAR_STUNRUN_FIELDS)
};

struct Malte {
    CHAR_LAYOUT_LIST(CHAR_MALTE_FIELDS)
};

struct CityAttack {
    CHAR_LAYOUT_LIST(CHAR_CITYATTACK_FIELDS)
};

struct NpcState {
    CHAR_LAYOUT_LIST(CHAR_NPC_STATE_FIELDS)
    Stunrun stunrun;
    Malte malte;
    CityAttack cityattack;
};

struct Npc {
    CHAR_LAYOUT_LIST(CHAR_NPC_FIELDS)
};

#undef CHAR_LAYOUT_LIST
#undef CHAR_LAYOUT_INTS_IN_TEXT
#undef CHAR_LAYOUT_TEXT
#undef CHAR_LAYOUT_ARRAY
#undef CHAR_LAYOUT_INT

/* The texts of one kind of field set copied from another (what a character made from a template keeps when the
   numbers are cleared). */
inline void copy_texts(Player &to, const Player &from)
{
#define CHAR_LAYOUT_NO(...)
#define CHAR_LAYOUT_COPY(name, bytes, slot) memcpy(to.name, from.name, bytes);
    CHAR_PLAYER_FIELDS(CHAR_LAYOUT_NO, CHAR_LAYOUT_NO, CHAR_LAYOUT_COPY, CHAR_LAYOUT_NO)
#undef CHAR_LAYOUT_COPY
#undef CHAR_LAYOUT_NO
}

inline void copy_texts(Npc &to, const Npc &from)
{
#define CHAR_LAYOUT_NO(...)
#define CHAR_LAYOUT_COPY(name, bytes, slot) memcpy(to.name, from.name, bytes);
    CHAR_NPC_FIELDS(CHAR_LAYOUT_NO, CHAR_LAYOUT_NO, CHAR_LAYOUT_COPY, CHAR_LAYOUT_NO)
#undef CHAR_LAYOUT_COPY
#undef CHAR_LAYOUT_NO
}

/* the numbers of `from` into `to`, the texts of `to` stay (#mirror and the like) */
inline void assign_numbers(Player &to, const Player &from)
{
    const Player texts = to;

    to = from;
    copy_texts(to, texts);
}

inline void assign_numbers(Npc &to, const Npc &from)
{
    const Npc texts = to;

    to = from;
    copy_texts(to, texts);
}

inline void assign_numbers(NpcState &to, const NpcState &from)
{
    const NpcState keep = to;

    to = from;
    memcpy(to.graves_seen, keep.graves_seen, sizeof(to.graves_seen));
}

/* where a field was: the table the migration and the content converter read. `kind`: 'i' ints from data[first..],
   's' a text of text[first], 't' ints in the bytes of text[first] */
struct OldSlot {
    Owner owner;
    const char *field;
    char kind;
    int first;
    int count;
};

constexpr OldSlot old_slots[] = {
#define X(name, slot)         {Owner::any, #name, 'i', slot, 1},
#define A(name, first, count) {Owner::any, #name, 'i', first, count},
#define S(name, bytes, slot)  {Owner::any, #name, 's', slot, bytes},
#define I(name, count, slot)  {Owner::any, #name, 't', slot, count},
        CHAR_ANY_FIELDS(X, A, S, I)
#undef X
#undef A
#undef S
#undef I
#define X(name, slot)         {Owner::player, #name, 'i', slot, 1},
#define A(name, first, count) {Owner::player, #name, 'i', first, count},
#define S(name, bytes, slot)  {Owner::player, #name, 's', slot, bytes},
#define I(name, count, slot)  {Owner::player, #name, 't', slot, count},
                CHAR_PLAYER_FIELDS(X, A, S, I)
#undef X
#undef A
#undef S
#undef I
#define X(name, slot)         {Owner::corpse, #name, 'i', slot, 1},
#define A(name, first, count) {Owner::corpse, #name, 'i', first, count},
#define S(name, bytes, slot)  {Owner::corpse, #name, 's', slot, bytes},
#define I(name, count, slot)  {Owner::corpse, #name, 't', slot, count},
                        CHAR_CORPSE_FIELDS(X, A, S, I)
#undef X
#undef A
#undef S
#undef I
#define X(name, slot)         {Owner::npc, #name, 'i', slot, 1},
#define A(name, first, count) {Owner::npc, #name, 'i', first, count},
#define S(name, bytes, slot)  {Owner::npc, #name, 's', slot, bytes},
#define I(name, count, slot)  {Owner::npc, #name, 't', slot, count},
                                CHAR_NPC_FIELDS(X, A, S, I)
#undef X
#undef A
#undef S
#undef I
#define X(name, slot)         {Owner::npc_state, #name, 'i', slot, 1},
#define A(name, first, count) {Owner::npc_state, #name, 'i', first, count},
#define S(name, bytes, slot)  {Owner::npc_state, #name, 's', slot, bytes},
#define I(name, count, slot)  {Owner::npc_state, #name, 't', slot, count},
                                        CHAR_NPC_STATE_FIELDS(X, A, S, I)
#undef X
#undef A
#undef S
#undef I
#define X(name, slot)         {Owner::stunrun, #name, 'i', slot, 1},
#define A(name, first, count) {Owner::stunrun, #name, 'i', first, count},
#define S(name, bytes, slot)  {Owner::stunrun, #name, 's', slot, bytes},
#define I(name, count, slot)  {Owner::stunrun, #name, 't', slot, count},
                                                CHAR_STUNRUN_FIELDS(X, A, S, I)
#undef X
#undef A
#undef S
#undef I
#define X(name, slot)         {Owner::malte, #name, 'i', slot, 1},
#define A(name, first, count) {Owner::malte, #name, 'i', first, count},
#define S(name, bytes, slot)  {Owner::malte, #name, 's', slot, bytes},
#define I(name, count, slot)  {Owner::malte, #name, 't', slot, count},
                                                        CHAR_MALTE_FIELDS(X, A, S, I)
#undef X
#undef A
#undef S
#undef I
#define X(name, slot)         {Owner::cityattack, #name, 'i', slot, 1},
#define A(name, first, count) {Owner::cityattack, #name, 'i', first, count},
#define S(name, bytes, slot)  {Owner::cityattack, #name, 's', slot, bytes},
#define I(name, count, slot)  {Owner::cityattack, #name, 't', slot, count},
                                                                CHAR_CITYATTACK_FIELDS(X, A, S, I)
#undef X
#undef A
#undef S
#undef I
};

/* the column a field has in the database and the content files: the owner's prefix and its name */
inline std::string layout_column_name(const OldSlot &o)
{
    static const char *const PREFIX[] = {"",       "player_",  "corpse_", "npc_",
                                         "state_", "stunrun_", "malte_",  "cityattack_"};

    return std::string(PREFIX[(int)o.owner]) + o.field;
}

} // namespace char_layout

#endif
