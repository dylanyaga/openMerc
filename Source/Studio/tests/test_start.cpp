/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* How Studio and Sprite Studio begin and end (Common/ui_window). */
#include "doctest.h"

#include "Common/ui_window.h"
#include "imgui.h"

namespace {

/* what SDL uses in one case; SDL_Quit forgets it. "dummy" loads neither the graphics driver nor D-Bus, which keep memory
   to the end: a leak for the sanitizer tests */
void drivers(const char *video, const char *render)
{
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, video, SDL_HINT_OVERRIDE);
    SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, render, SDL_HINT_OVERRIDE);
}

bool sdl_runs()
{
    return SDL_WasInit(SDL_INIT_VIDEO) != 0;
}

} // namespace

TEST_CASE("the program's window: what was begun is ended again, whether or not it opened")
{
    REQUIRE_FALSE(sdl_runs());

    SUBCASE("it opens")
    {
        drivers("dummy", "software");
        {
            const UiWindow screen("a title", "an-id", 320, 200);

            INFO(screen.problem);
            REQUIRE(screen.renderer);
            CHECK(screen.problem.empty());
            CHECK(sdl_runs());
            CHECK(ImGui::GetCurrentContext());
            CHECK(std::string(SDL_GetWindowTitle(screen.window)) == "a title");
        }
        CHECK_FALSE(ImGui::GetCurrentContext());
    }
    SUBCASE("there is no display")
    {
        drivers("no such driver", "software");
        const UiWindow screen("a title", "an-id", 320, 200);

        CHECK_FALSE(screen.window);
        CHECK_FALSE(screen.renderer);
        CHECK(screen.problem.starts_with("Cannot open the window: "));
        CHECK(screen.problem.size() > std::string("Cannot open the window: ").size());
        CHECK_FALSE(ImGui::GetCurrentContext());
    }
    SUBCASE("nothing can draw in the window")
    {
        drivers("dummy", "no such driver");
        {
            const UiWindow screen("a title", "an-id", 320, 200);

            CHECK(sdl_runs()); /* the window was there already */
            CHECK(screen.window);
            CHECK_FALSE(screen.renderer);
            CHECK(screen.problem.starts_with("Cannot open the window: "));
        }
    }
    CHECK_FALSE(sdl_runs());
}
