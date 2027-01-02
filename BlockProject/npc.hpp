#pragma once
#include <SDL2/SDL.h>
#include <algorithm>
#include <vector>
#include <string>
#include <iosfwd>
#include "scene.hpp"
#include "factions.hpp"
#include "research.hpp"
#include "market.hpp"
class SettlementSystem;
class WorkbenchSystem;
class ChestSystem;
class ChestSystem;
class DeliverySystem;
class ShipSystem;
class HorseSystem;
struct NpcCamera { float x,y,z,yaw,pitch; };
class GlScene;
struct ScoutReport {
    float clock=0.0f;      // game time of creation
    int settlement=-1;     // settlement index scouted
    std::string city;      // its name at the time of the report
    int people=0, warriors=0;
    bool delivered=false;  // handed to the commander at home
};
class NpcSystem {
public:
    explicit NpcSystem(SettlementSystem& settlements,int seed=741852963);
    void clear_all(){list_.clear();heal_grenades_.clear();heal_bursts_.clear();detached_parts_.clear();npc_arrows_.clear();party_bottles_.clear();reset_player_parts();}
    struct ProfileStats {
        double upd_sum=0,upd_max=0,loop_sum=0,fb_sum=0,rest_sum=0,nav_sum=0,move_sum=0,unstick_sum=0,ai_sum=0;
        int updates=0,paths=0,fail=0,move_calls=0,unsticks=0;
    };
    void profile_take(ProfileStats& out);
    void update(float dt,float px,float py,float yaw,float pitch);
    void set_clock(float t){clock_=t;}
    void draw_zzz(SDL_Renderer*r,int W,int H,const NpcCamera&cam,float time) const;
    float combat(float px,float py,float pz,float dt,SettlementSystem& settlements,bool player_blocking=false,float player_yaw=0.0f,float player_skill=0.0f);
    int poll_capture(float px,float py,SettlementSystem& settlements);
    void mark_settlement_conquered(int si,const std::string&name);
    bool europeanize_camp(int ti);
    bool axe_hit(const NpcCamera& cam,float reach,float attacker_skill=0.0f);
    bool damage_at(float x,float y,float z,float damage,float attacker_skill=0.0f);
    void collide_player(float &x,float &y,float r) const;
    void set_market(MarketSystem* m){market_=m;}
    void set_player_armor(int* a){player_armor_=a;}
    void sync_jobs(int si,const int jobs[10]);
    void recount_jobs();
    int faction_coins(int fac) const;
    int faction_take_coins(int fac,int amount);
    void ai_research_update(float dt);
    int ai_research_done(int f) const;
    int ai_research_active(int f) const;
    float ai_research_pts(int f) const;
    int ai_research_researchers(int f) const;
    int ai_research_benches(int f) const;
    int ai_research_spent(int f) const;
    int conquered_workers(int si) const;
    int warriors_at(int si) const;   // living role>0 npcs living in settlement si
    // The player just hit an NPC of a European faction: returns that faction
    // once (0 = none).  Used for auto-breaking alliances / declaring war.
    int take_player_attack_faction(){int v=player_attack_faction_;player_attack_faction_=0;return v;}
    bool assign_field(int si,int fi);
    bool assign_group(int si,int group);
    bool assign_orchard_group(int si,int group);
    void set_workbenches(WorkbenchSystem* wb);
    void set_blocks(struct BlockWorld* b);
    void rebalance_farm_fields(int si);
    void auto_assign_jobs();
    void set_chests(ChestSystem* ch){chests_=ch;}
    void set_faction_ship(ShipSystem* s){faction_ship_=s;}
    void set_player_ship(ShipSystem* s){player_ship_=s;}
    void set_delivery(DeliverySystem* dl){delivery_=dl;}
    void set_ship(ShipSystem* sh){ship_=sh;}
    void set_horses(HorseSystem* hs){horses_=hs;}
    void set_diplomacy(const PlayerDiplomacy* d,int player_faction){diplomacy_=d;player_faction_=player_faction;}
    bool chat_active() const {return chat_timer>0.0f;}
    std::string chat_text() const {return chat_text_;}
    void draw_topdown(SDL_Renderer*r,int W,int H,SDL_Texture*sheet,float cx,float cy,float scale) const;
    // Per-faction European sprite sheets (index 1..4 = Mingland..Tortugal).
    void set_faction_sheets(SDL_Texture*a,SDL_Texture*b,SDL_Texture*c,SDL_Texture*d){faction_sheet_[1]=a;faction_sheet_[2]=b;faction_sheet_[3]=c;faction_sheet_[4]=d;}
    // Team Commander sprite sheets (same sheets with a moustache painted on).
    void set_moustache_sheets(SDL_Texture*a,SDL_Texture*b,SDL_Texture*c,SDL_Texture*d){moustache_sheet_[1]=a;moustache_sheet_[2]=b;moustache_sheet_[3]=c;moustache_sheet_[4]=d;}
    // Player recruitment: spawn an Infantryman / Team Commander / Sniper / Medic next
    // to the ship; they belong to the given player settlement and defend it.
    // kind: 0 = infantryman, 1 = team commander, 2 = sniper, 3 = medic.
    int spawn_player_unit(float x,float y,int home_si,int faction,int kind,const std::string&name);
    // Test musician NPC: stands still, pulls out the authored guitar and plays
    // the playlist managed by the app while emitting note/music effects.
    int spawn_test_musician(float x,float y,float look_x,float look_y,int home_si);
    int spawn_test_dancer(float x,float y,float look_x,float look_y,int home_si,int style);
    void set_deck_position(int idx,float lx,float ly,float local_yaw);
    void update_intro_party(float dt,float ship_x,float ship_y,float ship_angle);
    void land_intro_party(float x,float y,float fx,float fy);
    bool has_musician() const;
    void set_musician_playing(bool playing,int song=-1);
    void set_musician_song(int song);
    float musician_guitar_out() const;
    void apply_team_template(int home_si,const int off[15],const int def[10],const int off_armor[15],const int off_weapon[15],const int def_armor[10],const int def_weapon[10]);
    bool has_template_units(int home_si) const;
    int spawn_native_attackers(float px,float py,float dirx,float diry);
    // Combat medic support: the player counts as a friendly soldier of their own
    // faction (for wounded checks and healing).
    void set_player_status(float hp,float maxhp){player_hp_=hp;player_max_hp_=maxhp;}
    float take_player_heal(){float v=player_heal_pending_;player_heal_pending_=0.0f;return v;}
    // Medicine icon + alpha mask for the 3D healing grenade (extruded item).
    void set_medicine_visual(SDL_Texture* tex,const std::vector<uint8_t>& alpha,int mw,int mh){med_icon_=tex;med_alpha_=alpha;med_w_=mw;med_h_=mh;}
    struct HealGrenade { float sx=0,sy=0,sz=0,tx=0,ty=0,t=0,dur=0.9f; int faction=0; int kind=0; };  // kind 0 = medicine (heal), 1 = pomegranade (blast)
    struct DetachedPart {
        int kind=0; // 0=head, 1/2=arms, 3/4=legs, 5=torso
        int fac=0;
        float x=0,y=0,z=0,vx=0,vy=0,vz=0,yaw=0,spin=0,land_z=4.0f;
        float age=0.0f;
        bool landed=false;
    };
    struct HealBurst { float x=0,y=0; float t=0,dur=1.25f; int faction=0; int kind=0; };
    void draw_heal_effects(SDL_Renderer*r,int W,int H,const NpcCamera&cam) const;
    void draw_music_effects(SDL_Renderer*r,int W,int H,const NpcCamera&cam) const;
    void draw_arrows(SDL_Renderer*r,int W,int H,const NpcCamera&cam) const;
    void draw_grenades(SDL_Renderer*r,int W,int H,const NpcCamera&cam) const;
    // Debug/test hooks for screenshots.
    void debug_heal_burst(float x,float y,int fac){HealBurst b;b.x=x;b.y=y;b.t=0.30f;b.dur=1.25f;b.faction=fac;heal_bursts_.push_back(b);}
    void debug_heal_grenade(float sx,float sy,float tx,float ty,float dur,int fac){HealGrenade g;g.sx=sx;g.sy=sy;g.sz=52;g.tx=tx;g.ty=ty;g.dur=dur;g.faction=fac;g.t=dur*0.5f;heal_grenades_.push_back(g);}
    // The player throws a MEDICINE healing grenade (same 3D packet + burst).
    void player_throw_heal(float fx,float fy,float fz,float tx,float ty,int fac){
        HealGrenade g;g.sx=fx;g.sy=fy;g.sz=fz;g.tx=tx;g.ty=ty;
        g.dur=std::clamp(std::hypot(tx-fx,ty-fy)/700.0f,0.60f,3.2f);
        g.faction=fac;g.t=0.0f;heal_grenades_.push_back(g);
    }
    // The player throws a POMEGRANADE: the same 3D extruded throw, but it
    // bursts into an explosion that hurts everyone in range.
    void player_throw_pome(float fx,float fy,float fz,float tx,float ty,int fac){
        HealGrenade g;g.sx=fx;g.sy=fy;g.sz=fz;g.tx=tx;g.ty=ty;
        g.dur=std::clamp(std::hypot(tx-fx,ty-fy)/700.0f,0.60f,3.2f);
        g.faction=fac;g.kind=1;g.t=0.0f;heal_grenades_.push_back(g);
    }
    void set_pomegranade_visual(SDL_Texture* tex,const std::vector<uint8_t>& alpha,int mw,int mh){pome_icon_=tex;pome_alpha_=alpha;pome_w_=mw;pome_h_=mh;}
    float take_player_damage(){float v=player_damage_pending_;player_damage_pending_=0.0f;return v;}
    bool take_player_hit_knockback(float&dx,float&dy){if(!player_hit_push_)return false;player_hit_push_=false;dx=player_hit_dx_;dy=player_hit_dy_;return true;}
    unsigned take_player_cuts(float&sx,float&sy){unsigned m=player_cut_pending_;if(!m)return 0;player_cut_pending_=0;sx=player_cut_src_x_;sy=player_cut_src_y_;return m;}
    bool take_player_regrow(){bool v=player_regrow_pending_;player_regrow_pending_=false;return v;}
    void reset_player_parts(){for(int i=0;i<6;i++)player_part_dmg_[i]=0.0f;player_cut_done_=0;player_cut_pending_=0;player_regrow_pending_=false;player_cut_src_x_=player_cut_src_y_=0.0f;}
    void spawn_player_arm_part(int arm,float x,float y,float z,float yaw,float srcx,float srcy,int faction);
    void spawn_player_part(int part,float x,float y,float z,float yaw,float srcx,float srcy,int faction);
    void collect(int W,int H,const NpcCamera& cam,float px,float py,
                 SDL_Texture *sheet,SDL_Texture *silhouette,std::vector<SceneTri>&out) const;
    void collect_gl(GlScene&gl,const NpcCamera&cam,float px,float py) const;
    void collect_player_body_gl(GlScene&gl,float x,float y,float z,float yaw,bool headless,int faction,int weapon,float swing,float block,bool walking,float walk_phase,int cutMask,int regrowMask,float regrowProgress) const;
    void save(std::ostream&o) const;
    void load(std::istream&i,uint32_t ver=0);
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
        float walk_phase=0.0f;
        float prev_x=0.0f, prev_y=0.0f;
        bool prev_ok=false, walking=false;
        int variant=0;
        int home_settlement=0;
        int role=0;
        int job=0;
        float chat_cd=0.0f;
        bool sleeping=false;
        float bed_x=0,bed_y=0;
        int bed_claim=-1;
        bool sleep_ground=false;
        bool bed_has=false, bed_axis_x=false, bed_mesh=false;
        float bed_top_z=3.2f, bed_z=0.0f, bed_pillow=0.0f;
        int warrior_idx=0;
        float attack_cd=0.0f;
        bool musket=false;   // European warriors carry a musket, not a bow/axe
        bool rifleman=false; // Test/european rifleman (longer ranged gun)
        // Transient melee/guard visuals + state (not saved).
        float attack_anim=0.0f;   // remaining swing/release animation seconds
        float attack_windup=0.0f; // remaining pre-attack charge-up seconds
        float attack_windup_total=0.0f;
        float block_anim=0.0f;    // 0..1 raised-guard blend for rendering
        float block_recover=0.0f; // short guard recovery after a successful block
        float stagger=0.0f;       // hit-stagger remaining seconds (movement/attack locked)
        float knock_left=0.0f;    // remaining knockback distance
        float knock_dx=0.0f,knock_dy=0.0f;
        float dodge_t=0.0f;       // remaining sidestep duration
        float dodge_cd=0.0f;
        float dodge_side=1.0f;
        bool headless=false;
        bool torso_cut=false;
        bool arm_cut[2]={false,false}; // 0: +Y arm(group1), 1: attacking arm(group2)
        bool leg_cut[2]={false,false}; // 0: +Y leg(group3), 1: -Y leg(group4)
        float part_dmg[6]={0,0,0,0,0,0}; // transient accumulated damage per part
        float regrow_t=0.0f; // scale-in regrow animation remaining seconds
        unsigned regrow_mask=0; // part bits: 1=head,2=arm0,4=arm1,8=leg0,16=leg1,32=torso
        bool passive_static=false;
        bool hostile_test=false;
        bool no_armor=false;
        // Test musician: guitar pull-out/playing animation (transient).
        bool musician=false;
        bool music_playing=false;
        int music_song=0;
        float guitar_anim=0.0f;
        float music_time=0.0f;
        // Ship party companions: dancers bob/wave and toss authored bottles.
        bool dancer=false;
        int dancer_style=0;
        float party_time=0.0f;
        float party_throw_t=0.0f;
        bool on_deck=false;
        float deck_lx=0.0f,deck_ly=0.0f,deck_yaw=0.0f;
        // Template-designed soldiers (Teams screen).
        bool template_unit=false;
        int template_posture=0;      // 0 offensive, 1 defensive
        int template_slot=0;         // slot index in the template (row*5+col)
        int template_type=0;         // 1 rifleman, 2 sniper, 3 medic, 4 grenadier, 5 axeman, 6 archer
        int template_weapon=0;       // selected weapon variant (rifleman 0 musket / 1 rifle)
        int template_armor=0;        // armor bit mask (head/torso/arms/legs)
        float post_x=0.0f, post_y=0.0f;
        float post_fx=0.0f, post_fy=1.0f;
        bool template_arrived=false;
        float roam_timer=0.0f, roam_x=0.0f, roam_y=0.0f;
        float head_bleed_max=0.0f;
        float blood_t=0.0f;
        bool blocking=false;
        bool moustache=false; // Team Commander: funny moustache on his sprite
        bool sniper=false;   // Sniper soldier: very long shooting range
        bool medic=false;    // Combat medic: throws healing grenades (ammo = medicine)
        bool grenadier=false; // Grenadier: throws POMEGRANADES at enemies (ammo = pomegranades)
        float heal_cd=0.0f;  // medic throw cooldown
        int ammo=0;          // rounds; refilled to 100 at the camp ammo chest below 30
        int rider_phase=0;   // camp courier: 0 load, 1 outbound, 2 sell, 3 return, 4 deposit
        int rider_trips=0;
        int rider_cash=0;    // coins earned by selling goods at the empire ship
        std::vector<int> rider_route;
        int rider_route_i=0;
        std::vector<int> rider_cargo_items;
        std::vector<int> rider_cargo_counts;
        float rider_ration_timer=0.0f;
        int attack_target=-1;  // warrior marching on / fighting at this settlement
        int scout_phase=0, scout_target=-1;   // scout: 0 travelling, 1 observing, 2 returning
        float scout_timer=0.0f;
        std::vector<ScoutReport> reports;     // one per settlement scouted
        std::vector<int> delivery_orders;
        std::vector<int> delivery_counts;
        int delivery_horse=-1;
        int ride_horse=-1;    // horse reserved from the settlement pool (courier/scout)
        bool ride_mounted=false; // courier is currently riding the reserved horse
        bool rider_at_stop=false; // courier has dismounted at a route stop
        int delivery_phase=0;
        int delivery_cash=0;
        float home_x=0,home_y=0,home_r=100;
        float defer_dt=0.0f;
        bool hauling=false;
        float wall_timer=0.0f;
        float house_timer=0.0f;
        bool house_climb=false;
        // transient grid path (doors / around walls)
        int nav_x[96]{};int nav_y[96]{};int nav_n=0,nav_i=0,nav_gx=0,nav_gy=0;
        float nav_z=0.0f;
        float nav_fail_cd=0.0f;int nav_fail_gx=0,nav_fail_gy=0;
        float nav_probe_cd=0.0f;bool nav_near=true;
    };
    int pick_conquered(const NpcCamera& cam,float reach) const;
    bool work_wall_orders(Npc&n,int idx,int si,float dt);
    bool work_house_orders(Npc&n,int idx,int si,float dt);
    int count() const { return (int)list_.size(); }
    const Npc* npc_at(int i) const { return (i>=0&&i<(int)list_.size())?&list_[i]:nullptr; }
    int inv_item(int idx,int slot,int&count,int*grade=nullptr) const;
    bool inv_take(int idx,int slot,int&id,int&count,int*grade=nullptr);
    bool inv_add(int idx,int id,int count,int grade=-1);
    SDL_Texture* faction_sheet_[5]={nullptr,nullptr,nullptr,nullptr,nullptr};
    SDL_Texture* moustache_sheet_[5]={nullptr,nullptr,nullptr,nullptr,nullptr};
    // Anchor of the faction ship that supplies a settlement (indexed by camp).
    std::vector<float> ship_ax_, ship_ay_;
    float ship_ax(int si) const { return (si>=0&&si<(int)ship_ax_.size())?ship_ax_[si]:0.0f; }
    float ship_ay(int si) const { return (si>=0&&si<(int)ship_ay_.size())?ship_ay_[si]:0.0f; }
    std::string npc_name(int idx) const;
    bool npc_is_musician(int idx) const;
    int npc_role(int idx) const;
    float npc_hunger(int idx) const;
    float npc_skill(int idx,int skill) const;
    int npc_settlement_id(int idx) const;
    std::string npc_settlement_name(int idx) const;
private:
    std::vector<Npc> list_;
    std::vector<DetachedPart> detached_parts_;
    unsigned int rng_=741852963u;
    int war_alarms_=0, captures_=0;
    uint32_t seed_=741852963u;
    SettlementSystem* settlements_=nullptr;
    const PlayerDiplomacy* diplomacy_=nullptr;
    ShipSystem* player_ship_=nullptr;
    int player_faction_=0;
    int player_attack_faction_=0;
    bool player_hit_push_=false;
    float player_hit_dx_=0.0f,player_hit_dy_=0.0f;
    float player_part_dmg_[6]={0,0,0,0,0,0};
    unsigned player_cut_done_=0;    // persistent bits: 1=head,2=arm0(+Y),4=arm1(-Y),8=leg0,16=leg1,32=torso
    unsigned player_cut_pending_=0; // new cuts to deliver to Player
    bool player_regrow_pending_=false;
    float player_cut_src_x_=0.0f,player_cut_src_y_=0.0f;
    // true when the two powers are at war
    bool at_war(int a,int b) const {
        if(!diplomacy_||a<=0||b<=0||a==b)return false;
        return diplomacy_->atWarBetween(a,b);
    }
    WorkbenchSystem* workbenches_=nullptr;
    struct WallBoundary {
        bool ready=false;
        double stamp=-1e9;
        bool has_walls=false;
        float cx=0.0f,cy=0.0f,radius=0.0f;
        std::vector<std::pair<float,float>> hull;
    };
    mutable std::vector<WallBoundary> wall_bounds_;
    const WallBoundary& wall_boundary(int si) const;
    bool in_settlement_walls(int si,float x,float y,float margin=0.0f) const;
    float settlement_wall_extent(int si,float fx,float fy) const;
    struct BlockWorld* blocks_=nullptr;
    ChestSystem* chests_=nullptr;
    DeliverySystem* delivery_=nullptr;
    ShipSystem* ship_=nullptr;
    ShipSystem* faction_ship_=nullptr;
    HorseSystem* horses_=nullptr;
    MarketSystem* market_=nullptr;
    int* player_armor_=nullptr; // player armor durability [head,chest,arms,legs] (0=empty)
    mutable std::vector<int> chest_owner_cache_;
    mutable bool chest_owner_dirty_=true;
    void ensure_chest_cache() const;
    int chest_owner_fac(int k) const;
    void invalidate_chest_owner(){chest_owner_dirty_=true;}
    std::string chat_text_;
    float clock_=0.0f;
    float chat_timer=0.0f;
    float frand();
    void retarget(Npc&n,float cx,float cy,float radius);
    void work_artisan(Npc&n,int idx,float dt);
    void work_brewer(Npc&n,int idx,float dt);
    void work_rider(Npc&n,int idx,float dt);
    void work_courier_export(Npc&n,int idx,float dt);
    void work_scout(Npc&n,int idx,float dt);
    void commander_decide(int si,const ScoutReport&rep);
    std::vector<HealGrenade> heal_grenades_;
    std::vector<HealBurst> heal_bursts_;
    struct PartyBottle { float x=0,y=0,z=0,vx=0,vy=0,vz=0,rotx=0,roty=0,rotz=0,spinx=0,spiny=0,spinz=0,age=0; };
    std::vector<PartyBottle> party_bottles_;
    float party_ship_x_=0.0f,party_ship_y_=0.0f,party_ship_angle_=0.0f;
    struct NpcArrow { float x=0,y=0,z=0,px=0,py=0,pz=0,dx=1,dy=0,dz=0,speed=0,travel=0,maxd=0,damage=12,skill=0.5f,sx=0,sy=0;bool bullet=false; };
    std::vector<NpcArrow> npc_arrows_;
    float player_hp_=100.0f,player_max_hp_=100.0f,player_heal_pending_=0.0f,player_damage_pending_=0.0f;
    SDL_Texture* med_icon_=nullptr;
    std::vector<uint8_t> med_alpha_;
    int med_w_=0,med_h_=0;
    SDL_Texture* pome_icon_=nullptr;
    std::vector<uint8_t> pome_alpha_;
    int pome_w_=0,pome_h_=0;
    void update_medics(float dt,float px,float py);
    void settlement_horses_daily();
    float prev_clock_=0.0f;
    void field_battles(float dt);
    void faction_recruit();
    float recruit_timer_=0.0f;
    void work_logger(Npc&n,int idx,float dt);
    void work_delivery(Npc&n,int idx,float dt);
    bool craft_bench_errand(Npc&n,int job,int idx,float dt);
    void work_researcher(Npc&n,int idx,float dt);
    void work_commander(Npc&n,int idx,float dt);
    struct BenchOrder { int si=-1,tx=0,ty=0,rot=0; };
    std::vector<BenchOrder> bench_orders_;
    ResearchSystem ai_res_[5];
    int ai_target_[5]={-1,-1,-1,-1,-1};
    int ai_reserve_[5]={0,0,0,0,0};
    int ai_spent_[5]={0,0,0,0,0};
    float ai_order_timer_=0.0f;
};
