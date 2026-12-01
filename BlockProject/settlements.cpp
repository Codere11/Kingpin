#include "settlements.hpp"
#include "biomes.hpp"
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
        auto pj=[&](float wx,float wy,float wz,float&sx,float&sy,float&dd){float dx=wx-cam.x,dy=wy-cam.y,dz=wz-cam.z;dd=fx*dx+fy*dy+fz*dz;if(dd<4)return false;float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;sx=W*.5f+f*xx/dd;sy=H*.5f-f*yy/dd;return true;};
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
    // Four starter camps, based on native.py's starter-camp rules.  Each is
    // rejected if it would crowd another camp.
    for(int i=0;i<4;i++){
        bool placed=false;
        for(int attempt=0;attempt<80&&!placed;attempt++){
            uint32_t h=h32((uint32_t)i,(uint32_t)attempt*7919u+0xB10C5u,(uint32_t)seed_);
            float ang=rr(h)*6.2831853f;
            float dist=18000.0f+rr(h*1664525u+1013904223u)*37000.0f;
            float x=std::cos(ang)*dist,y=std::sin(ang)*dist;
            float limit=bp_coast_at(y,seed_,0,0)-1200.0f;
            if(x>limit)x=limit-1000.0f;
            bool clear=true;for(auto &o:list_)if(std::hypot(x-o.x,y-o.y)<12000.0f)clear=false;
            if(clear){list_.push_back(make_starter(i,x,y));placed=true;}
        }
        if(!placed)list_.push_back(make_starter(i,(i-1)*18000.0f,-30000.0f));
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
    for(auto &s:list_)if(std::hypot(x-s.x,y-s.y)<s.clear_radius)return true;return false;
}
int SettlementSystem::nearest(float x,float y) const {
    int best=-1;float bd=1e30f;for(size_t i=0;i<list_.size();i++){float d=std::hypot(x-list_[i].x,y-list_[i].y);if(d<bd){bd=d;best=(int)i;}}return best;
}
const Settlement* SettlementSystem::get(int i) const {if(i<0||i>=(int)list_.size())return nullptr;return &list_[i];}
static void crop(std::vector<SceneTri>&out,float x,float y,int kind,float stage,const SettlementCamera&cam,int W,int H){
    float s=.35f+stage*.22f;
    Uint8 r=66,g=126,b=50;
    if(kind==0){r=232;g=184;b=54;} else if(kind==1){r=70;g=142;b=58;}
    else if(kind==2){r=52;g=132;b=48;} else if(kind==3){r=146;g=52;b=44;}
    else if(kind==4){r=54;g=138;b=70;} else if(kind==5){r=82;g=138;b=76;}
    else if(kind==8){r=58;g=96;b=52;} else if(kind==9){r=58;g=124;b=58;}
    addBox(out,x,y,0,2*s,28*s,2*s,66,126,50,cam,W,H);
    addBox(out,x,y,25*s,10*s,5*s,10*s,r,g,b,cam,W,H);
}
void SettlementSystem::collect(int W,int H,const SettlementCamera&cam,float px,float py,float now,std::vector<SceneTri>&out) const {
    for(auto &s:list_){
        if(std::hypot(s.x-px,s.y-py)>9000.0f)continue;
        // tilled field ground + crop stages
        for(auto &f:s.fields){
            float x=f.tx*TS+16,y=f.ty*TS+16;
            addBox(out,x,y,0,30,1.2f,30,64,42,28,cam,W,H);
            addBox(out,x,y,0.8f,26,0.7f,3,42,28,18,cam,W,H);
            float age=std::min(180.0f,f.age),stage=age/60.0f;
            crop(out,x,y,f.kind,stage,cam,W,H);
        }
        // fireplace: stones, logs, animated flame
        addBox(out,s.x,s.y,0,34,5,34,86,82,74,cam,W,H);
        for(int i=-2;i<=2;i++)addBox(out,s.x+i*7.0f,s.y,5,8,5,8,96,62,32,cam,W,H);
        float flick=.5f+.5f*std::sin(now*10.0f+s.x*.01f);
        addBox(out,s.x,s.y,6.0f,12,15+flick*8,12,(Uint8)238,(Uint8)(100+flick*80),(Uint8)34,cam,W,H);
        addBox(out,s.x,s.y,10.0f,5,12+flick*10,5,(Uint8)255,(Uint8)(190+flick*50),(Uint8)72,cam,W,H);
        // bedrolls: white blanket, dark mat, pillow
        for(auto &bed:s.beds){
            addBox(out,bed.x,bed.y,0,26,2.0f,52,206,202,190,cam,W,H);
            addBox(out,bed.x,bed.y,2,22,1.2f,46,160,154,142,cam,W,H);
            addBox(out,bed.x,bed.y+22,2.5f,20,3,10,224,220,206,cam,W,H);
            addBox(out,bed.x,bed.y-20,2.2f,24,2,5,116,86,58,cam,W,H);
        }
    }
}
