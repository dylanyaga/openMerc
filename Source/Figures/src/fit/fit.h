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
/* every angle of the poses `of` gives a reference to, so several can be found at once */
std::vector<Knob> pose_knobs(const std::function<Pose &(Subject &)> &of);
/* the rings, ends, squareness and place of a part */
std::vector<Knob> part_knobs(const Figure &figure, size_t part);
std::vector<Knob> material_knobs(size_t material);
/* light and edge; not from where he is seen, which was measured */
std::vector<Knob> light_knobs();

/* the pictures (by offset) a subject is judged by */
struct Judge {
    const PictureSet &original;
    std::vector<int> offsets;

    /* the mean resemblance, 1 = the same pictures */
    double operator()(const Subject &subject) const;
};

/* the standing pose from sixteen sides: the facings and the ways in the middle between them, as far as there are pictures */
Judge judge_stand(const PictureSet &original);
/* the same and every other picture of the walk: long steps show the hips and the thighs better than standing does */
Judge judge_body(const PictureSet &original);
/* all pictures of one frame of a motion ("walk" or one of ACTION_NAMES) */
Judge judge_frame(const PictureSet &original, const std::string &motion, int frame);

/* what the knobs' values are held to: each step away from it costs a little, two steps four times as much */
struct Pull {
    std::vector<double> to; /* a value for each knob; empty: where they are */
    double price = 0.00003;
};

/* Changes the knobs' values in `subject` to better ones, if there are any; its score after that, without the price. */
double improve(Subject &subject, const std::vector<Knob> &knobs, const Judge &judge, const SearchOptions &options,
               const Pull &pull = {});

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

/* Fits the eight poses of a motion ("walk" or one of ACTION_NAMES), each to its pictures in all facings; the body stays
   as it is. The first round looks for each pose by itself, from several guesses; the others hold each one to the middle
   of its neighbours. Without that, a joint no picture shows well would tremble. */
void fit_motion(Subject &subject, const PictureSet &original, const std::string &motion, const Effort &effort,
                const Told &told);

#endif
