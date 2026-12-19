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
 * The windows' mouse (windows.cpp: moving, resizing, the padlock; no drawing) and their handles (windows_view.cpp:
 * the padlock and the grip). Layout and window units are in layout.h.
 */
#ifndef OPENMERC_WINDOWS_H
#define OPENMERC_WINDOWS_H

/* a click, a drag or a release that belongs to a window's title bar, padlock or grip; 1 = taken */
int windows_mouse(int x, int y, int state);

/* the padlock in the window's title bar, and the grip in its corner while it is unlocked */
void draw_window_handles(int id);

#endif
