/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "edit/pictures.h"

#include <algorithm>

#include "draw/parallel.h"

void Pictures::follow(const Document &document)
{
    if (any && revision == document.revision()) {
        return;
    }
    figure = document.figure();
    poses = document.poses();
    revision = document.revision();
    any = true;
    drawn.clear();
    all.clear();
    for (const std::vector<SetPicture> &some : {set_pictures(poses), chained_pictures(poses)}) {
        for (const SetPicture &p : some) {
            all.emplace(p.offset, p);
        }
    }
}

void Pictures::want(const std::vector<int> &offsets)
{
    std::vector<const SetPicture *> missing;

    for (const int offset : offsets) {
        const auto wanted = all.find(offset);

        if (wanted != all.end() && !drawn.contains(offset) &&
            std::ranges::find(missing, &wanted->second) == missing.end()) {
            missing.push_back(&wanted->second);
        }
    }
    if (missing.empty()) { /* as in most frames */
        return;
    }
    std::vector<Picture> made = draw_pictures(figure, poses, missing, {}, cores(1));

    for (size_t i = 0; i < missing.size(); i++) {
        drawn[missing[i]->offset] = std::move(made[i]);
    }
}

const Picture &Pictures::at(int offset)
{
    want({offset});
    return drawn[offset];
}
