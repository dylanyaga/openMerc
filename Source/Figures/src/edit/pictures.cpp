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

#include "draw/parallel.h"

void Pictures::follow(const Document &document)
{
    if (any && revision == document.revision()) {
        return;
    }
    figure = document.figure();
    revision = document.revision();
    any = true;
    drawn.clear();
    all.clear();
    for (const SetPicture &p : set_pictures(document.poses())) {
        all.emplace(p.offset, p);
    }
}

void Pictures::want(const std::vector<int> &offsets)
{
    std::vector<std::pair<const SetPicture *, Picture *>> missing;

    for (const int offset : offsets) {
        const auto wanted = all.find(offset);

        if (wanted != all.end() && !drawn.contains(offset)) {
            missing.push_back({&wanted->second, &drawn[offset]});
        }
    }
    for_each_index(missing.size(), cores(1), [&](size_t i) {
        *missing[i].second = draw_figure(figure, missing[i].first->pose, missing[i].first->yaw);
    });
}

const Picture &Pictures::at(int offset)
{
    want({offset});
    return drawn[offset];
}
