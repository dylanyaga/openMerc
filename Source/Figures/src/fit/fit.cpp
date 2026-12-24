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
#include <array>
#include <cmath>
#include <numbers>
#include <set>

#include "draw/parallel.h"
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

namespace {

using Frames = std::array<Pose, WALK_FRAMES>;
static_assert(WALK_FRAMES == ACTION_FRAMES);

Frames &frames_of(PoseSet &poses, const std::string &motion)
{
    const auto action = std::ranges::find(ACTION_NAMES, motion);

    return action == std::end(ACTION_NAMES) ? poses.walk : poses.actions[(size_t)(action - std::begin(ACTION_NAMES))];
}

/* the picture numbers of a set that `wanted` says yes to and the original has */
template <class Wanted> Judge judge_by(const PictureSet &original, const Wanted &wanted)
{
    Judge judge{original, {}};

    for (const SetPicture &p : set_pictures({})) {
        if (original.count(p.offset) && wanted(p)) {
            judge.offsets.push_back(p.offset);
        }
    }
    return judge;
}

/* A walk as people do it, for a search to begin with: the right leg swings forwards in the first half, or the left one.
   Which it is, an outline alone often can't tell. */
Pose stepping(Pose p, int frame, bool right_first)
{
    const double at = 2 * std::numbers::pi * frame / WALK_FRAMES + (right_first ? 0 : std::numbers::pi);
    const auto leg = [](double phase, double &raise, double &knee) {
        const double swings = std::max(0.0, std::cos(phase));

        raise = 25 * std::sin(phase) + 18 * swings;
        knee = 5 + 45 * swings;
    };

    leg(at, p.right_leg, p.right_knee);
    leg(at + std::numbers::pi, p.left_leg, p.left_knee);
    return p;
}

std::vector<double> values_of(Subject &s, const std::vector<Knob> &knobs)
{
    std::vector<double> out;

    for (const Knob &k : knobs) {
        out.push_back(k.value(s));
    }
    return out;
}

} // namespace

Judge judge_stand(const PictureSet &original)
{
    std::set<long> ways; /* each once: the turns back show the same */

    return judge_by(original, [&ways](const SetPicture &p) {
        const std::string motion = p.motion;
        const bool wanted = motion == "stand" || (motion == "turn" && p.frame == TURN_FRAMES / 2);

        return wanted && ways.insert(std::lround(std::remainder(p.yaw, 360))).second;
    });
}

Judge judge_body(const PictureSet &original)
{
    Judge judge = judge_stand(original);

    for (int frame = 0; frame < WALK_FRAMES; frame += 2) {
        const std::vector<int> more = judge_frame(original, "walk", frame).offsets;

        judge.offsets.insert(judge.offsets.end(), more.begin(), more.end());
    }
    return judge;
}

Judge judge_frame(const PictureSet &original, const std::string &motion, int frame)
{
    return judge_by(original, [&](const SetPicture &p) { return p.motion == motion && p.frame == frame; });
}

double improve(Subject &subject, const std::vector<Knob> &knobs, const Judge &judge, const SearchOptions &options,
               const Pull &pull)
{
    const std::vector<double> starts = values_of(subject, knobs), &to = pull.to.empty() ? starts : pull.to;
    std::vector<SearchValue> values;
    const auto with = [&](const std::vector<double> &tried) {
        Subject s = subject;

        for (size_t i = 0; i < knobs.size(); i++) {
            knobs[i].value(s) = tried[i];
        }
        return s;
    };

    for (size_t i = 0; i < knobs.size(); i++) {
        values.push_back({starts[i], knobs[i].step, knobs[i].least, knobs[i].most});
    }
    const auto score = [&](const std::vector<double> &tried) {
        double price = 0;

        for (size_t i = 0; i < tried.size(); i++) {
            price += std::pow((tried[i] - to[i]) / knobs[i].step, 2) * pull.price;
        }
        return judge(with(tried)) - price;
    };

    subject = with(search(values, score, options).values);
    return judge(subject);
}

void fit_body(Subject &subject, const Judge &judge, const Effort &effort, const Told &told)
{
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
        return improve(subject, knobs, judge,
                       {.rounds = steps, .tries = 20, .workers = effort.workers, .seed = seed++});
    };

    for (int round = 1; round <= effort.rounds; round++) {
        better(body, effort.steps * 2 / 3);
        for (size_t p = 0; p < subject.figure.parts.size(); p++) {
            better(part_knobs(subject.figure, p), std::max(1, effort.steps / 8));
        }
        told(round, better(colours, effort.steps / 2));
    }
}

void fit_motion(Subject &subject, const PictureSet &original, const std::string &motion, const Effort &effort,
                const Told &told)
{
    constexpr double TO_GUESS = 0.0003, TO_NEIGHBOURS = 0.002; /* prices */
    constexpr size_t N = WALK_FRAMES;
    const bool walks = motion == "walk";
    const Pose stand = subject.poses.stand;
    const auto knobs = [&motion](size_t frame) {
        return pose_knobs([motion, frame](Subject &s) -> Pose & { return frames_of(s.poses, motion)[frame]; });
    };

    for (int round = 1; round <= effort.rounds; round++) {
        const Frames before = frames_of(subject.poses, motion);
        const auto guesses = [&](int frame) {
            const Pose is = before[(size_t)frame];

            return round > 1 ? std::vector{is}
                   : walks   ? std::vector{is, stepping(stand, frame, true), stepping(stand, frame, false)}
                             : std::vector{is, stand};
        };
        const size_t each = guesses(0).size();
        std::vector<Pose> found(N * each);
        std::vector<double> scores(N * each);
        double sum = 0;

        for_each_index(N * each, effort.workers, [&](size_t job) {
            const size_t frame = job / each;
            const Judge judge = judge_frame(original, motion, (int)frame);
            const SearchOptions options = {.rounds = round > 1 ? effort.steps * 2 / 3 : effort.steps,
                                           .tries = 20,
                                           .workers = 1,
                                           .seed = (unsigned)(100 * round) + (unsigned)job};
            const std::vector<Knob> angles = knobs(frame);
            Subject s = subject;
            Pull pull = {{}, TO_GUESS};

            if (round > 1) {
                /* an action begins and ends standing, a walk goes round */
                s.poses.stand = !walks && frame == 0 ? stand : before[(frame + N - 1) % N];
                const std::vector<Knob> of_stand = pose_knobs([](Subject &o) -> Pose & { return o.poses.stand; });
                const std::vector<double> last = values_of(s, of_stand);

                s.poses.stand = !walks && frame == N - 1 ? stand : before[(frame + 1) % N];
                pull = {values_of(s, of_stand), TO_NEIGHBOURS};
                for (size_t i = 0; i < last.size(); i++) {
                    pull.to[i] = (pull.to[i] + last[i]) / 2;
                }
            }
            frames_of(s.poses, motion)[frame] = guesses((int)frame)[job % each];
            scores[job] = improve(s, angles, judge, options, pull);
            found[job] = frames_of(s.poses, motion)[frame];
        });
        for (size_t frame = 0; frame < N; frame++) {
            const auto first = scores.begin() + (std::ptrdiff_t)(frame * each);
            const auto best = std::max_element(first, first + (std::ptrdiff_t)each);

            frames_of(subject.poses, motion)[frame] = found[(size_t)(best - scores.begin())];
            sum += *best;
        }
        told(round, sum / (double)N);
    }
}
