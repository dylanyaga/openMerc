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
 * Labels for the admin app's editors (admin_labels.cpp).
 */
#ifndef OPENMERC_ADMIN_LABELS_H
#define OPENMERC_ADMIN_LABELS_H

#include "core/gendefs.h"

struct BitName {
    int bit; /* -1 ends a list */
    const char *name, *note;
};

extern const char *const label_attrib[MAXATTRIB];
extern const char *const label_worn[MAXWORN];
extern const char *const label_npc_text[MAXCHTEXT];
extern const char *const label_player_text[MAXCHTEXT];
extern const char *const label_npc_data[100];
extern const char *const label_player_data[100];

extern const char *const label_generic_names[56];

/* the item drivers (from core/itemdrivers.h, by driver_info.py): name,
   what it does, and what each data[] slot means for it */
struct DriverSlot {
    int slot;
    const char *name, *note;
};
struct DriverInfo {
    int driver;
    const char *name, *note;
    const DriverSlot *slots;
    int slot_count;
};
/* data[] slots that belong to no single driver (recall items, hidden items) */
struct GeneralSlot {
    int slot;
    const char *name, *note, *applies;
};
extern const DriverInfo driver_info[];
extern const int driver_info_count;
extern const GeneralSlot driver_general_slots[];
extern const int driver_general_slot_count;

extern const BitName bits_char_flags[];
extern const BitName bits_kindred[];
extern const BitName bits_item_flags[];

#endif
