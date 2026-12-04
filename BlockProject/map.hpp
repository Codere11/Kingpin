#pragma once
#include <SDL2/SDL.h>
#include "settlements.hpp"
class MapSystem {
public:
    explicit MapSystem(uint32_t seed=20240501u):seed_(seed){}
    void toggle(float px,float py);
    bool is_open() const { return open_; }
    void close(){open_=false;}
    void update(float px,float py,float dt);
    void zoom(float factor);
    void mouse_move(int x,int y){mouse_x_=x;mouse_y_=y;}
    void click(int x,int y,int W,int H);
    bool logistics() const {return logistics_;}
    void draw(SDL_Renderer*r,int W,int H,float px,float py,float yaw,const SettlementSystem&settlements,float ship_x,float ship_y);
    void draw_minimap(SDL_Renderer*r,int W,int H,float px,float py,float yaw,const SettlementSystem&settlements);
private:
    uint32_t seed_=20240501u;
    bool open_=false;
    bool logistics_=false;
    int mouse_x_=0,mouse_y_=0;
    float cx_=0,cy_=0,half_=120000.0f;
    SDL_Texture*tex_=nullptr;
    SDL_Texture*mini_tex_=nullptr;
    float cache_cx_=1e30f,cache_cy_=1e30f,cache_half_=-1;
    float mini_px_=1e30f,mini_py_=1e30f;
};
