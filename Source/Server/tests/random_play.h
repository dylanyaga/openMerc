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
 * Random play: players do whatever comes into their heads, and after every tick the rules of world_rules.h must hold.
 *
 * A game comes from its seed alone. One that breaks a rule is played again with fewer and fewer actions, until only
 * those are left that matter; these are printed. By hand (make play, tests/README.MD):
 *   PLAY_SEED=N     the first game's seed (1)
 *   PLAY_GAMES=N    how many games, each with the next seed
 *   PLAY_ACTIONS=N  how long each is
 *   PLAY_SHOW=1     every action and every log line as they come
 *   PLAY_SHORTEN=N  for how many seconds it is tried with fewer actions (60)
 *
 * A game is a class: it is made from its seed, idea() thinks of an action, play() does it and says what is wrong ("" for
 * nothing), at_the_end() looks at what only shows then. do_it() must not roll the players' dice: when the game is played
 * again with fewer actions, nobody has ideas.
 */
#ifndef OPENMERC_TESTS_RANDOM_PLAY_H
#define OPENMERC_TESTS_RANDOM_PLAY_H

#include "testutil.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <string>
#include <vector>

namespace random_play {

/* what one player does, and how many ticks go by afterwards */
struct Action {
    int who = 0;
    std::string verb;
    int a = 0, b = 0;
    int ticks = 0;
};

inline int setting(const char *name, int otherwise)
{
    const char *v = getenv(name);

    return v && *v ? atoi(v) : otherwise;
}

struct Played {
    std::vector<Action> actions; /* up to the one that broke something */
    std::string wrong;           /* "" for nothing */
};

/* the wrong thing without its numbers: the same mistake in a game that went a little differently */
inline std::string kind_of(const std::string &wrong)
{
    std::string s;

    for (const char c : wrong) {
        if (!isdigit((unsigned char)c)) {
            s += c;
        }
    }
    return s;
}

/* these actions, or as many new ideas */
template <class Play> Played play(unsigned seed, int ideas, const std::vector<Action> *again = nullptr)
{
    Played p;

    start_fresh();
    Play game(seed);
    const size_t count = again ? again->size() : (size_t)ideas;
    for (size_t n = 0; n < count && p.wrong.empty(); n++) {
        p.actions.push_back(again ? (*again)[n] : game.idea());
        const Action &a = p.actions.back();
        if (setting("PLAY_SHOW", 0)) {
            fprintf(stderr, "%s: %s %d %d, then %d ticks\n", Play::NAMES[a.who], a.verb.c_str(), a.a, a.b, a.ticks);
        }
        p.wrong = game.play(a);
    }
    if (p.wrong.empty()) {
        p.wrong = game.at_the_end();
    }
    return p;
}

/* fewer and fewer actions, as long as the same thing goes wrong; for a minute (PLAY_SHORTEN), a long game takes many */
template <class Play> Played shorten(unsigned seed, Played p)
{
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(setting("PLAY_SHORTEN", 60));

    for (size_t part = std::max<size_t>(1, p.actions.size() / 2); part; part /= 2) {
        for (size_t from = 0; from < p.actions.size() && std::chrono::steady_clock::now() < end;) {
            std::vector<Action> fewer = p.actions;
            fewer.erase(fewer.begin() + (long)from, fewer.begin() + (long)std::min(from + part, fewer.size()));
            const Played less = play<Play>(seed, 0, &fewer);
            if (kind_of(less.wrong) == kind_of(p.wrong)) {
                p = less;
            } else {
                from += part;
            }
        }
    }
    return p;
}

template <class Play> std::string story(unsigned seed, const Played &p)
{
    std::string s = "game " + std::to_string(seed) + ": " + p.wrong + "\nafter:\n";

    for (const Action &a : p.actions) {
        s += std::string("  ") + Play::NAMES[a.who] + ": " + a.verb + " " + std::to_string(a.a) + " " +
             std::to_string(a.b) + ", then " + std::to_string(a.ticks) + " ticks\n";
    }
    return s;
}

template <class Play> void games(int count, int actions)
{
    const unsigned first = (unsigned)setting("PLAY_SEED", 1);

    count = setting("PLAY_GAMES", count);
    actions = setting("PLAY_ACTIONS", actions);
    for (unsigned seed = first; seed < first + (unsigned)count; seed++) {
        const Played p = play<Play>(seed, actions);
        if (!p.wrong.empty()) {
            MESSAGE("game ", seed, ", action ", p.actions.size(), ": ", p.wrong, "; now with fewer actions");
            FAIL_CHECK(story<Play>(seed, shorten<Play>(seed, p)));
            return;
        }
    }
    CHECK(count > 0);
}

} // namespace random_play

#endif
