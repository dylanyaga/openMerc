/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "edit/fittings.h"

#include "draw/character_set.h"
#include "draw/parallel.h"

void Fittings::show(const std::string &what, const Document &document, int facing, size_t count,
                    const std::function<void(size_t, Figure &)> &put)
{
    if (shown == what && revision == document.revision() && drawn.size() == count) {
        return;
    }
    shown = what;
    revision = document.revision();
    drawn.assign(count, {});
    for_each_index(count, cores(1), [&](size_t i) {
        Figure figure = document.figure();

        put(i, figure);
        drawn[i] = draw_figure(figure, document.poses().stand, facing_yaw(facing));
    });
}
