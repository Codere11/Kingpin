#pragma once
#include <vector>
#include <set>
#include <iosfwd>
#include "scene.hpp"
struct ShipCamera { float x,y,z,yaw,pitch; };
class SettlementSystem;
class MarketSystem;
class GlScene;
class ShipSystem {
public:
    int seed_=741852963;
    float ax_=120.0f, ay_=90.0f;
    float angle_=3.14159265f;   // world heading of local +X (bow), parallel to shore
    int hold_ids[32]{};int hold_counts[32]{};int hold_grades[32];
    std::vector<int> visible_market_;
    bool local_known_[16]{};
    std::set<int> unlocked_;
    void refresh_market();
    ShipSystem(){for(int i=0;i<32;i++)hold_grades[i]=-1;refresh_market();}
    void set_local_known(int id,bool known);
    void unlock_item(int id);
    bool item_unlocked(int id) const;
    void unlock_settlement(const SettlementSystem& settlements,int index);
    void set_seed(int seed);
    void set_anchor(float x,float y,float angle);
    float anchor_x() const;
    float anchor_y() const;
    float ship_angle() const;
    void collect(int W,int H,const ShipCamera&cam,float px,float py,std::vector<SceneTri>&out) const;
    void collect_gl(GlScene& gl,float px,float py) const;
    void collide_player(float &x,float &y,float r) const;
    // Solid deck obstacles (masts, sail, rigging) in ship-local deck coords.
    void collide_deck(float &lx,float &ly,float r) const;
    bool near(float x,float y,float distance=260.0f) const;
    int hold_count(int id) const;
    int hold_item(int slot,int&count,int&grade) const;
    bool hold_take(int slot,int&id,int&count,int&grade);
    bool hold_add(int id,int count,int grade=-1);
    int sellables() const;
    int sellable_id(int index) const;
    int per_ten(int id) const;
    int sell_all(int id);
    void set_market(MarketSystem* m,int faction){market_=m;market_faction_=faction;}
    void save(std::ostream&o) const;
    void load(std::istream&i);
private:
    MarketSystem* market_=nullptr;
    int market_faction_=0;
};
