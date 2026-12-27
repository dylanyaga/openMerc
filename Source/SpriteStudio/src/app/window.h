/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The window: the character on a stage, moving, and beside him what can be changed. */
#ifndef FIGURES_WINDOW_H
#define FIGURES_WINDOW_H

#include <span>
#include <string>
#include <vector>

#include "app/cut_out.h"
#include "app/draw_emblem.h"
#include "app/hand_over.h"
#include "app/textures.h"
#include "edit/character_files.h"
#include "edit/document.h"
#include "edit/fittings.h"
#include "edit/pictures.h"
#include "edit/stage.h"
#include "edit/wardrobe.h"

struct PlaceRow;

class Window {
  public:
    /* `figures`: the folder with the characters' files; `graphics`: the game's pictures */
    Window(SDL_Renderer *renderer, std::string figures, std::string graphics);

    bool open(const std::string &path, std::string &err);
    /* the game's character that stands beside ours, by its first picture; 0 for nobody */
    bool compare_with(int first, std::string &err);
    /* everything of one frame */
    void frame(double seconds);
    /* the window is to be closed: asks first if something is not saved */
    void quit();

    bool running = true;
    Document document;
    Stage stage;

  private:
    enum class Tab {
        Shape,
        Limbs,
        Clothes,
        Emblems,
        Presets
    };
    enum class Ask {
        Nothing,
        Quit,
        Open
    };

    void menus();
    void keys();
    void left_panel();
    void shape_panel();
    void things_panel(std::span<const PlaceRow> rows, Place &chosen_place);
    void torn_slider(Place place);
    void emblem_sliders(Place place);
    void presets_panel();
    void look_panel();
    void material(size_t which, const std::vector<std::string> &on);
    void middle();
    void ground(ImVec2 centre, float zoom);
    void person(const char *place, const Picture &picture, ImVec2 centre, float zoom, const char *name);
    void motions();
    bool can_be_chained() const;
    void ways();
    void popups();
    void choose_character();
    void choose_original();
    void save();
    void lose(Ask what);

    std::string figures, graphics;
    Textures textures;
    Pictures pictures;
    Wardrobe wardrobe;
    Fittings fittings;
    HandOver hand_over;
    DrawEmblem draw_emblem;
    bool game_changed = false; /* some of its pictures are others since the last frame */
    Tab tab = Tab::Shape;
    /* whose things are shown */
    Place chosen_clothes = Place::Weapon, chosen_limb = Place::Head, chosen_emblem = Place::OnChest;
    Taken preset_parts; /* what is taken from a preset */
    PictureSet original;
    int compared = 0;
    int floor = 0;
    Ask ask = Ask::Nothing;
    std::string wanted;       /* the file to open once the question is answered */
    std::string save_problem; /* why it could not be saved before that */
    std::string open_next;    /* a popup's name */
    std::string new_name, new_preset, problem;
    bool preset_there = false; /* there is one of the name `new_preset` */
    std::vector<CharacterFile> characters;
    std::vector<std::vector<std::string>> made_of; /* seen_on() the character at this revision */
    unsigned made_of_revision = 0;
};

/* Opens the window and shows it until it is closed; the program's exit status. Without `figures` or `graphics` it asks
   for the Resources folder first; without `open` it begins with the first character. `screenshot`: saves what is seen
   after a moment as that PNG and ends. */
struct WindowOptions {
    std::string figures, graphics, open, screenshot;
    int compare = 0, motion = -1, width = 1400, height = 900;
};
int run_window(WindowOptions options);

#endif
