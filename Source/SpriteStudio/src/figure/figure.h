/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* A figure: the measures of its body, the parts on its bones and what they are made of. */
#ifndef FIGURES_FIGURE_H
#define FIGURES_FIGURE_H

#include <numbers>
#include <string>
#include <vector>

#include "figure/shape.h"

/* The lengths of a body in pixels. A thing in the right hand is as long as `weapon`. */
struct Body {
    double thigh = 13.3, shin = 13.5, ankle = 1.6, foot = 4.6, heel = 1.4, hip = 2.4;
    double torso = 14.8, shoulder = 5, shoulder_drop = 1.7, neck = 1, head = 7.2;
    double upper_arm = 8.4, forearm = 7.8, hand = 2.4, weapon = 17;

    bool operator==(const Body &) const = default;
};

struct BodyMeasure {
    const char *name;
    double Body::*value;
};

inline constexpr double LONGEST = 60; /* of any length or width, in pixels: nothing longer fits into a picture */

inline constexpr BodyMeasure BODY_MEASURES[] = {
        {"thigh", &Body::thigh},
        {"shin", &Body::shin},
        {"ankle", &Body::ankle}, /* above the sole */
        {"foot", &Body::foot},   /* from the ankle to the toes */
        {"heel", &Body::heel},   /* behind the ankle */
        {"hip", &Body::hip},     /* from the middle to a leg */
        {"torso", &Body::torso},
        {"shoulder", &Body::shoulder},           /* from the middle to an arm */
        {"shoulder_drop", &Body::shoulder_drop}, /* below the torso's end */
        {"neck", &Body::neck},
        {"head", &Body::head},
        {"upper_arm", &Body::upper_arm},
        {"forearm", &Body::forearm},
        {"hand", &Body::hand},
        {"weapon", &Body::weapon},
};

/* What a spider is measured by (no name of these may be one of a person's, BODY_MEASURES), in pixels but for the
   angles, which are degrees from straight ahead. Its four pairs of legs are counted from the front. */
struct SpiderBody {
    double height = 10.6;  /* the middle of its underside above the tips of its legs */
    double hips = 1.8;     /* the leg joints above that */
    double ground = 7.7;   /* how high above the middle of the tile the legs' tips are drawn */
    double front = 6.3;    /* from the middle to the head's end of the body */
    double leg_root = 1.7; /* from the middle to a leg */
    double abdomen = 5;    /* the length of the rear part */
    double angle1 = 51.8, knee_out1 = 9, knee_up1 = 1.5, foot_out1 = 18.7;
    double angle2 = 74.2, knee_out2 = 10.6, knee_up2 = 0.8, foot_out2 = 17.9;
    double angle3 = 98.5, knee_out3 = 8.7, knee_up3 = 1.2, foot_out3 = 18.6;
    double angle4 = 146.2, knee_out4 = 9.1, knee_up4 = 1, foot_out4 = 18.7;
    /* what the sliders make of it, 1 as it is; in no file */
    double size = 1, head = 1, trunk = 1;

    bool operator==(const SpiderBody &) const = default;
};

struct SpiderMeasure {
    const char *name;
    double SpiderBody::*value;
    double most; /* from 0 */
};

inline constexpr SpiderMeasure SPIDER_MEASURES[] = {
        {"height", &SpiderBody::height, 60},     {"hips", &SpiderBody::hips, 60},
        {"ground", &SpiderBody::ground, 60},     {"front", &SpiderBody::front, 60},
        {"leg_root", &SpiderBody::leg_root, 60}, {"abdomen", &SpiderBody::abdomen, 60},
        {"angle1", &SpiderBody::angle1, 180},    {"knee_out1", &SpiderBody::knee_out1, 60},
        {"knee_up1", &SpiderBody::knee_up1, 60}, {"foot_out1", &SpiderBody::foot_out1, 60},
        {"angle2", &SpiderBody::angle2, 180},    {"knee_out2", &SpiderBody::knee_out2, 60},
        {"knee_up2", &SpiderBody::knee_up2, 60}, {"foot_out2", &SpiderBody::foot_out2, 60},
        {"angle3", &SpiderBody::angle3, 180},    {"knee_out3", &SpiderBody::knee_out3, 60},
        {"knee_up3", &SpiderBody::knee_up3, 60}, {"foot_out3", &SpiderBody::foot_out3, 60},
        {"angle4", &SpiderBody::angle4, 180},    {"knee_out4", &SpiderBody::knee_out4, 60},
        {"knee_up4", &SpiderBody::knee_up4, 60}, {"foot_out4", &SpiderBody::foot_out4, 60},
};

/* what kind of body a figure has; its file says it */
enum class BodyKind {
    Person,
    Spider,
    Lizard, /* moves like a person, but wears only what is made for lizards */
    Count
};

inline constexpr int KINDS = (int)BodyKind::Count;
inline constexpr const char *KIND_NAMES[KINDS] = {"person", "spider", "lizard"};

/* What a part can hang on. Each has a direction (`along`) and a front:
   Hips, Torso, Neck and Head go up, their front is his front. Thigh, Shin, arms and hands go down to their end, their
   front is his front as he stands. The foot goes to the toes, its front is up. The weapon goes from the hand to its
   point; its front is on the side of the forearm's front.
   A spider has Hips and Abdomen, and three bones to a leg. Its hips lie along its body, forwards from the middle of its
   underside, ten pixels long, their front up; its abdomen goes back from above there. */
enum class Bone {
    Hips, /* from the middle between the legs, upright whatever the torso does, as long as the torso */
    Torso,
    Neck,
    Head,
    UpperArm,
    Forearm,
    Hand,
    Weapon,
    Thigh,
    Shin,
    Foot,
    Abdomen,
    Upper1, /* a spider's legs, pair by pair from the front: from the body to the knee, and two to the tip */
    Middle1,
    Lower1,
    Upper2,
    Middle2,
    Lower2,
    Upper3,
    Middle3,
    Lower3,
    Upper4,
    Middle4,
    Lower4,
    Spit, /* from before its mouth forwards, as long as the pose says; nothing on it is seen at no length */
    Count
};

inline constexpr int BONES = (int)Bone::Count;
inline constexpr const char *BONE_NAMES[BONES] = {
        "hips",    "torso",    "neck",    "head",    "upper arm", "forearm", "hand",    "weapon",   "thigh",
        "shin",    "foot",     "abdomen", "upper 1", "middle 1",  "lower 1", "upper 2", "middle 2", "lower 2",
        "upper 3", "middle 3", "lower 3", "upper 4", "middle 4",  "lower 4", "spit"};

/* is this one of the bones of this kind of body? */
inline constexpr bool has_bone(BodyKind kind, Bone b)
{
    return kind == BodyKind::Spider ? b == Bone::Hips || b == Bone::Head || b >= Bone::Abdomen : b < Bone::Abdomen;
}

/* on which side of him; on a bone he has only one of, `Both` is the part and its mirror image */
enum class Side {
    Right,
    Left,
    Both,
    Middle, /* once; only on a bone he has one of */
    Count
};

inline constexpr int SIDES = (int)Side::Count;
inline constexpr const char *SIDE_NAMES[SIDES] = {"right", "left", "both", "middle"};

/* the bones he has two of */
inline constexpr bool is_paired(Bone b)
{
    return b >= Bone::UpperArm && b != Bone::Abdomen && b != Bone::Spit;
}

inline constexpr bool is_trunk(Bone b)
{
    return b == Bone::Torso || b == Bone::Hips;
}
inline constexpr bool is_arm(Bone b)
{
    return b == Bone::UpperArm || b == Bone::Forearm || b == Bone::Hand;
}
inline constexpr bool is_leg(Bone b)
{
    return b == Bone::Thigh || b == Bone::Shin || b == Bone::Foot;
}

struct Colour {
    double r = 0, g = 0, b = 0;

    bool operator==(const Colour &) const = default;
};

/* darker marks on a surface, fixed to the part as the grain is */
enum class Pattern {
    Plain,
    Stripes,
    Spots,
    Scales,
    Fur, /* tufts, which stand off the part too */
    Count
};

inline constexpr int PATTERNS = (int)Pattern::Count;
inline constexpr const char *PATTERN_NAMES[PATTERNS] = {"plain", "stripes", "spots", "scales", "fur"};

/* How a surface takes the light, in percent: always there, by the light that falls on it, and a shine that is the
   narrower the higher `sharpness`. `grain` is how unevenly: each pixel of a part is that much lighter or darker at
   most, the same one in every pose. */
struct Material {
    std::string name;
    Colour colour;
    double ambient = 20, diffuse = 70, shine = 10, sharpness = 6, grain = 0;
    Pattern pattern = Pattern::Plain;
    double marked = 0; /* how much darker or lighter the pattern makes it, in percent */

    bool operator==(const Material &) const = default;
};

/* One cross-section of a part. Its outline seen from the front is `wide` over `at`, seen from the side `fore` and
   `back` over `at`. */
struct Ring {
    double at = 0;             /* percent of the bone's length; under 0 and over 100 are beyond its ends */
    double wide = 0;           /* pixels to either side */
    double fore = 0, back = 0; /* pixels to the front and to the back */

    bool operator==(const Ring &) const = default;
    /* pixels to the front, or to the back if `front` is under 0 */
    double towards(double front) const
    {
        return front > 0 ? fore : back;
    }
    /* about how many pixels it is around it */
    double girth() const
    {
        return std::numbers::pi * (wide + (fore + back) / 2);
    }
    /* there, and so much of it in every direction */
    Ring shrunk(double share) const
    {
        return {at, wide * share, fore * share, back * share};
    }
};

/* Whether a part on the hips is cloth that hangs free. The legs push it out where they are, and from there it falls
   straight down. */
enum class Hang {
    No,
    Closed, /* all around him: a robe, a skirt */
    Open,   /* open in front: a cloak; only what is behind it pushes it out */
    Flap,   /* a narrow piece in front of him or behind him: the legs push it to that side only */
    Count
};

inline constexpr int HANGS = (int)Hang::Count;
inline constexpr const char *HANG_NAMES[HANGS] = {"no", "closed", "open", "flap"};

/* Where something is worn. There is one thing at a place; what comes later in this list lies over what comes before.
   At a limb it is what the limb is made of, if that is not whole flesh: bare bones, or rotten flesh over them. The last
   ones have an emblem: a small picture on whatever he wears there, or on his skin. */
enum class Place {
    Body, /* not worn: he himself */
    Head,
    Trunk,
    RightArm,
    LeftArm,
    RightLeg,
    LeftLeg,
    Hair,
    Beard,
    Top,
    Legs,
    Feet,
    Arms,
    Over, /* a tunic or tabard over the top, hanging over the legs */
    Shoulders,
    Back,
    Tail,
    Hat,
    Weapon,
    OnChest,
    OnBack,
    OnRightSleeve,
    OnLeftSleeve,
    Count
};

inline constexpr int PLACES = (int)Place::Count;
inline constexpr const char *PLACE_NAMES[PLACES] = {"body",
                                                    "head",
                                                    "trunk",
                                                    "right arm",
                                                    "left arm",
                                                    "right leg",
                                                    "left leg",
                                                    "hair",
                                                    "beard",
                                                    "top",
                                                    "legs",
                                                    "feet",
                                                    "arms",
                                                    "over",
                                                    "shoulders",
                                                    "back",
                                                    "tail",
                                                    "hat",
                                                    "weapon",
                                                    "on the chest",
                                                    "on the back",
                                                    "on the right sleeve",
                                                    "on the left sleeve"};

inline constexpr bool is_limb(Place p)
{
    return p > Place::Body && p < Place::Hair;
}
inline constexpr bool is_emblem(Place p)
{
    return p >= Place::OnChest && p < Place::Count;
}

/* Can somebody of this kind have at this place what is made for that one? Everybody has only his own, but a lizard wields
   what people do, and an emblem is paint. */
inline constexpr bool fits(BodyKind made_for, BodyKind who, Place place)
{
    return made_for == who ||
           (made_for == BodyKind::Person && who == BodyKind::Lizard && (place == Place::Weapon || is_emblem(place)));
}
inline constexpr bool is_sleeve(Place p)
{
    return p == Place::OnRightSleeve || p == Place::OnLeftSleeve;
}
/* the side of a limb or a sleeve he has two of; of the others both */
inline constexpr Side side_of(Place p)
{
    return p == Place::RightArm || p == Place::RightLeg || p == Place::OnRightSleeve ? Side::Right
           : p == Place::LeftArm || p == Place::LeftLeg || p == Place::OnLeftSleeve  ? Side::Left
                                                                                     : Side::Both;
}
/* the same place on his other side; else the place itself */
inline constexpr Place twin_of(Place p)
{
    return side_of(p) == Side::Right ? (Place)((int)p + 1) : side_of(p) == Side::Left ? (Place)((int)p - 1) : p;
}

inline constexpr int MOST_RINGS = 24, MOST_PARTS = 200, MOST_CELLS = 64; /* an emblem has that many to a side */

struct Part {
    std::string name;
    Place place = Place::Body; /* what it belongs to */
    Bone bone = Bone::Torso;
    Side side = Side::Middle;
    size_t material = 0;                   /* in the figure's list */
    double square = 0;                     /* percent: 0 its rings are round, 100 they are boxes */
    double round_start = 0, round_end = 0; /* pixels its ends bulge out; 0 = flat */
    double shift_front = 0, shift_out = 0; /* pixels off the bone, to its front and away from the middle */
    Hang hang = Hang::No;
    bool pointed = false; /* only what hangs open: its lower edge runs down to a point behind him */
    bool edge = false;    /* only of a weapon: its front is an edge, which is turned to whoever is before him */
    bool plate = false;   /* it lies on one side only: what it is worn over is seen beside it (a greave, a claw) */
    /* Worked out by as_seen() from what the part belongs to, not written into a file. Percent: so much of its length hangs
       in tongues if its lower end is loose, and the more, the more holes there are in it. */
    double torn = 0;
    bool loose = false;
    bool furry = false;          /* this too: what it is made of has the pattern Fur */
    Place worn_at = Place::Body; /* this too: where he wears what it is of, as `place` is his body for all of them */
    Place cloth_of =
            Place::Body; /* and this: the same, but a part of his body that a thing covers counts as that thing */
    bool hinged = false; /* and this: it ends at the waist, where a cloak goes on around the hips to its other half */
    std::vector<size_t> emblems; /* and this: which of his emblems lie on it, by their order */
    std::vector<Ring> rings;     /* at least two, `at` rising */

    bool operator==(const Part &) const = default;
};

/* Is it on this side of him? What is in his middle counts as on the right one, so whoever goes through both sides meets
   it once. */
inline bool is_on(const Part &p, Side side)
{
    return p.side == side || p.side == Side::Both || (p.side == Side::Middle && side == Side::Right);
}

/* The body's part gets this material: tight clothes are the body's own shape in another colour, so they fit everybody */
struct Cover {
    std::string part;
    size_t material = 0;

    bool operator==(const Cover &) const = default;
};

/* the material of whole flesh, by its name: rot takes its place, while his underclothes stay what they are */
inline constexpr const char *SKIN = "skin";

/* The picture of an emblem, in rows of small squares. */
struct Drawing {
    double wide = 8;               /* pixels */
    double up = 0, aside = 0;      /* pixels from the usual spot; aside is to the right for who looks at it */
    std::vector<size_t> materials; /* in the figure's list */
    std::vector<std::string> rows; /* all as long: '1' is the first of the materials, '2' the next; '.' is nothing */

    /* the same width and spot as this one */
    void lie_as(const Drawing &o)
    {
        wide = o.wide;
        up = o.up;
        aside = o.aside;
    }
    bool operator==(const Drawing &) const = default;
};

/* Something he wears or holds, besides the parts that belong to its place. Covers of a limb are its flesh, its parts are
   the bones; on the side that has the limb, whichever side they name. */
struct Worn {
    Place place = Place::Top;
    std::string name;
    std::vector<Cover> covers;      /* a part he does not have is nothing */
    std::vector<std::string> hides; /* parts that are not seen under it */
    double torn = 0;                /* percent; the bones of a limb never are */
    Drawing drawing;                /* of an emblem, which has none of the others */

    bool operator==(const Worn &) const = default;
};

/* A body and what it wears. Without a body (no parts of Place::Body) it is a look, which others can put on. */
struct Figure {
    std::string name;
    std::string poses; /* the name of its pose set */
    Body body;
    BodyKind kind = BodyKind::Person;
    SpiderBody spider; /* its measures, when it is one */
    std::vector<Material> materials;
    std::vector<Part> parts;
    std::vector<Worn> worn; /* in the order of their places */
    ShapeValues shape = AS_HE_IS;

    bool operator==(const Figure &) const = default;
};

#endif
