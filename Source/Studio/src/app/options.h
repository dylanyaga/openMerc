/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* The command line: the two folders Studio works on, and what a picture of a workspace needs (--screenshot and the
   options that set the scene for it). */
#ifndef STUDIO_OPTIONS_H
#define STUDIO_OPTIONS_H

#include <string>

class Desk;

struct Options {
    std::string content, gfx;
    std::string screenshot;              /* --screenshot FILE: draw a few frames, save the window, quit */
    int window_w = 1600, window_h = 900; /* --window W,H: a picture's size */
    int at_x = -1, at_y = -1;
    double zoom = 1;
    bool overlay = false, zones = false, grid = false, areas = false, hide_walls = false, light = false,
         transparent = false;
    unsigned flag_mask = 0;         /* --flags N: the map flag bits shown (--overlay: MOVEBLOCK) */
    int click_x = -1, click_y = -1; /* --demo-click X,Y: a click on that tile, for pictures and checks */
    int zone = 0;                   /* --zone N: the zone the brush holds */
    bool click_right = false;       /* --demo-right: the demo click is a right click */
    int brush_sprite = -1, brush_size = 1, area = -1;
    std::string server, world; /* --server PROGRAM --world DIR: whose players the Players workspace shows */
    int player = 0;            /* --player N: the one chosen at the start */
    std::string workspace;     /* --workspace NAME: the workspace to start in */
    std::string tool, layer;   /* --tool pencil|rect --layer background|foreground|decoration */
};

/* false when the command line cannot be understood: then usage() says how it goes. Folders not given are the
   checkout's own. */
bool parse_options(int argc, char **argv, Options &o);
void usage();

/* the first of the folders that exists: next to the program (build/linux/ in Source/Studio), or the cwd */
std::string find_folder(const char *relative_to_program, const char *relative_to_cwd);

/* the workspace, tool, brush and view the command line asks for; false when there is no such workspace */
bool set_scene(Desk &desk, const Options &o, std::string &err);

#endif
