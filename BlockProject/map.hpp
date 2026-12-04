#pragma once
#include <SDL2/SDL.h>
#include "settlements.hpp"
class DeliverySystem;
class MapSystem {
public:
    explicit MapSystem(uint32_t seed=20240501u):seed_(seed){}
    void toggle(float px,float py);
    bool is_open() const { return open_; }
    void close(){open_=false;dragging_=false;drag_from_=-1;}
    void update(float px,float py,float dt);
    void zoom(float factor);
    void mouse_move(int x,int y){mouse_x_=x;mouse_y_=y;}
    void click(int x,int y,int W,int H);
    void set_delivery(DeliverySystem* d){delivery_=d;}
    void mouse_down(int x,int y,int W,int H,const SettlementSystem&settlements,float ship_x,float ship_y);
    void mouse_up(int x,int y,int W,int H,const SettlementSystem&settlements,float ship_x,float ship_y);
    bool logistics() const {return logistics_;}
    void draw(SDL_Renderer*r,int W,int H,float px,float py,float yaw,const SettlementSystem&settlements,float ship_x,float ship_y);
    void draw_minimap(SDL_Renderer*r,int W,int H,float px,float py,float yaw,const SettlementSystem&settlements);
private:
    uint32_t seed_=20240501u;
    bool open_=false;
    bool logistics_=false;
    int mouse_x_=0,mouse_y_=0;
    DeliverySystem* delivery_=nullptr;
    int drag_from_=-1;
    bool dragging_=false;
    int selected_order_=-1;
    int hit_settlement(int x,int y,int W,int H,const SettlementSystem&settlements) const;
    bool hit_ship(int x,int y,int W,int H,float ship_x,float ship_y) const;
    float cx_=0,cy_=0,half_=120000.0f;
    SDL_Texture*tex_=nullptr;
    SDL_Texture*mini_tex_=nullptr;
    float cache_cx_=1e30f,cache_cy_=1e30f,cache_half_=-1;
    float mini_px_=1e30f,mini_py_=1e30f;
};
