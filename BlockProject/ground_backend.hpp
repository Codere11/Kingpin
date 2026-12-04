#pragma once
#include <SDL2/SDL.h>
#include "world.hpp"
#include "atlas.hpp"
#include "biomes.hpp"
void bp_draw_ground(SDL_Renderer *r, const TerrainWorld &world,
                    const BlockAtlas &atlas, float px, float py,
                    float yaw, float pitch, float eye_z,
                    int vw, int vh, int range, int far_range=0);
