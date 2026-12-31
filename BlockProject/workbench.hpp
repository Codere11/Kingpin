#pragma once
#include <SDL2/SDL.h>
#include <vector>
#include <iosfwd>
#include <unordered_set>
#include <cstdint>
#include "scene.hpp"
struct WorkbenchCamera { float x,y,z,yaw,pitch; };
class GlScene;
struct IconMask { int w=64,h=64; std::vector<uint8_t> alpha; };
struct Workbench { int bx,by,bz,rot,kind,owner=-1; };
struct WorkbenchStrike { bool hit=false, broken=false; int item=0; };
class WorkbenchSystem {
public:
    bool place(int bx,int by,int bz,int rot,int kind=0);
    bool remove_wall(int bx,int by,int bz=0);
    bool remove_kind_at(int kind,int bx,int by,int bz=0);
    bool near(float x,float y,float distance=100.0f) const;
    int claim(int kind,int owner,float x,float y);
    bool bench_pos(int index,float&x,float&y) const;
    int owner_of(int index) const;
    void release_owner(int owner);
    void npc_removed(int index);
    int jobs_post_near(float x,float y,float distance=140.0f) const;
    std::vector<Workbench> pigeon_coops() const;
    const std::vector<Workbench>& all() const {return list_;}
    bool has_kind_near(float x,float y,int kind,float distance) const;
    bool wall_blocks(int bx,int by,float feet_z) const;
    bool nearest_kind(float x,float y,int kind,float maxdist,float&ox,float&oy) const;
    bool occupied(int bx,int by,int bz) const;
    bool overlaps_player(int bx,int by,int bz,int rot,float x,float y,float z,float r,float h,int kind=0) const;
    void collide_player(float &x,float &y,float &z,float &vz,float r,float h) const;
    void collect(int W,int H,const WorkbenchCamera&cam,float px,float py,
                 SDL_Texture *tobaccoLeaf,const IconMask&tobaccoMask,float now,std::vector<SceneTri>&out) const;
    void collect_gl(GlScene&gl,const WorkbenchCamera&cam,float px,float py,
                    SDL_Texture*tobaccoLeaf,const IconMask&tobaccoMask,float now) const;
    WorkbenchStrike axe_hit(const WorkbenchCamera&cam,float reach);
    void save(std::ostream&o) const;
    void load(std::istream&i);
private:
    std::vector<Workbench> list_;
    std::unordered_set<uint64_t> wall_cells_;
    static void footprint(const Workbench&w,int cells[2][2]);
};
