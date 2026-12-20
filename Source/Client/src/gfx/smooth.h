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
 * What the frame loop asks of the renderer for the extra frames between ticks (game/interp.h): whether the
 * renderer is paced by the display, and to show a frame without the tick's wait. They live here, in gfx/, so
 * the frame loop stays free of renderer calls.
 */
#ifndef OPENMERC_SMOOTH_H
#define OPENMERC_SMOOTH_H

#include "app/app.h"
#include "gfx/render.h"

inline bool renderer_smooth(void)
{
    return app().renderer->smooth();
}

/* whether the renderer scales the world (the wheel's zoom) */
inline bool renderer_can_zoom(void)
{
    return app().renderer->can_zoom();
}

/* whether the renderer clips the world to the window, so the tiles around it are drawn (render.h clips_view) */
inline bool renderer_clips_view(void)
{
    return app().renderer->clips_view();
}

/* whether the renderer draws the pictures spells have (render.h spell_visuals) */
inline bool renderer_spell_visuals(void)
{
    return app().renderer->spell_visuals();
}

inline void renderer_show(void)
{
    app().renderer->flip();
}

#endif
