/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What the engine's field names mean, in words a map maker reads: a short label for every field of a character or an
   item record that the forms show, and a sentence or two that the "?" beside it shows as a tooltip. */
#pragma once

#include <string>
#include "world/field_labels.h"

struct FieldHelp {
    const char *label; /* "Durability" for max_damage */
    const char *help;  /* what it is, what the numbers mean */
};

/* the explanation of field `key`, or null when none is written (the runtime and player data) */
const FieldHelp *field_help(RecordKind kind, const std::string &key);

/* what the form calls the field: its label, else the key with spaces (without the engine's npc_/state_ prefix) */
std::string field_title(RecordKind kind, const std::string &key);

/* what a column heading of a row of numbers means ("worn", "needed", "bare", ...), or null */
const char *column_help(RecordKind kind, const std::string &heading);

/* the tooltip text: the help (or what is known of the key) and the field's name in the content files */
std::string field_tooltip(RecordKind kind, const std::string &key);
