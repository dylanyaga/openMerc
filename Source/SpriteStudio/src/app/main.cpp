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
#include <algorithm>
#include <charconv>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include "Common/find_folder.h"
#include "app/window.h"
#include "draw/character_set.h"
#include "draw/parallel.h"
#include "edit/in_game.h"
#include "edit/resources.h"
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
            "openmerc-sprite-studio put FIGURE.toml [--in-chains] [--graphics FOLDER]\n"
            "    makes it one of the game's characters, or draws it anew there; Studio offers it as a look\n"
            "    --in-chains     not the character but a thing that stands there: him in chains, for a wall to the\n"
            "                    north and one to the east; Studio's Art page has it among the objects\n"
            "openmerc-sprite-studio compare FIGURE.toml FIRST [--graphics FOLDER] [--sheet MOTION FILE.png]\n"
            "    how much the figure looks like the game's character whose first picture is FIRST\n"
            "    --graphics      where the game's pictures are (Resources/Graphics of this checkout)\n"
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

/* a whole number from 1 up; false with err if the word is something else */
bool read_number(const std::string &word, const std::string &what, int &out, std::string &err)
{
    const char *const end = word.data() + word.size();
    int n = 0;
    const auto [stopped, why] = std::from_chars(word.data(), end, n);

    if (why != std::errc() || stopped != end || n < 1) {
        err = what + " must be a whole number from 1 up, not \"" + word + "\"";
        return false;
    }
    out = n;
    return true;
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

/* The checkout's own (the program lies in Source/SpriteStudio/build/linux), the one in the folder it was started from, or
   the one that was chosen before; empty names if there is none. */
Resources find_resources()
{
    std::string err;

    if (const auto near = resources_in(find_folder("../../../../Resources", "Resources"), err)) {
        return *near;
    }
    return resources_in(remembered_folder(settings_file(SETTINGS)), err).value_or(Resources{});
}

/* what was asked for: the words that are left, and the options any command may have been given */
struct Asked {
    std::vector<std::string> words;
    bool replace = false;
    CastAs as = CastAs::Character;
    std::string figures, graphics;              /* empty: not found */
    std::vector<std::string> sheet, screenshot; /* empty: not given */
    int rounds = 3, beside = 0;
    int first = 0; /* the first picture of the game's character a command is about */
};

/* false with err if an option says something it can't */
bool read_options(std::vector<std::string> args, Asked &a, std::string &err)
{
    const Resources found = find_resources();

    a.figures = found.figures;
    a.graphics = found.graphics;
    a.replace = std::erase(args, "--replace") > 0;
    a.as = std::erase(args, "--in-chains") > 0 ? CastAs::InChains : CastAs::Character;
    if (const std::vector<std::string> folder = take(args, "--graphics", 1); !folder.empty()) {
        a.graphics = folder[0];
    }
    a.sheet = take(args, "--sheet", 2);
    a.screenshot = take(args, "--screenshot", 1);
    for (const auto &[name, value] : {std::pair("--rounds", &a.rounds), std::pair("--beside", &a.beside)}) {
        const std::vector<std::string> given = take(args, name, 1);

        if (!given.empty() && !read_number(given[0], name, *value, err)) {
            return false;
        }
    }
    a.words = args;
    return true;
}

int window(const Asked &a)
{
    if (a.words.size() > 1) {
        return usage();
    }
    const std::filesystem::path figure = a.words.empty() ? "" : std::filesystem::absolute(a.words[0]);

    return run_window({.figures = figure.empty() ? a.figures : figure.parent_path().string(),
                       .graphics = a.graphics,
                       .open = figure.string(),
                       .screenshot = a.screenshot.empty() ? "" : a.screenshot[0],
                       .compare = a.beside});
}

/* The commands. Each gets the words, of which the first is its name and the second the file `subject` came from. */

int draw(const Asked &a, Subject &subject)
{
    const PictureSet pictures = draw_set(subject.figure, subject.poses);
    std::string err;

    if (!save_set(pictures, a.words[2], a.replace, err)) {
        return failed(err);
    }
    printf("%s: %zu pictures in %s\n", subject.figure.name.c_str(), pictures.size(), a.words[2].c_str());
    return 0;
}

int put(const Asked &a, Subject &subject)
{
    const std::string file = std::filesystem::path(a.words[1]).stem().string();
    InGame place;
    std::string err;

    const PictureSet pictures = draw_cast(subject.figure, subject.poses, a.as);

    if (pictures.empty()) {
        return failed("only a person can be in chains, by the pose in poses/in_chains.toml beside the figure");
    }
    if (!put_in_game(pictures, a.graphics, file, a.as, cast_name(subject.figure, a.as), place, err)) {
        return failed(err);
    }
    if (a.as == CastAs::InChains) {
        printf("%s: object %d of the game\n", place.name.c_str(), place.first);
        return 0;
    }
    printf("%s: character %d of the game, room for %d more\n", place.name.c_str(), place.first, place.places);
    return 0;
}

int compare(const Asked &a, Subject &subject)
{
    PictureSet original;
    std::string err;

    if (!load_original(a.graphics, a.first, original, err)) {
        return failed(err);
    }
    const PictureSet copy = draw_set(subject.figure, subject.poses);

    printf("%s", comparison(original, copy).c_str());
    if (!a.sheet.empty() && !save_sheet(original, copy, a.sheet[0], a.sheet[1], err)) {
        return failed(err);
    }
    return 0;
}

int fit(const Asked &a, Subject &subject)
{
    PictureSet original;
    std::string err;

    if (!load_original(a.graphics, a.first, original, err)) {
        return failed(err);
    }
    if (subject.figure.kind == BodyKind::Spider) {
        return failed("a spider can't be fitted so far");
    }
    const std::string &file = a.words[1], &what = a.words[3];
    std::string doing = what;
    const bool poses_stay = what == "figure" || what == "look"; /* others may share them */
    const Effort effort = {.rounds = a.rounds, .workers = cores(2)};
    const Told told = [&](int round, double score) {
        printf("%s, round %d: %.4f\n", doing.c_str(), round, score);
        fflush(stdout);
        /* what is found so far is kept if the program is stopped */
        if (err.empty() && save_text(figure_toml(subject.figure), file, err) && !poses_stay) {
            save_text(poses_toml(subject.poses), poses_path(file, subject.figure), err);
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

constexpr struct {
    const char *name;
    size_t words;  /* with it */
    bool graphics; /* it needs the game's pictures */
    bool original; /* its third word is FIRST */
    int (*run)(const Asked &a, Subject &subject);
} COMMANDS[] = {{"draw", 3, false, false, draw},
                {"put", 2, true, false, put},
                {"compare", 3, true, true, compare},
                {"fit", 4, true, true, fit}};

} // namespace

int main(int argc, char **argv)
{
    Asked a;
    std::string err;

    if (!read_options({argv + 1, argv + argc}, a, err)) {
        failed(err);
        return 2;
    }
    if (a.words.empty() || a.words[0].ends_with(".toml")) {
        return window(a);
    }
    for (const auto &command : COMMANDS) {
        if (a.words[0] == command.name && a.words.size() == command.words) {
            Subject subject;

            if (command.original && !read_number(a.words[2], "FIRST", a.first, err)) {
                failed(err);
                return 2;
            }
            if (command.graphics && a.graphics.empty()) {
                return failed("The game's pictures can't be found: say where they are with --graphics FOLDER");
            }
            return load_figure(a.words[1], subject.figure, subject.poses, err) ? command.run(a, subject) : failed(err);
        }
    }
    return usage();
}
