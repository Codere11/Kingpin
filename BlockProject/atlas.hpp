#pragma once
#include <SDL2/SDL.h>
// Ground textures: 0..16 = the 17 biomes, 17 = beach sand, 18 = ocean.
struct BlockAtlas { SDL_Texture *layer[19]{}; ~BlockAtlas(); };
bool bp_load_atlas(SDL_Renderer *ren, BlockAtlas &atlas);
