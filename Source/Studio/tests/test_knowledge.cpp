/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What the NPCs know: the files, undo and saving, what is said about what the server would refuse, and the Dialogue
   workspace. */
#include "sitting.h"
#include "Common/knowledge_talk.h"
#include "world/knowledge.h"
#include "world/map_check.h"
#include "world/npc_kinds.h"

namespace {

bool has_line(const std::vector<std::string> &lines, const std::string &part)
{
    return std::any_of(lines.begin(), lines.end(),
                       [&part](const std::string &s) { return s.find(part) != std::string::npos; });
}

/* the village's knowledge on disk, so that a save has something to compare with */
struct Folder {
    Scratch s{"studio-test-knowledge"};
    MapData map;
    Editor ed{map};

    Folder()
    {
        village(map);
        ed.reset();
        fs::create_directories(s.dir / "map");
        fs::create_directories(s.dir / "knowledge");
        for (const auto &[file, text] : knowledge_files(map.knowledge, knowledge_names(map))) {
            std::ofstream(s.dir / "knowledge" / (file + ".toml")) << text;
        }
    }
    int save()
    {
        std::string err;
        int written = 0;

        REQUIRE_MESSAGE(ed.history.save(s.dir.string(), plain_ids(), err, written), err);
        return written;
    }
    Knowledge on_disk() const
    {
        Knowledge out;
        std::string err;

        REQUIRE_MESSAGE(load_knowledge(s.dir / "knowledge", out, err), err);
        return out;
    }
    bool has_file(const char *name) const
    {
        return fs::exists(s.dir / "knowledge" / name);
    }
    const std::string &held() const
    {
        return ed.history.held_back();
    }
};

} // namespace

TEST_CASE("knowledge: the game's own has nothing wrong and is written as it was read")
{
    MapData map;
    std::string err;

    REQUIRE_MESSAGE(map.load(CONTENT, real_ids(), err), err);
    CHECK_FALSE(map.knowledge.topics.empty());
    CHECK(knowledge_problems(map.knowledge, knowledge_names(map)).empty());
    for (const auto &[file, text] : knowledge_files(map.knowledge, knowledge_names(map))) {
        CHECK(slurp(fs::path(CONTENT) / "knowledge" / (file + ".toml")) == text);
    }
}

TEST_CASE("knowledge: only the file that changed is written, and an edit can be undone")
{
    Folder f;
    const Knowledge before = f.map.knowledge;
    Knowledge k = before;

    k.topics[1].answers[0].text = "On the hill.";
    f.ed.put_knowledge(k);
    CHECK(f.ed.history.dirty());
    CHECK(f.ed.history.unsaved_files() == std::vector<std::string>{"Knowledge 0004-village"});
    CHECK(f.save() == 1);
    CHECK_FALSE(f.ed.history.dirty());
    CHECK(f.on_disk() == k);
    f.ed.history.undo();
    CHECK(f.map.knowledge == before);
    CHECK(f.save() == 1);
    CHECK(f.on_disk() == before);
}

TEST_CASE("knowledge: a topic with another name has another file, a deleted one has none")
{
    Folder f;
    Knowledge k = f.map.knowledge;

    k.topics[1].name = "Hills";
    f.ed.put_knowledge(k);
    CHECK(f.save() == 1);
    CHECK(f.has_file("0004-hills.toml"));
    CHECK_FALSE(f.has_file("0004-village.toml"));
    k.topics.pop_back();
    f.ed.put_knowledge(k);
    CHECK(has_line(f.ed.history.unsaved_files(), "Knowledge removed 0004-hills"));
    CHECK(f.save() == 1);
    CHECK_FALSE(f.has_file("0004-hills.toml"));
}

TEST_CASE("knowledge: a file the server would refuse is not saved, the others are")
{
    Folder f;
    const Knowledge before = f.map.knowledge;
    Knowledge k = before;

    k.topics[0].answers[0].text = "Good day, %s!";
    k.topics[1].answers[0].words.clear();
    k.topics.push_back({5, "", {}});
    f.ed.put_knowledge(k);
    CHECK(f.save() == 1);
    CHECK(f.held().find("knowledge 0004-village: ") != std::string::npos);
    CHECK(f.held().find("knowledge 0005") != std::string::npos);
    CHECK(f.ed.history.dirty());
    CHECK(f.on_disk().topics.size() == 2);
    CHECK(f.on_disk().topics[0] == k.topics[0]);
    CHECK(f.on_disk().topics[1] == before.topics[1]);
    /* put right, it is saved too */
    k.topics[1].answers[0].words = {"!bank"};
    k.topics.pop_back();
    f.ed.put_knowledge(k);
    CHECK(f.save() == 1);
    CHECK(f.held().empty());
    CHECK_FALSE(f.ed.history.dirty());
    CHECK(f.on_disk() == k);
}

TEST_CASE("knowledge: words an unchanged answer needs cannot be saved as words that are not read")
{
    Folder f;
    const Knowledge before = f.map.knowledge;
    Knowledge k = before;

    k.ignored.push_back("bank");
    f.ed.put_knowledge(k);
    CHECK(f.save() == 0);
    CHECK(f.held().find("knowledge words: 0004-village: ") != std::string::npos);
    CHECK(f.on_disk() == before);
}

TEST_CASE("knowledge: an answer only a gone NPC has is still read, and the check of the map names it")
{
    Folder f;
    Knowledge k = f.map.knowledge;

    CHECK(check_map(f.map, nullptr).empty());
    k.topics[1].answers[0].npc = 1024;
    f.ed.put_knowledge(k);
    f.save();
    CHECK(has_line(character_users(f.map, 1024), "topic 4 (Village)"));
    f.map.npcs[(size_t)f.map.npc_index(1024)].deleted = true;
    CHECK(f.on_disk() == k);
    std::vector<std::string> found;

    for (const MapIssue &i : check_map(f.map, nullptr)) {
        found.push_back(i.text);
    }
    CHECK(has_line(found, "Knowledge 0004-village: answers, row 1: there is no character template 1024"));
}

TEST_CASE("knowledge: a file that is none is an error that names it")
{
    Folder f;
    Knowledge out;
    std::string err;

    std::ofstream(f.s.dir / "knowledge" / "0009-x.toml") << "name = 5\n";
    CHECK_FALSE(load_knowledge(f.s.dir / "knowledge", out, err));
    CHECK(err.find("0009-x.toml") != std::string::npos);
}

TEST_CASE("knowledge: an answer's words are shown as two lists and put together again")
{
    KnowledgeAnswer a;

    set_words(a, "Where  bank", "old ? $ !");
    CHECK(a.words == std::vector<std::string>{"!where", "!bank", "?old", "?", "$", "!"});
    CHECK(needed_words(a) == "where bank");
    CHECK(other_words(a) == "old ? $ !");
}

TEST_CASE("knowledge: a new topic never gets a riddler's number")
{
    Knowledge k;

    CHECK(free_topic_number(k) == 1);
    for (int n = 0; n < RIDDLER_FIRST; n++) {
        k.topics.push_back({n, "x", {}});
    }
    CHECK(free_topic_number(k) == RIDDLER_FIRST + RIDDLER_COUNT);
}

TEST_CASE("the Dialogue workspace: an answer is edited and undone")
{
    Sitting s(Workspace::Dialogue);
    KnowledgeUi &ui = s.picks().dialogue;
    const Knowledge &k = s.map().knowledge;

    CHECK(s.screen->shows("What every NPC can answer"));
    s.screen->click("4"); /* the topic's row */
    s.screen->frame();
    CHECK(ui.chosen == 4);
    s.screen->type("##needed", "Where shop");
    CHECK(k.topics[1].answers[0].words == std::vector<std::string>{"!where", "!shop", "?"});
    s.screen->type("##others", "big ?");
    CHECK(k.topics[1].answers[0].words == std::vector<std::string>{"!where", "!shop", "?big", "?"});
    s.screen->type("##level", "7");
    CHECK(k.topics[1].answers[0].level == 7);
    s.screen->click("Down");
    s.screen->frame();
    CHECK(k.topics[1].answers[1].level == 7);
    s.desk->editor.history.undo();
    s.screen->frame();
    CHECK(k.topics[1].answers[0].level == 7);
    CHECK(ui.form == k); /* the form follows */
}

TEST_CASE("the Dialogue workspace: a new topic says what it needs, and is deleted again")
{
    Sitting s(Workspace::Dialogue);
    const Knowledge &k = s.map().knowledge;

    s.screen->click("New topic");
    s.screen->frame();
    REQUIRE(k.topics.size() == 3);
    CHECK(k.topics[1].number == 1); /* in its place */
    CHECK(s.picks().dialogue.chosen == 1);
    CHECK(s.screen->shows("Nobody: "));
    s.screen->click("Add an answer");
    s.screen->frame();
    s.screen->frame();
    CHECK(k.topics[1].answers.size() == 1);
    CHECK_FALSE(s.screen->shows("No problems found."));
    s.screen->click("Delete");
    s.screen->frame();
    CHECK(k.topics.size() == 2);
    CHECK(s.said("Deleted topic 1"));
}

TEST_CASE("the Dialogue workspace: who knows a topic, what they would say, and where they are")
{
    Sitting s(Workspace::Dialogue);

    s.picks().dialogue.chosen = 4;
    s.screen->frame();
    CHECK(s.screen->shows("Geoffrey"));
    s.screen->type("##Say to Geoffrey", "Wheres the bank?");
    CHECK(s.screen->shows("\"There is no bank here.\""));
    s.screen->type("##Say to Geoffrey", "Where is the temple?"); /* (his level is too low) */
    CHECK_FALSE(s.screen->shows("\"In the south.\""));
    s.screen->click("Show Geoffrey on the map");
    s.screen->frame();
    CHECK(s.desk->workspace == Workspace::Npcs);
    REQUIRE(s.picks().npcs.selected >= 0);
    CHECK(s.map().npcs[(size_t)s.picks().npcs.selected].number == 5);
}

TEST_CASE("the Dialogue workspace: the words, the riddles and the notes have pages of their own")
{
    Sitting s(Workspace::Dialogue);
    const Knowledge &k = s.map().knowledge;

    s.screen->click("Words");
    s.screen->frame();
    s.screen->type("##words", "wheres whither");
    CHECK(k.same[0].words == std::vector<std::string>{"wheres", "whither"});
    s.screen->click("Riddles");
    s.screen->frame();
    s.screen->click("Add a riddle");
    s.screen->frame();
    REQUIRE(k.riddlers[0].riddles.size() == 1);
    s.screen->type("##solutions", "Echo");
    CHECK(k.riddlers[0].riddles[0].solutions == std::vector<std::string>{"echo"});
    s.screen->click("Switch notes");
    s.screen->frame();
    s.screen->click("Add a note");
    s.screen->frame();
    s.screen->type("##text", "Two is more than one.");
    s.screen->click("##true");
    s.screen->frame();
    REQUIRE(k.notes[0].size() == 1);
    CHECK(k.notes[0][0] == SwitchNote{"Two is more than one.", true});
    CHECK(s.screen->shows("needs at least 6 notes"));
}
