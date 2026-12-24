/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "fit/fit.h"

#include <algorithm>
#include <cmath>
#include <set>

#include "fit/compare.h"

std::vector<Knob> body_knobs()
{
    std::vector<Knob> out;

    for (const BodyMeasure &m : BODY_MEASURES) {
        out.push_back(
                {m.name, [value = m.value](Subject &s) -> double & { return s.figure.body.*value; }, 0.6, 0, LONGEST});
    }
    return out;
}

std::vector<Knob> pose_knobs(const std::function<Pose &(Subject &)> &of)
{
    std::vector<Knob> out;

    for (const PoseValue &v : POSE_VALUES) {
        const bool pixels = v.value == &Pose::forward || v.value == &Pose::rise;

        out.push_back({v.name, [of, value = v.value](Subject &s) -> double & { return of(s).*value; },
                       pixels ? 0.7 : 8.0, v.least, v.most});
    }
    return out;
}

std::vector<Knob> part_knobs(const Figure &figure, size_t part)
{
    const Part &p = figure.parts[part];
    std::vector<Knob> out;
    const auto knob = [&](const char *name, double Part::*value, double step, double least, double most) {
        out.push_back({p.name + ", " + name,
                       [part, value](Subject &s) -> double & { return s.figure.parts[part].*value; }, step, least,
                       most});
    };

    knob("square", &Part::square, 15, 0, 100);
    knob("round start", &Part::round_start, 0.4, 0, LONGEST);
    knob("round end", &Part::round_end, 0.4, 0, LONGEST);
    knob("shift to the front", &Part::shift_front, 0.4, -LONGEST, LONGEST);
    if (p.side != Side::Middle) {
        knob("shift outwards", &Part::shift_out, 0.4, -LONGEST, LONGEST);
    }
    for (size_t r = 0; r < p.rings.size(); r++) {
        /* a front or back under 0 is for parts that lie beside their bone; the search has the shift for that */
        for (double Ring::*w : {&Ring::wide, &Ring::fore, &Ring::back}) {
            out.push_back({p.name + ", ring " + std::to_string(r + 1),
                           [part, r, w](Subject &s) -> double & { return s.figure.parts[part].rings[r].*w; }, 0.4, 0,
                           LONGEST});
        }
    }
    return out;
}

std::vector<Knob> material_knobs(size_t material)
{
    std::vector<Knob> out;
    const auto colour = [&](const char *name, double Colour::*value) {
        out.push_back({name,
                       [material, value](Subject &s) -> double & { return s.figure.materials[material].colour.*value; },
                       20, 0, 255});
    };
    const auto light = [&](const char *name, double Material::*value, double step, double least, double most) {
        out.push_back({name, [material, value](Subject &s) -> double & { return s.figure.materials[material].*value; },
                       step, least, most});
    };

    colour("red", &Colour::r);
    colour("green", &Colour::g);
    colour("blue", &Colour::b);
    light("ambient", &Material::ambient, 10, 0, 200);
    light("diffuse", &Material::diffuse, 20, 0, 200);
    light("shine", &Material::shine, 20, 0, 400);
    light("sharpness", &Material::sharpness, 3, 1, 100);
    return out;
}

std::vector<Knob> light_knobs()
{
    return {{"light from the right", [](Subject &s) -> double & { return s.view.light.x; }, 0.2, -3, 3},
            {"light from above", [](Subject &s) -> double & { return s.view.light.y; }, 0.2, -3, 3},
            {"cut", [](Subject &s) -> double & { return s.view.cut; }, 0.05, 0.05, 0.95}};
}

double Judge::operator()(const Subject &subject) const
{
    constexpr int FINE = 3; /* enough to judge by, and half the time */
    const std::vector<SetPicture> plan = set_pictures(subject.poses);
    View view = subject.view;
    const SetPicture *made = nullptr; /* whose pose `surface` has */
    Surface surface;
    double sum = 0;

    view.fine = FINE;
    for (const int offset : offsets) {
        const SetPicture &p = *std::ranges::lower_bound(plan, offset, {}, &SetPicture::offset);

        if (!made || p.pose != made->pose) {
            surface = figure_surface(subject.figure, p.pose);
            made = &p;
        }
        sum += resemblance(original.at(offset), draw_surface(surface, subject.figure.materials, p.yaw, view));
    }
    return offsets.empty() ? 0 : sum / (double)offsets.size();
}

Judge judge_stand(const PictureSet &original)
{
    Judge judge{original, {}};
    std::set<long> ways; /* the eight facings and the eight ways in the middle between them, each once */

    for (const SetPicture &p : set_pictures({})) {
        const std::string motion = p.motion;
        const bool wanted = motion == "stand" || (motion == "turn" && p.offset % TURN_FRAMES == TURN_FRAMES / 2);

        if (wanted && original.count(p.offset) && ways.insert(std::lround(std::remainder(p.yaw, 360))).second) {
            judge.offsets.push_back(p.offset);
        }
    }
    return judge;
}

double improve(Subject &subject, const std::vector<Knob> &knobs, const Judge &judge, const SearchOptions &options)
{
    constexpr double PRICE = 0.00003; /* of a value one step away, two steps cost four times as much */
    std::vector<SearchValue> values;
    const auto with = [&](const std::vector<double> &to) {
        Subject s = subject;

        for (size_t i = 0; i < knobs.size(); i++) {
            knobs[i].value(s) = to[i];
        }
        return s;
    };

    for (const Knob &k : knobs) {
        values.push_back({k.value(subject), k.step, k.least, k.most});
    }
    const auto score = [&](const std::vector<double> &to) {
        double price = 0;

        for (size_t i = 0; i < to.size(); i++) {
            price += std::pow((to[i] - values[i].start) / values[i].step, 2) * PRICE;
        }
        return judge(with(to)) - price;
    };

    subject = with(search(values, score, options).values);
    return judge(subject);
}

void fit_stand(Subject &subject, const PictureSet &original, int rounds, unsigned workers,
               const std::function<void(int round, double score)> &told)
{
    const Judge judge = judge_stand(original);
    std::vector<Knob> body = body_knobs(), colours;
    unsigned seed = 1;

    for (const Knob &k : pose_knobs([](Subject &s) -> Pose & { return s.poses.stand; })) {
        body.push_back(k);
    }
    for (size_t m = 0; m < subject.figure.materials.size(); m++) {
        for (const Knob &k : material_knobs(m)) {
            colours.push_back(k);
        }
    }
    const auto better = [&](const std::vector<Knob> &knobs, int steps) {
        return improve(subject, knobs, judge, {.rounds = steps, .tries = 20, .workers = workers, .seed = seed++});
    };

    for (int round = 1; round <= rounds; round++) {
        better(body, 40);
        for (size_t p = 0; p < subject.figure.parts.size(); p++) {
            better(part_knobs(subject.figure, p), 8);
        }
        told(round, better(colours, 30));
    }
}
