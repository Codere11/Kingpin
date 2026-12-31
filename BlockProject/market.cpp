#include "market.hpp"
#include "trees.hpp"
#include <cmath>
#include <algorithm>
#include <istream>
#include <ostream>
#include <cstdio>
#include <cstdlib>

struct MarketEntry { int id; double base; };
static const MarketEntry MARKET[]={
    {ITEM_BANANAS,1.5},{ITEM_TOBACCO,0.8},{ITEM_BREAD,0.6},{ITEM_COTTON,1.8},
    {ITEM_HARDBERRIES,1.0},{ITEM_PIPELEAF,0.9},{ITEM_BERRIES,1.0},{ITEM_CACTUS_FRUIT,1.0},
    {ITEM_RED_MUSHROOM,0.8},{ITEM_AGAVE,1.1},
    {ITEM_CIGAR,0.9},{ITEM_DRIED_MUSHROOM,0.7},{ITEM_CRUSHED_PIPELEAF,1.2},
    {ITEM_CHOCOLATE,12.0},{ITEM_HIGHFLOWER_JOINT,8.0},{ITEM_BEER,0.9},
    {ITEM_LIQUEUR,8.0},{ITEM_MEZCAL,8.0},{ITEM_STEELKA,1.2},
    {ITEM_BANANA_LIQUEUR,10.0},{ITEM_MEAD,7.0},{ITEM_COCOA,1.8},
    {ITEM_HIGHFLOWER,0.7},{ITEM_CHILI,1.2},{ITEM_RAW_HONEY,1.4},
    {ITEM_HONEYCOMB,1.8},{ITEM_ROSE,0.45},{ITEM_TULIP,0.45},
    {ITEM_VIOLET,0.45},{ITEM_DAISY,0.45},{ITEM_POPPY,0.45},
    {84,1.2},{85,5.5},{89,1.4},{90,6.0},{94,2.0},{95,2.8},{96,8.0},{97,10.0},{98,10.0},
    {67,14.0},{68,18.0},{69,12.0},{70,14.0},{71,12.0},{72,13.0},
    {73,16.0},{74,6.0},{75,6.0},{76,6.0},{77,8.0},{78,14.0},
    {79,10.0},{80,7.0},{81,13.0},{82,12.0}
};
static const int MARKET_COUNT=(int)(sizeof(MARKET)/sizeof(MARKET[0]));

float market_base_price(int id){
    for(int i=0;i<MARKET_COUNT;i++)if(MARKET[i].id==id)return (float)MARKET[i].base;
    return 0.0f;
}
bool market_item_known(int id){return market_base_price(id)>0.0f;}
int market_count(){return MARKET_COUNT;}
int market_id_at(int i){return (i>=0&&i<MARKET_COUNT)?MARKET[i].id:0;}

const float MarketSystem::DECAY_TAU=1800.0f;   // supply half-life ~1.25 game days

MarketSystem::MarketSystem(){
    for(int f=0;f<5;f++){nsett_[f]=0;for(int i=0;i<MAX_ID;i++)supply_[f][i]=0.0f;}
}
float MarketSystem::supply(int f,int id) const{
    if(f<1||f>4||id<=0||id>=MAX_ID)return 0.0f;
    return supply_[f][id];
}
float MarketSystem::sd_mult(int f,int id) const{
    if(f<1||f>4||id<=0||id>=MAX_ID)return 1.0f;
    float cap=std::max(1.0f,capacity(f));
    float s=supply_[f][id];
    // Classic supply and demand: scarce goods get a premium (up to 1.8x),
    // a dumped glut crashes toward 0.12x of base price.
    float v=(1.0f+0.8f)/(1.0f+s/cap);
    return std::clamp(v,0.12f,1.8f);
}
float MarketSystem::unit_price(int f,int id,int grade) const{
    float base=market_base_price(id);
    if(base<=0.0f)return 0.0f;
    int g=(grade>=0)?std::clamp(grade,0,8):4;
    float q=1.0f+0.05f*(float)(g-4);
    return base*sd_mult(f,id)*q;
}
int MarketSystem::sell(int f,int id,int count,int grade){
    if(f<1||f>4||count<=0||id<=0||id>=MAX_ID)return 0;
    float base=market_base_price(id);
    if(base<=0.0f)return 0;
    float sdbefore=sd_mult(f,id);
    float value=(float)count*unit_price(f,id,grade);
    supply_[f][id]+=(float)count;
    if(supply_[f][id]>200000.0f)supply_[f][id]=200000.0f;
    static int dbg=0;
    if(std::getenv("BP_TRACE")&&dbg<40){dbg++;
        fprintf(stderr,"SALE fac=%d item=%d n=%d sd_before=%.2f sd_after=%.2f value=%d supply=%.0f cap=%.0f\n",
            f,id,count,sdbefore,sd_mult(f,id),(int)std::llround(value),supply_[f][id],capacity(f));
    }
    return (int)std::llround(value);
}
int MarketSystem::per_ten(int f,int id) const{
    float base=market_base_price(id);
    if(base<=0.0f)return 0;
    return (int)std::llround(base*10.0f*sd_mult(f,id));
}
void MarketSystem::update(float dt,const int nsett[5]){
    if(dt<=0.0f)return;
    for(int f=1;f<=4;f++)nsett_[f]=nsett?nsett[f]:0;
    float decay=std::exp(-dt/DECAY_TAU);
    for(int f=1;f<=4;f++)for(int i=0;i<MAX_ID;i++){
        float&s=supply_[f][i];
        if(s>0.0f){s*=decay;if(s<0.005f)s=0.0f;}
    }
}
void MarketSystem::save(std::ostream&o) const{
    for(int f=1;f<=4;f++)o.write((const char*)&nsett_[f],sizeof(int));
    for(int f=1;f<=4;f++)o.write((const char*)supply_[f],sizeof(float)*MAX_ID);
}
void MarketSystem::load(std::istream&i){
    for(int f=1;f<=4;f++)i.read((char*)&nsett_[f],sizeof(int));
    for(int f=1;f<=4;f++)i.read((char*)supply_[f],sizeof(float)*MAX_ID);
}
