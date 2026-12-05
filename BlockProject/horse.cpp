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
static const float HORSE_GROW_TIME=900.0f; // one full game day
static const float BREED_RADIUS=450.0f;
static const float BREED_TOUCH_DIST=112.0f;
static const float BREED_DURATION=2.4f;
static const float HEAD_TURN_LIMIT=1.30f;
static const float HEAD_PITCH_LIMIT=0.65f;
static float horse_scale_for(bool baby,float age){
    if(!baby)return HORSE_SCALE;
    float t=std::clamp(age/HORSE_GROW_TIME,0.0f,1.0f);
    return HORSE_SCALE*(0.55f+0.45f*t);
}
static float closest_on_segment(float px,float py,float ax,float ay,float bx,float by,float&qx,float&qy){
    float vx=bx-ax,vy=by-ay,len2=vx*vx+vy*vy;
    float t=len2>0.000001f?std::clamp(((px-ax)*vx+(py-ay)*vy)/len2,0.0f,1.0f):0.0f;
    qx=ax+vx*t;qy=ay+vy*t;float dx=px-qx,dy=py-qy;return dx*dx+dy*dy;
}
static float closest_between_segments(float ax,float ay,float bx,float by,float cx,float cy,float dx,float dy,float&pax,float&pay,float&pcx,float&pcy){
    float best=1e30f;
    for(int i=0;i<=24;i++){
        float t=i/24.0f;float px=ax+(bx-ax)*t,py=ay+(by-ay)*t,qx,qy;
        float d=closest_on_segment(px,py,cx,cy,dx,dy,qx,qy);
        if(d<best){best=d;pax=px;pay=py;pcx=qx;pcy=qy;}
        float rx=cx+(dx-cx)*t,ry=cy+(dy-cy)*t,sx,sy;
        d=closest_on_segment(rx,ry,ax,ay,bx,by,sx,sy);
        if(d<best){best=d;pax=sx;pay=sy;pcx=rx;pcy=ry;}
    }
    return std::sqrt(std::max(0.0f,best));
}
// local offsets around each horse's home; keeps herds loosely together
static const float HORSE_WAYPOINTS[4][2]={{-45,-35},{55,-20},{45,55},{-25,40}};

struct HVec { float x,y,z; };
static uint32_t hh(uint32_t x,uint32_t y,uint32_t s){uint32_t h=x*374761393u+y*668265263u+s*1013904223u;h=(h^(h>>13))*1274126177u;return h^(h>>16);}
static float hf(uint32_t h){return (h&0xFFFFFF)/16777216.0f;}
static bool horse_land(float x,float y,uint32_t seed){
    GroundSample gs;bp_ground_sample(x,y,(int)seed,0,0,0,&gs);
    return gs.biome>=0 && x < bp_coast_at(y,(int)seed,0,0)-55.0f;
}

static HVec leg_transform(HVec p,float yaw,float gait,uint8_t group,float scale){
    p.x*=scale;p.y*=scale;p.z*=scale;
    if(group>0){
        const float* piv=HORSE_LEG_PIVOTS[group];
        float px=piv[0]*scale,pz=piv[2]*scale;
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

static HVec head_transform(HVec p,float head_yaw,float head_pitch,float body_yaw,float scale){
    p.x*=scale;p.y*=scale;p.z*=scale;
    float px=HORSE_HEAD_PIVOT[0]*scale,pz=HORSE_HEAD_PIVOT[2]*scale;
    float x=p.x-px,y=p.y,z=p.z-pz;
    float cy=std::cos(head_yaw),sy=std::sin(head_yaw);
    float x1=x*cy-y*sy,y1=x*sy+y*cy;
    float cp=std::cos(head_pitch),sp=std::sin(head_pitch);
    float x2=x1*cp-z*sp,z2=x1*sp+z*cp;
    p.x=x2+px;p.y=y1;p.z=z2+pz;
    float cb=std::cos(body_yaw),sb=std::sin(body_yaw);
    return {p.x*cb-p.y*sb,p.x*sb+p.y*cb,p.z};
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
    if(breed_select_timer_>0.0f){
        breed_select_timer_=std::max(0.0f,breed_select_timer_-dt);
        if(breed_select_timer_<=0.0f)breed_first_=-1;
    }
    // Foals grow gradually over one full day.  Age advances even while they
    // are hitched or waiting beside a post.
    for(auto &h:horses_)if(h.baby){
        h.age+=dt;
        if(h.age>=HORSE_GROW_TIME){h.age=HORSE_GROW_TIME;h.baby=false;}
    }
    // The breeding pair stands face-to-face, walks until their muzzles touch,
    // then produces a foal at their midpoint.
    if(breed_a_>=0&&breed_b_>=0){
        if(breed_a_>=(int)horses_.size()||breed_b_>=(int)horses_.size()||
           !horses_[breed_a_].breeding||!horses_[breed_b_].breeding){
            if(breed_a_>=0&&breed_a_<(int)horses_.size())horses_[breed_a_].breeding=false;
            if(breed_b_>=0&&breed_b_<(int)horses_.size())horses_[breed_b_].breeding=false;
            breed_a_=breed_b_=-1;breed_timer_=0.0f;
        }else{
            Horse&a=horses_[breed_a_];Horse&b=horses_[breed_b_];
            float dx=b.x-a.x,dy=b.y-a.y,d=std::sqrt(dx*dx+dy*dy);
            if(d>BREED_TOUCH_DIST){
                float step=std::min((d-BREED_TOUCH_DIST)*0.5f,90.0f*dt);
                if(d>0.001f){
                    a.x+=dx/d*step;a.y+=dy/d*step;
                    b.x-=dx/d*step;b.y-=dy/d*step;
                    float as=bp_coast_at(a.y,(int)seed_,0,0)-55.0f;if(a.x>as)a.x=as;
                    float bs=bp_coast_at(b.y,(int)seed_,0,0)-55.0f;if(b.x>bs)b.x=bs;
                    a.moving=b.moving=true;
                }
            }else{a.moving=b.moving=false;}
            if(d>0.001f){a.yaw=std::atan2(dy,dx);b.yaw=std::atan2(-dy,-dx);}
            a.hitched=b.hitched=false;
            breed_timer_=std::max(0.0f,breed_timer_-dt);
            if(breed_timer_<=0.0f){
                float mx=(a.x+b.x)*0.5f,my=(a.y+b.y)*0.5f;
                a.breeding=b.breeding=false;
                breed_a_=breed_b_=-1;
                Horse foal;foal.x=mx;foal.y=my;foal.home_x=mx;foal.home_y=my;
                foal.yaw=0.0f;foal.phase=0.0f;foal.wait=0.0f;foal.waypoint=0;
                foal.moving=false;foal.hitched=false;foal.baby=true;foal.age=0.0f;foal.breeding=false;
                horses_.push_back(foal);
            }
        }
    }
    for(size_t hi=0;hi<horses_.size();++hi){
        auto&h=horses_[hi];
        if((int)hi==mounted_)continue;
        if(h.reserved_by>=0)continue;
        if(h.breeding)continue;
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
    // Horse bodies are physical capsules.  Resolve herd overlap after all
    // movement, including hitched and delivery-ridden horses, so two horses
    // cannot occupy the same body space.  Heads remain free to lean together
    // during breeding because the capsule covers only the barrel/legs.
    for(int pass=0;pass<3;pass++){
        for(size_t i=0;i<horses_.size();i++)for(size_t j=i+1;j<horses_.size();j++){
            Horse&a=horses_[i];Horse&b=horses_[j];
            float sa=horse_scale_for(a.baby,a.age)/HORSE_SCALE;
            float sb=horse_scale_for(b.baby,b.age)/HORSE_SCALE;
            float halfa=38.0f*sa,halfb=38.0f*sb;
            float ra=18.0f*sa,rb=18.0f*sb,rsum=ra+rb;
            float fax=std::cos(a.yaw)*halfa,fay=std::sin(a.yaw)*halfa;
            float fbx=std::cos(b.yaw)*halfb,fby=std::sin(b.yaw)*halfb;
            float ax=a.x+fax,ay=a.y+fay,bx=a.x-fax,by=a.y-fay;
            float cx=b.x+fbx,cy=b.y+fby,dx=b.x-fbx,dy=b.y-fby;
            float pax,pay,pcx,pcy;
            float d=closest_between_segments(ax,ay,bx,by,cx,cy,dx,dy,pax,pay,pcx,pcy);
            if(d>=rsum-0.01f)continue;
            float nx=pcx-pax,ny=pcy-pay,nd=std::sqrt(nx*nx+ny*ny);
            if(nd<0.001f){nx=b.x-a.x;ny=b.y-a.y;nd=std::sqrt(nx*nx+ny*ny);}
            if(nd<0.001f){nx=1.0f;ny=0.0f;nd=1.0f;}
            nx/=nd;ny/=nd;
            float push=(rsum-d)*0.5f+0.01f;
            a.x-=nx*push;a.y-=ny*push;b.x+=nx*push;b.y+=ny*push;
            float as=bp_coast_at(a.y,(int)seed_,0,0)-55.0f;if(a.x>as)a.x=as;
            float bs=bp_coast_at(b.y,(int)seed_,0,0)-55.0f;if(b.x>bs)b.x=bs;
        }
    }
}
void HorseSystem::update_look(const HorseCamera& cam,float dt){
    float k=std::min(1.0f,std::max(0.0f,dt)*8.0f);
    for(auto&h:horses_){
        float desired=std::atan2(std::sin(cam.yaw-h.yaw),std::cos(cam.yaw-h.yaw));
        desired=std::clamp(desired,-HEAD_TURN_LIMIT,HEAD_TURN_LIMIT);
        float pitch=std::clamp(cam.pitch,-HEAD_PITCH_LIMIT,HEAD_PITCH_LIMIT);
        h.head_yaw+=(desired-h.head_yaw)*k;
        h.head_pitch+=(pitch-h.head_pitch)*k;
    }
}
int HorseSystem::nearest(float x,float y,float distance) const{
    int best=-1;float bd=distance;
    for(size_t i=0;i<horses_.size();i++){
        if(horses_[i].baby||horses_[i].breeding||horses_[i].reserved_by>=0)continue;
        float d=std::hypot(horses_[i].x-x,horses_[i].y-y);if(d<=bd){bd=d;best=(int)i;}
    }
    return best;
}
int HorseSystem::pick(float px,float py,float pz,float yaw,float pitch,float reach) const{
    float cp=std::cos(pitch),sp=std::sin(pitch);
    float dx=std::cos(yaw)*cp,dy=std::sin(yaw)*cp,dz=sp;
    int best=-1;float best_t=reach;
    for(size_t i=0;i<horses_.size();i++){
        const Horse&h=horses_[i];if(h.baby||h.breeding||h.reserved_by>=0)continue;
        float sc=horse_scale_for(h.baby,h.age);
        float ox=h.x-px,oy=h.y-py,oz=100.0f*sc-pz;
        float tca=ox*dx+oy*dy+oz*dz;if(tca<0.0f)continue;
        float d2=ox*ox+oy*oy+oz*oz-tca*tca;
        float rad=82.0f*(sc/HORSE_SCALE);
        if(d2>rad*rad)continue;
        float t=tca-std::sqrt(std::max(0.0f,rad*rad-d2));
        if(t>=0.0f&&t<best_t){best_t=t;best=(int)i;}
    }
    return best;
}
int HorseSystem::breed_click(int index,float px,float py,int wheat_in_hand){
    if(index<0||index>=(int)horses_.size())return 0;
    if(wheat_in_hand<3)return 0;
    Horse&h=horses_[index];if(h.baby||h.breeding||h.reserved_by>=0||index==mounted_)return 0;
    if(breed_a_>=0&&breed_timer_>0.0f)return 0;
    if(breed_first_<0||breed_first_>=(int)horses_.size()){
        breed_first_=index;breed_select_timer_=8.0f;return 2;
    }
    if(index==breed_first_){breed_first_=-1;breed_select_timer_=0.0f;return 2;}
    int first=breed_first_;
    Horse&f=horses_[first];
    if(f.baby||f.breeding||first==mounted_){
        breed_first_=index;breed_select_timer_=8.0f;return 2;
    }
    if(std::hypot(f.x-h.x,f.y-h.y)>BREED_RADIUS){
        breed_first_=index;breed_select_timer_=8.0f;return 2;
    }
    breed_first_=-1;breed_select_timer_=0.0f;
    breed_a_=first;breed_b_=index;
    f.breeding=true;h.breeding=true;
    breed_timer_=BREED_DURATION;
    return 1;
}
void HorseSystem::mount(int index){
    if(index<0||index>=(int)horses_.size())return;
    if(horses_[index].baby||horses_[index].breeding)return;
    mounted_=index;horses_[index].wait=0.0f;horses_[index].moving=false;horses_[index].hitched=false;
}
void HorseSystem::dismount(){mounted_=-1;}
bool HorseSystem::hitch_nearest(float post_x,float post_y,float distance){
    int best=-1;float bd=distance;
    for(size_t i=0;i<horses_.size();i++){
        if((int)i==mounted_||horses_[i].reserved_by>=0)continue;
        float d=std::hypot(horses_[i].x-post_x,horses_[i].y-post_y);
        if(d<bd){bd=d;best=(int)i;}
    }
    if(best<0)return false;
    auto&h=horses_[best];h.hitched=true;h.hitch_x=post_x;h.hitch_y=post_y;h.wait=0;h.moving=false;
    return true;
}
int HorseSystem::reserve_hitched_for_delivery(float x,float y,float radius,int npc){
    int best=-1;float bd=radius;
    for(size_t i=0;i<horses_.size();i++){
        Horse&h=horses_[i];
        if(!h.hitched||h.baby||h.reserved_by>=0||(int)i==mounted_)continue;
        float d=std::hypot(h.hitch_x-x,h.hitch_y-y);
        if(d<bd){bd=d;best=(int)i;}
    }
    if(best<0)return -1;
    horses_[best].reserved_by=npc;horses_[best].hitched=false;horses_[best].wait=0;horses_[best].moving=false;
    return best;
}
void HorseSystem::move_delivery_horse(int index,float x,float y,float yaw){
    if(index<0||index>=(int)horses_.size())return;Horse&h=horses_[index];if(h.reserved_by<0)return;
    h.x=x;h.y=y;h.yaw=yaw;h.moving=true;h.phase+=0.2f;
}
void HorseSystem::release_delivery_horse(int index){
    if(index<0||index>=(int)horses_.size())return;Horse&h=horses_[index];
    if(h.reserved_by<0)return;h.reserved_by=-1;h.hitched=true;h.wait=0;h.moving=false;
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
        float scale=horse_scale_for(h.baby,h.age);
        for(int i=0;i<HORSE_TRIANGLE_COUNT;i++){
            const HorseTriangle&t=HORSE_TRIANGLES[i];
            HVec a,b,c;
            if(t.group==5){
                a=head_transform({t.ax,t.ay,t.az},h.head_yaw,h.head_pitch,h.yaw,scale);
                b=head_transform({t.bx,t.by,t.bz},h.head_yaw,h.head_pitch,h.yaw,scale);
                c=head_transform({t.cx,t.cy,t.cz},h.head_yaw,h.head_pitch,h.yaw,scale);
            }else{
                a=leg_transform({t.ax,t.ay,t.az},h.yaw,h.phase,t.group,scale);
                b=leg_transform({t.bx,t.by,t.bz},h.yaw,h.phase,t.group,scale);
                c=leg_transform({t.cx,t.cy,t.cz},h.yaw,h.phase,t.group,scale);
            }
            a.x+=h.x;a.y+=h.y;b.x+=h.x;b.y+=h.y;c.x+=h.x;c.y+=h.y;
            addTri(out,a,b,c,t.r,t.g,t.b,cam,W,H);
        }
        if(h.hitched){
            float cy=std::cos(h.yaw),sy=std::sin(h.yaw);
            float mx=105.0f*scale,my=0.0f,mz=165.0f*scale;
            HVec mouth{h.x+mx*cy-my*sy,h.y+mx*sy+my*cy,mz};
            HVec post{h.hitch_x,h.hitch_y,48.0f};
            addRope(out,mouth,post,cam,W,H);
        }
    }
}
static bool horse_project(int W,int H,const HorseCamera&cam,float wx,float wy,float wz,float&sx,float&sy){
    float f=W*.5f/std::tan(39.f*3.14159265f/180.f);
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
    float dx=wx-cam.x,dy=wy-cam.y,dz=wz-cam.z;
    float dd=fx*dx+fy*dy+fz*dz;if(dd<4.0f)return false;
    float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;
    sx=W*.5f+f*xx/dd;sy=H*.5f-f*yy/dd;return true;
}
static void draw_heart_pixel(SDL_Renderer*r,int x,int y,int sc){
    static const char*rows[7]={
        ".XX.XX.",
        "XXXXXXX",
        "XXXXXXX",
        ".XXXXX.",
        "..XXX..",
        "...X...",
        "......."
    };
    SDL_SetRenderDrawColor(r,226,72,72,255);
    for(int j=0;j<6;j++)for(int i=0;i<7;i++)if(rows[j][i]=='X'){
        SDL_Rect px{x+i*sc,y+j*sc,sc,sc};SDL_RenderFillRect(r,&px);
    }
}
void HorseSystem::draw_hearts(SDL_Renderer*r,int W,int H,const HorseCamera&cam,float time) const{
    if(breed_a_>=0&&breed_b_>=0&&breed_a_<(int)horses_.size()&&breed_b_<(int)horses_.size()){
        const Horse*parents[2]={&horses_[breed_a_],&horses_[breed_b_]};
        for(int p=0;p<2;p++){
            const Horse&h=*parents[p];float sc=horse_scale_for(h.baby,h.age);
            float sx,sy;if(!horse_project(W,H,cam,h.x,h.y,170.0f*sc,sx,sy))continue;
            for(int i=0;i<2;i++){
                float phase=std::fmod(time*1.3f+i*0.5f+p*0.23f,1.0f);
                draw_heart_pixel(r,(int)(sx+(i-0.5f)*12.0f),(int)(sy-24.0f-phase*14.0f),2);
            }
        }
        return;
    }
    // A single heart confirms the first chosen parent while waiting for the
    // second click.
    if(breed_first_>=0&&breed_first_<(int)horses_.size()){
        const Horse&h=horses_[breed_first_];float sc=horse_scale_for(h.baby,h.age);
        float sx,sy;if(horse_project(W,H,cam,h.x,h.y,170.0f*sc,sx,sy)){
            float phase=std::fmod(time*1.3f,1.0f);
            draw_heart_pixel(r,(int)sx,(int)(sy-24.0f-phase*14.0f),2);
        }
    }
}
void HorseSystem::save(std::ostream&o) const{
    wpod(o,(uint32_t)horses_.size());
    for(auto&h:horses_){wpod(o,h.x);wpod(o,h.y);wpod(o,h.yaw);wpod(o,h.phase);wpod(o,h.wait);wpod(o,h.home_x);wpod(o,h.home_y);wpod(o,h.waypoint);wpod(o,h.moving);wpod(o,h.hitched);wpod(o,h.hitch_x);wpod(o,h.hitch_y);wpod(o,h.baby);wpod(o,h.age);}
}
void HorseSystem::load(std::istream&i){
    horses_.clear();breed_first_=breed_a_=breed_b_=-1;breed_timer_=breed_select_timer_=0.0f;uint32_t n=0;rpod(i,n);
    for(uint32_t k=0;k<n;k++){
        Horse h;rpod(i,h.x);rpod(i,h.y);rpod(i,h.yaw);rpod(i,h.phase);rpod(i,h.wait);rpod(i,h.home_x);rpod(i,h.home_y);rpod(i,h.waypoint);rpod(i,h.moving);rpod(i,h.hitched);rpod(i,h.hitch_x);rpod(i,h.hitch_y);rpod(i,h.baby);rpod(i,h.age);horses_.push_back(h);
    }
}
