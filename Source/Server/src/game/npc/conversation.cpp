/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>

#include <algorithm>

#include "Common/spell_visuals.h"
#include "core/server.h"
#include "core/helper.h"
#include "game/npc/conversation.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/world/area.h"
#include "game/effects/effect_kind.h"

// You HAVE to use DO_SAYX! not DO_SAY!!

void strlower(char *a)
{
    while (*a) {
        *a = tolower((unsigned char)*a);
        a++;
    }
}

bool Conversation::obeys(Npc npc, Character speaker)
{
    return npc->npc_state.master == speaker.nr();
}

void Conversation::answer_spellinfo(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer)
{
    int found = 0;

    if (obeys(npc, speaker)) {
        for (auto [slot, it] : npc.spells()) {
            npc.speak("%s, for %dm %ds.", it->name, it->active / minutes(1), (it->active / 18) % 60);
            found = 1;
        }
        if (!found) {
            npc.speak("I have no spells on me at the moment.");
        }
    }
}

void Conversation::answer_transfer(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer)
{
    if (obeys(npc, speaker)) {
        npc.speak("I'd prefer to die in battle, %s. But I shall obey my master.", speaker->name);
        speaker.give_exp(npc->npc_state.exp_earned, 1, -1);
        speaker.show_spell_visual(SPELL_VISUAL_TRANSFER);
        npc.die_as_companion();
        speaker->luck--;
    }
}

namespace {

/* an order a companion obeys: what it was doing is dropped, the order
   applied, and it answers */
struct CompanionOrder {
    void (*apply)(Npc npc, Character speaker);
    /* its answer ("%s": the speaker's name) */
    const char *reply = "Yes, %s!";
    /* given by speaker, whom it obeys or not */
    void give(Npc npc, Character speaker, bool obeyed) const;
};

void CompanionOrder::give(Npc npc, Character speaker, bool obeyed) const
{
    int n;

    if (obeyed) {
        for (n = 0; n < ENEMIES; n++) {
            npc->npc_state.enemies[n] = 0;
        }

        npc->attack_cn = 0;
        npc->goto_x = npc->goto_y = 0;
        npc->misc_action = 0;

        apply(npc, speaker);

        npc.speak_line(reply, speaker->name);
    }
}

const CompanionOrder follow_order{.apply = [](Npc npc, Character speaker) {
    npc->npc_state.follow_target = speaker.nr();
    npc->npc.rest_pos = 0;
}};

const CompanionOrder stop_order{.apply =
                                        [](Npc npc, Character) {
                                            npc->npc_state.invisible_attack = 0;
                                            npc->npc_state.stop_time = globals()->ticker;
                                        },
                                .reply = "Yes master %s!"};

const CompanionOrder wait_order{.apply = [](Npc npc, Character) {
    npc->npc.rest_pos = XY2M(npc->x, npc->y);
    npc->npc.rest_dir = npc->dir;

    npc->npc_state.follow_target = 0;
}};

} // namespace

void Conversation::answer_follow(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer)
{
    follow_order.give(npc, speaker, obeys(npc, speaker));
}

void Conversation::answer_wait(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer)
{
    wait_order.give(npc, speaker, obeys(npc, speaker));
}

void Conversation::answer_stop(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer)
{
    stop_order.give(npc, speaker, obeys(npc, speaker));
}

void Conversation::answer_move(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer)
{
    if (obeys(npc, speaker)) {
        npc->attack_cn = 0;
        npc->goto_x = npc->x + 4 - RANDOM(9);
        npc->goto_y = npc->y + 4 - RANDOM(9);
        npc->misc_action = 0;

        npc.speak("Yes master %s!", speaker->name);
    }
}

/* the name after the order: "attack Rat", "Bob, attack Rat!" */
static std::string whom_to_attack(Npc npc, const char *text)
{
    const auto letter = [](char c) {
        return isalpha((unsigned char)c) != 0;
    };
    std::string rest = text, word;

    do { /* its own name, then the word that is the order */
        size_t end = 0;

        while (end < rest.size() && letter(rest[end])) {
            end++;
        }
        word = rest.substr(0, end);
        while (end < rest.size() && !letter(rest[end])) {
            end++;
        }
        rest.erase(0, end);
    } while (!word.empty() && !strcasecmp(word.c_str(), npc->name));
    while (!rest.empty() && !letter(rest.back())) {
        rest.pop_back();
    }
    return rest;
}

void Conversation::answer_attack(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer)
{
    int best = 9999, bestn = 0, dist, idx;

    if (obeys(npc, speaker)) {
        const std::string name = whom_to_attack(npc, text);

        if (name.empty()) {
            return;
        }

        for (Character co : Character::all()) {
            if (co->used != USE_ACTIVE) {
                continue;
            }
            if (co.is_body()) {
                continue;
            }
            if (!strcasecmp(co->name, name.c_str())) {
                dist = abs(npc->x - co->x) + abs(npc->y - co->y);
                if (dist < best) {
                    best = dist;
                    bestn = co.nr();
                }
            }
        }

        if (bestn && best < 40) {
            /* CS, 000209: Prevent attacks on self */
            if (bestn == speaker.nr()) {
                npc.speak("But %s, I would never attack you!", speaker->name);
                return;
            }
            if (bestn == npc.nr()) {
                npc.speak("You want me to attack myself? That's silly, %s!", speaker->name);
                return;
            }
            if (!speaker.may_attack(Character(bestn), 0)) {
                npc.speak("The Gods would be angry if we did that, you didn't want to anger the Gods, %s did you?.",
                          speaker->name);
                return;
            }
            npc->attack_cn = bestn;
            idx = bestn | (Character(bestn).identity() << 16);
            npc->npc_state.enemies[0] = idx;
            npc.speak("Yes %s, I will kill %s!", speaker->name, Character(bestn)->reference);
            Character(bestn).notice_got_miss(speaker);
        }
    }
}

void Conversation::answer_quiet(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer)
{
    if (!npc->npc.talkative) {
        npc->npc.talkative = CharTemplate(npc->temp)->npc.talkative;
        npc.speak("Thank you, %s, for letting me talk again!", speaker->name);
    } else {
        npc.speak("Yes %s, I will shut up now.", speaker->name);
        npc->npc.talkative = 0;
    }
}

void Conversation::answer_health(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer)
{
    if (npc->a_hp > npc->hp[ST_TOTAL] * 550) {
        npc.speak("I'm fine, %s.", speaker->name);
    } else if (npc->a_hp > npc->hp[ST_TOTAL] * 250) {
        npc.speak("I don't feel so good, %s.", speaker->name);
    } else {
        npc.speak("I'm dying!!");
    }
}

void Conversation::answer_shop(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer)
{
    if (npc.has(CF_MERCHANT)) {
        npc.speak("Hold down ALT and right click on me to buy or sell, %s.", speaker->name);
    } else {
        npc.speak("I'm not a merchant, %s.", speaker->name);
    }
}

void Conversation::answer_greeting(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer)
{
    /*	changed by SoulHunter 25.04.2000	*/
    /*	simplified by DB 1.5.2000 */
    if (npc->npc.say_greeting[0] && npc->npc.say_greeting[0] != '#') {
        if ((npc->temp == CT_PRIEST) && (speaker->kindred & KIN_PURPLE)) {
            npc.speak("Greetings, %s!", speaker->name);
            return;
        }

        npc.speak_line(npc->npc.say_greeting, speaker->name);
        return;
    }
    /*	--end	*/
}

void Conversation::answer_whoami(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer)
{
    npc.speak("I am %s.", npc->name);
}

void Conversation::answer_where(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer)
{
    std::string where = game().areas.where(npc->x, npc->y);

    if (!where.empty()) {
        where[0] = 'I';
    }
    npc.speak("%s", where.c_str());
}

void Conversation::answer_time(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer)
{
    npc.speak("Today is the %s day of the Year %d. It is %d:%02d Astonian Standard Time.\n",
              ordinal(globals()->mdday).c_str(), globals()->mdyear, globals()->mdtime / 3600,
              (globals()->mdtime / 60) % 60);
}

int Conversation::stronghold_points(Character c)
{
    return c->player.bskills_below / 25 +    // kills below rank
           c->player.bskills_at +            // kills at rank
           c->player.bskills_above * 2 +     // kills above rank
           c->player.candles_returned * 25 - // candles
           c->player.bs_points;
}

int Conversation::stronghold_exp_per_pt(Character c)
{
    return min(125, max(1, c->points_tot / 45123));
}

void Conversation::answer_points(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer)
{
    int exp, pts;

    exp = stronghold_exp_per_pt(speaker);
    pts = stronghold_points(speaker);

    npc.speak("%s", filled(answer.text.c_str(), {std::to_string(pts).c_str(), std::to_string(exp).c_str()}).c_str());
}

/* the answers that are more than a text, by the names the knowledge files call them (KNOWLEDGE_DEEDS) */
const Conversation::Deed Conversation::deeds[] = {
        {"health", &Conversation::answer_health},     {"shop", &Conversation::answer_shop},
        {"greet", &Conversation::answer_greeting},    {"whoami", &Conversation::answer_whoami},
        {"where", &Conversation::answer_where},       {"time", &Conversation::answer_time},
        {"points", &Conversation::answer_points},     {"stop", &Conversation::answer_stop},
        {"move", &Conversation::answer_move},         {"attack", &Conversation::answer_attack},
        {"wait", &Conversation::answer_wait},         {"follow", &Conversation::answer_follow},
        {"transfer", &Conversation::answer_transfer}, {"spells", &Conversation::answer_spellinfo},
        {"quiet", &Conversation::answer_quiet},
};
static_assert(std::size(KNOWLEDGE_DEEDS) == 15, "each of them has its row above");

/* the NPC's stop keyword (text[6]): it forgets its enemies and orders and says text[7] */
bool Conversation::stop_keyword(Npc npc, const char *text)
{
    int n;

    // got keyword meaning stop
    if (!strcasecmp(text, npc->npc.stop_keyword)) {
        for (n = 0; n < ENEMIES; n++) {
            npc->npc_state.enemies[n] = 0;
        }

        npc->attack_cn = 0;
        npc->goto_x = npc->goto_y = 0;
        npc->misc_action = 0;

        npc->npc_state.invisible_attack = 0;
        npc->npc_state.stop_time = globals()->ticker;
        if (npc->npc.stop_reply[0]) {
            npc.speak("%s", npc->npc.stop_reply);
        }
        return true;
    }
    return false;
}

/* an NPC that does not obey the speaker does not talk to its enemies */
bool Conversation::refuses(Npc npc, Character speaker)
{
    int n;

    // dont talk to enemies
    if (!obeys(npc, speaker)) {
        for (n = 0; n < ENEMIES; n++) {
            if ((npc->npc_state.enemies[n] & 0xffff) == speaker.nr()) {
                return true;
            }
        }
    }
    return false;
}

/* the text as words: lower case, without those that are not read, some read as another; whether it has a "!", a "?" and
   the NPC's name */
Conversation::Sentence Conversation::parse(Npc npc, const char *text)
{
    const Knowledge &known = game().knowledge;
    Sentence sentence;
    std::string word;

    const auto end_word = [&] {
        if (word.empty() || std::count(known.ignored.begin(), known.ignored.end(), word)) {
            ;
        } else if (!strcasecmp(word.c_str(), npc->name)) {
            sentence.name = true;
        } else {
            for (const SameWords &same : known.same) {
                if (std::count(same.words.begin(), same.words.end(), word)) {
                    word = same.meaning;
                    break;
                }
            }
            sentence.words.push_back(word);
        }
        word.clear();
    };

    for (; *text && sentence.words.size() < (size_t)KNOWLEDGE_WORDS; text++) {
        const char c = *text;

        if (c == '!') {
            sentence.exclam = true;
        } else if (c == '?') {
            sentence.question = true;
        } else if (isspace((unsigned char)c)) {
            end_word();
        } else if (isalnum((unsigned char)c)) {
            if (word.size() == (size_t)KNOWLEDGE_WORD_LETTERS) {
                end_word(); /* (and the letter is lost) */
            } else {
                word += (char)tolower((unsigned char)c);
            }
        }
    }
    end_word();
    return sentence;
}

/* how well an answer fits a sentence: a word that must be said counts 3 and costs 5 when it is missing, one that may be
   said counts 2 and costs 1, a mark counts or costs 1; so does each word the answer does not know */
int Conversation::score(const KnowledgeAnswer &answer, const Sentence &sentence)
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
    for (bool k : known) {
        sure += k ? 1 : -1;
    }
    return sure;
}

/* the answer this NPC knows that fits best, nullptr for none: of two that fit alike the one of its own topic, then the
   one written first */
const KnowledgeAnswer *Conversation::best_answer(Npc npc, const Sentence &sentence)
{
    const Knowledge &known = game().knowledge;
    const KnowledgeAnswer *best = nullptr;
    int most = 0;

    const auto look_through = [&](const KnowledgeTopic &topic) {
        for (const KnowledgeAnswer &a : topic.answers) {
            if (npc->npc.knowledge < a.level || (a.npc && a.npc != npc->temp)) {
                continue;
            }
            if (const int sure = score(a, sentence); sure > most) {
                most = sure;
                best = &a;
            }
        }
    };

    for (const KnowledgeTopic &topic : known.topics) {
        if (topic.number != KNOWN_BY_ALL &&
            (topic.number == npc->npc.know_area || npc->npc.know_area == KNOWS_EVERYTHING)) {
            look_through(topic);
        }
    }
    if (const KnowledgeTopic *general = known.topic(KNOWN_BY_ALL)) {
        look_through(*general);
    }
    return best;
}

/* the answer, if the NPC talks to the speaker: its text or what the server does for it */
void Conversation::reply(Npc npc, Character speaker, const char *text, bool named, const KnowledgeAnswer *answer)
{
    /* it talks when it is talkative, addressed by its name, or asked by its master */
    if (npc->npc.talkative + named + (obeys(npc, speaker) ? 20 : 0) <= 0) {
        return;
    }
    if (!answer) {
        if (named) {
            npc.speak("I don't know about that.");
        }
        chlog(npc.nr(), "Could not answer \"%s\".", text);
    } else if (answer->deed.empty()) {
        npc.speak_line(answer->text.c_str(), speaker->name);
        chlog(npc.nr(), "answered \"%s\" with \"%s\".", text, answer->text.c_str());
    } else {
        for (const Deed &d : deeds) {
            if (answer->deed == d.name) {
                d.run(npc, speaker, text, *answer);
            }
        }
        chlog(npc.nr(), "answered \"%s\" with \"%s\"", text, answer->deed.c_str());
    }
}

void Conversation::hear(Npc npc, Character speaker, const char *text)
{
    if (stop_keyword(npc, text)) {
        return;
    }
    if (refuses(npc, speaker)) {
        return;
    }
    const Sentence sentence = parse(npc, text);

    reply(npc, speaker, text, sentence.name, best_answer(npc, sentence));
}

void Npc::hear(Character speaker, const char *text) const
{
    Conversation::hear(*this, speaker, text);
}
