#pragma once
#include <SDL2/SDL.h>
#include <vector>
#include <iosfwd>
#include "scene.hpp"
struct WorkbenchCamera { float x,y,z,yaw,pitch; };
struct IconMask { int w=64,h=64; std::vector<uint8_t> alpha; };
struct Workbench { int bx,by,bz,rot,kind,owner=-1; };
struct WorkbenchStrike { bool hit=false, broken=false; int item=0; };
class WorkbenchSystem {
public:
    bool place(int bx,int by,int bz,int rot,int kind=0);
    bool near(float x,float y,float distance=100.0f) const;
    int claim(int kind,int owner,float x,float y);
    bool bench_pos(int index,float&x,float&y) const;
    int owner_of(int index) const;
    void release_owner(int owner);
    void npc_removed(int index);
    int jobs_post_near(float x,float y,float distance=140.0f) const;
    std::vector<Workbench> pigeon_coops() const;
    bool has_kind_near(float x,float y,int kind,float distance) const;
    bool occupied(int bx,int by,int bz) const;
    bool overlaps_player(int bx,int by,int bz,int rot,float x,float y,float z,float r,float h,int kind=0) const;
    void collide_player(float &x,float &y,float &z,float &vz,float r,float h) const;
    void collect(int W,int H,const WorkbenchCamera&cam,float px,float py,
                 SDL_Texture *tobaccoLeaf,const IconMask&tobaccoMask,float now,std::vector<SceneTri>&out) const;
    WorkbenchStrike axe_hit(const WorkbenchCamera&cam,float reach);
    void save(std::ostream&o) const;
    void load(std::istream&i);
private:
    std::vector<Workbench> list_;
    static void footprint(const Workbench&w,int cells[2][2]);
};
