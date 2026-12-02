#include "settlements.hpp"
#include "biomes.hpp"
#include "plants_assets.hpp"
#include "stations_assets.hpp"
#include <cmath>
#include <algorithm>
#include <cstdint>
static const float TS=32.0f, CLEAR=90.0f*TS;
static uint32_t h32(uint32_t x,uint32_t y,uint32_t s){uint32_t h=x*73856093u^y*19349663u^s*2654435761u;h=(h^(h>>13))*1274126177u;return h^(h>>16);}
static float rr(uint32_t h){return (h&0xFFFFFF)/16777216.0f;}
static void addBox(std::vector<SceneTri>&out,float x,float y,float z,float w,float h,float d,
                   Uint8 r,Uint8 g,Uint8 b,const SettlementCamera&cam,int W,int H){
    float x0=x-w/2,x1=x+w/2,y0=y-d/2,y1=y+d/2,z0=z,z1=z+h;
    auto face=[&](float ax,float ay,float az,float bx,float by,float bz,float cx,float cy,float cz,float dx,float dy,float dz,Uint8 cr,Uint8 cg,Uint8 cb){
        float f=W*.5f/std::tan(39.f*3.14159265f/180.f),cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
        float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
        auto pj=[&](float wx,float wy,float wz,float&sx,float&sy,float&dd){float dx=wx-cam.x,dy=wy-cam.y,dz=wz-cam.z;dd=fx*dx+fy*dy+fz*dz;if(dd<0.25f)return false;float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;sx=W*.5f+f*xx/dd;sy=H*.5f-f*yy/dd;return true;};
        float sx[4],sy[4],dd[4];if(!pj(ax,ay,az,sx[0],sy[0],dd[0])||!pj(bx,by,bz,sx[1],sy[1],dd[1])||!pj(cx,cy,cz,sx[2],sy[2],dd[2])||!pj(dx,dy,dz,sx[3],sy[3],dd[3]))return;
        SceneTri t;t.d=dd[0];t.r=cr;t.g=cg;t.b=cb;t.x[0]=sx[0];t.y[0]=sy[0];t.x[1]=sx[1];t.y[1]=sy[1];t.x[2]=sx[2];t.y[2]=sy[2];out.push_back(t);
        SceneTri u;u.d=dd[0];u.r=cr;u.g=cg;u.b=cb;u.x[0]=sx[0];u.y[0]=sy[0];u.x[1]=sx[2];u.y[1]=sy[2];u.x[2]=sx[3];u.y[2]=sy[3];out.push_back(u);
    };
    face(x0,y0,z1,x1,y0,z1,x1,y1,z1,x0,y1,z1,r,g,b);
    face(x0,y0,z0,x0,y1,z0,x1,y1,z0,x1,y0,z0,r/2,g/2,b/2);
    face(x0,y0,z0,x1,y0,z0,x1,y0,z1,x0,y0,z1,r*7/10,g*7/10,b*7/10);
    face(x1,y1,z0,x0,y1,z0,x0,y1,z1,x1,y1,z1,r*7/10,g*7/10,b*7/10);
    face(x0,y1,z0,x0,y0,z0,x0,y0,z1,x0,y1,z1,r*6/10,g*6/10,b*6/10);
    face(x1,y0,z0,x1,y1,z0,x1,y1,z1,x1,y0,z1,r*8/10,g*8/10,b*8/10);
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
    else {s.food_kind=0;s.leaf_kind=1;}
    float chord=7.0f*TS;
    s.ring=std::max(8.0f,chord/(2.0f*std::sin(3.14159265f/s.teepees))/TS);
    for(int i=0;i<s.teepees;i++){
        float a=i*6.2831853f/s.teepees;
        SettlementBed bed;bed.x=s.x+std::cos(a)*s.ring*TS;bed.y=s.y+std::sin(a)*s.ring*TS;
        s.beds.push_back(bed);
    }
    int n_leaf=1+(int)(h*5u%2u);
    float field_ring=(s.ring+7.0f)*TS;
    static const float fa[3]={2.0943951f,3.14159265f,4.1887902f};
    for(int i=0;i<3;i++){int tx=(int)std::floor((s.x+std::cos(fa[i])*field_ring)/TS);int ty=(int)std::floor((s.y+std::sin(fa[i])*field_ring)/TS);
        for(int dx=-2;dx<=2;dx++)for(int dy=-2;dy<=2;dy++)s.fields.push_back({tx+dx,ty+dy,s.food_kind,2,180.0f*(0.5f+rr(h32(tx+dx,ty+dy,h)) *0.55f)});}
    for(int i=0;i<n_leaf;i++){float a=1.5707963f+3.14159265f*i;int tx=(int)std::floor((s.x+std::cos(a)*field_ring)/TS);int ty=(int)std::floor((s.y+std::sin(a)*field_ring)/TS);
        for(int dx=-1;dx<=1;dx++)for(int dy=-1;dy<=1;dy++)s.fields.push_back({tx+dx,ty+dy,s.leaf_kind,1,180.0f*(0.5f+rr(h32(tx+dx,ty+dy,h+7)) *0.55f)});}
    float maxr=TS;
    for(auto &bed:s.beds)maxr=std::max(maxr,std::hypot(bed.x-s.x,bed.y-s.y)+TS/2);
    for(auto &f:s.fields)maxr=std::max(maxr,std::hypot(f.tx*TS+16-s.x,f.ty*TS+16-s.y)+f.span*TS);
    s.clear_radius=maxr+CLEAR;
    return s;
}
void SettlementSystem::update(float dt){for(auto &s:list_)for(auto &f:s.fields)f.age+=dt;}
bool SettlementSystem::blocked(float x,float y) const {
    for(auto &s:list_){
        float dx=x-s.x,dy=y-s.y;if(std::fabs(dx)>s.clear_radius||std::fabs(dy)>s.clear_radius)continue;
        if(dx*dx+dy*dy<s.clear_radius*s.clear_radius)return true;
    }
    return false;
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
static void crop(std::vector<SceneTri>&out,float x,float y,int kind,float growth,const SettlementCamera&cam,int W,int H){
    // Use the same Blender-authored wild-plant voxels as the wilderness.
    float s=0.42f+0.57f*std::clamp(growth,0.0f,1.0f);
    const float V=3.0f*s;
    for(int i=0;i<PLANT_VOXEL_COUNT;i++){
        const PlantVoxelAsset &v=PLANT_VOXELS[i];
        if((int)v.kind!=kind)continue;
        addBox(out,x+v.x*V,y+v.y*V,v.z*V,V,V,V,v.r,v.g,v.b,cam,W,H);
    }
}

void SettlementSystem::collect(int W,int H,const SettlementCamera&cam,float px,float py,float now,std::vector<SceneTri>&out) const {
    for(auto &s:list_){
        if(std::hypot(s.x-px,s.y-py)>9000.0f)continue;
        // tilled field ground + crop stages
        for(auto &f:s.fields){
            float x=f.tx*TS+16,y=f.ty*TS+16;
            addBox(out,x,y,0,30,0.08f,30,64,42,28,cam,W,H);
            addBox(out,x,y,0.04f,26,0.03f,3,42,28,18,cam,W,H);
            if(f.kind>=0){float age=std::min(180.0f,f.age),stage=age/60.0f;
            crop(out,x,y,f.kind,stage,cam,W,H);}
        }
        // The same Blender-authored campfire used by the placeable campfire.
        for(int i=0;i<STATION_VOXEL_COUNT;i++){
            const StationVoxel &v=STATION_VOXELS[i];
            if(v.kind!=3)continue;
            float zz=v.z*7.0f;Uint8 rr=v.r,gg=v.g,bb=v.b;
            if(v.r>200&&v.g>55&&v.b<180){
                float flick=.5f+.5f*std::sin(now*10.0f+s.x*.01f+v.x*.7f+v.y*.5f);
                zz+=(flick-.5f)*2.2f;gg=(Uint8)std::min(255,(int)(gg+flick*25));
            }
            addBox(out,s.x+v.x*4.0f,s.y+v.y*4.0f,zz,4,7,4,rr,gg,bb,cam,W,H);
        }
        // bedrolls: white blanket, dark mat, pillow
        for(auto &bed:s.beds){
            addBox(out,bed.x,bed.y,0,26,2.0f,52,206,202,190,cam,W,H);
            addBox(out,bed.x,bed.y,2,22,1.2f,46,160,154,142,cam,W,H);
            addBox(out,bed.x,bed.y+22,2.5f,20,3,10,224,220,206,cam,W,H);
            addBox(out,bed.x,bed.y-20,2.2f,24,2,5,116,86,58,cam,W,H);
        }
    }
}
