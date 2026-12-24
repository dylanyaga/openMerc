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
#include "core/helper.h"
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

const Option *find_option(const std::string &name)
{
    for (const Option &o : options) {
        if (name == o.name) {
            return &o;
        }
    }
    return nullptr;
}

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
    /* the n-th word after the command, or none */
    const char *arg(size_t n) const
    {
        return n < args.size() ? args[n].c_str() : nullptr;
    }
    /* the option's value as a C string, or none */
    const char *text(const char *name) const
    {
        const std::string *v = opt(name);
        return v ? v->c_str() : nullptr;
    }
    /* reads argv: -1 if it is fine, else the exit status (after the message) */
    int parse(int argc, char *argv[]);
};

/* one command: what the usage says of it, what it takes and what it does */
struct Command {
    enum class World {
        here,  /* this directory has to hold one */
        maybe, /* it can make one, or bring one back */
        none   /* it does not look at it */
    };

    const char *name, *args = "", *summary;
    int (*run)(const CommandLine &cl);
    unsigned opts = 0;
    int min_args = 0, max_args = 0;
    World world = World::here;
    bool needs_stopped = false;    /* refuse while a server runs on this world */
    const char *confirm = nullptr; /* word to type before it changes the world (--yes skips) */
    const char *looks = nullptr;   /* with this word it only looks: no confirmation */
    const char *words = "";        /* what the shell offers after it */
};

const Command *find_command(const char *name);
void usage(FILE *f);
void command_help(const Command &c);
void print_bash_completion(void);
int usage_error(const char *fmt, const char *a, const char *b = "");
bool parse_number(const std::string &s, long min, long max, long *out);

int run_serve(const CommandLine &cl)
{
    ServeOptions so;
    long port;
    const char *env = getenv("MERC_PORT");

    so.allow_dirty = cl.opt("allow-dirty") != nullptr;
    so.restore_if_dirty = cl.opt("restore-if-dirty") != nullptr;
    so.log_file = cl.text("log-file");
    if (cl.opt("port")) {
        if (!parse_number(*cl.opt("port"), 1, 65535, &port)) {
            return usage_error("bad --port \"%s\"", cl.text("port"));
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

int run_simulate(const CommandLine &cl)
{
    long ticks, seed, every = 100;
    SimOptions so;

    if (!cl.opt("ticks") || !cl.opt("seed")) {
        return usage_error("simulate needs --ticks and --seed%s", "");
    }
    if (!parse_number(*cl.opt("ticks"), 0, LONG_MAX, &ticks)) {
        return usage_error("bad --ticks \"%s\"", cl.text("ticks"));
    }
    if (!parse_number(*cl.opt("seed"), 0, UINT_MAX, &seed)) {
        return usage_error("bad --seed \"%s\"", cl.text("seed"));
    }
    if (cl.opt("hash-every") && !parse_number(*cl.opt("hash-every"), 1, LONG_MAX, &every)) {
        return usage_error("bad --hash-every \"%s\"", cl.text("hash-every"));
    }
    so.ticks = ticks;
    so.seed = (unsigned int)seed;
    so.script = cl.text("script");
    so.capture = cl.text("capture");
    so.world_out = cl.text("world-out");
    so.hashes = cl.text("hashes");
    so.hash_every = every;
    so.log_file = cl.text("log-file");
    return cmd_simulate(so);
}

template <MaintJob job> int run_maintenance(const CommandLine &cl)
{
    return cmd_maintenance(job, cl.text("log-file"));
}

int run_reload(const CommandLine &cl)
{
    int status = load_before_populate(cl.arg(1));

    if (!status) {
        status = run_maintenance<MaintJob::remove>(cl);
    }
    return status ? status : run_maintenance<MaintJob::populate>(cl);
}

int run_stop(const CommandLine &cl)
{
    std::string rest;

    for (size_t i = 1; i < cl.args.size(); i++) {
        rest += (i > 1 ? " " : "") + cl.args[i];
    }
    return cmd_stop(rest.c_str());
}

int run_completion(const CommandLine &cl)
{
    if (cl.args[1] != "bash") {
        return usage_error("only bash completion is available, not \"%s\"", cl.arg(1));
    }
    print_bash_completion();
    return 0;
}

int run_help(const CommandLine &cl)
{
    const Command *c = cl.arg(1) ? find_command(cl.arg(1)) : nullptr;

    if (cl.arg(1) && !c) {
        return usage_error("unknown command \"%s\"", cl.arg(1));
    }
    if (!c || c->run == run_help) {
        usage(stdout);
    } else {
        command_help(*c);
    }
    return 0;
}

const Command commands[] = {
        {.name = "serve",
         .summary = "run the game server in this terminal, with a console (type help)",
         .run = run_serve,
         .opts = O_PORT | O_ALLOW_DIRTY | O_RESTORE_DIRTY | O_LOG,
         .needs_stopped = true},
        {.name = "populate",
         .summary = "create the NPCs (and their items) of all templates",
         .run = run_maintenance<MaintJob::populate>,
         .opts = O_LOG | O_YES,
         .needs_stopped = true,
         .confirm = "populate"},
        {.name = "remove",
         .summary = "remove the NPCs and loose items; the players, their corpses and what they carry stay (then: "
                    "populate)",
         .run = run_maintenance<MaintJob::remove>,
         .opts = O_LOG | O_YES,
         .needs_stopped = true,
         .confirm = "remove"},
        {.name = "wipe",
         .summary = "empty the world: all characters (players too), items and statistics",
         .run = run_maintenance<MaintJob::wipe>,
         .opts = O_LOG | O_YES,
         .needs_stopped = true,
         .confirm = "wipe"},
        {.name = "lights",
         .summary = "recompute the light map",
         .run = run_maintenance<MaintJob::lights>,
         .opts = O_LOG,
         .needs_stopped = true},
        {.name = "skills",
         .summary = "bring players' skills in line with their templates",
         .run = run_maintenance<MaintJob::skills>,
         .opts = O_LOG,
         .needs_stopped = true},
        {.name = "simulate",
         .summary = "run the game without network, deterministically (on a copy of the world!)",
         .run = run_simulate,
         .opts = O_TICKS | O_SEED | O_SCRIPT | O_CAPTURE | O_WORLD_OUT | O_HASHES | O_LOG,
         .needs_stopped = true},
        {.name = "reset-password",
         .args = "<player>",
         .summary = "give a player new login keys (their login file stops working)",
         .run = [](const CommandLine &cl) { return cmd_reset_password(cl.arg(1)); },
         .min_args = 1,
         .max_args = 1},
        {.name = "respawn",
         .args = "<template-number|name>",
         .summary = "reset an NPC template now, or list the templates matching a name",
         .run = [](const CommandLine &cl) { return cmd_respawn(cl.arg(1)); },
         .min_args = 1,
         .max_args = 1},
        {.name = "attach",
         .summary = "the console of the server running here (detach leaves it running)",
         .run = [](const CommandLine &) { return cmd_attach(); }},
        {.name = "status",
         .summary = "is a server running here: its stats, the last checkpoint (exit 3 = not running)",
         .run = [](const CommandLine &) { return cmd_status(); }},
        {.name = "stop",
         .args = "[now | <minutes> [reason] | cancel]",
         .summary = "shut the server down (now: wait until it is down) or plan a shutdown",
         .run = run_stop,
         .max_args = 20,
         .words = " now cancel"},
        {.name = "restore",
         .args = "[list|<checkpoint>]",
         .summary = "put the newest (or a named) checkpoint back as world.db; list shows them",
         .run = [](const CommandLine &cl) { return cmd_restore(cl.arg(1)); },
         .opts = O_YES,
         .max_args = 1,
         .world = Command::World::maybe,
         .needs_stopped = true,
         .confirm = "restore",
         .looks = "list",
         .words = " list"},
        {.name = "migrate",
         .summary = "create the database (world.db) or bring its schema up to date",
         .run = [](const CommandLine &) { return cmd_migrate(); },
         .world = Command::World::maybe,
         .needs_stopped = true},
        {.name = "dump-content",
         .args = "[dir]",
         .summary = "write the templates, placed items and map as text files (default content/)",
         .run = [](const CommandLine &cl) { return cmd_dump_content(cl.arg(1)); },
         .max_args = 1,
         .needs_stopped = true},
        {.name = "load-content",
         .args = "[dir]",
         .summary = "load the templates, placed items and map back from text files (default content/), into a running "
                    "server too",
         .run = [](const CommandLine &cl) { return cmd_load_content(cl.arg(1)); },
         .opts = O_YES,
         .max_args = 1,
         .confirm = "load"},
        {.name = "reload-content",
         .args = "[dir]",
         .summary = "load-content, then remove and populate: the NPCs and loose items are made again from the loaded "
                    "templates (default content/)",
         .run = run_reload,
         .opts = O_YES | O_LOG,
         .max_args = 1,
         .needs_stopped = true,
         .confirm = "reload"},
        {.name = "api",
         .args = "<path>",
         .summary = "print what the web API answers for <path> (status, who, top, char/<n>, ...) on this world",
         .run = [](const CommandLine &cl) { return cmd_api(cl.arg(1)); },
         .min_args = 1,
         .max_args = 1,
         .needs_stopped = true},
        {.name = "players",
         .args = "[text]",
         .summary = "list the players: number, name, experience, 1 = online, last logout",
         .run = [](const CommandLine &cl) { return cmd_players(cl.arg(1) ? cl.arg(1) : ""); },
         .max_args = 1},
        {.name = "player",
         .args = "<number|name>",
         .summary = "print a player's whole record as TOML",
         .run = [](const CommandLine &cl) { return cmd_player(cl.arg(1)); },
         .min_args = 1,
         .max_args = 1},
        {.name = "player-set",
         .args = "<number>",
         .summary = "change a player: fields as TOML from stdin (gold = 100)",
         .run = [](const CommandLine &cl) { return cmd_player_set(cl.arg(1)); },
         .min_args = 1,
         .max_args = 1},
        {.name = "init",
         .args = "<dir>",
         .summary = "create a new world in <dir> from content/ (populated; and server.conf from the example)",
         .run = [](const CommandLine &cl) { return cmd_init(cl.arg(1), cl.text("from")); },
         .opts = O_FROM,
         .min_args = 1,
         .max_args = 1,
         .world = Command::World::none},
        {.name = "completion",
         .args = "bash",
         .summary = "print a bash completion script (source <(merc-server completion bash))",
         .run = run_completion,
         .min_args = 1,
         .max_args = 1,
         .world = Command::World::none,
         .words = " bash"},
        {.name = "help",
         .args = "[command]",
         .summary = "show help",
         .run = run_help,
         .max_args = 1,
         .world = Command::World::none},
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

int usage_error(const char *fmt, const char *a, const char *b)
{
    fprintf(stderr, "merc-server: ");
    fprintf(stderr, "%s", filled(fmt, {a, b}).c_str());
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
        opts += c.words;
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
    const bool only_looks = c->looks && cl.arg(1) && !strcmp(cl.arg(1), c->looks);

    if (c->confirm && !cl.opt("yes") && !only_looks) {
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
    if (opt("help")) {
        command_help(*c);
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
    if (c->world == Command::World::none) {
        return c->run(cl);
    }

    const char *data_dir = opt("data-dir") ? opt("data-dir")->c_str() : getenv("MERC_DATA_DIR");

    if (data_dir && *data_dir && chdir(data_dir)) {
        fprintf(stderr, "merc-server: data directory %s%s: %s\n", data_dir, opt("data-dir") ? "" : " (MERC_DATA_DIR)",
                strerror(errno));
        return 1;
    }
    app().config.load_quiet(); /* db_file */
    if (c->world == Command::World::here && (stat(db_file(), &st) || !S_ISREG(st.st_mode))) {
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

    if ((status = ask_before_changing_the_world(c, cl)) >= 0) {
        return status;
    }

    return c->run(cl);
}
