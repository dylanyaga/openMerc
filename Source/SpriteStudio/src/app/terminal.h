/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* What the program prints, on Windows. */
#ifndef FIGURES_TERMINAL_H
#define FIGURES_TERMINAL_H

/* A Windows program with a window gets no terminal, so that a double click opens none. Started from one, it prints there
   after this; what is sent to a file or another program goes there all the same. Does nothing on Linux. */
void print_to_terminal();

#endif
