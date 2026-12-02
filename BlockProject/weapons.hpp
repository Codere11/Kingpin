#pragma once
#include <SDL2/SDL.h>
#include <vector>
#include "scene.hpp"
class NpcSystem;
struct WeaponCamera { float x,y,z,yaw,pitch; };
struct WeaponState {
    int mags[3]={1,2,3};       // musket, double_shot, rifle
    int ammo=50, arrows=50;
    float reload=0.0f, reload_total=0.0f;
    int reload_slot=-1;
    float gun_cd=0.0f;
    float bow_charge=0.0f;
    bool bow_holding=false;
    bool aim=false;
    bool reloading() const { return reload>0.0f; }
};
inline bool is_ranged_weapon(int id){return id==47||id==48||id==49||id==50;}
inline int weapon_slot(int id){return id==47?0:id==48?1:id==49?2:-1;}
class RangedSystem {
public:
    void fire(int item,const WeaponCamera& cam,WeaponState& ws,float axe_skill,float shooting_skill);
    void update(float dt,WeaponState& ws,const WeaponCamera& cam,NpcSystem& npcs);
    void draw(SDL_Renderer* r,int W,int H,const WeaponCamera& cam) const;
private:
    struct Shot {float x,y,z,px,py,pz,dx,dy,dz,speed,maxd,travel;float damage;bool arrow;};
    std::vector<Shot> shots_;
    void spawn_shot(const WeaponCamera& cam,WeaponState& ws,int item,float damage,bool arrow,float spread);
};
