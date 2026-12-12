/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

// Replaces the original i386-only rdtsc.S. Same contract: returns the
// 64-bit CPU timestamp counter, used for profiling and the startup speed test.

#include <x86intrin.h>
#include "core/rdtsc.h"

unsigned long long rdtsc(void)
{
    return __rdtsc();
}
