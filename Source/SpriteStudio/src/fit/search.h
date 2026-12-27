/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* A search for the values that score best, for scores nothing is known about but what they are: an evolution strategy
   that learns how far to go in each value (sep-CMA-ES: Ros and Hansen, 2008). */
#ifndef FIGURES_SEARCH_H
#define FIGURES_SEARCH_H

#include <functional>
#include <vector>

struct SearchValue {
    double start;
    double step; /* how far off it may well be */
    double least, most;
};

struct SearchOptions {
    int rounds = 50;
    int tries = 20; /* in each round */
    unsigned workers = 1;
    unsigned seed = 1; /* the same seed finds the same */
};

struct Found {
    std::vector<double> values;
    double score = 0; /* never less than the start's */
};

/* the places of the scores, the highest first; of equal ones the first */
std::vector<size_t> best_first(const std::vector<double> &scores);

/* `score`: the higher the better; it is called from several threads */
Found search(const std::vector<SearchValue> &values, const std::function<double(const std::vector<double> &)> &score,
             const SearchOptions &options);

#endif
