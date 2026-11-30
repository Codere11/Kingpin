#pragma once
#include <SDL2/SDL.h>
struct BlockAtlas { SDL_Texture *layer[14]{}; ~BlockAtlas(); };
bool bp_load_atlas(SDL_Renderer *ren, BlockAtlas &atlas);
