/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The program: makes a character's pictures from a figure's file. */
#include <cstdio>
#include <string>
#include <vector>

#include "draw/character_set.h"
#include "figure/figure_text.h"

static int usage()
{
    fprintf(stderr,
            "openmerc-figures draw FIGURE.toml FOLDER [--replace]\n"
            "    draws all pictures of a character into the folder, as NNN.png: Studio's Art page takes them in\n"
            "    --replace   over the pictures that are there already\n");
    return 2;
}

int main(int argc, char **argv)
{
    std::vector<std::string> args(argv + 1, argv + argc);
    const bool replace = std::erase(args, "--replace") > 0;
    Figure figure;
    PoseSet poses;
    std::string err;

    if (args.size() != 3 || args[0] != "draw") {
        return usage();
    }
    if (!load_figure(args[1], figure, poses, err)) {
        fprintf(stderr, "%s\n", err.c_str());
        return 1;
    }
    const std::map<int, Picture> pictures = draw_set(figure, poses);

    if (!save_set(pictures, args[2], replace, err)) {
        fprintf(stderr, "%s\n", err.c_str());
        return 1;
    }
    printf("%s: %zu pictures in %s\n", figure.name.c_str(), pictures.size(), args[2].c_str());
    return 0;
}
