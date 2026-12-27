/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* How a figure holds itself: the angles of its joints, and the sets of poses a character's pictures are made from. */
#ifndef FIGURES_POSE_H
#define FIGURES_POSE_H

#include <algorithm>
#include <array>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>

inline constexpr int WALK_FRAMES = 8;
inline constexpr int TURN_FRAMES = 4;
inline constexpr int ACTIONS = 8; /* the kinds of action, in the order of their pictures */
inline constexpr int ACTION_FRAMES = 8;

/* Degrees, but for the last two. All zero: upright, arms and legs hanging straight, the weapon along the forearm.
   `out` is away from the body on either side. */
struct Pose {
    double lean = 0, sway = 0, twist = 0; /* the torso: forwards, to his right, to his left about its own length */
    double nod = 0, look = 0;             /* the head against the torso: forwards, to his left */
    double right_arm = 0, right_arm_out = 0, right_arm_turn = 0,
           right_elbow = 0; /* turn: the elbow's plane, outwards */
    double left_arm = 0, left_arm_out = 0, left_arm_turn = 0, left_elbow = 0;
    double weapon = 0, weapon_out = 0; /* in the right hand, against the forearm: forwards, outwards */
    double right_leg = 0, right_leg_out = 0, right_knee = 0, right_ankle = 0; /* ankle: the toes up */
    double left_leg = 0, left_leg_out = 0, left_knee = 0, left_ankle = 0;
    double cape = 0;              /* how far cloth that is open in front trails behind him */
    double forward = 0, rise = 0; /* pixels: the hips against the middle of the tile, the lower foot above the ground */
    /* a spider's legs, pair by pair from the front: how far forwards of where it stands, in degrees, and how high its
       tip is off the ground, in pixels */
    double right_swing1 = 0, right_lift1 = 0, left_swing1 = 0, left_lift1 = 0;
    double right_swing2 = 0, right_lift2 = 0, left_swing2 = 0, left_lift2 = 0;
    double right_swing3 = 0, right_lift3 = 0, left_swing3 = 0, left_lift3 = 0;
    double right_swing4 = 0, right_lift4 = 0, left_swing4 = 0, left_lift4 = 0;
    /* how much farther out than as it stands a leg reaches, in pixels */
    double right_reach1 = 0, left_reach1 = 0, right_reach2 = 0, left_reach2 = 0;
    double right_reach3 = 0, left_reach3 = 0, right_reach4 = 0, left_reach4 = 0;
    double spin = 0;       /* a spider's whole body turned to its left, degrees */
    double spit = 0;       /* how long the jet from its mouth is, in pixels */
    bool in_irons = false; /* bands around head, wrists and ankles, and neither hat nor weapon, whatever he wears */

    bool operator==(const Pose &) const = default;
};

/* one of a pose's values, by the name it has in a file */
struct PoseValue {
    const char *name;
    double Pose::*value;
    double least, most;
};

inline constexpr PoseValue POSE_VALUES[] = {
        {"lean", &Pose::lean, -90, 120},
        {"sway", &Pose::sway, -60, 60},
        {"twist", &Pose::twist, -90, 90},
        {"nod", &Pose::nod, -80, 80},
        {"look", &Pose::look, -90, 90},
        {"right_arm", &Pose::right_arm, -90, 200},
        {"right_arm_out", &Pose::right_arm_out, -60, 180},
        {"right_arm_turn", &Pose::right_arm_turn, -120, 120},
        {"right_elbow", &Pose::right_elbow, 0, 160},
        {"left_arm", &Pose::left_arm, -90, 200},
        {"left_arm_out", &Pose::left_arm_out, -60, 180},
        {"left_arm_turn", &Pose::left_arm_turn, -120, 120},
        {"left_elbow", &Pose::left_elbow, 0, 160},
        {"weapon", &Pose::weapon, -90, 180},
        {"weapon_out", &Pose::weapon_out, -90, 90},
        {"right_leg", &Pose::right_leg, -90, 130},
        {"right_leg_out", &Pose::right_leg_out, -30, 90},
        {"right_knee", &Pose::right_knee, 0, 160},
        {"right_ankle", &Pose::right_ankle, -80, 60},
        {"left_leg", &Pose::left_leg, -90, 130},
        {"left_leg_out", &Pose::left_leg_out, -30, 90},
        {"left_knee", &Pose::left_knee, 0, 160},
        {"left_ankle", &Pose::left_ankle, -80, 60},
        {"forward", &Pose::forward, -20, 20},
        {"rise", &Pose::rise, -20, 20},
        {"cape", &Pose::cape, 0, 80}, /* the last one: who wears no cloak is fitted without it */
};

/* the values only a spider has; a pose file names those it uses, as it does the others */
inline constexpr PoseValue SPIDER_POSE_VALUES[] = {
        {"right_swing1", &Pose::right_swing1, -60, 60},
        {"right_lift1", &Pose::right_lift1, -5, 15},
        {"left_swing1", &Pose::left_swing1, -60, 60},
        {"left_lift1", &Pose::left_lift1, -5, 15},
        {"right_swing2", &Pose::right_swing2, -60, 60},
        {"right_lift2", &Pose::right_lift2, -5, 15},
        {"left_swing2", &Pose::left_swing2, -60, 60},
        {"left_lift2", &Pose::left_lift2, -5, 15},
        {"right_swing3", &Pose::right_swing3, -60, 60},
        {"right_lift3", &Pose::right_lift3, -5, 15},
        {"left_swing3", &Pose::left_swing3, -60, 60},
        {"left_lift3", &Pose::left_lift3, -5, 15},
        {"right_swing4", &Pose::right_swing4, -60, 60},
        {"right_lift4", &Pose::right_lift4, -5, 15},
        {"left_swing4", &Pose::left_swing4, -60, 60},
        {"left_lift4", &Pose::left_lift4, -5, 15},
        {"right_reach1", &Pose::right_reach1, -10, 15},
        {"left_reach1", &Pose::left_reach1, -10, 15},
        {"right_reach2", &Pose::right_reach2, -10, 15},
        {"left_reach2", &Pose::left_reach2, -10, 15},
        {"right_reach3", &Pose::right_reach3, -10, 15},
        {"left_reach3", &Pose::left_reach3, -10, 15},
        {"right_reach4", &Pose::right_reach4, -10, 15},
        {"left_reach4", &Pose::left_reach4, -10, 15},
        {"spin", &Pose::spin, -360, 360},
        {"spit", &Pose::spit, 0, 20},
};

struct PoseSet {
    std::string name;
    Pose stand;
    std::array<Pose, WALK_FRAMES> walk;
    std::array<std::array<Pose, ACTION_FRAMES>, ACTIONS> actions;
    /* how far each picture of a turn is on its way from one facing to the next, degrees of the 45 */
    std::array<double, TURN_FRAMES> turn{0, 11.2, 22.5, 33.7};
    /* how a person hangs in chains; the same for all of them, so it has a file of its own (IN_CHAINS) */
    std::optional<Pose> in_chains;

    /* everything it can do is standing still */
    static PoseSet still(const Pose &stand);
    bool operator==(const PoseSet &) const = default;
};

/* the pose set that has nothing but how somebody hangs in chains: poses/in_chains.toml */
inline constexpr const char *IN_CHAINS = "in_chains";

/* the actions' names in a file, in the order of their pictures */
inline constexpr const char *ACTION_NAMES[ACTIONS] = {"attack", "pick_up", "attack_around", "attack_other",
                                                      "bow",    "wave",    "give",          "skill"};

/* the poses of "walk" or of an action, from a PoseSet that may be changed or one that may not; nullptr if `motion` is
   neither */
template <class Set> auto *frames_of(Set &poses, std::string_view motion)
{
    static_assert(WALK_FRAMES == ACTION_FRAMES);
    const auto action = std::ranges::find(ACTION_NAMES, motion);

    return motion == "walk"                   ? &poses.walk
           : action == std::end(ACTION_NAMES) ? nullptr
                                              : &poses.actions[(size_t)(action - std::begin(ACTION_NAMES))];
}

#endif
