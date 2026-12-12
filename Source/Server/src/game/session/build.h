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
 * Build mode: a god in build mode (#build, god_build.cpp) changes the map by
 * dropping and picking up (tick.cpp: plr_cmd_drop / plr_cmd_pickup). What the
 * god holds says what happens:
 *  - a map flag (0x40000000 + flags): the tile's flags are toggled;
 *  - a ground sprite (0x20000000 + sprite): the tile's ground, some grounds
 *    picked at random from their variants;
 *  - an item template: an item that does something (take, look, use) becomes
 *    an item on the tile, anything else only the tile's foreground sprite
 *    (and its move/sight blocks).
 * A new pentagram gets the next respawn point number and the level set by
 * the god command #diffi (21 until then; not saved).
 *
 * One Builder belongs to the Game (game().builder).
 */
#ifndef OPENMERC_BUILD_H
#define OPENMERC_BUILD_H

class Builder {
  public:
    /* the level for new pentagrams (#diffi) */
    void set_level(int level)
    {
        level_ = level;
    }
    int level(void) const
    {
        return level_;
    }

    /* drop what a god holds (`in`, see above) on x,y */
    void drop(int x, int y, int in);
    /* clear x,y's foreground and blocks, and remove its item */
    void remove(int x, int y);

  private:
    /* template nr on x,y; the new item, or 0 (none made, or the tile is
       taken) */
    int place(int nr, int x, int y);

    int level_ = 21;
};

#endif
