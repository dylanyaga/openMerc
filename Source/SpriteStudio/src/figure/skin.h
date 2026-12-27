/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The skin of one part: rings of corners around its bone. */
#ifndef FIGURES_SKIN_H
#define FIGURES_SKIN_H

#include <cstddef>
#include <functional>
#include <vector>

#include "figure/figure.h"
#include "figure/skeleton.h"

/* how finely a part is made of triangles */
struct Mesh {
    int around = 16;   /* corners */
    int between = 3;   /* steps from ring to ring */
    int round_end = 3; /* steps of a round end */
};

/* corners around cloth: the tip of a foot far behind him, which pushes cloth out, is narrow */
inline constexpr int CLOTH_AROUND = 72;

/* a cross-section on its way along the bone: the ring, and pixels beyond it (the round ends) */
struct Slice {
    Ring ring;
    double beyond = 0;
    bool closes = false; /* it only closes an end of the part */
};

/* the corners of a part, cross-section by cross-section */
using Corners = std::vector<Vec3>;

/* rings of corners, `around` to a ring, from its lower end up; and the cross-sections they are made from */
struct Skin {
    Corners corners;
    int around;
    std::vector<Slice> slices;
};

/* a corner of a cross-section, as shares of its widths */
struct Around {
    double front, out;
};

/* from the front to `out` and on, round or as square as asked for: the widths stay the same */
std::vector<Around> around_ring(double square, int corners);

/* the mesh a part needs: a tear or a tuft is seen only as well as it is cut into triangles */
Mesh mesh_for(const Part &part, const Mesh &mesh, double bone_length);

/* the cross-sections of a part, from its lower end up. `also`: places on the bone where there has to be one, whatever the
   mesh */
std::vector<Slice> slices(const Part &part, const Mesh &mesh, const std::vector<double> &also = {});

Corners corners_of(const std::vector<Slice> &all, const Part &part, const PlacedBone &bone, int corners);

/* pixels down from the upper end of a bone, of a place so far along it */
double below_top(Bone b, double along, double bone_length);

/* The tufts of a fur stand off its skin and hang over its lower edge; nothing if the part has none. */
using BoneAt = std::function<PlacedBone(size_t)>; /* the bone a cross-section is on, by its number */
void raise_fur(Skin &skin, const Part &part, const BoneAt &bone_at);
void raise_fur(Skin &skin, const Part &part, const PlacedBone &bone);

/* a part that does not hang; `rims` as rims_on() has them */
Skin skin_of(const Part &part, const PlacedBone &bone, const Mesh &mesh, const std::vector<double> &rims = {});

/* Where the things worn over a part end on it, and just beyond: it is pressed in under a boot and free above it, and what
   is between two cross-sections would cut through the boot's edge. */
std::vector<double> rims_on(const Part &part, Side side, const std::vector<Part> &all, double bone_length);

#endif
