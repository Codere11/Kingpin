#pragma once
#include <cstdint>
#include "world.hpp"
// BlockProject game source: the ONLY producer of block material ids.
void bp_fill_tile_ids(const TerrainWorld &world, uint8_t *out,
                      int tx0, int ty0, int w, int d, float cell);
