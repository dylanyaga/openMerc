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
 * System services for POSIX systems (see platform/system.h): the single-instance
 * check, the machine ID and the system details reported to the server.
 */
#include "core/compat.h"
#include <stdio.h>
#include <errno.h>
#include <pwd.h>
#include <sys/file.h>
#include <SDL3/SDL.h>
#include "platform/system.h"

namespace {

class PosixSystem final : public System {
  public:
    int instance_check(void) override;
    void system_info(void (*say_line)(char *line)) override;
    void load_unique(unsigned int *u1, unsigned int *u2) override;
    void save_unique(unsigned int u1, unsigned int u2) override;

  private:
    int lock_fd = -1; /* the instance lock, held until the program ends */
};

/* lock file in the user's runtime directory, held until the program ends
   (the Win32 build uses the named mutex "MOAB") */
int PosixSystem::instance_check(void)
{
    char file[512];
    const char *dir = getenv("XDG_RUNTIME_DIR");

    if (dir && *dir) {
        snprintf(file, sizeof(file), "%s/openmerc.lock", dir);
    } else {
        snprintf(file, sizeof(file), "/tmp/openmerc-%u.lock", (unsigned)getuid());
    }

    lock_fd = open(file, O_RDWR | O_CREAT, 0600);
    if (lock_fd < 0) {
        return -1;
    }
    if (flock(lock_fd, LOCK_EX | LOCK_NB)) {
        return errno == EWOULDBLOCK ? 1 : -1;
    }
    return 0;
}

/* the same "|key=value" lines the Win32 build sends, where they apply */
void PosixSystem::system_info(void (*say_line)(char *line))
{
    char buf[512], cdir[256], computer[256];
    const char *lang = getenv("LC_ALL");
    struct passwd *pw = getpwuid(getuid());

    if (!lang || !*lang) {
        lang = getenv("LANG");
    }
    snprintf(buf, sizeof(buf), "|langid=\"%s\"", lang ? lang : "");
    say_line(buf);

    if (!getcwd(cdir, sizeof(cdir))) {
        cdir[0] = 0;
    }
    if (gethostname(computer, sizeof(computer))) {
        computer[0] = 0;
    }
    computer[sizeof(computer) - 1] = 0;

    snprintf(buf, sizeof(buf), "|currentdir=\"%s\"", cdir);
    say_line(buf);
    snprintf(buf, sizeof(buf), "|username=\"%s\"", pw ? pw->pw_name : "");
    say_line(buf);
    snprintf(buf, sizeof(buf), "|computername=\"%s\"", computer);
    say_line(buf);
}

/* machine ID: two hex numbers in <pref path>/machine_id
   (~/.local/share/openMerc/ on Linux) */
int unique_file(char *file, int len)
{
    char *dir = SDL_GetPrefPath(NULL, "openMerc");

    if (!dir) {
        return -1;
    }
    snprintf(file, len, "%smachine_id", dir);
    SDL_free(dir);
    return 0;
}

void PosixSystem::load_unique(unsigned int *u1, unsigned int *u2)
{
    char file[1024];
    unsigned int a, b;
    FILE *f;

    if (unique_file(file, sizeof(file)) || !(f = fopen(file, "r"))) {
        return;
    }
    if (fscanf(f, "%x %x", &a, &b) == 2) {
        *u1 = a;
        *u2 = b;
    }
    fclose(f);
}

void PosixSystem::save_unique(unsigned int u1, unsigned int u2)
{
    char file[1024];
    FILE *f;

    if (unique_file(file, sizeof(file)) || !(f = fopen(file, "w"))) {
        return;
    }
    fprintf(f, "%08X %08X\n", u1, u2);
    fclose(f);
}

} // namespace

std::unique_ptr<System> make_os_system(void)
{
    return std::make_unique<PosixSystem>();
}
