/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "figure/skeleton.h"

#include <algorithm>

namespace {

/* a bone that goes up or, as the limbs do, down in the frame `t` */
PlacedBone upright(const Vec3 &from, const Turn &t, double side, double length)
{
    return {from, t.z, t.x, t.y * side, length};
}

PlacedBone hanging(const Vec3 &from, const Turn &t, double side, double length)
{
    return {from, t.z * -1, t.x, t.y * side, length};
}

struct ArmAngles {
    double raise, out, turn, elbow;
};

struct LegAngles {
    double raise, out, knee, ankle;
};

} // namespace

Skeleton place_bones(const Body &body, const Pose &pose)
{
    Skeleton s;
    const auto put = [&s](Bone b, int side, const PlacedBone &p) {
        s.bones[(int)b][side] = p;
    };
    const Turn torso = about_z(pose.twist) * about_y(pose.lean) * about_x(pose.sway);
    const Turn head = torso * about_z(pose.look) * about_y(pose.nod);
    const Vec3 hips; /* the ground comes to them at the end */
    const Vec3 neck = hips + torso.z * body.torso, skull = neck + torso.z * body.neck;
    const ArmAngles arms[2] = {{pose.right_arm, pose.right_arm_out, pose.right_arm_turn, pose.right_elbow},
                               {pose.left_arm, pose.left_arm_out, pose.left_arm_turn, pose.left_elbow}};
    const LegAngles legs[2] = {{pose.right_leg, pose.right_leg_out, pose.right_knee, pose.right_ankle},
                               {pose.left_leg, pose.left_leg_out, pose.left_knee, pose.left_ankle}};
    double lowest = 0;

    for (int i = 0; i < 2; i++) {
        const double side = i ? 1 : -1; /* of y */

        put(Bone::Hips, i, upright(hips, {}, side, body.torso));
        put(Bone::Torso, i, upright(hips, torso, side, body.torso));
        put(Bone::Neck, i, upright(neck, torso, side, body.neck));
        put(Bone::Head, i, upright(skull, head, side, body.head));

        const Turn upper = torso * about_x(side * arms[i].out) * about_y(-arms[i].raise) * about_z(side * arms[i].turn);
        const Turn fore = upper * about_y(-arms[i].elbow);
        const Vec3 shoulder = hips + torso * Vec3{0, side * body.shoulder, body.torso - body.shoulder_drop};
        const Vec3 elbow = shoulder - upper.z * body.upper_arm, wrist = elbow - fore.z * body.forearm;
        const Turn held = i ? fore : fore * about_x(side * pose.weapon_out) * about_y(-pose.weapon);

        put(Bone::UpperArm, i, hanging(shoulder, upper, side, body.upper_arm));
        put(Bone::Forearm, i, hanging(elbow, fore, side, body.forearm));
        put(Bone::Hand, i, hanging(wrist, fore, side, body.hand));
        put(Bone::Weapon, i, hanging(wrist - fore.z * (body.hand / 2), held, side, body.weapon));

        const Turn thigh = about_x(side * legs[i].out) * about_y(-legs[i].raise);
        const Turn shin = thigh * about_y(legs[i].knee), foot = shin * about_y(-legs[i].ankle);
        const Vec3 joint = hips + Vec3{0, side * body.hip, 0};
        const Vec3 knee = joint - thigh.z * body.thigh, ankle = knee - shin.z * body.shin;

        put(Bone::Thigh, i, hanging(joint, thigh, side, body.thigh));
        put(Bone::Shin, i, hanging(knee, shin, side, body.shin));
        put(Bone::Foot, i, {ankle, foot.x, foot.z, foot.y * side, body.foot});

        const double heel = (ankle + foot * Vec3{-body.heel, 0, -body.ankle}).z;
        const double toes = (ankle + foot * Vec3{body.foot, 0, -body.ankle}).z;

        lowest = std::min({lowest, heel, toes});
    }
    for (auto &pair : s.bones) {
        for (PlacedBone &b : pair) {
            b.from += {pose.forward, 0, pose.rise - lowest};
        }
    }
    return s;
}

PoseSet PoseSet::still(const Pose &stand)
{
    PoseSet s;

    s.stand = stand;
    s.walk.fill(stand);
    for (auto &a : s.actions) {
        a.fill(stand);
    }
    return s;
}
