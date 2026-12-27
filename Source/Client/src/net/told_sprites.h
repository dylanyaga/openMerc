/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What the server means by its numbers of sprites: it says the name of each before it uses it (SpriteNames in
   Common/proto/merc.proto). Here they become this client's own numbers (app().sprites), before anything else sees a
   message (sv_cmd). */
#ifndef OPENMERC_TOLD_SPRITES_H
#define OPENMERC_TOLD_SPRITES_H

#include <cstdint>
#include <string>
#include <vector>

#include "Common/proto/gen/merc.pb.h"

class ToldSprites {
  public:
    void told(const merc_SpriteNames &names);
    /* this one of the server's is that one here */
    void means(uint32_t theirs, int ours);

    /* 0 for 0, no sprite. One that this client has no picture of gets a number that has none (GpuTextures draws a frame
       with a question mark for it), and so does somebody (is_somebody: a character is wanted) who is no character here:
       his other pictures would be anything's. */
    int ours(uint32_t theirs, bool is_somebody);

  private:
    std::vector<int> ours_; /* by the server's number, 0: it has not said */
    bool complained_ = false;

    /* the player is told once: that something is not seen, and what it is */
    int unknown(const std::string &what);
};

#endif
