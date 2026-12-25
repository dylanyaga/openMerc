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

Skeleton place_spider(const SpiderBody &body, const Pose &pose)
{
    constexpr double HIPS_LONG = 10, MIDDLE_OUT = 0.18; /* how far the middle joint of a leg bows out */
    Skeleton s;
    const Vec3 moved{pose.forward, 0, pose.rise};
    const Vec3 under = moved + Vec3{0, 0, body.ground + body.height}, joints = under + Vec3{0, 0, body.hips};
    const auto from_to = [](const Vec3 &a, const Vec3 &b) {
        const Vec3 way = b - a, along = unit(way), front = unit(cross(along, Vec3{0.001, 0.002, 1}));

        return PlacedBone{a, along, front, cross(along, front), std::sqrt(dot(way, way))};
    };
    const struct {
        double angle, knee_out, knee_up, foot_out;
    } pairs[] = {{body.angle1, body.knee_out1, body.knee_up1, body.foot_out1},
                 {body.angle2, body.knee_out2, body.knee_up2, body.foot_out2},
                 {body.angle3, body.knee_out3, body.knee_up3, body.foot_out3},
                 {body.angle4, body.knee_out4, body.knee_up4, body.foot_out4}};

    const struct {
        double swing, lift, reach;
    } moves[4][2] = {{{pose.right_swing1, pose.right_lift1, pose.right_reach1},
                      {pose.left_swing1, pose.left_lift1, pose.left_reach1}},
                     {{pose.right_swing2, pose.right_lift2, pose.right_reach2},
                      {pose.left_swing2, pose.left_lift2, pose.left_reach2}},
                     {{pose.right_swing3, pose.right_lift3, pose.right_reach3},
                      {pose.left_swing3, pose.left_lift3, pose.left_reach3}},
                     {{pose.right_swing4, pose.right_lift4, pose.right_reach4},
                      {pose.left_swing4, pose.left_lift4, pose.left_reach4}}};

    for (int i = 0; i < 2; i++) {
        const double side = i ? 1 : -1; /* of y */
        const auto put = [&s, i](int b, const PlacedBone &p) {
            s.bones[b][i] = p;
        };

        put((int)Bone::Hips, {under, {1, 0, 0}, {0, 0, 1}, {0, side, 0}, HIPS_LONG * body.trunk});
        const Vec3 head = under + Vec3{body.front + 1.1, 0, 0};

        put((int)Bone::Head, {head, {1, 0, 0}, {0, 0, 1}, {0, side, 0}, HIPS_LONG * body.head});
        PlacedBone abdomen = from_to(joints, joints + Vec3{-body.abdomen, 0, 0.6});

        abdomen.out = {0, -1, 0}; /* its front is its back, as of the head, so a marking there is on top */
        abdomen.front = unit(cross(abdomen.along, abdomen.out));
        put((int)Bone::Abdomen, abdomen);
        for (int leg = 0; leg < 4; leg++) {
            const double a = radians(pairs[leg].angle - moves[leg][i].swing), lift = moves[leg][i].lift,
                         reach = moves[leg][i].reach;
            const Vec3 way{std::cos(a), std::sin(a) * side, 0};
            const Vec3 hip = joints + Vec3{body.front * (0.75 - 0.25 * leg), side * body.leg_root, 0};
            const Vec3 knee = hip + way * (pairs[leg].knee_out + reach / 2) + Vec3{0, 0, pairs[leg].knee_up + lift / 2};
            Vec3 tip = hip + way * (pairs[leg].foot_out + reach);

            tip.z = body.ground + moved.z + lift;
            const Vec3 middle = knee + (tip - knee) * 0.5 + way * (pairs[leg].knee_out * MIDDLE_OUT);
            const int first = (int)Bone::Upper1 + 3 * leg;

            put(first, from_to(hip, knee));
            put(first + 1, from_to(knee, middle));
            put(first + 2, from_to(middle, tip));
        }
        put((int)Bone::Spit,
            {head + Vec3{2.9, 0, 1.5} * body.head, {1, 0, 0}, {0, 0, 1}, {0, side, 0}, std::max(0.0, pose.spit)});
    }
    const Turn spun = about_z(pose.spin); /* about where it stands */
    const Vec3 floor = moved + Vec3{0, 0, body.ground};

    for (auto &pair : s.bones) {
        for (PlacedBone &b : pair) {
            b.from = floor + spun * (b.from - floor) * body.size; /* its size is about the floor under it */
            b.length *= body.size;
            b.along = spun * b.along;
            b.front = spun * b.front;
            b.out = spun * b.out;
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
