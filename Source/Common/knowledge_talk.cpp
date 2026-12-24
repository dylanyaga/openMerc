/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "Common/knowledge_talk.h"

#include <algorithm>
#include <cctype>

namespace {

std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)tolower(c); });
    return s;
}

} // namespace

Sentence read_sentence(const Knowledge &k, const std::string &text, const std::string &npc_name)
{
    const std::string name = lower(npc_name);
    Sentence sentence;
    std::string word;

    const auto end_word = [&] {
        if (word.empty() || std::count(k.ignored.begin(), k.ignored.end(), word)) {
            ;
        } else if (word == name) {
            sentence.name = true;
        } else {
            for (const SameWords &same : k.same) {
                if (std::count(same.words.begin(), same.words.end(), word)) {
                    word = same.meaning;
                    break;
                }
            }
            sentence.words.push_back(word);
        }
        word.clear();
    };

    for (size_t n = 0; n < text.size() && sentence.words.size() < (size_t)KNOWLEDGE_WORDS; n++) {
        const unsigned char c = (unsigned char)text[n];

        if (c == '!') {
            sentence.exclam = true;
        } else if (c == '?') {
            sentence.question = true;
        } else if (isspace(c)) {
            end_word();
        } else if (isalnum(c)) {
            if (word.size() == (size_t)KNOWLEDGE_WORD_LETTERS) {
                end_word(); /* (and the letter is lost) */
            } else {
                word += (char)tolower(c);
            }
        }
    }
    end_word();
    return sentence;
}

int answer_score(const KnowledgeAnswer &answer, const Sentence &sentence)
{
    std::vector<bool> known(sentence.words.size());
    int sure = 0;

    for (const std::string &w : answer.words) {
        if (w.size() == 1) {
            const bool there = w[0] == '?' ? sentence.question : w[0] == '!' ? sentence.exclam : sentence.name;

            sure += there ? 1 : -1;
            continue;
        }
        const auto at = std::find(sentence.words.begin(), sentence.words.end(), w.substr(1));
        const bool needed = w[0] == '!';

        if (at == sentence.words.end()) {
            sure -= needed ? 5 : 1;
        } else {
            sure += needed ? 2 : 1;
            known[(size_t)(at - sentence.words.begin())] = true;
        }
    }
    for (bool said : known) {
        sure += said ? 1 : -1;
    }
    return sure;
}

const KnowledgeAnswer *best_answer(const Knowledge &k, const Knower &who, const Sentence &sentence)
{
    const KnowledgeAnswer *best = nullptr;
    int most = 0;

    const auto look_through = [&](const KnowledgeTopic &topic) {
        for (const KnowledgeAnswer &a : topic.answers) {
            if (who.level < a.level || (a.npc && who.kind >= 0 && a.npc != who.kind)) {
                continue;
            }
            if (const int sure = answer_score(a, sentence); sure > most) {
                most = sure;
                best = &a;
            }
        }
    };

    for (const KnowledgeTopic &topic : k.topics) {
        if (topic.number != KNOWN_BY_ALL && (topic.number == who.topic || who.topic == KNOWS_EVERYTHING)) {
            look_through(topic);
        }
    }
    if (const KnowledgeTopic *general = k.topic(KNOWN_BY_ALL)) {
        look_through(*general);
    }
    return best;
}
