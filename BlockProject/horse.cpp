#include "fov.hpp"
#include "horse.hpp"
#include "horse_assets.hpp"
#include "horse_post_assets.hpp"
#include "saveio.hpp"
#include "biomes.hpp"
#include "settlements.hpp"
#include "workbench.hpp"
#include "blocks.hpp"
#include "chest.hpp"
#include "factions.hpp"
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <cstring>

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
static double g_h_prof_upd_sum=0.0,g_h_prof_upd_max=0.0,g_h_prof_solid=0.0,g_h_prof_unstick=0.0,g_h_prof_pair=0.0,g_h_prof_move=0.0,g_h_prof_path=0.0;
static long long g_h_prof_updates=0,g_h_prof_path_calls=0,g_h_prof_move_calls=0,g_h_prof_unsticks=0;
static const bool g_h_prof=std::getenv("BP_PROFILE")!=nullptr;
static uint32_t g_horse_tick=0;
void HorseSystem::profile_take(ProfileStats& o){
    o.upd_sum=g_h_prof_upd_sum;o.upd_max=g_h_prof_upd_max;o.updates=(int)g_h_prof_updates;
    o.solid_sum=g_h_prof_solid;o.unstick_sum=g_h_prof_unstick;o.pair_sum=g_h_prof_pair;
    o.move_sum=g_h_prof_move;o.path_sum=g_h_prof_path;o.path_calls=(int)g_h_prof_path_calls;
    o.move_calls=(int)g_h_prof_move_calls;o.unsticks=(int)g_h_prof_unsticks;
    g_h_prof_upd_sum=0.0;g_h_prof_upd_max=0.0;g_h_prof_updates=0;
    g_h_prof_solid=0.0;g_h_prof_unstick=0.0;g_h_prof_pair=0.0;g_h_prof_move=0.0;g_h_prof_path=0.0;
    g_h_prof_path_calls=0;g_h_prof_move_calls=0;g_h_prof_unsticks=0;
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
    return gs.biome>=0 && bp_shore_dist(x,y,(int)seed)>=55.0f;
}
uint64_t HorseSystem::horse_cell_key(int bx,int by){
    return ((uint64_t)(uint32_t)bx<<32)|(uint64_t)(uint32_t)by;
}
void HorseSystem::rebuild_solid(){
    solid_cells_.clear();
    if(workbenches_){
        for(const auto&w:workbenches_->all()){
            if(w.bz>1)continue;
            int cx[2]={w.bx,w.bx},cy[2]={w.by,w.by};
            if(!(w.kind==3||w.kind==4||w.kind==5||w.kind==8)){
                if(w.rot&1)cy[1]=w.by+1;else cx[1]=w.bx+1;
            }
            solid_cells_.insert(horse_cell_key(cx[0],cy[0]));
            solid_cells_.insert(horse_cell_key(cx[1],cy[1]));
        }
    }
    if(chests_){
        ChestSystem*cs=const_cast<ChestSystem*>(chests_);
        for(int i=0;i<cs->count();i++)if(const ChestEntity*c=cs->get(i))if(c->bz<=1)solid_cells_.insert(horse_cell_key(c->bx,c->by));
    }
}
float HorseSystem::horse_radius(const Horse&h) const{
    float sc=horse_scale_for(h.baby,h.age)/HORSE_SCALE;
    return 16.0f*sc;
}
bool HorseSystem::horse_blocked(float x,float y,float r) const{
    int bx0=(int)std::floor((x-r)/32.0f),bx1=(int)std::floor((x+r)/32.0f);
    int by0=(int)std::floor((y-r)/32.0f),by1=(int)std::floor((y+r)/32.0f);
    for(int by=by0;by<=by1;by++)for(int bx=bx0;bx<=bx1;bx++){
        bool solid=solid_cells_.count(horse_cell_key(bx,by))>0;
        if(!solid&&blocks_&&(blocks_->column_mask(bx,by)&0x7u))solid=true;
        if(!solid)continue;
        float qx=std::clamp(x,(float)bx*32.0f,(float)(bx+1)*32.0f);
        float qy=std::clamp(y,(float)by*32.0f,(float)(by+1)*32.0f);
        float dx=x-qx,dy=y-qy;
        if(dx*dx+dy*dy<r*r)return true;
    }
    return false;
}
bool HorseSystem::horse_unstick(Horse&h){
    float r=horse_radius(h);
    if(!horse_blocked(h.x,h.y,r)&&bp_shore_dist(h.x,h.y,(int)seed_)>=55.0f)return false;
    float ox=h.x,oy=h.y;
    auto find_at=[&](float cx,float cy,float maxr)->bool{
        for(float rad=8.0f;rad<=maxr;rad+=8.0f){
            int steps=std::max(8,(int)(6.2831853f*rad/8.0f));
            for(int k=0;k<steps;k++){
                float a=6.2831853f*(float)k/(float)steps;
                float x=cx+std::cos(a)*rad,y=cy+std::sin(a)*rad;
                if(bp_shore_dist(x,y,(int)seed_)<55.0f)continue;
                if(horse_blocked(x,y,r))continue;
                h.x=x;h.y=y;h.nav_n=0;h.nav_i=0;h.nav_gx=h.nav_gy=999999;h.nav_tx=h.nav_ty=999999;h.nav_fail_tick=0;
                return true;
            }
        }
        return false;
    };
    if(find_at(ox,oy,256.0f))return true;
    if(find_at(h.home_x,h.home_y,256.0f))return true;
    return false;
}
float HorseSystem::horse_straight(Horse&h,float tx,float ty,float maxdist,float r){
    float dx=tx-h.x,dy=ty-h.y,d=std::hypot(dx,dy);
    if(d<1e-4f||maxdist<=0.0f)return 0.0f;
    float step=std::min(d,maxdist);
    int parts=std::max(1,(int)std::ceil(step/4.0f));
    float sx=dx/d*step/(float)parts,sy=dy/d*step/(float)parts;
    float moved=0.0f;
    for(int p=0;p<parts;p++){
        float ox=h.x,oy=h.y;
        auto attempt=[&](float nx,float ny)->bool{
            if(bp_shore_dist(nx,ny,(int)seed_)<55.0f)return false;
            if(horse_blocked(nx,ny,r))return false;
            h.x=nx;h.y=ny;return true;
        };
        bool ok=attempt(h.x+sx,h.y+sy);
        if(!ok)ok=attempt(h.x+sx,h.y);
        if(!ok)ok=attempt(h.x,h.y+sy);
        if(!ok)break;
        float md=std::hypot(h.x-ox,h.y-oy);
        if(md<0.001f)break;
        moved+=md;
    }
    return moved;
}
bool HorseSystem::horse_build_path(Horse&h,int gx,int gy,float r){
    struct _HP{bool on;std::chrono::steady_clock::time_point t;_HP():on(g_h_prof){if(on)t=std::chrono::steady_clock::now();}~_HP(){if(on)g_h_prof_path+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();}} _hp;
    if(g_h_prof)g_h_prof_path_calls++;
    const int R=40,W=2*R+1,NN=W*W;
    static int parent[NN],gscore[NN],seen[NN],closed[NN];
    static int heap_node[NN*3],heap_f[NN*3];
    static uint8_t pass_cache[NN];
    static int stamp=0;
    stamp++;if(stamp>=2000000000){for(int i=0;i<NN;i++){seen[i]=0;closed[i]=0;}stamp=1;}
    std::memset(pass_cache,0,sizeof(pass_cache));
    int sx=(int)std::floor(h.x/32.0f),sy=(int)std::floor(h.y/32.0f);
    auto idx=[&](int x,int y){int dx=x-sx,dy=y-sy;if(dx<-R||dx>R||dy<-R||dy>R)return -1;return (dy+R)*W+(dx+R);};
    auto passable=[&](int cx,int cy)->bool{
        int ci=idx(cx,cy);if(ci<0)return false;
        if(pass_cache[ci]==0){
            float wx=(cx+0.5f)*32.0f,wy=(cy+0.5f)*32.0f;
            bool ok=!horse_blocked(wx,wy,r)&&bp_shore_dist(wx,wy,(int)seed_)>=55.0f;
            pass_cache[ci]=ok?2:1;
        }
        return pass_cache[ci]==2;
    };
    int goalx=gx,goaly=gy;
    if(!passable(goalx,goaly)){
        bool found=false;
        for(int rr=1;rr<=4&&!found;rr++)for(int dx=-rr;dx<=rr&&!found;dx++)for(int dy=-rr;dy<=rr&&!found;dy++){
            if(std::max(std::abs(dx),std::abs(dy))!=rr)continue;
            if(passable(gx+dx,gy+dy)){goalx=gx+dx;goaly=gy+dy;found=true;}
        }
        if(!found){h.nav_n=0;h.nav_i=0;return false;}
    }
    int si=idx(sx,sy),gi=idx(goalx,goaly);
    if(si<0||gi<0||!passable(sx,sy)){h.nav_n=0;h.nav_i=0;return false;}
    auto heuristic=[&](int x,int y)->int{return std::abs(x-goalx)+std::abs(y-goaly);};
    int hn=0;
    auto push_heap=[&](int node,int f){
        if(hn>=NN*3-1)return;
        int i=hn++;heap_node[i]=node;heap_f[i]=f;
        while(i>0){int p=(i-1)/2;if(heap_f[p]<=heap_f[i])break;std::swap(heap_f[p],heap_f[i]);std::swap(heap_node[p],heap_node[i]);i=p;}
    };
    auto pop_heap=[&]()->int{
        int res=heap_node[0];
        hn--;if(hn<0)hn=0;
        if(hn>0){
            heap_node[0]=heap_node[hn];heap_f[0]=heap_f[hn];
            int i=0;for(;;){int l=i*2+1,r=l+1,b=i;if(l<hn&&heap_f[l]<heap_f[b])b=l;if(r<hn&&heap_f[r]<heap_f[b])b=r;if(b==i)break;std::swap(heap_f[i],heap_f[b]);std::swap(heap_node[i],heap_node[b]);i=b;}
        }
        return res;
    };
    seen[si]=stamp;gscore[si]=0;parent[si]=-1;push_heap(si,heuristic(sx,sy));
    static const int dxs[4]={1,-1,0,0},dys[4]={0,0,1,-1};
    int visited=0;bool reached=false;
    while(hn>0&&visited<3000){
        int cur=pop_heap();
        if(closed[cur]==stamp)continue;
        closed[cur]=stamp;visited++;
        if(cur==gi){reached=true;break;}
        int cx=(cur%W)-R+sx,cy=(cur/W)-R+sy;
        int cg=gscore[cur];
        for(int di=0;di<4;di++){
            int nx=cx+dxs[di],ny=cy+dys[di];
            int ni=idx(nx,ny);if(ni<0||closed[ni]==stamp)continue;
            if(!passable(nx,ny))continue;
            int ng=cg+1;
            if(seen[ni]!=stamp||ng<gscore[ni]){
                seen[ni]=stamp;gscore[ni]=ng;parent[ni]=cur;
                push_heap(ni,ng+heuristic(nx,ny));
            }
        }
    }
    if(!reached){h.nav_n=0;h.nav_i=0;return false;}
    int path[192][2],plen=0;
    for(int cur=gi;cur>=0&&plen<192;cur=parent[cur]){
        int cx=(cur%W)-R+sx,cy=(cur/W)-R+sy;
        path[plen][0]=cx;path[plen][1]=cy;plen++;
        if(cur==si)break;
    }
    if(plen<=1||path[plen-1][0]!=sx||path[plen-1][1]!=sy){h.nav_n=0;h.nav_i=0;return false;}
    h.nav_n=0;
    for(int k=plen-1;k>=0&&h.nav_n<96;k--){h.nav_x[h.nav_n]=path[k][0];h.nav_y[h.nav_n]=path[k][1];h.nav_n++;}
    h.nav_i=0;h.nav_gx=gx;h.nav_gy=gy;
    return h.nav_n>1;
}
bool HorseSystem::horse_move_toward(Horse&h,float tx,float ty,float maxdist,float yaw,bool set_yaw){
    struct _HM{bool on;std::chrono::steady_clock::time_point t;_HM():on(g_h_prof){if(on)t=std::chrono::steady_clock::now();}~_HM(){if(on)g_h_prof_move+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();}} _hm;
    if(g_h_prof)g_h_prof_move_calls++;
    if(maxdist<=0.0f)return false;
    float r=horse_radius(h);
    int tgx=(int)std::floor(tx/32.0f),tgy=(int)std::floor(ty/32.0f);
    if(h.nav_n>0&&(h.nav_tx!=tgx||h.nav_ty!=tgy)){
        int tdx=std::abs(h.nav_tx-tgx),tdy=std::abs(h.nav_ty-tgy);
        if(h.reserved_by<0||tdx+tdy>8){h.nav_n=0;h.nav_i=0;}
    }
    float remaining=maxdist;bool any=false;bool tried_path=false;
    while(remaining>0.01f){
        float dx=tx-h.x,dy=ty-h.y,dist=std::hypot(dx,dy);
        if(dist<0.5f)break;
        if(h.nav_n>0&&h.nav_i<h.nav_n){
            float wx=(h.nav_x[h.nav_i]+0.5f)*32.0f,wy=(h.nav_y[h.nav_i]+0.5f)*32.0f;
            float wd=std::hypot(wx-h.x,wy-h.y);
            if(wd<5.0f){h.nav_i++;continue;}
            float step=std::min(remaining,wd);
            float moved=horse_straight(h,wx,wy,step,r);
            if(moved<=0.05f){h.nav_n=0;h.nav_i=0;h.nav_fail_tick=g_horse_tick+4;}
            else{remaining-=moved;any=true;if(wd-moved<1.0f)h.nav_i++;}
            if(remaining<=0.01f)break;
            continue;
        }
        float directStep=std::min(dist,std::min(remaining,48.0f));
        float ux=dx/dist,uy=dy/dist;
        bool clear=true;int ns=std::max(1,(int)std::ceil(directStep/8.0f));
        for(int i=1;i<=ns;i++){
            float t=(float)i/(float)ns;
            if(horse_blocked(h.x+ux*directStep*t,h.y+uy*directStep*t,r)){clear=false;break;}
        }
        if(clear){
            float moved=horse_straight(h,h.x+ux*directStep,h.y+uy*directStep,directStep,r);
            if(moved<=0.05f)break;
            remaining-=moved;any=true;continue;
        }
        int csx=(int)std::floor(h.x/32.0f),csy=(int)std::floor(h.y/32.0f);
        const int CHUNK=32;
        int dxc=tgx-csx,dyc=tgy-csy;
        int cgx=tgx,cgy=tgy;
        int md=std::max(std::abs(dxc),std::abs(dyc));
        if(md>CHUNK){
            float sc=(float)CHUNK/(float)md;
            cgx=csx+(int)std::lround((float)dxc*sc);
            cgy=csy+(int)std::lround((float)dyc*sc);
        }
        bool can_try=!tried_path&&h.nav_last_tick!=g_horse_tick&&g_horse_tick>=h.nav_fail_tick;
        if(can_try){
            tried_path=true;h.nav_last_tick=g_horse_tick;
            if(horse_build_path(h,cgx,cgy,r)){
                h.nav_tx=tgx;h.nav_ty=tgy;
                continue;
            }
            h.nav_fail_tick=g_horse_tick+12;
        }
        float moved=horse_straight(h,h.x+ux*directStep,h.y+uy*directStep,std::min(directStep,16.0f),r);
        if(moved<=0.05f)break;
        remaining-=moved;any=true;
    }
    if(any&&set_yaw)h.yaw=yaw;
    return any;
}

// The GOOFY horse animation on the brown horse mesh: every leg is one rigid
// pendulum flailing around its hip pivot (diagonal pairs in opposite phase),
// and while moving the whole horse HOPS and ROCKS like a rocking horse.
// Groups 10-21 are the four legs (3 rigid segments each); 0-5 ride the body.
static HVec leg_transform(HVec p,float yaw,float gait,uint8_t group,float scale,float hop=0.0f,float rock=0.0f,float gait_amp=1.0f){
    p.x*=scale;p.y*=scale;p.z*=scale;
    if(group>=10&&group<=21){
        int leg=(group-10)/3;                 // 0 FL, 1 FR, 2 HL, 3 HR
        const float* piv=HORSE_LEG_PIVOTS[leg+1];
        float px=piv[0]*scale,pz=piv[2]*scale;
        float off=(leg==1||leg==2)?3.14159265f:0.0f;
        float a=std::sin(gait+off)*0.50f*gait_amp;    // big goofy strut swing
        float dx=p.x-px,dz=p.z-pz;
        float c=std::cos(a),s=std::sin(a);
        p.x=px+dx*c+dz*s;
        p.z=pz-dx*s+dz*c;
    }
    if(rock!=0.0f){
        float pz=95.0f*scale;
        float dx=p.x,dz=p.z-pz;
        float c=std::cos(rock),s=std::sin(rock);
        p.x=dx*c+dz*s;
        p.z=pz-dx*s+dz*c;
    }
    p.z+=hop;
    float c=std::cos(yaw),s=std::sin(yaw);
    return {p.x*c-p.y*s,p.x*s+p.y*c,p.z};
}
// Neck + head + ears (group 6): turn towards the player's look direction.
static HVec head_transform(HVec p,float head_yaw,float head_pitch,float yaw,float scale,float hop,float rock){
    p.x*=scale;p.y*=scale;p.z*=scale;
    float px=HORSE_HEAD_PIVOT[0]*scale,pz=HORSE_HEAD_PIVOT[2]*scale;
    float x=p.x-px,z=p.z-pz;
    float cy=std::cos(head_yaw),sy=std::sin(head_yaw);
    float x1=x*cy-p.y*sy,y1=x*sy+p.y*cy;
    float cp=std::cos(head_pitch),sp=std::sin(head_pitch);
    float x2=x1*cp-z*sp,z2=x1*sp+z*cp;
    p={x2+px,y1,z2+pz};
    if(rock!=0.0f){
        float rpz=95.0f*scale;
        float dx=p.x,dz=p.z-rpz;
        float c=std::cos(rock),s=std::sin(rock);
        p.x=dx*c+dz*s;p.z=rpz-dx*s+dz*c;
    }
    p.z+=hop;
    float c=std::cos(yaw),s=std::sin(yaw);
    return {p.x*c-p.y*s,p.x*s+p.y*c,p.z};
}
static void addTri(std::vector<SceneTri>&out,HVec a,HVec b,HVec c,uint8_t r,uint8_t g,uint8_t bl,
                   const HorseCamera&cam,int W,int H){
    float f=W*.5f/fov_tan();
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
    // Global wild herds are spawned below; the player's two guaranteed starter
    // horses are spawned at the actual player/home-shore position after the
    // world placement is known (spawn_starter_horses).
    float spx=0,spy=0;bp_spawn_point((int)seed_,spx,spy);
    // Deterministic herds across the map: one candidate cell in eight, each
    // with 2-4 horses; spacing scales with the world.
    const float cell=90000.0f/BP_WORLD_SCALE;
    for(int gy=-8;gy<=8;gy++)for(int gx=-8;gx<=8;gx++){
        uint32_t hs=hh((uint32_t)(gx+8),(uint32_t)(gy+8),0x51A7u);
        if((hs%100u)>=13u)continue;
        float cx=gx*cell+(hf(hs*1664525u+1013904223u)-0.5f)*cell*0.55f;
        float cy=gy*cell+(hf(hs*22695477u+1u)-0.5f)*cell*0.55f;
        if(std::hypot(cx-spx,cy-spy)<2000.0f)continue;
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

void HorseSystem::spawn_foal(float mx,float my){
    Horse foal;foal.x=mx;foal.y=my;foal.home_x=mx;foal.home_y=my;
    foal.yaw=0.0f;foal.phase=0.0f;foal.wait=0.0f;foal.waypoint=0;
    foal.moving=false;foal.hitched=false;foal.baby=true;foal.age=0.0f;foal.breeding=false;
    horses_.push_back(foal);
}
int HorseSystem::spawn_starter_horses(float px,float py,float dirx,float diry){
    float dl=std::hypot(dirx,diry);
    if(dl<1e-4f){dirx=1.0f;diry=0.0f;} else {dirx/=dl;diry/=dl;}
    float rx=-diry,ry=dirx;
    rebuild_solid();
    int added=0;
    for(int side=-1;side<=1&&added<2;side+=2){
        float bx=px+rx*(float)side*95.0f+dirx*10.0f;
        float by=py+ry*(float)side*95.0f+diry*10.0f;
        auto valid=[&](float x,float y)->bool{
            if(!horse_land(x,y,seed_))return false;
            if(horse_blocked(x,y,16.0f))return false;
            if(std::hypot(x-px,y-py)<50.0f)return false;
            for(auto&h:horses_)if(std::hypot(x-h.x,y-h.y)<70.0f)return false;
            return true;
        };
        float fx=bx,fy=by;bool ok=valid(fx,fy);
        if(!ok){
            for(float rr=35.0f;rr<=400.0f&&!ok;rr+=35.0f){
                for(int k=0;k<12&&!ok;k++){
                    float a=6.2831853f*(float)k/12.0f;
                    float x=bx+std::cos(a)*rr,y=by+std::sin(a)*rr;
                    if(valid(x,y)){fx=x;fy=y;ok=true;}
                }
            }
        }
        if(!ok){
            fx=px+rx*(float)side*120.0f;fy=py+ry*(float)side*120.0f;
            bp_clamp_inland(fx,fy,(int)seed_,70.0f);
        }
        add_horse(fx,fy,fx,fy,added==0?0.4f:2.1f,added==0?0.3f:0.9f);
        if(std::getenv("BP_TRACE"))fprintf(stderr,"STARTER HORSE at %.0f,%.0f\n",fx,fy);
        added++;
    }
    return added;
}
int HorseSystem::spawn_hitched_starter_horses(float cx,float cy){
    if(!workbenches_)return 0;
    rebuild_solid();
    struct Post { float x,y,d; };
    std::vector<Post> posts;
    for(const auto&w:workbenches_->all()){
        if(w.kind!=5)continue;
        float px=(w.bx+0.5f)*32.0f,py=(w.by+0.5f)*32.0f;
        float d=std::hypot(px-cx,py-cy);
        if(d<=4000.0f)posts.push_back({px,py,d});
    }
    std::sort(posts.begin(),posts.end(),[](const Post&a,const Post&b){return a.d<b.d;});
    int added=0;
    for(const Post&post:posts){
        if(added>=2)break;
        float base=std::atan2(cy-post.y,cx-post.x);
        float ang=base-0.55f; // first stand slot around the hitch post
        float bx=post.x+std::cos(ang)*140.0f,by=post.y+std::sin(ang)*140.0f;
        auto valid=[&](float x,float y)->bool{
            if(!horse_land(x,y,seed_))return false;
            if(horse_blocked(x,y,16.0f))return false;
            for(auto&h:horses_)if(std::hypot(x-h.x,y-h.y)<70.0f)return false;
            return true;
        };
        float fx=bx,fy=by;bool ok=valid(fx,fy);
        if(!ok){
            for(float rad=140.0f;rad<=280.0f&&!ok;rad+=35.0f){
                for(int k=0;k<12&&!ok;k++){
                    float a=base+6.2831853f*(float)k/12.0f;
                    float x=post.x+std::cos(a)*rad,y=post.y+std::sin(a)*rad;
                    if(valid(x,y)){fx=x;fy=y;ok=true;}
                }
            }
        }
        if(!ok)continue;
        add_horse(fx,fy,fx,fy,0.7f+0.8f*(float)added,0.5f);
        Horse&h=horses_.back();
        h.hitched=true;h.hitch_x=post.x;h.hitch_y=post.y;
        h.has_stand=true;h.stand_x=fx;h.stand_y=fy;
        h.wait=0.0f;h.moving=false;
        if(std::getenv("BP_TRACE"))fprintf(stderr,"HITCH STARTER HORSE at %.0f,%.0f post %.0f,%.0f\n",fx,fy,post.x,post.y);
        added++;
    }
    return added;
}
int HorseSystem::count_horses_near(float x,float y,float r) const{
    int n=0;
    for(auto&h:horses_)if(std::hypot(h.x-x,h.y-y)<=r)n++;
    return n;
}
int HorseSystem::count_free_horses_near(float x,float y,float r) const{
    int n=0;
    for(size_t i=0;i<horses_.size();i++){
        const Horse&h=horses_[i];
        if(h.baby||h.breeding||h.reserved_by>=0||(int)i==mounted_)continue;
        if(std::hypot(h.x-x,h.y-y)<=r)n++;
    }
    return n;
}
bool HorseSystem::start_npc_breeding(float x,float y,float r){
    int cand[2]={-1,-1};int n=0;
    for(size_t i=0;i<horses_.size()&&n<2;i++){
        Horse&h=horses_[i];
        if(h.baby||h.breeding||h.reserved_by>=0||(int)i==mounted_)continue;
        if(std::hypot(h.x-x,h.y-y)>r)continue;
        cand[n++]=(int)i;
    }
    if(n<2)return false;
    horses_[cand[0]].breeding=true;horses_[cand[1]].breeding=true;
    NpcBreed pr;pr.a=cand[0];pr.b=cand[1];pr.timer=BREED_DURATION;
    npc_breeds_.push_back(pr);
    return true;
}
void HorseSystem::update(float dt){
    g_horse_tick++;
    std::chrono::steady_clock::time_point _hu0;
    if(g_h_prof)_hu0=std::chrono::steady_clock::now();
    if(g_h_prof){auto _hs0=std::chrono::steady_clock::now();rebuild_solid();g_h_prof_solid+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-_hs0).count();}
    else rebuild_solid();
    if(g_h_prof){auto _hsu0=std::chrono::steady_clock::now();for(auto&h:horses_){horse_unstick(h);g_h_prof_unsticks++;}g_h_prof_unstick+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-_hsu0).count();}
    else for(auto&h:horses_)horse_unstick(h);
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
                if(d>0.001f&&step>0.0f){
                    float ux=dx/d,uy=dy/d;
                    bool ma=horse_move_toward(a,a.x+ux*step,a.y+uy*step,step,std::atan2(dy,dx),false);
                    bool mb=horse_move_toward(b,b.x-ux*step,b.y-uy*step,step,std::atan2(-dy,-dx),false);
                    a.moving=ma;b.moving=mb;
                }
            }else{a.moving=b.moving=false;}
            if(d>0.001f){a.yaw=std::atan2(dy,dx);b.yaw=std::atan2(-dy,-dx);}
            a.hitched=b.hitched=false;
            breed_timer_=std::max(0.0f,breed_timer_-dt);
            if(breed_timer_<=0.0f){
                float mx=(a.x+b.x)*0.5f,my=(a.y+b.y)*0.5f;
                a.breeding=b.breeding=false;
                breed_a_=breed_b_=-1;
                spawn_foal(mx,my);
            }
        }
    }
    // Farmer-fed pairs: a settlement farmer feeds two horses wheat and they
    // go through the same face-to-face dance and produce a foal.
    for(size_t pi=0;pi<npc_breeds_.size();){
        NpcBreed&pr=npc_breeds_[pi];
        if(pr.a<0||pr.b<0||pr.a>=(int)horses_.size()||pr.b>=(int)horses_.size()||
           !horses_[pr.a].breeding||!horses_[pr.b].breeding){
            if(pr.a>=0&&pr.a<(int)horses_.size())horses_[pr.a].breeding=false;
            if(pr.b>=0&&pr.b<(int)horses_.size())horses_[pr.b].breeding=false;
            npc_breeds_.erase(npc_breeds_.begin()+pi);continue;
        }
        Horse&a=horses_[pr.a];Horse&b=horses_[pr.b];
        float dx=b.x-a.x,dy=b.y-a.y,d=std::sqrt(dx*dx+dy*dy);
        if(d>BREED_TOUCH_DIST){
            float step=std::min((d-BREED_TOUCH_DIST)*0.5f,90.0f*dt);
            if(d>0.001f&&step>0.0f){
                float ux=dx/d,uy=dy/d;
                bool ma=horse_move_toward(a,a.x+ux*step,a.y+uy*step,step,std::atan2(dy,dx),false);
                bool mb=horse_move_toward(b,b.x-ux*step,b.y-uy*step,step,std::atan2(-dy,-dx),false);
                a.moving=ma;b.moving=mb;
            }
        }else{a.moving=b.moving=false;}
        if(d>0.001f){a.yaw=std::atan2(dy,dx);b.yaw=std::atan2(-dy,-dx);}
        a.hitched=b.hitched=false;
        pr.timer-=dt;
        if(pr.timer<=0.0f){
            float mx=(a.x+b.x)*0.5f,my=(a.y+b.y)*0.5f;
            a.breeding=b.breeding=false;
            spawn_foal(mx,my);
            npc_breeds_.erase(npc_breeds_.begin()+pi);
            continue;
        }
        pi++;
    }
    // European settlements: wild horses are drawn to those producing wheat;
    // each settlement keeps at most 8 horses and the surplus travels to the
    // next settlement of the same faction that has fewer than 8.
    struct CampInfo { float x,y,r; int faction; bool wheat; int si; };
    std::vector<CampInfo> camps;
    if(settlements_){
        for(int si=0;si<settlements_->count();si++){
            const Settlement*sm=settlements_->get(si);if(!sm)continue;
            int f=sm->faction;if(f<1||f>4)continue;
            bool wheat=(sm->food_kind==0);
            if(!wheat)for(auto&fl:sm->fields)if(fl.active&&(fl.kind==0||fl.target_kind==0)){wheat=true;break;}
            float camp_r=std::max(100.0f,sm->ring*32.0f*1.15f);
            camps.push_back({sm->x,sm->y,camp_r,f,wheat,si});
        }
    }
    std::vector<int> assign(horses_.size(),-1);
    if(!camps.empty()){
        {static bool boost=false;if(!boost&&std::getenv("BP_HORSE_BOOST")){
            int target=-1;for(size_t ci=0;ci<camps.size()&&target<0;ci++){
                if(!camps[ci].wheat)continue;
                int same=0;for(size_t cj=0;cj<camps.size();cj++)if(camps[cj].faction==camps[ci].faction)same++;
                if(same>=2)target=(int)ci;
            }
            if(target>=0){boost=true;const CampInfo&ct=camps[target];int moved=0;
                for(auto&h:horses_){if(moved>=12)break;if(h.reserved_by>=0||h.hitched)continue;
                    h.home_x=ct.x+ct.r+240.0f;h.home_y=ct.y;h.x=ct.x+ct.r+240.0f;h.y=ct.y;moved++;}
            }}}
        std::vector<int> cnt(camps.size(),0);
        for(size_t i=0;i<horses_.size();i++){
            const Horse&h=horses_[i];
            int best=-1;float bd=1e30f;
            for(size_t ci=0;ci<camps.size();ci++){
                float d=std::hypot(h.home_x-camps[ci].x,h.home_y-camps[ci].y);
                if(d<=camps[ci].r+1200.0f&&d<bd){bd=d;best=(int)ci;}
            }
            assign[i]=best;if(best>=0)cnt[best]++;
        }
        // redistribute surplus (>8) to the nearest same-faction settlement
        // that still has fewer than 8 horses
        for(size_t ci=0;ci<camps.size();ci++){
            if(cnt[ci]<=8)continue;
            int excess=cnt[ci]-8;
            for(size_t i=0;i<horses_.size()&&excess>0;i++){
                if(assign[i]!=(int)ci)continue;
                Horse&h=horses_[i];
                if(h.reserved_by>=0||h.breeding||(int)i==mounted_||h.hitched)continue;
                int bestj=-1;float bd=1e30f;
                for(size_t cj=0;cj<camps.size();cj++){
                    if(cj==ci)continue;
                    if(camps[cj].faction!=camps[ci].faction)continue;
                    if(cnt[cj]>=8)continue;
                    float d=std::hypot(h.x-camps[cj].x,h.y-camps[cj].y);
                    if(d<bd){bd=d;bestj=(int)cj;}
                }
                if(bestj<0)continue;
                const CampInfo&cb=camps[bestj];
                float ang=(bd>0.001f)?std::atan2(h.y-cb.y,h.x-cb.x):0.0f;
                float want_r=cb.r+240.0f;
                h.home_x=cb.x+std::cos(ang)*want_r;
                h.home_y=cb.y+std::sin(ang)*want_r;
                h.waypoint=0;h.wait=0.0f;h.hitched=false;
                cnt[ci]--;cnt[bestj]++;assign[i]=bestj;excess--;
                if(std::getenv("BP_TRACE"))fprintf(stderr,"HORSE MOVE from camp=%d to camp=%d (%s) count=%d\n",camps[ci].si,camps[bestj].si,faction_name(camps[bestj].faction),cnt[bestj]);
            }
        }
    }
    // Horses automatically gather at player-built horse posts (workbench kind
    // 5), walk to their standing spot and wait tied there until a courier,
    // scout or deliveryman reserves them.
    struct HorsePostInfo { float x,y; std::vector<int> ids; };
    std::vector<HorsePostInfo> horse_posts;
    if(workbenches_){
        for(const auto&w:workbenches_->all()){
            if(w.kind!=5)continue;
            horse_posts.push_back({(w.bx+0.5f)*32.0f,(w.by+0.5f)*32.0f,{}});
        }
    }
    // A removed post frees the horses that were tied to it.
    for(size_t i=0;i<horses_.size();i++){
        Horse&h=horses_[i];
        if(h.reserved_by>=0||!h.hitched)continue;
        bool found=false;
        for(auto&p:horse_posts)if(std::fabs(p.x-h.hitch_x)<1.5f&&std::fabs(p.y-h.hitch_y)<1.5f){found=true;break;}
        if(!found){h.hitched=false;h.has_stand=false;h.moving=false;}
    }
    const int POST_CAP=4;
    const float POST_STAND_R=140.0f, POST_ATTRACT_R=6000.0f;
    static const float POST_SLOT_ANGLES[POST_CAP]={-0.55f,-0.20f,0.20f,0.55f};
    for(auto&post:horse_posts){
        for(size_t i=0;i<horses_.size();i++){
            Horse&h=horses_[i];
            if(h.reserved_by>=0||!h.hitched)continue;
            if(std::fabs(h.hitch_x-post.x)<1.5f&&std::fabs(h.hitch_y-post.y)<1.5f)post.ids.push_back((int)i);
        }
        while((int)post.ids.size()<POST_CAP){
            int best=-1;float bd=POST_ATTRACT_R;
            for(size_t i=0;i<horses_.size();i++){
                const Horse&h=horses_[i];
                if(h.baby||h.breeding||h.reserved_by>=0||(int)i==mounted_||h.hitched)continue;
                float d=std::hypot(h.x-post.x,h.y-post.y);
                if(d<bd){bd=d;best=(int)i;}
            }
            if(best<0)break;
            Horse&h=horses_[best];
            h.hitched=true;h.hitch_x=post.x;h.hitch_y=post.y;
            h.has_stand=false;h.wait=0;h.moving=false;
            if(std::getenv("BP_TRACE"))fprintf(stderr,"HORSE HITCH idx=%d from %.0f,%.0f post %.0f,%.0f\n",best,h.x,h.y,post.x,post.y);
            post.ids.push_back(best);
        }
        // Stand around the post on the camp side (away from a perimeter
        // wall), about 4-5 blocks out, fanned across the inward direction.
        float base=0.0f;
        bool have_inward=false;
        if(settlements_){
            const Settlement*best=nullptr;float bd=1e30f;
            for(int si=0;si<settlements_->count();si++){
                const Settlement*sm=settlements_->get(si);if(!sm)continue;
                float d=std::hypot(sm->x-post.x,sm->y-post.y);
                if(d<bd&&d<=std::max(2500.0f,sm->clear_radius+500.0f)){bd=d;best=sm;}
            }
            if(best&&bd>1.0f){base=std::atan2(best->y-post.y,best->x-post.x);have_inward=true;}
        }
        if(!have_inward){
            uint32_t ph=((uint32_t)(int)std::floor(post.x/32.0f)*374761393u)^((uint32_t)(int)std::floor(post.y/32.0f)*668265263u);
            base=(float)(ph%6283u)/1000.0f;
        }
        for(size_t k=0;k<post.ids.size()&&k<(size_t)POST_CAP;k++){
            Horse&h=horses_[post.ids[k]];
            float ang=base+POST_SLOT_ANGLES[k];
            h.stand_x=post.x+std::cos(ang)*POST_STAND_R;
            h.stand_y=post.y+std::sin(ang)*POST_STAND_R;
            h.has_stand=true;
        }
    }
    for(size_t hi=0;hi<horses_.size();++hi){
        auto&h=horses_[hi];
        if((int)hi==mounted_)continue;
        if(h.reserved_by>=0)continue;
        if(h.breeding)continue;
        // Keep every horse on land, away from every shoreline, including
        // loaded saves.
        bp_clamp_inland(h.x,h.y,(int)seed_,55.0f);
        if(h.hitched){
            float tx=h.has_stand?h.stand_x:h.hitch_x;
            float ty=h.has_stand?h.stand_y:h.hitch_y;
            float dx=tx-h.x,dy=ty-h.y,d=std::sqrt(dx*dx+dy*dy);
            bool was_moving=h.moving;
            if(d>3.0f){
                float sp=std::min(110.0f,std::max(70.0f,d*0.9f));
                float step=std::min(d-2.0f,sp*dt);
                bool moved=horse_move_toward(h,tx,ty,step,std::atan2(dy,dx),false);
                h.moving=moved;if(moved)h.phase+=dt*8.0f;
            } else {
                float r=horse_radius(h);
                if(!horse_blocked(tx,ty,r)&&bp_shore_dist(tx,ty,(int)seed_)>=55.0f){h.x=tx;h.y=ty;}
                if(was_moving&&std::getenv("BP_TRACE"))fprintf(stderr,"HORSE ARRIVED idx=%d post %.0f,%.0f at %.0f,%.0f\n",(int)hi,h.hitch_x,h.hitch_y,h.x,h.y);
                h.moving=false;
            }
            h.yaw=std::atan2(h.hitch_y-h.y,h.hitch_x-h.x);
            continue;
        }
        if(h.wait>0.0f){h.wait=std::max(0.0f,h.wait-dt);h.moving=false;continue;}
        // only horses that do not belong to a European settlement yet are
        // drawn to the nearest wheat-producing settlement
        if(assign[hi]<0&&!camps.empty()){
            int best=-1;float bd=90000.0f/BP_WORLD_SCALE;
            for(size_t ci=0;ci<camps.size();ci++){
                if(!camps[ci].wheat)continue;
                float ddx=camps[ci].x-h.x,ddy=camps[ci].y-h.y,dd=std::sqrt(ddx*ddx+ddy*ddy);
                if(dd<bd){bd=dd;best=(int)ci;}
            }
            if(best>=0){
                const CampInfo&at=camps[best];
                float want_r=at.r+240.0f;
                if(std::hypot(h.home_x-at.x,h.home_y-at.y)>want_r+900.0f){
                    float ang=(bd>0.001f)?std::atan2(h.y-at.y,h.x-at.x):0.0f;
                    h.home_x=at.x+std::cos(ang)*want_r;
                    h.home_y=at.y+std::sin(ang)*want_r;
                    h.waypoint=0;
                }
            }
        }
        int wi=h.waypoint&3;
        float tx=h.home_x+HORSE_WAYPOINTS[wi][0];
        float ty=h.home_y+HORSE_WAYPOINTS[wi][1];
        bp_clamp_inland(tx,ty,(int)seed_,55.0f);
        float dx=tx-h.x,dy=ty-h.y,d=std::sqrt(dx*dx+dy*dy);
        if(d<10.0f){h.wait=1.4f;h.waypoint=(h.waypoint+1)&3;h.moving=false;continue;}
        if(d>0.001f){
            // horses travelling to a wheat settlement (far from their home
            // pasture) trot there noticeably faster than normal grazing speed
            float sp=(std::hypot(h.x-h.home_x,h.y-h.home_y)>300.0f)?120.0f:HORSE_SPEED;
            bool moved=horse_move_toward(h,tx,ty,std::min(d,sp*dt),std::atan2(dy,dx),true);
            h.moving=moved;
        } else h.moving=false;
        h.phase+=dt*7.0f;
    }
    // Horse bodies are physical capsules.  Resolve herd overlap after all
    // movement, including hitched and delivery-ridden horses, so two horses
    // cannot occupy the same body space.  Heads remain free to lean together
    // during breeding because the capsule covers only the barrel/legs.
    std::chrono::steady_clock::time_point _hp0;
    if(g_h_prof)_hp0=std::chrono::steady_clock::now();
    for(int pass=0;pass<3;pass++){
        for(size_t i=0;i<horses_.size();i++)for(size_t j=i+1;j<horses_.size();j++){
            Horse&a=horses_[i];Horse&b=horses_[j];
            float sa=horse_scale_for(a.baby,a.age)/HORSE_SCALE;
            float sb=horse_scale_for(b.baby,b.age)/HORSE_SCALE;
            // Cheap reject: the capsules cannot touch beyond ~56*(sa+sb).
            {float rx=a.x-b.x,ry=a.y-b.y;float reach=58.0f*(sa+sb);if(rx*rx+ry*ry>reach*reach)continue;}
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
            float ax0=a.x,ay0=a.y,bx0=b.x,by0=b.y;
            a.x-=nx*push;a.y-=ny*push;b.x+=nx*push;b.y+=ny*push;
            bp_clamp_inland(a.x,a.y,(int)seed_,55.0f);
            bp_clamp_inland(b.x,b.y,(int)seed_,55.0f);
            if(horse_blocked(a.x,a.y,horse_radius(a))){a.x=ax0;a.y=ay0;}
            if(horse_blocked(b.x,b.y,horse_radius(b))){b.x=bx0;b.y=by0;}
        }
    }
    if(g_h_prof){g_h_prof_pair+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-_hp0).count();double _hu_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-_hu0).count();g_h_prof_upd_sum+=_hu_ms;if(_hu_ms>g_h_prof_upd_max)g_h_prof_upd_max=_hu_ms;g_h_prof_updates++;}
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
    mounted_=index;horses_[index].wait=0.0f;horses_[index].moving=false;horses_[index].hitched=false;horses_[index].nav_n=0;horses_[index].nav_i=0;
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
    auto&h=horses_[best];h.hitched=true;h.hitch_x=post_x;h.hitch_y=post_y;h.has_stand=false;h.wait=0;h.moving=false;
    return true;
}
int HorseSystem::reserve_free_horse(float x,float y,float radius,int npc){
    int best_free=-1,best_hitched=-1;float bd_free=radius,bd_hitched=radius;
    for(size_t i=0;i<horses_.size();i++){
        Horse&h=horses_[i];
        if(h.baby||h.breeding||h.reserved_by>=0||(int)i==mounted_)continue;
        float d=std::hypot(h.x-x,h.y-y);
        if(h.hitched){if(d<=bd_hitched){bd_hitched=d;best_hitched=(int)i;}}
        else if(d<=bd_free){bd_free=d;best_free=(int)i;}
    }
    int best=best_hitched>=0?best_hitched:best_free;
    if(best>=0){Horse&h=horses_[best];h.hitched=false;h.has_stand=false;h.reserved_by=npc;h.nav_n=0;h.nav_i=0;}
    return best;
}
void HorseSystem::move_reserved_horse(int index,float x,float y,float yaw){
    if(index<0||index>=(int)horses_.size())return;
    Horse&h=horses_[index];
    if(h.reserved_by<0)return;
    float d=std::hypot(x-h.x,y-h.y);
    bool moved=horse_move_toward(h,x,y,d,std::atan2(y-h.y,x-h.x),false);
    h.yaw=yaw;
    if(moved){h.phase+=0.3f;h.moving=true;}else h.moving=false;
    h.hitched=false;h.has_stand=false;
}
void HorseSystem::halt_reserved_horse(int index){
    if(index<0||index>=(int)horses_.size())return;
    Horse&h=horses_[index];h.moving=false;h.nav_n=0;h.nav_i=0;
}
bool HorseSystem::reserved_horse_position(int index,float&x,float&y) const{
    if(index<0||index>=(int)horses_.size())return false;
    const Horse&h=horses_[index];
    if(h.reserved_by<0)return false;
    x=h.x;y=h.y;return true;
}
void HorseSystem::release_npc_horse(int index){
    if(index<0||index>=(int)horses_.size())return;
    Horse&h=horses_[index];h.reserved_by=-1;h.hitched=false;h.has_stand=false;h.wait=0.0f;h.moving=false;h.nav_n=0;h.nav_i=0;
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
    horses_[best].reserved_by=npc;horses_[best].hitched=false;horses_[best].has_stand=false;horses_[best].wait=0;horses_[best].moving=false;horses_[best].nav_n=0;horses_[best].nav_i=0;
    return best;
}
void HorseSystem::move_delivery_horse(int index,float x,float y,float yaw){
    if(index<0||index>=(int)horses_.size())return;Horse&h=horses_[index];if(h.reserved_by<0)return;
    float d=std::hypot(x-h.x,y-h.y);
    bool moved=horse_move_toward(h,x,y,d,std::atan2(y-h.y,x-h.x),false);
    h.yaw=yaw;
    if(moved){h.phase+=0.2f;h.moving=true;}else h.moving=false;
    h.nav_n=0;
}
void HorseSystem::release_delivery_horse(int index){
    if(index<0||index>=(int)horses_.size())return;Horse&h=horses_[index];
    if(h.reserved_by<0)return;h.reserved_by=-1;h.hitched=false;h.has_stand=false;h.wait=0;h.moving=false;h.nav_n=0;h.nav_i=0;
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
        bool moved=horse_move_toward(h,h.x+dx*speed*dt,h.y+dy*speed*dt,speed*dt,std::atan2(dy,dx),true);
        if(moved)h.phase+=dt*(sprint?20.0f:12.0f);
        h.moving=moved;
    } else h.moving=false;
}
static void addRope(std::vector<SceneTri>&out,HVec a,HVec b,const HorseCamera&cam,int W,int H){
    // Thin camera-facing screen ribbon; a rope, not a second character.
    float f=W*.5f/fov_tan();
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
    auto P=[&](HVec p,float&sx,float&sy,float&d){float dx=p.x-cam.x,dy=p.y-cam.y,dz=p.z-cam.z;d=fx*dx+fy*dy+fz*dz;if(d<4)return false;float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;sx=W*.5f+f*xx/d;sy=H*.5f-f*yy/d;return true;};
    float ax,ay,ad,bx,by,bd;if(!P(a,ax,ay,ad)||!P(b,bx,by,bd))return;
    float dx=bx-ax,dy=by-ay,len=std::sqrt(dx*dx+dy*dy);if(len<0.01f)return;
    float nx=-dy/len*3.4f,ny=dx/len*3.4f;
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
        float hop=0.0f,rock=0.0f;
        if(h.moving){
            // goofy strut: whole horse hops and rocks while the legs flail
            hop=std::fabs(std::sin(h.phase))*24.0f*scale;
            rock=std::sin(h.phase)*0.13f;
        }
        for(int i=0;i<HORSE_TRIANGLE_COUNT;i++){
            const HorseTriangle&t=HORSE_TRIANGLES[i];
            HVec a,b,c;
            if(t.group==6){
                a=head_transform({t.ax,t.ay,t.az},h.head_yaw,h.head_pitch,h.yaw,scale,hop,rock);
                b=head_transform({t.bx,t.by,t.bz},h.head_yaw,h.head_pitch,h.yaw,scale,hop,rock);
                c=head_transform({t.cx,t.cy,t.cz},h.head_yaw,h.head_pitch,h.yaw,scale,hop,rock);
            }else{
                a=leg_transform({t.ax,t.ay,t.az},h.yaw,h.phase,t.group,scale,hop,rock,h.moving?1.0f:0.0f);
                b=leg_transform({t.bx,t.by,t.bz},h.yaw,h.phase,t.group,scale,hop,rock,h.moving?1.0f:0.0f);
                c=leg_transform({t.cx,t.cy,t.cz},h.yaw,h.phase,t.group,scale,hop,rock,h.moving?1.0f:0.0f);
            }
            a.x+=h.x;a.y+=h.y;b.x+=h.x;b.y+=h.y;c.x+=h.x;c.y+=h.y;
            addTri(out,a,b,c,t.r,t.g,t.b,cam,W,H);
        }
        if(h.hitched){
            // Rope end sits on the actual front of the authored muzzle mesh,
            // transformed by the same head yaw/pitch as the drawn head.
            static const HVec MOUTH={107.6f,-4.4f,107.8f};
            HVec mo=head_transform(MOUTH,h.head_yaw,h.head_pitch,h.yaw,scale,hop,rock);
            HVec mouth{h.x+mo.x,h.y+mo.y,mo.z};
            HVec post{h.hitch_x,h.hitch_y,HORSE_POST_ROPE_Z};
            addRope(out,mouth,post,cam,W,H);
        }
    }
}
static bool horse_project(int W,int H,const HorseCamera&cam,float wx,float wy,float wz,float&sx,float&sy){
    float f=W*.5f/fov_tan();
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
    auto hearts_for=[&](int ia,int ib){
        if(ia<0||ib<0||ia>=(int)horses_.size()||ib>=(int)horses_.size())return;
        const Horse*parents[2]={&horses_[ia],&horses_[ib]};
        for(int p=0;p<2;p++){
            const Horse&h=*parents[p];float sc=horse_scale_for(h.baby,h.age);
            float sx,sy;if(!horse_project(W,H,cam,h.x,h.y,170.0f*sc,sx,sy))continue;
            for(int i=0;i<2;i++){
                float phase=std::fmod(time*1.3f+i*0.5f+p*0.23f,1.0f);
                draw_heart_pixel(r,(int)(sx+(i-0.5f)*12.0f),(int)(sy-24.0f-phase*14.0f),2);
            }
        }
    };
    if(breed_a_>=0&&breed_b_>=0&&breed_a_<(int)horses_.size()&&breed_b_<(int)horses_.size()){
        hearts_for(breed_a_,breed_b_);
        return;
    }
    for(auto&pr:npc_breeds_)hearts_for(pr.a,pr.b);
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
    horses_.clear();breed_first_=breed_a_=breed_b_=-1;breed_timer_=breed_select_timer_=0.0f;npc_breeds_.clear();uint32_t n=0;rpod(i,n);
    for(uint32_t k=0;k<n;k++){
        Horse h;rpod(i,h.x);rpod(i,h.y);rpod(i,h.yaw);rpod(i,h.phase);rpod(i,h.wait);rpod(i,h.home_x);rpod(i,h.home_y);rpod(i,h.waypoint);rpod(i,h.moving);rpod(i,h.hitched);rpod(i,h.hitch_x);rpod(i,h.hitch_y);rpod(i,h.baby);rpod(i,h.age);horses_.push_back(h);
    }
}
