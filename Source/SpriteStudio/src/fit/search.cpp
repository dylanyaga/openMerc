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

Found search(const std::vector<SearchValue> &values, const std::function<double(const std::vector<double> &)> &score,
             const SearchOptions &options)
{
    const size_t n = values.size(), tries = (size_t)std::max(4, options.tries), kept = tries / 2;
    const double size = (double)n;
    std::mt19937 random(options.seed);
    std::normal_distribution<double> normal;
    /* everything in steps from the start */
    std::vector<double> mean(n), spread(n, 1), path(n), drift(n);
    std::vector<double> weights(kept);
    double reach = 0.5;
    Found best;

    const auto real = [&values](const std::vector<double> &steps) {
        std::vector<double> out(steps.size());

        for (size_t i = 0; i < out.size(); i++) {
            out[i] = std::clamp(values[i].start + values[i].step * steps[i], values[i].least, values[i].most);
        }
        return out;
    };

    best.values = real(mean);
    best.score = score(best.values);
    if (!n) {
        return best;
    }
    for (size_t i = 0; i < kept; i++) {
        weights[i] = std::log((double)kept + 0.5) - std::log((double)i + 1);
    }
    const double sum = std::accumulate(weights.begin(), weights.end(), 0.0);
    double squares = 0;

    for (double &w : weights) {
        w /= sum;
        squares += w * w;
    }
    /* the strategy's usual rates (Hansen's tutorial), the last two faster because only the diagonal is learned */
    const double parents = 1 / squares, usual = std::sqrt(size) * (1 - 1 / (4 * size) + 1 / (21 * size * size));
    const double path_rate = (parents + 2) / (size + parents + 5);
    const double damping = 1 + 2 * std::max(0.0, std::sqrt((parents - 1) / (size + 1)) - 1) + path_rate;
    const double drift_rate = (4 + parents / size) / (size + 4 + 2 * parents / size), faster = (size + 2) / 3;
    const double one = std::min(1.0, faster * 2 / ((size + 1.3) * (size + 1.3) + parents));
    const double all =
            std::min(1 - one, faster * 2 * (parents - 2 + 1 / parents) / ((size + 2) * (size + 2) + parents));

    for (int round = 1; round <= options.rounds; round++) {
        std::vector<std::vector<double>> drawn(tries, std::vector<double>(n)), steps = drawn;
        std::vector<double> scores(tries);

        for (size_t t = 0; t < tries; t++) {
            for (size_t i = 0; i < n; i++) {
                drawn[t][i] = normal(random);
                steps[t][i] = mean[i] + reach * std::sqrt(spread[i]) * drawn[t][i];
            }
        }
        for_each_index(tries, options.workers, [&](size_t t) { scores[t] = score(real(steps[t])); });
        const std::vector<size_t> order = best_first(scores);

        if (scores[order[0]] > best.score) {
            best = {real(steps[order[0]]), scores[order[0]]};
        }

        double long_path = 0;

        for (size_t i = 0; i < n; i++) {
            double step = 0;

            for (size_t k = 0; k < kept; k++) {
                step += weights[k] * drawn[order[k]][i];
            }
            mean[i] += reach * std::sqrt(spread[i]) * step;
            path[i] = (1 - path_rate) * path[i] + std::sqrt(path_rate * (2 - path_rate) * parents) * step;
            long_path += path[i] * path[i];
            drift[i] = (1 - drift_rate) * drift[i] +
                       std::sqrt(drift_rate * (2 - drift_rate) * parents) * std::sqrt(spread[i]) * step;
            double spread_seen = 0;

            for (size_t k = 0; k < kept; k++) {
                spread_seen += weights[k] * spread[i] * drawn[order[k]][i] * drawn[order[k]][i];
            }
            spread[i] = (1 - one - all) * spread[i] + one * drift[i] * drift[i] + all * spread_seen;
        }
        reach *= std::exp(std::min(1.0, path_rate / damping * (std::sqrt(long_path) / usual - 1)));
    }
    return best;
}
