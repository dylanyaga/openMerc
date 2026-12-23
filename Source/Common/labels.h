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
 * The names Studio's forms show (labels.cpp).
 */
#ifndef OPENMERC_COMMON_LABELS_H
#define OPENMERC_COMMON_LABELS_H

#include "Common/sizes.h"

extern const char *const label_worn[MAXWORN];

extern const char *const label_generic_names[56];

/* the item drivers (from Common/itemdrivers.h, by driver_info.py): name,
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

#endif
