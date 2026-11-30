#pragma once
#include <cstdint>
#ifdef __cplusplus
extern "C" {
#endif
constexpr int BP_GRASS=1, BP_SAND=2, BP_SNOW=3, BP_DRY=4, BP_OCEAN=5;
float bp_coast_at(float y, int seed, float edge, float anchor_y, float anchor_shape);
uint8_t bp_material(float wx, float wy, int seed, float edge,
                    float anchor_y, float anchor_shape);
void bp_biome_weights(float wx, float wy, int seed, float *weights);
void bp_biome_color(float wx, float wy, int seed, uint8_t *rgb);
void bp_fill_materials(uint8_t *out, int tx0, int ty0, int w, int h,
                       float cell, int seed, float edge,
                       float anchor_y, float anchor_shape);
#ifdef __cplusplus
}
#endif
