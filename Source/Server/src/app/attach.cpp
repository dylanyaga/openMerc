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
 * merc-server attach / status / stop: clients of a running server's console
 * socket (server.sock next to world.db, owner only; see console.cpp).
 *
 *   attach         the console, as if typed in the server's own terminal;
 *                  detach (or Ctrl+D) leaves it running
 *   status         is a server running here; its stats; the last checkpoint
 *   stop [args]    shutdown [args] through the console; without args it
 *                  waits until the server is down
 */
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <functional>
#include <string>
#include <strings.h>
#include <vector>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "storage/db/db_schema.h"
#include "core/server.h"
#include "core/helper.h"
#include "app/cli.h"
#include "app/console.h"
#include "app/app.h"
#include "app/lineedit.h"

#define SOCKET_NAME "server.sock"

/* -1 if no server listens here */
static int connect_console(void)
{
    struct sockaddr_un addr;
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);

    if (fd == -1) {
        return -1;
    }
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", SOCKET_NAME);
    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr))) {
        close(fd);
        return -1;
    }
    return fd;
}

static bool send_all(int fd, const std::string &s)
{
    size_t off = 0;

    while (off < s.size()) {
        ssize_t n = send(fd, s.data() + off, s.size() - off, MSG_NOSIGNAL);

        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n <= 0) {
            return false;
        }
        off += (size_t)n;
    }
    return true;
}

/* one command; prints the reply (the server closes when done) */
int console_once(const std::string &command)
{
    char buf[4096];
    ssize_t n;
    int fd = connect_console(), status = 0;

    if (fd == -1) {
        return -1;
    }
    if (!send_all(fd, "@once " + command + "\n")) {
        close(fd);
        return -1;
    }
    while ((n = recv(fd, buf, sizeof(buf), 0)) > 0 || (n < 0 && errno == EINTR)) {
        if (n > 0 && (buf[n - 1] == ONCE_DONE || buf[n - 1] == ONCE_FAILED)) {
            status = buf[--n] == ONCE_FAILED;
        }
        if (n > 0) {
            fwrite(buf, 1, (size_t)n, stdout);
        }
    }
    close(fd);
    fflush(stdout);
    return status;
}

static void print_checkpoint(void)
{
    char name[128];
    long age;

    if (app().checkpoints.newest(name, sizeof(name), &age)) {
        printf("Newest checkpoint: %s (%ld min ago).\n", name, age / 60);
    } else {
        printf("No checkpoints.\n");
    }
}

int cmd_status(void)
{
    char cwd[4096];
    int pid = running_server_pid();

    app().config.load_quiet();
    if (!getcwd(cwd, sizeof(cwd))) {
        copy_text(cwd, ".");
    }
    if (pid) {
        printf("Server running (pid %d) in %s.\n", pid, cwd);
        if (console_once("stats") < 0) {
            printf("(its console socket does not answer)\n");
        }
        print_checkpoint();
        return 0;
    }

    printf("No server is running in %s.\n", cwd);
    switch (db_world_dirty()) {
    case 1:
        printf("It was NOT shut down cleanly: it starts from the database's last snapshot.\n");
        break;
    case 0:
        printf("It was shut down cleanly.\n");
        break;
    default:
        printf("There is no world here (%s).\n", db_file());
        break;
    }
    print_checkpoint();
    return 3; /* like a service manager's "not running" */
}

int cmd_stop(const char *args)
{
    int pid = running_server_pid(), n;
    bool now = !args || !*args || strcmp(args, "now") == 0;

    if (!pid) {
        fprintf(stderr, "merc-server: no server is running here\n");
        return 1;
    }
    if (console_once(std::string("shutdown") + (args && *args ? std::string(" ") + args : "")) < 0) {
        if (!now) {
            fprintf(stderr, "merc-server: the server's console socket does not answer\n");
            return 1;
        }
        kill(pid, SIGTERM); /* an older server without the socket */
    }
    if (!now) {
        return 0;
    }
    printf("Waiting for the server (pid %d) to shut down...\n", pid);
    fflush(stdout);
    for (n = 0; n < 1200 && kill(pid, 0) == 0; n++) {
        usleep(100000);
    }
    if (kill(pid, 0) == 0) {
        fprintf(stderr, "merc-server: still running after 2 minutes\n");
        return 1;
    }
    printf("Server stopped.\n");
    return 0;
}

int cmd_attach(void)
{
    int pid = running_server_pid(), fd = connect_console();
    LineEditor editor;
    std::string partial;
    bool colour = Console::colour_wanted();
    char buf[4096];

    if (fd == -1) {
        fprintf(stderr,
                pid ? "merc-server: the server (pid %d) has no console socket\n"
                    : "merc-server: no server is running here\n",
                pid);
        return 1;
    }
    printf("Attached to the server (pid %d). detach or Ctrl+D leaves it running; shutdown stops it.\n", pid);
    fflush(stdout);
    editor.set_completer([](const std::string &line) {
        std::vector<std::string> out;

        if (line.find(' ') == std::string::npos) {
            for (const std::string &c : Console::command_names()) {
                if (strncasecmp(c.c_str(), line.c_str(), line.size()) == 0) {
                    out.push_back(c);
                }
            }
        }
        return out;
    });
    editor.load_history("console_history");
    editor.start("merc> ", colour);

    for (bool running = true; running;) {
        struct pollfd p[2] = {{0, POLLIN, 0}, {fd, POLLIN, 0}};
        ssize_t n;

        if (poll(p, 2, -1) < 0) {
            if (errno == EINTR) {
                continue;
            }
            break;
        }
        if (p[1].revents) {
            size_t nl;

            n = recv(fd, buf, sizeof(buf), 0);
            if (n <= 0) {
                editor.print("The server closed the connection.\n");
                break;
            }
            partial.append(buf, (size_t)n);
            /* whole lines only, so the input line is redrawn below them */
            while ((nl = partial.find('\n')) != std::string::npos) {
                std::string line = partial.substr(0, nl + 1);

                partial.erase(0, nl + 1);
                if (colour && line.compare(0, 2, "! ") == 0) {
                    line = "\x1b[33m" + line.substr(0, line.size() - 1) + "\x1b[0m\n";
                }
                editor.print(line);
            }
        }
        if (p[0].revents) {
            n = read(0, buf, sizeof(buf));
            if (n <= 0) {
                break;
            }
            if (editor.active()) {
                std::vector<std::string> lines;

                running = editor.feed(buf, (size_t)n, lines); /* Ctrl+D: detach */
                for (const std::string &l : lines) {
                    if (!send_all(fd, l + "\n")) {
                        running = false;
                    }
                }
            } else if (!send_all(fd, std::string(buf, (size_t)n))) {
                break;
            }
        }
    }
    editor.stop();
    close(fd);
    return 0;
}
