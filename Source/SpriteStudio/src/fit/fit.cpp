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
#include <numeric>
#include <random>
#include <set>

#include "draw/parallel.h"
#include "fit/compare.h"

namespace {

constexpr double ANGLE_STEP = 8; /* degrees */

/* what so many steps from the right place count: the first one or two most, those after them less and less */
double far_off(double steps)
{
    return std::log1p(steps * steps);
}

/* of how the arms are held: 0 is hanging straight down */
double oddness(const Pose &p)
{
    const auto arm = [](double forward, double out, double turn, double elbow) {
        return far_off(elbow / ANGLE_STEP) + (std::abs(forward) + std::abs(out) + std::abs(turn)) / 90;
    };

    return arm(p.right_arm, p.right_arm_out, p.right_arm_turn, p.right_elbow) +
           arm(p.left_arm, p.left_arm_out, p.left_arm_turn, p.left_elbow);
}

bool wears_cloak(const Figure &figure)
{
    return std::ranges::any_of(figure.parts, [](const Part &p) { return p.hang == Hang::Open; });
}

} // namespace

std::vector<Knob> body_knobs()
{
    std::vector<Knob> out;

    for (const BodyMeasure &m : BODY_MEASURES) {
        out.push_back(
                {m.name, [value = m.value](Subject &s) -> double & { return s.figure.body.*value; }, 0.6, 0, LONGEST});
    }
    return out;
}

std::vector<Knob> pose_knobs(const std::function<Pose &(Subject &)> &of, bool cloak)
{
    std::vector<Knob> out;

    for (const PoseValue &v : POSE_VALUES) {
        const bool pixels = v.value == &Pose::forward || v.value == &Pose::rise;

        if (v.value == &Pose::cape && !cloak) {
            continue;
        }
        out.push_back({v.name, [of, value = v.value](Subject &s) -> double & { return of(s).*value; },
                       pixels ? 0.7 : ANGLE_STEP, v.least, v.most});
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
    const std::vector<SetPicture> plan = set_pictures(subject.poses);
    View view = subject.view;
    const SetPicture *made = nullptr; /* whose pose `surface` has */
    Surface surface;
    double sum = 0;

    view.fine = fine;
    for (const int offset : offsets) {
        const SetPicture &p = *std::ranges::lower_bound(plan, offset, {}, &SetPicture::offset);

        if (!made || p.pose != made->pose) {
            surface = figure_surface(subject.figure, p.pose, mesh);
            made = &p;
        }
        sum += resemblance(original.at(offset), draw_surface(surface, subject.figure.materials, p.yaw, view));
        sum -= odd * oddness(p.pose);
    }
    return offsets.empty() ? 0 : sum / (double)offsets.size();
}

namespace {

using Frames = std::array<Pose, WALK_FRAMES>;
static_assert(WALK_FRAMES == ACTION_FRAMES);

/* the poses of "walk" or of an action, from a PoseSet that may be changed or one that may not */
template <class Set> auto &frames_of(Set &poses, const std::string &motion)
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

/* an arm, by the names of the pose's values */
struct Arm {
    std::vector<std::string> turns, bends, holds; /* holds: what is in its hand */
};

const Arm ARMS[] = {{{"right_arm", "right_arm_out", "right_arm_turn"}, {"right_elbow"}, {"weapon", "weapon_out"}},
                    {{"left_arm", "left_arm_out", "left_arm_turn"}, {"left_elbow"}, {}}};

/* the knobs with these names, for long steps */
std::vector<Knob> named(const std::vector<Knob> &knobs, const std::vector<std::string> &names)
{
    std::vector<Knob> out;

    for (const Knob &k : knobs) {
        if (std::ranges::find(names, k.name) != names.end()) {
            out.push_back(k);
            out.back().step *= 3;
        }
    }
    return out;
}

/* Each of them made better by itself, the best one first; `by` decides. */
void follow_up(std::vector<Subject> &all, const std::vector<Knob> &knobs, const Judge &by, int steps, unsigned workers)
{
    std::vector<std::pair<double, size_t>> order(all.size());
    std::vector<Subject> out;

    for_each_index(all.size(), workers, [&](size_t i) {
        order[i] = {-improve(all[i], knobs, by, {.rounds = steps, .tries = 12}, {{}, 0}), i};
    });
    std::ranges::sort(order);
    for (const auto &[score, i] : order) {
        out.push_back(all[i]);
    }
    all = out;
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

Judge judge_look(const PictureSet &original)
{
    return judge_by(original, [](const SetPicture &p) {
        const std::string motion = p.motion;

        return motion == "stand" || (motion == "walk" ? p.frame % 4 == 1 : motion != "turn" && p.frame == 3);
    });
}

Judge judge_frame(const PictureSet &original, const std::string &motion, int frame)
{
    Judge judge = judge_by(original, [&](const SetPicture &p) { return p.motion == motion && p.frame == frame; });

    judge.odd = motion == "walk" ? 0 : 0.0008;
    return judge;
}

std::vector<double> between_neighbours(const PoseSet &poses, const std::string &motion, int frame)
{
    const Frames &all = frames_of(poses, motion);
    const bool walks = motion == "walk";
    const Pose &last = !walks && frame == 0 ? poses.stand : all[(size_t)(frame + WALK_FRAMES - 1) % WALK_FRAMES];
    const Pose &next = !walks && frame == WALK_FRAMES - 1 ? poses.stand : all[(size_t)(frame + 1) % WALK_FRAMES];
    std::vector<double> out;

    for (const PoseValue &v : POSE_VALUES) {
        out.push_back((last.*v.value + next.*v.value) / 2);
    }
    return out;
}

namespace {

/* what it costs that the knobs' values are not where they are held to */
double price_of(const std::vector<Knob> &knobs, const std::vector<double> &values, const std::vector<double> &to,
                const Pull &pull)
{
    double sum = 0;

    for (size_t i = 0; i < knobs.size(); i++) {
        const double steps = (values[i] - to[i]) / knobs[i].step;

        sum += pull.lenient ? far_off(steps) : steps * steps;
    }
    return sum * pull.price;
}

} // namespace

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
        return judge(with(tried)) - price_of(knobs, tried, to, pull);
    };

    subject = with(search(values, score, options).values);
    return judge(subject);
}

void settle(Subject &subject, const std::vector<Knob> &knobs, const Judge &judge, const Pull &pull)
{
    const auto score = [&] {
        return judge(subject) - price_of(knobs, values_of(subject, knobs), pull.to, pull);
    };
    double best = score();

    for (size_t i = 0; i < knobs.size(); i++) {
        double &value = knobs[i].value(subject);
        const double was = value;

        value = pull.to[i];
        const double now = score();

        if (now > best) {
            best = now;
        } else {
            value = was;
        }
    }
}

std::vector<Subject> scatter(const Subject &subject, const std::vector<Knob> &knobs, const Judge &judge,
                             const SearchOptions &options, size_t keep)
{
    std::mt19937 random(options.seed);
    std::vector<Subject> tried((size_t)options.tries, subject), out;
    std::vector<double> scores(tried.size());
    std::vector<size_t> order(tried.size());

    for (Subject &s : tried) {
        for (const Knob &k : knobs) {
            k.value(s) = std::uniform_real_distribution<double>(k.least, k.most)(random);
        }
    }
    for_each_index(tried.size(), options.workers, [&](size_t i) { scores[i] = judge(tried[i]); });
    std::iota(order.begin(), order.end(), 0);
    std::ranges::stable_sort(order, [&scores](size_t a, size_t b) { return scores[a] > scores[b]; });
    for (size_t i = 0; i < std::min(keep, order.size()); i++) {
        out.push_back(tried[order[i]]);
    }
    return out;
}

namespace {

/* searches among some of a subject's values, one search after the other, each with numbers of its own */
class Searches {
  public:
    Searches(Subject &of, const Judge &by, const Effort &how_long) : subject(of), judge(by), effort(how_long)
    {}

    double better(const std::vector<Knob> &knobs, int steps)
    {
        return improve(subject, knobs, judge,
                       {.rounds = steps, .tries = 20, .workers = effort.workers, .seed = seed++});
    }
    /* part by part, then all colours; the score after that */
    double look()
    {
        std::vector<Knob> colours;

        for (size_t p = 0; p < subject.figure.parts.size(); p++) {
            const std::vector<Knob> part = part_knobs(subject.figure, p);

            /* a part with many rings needs longer */
            better(part, std::max(1, effort.steps * (int)part.size() / 90));
        }
        for (size_t m = 0; m < subject.figure.materials.size(); m++) {
            for (const Knob &k : material_knobs(m)) {
                colours.push_back(k);
            }
        }
        return better(colours, effort.steps / 2);
    }

  private:
    Subject &subject;
    const Judge &judge;
    const Effort &effort;
    unsigned seed = 1;
};

} // namespace

void fit_body(Subject &subject, const Judge &judge, const Effort &effort, const Told &told)
{
    Searches searches(subject, judge, effort);
    std::vector<Knob> body = body_knobs();

    for (const Knob &k : pose_knobs([](Subject &s) -> Pose & { return s.poses.stand; }, wears_cloak(subject.figure))) {
        body.push_back(k);
    }
    for (int round = 1; round <= effort.rounds; round++) {
        searches.better(body, effort.steps * 2 / 3);
        told(round, searches.look());
    }
}

void fit_figure(Subject &subject, const Judge &judge, const Effort &effort, const Told &told)
{
    Searches searches(subject, judge, effort);

    for (int round = 1; round <= effort.rounds; round++) {
        searches.better(body_knobs(), effort.steps * 2 / 3);
        told(round, searches.look());
    }
}

void fit_look(Subject &subject, const Judge &judge, const Effort &effort, const Told &told)
{
    Searches searches(subject, judge, effort);

    for (int round = 1; round <= effort.rounds; round++) {
        told(round, searches.look());
    }
}

namespace {

/* one round of fitting the poses of a motion */
class MotionRound {
  public:
    MotionRound(const Subject &so_far, const PictureSet &pictures, const std::string &of, const Effort &how_long,
                int nth)
        : subject(so_far), original(pictures), motion(of), effort(how_long), round(nth),
          before(frames_of(so_far.poses, of))
    {}

    /* the first: each pose of a walk by itself, from legs that step */
    void step()
    {
        constexpr size_t GUESSES = 3;

        for (std::vector<Attempt> &f : found) {
            f.resize(GUESSES);
        }
        for_each_index(N * GUESSES, effort.workers, [&](size_t job) {
            const size_t frame = job / GUESSES, guess = job % GUESSES;
            const Pose from = guess == 0 ? before[frame] : stepping(subject.poses.stand, (int)frame, guess == 1);

            found[frame][guess] = look(frame, from, {{}, TO_GUESS}, options(job, effort.steps, 1));
        });
    }

    /* The first of an action, which goes far from the stand. A limb that is nowhere near its place gives a search no
       direction, so each pose starts from what the one before was found to be; and because an arm can go far even from
       one picture to the next, the arms are then looked for everywhere. */
    void follow()
    {
        Pose last = subject.poses.stand;

        for (size_t frame = 0; frame < N; frame++) {
            const Judge judge = judge_frame(original, motion, (int)frame);
            const bool good = judge(subject) > judge(with(frame, last));
            const SearchOptions all = options(frame, effort.steps, effort.workers);
            Pose pose = look(frame, good ? before[frame] : last, {{}, TO_GUESS, true}, all).pose;

            for (const Arm &arm : ARMS) {
                pose = elsewhere(pose, frame, arm);
            }
            found[frame] = {look(frame, pose, {{}, TO_GUESS, true}, all)};
            last = found[frame][0].pose;
        }
    }

    /* the others: each pose is held to the middle of its neighbours */
    void hold()
    {
        for_each_index(N, effort.workers, [&](size_t frame) {
            const Pull pull = {between_neighbours(subject.poses, motion, (int)frame), TO_NEIGHBOURS, motion != "walk"};

            Subject s = subject;

            settle(s, angles_of(frame), judge_frame(original, motion, (int)frame), pull);
            found[frame] = {
                    look(frame, frames_of(s.poses, motion)[frame], pull, options(frame, effort.steps * 2 / 3, 1))};
        });
    }

    /* puts the best poses into `out`; their mean score */
    double take(Subject &out) const
    {
        double sum = 0;

        for (size_t frame = 0; frame < N; frame++) {
            frames_of(out.poses, motion)[frame] = best(frame).pose;
            sum += best(frame).score;
        }
        return sum / (double)N;
    }

  private:
    struct Attempt {
        double score = 0;
        Pose pose;
    };

    static constexpr double TO_GUESS = 0.0003, TO_NEIGHBOURS = 0.002; /* prices */
    static constexpr size_t N = WALK_FRAMES;

    Subject with(size_t frame, const Pose &pose) const
    {
        Subject s = subject;

        frames_of(s.poses, motion)[frame] = pose;
        return s;
    }
    std::vector<Knob> angles_of(size_t frame) const
    {
        return pose_knobs([this, frame](Subject &s) -> Pose & { return frames_of(s.poses, motion)[frame]; },
                          wears_cloak(subject.figure));
    }
    Attempt look(size_t frame, const Pose &from, const Pull &pull, const SearchOptions &options) const
    {
        Subject s = with(frame, from);
        const double score = improve(s, angles_of(frame), judge_frame(original, motion, (int)frame), options, pull);

        return {score, frames_of(s.poses, motion)[frame]};
    }
    /* the same with the arm somewhere else, if that is clearly better */
    Pose elsewhere(const Pose &now, size_t frame, const Arm &arm) const
    {
        constexpr double CLEARLY = 0.002;
        constexpr size_t FOLLOWED = 10, CHOSEN = 5; /* so many throws are searched on from, so many of those finely */
        const std::vector<Knob> angles = angles_of(frame), turns = named(angles, arm.turns),
                                bends = named(angles, arm.bends), holds = named(angles, arm.holds);
        const Judge judge = judge_frame(original, motion, (int)frame);
        const Subject is = with(frame, now);
        Judge rough = judge;
        SearchOptions throws = {.tries = 10 * effort.steps, .workers = effort.workers, .seed = (unsigned)frame + 1};
        std::vector<Knob> all = turns;

        rough.fine = 1;
        rough.mesh = {8, 1, 2};
        all.insert(all.end(), bends.begin(), bends.end());

        /* What the hand holds would point anywhere and hide that the arm is right: it is left out at first. */
        Subject from = is;

        if (!holds.empty()) {
            std::erase_if(from.figure.parts, [](const Part &p) { return p.bone == Bone::Weapon; });
        }
        std::vector<Subject> thrown = scatter(from, all, rough, throws, FOLLOWED);

        /* held straight there is less to hit */
        for (const Knob &k : bends) {
            k.value(from) = 0;
        }
        for (const Subject &s : scatter(from, turns, rough, throws, FOLLOWED)) {
            thrown.push_back(s);
        }
        follow_up(thrown, all, rough, effort.steps / 4, effort.workers);
        thrown.resize(std::min(thrown.size(), CHOSEN), from);
        if (!holds.empty()) {
            throws.tries = 2 * effort.steps;
            for (Subject &s : thrown) {
                s.figure = subject.figure;
                s = scatter(s, holds, rough, throws, 1).at(0);
            }
            all.insert(all.end(), holds.begin(), holds.end());
        }
        follow_up(thrown, all, judge, effort.steps / 6, effort.workers);
        return judge(thrown.at(0)) > judge(is) + CLEARLY ? frames_of(thrown[0].poses, motion)[frame] : now;
    }
    SearchOptions options(size_t job, int steps, unsigned workers) const
    {
        return {.rounds = steps, .tries = 20, .workers = workers, .seed = (unsigned)(100 * round) + (unsigned)job};
    }
    const Attempt &best(size_t frame) const
    {
        return *std::ranges::max_element(found[frame], {}, &Attempt::score);
    }

    const Subject &subject;
    const PictureSet &original;
    const std::string &motion;
    const Effort &effort;
    const int round;
    const Frames before;
    std::array<std::vector<Attempt>, N> found;
};

} // namespace

void fit_motion(Subject &subject, const PictureSet &original, const std::string &motion, const Effort &effort,
                const Told &told)
{
    for (int round = 1; round <= effort.rounds; round++) {
        MotionRound r(subject, original, motion, effort, round);

        if (round > 1) {
            r.hold();
        } else if (motion == "walk") {
            r.step();
        } else {
            r.follow();
        }
        told(round, r.take(subject));
    }
}
