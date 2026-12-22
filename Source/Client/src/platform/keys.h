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
 * Key codes used by the game logic: Windows virtual-key codes (see
 * platform.h). Defined here so portable code doesn't need <windows.h>;
 * the values are the Win32 ones.
 */
#ifndef OPENMERC_KEYS_H
#define OPENMERC_KEYS_H

#ifndef VK_SHIFT
#define VK_SHIFT   0x10
#define VK_CONTROL 0x11
#define VK_MENU    0x12 /* Alt */

#define VK_BACK   0x08
#define VK_TAB    0x09
#define VK_RETURN 0x0D
#define VK_ESCAPE 0x1B
#define VK_PRIOR  0x21 /* Page Up */
#define VK_NEXT   0x22 /* Page Down */
#define VK_END    0x23
#define VK_HOME   0x24
#define VK_LEFT   0x25
#define VK_UP     0x26
#define VK_RIGHT  0x27
#define VK_DOWN   0x28
#define VK_DELETE 0x2E
#define VK_F1     0x70 /* F2..F12 follow */
#endif

#endif
