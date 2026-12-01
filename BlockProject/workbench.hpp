#pragma once
#include <SDL2/SDL.h>
#include <vector>
#include "scene.hpp"
struct WorkbenchCamera { float x,y,z,yaw,pitch; };
struct Workbench { int bx,by,bz,rot; };
struct WorkbenchStrike { bool hit=false, broken=false; };
class WorkbenchSystem {
public:
    bool place(int bx,int by,int bz,int rot);
    bool occupied(int bx,int by,int bz) const;
    bool overlaps_player(int bx,int by,int bz,int rot,float x,float y,float z,float r,float h) const;
    void collide_player(float &x,float &y,float &z,float &vz,float r,float h) const;
    void collect(int W,int H,const WorkbenchCamera&cam,float px,float py,
                 std::vector<SceneTri>&out) const;
    WorkbenchStrike axe_hit(const WorkbenchCamera&cam,float reach);
private:
    std::vector<Workbench> list_;
    static void footprint(const Workbench&w,int cells[2][2]);
};
