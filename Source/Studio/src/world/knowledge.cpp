/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/knowledge.h"

#include <algorithm>
#include "world/record_file.h"
#include "world/text_search.h"

namespace fs = std::filesystem;

KnowledgeNames knowledge_names(const MapData &map)
{
    const auto of = [&map](int number) {
        const int i = map.npc_index(number);

        return i >= 0 && !map.npcs[(size_t)i].deleted ? &map.npcs[(size_t)i] : nullptr;
    };

    return {.npc = [of](int n) { return of(n) != nullptr; },
            .npc_name =
                    [of](int n) {
                        const Npc *who = of(n);
                        return who ? who->name : std::string();
                    }};
}

bool load_knowledge(const fs::path &dir, Knowledge &k, std::string &err)
{
    std::error_code ec;
    std::vector<fs::path> files;

    k = {};
    for (const auto &e : fs::directory_iterator(dir, ec)) {
        if (e.path().extension() == ".toml") {
            files.push_back(e.path());
        }
    }
    std::sort(files.begin(), files.end());
    for (const fs::path &path : files) {
        RecordFile file;
        std::string why;

        if (!read_record(path.string(), file, err)) {
            return false;
        }
        if (!read_knowledge_file(path.stem().string(), file.table, {}, k, why)) {
            err = path.string() + ": " + why;
            return false;
        }
        if (k.topics.size() > 1 && k.topics.back().number == k.topics[k.topics.size() - 2].number) {
            err = path.string() + ": there is another file " + std::to_string(k.topics.back().number);
            return false;
        }
    }
    return true;
}

KnowledgeProblems knowledge_problems(const Knowledge &k, const KnowledgeNames &names)
{
    KnowledgeProblems out;

    for (const auto &[file, text] : knowledge_files(k, names)) { /* each by itself, as the server reads it */
        TomlTable t;
        Knowledge again;
        std::string why;

        if (!toml_parse(text, t, why) || !read_knowledge_file(file, t, names, again, why)) {
            out[file] = why;
        }
    }
    for (const KnowledgeTopic &topic : k.topics) {
        for (size_t n = 0; n < topic.answers.size(); n++) {
            for (const std::string &word : topic.answers[n].words) {
                if (const std::string why = never_heard(k, word); !why.empty()) {
                    out.emplace(knowledge_topic_file(topic), "answers, row " + std::to_string(n + 1) + ": " + why);
                }
            }
        }
    }
    /* what only several rows together show: of the words, and of the notes */
    Knowledge words, notes;

    words.same = k.same;
    std::copy(std::begin(k.notes), std::end(k.notes), std::begin(notes.notes));
    for (const auto &[file, part] : {std::pair("words", &words), std::pair("switches", &notes)}) {
        if (std::string why; !finish_knowledge(*part, why)) {
            out.emplace(file, why.substr(why.find(": ") + 2));
        }
    }
    return out;
}

Knowledge fit_knowledge(const Knowledge &k, const Knowledge &was, const KnowledgeNames &names, std::string &held)
{
    const auto files = knowledge_files(k, names), old_files = knowledge_files(was, names);
    const KnowledgeProblems before = knowledge_problems(was, names);
    Knowledge out = k;

    const auto old_words = [&was](Knowledge &to) {
        to.ignored = was.ignored;
        to.same = was.same;
    };
    const auto hold = [&held](const std::string &file, const std::string &why) {
        held += (held.empty() ? "" : "; ") + ("knowledge " + file + ": " + why);
    };

    held.clear();
    for (const auto &[file, why] : knowledge_problems(k, names)) {
        const auto old = old_files.find(file), now = files.find(file);

        if (now != files.end() && old != old_files.end() && old->second == now->second) {
            if (!before.contains(file)) { /* it is the new words that it does not go with */
                hold("words", file + ": " + why);
                old_words(out);
            }
            continue;
        }
        hold(file, why);
        if (file == "words") {
            old_words(out);
        } else if (file == "riddles") {
            std::copy(std::begin(was.riddlers), std::end(was.riddlers), std::begin(out.riddlers));
        } else if (file == "switches") {
            std::copy(std::begin(was.notes), std::end(was.notes), std::begin(out.notes));
        } else {
            const auto topic =
                    std::find_if(out.topics.begin(), out.topics.end(), [&wanted = file](const KnowledgeTopic &t) {
                        return knowledge_topic_file(t) == wanted;
                    });

            if (const KnowledgeTopic *saved = was.topic(topic->number)) {
                *topic = *saved;
            } else {
                out.topics.erase(topic);
            }
        }
    }
    if (!held.empty()) {
        for (const auto &[file, why] : knowledge_problems(out, names)) {
            if (!before.contains(file)) { /* what is left does not go with what stays */
                held += "; nothing else of the knowledge is saved without it";
                return was;
            }
        }
    }
    return out;
}

/* ---- an answer's words, as the form shows them ---- */

static bool is_mark(const std::string &word)
{
    return word == "?" || word == "!" || word == "$";
}

std::string needed_words(const KnowledgeAnswer &a)
{
    std::vector<std::string> out;

    for (const std::string &w : a.words) {
        if (!is_mark(w) && w[0] == '!') {
            out.push_back(w.substr(1));
        }
    }
    return join_words(out);
}

std::string other_words(const KnowledgeAnswer &a)
{
    std::vector<std::string> out;

    for (const std::string &w : a.words) {
        if (is_mark(w) || w[0] != '!') {
            out.push_back(is_mark(w) ? w : w.substr(1));
        }
    }
    return join_words(out);
}

void set_words(KnowledgeAnswer &a, const std::string &needed, const std::string &others)
{
    a.words.clear();
    for (const auto &[mark, text] : {std::pair("!", needed), std::pair("?", others)}) {
        for (const std::string &w : split_words(lower_text(text))) {
            a.words.push_back(is_mark(w) ? w : mark + w);
        }
    }
}

int free_topic_number(const Knowledge &k)
{
    int n = KNOWN_BY_ALL + 1;

    while (k.topic(n) || (n >= RIDDLER_FIRST && n < RIDDLER_FIRST + RIDDLER_COUNT)) {
        n++;
    }
    return n;
}
