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
 * merc-server reset-password / respawn (they replace the old `password`
 * and `respawn` programs: while a server runs they are sent to its
 * console, else done on world.db), players / player / player-set, init, migrate, api.
 */
#include <filesystem>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include <fcntl.h>
#include <strings.h>
#include <unistd.h>

#include "core/server.h"
#include "app/cli.h"
#include "core/world.h"
#include "app/app.h"
#include "storage/db/db.h"
#include "storage/db/db_schema.h"
#include "storage/db/world_db.h"
#include "storage/db/recipes_db.h"
#include "web/web_api.h"
#include "app/game.h"
#include "storage/storage.h"
#include "app/content_commands.h"
#include "storage/content_files.h"
#include "app/player_commands.h"
#include "Common/quote.h"
#include "app/console.h"
#include "core/helper.h"
#include "game/session/passwords.h"

/* new login keys for the player <name>, in the World (the server's, or
   the one the CLI command loaded) */
int admin_reset_password(const char *name, std::string &msg)
{
    char buf[200];

    for (Character c : Character::all()) {
        if (!c.is_player() || strcasecmp(c->name, name) != 0) {
            continue;
        }
        /* the old tool used random() unseeded, so every reset produced the same keys */
        if (!make_login_keys(c)) {
            msg = std::string("getentropy: ") + strerror(errno);
            return 1;
        }
        snprintf(buf, sizeof(buf), "Changed player %s (%d)'s password.", c->name, c.nr());
        msg = buf;
        return 0;
    }
    msg = std::string("no player named ") + name;
    return 1;
}

/* <number>: asks the server to reset (respawn) that NPC template;
   <text>: lists the templates whose name contains it. Works on the
   template and global arrays as mapped. */
int admin_respawn(const char *what, bool server_running, std::string &msg)
{
    char buf[200];
    int found = 0;

    msg.clear();
    if (!all_digits(what)) {
        for (CharTemplate x : CharTemplate::all()) {
            if (strstr(x->name, what)) {
                snprintf(buf, sizeof(buf), "%s%d: %s (class %d), %s%s", found ? "\n" : "", x.nr(), x->name,
                         x->monster_class, x.standing().c_str(), x.has(CF_RESPAWN) ? "" : ": does not respawn");
                msg += buf;
                found++;
            }
        }
        if (!found) {
            msg = std::string("no template name contains \"") + what + "\"";
            return 1;
        }
        return 0;
    }

    const CharTemplate x(atoi(what));

    if (!x.sane_used()) {
        msg = std::string("there is no template ") + what;
        return 1;
    }
    if (!x.has(CF_RESPAWN)) {
        /* reset_char() would ignore it */
        snprintf(buf, sizeof(buf), "template %d (%s) does not respawn", x.nr(), x->name);
        msg = buf;
        return 1;
    }

    globals()->reset_char = x.nr();
    snprintf(buf, sizeof(buf), "Template %d (%s) will be reset%s.", x.nr(), x->name,
             server_running ? "" : " when the server next runs");
    msg = buf;
    return 0;
}

/* the CLI commands below: with a server running on this world, the job
   goes to its console (it owns the world); else the world is loaded from
   world.db, changed and saved */
static bool loaded_world(void)
{
    app().config.load_quiet();
    if (!storage_select() || !storage().open()) {
        fprintf(stderr, "merc-server: cannot open the world\n");
        return false;
    }
    game().visibility.init(); /* taking somebody off the map asks who saw them */
    return true;
}

namespace {

/* an admin command that changes the world: through the running server's
   console when one runs, else on the world here, saved when done */
struct AdminCommand {
    /* its name on the console */
    const char *console_name;
    /* its work on the loaded world: 0 = done; msg is what the user is told */
    int (*work)(const char *arg, std::string &msg);
    int run(const char *arg) const;
    int run_here(const char *arg) const; /* no server runs */
};

int AdminCommand::run(const char *arg) const
{
    if (running_server_pid()) {
        const int answered = console_once(std::string(console_name) + " " + arg);

        if (answered < 0) {
            fprintf(stderr, "merc-server: the running server's console does not answer\n");
        }
        return answered == 0 ? 0 : 1;
    }
    return run_here(arg);
}

int AdminCommand::run_here(const char *arg) const
{
    std::string msg;
    int ret;

    if (!loaded_world()) {
        return 1;
    }
    ret = work(arg, msg);
    if (!storage().close() && ret == 0) {
        msg = "the change could not be saved";
        ret = 1;
    }
    fprintf(ret ? stderr : stdout, "%s%s\n", ret ? "merc-server: " : "", msg.c_str());
    return ret;
}

const AdminCommand reset_password_command{
        .console_name = "reset-password",
        .work = [](const char *name, std::string &msg) -> int { return admin_reset_password(name, msg); }};
const AdminCommand respawn_command{.console_name = "respawn", .work = [](const char *what, std::string &msg) -> int {
                                       return admin_respawn(what, false, msg);
                                   }};

const AdminCommand players_command{.console_name = "players", .work = players_list};
/* the directory is the last word: it may have spaces */
const AdminCommand load_content_command{
        .console_name = "load-content",
        .work = [](const char *dir, std::string &msg) -> int { return bring_in_content(dir, WorldIs::stopped, msg); }};
const AdminCommand player_command{.console_name = "player", .work = player_show};
const AdminCommand player_set_command{.console_name = "player-set", .work = player_set};

/* all of stdin */
std::string read_stdin(void)
{
    std::string out;
    char buf[4096];
    size_t n;

    while ((n = fread(buf, 1, sizeof(buf), stdin)) > 0) {
        out.append(buf, n);
    }
    return out;
}

} // namespace

int cmd_players(const char *text)
{
    return players_command.run(text);
}

int cmd_load_content(const char *dir)
{
    return load_content_command.run(dir ? dir : "");
}

int load_before_populate(const char *dir)
{
    return AdminCommand{
            .console_name = "load-content",
            .work = [](const char *d, std::string &msg) -> int { return bring_in_content(d, WorldIs::refilled, msg); }}
            .run_here(dir ? dir : "");
}

int cmd_player(const char *who)
{
    return player_command.run(who);
}

int cmd_player_set(const char *number)
{
    const std::string fields = read_stdin();

    return player_set_command.run(
            (std::string(number) + " " + quote_bytes((const unsigned char *)fields.data(), fields.size(), TOML_ESCAPE))
                    .c_str());
}

/* merc-server reset-password */
int cmd_reset_password(const char *name)
{
    return reset_password_command.run(name);
}

int cmd_respawn(const char *what)
{
    return respawn_command.run(what);
}

/* NPCs turn to an enemy who comes closer, and evil ones search graves: both were on in every world of the original. Its
   limit of 60 players and the reduced view under load were on too, and are left off on purpose */
void set_starting_switches(void)
{
    globals()->flags |= GF_CLOSEENEMY | GF_LOOTING;
}

/* merc-server init <dir> [--from <dir>]: a new world from a source tree
   (content/, data/badnames.txt and badwords.txt, deploy/server.conf.example;
   in an installed server they are beside content/; the sprites' names from
   sprites/ beside it or Resources/Sprites), by default the one
   merc-server is in: the content loaded into an empty world.db, then
   populated (every NPC template gets its respawn timer: the NPCs appear
   about ten seconds after the server starts) */
int cmd_init(const char *dest, const char *from)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::path src, dst = dest, back = fs::current_path(ec);
    int ret;

    if (from) {
        src = from;
    } else {
        src = fs::read_symlink("/proc/self/exe", ec).parent_path();
    }
    src = fs::absolute(src, ec);
    if (!fs::is_directory(src / "content", ec)) {
        fprintf(stderr, "merc-server: no content/ in %s; use --from <dir> (a source tree)\n", src.c_str());
        return 1;
    }
    if (sprites_folder(src / "content").empty()) {
        fprintf(stderr,
                "merc-server: no sprites for %s: neither %s nor Resources/Sprites of its source tree is there\n",
                (src / "content").c_str(), (src / "sprites").c_str());
        return 1;
    }
    if (fs::exists(dst / "world.db", ec)) {
        fprintf(stderr, "merc-server: %s already holds a world; not touching it\n", dst.c_str());
        return 1;
    }
    for (const char *d : {".save", ".tmp"}) {
        fs::create_directories(dst / d, ec);
        if (ec) {
            fprintf(stderr, "merc-server: cannot create %s: %s\n", (dst / d).c_str(), ec.message().c_str());
            return 1;
        }
    }
    printf("Creating a world in %s from %s/content\n", dst.c_str(), src.c_str());
    for (const char *f : {"badnames.txt", "badwords.txt", "server.conf.example"}) {
        for (const fs::path &from_file : {src / f, src / "data" / f, src / "deploy" / f}) {
            if (fs::is_regular_file(from_file, ec)) {
                fs::copy_file(from_file, dst / f, fs::copy_options::overwrite_existing, ec);
                break;
            }
        }
    }
    if (!fs::exists(dst / "server.conf", ec) && fs::is_regular_file(dst / "server.conf.example", ec)) {
        fs::copy_file(dst / "server.conf.example", dst / "server.conf", ec);
        fs::permissions(dst / "server.conf", fs::perms::owner_read | fs::perms::owner_write, ec);
    }

    fs::current_path(dst, ec);
    if (ec) {
        fprintf(stderr, "merc-server: %s: %s\n", dst.c_str(), ec.message().c_str());
        return 1;
    }
    ret = cmd_migrate();
    if (ret == 0) {
        ret = load_before_populate((src / "content").c_str());
    }
    if (ret == 0 && loaded_world()) {
        game().populator.populate();
        set_starting_switches();
        ret = storage().close() ? 0 : 1;
    } else if (ret == 0) {
        ret = 1;
    }
    fs::current_path(back, ec);
    if (ret) {
        fprintf(stderr, "merc-server: the new world in %s is incomplete; remove its world.db and try again\n",
                dst.c_str());
        return ret;
    }
    printf("Done. Start it with: merc-server --data-dir %s serve\n", dst.c_str());
    return 0;
}

/* opens world.db (creating it) and brings it up to date */
static bool open_db(Db &db, std::string &msg)
{
    app().config.load_quiet();
    if (!db.open(db_file(), true)) {
        msg = db.error();
        return false;
    }
    return db_migrate(db, msg);
}

/* merc-server migrate */
int cmd_migrate(void)
{
    Db db;
    std::string msg;

    if (!open_db(db, msg)) {
        fprintf(stderr, "merc-server: %s\n", msg.c_str());
        return 1;
    }
    printf("%s\n", msg.c_str());
    return 0;
}

/* merc-server api <path>[?key=value&...] */
int cmd_api(const char *path)
{
    std::string p = path, what = p.substr(0, p.find('?'));
    std::map<std::string, std::string> params;

    if (p.find('?') != std::string::npos) {
        std::string q = p.substr(p.find('?') + 1);
        size_t at = 0;

        while (at <= q.size()) {
            size_t amp = q.find('&', at), eq;
            std::string kv = q.substr(at, amp == std::string::npos ? std::string::npos : amp - at);

            if ((eq = kv.find('=')) != std::string::npos) {
                params[kv.substr(0, eq)] = kv.substr(eq + 1);
            }
            if (amp == std::string::npos) {
                break;
            }
            at = amp + 1;
        }
    }
    app().config.load_quiet();
    if (!storage_select() || !storage().open()) {
        fprintf(stderr, "merc-server: cannot open the world\n");
        return 1;
    }
    ApiReply r = web_api(what, params);
    storage().close();
    printf("%s\n", r.json.c_str());
    return r.status == 200 ? 0 : 1;
}
