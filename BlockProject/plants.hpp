#pragma once
#include <SDL2/SDL.h>
#include <cstdint>
#include <unordered_map>
#include <functional>
struct PlantCamera { float x,y,z,yaw,pitch; };
struct PlantTile { int kind=-1, stage=0; };
struct PlantHarvest { bool hit=false; int kind=0, stage=0; };
class PlantSystem {
public:
    explicit PlantSystem(int seed=20240501):seed_(seed){}
    void draw(SDL_Renderer*r,int W,int H,const PlantCamera&cam,float px,float py,
              float now,float radius=680.0f) const;
    PlantTile at(int tx,int ty,float now) const;
    bool harvest(const PlantCamera&cam,float now,float reach,PlantHarvest&out);
    void set_blocked(std::function<bool(float,float)> f){ blocked_=std::move(f); }
private:
    int seed_;
    std::function<bool(float,float)> blocked_;
    mutable std::unordered_map<uint64_t,float> gone_;
};
