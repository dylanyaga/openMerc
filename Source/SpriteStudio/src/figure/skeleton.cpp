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

namespace {

/* the bone from one point to another */
PlacedBone from_to(const Vec3 &a, const Vec3 &b)
{
    const Vec3 way = b - a, along = unit(way), front = unit(cross(along, Vec3{0.001, 0.002, 1}));

    return {a, along, front, cross(along, front), std::sqrt(dot(way, way))};
}

/* one of a spider's legs: where it stands, and how it moves from there */
struct SpiderLeg {
    double angle, knee_out, knee_up, foot_out;
    double swing, lift, reach;
};

constexpr int SPIDER_PAIRS = 4;

/* pair by pair from the front, the right one first */
std::array<std::array<SpiderLeg, 2>, SPIDER_PAIRS> spider_legs(const SpiderBody &b, const Pose &p)
{
    return {{{{{b.angle1, b.knee_out1, b.knee_up1, b.foot_out1, p.right_swing1, p.right_lift1, p.right_reach1},
               {b.angle1, b.knee_out1, b.knee_up1, b.foot_out1, p.left_swing1, p.left_lift1, p.left_reach1}}},
             {{{b.angle2, b.knee_out2, b.knee_up2, b.foot_out2, p.right_swing2, p.right_lift2, p.right_reach2},
               {b.angle2, b.knee_out2, b.knee_up2, b.foot_out2, p.left_swing2, p.left_lift2, p.left_reach2}}},
             {{{b.angle3, b.knee_out3, b.knee_up3, b.foot_out3, p.right_swing3, p.right_lift3, p.right_reach3},
               {b.angle3, b.knee_out3, b.knee_up3, b.foot_out3, p.left_swing3, p.left_lift3, p.left_reach3}}},
             {{{b.angle4, b.knee_out4, b.knee_up4, b.foot_out4, p.right_swing4, p.right_lift4, p.right_reach4},
               {b.angle4, b.knee_out4, b.knee_up4, b.foot_out4, p.left_swing4, p.left_lift4, p.left_reach4}}}}};
}

/* its three bones, from its root down; `side`: of y */
std::array<PlacedBone, 3> placed_leg(const SpiderLeg &leg, const Vec3 &root, double side, double ground)
{
    constexpr double MIDDLE_OUT = 0.18; /* how far the middle joint bows out */
    const double a = radians(leg.angle - leg.swing);
    const Vec3 way{std::cos(a), std::sin(a) * side, 0};
    const Vec3 knee = root + way * (leg.knee_out + leg.reach / 2) + Vec3{0, 0, leg.knee_up + leg.lift / 2};
    Vec3 tip = root + way * (leg.foot_out + leg.reach);

    tip.z = ground + leg.lift;
    const Vec3 middle = knee + (tip - knee) * 0.5 + way * (leg.knee_out * MIDDLE_OUT);

    return {from_to(root, knee), from_to(knee, middle), from_to(middle, tip)};
}

} // namespace

Skeleton place_spider(const SpiderBody &body, const Pose &pose)
{
    constexpr double HIPS_LONG = 10;
    Skeleton s;
    const Vec3 moved{pose.forward, 0, pose.rise};
    const Vec3 under = moved + Vec3{0, 0, body.ground + body.height}, joints = under + Vec3{0, 0, body.hips};
    const Vec3 head = under + Vec3{body.front + 1.1, 0, 0};
    const auto legs = spider_legs(body, pose);

    for (const Side which : {Side::Right, Side::Left}) {
        const double side = which == Side::Left ? 1 : -1; /* of y */
        const auto forwards = [side](const Vec3 &from, double length) {
            return PlacedBone{from, {1, 0, 0}, {0, 0, 1}, {0, side, 0}, length};
        };
        PlacedBone &abdomen = s.bone(Bone::Abdomen, which);

        s.bone(Bone::Hips, which) = forwards(under, HIPS_LONG * body.trunk);
        s.bone(Bone::Head, which) = forwards(head, HIPS_LONG * body.head);
        s.bone(Bone::Spit, which) = forwards(head + Vec3{2.9, 0, 1.5} * body.head, std::max(0.0, pose.spit));
        abdomen = from_to(joints, joints + Vec3{-body.abdomen, 0, 0.6});
        abdomen.out = {0, -1, 0}; /* its front is its back, as of the head, so a marking there is on top */
        abdomen.front = unit(cross(abdomen.along, abdomen.out));
        for (int pair = 0; pair < SPIDER_PAIRS; pair++) {
            const Vec3 root = joints + Vec3{body.front * (0.75 - 0.25 * pair), side * body.leg_root, 0};
            const SpiderLeg &leg = legs[(size_t)pair][which == Side::Left ? 1 : 0];
            int bone = (int)Bone::Upper1 + 3 * pair;

            for (const PlacedBone &placed : placed_leg(leg, root, side, body.ground + moved.z)) {
                s.bone((Bone)bone++, which) = placed;
            }
        }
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
