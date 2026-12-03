#pragma once
#include <SDL2/SDL.h>
#include <vector>
#include <string>
#include <iosfwd>
#include "scene.hpp"
class SettlementSystem;
struct NpcCamera { float x,y,z,yaw,pitch; };
class NpcSystem {
public:
    explicit NpcSystem(SettlementSystem& settlements,int seed=20240501);
    void update(float dt);
    float combat(float px,float py,float pz,float dt,SettlementSystem& settlements);
    int poll_capture(float px,float py,SettlementSystem& settlements);
    void mark_settlement_conquered(int si,const std::string&name);
    bool axe_hit(const NpcCamera& cam,float reach);
    bool damage_at(float x,float y,float z,float damage);
    void collide_player(float &x,float &y,float r) const;
    void collect(int W,int H,const NpcCamera& cam,float px,float py,
                 SDL_Texture *sheet,SDL_Texture *silhouette,std::vector<SceneTri>&out) const;
    void save(std::ostream&o) const;
    void load(std::istream&i);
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
        float hunger=12.0f;
        float axe_skill=0.0f;
        int food_si=-1;
        std::vector<int> fields;
        int next_field=0;
        int task_fi=-1;
        float work_timer=0.0f;
        bool conquered=false;
        std::string settlement_name;
        int settlement_id=-1;
        float phase=0.0f;
        int variant=0;
        int home_settlement=0;
        int role=0;             // 0 villager, 1 melee warrior, 2 archer
        int warrior_idx=0;
        float attack_cd=0.0f;
        float home_x=0,home_y=0,home_r=100;
    };
    std::vector<Npc> list_;
    unsigned int rng_=20240501u;
    int war_alarms_=0, captures_=0;
    SettlementSystem* settlements_=nullptr;
    float frand();
    void retarget(Npc&n,float cx,float cy,float radius);
};
