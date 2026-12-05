#include "settlements.hpp"
#include "biomes.hpp"
#include "plants_assets.hpp"
#include "trees.hpp"
#include "stations_assets.hpp"
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <set>
#include "soil.hpp"
#include "plants_mask.hpp"
static const float TS=32.0f, CLEAR=90.0f*TS;
static uint32_t h32(uint32_t x,uint32_t y,uint32_t s){uint32_t h=x*73856093u^y*19349663u^s*2654435761u;h=(h^(h>>13))*1274126177u;return h^(h>>16);}
static float rr(uint32_t h){return (h&0xFFFFFF)/16777216.0f;}
static void addBox(std::vector<SceneTri>&out,float x,float y,float z,float w,float h,float d,
                   Uint8 r,Uint8 g,Uint8 b,const SettlementCamera&cam,int W,int H,uint8_t faces=0x3F){
    float x0=x-w/2,x1=x+w/2,y0=y-d/2,y1=y+d/2,z0=z,z1=z+h;
    auto face=[&](float ax,float ay,float az,float bx,float by,float bz,float cx,float cy,float cz,float dx,float dy,float dz,Uint8 cr,Uint8 cg,Uint8 cb){
        float f=W*.5f/std::tan(39.f*3.14159265f/180.f),cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
        float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
        struct CV{float x,y,z;};CV p[4];
        float wx[4]={ax,bx,cx,dx},wy[4]={ay,by,cy,dy},wz[4]={az,bz,cz,dz};
        for(int i=0;i<4;i++){float ddx=wx[i]-cam.x,ddy=wy[i]-cam.y,ddz=wz[i]-cam.z;p[i]={rx*ddx+ry*ddy,ux*ddx+uy*ddy+uz*ddz,fx*ddx+fy*ddy+fz*ddz};}
        CV q[5];int n=0;
        for(int i=0;i<4;i++){CV a=p[i],b=p[(i+1)%4];bool ai=a.z>=.15f,bi=b.z>=.15f;if(ai)q[n++]=a;
            if(ai!=bi){float t=(.15f-a.z)/(b.z-a.z);q[n++]={a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,.15f};}}
        if(n<3)return;float sx[5],sy[5],sd[5];
        for(int i=0;i<n;i++){sx[i]=W*.5f+f*q[i].x/q[i].z;sy[i]=H*.5f-f*q[i].y/q[i].z;sd[i]=q[i].z;}
        for(int i=1;i<n-1;i++){SceneTri t;t.d=(sd[0]+sd[i]+sd[i+1])/3;t.r=cr;t.g=cg;t.b=cb;
            t.x[0]=sx[0];t.y[0]=sy[0];t.x[1]=sx[i];t.y[1]=sy[i];t.x[2]=sx[i+1];t.y[2]=sy[i+1];out.push_back(t);}
    };
    if(faces&(1u<<4))face(x0,y0,z1,x1,y0,z1,x1,y1,z1,x0,y1,z1,r,g,b);
    if(faces&(1u<<5))face(x0,y0,z0,x0,y1,z0,x1,y1,z0,x1,y0,z0,r/2,g/2,b/2);
    if(faces&(1u<<3))face(x0,y0,z0,x1,y0,z0,x1,y0,z1,x0,y0,z1,r*7/10,g*7/10,b*7/10);
    if(faces&(1u<<2))face(x1,y1,z0,x0,y1,z0,x0,y1,z1,x1,y1,z1,r*7/10,g*7/10,b*7/10);
    if(faces&(1u<<1))face(x0,y1,z0,x0,y0,z0,x0,y0,z1,x0,y1,z1,r*6/10,g*6/10,b*6/10);
    if(faces&(1u<<0))face(x1,y0,z0,x1,y1,z0,x1,y1,z1,x1,y0,z1,r*8/10,g*8/10,b*8/10);
}
SettlementSystem::SettlementSystem(int seed):seed_(seed){
    // Many native camps across ring 1 and ring 2 only.  A jittered 80 km
    // lattice plus a deterministic keep-roll leaves broad, even spacing.
    const float SP=80000.0f;
    const float R2=495000.0f;
    int idx=0;
    for(int gy=-7;gy<=7;gy++)for(int gx=-7;gx<=7;gx++){
        uint32_t h=h32((uint32_t)gx,(uint32_t)gy,(uint32_t)seed_+0x51E77);
        float jx=(rr(h)-.5f)*SP*.58f;
        float jy=(rr(h*1664525u+1013904223u)-.5f)*SP*.58f;
        float x=gx*SP+jx,y=gy*SP+jy;
        float d=std::hypot(x,y);
        if(d>=R2-10000.0f)continue;
        if(d<14000.0f)continue;
        if((h%100u)>=64u)continue;
        GroundSample gs;bp_ground_sample(x,y,seed_,0,0,0,&gs);
        if(gs.biome<0)continue;
        bool clear=true;
        for(auto &o:list_)if(std::hypot(x-o.x,y-o.y)<SP*.58f){clear=false;break;}
        if(!clear)continue;
        float limit=bp_coast_at(y,seed_,0,0)-1000.0f;
        if(x>limit)continue;
        list_.push_back(make_starter(idx++,x,y));
    }
    // Blackwood camps: the old lattice stopped at ring 2, leaving the Black
    // Forest with nobody growing its crops.  These deterministic ring-3 camps
    // are spaced far apart and use the normal Blackwood starter fields.
    for(int i=0;i<12;i++){
        float a=i*6.2831853f/12.0f+0.31f;
        float r=560000.0f+(i%3)*170000.0f;
        uint32_t h=h32((uint32_t)i,0xB1ACu,(uint32_t)seed_);
        float x=std::cos(a)*r+(rr(h)-.5f)*24000.0f;
        float y=std::sin(a)*r+(rr(h*1664525u+1013904223u)-.5f)*24000.0f;
        if(std::hypot(x,y)>=985000.0f)continue;
        if(std::hypot(x,y)<520000.0f)continue;
        GroundSample gs;bp_ground_sample(x,y,seed_,0,0,0,&gs);
        if(gs.biome!=12&&gs.biome!=13)continue;
        if(x>bp_coast_at(y,seed_,0,0)-1000.0f)continue;
        bool clear=true;for(auto&o:list_)if(std::hypot(x-o.x,y-o.y)<80000.0f*.58f){clear=false;break;}
        if(clear)list_.push_back(make_starter(idx++,x,y));
    }
    // Keep the first ring to one camp per actual biome.  Lattice rolls can
    // otherwise put two camps in the same opening biome and leave another
    // opening biome unrepresented.
    {
        std::set<int> first_biomes;
        for(size_t i=0;i<list_.size();){
            Settlement&o=list_[i];
            if(std::hypot(o.x,o.y)>=165000.0f){i++;continue;}
            GroundSample g;bp_ground_sample(o.x,o.y,seed_,0,0,0,&g);
            int b=g.biome;if(b<0){list_.erase(list_.begin()+i);continue;}
            if(first_biomes.insert(b).second)i++;else list_.erase(list_.begin()+i);
        }
    }
    // The first ring must contain at least one camp in each of its three
    // opening biomes: snow, ordinary forest, and desert.  Lattice rolls can
    // leave two camps in one band and none in another; these deterministic
    // fallback camps fill the missing biome without changing the ring rules.
    auto bucket=[](int b)->int{ if(b==0||b==2)return 0; if(b==6)return 2; return 1; };
    for(int want=0;want<3;want++){
        bool have=false;
        for(auto &o:list_){
            if(std::hypot(o.x,o.y)>=165000.0f)continue;
            GroundSample g;bp_ground_sample(o.x,o.y,seed_,0,0,0,&g);
            if(g.biome>=0&&bucket(g.biome)==want){have=true;break;}
        }
        if(have)continue;
        bool placed=false;
        for(int pass=0;pass<2&&!placed;pass++){
            float sep=pass?12000.0f:26000.0f;
            for(int r=18000;r<=150000&&!placed;r+=4500){
                for(int ai=0;ai<48&&!placed;ai++){
                    float a=ai*6.2831853f/48.0f;
                    float x=std::cos(a)*r,y=std::sin(a)*r;
                    if(std::hypot(x,y)>=158000.0f)continue;
                    GroundSample g;bp_ground_sample(x,y,seed_,0,0,0,&g);
                    if(g.biome<0||bucket(g.biome)!=want)continue;
                    if(x>bp_coast_at(y,seed_,0,0)-300.0f)continue;
                    bool clear=true;for(auto &o:list_)if(std::hypot(x-o.x,y-o.y)<sep){clear=false;break;}
                    if(!clear)continue;
                    list_.push_back(make_starter(idx++,x,y));placed=true;
                }
            }
        }
    }
    // The opening ring is deliberately exactly three camps, one in each
    // opening biome.  The map/logistics screen calls them Settlement 1..3 and
    // they begin conquered so the first logistics view is immediately useful.
    {
        std::set<int> kept_buckets;
        std::vector<Settlement> kept;
        for(auto &o:list_){
            if(std::hypot(o.x,o.y)>=165000.0f){kept.push_back(o);continue;}
            GroundSample g;bp_ground_sample(o.x,o.y,seed_,0,0,0,&g);
            if(g.biome<0)continue;
            int bk=bucket(g.biome);
            if(kept_buckets.count(bk)||kept_buckets.size()>=3)continue;
            kept_buckets.insert(bk);kept.push_back(o);
        }
        list_.swap(kept);
    }
    int opening_number=0;
    for(size_t i=0;i<list_.size();i++){
        Settlement&o=list_[i];
        if(std::hypot(o.x,o.y)>=165000.0f)continue;
        o.conquered=true;
        o.name="Settlement "+std::to_string(++opening_number);
        ensure_crop_strains((int)i);
    }
}

Settlement SettlementSystem::make_starter(int index,float ax,float ay) const {
    Settlement s;
    uint32_t h=h32((uint32_t)(int)ax,(uint32_t)(int)ay,(uint32_t)seed_);
    s.x=ax;s.y=ay;s.people=10+(int)(h*3u%6u);
    s.teepees=(s.people+1)/2;
    GroundSample gs;bp_ground_sample(ax,ay,seed_,0,0,0,&gs);
    int b=gs.biome;
    if(b==9){s.food_kind=8;s.leaf_kind=9;}
    else if(b==10){s.food_kind=10;s.leaf_kind=11;}
    else if(b==6){s.food_kind=4;s.leaf_kind=5;}
    else if(b==0){s.food_kind=2;s.leaf_kind=3;}
    else if(b==11){s.food_kind=17;s.leaf_kind=1;}
    else if(b==12){s.food_kind=18;s.leaf_kind=19;}
    else if(b==13){s.food_kind=20;s.leaf_kind=21;}
    else {s.food_kind=0;s.leaf_kind=1;}
    float chord=7.0f*TS;
    s.ring=std::max(8.0f,chord/(2.0f*std::sin(3.14159265f/s.teepees))/TS);
    for(int i=0;i<s.teepees;i++){
        float a=i*6.2831853f/s.teepees;
        SettlementBed bed;bed.x=s.x+std::cos(a)*s.ring*TS;bed.y=s.y+std::sin(a)*s.ring*TS;
        s.beds.push_back(bed);
    }
    int n_leaf=1+(int)(h*5u%2u);
    int leaf_type=((b==12||b==13)?0:1);
    float field_ring=(s.ring+7.0f)*TS;
    static const float fa[3]={2.0943951f,3.14159265f,4.1887902f};
    for(int i=0;i<3;i++){int tx=(int)std::floor((s.x+std::cos(fa[i])*field_ring)/TS);int ty=(int)std::floor((s.y+std::sin(fa[i])*field_ring)/TS);
        for(int dx=-2;dx<=2;dx++)for(int dy=-2;dy<=2;dy++){float age=180.0f*(0.5f+rr(h32(tx+dx,ty+dy,h))*0.55f);if(dx==-2&&dy==-2)age=181.0f;s.fields.push_back({tx+dx,ty+dy,s.food_kind,2,age,i,s.food_kind,true,0});}}
    for(int i=0;i<n_leaf;i++){float a=1.5707963f+3.14159265f*i;int tx=(int)std::floor((s.x+std::cos(a)*field_ring)/TS);int ty=(int)std::floor((s.y+std::sin(a)*field_ring)/TS);
        for(int dx=-1;dx<=1;dx++)for(int dy=-1;dy<=1;dy++){float age=180.0f*(0.5f+rr(h32(tx+dx,ty+dy,h+7))*0.55f);if(dx==-1&&dy==-1)age=181.0f;s.fields.push_back({tx+dx,ty+dy,s.leaf_kind,1,age,3+i,s.leaf_kind,true,leaf_type});}}
    float maxr=TS;
    for(auto &bed:s.beds)maxr=std::max(maxr,std::hypot(bed.x-s.x,bed.y-s.y)+TS/2);
    for(auto &f:s.fields)maxr=std::max(maxr,std::hypot(f.tx*TS+16-s.x,f.ty*TS+16-s.y)+f.span*TS);
    s.clear_radius=maxr+CLEAR;
    s.field_owner.assign(s.fields.size(),-1);
    s.food=6;
    if(b==12||b==13){
        uint32_t eh=h32((uint32_t)(int)ax,(uint32_t)(int)ay,(uint32_t)seed_^0x0B1A57u);
        s.explosiveness=(float)((eh>>8)%101)/100.0f;
    }
    return s;
}
void SettlementSystem::update(float dt){for(auto &s:list_){for(auto &f:s.fields)if(f.kind>=0){f.age+=dt;if(f.type==1&&f.kind==0&&f.age>=180.0f)f.kind=1;}s.smoke=std::max(0.0f,s.smoke-dt);}}
bool SettlementSystem::in_conquered_area(float x,float y) const{return conquered_area_index(x,y)>=0;}
int SettlementSystem::conquered_area_index(float x,float y) const{
    for(size_t i=0;i<list_.size();i++){auto&s=list_[i];if(s.conquered&&std::hypot(x-s.x,y-s.y)<=s.clear_radius)return (int)i;}return -1;
}
void SettlementSystem::trigger_conflict(int i){if(i>=0&&i<(int)list_.size()){list_[i].conflict=true;list_[i].smoke=14.0f;}}
static bool crop_is_quality(int kind){
    return kind==1||kind==3||kind==5||kind==7||kind==9||kind==11||kind==16||kind==19||kind==21;
}
static const float CROP_BONUS_CAP[9]={0.35f,0.50f,0.35f,2.0f,0.50f,0.50f,6.0f,7.0f,8.0f};
static uint32_t crop_hash(uint32_t a,uint32_t b,uint32_t c,uint32_t d){
    uint32_t h=a*374761393u+b*668265263u+c*1013904223u+d*2654435761u;
    h=(h^(h>>13))*1274126177u;return h^(h>>16);
}
void SettlementSystem::ensure_crop_strains(int index){
    if(index<0||index>=(int)list_.size())return;
    Settlement&s=list_[index];if(!s.conquered)return;
    for(int kind=0;kind<22;kind++){
        CropStrain&st=s.crop_strains[kind];
        if(st.count>0)continue;
        int pool=6+(crop_is_quality(kind)?3:0);
        int ids[9];for(int i=0;i<pool;i++)ids[i]=i;
        uint32_t h=crop_hash((uint32_t)(int)s.x,(uint32_t)(int)s.y,(uint32_t)kind,(uint32_t)seed_);
        int count=(h%3u==0u)?3:2; // 1/3 have three targets, 2/3 have two
        for(int i=pool-1;i>0;i--){h=crop_hash(h,(uint32_t)i,0x9E3779B9u,kind);int j=(int)(h%(uint32_t)(i+1));std::swap(ids[i],ids[j]);}
        st.count=(uint8_t)count;
        for(int i=0;i<count;i++){st.targets[i]=(uint8_t)ids[i];st.progress[i]=0.0f;}
    }
}
void SettlementSystem::advance_crop(int index,int kind){
    if(index<0||index>=(int)list_.size()||kind<0||kind>=22)return;
    Settlement&s=list_[index];if(!s.conquered)return;
    ensure_crop_strains(index);
    CropStrain&st=s.crop_strains[kind];
    for(int i=0;i<st.count;i++)st.progress[i]=std::min(1.0f,st.progress[i]+0.005f);
}
static float crop_bonus(const CropStrain&st,int target){
    for(int i=0;i<st.count;i++)if(st.targets[i]==target)return st.progress[i]*CROP_BONUS_CAP[target];
    return 0.0f;
}
float SettlementSystem::crop_yield_bonus(int index,int kind) const{
    if(index<0||index>=(int)list_.size()||kind<0||kind>=22)return 0.0f;
    const Settlement&s=list_[index];if(!s.conquered)return 0.0f;
    return crop_bonus(s.crop_strains[kind],0);
}
float SettlementSystem::crop_seed_bonus(int index,int kind) const{
    if(index<0||index>=(int)list_.size()||kind<0||kind>=22)return 0.0f;
    const Settlement&s=list_[index];if(!s.conquered)return 0.0f;
    return crop_bonus(s.crop_strains[kind],2);
}
int SettlementSystem::crop_quality_floor(int index,int kind,int grade) const{
    if(index<0||index>=(int)list_.size()||kind<0||kind>=22)return grade;
    const Settlement&s=list_[index];if(!s.conquered)return grade;
    const CropStrain&st=s.crop_strains[kind];int out=std::min(5,std::max(0,grade));
    for(int i=0;i<st.count;i++)if(st.targets[i]>=6){
        int target_grade=st.targets[i]; // 6=S, 7=SS, 8=SSS
        int unlocked=5+(int)std::floor(st.progress[i]*(target_grade-5)+0.5f);
        out=std::max(out,unlocked);
    }
    return std::min(8,out);
}
std::string SettlementSystem::crop_strain_name(int index,int kind) const{
    if(index<0||index>=(int)list_.size()||kind<0||kind>=22)return "";
    const Settlement&s=list_[index];if(!s.conquered||s.crop_strains[kind].count==0)return "";
    float avg=0;const CropStrain&st=s.crop_strains[kind];for(int i=0;i<st.count;i++)avg+=st.progress[i];avg/=st.count;
    if(avg<0.5f)return "";
    static const char*names[22]={"Wheat","Tobacco","Berries","Mushroom","Cactus","Agave","Cotton","Chili","Hardberry","Pipeleaf","Banana","Cocoa","","","","","Highflower","Honeyflower","Blackberry","Black resin","Boom berry","Pomegrenade"};
    return s.name+" "+names[kind];
}
bool SettlementSystem::style_known(int item_id) const{
    if(item_id<67||item_id>82)return false;int bit=item_id-67;
    for(auto&s:list_)if(s.known_styles&(1u<<bit))return true;
    return false;
}
void SettlementSystem::learn_style(int index,int item_id){
    if(index<0||index>=(int)list_.size()||item_id<67||item_id>82)return;
    list_[index].known_styles|=(1u<<(item_id-67));
}
void SettlementSystem::mark_conquered(int i){if(i>=0&&i<(int)list_.size()){list_[i].conquered=true;ensure_crop_strains(i);}}
void SettlementSystem::set_name(int i,const std::string&name){if(i>=0&&i<(int)list_.size())list_[i].name=name;}
bool SettlementSystem::blocked(float x,float y) const {
    for(auto &s:list_){
        float dx=x-s.x,dy=y-s.y;if(std::fabs(dx)>s.clear_radius||std::fabs(dy)>s.clear_radius)continue;
        if(dx*dx+dy*dy<s.clear_radius*s.clear_radius)return true;
    }
    return false;
}
bool SettlementSystem::place_bedroll(float x,float y){
    for(auto &b:loose_beds_)if(std::hypot(b.x-x,b.y-y)<8.0f)return false;
    loose_beds_.push_back({x,y,false});return true;
}
void SettlementSystem::collide_player(float &x,float &y,float r) const{
    for(auto &s:list_){
        if(!s.campfire)continue;
        float dx=x-s.x,dy=y-s.y,d=std::hypot(dx,dy),need=r+26.0f;
        if(d>0.0001f&&d<need){float push=need-d;x+=dx/d*push;y+=dy/d*push;}
    }
}
BedrollStrike SettlementSystem::axe_hit_campfire(const SettlementCamera& cam,float reach){
    BedrollStrike out;
    float cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float dx=std::cos(cam.yaw)*cp,dy=std::sin(cam.yaw)*cp,dz=sp;
    float best=reach+1.0f;int hit=-1;
    for(size_t i=0;i<list_.size();i++){
        auto &s=list_[i];if(!s.campfire)continue;
        float x0=s.x-30,x1=s.x+30,y0=s.y-30,y1=s.y+30,z0=-1,z1=38,tmin=0,tmax=reach;
        auto slab=[&](float o,float d,float lo,float hi)->bool{
            if(std::fabs(d)<1e-6f)return o>=lo&&o<=hi;
            float a=(lo-o)/d,b=(hi-o)/d;if(a>b)std::swap(a,b);tmin=std::max(tmin,a);tmax=std::min(tmax,b);return tmin<=tmax;
        };
        if(!slab(cam.x,dx,x0,x1)||!slab(cam.y,dy,y0,y1)||!slab(cam.z,dz,z0,z1))continue;
        if(tmin<best){best=tmin;hit=(int)i;}
    }
    if(hit<0)return out;
    list_[hit].campfire=false;out.hit=true;out.broken=true;out.item=ITEM_CAMPFIRE;return out;
}
BedrollStrike SettlementSystem::axe_hit_bedroll(const SettlementCamera& cam,float reach){
    BedrollStrike out;
    float cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float dx=std::cos(cam.yaw)*cp,dy=std::sin(cam.yaw)*cp,dz=sp;
    float best=reach+1.0f;int bi=-1,bb=-1;
    for(size_t i=0;i<list_.size();i++)for(size_t j=0;j<list_[i].beds.size();j++){
        auto &b=list_[i].beds[j];
        float x0=b.x-15,x1=b.x+15,y0=b.y-28,y1=b.y+28,z0=-1,z1=7;
        float tmin=0.0f,tmax=reach;
        auto slab=[&](float o,float d,float lo,float hi)->bool{
            if(std::fabs(d)<1e-6f)return o>=lo&&o<=hi;
            float a=(lo-o)/d,bb2=(hi-o)/d;if(a>bb2)std::swap(a,bb2);
            tmin=std::max(tmin,a);tmax=std::min(tmax,bb2);return tmin<=tmax;
        };
        if(!slab(cam.x,dx,x0,x1)||!slab(cam.y,dy,y0,y1)||!slab(cam.z,dz,z0,z1))continue;
        if(tmin<best){best=tmin;bi=(int)i;bb=(int)j;}
    }
    int li=-1;
    for(size_t j=0;j<loose_beds_.size();j++){
        auto &b=loose_beds_[j];
        float x0=b.x-15,x1=b.x+15,y0=b.y-28,y1=b.y+28,z0=-1,z1=7,tmin=0,tmax=reach;
        auto slab=[&](float o,float d,float lo,float hi)->bool{
            if(std::fabs(d)<1e-6f)return o>=lo&&o<=hi;
            float a=(lo-o)/d,b2=(hi-o)/d;if(a>b2)std::swap(a,b2);tmin=std::max(tmin,a);tmax=std::min(tmax,b2);return tmin<=tmax;
        };
        if(!slab(cam.x,dx,x0,x1)||!slab(cam.y,dy,y0,y1)||!slab(cam.z,dz,z0,z1))continue;
        if(tmin<best){best=tmin;li=(int)j;bi=-1;}
    }
    if(li>=0){loose_beds_.erase(loose_beds_.begin()+li);out.hit=true;out.broken=true;out.item=ITEM_BEDROLL;return out;}
    if(bi<0)return out;
    out.hit=true;out.broken=true;out.item=ITEM_BEDROLL;
    auto &beds=list_[bi].beds;beds.erase(beds.begin()+bb);
    return out;
}
bool SettlementSystem::plant_at(int tx,int ty,int kind){
    for(auto &s:list_)for(auto &f:s.fields)if(f.tx==tx&&f.ty==ty){
        if(f.kind>=0)return false;f.kind=kind;f.age=0;return true;
    }
    return false;
}
bool SettlementSystem::harvest_at(int tx,int ty,int&kind){
    for(auto &s:list_)for(auto &f:s.fields)if(f.tx==tx&&f.ty==ty){
        if(f.kind<0||f.age<180.0f)return false;kind=f.kind;f.kind=-1;f.age=0;return true;
    }
    return false;
}
int SettlementSystem::nearest(float x,float y) const {
    int best=-1;float bd=1e30f;for(size_t i=0;i<list_.size();i++){float d=std::hypot(x-list_[i].x,y-list_[i].y);if(d<bd){bd=d;best=(int)i;}}return best;
}
const Settlement* SettlementSystem::get(int i) const {if(i<0||i>=(int)list_.size())return nullptr;return &list_[i];}
Settlement* SettlementSystem::get_mut(int i){if(i<0||i>=(int)list_.size())return nullptr;return &list_[i];}
static void crop(std::vector<SceneTri>&out,float x,float y,int kind,float growth,const SettlementCamera&cam,int W,int H){
    // Use the same Blender-authored wild-plant voxels as the wilderness.
    float s=0.42f+0.57f*std::clamp(growth,0.0f,1.0f);
    const float V=3.0f*s;
    for(int i=0;i<PLANT_VOXEL_COUNT;i++){
        const PlantVoxelAsset &v=PLANT_VOXELS[i];
        if((int)v.kind!=kind)continue;
        uint8_t fm=plant_face_masks()[i];
        if(fm)addBox(out,x+v.x*V,y+v.y*V,0.25f+v.z*V,V,V,V,v.r,v.g,v.b,cam,W,H,fm);
    }
}

void SettlementSystem::collect(int W,int H,const SettlementCamera&cam,float px,float py,float now,SDL_Texture*soilTex,std::vector<SceneTri>&out) const {
    for(auto &s:list_){
        if(std::hypot(s.x-px,s.y-py)>13000.0f)continue;
        // Tilled field ground + crop stages.  Fields behind or far outside the
        // view do not contribute hundreds of tiny voxel triangles.
        float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
        float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw;
        for(auto &f:s.fields){
            float x=f.tx*TS+16,y=f.ty*TS+16;
            float dx=x-cam.x,dy=y-cam.y,fdepth=fx*dx+fy*dy+fz*(0.0f-cam.z);
            float fside=rx*dx+ry*dy;
            if(fdepth<-48.0f)continue;
            if(fdepth>0.0f&&std::fabs(fside)>fdepth*1.05f+42.0f)continue;
            float dist=std::sqrt(dx*dx+dy*dy);
            if(dist>9000.0f)continue;
            if(f.type==1)continue;
            if(f.tilled){
                addBox(out,x,y,0,30,0.24f,30,64,42,28,cam,W,H);
                soil_top(out,x,y,0.25f,30,30,soilTex,cam,W,H);
                if(f.kind>=0&&dist<1800.0f){float age=std::min(180.0f,f.age),stage=age/60.0f;
                crop(out,x,y,f.kind,stage,cam,W,H);}
            }
        }
        // The same Blender-authored campfire used by the placeable campfire.
        if(s.campfire)for(int i=0;i<STATION_VOXEL_COUNT;i++){
            const StationVoxel &v=STATION_VOXELS[i];
            if(v.kind!=3)continue;
            float zz=v.z*7.0f;Uint8 rr=v.r,gg=v.g,bb=v.b;
            if(v.r>200&&v.g>55&&v.b<180){
                float flick=.5f+.5f*std::sin(now*10.0f+s.x*.01f+v.x*.7f+v.y*.5f);
                zz+=(flick-.5f)*2.2f;gg=(Uint8)std::min(255,(int)(gg+flick*25));
            }
            addBox(out,s.x+v.x*4.0f,s.y+v.y*4.0f,zz,4,7,4,rr,gg,bb,cam,W,H);
        }
        if(s.smoke>0.0f){
            for(int i=0;i<8;i++){
                float t=std::fmod(now*10.0f+i*1.7f,8.0f);
                float zz=42.0f+t*13.0f;
                float off=std::sin(now*1.3f+i)*7.0f;
                addBox(out,s.x+off,s.y+4.0f+(i%3-1)*5.0f,zz,10.0f+i*1.4f,10.0f+i*1.4f,10.0f+i*1.4f,(Uint8)(110+i*7),(Uint8)(110+i*7),(Uint8)(116+i*7),cam,W,H);
            }
        }
        // bedrolls: white blanket, dark mat, pillow
        auto draw_bed=[&](const SettlementBed &bed){
            addBox(out,bed.x,bed.y,0,26,2.0f,52,206,202,190,cam,W,H);
            addBox(out,bed.x,bed.y,2,22,1.2f,46,160,154,142,cam,W,H);
            addBox(out,bed.x,bed.y+22,2.5f,20,3,10,224,220,206,cam,W,H);
            addBox(out,bed.x,bed.y-20,2.2f,24,2,5,116,86,58,cam,W,H);
        };
        for(auto &bed:s.beds)draw_bed(bed);
    }
    for(auto &bed:loose_beds_){
        float x=bed.x,y=bed.y;
        if(std::hypot(x-px,y-py)>9000.0f)continue;
        addBox(out,x,y,0,26,2.0f,52,206,202,190,cam,W,H);
        addBox(out,x,y,2,22,1.2f,46,160,154,142,cam,W,H);
        addBox(out,x,y+22,2.5f,20,3,10,224,220,206,cam,W,H);
        addBox(out,x,y-20,2.2f,24,2,5,116,86,58,cam,W,H);
    }
}

#include "saveio.hpp"
void SettlementSystem::save(std::ostream&o) const{
    wpod(o,gunpowder_known_);
    wpod(o,(uint32_t)list_.size());
    for(auto&s:list_){
        wpod(o,s.x);wpod(o,s.y);wpod(o,s.clear_radius);wpod(o,s.ring);wpod(o,s.people);wpod(o,s.teepees);
        wpod(o,s.food_kind);wpod(o,s.leaf_kind);wpod(o,s.campfire);wpod(o,s.conflict);wpod(o,s.conquered);wpod(o,s.smoke);wstr(o,s.name);wpod(o,s.food);for(int j=0;j<8;j++)wpod(o,s.jobs[j]);
        wpod(o,(uint32_t)s.field_owner.size());for(int v:s.field_owner)wpod(o,v);
        wpod(o,(uint32_t)s.beds.size());for(auto&b:s.beds){wpod(o,b.x);wpod(o,b.y);wpod(o,b.occupied);}
        wpod(o,(uint32_t)s.fields.size());for(auto&f:s.fields){wpod(o,f.tx);wpod(o,f.ty);wpod(o,f.kind);wpod(o,f.span);wpod(o,f.age);wpod(o,f.group);wpod(o,f.target_kind);wpod(o,f.active);wpod(o,f.type);wpod(o,f.tilled);}
        for(int j=0;j<22;j++){wpod(o,s.crop_strains[j].count);for(int k=0;k<3;k++){wpod(o,s.crop_strains[j].targets[k]);wpod(o,s.crop_strains[j].progress[k]);}}
        wpod(o,s.known_styles);wpod(o,s.explosiveness);
    }
    wpod(o,(uint32_t)loose_beds_.size());for(auto&b:loose_beds_){wpod(o,b.x);wpod(o,b.y);wpod(o,b.occupied);}
}
void SettlementSystem::load(std::istream&i){
    list_.clear();loose_beds_.clear();rpod(i,gunpowder_known_);uint32_t n=0;rpod(i,n);
    for(uint32_t k=0;k<n;k++){
        Settlement s;rpod(i,s.x);rpod(i,s.y);rpod(i,s.clear_radius);rpod(i,s.ring);rpod(i,s.people);rpod(i,s.teepees);
        rpod(i,s.food_kind);rpod(i,s.leaf_kind);rpod(i,s.campfire);rpod(i,s.conflict);rpod(i,s.conquered);rpod(i,s.smoke);s.name=rstr(i);rpod(i,s.food);for(int j=0;j<8;j++)rpod(i,s.jobs[j]);
        uint32_t m=0;rpod(i,m);s.field_owner.resize(m);for(uint32_t j=0;j<m;j++)rpod(i,s.field_owner[j]);
        rpod(i,m);s.beds.resize(m);for(uint32_t j=0;j<m;j++){rpod(i,s.beds[j].x);rpod(i,s.beds[j].y);rpod(i,s.beds[j].occupied);}
        rpod(i,m);s.fields.resize(m);for(uint32_t j=0;j<m;j++){rpod(i,s.fields[j].tx);rpod(i,s.fields[j].ty);rpod(i,s.fields[j].kind);rpod(i,s.fields[j].span);rpod(i,s.fields[j].age);rpod(i,s.fields[j].group);rpod(i,s.fields[j].target_kind);rpod(i,s.fields[j].active);rpod(i,s.fields[j].type);rpod(i,s.fields[j].tilled);}
        for(int j=0;j<22;j++){rpod(i,s.crop_strains[j].count);for(int k=0;k<3;k++){rpod(i,s.crop_strains[j].targets[k]);rpod(i,s.crop_strains[j].progress[k]);}}
        rpod(i,s.known_styles);rpod(i,s.explosiveness);
        list_.push_back(s);
    }
    rpod(i,n);loose_beds_.resize(n);for(uint32_t j=0;j<n;j++){rpod(i,loose_beds_[j].x);rpod(i,loose_beds_[j].y);rpod(i,loose_beds_[j].occupied);}
}
