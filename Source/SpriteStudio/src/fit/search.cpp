/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "fit/search.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <random>

#include "draw/parallel.h"

std::vector<size_t> best_first(const std::vector<double> &scores)
{
    std::vector<size_t> order(scores.size());

    std::iota(order.begin(), order.end(), 0);
    std::ranges::stable_sort(order, std::ranges::greater{}, [&scores](size_t i) { return scores[i]; });
    return order;
}

namespace {

/* The strategy's usual rates (Hansen's tutorial) for so many values, the last two faster because only the diagonal is
   learned. */
struct Rates {
    std::vector<double> weights; /* of the tries that are kept, the best first */
    double parents, usual, path, damping, drift, one, all;

    Rates(size_t values, size_t kept) : weights(kept)
    {
        const double size = (double)values;

        for (size_t i = 0; i < kept; i++) {
            weights[i] = std::log((double)kept + 0.5) - std::log((double)i + 1);
        }
        const double sum = std::accumulate(weights.begin(), weights.end(), 0.0);
        double squares = 0;

        for (double &w : weights) {
            w /= sum;
            squares += w * w;
        }
        const double faster = (size + 2) / 3;

        parents = 1 / squares;
        usual = std::sqrt(size) * (1 - 1 / (4 * size) + 1 / (21 * size * size));
        path = (parents + 2) / (size + parents + 5);
        damping = 1 + 2 * std::max(0.0, std::sqrt((parents - 1) / (size + 1)) - 1) + path;
        drift = (4 + parents / size) / (size + 4 + 2 * parents / size);
        one = std::min(1.0, faster * 2 / ((size + 1.3) * (size + 1.3) + parents));
        all = std::min(1 - one, faster * 2 * (parents - 2 + 1 / parents) / ((size + 2) * (size + 2) + parents));
    }
};

/* where the search looks next, in steps from the start, and what it has learned about that */
class Aim {
  public:
    Aim(size_t values, size_t kept) : rates(values, kept), mean(values), spread(values, 1), path(values), drift(values)
    {}

    /* a try: this draw of random numbers as steps */
    std::vector<double> steps(const std::vector<double> &drawn) const
    {
        std::vector<double> out(drawn.size());

        for (size_t i = 0; i < out.size(); i++) {
            out[i] = mean[i] + reach * std::sqrt(spread[i]) * drawn[i];
        }
        return out;
    }

    /* goes towards the best of these draws, whose numbers `order` has, the best first */
    void learn(const std::vector<std::vector<double>> &drawn, const std::vector<size_t> &order)
    {
        double long_path = 0;

        for (size_t i = 0; i < mean.size(); i++) {
            double step = 0, spread_seen = 0;

            for (size_t k = 0; k < rates.weights.size(); k++) {
                step += rates.weights[k] * drawn[order[k]][i];
                spread_seen += rates.weights[k] * spread[i] * drawn[order[k]][i] * drawn[order[k]][i];
            }
            mean[i] += reach * std::sqrt(spread[i]) * step;
            path[i] = (1 - rates.path) * path[i] + std::sqrt(rates.path * (2 - rates.path) * rates.parents) * step;
            long_path += path[i] * path[i];
            drift[i] = (1 - rates.drift) * drift[i] +
                       std::sqrt(rates.drift * (2 - rates.drift) * rates.parents) * std::sqrt(spread[i]) * step;
            spread[i] =
                    (1 - rates.one - rates.all) * spread[i] + rates.one * drift[i] * drift[i] + rates.all * spread_seen;
        }
        reach *= std::exp(std::min(1.0, rates.path / rates.damping * (std::sqrt(long_path) / rates.usual - 1)));
    }

  private:
    Rates rates;
    std::vector<double> mean, spread, path, drift;
    double reach = 0.5;
};

/* so many steps from the start, as the values themselves */
std::vector<double> values_at(const std::vector<SearchValue> &values, const std::vector<double> &steps)
{
    std::vector<double> out(steps.size());

    for (size_t i = 0; i < out.size(); i++) {
        out[i] = std::clamp(values[i].start + values[i].step * steps[i], values[i].least, values[i].most);
    }
    return out;
}

} // namespace

Found search(const std::vector<SearchValue> &values, const std::function<double(const std::vector<double> &)> &score,
             const SearchOptions &options)
{
    const size_t n = values.size(), tries = (size_t)std::max(4, options.tries);
    std::mt19937 random(options.seed);
    std::normal_distribution<double> normal;
    Found best;

    best.values = values_at(values, std::vector<double>(n));
    best.score = score(best.values);
    if (!n) {
        return best;
    }
    Aim aim(n, tries / 2);

    for (int round = 1; round <= options.rounds; round++) {
        std::vector<std::vector<double>> drawn(tries, std::vector<double>(n)), found(tries);
        std::vector<double> scores(tries);

        for (size_t t = 0; t < tries; t++) {
            for (double &d : drawn[t]) {
                d = normal(random);
            }
            found[t] = values_at(values, aim.steps(drawn[t]));
        }
        for_each_index(tries, options.workers, [&](size_t t) { scores[t] = score(found[t]); });
        const std::vector<size_t> order = best_first(scores);

        if (scores[order[0]] > best.score) {
            best = {found[order[0]], scores[order[0]]};
        }
        aim.learn(drawn, order);
    }
    return best;
}
