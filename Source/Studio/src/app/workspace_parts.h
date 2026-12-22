/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* What a workspace puts on the desk: its panels, what it draws over the map, and what its Place tool makes. One const
   object each: a new workspace is a row in workspace.cpp (its facts), one here, and its picture on the rail. */
#ifndef STUDIO_WORKSPACE_PARTS_H
#define STUDIO_WORKSPACE_PARTS_H

#include "app/workspace.h"
#include "view/pick.h"

class Desk;
struct Mouse;

/* the Place tool of a workspace that makes its things itself, without an armed template */
struct Placer {
    void (*press)(Desk &d, const Mouse &m);
    /* what the next click would make, where it would stand */
    void (*show)(Desk &d, const Mouse &m);
};

struct WorkspaceParts {
    void (*left)(Desk &d);  /* below the tools */
    void (*right)(Desk &d); /* what is selected */
    /* a table editor in the middle, for a workspace without the map */
    void (*middle)(Desk &d) = nullptr;
    /* tags, arrows and rings over the map */
    void (*overlay)(Desk &d) = nullptr;
    const Placer *placer = nullptr;
};

const WorkspaceParts &workspace_parts(Workspace w);

/* what a click can land on: the topmost thing the workspace works on (NPC, item, foreground, background) */
Targets workspace_targets(const Desk &d);

#endif
