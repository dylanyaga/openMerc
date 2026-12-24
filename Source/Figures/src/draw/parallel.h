/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Work that is done on several cores. */
#ifndef FIGURES_PARALLEL_H
#define FIGURES_PARALLEL_H

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <thread>
#include <vector>

/* all cores there are, or fewer: `spare` are left to others */
inline unsigned cores(unsigned spare = 0)
{
    const unsigned all = std::max(1u, std::thread::hardware_concurrency());

    return all > spare ? all - spare : 1;
}

/* work(i) for each i under `count`, on so many threads; it comes back when all is done */
template <class Work> void for_each_index(size_t count, unsigned workers, const Work &work)
{
    std::atomic<size_t> next = 0;
    std::vector<std::jthread> threads;

    for (unsigned t = 0; t < std::min<size_t>(workers, count); t++) {
        threads.emplace_back([&] {
            for (size_t i = next++; i < count; i = next++) {
                work(i);
            }
        });
    }
}

#endif
