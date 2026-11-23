/*
 * System services for POSIX systems (see platform.h): the single-instance
 * check, the machine ID and the system details reported to the server.
 */
#include "core/compat.h"
#include <stdio.h>
#include <errno.h>
#include <pwd.h>
#include <sys/file.h>
#include <SDL3/SDL.h>
#include "platform/platform.h"

/* lock file in the user's runtime directory, held until the program ends
   (the Win32 build uses the named mutex "MOAB") */
int plat_instance_check(void)
{
    static int fd = -1;
    char file[512];
    const char *dir = getenv("XDG_RUNTIME_DIR");

    if (dir && *dir) {
        snprintf(file, sizeof(file), "%s/openmerc.lock", dir);
    } else {
        snprintf(file, sizeof(file), "/tmp/openmerc-%u.lock", (unsigned)getuid());
    }

    fd = open(file, O_RDWR | O_CREAT, 0600);
    if (fd < 0) {
        return -1;
    }
    if (flock(fd, LOCK_EX | LOCK_NB)) {
        return errno == EWOULDBLOCK ? 1 : -1;
    }
    return 0;
}

/* the same "|key=value" lines the Win32 build sends, where they apply */
void plat_system_info(void (*say_line)(char *line))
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
static int unique_file(char *file, int len)
{
    char *dir = SDL_GetPrefPath(NULL, "openMerc");

    if (!dir) {
        return -1;
    }
    snprintf(file, len, "%smachine_id", dir);
    SDL_free(dir);
    return 0;
}

void plat_load_unique(unsigned int *u1, unsigned int *u2)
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

void plat_save_unique(unsigned int u1, unsigned int u2)
{
    char file[1024];
    FILE *f;

    if (unique_file(file, sizeof(file)) || !(f = fopen(file, "w"))) {
        return;
    }
    fprintf(f, "%08X %08X\n", u1, u2);
    fclose(f);
}
