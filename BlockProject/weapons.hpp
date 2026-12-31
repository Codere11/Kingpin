#pragma once
#include <SDL2/SDL.h>
#include <vector>
#include "scene.hpp"
class NpcSystem;
struct WeaponCamera { float x,y,z,yaw,pitch; };
struct WeaponState {
    int mags[4]={1,2,3,1};       // musket, double_shot, rifle, sniper rifle
    float reload=0.0f, reload_total=0.0f;
    int reload_slot=-1;
    float gun_cd=0.0f;
    float bow_charge=0.0f;
    bool bow_holding=false;
    bool aim=false;
    float aim_t=0.0f;
    bool reloading() const { return reload>0.0f; }
};
inline bool is_ranged_weapon(int id){return id==47||id==48||id==49||id==50||id==161;}
inline int weapon_slot(int id){return id==47?0:id==48?1:id==49?2:(id==161?3:-1);}
class RangedSystem {
public:
    void fire(int item,const WeaponCamera& cam,WeaponState& ws,float axe_skill,int &ammo,int &arrows,float cooldown_mult=1.0f);
    void update(float dt,WeaponState& ws,const WeaponCamera& cam,NpcSystem& npcs,int &ammo);
    void draw(SDL_Renderer* r,int W,int H,const WeaponCamera& cam) const;
    void collect(int W,int H,const WeaponCamera& cam,std::vector<SceneTri>&out) const;
private:
    struct Shot {float x,y,z,px,py,pz,dx,dy,dz,speed,maxd,travel;float damage;float skill=0.0f;bool arrow;};
    std::vector<Shot> shots_;
    void spawn_shot(const WeaponCamera& cam,WeaponState& ws,int item,float damage,bool arrow,float spread);
};
