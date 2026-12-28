/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/terminal.h"

#ifdef _WIN32
#include <windows.h>
#include <cstdio>

namespace {

bool goes_nowhere(DWORD which)
{
    const HANDLE h = GetStdHandle(which);

    return !h || h == INVALID_HANDLE_VALUE || GetFileType(h) == FILE_TYPE_UNKNOWN;
}

} // namespace

void print_to_terminal()
{
    const bool out = goes_nowhere(STD_OUTPUT_HANDLE), err = goes_nowhere(STD_ERROR_HANDLE);

    if ((!out && !err) || !AttachConsole(ATTACH_PARENT_PROCESS)) {
        return;
    }
    SetConsoleOutputCP(CP_UTF8);
    if (out) {
        freopen("CONOUT$", "w", stdout);
    }
    if (err) {
        freopen("CONOUT$", "w", stderr);
    }
}
#else
void print_to_terminal()
{}
#endif
