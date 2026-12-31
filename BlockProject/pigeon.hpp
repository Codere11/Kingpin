#pragma once
#include <vector>
#include <cstdint>
#include "scene.hpp"
class TreeSystem;
class WorkbenchSystem;
struct PigeonCamera { float x,y,z,yaw,pitch; };
class PigeonSystem {
public:
    PigeonSystem(TreeSystem& trees,uint32_t seed):trees_(trees),seed_(seed),rng_(seed*1664525u+1013904223u){}
    void set_workbenches(WorkbenchSystem* wb){workbenches_=wb;}
    void update(float px,float py,float pz,float yaw,bool player_moving,bool bread,int bread_count,float dt,float now);
    void collect(int W,int H,const PigeonCamera&cam,float px,float py,std::vector<SceneTri>&out) const;
    void draw_hearts(SDL_Renderer*r,int W,int H,const PigeonCamera&cam,float now) const;
    int take_fed_count(){int n=fed_count_;fed_count_=0;return n;}
    int count() const {return (int)pigeons_.size();}
    int tamedCount() const;
    int availableCount() const;          // tamed and not away on a message
    struct FlightView { float x,y,tx,ty; bool returning; };
    int flight_views(FlightView*out,int maxn) const;
    void debug_jump_flight(float u);     // BP_DIPLO_FLIGHT shots
    // Player start: a coop with one tamed pigeon already living in it.
    void give_starter_pigeon(float x,float y,float coop_x,float coop_y);
    // Diplomatic messenger: a tamed pigeon flies to (tx,ty); on arrival
    // take_messenger_arrival() returns the payload (faction<<1 | action).
    bool sendMessenger(float from_x,float from_y,float tx,float ty,int payload);
    int take_messenger_arrival(){int v=messenger_arrived_;messenger_arrived_=0;return v;}
private:
    struct Pigeon {
        float x=0,y=0,z=0;
        float from_x=0,from_y=0,from_z=0,to_x=0,to_y=0,to_z=0;
        float wait=0.0f,fly=0.0f,fly_dur=1.0f;
        float yaw=0.0f,phase=0.0f,scale=0.32f,wing_open=0.0f;
        float orbit=0.0f,feed_timer=0.0f,heart_timer=0.0f;
        float coop_x=0.0f,coop_y=0.0f,age=0.0f;
        int bait_slot=0;
        bool flying=false,tamed=false,baiting=false;
        bool has_coop=false,in_coop=false,entering=false,fed=false,baby=false;
        bool messenger=false,returning=false;int payload=0;
    };
    int messenger_arrived_=0;
    TreeSystem& trees_;
    WorkbenchSystem* workbenches_=nullptr;
    uint32_t seed_,rng_;
    float center_x=0.0f,center_y=0.0f;
    bool have_center=false;
    std::vector<Pigeon> pigeons_;
    int fed_count_=0;
    float coop_feed_timer_=0.0f;
    float frand();
    void spawn_flock(float px,float py);
};
