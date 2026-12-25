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
    Body, /* a spider's */
    Abdomen,
    Count
};

inline constexpr int SHAPES = (int)Shape::Count;

struct ShapeSlider {
    const char *name;
    const char *help;
    double least, most;  /* percent; 100 is as he is */
    bool person, spider; /* who has it */
};

inline constexpr ShapeSlider SHAPE_SLIDERS[SHAPES] = {
        {"Size", "The whole body, clothes too: a child or a giant.", 50, 130, true, true},
        {"Build", "Thin or stout, at the same height.", 60, 180, true, false},
        {"Head", "The head with what is on it.", 60, 180, true, true},
        {"Shoulders", "How broad the body is at the top.", 60, 160, true, false},
        {"Chest", "How far the chest stands out.", 40, 220, true, false},
        {"Belly", "How far the belly stands out.", 40, 260, true, false},
        {"Hips", "How broad the body is below, with the seat.", 60, 180, true, false},
        {"Upper body", "Its length, from the hips to the neck.", 60, 150, true, false},
        {"Arm length", "Without the hands.", 60, 160, true, false},
        {"Leg length", "How long the legs are.", 50, 150, true, true},
        {"Arm width", "Arms and hands with what is on them.", 50, 220, true, false},
        {"Leg width", "How thick the legs are, with what is on them.", 50, 220, true, true},
        {"Weapon length", "Of the thing in the right hand.", 30, 200, true, false},
        {"Body", "The middle of a spider, where its legs are.", 60, 200, false, true},
        {"Abdomen", "The rear of a spider: how long and how thick.", 60, 300, false, true},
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
