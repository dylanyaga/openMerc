/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* A panel on a screen that isn't there: ImGui draws it into nothing, and a test clicks its widgets by the words on
   them and types into its boxes, as a person would. */
#ifndef STUDIO_UI_SCREEN_H
#define STUDIO_UI_SCREEN_H

#include <functional>
#include <map>
#include <string>
#include <vector>
#include "imgui.h"

class UiScreen {
  public:
    /* `panel` draws the contents of a window of `width` x `height` */
    explicit UiScreen(std::function<void()> panel, float width = 420, float height = 900);
    ~UiScreen();
    UiScreen(const UiScreen &) = delete;
    UiScreen &operator=(const UiScreen &) = delete;

    void frame();
    /* whether a widget with this label (without what follows a ##) was drawn */
    bool has(const std::string &label) const;
    /* whether the text stands anywhere in the panel */
    bool shows(const std::string &text) const;
    /* clicks the nth widget with this label; a test fails when there is none */
    void click(const std::string &label, int nth = 0);
    /* clicks a box, writes `text` in place of what is in it, and presses Enter */
    void type(const std::string &label, const std::string &text, int nth = 0);
    void press(ImGuiKey key);

    /* told by ImGui's test hooks while a frame is drawn */
    void saw(ImGuiID id, ImVec2 from, ImVec2 to);
    void named(ImGuiID id, const char *label);

  private:
    struct Widget {
        ImVec2 from, to;
    };
    ImVec2 middle(const std::string &label, int nth) const;

    std::function<void()> panel;
    ImVec2 size;
    ImGuiContext *context;
    std::map<ImGuiID, Widget> places;
    std::map<std::string, std::vector<Widget>> widgets;
    std::string text;
};

#endif
