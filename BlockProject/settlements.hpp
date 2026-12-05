#pragma once
#include <SDL2/SDL.h>
#include <vector>
#include <array>
#include <iosfwd>
#include <functional>
#include <string>
#include "scene.hpp"
struct SettlementCamera { float x,y,z,yaw,pitch; };
struct SettlementField { int tx,ty,kind,span; float age; int group=-1; int target_kind=-1; bool active=true; int type=0; bool tilled=true; };
struct SettlementBed { float x,y; bool occupied=false; };
struct CropStrain {
    uint8_t count=0;
    uint8_t targets[3]{0,0,0};
    float progress[3]{0,0,0};
};
struct BedrollStrike { bool hit=false, broken=false; int item=0; };
struct Settlement {
    float x=0,y=0,clear_radius=0,ring=0;
    int people=0, teepees=0, food_kind=0, leaf_kind=1;
    bool campfire=true;
    bool conflict=false, conquered=false;
    float smoke=0.0f;
    std::string name;
    std::vector<int> field_owner;
    int food=0;
    int jobs[8]{};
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
    explicit SettlementSystem(int seed=20240501);
    void update(float dt);
    void collect(int W,int H,const SettlementCamera&cam,float px,float py,
                 float now,SDL_Texture*soilTex,std::vector<SceneTri>&out) const;
    bool blocked(float x,float y) const;
    int nearest(float x,float y) const;
    bool plant_at(int tx,int ty,int kind);
    bool place_bedroll(float x,float y);
    void collide_player(float &x,float &y,float r) const;
    bool in_conquered_area(float x,float y) const;
    int conquered_area_index(float x,float y) const;
    void trigger_conflict(int i);
    void mark_conquered(int i);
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
    const Settlement* get(int i) const;
    Settlement* get_mut(int i);
    int count() const { return (int)list_.size(); }
    void save(std::ostream&o) const;
    void load(std::istream&i);
private:
    int seed_;
    bool gunpowder_known_=false;
    std::vector<Settlement> list_;
    std::vector<SettlementBed> loose_beds_;
    Settlement make_starter(int index,float ax,float ay) const;
};
