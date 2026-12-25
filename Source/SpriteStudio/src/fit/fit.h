/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Making a figure look like a character of the game: which of its values may change, and which pictures judge it. */
#ifndef FIGURES_FIT_H
#define FIGURES_FIT_H

#include <functional>
#include <string>
#include <vector>

#include "draw/character_set.h"
#include "figure/surface.h"
#include "fit/search.h"

/* all that decides how the pictures look */
struct Subject {
    Figure figure;
    PoseSet poses;
    View view;
};

/* one value a fit may change */
struct Knob {
    std::string name;
    std::function<double &(Subject &)> value;
    double step; /* how far off it may well be */
    double least, most;
};

std::vector<Knob> body_knobs();
/* Every angle of the poses `of` gives a reference to, so several can be found at once. How a cloak trails is among them
   only if asked for: on who wears none it would be searched for in vain. */
std::vector<Knob> pose_knobs(const std::function<Pose &(Subject &)> &of, bool cloak = false);
/* the rings, ends, squareness and place of a part */
std::vector<Knob> part_knobs(const Figure &figure, size_t part);
std::vector<Knob> material_knobs(size_t material);
/* light and edge; not from where he is seen, which was measured */
std::vector<Knob> light_knobs();

/* the pictures (by offset) a subject is judged by */
struct Judge {
    const PictureSet &original;
    std::vector<int> offsets;
    int fine = 3; /* how much too large it draws (as `View::fine`): enough to judge by, and half the time of 5 */
    Mesh mesh = {};
    /* What it costs to hold an arm in an odd way: the elbow bent, or turned far at the shoulder. Many such poses look
       the same in small pictures; people hold an arm the easy way unless there is a reason. */
    double odd = 0;

    /* the mean resemblance, 1 = the same pictures */
    double operator()(const Subject &subject) const;
};

/* the standing pose from sixteen sides: the facings and the ways in the middle between them, as far as there are
   pictures */
Judge judge_stand(const PictureSet &original);
/* the same and every other picture of the walk: long steps show the hips and the thighs better than standing does */
Judge judge_body(const PictureSet &original);
/* some of every motion, for what he wears and holds: standing, two steps of the walk and the middle of each action */
Judge judge_look(const PictureSet &original);
/* all pictures of one frame of a motion ("walk" or one of ACTION_NAMES); an action's arms are not to be held oddly */
Judge judge_frame(const PictureSet &original, const std::string &motion, int frame);

/* what the knobs' values are held to: each step away from it costs a little, two steps four times as much */
struct Pull {
    std::vector<double> to; /* a value for each knob; empty: where they are */
    double price = 0.00003;
    bool lenient = false; /* being far away costs hardly more than being near: for a limb that really swings */
};

/* Changes the knobs' values in `subject` to better ones, if there are any; its score after that, without the price. */
double improve(Subject &subject, const std::vector<Knob> &knobs, const Judge &judge, const SearchOptions &options,
               const Pull &pull = {});

/* Puts each knob's value by itself where it is pulled to, if what is seen allows it. A search moves all of them at once
   and so hardly ever brings back a single one that nobody sees. */
void settle(Subject &subject, const std::vector<Knob> &knobs, const Judge &judge, const Pull &pull);

/* For each of the pose's values the middle of the poses before and after this frame: a walk goes round, an action begins
   and ends standing. */
std::vector<double> between_neighbours(const PoseSet &poses, const std::string &motion, int frame);

/* The best `keep` of `options.tries` subjects with the knobs' values anywhere within their limits, the best one first:
   for a limb that is so far from its place that no small step looks any better. */
std::vector<Subject> scatter(const Subject &subject, const std::vector<Knob> &knobs, const Judge &judge,
                             const SearchOptions &options, size_t keep);

/* how long to look */
struct Effort {
    int rounds = 3;       /* over all there is to fit */
    unsigned workers = 1; /* threads */
    int steps = 60;       /* the longest single search; the others in proportion */
};

/* hears of each round's score */
using Told = std::function<void(int round, double score)>;

/* Fits the body, all parts and materials and the standing pose: each round the whole body, then part by part, then the
   colours. */
void fit_body(Subject &subject, const Judge &judge, const Effort &effort, const Told &told);

/* The same with the poses held: for a character with another body who moves as others do. */
void fit_figure(Subject &subject, const Judge &judge, const Effort &effort, const Told &told);

/* The same without the body and the pose: only parts, materials. */
void fit_look(Subject &subject, const Judge &judge, const Effort &effort, const Told &told);

/* Fits the eight poses of a motion ("walk" or one of ACTION_NAMES), each to its pictures in all facings; the body stays
   as it is. The first round finds them: a walk's each by itself from several guesses, an action's one after the other,
   its arms wherever they are. The others hold each pose to the middle of its neighbours; without that, a joint no
   picture shows well would tremble. */
void fit_motion(Subject &subject, const PictureSet &original, const std::string &motion, const Effort &effort,
                const Told &told);

#endif
