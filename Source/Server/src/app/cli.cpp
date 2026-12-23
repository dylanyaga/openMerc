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
 * merc-server: the command line.
 *
 *   merc-server <command> [options] [arguments]
 *
 * Run "merc-server help" for the list. Options can go before or after the
 * command; "--opt value" and "--opt=value" both work.
 *
 * Exit status: 0 = done, 1 = the command failed, 2 = bad command line.
 */
#include <cctype>
#include <cerrno>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <csignal>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#include "storage/db/db_schema.h"
#include "core/server.h"
#include "app/cli.h"
#include "app/app.h"
#include "app/content_commands.h"
#include "storage/checkpoint.h"
#include "app/console.h"

namespace {

/* options a command accepts */
enum : unsigned {
    O_PORT = 1u << 2,
    O_ALLOW_DIRTY = 1u << 3,
    O_LOG = 1u << 4,
    O_TICKS = 1u << 5,
    O_SEED = 1u << 6,
    O_SCRIPT = 1u << 7,
    O_CAPTURE = 1u << 8,
    O_YES = 1u << 9,
    O_FROM = 1u << 10,
    O_RESTORE_DIRTY = 1u << 11,
    O_WORLD_OUT = 1u << 12,
    O_HASHES = 1u << 13,
};

struct Option {
    const char *name;
    unsigned bit; /* 0 = global (every command) */
    bool takes_value;
    const char *help;
};

const Option options[] = {
        {"data-dir", 0, true,
         "DIR   the world to use: DIR/world.db (default: $MERC_DATA_DIR, else the current directory)"},
        {"log-file", O_LOG, true, "FILE  log to FILE (serve: default server.log, also shown on the terminal)"},
        {"port", O_PORT, true, "N     TCP port (default: $MERC_PORT, else 5555)"},
        {"allow-dirty", O_ALLOW_DIRTY, false,
         "      (no longer needed: after a crash the world is the database's last snapshot)"},
        {"restore-if-dirty", O_RESTORE_DIRTY, false,
         "      (no longer needed: after a crash the world is the database's last snapshot)"},
        {"ticks", O_TICKS, true, "N     ticks to simulate (18 per second of game time)"},
        {"seed", O_SEED, true, "N     random seed"},
        {"script", O_SCRIPT, true, "FILE  scripted players (format: top of sim.cpp)"},
        {"capture", O_CAPTURE, true, "FILE  write everything sent to the scripted players to FILE"},
        {"world-out", O_WORLD_OUT, true, "DIR   write the world at the end to DIR, one raw file per table"},
        {"hashes", O_HASHES, true, "FILE  write a line of world and output hashes to FILE every --hash-every ticks"},
        {"hash-every", O_HASHES, true, "N     ticks between two --hashes lines (default 100)"},
        {"yes", O_YES, false, "      don't ask for confirmation (scripts)"},
        {"from", O_FROM, true, "DIR   init: the source tree with content/ (default: where merc-server is)"},
        {"help", 0, false, "      show help"},
        {"version", 0, false, "      show the version"},
};

enum class Cmd {
    serve,
    maintenance,
    simulate,
    reset_password,
    respawn,
    restore,
    migrate,
    dump_content,
    load_content,
    reload_content,
    api,
    players,
    player,
    player_set,
    attach,
    status,
    stop,
    init,
    completion,
    help
};

struct Command {
    const char *name;
    Cmd cmd;
    MaintJob job;
    unsigned opts;
    int min_args, max_args;
    const char *args;
    const char *summary;
    bool needs_stopped;  /* refuse while a server runs on this world */
    const char *confirm; /* word to type before it changes the world (--yes skips), or nullptr */
};

const Command commands[] = {
        {"serve",
         Cmd::serve,
         {},
         O_PORT | O_ALLOW_DIRTY | O_RESTORE_DIRTY | O_LOG,
         0,
         0,
         "",
         "run the game server in this terminal, with a console (type help)",
         true,
         nullptr},
        {"populate", Cmd::maintenance, MaintJob::populate, O_LOG | O_YES, 0, 0, "",
         "create the NPCs (and their items) of all templates", true, "populate"},
        {"remove", Cmd::maintenance, MaintJob::remove, O_LOG | O_YES, 0, 0, "",
         "remove the NPCs and loose items; the players, their corpses and what they carry stay (then: populate)", true,
         "remove"},
        {"wipe", Cmd::maintenance, MaintJob::wipe, O_LOG | O_YES, 0, 0, "",
         "empty the world: all characters (players too), items and statistics", true, "wipe"},
        {"lights", Cmd::maintenance, MaintJob::lights, O_LOG, 0, 0, "", "recompute the light map", true, nullptr},
        {"skills", Cmd::maintenance, MaintJob::skills, O_LOG, 0, 0, "",
         "bring players' skills in line with their templates", true, nullptr},
        {"simulate",
         Cmd::simulate,
         {},
         O_TICKS | O_SEED | O_SCRIPT | O_CAPTURE | O_WORLD_OUT | O_HASHES | O_LOG,
         0,
         0,
         "",
         "run the game without network, deterministically (on a copy of the world!)",
         true,
         nullptr},
        {"reset-password",
         Cmd::reset_password,
         {},
         0,
         1,
         1,
         "<player>",
         "give a player new login keys (their login file stops working)",
         false,
         nullptr},
        {"respawn",
         Cmd::respawn,
         {},
         0,
         1,
         1,
         "<template-number|name>",
         "reset an NPC template now, or list the templates matching a name",
         false,
         nullptr},
        {"attach",
         Cmd::attach,
         {},
         0,
         0,
         0,
         "",
         "the console of the server running here (detach leaves it running)",
         false,
         nullptr},
        {"status",
         Cmd::status,
         {},
         0,
         0,
         0,
         "",
         "is a server running here: its stats, the last checkpoint (exit 3 = not running)",
         false,
         nullptr},
        {"stop",
         Cmd::stop,
         {},
         0,
         0,
         20,
         "[now | <minutes> [reason] | cancel]",
         "shut the server down (now: wait until it is down) or plan a shutdown",
         false,
         nullptr},
        {"restore",
         Cmd::restore,
         {},
         O_YES,
         0,
         1,
         "[list|<checkpoint>]",
         "put the newest (or a named) checkpoint back as world.db; list shows them",
         true,
         "restore"},
        {"migrate",
         Cmd::migrate,
         {},
         0,
         0,
         0,
         "",
         "create the database (world.db) or bring its schema up to date",
         true,
         nullptr},
        {"dump-content",
         Cmd::dump_content,
         {},
         0,
         0,
         1,
         "[dir]",
         "write the templates, placed items and map as text files (default content/)",
         true,
         nullptr},
        {"load-content",
         Cmd::load_content,
         {},
         O_YES,
         0,
         1,
         "[dir]",
         "load the templates, placed items and map back from text files (default content/)",
         true,
         "load"},
        {"reload-content",
         Cmd::reload_content,
         {},
         O_YES | O_LOG,
         0,
         1,
         "[dir]",
         "load-content, then remove and populate: the NPCs and loose items are made again from the loaded templates "
         "(default content/)",
         true,
         "reload"},
        {"api",
         Cmd::api,
         {},
         0,
         1,
         1,
         "<path>",
         "print what the web API answers for <path> (status, who, top, char/<n>, ...) on this world",
         true,
         nullptr},
        {"players",
         Cmd::players,
         {},
         0,
         0,
         1,
         "[text]",
         "list the players: number, name, experience, 1 = online, last logout",
         false,
         nullptr},
        {"player", Cmd::player, {}, 0, 1, 1, "<number|name>", "print a player's whole record as TOML", false, nullptr},
        {"player-set",
         Cmd::player_set,
         {},
         0,
         1,
         1,
         "<number>",
         "change a player: fields as TOML from stdin (gold = 100)",
         false,
         nullptr},
        {"init",
         Cmd::init,
         {},
         O_FROM,
         1,
         1,
         "<dir>",
         "create a new world in <dir> from content/ (populated; and server.conf from the example)",
         false,
         nullptr},
        {"completion",
         Cmd::completion,
         {},
         0,
         1,
         1,
         "bash",
         "print a bash completion script (source <(merc-server completion bash))",
         false,
         nullptr},
        {"help", Cmd::help, {}, 0, 0, 1, "[command]", "show help", false, nullptr},
};

/* the old mode words, to point people at the new commands */
const struct {
    const char *old_word, *now;
} old_words[] = {
        {"console", "serve"}, {"pop", "populate"}, {"rem", "remove"}, {"light", "lights"}, {"skill", "skills"},
};

/* commands that are gone, and why */
const char *const GONE_CHARS = "the per-player backup (.tmp/<cn>.chdat) is gone: the world, players too, is saved "
                               "in world.db every few seconds; checkpoints and merc-server restore go back further";
const struct {
    const char *word, *why;
} gone_words[] = {
        {"load-chars", GONE_CHARS},
        {"save-chars", GONE_CHARS},
        {"load", GONE_CHARS},
        {"save", GONE_CHARS},
        {"export-dat", "the .dat files are gone: the world lives in world.db (merc-server dump-content writes its "
                       "content as text)"},
        {"import-dat", "old .dat worlds can no longer be brought in (the tag modernized-wirecompatible still can)"},
};

const Command *find_command(const char *name)
{
    for (const Command &c : commands) {
        if (strcmp(c.name, name) == 0) {
            return &c;
        }
    }
    return nullptr;
}

const Option *find_option(const std::string &name)
{
    for (const Option &o : options) {
        if (name == o.name) {
            return &o;
        }
    }
    return nullptr;
}

void print_version(void)
{
    printf("merc-server %d.%02d.%02d (Mercenaries of Astonia v2)\n", VERSION >> 16, (VERSION >> 8) & 255,
           VERSION & 255);
}

void print_options(unsigned mask)
{
    for (const Option &o : options) {
        if ((o.bit && (mask & o.bit)) || (!o.bit && mask == 0)) {
            printf("  --%-17s%s\n", o.name, o.help);
        }
    }
}

void usage(FILE *f)
{
    fprintf(f, "Usage: merc-server <command> [options]\n\nCommands:\n");
    for (const Command &c : commands) {
        fprintf(f, "  %-15s%s\n", c.name, c.summary);
    }
    fprintf(f, "\nOptions for every command:\n");
    if (f == stdout) {
        print_options(0);
    } else {
        fprintf(f, "  --data-dir DIR, --help, --version\n");
    }
    fprintf(f, "\n\"merc-server help <command>\" shows a command's options.\n");
}

void command_help(const Command &c)
{
    printf("Usage: merc-server %s%s%s%s\n\n%c%s.\n", c.name, c.opts ? " [options]" : "", *c.args ? " " : "", c.args,
           toupper((unsigned char)c.summary[0]), c.summary + 1);
    if (c.opts) {
        printf("\nOptions:\n");
        print_options(c.opts);
    }
    printf("  --%-17s%s\n", "data-dir", options[0].help);
    if (c.needs_stopped) {
        printf("\nRefuses to run while a server is running on the same world.\n");
    }
}

int usage_error(const char *fmt, const char *a, const char *b = "")
{
    fprintf(stderr, "merc-server: ");
    fprintf(stderr, fmt, a, b);
    fprintf(stderr, "\nRun \"merc-server help\" for the commands.\n");
    return 2;
}

bool parse_number(const std::string &s, long min, long max, long *out)
{
    char *end;
    long v;

    errno = 0;
    v = strtol(s.c_str(), &end, 0);
    if (s.empty() || *end || errno || v < min || v > max) {
        return false;
    }
    *out = v;
    return true;
}

/* bash completion, generated from the tables above */
void print_bash_completion(void)
{
    std::string cmds, cases;

    for (const Command &c : commands) {
        std::string opts;

        cmds += std::string(cmds.empty() ? "" : " ") + c.name;
        for (const Option &o : options) {
            if (o.bit && (c.opts & o.bit)) {
                opts += std::string(" --") + o.name;
            }
        }
        if (c.cmd == Cmd::restore) {
            opts += " list";
        } else if (c.cmd == Cmd::stop) {
            opts += " now cancel";
        } else if (c.cmd == Cmd::completion) {
            opts += " bash";
        }
        cases += std::string("\t\t") + c.name + ") opts=\"" + opts + "\";;\n";
    }
    printf("# bash completion for merc-server (generated by: merc-server completion bash)\n"
           "_merc_server()\n{\n"
           "\tlocal cur prev cmd i opts\n"
           "\tcur=\"${COMP_WORDS[COMP_CWORD]}\"\n"
           "\tprev=\"${COMP_WORDS[COMP_CWORD-1]}\"\n"
           "\tcase \"$prev\" in\n"
           "\t\t--data-dir|--from) COMPREPLY=($(compgen -d -- \"$cur\")); return;;\n"
           "\t\t--log-file|--script|--capture|--world-out|--hashes) COMPREPLY=($(compgen -f -- \"$cur\")); return;;\n"
           "\t\t--port|--ticks|--seed|--hash-every) return;;\n"
           "\tesac\n"
           "\tcmd=\"\"\n"
           "\tfor ((i = 1; i < COMP_CWORD; i++)); do\n"
           "\t\tcase \"${COMP_WORDS[i]}\" in\n"
           "\t\t\t--data-dir|--from|--log-file|--script|--capture|--world-out|--hashes|--port|--ticks|--seed|--hash-"
           "every) ((i++));;\n"
           "\t\t\t-*) ;;\n"
           "\t\t\t*) cmd=\"${COMP_WORDS[i]}\"; break;;\n"
           "\t\tesac\n"
           "\tdone\n"
           "\tif [[ -z \"$cmd\" ]]; then\n"
           "\t\tCOMPREPLY=($(compgen -W \"%s --data-dir --help --version\" -- \"$cur\"))\n"
           "\t\treturn\n"
           "\tfi\n"
           "\tcase \"$cmd\" in\n%s"
           "\t\t*) opts=\"\";;\n"
           "\tesac\n"
           "\tif [[ \"$cmd\" == help ]]; then opts=\"%s\"; fi\n"
           "\tif [[ \"$cmd\" == init && \"$cur\" != -* ]]; then COMPREPLY=($(compgen -d -- \"$cur\")); return; fi\n"
           "\tCOMPREPLY=($(compgen -W \"$opts --data-dir --help\" -- \"$cur\"))\n"
           "}\n"
           "complete -F _merc_server merc-server\n",
           cmds.c_str(), cases.c_str(), cmds.c_str());
}

} // namespace

/* the pid in server.pid if that process is still a merc-server, else 0 */
int running_server_pid(void)
{
    FILE *f = fopen("server.pid", "r");
    char comm[64] = "", path[64];
    int pid = 0;

    if (!f) {
        return 0;
    }
    if (fscanf(f, "%d", &pid) != 1 || pid <= 0) {
        pid = 0;
    }
    fclose(f);
    if (!pid || (kill(pid, 0) && errno != EPERM)) {
        return 0;
    }
    /* a stale file can name an unrelated process that got the same pid */
    snprintf(path, sizeof(path), "/proc/%d/comm", pid);
    f = fopen(path, "r");
    if (f) {
        if (!fgets(comm, sizeof(comm), f)) {
            comm[0] = 0;
        }
        fclose(f);
        comm[strcspn(comm, "\n")] = 0;
        if (strncmp(comm, "merc-server", 11) && strcmp(comm, "server")) {
            return 0;
        }
    }
    return pid;
}

/* the whole command line (main.cpp calls it; tests call it too) */
/* the words and options of the command line */
struct CommandLine {
    std::vector<std::string> args;
    std::string values[sizeof(options) / sizeof(options[0])];
    bool given[sizeof(options) / sizeof(options[0])] = {};
    unsigned used = 0;

    /* the value of option name, or none if it was not given */
    const std::string *opt(const char *name) const
    {
        const Option *o = find_option(name);
        return given[o - options] ? &values[o - options] : nullptr;
    }
    /* reads argv: -1 if it is fine, else the exit status (after the message) */
    int parse(int argc, char *argv[]);
};

int CommandLine::parse(int argc, char *argv[])
{
    int n;

    for (n = 1; n < argc; n++) {
        std::string a = argv[n], name, value;
        bool has_value = false;
        const Option *o;

        if (a.size() < 3 || a.compare(0, 2, "--")) {
            if (a == "-h") {
                a = "--help";
            } else {
                args.push_back(a);
                continue;
            }
        }
        name = a.substr(2);
        if (name.find('=') != std::string::npos) {
            value = name.substr(name.find('=') + 1);
            name = name.substr(0, name.find('='));
            has_value = true;
        }
        if (name == "foreground" || name == "daemon") {
            return usage_error("--%s is gone: serve always runs in the terminal with a console%s "
                               "(use tmux/screen or a service manager to keep it running)",
                               name.c_str(), "");
        }
        o = find_option(name);
        if (!o) {
            return usage_error("unknown option --%s", name.c_str());
        }
        if (o->takes_value && !has_value) {
            if (n + 1 >= argc) {
                return usage_error("--%s needs a value", o->name);
            }
            value = argv[++n];
        } else if (!o->takes_value && has_value) {
            return usage_error("--%s takes no value", o->name);
        }
        values[o - options] = value;
        given[o - options] = true;
        used |= o->bit;
    }
    return -1;
}

/* commands that rewrite the world ask first: -1 to go on, else the exit status */
static int ask_before_changing_the_world(const Command *c, const CommandLine &cl)
{
    const auto &args = cl.args;
    auto opt = [&](const char *name) {
        return cl.opt(name);
    };

    /* commands that rewrite the world ask first (restore list only lists) */
    if (c->confirm && !opt("yes") && !(c->cmd == Cmd::restore && args.size() > 1 && args[1] == "list")) {
        char cwd[PATH_MAX], answer[64] = "";

        if (!isatty(0)) {
            fprintf(stderr, "merc-server: %s changes the world; not on a terminal, so confirm it with --yes\n",
                    c->name);
            return 2;
        }
        printf("%c%s the world in %s? Type \"%s\" to confirm: ", toupper((unsigned char)c->name[0]), c->name + 1,
               getcwd(cwd, sizeof(cwd)) ? cwd : ".", c->confirm);
        fflush(stdout);
        if (!fgets(answer, sizeof(answer), stdin)) {
            answer[0] = 0;
        }
        answer[strcspn(answer, "\r\n")] = 0;
        if (strcmp(answer, c->confirm)) {
            printf("Not confirmed; nothing changed.\n");
            return 1;
        }
    }

    return -1;
}

/* runs the chosen command (the world is in this directory and checked) */
static int run_command(const Command *c, const CommandLine &cl, const char *log_file)
{
    const auto &args = cl.args;
    auto opt = [&](const char *name) {
        return cl.opt(name);
    };

    switch (c->cmd) {
    case Cmd::serve: {
        ServeOptions so;
        long port;
        const char *env = getenv("MERC_PORT");

        so.allow_dirty = opt("allow-dirty") != nullptr;
        so.restore_if_dirty = opt("restore-if-dirty") != nullptr;
        so.log_file = log_file;
        if (opt("port")) {
            if (!parse_number(*opt("port"), 1, 65535, &port)) {
                return usage_error("bad --port \"%s\"", opt("port")->c_str());
            }
            so.port = (int)port;
        } else if (env) {
            if (!parse_number(env, 1, 65535, &port)) {
                return usage_error("bad MERC_PORT \"%s\"", env);
            }
            so.port = (int)port;
        }
        return cmd_serve(so);
    }
    case Cmd::maintenance:
        return cmd_maintenance(c->job, log_file);
    case Cmd::simulate: {
        long ticks, seed, every = 100;
        SimOptions so;

        if (!opt("ticks") || !opt("seed")) {
            return usage_error("simulate needs --ticks and --seed%s", "");
        }
        if (!parse_number(*opt("ticks"), 0, LONG_MAX, &ticks)) {
            return usage_error("bad --ticks \"%s\"", opt("ticks")->c_str());
        }
        if (!parse_number(*opt("seed"), 0, UINT_MAX, &seed)) {
            return usage_error("bad --seed \"%s\"", opt("seed")->c_str());
        }
        if (opt("hash-every") && !parse_number(*opt("hash-every"), 1, LONG_MAX, &every)) {
            return usage_error("bad --hash-every \"%s\"", opt("hash-every")->c_str());
        }
        so.ticks = ticks;
        so.seed = (unsigned int)seed;
        so.script = opt("script") ? opt("script")->c_str() : nullptr;
        so.capture = opt("capture") ? opt("capture")->c_str() : nullptr;
        so.world_out = opt("world-out") ? opt("world-out")->c_str() : nullptr;
        so.hashes = opt("hashes") ? opt("hashes")->c_str() : nullptr;
        so.hash_every = every;
        so.log_file = log_file;
        return cmd_simulate(so);
    }
    case Cmd::reset_password:
        return cmd_reset_password(args[1].c_str());
    case Cmd::respawn:
        return cmd_respawn(args[1].c_str());
    case Cmd::attach:
        return cmd_attach();
    case Cmd::status:
        return cmd_status();
    case Cmd::stop: {
        std::string rest;

        for (size_t i = 1; i < args.size(); i++) {
            rest += (i > 1 ? " " : "") + args[i];
        }
        return cmd_stop(rest.c_str());
    }
    case Cmd::restore:
        return cmd_restore(args.size() > 1 ? args[1].c_str() : nullptr);
    case Cmd::migrate:
        return cmd_migrate();
    case Cmd::dump_content:
        return cmd_dump_content(args.size() > 1 ? args[1].c_str() : nullptr);
    case Cmd::load_content:
        return cmd_load_content(args.size() > 1 ? args[1].c_str() : nullptr);
    case Cmd::reload_content: {
        int status = cmd_load_content(args.size() > 1 ? args[1].c_str() : nullptr);

        if (!status) {
            status = cmd_maintenance(MaintJob::remove, log_file);
        }
        if (!status) {
            status = cmd_maintenance(MaintJob::populate, log_file);
        }
        return status;
    }
    case Cmd::players:
        return cmd_players(args.size() > 1 ? args[1].c_str() : "");
    case Cmd::player:
        return cmd_player(args[1].c_str());
    case Cmd::player_set:
        return cmd_player_set(args[1].c_str());
    case Cmd::api:
        return cmd_api(args[1].c_str());
    case Cmd::init: /* handled before the world checks */
    case Cmd::completion:
    case Cmd::help:
        break;
    }
    return 0;
}

int cli_main(int argc, char *argv[])
{
    CommandLine cl;
    const Command *c = nullptr;
    struct stat st;
    int status, pid;

    if ((status = cl.parse(argc, argv)) >= 0) {
        return status;
    }

    const auto &args = cl.args;
    const unsigned used = cl.used;
    auto opt = [&](const char *name) {
        return cl.opt(name);
    };

    if (opt("version")) {
        print_version();
        return 0;
    }
    if (args.empty()) {
        if (opt("help")) {
            usage(stdout);
            return 0;
        }
        usage(stderr);
        return 2;
    }

    c = find_command(args[0].c_str());
    if (!c) {
        for (const auto &w : old_words) {
            if (args[0] == w.old_word) {
                return usage_error("\"%s\" is now \"merc-server %s\"", w.old_word, w.now);
            }
        }
        for (const auto &w : gone_words) {
            if (args[0] == w.word) {
                return usage_error("\"%s\": %s", w.word, w.why);
            }
        }
        return usage_error("unknown command \"%s\"", args[0].c_str());
    }
    if (opt("help") || c->cmd == Cmd::help) {
        if (c->cmd == Cmd::help && args.size() > 1) {
            c = find_command(args[1].c_str());
            if (!c) {
                return usage_error("unknown command \"%s\"", args[1].c_str());
            }
        }
        if (c->cmd == Cmd::help) {
            usage(stdout);
        } else {
            command_help(*c);
        }
        return 0;
    }

    if (used & ~c->opts) {
        for (const Option &o : options) {
            if (o.bit & used & ~c->opts) {
                return usage_error("%s does not take --%s", c->name, o.name);
            }
        }
    }
    if ((int)args.size() - 1 < c->min_args || (int)args.size() - 1 > c->max_args) {
        return usage_error("usage: merc-server %s %s", c->name, c->args);
    }
    /* these need no world */
    if (c->cmd == Cmd::init) {
        return cmd_init(args[1].c_str(), opt("from") ? opt("from")->c_str() : nullptr);
    }
    if (c->cmd == Cmd::completion) {
        if (args[1] != "bash") {
            return usage_error("only bash completion is available, not \"%s\"", args[1].c_str());
        }
        print_bash_completion();
        return 0;
    }

    const char *data_dir = opt("data-dir") ? opt("data-dir")->c_str() : getenv("MERC_DATA_DIR");

    if (data_dir && *data_dir && chdir(data_dir)) {
        fprintf(stderr, "merc-server: data directory %s%s: %s\n", data_dir, opt("data-dir") ? "" : " (MERC_DATA_DIR)",
                strerror(errno));
        return 1;
    }
    app().config.load_quiet(); /* db_file */
    /* migrate makes one; restore can bring one back */
    if (c->cmd != Cmd::migrate && c->cmd != Cmd::restore && (stat(db_file(), &st) || !S_ISREG(st.st_mode))) {
        char cwd[PATH_MAX];

        fprintf(stderr,
                "merc-server: no world here: %s/%s does not exist (use --data-dir; merc-server init <dir> "
                "makes a new world)\n",
                getcwd(cwd, sizeof(cwd)) ? cwd : ".", db_file());
        return 1;
    }
    if (c->needs_stopped && (pid = running_server_pid())) {
        fprintf(stderr, "merc-server: a server (pid %d) is running on this world; stop it first\n", pid);
        return 1;
    }

    const char *log_file = opt("log-file") ? opt("log-file")->c_str() : nullptr;

    if ((status = ask_before_changing_the_world(c, cl)) >= 0) {
        return status;
    }

    return run_command(c, cl, log_file);
}
