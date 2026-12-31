#pragma once
#include <SDL2/SDL.h>
#include <cstdint>
#include <unordered_map>
#include <map>
#include <vector>
#include <iosfwd>
#include "scene.hpp"
struct BlockCamera { float x,y,z,yaw,pitch; };
struct BlockHit {
    bool hit=false;
    bool block=false;       // true: existing block; false: ground plane
    int bx=0,by=0,bz=0;
    int nx=0,ny=0,nz=0;     // face normal of the hit block
    int type=0;
    float dist=0.0f;
};
struct BlockStrike {
    bool hit=false, broken=false;
    int type=0;
    int bx=0,by=0,bz=0;
};
struct BlockEntry { int bx=0,by=0,bz=0,type=0; };
class GlScene;
class BlockWorld {
public:
    bool raycast(const BlockCamera &cam,float reach,BlockHit &out) const;
    BlockStrike axe_hit(const BlockCamera &cam,float now);
    BlockStrike pickaxe_hit(const BlockCamera &cam,float now);
    bool place(int bx,int by,int bz,int type);
    bool remove_block(int bx,int by,int bz,int*out_type=nullptr);
    bool occupied(int bx,int by,int bz) const;
    uint32_t column_mask(int bx,int by) const;
    bool has_blocks_near(int bx,int by) const;
    std::vector<BlockEntry> entries() const;
    void clear_all();
    void draw(SDL_Renderer *r,int W,int H,const BlockCamera &cam,
              const std::map<int,SDL_Texture*> &textures,
              float px,float py,float now) const;
    void collect(int W,int H,const BlockCamera &cam,
                 const std::map<int,SDL_Texture*> &textures,
                 float px,float py,float now,std::vector<SceneTri>&out) const;
    void collect_gl(GlScene&gl,const BlockCamera&cam,
                    const std::map<int,SDL_Texture*>&textures,
                    float px,float py,float now) const;
    void collide_player(float &x,float &y,float &z,float &vz,
                        float radius,float height) const;
    bool grounded(float x,float y,float z,float radius) const;
    bool overlaps_player(int bx,int by,int bz,float x,float y,float z,
                         float radius,float height) const;
    void save(std::ostream&o) const;
    void load(std::istream&i);
private:
    struct Cell { uint8_t type=0; };
    struct StrikeState { int strikes=0; float hit_until=0.0f; };
    std::unordered_map<uint64_t,Cell> cells_;
    uint64_t rev_=1;
    std::unordered_map<uint64_t,uint32_t> colmask_;
    std::unordered_map<uint64_t,int> chunk_count_;
    std::unordered_map<uint64_t,StrikeState> strikes_;
    void remove_cell(int x,int y,int z,uint64_t k);
    static uint64_t colkey(int x,int y){
        return ((uint64_t)(uint32_t)x<<32)|(uint64_t)(uint32_t)y;
    }
    static uint64_t key(int x,int y,int z){
        // 21 bits per signed coordinate.  Shifting a full uint32_t y into
        // bit 21 overlapped x's field for negative values, so the cell was
        // stored under one key but decoded at a different position (physical
        // but invisible blocks).
        const uint64_t m=0x1FFFFFULL;
        return (((uint64_t)((uint32_t)x)&m)<<42)|
               (((uint64_t)((uint32_t)y)&m)<<21)|
               ((uint64_t)((uint32_t)z)&m);
    }
    static bool blockType(int id){return id==2||id==3||id==4||id==86||id==91||(id>=99&&id<=118)||(id>=119&&id<=138)||(id>=140&&id<=159);}
};
