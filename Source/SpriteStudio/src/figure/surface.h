/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The surface of a figure in a pose, as triangles. */
#ifndef FIGURES_SURFACE_H
#define FIGURES_SURFACE_H

#include <array>
#include <string>
#include <vector>

#include "figure/clear_arms.h"
#include "figure/figure.h"
#include "figure/skeleton.h"
#include "figure/skin.h"

struct Surface {
    struct Corner {
        Vec3 at, normal; /* the normal points outwards */
        /* Where it is on the part, for an emblem there, whatever bends or pushes the cloth: pixels to his right (on an
           arm to the front), and down from the upper end of the bone. */
        double aside = 0, down = 0;
        double ahead = 0; /* the other way across: with `aside` it goes round the part, for a pattern */
    };
    struct Triangle {
        std::array<int, 3> corners;
        int material;
        int emblem = -1; /* the one on it */
        int piece = 0;   /* what it is of */
    };
    /* a part on one of his two sides, for who asks what is seen where */
    struct Piece {
        std::string name;
        Bone bone;
        Side side;
        Place worn_at;
        Hang hang;
        bool plate, torn; /* what is under it may be seen beside it, or through its holes */
    };
    struct Emblem {
        Place place;
        Drawing drawing;
        double middle; /* pixels down from the upper end of the bone */

        /* the picture's material at a place of the part, or the cloth's where it is empty */
        int material_at(double aside, double down, int cloth) const;
    };

    std::vector<Corner> corners;
    std::vector<Triangle> triangles;
    std::vector<Emblem> emblems;
    std::vector<Material> materials;
    std::vector<Piece> pieces;
};

/* adds the part as it is on this one of the bones it hangs on (its mirror image comes with the bone's `out`) */
void add_part(Surface &surface, const Part &part, const PlacedBone &bone, const Mesh &mesh = {});

/* All parts of the figure that are seen, with its sliders where they are. `arms`: of arms_in_motion(), if the picture is one
   of several. */
Surface figure_surface(const Figure &figure, const Pose &pose, const Mesh &mesh = {}, const ArmTurns &arms = {});

#endif
