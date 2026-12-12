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
 * The system services that differ per OS: the single-instance check, the
 * details reported to the server, the machine ID, and ending the program.
 * PosixSystem (sys_posix.cpp) and Win32System (sys_win32.cpp), made by
 * make_os_system(); the program's entry installs one as app().system. The
 * fuzzer installs its own (its exit jumps back to the harness).
 */
#ifndef OPENMERC_SYSTEM_H
#define OPENMERC_SYSTEM_H

#include <stdlib.h>
#include <memory>

class System {
  public:
    virtual ~System() = default;

    /* 0 = first client instance, 1 = another one is running, -1 = error */
    virtual int instance_check(void) = 0;

    /* report system details to the server, one "|key=value" line per call
       of say_line (the server logs these exactly as the original sent them) */
    virtual void system_info(void (*say_line)(char *line)) = 0;

    /* per-machine ID the server uses to recognise a computer (0/0 = none yet) */
    virtual void load_unique(unsigned int *u1, unsigned int *u2) = 0;
    virtual void save_unique(unsigned int u1, unsigned int u2) = 0;

    /* end the program (the game's fatal errors and its normal end) */
    [[noreturn]] virtual void exit(int status)
    {
        ::exit(status);
    }
};

/* this OS's services (sys_posix.cpp or sys_win32.cpp) */
std::unique_ptr<System> make_os_system(void);

#endif
