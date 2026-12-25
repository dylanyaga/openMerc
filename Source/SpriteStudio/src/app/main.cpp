/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The program: makes a character's pictures from a figure's file, and holds a figure against a character of the game. */
#include <cstdio>
#include <cstdlib>
#include <string>
#include <filesystem>
#include <vector>

#include "app/window.h"
#include "draw/character_set.h"
#include "draw/parallel.h"
#include "edit/in_game.h"
#include "figure/figure_text.h"
#include "fit/compare.h"
#include "fit/fit.h"

namespace {

int usage()
{
    fprintf(stderr,
            "openmerc-sprite-studio [FIGURE.toml] [--graphics FOLDER] [--beside FIRST] [--screenshot FILE.png]\n"
            "    the window: change a character and see him move\n"
            "    --beside        the game's character next to him, by its first picture\n"
            "    --screenshot    saves what the window shows and ends\n"
            "openmerc-sprite-studio draw FIGURE.toml FOLDER [--replace]\n"
            "    draws all pictures of a character into the folder, as NNN.png: Studio's Art page takes them in\n"
            "    --replace       over the pictures that are there already\n"
            "openmerc-sprite-studio put FIGURE.toml [--graphics FOLDER]\n"
            "    makes it one of the game's characters, or draws it anew there; Studio offers it as a look\n"
            "openmerc-sprite-studio compare FIGURE.toml FIRST [--graphics FOLDER] [--sheet MOTION FILE.png]\n"
            "    how much the figure looks like the game's character whose first picture is FIRST\n"
            "    --graphics      where the game's pictures are (Resources/Graphics)\n"
            "    --sheet         also draws both, one motion of them: stand, walk, turn, attack, pick_up, ...\n"
            "openmerc-sprite-studio fit FIGURE.toml FIRST WHAT [--graphics FOLDER] [--rounds N]\n"
            "    changes the figure's files to make it look more like that character. WHAT is\n"
            "    stand           his body and how he stands, by the pictures of him standing and turning\n"
            "    body            the same, by half of the walk's pictures too (fit the walk first)\n"
            "    figure          his body, parts and colours by some pictures of every motion; for one who moves as\n"
            "                    another does: the poses stay\n"
            "    look            the same without the body: only parts and colours\n"
            "    walk, attack, pick_up, ...   his poses in that motion\n"
            "    actions         his poses in all eight of them, attack to skill\n"
            "    --rounds        how often it goes over all of it (3)\n");
    return 2;
}

int failed(const std::string &err)
{
    fprintf(stderr, "%s\n", err.c_str());
    return 1;
}

/* takes "--name" and the `count` words after it out of the arguments; empty if it is not there or too short */
std::vector<std::string> take(std::vector<std::string> &args, const std::string &name, size_t count)
{
    const auto at = std::ranges::find(args, name);

    if ((size_t)(args.end() - at) <= count) {
        return {};
    }
    const std::vector<std::string> out(at + 1, at + 1 + (std::ptrdiff_t)count);

    args.erase(at, at + 1 + (std::ptrdiff_t)count);
    return out;
}

} // namespace

int main(int argc, char **argv)
{
    std::vector<std::string> args(argv + 1, argv + argc);
    const bool replace = std::erase(args, "--replace") > 0;
    const std::vector<std::string> graphics = take(args, "--graphics", 1), sheet = take(args, "--sheet", 2),
                                   rounds = take(args, "--rounds", 1);
    Subject subject;
    PictureSet original;
    std::string err;

    if (args.empty() || args[0].ends_with(".toml")) {
        const std::vector<std::string> beside = take(args, "--beside", 1), screenshot = take(args, "--screenshot", 1);
        const std::string figure = args.empty() ? "Resources/Figures/mercenary.toml" : args[0];

        if (args.size() > 1) {
            return usage();
        }
        return run_window({.figures = std::filesystem::path(figure).parent_path().string(),
                           .graphics = graphics.empty() ? "Resources/Graphics" : graphics[0],
                           .open = figure,
                           .screenshot = screenshot.empty() ? "" : screenshot[0],
                           .compare = beside.empty() ? 0 : atoi(beside[0].c_str())});
    }
    const size_t wanted = args.empty()                                ? 0
                          : args[0] == "put"                          ? 2
                          : args[0] == "draw" || args[0] == "compare" ? 3
                          : args[0] == "fit"                          ? 4
                                                                      : 0;

    if (!wanted || args.size() != wanted) {
        return usage();
    }
    if (!load_figure(args[1], subject.figure, subject.poses, err)) {
        return failed(err);
    }
    if (args[0] == "draw") {
        const PictureSet pictures = draw_set(subject.figure, subject.poses);

        if (!save_set(pictures, args[2], replace, err)) {
            return failed(err);
        }
        printf("%s: %zu pictures in %s\n", subject.figure.name.c_str(), pictures.size(), args[2].c_str());
        return 0;
    }
    if (args[0] == "put") {
        const std::string file = std::filesystem::path(args[1]).stem().string();
        InGame place;

        if (!put_in_game(draw_set(subject.figure, subject.poses), graphics.empty() ? "Resources/Graphics" : graphics[0],
                         file, subject.figure.name, place, err)) {
            return failed(err);
        }
        printf("%s: character %d of the game, room for %d more\n", place.name.c_str(), place.first, place.places);
        return 0;
    }
    if (!load_original(graphics.empty() ? "Resources/Graphics" : graphics[0], atoi(args[2].c_str()), original, err)) {
        return failed(err);
    }
    if (args[0] == "fit") {
        if (subject.figure.kind != BodyKind::Person) {
            return failed("only a person can be fitted so far");
        }
        const std::string &what = args[3];
        std::string doing = what;
        const bool poses_stay = what == "figure" || what == "look"; /* others may share them */
        const Effort effort = {.rounds = rounds.empty() ? 3 : atoi(rounds[0].c_str()), .workers = cores(2)};
        const Told told = [&](int round, double score) {
            printf("%s, round %d: %.4f\n", doing.c_str(), round, score);
            fflush(stdout);
            /* what is found so far is kept if the program is stopped */
            if (err.empty() && save_text(figure_toml(subject.figure), args[1], err) && !poses_stay) {
                save_text(poses_toml(subject.poses), poses_path(args[1], subject.figure), err);
            }
        };

        if (what == "stand" || what == "body") {
            fit_body(subject, what == "stand" ? judge_stand(original) : judge_body(original), effort, told);
        } else if (what == "figure") {
            fit_figure(subject, judge_look(original), effort, told);
        } else if (what == "look") {
            fit_look(subject, judge_look(original), effort, told);
        } else if (what == "actions") {
            for (const char *action : ACTION_NAMES) {
                doing = action;
                fit_motion(subject, original, action, effort, told);
            }
        } else if (what == "walk" || std::ranges::find(ACTION_NAMES, what) != std::end(ACTION_NAMES)) {
            fit_motion(subject, original, what, effort, told);
        } else {
            return usage();
        }
        return err.empty() ? 0 : failed(err);
    }
    const PictureSet copy = draw_set(subject.figure, subject.poses);

    printf("%s", comparison(original, copy).c_str());
    if (!sheet.empty() && !save_sheet(original, copy, sheet[0], sheet[1], err)) {
        return failed(err);
    }
    return 0;
}
