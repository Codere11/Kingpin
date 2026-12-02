#pragma once
#include <SDL2/SDL.h>
#include <vector>
#include "scene.hpp"
class SettlementSystem;
struct NpcCamera { float x,y,z,yaw,pitch; };
class NpcSystem {
public:
    explicit NpcSystem(const SettlementSystem& settlements,int seed=20240501);
    void update(float dt);
    bool axe_hit(const NpcCamera& cam,float reach);
    void collide_player(float &x,float &y,float r) const;
    void collect(int W,int H,const NpcCamera& cam,float px,float py,
                 SDL_Texture *sheet,SDL_Texture *silhouette,std::vector<SceneTri>&out) const;
private:
    struct Npc {
        float x=0,y=0,z=0;
        float tx=0,ty=0;
        float fx=0,fy=1;
        float dfx=0,dfy=1;
        float speed=32.0f;
        float wait=0.0f;
        float hurt=0.0f;
        float health=100.0f;
        float phase=0.0f;
        int variant=0;
        int home_settlement=0;
        float home_x=0,home_y=0,home_r=100;
    };
    std::vector<Npc> list_;
    unsigned int rng_=20240501u;
    float frand();
    void retarget(Npc&n,float cx,float cy,float radius);
};
