#include "pigeon.hpp"
#include "pigeon_assets.hpp"
#include "trees.hpp"
#include <cmath>
#include <algorithm>
#include "biomes.hpp"

struct PVertex { float x,y,z; };
static const float PIGEON_SCALE=0.32f;
static const float PIGEON_WING_SPREAD=1.23f;
static const float PIGEON_WING_FLAP=0.58f;
static const int PIGEON_TARGET=18;

static void addTri(std::vector<SceneTri>&out,PVertex a,PVertex b,PVertex c,
                   uint8_t r,uint8_t g,uint8_t bl,const PigeonCamera&cam,int W,int H){
    float f=W*.5f/std::tan(39.f*3.14159265f/180.f);
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
    PVertex p[3]={a,b,c};float sx[3],sy[3],dd[3];
    for(int i=0;i<3;i++){
        float dx=p[i].x-cam.x,dy=p[i].y-cam.y,dz=p[i].z-cam.z;
        dd[i]=fx*dx+fy*dy+fz*dz;if(dd[i]<4.0f)return;
        float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;
        sx[i]=W*.5f+f*xx/dd[i];sy[i]=H*.5f-f*yy/dd[i];
    }
    SceneTri t;t.d=(dd[0]+dd[1]+dd[2])/3.0f;t.r=r;t.g=g;t.b=bl;
    t.x[0]=sx[0];t.y[0]=sy[0];t.x[1]=sx[1];t.y[1]=sy[1];t.x[2]=sx[2];t.y[2]=sy[2];
    out.push_back(t);
}
static PVertex transform_vertex(float lx,float ly,float lz,uint8_t group,
                                float scale,float yaw,float wing_phase,float wing_open){
    float x=lx*scale,y=ly*scale,z=lz*scale;
    if(group==1||group==2){
        float side=(group==1)?1.0f:-1.0f;
        float px=PIGEON_WING_PIVOT[0]*scale;
        float py=side*PIGEON_WING_PIVOT[1]*scale;
        float pz=PIGEON_WING_PIVOT[2]*scale;
        x-=px;y-=py;z-=pz;
        if(wing_open>0.001f){
            // Folded wings swing outward from the shoulder, then flap around
            // the forward axis.  The two sides mirror around the body.
            float spread=-side*PIGEON_WING_SPREAD*wing_open;
            float cs=std::cos(spread),ss=std::sin(spread);
            float x1=x*cs-y*ss,y1=x*ss+y*cs;
            float flap=side*std::sin(wing_phase)*PIGEON_WING_FLAP*wing_open;
            float cf=std::cos(flap),sf=std::sin(flap);
            float y2=y1*cf-z*sf,z2=y1*sf+z*cf;
            x=x1;y=y2;z=z2;
        }
        x+=px;y+=py;z+=pz;
    }
    float c=std::cos(yaw),s=std::sin(yaw);
    return {x*c-y*s,x*s+y*c,z};
}
float PigeonSystem::frand(){rng_=rng_*1664525u+1013904223u;return (rng_&0xFFFFFF)/16777216.0f;}
void PigeonSystem::spawn_flock(float px,float py){
    pigeons_.clear();
    auto perches=trees_.perch_trees(px,py,2200.0f,72);
    if(perches.empty())return;
    int want=std::min(PIGEON_TARGET,(int)perches.size()*2);
    for(int i=0;i<want;i++){
        const TreeSpec&t=perches[(size_t)(frand()*perches.size())%perches.size()];
        Pigeon p;
        p.x=t.x+(frand()-.5f)*10.0f;
        p.y=t.y+(frand()-.5f)*10.0f;
        p.z=trees_.canopy_top(t)+0.3f;
        p.yaw=frand()*6.2831853f;
        p.phase=frand()*6.2831853f;
        p.wait=2.0f+frand()*11.0f;
        p.scale=PIGEON_SCALE*(0.90f+frand()*0.20f);
        p.flying=false;
        pigeons_.push_back(p);
    }
}
void PigeonSystem::update(float px,float py,float dt,float now){
    if(!have_center||std::hypot(px-center_x,py-center_y)>2300.0f){
        center_x=px;center_y=py;have_center=true;spawn_flock(px,py);
    }
    if(pigeons_.empty())return;
    for(auto&p:pigeons_){
        p.phase+=dt*(p.flying?24.0f:2.0f);
        float target_open=p.flying?1.0f:0.0f;
        p.wing_open+=(target_open-p.wing_open)*std::min(1.0f,dt*10.0f);
        if(p.flying){
            p.fly+=dt/std::max(0.35f,p.fly_dur);
            float u=std::clamp(p.fly,0.0f,1.0f);
            float dist=std::hypot(p.to_x-p.from_x,p.to_y-p.from_y);
            float arc=8.0f+dist*0.045f;
            p.x=p.from_x+(p.to_x-p.from_x)*u;
            p.y=p.from_y+(p.to_y-p.from_y)*u;
            p.z=p.from_z+(p.to_z-p.from_z)*u+std::sin(3.14159265f*u)*arc;
            p.yaw=std::atan2(p.to_y-p.from_y,p.to_x-p.from_x);
            if(p.fly>=1.0f){
                p.flying=false;p.x=p.to_x;p.y=p.to_y;p.z=p.to_z;
                p.wait=2.5f+frand()*10.0f;
            }
        }else{
            p.wait-=dt;
            // A tiny perched bob keeps the flock alive without turning the
            // birds into constant animation noise.
            if(p.wait<=0.0f){
                auto perches=trees_.perch_trees(p.x,p.y,1800.0f,56);
                int choice=-1;
                for(int attempt=0;attempt<8&&choice<0;attempt++){
                    int idx=(int)(frand()*perches.size())%std::max(1,(int)perches.size());
                    if(perches.empty())break;
                    if(std::hypot(perches[idx].x-p.x,perches[idx].y-p.y)>110.0f)choice=idx;
                }
                if(choice>=0){
                    const TreeSpec&t=perches[choice];
                    p.from_x=p.x;p.from_y=p.y;p.from_z=p.z;
                    p.to_x=t.x+(frand()-.5f)*8.0f;
                    p.to_y=t.y+(frand()-.5f)*8.0f;
                    p.to_z=trees_.canopy_top(t)+0.3f;
                    p.fly=0.0f;
                    p.fly_dur=std::clamp(std::hypot(p.to_x-p.from_x,p.to_y-p.from_y)/280.0f,0.8f,3.4f);
                    p.flying=true;
                    p.phase=frand()*6.2831853f;
                }else p.wait=2.0f;
            }
        }
    }
}
void PigeonSystem::collect(int W,int H,const PigeonCamera&cam,float px,float py,std::vector<SceneTri>&out) const{
    for(const auto&p:pigeons_){
        if(std::hypot(p.x-px,p.y-py)>3000.0f)continue;
        float bob=p.flying?std::sin(p.phase*0.5f)*0.18f:std::sin(p.phase)*0.04f;
        for(int i=0;i<PIGEON_TRIANGLE_COUNT;i++){
            const PigeonTriangle&t=PIGEON_TRIANGLES[i];
            PVertex a=transform_vertex(t.ax,t.ay,t.az,t.group,p.scale,p.yaw,p.phase,p.wing_open);
            PVertex b=transform_vertex(t.bx,t.by,t.bz,t.group,p.scale,p.yaw,p.phase,p.wing_open);
            PVertex c=transform_vertex(t.cx,t.cy,t.cz,t.group,p.scale,p.yaw,p.phase,p.wing_open);
            a.x+=p.x;a.y+=p.y;a.z+=p.z+bob;
            b.x+=p.x;b.y+=p.y;b.z+=p.z+bob;
            c.x+=p.x;c.y+=p.y;c.z+=p.z+bob;
            addTri(out,a,b,c,t.r,t.g,t.b,cam,W,H);
        }
    }
}
