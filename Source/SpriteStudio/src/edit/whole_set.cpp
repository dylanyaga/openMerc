/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "edit/whole_set.h"

#include <algorithm>
#include <chrono>
#include <set>

#include "edit/stage.h"

void WholeSet::draw(const Document &document, CastAs as)
{
    pictures.clear();
    cut.clear();
    coming = std::async(std::launch::async, [figure = document.figure(), poses = document.poses(), as] {
        return draw_cast(figure, poses, as);
    });
}

const PictureSet *WholeSet::ready()
{
    if (coming.valid() && coming.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        pictures = coming.get();
        cut = losses(pictures);
    }
    return pictures.empty() ? nullptr : &pictures;
}

std::string losses(const PictureSet &pictures)
{
    std::string out;
    const auto count = [](size_t n, const std::string &what) {
        return std::to_string(n) + " " + what + (n == 1 ? "" : "s");
    };

    for (int motion = 0; motion < STAGE_MOTION_COUNT; motion++) {
        std::set<int> cut; /* a turn is seen from more than one side */
        int most = 0;

        for (const int way : STAGE_FACINGS) {
            for (const int offset : motion_pictures(motion, way)) {
                const auto at = pictures.find(offset);

                if (at != pictures.end() && at->second.lost > 0) {
                    cut.insert(offset);
                    most = std::max(most, at->second.lost);
                }
            }
        }
        if (!cut.empty()) {
            out += (out.empty() ? "" : "\n") + std::string(STAGE_MOTIONS[motion].name) + ": " +
                   count(cut.size(), "picture") + ", " + (cut.size() > 1 ? "up to " : "") +
                   count((size_t)most, "pixel");
        }
    }
    return out;
}
