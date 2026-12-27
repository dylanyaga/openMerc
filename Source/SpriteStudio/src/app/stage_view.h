/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The middle of the window: the character on a stage, moving, and below it which motion, and every side he is seen from. */
#ifndef FIGURES_STAGE_VIEW_H
#define FIGURES_STAGE_VIEW_H

#include <string>
#include <vector>

#include "imgui.h"
#include "app/textures.h"
#include "edit/document.h"
#include "edit/pictures.h"
#include "edit/stage.h"

class StageView {
  public:
    /* `shown`: which motion, and how far it is */
    explicit StageView(Stage &shown) : stage(shown)
    {}

    /* `original`: the pictures of who stands beside him; none if nobody does */
    void show(const Document &document, const PictureSet &original, Textures &textures);
    /* the menu of the floors he can stand on */
    void floor_menu();

  private:
    void ground(ImVec2 centre, float zoom, Textures &textures) const;
    void both(const std::string &name, const Picture *original, Textures &textures);
    void small(ImVec2 corner, Textures &textures);
    void cut_off(const std::vector<int> &shown, ImVec2 at);
    void motions(bool in_chains);
    void ways(Textures &textures);

    Stage &stage;
    Pictures pictures;
    int floor = 0;
};

#endif
