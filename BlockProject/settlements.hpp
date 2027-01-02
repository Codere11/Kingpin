#pragma once
#include <SDL2/SDL.h>
#include <vector>
#include <array>
#include <iosfwd>
#include <functional>
#include <string>
#include <set>
#include <algorithm>
#include "scene.hpp"
struct TreeHitResult;
struct SettlementCamera { float x,y,z,yaw,pitch; };
class GlScene;
// Orchard grid: tree slots sit on every 4th tile in x and y (128 units apart).
// A mature orchard tree canopy radius is ~1.5*r = 60 units < half the pitch,
// so trees on the grid never overlap, however the orchard was painted.
inline bool orchard_slot(int tx,int ty){return ((tx&3)==2)&&((ty&3)==2);}
static const float ORCHARD_TREE_FULL_R=40.0f;
struct SettlementField { int tx,ty,kind,span; float age; int group=-1; int target_kind=-1; bool active=true; int type=0; bool tilled=true; int chop_strikes=0; float chop_until=0.0f; };
struct SettlementBed { float x,y; bool occupied=false; bool has_mesh=false; bool axis_x=false; float top_z=3.2f; float z=0.0f; };
struct CropStrain {
    uint8_t count=0;
    uint8_t targets[3]{0,0,0};
    float progress[3]{0,0,0};
};
struct BedrollStrike { bool hit=false, broken=false; int item=0; };
struct WallOrder { int tx=0,ty=0,rot=0,group=0; };
struct WallDemolish { int tx=0,ty=0,bz=0; };
struct HouseOrder { int tx=0,ty=0,rot=0; };            // tx,ty = 8x8 floor min corner
struct HouseInstance { int tx=0,ty=0,rot=0; bool demolish=false; };
struct Settlement {
    float x=0,y=0,clear_radius=0,ring=0;
    int people=0, teepees=0, food_kind=0, leaf_kind=1;
    bool campfire=true;
    bool conflict=false, conquered=false;
    int faction=0;   // Faction enum value: 0 = native, 1..4 = European power
    int scouted_by=0; // European faction that scouted/named it first (0 = unscouted)
    int tpl_rot=0; bool tpl_used=false;
    float smoke=0.0f;
    std::string name;
    std::vector<int> field_owner;
    int food=0;
    int jobs[10]{};
    std::vector<WallOrder> wall_orders;
    int wall_group_seq=1;
    std::vector<WallDemolish> wall_demolish;
    std::vector<HouseOrder> house_orders;
    std::vector<HouseInstance> houses;
    std::vector<int> export_enabled;
    bool export_enabled_item(int item) const { for(int v:export_enabled)if(v==item)return true; return false; }
    void toggle_export_item(int item){ auto it=std::find(export_enabled.begin(),export_enabled.end(),item); if(it==export_enabled.end())export_enabled.push_back(item); else export_enabled.erase(it); }
    std::vector<SettlementBed> beds;
    std::vector<SettlementField> fields;
    // only conquered settlements use crop strains; indexed by the native crop
    // kind (0..17)
    std::array<CropStrain,22> crop_strains{};
    uint32_t known_styles=0;
    float explosiveness=0.0f;
};
class SettlementSystem {
public:
    explicit SettlementSystem(int seed=741852963);
    void update(float dt);
    void collect(int W,int H,const SettlementCamera&cam,float px,float py,
                 float now,SDL_Texture*soilTex,std::vector<SceneTri>&out) const;
    void collect_gl(GlScene&gl,const SettlementCamera&cam,float px,float py,float now) const;
    bool blocked(float x,float y) const;
    bool tilled_tile(int tx,int ty) const;
    bool has_field(int tx,int ty) const;
    int nearest(float x,float y) const;
    bool plant_at(int tx,int ty,int kind);
    bool place_bedroll(float x,float y);
    TreeHitResult axe_hit_orchard(const SettlementCamera& cam,float reach,float now);
    void collide_player(float &x,float &y,float r) const;
    bool in_conquered_area(float x,float y) const;
    int conquered_area_index(float x,float y) const;
    void trigger_conflict(int i);
    // True when the two powers own territories that touch (Voronoi cells of
    // their settlements share an edge).
    bool share_border(int fa,int fb) const;
    // Every pair of settlements (i<j) whose Voronoi territories touch.
    void border_settlement_pairs(std::vector<std::pair<int,int>>&out) const;
    void mark_conquered(int i);
    // Player places a campfire item: founds a brand-new conquered settlement
    // centred on that campfire.  Returns its index or -1 if the site is not
    // valid (water / inside another settlement's cleared area).
    int found_settlement(float x,float y);
    void set_name(int i,const std::string&name);
    bool harvest_at(int tx,int ty,int&kind);
    BedrollStrike axe_hit_bedroll(const SettlementCamera& cam,float reach);
    BedrollStrike axe_hit_campfire(const SettlementCamera& cam,float reach);
    void ensure_crop_strains(int index);
    void advance_crop(int index,int kind);
    float crop_yield_bonus(int index,int kind) const;
    float crop_seed_bonus(int index,int kind) const;
    int crop_quality_floor(int index,int kind,int grade) const;
    std::string crop_strain_name(int index,int kind) const;
    bool style_known(int item_id) const;
    bool gunpowder_known() const {return gunpowder_known_;}
    void learn_gunpowder(){gunpowder_known_=true;}
    void learn_style(int index,int item_id);
    // Factions: the player belongs to one power, and one settlement on the
    // opposite shore of the island belongs to another.
    int player_faction=0, rival_faction=0, rival_settlement=-1;
    int third_faction=0, third_settlement=-1;   // third power, bordering the rival
    int fourth_faction=0, fourth_settlement=-1; // fourth power on the last shore
    int player_settlement=-1;   // the camp the player owns from the start
    void setup_creative_camp(int faction,float x,float y);
    // City naming: first scouted by a European power -> gets a unique city
    // name in that power's language style.
    std::string make_city_name(int faction,uint32_t seed);
    bool name_settlement(int si,int by_faction);
    std::set<std::string> used_city_names_;
    const Settlement* get(int i) const;
    Settlement* get_mut(int i);
    int count() const { return (int)list_.size(); }
    void save(std::ostream&o) const;
    void load(std::istream&i,uint32_t ver=44);
private:
    int seed_;
    bool gunpowder_known_=false;
    std::vector<Settlement> list_;
    std::vector<SettlementBed> loose_beds_;
    Settlement make_starter(int index,float ax,float ay) const;
};
