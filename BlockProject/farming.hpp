#pragma once
#include <SDL2/SDL.h>
#include <vector>
#include <iosfwd>
#include <unordered_map>
#include "scene.hpp"
struct FarmCamera { float x,y,z,yaw,pitch; };
class GlScene;
class FarmingSystem {
public:
    bool till(int tx,int ty);
    bool plant(int tx,int ty,int kind);
    bool harvest(int tx,int ty,int &kind);
    bool has(int tx,int ty) const;
    int kind_at(int tx,int ty) const;
    void update(float dt);
    void save(std::ostream&o) const;
    void load(std::istream&i);
    void collect(int W,int H,const FarmCamera&cam,float px,float py,SDL_Texture*soilTex,std::vector<SceneTri>&out) const;
    void collect_gl(GlScene&gl,const FarmCamera&cam,float px,float py) const;
private:
    struct Plot { int tx,ty,kind=-1; float age=0; };
    std::vector<Plot> plots_;
    std::unordered_map<int64_t,int> index_;
    int64_t key(int x,int y) const { return ((int64_t)(uint32_t)x<<32)|(uint32_t)y; }
    int find(int x,int y) const;
};
