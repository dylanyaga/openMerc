/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Somebody sits at Studio: the whole program with the village on the desk (or the content folder named), without a window
   and, but for a test that brings a renderer, without pictures: a click on the map lands on the tile under the cursor. */
#ifndef STUDIO_SITTING_H
#define STUDIO_SITTING_H

#include <memory>
#include "app/studio.h"
#include "Common/tests/ui_screen.h"
#include "village.h"

struct Sitting {
    Project project;
    std::unique_ptr<Desk> desk;
    std::unique_ptr<Studio> studio;
    std::unique_ptr<UiScreen> screen;

    explicit Sitting(Workspace w = Workspace::Terrain, const std::string &content = "",
                     SDL_Renderer *renderer = nullptr)
    {
        std::string err;

        project.content = content;
        if (content.empty()) {
            village(project.map);
        } else {
            REQUIRE_MESSAGE(project.files.scan(GFX, err), err);
            REQUIRE_MESSAGE(project.map.load(content, project.ids(), err), err);
        }
        desk = std::make_unique<Desk>(project, nullptr, renderer);
        studio = std::make_unique<Studio>(*desk, "");
        screen = std::make_unique<UiScreen>(UiScreen::WHOLE, [this] { studio->frame(1.f / 60); }, 1600.f, 900.f);
        ready();
        desk->enter(w);
        screen->frame();
    }
    /* painting waits for the overview */
    void ready()
    {
        while (!desk->overview.done()) {
            SDL_Delay(1);
        }
        screen->frame();
    }
    MapData &map()
    {
        return project.map;
    }
    Picks &picks()
    {
        return desk->picks;
    }
    void look_at(int x, int y)
    {
        desk->view.centre_on(x, y);
        screen->frame();
    }
    void point(int x, int y)
    {
        const Vec at = studio->tile_on_screen(x, y);

        screen->move_to(at.x, at.y);
        REQUIRE(desk->view.cursor_x == x);
        REQUIRE(desk->view.cursor_y == y);
    }
    void click(int x, int y)
    {
        point(x, y);
        screen->hold(true);
        screen->hold(false);
    }
    void drag(int x, int y, int to_x, int to_y)
    {
        point(x, y);
        screen->hold(true);
        point(to_x, to_y);
        screen->hold(false);
    }
    int item(int number)
    {
        for (size_t i = 0; i < map().items.size(); i++) {
            if (map().items[i].number == number) {
                return (int)i;
            }
        }
        FAIL("There is no such item.");
        return -1;
    }
    bool said(const std::string &text)
    {
        return desk->message.find(text) != std::string::npos;
    }
};

#endif
