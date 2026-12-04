#include "horse.hpp"
#include "horse_assets.hpp"
#include "saveio.hpp"
#include <cmath>
#include <algorithm>

static const float HORSE_SPEED=30.0f;
static const float HORSE_WAYPOINTS[4][2]={{175,-65},{235,-40},{225,15},{165,-10}};

struct HVec { float x,y,z; };
static HVec vadd(HVec a,HVec b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
static HVec vmul(HVec a,float s){return {a.x*s,a.y*s,a.z*s};}

static void addHorseTri(std::vector<SceneTri>&out,const HVec&a,const HVec&b,const HVec&c,
                        Uint8 r,Uint8 g,Uint8 bl,const HorseCamera&cam,int W,int H){
    float f=W*.5f/std::tan(39.f*3.14159265f/180.f);
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
    HVec p[3]={a,b,c};float sx[3],sy[3],dd[3];
    for(int i=0;i<3;i++){
        float dx=p[i].x-cam.x,dy=p[i].y-cam.y,dz=p[i].z-cam.z;
        dd[i]=fx*dx+fy*dy+fz*dz;if(dd[i]<4.0f)return;
        float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;
        sx[i]=W*.5f+f*xx/dd[i];sy[i]=H*.5f-f*yy/dd[i];
    }
    SceneTri t;t.d=(dd[0]+dd[1]+dd[2])/3.0f;t.r=r;t.g=g;t.b=bl;
    t.x[0]=sx[0];t.y[0]=sy[0];t.x[1]=sx[1];t.y[1]=sy[1];t.x[2]=sx[2];t.y[2]=sy[2];out.push_back(t);
}

static HVec rotZ(HVec p,float a){float c=std::cos(a),s=std::sin(a);return {p.x*c-p.y*s,p.x*s+p.y*c,p.z};}

static void addHorseBox(std::vector<SceneTri>&out,const HorseBox&b,float gait,float yaw,float hx,float hy,
                        const HorseCamera&cam,int W,int H){
    HVec center{b.x,b.y,b.z};
    float leg=0.0f;
    if(b.group>0){
        const float* p=HORSE_LEG_PIVOTS[b.group];
        // rotate the whole leg as one connected chain around its hip
        float off=(b.group==2||b.group==3)?3.14159265f:0.0f;
        leg=std::sin(gait+off)*0.34f;
        float dx=center.x-p[0],dz=center.z-p[2];
        float c=std::cos(leg),s=std::sin(leg);
        center.x=p[0]+dx*c+dz*s;
        center.z=p[2]-dx*s+dz*c;
    }
    // local axes after leg swing, then horse yaw
    HVec ax{std::cos(leg),0,-std::sin(leg)};
    HVec ay{0,1,0};
    HVec az{std::sin(leg),0,std::cos(leg)};
    ax=rotZ(ax,yaw);ay=rotZ(ay,yaw);az=rotZ(az,yaw);
    center=rotZ(center,yaw);
    HVec origin{hx+center.x,hy+center.y,center.z};
    float hw=b.w*.5f;       // X length
    float hd=b.d*.5f;       // Y width/depth
    float hh=b.h*.5f;       // Z height
    HVec corners[8];
    int n=0;
    for(int sx=-1;sx<=1;sx+=2)for(int sy=-1;sy<=1;sy+=2)for(int sz=-1;sz<=1;sz+=2){
        corners[n++]=vadd(origin,vadd(vmul(ax,sx*hw*.5f),vadd(vmul(ay,sy*hd*.5f),vmul(az,sz*hh*.5f))));
    }
    // corners correspond to sx,sy,sz bits (x bit fastest)
    auto V=[&](int sx,int sy,int sz)->HVec{
        int ix=sx>0?1:0,iy=sy>0?1:0,iz=sz>0?1:0;
        return corners[ix*4+iy*2+iz];
    };
    auto face=[&](HVec a,HVec b,HVec c,HVec d,Uint8 r,Uint8 g,Uint8 bl){
        addHorseTri(out,a,b,c,r,g,bl,cam,W,H);addHorseTri(out,a,c,d,r,g,bl,cam,W,H);
    };
    Uint8 r=b.r,g=b.g,bl=b.b;
    face(V(-1,-1,1),V(1,-1,1),V(1,1,1),V(-1,1,1),r,g,bl);
    face(V(-1,-1,-1),V(-1,1,-1),V(1,1,-1),V(1,-1,-1),r/2,g/2,bl/2);
    face(V(-1,-1,-1),V(1,-1,-1),V(1,-1,1),V(-1,-1,1),r*7/10,g*7/10,bl*7/10);
    face(V(1,1,-1),V(-1,1,-1),V(-1,1,1),V(1,1,1),r*7/10,g*7/10,bl*7/10);
    face(V(-1,1,-1),V(-1,-1,-1),V(-1,-1,1),V(-1,1,1),r*6/10,g*6/10,bl*6/10);
    face(V(1,-1,-1),V(1,1,-1),V(1,1,1),V(1,-1,1),r*8/10,g*8/10,bl*8/10);
}

HorseSystem::HorseSystem(){horse_.x=HORSE_WAYPOINTS[0][0];horse_.y=HORSE_WAYPOINTS[0][1];horse_.yaw=0;}
void HorseSystem::update(float dt){
    Horse&h=horse_;
    if(h.wait>0.0f){h.wait=std::max(0.0f,h.wait-dt);h.moving=false;return;}
    int wi=h.waypoint%4;
    float tx=HORSE_WAYPOINTS[wi][0],ty=HORSE_WAYPOINTS[wi][1];
    float dx=tx-h.x,dy=ty-h.y,d=std::sqrt(dx*dx+dy*dy);
    if(d<8.0f){h.wait=1.4f;h.waypoint=(h.waypoint+1)%4;h.moving=false;return;}
    if(d>0.001f){h.x+=dx/d*HORSE_SPEED*dt;h.y+=dy/d*HORSE_SPEED*dt;h.yaw=std::atan2(dy,dx);}
    h.phase+=dt*7.0f;h.moving=true;
}
void HorseSystem::collect(int W,int H,const HorseCamera&cam,float px,float py,std::vector<SceneTri>&out) const{
    if(std::hypot(horse_.x-px,horse_.y-py)>4200.0f)return;
    float gait=horse_.phase;
    for(int i=0;i<HORSE_BOX_COUNT;i++)addHorseBox(out,HORSE_BOXES[i],gait,horse_.yaw,horse_.x,horse_.y,cam,W,H);
}
void HorseSystem::save(std::ostream&o) const{wpod(o,horse_.x);wpod(o,horse_.y);wpod(o,horse_.yaw);wpod(o,horse_.phase);wpod(o,horse_.wait);wpod(o,horse_.waypoint);wpod(o,horse_.moving);}
void HorseSystem::load(std::istream&i){rpod(i,horse_.x);rpod(i,horse_.y);rpod(i,horse_.yaw);rpod(i,horse_.phase);rpod(i,horse_.wait);rpod(i,horse_.waypoint);rpod(i,horse_.moving);}
