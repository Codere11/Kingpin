#pragma once
#include <SDL2/SDL.h>
#include "settlements.hpp"
class MapSystem {
public:
    void toggle(float px,float py);
    bool is_open() const { return open_; }
    void close(){open_=false;}
    void update(float px,float py,float dt);
    void zoom(float factor);
    void draw(SDL_Renderer*r,int W,int H,float px,float py,const SettlementSystem&settlements);
private:
    bool open_=false;
    float cx_=0,cy_=0,half_=120000.0f;
    SDL_Texture*tex_=nullptr;
    float cache_cx_=1e30f,cache_cy_=1e30f,cache_half_=-1;
};
