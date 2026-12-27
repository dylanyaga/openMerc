/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Choosing a picture for an item: a button for each sprite it has, which opens the grid of all it may have; and making
   a new one from a PNG file, a sheet or a graphics pack. */
#ifndef STUDIO_SPRITE_CHOOSER_H
#define STUDIO_SPRITE_CHOOSER_H

#include <functional>
#include <string>
#include <vector>
#include "Common/file_dialog.h"
#include "app/pack_import.h"
#include "gfx/sprite_store.h"
#include "Common/toml.h"
#include "world/art_library.h"
#include "world/map_data.h"

/* the form of "Import a new sprite" */
struct SpriteImport {
    char path[512] = {};
    char name[80] = {}; /* what it is called; empty: like its file */
    int sheet_cols = 4, sheet_rows = 1;
    std::string note; /* why the last one failed, or what it made */
    bool failed = false;
    FileDialog dialog;
    PackImport pack;
};

/* what is open and typed in; one for the program: only one chooser can be open */
struct SpriteChooser {
    int open_for = -1; /* the element of the array a sprite is being chosen for */
    char filter[16] = {};
    char look_filter[64] = {}; /* of the characters' looks (look_picker.h) */
    bool unused_too = false;   /* the grid shows every sprite but the characters' */
    SpriteImport import;
    int last_import = 0; /* the number the import window made last */
};

/* where an item's sprite is chosen from: every sprite but the interface's and the characters' */
struct SpriteChoice {
    SpriteStore *store = nullptr;
    const std::vector<int> *sprites = nullptr;
    SpriteFiles *files = nullptr;                 /* where a new sprite is imported to */
    SDL_Window *window = nullptr;                 /* the file dialog's parent */
    std::function<void(int)> imported;            /* told the number of a sprite just imported */
    const std::vector<int> *everything = nullptr; /* every sprite but the characters': offered on request */
    SDL_Renderer *renderer = nullptr;             /* for the previews of the graphics pack import */
    SpriteChooser *chooser = nullptr;
    const MapData *map = nullptr;    /* who wears which look ... */
    const ArtLibrary *art = nullptr; /* ... and what the looks are called */
};

/* a button that opens the sprite chooser (existing sprites, or a new one from a PNG or a graphics pack) for each
   number of the array; true when one changed */
bool sprite_field(TomlValue &arr, const SpriteChoice &choice);

/* a window of its own with the sprite import (one PNG, or sprites from another client's graphics pack); closes with
   its x. Returns the number of a sprite just made, else 0. */
int import_window(const SpriteChoice &choice, bool &open);

#endif
