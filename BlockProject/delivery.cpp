#include "delivery.hpp"
#include "settlements.hpp"
#include "chest.hpp"
#include "ship.hpp"
#include "saveio.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

void DeliverySystem::set_systems(SettlementSystem* s,ChestSystem* c,ShipSystem* sh,HorseSystem* h){
    settlements_=s;chests_=c;ship_=sh;horses_=h;
}
const DeliveryOrder* DeliverySystem::get(int index) const{
    return (index>=0&&index<(int)orders_.size())?&orders_[index]:nullptr;
}
DeliveryOrder* DeliverySystem::get_mut(int index){
    return (index>=0&&index<(int)orders_.size())?&orders_[index]:nullptr;
}
const DeliveryOrder* DeliverySystem::by_id(int id) const{
    for(auto&o:orders_)if(o.id==id)return &o;return nullptr;
}
DeliveryOrder* DeliverySystem::by_id_mut(int id){
    for(auto&o:orders_)if(o.id==id)return &o;return nullptr;
}
float DeliverySystem::source_radius(int si) const{
    const Settlement*s=settlements_?settlements_->get(si):nullptr;
    if(!s)return 1200.0f;
    return std::max(1200.0f,s->clear_radius+260.0f);
}
int DeliverySystem::create_order(int from,int to){
    if(from<0||from>=(settlements_?settlements_->count():0))return -1;
    if(to>= (settlements_?settlements_->count():0))return -1;
    if(to==from)return -1;
    DeliveryOrder o;o.id=next_id_++;o.from=from;o.to=to;o.item=0;o.amount=1;
    orders_.push_back(o);return o.id;
}
void DeliverySystem::toggle_repeat(int index){
    DeliveryOrder*o=get_mut(index);if(o)o->indefinite=!o->indefinite;
}
void DeliverySystem::cycle_item(int index,int dir){
    DeliveryOrder*o=get_mut(index);if(!o)return;
    std::vector<int> items=source_items(o->from);if(items.empty())return;
    int pos=-1;for(size_t i=0;i<items.size();i++)if(items[i]==o->item)pos=(int)i;
    if(pos<0)pos=0;else pos=(pos+dir+(int)items.size())%(int)items.size();
    o->item=items[pos];
}
void DeliverySystem::adjust_amount(int index,int delta){
    DeliveryOrder*o=get_mut(index);if(!o)return;
    if(o->amount<0)o->amount=1;
    o->amount=std::max(1,std::min(9999,o->amount+delta));
}
void DeliverySystem::set_max(int index){DeliveryOrder*o=get_mut(index);if(o)o->amount=-1;}
std::string DeliverySystem::settlement_label(int si) const{
    const Settlement*s=settlements_?settlements_->get(si):nullptr;
    return s&&!s->name.empty()?s->name:("SETTLEMENT "+std::to_string(si+1));
}
std::string DeliverySystem::destination_label(const DeliveryOrder&o) const{
    return o.to<0?"SHIP":settlement_label(o.to);
}
float DeliverySystem::target_x(const DeliveryOrder&o) const{
    if(o.to<0)return ship_?ship_->anchor_x():120.0f;
    const Settlement*s=settlements_?settlements_->get(o.to):nullptr;return s?s->x:0.0f;
}
float DeliverySystem::target_y(const DeliveryOrder&o) const{
    if(o.to<0)return ship_?ship_->anchor_y():90.0f;
    const Settlement*s=settlements_?settlements_->get(o.to):nullptr;return s?s->y:0.0f;
}
int DeliverySystem::delivery_chest_at(int si) const{
    if(!chests_)return -1;const Settlement*s=settlements_?settlements_->get(si):nullptr;if(!s)return -1;
    return chests_->find_delivery_chest(s->x,s->y,source_radius(si));
}
int DeliverySystem::count_in_source(int si,int item) const{
    if(!chests_||item<=0)return 0;const Settlement*s=settlements_?settlements_->get(si):nullptr;if(!s)return 0;
    int ci=chests_->find_with_radius(s->x,s->y,source_radius(si),item,1);
    return ci>=0?chests_->count_of(ci,item):0;
}
static int crop_item(int k){
    static const int a[22]={8,7,29,31,30,32,14,16,18,20,5,6,0,0,0,0,25,28,84,85,89,90};
    return (k>=0&&k<22)?a[k]:0;
}
std::vector<int> DeliverySystem::source_items(int from) const{
    std::vector<int> out;
    auto add=[&](int id){if(id>0&&std::find(out.begin(),out.end(),id)==out.end())out.push_back(id);};
    const Settlement*s=settlements_?settlements_->get(from):nullptr;
    if(s){
        add(crop_item(s->food_kind));add(crop_item(s->leaf_kind));
        for(const auto&f:s->fields)if(f.active){int k=f.target_kind>=0?f.target_kind:f.kind;add(crop_item(k));}
    }
    if(chests_)for(int id:chests_->items_in_radius(s?s->x:0.0f,s?s->y:0.0f,source_radius(from)))add(id);
    return out;
}
std::string DeliverySystem::item_label(int item) const{
    switch(item){
        case 0:return "NONE";
        case 2:return "WOOD";
        case 84:return "BLACKBERRY";case 85:return "BLACK RESIN";case 86:return "BLACKWOOD";
        case 87:return "BLACKBERRY SEEDS";case 88:return "BLACK RESIN SEEDS";
        case 89:return "BOOM BERRY";case 90:return "POMEGRENADE";case 91:return "REDWOOD";
        case 92:return "BOOM BERRY SEEDS";case 93:return "POMEGRENADE SEEDS";
        case 94:return "BLACK DUST";case 95:return "BOOM DUST";case 96:return "GUNPOWDER";
        case 97:return "BLACKBERRY LIQUEUR";case 98:return "BOOM LIQUEUR";case 3:return "IRONWOOD";case 4:return "TROPICAL WOOD";
        case 5:return "BANANAS";case 6:return "COCOA";case 7:return "TOBACCO";case 8:return "WHEAT";
        case 9:return "TOBACCO SEEDS";case 10:return "BERRY SEEDS";case 11:return "MUSHROOM SPORES";
        case 12:return "CACTUS SEEDS";case 13:return "AGAVE SEEDS";case 14:return "COTTON";
        case 15:return "COTTON SEEDS";case 16:return "CHILI";case 17:return "CHILI SEEDS";
        case 18:return "HARDBERRIES";case 19:return "HARDBERRY SEEDS";case 20:return "PIPELEAF";
        case 21:return "PIPELEAF SEEDS";case 22:return "BANANA SEEDS";case 23:return "COCOA SEEDS";
        case 24:return "HONEYFLOWER SEEDS";case 25:return "HIGHFLOWER";case 26:return "HIGHFLOWER SEEDS";
        case 27:return "RAW HONEY";case 28:return "HONEYCOMB";case 29:return "BERRIES";
        case 30:return "CACTUS FRUIT";case 31:return "RED MUSHROOM";case 32:return "AGAVE";
        case 33:return "WHEAT SEEDS";case 40:return "MASH";
        case 54:return "CIGAR";case 55:return "DRIED MUSHROOM";case 56:return "CRUSHED PIPELEAF";
        case 57:return "CHOCOLATE";case 58:return "HIGHFLOWER JOINT";case 59:return "BEER";
        case 60:return "LIQUEUR";case 61:return "MEZCAL";case 62:return "STEELKA";
        case 63:return "BANANA LIQUEUR";case 64:return "MEAD";case 65:return "COIN";
        case 67:return "CHILI BEER";case 68:return "CHILI MEZCAL";case 69:return "STEEL ALE";
        case 70:return "STEELWORM";case 71:return "BANANALE";case 72:return "BRAGGOT";
        case 73:return "CHOCOLATE STOUT";case 74:return "BANANA BREAD";case 75:return "HONEY TOAST";
        case 76:return "BERRY TART";case 77:return "MEAT PIE";case 78:return "CHILI CHOCOLATE";
        case 79:return "HONEY CIGAR";case 80:return "HIGHFLOWER TEA";case 81:return "MELOMEL";
        case 82:return "CACTUS MEAD";default:return "ITEM "+std::to_string(item);
    }
}
std::vector<int> DeliverySystem::claim_trip(int npc,int from){
    std::vector<int> ids;int to=-1;
    for(auto&o:orders_){
        if(!o.active||o.assigned>=0||o.cooldown>0.0f||o.from!=from||o.item<=0)continue;
        to=o.to;break;
    }
    if(to<-1)return ids;
    for(auto&o:orders_){
        if(!o.active||o.assigned>=0||o.cooldown>0.0f||o.from!=from||o.to!=to||o.item<=0)continue;
        o.assigned=npc;ids.push_back(o.id);
    }
    return ids;
}
void DeliverySystem::release_trip(const std::vector<int>& ids,float cooldown){
    for(int id:ids){DeliveryOrder*o=by_id_mut(id);if(o){o->assigned=-1;o->cooldown=std::max(o->cooldown,cooldown);}}
}
void DeliverySystem::complete_trip(const std::vector<int>& ids){
    for(int id:ids){
        DeliveryOrder*o=by_id_mut(id);if(!o)continue;
        o->assigned=-1;
        if(o->indefinite){o->cooldown=30.0f;}
        else o->active=false;
    }
}
void DeliverySystem::update(float dt){
    for(auto&o:orders_)if(o.cooldown>0.0f)o.cooldown=std::max(0.0f,o.cooldown-dt);
}
void DeliverySystem::save(std::ostream&o) const{
    wpod(o,(uint32_t)orders_.size());wpod(o,next_id_);
    for(auto&d:orders_){wpod(o,d.id);wpod(o,d.from);wpod(o,d.to);wpod(o,d.item);wpod(o,d.amount);wpod(o,d.indefinite);wpod(o,d.active);wpod(o,d.assigned);wpod(o,d.cooldown);}
}
void DeliverySystem::load(std::istream&i){
    orders_.clear();uint32_t n=0;rpod(i,n);rpod(i,next_id_);
    for(uint32_t k=0;k<n;k++){
        DeliveryOrder d;rpod(i,d.id);rpod(i,d.from);rpod(i,d.to);rpod(i,d.item);rpod(i,d.amount);rpod(i,d.indefinite);rpod(i,d.active);rpod(i,d.assigned);rpod(i,d.cooldown);
        d.assigned=-1;orders_.push_back(d);
    }
}
