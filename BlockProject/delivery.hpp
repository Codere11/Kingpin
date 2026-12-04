#pragma once
#include <vector>
#include <string>
#include <iosfwd>
class SettlementSystem;
class ChestSystem;
class ShipSystem;
class HorseSystem;
static const int DELIVERY_ITEM_COIN=65;
struct DeliveryOrder {
    int id=0;
    int from=-1,to=-1; // to == -1 means the ship
    int item=0;
    int amount=1;       // -1 means maximum available
    bool indefinite=false;
    bool active=true;
    int assigned=-1;
    float cooldown=0.0f;
};
class DeliverySystem {
public:
    void set_systems(SettlementSystem* settlements,ChestSystem* chests,ShipSystem* ship,HorseSystem* horses);
    int count() const {return (int)orders_.size();}
    const DeliveryOrder* get(int index) const;
    DeliveryOrder* get_mut(int index);
    const DeliveryOrder* by_id(int id) const;
    DeliveryOrder* by_id_mut(int id);
    int create_order(int from,int to);
    void toggle_repeat(int index);
    void cycle_item(int index,int dir);
    void adjust_amount(int index,int delta);
    void set_max(int index);
    std::vector<int> source_items(int from) const;
    std::string item_label(int item) const;
    std::string settlement_label(int si) const;
    std::string destination_label(const DeliveryOrder&o) const;
    float source_radius(int si) const;
    float target_x(const DeliveryOrder&o) const;
    float target_y(const DeliveryOrder&o) const;
    int delivery_chest_at(int si) const;
    int count_in_source(int si,int item) const;
    std::vector<int> claim_trip(int npc,int from);
    void release_trip(const std::vector<int>& ids,float cooldown=0.0f);
    void complete_trip(const std::vector<int>& ids);
    void update(float dt);
    void save(std::ostream&o) const;
    void load(std::istream&i);
private:
    SettlementSystem* settlements_=nullptr;
    ChestSystem* chests_=nullptr;
    ShipSystem* ship_=nullptr;
    HorseSystem* horses_=nullptr;
    std::vector<DeliveryOrder> orders_;
    int next_id_=1;
};
