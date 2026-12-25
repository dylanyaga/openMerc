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
 * The light over the view, for the renderer (Renderer::light): where the sun
 * stands, the lamps and fires, what stops light, and the light that comes from
 * everywhere. The last is the sky's, and what the server says there is beyond
 * the sources that are known here (a lamp round the corner): so no place is
 * darker than the server has it.
 */
#ifndef OPENMERC_CLIENT_LIGHT_SCENE_H
#define OPENMERC_CLIENT_LIGHT_SCENE_H

#include <vector>
#include "Common/daylight.h"
#include "core/common.h"
#include "game/art_forms.h"
#include "game/client_map.h"
#include "game/weather_layer.h"
#include "gfx/render.h"

struct DrawList;

class LightScene {
  public:
    /* the server's clock (the message Sky): ticks since midnight, counted on here; how bright the moon is */
    int time = SKY_HOUR * 12;
    int moon = 0;

    /* once a tick, after the map */
    void update(const ClientMap &map, const WeatherLayer &clouds, const ArtForms &art, Renderer &renderer);
    /* once a frame: the light of those who carry one goes where they are drawn, spells shine, and what stands in the light gets its
       shadows (DrawList::shadows); xoff, yoff: the offset the tiles are drawn with in this frame */
    void place(DrawList &list, int xoff, int yoff, const ArtForms &art, Renderer &renderer);
    WorldLight light(void) const;

  private:
    using Tiles = unsigned char[TILEX * TILEY * 4]; /* four bytes for each, as WorldLight has them */
    using Levels = float[TILEX * TILEY];            /* light of 64 */

    /* the steps of update() */
    void read_tiles(const ClientMap &map, const ArtForms &art, Renderer &renderer, Tiles &tiles,
                    std::vector<LightSource> &sources);
    void add_carried(const ClientMap &map, std::vector<LightSource> &sources);
    void add_known(const LightSource &s, Levels &known) const;
    void light_around(const ClientMap &map, const WeatherLayer &clouds, const Levels &known, Tiles &tiles,
                      Levels &around) const;

    struct Light {
        float e = 0; /* what there is of it */
        int source = 0;
    };
    /* the lights that throw shadows of what stands at a place */
    struct Chosen {
        bool known = false;
        float all = 0;
        Light most[4];
    };
    void choose(Chosen &c, float x, float y, int from, int to, int own) const;
    void up_walls(DrawList &list, float x, float y, float high, float wide) const;
    float reaches(float x, float y, const LightSource &s) const;
    bool open_way(float x, float y, float tx, float ty) const;
    Tiles tiles_ = {};
    unsigned char solid_[TILEX * TILEY] = {}; /* a light does not get through the tile */
    Levels still_known_ = {};                 /* the light of the sources that stay, as long as they and solid_ do */
    std::vector<LightSource> sources_;        /* first those that stay, then the carried ones */
    std::vector<int> carriers_;               /* the characters who carry the latter, then those with a spell on them */
    int still_ = 0, carried_ = 0;
    SkyLight sky_ = {}, sky_before_ = {};
    Chosen chosen_[TILEX * TILEY]; /* for what stays, by tile */
    unsigned int version_ = 0;
};

#endif
