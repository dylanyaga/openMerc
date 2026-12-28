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

#include <string>
#include <vector>

#include "app/colours_panel.h"
#include "app/comparison.h"
#include "app/draw_emblem.h"
#include "app/hand_over.h"
#include "app/name_dialog.h"
#include "app/stage_view.h"
#include "app/textures.h"
#include "app/wearing_panel.h"
#include "edit/character_files.h"
#include "edit/document.h"
#include "edit/stage.h"
#include "edit/wardrobe.h"

class Window {
  public:
    /* `figures`: the folder with the characters' files; `graphics`: the game's pictures */
    Window(SDL_Renderer *renderer, std::string figures, std::string graphics);

    bool open(const std::string &path, std::string &err);
    /* the game's character that stands beside ours, by its sprite (characters/templar_m); "" for nobody */
    bool compare_with(const std::string &sprite, std::string &err);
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
    enum class Dialog {
        None,
        Open,
        Compare,
        NewCharacter,
        NewPreset,
        DrawEmblem,
        Game,
        GameInChains,
        Folder,
        NotSaved
    };
    /* what a dialog is called, what is done as it comes up (nullptr: nothing), and what it shows */
    struct DialogRow {
        Dialog dialog;
        const char *title;
        void (Window::*begin)();
        void (Window::*show)();
    };
    static const DialogRow DIALOGS[];
    /* what somebody wants to do who may have something to save first */
    enum class Leave {
        Quit,
        Open
    };

    void menus();
    void file_menu();
    void keys();
    void tabs();
    void left_panel();
    void right_panel();
    void dialogs();
    void save();
    void leave(Leave how);
    void leave_now();

    void begin_open();
    void begin_compare();
    void begin_new_character();
    void begin_new_preset();
    void begin_game();
    void begin_game_in_chains();
    void begin_folder();
    void begin_not_saved();
    void show_open();
    void show_compare();
    void show_new_character();
    void show_new_preset();
    void show_draw_emblem();
    void show_game();
    void show_folder();
    void show_not_saved();

    std::string figures;
    Textures textures;
    Wardrobe wardrobe;
    HandOver hand_over;
    DrawEmblem draw_emblem;
    StageView stage_view;
    WearingPanel wearing;
    ColoursPanel colours;
    Comparison comparison;
    NameDialog new_character, new_preset;
    bool game_changed = false; /* some of its pictures are others since the last frame */
    Tab tab = Tab::Shape;
    Dialog next = Dialog::None; /* comes up in this frame */
    Leave leaving = Leave::Quit;
    std::string wanted;                    /* the file to open */
    std::string problem;                   /* what went wrong last */
    std::string save_problem;              /* why it could not be saved before that */
    std::vector<CharacterFile> characters; /* there are to open */
};

/* Opens the window and shows it until it is closed; the program's exit status. Without `figures` or `graphics` it asks
   for the Resources folder first; without `open` it begins with the first character. `screenshot`: saves what is seen
   after a moment as that PNG and ends. */
struct WindowOptions {
    std::string figures, graphics, open, screenshot;
    std::string compare; /* a character of the game that stands beside him, or empty */
    int motion = -1, width = 1400, height = 900;
};
int run_window(WindowOptions options);

#endif
