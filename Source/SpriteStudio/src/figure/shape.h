/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The sliders for a body: each changes lengths and widths together, so whoever moves it needs to know nothing of rings
   and bones. */
#ifndef FIGURES_SHAPE_H
#define FIGURES_SHAPE_H

#include <array>

struct Figure;

enum class Shape {
    Size,
    Build,
    Head,
    Shoulders,
    Chest,
    Belly,
    Hips,
    Torso,
    Arms,
    Legs,
    ArmWidth,
    LegWidth,
    Weapon,
    Count
};

inline constexpr int SHAPES = (int)Shape::Count;

struct ShapeSlider {
    const char *name;
    const char *help;
    double least, most; /* percent; 100 is as he is */
};

inline constexpr ShapeSlider SHAPE_SLIDERS[SHAPES] = {
        {"Size", "The whole body, clothes too: a child or a giant.", 50, 130},
        {"Build", "Thin or stout, at the same height.", 60, 180},
        {"Head", "The head with its hair and hat.", 60, 180},
        {"Shoulders", "How broad the body is at the top.", 60, 160},
        {"Chest", "How far the chest stands out.", 40, 220},
        {"Belly", "How far the belly stands out.", 40, 260},
        {"Hips", "How broad the body is below, with the seat.", 60, 180},
        {"Upper body", "Its length, from the hips to the neck.", 60, 150},
        {"Arm length", "Without the hands.", 60, 160},
        {"Leg length", "From the hips to the ankles.", 50, 150},
        {"Arm width", "Arms and hands with what is on them.", 50, 220},
        {"Leg width", "Legs and feet with what is on them.", 50, 220},
        {"Weapon length", "Of the thing in the right hand.", 30, 200},
};

/* where each slider stands, in percent */
using ShapeValues = std::array<double, SHAPES>;

inline constexpr ShapeValues AS_HE_IS = [] {
    ShapeValues v{};

    v.fill(100);
    return v;
}();

/* The figure as its sliders make it, with all of them back at 100. Colours, names and the number of parts stay. The order
   in which someone moved them makes no difference. */
Figure shaped(const Figure &figure);

#endif
