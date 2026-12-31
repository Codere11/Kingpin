#pragma once
#include <cstdint>
// SINGLE C++ authority for the complete SettleWest ground system.
//
// The world is a bounded 12.5 km x 12.5 km map (scaled 4x down from the old
// 50 km map; settlements keep their original physical size):
//   x, y in [-BP_WORLD_HALF, +BP_WORLD_HALF], centre (0, 0).
//   The map border is deep sea; the land is one organic continent defined by
//   a multi-scale noise field (bays, peninsulas, islands) -- no box, no ring.
//   Climate is a 2-D patchwork over the whole map (all biomes everywhere),
//   with only a gentle latitude bias: far north leans cold, far south hot.
struct GroundSample { float weights[5]; uint8_t rgb[3]; int biome; };
// Compact per-tile sample (what the ground, plants and trees need), cached:
// the map is static, so the same tile is answered once.
struct TileInfo { int8_t biome; uint8_t r,g,b,snow; };

constexpr float BP_WORLD_SCALE = 4.0f;       // linear downscale vs old map
constexpr float BP_WORLD_HALF = 200000.0f;   // 6.25 km half: 12.5 km across
constexpr float BP_BEACH      = 110.0f;      // beach width inland from the waterline

void bp_set_spawn(float x, float y);
float bp_shore_dist(float x, float y, int seed);   // > 0 inland, <= 0 water (world units)
bool bp_is_water(float x, float y, int seed);
void bp_spawn_point(int seed, float &x, float &y);         // the landing on a shore at mid-latitude
void bp_ship_anchor(int seed, float &x, float &y);         // offshore just out from the landing
// Place a settlement's player/shore spawn and its ship directly in front of
// the camp along the shore normal. Ship angle is world heading of the bow
// (local +X) parallel to the shoreline tangent.
void bp_settlement_shore_placement(float camp_x, float camp_y, int seed,
                                   float &spawn_x, float &spawn_y,
                                   float &ship_x, float &ship_y, float &ship_angle);
// Heading parallel to the shoreline at an offshore point (ship anchor).
float bp_shore_tangent_angle(float x, float y, int seed);
void bp_clamp_inland(float &x, float &y, int seed, float margin);
TileInfo bp_tile_info(int tx, int ty, int seed);   // cached tile (tx,ty) sample
void bp_biome_rgb(int biome, uint8_t *rgb);
void bp_ground_sample(float wx, float wy, int seed, float edge,
                      float anchor_y, float anchor_shape, GroundSample *out);
