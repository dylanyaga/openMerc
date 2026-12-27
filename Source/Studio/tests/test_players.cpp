/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The Players workspace, against a merc-server that a few lines of shell stand in for. */
#include "sitting.h"

#include "Common/login_file.h"
#include "app/player_panel.h"

namespace {

/* a merc-server that knows two players and writes down what it is asked */
struct FakeServer {
    Scratch dir{"studio-players"};

    FakeServer()
    {
        dir.write("merc-server", "cd \"$(dirname \"$0\")\"; echo \"$*\" >> asked\n"
                                 "case $3 in\n"
                                 "players) printf '5\\tAnn\\t5000\\t1\\t0\\n9\\tZed\\t10\\t0\\t86400\\n';;\n"
                                 "player) [ $4 = 5 ] || { echo 'loading' >&2; echo 'merc-server: no such player' >&2; "
                                 "exit 1; }; cat record;;\n"
                                 "player-set) cat > fields; echo 'changed gold of Ann (5)';;\n"
                                 "reset-password) echo \"Changed player $4 (5)'s password.\";;\n"
                                 "esac\n");
        dir.write("record",
                  "used = 2\nname = \"Ann\"\npass1 = 11\npass2 = 22\ntemp = 24\npoints_tot = 5000\ngold = 30\n"
                  "x = 512\n");
    }
    std::string text(const char *file) const
    {
        std::ifstream in(dir.dir / file);
        std::stringstream s;

        s << in.rdbuf();
        return s.str();
    }
};

struct AtPlayers : Sitting {
    FakeServer fake;

    AtPlayers() : Sitting(Workspace::Recipes)
    {
        desk->server.program = "/bin/sh " + (fake.dir.dir / "merc-server").string();
        desk->server.world = "/some/world";
        desk->enter(Workspace::Players);
        wait();
    }
    /* until the server has answered everything */
    void wait()
    {
        screen->frame();
        for (int n = 0; desk->server.busy() && n < 2000; n++) {
            SDL_Delay(1);
            screen->frame();
        }
        REQUIRE_FALSE(desk->server.busy());
        screen->frame();
    }
};

} // namespace

TEST_CASE("players: the lines of the list, and what does not fit is left out")
{
    const std::vector<PlayerRow> r = player_rows("5\tAnn B\t100\t1\t0\nrubbish\n\n9\tZed\t10\t0\t86400\n");

    REQUIRE(r.size() == 2);
    CHECK(r[0].name == "Ann B");
    CHECK(r[0].online);
    CHECK(r[1].number == 9);
    CHECK(r[1].last_logout == 86400);
}

TEST_CASE("players: a sprite is asked for and sent by its name")
{
    const TomlTable base = record("sprite = 4\nsprite_override = 5\n");
    TomlTable form = base;
    PlayerUi ui;
    MapData map;
    ServerTool server;

    table_set(form, "sprite", int_value(9));
    table_set(form, "sprite_override", int_value(0));
    CHECK(player_changes(form, base, plain_ids()) == "sprite = \"things/s9\"\nsprite_override = \"\"\n");

    ui.selected = 7;
    player_answer(map, plain_ids(), ui, server, {{"player", "7"}, 0, "name = \"Ann\"\nsprite = \"things/s9\"\n"});
    CHECK(table_int(ui.form, "sprite") == 9);
    CHECK(ui.note.empty());
    player_answer(map, plain_ids(), ui, server, {{"player", "7"}, 0, "name = \"Ann\"\nsprite = \"things/gone\"\n"});
    CHECK(ui.note == "Cannot read the server's answer: line 2: sprite: there is no sprite things/gone");
    CHECK(ui.note_bad);
    CHECK(ui.record.empty());
}

TEST_CASE("players: only what was changed is sent, a zero too")
{
    const TomlTable base = record("gold = 30\nname = \"Ann\"\nluck = 5\n");
    TomlTable form = base;

    CHECK(player_changes(form, base, plain_ids()).empty());
    table_set(form, "gold", int_value(0));
    table_set(form, "name", string_value("An \"A\""));
    CHECK(player_changes(form, base, plain_ids()) == "gold = 0\nname = \"An \\\"A\\\"\"\n");
}

TEST_CASE("the server's program may be a command with arguments")
{
    CHECK(ServerTool::words("/srv/merc-server") == std::vector<std::string>{"/srv/merc-server"});
    CHECK(ServerTool::words("ssh  me@host \"/my games/merc-server\"") ==
          std::vector<std::string>{"ssh", "me@host", "/my games/merc-server"});
    CHECK(ServerTool::words("").empty());
}

TEST_CASE("a player is chosen, changed and told to the server")
{
    AtPlayers s;

    CHECK(s.screen->shows("2 of 2 players"));
    CHECK(s.screen->shows("Online"));
    CHECK(s.screen->shows("1970-01-02"));
    s.screen->click("Ann");
    s.wait();
    CHECK(s.screen->shows("Player 5, online"));
    CHECK(table_int(s.desk->players.form, "gold") == 30);
    CHECK(table_find(s.desk->players.form, "luck"));    /* a zero field is there to be set */
    CHECK_FALSE(table_find(s.desk->players.form, "x")); /* where they stand is the world's */
    table_set(s.desk->players.form, "gold", int_value(99));
    s.screen->frame();
    s.screen->click("Apply");
    s.wait();
    CHECK(s.fake.text("fields") == "gold = 99\n");
    CHECK(s.fake.text("asked").find("--data-dir /some/world player-set 5\n") != std::string::npos);
    CHECK(s.screen->shows("changed gold of Ann (5)"));
    CHECK(table_int(s.desk->players.form, "gold") == 30); /* as the server has it now */
    CHECK_FALSE(s.desk->editor.history.dirty());          /* nothing of it is Studio's to save */
}

TEST_CASE("what the server refuses is shown")
{
    AtPlayers s;

    s.screen->click("Zed");
    s.wait();
    CHECK(s.screen->shows("merc-server: no such player"));
    CHECK_FALSE(s.screen->shows("loading"));
    s.desk->server.program = "/nowhere/merc-server";
    s.screen->click("Refresh list");
    s.wait();
    CHECK(s.desk->players.note_bad);
    CHECK(s.desk->players.rows.size() == 2); /* the old list stays */
}

TEST_CASE("a server too old for the question is told from a world without players")
{
    AtPlayers s;

    s.fake.dir.write("merc-server", "echo 'Unknown command \"players\" (type help).'\n");
    s.screen->click("Refresh list");
    s.wait();
    CHECK(s.screen->shows("restart it"));
    s.fake.dir.write("merc-server", "echo\n");
    s.screen->click("Refresh list");
    s.wait();
    CHECK(s.screen->shows("0 of 0 players"));
    CHECK(s.desk->players.note.empty());
}

TEST_CASE("the login file and new keys")
{
    AtPlayers s;

    s.screen->click("Ann");
    s.wait();
    const std::string path = (s.fake.dir.dir / "Ann.moa").string();
    const char *const list[] = {path.c_str(), nullptr};

    FileDialog::done(s.desk->players.save_dialog.new_ticket(), list, 0);
    s.screen->frame();
    CHECK(s.fake.text("Ann.moa") == login_file(5, 11, 22, "Ann", 24));
    s.screen->click("New login keys...");
    CHECK(s.fake.text("asked").find("reset-password") == std::string::npos); /* it asks first */
    s.screen->click("Create new keys");
    s.wait();
    CHECK(s.fake.text("asked").find("reset-password Ann") != std::string::npos);
}
