#pragma once
#include <cstdint>
// SINGLE C++ authority for the complete SettleWest ground system.
struct GroundSample { float weights[5]; uint8_t rgb[3]; int biome; };
void bp_set_spawn(float x, float y);
float bp_coast_at(float y, int seed, float edge, float anchor_y);
void bp_biome_rgb(int biome, uint8_t *rgb);
void bp_ground_sample(float wx, float wy, int seed, float edge,
                      float anchor_y, float anchor_shape, GroundSample *out);
