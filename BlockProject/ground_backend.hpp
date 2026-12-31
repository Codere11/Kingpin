#pragma once
#include <SDL2/SDL.h>
#include "world.hpp"
#include "atlas.hpp"
#include "biomes.hpp"
// Ground LOD: full-res tiles within `range` tiles, 16-tile chunks out to
// `far_range`, 64-tile chunks out to the horizon (fogged into the sky colour).
void bp_draw_ground(SDL_Renderer *r, const TerrainWorld &world,
                    const BlockAtlas &atlas, float px, float py,
                    float yaw, float pitch, float eye_z,
                    int vw, int vh, int range, int far_range,
                    int skyR, int skyG, int skyB, float roll = 0.0f);
