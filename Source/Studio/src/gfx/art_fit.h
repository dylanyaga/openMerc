/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Making pictures fit the game, on surfaces alone (all RGBA32, straight alpha). The client places a sprite by the
   bottom middle of its picture and counts its size in 32 pixel blocks, so every picture that goes in is a multiple of
   32 wide and high. The frames of one asset are fitted together: one crop, one scale and one offset for all, so an
   animation does not jitter. */
#ifndef STUDIO_ART_FIT_H
#define STUDIO_ART_FIT_H

#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_surface.h>
#include <string>
#include <vector>

constexpr int ART_BLOCK = 32;

struct FitOptions {
    bool key = false; /* make a flat background colour clear */
    unsigned char key_r = 255, key_g = 0, key_b = 255;
    int tolerance = 16; /* how far a colour may be from it, per channel */
    bool trim = false;  /* stand the visible part on the bottom middle; false keeps each picture's own placing */
    int height = 0;     /* scale so the visible part is this high; 0 = as it is */
    int move_x = 0;     /* then shift right */
    int lift = 0;       /* and up, in pixels */
};

/* every picture fitted (`nudge`: a further shift for each, x right and y down), as new surfaces the caller frees; empty with err when nothing is visible or the result would
   be larger than `most` on a side */
std::vector<SDL_Surface *> fit_frames(const std::vector<SDL_Surface *> &pics, const FitOptions &opt, int most,
                                      std::string &err, const std::vector<SDL_Point> *nudge = nullptr);
/* the picture on a canvas of whole 32 pixel blocks, standing on its bottom middle (a new surface) */
SDL_Surface *pad_to_blocks(SDL_Surface *pic);
/* a ground tile: 32 x 32 with everything outside the game's diamond in the lower half made clear (a new surface;
   nullptr with err when the picture is not 32 x 32 or 32 x 16) */
SDL_Surface *floor_tile(SDL_Surface *pic, std::string &err);
/* ground tiles from the pictures: the background made clear (opt.key), a picture that is not 32 wide scaled to it,
   then floor_tile. New surfaces; empty with err. */
std::vector<SDL_Surface *> floor_tiles(const std::vector<SDL_Surface *> &pics, const FitOptions &opt, std::string &err);
/* the lower `keep` pixels of a picture on the same canvas width: a wall's lowered picture (a new surface) */
SDL_Surface *lowered(SDL_Surface *pic, int keep);
/* frees every surface and empties the list */
void free_frames(std::vector<SDL_Surface *> &pics);

#endif
