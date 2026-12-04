#include "horse.hpp"
#include "horse_assets.hpp"
#include "saveio.hpp"
#include "biomes.hpp"
#include <cmath>
#include <algorithm>

static const float HORSE_SPEED=30.0f;
// The Blender cuboids are authored at roughly 200 units tall.  Half-size
// puts the horse at a believable in-world scale (~1.7 player heights).
static const float HORSE_SCALE=0.55f;
// All four waypoints are west of the shoreline, on the warm coastal land.
static const float HORSE_WAYPOINTS[4][2]={{-160,-60},{-220,-30},{-210,30},{-150,0}};

struct HVec { float x,y,z; };

static HVec leg_transform(HVec p,float yaw,float gait,uint8_t group){
    p.x*=HORSE_SCALE;p.y*=HORSE_SCALE;p.z*=HORSE_SCALE;
    // Rotate the EXACT exported vertex around the same hip pivot that Blender
    // uses.  The whole leg group shares one pivot, so no triangle can detach.
    if(group>0){
        const float* piv=HORSE_LEG_PIVOTS[group];
        float px=piv[0]*HORSE_SCALE,pz=piv[2]*HORSE_SCALE;
        float off=(group==2||group==3)?3.14159265f:0.0f;
        float a=std::sin(gait+off)*0.34f;
        float dx=p.x-px,dz=p.z-pz;
        float c=std::cos(a),s=std::sin(a);
        p.x=px+dx*c+dz*s;
        p.z=pz-dx*s+dz*c;
    }
    // Rotate the complete horse to its facing direction.
    float c=std::cos(yaw),s=std::sin(yaw);
    return {p.x*c-p.y*s,p.x*s+p.y*c,p.z};
}

static void addTri(std::vector<SceneTri>&out,HVec a,HVec b,HVec c,uint8_t r,uint8_t g,uint8_t bl,
                   const HorseCamera&cam,int W,int H){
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

HorseSystem::HorseSystem(){horse_.x=HORSE_WAYPOINTS[0][0];horse_.y=HORSE_WAYPOINTS[0][1];horse_.yaw=0;}
void HorseSystem::update(float dt){
    Horse&h=horse_;
    // Apply the shoreline rule even before the first movement tick, so an
    // existing save with the horse near the water is corrected immediately.
    float shore=bp_coast_at(h.y,20240501,0,0)-45.0f;
    if(h.x>shore)h.x=shore;
    if(h.wait>0.0f){h.wait=std::max(0.0f,h.wait-dt);h.moving=false;return;}
    int wi=h.waypoint%4;
    float tx=HORSE_WAYPOINTS[wi][0],ty=HORSE_WAYPOINTS[wi][1];
    float dx=tx-h.x,dy=ty-h.y,d=std::sqrt(dx*dx+dy*dy);
    if(d<8.0f){h.wait=1.4f;h.waypoint=(h.waypoint+1)%4;h.moving=false;return;}
    if(d>0.001f){h.x+=dx/d*HORSE_SPEED*dt;h.y+=dy/d*HORSE_SPEED*dt;h.yaw=std::atan2(dy,dx);}
    // The horse stays on the land side of the shoreline.  This is the same
    // coast function that keeps the player out of the ocean.
    float coast=bp_coast_at(h.y,20240501,0,0)-45.0f;
    if(h.x>coast)h.x=coast;
    h.phase+=dt*7.0f;h.moving=true;
}
void HorseSystem::collect(int W,int H,const HorseCamera&cam,float px,float py,std::vector<SceneTri>&out) const{
    if(std::hypot(horse_.x-px,horse_.y-py)>4200.0f)return;
    float gait=horse_.phase;
    for(int i=0;i<HORSE_TRIANGLE_COUNT;i++){
        const HorseTriangle&t=HORSE_TRIANGLES[i];
        HVec a=leg_transform({t.ax,t.ay,t.az},horse_.yaw,gait,t.group);
        HVec b=leg_transform({t.bx,t.by,t.bz},horse_.yaw,gait,t.group);
        HVec c=leg_transform({t.cx,t.cy,t.cz},horse_.yaw,gait,t.group);
        a.x+=horse_.x;a.y+=horse_.y;b.x+=horse_.x;b.y+=horse_.y;c.x+=horse_.x;c.y+=horse_.y;
        addTri(out,a,b,c,t.r,t.g,t.b,cam,W,H);
    }
}
void HorseSystem::save(std::ostream&o) const{wpod(o,horse_.x);wpod(o,horse_.y);wpod(o,horse_.yaw);wpod(o,horse_.phase);wpod(o,horse_.wait);wpod(o,horse_.waypoint);wpod(o,horse_.moving);}
void HorseSystem::load(std::istream&i){rpod(i,horse_.x);rpod(i,horse_.y);rpod(i,horse_.yaw);rpod(i,horse_.phase);rpod(i,horse_.wait);rpod(i,horse_.waypoint);rpod(i,horse_.moving);}
