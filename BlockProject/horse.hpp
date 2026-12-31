#pragma once
#include <vector>
#include <iosfwd>
#include "scene.hpp"
class SettlementSystem;
class WorkbenchSystem;
struct HorseCamera { float x,y,z,yaw,pitch; };
class HorseSystem {
public:
    explicit HorseSystem(uint32_t seed=741852963u);
    void update(float dt);
    void update_look(const HorseCamera& cam,float dt);
    void collect(int W,int H,const HorseCamera&cam,float px,float py,std::vector<SceneTri>&out) const;
    int nearest(float x,float y,float distance=140.0f) const;
    int pick(float px,float py,float pz,float yaw,float pitch,float reach) const;
    int breed_click(int index,float px,float py,int wheat_in_hand);
    void draw_hearts(SDL_Renderer*r,int W,int H,const HorseCamera&cam,float time) const;
    void mount(int index);
    void dismount();
    bool is_mounted() const{return mounted_>=0;}
    bool mounted_position(float&x,float&y) const;
    bool hitch_nearest(float post_x,float post_y,float distance=900.0f);
    int reserve_hitched_for_delivery(float x,float y,float radius,int npc);
    int reserve_free_horse(float x,float y,float radius,int npc);
    void move_reserved_horse(int index,float x,float y,float yaw);
    void release_npc_horse(int index);
    void move_delivery_horse(int index,float x,float y,float yaw);
    void release_delivery_horse(int index);
    void ride_move(float forward,float strafe,float yaw,float dt,bool sprint);
    void set_settlements(const SettlementSystem* s){settlements_=s;}
    void set_workbenches(const WorkbenchSystem* w){workbenches_=w;}
    int count_horses_near(float x,float y,float r) const;
    int count_free_horses_near(float x,float y,float r) const;
    bool start_npc_breeding(float x,float y,float r);
    void save(std::ostream&o) const;
    void load(std::istream&i);
private:
    struct Horse {
        float x,y,yaw=0,phase=0,wait=0;
        float home_x=0,home_y=0;
        int waypoint=0;
        bool moving=false;
        bool hitched=false;
        float hitch_x=0,hitch_y=0;
        float stand_x=0,stand_y=0;
        bool has_stand=false;
        bool baby=false;
        float age=0.0f;
        int reserved_by=-1;
        bool breeding=false;
        float head_yaw=0.0f,head_pitch=0.0f;
    };
    std::vector<Horse> horses_;
    uint32_t seed_=741852963u;
    int mounted_=-1;
    int breed_first_=-1;
    int breed_a_=-1,breed_b_=-1;
    float breed_select_timer_=0.0f;
    float breed_timer_=0.0f;
    struct NpcBreed { int a=-1,b=-1; float timer=0.0f; };
    std::vector<NpcBreed> npc_breeds_;
    const SettlementSystem* settlements_=nullptr;
    const WorkbenchSystem* workbenches_=nullptr;
    void spawn_foal(float mx,float my);
    void add_horse(float x,float y,float home_x,float home_y,float phase_offset,float wait_offset);
};
