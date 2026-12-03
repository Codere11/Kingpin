#pragma once
#include <vector>
#include "scene.hpp"
struct ShipCamera { float x,y,z,yaw,pitch; };
class ShipSystem {
public:
    void collect(int W,int H,const ShipCamera&cam,float px,float py,std::vector<SceneTri>&out) const;
    void collide_player(float &x,float &y,float r) const;
};
