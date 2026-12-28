/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The Art workspace: the list of added art, the preview of the chosen one, and what can be done with it. */
#ifndef STUDIO_ART_PANEL_H
#define STUDIO_ART_PANEL_H

#include <functional>
#include <string>
#include <vector>
#include "app/art_replace.h"
#include "app/art_wizard.h"
#include "Common/file_dialog.h"
#include "gfx/sprite_store.h"
#include "world/map_data.h"
#include "world/sprite_uses.h"

struct ArtUi {
    ArtWizard wizard;
    int selected = -1; /* index into the library */
    char filter[64] = {};
    bool scroll = false; /* the list goes to the chosen one: it was just added, or has another name */
    char name[80] = {};
    int name_for = -1;
    Art edited;                          /* the chosen one as the boxes say it is ... */
    int edited_shown = 0;                /* ... with the picture the page showed */
    bool changed = false;                /* that is not in its file yet */
    bool in_use = false, hidden = false; /* the preview shows a pair's second picture, a wall's lowered one */
    float zoom = 3;
    int run = -1;    /* the animation chosen in a character's grid */
    int picture = 0; /* which of the pictures the preview shows, where there is a choice */
    /* "Export a character's pictures" */
    int export_sprite = 0;
    char export_folder[512] = {};
    FileDialog export_dialog;
    std::string export_note;
    std::string note; /* why the last action was refused */
    ArtReplace replace;
    /* "Create variant" */
    char variant[80] = {};
    std::string variant_note;
    bool only_unused = false; /* the list shows those that nothing uses */
    /* what uses which: looking goes over the whole map, so it is done twice a second */
    SpriteUses uses;
    unsigned long long uses_at = 0; /* 0: not yet */
    /* chooses an entry of the library */
    void show(int entry)
    {
        selected = entry;
        name_for = -1;
        picture = 0;
        note.clear();
    }
};

/* how many pictures there are to choose from: what moves, has two states or is a ground shows them all by itself */
int still_pictures(const Art &art);
/* the number of the picture the page shows, or of the first where it shows them all by itself */
int shown_picture(const ArtUi &ui, const Art &art);

/* what the workspace works with */
struct ArtEnv {
    ArtWizardEnv wizard;
    SpriteStore *store = nullptr;
    const MapData *map = nullptr;
    bool unsaved = false; /* the content has edits that are not saved */
    std::function<bool(const Art &, const std::string &typed, std::string &err)> rename; /* the content's files too */
    std::function<void(int)> added;   /* a picture number that now has a file */
    std::function<void(int)> removed; /* one that no longer has */
    /* numbers whose pictures are others now; they are drawn in this frame still */
    std::function<void(const std::vector<int> &)> repainted;
};

/* the left panel: "Add new art..." with its window, and the list */
void art_list(ArtUi &ui, const ArtEnv &env);
/* the middle: the preview */
void art_preview(ArtUi &ui, const ArtEnv &env);
/* the right panel; the art to make an item of when "Use it" was pressed, else nullptr */
const Art *art_details(ArtUi &ui, const ArtEnv &env);

#endif
