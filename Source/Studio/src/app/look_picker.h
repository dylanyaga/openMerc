/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Choosing a character's look by its picture and name, never by a number. */
#ifndef STUDIO_LOOK_PICKER_H
#define STUDIO_LOOK_PICKER_H

#include "app/sprite_chooser.h"
#include "Common/toml.h"

/* every look with its picture, a filter above; a click sets `sprite`. True when it did. */
bool look_list(const SpriteChoice &choice, TomlValue &sprite, float height);
/* the look `sprite` stands for, as a button that opens the list. `none`: what the button says while there is no look,
   which can be chosen too then; nullptr: there has to be one */
bool look_field(const SpriteChoice &choice, TomlValue &sprite, const char *none = nullptr);

#endif
