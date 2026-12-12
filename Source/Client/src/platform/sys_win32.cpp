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
 * System services for Windows (see platform/system.h): the single-instance check,
 * the machine ID and the system details reported to the server. Moved
 * unchanged from the old Win32 backend, so Windows players keep their
 * machine ID and the server log looks as before.
 */
#include "core/compat.h"
#include <stdio.h>
#include <windows.h>
#include "platform/system.h"

namespace {

class Win32System final : public System {
  public:
    int instance_check(void) override;
    void system_info(void (*say_line)(char *line)) override;
    void load_unique(unsigned int *u1, unsigned int *u2) override;
    void save_unique(unsigned int u1, unsigned int u2) override;
};

int Win32System::instance_check(void)
{
    HANDLE mutex = CreateMutex(NULL, 0, "MOAB");

    if (mutex == NULL) {
        return -1;
    }
    return GetLastError() == ERROR_ALREADY_EXISTS ? 1 : 0;
}

void Win32System::system_info(void (*say_line)(char *line))
{
    char buf[512];
    DWORD size = 80;
    char systemdir[256], windir[256], cdir[256], user[256], computer[256];

    sprintf(buf, "|langid=%u, lcid=%u", (unsigned)GetSystemDefaultLangID(), (unsigned)GetSystemDefaultLCID());
    say_line(buf);

    GetSystemDirectory(systemdir, 80);
    GetWindowsDirectory(windir, 80);
    GetCurrentDirectory(80, cdir);
    GetUserName(user, &size);
    size = 80;
    GetComputerName(computer, &size);

    sprintf(buf, "|systemdir=\"%s\"", systemdir);
    say_line(buf);
    sprintf(buf, "|windowsdir=\"%s\"", windir);
    say_line(buf);
    sprintf(buf, "|currentdir=\"%s\"", cdir);
    say_line(buf);
    sprintf(buf, "|username=\"%s\"", user);
    say_line(buf);
    sprintf(buf, "|computername=\"%s\"", computer);
    say_line(buf);
}

/* the original stored the machine ID under a deliberately misleading key;
   kept so existing players keep their ID */
#define UNIQUE_KEY "Software\\Microsoft\\Notepad"

void Win32System::load_unique(unsigned int *u1, unsigned int *u2)
{
    HKEY hk;
    DWORD size = 4, type;

    if (RegCreateKey(HKEY_CURRENT_USER, UNIQUE_KEY, &hk) != ERROR_SUCCESS) {
        return;
    }
    RegQueryValueEx(hk, "fStyle1", 0, &type, (LPBYTE)u1, &size);
    size = 4;
    RegQueryValueEx(hk, "fStyle2", 0, &type, (LPBYTE)u2, &size);
    RegCloseKey(hk);
}

void Win32System::save_unique(unsigned int u1, unsigned int u2)
{
    HKEY hk;

    if (RegCreateKey(HKEY_CURRENT_USER, UNIQUE_KEY, &hk) != ERROR_SUCCESS) {
        return;
    }
    RegSetValueEx(hk, "fStyle1", 0, REG_DWORD, (const BYTE *)&u1, 4);
    RegSetValueEx(hk, "fStyle2", 0, REG_DWORD, (const BYTE *)&u2, 4);
    RegCloseKey(hk);
}

} // namespace

std::unique_ptr<System> make_os_system(void)
{
    return std::make_unique<Win32System>();
}
