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
 * What the NPCs know (Common/knowledge_data.h): its files (Common/knowledge_text.h) and its table in world.db
 * (storage/db/text_files_db.h). What an NPC does with it: test_conversation.cpp and test_lab9.cpp.
 */
#include "testutil.h"

#include <map>
#include <string>
#include <vector>

#include "Common/knowledge_text.h"
#include "core/server.h"
#include "storage/db/text_files_db.h"

#include "fixture.h"
#include "knowledge_fixture.h"
#include "new_db.h"

namespace {

/* what is wrong with the files, "" for nothing; what they say goes to k */
std::string read(const std::map<std::string, std::string> &files, Knowledge &k)
{
    k = {};
    for (const auto &[name, text] : files) {
        TomlTable t;
        std::string err;

        if (!toml_parse(text, t, err)) {
            return "toml: " + err;
        }
        if (!read_knowledge_file(name, t, {}, k, err)) {
            return err.empty() ? "?" : err;
        }
    }
    std::string err;
    return finish_knowledge(k, err) ? "" : err.empty() ? "?" : err;
}

std::string wrong(const std::string &name, const std::string &text)
{
    Knowledge k;

    return read({{name, text}}, k);
}

} // namespace

TEST_CASE("knowledge: the files say all there is, and the same again when they are read and written")
{
    const Knowledge k = a_little_knowledge();
    Knowledge back;
    const auto files = knowledge_files(k, {});

    CHECK(files.count("0004-city") == 1);
    CHECK(files.count("words") == 1);
    REQUIRE(read(files, back) == "");
    CHECK(back == k);
    CHECK(knowledge_files(back, {}) == files);
}

TEST_CASE("knowledge: an answer's row has what is not usual behind the text, and a kind's name as a comment")
{
    const KnowledgeTopic topic = {
            7, "The Mill", {{{"!flour", "?"}, "Ask %s.", 5, 90, "greet"}, {{"!wheel"}, "It turns."}}};
    const std::string text = knowledge_topic_toml(
            topic, {.npc = nullptr, .npc_name = [](int n) { return "Miller " + std::to_string(n); }});

    CHECK(knowledge_topic_file(topic) == "0007-the-mill");
    CHECK(has(text,
              "  [[\"!flour\", \"?\"], \"Ask %s.\", \"level\", 5, \"npc\", 90, \"does\", \"greet\"], # Miller 90\n"));
    CHECK(has(text, "  [[\"!wheel\"], \"It turns.\"],\n"));
}

TEST_CASE("knowledge: a file that says something else is refused, with the reason")
{
    const std::string twenty =
            "\"!a1\", \"!a2\", \"!a3\", \"!a4\", \"!a5\", \"!a6\", \"!a7\", \"!a8\", \"!a9\", \"!b1\", "
            "\"!b2\", \"!b3\", \"!b4\", \"!b5\", \"!b6\", \"!b7\", \"!b8\", \"!b9\", \"!c1\", \"!c2\"";
    const struct {
        const char *file;
        std::string text;
        const char *reason; /* "": it is fine */
    } rows[] = {
            {"0001-mill", "name = \"Mill\"\nanswers = []\n", ""},
            {"0001-mill", "answers = []\n", "no name"},
            {"0001-mill", "name = \"Mill\"\nmiller = 3\n", "unknown key: miller"},
            {"mill", "name = \"Mill\"\n", "not a knowledge file"},
            {"01-mill", "name = \"Mill\"\n", "not a knowledge file"},
            {"0001-mill", "name = \"M\"\nanswers = [[[\"!a\"], \"x\"], [[\"!b\"]]]\n", "row 2: expected"},
            {"0001-mill", "name = \"M\"\nanswers = [[[], \"x\"]]\n", "1 to 20 words"},
            {"0001-mill", "name = \"M\"\nanswers = [[[" + twenty + "], \"x\"]]\n", ""},
            {"0001-mill", "name = \"M\"\nanswers = [[[" + twenty + ", \"?\"], \"x\"]]\n", "1 to 20 words"},
            {"0001-mill", "name = \"M\"\nanswers = [[[\"a\"], \"x\"]]\n", "\"a\": a word is"},
            {"0001-mill", "name = \"M\"\nanswers = [[[\"!Big\"], \"x\"]]\n", "\"!Big\": a word is"},
            {"0001-mill", "name = \"M\"\nanswers = [[[\"?\"], \"x\"]]\n", "no word, only marks"},
            {"0001-mill", "name = \"M\"\nanswers = [[[\"!a\"], \"\"]]\n", "it says nothing"},
            {"0001-mill", "name = \"M\"\nanswers = [[[\"!a\"], \"\", \"does\", \"shop\"]]\n", ""},
            {"0001-mill", "name = \"M\"\nanswers = [[[\"!a\"], \"\", \"does\", \"dance\"]]\n",
             "not a value for \"does\""},
            {"0001-mill", "name = \"M\"\nanswers = [[[\"!a\"], \"x\", \"level\", 0]]\n", "not a value for \"level\""},
            {"0001-mill", "name = \"M\"\nanswers = [[[\"!a\"], \"x\", \"mood\", 1]]\n", "only \"level\""},
            {"0001-mill", "name = \"M\"\nanswers = [[[\"!a\"], \"" + std::string(300, 'x') + "\"]]\n", ""},
            {"0001-mill", "name = \"M\"\nanswers = [[[\"!a\"], \"" + std::string(301, 'x') + "\"]]\n",
             "longer than 300"},
            {"words", "ignored = [\"the\"]\nsame = [[\"danger\", \"foe\", \"foes\"]]\n", ""},
            {"words", "ignored = [3]\n", "a list of words"},
            {"words", "same = [[\"danger\"]]\n", "rows of words"},
            {"words", "same = [[\"danger\", \"foe\"], [\"enemy\", \"foe\"]]\n", "read as two words"},
            {"words", "same = [[\"danger\", \"foe\"], [\"risk\", \"danger\"]]\n", "read as another word itself"},
            {"riddles", "riddlers = [[21, 5, 6]]\nriddles = [[25, [\"What?\"], \"that\"]]\n", ""},
            {"riddles", "riddlers = [[20, 5, 6]]\n", "riddlers, row 1"},
            {"riddles", "riddles = [[26, [\"What?\"], \"that\"]]\n", "riddles, row 1"},
            {"riddles", "riddles = [[21, [\"What?\"]]]\n", "riddles, row 1"},
            {"riddles", "riddles = [[21, [\"What?\"], \"two words\"]]\n", "riddles, row 1"},
            {"switches", "notes = [[6, \"true\", \"x\"]]\n", "notes, row 1"},
            {"switches", "notes = [[1, \"maybe\", \"x\"]]\n", "notes, row 1"},
            {"switches", "notes = [[1, \"true\", \"x\"]]\n", "row 1 needs at least 6"},
    };

    for (const auto &r : rows) {
        INFO(r.file, ": ", r.text);
        const std::string said = wrong(r.file, r.text);

        CHECK(said.empty() == (r.reason[0] == 0));
        CHECK(has(said, r.reason));
    }
}

TEST_CASE("knowledge: a word nobody can say is refused, and two files of one number")
{
    const std::string words = "ignored = [\"the\"]\nsame = [[\"danger\", \"foe\"]]\n";
    Knowledge k;

    CHECK(read({{"words", words}, {"0001-a", "name = \"A\"\nanswers = [[[\"!danger\"], \"x\"]]\n"}}, k) == "");
    CHECK(has(read({{"words", words}, {"0001-a", "name = \"A\"\nanswers = [[[\"!foe\"], \"x\"]]\n"}}, k),
              "it is read as \"danger\""));
    CHECK(has(read({{"words", words}, {"0001-a", "name = \"A\"\nanswers = [[[\"?the\"], \"x\"]]\n"}}, k),
              "words that are not read"));
    CHECK(has(read({{"0001-a", "name = \"A\"\n"}, {"0001-b", "name = \"B\"\n"}}, k), "two files have the number 1"));
}

TEST_CASE("knowledge: words as a person writes them")
{
    CHECK(split_words("  !where ?old  !castle ? ") == std::vector<std::string>{"!where", "?old", "!castle", "?"});
    CHECK(join_words({"!where", "?"}) == "!where ?");
    CHECK(split_words("").empty());
}

TEST_CASE("knowledge: world.db keeps it as it is, and a change reaches it; a world without any says so")
{
    TempDir d;
    Cwd cwd(d.path);
    TestDb t;
    Knowledge k, back;
    EncodedTable table = knowledge_table(k);
    const auto save = [&] {
        std::vector<Change> changes;

        table.diff(changes);
        if (changes.empty()) {
            return false;
        }
        REQUIRE(table.write(t.db, changes.data(), changes.data() + changes.size()));
        return true;
    };

    int loaded = -1;
    const std::string log = logged([&] { loaded = knowledge_table(back).load_all(t.db, nullptr); });

    CHECK(loaded == 0);
    CHECK(has(log, "load-content"));
    CHECK_FALSE(save());
    k = a_little_knowledge();
    CHECK(save());
    CHECK_FALSE(save());
    REQUIRE(knowledge_table(back).load_all(t.db, nullptr) == 1);
    CHECK(back == k);
}
