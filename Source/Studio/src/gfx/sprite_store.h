/* The sprites as textures, loaded when first drawn. */
#ifndef STUDIO_SPRITE_STORE_H
#define STUDIO_SPRITE_STORE_H

#include <SDL3/SDL.h>
#include <vector>
#include "gfx/sprite_files.h"

struct Sprite {
    SDL_Texture *texture = nullptr;
    int w = 0, h = 0;
    bool tried = false;
};

class SpriteStore {
  public:
    SpriteStore(SDL_Renderer *r, const SpriteFiles &f) : renderer(r), files(f), sprites(MAX_SPRITE)
    {}
    ~SpriteStore();
    /* nullptr for a sprite with no file */
    const Sprite *get(int nr);

  private:
    SDL_Renderer *renderer;
    const SpriteFiles &files;
    std::vector<Sprite> sprites;
};

#endif
