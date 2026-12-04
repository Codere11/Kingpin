#include "horse.hpp"
#include "horse_assets.hpp"
#include "saveio.hpp"
#include "biomes.hpp"
#include <cmath>
#include <algorithm>

static const float HORSE_SPEED=30.0f;
static const float HORSE_RIDE_SPEED=700.0f;
static const float HORSE_SPRINT_SPEED=1400.0f;
static const float HORSE_SCALE=0.55f;
// local offsets around each horse's home; keeps herds loosely together
static const float HORSE_WAYPOINTS[4][2]={{-45,-35},{55,-20},{45,55},{-25,40}};

struct HVec { float x,y,z; };
static uint32_t hh(uint32_t x,uint32_t y,uint32_t s){uint32_t h=x*374761393u+y*668265263u+s*1013904223u;h=(h^(h>>13))*1274126177u;return h^(h>>16);}
static float hf(uint32_t h){return (h&0xFFFFFF)/16777216.0f;}
static bool horse_land(float x,float y,uint32_t seed){
    GroundSample gs;bp_ground_sample(x,y,(int)seed,0,0,0,&gs);
    return gs.biome>=0 && x < bp_coast_at(y,(int)seed,0,0)-55.0f;
}

static HVec leg_transform(HVec p,float yaw,float gait,uint8_t group){
    p.x*=HORSE_SCALE;p.y*=HORSE_SCALE;p.z*=HORSE_SCALE;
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

void HorseSystem::add_horse(float x,float y,float home_x,float home_y,float phase_offset,float wait_offset){
    Horse h;h.x=x;h.y=y;h.home_x=home_x;h.home_y=home_y;h.yaw=0;h.phase=phase_offset;h.wait=wait_offset;
    h.waypoint=0;h.moving=false;horses_.push_back(h);
}

HorseSystem::HorseSystem(uint32_t seed):seed_(seed){
    // The original spawn horse stays close to the player's beach spawn.
    float phx=-150,phy=-60;
    if(!horse_land(phx,phy,seed_)){
        for(int i=0;i<12;i++){phx-=180.0f;if(horse_land(phx,phy,seed_))break;}
    }
    add_horse(phx,phy,phx,phy,0.0f,0.2f);

    // A guaranteed small herd nearby, so horses are not too rare.
    if(horse_land(-850,-250,seed_)){
        add_horse(-820,-230,-850,-250,1.1f,0.0f);
        add_horse(-875,-220,-850,-250,2.3f,0.8f);
        add_horse(-840,-285,-850,-250,4.1f,1.2f);
    }

    // Deterministic herds on a broad grid.  Roughly one candidate cell in
    // three, each with 2–4 horses: present, but not a horse on every hill.
    const float cell=7000.0f;
    for(int gy=-2;gy<=2;gy++)for(int gx=-2;gx<=2;gx++){
        uint32_t hs=hh((uint32_t)(gx+8),(uint32_t)(gy+8),0x51A7u);
        if((hs%100u)>=30u)continue;
        float cx=gx*cell+(hf(hs*1664525u+1013904223u)-0.5f)*cell*0.55f;
        float cy=gy*cell+(hf(hs*22695477u+1u)-0.5f)*cell*0.55f;
        if(std::hypot(cx+150.0f,cy+60.0f)<700.0f)continue;
        if(!horse_land(cx,cy,seed_))continue;
        int count=2+(int)(hs%3u);
        for(int i=0;i<count;i++){
            float a=hf(hs+ (uint32_t)i*0x9E3779B9u)*6.2831853f;
            float r=40.0f+hf(hs+(uint32_t)i*0x85EBCA6Bu)*100.0f;
            float hx=cx+std::cos(a)*r,hy=cy+std::sin(a)*r;
            if(!horse_land(hx,hy,seed_)){hx=cx;hy=cy;}
            add_horse(hx,hy,cx,cy,hf(hs+(uint32_t)i*0xC2B2AE35u)*6.28f,hf(hs+(uint32_t)i*0x27D4EB2Fu)*1.5f);
        }
    }
}

void HorseSystem::update(float dt){
    for(size_t hi=0;hi<horses_.size();++hi){
        auto&h=horses_[hi];
        if((int)hi==mounted_)continue;
        // Keep every horse west of the shoreline, including loaded saves.
        float shore=bp_coast_at(h.y,(int)seed_,0,0)-55.0f;
        if(h.x>shore)h.x=shore;
        if(h.hitched){
            float dx=h.hitch_x-h.x,dy=h.hitch_y-h.y,d=std::sqrt(dx*dx+dy*dy);
            if(d>22.0f){float st=std::min(d-18.0f,HORSE_SPEED*0.5f*dt);h.x+=dx/d*st;h.y+=dy/d*st;h.yaw=std::atan2(dy,dx);h.phase+=dt*5.0f;h.moving=true;}
            else {h.moving=false;h.phase+=dt*0.8f;}
            float hs=bp_coast_at(h.y,(int)seed_,0,0)-55.0f;if(h.x>hs)h.x=hs;
            continue;
        }
        if(h.wait>0.0f){h.wait=std::max(0.0f,h.wait-dt);h.moving=false;continue;}
        int wi=h.waypoint&3;
        float tx=h.home_x+HORSE_WAYPOINTS[wi][0];
        float ty=h.home_y+HORSE_WAYPOINTS[wi][1];
        float limit=bp_coast_at(ty,(int)seed_,0,0)-55.0f;
        if(tx>limit)tx=limit;
        float dx=tx-h.x,dy=ty-h.y,d=std::sqrt(dx*dx+dy*dy);
        if(d<10.0f){h.wait=1.4f;h.waypoint=(h.waypoint+1)&3;h.moving=false;continue;}
        if(d>0.001f){
            h.x+=dx/d*HORSE_SPEED*dt;h.y+=dy/d*HORSE_SPEED*dt;h.yaw=std::atan2(dy,dx);
            float hs=bp_coast_at(h.y,(int)seed_,0,0)-55.0f;
            if(h.x>hs)h.x=hs;
        }
        h.phase+=dt*7.0f;h.moving=true;
    }
}
int HorseSystem::nearest(float x,float y,float distance) const{
    int best=-1;float bd=distance;
    for(size_t i=0;i<horses_.size();i++){float d=std::hypot(horses_[i].x-x,horses_[i].y-y);if(d<=bd){bd=d;best=(int)i;}}
    return best;
}
void HorseSystem::mount(int index){
    if(index<0||index>=(int)horses_.size())return;
    mounted_=index;horses_[index].wait=0.0f;horses_[index].moving=false;horses_[index].hitched=false;
}
void HorseSystem::dismount(){mounted_=-1;}
bool HorseSystem::hitch_nearest(float post_x,float post_y,float distance){
    int best=-1;float bd=distance;
    for(size_t i=0;i<horses_.size();i++){
        if((int)i==mounted_)continue;
        float d=std::hypot(horses_[i].x-post_x,horses_[i].y-post_y);
        if(d<bd){bd=d;best=(int)i;}
    }
    if(best<0)return false;
    auto&h=horses_[best];h.hitched=true;h.hitch_x=post_x;h.hitch_y=post_y;h.wait=0;h.moving=false;
    return true;
}
bool HorseSystem::mounted_position(float&x,float&y) const{
    if(mounted_<0||mounted_>=(int)horses_.size())return false;
    x=horses_[mounted_].x;y=horses_[mounted_].y;return true;
}
void HorseSystem::ride_move(float forward,float strafe,float yaw,float dt,bool sprint){
    if(mounted_<0||mounted_>=(int)horses_.size())return;
    auto&h=horses_[mounted_];
    float dx=std::cos(yaw)*forward-std::sin(yaw)*strafe;
    float dy=std::sin(yaw)*forward+std::cos(yaw)*strafe;
    float d=std::sqrt(dx*dx+dy*dy);
    if(d>0.001f){
        dx/=d;dy/=d;float speed=sprint?HORSE_SPRINT_SPEED:HORSE_RIDE_SPEED;
        h.x+=dx*speed*dt;h.y+=dy*speed*dt;
        h.yaw=std::atan2(dy,dx);h.phase+=dt*(sprint?20.0f:12.0f);h.moving=true;
    } else h.moving=false;
    float shore=bp_coast_at(h.y,(int)seed_,0,0)-55.0f;
    if(h.x>shore)h.x=shore;
}
static void addRope(std::vector<SceneTri>&out,HVec a,HVec b,const HorseCamera&cam,int W,int H){
    // Thin camera-facing screen ribbon; a rope, not a second character.
    float f=W*.5f/std::tan(39.f*3.14159265f/180.f);
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
    auto P=[&](HVec p,float&sx,float&sy,float&d){float dx=p.x-cam.x,dy=p.y-cam.y,dz=p.z-cam.z;d=fx*dx+fy*dy+fz*dz;if(d<4)return false;float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;sx=W*.5f+f*xx/d;sy=H*.5f-f*yy/d;return true;};
    float ax,ay,ad,bx,by,bd;if(!P(a,ax,ay,ad)||!P(b,bx,by,bd))return;
    float dx=bx-ax,dy=by-ay,len=std::sqrt(dx*dx+dy*dy);if(len<0.01f)return;
    float nx=-dy/len*1.4f,ny=dx/len*1.4f;
    auto emit=[&](float x0,float y0,float x1,float y1,float x2,float y2,float d0,float d1,float d2){
        SceneTri t;t.d=(d0+d1+d2)/3.0f;t.r=78;t.g=54;t.b=34;
        t.x[0]=x0;t.y[0]=y0;t.x[1]=x1;t.y[1]=y1;t.x[2]=x2;t.y[2]=y2;out.push_back(t);
    };
    emit(ax+nx,ay+ny,ax-nx,ay-ny,bx+nx,by+ny,ad,ad,bd);
    emit(ax+nx,ay+ny,bx+nx,by+ny,bx-nx,by-ny,ad,bd,bd);
}
void HorseSystem::collect(int W,int H,const HorseCamera&cam,float px,float py,std::vector<SceneTri>&out) const{
    for(auto&h:horses_){
        if(std::hypot(h.x-px,h.y-py)>9000.0f)continue;
        for(int i=0;i<HORSE_TRIANGLE_COUNT;i++){
            const HorseTriangle&t=HORSE_TRIANGLES[i];
            HVec a=leg_transform({t.ax,t.ay,t.az},h.yaw,h.phase,t.group);
            HVec b=leg_transform({t.bx,t.by,t.bz},h.yaw,h.phase,t.group);
            HVec c=leg_transform({t.cx,t.cy,t.cz},h.yaw,h.phase,t.group);
            a.x+=h.x;a.y+=h.y;b.x+=h.x;b.y+=h.y;c.x+=h.x;c.y+=h.y;
            addTri(out,a,b,c,t.r,t.g,t.b,cam,W,H);
        }
        if(h.hitched){
            float cy=std::cos(h.yaw),sy=std::sin(h.yaw);
            float mx=105.0f*HORSE_SCALE,my=0.0f,mz=165.0f*HORSE_SCALE;
            HVec mouth{h.x+mx*cy-my*sy,h.y+mx*sy+my*cy,mz};
            HVec post{h.hitch_x,h.hitch_y,48.0f};
            addRope(out,mouth,post,cam,W,H);
        }
    }
}
void HorseSystem::save(std::ostream&o) const{
    wpod(o,(uint32_t)horses_.size());
    for(auto&h:horses_){wpod(o,h.x);wpod(o,h.y);wpod(o,h.yaw);wpod(o,h.phase);wpod(o,h.wait);wpod(o,h.home_x);wpod(o,h.home_y);wpod(o,h.waypoint);wpod(o,h.moving);wpod(o,h.hitched);wpod(o,h.hitch_x);wpod(o,h.hitch_y);}
}
void HorseSystem::load(std::istream&i){
    horses_.clear();uint32_t n=0;rpod(i,n);
    for(uint32_t k=0;k<n;k++){
        Horse h;rpod(i,h.x);rpod(i,h.y);rpod(i,h.yaw);rpod(i,h.phase);rpod(i,h.wait);rpod(i,h.home_x);rpod(i,h.home_y);rpod(i,h.waypoint);rpod(i,h.moving);rpod(i,h.hitched);rpod(i,h.hitch_x);rpod(i,h.hitch_y);horses_.push_back(h);
    }
}
