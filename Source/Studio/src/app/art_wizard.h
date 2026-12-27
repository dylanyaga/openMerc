/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* "Add new art": what it is, where the pictures come from, how they are fitted (with a preview), and a name. */
#ifndef STUDIO_ART_WIZARD_H
#define STUDIO_ART_WIZARD_H

#include <map>
#include <string>
#include <vector>
#include "app/art_stage.h"
#include "Common/file_dialog.h"
#include "app/wizard.h"
#include "gfx/art_fit.h"
#include "gfx/sprite_files.h"
#include "world/art_library.h"

enum class ArtSource {
    Files,
    Folder,
    Sheet,
    Pack
};

constexpr int WIZARD_CHARACTER = 100; /* ArtWizard::kind */
constexpr int WIZARD_GROUND = 101;
constexpr int WIZARD_WALL = 102;

struct ArtWizard {
    Wizard frame;
    int kind = -1; /* 0 still, 1 pair, 2 + n = object_anims()[1 + n], or one of the above */
    ArtSource source = ArtSource::Files;
    std::vector<std::string> files; /* chosen PNGs */
    char path[512] = {};            /* the folder, sheet or pack */
    int cols = 4, rows = 1, pack_first = 1, pack_count = 1;
    bool paired = false;                     /* walls: every second picture is the lowered one */
    bool lowers = true;                      /* walls: one is cut from each picture; false: they have none (tables) */
    int shown_one = 0;                       /* walls: which one the preview shows */
    bool hidden = false;                     /* walls: the preview shows the lowered picture */
    std::vector<SDL_Surface *> read, fitted; /* the pictures as read, and as they will be saved */
    std::vector<Sprite> shown;               /* textures of `fitted` */
    FitOptions fit;
    int keep = 16; /* the height of a lowered picture made by cutting */
    char name[40] = {};
    uint32_t blocks = 0; /* a wall: what it blocks (map flags) */
    ArtLight light;      /* what it is to the light */
    /* a character: which offset each picture of `read` is, what was put right, and what the check shows */
    std::vector<int> offsets;
    std::map<int, std::string> replaced; /* offset -> the file to use instead */
    int replacing = 0;                   /* the offset the dialog's file is for */
    FileDialog source_dialog, replace_dialog;
    std::map<int, SDL_Point> nudges; /* offset -> moved by */
    int run = -1;                    /* the chosen animation */
    int picture = 0;                 /* the chosen frame in it */
    bool one_picture = false;        /* the arrows move only that frame */
    std::string note;                /* why the pictures could not be read or fitted */
    float zoom = 3;
    bool stale = true; /* `fitted` does not match the settings */
    ~ArtWizard();
};

struct ArtWizardEnv {
    SpriteFiles *files = nullptr;
    ArtLibrary *library = nullptr;
    SDL_Window *window = nullptr;
    SDL_Renderer *renderer = nullptr;
    StageScene scene; /* ground and person; the thing is the wizard's picture */
};

/* the two questions about a wall, ticks for map flags; true when one was changed */
bool blocks_boxes(uint32_t &blocks);
/* what a wall or an object is to the light, where on its picture its own light is and where it stands (`picture` may be
   null); true when something was changed */
bool light_boxes(ArtKind kind, ArtLight &light, const Sprite *picture);

/* draws the window while it is up. The first number of the asset when one was just added, else 0. */
int art_wizard(ArtWizard &w, const ArtWizardEnv &env);

#endif
