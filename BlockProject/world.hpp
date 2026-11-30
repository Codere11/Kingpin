#pragma once
#include <cstdint>
#include <array>
// Single authority for BlockProject world generation: coastline, climate,
// biomes, material ids and biome colors.  No other module may invent these.
class TerrainWorld {
public:
    TerrainWorld(int seed = 20240501, float coast_edge = 0.0f,
                 float anchor_y = 0.0f, float anchor_shape = 0.0f);
    float coast_at(float y) const;
    float temperature(float x, float y) const;
    float humidity(float x, float y) const;
    void biome_weights(float x, float y, float *w) const; // grass,sand,snow,dry,ocean
    void biome_color(float x, float y, uint8_t *rgb) const;
    uint8_t material_at(float x, float y) const;
    void fill_materials(uint8_t *out, int tx0, int ty0, int w, int d,
                        float cell) const;
    int seed() const { return seed_; }
private:
    int seed_;
    float edge_, anchor_y_, anchor_shape_;
};
