/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Figures and pose sets as text files (the TOML subset of Common/toml.h, which has whole numbers only: lengths are
   in tenths of a pixel, angles in tenths of a degree). */
#ifndef FIGURES_FIGURE_TEXT_H
#define FIGURES_FIGURE_TEXT_H

#include <string>

#include "figure/figure.h"
#include "figure/pose.h"

std::string figure_toml(const Figure &figure);
std::string poses_toml(const PoseSet &poses);

/* a look: the same without a body and its poses, for others to put on */
std::string look_toml(const Figure &look);
bool look_from_toml(const std::string &text, Figure &out, std::string &err);

/* false with err, which names what is wrong; what is not said in the file keeps its usual value */
bool figure_from_toml(const std::string &text, Figure &out, std::string &err);
/* an action or walk the file does not have is standing still */
bool poses_from_toml(const std::string &text, PoseSet &out, std::string &err);

/* reads the figure and its pose set, which lies beside it as poses/NAME.toml */
bool load_figure(const std::string &path, Figure &figure, PoseSet &poses, std::string &err);
bool load_look(const std::string &path, Figure &look, std::string &err);
/* where the pose set of the figure in this file is */
std::string poses_path(const std::string &figure_path, const Figure &figure);
bool save_text(const std::string &text, const std::string &path, std::string &err);

#endif
