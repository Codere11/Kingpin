#pragma once
#include <SDL2/SDL.h>
struct PlantCamera { float x,y,z,yaw,pitch; };
class PlantSystem {
public:
    explicit PlantSystem(int seed=20240501):seed_(seed){}
    void draw(SDL_Renderer*r,int W,int H,const PlantCamera&cam,float px,float py,
              float now,float radius=680.0f) const;
private:
    int seed_;
};
