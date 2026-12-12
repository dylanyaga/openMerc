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
 * The first bytes of the old 16-byte packets: CL_* from the client to the
 * server, SV_* from the server to the client. Neither program sends or reads
 * them any more (every message is framed, see protocol_codes.h). What is left
 * of them: the server counts its commands by these numbers, the view sync
 * names the changes it finds with them before it turns them into messages,
 * and the tests build old-form packets and turn them into messages.
 *
 * Unscoped enums with a one-byte base: the names convert to int where
 * code switches on a byte, stores one in a buffer or adds to one
 * (SV_SETMAP | flags, SV_LOG + font).
 */
#ifndef OPENMERC_COMMON_LEGACY_CODES_H
#define OPENMERC_COMMON_LEGACY_CODES_H

#include <cstdint>

// client message types
enum ClientCode : uint8_t {
    CL_EMPTY = 0,
    CL_NEWLOGIN = 1,
    CL_LOGIN = 2,
    CL_CHALLENGE = 3,
    CL_PERF_REPORT = 4,
    CL_CMD_MOVE = 5,
    CL_CMD_PICKUP = 6,
    CL_CMD_ATTACK = 7,
    CL_CMD_MODE = 8,
    CL_CMD_INV = 9,
    CL_CMD_STAT = 10,
    CL_CMD_DROP = 11,
    CL_CMD_GIVE = 12,
    CL_CMD_LOOK = 13,
    CL_CMD_INPUT1 = 14,
    CL_CMD_INPUT2 = 15,
    CL_CMD_INV_LOOK = 16,
    CL_CMD_LOOK_ITEM = 17,
    CL_CMD_USE = 18,
    CL_CMD_SETUSER = 19,
    CL_CMD_TURN = 20,
    CL_CMD_AUTOLOOK = 21,
    CL_CMD_INPUT3 = 22,
    CL_CMD_INPUT4 = 23,
    CL_CMD_RESET = 24,
    CL_CMD_SHOP = 25,
    CL_CMD_SKILL = 26,
    CL_CMD_INPUT5 = 27,
    CL_CMD_INPUT6 = 28,
    CL_CMD_INPUT7 = 29,
    CL_CMD_INPUT8 = 30,
    CL_CMD_EXIT = 31,
    CL_CMD_UNIQUE = 32,
    CL_PASSWD = 33,

    CL_CMD_CTICK = 255,
};

// server message types
enum ServerCode : uint8_t {
    SV_EMPTY = 0,
    SV_CHALLENGE = 1,
    SV_NEWPLAYER = 2,
    SV_SETCHAR_NAME1 = 3,
    SV_SETCHAR_NAME2 = 4,
    SV_SETCHAR_NAME3 = 5,
    SV_SETCHAR_MODE = 6,

    SV_SETCHAR_ATTRIB = 7,
    SV_SETCHAR_SKILL = 8,

    SV_SETCHAR_HP = 12,
    SV_SETCHAR_ENDUR = 13,
    SV_SETCHAR_MANA = 14,

    SV_SETCHAR_AHP = 20,
    SV_SETCHAR_PTS = 21,
    SV_SETCHAR_GOLD = 22,
    SV_SETCHAR_ITEM = 23,
    SV_SETCHAR_WORN = 24,
    SV_SETCHAR_OBJ = 25,

    SV_TICK = 27,

    SV_LOOK1 = 29,
    SV_SCROLL_RIGHT = 30,
    SV_SCROLL_LEFT = 31,
    SV_SCROLL_UP = 32,
    SV_SCROLL_DOWN = 33,
    SV_LOGIN_OK = 34,
    SV_SCROLL_RIGHTUP = 35,
    SV_SCROLL_RIGHTDOWN = 36,
    SV_SCROLL_LEFTUP = 37,
    SV_SCROLL_LEFTDOWN = 38,
    SV_LOOK2 = 39,
    SV_LOOK3 = 40,
    SV_LOOK4 = 41,
    SV_SETTARGET = 42,
    SV_SETMAP2 = 43,
    SV_SETORIGIN = 44,
    SV_SETMAP3 = 45,
    SV_SETCHAR_SPELL = 46,
    SV_PLAYSOUND = 47,
    SV_EXIT = 48,
    SV_MSG = 49,
    SV_LOOK5 = 50,
    SV_LOOK6 = 51,

    SV_LOG = 52, // SV_LOG + font: SV_LOG0..SV_LOG3
    SV_LOG0 = 52,
    SV_LOG1 = 53,
    SV_LOG2 = 54,
    SV_LOG3 = 55,

    SV_LOAD = 56,
    SV_CAP = 57,

    SV_MOD1 = 58,
    SV_MOD2 = 59,
    SV_MOD3 = 60,
    SV_MOD4 = 61,
    SV_MOD5 = 62,
    SV_MOD6 = 63,
    SV_MOD7 = 64,
    SV_MOD8 = 65,
    SV_SETMAP4 = 66,
    SV_SETMAP5 = 67,
    SV_SETMAP6 = 68,
    SV_SETCHAR_AEND = 69,
    SV_SETCHAR_AMANA = 70,
    SV_SETCHAR_DIR = 71,
    SV_UNIQUE = 72,
    SV_IGNORE = 73,

    SV_SETMAP = 128, // 128-255 are used: the low bits carry flags
};

#endif
