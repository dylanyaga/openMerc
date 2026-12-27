/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Pictures as ImGui shows them. Without a renderer (the tests' screen) every picture is the same nothing. */
#ifndef FIGURES_TEXTURES_H
#define FIGURES_TEXTURES_H

#include <SDL3/SDL.h>
#include <map>
#include <memory>
#include <optional>
#include <string>

#include "imgui.h"
#include "Common/sprite_numbers.h"
#include "draw/picture.h"

/* While it is there, what goes into the draw list keeps its pixels sharp: ImGui's renderer smooths every picture, whatever
   its texture says. */
class Sharp {
  public:
    explicit Sharp(ImDrawList *to) : list(to)
    {
        list->AddCallback(ImGui::GetPlatformIO().DrawCallback_SetSamplerNearest, nullptr);
    }
    ~Sharp()
    {
        list->AddCallback(ImGui::GetPlatformIO().DrawCallback_SetSamplerLinear, nullptr);
    }
    Sharp(const Sharp &) = delete;
    Sharp &operator=(const Sharp &) = delete;

  private:
    ImDrawList *list;
};

class Textures {
  public:
    /* `graphics`: the folder with the game's pictures */
    Textures(SDL_Renderer *r, std::string graphics_folder) : renderer(r), graphics(std::move(graphics_folder))
    {}

    /* the picture in a place of the window, which shows one after the other */
    ImTextureID in_place(const std::string &place, const Picture &picture);
    /* a picture of the game and its size; nothing (0) if it can't be read */
    struct Loaded {
        ImTextureID id = 0;
        float w = 0, h = 0;
    };
    Loaded sprite(int number);
    /* the files may be others now. Not while a picture of them is still to be drawn. */
    void forget_files()
    {
        files.clear();
        sprites.reset();
    }

  private:
    struct Destroy {
        void operator()(SDL_Texture *t) const
        {
            SDL_DestroyTexture(t);
        }
    };
    using Texture = std::unique_ptr<SDL_Texture, Destroy>;
    struct Place {
        Texture texture;
        Picture shown;
    };

    SDL_Renderer *renderer;
    std::string graphics;
    std::map<std::string, Place> places;
    std::optional<NumberedSprites> sprites; /* the names of the files, read when the first is asked for */
    std::map<int, std::pair<Texture, Loaded>> files;
};

#endif
