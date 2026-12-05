#pragma once
#include <SDL2/SDL.h>
#include <cstdint>
#include <unordered_map>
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
class BlockWorld {
public:
    bool raycast(const BlockCamera &cam,float reach,BlockHit &out) const;
    BlockStrike axe_hit(const BlockCamera &cam,float now);
    bool place(int bx,int by,int bz,int type);
    bool occupied(int bx,int by,int bz) const;
    void draw(SDL_Renderer *r,int W,int H,const BlockCamera &cam,
              SDL_Texture *wood,SDL_Texture *ironwood,SDL_Texture *tropical,SDL_Texture *blackwood,SDL_Texture *redwood,
              SDL_Texture *blossomwood,SDL_Texture *lilacwood,SDL_Texture *goldenwood,SDL_Texture *tealwood,
              float px,float py,float now) const;
    void collect(int W,int H,const BlockCamera &cam,
                 SDL_Texture *wood,SDL_Texture *ironwood,SDL_Texture *tropical,SDL_Texture *blackwood,SDL_Texture *redwood,
                 SDL_Texture *blossomwood,SDL_Texture *lilacwood,SDL_Texture *goldenwood,SDL_Texture *tealwood,
                 float px,float py,float now,std::vector<SceneTri>&out) const;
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
    std::unordered_map<uint64_t,StrikeState> strikes_;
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
    static bool blockType(int id){return id==2||id==3||id==4||id==86||id==91||id==99||id==100||id==101||id==102;}
};
