/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What a click lands on, without a window: the things the map shows are tried from the top of the picture down: an
   NPC, an item, the decoration, the fsprite (wall, tree, object), then the floor. Only the kinds the active workflow works on
   (`Targets`) and the map currently shows (`Visible`) are tried, so a hidden wall never takes a click away from the
   floor under it, and what is highlighted is exactly what the click will take. */
#ifndef STUDIO_PICK_H
#define STUDIO_PICK_H

enum class Found {
    None,
    Npc,
    Item,
    Decor,
    Fsprite,
    Floor
};

struct Targets {
    bool npc = false, item = false, fsprite = false, floor = false, decor = false;
};

struct Visible {
    bool npc = true, item = true, fsprite = true, floor = true, decor = true;
};

/* the topmost kind that is a target, is visible and that `hit(kind)` finds under the cursor */
template <class Hit> Found pick_under(const Targets &targets, const Visible &visible, Hit &&hit)
{
    if (targets.npc && visible.npc && hit(Found::Npc)) {
        return Found::Npc;
    }
    if (targets.item && visible.item && hit(Found::Item)) {
        return Found::Item;
    }
    if (targets.decor && visible.decor && hit(Found::Decor)) {
        return Found::Decor;
    }
    if (targets.fsprite && visible.fsprite && hit(Found::Fsprite)) {
        return Found::Fsprite;
    }
    if (targets.floor && visible.floor && hit(Found::Floor)) {
        return Found::Floor;
    }
    return Found::None;
}

#endif
