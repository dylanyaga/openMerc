/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "figure/shape.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "figure/figure.h"

namespace {

constexpr double BELLY = 18;   /* percent of the torso: there it is thickest */
constexpr double NARROWS = 45; /* the same: from there down armour gets narrower towards the legs */

/* 0 up to `from`, 1 beyond `to`, smooth between; the other way round if `from` is the larger */
double ramp(double from, double to, double at)
{
    const double t = std::clamp((at - from) / (to - from), 0.0, 1.0);

    return t * t * (3 - 2 * t);
}

/* 1 at `middle`, 0 from `reach` away */
double bump(double middle, double reach, double at)
{
    return ramp(reach, 0, std::abs(at - middle));
}

bool is_trunk(Bone b)
{
    return b == Bone::Torso || b == Bone::Hips;
}
/* a tail hangs from the hips but is none of the trunk's outline: what broadens that leaves it alone */
bool is_outline(const Part &p)
{
    return is_trunk(p.bone) && p.place != Place::Tail;
}
bool is_arm(Bone b)
{
    return b == Bone::UpperArm || b == Bone::Forearm || b == Bone::Hand;
}
bool is_leg(Bone b)
{
    return b == Bone::Thigh || b == Bone::Shin || b == Bone::Foot;
}

/* the part grows around its bone, not along it */
void thicken(Part &p, double by)
{
    p.shift_front *= by;
    p.shift_out *= by;
    p.round_start *= by;
    p.round_end *= by;
    for (Ring &r : p.rings) {
        r.wide *= by;
        r.fore *= by;
        r.back *= by;
    }
}

template <class Which> void thicken_all(Figure &f, double by, Which which)
{
    for (Part &p : f.parts) {
        if (which(p.bone)) {
            thicken(p, by);
        }
    }
}

/* does it hang from his shoulders or his hips? */
bool falls(const Part &p)
{
    return p.hang != Hang::No || p.place == Place::Back;
}

/* Where on his trunk the cloth at this place falls from: what hangs does not follow him in again below his belly. */
double falls_from(const Part &p, double at)
{
    return falls(p) ? std::max(at, BELLY) : at;
}

/* The front or the back of the trunk comes out, `share(part, at)` of it. It is the outline that grows, so a part that lies on
   another (a belly under a belt) keeps its place on it. */
template <class Share> void bring_out(Figure &f, double by, double Ring::*side, Share share)
{
    for (Part &p : f.parts) {
        if (is_outline(p)) {
            const double off = side == &Ring::fore ? p.shift_front : -p.shift_front;

            for (Ring &r : p.rings) {
                const double least = std::min(0.0, r.*side); /* it may already end behind the bone */

                r.*side = std::max(least, (r.*side + off) * std::pow(by, share(p, r.at)) - off);
            }
        }
    }
}

/* the trunk gets broader, `share(part, at)` of it, and what lies beside its middle goes along */
template <class Share> void broaden(Figure &f, double by, Share share)
{
    for (Part &p : f.parts) {
        if (is_outline(p)) {
            p.shift_out *= std::pow(by, share(p, (p.rings.front().at + p.rings.back().at) / 2));
            for (Ring &r : p.rings) {
                r.wide *= std::pow(by, share(p, r.at));
            }
        }
    }
}

/* His thighs begin as thick as his hips are broad, and are as they were at the knee. Like the hips they do not come out in
   front: they would go through a skirt or an armour there. */
void thicken_thighs(Figure &f, double by)
{
    for (Part &p : f.parts) {
        if (p.bone == Bone::Thigh) {
            for (Ring &r : p.rings) {
                const double here = std::pow(by, ramp(100, 0, r.at));

                r.wide *= here;
                r.back *= here;
            }
        }
    }
}

void lengthen(Figure &f, double by, std::initializer_list<double Body::*> bones)
{
    for (double Body::*bone : bones) {
        f.body.*bone *= by;
    }
}

/* a robe's hem and a tail go with the feet: below the hips their places are percents of the torso */
void move_hem(Figure &f, double by)
{
    for (Part &p : f.parts) {
        for (Ring &r : p.rings) {
            if ((p.hang != Hang::No || p.place == Place::Tail) && r.at < 0) {
                r.at *= by;
            }
        }
    }
}

/* the lowest thing on his trunk that ends below the waist and does not hang, an armour or a coat; -1 if he has none */
int lowest_rim(const Figure &f)
{
    int found = -1;

    for (size_t i = 0; i < f.parts.size(); i++) {
        const Part &p = f.parts[i];

        if (is_outline(p) && !falls(p) && p.place != Place::Body && p.side == Side::Middle && p.rings.front().at < 0 &&
            (found < 0 || p.rings.front().at < f.parts[(size_t)found].rings.front().at)) {
            found = (int)i;
        }
    }
    return found;
}

/* how far something reaches from the middle to one side (wide), the front or the back */
double reach(const Part &p, const Ring &r, double Ring::*way)
{
    return r.*way + (way == &Ring::wide ? p.shift_out : way == &Ring::fore ? p.shift_front : -p.shift_front);
}

/* the same for his legs where they begin */
double legs_reach(const Figure &f, double Ring::*way)
{
    double most = -LONGEST;

    for (const Part &p : f.parts) {
        if (p.bone == Bone::Thigh) {
            most = std::max(most, reach(p, p.rings.front(), way));
        }
    }
    return most + (way == &Ring::wide ? f.body.hip : 0);
}

/* The lower rim of what he wears stands out over his legs by as many pixels as on the same man without a belly and broad
   hips: from his belly down it narrows to that. All of his trunk does, so what is worn over something else stays over it. */
void pull_in_rim(Figure &f, const Figure &was)
{
    const int rim = lowest_rim(f);

    if (rim < 0) {
        return;
    }
    const Part now = f.parts[(size_t)rim], &before = was.parts[(size_t)rim];
    const auto share = [&now](const Part &p, double at) {
        return falls(p) ? 0 : ramp(NARROWS, now.rings.front().at, at);
    };
    const auto by = [&](double Ring::*way) {
        const double is = reach(now, now.rings.front(), way),
                     least = legs_reach(f, way) + reach(before, before.rings.front(), way) - legs_reach(was, way);

        return least > 0 && is > least ? least / is : 1;
    };

    broaden(f, by(&Ring::wide), share);
    bring_out(f, by(&Ring::fore), &Ring::fore, share);
    bring_out(f, by(&Ring::back), &Ring::back, share);
}

void apply(Figure &f, Shape slider, double by)
{
    const auto at_top = [](const Part &, double at) {
        return ramp(40, 75, at);
    };
    const auto at_belly = [](const Part &p, double at) {
        return bump(BELLY, 45, falls_from(p, at));
    };
    const auto at_bottom = [](const Part &, double at) {
        return ramp(45, 10, at);
    };

    switch (slider) {
    case Shape::Size:
        for (const BodyMeasure &m : BODY_MEASURES) {
            f.body.*m.value *= by;
        }
        thicken_all(f, by, [](Bone) { return true; });
        for (Worn &w : f.worn) {
            w.drawing.wide *= by;
            w.drawing.up *= by;
            w.drawing.aside *= by;
        }
        break;
    case Shape::Build:
        /* limbs a little less than the trunk; they have to go apart, or they grow into each other */
        thicken_all(f, by, is_trunk);
        thicken_all(f, std::pow(by, 0.8), [](Bone b) { return is_arm(b) || is_leg(b) || b == Bone::Neck; });
        lengthen(f, std::pow(by, 0.8), {&Body::shoulder, &Body::hip});
        break;
    case Shape::Head:
        lengthen(f, by, {&Body::head});
        thicken_all(f, by, [](Bone b) { return b == Bone::Head; });
        break;
    case Shape::Shoulders:
        lengthen(f, by, {&Body::shoulder});
        broaden(f, by, at_top);
        break;
    case Shape::Chest:
        bring_out(f, by, &Ring::fore, [](const Part &, double at) { return bump(70, 32, at); });
        break;
    case Shape::Belly:
        bring_out(f, by, &Ring::fore, at_belly);
        broaden(f, std::sqrt(by), at_belly);
        break;
    case Shape::Hips:
        lengthen(f, by, {&Body::hip});
        broaden(f, by, at_bottom);
        bring_out(f, by, &Ring::back, at_bottom);
        if (f.kind != BodyKind::Lizard) { /* its thighs come out beyond its hips as they are */
            thicken_thighs(f, by);
        }
        break;
    case Shape::Torso:
        lengthen(f, by, {&Body::torso});
        move_hem(f, 1 / by);
        break;
    case Shape::Arms:
        lengthen(f, by, {&Body::upper_arm, &Body::forearm});
        break;
    case Shape::Legs:
        lengthen(f, by, {&Body::thigh, &Body::shin});
        move_hem(f, by);
        break;
    case Shape::ArmWidth:
        thicken_all(f, by, is_arm);
        break;
    case Shape::LegWidth:
        thicken_all(f, by, is_leg);
        break;
    case Shape::Weapon:
        lengthen(f, by, {&Body::weapon});
        break;
    case Shape::Body:
    case Shape::Abdomen:
    case Shape::Count:
        break;
    }
}

void apply_spider(Figure &f, Shape slider, double by)
{
    SpiderBody &b = f.spider;
    const auto on = [](Bone bone) {
        return [bone](Bone which) {
            return which == bone;
        };
    };
    const auto legs = [](Bone bone) {
        return bone >= Bone::Upper1 && bone <= Bone::Lower4;
    };

    switch (slider) {
    case Shape::Size:
        b.size *= by;
        thicken_all(f, by, [](Bone) { return true; });
        break;
    case Shape::Head:
        b.head *= by;
        thicken_all(f, by, on(Bone::Head));
        break;
    case Shape::Body:
        b.trunk *= by;
        b.front *= by;
        b.leg_root *= by;
        thicken_all(f, by, on(Bone::Hips));
        break;
    case Shape::Abdomen:
        b.abdomen *= by;
        thicken_all(f, by, on(Bone::Abdomen));
        break;
    case Shape::Legs:
        for (double SpiderBody::*v :
             {&SpiderBody::knee_out1, &SpiderBody::knee_out2, &SpiderBody::knee_out3, &SpiderBody::knee_out4,
              &SpiderBody::knee_up1, &SpiderBody::knee_up2, &SpiderBody::knee_up3, &SpiderBody::knee_up4,
              &SpiderBody::foot_out1, &SpiderBody::foot_out2, &SpiderBody::foot_out3, &SpiderBody::foot_out4}) {
            b.*v *= by;
        }
        break;
    case Shape::LegWidth:
        thicken_all(f, by, legs);
        break;
    default: /* a person's */
        break;
    }
}

/* how far behind the bone the nearest and the farthest part of the tail are; nothing without one */
std::pair<double, double> tail_reach(const Figure &f)
{
    double near = LONGEST, far = 0;

    for (const Part &p : f.parts) {
        if (p.place == Place::Tail) {
            near = std::min(near, -p.shift_front);
            far = std::max(far, -p.shift_front);
        }
    }
    return {near, far};
}

/* A bigger body would push the tail out of the pictures. So its tip stays no farther back than it was: its root moves
   out with the body, and what lies between is drawn together. */
void tuck_tail(Figure &f, double tip)
{
    const auto [root, far] = tail_reach(f);

    if (far <= tip || far <= root) {
        return;
    }
    const double kept = std::max(0.0, tip - root) / (far - root);

    for (Part &p : f.parts) {
        if (p.place == Place::Tail) {
            p.shift_front = -(root + (-p.shift_front - root) * kept);
        }
    }
}

} // namespace

Figure shaped(const Figure &figure)
{
    const ShapeValues &values = figure.shape;
    const bool spider = figure.kind == BodyKind::Spider;
    Figure out = figure;

    out.shape = AS_HE_IS;
    for (int i = 0; i < SHAPES; i++) {
        if (values[(size_t)i] != 100) {
            (spider ? apply_spider : apply)(out, (Shape)i, values[(size_t)i] / 100);
        }
    }
    /* what a file may hold */
    if (spider) {
        for (const SpiderMeasure &m : SPIDER_MEASURES) {
            out.spider.*m.value = std::clamp(out.spider.*m.value, 0.0, m.most);
        }
    } else {
        tuck_tail(out, tail_reach(figure).second);
        if (values[(size_t)Shape::Belly] != 100 || values[(size_t)Shape::Hips] != 100) {
            Figure slim = figure;

            slim.shape[(size_t)Shape::Belly] = slim.shape[(size_t)Shape::Hips] = 100;
            pull_in_rim(out, shaped(slim));
        }
        for (const BodyMeasure &m : BODY_MEASURES) {
            out.body.*m.value = std::clamp(out.body.*m.value, 0.0, LONGEST);
        }
    }
    const auto keep = [](double &value) {
        value = std::clamp(value, -LONGEST, LONGEST);
    };

    for (Part &p : out.parts) {
        keep(p.shift_front);
        keep(p.shift_out);
        keep(p.round_start);
        keep(p.round_end);
        for (Ring &r : p.rings) {
            keep(r.wide);
            keep(r.fore);
            keep(r.back);
        }
    }
    return out;
}
