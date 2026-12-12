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
 * console, else done on world.db), init, migrate, import-dat, api,
 * admin-user.
 */
#include <cctype>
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
#include <termios.h>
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
#include "web/admin/admin_users.h"
#include "app/game.h"
#include "storage/storage.h"
#include "app/content_commands.h"
#include "app/console.h"

/* new login keys for the player <name>, in the World (the server's, or
   the one the CLI command loaded) */
int admin_reset_password(const char *name, std::string &msg)
{
    unsigned int keys[2];
    char buf[200];
    int cn;

    for (cn = 1; cn < MAXCHARS; cn++) {
        if (Character(cn)->used && Character(cn).is_player() && strcasecmp(Character(cn)->name, name) == 0) {
            break;
        }
    }
    if (cn == MAXCHARS) {
        msg = std::string("no player named ") + name;
        return 1;
    }

    /* the old tool used random() unseeded, so every reset produced the same keys */
    if (getentropy(keys, sizeof(keys))) {
        msg = std::string("getentropy: ") + strerror(errno);
        return 1;
    }
    Character(cn)->pass1 = keys[0] & 0x7fffffff; /* same range as random() */
    Character(cn)->pass2 = keys[1] & 0x7fffffff;

    snprintf(buf, sizeof(buf), "Changed player %s (%d)'s password.", Character(cn)->name, cn);
    msg = buf;
    return 0;
}

static bool all_digits(const char *s)
{
    if (!*s) {
        return false;
    }
    for (; *s; s++) {
        if (!isdigit((unsigned char)*s)) {
            return false;
        }
    }
    return true;
}

/* <number>: asks the server to reset (respawn) that NPC template;
   <text>: lists the templates whose name contains it. Works on the
   template and global arrays as mapped. */
int admin_respawn(const char *what, bool server_running, std::string &msg)
{
    char buf[200];
    int n, found = 0;

    msg.clear();
    if (!all_digits(what)) {
        for (n = 0; n < MAXTCHARS; n++) {
            if (CharTemplate(n)->used && strstr(CharTemplate(n)->name, what)) {
                snprintf(buf, sizeof(buf), "%s%d: %s (class %d)%s", found ? "\n" : "", n, CharTemplate(n)->name,
                         CharTemplate(n)->monster_class,
                         (CharTemplate(n)->flags & CF_RESPAWN) ? "" : " - does not respawn");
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

    n = atoi(what);
    if (n < 1 || n >= MAXTCHARS || !CharTemplate(n)->used) {
        msg = std::string("there is no template ") + what;
        return 1;
    }
    if (!(CharTemplate(n)->flags & CF_RESPAWN)) {
        /* reset_char() would ignore it */
        snprintf(buf, sizeof(buf), "template %d (%s) does not respawn", n, CharTemplate(n)->name);
        msg = buf;
        return 1;
    }

    globals()->reset_char = n;
    snprintf(buf, sizeof(buf), "Template %d (%s) will be reset%s.", n, CharTemplate(n)->name,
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
    return true;
}

/* merc-server reset-password */
namespace {

/* an admin command that changes the world: through the running server's
   console when one runs, else on the world here, saved when done */
struct AdminCommand {
    /* its name on the console */
    const char *console_name;
    /* its work on the loaded world: 0 = done; msg is what the user is told */
    int (*work)(const char *arg, std::string &msg);
    int run(const char *arg) const;
};

int AdminCommand::run(const char *arg) const
{
    std::string msg;
    int ret;

    if (running_server_pid()) {
        return console_once(std::string(console_name) + " " + arg) ? 0 : 1;
    }
    if (!loaded_world()) {
        return 1;
    }
    ret = work(arg, msg);
    storage().close();
    fprintf(ret ? stderr : stdout, "%s%s\n", ret ? "merc-server: " : "", msg.c_str());
    return ret;
}

const AdminCommand reset_password_command{
        .console_name = "reset-password",
        .work = [](const char *name, std::string &msg) -> int { return admin_reset_password(name, msg); }};
const AdminCommand respawn_command{.console_name = "respawn", .work = [](const char *what, std::string &msg) -> int {
                                       return admin_respawn(what, false, msg);
                                   }};

} // namespace

int cmd_reset_password(const char *name)
{
    return reset_password_command.run(name);
}

int cmd_respawn(const char *what)
{
    return respawn_command.run(what);
}

/* merc-server init <dir> [--from <dir>]: a new world from a source tree
   (content/, data/badnames.txt and badwords.txt, deploy/server.conf.example;
   in an installed server they are beside content/), by default the one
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
        ret = cmd_load_content((src / "content").c_str());
    }
    if (ret == 0 && loaded_world()) {
        game().populator.populate();
        storage().close();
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

/* what the world holds: "N characters (M players), N items, N effects" */
static std::string world_counts(void)
{
    int chars = 0, players = 0, items = 0, effects = 0;

    for (int n = 1; n < MAXCHARS; n++) {
        if (Character(n)->used != USE_EMPTY) {
            chars++;
            players += Character(n).is_player() && !Character(n).is_body();
        }
    }
    for (int n = 1; n < MAXITEM; n++) {
        items += Item(n)->used != USE_EMPTY;
    }
    for (int n = 1; n < MAXEFFECT; n++) {
        effects += Effect(n)->used != USE_EMPTY;
    }
    return std::to_string(chars) + " characters (" + std::to_string(players) + " players), " + std::to_string(items) +
           " items, " + std::to_string(effects) + " effects, " + std::to_string(game().bans.size()) +
           " ban list places";
}

/* merc-server import-dat [dir]: an old world's seven .dat files (and
   banlist.dat next to the data directory, if any) replace the world in
   world.db. Also takes an old .dat checkpoint directory. */
int cmd_import_dat(const char *dir)
{
    Db db;
    std::string msg;
    bool ok;

    if (!open_db(db, msg)) {
        fprintf(stderr, "merc-server: %s\n", msg.c_str());
        return 1;
    }
    if (!game().world.read_image(dir)) {
        return 1;
    }
    globals()->flags &= ~GF_DIRTY; /* the database starts clean */
    WorldTables tables = world_tables();

    /* the recipes were never in the .dat files: keep the database's */
    if (RecipesTable(game().recipes).load_all(db, nullptr) < 0) {
        fprintf(stderr, "merc-server: cannot read the recipes: %s\n", db.error().c_str());
        game().world.close();
        return 1;
    }

    game().bans.read_old_file(); /* none = no bans */
    ok = world_db_save_all(db, tables, msg);
    if (ok) {
        msg = "stored in " + db.path() + " from " + dir + ": " + world_counts() +
              ", the templates, the map and the globals";
    }
    game().world.close();
    fprintf(ok ? stdout : stderr, "%s%s\n", ok ? "" : "merc-server: ", msg.c_str());
    return ok ? 0 : 1;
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

/* a password: typed twice on the terminal without echo, or one line from
   stdin when that isn't a terminal (scripts) */
static bool read_password(std::string &out)
{
    auto line = [](FILE *f, std::string &s) {
        char buf[256];

        if (!fgets(buf, sizeof(buf), f)) {
            return false;
        }
        s = buf;
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) {
            s.pop_back();
        }
        return true;
    };

    if (!isatty(0)) {
        return line(stdin, out);
    }
    struct termios old, quiet;
    std::string again;

    tcgetattr(0, &old);
    quiet = old;
    quiet.c_lflag &= ~(tcflag_t)ECHO;
    tcsetattr(0, TCSAFLUSH, &quiet);
    fprintf(stderr, "Password: ");
    bool ok = line(stdin, out);
    fprintf(stderr, "\nAgain: ");
    ok = ok && line(stdin, again);
    fprintf(stderr, "\n");
    tcsetattr(0, TCSAFLUSH, &old);
    if (ok && out != again) {
        fprintf(stderr, "merc-server: the two passwords differ\n");
        return false;
    }
    return ok;
}

/* merc-server admin-user ... */
int cmd_admin_user(const std::vector<std::string> &args)
{
    Db db;
    std::string msg, err, password;
    const std::string what = args.size() > 1 ? args[1] : "list";
    auto need = [&](size_t n) {
        if (args.size() != n) {
            fprintf(stderr, "merc-server: usage: admin-user list | add <name> <role> | passwd <name> | role <name> "
                            "<role> | remove <name>\n");
            return false;
        }
        return true;
    };

    if (!open_db(db, msg)) {
        fprintf(stderr, "merc-server: %s\n", msg.c_str());
        return 1;
    }
    if (what == "list" && need(2)) {
        std::vector<AdminUser> all = admin_user_list(db);

        if (all.empty()) {
            printf("No admin accounts yet (merc-server admin-user add <name> admin).\n");
        }
        for (const AdminUser &u : all) {
            printf("%-20s %-10s created %s, last login %s\n", u.name.c_str(), u.role.c_str(), u.created.c_str(),
                   u.last_login.empty() ? "never" : u.last_login.c_str());
        }
        return 0;
    }
    bool ok;
    if (what == "add" && need(4)) {
        ok = read_password(password) && admin_user_add(db, args[2], args[3], password, err);
        msg = "Account " + args[2] + " (" + args[3] + ") added.";
    } else if (what == "passwd" && need(3)) {
        ok = read_password(password) && admin_user_password(db, args[2], password, err);
        msg = "Password of " + args[2] + " changed.";
    } else if (what == "role" && need(4)) {
        ok = admin_user_role(db, args[2], args[3], err);
        msg = args[2] + " is now " + args[3] + ".";
    } else if (what == "remove" && need(3)) {
        ok = admin_user_remove(db, args[2], err);
        msg = "Account " + args[2] + " removed.";
    } else {
        if (what != "list" && what != "add" && what != "passwd" && what != "role" && what != "remove") {
            need(0);
        }
        return 2;
    }
    if (!ok) {
        if (!err.empty()) {
            fprintf(stderr, "merc-server: %s\n", err.c_str());
        }
        return 1;
    }
    audit_write(db, "(console)", "admin-user " + what, args[2], "", what == "role" ? args[3] : "");
    printf("%s\n", msg.c_str());
    return 0;
}
