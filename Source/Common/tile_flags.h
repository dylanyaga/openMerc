/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The plain bits of a tile's `flags` (the Tile message): what the client draws or does differently there. The
   graphic counters (injured, tomb, death, magic) are fields of their own. Shared by the server (view_sync) and the
   client. */
#ifndef OPENMERC_COMMON_TILE_FLAGS_H
#define OPENMERC_COMMON_TILE_FLAGS_H

#define STONED    (1u << 0) /* the character here is stoned */
#define INFRARED  (1u << 1) /* seen with infravision */
#define UWATER    (1u << 2) /* under water */
#define ROOFED    (1u << 3) /* the tile is indoors: weather does not reach it */
#define ISUSABLE  (1u << 4)
#define ISITEM    (1u << 5)
#define ISCHAR    (1u << 6)
#define INVIS     (1u << 7) /* not seen: drawn dark */
#define STUNNED   (1u << 8)
#define WARM      (1u << 9)  /* the item here gives light: snow does not settle on it */
#define ISWALL    (1u << 10) /* the foreground blocks the sight: Hide lowers it, and what hangs on it goes */
#define ISSURFACE (1u << 11) /* things can be put on it (a table) */
#define ISNOREACH (1u << 12) /* a table nobody can stand beside: nothing can be put on it */

#endif
