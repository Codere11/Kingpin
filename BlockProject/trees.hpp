#pragma once
#include <SDL2/SDL.h>
#include <cstdint>
#include <unordered_map>
#include <vector>

struct TreeCamera { float x,y,z,yaw,pitch; };
struct TreeSpec { float x,y,r; uint8_t species, variant; bool snowy; };
struct TreeHitResult {
    bool hit=false, felled=false;
    int drop_id=0, drop_amount=0;
    int extra_id=0, extra_amount=0;
};
// item ids used only by the native placeholder inventory
enum { ITEM_AXE=1, ITEM_WOOD=2, ITEM_IRONWOOD=3,
       ITEM_TROPICAL_WOOD=4, ITEM_BANANAS=5, ITEM_COCOA=6 };

class TreeSystem {
public:
    explicit TreeSystem(int seed=20240501);
    void draw(SDL_Renderer *r, int W, int H, const TreeCamera &cam,
              float px, float py, float now, float radius=760.0f);
    TreeHitResult hit(const TreeCamera &cam, float px, float py, float now);
    void cycleNearest(float px, float py);
    bool collide(float &px, float &py, float radius) const;
    bool remove_stump_at(float wx, float wy);
private:
    struct State { int strikes=0; float hit_until=0.0f; bool felled=false; bool stump_removed=false; int species_override=-1; uint8_t variant_override=0; };
    int seed_;
    std::unordered_map<uint64_t,State> state_;
    bool makeTree(int gx,int gy,TreeSpec&out) const;
    uint64_t key(int gx,int gy) const { return ((uint64_t)(uint32_t)gx<<32)|(uint32_t)gy; }
    void addTree(std::vector<float> &verts, std::vector<uint8_t> &cols,
                 float x,float y,uint8_t species,uint8_t variant,
                 float r,bool snowy,bool felled,float shake) const;
    void addQuad(std::vector<float> &verts, std::vector<uint8_t> &cols,
                 float ax,float ay,float az,float bx,float by,float bz,
                 float cx,float cy,float cz,float dx,float dy,float dz,
                 uint8_t r,uint8_t g,uint8_t b) const;
    void addBox(std::vector<float> &verts, std::vector<uint8_t> &cols,
                float x,float y,float z,float w,float h,float d,
                uint8_t cr,uint8_t cg,uint8_t cb) const;
};
