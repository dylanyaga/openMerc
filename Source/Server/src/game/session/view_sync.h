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
 * What a client is shown: its view of the map and its character's values,
 * sent as changes. Each tick (Game::step -> tick()), every playing
 * connection gets update(): the tiles around its character into
 * Connection::smap (every field the client draws: light, flags, sprites,
 * who stands there, which item lies there), then send_changes(): what
 * differs from what the client was last sent (Connection::cpl for the
 * character's values, cmap for the tiles) as messages (found as old-form packet
 * records, turned into Tiles, Scroll, Origin, Stats, Slots, Hand and Status).
 *
 * Under heavy load (GF_SPEEDY and a load average above 8000, until it
 * drops below 6500) update() takes the speed-saving variant, which leaves
 * out a few rows and columns at the edges (view_sync.cpp: full_view and
 * speed_saving_view, ViewArea values with other margins); entering that
 * mode clears every connection's view (clear_all()) and announces it.
 *
 * One ViewSync belongs to the Game (game().view); its only state is that
 * mode. Needs net/connection.h (via core/server.h) before it in the files
 * that call it.
 */
#ifndef OPENMERC_VIEW_SYNC_H
#define OPENMERC_VIEW_SYNC_H

struct Connection;

class ViewSync {
  public:
    /* the tiles around c's character into c.smap (was plr_getmap) */
    void update(Connection &c);
    /* what changed since the last call, to the client (was plr_change) */
    void send_changes(Connection &c);
    /* forget what every client was shown: the next update draws all (was plr_clear_map) */
    void clear_all(void);
    /* in the speed-saving mode? */
    bool speed_saving(void) const
    {
        return speed_mode_ != 0;
    }

  private:
    /* 0 = complete views, 1 = the speed-saving variant (was plr_getmap's static) */
    int speed_mode_ = 0;
};

/* (from the old funcs.h) */
int ch_base_status(int n);

#endif
