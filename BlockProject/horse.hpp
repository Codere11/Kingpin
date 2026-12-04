#pragma once
#include <vector>
#include <iosfwd>
#include "scene.hpp"
struct HorseCamera { float x,y,z,yaw,pitch; };
class HorseSystem {
public:
    HorseSystem();
    void update(float dt);
    void collect(int W,int H,const HorseCamera&cam,float px,float py,std::vector<SceneTri>&out) const;
    void save(std::ostream&o) const;
    void load(std::istream&i);
private:
    struct Horse { float x,y,yaw=0; float phase=0; float wait=0; int waypoint=0; bool moving=false; };
    Horse horse_;
};
