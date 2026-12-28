/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The Art workspace's window "Replace pictures": files for some of a sprite's pictures, the old ones beside the new,
   until it is confirmed. */
#ifndef STUDIO_ART_REPLACE_H
#define STUDIO_ART_REPLACE_H

#include <SDL3/SDL.h>
#include <memory>
#include <string>
#include <vector>
#include "Common/file_dialog.h"
#include "gfx/sprite_store.h"
#include "world/art_library.h"

struct ArtEnv;

struct ArtReplace {
    /* a new picture: as it was read, and to be drawn */
    struct Picture {
        SDL_Surface *surface;
        Sprite shown;

        Picture(SDL_Surface *read, SDL_Renderer *renderer);
        ~Picture();
        Picture(const Picture &) = delete;
        Picture &operator=(const Picture &) = delete;
    };
    struct Row {
        int number;
        std::string name;
        std::unique_ptr<Picture> made; /* nullptr: it stays as it is */
    };

    std::vector<Row> rows;                      /* a sprite's pictures; of a character those there is a file for */
    std::vector<std::unique_ptr<Picture>> gone; /* drawn in this frame still */
    FileDialog dialog;
    size_t choosing = 0; /* the row the dialog's first file is for */
    std::string note;    /* why it was refused */
};

/* opens the window for an asset */
void start_replacing(ArtReplace &ui, const ArtEnv &env, const Art &art);
/* the window, while it is open; true when the pictures are others now */
bool replace_window(ArtReplace &ui, const ArtEnv &env, const Art &art);

#endif
