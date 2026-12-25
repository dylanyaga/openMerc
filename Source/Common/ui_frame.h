/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* What the windows of Studio and Sprite Studio (SDL3 and ImGui) do in every frame. */
#ifndef OPENMERC_COMMON_UI_FRAME_H
#define OPENMERC_COMMON_UI_FRAME_H

#include <SDL3/SDL.h>
#include <functional>
#include <string>

inline constexpr int SETTLED = 6; /* frames until everything is in its place, for a picture of the window */

/* lets ImGui hear what happened since the last frame; true if the window is to be closed */
bool asked_to_close();
/* one frame, of what `contents` draws; saved as a PNG too if `save_as` names one */
void show_frame(SDL_Renderer *renderer, const std::string &save_as, const std::function<void()> &contents);
/* what the renderer has drawn, as a PNG */
void save_picture(SDL_Renderer *renderer, const std::string &path);

#endif
