#pragma once
#include <cstdint>
// SINGLE C++ authority for all ground decisions: coastline, climate, biome,
// weights, palette color and material/texture layer.  Ocean is the exception,
// handled here as layer 4.
struct GroundSample { float weights[5]; uint8_t rgb[3]; };
void bp_ground_sample(float wx, float wy, int seed, float edge,
                      float anchor_y, float anchor_shape, GroundSample *out);
