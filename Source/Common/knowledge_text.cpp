/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "Common/knowledge_text.h"

#include <algorithm>

#include "Common/content_text.h"

namespace {

using Type = TomlValue::Type;

constexpr int NUMBER_MAX = 9999;

std::string quoted(const std::string &s)
{
    return toml_quote((const unsigned char *)s.data(), s.size());
}

std::string quoted_list(const std::vector<std::string> &list)
{
    std::string s;

    for (const std::string &w : list) {
        s += (s.empty() ? "" : ", ") + quoted(w);
    }
    return "[" + s + "]";
}

bool is_text(const TomlValue &v)
{
    return v.type == Type::string;
}

bool is_number(const TomlValue &v, int64_t from, int64_t to)
{
    return v.type == Type::integer && v.integer >= from && v.integer <= to;
}

/* a list of texts, none of them empty unless `empty_too` */
bool read_texts(const TomlValue &v, std::vector<std::string> &out, bool empty_too = false)
{
    if (v.type != Type::array) {
        return false;
    }
    for (const TomlValue &e : v.array) {
        if (!is_text(e) || (e.string.empty() && !empty_too)) {
            return false;
        }
        out.push_back(e.string);
    }
    return true;
}

/* what a sentence can hold: lower case letters and digits */
bool can_be_said(const std::string &word)
{
    return !word.empty() && word.size() <= (size_t)KNOWLEDGE_WORD_LETTERS &&
           std::all_of(word.begin(), word.end(),
                       [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); });
}

/* ---- a topic ---- */

const char ANSWER_ROWS[] = "# rows: [[words], \"what it says\"], then what is not usual: \"level\", the npc_knowledge "
                           "it takes; \"npc\", the\n"
                           "# only template that knows it; \"does\", what the server's code does for an answer\n"
                           "# a word: \"!word\" must be said, \"?word\" may be said; \"?\" a question mark, \"!\" an "
                           "exclamation mark, \"$\" the\n"
                           "# NPC's name: each may be there. %s is the name of who asks\n";

bool read_answer(const TomlValue &row, const KnowledgeNames &names, KnowledgeAnswer &a, std::string &why)
{
    const std::vector<TomlValue> &v = row.array;

    if (row.type != Type::array || v.size() < 2 || v.size() % 2 || !read_texts(v[0], a.words) || !is_text(v[1])) {
        why = "expected [[\"!word\", ...], \"what it says\", ...]";
        return false;
    }
    a.text = v[1].string;
    for (size_t n = 2; n < v.size(); n += 2) {
        const std::string key = is_text(v[n]) ? v[n].string : "";
        const TomlValue &value = v[n + 1];

        if (key == "level" && is_number(value, 1, NUMBER_MAX)) {
            a.level = (int)value.integer;
        } else if (key == "npc" && is_number(value, 1, 65535)) {
            a.npc = (int)value.integer;
            if (names.npc && !names.npc(a.npc)) {
                why = "there is no character template " + std::to_string(a.npc);
                return false;
            }
        } else if (key == "does" && is_text(value) && is_knowledge_deed(value.string)) {
            a.deed = value.string;
        } else {
            why = key == "level" || key == "npc" || key == "does"
                          ? "not a value for \"" + key + "\""
                          : "only \"level\", \"npc\" and \"does\" after the text";
            return false;
        }
    }
    why = wrong_answer(a);
    return why.empty();
}

bool read_topic(const std::string &file, const TomlTable &t, const KnowledgeNames &names, KnowledgeTopic &topic,
                std::string &err)
{
    topic.number = std::stoi(file.substr(0, 4));
    for (const auto &[key, value] : t) {
        if (key == "name" && is_text(value) && !value.string.empty()) {
            topic.name = value.string;
        } else if (key == "answers" && value.type == Type::array) {
            for (size_t n = 0; n < value.array.size(); n++) {
                std::string why;

                topic.answers.emplace_back();
                if (!read_answer(value.array[n], names, topic.answers.back(), why)) {
                    err = "answers, row " + std::to_string(n + 1) + ": " + why;
                    return false;
                }
            }
        } else {
            err = key == "name" || key == "answers" ? key + ": not a value for it" : "unknown key: " + key;
            return false;
        }
    }
    if (topic.name.empty()) {
        err = "it has no name";
        return false;
    }
    return true;
}

/* ---- the words ---- */

std::string words_toml(const Knowledge &k)
{
    std::string s = "# words an NPC does not read in what is said to it\n"
                    "ignored = " +
                    quoted_list(k.ignored) +
                    "\n"
                    "# rows: a word, and those that are read as if it had been said\n"
                    "same = [\n";

    for (const SameWords &w : k.same) {
        std::vector<std::string> row = {w.meaning};

        row.insert(row.end(), w.words.begin(), w.words.end());
        s += "  " + quoted_list(row) + ",\n";
    }
    return s + "]\n";
}

bool read_words(const TomlTable &t, Knowledge &k, std::string &err)
{
    for (const auto &[key, value] : t) {
        if (key == "ignored") {
            if (!read_texts(value, k.ignored)) {
                err = "ignored: expected a list of words";
                return false;
            }
        } else if (key == "same" && value.type == Type::array) {
            for (const TomlValue &row : value.array) {
                std::vector<std::string> words;

                if (!read_texts(row, words) || words.size() < 2 ||
                    !std::all_of(words.begin(), words.end(), can_be_said)) {
                    err = "same: expected rows of words in lower case, the first the one the others are read as";
                    return false;
                }
                k.same.push_back({words[0], {words.begin() + 1, words.end()}});
            }
        } else {
            err = key == "same" ? "same: expected rows of words" : "unknown key: " + key;
            return false;
        }
    }
    return true;
}

/* ---- the riddles ---- */

std::string riddles_toml(const Knowledge &k)
{
    std::string s = "# the labyrinth's riddlers, NPCs whose npc_know_area is " + std::to_string(RIDDLER_FIRST) +
                    " to " + std::to_string(RIDDLER_FIRST + RIDDLER_COUNT - 1) +
                    "; rows: [npc_know_area, x, y], where who solves a riddle is brought\n"
                    "riddlers = [\n",
                riddles = "# rows: [npc_know_area, [the riddle's lines], the solution, others that are right too]\n"
                          "riddles = [\n";

    for (int n = 0; n < RIDDLER_COUNT; n++) {
        const Riddler &r = k.riddlers[n];
        const std::string number = std::to_string(RIDDLER_FIRST + n);

        if (r.x || r.y) {
            s += "  [" + number + ", " + std::to_string(r.x) + ", " + std::to_string(r.y) + "],\n";
        }
        for (const Riddle &riddle : r.riddles) {
            riddles += "  [" + number + ", [\n";
            for (const std::string &line : riddle.lines) {
                riddles += "    " + quoted(line) + ",\n";
            }
            riddles += "  ]";
            for (const std::string &word : riddle.solutions) {
                riddles += ", " + quoted(word);
            }
            riddles += "],\n";
        }
    }
    return s + "]\n" + riddles + "]\n";
}

bool read_riddles(const TomlTable &t, Knowledge &k, std::string &err)
{
    const auto riddler = [&k](const TomlValue &v) {
        return is_number(v, RIDDLER_FIRST, RIDDLER_FIRST + RIDDLER_COUNT - 1) ? &k.riddlers[v.integer - RIDDLER_FIRST]
                                                                              : nullptr;
    };

    for (const auto &[key, value] : t) {
        if ((key != "riddlers" && key != "riddles") || value.type != Type::array) {
            err = "expected the lists riddlers and riddles";
            return false;
        }
        for (size_t n = 0; n < value.array.size(); n++) {
            const std::vector<TomlValue> &v = value.array[n].array;
            Riddler *who = v.empty() ? nullptr : riddler(v[0]);
            bool fine = who != nullptr;

            if (fine && key == "riddlers") {
                fine = v.size() == 3 && is_number(v[1], 1, 1023) && is_number(v[2], 1, 1023);
                if (fine) {
                    who->x = (int)v[1].integer;
                    who->y = (int)v[2].integer;
                }
            } else if (fine) {
                Riddle r;

                fine = v.size() >= 3 && read_texts(v[1], r.lines) && !r.lines.empty();
                for (size_t w = 2; fine && w < v.size(); w++) {
                    fine = is_text(v[w]) && !v[w].string.empty() &&
                           std::all_of(v[w].string.begin(), v[w].string.end(),
                                       [](unsigned char c) { return isalnum(c) != 0; }) &&
                           v[w].string.size() <= 40;
                    r.solutions.push_back(v[w].string);
                }
                who->riddles.push_back(r);
            }
            if (!fine) {
                err = key + ", row " + std::to_string(n + 1) + ": expected " +
                      (key == "riddlers" ? "[npc_know_area, x, y]" : "[npc_know_area, [lines], a word, ...]");
                return false;
            }
        }
    }
    return true;
}

/* ---- the switches ---- */

std::string switches_toml(const Knowledge &k)
{
    std::string s =
            "# the notes on the labyrinth's rows of switches; rows: [which row of switches, \"true\" or \"false\", "
            "what the note says]\n"
            "notes = [\n";

    for (int n = 0; n < SWITCH_ROWS; n++) {
        for (const SwitchNote &note : k.notes[n]) {
            s += "  [" + std::to_string(n + 1) + ", \"" + (note.is_true ? "true" : "false") + "\", " +
                 quoted(note.text) + "],\n";
        }
    }
    return s + "]\n";
}

bool read_switches(const TomlTable &t, Knowledge &k, std::string &err)
{
    for (const auto &[key, value] : t) {
        if (key != "notes" || value.type != Type::array) {
            err = "expected the list notes";
            return false;
        }
        for (size_t n = 0; n < value.array.size(); n++) {
            const std::vector<TomlValue> &v = value.array[n].array;

            if (v.size() != 3 || !is_number(v[0], 1, SWITCH_ROWS) || !is_text(v[1]) ||
                (v[1].string != "true" && v[1].string != "false") || !is_text(v[2]) || v[2].string.empty() ||
                v[2].string.size() > SWITCH_NOTE_TEXT) {
                err = "notes, row " + std::to_string(n + 1) + ": expected [1 to " + std::to_string(SWITCH_ROWS) +
                      ", \"true\" or \"false\", a text of at most " + std::to_string(SWITCH_NOTE_TEXT) + " characters]";
                return false;
            }
            k.notes[v[0].integer - 1].push_back({v[2].string, v[1].string == "true"});
        }
    }
    return true;
}

} // namespace

std::vector<std::string> split_words(const std::string &text)
{
    std::vector<std::string> words;

    for (size_t at = 0; at < text.size();) {
        const size_t end = std::min(text.find_first_of(" \t\n", at), text.size());

        if (end > at) {
            words.push_back(text.substr(at, end - at));
        }
        at = end + 1;
    }
    return words;
}

std::string join_words(const std::vector<std::string> &words)
{
    std::string s;

    for (const std::string &w : words) {
        s += (s.empty() ? "" : " ") + w;
    }
    return s;
}

std::string wrong_answer(const KnowledgeAnswer &a)
{
    bool heard = false;

    if (a.words.empty() || a.words.size() > (size_t)KNOWLEDGE_WORDS) {
        return "an answer has 1 to " + std::to_string(KNOWLEDGE_WORDS) + " words";
    }
    for (const std::string &w : a.words) {
        if (w == "?" || w == "!" || w == "$") {
            continue;
        }
        if ((w[0] != '!' && w[0] != '?') || !can_be_said(w.substr(1))) {
            return "\"" + w + "\": a word is ! or ? and then lower case letters or digits";
        }
        heard = true;
    }
    if (!heard) {
        return "it has no word, only marks";
    }
    if (!a.deed.empty() && !is_knowledge_deed(a.deed)) {
        return "nothing the server does is called \"" + a.deed + "\"";
    }
    if (a.text.empty() && a.deed.empty()) {
        return "it says nothing";
    }
    if (a.text.size() > (size_t)KNOWLEDGE_TEXT) {
        return "the text is longer than " + std::to_string(KNOWLEDGE_TEXT) + " characters";
    }
    return "";
}

std::string never_heard(const Knowledge &k, const std::string &w)
{
    const std::string word = w.substr(1);

    for (const SameWords &same : k.same) {
        if (std::count(same.words.begin(), same.words.end(), word)) {
            return "\"" + w + "\" is never heard: it is read as \"" + same.meaning + "\"";
        }
    }
    if (std::count(k.ignored.begin(), k.ignored.end(), word)) {
        return "\"" + w + "\" is never heard: it is one of the words that are not read";
    }
    return "";
}

std::string knowledge_topic_file(const KnowledgeTopic &topic)
{
    const std::string file = content_file_name(4, topic.number, topic.name);

    return file.substr(0, file.size() - 5);
}

std::string knowledge_topic_toml(const KnowledgeTopic &topic, const KnowledgeNames &names)
{
    std::string s = topic.number == KNOWN_BY_ALL
                            ? "# what every NPC answers\n"
                            : "# what the NPCs whose npc_know_area is " + std::to_string(topic.number) + " answer\n";

    s += ANSWER_ROWS;
    s += "name = " + quoted(topic.name) + "\nanswers = [\n";
    for (const KnowledgeAnswer &a : topic.answers) {
        s += "  [" + quoted_list(a.words) + ", " + quoted(a.text);
        if (a.level) {
            s += ", \"level\", " + std::to_string(a.level);
        }
        if (a.npc) {
            s += ", \"npc\", " + std::to_string(a.npc);
        }
        if (!a.deed.empty()) {
            s += ", \"does\", " + quoted(a.deed);
        }
        const std::string name = a.npc && names.npc_name ? names.npc_name(a.npc) : "";

        s += "]," + (name.empty() ? "" : " # " + name) + "\n";
    }
    return s + "]\n";
}

std::map<std::string, std::string> knowledge_files(const Knowledge &k, const KnowledgeNames &names)
{
    std::map<std::string, std::string> files = {
            {"words", words_toml(k)}, {"riddles", riddles_toml(k)}, {"switches", switches_toml(k)}};

    for (const KnowledgeTopic &topic : k.topics) {
        files[knowledge_topic_file(topic)] = knowledge_topic_toml(topic, names);
    }
    return files;
}

bool read_knowledge_file(const std::string &name, const TomlTable &t, const KnowledgeNames &names, Knowledge &k,
                         std::string &err)
{
    if (name == "words") {
        return read_words(t, k, err);
    }
    if (name == "riddles") {
        return read_riddles(t, k, err);
    }
    if (name == "switches") {
        return read_switches(t, k, err);
    }
    if (name.size() < 6 || name.find_first_not_of("0123456789") != 4 || name[4] != '-') {
        err = "not a knowledge file (NNNN-name, words, riddles, switches)";
        return false;
    }
    k.topics.emplace_back();
    return read_topic(name, t, names, k.topics.back(), err);
}

bool finish_knowledge(Knowledge &k, std::string &err)
{
    std::map<std::string, std::string> read_as;

    for (const SameWords &w : k.same) {
        for (const std::string &word : w.words) {
            if (!read_as.emplace(word, w.meaning).second) {
                err = "words: \"" + word + "\" is read as two words";
                return false;
            }
        }
    }
    for (const auto &[word, meaning] : read_as) {
        if (read_as.count(meaning)) {
            err = "words: \"" + word + "\" is read as \"" + meaning + "\", which is read as another word itself";
            return false;
        }
    }
    std::stable_sort(k.topics.begin(), k.topics.end(),
                     [](const KnowledgeTopic &a, const KnowledgeTopic &b) { return a.number < b.number; });
    for (size_t n = 0; n < k.topics.size(); n++) {
        const KnowledgeTopic &topic = k.topics[n];

        if (n && k.topics[n - 1].number == topic.number) {
            err = "two files have the number " + std::to_string(topic.number);
            return false;
        }
        for (const KnowledgeAnswer &a : topic.answers) {
            for (const std::string &w : a.words) {
                if (const std::string why = never_heard(k, w); !why.empty()) {
                    err = knowledge_topic_file(topic) + ".toml: " + why;
                    return false;
                }
            }
        }
    }
    for (int n = 0; n < SWITCH_ROWS; n++) {
        if (!k.notes[n].empty() && k.notes[n].size() < (size_t)SWITCHES_IN_ROW) {
            err = "switches: row " + std::to_string(n + 1) + " needs at least " + std::to_string(SWITCHES_IN_ROW) +
                  " notes, one for each switch";
            return false;
        }
    }
    return true;
}
