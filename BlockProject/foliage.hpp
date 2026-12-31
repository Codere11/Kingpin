#pragma once
#include <SDL2/SDL.h>
#include <vector>
#include <functional>
#include "scene.hpp"
// Per-biome 3D voxel ground cover (grass tufts, flowers, fern bushes, pebbles,
// snow lumps) collected into the main scene so it depth-sorts, lights and
// fogs exactly like every other object.
struct FoliageCamera { float x,y,z,yaw,pitch; };
class GlScene;
void collect_foliage(std::vector<SceneTri>&out,const FoliageCamera&cam,int W,int H,float px,float py,
                     float now,float radius,int seed,std::function<bool(float,float)> tilled={});
void collect_foliage_gl(GlScene&gl,const FoliageCamera&cam,float px,float py,
                        float now,float radius,int seed,std::function<bool(float,float)> tilled={});
