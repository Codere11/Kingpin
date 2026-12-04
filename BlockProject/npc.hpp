#pragma once
#include <SDL2/SDL.h>
#include <vector>
#include <string>
#include <iosfwd>
#include "scene.hpp"
class SettlementSystem;
class WorkbenchSystem;
class ChestSystem;
class DeliverySystem;
class ShipSystem;
class HorseSystem;
struct NpcCamera { float x,y,z,yaw,pitch; };
class NpcSystem {
public:
    explicit NpcSystem(SettlementSystem& settlements,int seed=20240501);
    void update(float dt,float px,float py,float yaw,float pitch);
    void set_clock(float t){clock_=t;}
    void draw_zzz(SDL_Renderer*r,int W,int H,const NpcCamera&cam,float time) const;
    float combat(float px,float py,float pz,float dt,SettlementSystem& settlements);
    int poll_capture(float px,float py,SettlementSystem& settlements);
    void mark_settlement_conquered(int si,const std::string&name);
    bool axe_hit(const NpcCamera& cam,float reach);
    bool damage_at(float x,float y,float z,float damage);
    void collide_player(float &x,float &y,float r) const;
    void sync_jobs(int si,const int jobs[8]);
    int conquered_workers(int si) const;
    bool assign_field(int si,int fi);
    bool assign_group(int si,int group);
    bool assign_orchard_group(int si,int group);
    void set_workbenches(WorkbenchSystem* wb){workbenches_=wb;}
    void set_chests(ChestSystem* ch){chests_=ch;}
    void set_delivery(DeliverySystem* dl){delivery_=dl;}
    void set_ship(ShipSystem* sh){ship_=sh;}
    void set_horses(HorseSystem* hs){horses_=hs;}
    bool chat_active() const {return chat_timer>0.0f;}
    std::string chat_text() const {return chat_text_;}
    void draw_topdown(SDL_Renderer*r,int W,int H,SDL_Texture*sheet,float cx,float cy,float scale) const;
    void collect(int W,int H,const NpcCamera& cam,float px,float py,
                 SDL_Texture *sheet,SDL_Texture *silhouette,std::vector<SceneTri>&out) const;
    void save(std::ostream&o) const;
    void load(std::istream&i);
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
        float farming_skill=0.0f,shooting_skill=0.0f,movement_skill=0.0f,research_skill=1.0f,smithing_skill=0.0f;
        std::string name;
        int inv[16]{};int inv_count[16]{};int inv_grade[16];
        float work_timer=0.0f;
        float produce_acc=0.0f;
        int bench_idx=-1;
        int orchard_group=-1;
        int known_style=-1;
        int food_si=-1;
        std::vector<int> fields;
        int next_field=0;
        int task_fi=-1;
        int task_action=0;
        bool conquered=false;
        std::string settlement_name;
        int settlement_id=-1;
        float phase=0.0f;
        int variant=0;
        int home_settlement=0;
        int role=0;
        int job=0;
        float chat_cd=0.0f;
        bool sleeping=false;
        float bed_x=0,bed_y=0;
        int warrior_idx=0;
        float attack_cd=0.0f;
        std::vector<int> delivery_orders;
        std::vector<int> delivery_counts;
        int delivery_horse=-1;
        int delivery_phase=0;
        int delivery_cash=0;
        float home_x=0,home_y=0,home_r=100;
    };
    int pick_conquered(const NpcCamera& cam,float reach) const;
    int count() const { return (int)list_.size(); }
    int inv_item(int idx,int slot,int&count,int*grade=nullptr) const;
    bool inv_take(int idx,int slot,int&id,int&count,int*grade=nullptr);
    bool inv_add(int idx,int id,int count,int grade=-1);
    std::string npc_name(int idx) const;
    int npc_role(int idx) const;
    float npc_hunger(int idx) const;
    float npc_skill(int idx,int skill) const;
    int npc_settlement_id(int idx) const;
    std::string npc_settlement_name(int idx) const;
private:
    std::vector<Npc> list_;
    unsigned int rng_=20240501u;
    int war_alarms_=0, captures_=0;
    uint32_t seed_=20240501u;
    SettlementSystem* settlements_=nullptr;
    WorkbenchSystem* workbenches_=nullptr;
    ChestSystem* chests_=nullptr;
    DeliverySystem* delivery_=nullptr;
    ShipSystem* ship_=nullptr;
    HorseSystem* horses_=nullptr;
    std::string chat_text_;
    float clock_=0.0f;
    float chat_timer=0.0f;
    float frand();
    void retarget(Npc&n,float cx,float cy,float radius);
    void work_artisan(Npc&n,int idx,float dt);
    void work_brewer(Npc&n,int idx,float dt);
    void work_logger(Npc&n,int idx,float dt);
    void work_delivery(Npc&n,int idx,float dt);
    bool craft_bench_errand(Npc&n,int job,int idx,float dt);
};
