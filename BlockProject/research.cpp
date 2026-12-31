#include "research.hpp"
#include <cstring>
#include <istream>
#include <ostream>
const ResearchCard ResearchSystem::cards_[N]={
 {"town_hall","TOWN HALL","COLONY HALL: OPENS ALL FIVE RESEARCH BRANCHES",1000,400.0f,-1,0},
 {"bigger_hoes","BIGGER HOES","FIELD HOE TILLS AND HARVESTS 4 TILES AT ONCE",2000,800.0f,0,1},
 {"select_breeding","SELECT BREEDING","BREEDING PENS: BETTER ANIMALS AND SEED EACH GENERATION",3000,1200.0f,0,1},
 {"fertilizer","FERTILIZER","COMPOST: MANURE TO FERTILIZER, AUTO-SPREAD, +50% YIELD",5000,2000.0f,2,2},
 {"artisan_training","ARTISAN TRAINING","ARTISANS REACH HIGHER GRADE AND PRICE FASTER",2500,900.0f,0,1},
 {"cigarettes","CIGARETTES","ARTISAN RECIPE: TOBACCO TO CIGARETTES ITEM",2000,800.0f,4,2},
 {"brands","BRANDS","BRAND STAMP: BRANDED GOODS SELL HIGHER AT SHIP",4000,1600.0f,5,3},
 {"companies","COMPANIES","COMPANY OFFICE + CLERK: BULK SALES, NEW GOODS",7000,3000.0f,6,4},
 {"constitution","CONSTITUTION","WRITES THE CONSTITUTION DOCUMENT FOR YOUR PACK",20000,8000.0f,7,5},
 {"birth_of_nation","BIRTH OF NATION","NATIONAL ASSEMBLY: YOUR NATION IS POLITICALLY READY",25000,10000.0f,8,6},
 {"declaration","DECLARATION","NAME NATION, WHITE PEACE, HALF CAMPS FLIP, 80% = USA",30000,12000.0f,9,7},
 {"manufactory","MANUFACTORY","INDUSTRIAL MANUFACTURE: MANY BENCHES, BATCH 10",10000,4200.0f,7,5},
 {"chewing_tobacco","CHEWING TOBACCO","ARTISAN RECIPE: TOBACCO TO CHEWING TOBACCO ITEM",2000,800.0f,4,2},
 {"tavern","TAVERN","PUB/BISTROT/TASCA/CERVEJARIA: BENCH, ROOF, MOOD BOOST",3000,1000.0f,0,1},
 {"brewhouse","BREWHOUSE","INDUSTRIAL BREWING: MANY MASHES AT ONCE, BIG BATCH",7000,3000.0f,13,2},
 {"yeast_studies","YEAST STUDIES","BREED YEAST GENERATIONS: ALCOHOL PRICE GOES WAY UP",8000,3400.0f,14,3},
 {"molotov","MOLOTOV","BREW RECIPE: ALCOHOL + RAG = MOLOTOV FIRE BOMB",5000,2200.0f,13,2},
 {"army_training","ARMY TRAINING","DRILL GROUND: SOLDIERS GAIN EXPERIENCE AND STATS",3000,1200.0f,0,1},
 {"double_shot","DOUBLE-SHOT","GUNSMITH: DOUBLE-SHOT MUSKET, TWO SHOTS PER LOAD",4500,1800.0f,17,2},
 {"shotgun","SHOTGUN","GUNSMITH: SHOTGUN, SHORT RANGE HIGH DAMAGE SPREAD",5000,2200.0f,18,3},
 {"sniper_rifle","SNIPER RIFLE","GUNSMITH: SNIPER RIFLE, LONG RANGE SLOW RELOAD",8000,3200.0f,19,4},
 {"sniper_soldiers","SNIPER SOLDIERS","NEW SOLDIER TYPE: SNIPER WITH SNIPER RIFLE",6000,2500.0f,20,5},
 {"assault_rifle","ASSAULT RIFLE","GUNSMITH: ASSAULT RIFLE, FAST RELOAD, BEST GUN",12000,4800.0f,20,5},
 {"team_designation","TEAM DESIGNATION","TEAM DESIGNER SCREEN: FORM TEAMS, PICK SOLDIER TYPES",5000,2000.0f,17,2},
 {"grenadier","GRENADIER","NEW SOLDIER TYPE: GRENADIER, THROWS GRENADES",6500,2600.0f,23,3},
 {"medicine","MEDICINE","BENCH RECIPE: HERB TO MEDICINE, HEALS PLAYER AND NPC",3000,1200.0f,0,1},
 {"combat_medics","COMBAT MEDICS","NEW SOLDIER TYPE: MEDIC, HEALS WOUNDED SOLDIERS",6000,2400.0f,25,2},
};
static const char* KNOWN_NAMES[ResearchSystem::KNOWN]={"GUNSMITHING","ANIMALS","IRONWORKING","DIPLOMACY"};
const char* ResearchSystem::knownName(int i){return (i>=0&&i<KNOWN)?KNOWN_NAMES[i]:"";}
ResearchSystem::ResearchSystem(){for(int i=0;i<N;i++)st_[i]=0;st_[0]=3;st_[1]=3;}
int ResearchSystem::state(int i) const{
    if(i<0||i>=N)return 0;
    const ResearchCard&c=cards_[i];
    if(c.parent>=0&&state(c.parent)!=3)return 0;
    if(st_[i]==3)return 3;
    if(i==active)return 2;
    return 1;
}
bool ResearchSystem::start(int i){
    if(state(i)!=1)return false;
    if(cards_[i].points<=0.0f){st_[i]=3;justCompleted=i;return true;}
    active=i;pts=0.0f;st_[i]=2;return true;
}
void ResearchSystem::update(float dt,int researchers,float skillSum){
    if(active<0)return;
    if(researchers<=0)return;
    pts+=skillSum*dt;
    if(pts>=cards_[active].points){st_[active]=3;justCompleted=active;active=-1;pts=0.0f;}
}
int ResearchSystem::doneCount() const{int n=0;for(int i=0;i<N;i++)if(st_[i]==3)n++;return n;}
int ResearchSystem::indexOf(const char* id) const{for(int i=0;i<N;i++)if(std::strcmp(cards_[i].id,id)==0)return i;return -1;}
void ResearchSystem::debugComplete(const char* id){
    int i=indexOf(id);if(i<0)return;
    for(int j=i;j>=0&&j<N;j=cards_[j].parent)st_[j]=3;
}
void ResearchSystem::save(std::ostream&o) const{
    int n=N;o.write((const char*)&n,sizeof(n));
    o.write((const char*)&active,sizeof(active));
    o.write((const char*)&pts,sizeof(pts));
    o.write((const char*)st_,sizeof(st_));
}
void ResearchSystem::load(std::istream&i){
    int n=0;i.read((char*)&n,sizeof(n));
    i.read((char*)&active,sizeof(active));
    i.read((char*)&pts,sizeof(pts));
    if(n==N)i.read((char*)st_,sizeof(st_));
}
