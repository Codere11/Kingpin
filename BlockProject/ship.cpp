#include "ship.hpp"
#include "ship_assets.hpp"
#include "saveio.hpp"
#include "trees.hpp"
#include "quality.hpp"
#include "settlements.hpp"
#include <cmath>
#include <algorithm>

static const float SHIP_SCALE=6.0f;
static const float SHIP_X=120.0f;
static const float SHIP_Y=90.0f;

static void addBox(std::vector<SceneTri>&out,float x,float y,float z,float w,float h,float d,
                   unsigned char r,unsigned char g,unsigned char b,const ShipCamera&cam,int W,int H){
    float x0=x-w/2,x1=x+w/2,y0=y-d/2,y1=y+d/2,z0=z,z1=z+h;
    auto face=[&](float ax,float ay,float az,float bx,float by,float bz,
                  float cx,float cy,float cz,float dx,float dy,float dz,
                  unsigned char rr,unsigned char gg,unsigned char bb){
        float f=W*.5f/std::tan(39.f*3.14159265f/180.f);
        float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
        float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
        float wx[4]={ax,bx,cx,dx},wy[4]={ay,by,cy,dy},wz[4]={az,bz,cz,dz};
        float sx[4],sy[4],dd[4];
        for(int i=0;i<4;i++){
            float dxw=wx[i]-cam.x,dyw=wy[i]-cam.y,dzw=wz[i]-cam.z;
            dd[i]=fx*dxw+fy*dyw+fz*dzw;
            if(dd[i]<4.0f)return;
            float xx=rx*dxw+ry*dyw,yy=ux*dxw+uy*dyw+uz*dzw;
            sx[i]=W*.5f+f*xx/dd[i];sy[i]=H*.5f-f*yy/dd[i];
        }
        auto tri=[&](int a,int b,int c){
            SceneTri t;t.d=dd[a];t.r=rr;t.g=gg;t.b=bb;
            t.x[0]=sx[a];t.y[0]=sy[a];t.x[1]=sx[b];t.y[1]=sy[b];t.x[2]=sx[c];t.y[2]=sy[c];out.push_back(t);
        };
        tri(0,1,2);tri(0,2,3);
    };
    face(x0,y0,z1,x1,y0,z1,x1,y1,z1,x0,y1,z1,r,g,b);
    face(x0,y0,z0,x0,y1,z0,x1,y1,z0,x1,y0,z0,r/2,g/2,b/2);
    face(x0,y0,z0,x1,y0,z0,x1,y0,z1,x0,y0,z1,r*7/10,g*7/10,b*7/10);
    face(x1,y1,z0,x0,y1,z0,x0,y1,z1,x1,y1,z1,r*7/10,g*7/10,b*7/10);
    face(x0,y1,z0,x0,y0,z0,x0,y0,z1,x0,y1,z1,r*6/10,g*6/10,b*6/10);
    face(x1,y0,z0,x1,y1,z0,x1,y1,z1,x1,y0,z1,r*8/10,g*8/10,b*8/10);
}

void ShipSystem::collide_player(float&x,float&y,float r) const{
    // Hull + the bow pier are solid.  Keep the player outside the footprint.
    // Solid hull footprint.
    float x0=SHIP_X-228.0f-r,x1=SHIP_X+198.0f+r;
    float y0=SHIP_Y-70.0f-r,y1=SHIP_Y+70.0f+r;
    if(x<=x0||x>=x1||y<=y0||y>=y1)return;
    float dl=x-x0,dr=x1-x,db=y-y0,dt=y1-y;
    float m=std::min(std::min(dl,dr),std::min(db,dt));
    if(m==dl)x=x0;else if(m==dr)x=x1;else if(m==db)y=y0;else y=y1;
}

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
static double market_base(int id){for(auto&e:MARKET)if(e.id==id)return e.base;return 0.0;}
bool ShipSystem::near(float x,float y,float distance) const{return std::hypot(x-SHIP_X,y-SHIP_Y)<=distance;}
int ShipSystem::hold_count(int id) const{int n=0;for(int i=0;i<32;i++)if(hold_ids[i]==id)n+=hold_counts[i];return n;}
int ShipSystem::hold_item(int slot,int&count,int&grade) const{if(slot<0||slot>=32)return 0;count=hold_counts[slot];grade=hold_grades[slot];return hold_ids[slot];}
bool ShipSystem::hold_take(int slot,int&id,int&count,int&grade){if(slot<0||slot>=32)return false;id=hold_ids[slot];count=hold_counts[slot];grade=hold_grades[slot];hold_ids[slot]=0;hold_counts[slot]=0;hold_grades[slot]=-1;return id>0&&count>0;}
bool ShipSystem::hold_add(int id,int count,int grade){
    if(id<=0||count<=0)return false;int left=count;
    for(int i=0;i<32&&left>0;i++)if(hold_ids[i]==id&&hold_counts[i]<100){int n=std::min(left,100-hold_counts[i]);if(grade>=0){if(hold_grades[i]<0)hold_grades[i]=grade;else hold_grades[i]=quality_merge(hold_grades[i],hold_counts[i],grade,n);}hold_counts[i]+=n;left-=n;}
    for(int i=0;i<32&&left>0;i++)if(hold_ids[i]==0||hold_counts[i]<=0){int n=std::min(left,100);hold_ids[i]=id;hold_counts[i]=n;hold_grades[i]=grade;left-=n;}
    return left==0;
}
static bool is_local_style_id(int id){return id>=67&&id<=82;}
static bool is_initial_market(int id){return id==ITEM_CIGAR||id==ITEM_MEZCAL||id==ITEM_LIQUEUR||id==ITEM_BEER||id==ITEM_DRIED_MUSHROOM;}
static bool item_in_market(int id){for(int i=0;i<MARKET_COUNT;i++)if(MARKET[i].id==id)return true;return false;}
void ShipSystem::refresh_market(){
    visible_market_.clear();
    // The homeland starts with exactly these five goods.  Everything else
    // has to become accessible through conquest or an NPC discovery.
    for(int id:{ITEM_CIGAR,ITEM_MEZCAL,ITEM_LIQUEUR,ITEM_BEER,ITEM_DRIED_MUSHROOM})visible_market_.push_back(id);
    for(int i=0;i<MARKET_COUNT;i++){
        int id=MARKET[i].id;
        if(is_initial_market(id))continue;
        if(!item_in_market(id))continue;
        if(is_local_style_id(id)){
            if(!local_known_[id-67]&&!unlocked_.count(id))continue;
        }else if(!unlocked_.count(id))continue;
        visible_market_.push_back(id);
    }
}
void ShipSystem::unlock_item(int id){
    if(id<=0||!item_in_market(id))return;
    if(unlocked_.insert(id).second)refresh_market();
}
bool ShipSystem::item_unlocked(int id) const{return is_initial_market(id)||unlocked_.count(id)>0;}
static int crop_market_item(int k){
    static const int a[22]={8,7,29,31,30,32,14,16,18,20,5,6,0,0,0,0,25,28,84,85,89,90};
    return (k>=0&&k<22)?a[k]:0;
}
void ShipSystem::unlock_settlement(const SettlementSystem& settlements,int index){
    const Settlement*s=settlements.get(index);if(!s)return;
    unlock_item(crop_market_item(s->food_kind));
    unlock_item(crop_market_item(s->leaf_kind));
    for(const auto&f:s->fields)if(f.active)unlock_item(crop_market_item(f.target_kind>=0?f.target_kind:f.kind));
}
float ShipSystem::anchor_x() const{return SHIP_X;}
float ShipSystem::anchor_y() const{return SHIP_Y;}
void ShipSystem::set_local_known(int id,bool known){
    if(!is_local_style_id(id))return;bool before=local_known_[id-67];if(before==known)return;
    local_known_[id-67]=known;if(known)unlocked_.insert(id);refresh_market();
}
int ShipSystem::sellables() const{return (int)visible_market_.size();}
int ShipSystem::sellable_id(int index) const{return index>=0&&index<(int)visible_market_.size()?visible_market_[index]:0;}
int ShipSystem::per_ten(int id) const{if(!item_unlocked(id))return 0;double b=market_base(id);return (int)std::llround(b*10.0);}
int ShipSystem::sell_all(int id){
    if(!item_unlocked(id))return 0;double b=market_base(id);if(b<=0.0)return 0;double total=0.0;
    for(int i=0;i<32;i++)if(hold_ids[i]==id&&hold_counts[i]>0){
        int g=hold_grades[i]>=0?hold_grades[i]:4;
        total+=b*(1.0+0.05*(g-4))*hold_counts[i];
        hold_ids[i]=0;hold_counts[i]=0;hold_grades[i]=-1;
    }
    return (int)std::llround(total);
}
void ShipSystem::save(std::ostream&o) const{for(int i=0;i<32;i++){wpod(o,hold_ids[i]);wpod(o,hold_counts[i]);wpod(o,hold_grades[i]);}wpod(o,(uint32_t)unlocked_.size());for(int id:unlocked_)wpod(o,id);}
void ShipSystem::load(std::istream&i){unlocked_.clear();for(int j=0;j<32;j++){rpod(i,hold_ids[j]);rpod(i,hold_counts[j]);rpod(i,hold_grades[j]);}uint32_t n=0;rpod(i,n);for(uint32_t j=0;j<n;j++){int id=0;rpod(i,id);unlocked_.insert(id);}refresh_market();}
void ShipSystem::collect(int W,int H,const ShipCamera&cam,float px,float py,std::vector<SceneTri>&out) const{
    if(std::hypot(SHIP_X-px,SHIP_Y-py)>5200.0f)return;
    for(int i=0;i<SHIP_BOX_COUNT;i++){
        const ShipBox&b=SHIP_BOXES[i];
        // Rotate the long axis slightly so it reads as anchored at an angle.
        float lx=b.x*SHIP_SCALE,ly=b.y*SHIP_SCALE,lz=b.z*SHIP_SCALE;
        // Bow faces west, toward the beach and the spawn point.
        float ca=-1.0f,sa=0.0f;
        float wx=SHIP_X+lx*ca-ly*sa;
        float wy=SHIP_Y+lx*sa+ly*ca;
        addBox(out,wx,wy,lz,b.w*SHIP_SCALE,b.h*SHIP_SCALE,b.d*SHIP_SCALE,b.r,b.g,b.b,cam,W,H);
    }
}
