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
 * The numbers of a character's worn places, directions and actions, as they
 * are stored and sent. Shared by the server, the client and Studio.
 */
#ifndef OPENMERC_COMMON_CHARACTER_CODES_H
#define OPENMERC_COMMON_CHARACTER_CODES_H

/* the worn places, worn[WN_*] */
inline constexpr int WN_HEAD = 0;
inline constexpr int WN_NECK = 1;
inline constexpr int WN_BODY = 2;
inline constexpr int WN_ARMS = 3;
inline constexpr int WN_BELT = 4;
inline constexpr int WN_LEGS = 5;
inline constexpr int WN_FEET = 6;
inline constexpr int WN_LHAND = 7; /* shield */
inline constexpr int WN_RHAND = 8; /* weapon */
inline constexpr int WN_CLOAK = 9;
inline constexpr int WN_LRING = 10;
inline constexpr int WN_RRING = 11;

/* where an item may be worn (placement) */
inline constexpr int PL_HEAD = 1;
inline constexpr int PL_NECK = 2;
inline constexpr int PL_BODY = 4;
inline constexpr int PL_ARMS = 8;
inline constexpr int PL_BELT = 32;
inline constexpr int PL_LEGS = 64;
inline constexpr int PL_FEET = 128;
inline constexpr int PL_WEAPON = 256;
inline constexpr int PL_SHIELD = 512; /* not usable with two-handed weapons */
inline constexpr int PL_CLOAK = 1024;
inline constexpr int PL_TWOHAND = 2048;
inline constexpr int PL_RING = 4096;

/* directions */
inline constexpr int DX_RIGHT = 1;
inline constexpr int DX_LEFT = 2;
inline constexpr int DX_UP = 3;
inline constexpr int DX_DOWN = 4;
inline constexpr int DX_LEFTUP = 5;
inline constexpr int DX_LEFTDOWN = 6;
inline constexpr int DX_RIGHTUP = 7;
inline constexpr int DX_RIGHTDOWN = 8;

/* the actions a character may be on its way to (misc_action) */
inline constexpr int DR_IDLE = 0;
inline constexpr int DR_DROP = 1;
inline constexpr int DR_PICKUP = 2;
inline constexpr int DR_GIVE = 3;
inline constexpr int DR_USE = 4;
inline constexpr int DR_BOW = 5;
inline constexpr int DR_WAVE = 6;
inline constexpr int DR_TURN = 7;
inline constexpr int DR_SINGLEBUILD = 8;
inline constexpr int DR_AREABUILD1 = 9;
inline constexpr int DR_AREABUILD2 = 10;

#endif
