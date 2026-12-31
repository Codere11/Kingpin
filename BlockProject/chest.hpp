#pragma once
#include <SDL2/SDL.h>
#include <vector>
#include <iosfwd>
#include "scene.hpp"
struct ChestCamera { float x,y,z,yaw,pitch; };
class GlScene;
static const int CHEST_FILTER_COIN=-2;
static const int CHEST_FILTER_DELIVERIES=CHEST_FILTER_COIN;
struct ChestStrike { bool hit=false, broken=false; int item=0; };
struct ChestEntity {
    int bx,by,bz=0;
    bool want_open=false;
    float open=0.0f;
    int ids[64]{};
    int counts[64]{};
    int grades[64];
    int filter=0; // 0 = ANY; otherwise exact item id
    int cat_filter=0; // 0 any; 1..7 legacy category; negative = settlement-specific category for item id (-cat_filter)
    std::vector<int> filter_items;
};
class ChestSystem {
public:
    explicit ChestSystem(uint32_t seed=741852963u):seed_(seed){}
    bool place(int bx,int by,int bz=0);
    bool occupied(int bx,int by,int bz=-1) const;
    bool overlaps_player(int bx,int by,float x,float y,float z,float r,float h,int bz=0) const;
    void collide_player(float &x,float &y,float &z,float &vz,float r,float h) const;
    int nearest(float x,float y,float distance) const;
    void set_open(int index,bool open);
    void update(float dt);
    void collect(int W,int H,const ChestCamera&cam,float px,float py,
                 std::vector<SceneTri>&out) const;
    void collect_gl(GlScene&gl,const ChestCamera&cam,float px,float py) const;
    ChestStrike axe_hit(const ChestCamera&cam,float reach);
    void save(std::ostream&o) const;
    void load(std::istream&i);
    ChestEntity* get(int index);
    int count() const { return (int)list_.size(); }
    void cycle_filter(int index,int dir);
    bool accepts(int index,int item) const;
    int count_of(int index,int item) const;
    int add(int index,int item,int count,int grade=-1);
    int take(int index,int item,int count,int &grade);
    int find_with(float x,float y,int item,int need,float maxdist=-1.0f) const;
    int find_accepting(float x,float y,int item,float maxdist=-1.0f) const;
    int find_deposit(float x,float y,int item,float maxdist=-1.0f) const;
    int find_proper_deposit(float x,float y,int item,float maxdist=-1.0f) const;
    int category_of(int item) const;
    std::vector<int> items_in_radius(float x,float y,float radius) const;
    int find_with_radius(float x,float y,float radius,int item,int need) const;
    int find_delivery_chest(float x,float y,float radius) const;
    int find_coin_chest(float x,float y,float radius) const;
    bool has_coin_chest(float x,float y,float radius) const;
    std::vector<int> sellable_resources_in_radius(float x,float y,float radius) const;
    int find_food(float x,float y,float maxdist=-1.0f) const;
    bool has_food(int index) const;
private:
    uint32_t seed_=741852963u;
    std::vector<ChestEntity> list_;
};
