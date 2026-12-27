/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What the panels and dialogs of the window are made of, besides ImGui's own. */
#ifndef FIGURES_WIDGETS_H
#define FIGURES_WIDGETS_H

#include <string>

#include "imgui.h"
#include "app/cut_out.h"

/* the colours of what the window says: well done, and what is wrong */
inline constexpr ImVec4 GOOD(0.5f, 1, 0.5f, 1), BAD(1, 0.5f, 0.4f, 1);
inline constexpr ImU32 PICTURE_BACK = IM_COL32(24, 24, 32, 255); /* behind every picture of a character */

/* what is said about the last widget while the mouse rests on it */
void help(const char *tip);

/* `problem`, if there is one */
void show_problem(const std::string &problem);

/* the word before a widget, which begins `at` pixels from the left */
void label(const char *name, float at = 100);

/* a button for one of several things to choose from: it stays bright while it is the chosen one */
bool choice(const char *name, bool chosen, ImVec2 size = {0, 0});

/* a picture to click: a frame around it, bright when chosen */
bool picture_button(const char *id, ImTextureID picture, ImVec2 size, bool chosen,
                    const CutOut &cut = {{0, 0}, {1, 1}});

/* one of many things to choose from, three in a row, with its name below */
bool tile(size_t i, const std::string &name, ImTextureID picture, const CutOut &cut, bool chosen);

/* A box for a name, with a hint while it is empty. */
enum class Typed {
    Nothing,
    Changed,
    Entered /* and Enter */
};
Typed text_box(const char *id, const char *hint, std::string &text, float width, size_t most = 64);

#endif
