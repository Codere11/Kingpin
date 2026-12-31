#pragma once
#include <SDL2/SDL.h>
#include <cstdint>
#include <iosfwd>
#include <map>
#include <set>
#include <vector>
#include <functional>
#include "scene.hpp"

struct StoneCamera { float x,y,z,yaw,pitch; };
class GlScene;
struct StoneHit { bool hit=false; int item=0; int bx=0,by=0,bz=0; };

// Procedural, surface-level stone clumps for the Ring 4 masonry biome.
// Clumps are generated deterministically around the player and mined blocks
// are remembered so walking away and coming back does not respawn them.
class StoneSystem {
public:
    explicit StoneSystem(uint32_t seed=741852963u,int first_item=119,int last_item=138,
                         int biome=15,uint32_t salt=0x5704E)
        :seed_(seed),first_item_(first_item),last_item_(last_item),biome_(biome),salt_(salt){}
    void ensure_around(float px,float py,float radius=3200.0f);
    void set_blocked(std::function<bool(float,float)> f){blocked_=std::move(f);}
    void collect(int W,int H,const StoneCamera&cam,float px,float py,
                 const std::map<int,SDL_Texture*>&textures,std::vector<SceneTri>&out) const;
    void collect_gl(GlScene&gl,const StoneCamera&cam,float px,float py,
                    const std::map<int,SDL_Texture*>&textures) const;
    StoneHit pickaxe_hit(const StoneCamera&cam,float reach);
    bool collide(float &px,float &py,float radius) const;
    void save(std::ostream&o) const;
    void load(std::istream&i);
    int clump_count() const {return (int)clumps_.size();}
private:
    struct Block { int bx,by,bz; uint8_t stone=0; };
    struct Clump { float x=0,y=0; uint8_t kind=0; std::vector<Block> blocks; };
    uint32_t seed_;
    int first_item_=119,last_item_=138,biome_=15;
    uint32_t salt_=0x5704E;
    uint64_t rev_=1;
    std::map<uint64_t,Clump> clumps_;
    std::set<uint64_t> mined_;
    std::function<bool(float,float)> blocked_;
    static uint64_t clump_key(int gx,int gy){return ((uint64_t)(uint32_t)gx<<32)|(uint32_t)gy;}
    static uint64_t block_key(int bx,int by,int bz);
    int item_for_kind(int kind) const {return first_item_+kind;}
};
