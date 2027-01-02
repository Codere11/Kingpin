#include "fov.hpp"
#include "npc.hpp"
#include "npc_mesh.hpp"
#include "european_npc_assets.hpp"
#include "native_npc_assets.hpp"
#include "unarmored_npc_assets.hpp"
#include <set>
#include <algorithm>
#include "settlements.hpp"
#include "workbench.hpp"
#include "camp_template.hpp"
#include "blocks.hpp"
#include "chest.hpp"
#include "trees.hpp"
#include "factions.hpp"
#include "biomes.hpp"
#include <cmath>
#include <chrono>
#include <algorithm>
#include <map>
#include <unordered_map>
#include "quality.hpp"
#include "delivery.hpp"
#include "market.hpp"
#include "ship.hpp"
#include "horse.hpp"
#include "gl_scene.hpp"
#include "pomegranade_assets.hpp"
#include "guitar_mesh_assets.hpp"
#include "bottle_mesh_assets.hpp"
#include "ship_mesh_assets.hpp"
static const float NPC_W=64.0f, NPC_H=64.0f, NPC_R=13.0f;
static const int NPC_FRAME=32, NPC_DIRS=8, NPC_VARIANTS=4;
// European names per faction (1 Mingland-England, 2 Cance-France,
// 3 Krain-Spain, 4 Tortugal-Portugal).
static const char* FACTION_FIRST[5][10]={
    {"","","","","","","","","",""},
    {"JOHN","WILLIAM","THOMAS","HENRY","EDWARD","ROBERT","RICHARD","GEORGE","MARY","ANNE"},
    {"PIERRE","JEAN","LOUIS","HENRI","JACQUES","ANTOINE","OLIVIER","MARCEL","MARIE","JEANNE"},
    {"DIEGO","JUAN","CARLOS","PEDRO","MIGUEL","ALONSO","RODRIGO","ANDRES","MARIA","ISABEL"},
    {"JOAO","MANUEL","AFONSO","DUARTE","GONCALO","TIAGO","RODRIGO","VASCO","MARIA","ISABEL"}};
static const char* FACTION_LAST[5][10]={
    {"","","","","","","","","",""},
    {"SMITH","TAYLOR","BROWN","TURNER","HAWKER","CARTER","WRIGHT","FOSTER","BAKER","MASON"},
    {"LEROY","MOREAU","DUPONT","LAURENT","GARNIER","DUBOIS","CHEVAL","ROUSSEAU","MARCHAND","BEAUMONT"},
    {"CASTILLO","VARGAS","MENDOZA","HERRERA","SOLANO","CABRERA","NAVARRO","CORTES","SALAZAR","DELGADO"},
    {"FERREIRA","PEREIRA","OLIVEIRA","COSTA","ALMEIDA","CARVALHO","GOMES","LOPES","MARTINS","SOUSA"}};
static std::string faction_person_name(int fac,int idx){
    if(fac<1||fac>4)return "";
    int f=((idx%10)+10)%10, l=(((idx/10)%10)+10)%10;
    return std::string(FACTION_FIRST[fac][f])+" "+FACTION_LAST[fac][l];
}
void draw5(SDL_Renderer*,const std::string&,int,int,int,Uint8,Uint8,Uint8);
static const int NPC_ROWS=4;
static const float NPC_SHEET_W=NPC_FRAME*NPC_DIRS*NPC_VARIANTS;
static int crop_seed_item(int kind){
    switch(kind){case 0:return 33;case 1:return 9;case 2:return 10;case 3:return 11;case 4:return 12;case 5:return 13;case 6:return 15;case 7:return 17;case 8:return 19;case 9:return 21;case 10:return 22;case 11:return 23;case 17:return 24;case 16:return 26;case 18:return 87;case 19:return 88;case 20:return 92;case 21:return 93;default:return 0;}
}
static int crop_food_item(int kind){
    switch(kind){case 0:return 8;case 2:return 29;case 4:return 30;case 8:return 18;case 10:return 5;case 7:return 16;case 17:return 28;case 18:return 84;case 20:return 89;default:return 0;}
}
static bool is_food_id(int id){return id==8||id==29||id==30||id==18||id==5||id==28||id==84||id==89||id==16;}
static bool take_npc_item(NpcSystem::Npc&n,int id,int amount){
    int left=amount;for(int i=0;i<16&&left>0;i++)if(n.inv[i]==id){int k=std::min(left,n.inv_count[i]);n.inv_count[i]-=k;left-=k;if(n.inv_count[i]<=0){n.inv[i]=0;n.inv_count[i]=0;}}return left==0;
}
static int crop_leaf_item(int kind){switch(kind){case 1:return 7;case 3:return 31;case 5:return 32;case 7:return 16;case 9:return 20;case 11:return 6;case 16:return 25;case 19:return 85;case 21:return 90;default:return 0;}}
static bool add_npc_item(NpcSystem::Npc&n,int id,int amount,int grade=-1){
    if(id<=0||amount<=0)return false;
    for(int i=0;i<16&&amount>0;i++)if(n.inv[i]==id&&n.inv_count[i]<100){
        int k=std::min(amount,100-n.inv_count[i]);
        if(grade>=0){if(n.inv_grade[i]<0)n.inv_grade[i]=grade;else n.inv_grade[i]=quality_merge(n.inv_grade[i],n.inv_count[i],grade,k);}
        n.inv_count[i]+=k;amount-=k;
    }
    for(int i=0;i<16&&amount>0;i++)if(n.inv[i]==0){int k=std::min(amount,100);n.inv[i]=id;n.inv_count[i]=k;n.inv_grade[i]=grade;amount-=k;}
    return amount==0;
}
static bool take_any_food(NpcSystem::Npc&n){for(int i=0;i<16;i++)if(is_food_id(n.inv[i])&&n.inv_count[i]>0){n.inv_count[i]--;if(n.inv_count[i]<=0)n.inv[i]=0;return true;}return false;}



static int npc_item_count(const NpcSystem::Npc&n,int id){int c=0;for(int i=0;i<16;i++)if(n.inv[i]==id)c+=n.inv_count[i];return c;}
static int npc_take_item(NpcSystem::Npc&n,int id,int amount,int*out_grade=nullptr){
    int left=amount,got=0;long long gs=0;
    for(int i=0;i<16&&left>0;i++)if(n.inv[i]==id&&n.inv_count[i]>0){
        int k=std::min(left,n.inv_count[i]);int g=n.inv_grade[i]>=0?n.inv_grade[i]:3;
        n.inv_count[i]-=k;left-=k;got+=k;gs+=(long long)g*k;
        if(n.inv_count[i]<=0){n.inv[i]=0;n.inv_count[i]=0;n.inv_grade[i]=-1;}
    }
    if(out_grade)*out_grade=got>0?(int)std::llround((double)gs/got):3;
    return got;
}
static bool npc_is_food(int id){return id==8||id==5||id==29||id==30||id==18||id==28||id==84||id==89||id==16;}
static bool npc_is_leaf(int id){return id==7||id==6||id==31||id==32||id==20||id==25||id==16||id==85||id==90;}
static bool npc_is_seed(int id){return (id>=9&&id<=26)||id==33||id==87||id==88||id==92||id==93;}
static bool npc_is_artisan_out(int id){return (id>=54&&id<=58)||id==78||id==79||id==80||id==94||id==95||id==96;}
static bool npc_is_drink(int id){return (id>=59&&id<=64)||(id>=67&&id<=73)||id==81||id==82||id==97||id==98;}
static bool npc_is_good(int id){return (id>=54&&id<=64)||(id>=67&&id<=82)||id==94||id==95||id==96||id==97||id==98;}
static const int WORKER_HAUL=300;
static const float FOOD_BREAK_HUNGER=80.0f;
static int npc_room_for(const NpcSystem::Npc&n,int id){
    int room=0;
    for(int i=0;i<16;i++){
        if(n.inv_count[i]<=0)room+=100;
        else if(n.inv[i]==id)room+=100-n.inv_count[i];
    }
    return room;
}
static BlockWorld* g_npc_blocks=nullptr;
static WorkbenchSystem* g_npc_wb=nullptr;
static int g_npc_seed=0;
static std::unordered_map<uint64_t,float> g_npc_shore_cache;
static int g_npc_shore_cache_seed=-1;
static float npc_shore_cell_dist(int cx,int cy){
    if(g_npc_shore_cache_seed!=g_npc_seed){g_npc_shore_cache.clear();g_npc_shore_cache_seed=g_npc_seed;}
    uint64_t key=((uint64_t)(uint32_t)cx<<32)|(uint32_t)cy;
    auto it=g_npc_shore_cache.find(key);
    if(it!=g_npc_shore_cache.end())return it->second;
    float d=bp_shore_dist((cx+0.5f)*32.0f,(cy+0.5f)*32.0f,g_npc_seed);
    g_npc_shore_cache.emplace(key,d);
    return d;
}
static bool npc_cell_on_land(int cx,int cy){
    if(!g_npc_seed)return true;
    return npc_shore_cell_dist(cx,cy)>=50.0f;
}
static bool npc_pos_on_land(float x,float y){
    if(!g_npc_seed)return true;
    return npc_cell_on_land((int)std::floor(x/32.0f),(int)std::floor(y/32.0f));
}
static int npc_state_owner(const SettlementSystem&ss,float x,float y){
    int best=-1;float bd=1e30f;
    for(int i=0;i<ss.count();i++){
        const Settlement*s=ss.get(i);if(!s)continue;
        float dx=x-s->x,dy=y-s->y,d=dx*dx+dy*dy;
        if(d<bd){bd=d;best=i;}
    }
    return best;
}
const NpcSystem::WallBoundary& NpcSystem::wall_boundary(int si) const{
    if(si<0||!settlements_){
        static WallBoundary empty;return empty;
    }
    if(si>=(int)wall_bounds_.size())wall_bounds_.resize(si+1);
    WallBoundary&wb=wall_bounds_[si];
    double now=(double)SDL_GetTicks()/1000.0;
    if(wb.ready&&now-wb.stamp<1.5)return wb;
    wb.ready=true;wb.stamp=now;wb.has_walls=false;wb.hull.clear();wb.radius=0.0f;
    const Settlement*ss=settlements_->get(si);
    if(!ss)return wb;
    wb.cx=ss->x;wb.cy=ss->y;
    std::vector<std::pair<int,int>> cells;
    if(workbenches_){
        float lim=std::max(5000.0f,ss->clear_radius+1500.0f);
        for(auto&w:workbenches_->all()){
            if(w.kind!=8)continue;
            float wx=(w.bx+0.5f)*32.0f,wy=(w.by+0.5f)*32.0f;
            if(std::hypot(wx-ss->x,wy-ss->y)>lim)continue;
            cells.push_back({w.bx,w.by});
        }
    }
    std::sort(cells.begin(),cells.end());
    cells.erase(std::unique(cells.begin(),cells.end()),cells.end());
    if(cells.size()>=3){
        struct P{float x,y;};
        std::vector<P> pts;pts.reserve(cells.size());
        for(auto&c:cells)pts.push_back({(c.first+0.5f)*32.0f,(c.second+0.5f)*32.0f});
        std::sort(pts.begin(),pts.end(),[](const P&a,const P&b){return a.x<b.x||(a.x==b.x&&a.y<b.y);});
        auto cross=[&](const P&o,const P&a,const P&b){return (a.x-o.x)*(b.y-o.y)-(a.y-o.y)*(b.x-o.x);};
        std::vector<P> hull;hull.reserve(pts.size()*2);
        for(auto&p:pts){
            while(hull.size()>=2&&cross(hull[hull.size()-2],hull.back(),p)<=0.0f)hull.pop_back();
            hull.push_back(p);
        }
        size_t lower=hull.size()+1;
        for(int i=(int)pts.size()-2;i>=0;i--){
            auto&p=pts[i];
            while(hull.size()>=lower&&cross(hull[hull.size()-2],hull.back(),p)<=0.0f)hull.pop_back();
            hull.push_back(p);
        }
        if(hull.size()>1)hull.pop_back();
        if(hull.size()>=3){
            wb.has_walls=true;
            float area2=0.0f;
            for(size_t i=0;i<hull.size();i++){auto&a=hull[i];auto&b=hull[(i+1)%hull.size()];area2+=a.x*b.y-b.x*a.y;}
            if(area2<0.0f)std::reverse(hull.begin(),hull.end());
            float maxr=0.0f;
            for(auto&p:hull){wb.hull.push_back({p.x,p.y});maxr=std::max(maxr,std::hypot(p.x-ss->x,p.y-ss->y));}
            wb.radius=maxr;
        }
    }
    if(!wb.has_walls)wb.radius=std::max(280.0f,ss->ring*32.0f*1.15f);
    return wb;
}
bool NpcSystem::in_settlement_walls(int si,float x,float y,float margin) const{
    const WallBoundary&wb=wall_boundary(si);
    if(!wb.has_walls){
        return std::hypot(x-wb.cx,y-wb.cy)<wb.radius+margin;
    }
    if(wb.hull.size()<3)return false;
    // Convex hull is CCW: point is inside (or within margin of an edge) when
    // it is on the left of every edge.
    for(size_t i=0;i<wb.hull.size();i++){
        auto&a=wb.hull[i];auto&b=wb.hull[(i+1)%wb.hull.size()];
        float ex=b.first-a.first,ey=b.second-a.second;
        float len=std::hypot(ex,ey);if(len<1e-4f)continue;
        float cr=ex*(y-a.second)-ey*(x-a.first);
        if(cr < -margin*len)return false;
    }
    return true;
}
float NpcSystem::settlement_wall_extent(int si,float fx,float fy) const{
    const WallBoundary&wb=wall_boundary(si);
    float fl=std::hypot(fx,fy);if(fl<1e-4f)return wb.radius;
    fx/=fl;fy/=fl;
    if(!wb.has_walls)return wb.radius;
    float d=0.0f;
    for(auto&p:wb.hull)d=std::max(d,(p.first-wb.cx)*fx+(p.second-wb.cy)*fy);
    return d;
}
static double g_nav_ms=0.0;
static double g_upd_loop_ms=0.0,g_fb_ms=0.0,g_rest_ms=0.0;
static int g_nav_paths=0,g_nav_fail=0;
static double g_prof_upd_ms=0.0,g_prof_upd_max=0.0,g_prof_move_ms=0.0,g_prof_unstick_ms=0.0,g_prof_ai_ms=0.0;
static long long g_prof_updates=0,g_prof_move_calls=0,g_prof_unsticks=0;
static const bool g_npc_prof=std::getenv("BP_PROFILE")!=nullptr;
void NpcSystem::profile_take(ProfileStats& o){
    o.upd_sum=g_prof_upd_ms;o.upd_max=g_prof_upd_max;o.updates=(int)g_prof_updates;
    o.loop_sum=g_upd_loop_ms;o.fb_sum=g_fb_ms;o.rest_sum=g_rest_ms;
    o.nav_sum=g_nav_ms;o.paths=g_nav_paths;o.fail=g_nav_fail;
    o.move_sum=g_prof_move_ms;o.move_calls=(int)g_prof_move_calls;
    o.unstick_sum=g_prof_unstick_ms;o.unsticks=(int)g_prof_unsticks;o.ai_sum=g_prof_ai_ms;
    g_prof_upd_ms=0.0;g_prof_upd_max=0.0;g_prof_updates=0;
    g_upd_loop_ms=0.0;g_fb_ms=0.0;g_rest_ms=0.0;g_nav_ms=0.0;g_nav_paths=0;g_nav_fail=0;
    g_prof_move_ms=0.0;g_prof_move_calls=0;g_prof_unstick_ms=0.0;g_prof_unsticks=0;g_prof_ai_ms=0.0;
}
void NpcSystem::set_blocks(BlockWorld*b){blocks_=b;g_npc_blocks=b;}
void NpcSystem::set_workbenches(WorkbenchSystem*wb){workbenches_=wb;g_npc_wb=wb;}
static bool npc_cell_passable(BlockWorld*b,int bx,int by,float zref,float&outz){
    outz=0.0f;
    if(b){
        uint32_t mask=b->column_mask(bx,by);
        int maxbz=(int)std::floor((zref+32.01f)/32.0f)-1;
        uint32_t allow=0;
        if(maxbz>=0){if(maxbz>31)maxbz=31;allow=mask&((maxbz>=31)?0xFFFFFFFFu:((1u<<(maxbz+1))-1u));}
        int h=allow?(31-__builtin_clz(allow)):-1;
        outz=h>=0?(float)(h+1)*32.0f:0.0f;
        int start=h+1;
        if(start<=31){
            uint32_t above=(start==0)?mask:(mask&~((1u<<start)-1u));
            uint32_t check=(1u<<start);if(start+1<32)check|=(1u<<(start+1));
            if(above&check)return false;
        }
    } else outz=zref;
    if(g_npc_wb&&g_npc_wb->wall_blocks(bx,by,outz))return false;
    return true;
}
static bool npc_point_clear(BlockWorld*b,float x,float y,float zref){
    static const float ox[9]={0.0f,10.0f,-10.0f,0.0f,0.0f,7.0f,7.0f,-7.0f,-7.0f};
    static const float oy[9]={0.0f,0.0f,0.0f,10.0f,-10.0f,7.0f,-7.0f,7.0f,-7.0f};
    for(int i=0;i<9;i++){
        int bx=(int)std::floor((x+ox[i])/32.0f),by=(int)std::floor((y+oy[i])/32.0f);
        float z2;if(!npc_cell_passable(b,bx,by,zref,z2))return false;
    }
    return true;
}
static bool npc_cell_clear_at(BlockWorld*b,float x,float y,float zref,float&outz){
    int bx=(int)std::floor(x/32.0f),by=(int)std::floor(y/32.0f);
    if(!npc_cell_passable(b,bx,by,zref,outz))return false;
    return npc_point_clear(b,x,y,outz);
}
// Put an NPC back on the nearest valid spot if a placed wall/house or a
// previous large step left him overlapping solid geometry.
static bool npc_unstick(NpcSystem::Npc&n){
    BlockWorld*b=g_npc_blocks;
    if(!b&&!g_npc_wb)return false;
    float z2=0.0f;
    if(npc_cell_clear_at(b,n.x,n.y,n.z,z2)){n.z=z2;return false;}
    float ox=n.x,oy=n.y;
    auto find_on_ring=[&](float cx,float cy,float maxr,float&fx,float&fy,float&fz)->bool{
        for(float r=4.0f;r<=maxr;r+=4.0f){
            int steps=std::max(8,(int)(2.0f*3.14159265f*r/8.0f));
            for(int k=0;k<steps;k++){
                float a=2.0f*3.14159265f*(float)k/(float)steps;
                float x=cx+std::cos(a)*r,y=cy+std::sin(a)*r;
                if(!npc_pos_on_land(x,y))continue;
                float zz=0.0f;
                if(!npc_cell_clear_at(b,x,y,n.z,zz))continue;
                fx=x;fy=y;fz=zz;return true;
            }
        }
        return false;
    };
    float fx,fy,fz;
    if(find_on_ring(ox,oy,192.0f,fx,fy,fz)){n.x=fx;n.y=fy;n.z=fz;n.nav_n=0;return true;}
    if(find_on_ring(n.home_x,n.home_y,192.0f,fx,fy,fz)){n.x=fx;n.y=fy;n.z=fz;n.nav_n=0;return true;}
    return false;
}
static bool npc_segment_cells(BlockWorld*b,float x0,float y0,float x1,float y1,float zref){
    int bx=(int)std::floor(x0/32.0f),by=(int)std::floor(y0/32.0f);
    int ex=(int)std::floor(x1/32.0f),ey=(int)std::floor(y1/32.0f);
    float z2;
    if(!npc_cell_on_land(bx,by)||!npc_cell_passable(b,bx,by,zref,z2))return false;
    if(bx==ex&&by==ey)return npc_cell_on_land(ex,ey)&&npc_cell_passable(b,ex,ey,zref,z2);
    float dx=x1-x0,dy=y1-y0;
    int sx=dx>0?1:(dx<0?-1:0),sy=dy>0?1:(dy<0?-1:0);
    float adx=std::fabs(dx),ady=std::fabs(dy);
    float tmx=sx?(sx>0?((bx+1)*32.0f-x0):(x0-bx*32.0f))/adx:1e30f;
    float tmy=sy?(sy>0?((by+1)*32.0f-y0):(y0-by*32.0f))/ady:1e30f;
    float tdx=sx?32.0f/adx:1e30f,tdy=sy?32.0f/ady:1e30f;
    int guard=0;
    while((bx!=ex||by!=ey)&&guard++<256){
        if(sx&&sy&&std::fabs(tmx-tmy)<1e-5f){
            if(!npc_cell_passable(b,bx+sx,by,zref,z2))return false;
            if(!npc_cell_passable(b,bx,by+sy,zref,z2))return false;
            bx+=sx;by+=sy;tmx+=tdx;tmy+=tdy;
        } else if(tmx<tmy){bx+=sx;tmx+=tdx;}
        else{by+=sy;tmy+=tdy;}
        if(!npc_cell_on_land(bx,by)||!npc_cell_passable(b,bx,by,zref,z2))return false;
    }
    return true;
}
static bool npc_segment_passable(BlockWorld*b,float x0,float y0,float x1,float y1,float zref){
    if(!npc_point_clear(b,x0,y0,zref)||!npc_point_clear(b,x1,y1,zref))return false;
    float seglen=std::hypot(x1-x0,y1-y0);
    int rsamples=std::max(1,(int)std::ceil(seglen/12.0f));
    for(int i=1;i<rsamples;i++){
        float t=(float)i/(float)rsamples;
        if(!npc_point_clear(b,x0+(x1-x0)*t,y0+(y1-y0)*t,zref))return false;
    }
    return npc_segment_cells(b,x0,y0,x1,y1,zref);
}
static bool npc_build_path(NpcSystem::Npc&n,int gx,int gy){
    auto _t0=std::chrono::steady_clock::now();
    struct _T{std::chrono::steady_clock::time_point t;~_T(){g_nav_ms+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();}} _tt{_t0};
    BlockWorld*b=g_npc_blocks;if(!b&&!g_npc_wb){g_nav_fail++;return false;}
    int sx=(int)std::floor(n.x/32.0f),sy=(int)std::floor(n.y/32.0f);
    if(sx==gx&&sy==gy){n.nav_n=0;return false;}
    const int R=48,W=2*R+1;
    static int parent[W*W],seen[W*W],q[W*W];
    static int stamp=0;
    stamp++;if(stamp>=2000000000){for(int i=0;i<W*W;i++)seen[i]=0;stamp=1;}
    auto idx=[&](int x,int y){int dx=x-sx,dy=y-sy;if(dx<-R||dx>R||dy<-R||dy>R)return -1;return (dy+R)*W+(dx+R);};
    int goalx=gx,goaly=gy;float tz;
    if(!npc_cell_on_land(gx,gy)||!npc_cell_passable(b,gx,gy,n.z,tz)){
        bool found=false;
        for(int r=1;r<=3&&!found;r++)for(int dx=-r;dx<=r&&!found;dx++)for(int dy=-r;dy<=r&&!found;dy++){
            if(std::max(std::abs(dx),std::abs(dy))!=r)continue;
            if(npc_cell_on_land(gx+dx,gy+dy)&&npc_cell_passable(b,gx+dx,gy+dy,n.z,tz)){goalx=gx+dx;goaly=gy+dy;found=true;}
        }
        if(!found){g_nav_fail++;return false;}
    }
    if(!npc_cell_on_land(sx,sy)){g_nav_fail++;return false;}
    int si=idx(sx,sy),gi=idx(goalx,goaly);
    if(si<0||gi<0){g_nav_fail++;return false;}
    seen[si]=stamp;parent[si]=-1;q[0]=si;int qh=0,qt=1,visited=0;
    static const int dxs[4]={1,-1,0,0},dys[4]={0,0,1,-1};
    while(qh<qt&&visited<6000){
        int cur=q[qh++];visited++;if(cur==gi)break;
        int cx=(cur%W)-R+sx,cy=(cur/W)-R+sy;
        for(int di=0;di<4;di++){
            int nx=cx+dxs[di],ny=cy+dys[di];
            int ni=idx(nx,ny);if(ni<0||seen[ni]==stamp)continue;
            if(!npc_cell_on_land(nx,ny))continue;
            float z2;if(!npc_cell_passable(b,nx,ny,n.z,z2))continue;
            seen[ni]=stamp;parent[ni]=cur;q[qt++]=ni;
        }
    }
    if(seen[gi]!=stamp){g_nav_fail++;return false;}
    int path[192][2];int plen=0;
    for(int cur=gi;cur>=0&&plen<192;cur=parent[cur]){
        int cx=(cur%W)-R+sx,cy=(cur/W)-R+sy;
        path[plen][0]=cx;path[plen][1]=cy;plen++;
        if(cur==si)break;
    }
    if(plen<=1||path[plen-1][0]!=sx||path[plen-1][1]!=sy){g_nav_fail++;return false;}
    n.nav_n=0;
    for(int k=plen-1;k>=0&&n.nav_n<96;k--){n.nav_x[n.nav_n]=path[k][0];n.nav_y[n.nav_n]=path[k][1];n.nav_n++;}
    // Start at the current cell centre first: cutting straight to the second
    // cell can clip a wall corner when a newly built wall is right beside us.
    n.nav_i=0;n.nav_gx=gx;n.nav_gy=gy;g_nav_paths++;
    return n.nav_n>1;
}
static void npc_move_toward_once(NpcSystem::Npc&n,float tx,float ty,float stop,float speed,float dt){
    static const bool nonav=std::getenv("BP_NONAV")!=nullptr;
    if(n.nav_fail_cd>0.0f){n.nav_fail_cd-=dt;if(n.nav_fail_cd<0.0f)n.nav_fail_cd=0.0f;}
    float dx=tx-n.x,dy=ty-n.y,d=std::hypot(dx,dy);
    if(d<=stop+0.35f){n.nav_n=0;return;}
    BlockWorld*b=g_npc_blocks;
    if(nonav||(!b&&!g_npc_wb)||dt<=0.0f){
        n.nav_n=0;
        float st=std::min(d-stop,speed*dt);
        if(st>0.0f){n.x+=dx/d*st;n.y+=dy/d*st;n.fx=dx/d;n.fy=dy/d;n.dfx=n.fx;n.dfy=n.fy;}
        return;
    }
    float step=std::min(d-stop,speed*dt);
    if(step<=0.0f)return;
    int tgx=(int)std::floor(tx/32.0f),tgy=(int)std::floor(ty/32.0f);
    // Grid path search has a 48-tile radius: for distant goals navigate in
    // bounded chunks toward the target instead of failing forever.
    int nsx=(int)std::floor(n.x/32.0f),nsy=(int)std::floor(n.y/32.0f);
    const int MAXSTEP=44;
    int nav_tgx=std::clamp(tgx,nsx-MAXSTEP,nsx+MAXSTEP);
    int nav_tgy=std::clamp(tgy,nsy-MAXSTEP,nsy+MAXSTEP);
    bool have_path=n.nav_n>0&&n.nav_i<n.nav_n&&n.nav_gx==tgx&&n.nav_gy==tgy;
    if(!have_path){
        float nx=n.x+dx/d*step,ny=n.y+dy/d*step;
        if(npc_segment_passable(b,n.x,n.y,nx,ny,n.z)){
            n.nav_n=0;
            n.x=nx;n.y=ny;n.fx=dx/d;n.fy=dy/d;n.dfx=n.fx;n.dfy=n.fy;
            return;
        }
        if(n.nav_fail_cd>0.0f&&n.nav_fail_gx==tgx&&n.nav_fail_gy==tgy)return;
        if(!npc_build_path(n,nav_tgx,nav_tgy)){n.nav_fail_gx=tgx;n.nav_fail_gy=tgy;n.nav_fail_cd=2.0f;return;}
        // Remember the real target cell, not the MAXSTEP-clamped chunk goal:
        // comparing against the clamped cell made long paths oscillate/reset
        // forever at every MAXSTEP boundary.
        n.nav_gx=tgx;n.nav_gy=tgy;
        n.nav_fail_cd=0.0f;
    }
    float budget=step;
    int guard=0;
    while(budget>0.001f&&n.nav_i<n.nav_n&&guard++<64){
        float wx=(n.nav_x[n.nav_i]+0.5f)*32.0f,wy=(n.nav_y[n.nav_i]+0.5f)*32.0f;
        float ddx=wx-n.x,ddy=wy-n.y,dd=std::hypot(ddx,ddy);
        if(dd<=2.0f){
            int wbx=n.nav_x[n.nav_i],wby=n.nav_y[n.nav_i];
            float z2;if(npc_cell_passable(b,wbx,wby,n.z,z2))n.z=z2;
            n.nav_i++;continue;
        }
        float st=std::min(dd,budget);
        float mx=n.x+ddx/dd*st,my=n.y+ddy/dd*st;
        if(!npc_segment_cells(b,n.x,n.y,mx,my,n.z)){n.nav_n=0;return;}
        n.x=mx;n.y=my;n.fx=ddx/dd;n.fy=ddy/dd;n.dfx=n.fx;n.dfy=n.fy;
        budget-=st;
        if(st>=dd-0.01f){
            int wbx=n.nav_x[n.nav_i],wby=n.nav_y[n.nav_i];
            float z2;if(npc_cell_passable(b,wbx,wby,n.z,z2))n.z=z2;
            n.nav_i++;
        } else break;
    }
    if(n.nav_i>=n.nav_n)n.nav_n=0;
}
// Substep movement so large dt (world speed x16 / fast-forward / far-NPC
// batching) still resolves walls and floor support at every 8 world units.
static void npc_move_toward(NpcSystem::Npc&n,float tx,float ty,float stop,float speed,float dt){
    struct _MP{bool on;std::chrono::steady_clock::time_point t;_MP():on(g_npc_prof){if(on)t=std::chrono::steady_clock::now();}~_MP(){if(on)g_prof_move_ms+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();}} _mp;
    if(g_npc_prof)g_prof_move_calls++;
    if(n.leg_cut[0]&&n.leg_cut[1])return; // no legs: cannot move
    if(n.leg_cut[0]!=n.leg_cut[1])speed*=0.5f; // one leg: bunny-hop at half speed
    if(dt<=0.0f)return;
    float d0=std::hypot(tx-n.x,ty-n.y);
    if(d0<=stop+0.35f){n.nav_n=0;return;}
    float total=std::min(d0-stop,speed*dt);
    if(total<=0.0f)return;
    int parts=(int)std::ceil(total/8.0f);
    if(parts<1)parts=1;
    if(parts>512)parts=512;
    float subdt=dt/(float)parts;
    BlockWorld*b=g_npc_blocks;
    bool phys=(b||g_npc_wb)&&!std::getenv("BP_NONAV");
    for(int p=0;p<parts;p++){
        float ox=n.x,oy=n.y,oz=n.z;
        npc_move_toward_once(n,tx,ty,stop,speed,subdt);
        bool ok=true;
        if(!npc_pos_on_land(n.x,n.y))ok=false;
        if(ok&&phys){
            float sup=0.0f;
            if(!npc_cell_clear_at(b,n.x,n.y,n.z,sup))ok=false;
            else n.z=sup;
        }
        if(!ok){
            n.x=ox;n.y=oy;n.z=oz;
            // Stale path hit a wall, corner or shoreline: drop it so the next
            // update re-plans around the obstruction instead of retrying.
            n.nav_n=0;n.nav_i=0;n.nav_fail_cd=0.0f;
            break;
        }
        if(std::hypot(n.x-ox,n.y-oy)<0.001f)break;
    }
}
static bool walk_to(NpcSystem::Npc&n,float x,float y,float stop,float dt){
    float dx=x-n.x,dy=y-n.y,d=std::sqrt(dx*dx+dy*dy);
    if(d<=stop+0.35f)return false;
    npc_move_toward(n,x,y,stop,n.speed*0.52f,dt);
    return true;
}
static bool chest_go(ChestSystem*cs,int ci,NpcSystem::Npc&n,float dt){
    if(!cs||ci<0)return false;ChestEntity*c=cs->get(ci);if(!c)return false;
    float x=(c->bx+.5f)*32.0f,y=(c->by+.5f)*32.0f;
    return walk_to(n,x,y,22.0f,dt);
}
static bool chest_deposit_surplus(NpcSystem::Npc&n,ChestSystem*cs,float dt,int keep_food=10,int keep_seed=10){
    if(!cs)return false;
    int food_total=0,seed_total=0;
    for(int i=0;i<16;i++){if(n.inv_count[i]<=0)continue;if(npc_is_food(n.inv[i]))food_total+=n.inv_count[i];if(npc_is_seed(n.inv[i]))seed_total+=n.inv_count[i];}
    for(int pass=0;pass<2;pass++){
        for(int i=0;i<16;i++){
            if(n.inv_count[i]<=0||n.inv[i]<=0)continue;int id=n.inv[i],amount=0;
            bool is_food=npc_is_food(id),is_seed=npc_is_seed(id);
            if(pass==0&&(is_food||is_seed))continue;
            if(pass==1&&!(is_food||is_seed))continue;
            if(is_food){amount=std::max(0,food_total-keep_food);}
            else if(npc_is_leaf(id)||npc_is_good(id)||id==ITEM_WHEAT||(id>=2&&id<=4)){amount=n.inv_count[i];}
            else if(is_seed){amount=std::max(0,seed_total-keep_seed);}
            else continue;
            amount=std::min(amount,n.inv_count[i]);if(amount<=0)continue;
            int ci=cs->find_deposit(n.x,n.y,id,2500.0f);if(ci<0)continue;
            if(chest_go(cs,ci,n,dt))return true;
            int g=n.inv_grade[i];int got=cs->add(ci,id,amount,g);
            if(got>0){npc_take_item(n,id,got);return true;}
        }
    }
    return false;
}
static bool chest_fetch(NpcSystem::Npc&n,ChestSystem*cs,int id,int need,float dt){
    if(!cs||need<=0||npc_item_count(n,id)>=need)return false;
    int ci=cs->find_with(n.x,n.y,id,need-npc_item_count(n,id),2500.0f);
    if(ci<0)return false;
    if(chest_go(cs,ci,n,dt))return true;
    int g=3;int got=cs->take(ci,id,need-npc_item_count(n,id),g);
    if(got>0)add_npc_item(n,id,got,g);
    return got>0;
}
static bool chest_eat(NpcSystem::Npc&n,ChestSystem*cs,float dt){
    if(!cs||n.hunger<FOOD_BREAK_HUNGER)return false;
    if(take_any_food(n)){n.hunger=std::max(0.0f,n.hunger-50.0f);return false;}
    // Only eat from a LOCAL chest (same camp radius): never march across the
    // whole island to raid another settlement's food store.
    int ci=cs->find_food(n.x,n.y,2500.0f);if(ci<0)return false;
    if(chest_go(cs,ci,n,dt))return true;
    const ChestEntity*c=cs->get(ci);if(!c)return false;
    for(int j=0;j<64;j++){
        int id=c->ids[j];if(id<=0||c->counts[j]<=0)continue;
        if(!npc_is_food(id))continue;
        int g=3,got=cs->take(ci,id,1,g);
        if(got>0){add_npc_item(n,id,got,g);take_any_food(n);n.hunger=std::max(0.0f,n.hunger-50.0f);return true;}
    }
    return false;
}
static bool deposit_finished(NpcSystem::Npc&n,ChestSystem*cs,float dt,bool artisan){
    if(!cs)return false;
    for(int i=0;i<16;i++){
        int id=n.inv[i];if(n.inv_count[i]<=0)continue;
        if(artisan?!npc_is_artisan_out(id):!npc_is_drink(id))continue;
        int ci=cs->find_proper_deposit(n.x,n.y,id,2500.0f);if(ci<0)continue;
        if(chest_go(cs,ci,n,dt))return true;
        int g=n.inv_grade[i];int got=cs->add(ci,id,n.inv_count[i],g);
        if(got>0){npc_take_item(n,id,got);return true;}
    }
    return false;
}
static int artisan_leaf_for(int product){
    switch(product){case 54:return 7;case 55:return 31;case 56:return 20;case 57:return 6;case 58:return 25;case 94:return 85;case 95:return 89;default:return 0;}
}
static int artisan_product_for(int leaf){
    switch(leaf){case 7:return 54;case 31:return 55;case 20:return 56;case 6:return 57;case 25:return 58;case 85:return 94;case 89:return 95;default:return 0;}
}
static int local_style_variant(int base,int extra){
    if(base==57&&extra==16)return 78; // chocolate + chili
    if(base==54&&extra==28)return 79; // cigar + honey
    if(base==58&&extra==28)return 80; // highflower joint + honey
    if(base==59&&extra==18)return 69; // beer + hardberries
    if(base==59&&extra==5)return 71;  // beer + bananas
    if(base==59&&extra==28)return 72; // beer + honey
    if(base==59&&extra==6)return 73;  // beer + cocoa
    if(base==61&&extra==18)return 70; // mezcal + hardberries
    if(base==64&&extra==29)return 81; // mead + berries
    if(base==64&&extra==30)return 82; // mead + cactus fruit
    return 0;
}
static int brew_product_for(int mash){
    switch(mash){case 40:return 59;case 29:return 60;case 32:return 61;case 18:return 62;case 5:return 63;case 28:return 64;case 84:return 97;case 89:return 98;default:return 0;}
}
static const int MASH_ITEMS[8]={40,29,32,18,5,28,84,89};
struct NpcBasis{float f,fx,fy,fz,rx,ry,ux,uy,uz;};
static NpcBasis npc_basis(const NpcCamera&cam,int W,int H){
    static float l_yaw=1e9f,l_pitch=1e9f;static int lW=-1,lH=-1;static NpcBasis B{};
    if(lW!=W||lH!=H||l_yaw!=cam.yaw||l_pitch!=cam.pitch){
        lW=W;lH=H;l_yaw=cam.yaw;l_pitch=cam.pitch;
        float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
        B.f=W*.5f/fov_tan();B.fx=cyw*cp;B.fy=syw*cp;B.fz=sp;
        B.rx=-syw;B.ry=cyw;B.ux=-sp*cyw;B.uy=-sp*syw;B.uz=cp;
    }
    return B;
}
static void addQuadRaw(std::vector<SceneTri>&out,
                            const float q[4][3],const float uv[4][2],
                            SDL_Texture*tex,const NpcCamera&cam,int W,int H){
    const NpcBasis B=npc_basis(cam,W,H);
    float f=B.f,fx=B.fx,fy=B.fy,fz=B.fz,rx=B.rx,ry=B.ry,ux=B.ux,uy=B.uy,uz=B.uz;
    struct CV{float x,y,z,u,v;};CV p[4];
    for(int i=0;i<4;i++){
        float dx=q[i][0]-cam.x,dy=q[i][1]-cam.y,dz=q[i][2]-cam.z;
        p[i]={rx*dx+ry*dy,ux*dx+uy*dy+uz*dz,fx*dx+fy*dy+fz*dz,uv[i][0],uv[i][1]};
    }
    CV c[5];int n=0;
    for(int i=0;i<4;i++){
        CV a=p[i],b=p[(i+1)%4];bool ai=a.z>=.15f,bi=b.z>=.15f;
        if(ai)c[n++]=a;
        if(ai!=bi){float t=(.15f-a.z)/(b.z-a.z);c[n++]={a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,.15f,a.u+(b.u-a.u)*t,a.v+(b.v-a.v)*t};}
    }
    if(n<3)return;
    float sx[5],sy[5],sd[5];
    for(int i=0;i<n;i++){sx[i]=W*.5f+f*c[i].x/c[i].z;sy[i]=H*.5f-f*c[i].y/c[i].z;sd[i]=c[i].z;}
    for(int i=1;i<n-1;i++){
        SceneTri t;t.tex=tex;t.d=(sd[0]+sd[i]+sd[i+1])/3.0f;t.r=t.g=t.b=255;
        t.x[0]=sx[0];t.y[0]=sy[0];t.u[0]=c[0].u;t.v[0]=c[0].v;
        t.x[1]=sx[i];t.y[1]=sy[i];t.u[1]=c[i].u;t.v[1]=c[i].v;
        t.x[2]=sx[i+1];t.y[2]=sy[i+1];t.u[2]=c[i+1].u;t.v[2]=c[i+1].v;
        out.push_back(t);
    }
}

static void addSolidTri(std::vector<SceneTri>&out,const float p[3][3],Uint8 cr,Uint8 cg,Uint8 cb,
                        const NpcCamera&cam,int W,int H,float depthBias=0.0f){
    const NpcBasis B=npc_basis(cam,W,H);
    float f=B.f,fx=B.fx,fy=B.fy,fz=B.fz,rx=B.rx,ry=B.ry,ux=B.ux,uy=B.uy,uz=B.uz;
    float vx[3],vy[3],vd[3];
    for(int i=0;i<3;i++){
        float dx=p[i][0]-cam.x,dy=p[i][1]-cam.y,dz=p[i][2]-cam.z;
        vd[i]=fx*dx+fy*dy+fz*dz;
        vx[i]=rx*dx+ry*dy; vy[i]=ux*dx+uy*dy+uz*dz;
    }
    float px[4],py[4],pd[4];int n=0;
    for(int i=0;i<3;i++){
        int j=(i+1)%3;bool ai=vd[i]>=0.15f,bi=vd[j]>=0.15f;
        if(ai){px[n]=vx[i];py[n]=vy[i];pd[n]=vd[i];n++;}
        if(ai!=bi){
            float t=(0.15f-vd[i])/(vd[j]-vd[i]);
            px[n]=vx[i]+(vx[j]-vx[i])*t;py[n]=vy[i]+(vy[j]-vy[i])*t;pd[n]=0.15f;n++;
        }
    }
    if(n<3)return;
    float sx[4],sy[4];
    for(int i=0;i<n;i++){sx[i]=W*.5f+f*px[i]/pd[i];sy[i]=H*.5f-f*py[i]/pd[i];}
    for(int i=1;i<n-1;i++){
        SceneTri t;t.tex=nullptr;t.d=(pd[0]+pd[i]+pd[i+1])/3.0f-depthBias;t.r=cr;t.g=cg;t.b=cb;
        t.x[0]=sx[0];t.y[0]=sy[0];t.x[1]=sx[i];t.y[1]=sy[i];t.x[2]=sx[i+1];t.y[2]=sy[i+1];
        out.push_back(t);
    }
}
static const uint8_t NPC_FAC_COAT[5][3]={{0,0,0},{170,34,30},{40,66,156},{206,158,34},{40,120,62}};
static const uint8_t NPC_FAC_ACC[5][3]={{0,0,0},{236,228,208},{236,228,208},{176,44,36},{236,228,208}};
static void addTexturedQuad(std::vector<SceneTri>&out,const float q[4][3],const float uv[4][2],
                            SDL_Texture*tex,const NpcCamera&cam,int W,int H,int sub=1,float depthBias=0.0f){
    // Subdivide the flat card.  SDL interpolates UVs per triangle; a large
    // close-up card made of only two triangles visibly warps its pixels.
    if(sub<1)sub=1;
    for(int sy=0;sy<sub;sy++)for(int sx=0;sx<sub;sx++){
        float a=sx/(float)sub,b=(sx+1)/float(sub),c=sy/(float)sub,d=(sy+1)/float(sub);
        float p[4][3];
        auto at=[&](float u,float v,float o[3]){
            float x0=q[0][0]*(1-u)+q[1][0]*u, y0=q[0][1]*(1-u)+q[1][1]*u;
            float x1=q[3][0]*(1-u)+q[2][0]*u, y1=q[3][1]*(1-u)+q[2][1]*u;
            o[0]=x0*(1-v)+x1*v;o[1]=y0*(1-v)+y1*v;
            o[2]=q[0][2]*(1-u)*(1-v)+q[1][2]*u*(1-v)+q[2][2]*u*v+q[3][2]*(1-u)*v;
        };
        at(a,c,p[0]);at(b,c,p[1]);at(b,d,p[2]);at(a,d,p[3]);
        float u0=uv[0][0]*(1-a)+uv[1][0]*a, u1=uv[0][0]*(1-b)+uv[1][0]*b;
        float v0=uv[0][1]*(1-c)+uv[3][1]*c, v1=uv[0][1]*(1-d)+uv[3][1]*d;
        float uu[4][2]={{u0,v0},{u1,v0},{u1,v1},{u0,v1}};
        size_t before=out.size();
        addQuadRaw(out,p,uu,tex,cam,W,H);
        if(depthBias!=0.0f)for(size_t i=before;i<out.size();i++)out[i].d+=depthBias;
    }
}
float NpcSystem::frand(){rng_=rng_*1664525u+1013904223u;return (rng_&0xFFFFFF)/16777216.0f;}
void NpcSystem::retarget(Npc&n,float cx,float cy,float radius){
    float a=frand()*6.2831853f;
    float r=radius*(0.30f+0.68f*frand());
    n.tx=cx+std::cos(a)*r;n.ty=cy+std::sin(a)*r;
}

// A ship anchor directly in front of a settlement on its shoreline, parallel
// to the shore, plus the matching shore spawn point.
static void settlement_ship_anchor(float sx0,float sy0,int seed,float&ax,float&ay){
    float spx=0,spy=0,ang=0;
    bp_settlement_shore_placement(sx0,sy0,seed,spx,spy,ax,ay,ang);
}
NpcSystem::NpcSystem(SettlementSystem& settlements,int seed):rng_((unsigned)seed),seed_((uint32_t)seed),settlements_(&settlements){
    g_npc_seed=seed;
    ship_ax_.assign(settlements.count(),0.0f);ship_ay_.assign(settlements.count(),0.0f);
    for(int si=0;si<settlements.count();si++){
        const Settlement*s=settlements.get(si);if(!s||s->faction<=0)continue;
        settlement_ship_anchor(s->x,s->y,(int)seed_,ship_ax_[si],ship_ay_[si]);
    }
    for(int si=0;si<settlements.count();si++){
        const Settlement*s=settlements.get(si);if(!s)continue;
        int count=std::max(3,std::min(12,s->people));
        float camp_r=std::max(100.0f,s->ring*32.0f*1.15f);
        for(int j=0;j<count;j++){
            Npc n;n.home_settlement=si;n.home_x=s->x;n.home_y=s->y;n.home_r=camp_r;
            for(int g=0;g<16;g++)n.inv_grade[g]=-1;
            n.name=(s->faction>=1&&s->faction<=4)?faction_person_name(s->faction,j*3+si):("VILLAGER "+std::to_string(j+1));
            n.farming_skill=0.25f;n.movement_skill=0.0f;
            if(s->faction>=1&&s->faction<=4){
                if(j==0)n.job=2;            // artisan (leaf -> product)
                else if(j==1)n.job=6;       // brewer  (mash -> drink)
                else if(j==2)n.job=7;       // courier: camp <-> ship
                else if(j==3)n.job=8;       // commander
                else if(j==4)n.job=9;       // scout
            }
            n.variant=(int)(frand()*NPC_VARIANTS)&(NPC_VARIANTS-1);
            n.speed=24.0f+frand()*20.0f;n.phase=frand()*6.2831853f;
            n.dfx=n.fx;n.dfy=n.fy;
            float a=frand()*6.2831853f,r=(0.35f+0.55f*frand())*camp_r;
            n.x=s->x+std::cos(a)*r;n.y=s->y+std::sin(a)*r;
            retarget(n,s->x,s->y,camp_r);n.wait=frand()*1.4f;n.food_si=si;
            if(!s->beds.empty()){auto &b=s->beds[j%s->beds.size()];n.bed_x=b.x;n.bed_y=b.y;}else{n.bed_x=s->x;n.bed_y=s->y;}
            list_.push_back(n);
        }
        // Every field has exactly one owner.  A villager may own more than
        // one field when a camp has more plots than farmers, but no field is
        // ever worked by two people.
        int camp_start=(int)list_.size()-count;
        if(count>0&&!s->fields.empty()){
            Settlement* sm=settlements.get_mut(si);
            if(sm){sm->field_owner.assign(sm->fields.size(),-1);
            // One owner for the whole logical field, not one owner per tile.
            std::map<int,std::vector<int>> groups;
            for(size_t fi=0;fi<sm->fields.size();fi++)groups[sm->fields[fi].group].push_back((int)fi);
            std::vector<int> farmers;
            for(int j=0;j<count;j++)if(list_[camp_start+j].job==0&&list_[camp_start+j].role==0)farmers.push_back(camp_start+j);
            if(farmers.empty())for(int j=0;j<count;j++)farmers.push_back(camp_start+j);
            int gi=0;
            for(auto &kv:groups){
                int owner=farmers[(size_t)(gi++)%farmers.size()];
                for(int fi:kv.second){list_[owner].fields.push_back(fi);list_[owner].food_si=si;sm->field_owner[fi]=owner;}
            }}
        }
        // A farmer starts with a small personal food/seed store.  After that
        // every seed and every meal must come through his own harvest or from
        // another person's inventory.
        for(int j=0;j<count;j++){
            auto &n=list_[camp_start+j];
            add_npc_item(n,crop_seed_item(s->food_kind),4);
            add_npc_item(n,crop_seed_item(s->leaf_kind),3);
            add_npc_item(n,crop_food_item(s->food_kind),2);
        }
        // Two defenders per camp.  They begin as axe warriors; the smoke
        // alarm arms the second man of every OTHER camp as an archer.
        for(int w=0;w<2;w++){
            Npc n;n.home_settlement=si;n.home_x=s->x;n.home_y=s->y;n.home_r=camp_r;
            for(int g=0;g<16;g++)n.inv_grade[g]=-1;
            n.role=1;n.warrior_idx=w;n.food_si=si;
            if(s->faction>=1&&s->faction<=4){n.musket=true;n.ammo=100;}
            if(!s->beds.empty()){auto &b=s->beds[(w+count)%s->beds.size()];n.bed_x=b.x;n.bed_y=b.y;}else{n.bed_x=s->x;n.bed_y=s->y;}n.axe_skill=0.5f;n.health=147.5f;
            n.name=(s->faction>=1&&s->faction<=4)?faction_person_name(s->faction,60+w+si*3):("WARRIOR "+std::to_string(w+1));
            n.shooting_skill=0.5f;n.movement_skill=0.0f;
            n.variant=(int)(frand()*NPC_VARIANTS)&(NPC_VARIANTS-1);
            n.speed=65.0f;n.phase=frand()*6.2831853f;n.dfx=n.fx;n.dfy=n.fy;
            float a=frand()*6.2831853f,r=80.0f+frand()*100.0f;
            n.x=s->x+std::cos(a)*r;n.y=s->y+std::sin(a)*r;n.tx=n.x;n.ty=n.y;
            list_.push_back(n);
        }
    }
    // SettlementSystem marks the three opening-ring camps conquered before
    // this system exists.  Apply that state to their villagers now that the
    // complete NPC list is available (this also assigns starting jobs).
    for(int si=0;si<settlements.count();si++){
        const Settlement*s=settlements.get(si);if(!s||!s->conquered)continue;
        std::string nm=s->name.empty()?("Settlement "+std::to_string(si+1)):s->name;
        mark_settlement_conquered(si,nm);
    }
    // Spread every camp's crop tiles over all of its farmers (and give each
    // orchard to a logger) so nobody stands idle while fields are unworked.
    for(int si=0;si<settlements.count();si++)rebalance_farm_fields(si);
}
static float npc_dist2(float ax,float ay,float bx,float by){float x=ax-bx,y=ay-by;return x*x+y*y;}
float NpcSystem::combat(float px,float py,float pz,float dt,SettlementSystem& settlements,bool player_blocking,float player_yaw,float player_skill){
    float damage=0.0f;
    player_hit_push_=false;player_hit_dx_=0.0f;player_hit_dy_=0.0f;
    float pfx=std::cos(player_yaw),pfy=std::sin(player_yaw);
    auto player_blocks_hit=[&](float sx,float sy)->bool{
        if(!player_blocking)return false;
        float vx=sx-px,vy=sy-py,vl=std::hypot(vx,vy);
        if(vl<1e-4f)return false;
        return (vx*pfx+vy*pfy)/vl>0.10f;
    };
    auto add_player_damage=[&](float dmg,float sx,float sy,float atk_skill,bool ranged){
        if(dmg<=0.0f||player_blocks_hit(sx,sy))return;
        int part=std::min(5,(int)(frand()*6.0f));
        float finalDmg=dmg;bool protectedHit=false;
        if(player_armor_){
            int aslot=(part==0)?0:(part==5?1:((part==1||part==2)?2:3));
            if(player_armor_[aslot]>0){
                finalDmg*=0.5f;player_armor_[aslot]--;protectedHit=true;
                if(player_armor_[aslot]<=0&&std::getenv("BP_TRACE"))fprintf(stderr,"PLAYER ARMOR BROKE %s\n",aslot==0?"HELMET":aslot==1?"CHESTPLATE":aslot==2?"GAUNTLETS":"LEGGINGS");
            }
        }
        damage+=finalDmg;
        float vx=px-sx,vy=py-sy,vl=std::hypot(vx,vy);
        if(vl>1e-4f){player_hit_dx_+=vx/vl;player_hit_dy_+=vy/vl;player_hit_push_=true;}
        if(protectedHit||player_cut_done_==63u)return;
        // Reverse dismemberment: enemy swings/shots pick one of the six body
        // parts uniformly; damage accumulates on that part until the same
        // skill-vs-skill + part-damage cut roll succeeds (head36, torso80,
        // arms/legs32).
        unsigned bit=1u<<part;
        if(!(player_cut_done_&bit)){
            player_part_dmg_[part]+=finalDmg;
            float atk=std::clamp(atk_skill,0.0f,1.0f);
            float def=std::clamp(player_skill,0.0f,1.0f);
            float base=std::clamp(0.475f+0.325f*(atk-def),0.15f,0.80f);
            float threshold=(part==0)?36.0f:((part==5)?80.0f:32.0f);
            float frac=std::clamp(player_part_dmg_[part]/threshold,0.0f,1.0f);
            if(frand()<base*frac){
                player_cut_done_|=bit;player_cut_pending_|=bit;
                player_cut_src_x_=sx;player_cut_src_y_=sy;
            }
        }
    };
    for(size_t ai=0;ai<npc_arrows_.size();){
        NpcArrow &a=npc_arrows_[ai];
        float remain=a.speed*dt;bool done=false;
        while(remain>0.0f&&!done){
            float step=std::min(remain,20.0f);remain-=step;
            a.px=a.x;a.py=a.y;a.pz=a.z;
            a.x+=a.dx*step;a.y+=a.dy*step;a.z+=a.dz*step;a.travel+=step;
            float ddx=a.x-px,ddy=a.y-py;
            if(ddx*ddx+ddy*ddy<=30.0f*30.0f&&a.z>=pz+2.0f&&a.z<=pz+74.0f){
                add_player_damage(a.damage,a.sx,a.sy,a.skill,true);
                done=true;
            }else if(a.travel>=a.maxd||a.z<0.0f){done=true;}
        }
        if(done)npc_arrows_.erase(npc_arrows_.begin()+ai);
        else ai++;
    }
    for(auto &n:list_)if(n.role>0)n.blocking=false;
    for(int si=0;si<settlements.count();si++){
        const Settlement*s=settlements.get(si);if(!s||s->conquered)continue;
        if(!s->conflict&&npc_dist2(px,py,s->x,s->y)<850.0f*850.0f){
            settlements.trigger_conflict(si);war_alarms_++;
            for(auto &n:list_){
                if(n.role>0){
                    if(n.home_settlement!=si&&n.warrior_idx==1)n.role=2;
                    if(captures_>=2)n.role=2;
                }
            }
        }
    }
    for(size_t ni=0;ni<list_.size();++ni){
        auto &n=list_[ni];
        if(n.role<=0)continue;
        if(n.template_unit)continue;
        const Settlement*s=settlements.get(n.home_settlement);
        if(!s||s->conquered){n.attack_windup=0.0f;n.attack_windup_total=0.0f;continue;}
        float dx=px-n.x,dy=py-n.y,d=std::sqrt(dx*dx+dy*dy);
        if(d<0.001f)continue;
        if(n.stagger>0.0f){
            n.sleeping=false;n.blocking=false;
            if(n.knock_left>0.0f&&!(n.leg_cut[0]&&n.leg_cut[1])){
                float ks=150.0f*((n.leg_cut[0]!=n.leg_cut[1])?0.5f:1.0f);
                float step=std::min(n.knock_left,ks*dt);
                int parts=std::max(1,(int)std::ceil(step/4.0f));
                float sub=step/(float)parts;
                for(int p=0;p<parts;p++){
                    float nx=n.x+n.knock_dx*sub,ny=n.y+n.knock_dy*sub,zz=n.z;
                    if(!npc_cell_clear_at(g_npc_blocks,nx,ny,n.z,zz)){n.knock_left=0.0f;break;}
                    n.x=nx;n.y=ny;n.z=zz;n.knock_left-=sub;
                }
            }
            continue;
        }
        if(!n.musket&&n.arm_cut[0]&&n.arm_cut[1]){
            // No hands left: cannot attack; just run away (or stand if no legs).
            if(n.attack_windup>0.0f){n.attack_windup=0.0f;n.attack_windup_total=0.0f;}
            n.blocking=false;
            if(d<4000.0f)npc_move_toward(n,n.x+(n.x-px)/d*800.0f,n.y+(n.y-py)/d*800.0f,0.0f,n.speed*1.25f,dt);
            continue;
        }
        // A started attack is telegraph visibly: the NPC freezes its charge-up
        // pose and only lands the hit when the wind-up timer reaches zero.
        if(n.attack_windup>0.0f){
            n.sleeping=false;
            n.fx=dx/d;n.fy=dy/d;n.dfx=n.fx;n.dfy=n.fy;
            n.attack_windup=std::max(0.0f,n.attack_windup-dt);
            if(n.attack_windup>0.0f){
                float cancelDist=0.0f;
                if(n.musket)cancelDist=n.sniper?950.0f:(n.rifleman?500.0f:340.0f);
                else if(n.role==2)cancelDist=420.0f;
                if(cancelDist>0.0f&&d<cancelDist){
                    n.attack_windup=0.0f;n.attack_windup_total=0.0f;
                    n.attack_cd=std::max(n.attack_cd,0.20f);
                    n.blocking=false;
                }else{n.blocking=false;continue;}
            }else{
                float hitRange=n.musket?(n.sniper?3600.0f:(n.rifleman?1700.0f:930.0f)):((n.role==2)?620.0f:75.0f);
                if(d<=hitRange){
                    if(n.musket){
                        if(n.ammo>0){
                            float fdx=dx/d,fdy=dy/d;
                            NpcArrow a;
                            float sx=n.x+fdx*34.0f,sy=n.y+fdy*34.0f,sz=n.z+45.0f;
                            float tx=px,ty=py,tz=pz+38.0f;
                            float ax=tx-sx,ay=ty-sy,az=tz-sz;
                            float al=std::sqrt(ax*ax+ay*ay+az*az);
                            if(al<1e-4f){ax=1.0f;ay=0.0f;az=0.0f;al=1.0f;}
                            float yawAim=std::atan2(ay,ax);
                            float pitchAim=std::atan2(az,std::hypot(ax,ay));
                            // Same no-head/no-eyes penalty as bows.
                            float spreadYaw=n.headless?0.45f:(n.arm_cut[1]?0.12f:(n.rifleman?0.025f:0.045f));
                            float spreadPitch=n.headless?0.30f:(n.arm_cut[1]?0.08f:(n.rifleman?0.02f:0.035f));
                            yawAim+=(frand()*2.0f-1.0f)*spreadYaw;
                            pitchAim+=(frand()*2.0f-1.0f)*spreadPitch;
                            pitchAim=std::clamp(pitchAim,-1.15f,1.0f);
                            float cp=std::cos(pitchAim);
                            a.x=a.px=sx;a.y=a.py=sy;a.z=a.pz=sz;
                            a.dx=std::cos(yawAim)*cp;a.dy=std::sin(yawAim)*cp;a.dz=std::sin(pitchAim);
                            a.bullet=true;
                            a.speed=n.sniper?2800.0f:(n.rifleman?2100.0f:1500.0f);
                            a.maxd=n.sniper?3800.0f:(n.rifleman?2200.0f:1300.0f);
                            a.damage=n.sniper?80.0f:(n.rifleman?55.0f:26.0f);
                            a.skill=n.shooting_skill;a.sx=n.x;a.sy=n.y;
                            npc_arrows_.push_back(a);
                            n.ammo--;
                            if(std::getenv("BP_TRACE"))fprintf(stderr,"%s SHOT from %.0f %.0f d=%.0f headless=%d\n",n.rifleman?"RIFLEMAN":"MUSKETMAN",n.x,n.y,d,n.headless?1:0);
                        }
                    }else if(n.role==2){
                        float fdx=dx/d,fdy=dy/d;
                        NpcArrow a;
                        float sx=n.x+fdx*16.0f,sy=n.y+fdy*16.0f,sz=n.z+48.0f;
                        float tx=px,ty=py,tz=pz+38.0f;
                        float ax=tx-sx,ay=ty-sy,az=tz-sz;
                        float al=std::sqrt(ax*ax+ay*ay+az*az);
                        if(al<1e-4f){ax=1.0f;ay=0.0f;az=0.0f;al=1.0f;}
                        float yawAim=std::atan2(ay,ax);
                        float pitchAim=std::atan2(az,std::hypot(ax,ay));
                        // A headless archer has no eyes: wildly scattered shots.
                        float spreadYaw=n.headless?0.45f:(n.arm_cut[1]?0.09f:0.035f);
                        float spreadPitch=n.headless?0.30f:(n.arm_cut[1]?0.06f:0.025f);
                        yawAim+=(frand()*2.0f-1.0f)*spreadYaw;
                        pitchAim+=(frand()*2.0f-1.0f)*spreadPitch;
                        pitchAim=std::clamp(pitchAim,-1.15f,1.0f);
                        float cp=std::cos(pitchAim);
                        a.x=a.px=sx;a.y=a.py=sy;a.z=a.pz=sz;
                        a.dx=std::cos(yawAim)*cp;a.dy=std::sin(yawAim)*cp;a.dz=std::sin(pitchAim);
                        a.speed=1100.0f;a.maxd=1900.0f;a.damage=12.0f;a.skill=n.shooting_skill;
                        a.sx=n.x;a.sy=n.y;
                        npc_arrows_.push_back(a);
                        if(std::getenv("BP_TRACE"))fprintf(stderr,"ARCHER ARROW from %.0f %.0f -> player d=%.0f headless=%d\n",n.x,n.y,d,n.headless?1:0);
                    }else{
                        float dmg=std::round(10.0f*(0.75f+0.25f*n.axe_skill));
                        add_player_damage(dmg,n.x,n.y,n.axe_skill,false);
                    }
                }
                n.attack_anim=0.36f;n.attack_windup_total=0.0f;n.blocking=false;
                continue;
            }
        }
        if(n.musket){
            // European musketman / rifleman / sniper: ranged projectile shots
            // and active kiting so they don't just stand in melee range.
            if(n.ammo<(n.sniper?15:30))continue;   // resupplying at the camp ammo chest (update())
            float reach=n.sniper?3800.0f:(n.rifleman?1800.0f:950.0f);
            if(d<reach){
                n.sleeping=false;
                n.fx=dx/d;n.fy=dy/d;n.dfx=n.fx;n.dfy=n.fy;
                float stand=n.sniper?1400.0f:(n.rifleman?760.0f:430.0f);
                float danger=n.sniper?900.0f:(n.rifleman?480.0f:300.0f);
                float away=std::atan2(n.y-py,n.x-px);
                auto on_land=[&](float x,float y){return npc_cell_on_land((int)std::floor(x/32.0f),(int)std::floor(y/32.0f));};
                static const float fan[9]={0.0f,0.55f,-0.55f,1.10f,-1.10f,1.65f,-1.65f,2.20f,-2.20f};
                float base=away+((ni&1)?0.28f:-0.28f);
                float ringAng=base;bool ringOk=false;
                for(float off:fan){
                    float a=base+off;
                    float cx=px+std::cos(a)*stand,cy=py+std::sin(a)*stand;
                    if(on_land(cx,cy)){ringAng=a;ringOk=true;break;}
                }
                float tx=px+std::cos(ringAng)*stand,ty=py+std::sin(ringAng)*stand;
                if(!ringOk)bp_clamp_inland(tx,ty,(int)seed_,55.0f);
                float rtAng=away;bool retOk=false;
                static const float rfan[10]={0.0f,0.55f,-0.55f,1.10f,-1.10f,1.65f,-1.65f,2.20f,-2.20f,3.14f};
                for(float off:rfan){
                    float a=away+off;
                    float cx=n.x+std::cos(a)*300.0f,cy=n.y+std::sin(a)*300.0f;
                    if(on_land(cx,cy)){rtAng=a;retOk=true;break;}
                }
                float rx2=n.x+std::cos(rtAng)*300.0f,ry2=n.y+std::sin(rtAng)*300.0f;
                if(!retOk){rx2=tx;ry2=ty;}
                bp_clamp_inland(rx2,ry2,(int)seed_,55.0f);
                if(d<danger)npc_move_toward(n,rx2,ry2,0.0f,n.speed*1.30f,dt);
                else if(d<stand-30.0f)npc_move_toward(n,tx,ty,10.0f,n.speed*0.88f,dt);
                else if(d>stand+100.0f)npc_move_toward(n,px,py,stand,n.speed*0.50f,dt);
                float fireD=n.sniper?3600.0f:(n.rifleman?1700.0f:930.0f);
                if(n.attack_cd<=0.0f&&d<fireD&&d>danger*0.85f&&n.ammo>0){
                    float cooldown=n.sniper?4.0f:(n.rifleman?2.8f:3.2f);
                    float windup=std::min(n.sniper?0.85f:(n.rifleman?0.68f:0.55f),cooldown*0.65f);
                    n.attack_windup_total=windup;n.attack_windup=windup;
                    n.attack_cd=cooldown;n.attack_anim=0.0f;n.blocking=false;
                }
            }
            continue;
        }
        if(n.grenadier){
            // Grenadiers throw pomegranades in update_medics; here they only
            // keep a safe throwing distance and never melee.
            n.sleeping=false;
            n.fx=dx/d;n.fy=dy/d;n.dfx=n.fx;n.dfy=n.fy;
            float stand=650.0f,danger=400.0f;
            float away=std::atan2(n.y-py,n.x-px);
            auto on_land=[&](float x,float y){return npc_cell_on_land((int)std::floor(x/32.0f),(int)std::floor(y/32.0f));};
            static const float fan[10]={0.0f,0.55f,-0.55f,1.10f,-1.10f,1.65f,-1.65f,2.20f,-2.20f,3.14f};
            float ringAng=away;bool ok=false;
            for(float off:fan){
                float a=away+(((ni&1)?1.0f:-1.0f)*0.20f)+off;
                float cx=px+std::cos(a)*stand,cy=py+std::sin(a)*stand;
                if(on_land(cx,cy)){ringAng=a;ok=true;break;}
            }
            float tx=px+std::cos(ringAng)*stand,ty=py+std::sin(ringAng)*stand;
            if(!ok)bp_clamp_inland(tx,ty,(int)seed_,55.0f);
            float rx2=n.x+std::cos(away)*300.0f,ry2=n.y+std::sin(away)*300.0f;
            bool rok=false;
            for(float off:fan){
                float a=away+off;float cx=n.x+std::cos(a)*300.0f,cy=n.y+std::sin(a)*300.0f;
                if(on_land(cx,cy)){rx2=cx;ry2=cy;rok=true;break;}
            }
            if(!rok){rx2=tx;ry2=ty;}
            bp_clamp_inland(rx2,ry2,(int)seed_,55.0f);
            if(d<danger)npc_move_toward(n,rx2,ry2,0.0f,n.speed*1.25f,dt);
            else if(d<stand-30.0f)npc_move_toward(n,tx,ty,10.0f,n.speed*0.85f,dt);
            else if(d>stand+150.0f)npc_move_toward(n,px,py,stand,n.speed*0.55f,dt);
            continue;
        }
        float engageRange=s->conflict?4000.0f:650.0f;
        if(d>engageRange)continue;
        n.sleeping=false;
        n.fx=dx/d;n.fy=dy/d;n.dfx=n.fx;n.dfy=n.fy;
        bool archer=(n.role==2&&!n.musket);
        float stand=(n.role==2)?500.0f:62.0f;
        float hitRange=(n.role==2)?620.0f:75.0f;
        // Fan out deterministically around the player instead of stacking on
        // one radial line; the slot uses the NPC's list index + home camp.
        float sideSign=(ni&1)?1.0f:-1.0f;
        float sideMag=0.34f+0.20f*(float)((ni/2+(size_t)std::max(0,n.home_settlement))%3);
        // Semi-random short sidesteps: more likely when the player is aiming
        // close to the NPC, random side+duration, cooldown prevents jitter.
        if(n.dodge_t<=0.0f&&n.attack_windup<=0.0f&&n.dodge_cd<=0.0f){
            float align=((n.x-px)*pfx+(n.y-py)*pfy)/std::max(1.0f,d);
            float chance=(align>0.80f)?0.55f:((align>0.45f)?0.30f:0.12f);
            n.dodge_cd=1.0f+frand()*1.0f;
            if(frand()<chance){n.dodge_t=0.45f+frand()*0.35f;n.dodge_side=(frand()<0.5f)?-1.0f:1.0f;}
        }
        float away=std::atan2(n.y-py,n.x-px);
        float ang=away+sideSign*sideMag;
        float tx=px+std::cos(ang)*stand,ty=py+std::sin(ang)*stand;
        float retreatX=n.x,retreatY=n.y;
        if(archer){
            // Pick a shore-safe point on the bow stand ring and a shore-safe
            // emergency retreat direction; never back into the sea.
            static const float fan[9]={0.0f,0.55f,-0.55f,1.10f,-1.10f,1.65f,-1.65f,2.20f,-2.20f};
            auto on_land=[&](float x,float y){return npc_cell_on_land((int)std::floor(x/32.0f),(int)std::floor(y/32.0f));};
            bool ringOk=false;
            for(float off:fan){
                float a=away+sideSign*(sideMag+off);
                float cx=px+std::cos(a)*stand,cy=py+std::sin(a)*stand;
                if(on_land(cx,cy)){ang=a;tx=cx;ty=cy;ringOk=true;break;}
            }
            if(!ringOk){bp_clamp_inland(tx,ty,(int)seed_,55.0f);}
            float rtAng=away;bool retOk=false;
            static const float rfan[10]={0.0f,0.55f,-0.55f,1.10f,-1.10f,1.65f,-1.65f,2.20f,-2.20f,3.14f};
            for(float off:rfan){
                float a=away+off;
                float cx=n.x+std::cos(a)*300.0f,cy=n.y+std::sin(a)*300.0f;
                if(on_land(cx,cy)){rtAng=a;retOk=true;break;}
            }
            if(retOk){retreatX=n.x+std::cos(rtAng)*300.0f;retreatY=n.y+std::sin(rtAng)*300.0f;}
            else{retreatX=tx;retreatY=ty;}
            bp_clamp_inland(retreatX,retreatY,(int)seed_,55.0f);
        }
        if(n.dodge_t>0.0f){
            float rx=-dy/d,ry=dx/d;
            tx+=rx*n.dodge_side*65.0f;ty+=ry*n.dodge_side*65.0f;
        }
        if(archer&&d<360.0f){
            npc_move_toward(n,retreatX,retreatY,0.0f,n.speed*1.35f,dt);
        }else if(n.dodge_t>0.0f){
            npc_move_toward(n,tx,ty,2.0f,n.speed*1.15f,dt);
        }else if(archer){
            if(d<stand-16.0f)npc_move_toward(n,tx,ty,8.0f,n.speed*0.92f,dt);
            else if(d>stand+80.0f)npc_move_toward(n,tx,ty,8.0f,n.speed*0.72f,dt);
        }else if(d>stand+12.0f){
            npc_move_toward(n,tx,ty,6.0f,n.speed*1.05f,dt);
        }else if(d<stand-12.0f){
            // Too close: step back out to the attack ring instead of shoving
            // into/through the player's position.
            float bx=px+(n.x-px)/d*stand,by=py+(n.y-py)/d*stand;
            npc_move_toward(n,bx,by,0.0f,n.speed*0.95f,dt);
        }
        bool guarding=(n.attack_anim<=0.05f&&n.block_recover<=0.0f&&n.role!=2&&d<=130.0f);
        if(guarding)n.blocking=true;
        if(n.attack_cd<=0.0f&&n.attack_anim<=0.0f&&d<hitRange&&(!archer||d>340.0f)){
            float cooldown=(n.role==2)?1.35f:(2.0f+(0.1f-2.0f)*n.axe_skill);
            if(n.arm_cut[1])cooldown*=2.0f; // attacking arm lost: weapon in offhand, half attack speed
            float windup=std::min((n.role==2)?0.65f:0.55f,cooldown*0.65f);
            n.attack_windup_total=windup;n.attack_windup=windup;
            n.attack_cd=cooldown;n.attack_anim=0.0f;n.blocking=false;
            continue;
        }
    }
    return damage;
}
void NpcSystem::mark_settlement_conquered(int si,const std::string&name){
    int workers=0;for(auto &n:list_)if(n.home_settlement==si){n.conquered=true;n.settlement_id=si;n.settlement_name=name;if(n.role==0)workers++;}
    if(settlements_&&si>=0&&si<settlements_->count())settlements_->mark_conquered(si);
    invalidate_chest_owner();
    if(settlements_&&si>=0&&si<settlements_->count()){
        const Settlement*ss=settlements_->get(si);
        if(ss&&ss->faction>=1&&ss->faction<=4){int k=0;for(auto &n:list_)if(n.home_settlement==si)n.name=faction_person_name(ss->faction,100+k++);}
    }
    Settlement* sm=settlements_?settlements_->get_mut(si):nullptr;if(sm){
        for(int j=0;j<10;j++)sm->jobs[j]=0;
        // A colony captured from another country keeps its economy alive: if
        // the artisan/brewer tables are still there, one man stays artisan,
        // one brewer and one courier, so the camp keeps producing goods,
        // shipping them and earning coins instead of going idle.
        bool euro=(workbenches_&&workbenches_->has_kind_near(sm->x,sm->y,1,2500.0f)&&workbenches_->has_kind_near(sm->x,sm->y,2,2500.0f));
        if(euro&&workers>=5){
            sm->jobs[0]=workers-5;
            sm->jobs[2]=1;   // artisan
            sm->jobs[6]=1;   // brewer
            sm->jobs[7]=1;   // courier
            sm->jobs[8]=1;   // commander
            sm->jobs[9]=1;   // scout
        } else if(euro&&workers>=3){
            sm->jobs[0]=workers-3;
            sm->jobs[2]=1;
            sm->jobs[6]=1;
            sm->jobs[7]=1;
        } else sm->jobs[0]=workers;
        sync_jobs(si,sm->jobs);
    }
}
int NpcSystem::poll_capture(float px,float py,SettlementSystem& settlements){
    for(int si=0;si<settlements.count();si++){
        const Settlement*s=settlements.get(si);if(!s||!s->conflict||s->conquered)continue;
        bool any=false;for(auto &n:list_)if(n.home_settlement==si&&n.role>0)any=true;
        if(any)continue;
        if(npc_dist2(px,py,s->x,s->y)>1600.0f*1600.0f)continue;
        settlements.mark_conquered(si);captures_++;
        if(captures_>=2)for(auto &n:list_)if(n.role>0)n.role=2;
        return si;
    }
    return -1;
}
static int npc_parts_lost(const NpcSystem::Npc&n){
    return (n.headless?1:0)+(n.torso_cut?1:0)+(n.arm_cut[0]?1:0)+(n.arm_cut[1]?1:0)+(n.leg_cut[0]?1:0)+(n.leg_cut[1]?1:0);
}
static int npc_classify_part(const NpcSystem::Npc&n,float wx,float wy,float wz){
    // local model space: x forward, y side (positive=+Y limb groups), z height
    float cf=n.dfx,sf=n.dfy,fl=std::hypot(cf,sf);
    if(fl<1e-4f){cf=1.0f;sf=0.0f;}else{cf/=fl;sf/=fl;}
    float rx=wx-n.x,ry=wy-n.y;
    float ly=-rx*sf+ry*cf;
    float lz=wz-n.z;
    bool bothLegs=n.leg_cut[0]&&n.leg_cut[1];
    if(!n.torso_cut){
        float oz=lz+(bothLegs?23.0f:0.0f);
        if(!n.headless&&oz>=44.0f&&std::fabs(ly)<13.5f)return 0; // head
        if(oz>=34.0f&&oz<=50.0f&&std::fabs(ly)>=10.5f){
            int arm=(ly>0.0f)?0:1;if(!n.arm_cut[arm])return 1+arm;
        }
        if(oz<26.0f&&std::fabs(ly)<9.0f){
            int leg=(ly>0.0f)?0:1;if(!n.leg_cut[leg])return 3+leg;
        }
        return 5; // torso
    }
    // Torso gone: head/arms have dropped ~22 (plus 23 if both legs gone).
    float oz=lz+(bothLegs?23.0f:0.0f);
    if(!n.headless&&oz>=22.0f&&oz<=40.0f&&std::fabs(ly)<10.5f)return 0;
    if(oz>=14.0f&&oz<=29.0f&&std::fabs(ly)>=9.5f){
        int arm=(ly>0.0f)?0:1;if(!n.arm_cut[arm])return 1+arm;
    }
    if(oz<24.0f&&std::fabs(ly)<9.0f){
        int leg=(ly>0.0f)?0:1;if(!n.leg_cut[leg])return 3+leg;
    }
    return 5;
}
static void npc_cut_part(NpcSystem::Npc&n,int part,float ux,float uy,std::vector<NpcSystem::DetachedPart>&parts,int fac){
    if(part<0||part>5)return;
    int before=npc_parts_lost(n);
    if(before==0)n.head_bleed_max=std::max(n.health,n.musket?147.5f:100.0f);
    bool changed=false;
    if(part==0){
        if(!n.headless){n.headless=true;changed=true;n.blood_t=0.0f;}
    }else if(part==1||part==2){
        int a=part-1;
        if(!n.arm_cut[a]){
            n.arm_cut[a]=true;changed=true;
            if(n.arm_cut[0]&&n.arm_cut[1]){
                n.attack_windup=0.0f;n.attack_windup_total=0.0f;n.attack_anim=0.0f;
                n.blocking=false;n.block_recover=0.0f;
            }
        }
    }else if(part==3||part==4){
        int l=part-3;
        if(!n.leg_cut[l]){
            n.leg_cut[l]=true;changed=true;
            if(n.leg_cut[0]&&n.leg_cut[1])n.dodge_t=0.0f;
        }
    }else if(part==5){
        if(!n.torso_cut){n.torso_cut=true;n.health*=0.5f;changed=true;}
    }
    if(changed){
        bool bothLegs=n.leg_cut[0]&&n.leg_cut[1];
        NpcSystem::DetachedPart dp{};
        dp.kind=part;dp.fac=fac;dp.landed=false;
        float side=((int)std::floor((n.x+n.y)*0.013f+(float)part*3.7f)&1)?1.0f:-1.0f;
        if(part==0){
            float drop=(n.torso_cut?22.0f:0.0f)+(bothLegs?23.0f:0.0f);
            dp.x=n.x;dp.y=n.y;dp.z=n.z+53.0f-drop;
            dp.vx=ux*320.0f-uy*150.0f*side;
            dp.vy=uy*320.0f+ux*150.0f*side;
            dp.vz=230.0f+std::fabs(std::sin(n.y*0.02f))*70.0f;
            dp.yaw=std::atan2(-uy,-ux);
            dp.spin=side*8.0f;
            dp.land_z=n.z+8.0f;
        }else{
            float drop=(part==5?0.0f:(n.torso_cut?22.0f:0.0f))+(bothLegs?23.0f:0.0f);
            float lx=2.0f,ly=0.0f,lz=23.0f;
            if(part==1||part==2){
                int a=part-1;lx=5.0f;ly=(a==0?14.0f:-14.0f);lz=43.0f-drop;
            }else if(part==3||part==4){
                int l=part-3;lx=2.0f;ly=(l==0?2.5f:-2.5f);lz=22.0f;
            }else{
                lx=1.5f;ly=0.0f;lz=34.0f-(bothLegs?23.0f:0.0f);
            }
            float cf=n.dfx,sf=n.dfy;float fl=std::hypot(cf,sf);
            if(fl<1e-4f){cf=0.0f;sf=1.0f;}else{cf/=fl;sf/=fl;}
            dp.x=n.x+lx*cf-ly*sf;
            dp.y=n.y+lx*sf+ly*cf;
            dp.z=n.z+lz;
            float kick=(part==5)?205.0f:245.0f;
            dp.vx=ux*kick-uy*side*105.0f;
            dp.vy=uy*kick+ux*side*105.0f;
            dp.vz=190.0f+((part*37)%3)*35.0f;
            dp.yaw=std::atan2(-uy,-ux);
            dp.spin=side*(5.0f+0.8f*(float)part);
            dp.land_z=n.z+4.0f;
        }
        parts.push_back(dp);
    }
    if(changed&&std::getenv("BP_TRACE"))
        fprintf(stderr,"NPC PART CUT camp=%d name=%s part=%d lost=%d hp=%.1f\n",n.home_settlement,n.name.c_str(),part,npc_parts_lost(n),n.health);
}
static bool npc_part_is_cut(const NpcSystem::Npc&n,int part){
    if(part==0)return n.headless;
    if(part==1||part==2)return n.arm_cut[part-1];
    if(part==3||part==4)return n.leg_cut[part-3];
    if(part==5)return n.torso_cut;
    return true;
}
static bool npc_try_cut(NpcSystem::Npc&n,int part,float damage,float attacker_skill,float roll){
    if(part<0||part>5||npc_part_is_cut(n,part))return false;
    float atk=std::clamp(attacker_skill,0.0f,1.0f);
    float def=std::clamp(std::max(n.axe_skill,n.shooting_skill),0.0f,1.0f);
    // Skill disparity sets the cap: 15% at level 0 vs max level, 80% max vs level 0.
    float base=std::clamp(0.475f+0.325f*(atk-def),0.15f,0.80f);
    float threshold=(part==0)?36.0f:((part==5)?80.0f:32.0f);
    n.part_dmg[part]+=std::max(0.0f,damage);
    float dmgfrac=std::clamp(n.part_dmg[part]/threshold,0.0f,1.0f);
    return roll<base*dmgfrac;
}
bool NpcSystem::axe_hit(const NpcCamera& cam,float reach,float attacker_skill){
    float cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float dx=std::cos(cam.yaw)*cp,dy=std::sin(cam.yaw)*cp,dz=sp;
    float best=reach+1.0f;int hit=-1;
    auto ray_sphere=[&](float cx,float cy,float cz,float r,float&t)->bool{
        float ox=cam.x-cx,oy=cam.y-cy,oz=cam.z-cz;
        float b=ox*dx+oy*dy+oz*dz;
        float c=ox*ox+oy*oy+oz*oz-r*r;
        float disc=b*b-c;if(disc<0.0f)return false;
        float sq=std::sqrt(disc);float t0=-b-sq;
        if(t0<0.0f){t0=-b+sq;if(t0<0.0f)return false;}
        t=t0;return true;
    };
    for(size_t idx=0;idx<list_.size();idx++){
        auto &n=list_[idx];
        float t;
        bool bothLegs=n.leg_cut[0]&&n.leg_cut[1];
        float bz=n.z+28.0f,br=23.0f;
        float hz=n.z+54.0f,hr=13.0f;
        if(n.torso_cut&&bothLegs){bz=n.z+4.0f;br=12.0f;hz=n.z+8.0f;hr=9.0f;}
        else if(n.torso_cut){bz=n.z+18.0f;br=20.0f;hz=n.z+31.0f;hr=10.0f;}
        else if(bothLegs){bz=n.z+10.0f;br=17.0f;hz=n.z+31.0f;hr=11.0f;}
        if(ray_sphere(n.x,n.y,bz,br,t)&&t<best){best=t;hit=(int)idx;}
        if(!n.headless&&ray_sphere(n.x,n.y,hz,hr,t)&&t<best){best=t;hit=(int)idx;}
    }
    if(hit<0)return false;
    auto &n=list_[hit];
    // The player attacked an NPC belonging to a European power.
    if(settlements_){
        const Settlement*ss=settlements_->get(n.home_settlement);
        if(ss&&ss->faction>=1&&ss->faction<=4)player_attack_faction_=ss->faction;
    }
    // Native warriors deterministically raise their axe/bow between attacks;
    // a frontal hit into an active guard is blocked, briefly opening the guard.
    float pdx=cam.x-n.x,pdy=cam.y-n.y,pdl=std::hypot(pdx,pdy);
    bool front=pdl<1e-4f||((n.dfx*pdx+n.dfy*pdy)/pdl>0.05f);
    if(n.blocking&&n.block_recover<=0.0f&&front){
        n.block_recover=0.36f;
        n.hurt=0.10f;
        n.stagger=std::max(n.stagger,0.16f);
        if(std::getenv("BP_TRACE"))fprintf(stderr,"NPC BLOCK camp=%d name=%s\n",n.home_settlement,n.name.c_str());
        return true;
    }
    float hitx=cam.x+dx*best,hity=cam.y+dy*best,hitz=cam.z+dz*best;
    int part=npc_classify_part(n,hitx,hity,hitz);
    bool decap=(part==0&&!n.headless);
    float ux=1.0f,uy=0.0f;
    if(pdl>1e-4f){ux=(n.x-cam.x)/pdl;uy=(n.y-cam.y)/pdl;}
    int fac=0;if(settlements_&&n.home_settlement>=0&&n.home_settlement<settlements_->count()){const Settlement*ss=settlements_->get(n.home_settlement);if(ss)fac=ss->faction;}
    bool didCut=npc_try_cut(n,part,34.0f,attacker_skill,frand());
    if(didCut)npc_cut_part(n,part,ux,uy,detached_parts_,fac);
    if(didCut&&decap){
        if(std::getenv("BP_TRACE"))fprintf(stderr,"NPC HEADSHOT camp=%d name=%s hp=%.0f bleed=%.1f/s\n",n.home_settlement,n.name.c_str(),n.health,n.head_bleed_max*0.05f);
        n.health-=34.0f;n.hurt=1.2f;
        if(n.health<=0.0f){if(workbenches_)workbenches_->npc_removed(hit);list_.erase(list_.begin()+hit);}
        return true;
    }
    n.block_recover=std::max(n.block_recover,0.08f);
    // Hit stagger: interrupt charge-up/guard, then stagger backwards over time
    // (moving at knockback speed, collision-checked) until clear of melee range.
    n.attack_windup=0.0f;n.attack_windup_total=0.0f;n.attack_anim=0.0f;
    n.blocking=false;n.block_recover=0.0f;
    n.stagger=std::max(n.stagger,0.95f);
    if(pdl>1e-4f){
        n.knock_dx=(n.x-cam.x)/pdl;n.knock_dy=(n.y-cam.y)/pdl;
        n.knock_left=125.0f;
    }
    n.health-=34.0f;
    n.hurt=1.2f;
    if(n.health<=0.0f){if(workbenches_)workbenches_->npc_removed(hit);list_.erase(list_.begin()+hit);}
    return true;
}
bool NpcSystem::damage_at(float x,float y,float z,float damage,float attacker_skill){
    for(size_t i=0;i<list_.size();i++){
        auto &n=list_[i];
        if(z<-8.0f||z>78.0f)continue;
        float dx=x-n.x,dy=y-n.y;
        if(dx*dx+dy*dy>26.0f*26.0f)continue;
        if(settlements_){
            const Settlement*ss=settlements_->get(n.home_settlement);
            if(ss&&ss->faction>=1&&ss->faction<=4)player_attack_faction_=ss->faction;
        }
        float pux=0.0f,puy=1.0f;
        {float dl=std::hypot(n.x-x,n.y-y);if(dl>1e-4f){pux=(n.x-x)/dl;puy=(n.y-y)/dl;}else{pux=n.dfx;puy=n.dfy;}}
        int part=npc_classify_part(n,x,y,z);
        int fac=0;if(settlements_&&n.home_settlement>=0&&n.home_settlement<settlements_->count()){const Settlement*ss=settlements_->get(n.home_settlement);if(ss)fac=ss->faction;}
        if(npc_try_cut(n,part,damage,attacker_skill,frand()))npc_cut_part(n,part,pux,puy,detached_parts_,fac);
        n.health-=damage;n.hurt=1.2f;
        if(n.health<=0.0f){if(workbenches_)workbenches_->npc_removed((int)i);list_.erase(list_.begin()+i);}
        return true;
    }
    return false;
}
int NpcSystem::warriors_at(int si) const{int n=0;for(const auto&x:list_)if(x.health>0&&x.role>0&&x.home_settlement==si)n++;return n;}
int NpcSystem::conquered_workers(int si) const{int n=0;for(auto&x:list_)if(x.home_settlement==si&&x.conquered&&x.role==0)n++;return n;}
bool NpcSystem::assign_field(int si,int fi){
    Npc*best=nullptr;size_t bestn=(size_t)-1;
    for(auto &n:list_)if(n.home_settlement==si&&n.role==0&&n.job==0){if(n.fields.size()<bestn){bestn=n.fields.size();best=&n;}}
    if(!best)return false;best->fields.push_back(fi);return true;
}
bool NpcSystem::assign_group(int si,int group){
    Settlement* sm=settlements_?settlements_->get_mut(si):nullptr;if(!sm)return false;
    std::vector<int> tiles;for(size_t fi=0;fi<sm->fields.size();fi++)if(sm->fields[fi].group==group)tiles.push_back((int)fi);
    if(tiles.empty())return false;
    Npc* best=nullptr;size_t bestn=(size_t)-1;
    for(auto &n:list_)if(n.home_settlement==si&&n.role==0&&n.job==0){
        size_t groups=0;std::set<int> gs;for(int fi:n.fields)if(fi>=0&&fi<(int)sm->fields.size())gs.insert(sm->fields[fi].group);
        groups=gs.size();if(groups<bestn){bestn=groups;best=&n;}
    }
    if(!best){
        // No farmer job exists: promote the worker with the fewest duties to
        // farmer so a designated field can never sit with nobody to tend it.
        for(auto &n:list_)if(n.home_settlement==si&&n.role==0){
            if(n.job==2||n.job==6||n.job==7||n.job==8||n.job==9||n.job==3)continue;
            if(n.fields.size()<bestn){bestn=n.fields.size();best=&n;}
        }
        if(!best)return false;
        if(best->job>=0&&best->job<8&&sm->jobs[best->job]>0)sm->jobs[best->job]--;
        if(sm->jobs[0]<99)sm->jobs[0]++;
        best->job=0;best->orchard_group=-1;
    }
    for(auto &n:list_){
        n.fields.erase(std::remove_if(n.fields.begin(),n.fields.end(),[&](int fi){
            return fi>=0&&fi<(int)sm->fields.size()&&sm->fields[fi].group==group;
        }),n.fields.end());
    }
    size_t first_new=best->fields.size();
    for(int fi:tiles){best->fields.push_back(fi);sm->field_owner[fi]=-1;}
    for(size_t i=0;i<list_.size();i++)if(&list_[i]==best)for(int fi:tiles)sm->field_owner[fi]=(int)i;
    // Start working on the freshly designated group right away (it is usually
    // untilled and should be the first thing this farmer does).
    best->next_field=(int)first_new;best->task_fi=-1;best->task_action=0;
    return true;
}
bool NpcSystem::assign_orchard_group(int si,int group){
    Settlement* sm=settlements_?settlements_->get_mut(si):nullptr;if(!sm)return false;
    Npc* best=nullptr;
    // A logger takes at most one orchard.  Prefer an already-assigned logger
    // who has no orchard yet.
    for(auto &n:list_)if(n.home_settlement==si&&n.role==0&&n.job==1&&n.orchard_group<0){best=&n;break;}
    if(!best){
        // No logger exists yet.  Promote the farmer with the fewest field
        // obligations so the new orchard does not sit unassigned forever.
        size_t fewest=(size_t)-1;
        for(auto &n:list_)if(n.home_settlement==si&&n.role==0&&n.job==0){
            if(n.fields.size()<fewest){fewest=n.fields.size();best=&n;}
        }
        if(!best)return false;
        for(int fi:best->fields)if(fi>=0&&fi<(int)sm->field_owner.size())sm->field_owner[fi]=-1;
        best->fields.clear();best->task_fi=-1;best->task_action=0;
        best->job=1;best->orchard_group=-1;
        if(sm->jobs[0]>0)--sm->jobs[0];++sm->jobs[1];
    }
    best->orchard_group=group;best->task_fi=-1;best->task_action=0;best->produce_acc=0;
    int minx=999999,miny=999999;
    for(auto &f:sm->fields)if(f.group==group&&f.type==1){minx=std::min(minx,f.tx);miny=std::min(miny,f.ty);}
    (void)minx;(void)miny;
    for(auto &f:sm->fields)if(f.group==group){
        f.type=1;
        f.span=orchard_slot(f.tx,f.ty)?1:0;
    }
    return true;
}
void NpcSystem::rebalance_farm_fields(int si){
    Settlement*sm=settlements_?settlements_->get_mut(si):nullptr;if(!sm)return;
    // One logger per orchard group (promotes a spare job-0 worker if needed).
    std::set<int> og;for(auto&f:sm->fields)if(f.active&&f.type==1)og.insert(f.group);
    for(int g:og){
        bool owned=false;
        for(auto&n:list_)if(n.home_settlement==si&&n.role==0&&n.job==1&&n.orchard_group==g)owned=true;
        if(!owned)assign_orchard_group(si,g);
    }
    // Give every farmer a compact contiguous chunk of each crop kind.  This
    // keeps walking between assigned tiles short instead of zig-zagging across
    // the whole field block, and alternating chunk order per farmer keeps both
    // raw wheat and leaf flowing to the camp chests from the start.
    std::map<int,std::vector<int>> by_kind;
    for(size_t i=0;i<sm->fields.size();i++)if(sm->fields[i].active&&sm->fields[i].type==0)by_kind[sm->fields[i].target_kind].push_back((int)i);
    std::vector<int> farmers;
    for(size_t i=0;i<list_.size();i++){
        if(list_[i].home_settlement==si&&list_[i].role==0){list_[i].fields.clear();}
        if(list_[i].home_settlement==si&&list_[i].role==0&&list_[i].job==0)farmers.push_back((int)i);
    }
    sm->field_owner.assign(sm->fields.size(),-1);
    if(farmers.empty()||by_kind.empty())return;
    size_t F=farmers.size();
    std::vector<std::vector<std::vector<int>>> chunks_by_kind;
    for(auto&kv:by_kind){
        auto vec=kv.second;
        std::sort(vec.begin(),vec.end(),[&](int a,int b){
            const auto&fa=sm->fields[a];const auto&fb=sm->fields[b];
            if(fa.ty!=fb.ty)return fa.ty<fb.ty;return fa.tx<fb.tx;
        });
        std::vector<std::vector<int>> chunks(F);
        for(size_t k=0;k<vec.size();k++){
            size_t j=k*F/vec.size();if(j>=F)j=F-1;
            chunks[j].push_back(vec[k]);
        }
        chunks_by_kind.push_back(std::move(chunks));
    }
    for(size_t fi=0;fi<F;fi++){
        int idx=farmers[fi];auto&dst=list_[idx].fields;
        if((fi&1)==0){
            for(auto&ch:chunks_by_kind)for(int f:ch[fi]){dst.push_back(f);sm->field_owner[f]=idx;}
        } else {
            for(size_t q=chunks_by_kind.size();q-->0;)for(int f:chunks_by_kind[q][fi]){dst.push_back(f);sm->field_owner[f]=idx;}
        }
    }
    for(int idx:farmers){list_[idx].next_field=0;list_[idx].task_fi=-1;list_[idx].task_action=0;list_[idx].food_si=si;}
}
void NpcSystem::auto_assign_jobs(){
    if(!settlements_||!workbenches_)return;
    for(int si=0;si<settlements_->count();si++){
        Settlement*sm=settlements_->get_mut(si);if(!sm)continue;
        bool hasA=workbenches_->has_kind_near(sm->x,sm->y,1,2500.0f);
        bool hasB=workbenches_->has_kind_near(sm->x,sm->y,2,2500.0f);
        if(!hasA&&!hasB)continue;
        bool changed=false;
        static const int WANT[5]={2,6,7,8,9};
        for(int wi=0;wi<5;wi++){
            int job=WANT[wi];
            if((job==2&&!hasA)||(job==6&&!hasB))continue;
            bool exists=false;
            for(auto&q:list_)if(q.health>0&&q.home_settlement==si&&q.role==0&&q.job==job){exists=true;break;}
            if(exists)continue;
            Npc*pick=nullptr;size_t bestn=(size_t)-1;
            for(auto&q:list_)if(q.health>0&&q.home_settlement==si&&q.role==0&&q.job==0){
                if(q.fields.size()<bestn){bestn=q.fields.size();pick=&q;}
            }
            if(!pick)continue;
            int idx=(int)(pick-list_.data());
            pick->job=job;pick->fields.clear();pick->task_fi=-1;pick->task_action=0;
            pick->produce_acc=0;pick->hauling=false;pick->bench_idx=-1;
            if(workbenches_)workbenches_->release_owner(idx);
            if(std::getenv("BP_TRACE"))fprintf(stderr,"AUTO JOB camp=%d worker=%s job=%d\n",si,pick->name.c_str(),job);
            changed=true;
        }
        if(changed){
            rebalance_farm_fields(si);
            for(int j=0;j<10;j++)sm->jobs[j]=0;
            for(auto&q:list_)if(q.home_settlement==si&&q.role==0&&q.health>0&&q.job>=0&&q.job<10)sm->jobs[q.job]++;
        }
    }
}
void NpcSystem::recount_jobs(){
    if(!settlements_)return;
    for(int si=0;si<settlements_->count();si++){
        Settlement*sm=settlements_->get_mut(si);if(!sm)continue;
        for(int j=0;j<10;j++)sm->jobs[j]=0;
        for(auto&n:list_)if(n.health>0&&n.home_settlement==si&&n.role==0&&n.job>=0&&n.job<10)sm->jobs[n.job]++;
    }
}
void NpcSystem::sync_jobs(int si,const int jobs[10]){
    if(!settlements_)return;
    Settlement* sm=settlements_->get_mut(si);if(!sm)return;
    int desired[10]{};
    for(int j=0;j<10;j++)desired[j]=std::max(0,jobs[j]);
    desired[4]=0;   // unused legacy job slot
    auto valid=[&](int j){return j>=0&&j<10&&j!=4;};
    auto reset_to=[&](int idx,int newjob){
        if(idx<0||idx>=(int)list_.size())return;
        Npc&n=list_[idx];int old=n.job;if(old==newjob)return;
        if(horses_&&n.ride_horse>=0){horses_->release_npc_horse(n.ride_horse);n.ride_horse=-1;}
        n.ride_mounted=false;n.rider_at_stop=false;
        if(workbenches_)workbenches_->release_owner(idx);
        n.bench_idx=-1;n.produce_acc=0.0f;
        if(old==1)n.orchard_group=-1;
        if(old==5){
            if(horses_&&n.delivery_horse>=0)horses_->release_delivery_horse(n.delivery_horse);
            if(delivery_&&!n.delivery_orders.empty())delivery_->release_trip(n.delivery_orders,15.0f);
            n.delivery_horse=-1;n.delivery_orders.clear();n.delivery_counts.clear();n.delivery_phase=0;n.delivery_cash=0;
        }
        n.fields.clear();n.task_fi=-1;n.task_action=0;n.next_field=0;n.hauling=false;
        n.nav_n=0;n.wait=0.0f;n.walking=false;n.sleeping=false;n.work_timer=0.0f;n.wall_timer=0.0f;n.house_timer=0.0f;
        if(newjob==9){n.scout_target=-1;n.scout_phase=0;n.scout_timer=0.0f;n.wait=30.0f;}
        if(std::getenv("BP_TRACE"))fprintf(stderr,"JOB camp=%d %s %d->%d\n",si,n.name.c_str(),old,newjob);
        n.job=newjob;
    };
    std::vector<int> workers[10];
    std::vector<int> pool;
    for(int i=0;i<(int)list_.size();i++){
        Npc&n=list_[i];if(n.health<=0||n.home_settlement!=si||n.role!=0||n.musician||n.dancer)continue;
        int j=n.job;
        if(valid(j))workers[j].push_back(i);else pool.push_back(i);
    }
    // Remove only overstaffed jobs so the rest of the workers keep their roles.
    for(int j=0;j<10;j++){
        if(!valid(j))continue;
        while((int)workers[j].size()>desired[j]){
            int idx=workers[j].back();workers[j].pop_back();
            reset_to(idx,-1);pool.push_back(idx);
        }
    }
    // Fill requested vacancies immediately from the unemployed pool.
    for(int j=0;j<10;j++){
        if(!valid(j))continue;
        while((int)workers[j].size()<desired[j]&&!pool.empty()){
            int idx=pool.back();pool.pop_back();
            reset_to(idx,j);workers[j].push_back(idx);
        }
    }
    for(int j=0;j<10;j++)sm->jobs[j]=valid(j)?(int)workers[j].size():0;
    rebalance_farm_fields(si);
    // rebalancing may promote a logger for an orchard; reflect real counts.
    for(int j=0;j<10;j++)sm->jobs[j]=0;
    for(auto&n:list_)if(n.health>0&&n.home_settlement==si&&n.role==0&&n.job>=0&&n.job<10)sm->jobs[n.job]++;
}
bool NpcSystem::work_wall_orders(Npc&n,int idx,int si,float dt){
    (void)idx;
    if(!settlements_||!workbenches_||!chests_)return false;
    Settlement* sm=settlements_->get_mut(si);
    if(!sm||(sm->wall_orders.empty()&&sm->wall_demolish.empty())){n.wall_timer=0.0f;return false;}
    // Demolition orders first: walk to the marked wall, take it down and keep
    // the recovered wall item in the worker's inventory.
    if(!sm->wall_demolish.empty()){
        WallDemolish d=sm->wall_demolish.front();
        const Workbench* target=nullptr;
        for(auto&w:workbenches_->all())if(w.kind==8&&w.bx==d.tx&&w.by==d.ty&&w.bz==d.bz){target=&w;break;}
        if(!target){
            sm->wall_demolish.erase(sm->wall_demolish.begin());
            return true;
        }
        if(npc_room_for(n,ITEM_WALL)<=0)return false;
        float wx=d.tx*32.0f+16.0f,wy=d.ty*32.0f+16.0f;
        if(walk_to(n,wx,wy,42.0f,dt))return true;
        n.wall_timer+=dt;
        if(n.wall_timer<0.35f)return true;
        n.wall_timer=0.0f;
        if(workbenches_->remove_wall(d.tx,d.ty,d.bz)){
            add_npc_item(n,ITEM_WALL,1,3);
            sm->wall_demolish.erase(sm->wall_demolish.begin());
            if(std::getenv("BP_TRACE"))fprintf(stderr,"WALL DEMOLISH camp=%d tile=%d,%d bz=%d by=%s carried=%d remaining=%zu\n",
                si,d.tx,d.ty,d.bz,n.name.c_str(),npc_item_count(n,ITEM_WALL),sm->wall_demolish.size());
        } else {
            sm->wall_demolish.erase(sm->wall_demolish.begin());
        }
        return true;
    }
    if(sm->wall_orders.empty())return false;
    int needed=(int)sm->wall_orders.size();
    int carry=0,wood=0;
    for(int i=0;i<16;i++)if(n.inv_count[i]>0){
        if(n.inv[i]==ITEM_WALL)carry+=n.inv_count[i];
        if(is_wood_item(n.inv[i]))wood+=n.inv_count[i];
    }
    auto consume_wood=[&](int amount)->bool{
        int left=amount;
        for(int i=0;i<16&&left>0;i++)if(n.inv_count[i]>0&&is_wood_item(n.inv[i])){
            int k=std::min(left,n.inv_count[i]);n.inv_count[i]-=k;left-=k;
            if(n.inv_count[i]<=0){n.inv[i]=0;n.inv_count[i]=0;n.inv_grade[i]=-1;}
        }
        return left==0;
    };
    auto station_pos=[&](float&sx,float&sy)->bool{
        static const int kinds[3]={0,1,2};
        for(int ki=0;ki<3;ki++){
            int kind=kinds[ki];float bd=1e30f;bool found=false;float bx=0,by=0;
            for(auto&w:workbenches_->all()){
                if(w.kind!=kind)continue;
                float cx=(w.rot==0?(w.bx+1.0f):(w.bx+0.5f))*32.0f;
                float cy=(w.rot==0?(w.by+0.5f):(w.by+1.0f))*32.0f;
                if(std::hypot(cx-sm->x,cy-sm->y)>std::max(2000.0f,sm->clear_radius+300.0f))continue;
                float d=std::hypot(cx-n.x,cy-n.y);
                if(d<bd){bd=d;bx=cx;by=cy;found=true;}
            }
            if(found){sx=bx;sy=by;return true;}
        }
        // No production table available (e.g. a freshly conquered native
        // camp): the workers can still craft at the settlement campfire.
        sx=sm->x;sy=sm->y;return true;
    };
    // Once the carried walls cover the pending orders (or there is no more
    // wood to turn into walls), place them exactly on the ordered tiles.
    if(carry>0&&(carry>=needed||wood<5)){
        WallOrder o=sm->wall_orders.front();
        bool occupied=(blocks_&&blocks_->occupied(o.tx,o.ty,0))||(chests_&&chests_->occupied(o.tx,o.ty))||(workbenches_&&workbenches_->occupied(o.tx,o.ty,0));
        if(occupied){sm->wall_orders.erase(sm->wall_orders.begin());return true;}
        float tx=o.tx*32.0f+16.0f,ty=o.ty*32.0f+16.0f;
        if(walk_to(n,tx,ty,18.0f,dt))return true;
        occupied=(blocks_&&blocks_->occupied(o.tx,o.ty,0))||(chests_&&chests_->occupied(o.tx,o.ty))||(workbenches_&&workbenches_->occupied(o.tx,o.ty,0));
        if(!occupied&&workbenches_->place(o.tx,o.ty,0,o.rot,8)){
            int g=3;if(npc_take_item(n,ITEM_WALL,1,&g)>0){
                sm->wall_orders.erase(sm->wall_orders.begin());
                if(std::getenv("BP_TRACE"))fprintf(stderr,"WALL BUILT camp=%d tile=%d,%d rot=%d by=%s remaining=%zu\n",si,o.tx,o.ty,o.rot,n.name.c_str(),sm->wall_orders.size());
            }
        } else {
            sm->wall_orders.erase(sm->wall_orders.begin());
        }
        return true;
    }
    // Enough wood: walk to the settlement workbench and craft all carried wood
    // into the walls needed before heading out to place them.
    if(wood>=5&&carry<needed){
        float sx=0,sy=0;if(!station_pos(sx,sy))return false;
        if(walk_to(n,sx,sy,34.0f,dt))return true;
        n.wall_timer+=dt;
        if(n.wall_timer<0.45f)return true;
        n.wall_timer=0.0f;
        if(consume_wood(5)){
            add_npc_item(n,ITEM_WALL,1,3);
            if(std::getenv("BP_TRACE"))fprintf(stderr,"WALL CRAFT camp=%d by=%s walls=%d\n",si,n.name.c_str(),carry+1);
        }
        return true;
    }
    // Fetch wood from a local settlement chest.
    if(wood<5){
        int want=std::min(500,std::max(5,needed*5-wood));
        int bestChest=-1;float bd=1e30f;
        for(int k=0;k<chests_->count();k++){
            const ChestEntity*c=chests_->get(k);if(!c)continue;
            float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;
            if(std::hypot(cx-sm->x,cy-sm->y)>std::max(2000.0f,sm->clear_radius+300.0f))continue;
            float d=std::hypot(cx-n.x,cy-n.y);if(d>=bd)continue;
            bool hasWood=false;
            for(int j=0;j<64;j++)if(c->ids[j]>0&&c->counts[j]>0&&is_wood_item(c->ids[j])){hasWood=true;break;}
            if(hasWood){bd=d;bestChest=k;}
        }
        if(bestChest<0)return false;
        const ChestEntity*c=chests_->get(bestChest);if(!c)return false;
        float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;
        if(walk_to(n,cx,cy,22.0f,dt))return true;
        int left=want;
        for(int j=0;j<64&&left>0;j++){
            int id=c->ids[j];if(id<=0||c->counts[j]<=0||!is_wood_item(id))continue;
            int room=npc_room_for(n,id);if(room<=0)continue;
            int take=std::min(left,std::min(c->counts[j],room));if(take<=0)continue;
            int g=3;int got=chests_->take(bestChest,id,take,g);
            if(got>0){int before=npc_item_count(n,id);add_npc_item(n,id,got,g);int added=npc_item_count(n,id)-before;left-=added;}
        }
        if(std::getenv("BP_TRACE"))fprintf(stderr,"WALL WOOD camp=%d by=%s took=%d wood_now=%d\n",si,n.name.c_str(),want-left,wood+(want-left));
        return true;
    }
    return false;
}
static const int HOUSE_BED_WOOD=25;
bool NpcSystem::work_house_orders(Npc&n,int idx,int si,float dt){
    (void)idx;
    if(!settlements_||!workbenches_||!blocks_||!chests_)return false;
    const HousePrefab&pf=camp_house_prefab();
    if(!pf.valid||pf.blocks.empty())return false;
    Settlement* sm=settlements_->get_mut(si);
    if(!sm)return false;
    auto wb_has_kind_at=[&](int kind,int bx,int by,int bz)->const Workbench*{
        for(auto&w:workbenches_->all())if(w.kind==kind&&w.bx==bx&&w.by==by&&w.bz==bz)return &w;
        return nullptr;
    };
    auto count_wood=[&](){
        int wd=0;for(int i=0;i<16;i++)if(n.inv_count[i]>0&&is_wood_item(n.inv[i]))wd+=n.inv_count[i];return wd;
    };
    auto consume_wood=[&](int amount)->bool{
        int left=amount;
        for(int i=0;i<16&&left>0;i++)if(n.inv_count[i]>0&&is_wood_item(n.inv[i])){
            int k=std::min(left,n.inv_count[i]);n.inv_count[i]-=k;left-=k;
            if(n.inv_count[i]<=0){n.inv[i]=0;n.inv_count[i]=0;n.inv_grade[i]=-1;}
        }
        return left==0;
    };
    auto station_pos=[&](float&sx,float&sy)->bool{
        static const int kinds[3]={0,1,2};
        for(int ki=0;ki<3;ki++){
            int kind=kinds[ki];float bd=1e30f;bool found=false;float bx=0,by=0;
            for(auto&w:workbenches_->all()){
                if(w.kind!=kind)continue;
                float cx=(w.rot==0?(w.bx+1.0f):(w.bx+0.5f))*32.0f;
                float cy=(w.rot==0?(w.by+0.5f):(w.by+1.0f))*32.0f;
                if(std::hypot(cx-sm->x,cy-sm->y)>std::max(2000.0f,sm->clear_radius+300.0f))continue;
                float d=std::hypot(cx-n.x,cy-n.y);
                if(d<bd){bd=d;bx=cx;by=cy;found=true;}
            }
            if(found){sx=bx;sy=by;return true;}
        }
        // No production table: craft beds at the campfire instead of stalling.
        sx=sm->x;sy=sm->y;return true;
    };
    auto fetch_wood=[&](int want)->bool{
        if(want<=0)return false;
        int bestChest=-1;float bd=1e30f;
        for(int k=0;k<chests_->count();k++){
            const ChestEntity*c=chests_->get(k);if(!c)continue;
            float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;
            if(std::hypot(cx-sm->x,cy-sm->y)>std::max(2000.0f,sm->clear_radius+300.0f))continue;
            float d=std::hypot(cx-n.x,cy-n.y);if(d>=bd)continue;
            bool hasWood=false;
            for(int j=0;j<64;j++)if(c->ids[j]>0&&c->counts[j]>0&&is_wood_item(c->ids[j])){hasWood=true;break;}
            if(hasWood){bd=d;bestChest=k;}
        }
        if(bestChest<0)return false;
        const ChestEntity*c=chests_->get(bestChest);if(!c)return false;
        float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;
        if(walk_to(n,cx,cy,22.0f,dt))return true;
        int left=want;
        for(int j=0;j<64&&left>0;j++){
            int id=c->ids[j];if(id<=0||c->counts[j]<=0||!is_wood_item(id))continue;
            int room=npc_room_for(n,id);if(room<=0)continue;
            int take=std::min(left,std::min(c->counts[j],room));if(take<=0)continue;
            int g=3;int got=chests_->take(bestChest,id,take,g);
            if(got>0){int before=npc_item_count(n,id);add_npc_item(n,id,got,g);int added=npc_item_count(n,id)-before;left-=added;}
        }
        return left<want;
    };
    // Marked houses are dismantled top-to-bottom (roof -> walls -> floor ->
    // beds); recovered wood and beds go into the worker's inventory.
    for(size_t hi=0;hi<sm->houses.size();hi++){
        if(!sm->houses[hi].demolish)continue;
        HouseInstance h=sm->houses[hi];
        int remx=0,remy=0,remz=0;bool haveBlock=false;
        for(int k=(int)pf.blocks.size()-1;k>=0;k--){
            int rx,ry;house_rotate_cell(pf.blocks[k].dx,pf.blocks[k].dy,h.rot,rx,ry);
            int wx=h.tx+rx,wy=h.ty+ry,wz=pf.blocks[k].bz;
            if(blocks_->occupied(wx,wy,wz)){remx=wx;remy=wy;remz=wz;haveBlock=true;break;}
        }
        float cx=(h.tx+4.0f)*32.0f,cy=(h.ty+4.0f)*32.0f;
        if(haveBlock){
            if(npc_room_for(n,ITEM_WOOD)<=0)return false;
            if(std::hypot(n.x-cx,n.y-cy)>140.0f&&walk_to(n,cx,cy,42.0f,dt))return true;
            n.house_timer+=dt;if(n.house_timer<0.10f)return true;n.house_timer=0.0f;
            int type=0;
            if(blocks_->remove_block(remx,remy,remz,&type)){
                int item=(type>=2&&is_wood_item(type))?type:ITEM_WOOD;
                add_npc_item(n,item,1,3);
            }
            return true;
        }
        int bb_x=0,bb_y=0,bb_z=0,bb_rot=0;const Workbench*bedTarget=nullptr;
        for(auto&bed:pf.beds){
            int rx,ry;house_rotate_cell(bed.dx,bed.dy,h.rot,rx,ry);
            int wx=h.tx+rx,wy=h.ty+ry;int br=bed.rot^(h.rot&1);
            if(const Workbench*w=wb_has_kind_at(9,wx,wy,bed.bz)){bedTarget=w;bb_x=wx;bb_y=wy;bb_z=bed.bz;bb_rot=br;break;}
        }
        if(bedTarget){
            if(npc_room_for(n,ITEM_BED)<=0)return false;
            if(std::hypot(n.x-cx,n.y-cy)>140.0f&&walk_to(n,cx,cy,42.0f,dt))return true;
            n.house_timer+=dt;if(n.house_timer<0.10f)return true;n.house_timer=0.0f;
            if(workbenches_->remove_kind_at(9,bb_x,bb_y,bb_z)){
                add_npc_item(n,ITEM_BED,1,3);
                float bx=(bb_rot==0?(bb_x+1.0f):(bb_x+0.5f))*32.0f;
                float by=(bb_rot==0?(bb_y+0.5f):(bb_y+1.0f))*32.0f;
                int best=-1;float bd=1e30f;
                for(int bi=0;bi<(int)sm->beds.size();bi++){
                    float d=std::hypot(sm->beds[bi].x-bx,sm->beds[bi].y-by);
                    if(d<bd){bd=d;best=bi;}
                }
                if(best>=0&&bd<64.0f)sm->beds.erase(sm->beds.begin()+best);
            }
            return true;
        }
        if(std::getenv("BP_TRACE"))fprintf(stderr,"HOUSE DEMOLISHED camp=%d tile=%d,%d rot=%d by=%s wood=%d beds=%d\n",
            si,h.tx,h.ty,h.rot,n.name.c_str(),count_wood(),npc_item_count(n,ITEM_BED));
        sm->houses.erase(sm->houses.begin()+hi);
        return true;
    }
    if(sm->house_orders.empty()){n.house_timer=0.0f;return false;}
    HouseOrder o=sm->house_orders.front();
    int remBlocks=0,firstBlock=-1;
    for(int k=0;k<(int)pf.blocks.size();k++){
        int rx,ry;house_rotate_cell(pf.blocks[k].dx,pf.blocks[k].dy,o.rot,rx,ry);
        int wx=o.tx+rx,wy=o.ty+ry,wz=pf.blocks[k].bz;
        if(blocks_->occupied(wx,wy,wz))continue;
        remBlocks++;if(firstBlock<0)firstBlock=k;
    }
    int missingBeds=0;
    for(auto&bed:pf.beds){
        int rx,ry;house_rotate_cell(bed.dx,bed.dy,o.rot,rx,ry);
        int wx=o.tx+rx,wy=o.ty+ry;
        if(!wb_has_kind_at(9,wx,wy,bed.bz))missingBeds++;
    }
    if(remBlocks==0&&missingBeds==0){
        sm->houses.push_back({o.tx,o.ty,o.rot,false});
        sm->house_orders.erase(sm->house_orders.begin());
        if(std::getenv("BP_TRACE"))fprintf(stderr,"HOUSE BUILT camp=%d tile=%d,%d rot=%d by=%s wood=%d\n",si,o.tx,o.ty,o.rot,n.name.c_str(),count_wood());
        return true;
    }
    int wood=count_wood(),bedsHave=npc_item_count(n,ITEM_BED);
    int needBeds=std::max(0,missingBeds-bedsHave);
    if(needBeds>0){
        if(wood<HOUSE_BED_WOOD){
            if(fetch_wood(std::min(500,needBeds*HOUSE_BED_WOOD-wood)))return true;
            return false;
        }
        float sx=0,sy=0;if(!station_pos(sx,sy))return false;
        if(walk_to(n,sx,sy,34.0f,dt))return true;
        n.house_timer+=dt;if(n.house_timer<0.45f)return true;n.house_timer=0.0f;
        if(consume_wood(HOUSE_BED_WOOD)){
            add_npc_item(n,ITEM_BED,1,3);
            if(std::getenv("BP_TRACE"))fprintf(stderr,"HOUSE BED camp=%d by=%s beds=%d\n",si,n.name.c_str(),npc_item_count(n,ITEM_BED));
        }
        return true;
    }
    auto col_top=[&](int cx,int cy)->int{
        uint32_t m=blocks_->column_mask(cx,cy);int h=-1;
        for(int z=31;z>=0;--z)if(m&(1u<<z)){h=z;break;}
        return (h+1)*32;
    };
    auto pick_stand=[&](int wx,int wy,int bz,float&sxw,float&syw,int&sz,int skipx=-9999,int skipy=-9999)->bool{
        bool found=false;float best=1e30f;
        for(int r=1;r<=2&&!found;r++){
            for(int dy=-r;dy<=r;dy++)for(int dx=-r;dx<=r;dx++){
                if(std::max(std::abs(dx),std::abs(dy))!=r)continue;
                int cx=wx+dx,cy=wy+dy;
                if(cx==skipx&&cy==skipy)continue;
                int top=col_top(cx,cy);
                int diff=std::abs(top-bz*32);
                if(diff>44)continue;
                if(workbenches_->wall_blocks(cx,cy,(float)top))continue;
                float cwx=(cx+0.5f)*32.0f,cwy=(cy+0.5f)*32.0f;
                float twx=(wx+0.5f)*32.0f,twy=(wy+0.5f)*32.0f;
                float score=diff*0.5f+std::hypot(cwx-twx,cwy-twy)+std::hypot(cwx-n.x,cwy-n.y)*0.002f;
                if(score<best){best=score;sxw=cwx;syw=cwy;sz=top;found=true;}
            }
        }
        return found;
    };
    auto move_to_stand=[&](float hcx,float hcy,float sxw,float syw,int sz,float dt)->bool{
        // Walk normally to the house vicinity, then physically move/climb to
        // the chosen work position next to the current block.
        if(std::hypot(n.x-hcx,n.y-hcy)>14.0f*32.0f){
            if(walk_to(n,hcx,hcy,42.0f,dt))return true;
        }
        float dx=sxw-n.x,dy=syw-n.y,d=std::hypot(dx,dy);
        if(n.leg_cut[0]&&n.leg_cut[1])return false;
        n.house_climb=true;
        float spd=n.speed*0.52f;
        if(n.leg_cut[0]!=n.leg_cut[1])spd*=0.5f;
        if(d>0.5f){
            float st=std::min(d,spd*dt);
            n.x+=dx/d*st;n.y+=dy/d*st;n.fx=dx/d;n.fy=dy/d;n.dfx=n.fx;n.dfy=n.fy;
        }
        float dz=(float)sz-n.z;
        float zt=160.0f*dt;
        if(std::fabs(dz)<=zt)n.z=(float)sz;else n.z+=dz>0?zt:-zt;
        n.nav_n=0;
        return d>6.0f||std::fabs(dz)>3.0f;
    };
    if(remBlocks>0&&firstBlock>=0&&wood<1){
        if(fetch_wood(std::min(500,remBlocks)))return true;
        return false;
    }
    bool floorDone=(firstBlock<0||pf.blocks[firstBlock].bz>0);
    bool bedsReadyToPlace=missingBeds>0&&bedsHave>=missingBeds&&floorDone;
    if(remBlocks>0&&firstBlock>=0&&!bedsReadyToPlace){
        const HousePrefab::Block&b=pf.blocks[firstBlock];
        int rx,ry;house_rotate_cell(b.dx,b.dy,o.rot,rx,ry);
        int wx=o.tx+rx,wy=o.ty+ry;
        float txw=(wx+0.5f)*32.0f,tyw=(wy+0.5f)*32.0f;
        float sxw=txw,syw=tyw;int sxz=col_top(wx,wy);
        if(!pick_stand(wx,wy,b.bz,sxw,syw,sxz)){sxw=txw;syw=tyw;sxz=col_top(wx,wy);}
        float hcx=(o.tx+4.0f)*32.0f,hcy=(o.ty+4.0f)*32.0f;
        if(move_to_stand(hcx,hcy,sxw,syw,sxz,dt))return true;
        n.house_climb=true;
        float hdist=std::hypot(n.x-txw,n.y-tyw);
        float vdist=std::fabs(n.z-(float)b.bz*32.0f);
        if(hdist>80.0f||vdist>50.0f)return true;
        n.house_timer+=dt;if(n.house_timer<0.10f)return true;n.house_timer=0.0f;
        if(blocks_->place(wx,wy,b.bz,b.type))consume_wood(1);
        return true;
    }
    if(missingBeds>0){
        for(auto&bed:pf.beds){
            int rx,ry;house_rotate_cell(bed.dx,bed.dy,o.rot,rx,ry);
            int wx=o.tx+rx,wy=o.ty+ry;int br=bed.rot^(o.rot&1);
            if(wb_has_kind_at(9,wx,wy,bed.bz))continue;
            if(npc_item_count(n,ITEM_BED)<1)return false;
            int skipx=wx+((br&1)?0:1),skipy=wy+((br&1)?1:0);
            float sxw=(wx+0.5f)*32.0f,syw=(wy+0.5f)*32.0f;int sxz=col_top(wx,wy);
            if(!pick_stand(wx,wy,bed.bz,sxw,syw,sxz,skipx,skipy)){sxw=(wx+0.5f)*32.0f;syw=(wy+0.5f)*32.0f;sxz=col_top(wx,wy);}
            float hcx=(o.tx+4.0f)*32.0f,hcy=(o.ty+4.0f)*32.0f;
            if(move_to_stand(hcx,hcy,sxw,syw,sxz,dt))return true;
            n.house_climb=true;
            float hdist=std::hypot(n.x-((wx+0.5f)*32.0f),n.y-((wy+0.5f)*32.0f));
            float vdist=std::fabs(n.z-(float)bed.bz*32.0f);
            if(hdist>60.0f||vdist>44.0f)return true;
            n.house_timer+=dt;if(n.house_timer<0.20f)return true;n.house_timer=0.0f;
            if(workbenches_->place(wx,wy,bed.bz,br,9)){
                npc_take_item(n,ITEM_BED,1);
                float bcx=(br==0?(wx+1.0f):(wx+0.5f))*32.0f;
                float bcy=(br==0?(wy+0.5f):(wy+1.0f))*32.0f;
                sm->beds.push_back([&](){SettlementBed nb;nb.x=bcx;nb.y=bcy;nb.has_mesh=true;nb.axis_x=(br==0);nb.top_z=13.45f;nb.z=(float)bed.bz*32.0f;return nb;}());
                if(std::getenv("BP_TRACE"))fprintf(stderr,"HOUSE BED PLACED camp=%d tile=%d,%d rot=%d by=%s\n",si,wx,wy,br,n.name.c_str());
            }
            return true;
        }
    }
    return false;
}
void NpcSystem::work_logger(Npc&n,int idx,float dt){
    (void)idx;
    Settlement* sm=settlements_?settlements_->get_mut(n.food_si):nullptr;
    if(!sm)sm=settlements_?settlements_->get_mut(n.home_settlement):nullptr;
    if(!sm)return;
    if(n.orchard_group<0){
        // A logger without an orchard claims any orchard group nobody tends.
        for(auto&f:sm->fields){
            if(!f.active||f.type!=1)continue;
            bool owned=false;
            for(auto&q:list_)if(q.health>0&&q.home_settlement==n.home_settlement&&q.role==0&&q.job==1&&&q!=&n&&q.orchard_group==f.group){owned=true;break;}
            if(!owned){n.orchard_group=f.group;break;}
        }
        if(n.orchard_group<0)return;
    }
    int wood_carry=0;for(int i=0;i<16;i++)if(n.inv_count[i]>0&&(n.inv[i]>=2&&n.inv[i]<=4))wood_carry+=n.inv_count[i];
    if(wood_carry>=300&&!n.hauling)n.hauling=true;
    if(n.hauling){
        if(chest_deposit_surplus(n,chests_,dt,10,10))return;
        n.hauling=false;
        if(wood_carry>=1590)return;   // pack full and no chest room: wait
    }
    int cut_fi=-1,plant_fi=-1;
    for(size_t i=0;i<sm->fields.size();i++){
        auto&f=sm->fields[i];if(!f.active||f.type!=1||f.group!=n.orchard_group)continue;
        // Only the orchard-grid slot tiles carry a tree.
        if(f.span!=1)continue;
        if(f.kind>=1&&f.age>=180.0f&&cut_fi<0)cut_fi=(int)i;
        if(f.kind<0&&plant_fi<0)plant_fi=(int)i;
    }
    if(cut_fi>=0||plant_fi>=0){
        int fi=cut_fi>=0?cut_fi:plant_fi;auto&f=sm->fields[fi];
        float tx=f.tx*32.0f+16.0f,ty=f.ty*32.0f+16.0f;
        if(walk_to(n,tx,ty,20.0f,dt))return;
        if(cut_fi>=0){
            // produce_acc is our own action timer; work_timer is decremented by
            // the global update every frame, which used to make cutting never
            // complete.
            n.produce_acc+=dt;
            if(n.produce_acc<1.8f)return;
            n.produce_acc=0.0f;
            int amount=10+(int)(frand()*21.0f);
            int before=npc_item_count(n,ITEM_WOOD);
            add_npc_item(n,ITEM_WOOD,amount);
            int added=npc_item_count(n,ITEM_WOOD)-before;
            int lvl=(int)n.farming_skill;n.farming_skill=std::min(8.0f,n.farming_skill+(lvl<5?0.30f:0.01f));
            f.kind=-1;f.age=0.0f;f.chop_strikes=0;
            if(std::getenv("BP_TRACE"))fprintf(stderr,"LOGGER cut camp=%d tile=%d,%d wood=+%d carry=%d\n",n.food_si,f.tx,f.ty,added,before+added);
            return;
        } else {
            f.kind=0;f.age=0.0f;
            if(std::getenv("BP_TRACE"))fprintf(stderr,"LOGGER plant camp=%d tile=%d,%d\n",n.food_si,f.tx,f.ty);
            return;
        }
    }
    n.produce_acc=0.0f;
    // Nothing to cut/replant right now: patrol the orchard rows all work-day
    // (same schedule as the farmers) instead of wandering around.
    size_t cnt=sm->fields.size();
    for(size_t tries=0;tries<cnt;tries++){
        int fi=(n.next_field+(int)tries)%(int)cnt;
        auto&f=sm->fields[fi];
        if(!f.active||f.type!=1||f.group!=n.orchard_group||f.span!=1)continue;
        float tx=f.tx*32.0f+16.0f,ty=f.ty*32.0f+16.0f;
        float dx=tx-n.x,dy=ty-n.y,d=std::hypot(dx,dy);
        if(d>10.0f){
            npc_move_toward(n,tx,ty,8.0f,n.speed*0.5f,dt);
        } else if(n.work_timer<=0.0f){
            n.next_field=(fi+1)%(int)cnt;n.work_timer=0.35f;
        }
        break;
    }
}
// Camp courier: camp -> ship -> camp.  Carries manufactured products
// (artisan goods + brewed drinks) to the faction ship, picks up ammo and
// gold there and brings them back to the camp chests.
// The commander weighs a scout report: if (our warriors - enemy warriors -
// garrison of 2) beats 1.5x the enemy warriors, he sends ceil(1.5x enemy)
// warriors to take the place; killing all its warriors flips the settlement.
void NpcSystem::commander_decide(int si,const ScoutReport&rep){
    if(!settlements_)return;
    Settlement*home=settlements_->get_mut(si);if(!home)return;
    int ti=rep.settlement;Settlement*tgt=settlements_->get_mut(ti);if(!tgt)return;
    if(tgt->faction==home->faction)return;
    // Never attack a settlement of a power we are allied with.
    if(diplomacy_&&diplomacy_->allyBetween(home->faction,tgt->faction))return;
    const int myf0=home->faction;
    const int myf=home->faction;
    // Strength is counted over the WHOLE faction (all its camps), not just the
    // reporting camp: a 2-camp power has 20 warriors, not 10.
    auto free_warriors=[&](){int c=0;for(auto&q:list_){
        if(q.health<=0||q.role<=0||q.attack_target>=0)continue;
        const Settlement*qs=settlements_->get(q.home_settlement);
        if(qs&&qs->faction==myf)c++;
    }return c;};
    auto defenders_at=[&](int i){int e=0;for(auto&q:list_)
        if(q.health>0&&q.role>0&&q.home_settlement==i)e++;return e;};
    auto can_take=[&](int i){int e=defenders_at(i);if(e<=0)return free_warriors()>=1;
        int k=(int)std::ceil(1.5f*(float)e);if(k<1)k=1;
        return free_warriors()>=k+2;};
    // No undeclared wars: if the scout reported a European camp of a power we
    // are at peace with, look for the nearest native camp we can take instead
    // of doing nothing.
    if(tgt->faction>=1&&tgt->faction<=4&&!at_war(myf0,tgt->faction)){
        int alt=-1,ae=1<<30;float ad=1e30f;
        for(int i=0;i<settlements_->count();i++){
            const Settlement*s=settlements_->get(i);if(!s||s->faction!=0)continue;
            if(!can_take(i))continue;
            float d=std::hypot(s->x-home->x,s->y-home->y);
            if(d>520000.0f/BP_WORLD_SCALE)continue;
            int e=defenders_at(i);
            if(e<ae||(e==ae&&d<ad)){ae=e;ad=d;alt=i;}
        }
        if(alt<0)return;
        ti=alt;tgt=settlements_->get_mut(ti);if(!tgt)return;
    }
    // War before natives: when we are at war with a European power, prefer the
    // WEAKEST of its settlements we can actually take (not the nearest 10-man
    // capital we would just sit in front of forever).  If none is takeable,
    // fall back to the reported target (e.g. a native camp).
    if(!at_war(myf,tgt->faction)){
        int alt=-1,ae=1<<30;float ad=1e30f;
        for(int i=0;i<settlements_->count();i++){
            const Settlement*s=settlements_->get(i);if(!s)continue;
            if(s->faction<=0||s->faction==myf)continue;
            if(!at_war(myf,s->faction))continue;
            float d=std::hypot(s->x-home->x,s->y-home->y);
            if(d>520000.0f/BP_WORLD_SCALE)continue;
            if(!can_take(i))continue;
            int e=defenders_at(i);
            if(e<ae||(e==ae&&d<ad)){ae=e;ad=d;alt=i;}
        }
        if(alt>=0){ti=alt;tgt=settlements_->get_mut(ti);if(!tgt)return;}
    }
    int ours=free_warriors(),enemies=defenders_at(ti);
    float lhs=(float)ours-(float)enemies-2.0f;
    float need=1.5f*(float)enemies;
    int k=(int)std::ceil(need);if(k<1)k=1;
    // An undefended camp needs just one man to walk in and take it.
    bool attack=(enemies<=0)?(ours>=1):(ours>=k+2);
    if(std::getenv("BP_TRACE"))fprintf(stderr,"COMMANDER camp=%d (%s): report %s target %s(%s) enemies=%d ours=%d lhs=%.1f need=%.1f -> %s (send %d)\n",
        si,faction_name(home->faction),rep.city.c_str(),tgt->name.c_str(),at_war(home->faction,tgt->faction)?"AT WAR":"peace",enemies,ours,lhs,need,attack?"ATTACK":"HOLD",k);
    if(!attack)return;
    int sent=0;
    for(int pass=0;pass<2&&sent<k;pass++)
        for(auto &q:list_){
            if(sent>=k)break;
            if(q.health<=0||q.role<=0||q.attack_target>=0)continue;
            const Settlement*qs=settlements_->get(q.home_settlement);
            if(!qs||qs->faction!=myf)continue;
            if(pass==0&&q.home_settlement!=si)continue;
            if(pass==1&&q.home_settlement==si)continue;
            q.attack_target=ti;q.ammo=100;sent++;
        }
    if(sent>0&&std::getenv("BP_TRACE"))fprintf(stderr,"ATTACK %s sends %d warriors to %s (%d)\n",faction_name(home->faction),sent,tgt->name.c_str(),ti);
}
// Turn a freshly conquered camp into a European-style colony: same chest set
// (ammo + leaves/food/seeds/goods/gold), the artisan and brewer tables, and
// the full job roster (artisan, brewer, courier, commander, scout) with the
// freed fields handed to the remaining farmers.
bool NpcSystem::europeanize_camp(int ti){
    if(!settlements_)return false;
    Settlement*sm=settlements_->get_mut(ti);if(!sm)return false;
    int newf=sm->faction;if(newf<1||newf>4)return false;
    int bx0=(int)std::floor(sm->x/32.0f),by0=(int)std::floor(sm->y/32.0f);
    float ring_tiles=(sm->ring+2.0f)*32.0f;
    auto tile_free=[&](int tx,int ty,float min_r)->bool{
        for(auto&f:sm->fields)if(std::abs(f.tx-tx)<=1&&std::abs(f.ty-ty)<=1)return false;
        float wx=(tx+.5f)*32.0f,wy=(ty+.5f)*32.0f;
        if(std::hypot(wx-sm->x,wy-sm->y)<min_r)return false;
        for(auto&b:sm->beds)if(std::hypot(wx-b.x,wy-b.y)<80.0f)return false;
        for(int ox=-1;ox<=1;ox++)for(int oy=-1;oy<=1;oy++){
            if(chests_&&chests_->occupied(tx+ox,ty+oy))return false;
            if(workbenches_&&workbenches_->occupied(tx+ox,ty+oy,0))return false;
        }
        return true;
    };
    auto find_tile=[&](float r0,float r1,float minr,int&ox,int&oy,bool two_cell)->bool{
        for(float r=r0;r<=r1;r+=0.5f)for(int a=0;a<24;a++){
            float ang=a*6.2831853f/24.0f;
            int tx=bx0+(int)std::lround(std::cos(ang)*r),ty=by0+(int)std::lround(std::sin(ang)*r);
            if(!tile_free(tx,ty,minr))continue;
            if(two_cell&&!tile_free(tx+1,ty,minr))continue;
            ox=tx;oy=ty;return true;
        }
        return false;
    };
    auto cropFood=[](int k)->int{switch(k){case 0:return 8;case 2:return 29;case 4:return 30;case 8:return 18;case 10:return 5;case 7:return 16;case 17:return 28;case 18:return 84;case 20:return 89;default:return 0;}};
    auto cropLeaf=[](int k)->int{switch(k){case 1:return 7;case 3:return 31;case 5:return 32;case 7:return 16;case 9:return 20;case 11:return 6;case 16:return 25;case 19:return 85;case 21:return 90;default:return 0;}};
    auto cropSeed=[](int k)->int{switch(k){case 0:return 33;case 1:return 9;case 2:return 10;case 3:return 11;case 4:return 12;case 5:return 13;case 6:return 15;case 7:return 17;case 8:return 19;case 9:return 21;case 10:return 22;case 11:return 23;case 17:return 24;case 16:return 26;case 18:return 87;case 19:return 88;case 20:return 92;case 21:return 93;default:return 0;}};
    auto artisanOut=[](int leaf)->int{switch(leaf){case 7:return 54;case 31:return 55;case 20:return 56;case 6:return 57;case 25:return 58;case 85:return 94;case 89:return 95;default:return 54;}};
    // 1. artisan + brewer tables, exactly like the original European camps
    if(workbenches_){
        if(!workbenches_->has_kind_near(sm->x,sm->y,1,2500.0f)){
            int tx,ty;
            if(find_tile(sm->ring+3.0f,sm->ring+20.0f,ring_tiles+40.0f,tx,ty,true))workbenches_->place(tx,ty,0,0,1);
        }
        if(!workbenches_->has_kind_near(sm->x,sm->y,2,2500.0f)){
            int tx,ty;
            if(find_tile(sm->ring+3.0f,sm->ring+20.0f,ring_tiles+40.0f,tx,ty,true))workbenches_->place(tx,ty,0,0,2);
        }
    }
    // 2. the chest bank: ammo chest + one storage chest per category, seeded
    // from the faction's own treasury (up to 100 coins for the new coin chest)
    if(chests_){
        int near_chests=0;bool ammo_chest=false;
        for(int k=0;k<chests_->count();k++){
            const ChestEntity*c=chests_->get(k);if(!c)continue;
            float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;
            if(std::hypot(cx-sm->x,cy-sm->y)>2500.0f)continue;
            near_chests++;
            if(c->filter==ITEM_AMMO)ammo_chest=true;
        }
        if(!ammo_chest){
            int tx,ty;
            if(find_tile(2.0f,3.5f,70.0f,tx,ty,false)&&chests_->place(tx,ty)){
                if(ChestEntity*ce=chests_->get(chests_->count()-1))ce->filter=ITEM_AMMO;
            }
        }
        if(near_chests<4){
            int leafId=cropLeaf(sm->leaf_kind),foodId=cropFood(sm->food_kind),seedId=cropSeed(sm->food_kind);
            int primer[6]={leafId,foodId,seedId,artisanOut(leafId),ITEM_WOOD,ITEM_COIN};
            int seed_coin=0;
            for(int k=0;k<chests_->count()&&seed_coin<100;k++){
                const ChestEntity*c=chests_->get(k);if(!c)continue;
                float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;
                bool ours=false;
                for(int m=0;m<settlements_->count()&&!ours;m++){
                    const Settlement*ks=settlements_->get(m);if(!ks||ks->faction!=newf)continue;
                    if(std::hypot(cx-ks->x,cy-ks->y)<=2500.0f)ours=true;
                }
                if(!ours)continue;
                int have=chests_->count_of(k,ITEM_COIN);if(have<=0)continue;
                int g=3;int got=chests_->take(k,ITEM_COIN,std::min(100-seed_coin,have),g);
                seed_coin+=got;
            }
            for(int pi=0;pi<6;pi++){
                int tx,ty;
                if(!find_tile(sm->ring+2.0f,sm->ring+28.0f,ring_tiles+30.0f,tx,ty,false))continue;
                if(!chests_->place(tx,ty))continue;
                int ci=chests_->count()-1;
                int pcnt=(pi==1?60:1);
                if(primer[pi]>0&&chests_->get(ci))chests_->add(ci,primer[pi],pcnt,-1);
                if(pi==5&&seed_coin>0&&chests_->get(ci))chests_->add(ci,ITEM_COIN,seed_coin,-1);
            }
        }
    }
    // 3. the job roster: artisan, brewer, courier, commander, scout, logger (one each)
    const int want[6]={2,6,7,8,9,1};
    for(int wi=0;wi<6;wi++){
        int job=want[wi];bool has=false;
        for(auto&q:list_)if(q.health>0&&q.home_settlement==ti&&q.role==0&&q.job==job){has=true;break;}
        if(has)continue;
        Npc*pick=nullptr;Npc*heir=nullptr;size_t heir_n=(size_t)-1;
        for(auto&q:list_){
            if(q.health<=0||q.home_settlement!=ti||q.role>0||q.job!=0)continue;
            if(!pick){pick=&q;continue;}
            if(q.fields.size()<heir_n){heir_n=q.fields.size();heir=&q;}
        }
        if(!pick)continue;
        if(!heir){
            for(auto&q:list_){
                if(&q==pick)continue;
                if(q.health<=0||q.home_settlement!=ti||q.role>0||q.job!=0)continue;
                if(q.fields.size()<heir_n){heir_n=q.fields.size();heir=&q;}
            }
        }
        if(heir){
            int heir_idx=(int)(heir-list_.data());
            for(int fi:pick->fields){
                heir->fields.push_back(fi);
                if(Settlement*ms=settlements_->get_mut(ti))if(fi>=0&&fi<(int)ms->field_owner.size())ms->field_owner[fi]=heir_idx;
            }
        }
        pick->fields.clear();pick->task_fi=-1;pick->task_action=0;
        if(workbenches_)workbenches_->release_owner((int)(pick-list_.data()));
        pick->bench_idx=-1;pick->produce_acc=0.0f;
        pick->job=job;
    }
    if(std::getenv("BP_TRACE")){
        int near_chests=0,keyjobs=0;bool t1=false,t2=false;
        if(chests_)for(int k=0;k<chests_->count();k++){
            const ChestEntity*c=chests_->get(k);if(!c)continue;
            float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;
            if(std::hypot(cx-sm->x,cy-sm->y)<=2500.0f)near_chests++;
        }
        if(workbenches_){t1=workbenches_->has_kind_near(sm->x,sm->y,1,2500.0f);t2=workbenches_->has_kind_near(sm->x,sm->y,2,2500.0f);}
        for(auto&q:list_)if(q.health>0&&q.home_settlement==ti&&q.role==0){
            if(q.job==2||q.job==6||q.job==7||q.job==8||q.job==9)keyjobs++;
        }
        fprintf(stderr,"EURO camp=%d (%s) chests=%d tables=%d/%d keyjobs=%d\n",ti,faction_name(newf),near_chests,(int)t1,(int)t2,keyjobs);
    }
    return true;
}
void NpcSystem::field_battles(float dt){
    if(!settlements_)return;
    if(std::getenv("BP_TRACE")){
        static float acc=0.0f;acc+=dt;
        if(acc>=600.0f){acc=0.0f;int busy=0,shown=0;
            for(auto&q:list_){
                if(q.health<=0||q.attack_target<0)continue;
                busy++;
                if(shown<6){shown++;
                    const Settlement*t=settlements_->get(q.attack_target);
                    float d=t?std::hypot(t->x-q.x,t->y-q.y):-1.0f;
                    fprintf(stderr,"ATTACKER camp=%d fac=%d name=%s tgt=%d dist=%.0f cd=%.1f ammo=%d hp=%.0f role=%d speed=%.0f dt=%.2f clock=%.0f tfac=%d\n",q.home_settlement,0,q.name.c_str(),q.attack_target,d,q.attack_cd,q.ammo,q.health,q.role,q.speed,dt,clock_,t?t->faction:-9);
                }
            }
            if(busy)fprintf(stderr,"ATTACKERS busy=%d\n",busy);
        }
    }
    int nsc=settlements_->count();if(nsc<=0)return;
    static std::vector<std::vector<int>> home_idx,atk_idx;
    home_idx.resize(nsc);atk_idx.resize(nsc);
    for(int k=0;k<nsc;k++){home_idx[k].clear();atk_idx[k].clear();}
    int nattackers=0;
    for(size_t i=0;i<list_.size();i++){
        auto&q=list_[i];if(q.health<=0||q.role<=0)continue;
        if(q.home_settlement>=0&&q.home_settlement<nsc)home_idx[q.home_settlement].push_back((int)i);
        if(q.attack_target>=0&&q.attack_target<nsc){atk_idx[q.attack_target].push_back((int)i);nattackers++;}
    }
    if(nattackers==0)return;
    for(size_t i=0;i<list_.size();i++){
        auto &a=list_[i];if(a.health<=0||a.role<=0)continue;
        if(a.attack_target>=0){
            const Settlement*t=settlements_->get(a.attack_target);if(!t){a.attack_target=-1;continue;}
            const Settlement*h=settlements_->get(a.home_settlement);
            int hf=h?h->faction:0,tf=t->faction;
            if(hf==tf){a.attack_target=-1;continue;}
            // Peace (or an alliance) cancels an attack in flight.
            if(tf>=1&&tf<=4&&!at_war(hf,tf)){a.attack_target=-1;continue;}
            if(h&&diplomacy_&&diplomacy_->allyBetween(hf,tf)){a.attack_target=-1;continue;}
            float dx=t->x-a.x,dy=t->y-a.y,d=std::sqrt(dx*dx+dy*dy);
            float stopAt=a.sniper?2400.0f:560.0f;
            if(d>stopAt+60.0f){
                npc_move_toward(a,t->x,t->y,stopAt,a.speed*(a.sniper?6.0f:12.0f),dt);
                continue;
            }
            if(a.attack_cd>0.0f)continue;
            Npc*best=nullptr;float bd=1e30f;
            int ti=a.attack_target;if(ti>=0&&ti<nsc){
                for(int qi:home_idx[ti]){
                    auto&q=list_[qi];
                    if(q.health<=0||q.home_settlement!=ti||q.role<=0)continue;
                    float dd=std::hypot(q.x-a.x,q.y-a.y);if(dd<bd){bd=dd;best=&q;}
                }
            }
            if(!best)continue;
            if(a.sniper&&bd>3800.0f)continue;
            a.attack_cd=a.sniper?3.6f:2.4f;
            int dmg=a.musket?(a.sniper?120:26):12;
            if(a.musket){if(a.ammo>0)a.ammo--;else dmg=a.sniper?20:8;}
            best->health-=dmg;best->hurt=0.3f;
        } else {
            const Settlement*h=settlements_->get(a.home_settlement);if(!h)continue;
            if(a.attack_cd>0.0f)continue;
            Npc*best=nullptr;float bd=1e30f;
            int hi=a.home_settlement;
            if(hi>=0&&hi<nsc){
                for(int qi:atk_idx[hi]){
                    auto&q=list_[qi];
                    if(q.health<=0||q.attack_target!=hi||q.role<=0)continue;
                    float dd=std::hypot(q.x-a.x,q.y-a.y);if(dd<bd){bd=dd;best=&q;}
                }
            }
            // A sniper kills from very far away: 3800 units vs 900 for a
            // regular musket defender (4x+ the range).
            float range=a.sniper?3800.0f:900.0f;
            if(!best||bd>range)continue;
            a.attack_cd=a.sniper?3.6f:2.4f;
            int dmg=a.musket?(a.sniper?120:26):12;
            if(a.musket){if(a.ammo>0)a.ammo--;else dmg=a.sniper?20:8;}
            best->health-=dmg;best->hurt=0.3f;
        }
    }
    // Conquest: an attacked settlement whose defenders are all dead changes
    // hands; the attackers become its garrison.
    for(size_t i=0;i<list_.size();i++){
        auto &a=list_[i];if(a.attack_target<0||a.health<=0)continue;
        int ti=a.attack_target;
        const Settlement*t=settlements_->get(ti);if(!t)continue;
        bool defenders=false;
        if(ti>=0&&ti<nsc){
            for(int qi:home_idx[ti]){auto&q=list_[qi];if(q.health>0&&q.home_settlement==ti&&q.role>0){defenders=true;break;}}
        }
        if(defenders)continue;
        Settlement*sm=settlements_->get_mut(ti);
        const Settlement*h=settlements_->get(a.home_settlement);
        int newf=h?h->faction:0;
        if(sm){sm->faction=newf;sm->conquered=false;if(sm->scouted_by==0)sm->scouted_by=newf;}
        invalidate_chest_owner();
        // The new owners build the camp up like one of their own colonies:
        // tables, full chest bank and the whole job roster.
        europeanize_camp(ti);
        if(ti>=0&&ti<nsc){
            for(int qi:atk_idx[ti]){
                auto&q=list_[qi];if(q.attack_target==ti&&q.health>0){
                    q.home_settlement=ti;q.home_x=t->x;q.home_y=t->y;q.home_r=std::max(100.0f,t->ring*32.0f*1.15f);
                    q.attack_target=-1;q.ammo=100;
                }
            }
        }else{
            for(auto &q:list_)if(q.attack_target==ti&&q.health>0){
                q.home_settlement=ti;q.home_x=t->x;q.home_y=t->y;q.home_r=std::max(100.0f,t->ring*32.0f*1.15f);
                q.attack_target=-1;q.ammo=100;
            }
        }
        if(std::getenv("BP_TRACE"))fprintf(stderr,"CONQUEST camp=%d now belongs to %s (was %s)\n",ti,faction_name(newf),sm?sm->name.c_str():"?");
    }
}
// Scout: walks up to a nearby foreign settlement, stops a few hundred blocks
// out, observes it for a few seconds and files a Report.  The first European
// nation to scout a settlement names it.
void NpcSystem::work_scout(Npc&n,int idx,float dt){
    if(!settlements_)return;
    const Settlement*home=settlements_->get(n.home_settlement);
    int myf=home?home->faction:0;
    if(myf<=0)return;
    // Scouts ride a horse from their settlement's pool: very fast (a day is
    // 900 s); without a horse they are much slower on foot.
    bool mounted=false;
    if(horses_&&myf>=1&&myf<=4&&home){
        if(n.ride_horse>=0){
            horses_->move_reserved_horse(n.ride_horse,n.x,n.y,std::atan2(n.fy,n.fx));
            mounted=true;
        }else{
            float camp_r=std::max(100.0f,home->ring*32.0f*1.15f);
            // keep at least two free horses at home for breeding
            if(horses_->count_free_horses_near(home->x,home->y,camp_r+900.0f)>=3){
                int h=horses_->reserve_free_horse(home->x,home->y,camp_r+900.0f,idx);
                if(h>=0){n.ride_horse=h;mounted=true;horses_->move_reserved_horse(h,n.x,n.y,std::atan2(n.fy,n.fx));}
            }
        }
    }
    n.speed*=(mounted?45.0f:12.0f);
    if(n.wait>0.0f){n.wait-=dt;return;}   // rest between reports
    if(n.scout_phase==2){
        // returning with the report: bring it to the commander
        float tx=n.home_x,ty=n.home_y;
        for(auto &q:list_)if(q.health>0&&q.home_settlement==n.home_settlement&&q.role==0&&q.job==8){tx=q.x;ty=q.y;break;}
        float dx=tx-n.x,dy=ty-n.y,d=std::sqrt(dx*dx+dy*dy);
        if(d>90.0f){
            npc_move_toward(n,tx,ty,70.0f,n.speed*0.52f,dt);
            return;
        }
        if(!n.reports.empty()){
            ScoutReport&rep=n.reports.back();
            if(!rep.delivered){
                rep.delivered=true;
                commander_decide(n.home_settlement,rep);
            }
        }
        n.scout_phase=0;n.scout_target=-1;n.scout_timer=0;
        n.wait=120.0f;   // re-check the front again later
        return;
    }
    int tgt=n.scout_target;bool valid=false;
    if(tgt>=0&&tgt<settlements_->count()){
        const Settlement*s=settlements_->get(tgt);
        valid=s&&s->faction!=myf;
    }
    if(!valid){
        // Which settlement to go and look at next: a nation we are at war
        // with is chosen before native camps (all else equal), and camps we
        // have never scouted come before ones already scouted by us.
        float best=1e30f;int bi=-1;
        for(int i=0;i<settlements_->count();i++){
            const Settlement*s=settlements_->get(i);if(!s)continue;
            if(s->faction==myf)continue;
            float d=std::hypot(s->x-n.x,s->y-n.y);
            if(d>520000.0f/BP_WORLD_SCALE)continue;
            float score=d-(at_war(myf,s->faction)?260000.0f/BP_WORLD_SCALE:0.0f)-(s->scouted_by!=myf?80000.0f/BP_WORLD_SCALE:0.0f);
            if(score<best){best=score;bi=i;}
        }
        n.scout_target=bi;n.scout_phase=0;n.scout_timer=0;
        if(bi<0)return;
        tgt=bi;
    }
    const Settlement*s=settlements_->get(tgt);if(!s)return;
    float dx=s->x-n.x,dy=s->y-n.y,d=std::sqrt(dx*dx+dy*dy);
    const float STANDOFF=18000.0f/BP_WORLD_SCALE;
    if(n.scout_phase==0){
        if(d>STANDOFF+400.0f){
            npc_move_toward(n,s->x,s->y,STANDOFF,n.speed*0.52f,dt);
            return;
        }
        n.scout_phase=1;n.scout_timer=0;return;
    }
    if(d<STANDOFF*0.45f||d>STANDOFF*1.7f){n.scout_phase=0;return;}
    n.scout_timer+=dt;
    if(n.scout_timer<6.0f)return;
    bool named=settlements_->name_settlement(tgt,myf);
    const Settlement*ts=settlements_->get(tgt);
    int warriors=0,villagers=0;
    for(auto &q:list_)if(q.home_settlement==tgt){if(q.role>0)warriors++;else villagers++;}
    ScoutReport rep;rep.clock=clock_;rep.settlement=tgt;rep.city=ts?ts->name:"";rep.people=villagers;rep.warriors=warriors;
    n.reports.push_back(rep);
    add_npc_item(n,ITEM_SCOUT_REPORT,1);
    if(std::getenv("BP_TRACE"))fprintf(stderr,"SCOUT %s -> %s (%d) people=%d warriors=%d t=%.0f%s\n",
        n.name.c_str(),rep.city.c_str(),tgt,villagers,warriors,clock_,named?" [NAMED]":"");
    n.scout_phase=2;   // carry the report home to the commander
    n.scout_timer=0;
}
// Every 5 coins the faction owns buys one more settler soldier (musket +
// 100 rounds), up to 10 soldiers per settlement.
void NpcSystem::ensure_chest_cache() const{
    if(!chests_||!settlements_)return;
    int n=chests_->count();
    if(!chest_owner_dirty_&&(int)chest_owner_cache_.size()==n)return;
    chest_owner_cache_.assign(n,0);
    for(int ci=0;ci<n;ci++){
        const ChestEntity*c=chests_->get(ci);if(!c)continue;
        float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;
        for(int k=0;k<settlements_->count();k++){
            const Settlement*ks=settlements_->get(k);if(!ks||ks->faction<1||ks->faction>4)continue;
            float dx=cx-ks->x,dy=cy-ks->y;
            if(dx*dx+dy*dy<=2500.0f*2500.0f){chest_owner_cache_[ci]=ks->faction;break;}
        }
    }
    chest_owner_dirty_=false;
}
int NpcSystem::chest_owner_fac(int k) const{
    ensure_chest_cache();
    return (k>=0&&k<(int)chest_owner_cache_.size())?chest_owner_cache_[k]:0;
}
void NpcSystem::faction_recruit(){
    if(!settlements_||!chests_)return;
    ensure_chest_cache();
    int facCoins[5]={0,0,0,0,0};
    bool facCoinsDone[5]={false,false,false,false,false};
    for(int si=0;si<settlements_->count();si++){
        const Settlement*s=settlements_->get(si);if(!s||s->faction<=0||s->conquered)continue;
        if(s->faction>4)continue;
        if(!facCoinsDone[s->faction]){
            facCoinsDone[s->faction]=true;
            int total=0;
            for(int ci=0;ci<chests_->count();ci++){
                if(chest_owner_fac(ci)!=s->faction)continue;
                total+=chests_->count_of(ci,ITEM_COIN);
            }
            facCoins[s->faction]=total;
        }
        int warriors=0;for(auto &n:list_)if(n.home_settlement==si&&n.role>0)warriors++;
        if(warriors>=10)continue;
        // The pool is the FACTION's total gold: every coin chest of every
        // settlement this empire owns counts.
        int&coins=facCoins[s->faction];
        int made=0;
        int reserve=ai_reserve_[s->faction];
        // A soldier costs 100 coins (same price the player pays at the ship).
        // Gold the empire is saving up for research (bench/hire/card) is left
        // alone so research is funded "whenever possible".
        while(warriors+made<10&&coins>=100+reserve){
            int ci=-1;float bd=1e30f;
            for(int k=0;k<chests_->count();k++){
                if(chest_owner_fac(k)!=s->faction)continue;
                if(chests_->count_of(k,ITEM_COIN)<100)continue;
                const ChestEntity*c=chests_->get(k);if(!c)continue;
                float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;
                float d=std::hypot(cx-s->x,cy-s->y);
                if(d>=bd)continue;
                bd=d;ci=k;
            }
            if(ci<0)break;
            int g=3;int got=chests_->take(ci,ITEM_COIN,100,g);
            if(got<100)break;
            coins-=100;
            Npc n;n.home_settlement=si;n.home_x=s->x;n.home_y=s->y;
            n.home_r=std::max(100.0f,s->ring*32.0f*1.15f);
            for(int q=0;q<16;q++)n.inv_grade[q]=-1;
            n.role=1;n.warrior_idx=2+made;n.food_si=si;
            n.musket=true;n.ammo=100;
            n.bed_x=s->x;n.bed_y=s->y;n.axe_skill=0.5f;n.health=147.5f;n.shooting_skill=0.5f;n.movement_skill=0.0f;
            n.name=faction_person_name(s->faction,200+si*11+made+warriors);
            n.speed=65.0f;n.phase=frand()*6.2831853f;n.dfx=1.0f;n.dfy=0.0f;
            float a=frand()*6.2831853f,r=100.0f+frand()*120.0f;
            n.x=s->x+std::cos(a)*r;n.y=s->y+std::sin(a)*r;n.tx=n.x;n.ty=n.y;
            list_.push_back(n);
            made++;
        }
    }
}
int NpcSystem::spawn_player_unit(float x,float y,int home_si,int faction,int kind,const std::string&name){
    const Settlement*ss=settlements_?settlements_->get(home_si):nullptr;
    bool commander=(kind==1),sniper=(kind==2),medic=(kind==3),grenadier=(kind==4);
    Npc n;n.home_settlement=home_si;
    n.home_x=ss?ss->x:x;n.home_y=ss?ss->y:y;
    n.home_r=std::max(100.0f,ss?ss->ring*32.0f*1.15f:400.0f);
    for(int q=0;q<16;q++)n.inv_grade[q]=-1;
    n.role=1;n.warrior_idx=commander?3:(sniper?4:(medic?5:(grenadier?6:2)));n.food_si=home_si;
    n.musket=!(medic||grenadier);n.ammo=medic?30:(grenadier?10:(sniper?50:100));
    n.sniper=sniper;n.medic=medic;n.grenadier=grenadier;
    n.health=commander?220.0f:(sniper?110.0f:((medic||grenadier)?130.0f:147.5f));
    n.bed_x=ss?ss->x:x;n.bed_y=ss?ss->y:y;
    n.axe_skill=0.5f;n.shooting_skill=commander?0.8f:(sniper?0.95f:0.5f);n.movement_skill=commander?0.15f:0.0f;
    n.name=name.empty()?(std::string(commander?"TEAM COMMANDER":(sniper?"SNIPER":(medic?"MEDIC":(grenadier?"GRENADIER":"INFANTRYMAN"))))+" "+faction_person_name(faction,(int)(frand()*20.0f))):name;
    n.speed=65.0f;n.phase=frand()*6.2831853f;n.dfx=1.0f;n.dfy=0.0f;
    n.x=x;n.y=y;n.tx=x;n.ty=y;
    n.variant=(int)(frand()*NPC_VARIANTS)&(NPC_VARIANTS-1);
    n.moustache=commander;
    list_.push_back(n);
    return (int)list_.size()-1;
}
int NpcSystem::spawn_test_musician(float x,float y,float look_x,float look_y,int home_si){
    const Settlement*ss=settlements_?settlements_->get(home_si):nullptr;
    Npc n;n.musician=true;n.no_armor=true;n.passive_static=false;n.hostile_test=false;
    n.name="TEST MUSICIAN";n.home_settlement=home_si;
    n.home_x=ss?ss->x:x;n.home_y=ss?ss->y:y;
    n.home_r=std::max(100.0f,ss?ss->ring*32.0f*1.15f:400.0f);
    for(int q=0;q<16;q++)n.inv_grade[q]=-1;
    n.role=0;n.job=-1;n.conquered=true;n.health=200.0f;n.speed=0.0f;n.phase=0.0f;
    n.x=x;n.y=y;n.z=0.0f;n.tx=x;n.ty=y;n.bed_x=x;n.bed_y=y;
    float fx=look_x-x,fy=look_y-y,fl=std::hypot(fx,fy);
    if(fl<1e-4f){fx=1.0f;fy=0.0f;}else{fx/=fl;fy/=fl;}
    n.fx=n.dfx=fx;n.fy=n.dfy=fy;
    n.variant=0;
    list_.push_back(n);
    if(std::getenv("BP_TRACE"))fprintf(stderr,"TEST MUSICIAN spawned at %.0f,%.0f home_camp=%d\n",x,y,home_si);
    return (int)list_.size()-1;
}
bool NpcSystem::has_musician() const{
    for(auto&n:list_)if(n.musician&&n.health>0.0f)return true;
    return false;
}
int NpcSystem::spawn_test_dancer(float x,float y,float look_x,float look_y,int home_si,int style){
    const Settlement*ss=settlements_?settlements_->get(home_si):nullptr;
    Npc n;n.dancer=true;n.dancer_style=style;n.no_armor=true;n.passive_static=false;n.hostile_test=false;
    n.name=std::string("DECK DANCER ")+std::to_string(style+1);
    n.home_settlement=home_si;n.home_x=ss?ss->x:x;n.home_y=ss?ss->y:y;
    n.home_r=std::max(100.0f,ss?ss->ring*32.0f*1.15f:400.0f);
    for(int q=0;q<16;q++)n.inv_grade[q]=-1;
    n.role=0;n.job=-1;n.conquered=true;n.health=200.0f;n.speed=0.0f;n.phase=0.0f;
    n.party_time=1.3f*(float)style;n.party_throw_t=0.45f+0.55f*(float)style;
    n.x=x;n.y=y;n.z=0.0f;n.tx=x;n.ty=y;n.bed_x=x;n.bed_y=y;
    float fx=look_x-x,fy=look_y-y,fl=std::hypot(fx,fy);
    if(fl<1e-4f){fx=1.0f;fy=0.0f;}else{fx/=fl;fy/=fl;}
    n.fx=n.dfx=fx;n.fy=n.dfy=fy;
    n.variant=style&3;
    list_.push_back(n);
    return (int)list_.size()-1;
}
void NpcSystem::set_deck_position(int idx,float lx,float ly,float local_yaw){
    if(idx<0||idx>=(int)list_.size())return;
    Npc&n=list_[idx];n.on_deck=true;n.deck_lx=lx;n.deck_ly=ly;n.deck_yaw=local_yaw;
    n.tx=n.x;n.ty=n.y;n.sleeping=false;n.walking=false;
}
void NpcSystem::update_intro_party(float dt,float ship_x,float ship_y,float ship_angle){
    party_ship_x_=ship_x;party_ship_y_=ship_y;party_ship_angle_=ship_angle;
    float ca=std::cos(ship_angle),sa=std::sin(ship_angle);
    bool deck_party=false;
    for(auto&n:list_){
        if(!n.on_deck)continue;
        deck_party=true;
        float wy=n.deck_yaw+ship_angle;
        n.x=ship_x+n.deck_lx*ca-n.deck_ly*sa;
        n.y=ship_y+n.deck_lx*sa+n.deck_ly*ca;
        n.z=SHIP_DECK_Z;
        n.dfx=n.fx=std::cos(wy);n.dfy=n.fy=std::sin(wy);
        n.tx=n.x;n.ty=n.y;n.walking=false;n.sleeping=false;n.hurt=0.0f;
        if(n.musician){
            n.music_playing=true;
            n.guitar_anim=std::min(1.0f,n.guitar_anim+dt/1.15f);
            n.music_time+=dt;
        }
        if(n.dancer){
            n.party_time+=dt;
            n.party_throw_t-=dt;
            if(n.party_throw_t<=0.0f&&party_bottles_.size()<5){
                n.party_throw_t=1.35f+0.55f*(float)n.dancer_style;
                PartyBottle b;
                float dirn=(n.dancer_style==0)?1.0f:-1.0f;
                b.x=n.deck_lx+dirn*7.0f;
                b.y=n.deck_ly+dirn*5.0f;
                b.z=SHIP_DECK_Z+47.0f;
                float tx=n.deck_lx+dirn*18.0f;
                float ty=-n.deck_ly*0.85f;
                float flight=0.55f;
                b.vx=(tx-b.x)/flight;
                b.vy=(ty-b.y)/flight;
                b.vz=(SHIP_DECK_Z+50.0f-b.z+0.5f*520.0f*flight*flight)/flight;
                b.rotx=0.35f;b.roty=0.2f;b.rotz=dirn*0.4f;
                b.spinx=dirn*(4.8f+1.3f*(float)n.dancer_style);
                b.spiny=dirn*2.9f;b.spinz=dirn*3.7f;
                party_bottles_.push_back(b);
            }
        }
    }
    if(deck_party){
        for(size_t i=0;i<party_bottles_.size();){
            PartyBottle&b=party_bottles_[i];
            b.age+=dt;
            b.vz-=520.0f*dt;
            b.x+=b.vx*dt;b.y+=b.vy*dt;b.z+=b.vz*dt;
            b.rotx+=b.spinx*dt;b.roty+=b.spiny*dt;b.rotz+=b.spinz*dt;
            if(b.z<SHIP_DECK_Z+7.0f&&b.vz<0.0f){
                b.z=SHIP_DECK_Z+7.0f;
                b.vz=-b.vz*0.38f;
                b.vx*=0.58f;b.vy*=0.58f;
                b.spinx*=0.72f;b.spiny*=0.72f;b.spinz*=0.72f;
                if(std::fabs(b.vz)<36.0f){b.vz=0.0f;b.vx*=0.82f;b.vy*=0.82f;}
            }
            if(b.age>11.0f||b.x<SHIP_WALK_X0-30.0f||b.x>SHIP_WALK_X1+30.0f||b.y<SHIP_WALK_Y0-30.0f||b.y>SHIP_WALK_Y1+30.0f)
                party_bottles_.erase(party_bottles_.begin()+(long)i);
            else i++;
        }
    }
}
void NpcSystem::land_intro_party(float x,float y,float fx,float fy){
    party_bottles_.clear();
    float fl=std::hypot(fx,fy);
    if(fl<1e-4f){fx=1.0f;fy=0.0f;}else{fx/=fl;fy/=fl;}
    float rx=-fy,ry=fx;
    for(auto&n:list_){
        if(!n.on_deck)continue;
        n.on_deck=false;
        float fw=110.0f,side=0.0f;
        if(n.musician){fw=130.0f;side=55.0f;}
        else if(n.dancer){fw=(n.dancer_style==0?100.0f:122.0f);side=(n.dancer_style==0?-52.0f:-48.0f);}
        float nx=x+fx*fw+rx*side,ny=y+fy*fw+ry*side;
        bp_clamp_inland(nx,ny,(int)seed_,80.0f);
        n.x=nx;n.y=ny;n.z=0.0f;n.tx=nx;n.ty=ny;
        float dx=(x-nx),dy=(y-ny),dl=std::hypot(dx,dy);
        if(dl<1e-4f){dx=-fx;dy=-fy;dl=1.0f;}
        n.dfx=n.fx=dx/dl;n.dfy=n.fy=dy/dl;
        n.walking=false;n.sleeping=false;n.role=0;n.job=-1;n.no_armor=true;n.passive_static=false;
        n.prev_x=n.x;n.prev_y=n.y;n.prev_ok=true;
        if(n.dancer){n.party_time=0.0f;n.party_throw_t=0.0f;}
    }
}
void NpcSystem::set_musician_playing(bool playing,int song){
    for(auto&n:list_)if(n.musician){n.music_playing=playing;if(song>=0)n.music_song=song;}
}
void NpcSystem::set_musician_song(int song){
    for(auto&n:list_)if(n.musician)n.music_song=song;
}
float NpcSystem::musician_guitar_out() const{
    float out=0.0f;for(auto&n:list_)if(n.musician&&n.health>0.0f)out=std::max(out,n.guitar_anim);
    return out;
}
void NpcSystem::apply_team_template(int home_si,const int off[15],const int def[10],const int off_armor[15],const int off_weapon[15],const int def_armor[10],const int def_weapon[10]){
    if(!settlements_)return;
    const Settlement*ss=settlements_->get(home_si);if(!ss)return;
    for(size_t i=0;i<list_.size();){
        if(list_[i].template_unit&&list_[i].home_settlement==home_si)list_.erase(list_.begin()+i);
        else i++;
    }
    float spx=ss->x,spy=ss->y,shx=ss->x,shy=ss->y,sang=0.0f;
    bp_settlement_shore_placement(ss->x,ss->y,(int)seed_,spx,spy,shx,shy,sang);
    float ffx=shx-ss->x,ffy=shy-ss->y,fl=std::hypot(ffx,ffy);
    if(fl<1e-4f){ffx=1.0f;ffy=0.0f;}else{ffx/=fl;ffy/=fl;}
    float srx=-ffy,sry=ffx;
    int spawned=0,offCount=0,defCount=0;
    auto spawn_one=[&](int posture,int slot,int type,int wsel,int armorMask,float postx,float posty)->bool{
        if(type<1||type>6)return false;
        Npc n;
        n.template_unit=true;n.template_posture=posture;n.template_slot=slot;n.template_type=type;
        n.template_weapon=wsel;n.template_armor=armorMask;
        n.home_settlement=home_si;n.home_x=ss->x;n.home_y=ss->y;n.home_r=std::max(200.0f,ss->ring*32.0f*1.15f);
        n.food_si=home_si;n.conquered=ss->conquered;n.settlement_id=home_si;n.settlement_name=ss->name;
        for(int q=0;q<16;q++)n.inv_grade[q]=-1;
        n.role=1;n.job=-1;
        n.musket=false;n.rifleman=false;n.sniper=false;n.medic=false;n.grenadier=false;
        n.moustache=false;n.passive_static=false;n.hostile_test=false;n.no_armor=false;
        n.axe_skill=0.45f;n.shooting_skill=0.55f;n.movement_skill=0.0f;n.ammo=0;
        const char*label="SOLDIER";
        if(type==1){
            n.musket=true;n.rifleman=(wsel==1);n.ammo=100;n.health=147.5f;
            n.shooting_skill=wsel?0.72f:0.55f;label=wsel?"RIFLEMAN":"MUSKETEER";
        }else if(type==2){
            n.musket=true;n.sniper=true;n.ammo=100;n.health=110.0f;n.shooting_skill=0.88f;label="SNIPER";
        }else if(type==3){
            n.medic=true;n.ammo=30;n.health=130.0f;n.axe_skill=0.35f;n.shooting_skill=0.40f;label="MEDIC";
        }else if(type==4){
            n.grenadier=true;n.ammo=10;n.health=130.0f;n.axe_skill=0.40f;n.shooting_skill=0.50f;label="GRENADIER";
        }else if(type==5){
            n.axe_skill=0.75f;n.health=100.0f;label="AXEMAN";
        }else{
            n.role=2;n.shooting_skill=0.65f;n.health=100.0f;label="ARCHER";
        }
        n.name=std::string(label)+" "+faction_person_name(ss->faction==0?1:ss->faction,spawned*3+slot);
        n.speed=90.0f;n.phase=frand()*6.2831853f;
        n.variant=(int)(frand()*NPC_VARIANTS)&(NPC_VARIANTS-1);
        float a=(float)(spawned%11)*2.39996f+0.5f;
        float ox=spx+std::cos(a)*(42.0f+24.0f*(float)(spawned%4));
        float oy=spy+std::sin(a)*(42.0f+24.0f*(float)(spawned%4));
        bp_clamp_inland(ox,oy,(int)seed_,70.0f);
        n.x=ox;n.y=oy;n.z=0.0f;n.tx=ox;n.ty=oy;
        n.fx=n.dfx=ffx;n.fy=n.dfy=ffy;
        n.template_arrived=false;n.roam_timer=0.0f;n.roam_x=n.x;n.roam_y=n.y;
        if(postx!=0.0f&&posty!=0.0f){
            n.post_x=postx;n.post_y=posty;n.post_fx=ffx;n.post_fy=ffy;
        }else{
            n.post_x=ss->x;n.post_y=ss->y;n.post_fx=ffx;n.post_fy=ffy;
        }
        list_.push_back(n);spawned++;
        if(posture==1)defCount++;else offCount++;
        return true;
    };
    int cols=5;float sideSpacing=220.0f,rowSpacing=180.0f;
    float frontExtent=settlement_wall_extent(home_si,ffx,ffy);
    auto post_valid=[&](float x,float y,float&outz)->bool{
        if(!npc_pos_on_land(x,y))return false;
        if(in_settlement_walls(home_si,x,y,26.0f))return false;
        return npc_cell_clear_at(g_npc_blocks,x,y,0.0f,outz);
    };
    auto formation_post=[&](int slot,int rows,float baseDist,float&px,float&py){
        int row=slot/cols,col=slot%cols;
        float fwd=baseDist+(float)(rows-row)*rowSpacing;
        float side=((float)col-(float)(cols-1)*0.5f)*sideSpacing;
        px=ss->x+ffx*fwd+srx*side;py=ss->y+ffy*fwd+sry*side;
        float oz=0.0f;
        if(post_valid(px,py,oz))return;
        for(int ring=1;ring<=12;ring++){
            for(int a=0;a<12;a++){
                float ang=(float)a*0.5235988f;
                float cx=px+std::cos(ang)*(float)ring*32.0f,cy=py+std::sin(ang)*(float)ring*32.0f;
                if(post_valid(cx,cy,oz)){px=cx;py=cy;return;}
            }
        }
        bp_clamp_inland(px,py,(int)seed_,80.0f);
        float ex=px-ss->x,ey=py-ss->y;
        if(in_settlement_walls(home_si,px,py,40.0f)){
            float dl=std::hypot(ex,ey);if(dl<1e-4f){ex=ffx;ey=ffy;dl=1.0f;}
            float outR=frontExtent+520.0f;
            px=ss->x+ex/dl*outR;py=ss->y+ey/dl*outR;
            bp_clamp_inland(px,py,(int)seed_,80.0f);
        }
    };
    float defBase=frontExtent+140.0f;
    for(int i=0;i<10;i++){
        if(def[i]<1||def[i]>6)continue;
        float px=0,py=0;formation_post(i,2,defBase,px,py);
        spawn_one(1,i,def[i],def_weapon[i],def_armor[i],px,py);
    }
    float offBase=frontExtent+150.0f;
    for(int i=0;i<15;i++){
        if(off[i]<1||off[i]>6)continue;
        float px=0,py=0;formation_post(i,3,offBase,px,py);
        spawn_one(0,i,off[i],off_weapon[i],off_armor[i],px,py);
    }
    if(std::getenv("BP_TRACE"))fprintf(stderr,"TEAM DEPLOY camp=%d %s offense=%d defense=%d spawned=%d shore=%.0f,%.0f\n",home_si,ss->name.c_str(),offCount,defCount,spawned,spx,spy);
}
bool NpcSystem::has_template_units(int home_si) const{
    for(auto&n:list_)if(n.template_unit&&n.home_settlement==home_si&&n.health>0.0f)return true;
    return false;
}
int NpcSystem::spawn_native_attackers(float px,float py,float dirx,float diry){
    if(!settlements_)return 0;
    int home_si=-1;
    if(settlements_->rival_settlement>=0){
        const Settlement*r=settlements_->get(settlements_->rival_settlement);
        if(r&&!r->conquered&&r->faction>=1&&r->faction<=4)home_si=settlements_->rival_settlement;
    }
    if(home_si<0){
        float bd=1e30f;
        for(int i=0;i<settlements_->count();i++){
            const Settlement*s=settlements_->get(i);if(!s||s->conquered||s->faction<1||s->faction>4)continue;
            float d=std::hypot(s->x-px,s->y-py);
            if(d<bd){bd=d;home_si=i;}
        }
    }
    if(home_si<0)return 0;
    float dl=std::hypot(dirx,diry);
    if(dl<1e-4f){dirx=1.0f;diry=0.0f;}else{dirx/=dl;diry/=dl;}
    float rx=-diry,ry=dirx;
    int added=0;
    for(int w=0;w<0;w++)
    {
        float side=-1.0f;
        float dist=480.0f;
        float x=px+dirx*dist+rx*side*120.0f;
        float y=py+diry*dist+ry*side*120.0f;
        bp_clamp_inland(x,y,(int)seed_,60.0f);
        Npc n;n.home_settlement=home_si;n.food_si=home_si;
        n.home_x=px;n.home_y=py;n.home_r=6000.0f;
        n.bed_x=px;n.bed_y=py;
        for(int q=0;q<16;q++)n.inv_grade[q]=-1;
        n.role=1;n.job=-1;n.passive_static=false;n.hostile_test=true;n.no_armor=true;n.warrior_idx=1+w;
        n.conquered=false;n.musket=false;n.rifleman=false;n.sniper=false;n.medic=false;n.grenadier=true;
        n.health=130.0f;n.axe_skill=0.5f;n.shooting_skill=0.5f;n.movement_skill=0.0f;
        n.ammo=10;
        n.name="TEST GRENADIER";
        n.speed=65.0f;n.phase=frand()*6.2831853f;
        n.x=x;n.y=y;n.tx=x;n.ty=y;
        float fx=px-x,fy=py-y,fl=std::hypot(fx,fy);
        if(fl>1e-4f){fx/=fl;fy/=fl;}else{fx=1.0f;fy=0.0f;}
        n.fx=n.dfx=fx;n.fy=n.dfy=fy;
        n.variant=(int)(frand()*NPC_VARIANTS)&(NPC_VARIANTS-1);
        n.attack_cd=0.0f;n.sleeping=false;n.heal_cd=1.0f+0.7f*(float)w;
        list_.push_back(n);
        if(std::getenv("BP_TRACE"))fprintf(stderr,"%s at %.0f,%.0f home_camp=%d ammo=%d\n",n.name.c_str(),x,y,home_si,n.ammo);
        added++;
    }
    return added;
}
static float npc_base_health(const NpcSystem::Npc&n){
    return n.moustache?220.0f:(n.sniper?110.0f:((n.medic||n.grenadier)?130.0f:(n.musket?147.5f:100.0f)));
}
static void npc_regrow_all(NpcSystem::Npc&q){
    unsigned mask=0;
    if(q.headless){mask|=1;q.headless=false;}
    if(q.arm_cut[0]){mask|=2;q.arm_cut[0]=false;}
    if(q.arm_cut[1]){mask|=4;q.arm_cut[1]=false;}
    if(q.leg_cut[0]){mask|=8;q.leg_cut[0]=false;}
    if(q.leg_cut[1]){mask|=16;q.leg_cut[1]=false;}
    if(q.torso_cut){mask|=32;q.torso_cut=false;}
    if(mask){
        if(std::getenv("BP_TRACE"))fprintf(stderr,"NPC REGROW mask=%u\n",mask);
        q.regrow_mask=mask;q.regrow_t=0.6f;q.head_bleed_max=0.0f;
        for(int i=0;i<6;i++)q.part_dmg[i]=0.0f;
        q.attack_windup=0.0f;q.attack_anim=0.0f;q.blocking=false;q.block_recover=0.0f;q.stagger=0.0f;q.dodge_t=0.0f;
    }
}
// Combat medic: when at least one friendly soldier of the same faction (or
// the player, same faction) is wounded, throw a MEDICINE healing grenade at
// them.  On landing it bursts and heals everyone friendly in range by +30%
// of their maximum health.
void NpcSystem::update_medics(float dt,float px,float py){
    for(size_t i=0;i<heal_bursts_.size();){
        heal_bursts_[i].t+=dt;
        if(heal_bursts_[i].t>=heal_bursts_[i].dur)heal_bursts_.erase(heal_bursts_.begin()+i);else i++;
    }
    for(size_t i=0;i<heal_grenades_.size();){
        HealGrenade&g=heal_grenades_[i];
        g.t+=dt;
        if(g.t>=g.dur){
            float gx=g.tx,gy=g.ty;int gf=g.faction;
            if(g.kind==0){
            HealBurst hb;hb.x=gx;hb.y=gy;hb.t=0.0f;hb.dur=1.25f;hb.faction=gf;hb.kind=0;
            heal_bursts_.push_back(hb);
            const float R=700.0f;
            for(auto&q:list_){
                if(q.health<=0)continue;
                if(std::hypot(q.x-gx,q.y-gy)>R)continue;
                float mh=npc_base_health(q);
                if(q.health<mh)q.health=std::min(mh,q.health+0.30f*mh);
                npc_regrow_all(q);
            }
            // A medicine burst heals/regrows the player regardless of who threw it.
            if(std::hypot(px-gx,py-gy)<=R){
                player_heal_pending_+=0.30f*player_max_hp_;
                player_regrow_pending_=true;
            }
            // Old severed parts in the burst die away when their owner regrows.
            for(size_t di=0;di<detached_parts_.size();){
                if(std::hypot(detached_parts_[di].x-gx,detached_parts_[di].y-gy)<=R)
                    detached_parts_.erase(detached_parts_.begin()+di);
                else di++;
            }
            if(std::getenv("BP_TRACE"))fprintf(stderr,"MEDIC healing burst/regrow at %.0f %.0f (fac %d)\n",gx,gy,gf);
            } else {
            // POMEGRANADE: explosive blast, hurts everyone in range -- the
            // player too, no matter who threw it (including the player's own).
            HealBurst hb;hb.x=gx;hb.y=gy;hb.t=0.0f;hb.dur=0.95f;hb.faction=gf;hb.kind=1;
            heal_bursts_.push_back(hb);
            const float R=190.0f;
            for(auto&q:list_){
                if(q.health<=0)continue;
                float d=std::hypot(q.x-gx,q.y-gy);
                if(d>R)continue;
                float dmg=30.0f+150.0f*(1.0f-d/R);
                q.health-=dmg;q.hurt=0.6f;
            }
            float pd=std::hypot(px-gx,py-gy);
            if(pd<R){
                float dmg=25.0f+80.0f*(1.0f-pd/R);
                int part=std::min(5,(int)(frand()*6.0f));
                if(player_armor_){
                    int aslot=(part==0)?0:(part==5?1:((part==1||part==2)?2:3));
                    if(player_armor_[aslot]>0){
                        dmg*=0.5f;player_armor_[aslot]--;
                        if(player_armor_[aslot]<=0&&std::getenv("BP_TRACE"))fprintf(stderr,"PLAYER ARMOR BROKE %s\n",aslot==0?"HELMET":aslot==1?"CHESTPLATE":aslot==2?"GAUNTLETS":"LEGGINGS");
                    }
                }
                player_damage_pending_+=dmg;
            }
            if(std::getenv("BP_TRACE"))fprintf(stderr,"POMEGRANADE explosion at %.0f %.0f\n",gx,gy);
            }
            heal_grenades_.erase(heal_grenades_.begin()+i);
            continue;
        }
        i++;
    }
    for(auto&n:list_){
        if(!n.medic||n.health<=0)continue;
        if(n.heal_cd>0.0f){n.heal_cd=std::max(0.0f,n.heal_cd-dt);continue;}
        if(n.ammo<=0)continue;
        const Settlement*ms=settlements_?settlements_->get(n.home_settlement):nullptr;
        int myf=ms?ms->faction:0;
        float bestD=2400.0f,tx=0,ty=0;bool found=false;
        for(auto&q:list_){
            if(q.health<=0||q.role<=0||&q==&n)continue;
            const Settlement*qs=settlements_?settlements_->get(q.home_settlement):nullptr;
            if(!qs||qs->faction!=myf)continue;
            float mh=npc_base_health(q);
            if(q.health>=mh-0.5f)continue;
            float d=std::hypot(q.x-n.x,q.y-n.y);
            if(d<bestD){bestD=d;tx=q.x;ty=q.y;found=true;}
        }
        if(!found&&myf==player_faction_&&player_hp_<player_max_hp_-0.5f){
            float d=std::hypot(px-n.x,py-n.y);
            if(d<2400.0f){bestD=d;tx=px;ty=py;found=true;}
        }
        if(!found)continue;
        float d=std::hypot(tx-n.x,ty-n.y);
        HealGrenade g;
        g.sx=n.x;g.sy=n.y;g.sz=52.0f;g.tx=tx;g.ty=ty;
        g.dur=std::clamp(d/700.0f,0.90f,3.2f);
        g.faction=myf;g.t=0.0f;
        heal_grenades_.push_back(g);
        n.ammo--;
        n.heal_cd=4.5f;
        if(std::getenv("BP_TRACE"))fprintf(stderr,"MEDIC throws medicine grenade -> %.0f %.0f (dur %.2f, medicine left %d)\n",tx,ty,g.dur,n.ammo);
    }
    // Grenadiers: when an enemy warrior is within reach, throw a POMEGRANADE
    // at them (same 3D packet + explosive burst as the player's throw).
    for(auto&n:list_){
        if(!n.grenadier||n.health<=0)continue;
        if(n.heal_cd>0.0f){n.heal_cd=std::max(0.0f,n.heal_cd-dt);continue;}
        if(n.ammo<=0)continue;
        const Settlement*ms=settlements_?settlements_->get(n.home_settlement):nullptr;
        int myf=ms?ms->faction:0;
        if(myf<=0)continue;
        float bestD=1500.0f,tx=0,ty=0;bool found=false;
        // Never throw if the blast (190) would also catch friendlies or self.
        auto friendly_near=[&](float gx,float gy)->bool{
            if(std::hypot(n.x-gx,n.y-gy)<=210.0f)return true;
            if(myf==player_faction_&&std::hypot(px-gx,py-gy)<=210.0f)return true;
            for(auto&q:list_){
                if(q.health<=0||&q==&n)continue;
                const Settlement*qs=settlements_?settlements_->get(q.home_settlement):nullptr;
                int qf=qs?qs->faction:0;
                if(qf!=myf)continue;
                if(std::hypot(q.x-gx,q.y-gy)<=210.0f)return true;
            }
            return false;
        };
        for(auto&q:list_){
            if(q.health<=0||q.role<=0||&q==&n)continue;
            const Settlement*qs=settlements_?settlements_->get(q.home_settlement):nullptr;
            int qf=qs?qs->faction:0;
            bool enemy=false;
            if(qf>0&&diplomacy_&&diplomacy_->atWarBetween(myf,qf))enemy=true;
            if(qf==0&&qs&&qs->conflict)enemy=true;                 // natives being attacked
            if(!enemy)continue;
            float d=std::hypot(q.x-n.x,q.y-n.y);
            if(d>=bestD)continue;
            if(friendly_near(q.x,q.y))continue;                   // unsafe: friendlies in blast
            bestD=d;tx=q.x;ty=q.y;found=true;
        }
        if(!found){
            bool player_enemy=false;
            if(myf>0&&myf!=player_faction_){
                if(n.hostile_test||n.name.rfind("TEST GRENADIER",0)==0)player_enemy=true;
                else if(diplomacy_&&diplomacy_->atWarBetween(myf,player_faction_))player_enemy=true;
            }
            if(player_enemy){
                float pd=std::hypot(px-n.x,py-n.y);
                if(pd<bestD&&!friendly_near(px,py)){bestD=pd;tx=px;ty=py;found=true;}
            }
        }
        if(!found)continue;
        float d=std::hypot(tx-n.x,ty-n.y);
        HealGrenade g;
        g.sx=n.x;g.sy=n.y;g.sz=52.0f;g.tx=tx;g.ty=ty;
        g.dur=std::clamp(d/700.0f,0.70f,3.2f);
        g.faction=myf;g.kind=1;g.t=0.0f;
        heal_grenades_.push_back(g);
        n.ammo--;
        n.heal_cd=(n.hostile_test?3.0f:5.5f);
        n.attack_anim=0.36f;
        if(std::getenv("BP_TRACE"))fprintf(stderr,"GRENADIER throws pomegranade -> %.0f %.0f (dur %.2f, pomegranades left %d)\n",tx,ty,g.dur,n.ammo);
    }
}
void NpcSystem::work_courier_export(Npc&n,int idx,float dt){
    if(!chests_||!horses_||!ship_||!settlements_||!market_)return;
    Settlement*home=settlements_->get_mut(n.food_si);
    if(!home)return;
    int si=n.food_si;int myf=home->faction;
    float radius=std::max(1200.0f,home->clear_radius+260.0f);
    if(n.ride_mounted&&n.ride_horse<0)n.ride_mounted=false;
    bool mounted=n.ride_mounted&&n.ride_horse>=0;
    if(n.rider_phase==0){
        n.rider_at_stop=false;
    }
    n.speed*=(mounted?14.0f:4.0f);
    int CAP=(n.ride_horse>=0)?120:40;
    float ship_x=0,ship_y=0;
    if(myf==player_faction_&&player_ship_){ship_x=player_ship_->anchor_x();ship_y=player_ship_->anchor_y();}
    else{
        ship_x=ship_ax(si);ship_y=ship_ay(si);
        if((ship_x==0.0f&&ship_y==0.0f)&&home){
            float spx=0,spy=0,ang=0;bp_settlement_shore_placement(home->x,home->y,(int)seed_,spx,spy,ship_x,ship_y,ang);
            if(si>=0&&si<(int)ship_ax_.size()){ship_ax_[si]=ship_x;ship_ay_[si]=ship_y;}
        }
    }
    auto owned_by=[&](int j)->bool{
        const Settlement*s=settlements_->get(j);if(!s)return false;
        if(myf==player_faction_)return s->conquered&&s->faction==myf;
        return s->faction==myf;
    };
    auto sync_horse=[&](){
        if(n.ride_mounted&&n.ride_horse>=0)horses_->move_reserved_horse(n.ride_horse,n.x,n.y,std::atan2(n.fy,n.fx));
    };
    auto dismount_courier=[&](){
        if(n.ride_mounted){
            n.ride_mounted=false;
            if(n.ride_horse>=0)horses_->halt_reserved_horse(n.ride_horse);
            if(std::getenv("BP_TRACE"))fprintf(stderr,"COURIER DISMOUNT camp=%d x=%.0f y=%.0f\n",si,n.x,n.y);
        }
    };
    auto mount_courier=[&](float dtime)->bool{
        if(n.ride_horse<0){n.ride_mounted=false;return true;}
        if(n.ride_mounted)return true;
        float hx=0,hy=0;
        if(!horses_->reserved_horse_position(n.ride_horse,hx,hy)){
            n.ride_horse=-1;n.ride_mounted=false;return true;
        }
        if(walk_to(n,hx,hy,18.0f,dtime))return false; // walk back to the parked horse first
        n.ride_mounted=true;
        if(std::getenv("BP_TRACE"))fprintf(stderr,"COURIER MOUNT camp=%d x=%.0f y=%.0f\n",si,n.x,n.y);
        return true;
    };
    auto food_count=[&](auto&&...){
        int c=0;for(int i=0;i<16;i++)if(n.inv_count[i]>0&&npc_is_food(n.inv[i]))c+=n.inv_count[i];return c;
    };
    auto take_food_from=[&](int ci,int need)->int{
        if(ci<0||need<=0)return 0;
        int gotTotal=0;
        const ChestEntity*c=chests_->get(ci);if(!c)return 0;
        for(int j=0;j<64&&gotTotal<need;j++){
            int id=c->ids[j];if(id<=0||c->counts[j]<=0||!npc_is_food(id))continue;
            int take=std::min(need-gotTotal,std::min(c->counts[j],npc_room_for(n,id)));
            if(take<=0)continue;
            int g=3;int got=chests_->take(ci,id,take,g);
            if(got>0){add_npc_item(n,id,got,g);gotTotal+=got;}
        }
        return gotTotal;
    };
    auto build_out_route=[&](){
        std::vector<int> route;
        float cx=home->x,cy=home->y;
        float sx=ship_x,sy=ship_y;
        const float FAR=15000.0f;
        if(std::hypot(sx-cx,sy-cy)>FAR){
            std::vector<int> used;used.push_back(si);
            for(int guard=0;guard<16;guard++){
                float curd=std::hypot(sx-cx,sy-cy);
                if(curd<=FAR)break;
                int best=-1;float bd=1e30f;
                for(int j=0;j<settlements_->count();j++){
                    if(j==si||std::find(used.begin(),used.end(),j)!=used.end())continue;
                    const Settlement*s=settlements_->get(j);if(!s)continue;
                    if(!owned_by(j))continue;
                    float ds=std::hypot(s->x-cx,s->y-cy);
                    float dship=std::hypot(s->x-sx,s->y-sy);
                    if(dship>=curd-500.0f)continue;
                    if(ds<bd){bd=ds;best=j;}
                }
                if(best<0)break;
                route.push_back(best);used.push_back(best);
                const Settlement*s=settlements_->get(best);cx=s->x;cy=s->y;
            }
        }
        route.push_back(-1); // ship
        return route;
    };
    auto restock_at=[&](const Settlement*ws)->bool{
        if(!ws||food_count(n)>=30)return false;
        float wr=std::max(1200.0f,ws->clear_radius+260.0f);
        int ci=chests_->find_food(ws->x,ws->y,wr);
        if(ci<0)return false;
        const ChestEntity*c=chests_->get(ci);if(!c)return false;
        float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;
        if(walk_to(n,cx,cy,22.0f,dt))return true;
        int got=take_food_from(ci,30-food_count(n));
        return got>0;
    };
    auto run=[&](){
        if(n.rider_phase==0){
            n.rider_at_stop=false;
            if(n.ride_mounted){dismount_courier();return;}
            n.rider_route.clear();n.rider_route_i=0;n.rider_cash=0;n.rider_ration_timer=0.0f;
            std::vector<int> enabled;
            for(int item:home->export_enabled){
                if(item<=0||item==ITEM_COIN)continue;
                if(market_->per_ten(myf,item)<=0)continue;
                if(std::find(enabled.begin(),enabled.end(),item)==enabled.end())enabled.push_back(item);
            }
            if(enabled.empty()){
                if(!n.ride_mounted&&n.ride_horse>=0){horses_->release_npc_horse(n.ride_horse);n.ride_horse=-1;}
                return;
            }
            int total=0;
            for(int cnt:n.rider_cargo_counts)total+=cnt;
            for(int item:enabled){
                if(total>=CAP)break;
                int ci=chests_->find_with_radius(home->x,home->y,radius,item,1);
                if(ci<0)continue;
                const ChestEntity*c=chests_->get(ci);if(!c)continue;
                float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;
                if(walk_to(n,cx,cy,22.0f,dt))return;
                int avail=chests_->count_of(ci,item);if(avail<=0)continue;
                if(n.ride_horse<0){
                    int h=horses_->reserve_free_horse(home->x,home->y,radius+1200.0f,idx);
                    if(h>=0){n.ride_horse=h;CAP=120;}
                }
                int take=std::min(CAP-total,avail);
                int g=3;int got=chests_->take(ci,item,take,g);
                if(got>0){
                    add_npc_item(n,item,got,g);
                    int k=-1;for(size_t q=0;q<n.rider_cargo_items.size();q++)if(n.rider_cargo_items[q]==item){k=(int)q;break;}
                    if(k<0){n.rider_cargo_items.push_back(item);n.rider_cargo_counts.push_back(got);}
                    else n.rider_cargo_counts[k]+=got;
                }
                return;
            }
            if(total<=0)return;
            if(food_count(n)<30){
                int ci=chests_->find_food(home->x,home->y,radius);
                if(ci>=0){
                    const ChestEntity*c=chests_->get(ci);
                    if(c){
                        float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;
                        if(walk_to(n,cx,cy,22.0f,dt))return;
                        if(take_food_from(ci,30-food_count(n))>0)return;
                    }
                }
            }
            n.rider_route=build_out_route();
            n.rider_route_i=0;
            n.rider_at_stop=false;
            n.rider_phase=1;
            if(std::getenv("BP_TRACE"))
                fprintf(stderr,"COURIER EXPORT START camp=%d cargo=%d waypoints=%zu food=%d\n",si,total,n.rider_route.size()>0?(int)n.rider_route.size()-1:0,food_count(n));
            return;
        }
        if(n.rider_phase==1||n.rider_phase==3){
            if(!n.rider_at_stop&&n.ride_horse>=0&&!n.ride_mounted){
                if(!mount_courier(dt))return;
            }
            n.rider_ration_timer+=dt;
            if(n.rider_ration_timer>20.0f){n.rider_ration_timer=0.0f;if(food_count(n)>0)take_any_food(n);}
            if(n.rider_route_i>=(int)n.rider_route.size()){
                n.rider_at_stop=false;
                n.rider_phase=(n.rider_phase==1)?2:4;
                return;
            }
            int target=n.rider_route[n.rider_route_i];
            if(target<0){
                if(!n.rider_at_stop){
                    if(walk_to(n,ship_x,ship_y,240.0f,dt))return;
                    if(n.ride_mounted)dismount_courier();
                    n.rider_at_stop=true;
                    return;
                }
                n.rider_at_stop=false;
                n.rider_phase=2;return;
            }
            const Settlement*ws=settlements_->get(target);
            if(!ws){n.rider_route_i++;n.rider_at_stop=false;return;}
            if(!n.rider_at_stop){
                float stop=(n.rider_phase==3&&target==si)?120.0f:180.0f;
                if(walk_to(n,ws->x,ws->y,stop,dt))return;
                if(n.ride_mounted)dismount_courier();
                n.rider_at_stop=true;
                return;
            }
            if(target!=si){
                if(restock_at(ws))return;
                if(!mount_courier(dt))return; // walk back to the horse, then remount
                n.rider_at_stop=false;
                n.rider_route_i++;
                return;
            }
            n.rider_at_stop=false;
            n.rider_route_i++;
            if(n.rider_phase==3)n.rider_phase=4;
            return;
        }
        if(n.rider_phase==2){
            n.rider_at_stop=false;
            if(n.ride_mounted){dismount_courier();return;}
            int earned=0,sold=0;
            for(size_t k=0;k<n.rider_cargo_items.size();k++){
                int item=n.rider_cargo_items[k];int want=n.rider_cargo_counts[k];if(want<=0)continue;
                int g=3;int got=npc_take_item(n,item,want,&g);if(got<=0)continue;
                int coins=market_->sell(myf,item,got,g);
                earned+=coins;sold+=got;
                if(std::getenv("BP_TRACE"))fprintf(stderr,"COURIER SALE camp=%d item=%d n=%d coins=%d\n",si,item,got,coins);
            }
            n.rider_cash+=earned;
            n.rider_cargo_items.clear();n.rider_cargo_counts.clear();
            std::vector<int> ret;
            for(int k=(int)n.rider_route.size()-2;k>=0;k--){int w=n.rider_route[k];if(w>=0)ret.push_back(w);}
            ret.push_back(si);
            n.rider_route=ret;n.rider_route_i=0;
            n.rider_trips++;n.rider_at_stop=false;n.rider_phase=3;
            if(std::getenv("BP_TRACE"))fprintf(stderr,"COURIER SOLD camp=%d items=%d earned=%d cash=%d\n",si,sold,earned,n.rider_cash);
            return;
        }
        if(n.rider_phase==4){
            n.rider_at_stop=false;
            if(n.ride_mounted){dismount_courier();return;}
            float r=std::max(1200.0f,home->clear_radius+260.0f);
            int ci=chests_->find_coin_chest(home->x,home->y,r);
            if(ci<0)return;   // waiting for a Coin chest in native settlement
            const ChestEntity*c=chests_->get(ci);if(!c)return;
            float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;
            if(walk_to(n,cx,cy,22.0f,dt))return;
            if(n.rider_cash>0){
                int before=n.rider_cash;
                int got=chests_->add(ci,ITEM_COIN,n.rider_cash,-1);
                if(got>0)n.rider_cash-=got;
                if(got>0&&std::getenv("BP_TRACE"))fprintf(stderr,"COURIER COIN camp=%d deposited=%d remaining=%d\n",si,got,n.rider_cash);
                (void)before;
            }
            if(n.rider_cash<=0){
                n.rider_route.clear();n.rider_route_i=0;
                n.rider_cargo_items.clear();n.rider_cargo_counts.clear();
                n.rider_phase=0;
            }
            return;
        }
    };
    run();
    sync_horse();
}
void NpcSystem::work_rider(Npc&n,int idx,float dt){
    if(!chests_)return;
    int si=n.home_settlement;
    const Settlement*my_s=settlements_?settlements_->get(si):nullptr;
    int myf=my_s?my_s->faction:0;
    if(myf>=1&&myf<=4){
        work_courier_export(n,idx,dt);
        return;
    }
    // Courier rides a horse from his settlement's pool: fast and he can haul
    // a lot more products (120 instead of 40).  On foot he is much slower and
    // carries only 40.
    bool mounted=false;
    if(horses_&&myf>=1&&myf<=4&&my_s){
        if(n.ride_horse>=0){
            horses_->move_reserved_horse(n.ride_horse,n.x,n.y,std::atan2(n.fy,n.fx));
            mounted=true;
        }else{
            float camp_r=std::max(100.0f,my_s->ring*32.0f*1.15f);
            // keep at least two free horses at home for breeding
            if(horses_->count_free_horses_near(my_s->x,my_s->y,camp_r+900.0f)>=3){
                int h=horses_->reserve_free_horse(my_s->x,my_s->y,camp_r+900.0f,idx);
                if(h>=0){n.ride_horse=h;mounted=true;horses_->move_reserved_horse(h,n.x,n.y,std::atan2(n.fy,n.fx));}
            }
        }
    }
    n.speed*=(mounted?14.0f:4.0f);
    int capacity=mounted?120:40;
    // Player-owned colonies deliver to the PLAYER's ship (so the goods show up
    // in your ship hold), AI colonies to the rival ship.
    ShipSystem* ship=(myf>0&&myf==player_faction_&&player_ship_)?player_ship_:faction_ship_;
    float ax=ship_ax(si),ay=ship_ay(si);
    if(ax==0.0f&&ay==0.0f&&my_s){
        // Conquered settlements created after the initial three colonies had no
        // anchor yet: give them their own coastal ship anchor (not (0,0)).
        settlement_ship_anchor(my_s->x,my_s->y,(int)seed_,ax,ay);
        if(si>=0&&si<(int)ship_ax_.size()){ship_ax_[si]=ax;ship_ay_[si]=ay;}
        if(std::getenv("BP_TRACE"))fprintf(stderr,"COURIER anchor camp=%d dist=%.0f\n",si,std::hypot(ax-my_s->x,ay-my_s->y));
    }
    if(ship==player_ship_&&ship){ax=ship->anchor_x();ay=ship->anchor_y();}
    static const int GOODS[]={54,55,56,57,58,59,60,61,62,63,64,67,68,69,70,71,72,73,78,79,80,81,82,94,95,96,97,98};
    auto chest_room=[&](const ChestEntity*c,int item)->bool{
        if(!c)return false;
        if(c->filter!=0&&c->filter!=item)return false;
        for(int s=0;s<64;s++){if(c->ids[s]==item&&c->counts[s]<100)return true;if(c->ids[s]==0)return true;}
        return false;
    };
    if(n.rider_phase==0){
        // gather finished products from the camp chests
        int loaded=0;for(int i=0;i<16;i++)if(n.inv_count[i]>0&&npc_is_good(n.inv[i]))loaded+=n.inv_count[i];
        if(loaded>=capacity){n.rider_phase=1;return;}
        bool any=false;
        for(int ci=0;ci<chests_->count();ci++){
            const ChestEntity*c=chests_->get(ci);if(!c)continue;
            float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;
            if(std::hypot(cx-n.home_x,cy-n.home_y)>2500.0f)continue;
            for(int id:GOODS){
                int have=chests_->count_of(ci,id);if(have<=0)continue;
                any=true;
                if(walk_to(n,cx,cy,22.0f,dt))return;
                int room=capacity-loaded;if(room<=0){n.rider_phase=1;return;}
                int g=3;int got=chests_->take(ci,id,std::min(have,std::min(20,room)),g);
                if(got>0)add_npc_item(n,id,got,g);
                return;
            }
        }
        if(!any){
            // Nothing left in the camp chests: only leave once he has a real
            // load (otherwise wait for the artisans/brewers to make more).
            if(loaded>=8&&loaded>0){n.rider_phase=1;return;}
            return;
        }
        return;
    }
    if(n.rider_phase==1){
        if(walk_to(n,ax,ay,62.0f,dt))return;
        n.rider_phase=2;return;
    }
    if(n.rider_phase==2){
        // unload the goods onto the ship; the empire's market pays for them
        // (base price * supply/demand factor * quality)
        int earned=0;
        for(int i=0;i<16;i++){
            if(n.inv_count[i]<=0)continue;int id=n.inv[i];
            if(!npc_is_good(id))continue;
            int cnt=n.inv_count[i];int gr=n.inv_grade[i];
            bool stored=ship&&ship->hold_add(id,cnt,gr);
            // If the ship's hold is full the goods are still sold straight into
            // the empire's market instead of blocking the courier forever.
            if(stored||ship){
                npc_take_item(n,id,cnt);
                if(market_&&myf>=1&&myf<=4)earned+=market_->sell(myf,id,cnt,gr);
                else earned+=100;
            }
        }
        n.rider_cash+=earned;
        // Load ammo from the ship ONLY if the faction's soldiers are not
        // already fully stocked: if every musket man already carries 100
        // rounds there is no need to haul more ammo into a full chest.
        int need=0;
        if(settlements_)for(auto&q:list_){
            if(q.role<=0||!q.musket||q.ammo>=100)continue;
            const Settlement*qs=settlements_->get(q.home_settlement);
            if(!qs||qs->faction!=myf)continue;
            need+=100-q.ammo;
        }
        if(need>0){
            int stored=0;
            for(int k=0;k<chests_->count();k++){
                const ChestEntity*c=chests_->get(k);if(!c)continue;
                float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;
                bool ours=false;
                for(int m=0;m<settlements_->count()&&!ours;m++){
                    const Settlement*ks=settlements_->get(m);if(!ks||ks->faction!=myf)continue;
                    if(std::hypot(cx-ks->x,cy-ks->y)<=2500.0f)ours=true;
                }
                if(ours)stored+=chests_->count_of(k,ITEM_AMMO);
            }
            int load=std::min(200,std::max(0,need-stored));
            if(load>0)add_npc_item(n,ITEM_AMMO,load);
        }
        n.rider_trips++;              // one completed trip (counted at the ship)
        if(std::getenv("BP_TRACE")&&earned>0&&n.rider_trips<=2)
            fprintf(stderr,"COURIER sale camp=%d (%s) earned=%d cash=%d\n",si,faction_name(myf),earned,n.rider_cash);
        n.rider_phase=3;return;
    }
    // phase 3: back at camp, deposit what fits into chests that actually have
    // room (ammo chest for ammo, any free chest for gold). If a chest is full
    // it is skipped instead of blocking the courier forever.
    if(n.rider_cash>0){
        int ci=-1;float bd=1e30f;
        for(int pass=0;pass<2&&ci<0;pass++)for(int k=0;k<chests_->count();k++){
            const ChestEntity*c=chests_->get(k);if(!c)continue;
            if(!chests_->accepts(k,ITEM_COIN))continue;
            if(!chest_room(c,ITEM_COIN))continue;
            if(pass==0&&c->filter!=ITEM_COIN)continue;
            if(pass==1&&c->filter!=0)continue;
            float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;
            float d=std::hypot(cx-n.home_x,cy-n.home_y);
            if(d>2500.0f)continue;
            if(d<bd){bd=d;ci=k;}
        }
        if(ci>=0){
            const ChestEntity*c=chests_->get(ci);if(c){
                float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;
                if(walk_to(n,cx,cy,22.0f,dt))return;
                int g=3;int got=chests_->add(ci,ITEM_COIN,n.rider_cash,g);
                if(got>0)n.rider_cash-=got;
                return;
            }
        }
    }
    for(int id=0;id<2;id++){
        int item=id==0?ITEM_AMMO:ITEM_COIN;
        int have=npc_item_count(n,item);if(have<=0)continue;
        int ci=-1;float bd=1e30f;
        for(int pass=0;pass<2&&ci<0;pass++){
            for(int k=0;k<chests_->count();k++){
                const ChestEntity*c=chests_->get(k);if(!c)continue;
                if(!chests_->accepts(k,item))continue;   // right item category/filter
                if(!chest_room(c,item))continue;
                if(pass==0&&c->filter!=item)continue;     // preferred (dedicated) chest
                if(pass==1&&c->filter!=0)continue;        // fallback: any chest
                float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;
                float d=std::hypot(cx-n.home_x,cy-n.home_y);
                if(d>2500.0f)continue;
                if(d<bd){bd=d;ci=k;}
            }
        }
        if(ci<0)continue;                                 // nowhere to put it: keep it
        const ChestEntity*c=chests_->get(ci);if(!c)continue;
        float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;
        if(walk_to(n,cx,cy,22.0f,dt))return;
        int g=3;int got=chests_->add(ci,item,std::min(have,100),g);
        if(got>0)npc_take_item(n,item,got);
        return;
    }
    n.rider_phase=0;
}
void NpcSystem::work_artisan(Npc&n,int idx,float dt){
    if(!workbenches_||!chests_)return;
    if(n.bench_idx<0||workbenches_->owner_of(n.bench_idx)!=idx)n.bench_idx=workbenches_->claim(1,idx,n.x,n.y);
    if(n.bench_idx<0)return;
    float bx,by;if(!workbenches_->bench_pos(n.bench_idx,bx,by)){n.bench_idx=-1;return;}
    int out_count=0;for(int i=0;i<16;i++)if(n.inv_count[i]>0&&npc_is_artisan_out(n.inv[i]))out_count+=n.inv_count[i];
    if(out_count>=WORKER_HAUL&&!n.hauling){n.hauling=true;if(std::getenv("BP_TRACE"))fprintf(stderr,"HAUL artisan camp=%d goods=%d\n",n.food_si,out_count);}
    if(n.hauling&&out_count>0){
        if(deposit_finished(n,chests_,dt,true))return;
        // No proper product chest/room: keep the goods and keep working
        // another batch until the inventory is full.
    }
    if(out_count==0)n.hauling=false;
    // Pull missing dusts from the artisan chest before deciding whether this
    // is a gunpowder batch.  Without this, finished dust is deposited first
    // and the two halves never meet.
    if(npc_item_count(n,ITEM_BLACK_DUST)<10){
        int ci=chests_->find_with(n.x,n.y,ITEM_BLACK_DUST,10,2500.0f);
        if(ci>=0){chest_fetch(n,chests_,ITEM_BLACK_DUST,10,dt);return;}
    }
    if(npc_item_count(n,ITEM_BOOM_DUST)<10){
        int ci=chests_->find_with(n.x,n.y,ITEM_BOOM_DUST,10,2500.0f);
        if(ci>=0){chest_fetch(n,chests_,ITEM_BOOM_DUST,10,dt);return;}
    }
    // Black Dust and Boom Dust are ordinary artisan recipes.  Only their
    // combination is an invention: an artisan master must discover gunpowder
    // (25% on an attempt) before any artisan can make it normally.
    if(npc_item_count(n,ITEM_BLACK_DUST)>=10&&npc_item_count(n,ITEM_BOOM_DUST)>=10){
        if(walk_to(n,bx,by,26.0f,dt))return;
        bool known=settlements_&&settlements_->gunpowder_known();
        if(!known){
            if(n.farming_skill<6.4f)return;
            if((std::rand()%100)>=25)return;
        }
        n.produce_acc+=dt;if(n.produce_acc<4.0f)return;n.produce_acc=0.0f;
        int g1=3,g2=3;int a=npc_take_item(n,ITEM_BLACK_DUST,10,&g1);int b=npc_take_item(n,ITEM_BOOM_DUST,10,&g2);
        if(a==10&&b==10){
            int grade=(int)std::llround((g1+g2)/2.0);
            add_npc_item(n,ITEM_GUNPOWDER,10,grade);
            if(!known&&settlements_)settlements_->learn_gunpowder();
            if(ship_)ship_->unlock_item(ITEM_GUNPOWDER);
        }else{if(a)add_npc_item(n,ITEM_BLACK_DUST,a,g1);if(b)add_npc_item(n,ITEM_BOOM_DUST,b,g2);}
        n.farming_skill=std::min(8.0f,n.farming_skill+0.02f);
        return;
    }
    // One batch = 300 units of one leaf -> 300 products (same 10->10 ratio).
    static const int LEAVES[7]={7,31,20,6,25,85,89};
    int leaf=0,have=0;
    for(int id:LEAVES){
        int h=npc_item_count(n,id);
        if(h>=WORKER_HAUL){leaf=id;have=h;break;}
        int need=WORKER_HAUL-h;
        if(chests_->find_with(n.x,n.y,id,need,2500.0f)>=0){leaf=id;have=h;break;}
    }
    if(!leaf){walk_to(n,bx,by,26.0f,dt);return;}
    int out0=artisan_product_for(leaf);
    if(!out0){walk_to(n,bx,by,26.0f,dt);return;}
    if(npc_room_for(n,out0)+have<WORKER_HAUL){walk_to(n,bx,by,26.0f,dt);return;}
    if(have<WORKER_HAUL){
        if(npc_room_for(n,leaf)<WORKER_HAUL-have){walk_to(n,bx,by,26.0f,dt);return;}
        if(chest_fetch(n,chests_,leaf,WORKER_HAUL,dt))return;
        return;
    }
    if(walk_to(n,bx,by,26.0f,dt))return;
    n.produce_acc+=dt;
    const float batch_time=4.0f;
    if(n.produce_acc<batch_time)return;
    n.produce_acc=0.0f;
    int lg=3;if(npc_take_item(n,leaf,WORKER_HAUL,&lg)!=WORKER_HAUL)return;
    int out=out0;
    int variant=0;
    if(n.farming_skill>=6.4f){
        int extra=(out==57?16:(out==54||out==58?28:0));
        variant=local_style_variant(out,extra);
        if(extra&&variant){
            bool made=false;
            if(n.known_style<0&&!settlements_->style_known(variant)&&chests_->find_with(n.x,n.y,extra,1,140.0f)>=0&&(std::rand()%100)<25){
                int g=3;int ci=chests_->find_with(n.x,n.y,extra,1,140.0f);
                if(ci>=0&&chests_->take(ci,extra,1,g)>0){n.known_style=variant;settlements_->learn_style(n.food_si,variant);made=true;}
            }
            if(!made&&n.known_style==variant){
                int ci=chests_->find_with(n.x,n.y,extra,1,140.0f);int g=3;
                if(ci>=0&&chests_->take(ci,extra,1,g)>0)made=true;
            }
            if(made)out=variant;
        }
    }
    if(out!=out0&&npc_room_for(n,out)<WORKER_HAUL)out=out0;
    int hands=leaf_grade(n.farming_skill);int og=quality_clamp((int)std::llround((hands+lg)/2.0));
    add_npc_item(n,out,WORKER_HAUL,og);
    if(ship_)ship_->unlock_item(out);
    n.farming_skill=std::min(8.0f,n.farming_skill+0.05f*(float)(WORKER_HAUL/10));
}
void NpcSystem::work_brewer(Npc&n,int idx,float dt){
    if(!workbenches_||!chests_)return;
    if(n.bench_idx<0||workbenches_->owner_of(n.bench_idx)!=idx)n.bench_idx=workbenches_->claim(2,idx,n.x,n.y);
    if(n.bench_idx<0)return;
    float bx,by;if(!workbenches_->bench_pos(n.bench_idx,bx,by)){n.bench_idx=-1;return;}
    int out_count=0;for(int i=0;i<16;i++)if(n.inv_count[i]>0&&npc_is_drink(n.inv[i]))out_count+=n.inv_count[i];
    if(out_count>=WORKER_HAUL&&!n.hauling){n.hauling=true;if(std::getenv("BP_TRACE"))fprintf(stderr,"HAUL brewer camp=%d drinks=%d\n",n.food_si,out_count);}
    if(n.hauling&&out_count>0){
        if(deposit_finished(n,chests_,dt,false))return;
        // No proper product chest/room: keep the drinks and keep working
        // another batch until the inventory is full.
    }
    if(out_count==0)n.hauling=false;
    // One batch = 300 units of one mash -> 300 drinks (same 5->5 ratio).
    int mash=0,have=0;
    for(int id:MASH_ITEMS){
        int h=npc_item_count(n,id);
        if(h>=WORKER_HAUL){mash=id;have=h;break;}
        int need=WORKER_HAUL-h;
        if(chests_->find_with(n.x,n.y,id,need,2500.0f)>=0){mash=id;have=h;break;}
    }
    if(!mash){walk_to(n,bx,by,26.0f,dt);return;}
    int out0=brew_product_for(mash);
    if(!out0){walk_to(n,bx,by,26.0f,dt);return;}
    if(npc_room_for(n,out0)+have<WORKER_HAUL){walk_to(n,bx,by,26.0f,dt);return;}
    if(have<WORKER_HAUL){
        if(npc_room_for(n,mash)<WORKER_HAUL-have){walk_to(n,bx,by,26.0f,dt);return;}
        if(chest_fetch(n,chests_,mash,WORKER_HAUL,dt))return;
        return;
    }
    if(walk_to(n,bx,by,26.0f,dt))return;
    n.produce_acc+=dt;
    const float batch_time=4.0f;
    if(n.produce_acc<batch_time)return;
    n.produce_acc=0.0f;
    int mg=3;if(npc_take_item(n,mash,WORKER_HAUL,&mg)!=WORKER_HAUL)return;
    int out=out0;
    int variant=0;
    if(n.farming_skill>=6.4f){
        int extra=0;
        if(out==59){extra=(mash==40?0:0);}
        // The base beer styles are keyed by the extra in a chest.  Try them
        // in the Python order: hardberries, bananas, honey, cocoa.
        int candidates[4][2]={{0,0},{0,0},{0,0},{0,0}};
        if(out==59){candidates[0][0]=18;candidates[0][1]=69;candidates[1][0]=5;candidates[1][1]=71;candidates[2][0]=28;candidates[2][1]=72;candidates[3][0]=6;candidates[3][1]=73;}
        else if(out==61){candidates[0][0]=18;candidates[0][1]=70;}
        else if(out==64){candidates[0][0]=29;candidates[0][1]=81;candidates[1][0]=30;candidates[1][1]=82;}
        for(int i=0;i<4;i++)if(candidates[i][0]&&chests_->find_with(n.x,n.y,candidates[i][0],1,140.0f)>=0){extra=candidates[i][0];variant=candidates[i][1];break;}
        if(extra&&variant){
            bool made=false;
            if(n.known_style<0&&!settlements_->style_known(variant)&&(std::rand()%100)<25){
                int g=3;int ci=chests_->find_with(n.x,n.y,extra,1,140.0f);
                if(ci>=0&&chests_->take(ci,extra,1,g)>0){n.known_style=variant;settlements_->learn_style(n.food_si,variant);made=true;}
            }
            if(!made&&n.known_style==variant){
                int ci=chests_->find_with(n.x,n.y,extra,1,140.0f);int g=3;
                if(ci>=0&&chests_->take(ci,extra,1,g)>0)made=true;
            }
            if(made)out=variant;
        }
    }
    if(out!=out0&&npc_room_for(n,out)<WORKER_HAUL)out=out0;
    int hands=leaf_grade(n.farming_skill);int og=quality_clamp((int)std::llround((hands+mg)/2.0));
    add_npc_item(n,out,WORKER_HAUL,og);
    if(ship_)ship_->unlock_item(out);
    n.farming_skill=std::min(8.0f,n.farming_skill+0.025f*(float)(WORKER_HAUL/5));
}
static bool delivery_move_to(NpcSystem::Npc&n,float tx,float ty,float stop,float dt){
    float dx=tx-n.x,dy=ty-n.y,d=std::sqrt(dx*dx+dy*dy);
    if(d<=stop)return false;
    npc_move_toward(n,tx,ty,stop,520.0f,dt);
    return std::hypot(tx-n.x,ty-n.y)>stop+0.35f;
}
void NpcSystem::work_delivery(Npc&n,int idx,float dt){
    if(!delivery_||!chests_||!horses_||!ship_||!settlements_)return;
    Settlement*home=settlements_->get_mut(n.food_si);if(!home)return;
    float radius=delivery_->source_radius(n.food_si);
    auto sync_horse=[&](){
        if(n.delivery_horse>=0&&n.delivery_horse<(int)1e9)
            horses_->move_delivery_horse(n.delivery_horse,n.x,n.y,std::atan2(n.fy,n.fx));
    };
    auto clear_trip=[&](){
        if(n.delivery_horse>=0)horses_->release_delivery_horse(n.delivery_horse);
        n.delivery_horse=-1;n.delivery_orders.clear();n.delivery_counts.clear();
        n.delivery_phase=0;n.delivery_cash=0;
    };
    if(n.delivery_phase==0){
        std::vector<int> ids=delivery_->claim_trip(idx,n.food_si);
        if(ids.empty()){delivery_move_to(n,home->x,home->y,80.0f,dt);return;}
        // An order can only leave while an adult horse is free and hitched in
        // the deliveryman's own settlement.
        int h=horses_->reserve_hitched_for_delivery(home->x,home->y,radius,idx);
        if(h<0){delivery_->release_trip(ids,4.0f);delivery_move_to(n,home->x,home->y,80.0f,dt);return;}
        // Do not start a doomed trip if the source has no goods at all or the
        // destination settlement has no Deliveries chest.
        bool valid=true;
        for(int id:ids){
            const DeliveryOrder*o=delivery_->by_id(id);if(!o){valid=false;break;}
            if(delivery_->count_in_source(n.food_si,o->item)<=0){valid=false;break;}
            if(o->to>=0&&delivery_->delivery_chest_at(o->to)<0){valid=false;break;}
        }
        if(!valid){horses_->release_delivery_horse(h);delivery_->release_trip(ids,15.0f);delivery_move_to(n,home->x,home->y,80.0f,dt);return;}
        n.delivery_orders=ids;n.delivery_counts.assign(ids.size(),0);n.delivery_horse=h;
        n.delivery_phase=1;n.delivery_cash=0;
    }
    if(n.delivery_orders.empty()){clear_trip();return;}
    sync_horse();
    if(n.delivery_phase==1){
        bool any_missing=false;
        for(size_t k=0;k<n.delivery_orders.size();k++){
            if(n.delivery_counts[k]>0)continue;
            const DeliveryOrder*o=delivery_->by_id(n.delivery_orders[k]);
            if(!o||!o->active){any_missing=true;break;}
            int ci=chests_->find_with_radius(home->x,home->y,radius,o->item,1);
            if(ci<0){any_missing=true;break;}
            ChestEntity*c=chests_->get(ci);if(!c){any_missing=true;break;}
            float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;
            if(delivery_move_to(n,cx,cy,22.0f,dt)){sync_horse();return;}
            int available=chests_->count_of(ci,o->item);
            int want=o->amount<0?100:std::min(100,o->amount);
            int take=std::min(want,available);
            if(take<=0){any_missing=true;break;}
            int grade=3;int got=chests_->take(ci,o->item,take,grade);
            if(got<=0){any_missing=true;break;}
            add_npc_item(n,o->item,got,grade);
            n.delivery_counts[k]=got;
        }
        if(any_missing){
            std::vector<int> failed=n.delivery_orders;
            clear_trip();delivery_->release_trip(failed,20.0f);return;
        }
        n.delivery_phase=2;
    }
    if(n.delivery_phase==2){
        const DeliveryOrder*first=delivery_->by_id(n.delivery_orders[0]);
        if(!first){clear_trip();return;}
        if(first->to<0){
            if(delivery_move_to(n,ship_->anchor_x(),ship_->anchor_y(),240.0f,dt)){sync_horse();return;}
            int cash=0;
            for(size_t k=0;k<n.delivery_orders.size();k++){
                const DeliveryOrder*o=delivery_->by_id(n.delivery_orders[k]);if(!o)continue;
                int count=n.delivery_counts[k];if(count<=0)continue;
                int grade=3;int got=npc_take_item(n,o->item,count,&grade);
                if(got<=0)continue;
                double unit=ship_->per_ten(o->item)/10.0;
                cash+=(int)std::llround(unit*got*0.80*(1.0+0.05*(grade-4)));
            }
            n.delivery_cash+=cash;
            delivery_->complete_trip(n.delivery_orders);
            n.delivery_phase=3;
        }else{
            int ci=delivery_->delivery_chest_at(first->to);
            if(ci<0){std::vector<int> failed=n.delivery_orders;clear_trip();delivery_->release_trip(failed,20.0f);return;}
            ChestEntity*c=chests_->get(ci);if(!c){clear_trip();return;}
            float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;
            if(delivery_move_to(n,cx,cy,22.0f,dt)){sync_horse();return;}
            bool all=true;
            for(size_t k=0;k<n.delivery_orders.size();k++){
                const DeliveryOrder*o=delivery_->by_id(n.delivery_orders[k]);if(!o)continue;
                int count=n.delivery_counts[k];if(count<=0)continue;
                int grade=3;int got=chests_->add(ci,o->item,count,grade);
                if(got>0){npc_take_item(n,o->item,got);n.delivery_counts[k]-=got;}
                if(n.delivery_counts[k]>0)all=false;
            }
            if(!all){sync_horse();return;}
            delivery_->complete_trip(n.delivery_orders);
            n.delivery_phase=3;
        }
    }
    if(n.delivery_phase==3){
        if(delivery_move_to(n,home->x,home->y,70.0f,dt)){sync_horse();return;}
        if(n.delivery_cash>0){
            int ci=delivery_->delivery_chest_at(n.food_si);
            if(ci>=0){int got=chests_->add(ci,DELIVERY_ITEM_COIN,n.delivery_cash,-1);n.delivery_cash-=got;}
        }
        if(n.delivery_cash<=0)clear_trip();
    }
}
bool NpcSystem::craft_bench_errand(Npc&n,int job,int idx,float dt){
    if(job==2){work_artisan(n,idx,dt);return true;}
    if(job==6){work_brewer(n,idx,dt);return true;}
    return false;
}
static void npc_col_info(BlockWorld*b,int bx,int by,float z,float&sup,bool&blk){
    sup=0.0f;blk=false;if(!b)return;
    for(int bz=0;bz<=24;bz++){
        if(!b->occupied(bx,by,bz))continue;
        float bo=bz*32.0f,to=bo+32.0f;
        if(to<=z+32.01f){if(to>sup)sup=to;}
        else if(bo<z+58.0f&&to>z+32.0f)blk=true;
    }
}
void NpcSystem::update(float frame_dt,float px,float py,float yaw,float pitch){
    static const bool nonav=std::getenv("BP_NONAV")!=nullptr;
    auto _upd0=std::chrono::steady_clock::now();
    static double _upd_acc=0.0;static int _upd_n=0;
    if(clock_<prev_clock_-1.0f)settlement_horses_daily();
    prev_clock_=clock_;
    chat_timer=std::max(0.0f,chat_timer-frame_dt);
    bool night=clock_>=600.0f;
    bool redistribute=clock_>=480.0f&&clock_<600.0f;
    int wall_nsc=settlements_?settlements_->count():0;
    std::vector<int> wall_builder(wall_nsc,-1);
    if(settlements_&&workbenches_&&chests_){
        for(int si=0;si<wall_nsc;si++){
            Settlement*sm=settlements_->get_mut(si);if(!sm)continue;
            bool hasMarkedHouse=false;for(auto&hh:sm->houses)if(hh.demolish){hasMarkedHouse=true;break;}
            if(sm->wall_orders.empty()&&sm->wall_demolish.empty()&&sm->house_orders.empty()&&!hasMarkedHouse)continue;
            int b=-1;
            for(size_t i=0;i<list_.size();i++){auto&q=list_[i];if(q.health>0&&q.home_settlement==si&&q.role==0&&!q.musician&&!q.dancer&&q.job==-1){b=(int)i;break;}}
            if(b<0)for(size_t i=0;i<list_.size();i++){auto&q=list_[i];if(q.health>0&&q.home_settlement==si&&q.role==0&&q.job==0){b=(int)i;break;}}
            // Production jobs must never starve construction: if every worker
            // has a specialist job, one of them temporarily handles building
            // orders first and returns to their job when construction is done.
            if(b<0)for(size_t i=0;i<list_.size();i++){auto&q=list_[i];if(q.health>0&&q.home_settlement==si&&q.role==0&&!q.musician&&!q.dancer){b=(int)i;break;}}
            wall_builder[si]=b;
        }
    }
    for(size_t pi=0;pi<detached_parts_.size();){
        auto &p=detached_parts_[pi];
        p.age+=frame_dt;
        if(p.age>60.0f){detached_parts_.erase(detached_parts_.begin()+pi);continue;}
        if(!p.landed){
            p.vz-=520.0f*frame_dt;
            p.x+=p.vx*frame_dt;p.y+=p.vy*frame_dt;p.z+=p.vz*frame_dt;
            p.yaw+=p.spin*frame_dt;
            bp_clamp_inland(p.x,p.y,(int)seed_,20.0f);
            if(p.z<=p.land_z){
                p.z=p.land_z;
                if(p.vz<-90.0f){p.vz=-p.vz*0.40f;p.vx*=0.50f;p.vy*=0.50f;p.spin*=0.40f;}
                else{p.vx=p.vy=p.vz=p.spin=0.0f;p.landed=true;}
            }
        }
        pi++;
    }
    // Rebuild bed occupancy from persistent claims, then sleeping assignments.
    if(settlements_){
        for(int si=0;si<settlements_->count();si++){
            Settlement*sm=settlements_->get_mut(si);if(!sm)continue;
            for(auto&b:sm->beds)b.occupied=false;
        }
        for(auto&q:list_){
            if(q.bed_claim<0)continue;
            if(q.home_settlement<0||q.home_settlement>=settlements_->count())continue;
            Settlement*sm=settlements_->get_mut(q.home_settlement);
            if(sm&&q.bed_claim<(int)sm->beds.size())sm->beds[q.bed_claim].occupied=true;
        }
    }
    int far_budget=64;
    for(size_t ni=0;ni<list_.size();++ni){
        auto &n=list_[ni];int idx=(int)ni;
        float dt=frame_dt;
        // Distant NPCs (outside the player's camp neighbourhood) simulate at
        // ~2 Hz with accumulated dt; cap catch-up count and dt so the far
        // world never produces a single-frame simulation spike.
        {
            float ddx=n.x-px,ddy=n.y-py;
            if(ddx*ddx+ddy*ddy>2600.0f*2600.0f){
                n.defer_dt+=frame_dt;
                if(n.defer_dt<0.5f)continue;
                if(!n.template_unit){if(far_budget<=0)continue;far_budget--;}
                dt=std::min(n.defer_dt,0.6f);n.defer_dt=0.0f;
            } else n.defer_dt=0.0f;
        }
        n.phase+=dt*5.0f;
        n.attack_anim=std::max(0.0f,n.attack_anim-dt);
        n.block_recover=std::max(0.0f,n.block_recover-dt);
        n.stagger=std::max(0.0f,n.stagger-dt);
        n.dodge_t=std::max(0.0f,n.dodge_t-dt);
        n.dodge_cd=std::max(0.0f,n.dodge_cd-dt);
        if(n.regrow_t>0.0f){n.regrow_t=std::max(0.0f,n.regrow_t-dt);if(n.regrow_t<=0.0f)n.regrow_mask=0;}
        int lost=npc_parts_lost(n);
        if(lost>0){
            if(n.head_bleed_max<=0.0f)n.head_bleed_max=std::max(n.health,n.musket?147.5f:100.0f);
            n.blood_t+=dt;
            n.health-=0.05f*n.head_bleed_max*(float)lost*dt;
        }
        if(n.headless){}
        {float bt=n.blocking?1.0f:0.0f;n.block_anim+=(bt-n.block_anim)*std::min(1.0f,dt*12.0f);}
        n.blocking=false;
        if(n.dancer){
            if(n.on_deck)continue; // intro update drives deck dance/bottles
            n.passive_static=false;n.sleeping=false;n.walking=false;
            n.hurt=std::max(0.0f,n.hurt-dt);n.attack_cd=0.0f;n.speed=0.0f;
            n.tx=n.x;n.ty=n.y;n.prev_x=n.x;n.prev_y=n.y;n.prev_ok=true;
            float ddx=px-n.x,ddy=py-n.y,dd=std::hypot(ddx,ddy);
            if(dt>0.0f&&dd>4.0f&&dd<1400.0f){
                float wx=ddx/dd,wy=ddy/dd;
                float cl=std::hypot(n.dfx,n.dfy);if(cl<1e-4f){n.dfx=wx;n.dfy=wy;}
                float kk=std::min(1.0f,dt*2.6f);
                n.dfx+=(wx-n.dfx)*kk;n.dfy+=(wy-n.dfy)*kk;
                float nl=std::hypot(n.dfx,n.dfy);if(nl>1e-4f){n.dfx/=nl;n.dfy/=nl;}
                n.fx=n.dfx;n.fy=n.dfy;
            }
            // The dance/bottle party only happens on the ship; once off the
            // deck the dancers idle in place.
            n.party_time=0.0f;
            continue;
        }
        if(n.musician){
            n.passive_static=false;n.sleeping=false;n.walking=false;
            n.hurt=std::max(0.0f,n.hurt-dt);n.attack_cd=0.0f;n.speed=0.0f;
            n.tx=n.x;n.ty=n.y;n.prev_x=n.x;n.prev_y=n.y;n.prev_ok=true;
            float mdx=px-n.x,mdy=py-n.y,ml=std::hypot(mdx,mdy);
            if(dt>0.0f&&ml>4.0f&&ml<1400.0f){
                float wx=mdx/ml,wy=mdy/ml;
                float cl=std::hypot(n.dfx,n.dfy);if(cl<1e-4f){n.dfx=wx;n.dfy=wy;}
                float kk=std::min(1.0f,dt*2.6f);
                n.dfx+=(wx-n.dfx)*kk;n.dfy+=(wy-n.dfy)*kk;
                float nl=std::hypot(n.dfx,n.dfy);if(nl>1e-4f){n.dfx/=nl;n.dfy/=nl;}
                n.fx=n.dfx;n.fy=n.dfy;
            }
            if(n.music_playing){
                n.guitar_anim=std::min(1.0f,n.guitar_anim+dt/1.15f);
                n.music_time+=dt;
            }else{
                n.guitar_anim=std::max(0.0f,n.guitar_anim-dt/0.55f);
                n.music_time=0.0f;
            }
            continue;
        }
        if(n.passive_static||n.name.rfind("PASSIVE VILLAGER",0)==0){
            n.passive_static=true;
            n.sleeping=false;n.walking=false;n.hurt=std::max(0.0f,n.hurt-dt);n.attack_cd=0.0f;
            n.heal_cd=std::max(0.0f,n.heal_cd-dt);
            if(n.heal_cd<=0.0f&&npc_parts_lost(n)<6){
                for(auto &o:list_){
                    if(&o==&n||!o.passive_static||o.health<=0.0f)continue;
                    if(npc_parts_lost(o)<=0||npc_parts_lost(n)>npc_parts_lost(o))continue;
                    if(std::hypot(o.x-n.x,o.y-n.y)>1600.0f)continue;
                    HealGrenade g;
                    g.sx=n.x;g.sy=n.y;g.sz=n.z+46.0f;g.tx=o.x;g.ty=o.y;
                    g.dur=1.10f;g.faction=0;g.kind=0;g.t=0.0f;
                    heal_grenades_.push_back(g);
                    n.heal_cd=3.0f;n.attack_anim=0.36f;
                    if(std::getenv("BP_TRACE"))fprintf(stderr,"PASSIVE HEAL %s -> %s\n",n.name.c_str(),o.name.c_str());
                    break;
                }
            }
            continue;
        }
        // Ground/blocks: stand on the block under the feet; walls are solid
        // and blocked by the grid pathfinder (doors are simply gaps).
        bool houseClimb= n.house_climb;
        n.house_climb=false;
        if(!houseClimb&&!nonav&&(blocks_||g_npc_wb)){
            float oldx=n.prev_x,oldy=n.prev_y;bool hadPrev=n.prev_ok;
            n.nav_probe_cd-=dt;
            if(n.nav_probe_cd<=0.0f){
                n.nav_probe_cd=0.5f;
                n.nav_near=blocks_&&blocks_->has_blocks_near((int)std::floor(n.x/32.0f),(int)std::floor(n.y/32.0f));
            }
            if(g_npc_prof){auto _us0=std::chrono::steady_clock::now();npc_unstick(n);g_prof_unstick_ms+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-_us0).count();g_prof_unsticks++;}
            else npc_unstick(n);
            if(!hadPrev){n.prev_x=n.x;n.prev_y=n.y;n.prev_ok=true;}
            float md=hadPrev?std::hypot(n.x-oldx,n.y-oldy):0.0f;
            n.walking=(md>0.02f&&md<80.0f);
            if(n.walking){n.walk_phase=std::fmod(n.walk_phase+md*0.22f,6.2831853f);}
            n.prev_x=n.x;n.prev_y=n.y;
        } else {
            if(!n.prev_ok){n.prev_x=n.x;n.prev_y=n.y;n.prev_ok=true;}
            float md=std::hypot(n.x-n.prev_x,n.y-n.prev_y);
            n.walking=(md>0.02f&&md<80.0f);
            if(n.walking){n.walk_phase=std::fmod(n.walk_phase+md*0.22f,6.2831853f);}
            n.prev_x=n.x;n.prev_y=n.y;
        }
        if(n.template_unit){
            const Settlement*ts=settlements_?settlements_->get(n.home_settlement):nullptr;
            if(!ts)continue;
            n.sleeping=false;
            n.hurt=std::max(0.0f,n.hurt-dt);
            n.attack_cd=std::max(0.0f,n.attack_cd-dt);
            n.heal_cd=std::max(0.0f,n.heal_cd-dt);
            if(n.template_posture==1){
                if(!n.template_arrived){
                    float dx=n.post_x-n.x,dy=n.post_y-n.y,d=std::hypot(dx,dy);
                    if(d<=7.0f){
                        n.template_arrived=true;n.x=n.post_x;n.y=n.post_y;n.tx=n.post_x;n.ty=n.post_y;
                        n.fx=n.dfx=n.post_fx;n.fy=n.dfy=n.post_fy;n.walking=false;
                        if(std::getenv("BP_TRACE"))fprintf(stderr,"TEAM POST camp=%d %s slot=%d at %.0f,%.0f\n",n.home_settlement,n.name.c_str(),n.template_slot,n.x,n.y);
                    }else{
                        npc_move_toward(n,n.post_x,n.post_y,1.5f,n.speed*1.45f,dt);
                    }
                }else{
                    float dx=n.post_x-n.x,dy=n.post_y-n.y,d=std::hypot(dx,dy);
                    if(d>8.0f)npc_move_toward(n,n.post_x,n.post_y,1.5f,n.speed,dt);
                    else{n.fx=n.dfx=n.post_fx;n.fy=n.dfy=n.post_fy;}
                }
                continue;
            }
            int owner=npc_state_owner(*settlements_,n.x,n.y);
            bool insideWalls=in_settlement_walls(n.home_settlement,n.x,n.y,24.0f);
            if(!n.template_arrived){
                float dx=n.post_x-n.x,dy=n.post_y-n.y,d=std::hypot(dx,dy);
                if(owner==n.home_settlement&&!insideWalls&&d<=28.0f){
                    n.template_arrived=true;n.roam_timer=0.0f;
                    if(std::getenv("BP_TRACE"))fprintf(stderr,"TEAM ENTER STATE camp=%d %s slot=%d at %.0f,%.0f\n",n.home_settlement,n.name.c_str(),n.template_slot,n.x,n.y);
                }else{
                    npc_move_toward(n,n.post_x,n.post_y,10.0f,n.speed*1.45f,dt);
                    continue;
                }
            }
            if(owner!=n.home_settlement){
                n.roam_timer=0.0f;
                npc_move_toward(n,n.post_x,n.post_y,20.0f,n.speed*1.2f,dt);
                continue;
            }
            if(insideWalls){
                n.roam_timer=0.0f;
                float dx=n.x-ts->x,dy=n.y-ts->y,d=std::hypot(dx,dy);
                if(d<1.0f){dx=n.post_fx;dy=n.post_fy;d=1.0f;}
                float outR=settlement_wall_extent(n.home_settlement,dx/d,dy/d)+480.0f;
                float ox=ts->x+dx/d*outR,oy=ts->y+dy/d*outR;
                if(in_settlement_walls(n.home_settlement,ox,oy,40.0f)||!npc_pos_on_land(ox,oy)){ox=n.post_x;oy=n.post_y;}
                npc_move_toward(n,ox,oy,4.0f,n.speed*1.15f,dt);
                continue;
            }
            n.roam_timer-=dt;
            float rdx=n.roam_x-n.x,rdy=n.roam_y-n.y,rd=std::hypot(rdx,rdy);
            if(rd<26.0f)n.roam_timer=0.0f;
            if(n.roam_timer<=0.0f||rd<26.0f){
                bool found=false;float rtx=0,rty=0;
                for(int tries=0;tries<48;tries++){
                    float ang=frand()*6.2831853f;
                    float rad=std::max(500.0f,ts->ring*32.0f*0.9f)+frand()*3600.0f;
                    rtx=ts->x+std::cos(ang)*rad;rty=ts->y+std::sin(ang)*rad;
                    if(std::fabs(rtx)>BP_WORLD_HALF-1200.0f||std::fabs(rty)>BP_WORLD_HALF-1200.0f)continue;
                    if(!npc_pos_on_land(rtx,rty))continue;
                    if(npc_state_owner(*settlements_,rtx,rty)!=n.home_settlement)continue;
                    if(in_settlement_walls(n.home_settlement,rtx,rty,90.0f))continue;
                    found=true;break;
                }
                if(found){n.roam_x=rtx;n.roam_y=rty;n.roam_timer=5.0f+frand()*9.0f;}
                else{n.roam_timer=1.2f;n.roam_x=n.post_x;n.roam_y=n.post_y;}
            }
            if(std::hypot(n.roam_x-n.x,n.roam_y-n.y)>18.0f){
                npc_move_toward(n,n.roam_x,n.roam_y,4.0f,n.speed*0.58f,dt);
                if(npc_state_owner(*settlements_,n.x,n.y)!=n.home_settlement||in_settlement_walls(n.home_settlement,n.x,n.y,24.0f)){
                    n.roam_timer=0.0f;
                    npc_move_toward(n,n.post_x,n.post_y,12.0f,n.speed*1.15f,dt);
                }
            }
            n.tx=n.roam_x;n.ty=n.roam_y;
            continue;
        }
        // Workers run away when attacked (player or an enemy soldier storming
        // the camp) instead of standing in the field.
        if(n.role==0&&n.hurt>0.05f){
            float thx=0,thy=0,bd=1.0e30f;bool threat=false;
            for(auto&q:list_){
                if(&q==&n||q.health<=0||q.role<=0)continue;
                if(q.attack_target!=n.home_settlement)continue;
                float dd=std::hypot(q.x-n.x,q.y-n.y);
                if(dd<bd){bd=dd;thx=q.x;thy=q.y;threat=true;}
            }
            if(!threat&&settlements_&&player_attack_faction_>0){
                const Settlement*hs=settlements_->get(n.home_settlement);
                if(hs&&hs->faction==player_attack_faction_){
                    float dd=std::hypot(px-n.x,py-n.y);
                    if(dd<1200.0f){thx=px;thy=py;threat=true;}
                }
            }
            if(threat){
                float dx=n.x-thx,dy=n.y-thy,d=std::hypot(dx,dy);
                if(d<1.0f){dx=std::cos(n.phase);dy=std::sin(n.phase);d=1.0f;}
                float st=n.speed*0.9f*dt;
                npc_move_toward(n,n.x+dx/d*800.0f,n.y+dy/d*800.0f,0.0f,n.speed*0.9f,dt);
                n.sleeping=false;
                continue;
            }
        }
        if(night){
            // Soldiers on a campaign (marching to an enemy settlement) stay in
            // the field instead of walking back to their bed every night.
            if(n.attack_target>=0){
                n.speed=220.0f*(0.75f+0.75f*n.movement_skill);
                n.hurt=std::max(0.0f,n.hurt-dt);
                n.attack_cd=std::max(0.0f,n.attack_cd-dt);
                if(n.hunger>=50.0f&&take_any_food(n))n.hunger=std::max(0.0f,n.hunger-50.0f);
                else if(n.hunger>70.0f)n.hunger=70.0f;   // forage on campaign
                continue;
            }
            Settlement* bsm=(settlements_&&n.home_settlement>=0&&n.home_settlement<settlements_->count())?settlements_->get_mut(n.home_settlement):nullptr;
            bool hasBed=false;
            if(bsm){
                if(n.bed_claim>=0&&n.bed_claim<(int)bsm->beds.size()){
                    auto&b=bsm->beds[n.bed_claim];b.occupied=true;
                    n.bed_x=b.x;n.bed_y=b.y;n.sleep_ground=false;hasBed=true;
                    n.bed_has=true;n.bed_axis_x=b.axis_x;n.bed_mesh=b.has_mesh;n.bed_top_z=b.top_z;n.bed_z=b.z;n.bed_pillow=b.has_mesh?3.3f:2.3f;
                }else{
                    n.bed_claim=-1;
                    int best=-1;float bd=1e30f;
                    for(int bi=0;bi<(int)bsm->beds.size();bi++){
                        auto&b=bsm->beds[bi];if(b.occupied)continue;
                        float dd=std::hypot(b.x-n.x,b.y-n.y);
                        if(dd<bd){bd=dd;best=bi;}
                    }
                    if(best>=0){
                        n.bed_claim=best;auto&b=bsm->beds[best];b.occupied=true;
                        n.bed_x=b.x;n.bed_y=b.y;n.sleep_ground=false;hasBed=true;
                        n.bed_has=true;n.bed_axis_x=b.axis_x;n.bed_mesh=b.has_mesh;n.bed_top_z=b.top_z;n.bed_z=b.z;n.bed_pillow=b.has_mesh?3.3f:2.3f;
                    }
                }
            }
            if(hasBed){
                float dx=n.bed_x-n.x,dy=n.bed_y-n.y,d=std::sqrt(dx*dx+dy*dy);
                if(d>3.0f){npc_move_toward(n,n.bed_x,n.bed_y,0.0f,n.speed*0.7f,dt);n.sleeping=false;}
                else{n.x=n.bed_x;n.y=n.bed_y;n.sleeping=true;}
            }else{
                // Too few beds: sleep on the ground around the camp.
                n.sleep_ground=true;n.bed_has=false;n.bed_axis_x=false;n.bed_mesh=false;n.bed_top_z=0.0f;n.bed_z=0.0f;n.bed_pillow=0.0f;
                float a=2.39996f*(float)(ni%17)+0.7f;
                float gr=std::max(90.0f,n.home_r*0.9f)+25.0f+12.0f*(float)(ni%5);
                float gx=n.home_x+std::cos(a)*gr,gy=n.home_y+std::sin(a)*gr;
                bp_clamp_inland(gx,gy,(int)seed_,60.0f);
                n.bed_x=gx;n.bed_y=gy;
                float d=std::hypot(gx-n.x,gy-n.y);
                if(d>4.0f){npc_move_toward(n,gx,gy,0.0f,n.speed*0.7f,dt);n.sleeping=false;}
                else{n.x=gx;n.y=gy;n.sleeping=true;}
            }
            continue;
        }
        n.sleeping=false;
        n.speed=220.0f*(0.75f+0.75f*n.movement_skill);
        n.hurt=std::max(0.0f,n.hurt-dt);
        n.attack_cd=std::max(0.0f,n.attack_cd-dt);
        n.hunger=std::min(130.0f,n.hunger+dt*0.35f);
        n.work_timer=std::max(0.0f,n.work_timer-dt);
        // Every worker (farmers, artisans, brewers, loggers, couriers,
        // researchers, commanders, scouts, deliverymen) keeps working through
        // the evening too; the old redistribution break is gone.  Workers
        // only stop to eat (chest_eat below), sleep at night, or run when hurt.
        if(n.role>0&&n.attack_target>=0){
            // Attacking soldiers eat from their pack only; they never abandon
            // the assault to walk back to a camp food chest.  When the pack is
            // empty they forage on the march instead of starving.
            if(n.hunger>=50.0f&&take_any_food(n))n.hunger=std::max(0.0f,n.hunger-50.0f);
            else if(n.hunger>70.0f)n.hunger=70.0f;
        } else if(chest_eat(n,chests_,dt))continue;
        // Musket soldiers top up at the camp ammo chest below 30 rounds (the
        // courier keeps it stocked from the faction ship).
        if(n.musket&&n.ammo<30&&n.attack_target<0){
            int ci=chests_?chests_->find_with(n.x,n.y,ITEM_AMMO,1,2500.0f):-1;
            if(ci>=0){
                const ChestEntity*c=chests_->get(ci);
                if(c){
                    float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;
                    if(walk_to(n,cx,cy,24.0f,dt))continue;
                    int g=3;int got=chests_->take(ci,ITEM_AMMO,100-n.ammo,g);
                    n.ammo+=got;
                }
            } else {
                float ax=ship_ax(n.home_settlement),ay=ship_ay(n.home_settlement);
                if(ax==0.0f&&ay==0.0f&&settlements_){
                    const Settlement*hs=settlements_->get(n.home_settlement);
                    if(hs){
                        settlement_ship_anchor(hs->x,hs->y,(int)seed_,ax,ay);
                        if(n.home_settlement>=0&&n.home_settlement<(int)ship_ax_.size()){ship_ax_[n.home_settlement]=ax;ship_ay_[n.home_settlement]=ay;}
                    }
                }
                float dd=std::hypot(ax-n.x,ay-n.y);
                if(dd<180.0f)n.ammo=100;
                else if(dd>0.0f)npc_move_toward(n,ax,ay,150.0f,n.speed*0.8f,dt);
            }
            continue;
        }
        Settlement* sm=settlements_?settlements_->get_mut(n.food_si):nullptr;
        bool faction_camp=false;
        if(settlements_&&n.home_settlement>=0&&n.home_settlement<settlements_->count()){
            const Settlement*fs=settlements_->get(n.home_settlement);faction_camp=fs&&fs->faction>0;
        }
        if((n.conquered||faction_camp)&&(n.job==2||n.job==6)){
            int want=n.job==2?1:2;
            bool has=workbenches_&&workbenches_->has_kind_near(n.home_x,n.home_y,want,1.0e9f);
            if(!has){
                n.chat_cd=std::max(0.0f,n.chat_cd-dt);
                float dx=px-n.x,dy=py-n.y,d=std::sqrt(dx*dx+dy*dy);
                if(d>80.0f&&d<1200.0f)npc_move_toward(n,px,py,60.0f,n.speed*0.8f,dt);
                if(n.chat_cd<=0.0f&&d<260.0f){
                    float cp=std::cos(pitch),sp=std::sin(pitch);float fwx=std::cos(yaw)*cp,fwy=std::sin(yaw)*cp;
                    float vx=(n.x-px)/std::max(1.0f,d),vy=(n.y-py)/std::max(1.0f,d);
                    if(fwx*vx+fwy*vy>0.88f){chat_text_=n.job==2?"I DON'T HAVE AN ARTISAN'S TABLE TO WORK ON.":"I DON'T HAVE A BREWER'S TABLE TO WORK ON.";chat_timer=6.0f;n.chat_cd=180.0f;}
                }
                continue;
            }
            craft_bench_errand(n,n.job,idx,dt);
            continue;
        }
        if((n.job==0||n.job==-1)&&n.home_settlement>=0&&n.home_settlement<wall_nsc&&wall_builder[n.home_settlement]==(int)idx){
            if(work_wall_orders(n,idx,n.home_settlement,dt))continue;
            if(work_house_orders(n,idx,n.home_settlement,dt))continue;
        }
        if(n.job==8){work_commander(n,idx,dt);continue;}
        if(n.job==3){work_researcher(n,idx,dt);continue;}
        if(n.job==7){work_rider(n,idx,dt);continue;}
        if(n.job==9){work_scout(n,idx,dt);continue;}
        if(n.job==1){work_logger(n,idx,dt);continue;}
        if(n.job==2){work_artisan(n,idx,dt);continue;}
        if(n.job==6){work_brewer(n,idx,dt);continue;}
        if(n.job==5){work_delivery(n,idx,dt);continue;}
        if(n.job!=0){continue;}
        if(sm){
            // Haul harvest surplus to the camp chests, then keep working the
            // fields (don't let chest trips replace field work).
            int cg=0,cf=0,cs=0,raw=0,leaf=0;
            for(int i=0;i<16;i++)if(n.inv_count[i]>0){
                int id=n.inv[i];
                if(npc_is_food(id))cf+=n.inv_count[i];
                else if(npc_is_seed(id))cs+=n.inv_count[i];
                else if(id==ITEM_WHEAT)raw+=n.inv_count[i];
                else if(npc_is_leaf(id)||npc_is_good(id)){if(npc_is_leaf(id))leaf+=n.inv_count[i];cg+=n.inv_count[i];}
            }
            if(leaf>=40||raw>=40||cg>=300||cf>=300||cs>=300){if(!n.hauling&&std::getenv("BP_TRACE")&&n.food_si>=152)fprintf(stderr,"HAUL farmer camp=%d goods=%d food=%d seeds=%d raw=%d leaf=%d\n",n.food_si,cg,cf,cs,raw,leaf);n.hauling=true;}
            if(n.hauling){
                if(chest_deposit_surplus(n,chests_,dt,200,200))continue;
                n.hauling=false;
            }
            // Farmers tend one tile at a time.  Pick a real task, walk to the
            // tile, then perform exactly one action; there is no remote
            // harvesting or replanting.
            int task_fi=-1,task_action=0;
            if(n.task_fi>=0){task_fi=n.task_fi;task_action=n.task_action;}
            else if(!n.fields.empty()){
                // Untilled ground first, then harvest, then plant — a freshly
                // designated field is tilled before anything else.
                for(int pass=0;pass<3&&task_fi<0;pass++){
                    for(size_t k=0;k<n.fields.size();k++){
                        int fi=n.fields[(n.next_field+(int)k)%n.fields.size()];
                        if(fi<0||fi>=(int)sm->fields.size())continue;
                        auto &f=sm->fields[fi];
                        if(!f.active||f.type==1)continue;
                        if(pass==0&&!f.tilled){task_fi=fi;task_action=3;n.task_action=3;break;}
                        if(pass==1&&f.tilled&&f.kind>=0&&f.age>=180.0f){task_fi=fi;task_action=1;n.task_action=1;break;}
                        if(pass==2&&f.tilled&&f.kind<0){task_fi=fi;task_action=2;n.task_action=2;break;}
                    }
                }
            }
            if(task_fi>=0){
                n.task_fi=task_fi;n.task_action=task_action;
                auto &f=sm->fields[task_fi];
                int seed_kind=(f.target_kind>=0?f.target_kind:(f.span==2?sm->food_kind:sm->leaf_kind));
                if(task_action==2){
                    // Planting needs a seed: fetch a batch from the camp seed
                    // chest before walking to the tile (no silent skips).
                    int sd=crop_seed_item(seed_kind);
                    if(sd&&npc_item_count(n,sd)<=0&&chests_&&chests_->find_with(n.x,n.y,sd,1,2500.0f)>=0){
                        chest_fetch(n,chests_,sd,20,dt);
                        continue;
                    }
                }
                float tx=f.tx*32.0f+16.0f,ty=f.ty*32.0f+16.0f;
                float dx=tx-n.x,dy=ty-n.y,d=std::sqrt(dx*dx+dy*dy);
                if(d>18.0f){
                    npc_move_toward(n,tx,ty,8.0f,n.speed*0.5f,dt);
                    continue;
                } else if(n.work_timer<=0.0f){
                    int target_kind=(f.target_kind>=0?f.target_kind:(f.span==2?sm->food_kind:sm->leaf_kind));
                    // Harvesting yields the crop that is physically in the ground;
                    // the designated target only decides what gets planted next.
                    int kind=(task_action==1&&f.kind>=0)?f.kind:target_kind;
                    if(task_action==2&&std::getenv("BP_TRACE"))fprintf(stderr,"FARMER PLANT camp=%d tile=%d,%d target_kind=%d plant_kind=%d\n",n.food_si,f.tx,f.ty,f.target_kind,kind);
                    if(task_action==1){
                        int leaf=crop_leaf_item(kind);int lg=leaf?leaf_grade(n.farming_skill):-1;
                        int yield=std::max(1,(int)std::round(2.0f*(1.0f+2.0f*n.farming_skill/8.0f)));
                        // Barren ground gives half the normal harvest.
                        GroundSample biome_gs;bp_ground_sample(n.x,n.y,(int)seed_,0,0,0,&biome_gs);
                        if(biome_gs.biome==9)yield=std::max(1,(int)std::round(yield*0.5f));
                        // Settlement strains advance ONLY on conquered soil, and
                        // ONLY the 2–3 targets chosen for that settlement/crop.
                        if(sm&&sm->conquered){
                            settlements_->advance_crop(n.food_si,kind);
                            yield=std::max(1,(int)std::round(yield*(1.0f+settlements_->crop_yield_bonus(n.food_si,kind))));
                            if(leaf)lg=settlements_->crop_quality_floor(n.food_si,kind,lg);
                        }
                        add_npc_item(n,crop_food_item(kind),yield);
                        if(kind==0)add_npc_item(n,ITEM_WHEAT,yield);
                        add_npc_item(n,leaf,yield,lg);
                        int seed_n=1+(int)(frand()*3.0f);
                        if(sm&&sm->conquered)seed_n+=std::max(0,(int)std::round(settlements_->crop_seed_bonus(n.food_si,kind)));
                        add_npc_item(n,crop_seed_item(kind),seed_n);
                        {int lvl=(int)n.farming_skill;float rate=(lvl<5?0.30f:0.01f);n.farming_skill=std::min(8.0f,n.farming_skill+rate);}
                        f.kind=-1;f.age=0.0f;
                        // The farmer immediately sows the designated crop on the
                        // tile he just harvested, from a real seed in his pack.
                        int want=(f.target_kind>=0?f.target_kind:(f.span==2?sm->food_kind:sm->leaf_kind));
                        int wseed=crop_seed_item(want);
                        if(wseed&&take_npc_item(n,wseed,1)){
                            f.kind=want;f.age=0.0f;
                            if(std::getenv("BP_TRACE"))fprintf(stderr,"FARMER SOW camp=%d tile=%d,%d kind=%d (designated=%d)\n",n.food_si,f.tx,f.ty,want,f.target_kind);
                        }
                    } else if(task_action==3){
                        f.tilled=true;
                    } else if(f.tilled){
                        int seed=crop_seed_item(kind);
                        if(seed&&npc_item_count(n,seed)<=0&&chests_&&chests_->find_with(n.x,n.y,seed,1,2500.0f)>=0){
                            // Out of seeds: walk to the camp seed chest and fetch
                            // a batch instead of silently skipping this tile.
                            chest_fetch(n,chests_,seed,20,dt);
                            return;
                        }
                        if(seed&&take_npc_item(n,seed,1)){f.kind=kind;f.age=0.0f;int lvl=(int)n.farming_skill;n.farming_skill=std::min(8.0f,n.farming_skill+(lvl<5?0.30f:0.01f));}
                    }
                    n.task_fi=-1;n.task_action=0;n.work_timer=0.45f;
                    for(size_t k=0;k<n.fields.size();k++)if(n.fields[k]==task_fi){n.next_field=(int)((k+1)%n.fields.size());break;}
                    int goods=0,food=0,seeds=0,raw=0,leaf=0;
                    for(int i=0;i<16;i++)if(n.inv_count[i]>0){
                        int id=n.inv[i];
                        if(npc_is_food(id))food+=n.inv_count[i];
                        else if(npc_is_seed(id))seeds+=n.inv_count[i];
                        else if(id==ITEM_WHEAT)raw+=n.inv_count[i];
                        else if(npc_is_leaf(id)||npc_is_good(id)){if(npc_is_leaf(id))leaf+=n.inv_count[i];goods+=n.inv_count[i];}
                    }
                    if(leaf>=40||raw>=40||goods>=300||food>=300||seeds>=300){if(!n.hauling&&std::getenv("BP_TRACE")&&n.food_si>=152)fprintf(stderr,"HAUL farmer camp=%d goods=%d food=%d seeds=%d raw=%d leaf=%d\n",n.food_si,goods,food,seeds,raw,leaf);n.hauling=true;}
                    if(n.hauling){
                        if(chest_deposit_surplus(n,chests_,dt,200,200))continue;
                        n.hauling=false;
                    }
                    continue;
                } else n.task_fi=task_fi;
            }
            if(n.hunger>=100.0f){
                if(std::getenv("BP_TRACE")&&n.health>0.0f){
                    int ci_near=chests_?chests_->find_food(n.x,n.y,2500.0f):-1;
                    int nchest=0,foodtot=0;
                    if(chests_)for(int k=0;k<chests_->count();k++){
                        const ChestEntity*c=chests_->get(k);if(!c)continue;
                        if(std::hypot((c->bx+.5f)*32.0f-n.x,(c->by+.5f)*32.0f-n.y)>2500.0f)continue;
                        nchest++;
                        for(int j=0;j<64;j++)if(c->ids[j]>0&&c->counts[j]>0&&npc_is_food(c->ids[j]))foodtot+=c->counts[j];
                    }
                    int invfood=0;for(int j=0;j<16;j++)if(n.inv_count[j]>0&&npc_is_food(n.inv[j]))invfood+=n.inv_count[j];
                    fprintf(stderr,"STARVE camp=%d fac=%d role=%d job=%d name=%s hunger=%.0f x=%.0f y=%.0f near=%d nchest=%d foodtot=%d invfood=%d fields=%d\n",n.home_settlement,sm?sm->faction:0,n.role,n.job,n.name.c_str(),n.hunger,n.x,n.y,ci_near,nchest,foodtot,invfood,(int)n.fields.size());
                }
                n.health=0.0f;
            }
        }
        // Farmers stay on their field all day: with nothing to harvest/plant
        // right now they walk from tile to tile of their assigned field instead
        // of wandering around the camp or idling.
        if(n.role==0&&n.job==0){
            if(sm&&!n.fields.empty()){
                size_t cnt=n.fields.size();
                for(size_t tries=0;tries<cnt;tries++){
                    int fi=n.fields[(n.next_field+(int)tries)%(int)cnt];
                    if(fi<0||fi>=(int)sm->fields.size())continue;
                    auto&f=sm->fields[fi];
                    if(!f.active||f.type==1)continue;
                    float tx=f.tx*32.0f+16.0f,ty=f.ty*32.0f+16.0f;
                    float dx=tx-n.x,dy=ty-n.y,d=std::hypot(dx,dy);
                    if(d>10.0f){
                        npc_move_toward(n,tx,ty,8.0f,n.speed*0.5f,dt);
                    } else if(n.work_timer<=0.0f){
                        n.next_field=(n.next_field+1)%(int)cnt;n.work_timer=0.35f;
                    }
                    break;
                }
            }
            continue;
        }
        if(n.role>0){
            // Idle soldiers march back to their home camp (recruited men spawn
            // next to the ship).
            if(n.attack_target<0&&n.stagger<=0.0f){
                float dx=n.home_x-n.x,dy=n.home_y-n.y,d=std::sqrt(dx*dx+dy*dy);
                if(d>n.home_r+40.0f){
                    npc_move_toward(n,n.home_x,n.home_y,n.home_r,n.speed*0.55f,dt);
                }
            }
            continue;
        }
        if(n.wait>0.0f){
            n.wait-=dt;
            if(n.wait<=0.0f)retarget(n,n.home_x,n.home_y,n.home_r);
            continue;
        }
        float dx=n.tx-n.x,dy=n.ty-n.y,d=std::sqrt(dx*dx+dy*dy);
        if(d<7.0f){n.wait=0.45f+frand()*1.1f;retarget(n,n.home_x,n.home_y,n.home_r);continue;}
        if(d>=7.0f){
            npc_move_toward(n,n.tx,n.ty,0.0f,n.speed,dt);
        }
    }
    auto _loop_end=std::chrono::steady_clock::now();
    g_upd_loop_ms+=std::chrono::duration<double,std::milli>(_loop_end-_upd0).count();
    field_battles(frame_dt);
    auto _fb_end=std::chrono::steady_clock::now();
    g_fb_ms+=std::chrono::duration<double,std::milli>(_fb_end-_loop_end).count();
    for(int i=(int)list_.size()-1;i>=0;--i)if(list_[i].health<=0.0f){
        if(std::getenv("BP_TRACE")){
            const Settlement*ds=settlements_?settlements_->get(list_[i].home_settlement):nullptr;
            fprintf(stderr,"KILL camp=%d fac=%d role=%d job=%d name=%s\n",list_[i].home_settlement,ds?ds->faction:0,list_[i].role,list_[i].job,list_[i].name.c_str());
        }
        if(horses_&&list_[i].delivery_horse>=0)horses_->release_delivery_horse(list_[i].delivery_horse);
        if(horses_&&list_[i].ride_horse>=0){horses_->release_npc_horse(list_[i].ride_horse);list_[i].ride_horse=-1;}
        list_[i].ride_mounted=false;list_[i].rider_at_stop=false;
        if(delivery_&&!list_[i].delivery_orders.empty())delivery_->release_trip(list_[i].delivery_orders,20.0f);
        if(workbenches_)workbenches_->npc_removed(i);list_.erase(list_.begin()+i);
    }
    update_medics(frame_dt,px,py);
    if(g_npc_prof){auto _ai0=std::chrono::steady_clock::now();ai_research_update(frame_dt);g_prof_ai_ms+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-_ai0).count();}
    else ai_research_update(frame_dt);
    recruit_timer_-=frame_dt;
    if(recruit_timer_<=0.0f){recruit_timer_=1.0f;faction_recruit();}
    auto _upd_end=std::chrono::steady_clock::now();
    double _upd_ms=std::chrono::duration<double,std::milli>(_upd_end-_upd0).count();
    if(g_npc_prof){g_prof_upd_ms+=_upd_ms;if(_upd_ms>g_prof_upd_max)g_prof_upd_max=_upd_ms;g_prof_updates++;}
    _upd_acc+=_upd_ms;
    if(std::getenv("BP_NAVSTATS")&&++_upd_n%60==0){
        fprintf(stderr,"NPCTIME upd=%.2fms nav=%.2fms paths=%d fail=%d loop=%.2f fb=%.2f rest=%.2f\n",_upd_acc/60.0,g_nav_ms/60.0,g_nav_paths,g_nav_fail,g_upd_loop_ms/60.0,g_fb_ms/60.0,g_rest_ms/60.0);
        _upd_acc=0.0;g_nav_ms=0.0;g_nav_paths=g_nav_fail=0;g_upd_loop_ms=g_fb_ms=g_rest_ms=0.0;
    }
}
void NpcSystem::collide_player(float &x,float &y,float r) const{
    for(auto&n:list_){float dx=x-n.x,dy=y-n.y,d=std::sqrt(dx*dx+dy*dy),need=r+NPC_R;if(d>0.0001f&&d<need){float push=(need-d);x+=dx/d*push;y+=dy/d*push;}}
}
void NpcSystem::draw_topdown(SDL_Renderer*r,int W,int H,SDL_Texture*sheet,float cx,float cy,float scale) const{
    if(!sheet)return;
    for(auto &n:list_){
        float sx=W*.5f+(n.x-cx)*scale,sy=H*.5f+(n.y-cy)*scale;
        if(sx<-40||sy<-40||sx>W+40||sy>H+40)continue;
        float ang=std::atan2(n.dfy,n.dfx);if(ang<0)ang+=6.2831853f;
        int dir=(int)std::floor(ang/(6.2831853f/NPC_DIRS)+0.5f)%NPC_DIRS;
        int frame=n.variant*NPC_DIRS+dir;int sz=(int)(56*scale);
        int toprow=n.sleeping?2:(n.role>0?3:0);
        SDL_Rect src{frame*NPC_FRAME,toprow*NPC_FRAME,NPC_FRAME,NPC_FRAME};
        SDL_Rect dst{(int)sx-sz/2,(int)sy-sz/2,sz,sz};
        SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
        // A visible shadow/body under every person: even if a sprite frame is
        // hard to read at a distant zoom, the settlement still reads as alive.
        SDL_SetRenderDrawColor(r,20,28,20,160);SDL_Rect sh{(int)sx-sz/3,(int)sy+sz/3-2,sz*2/3,6};SDL_RenderFillRect(r,&sh);
        Uint8 br=n.conquered?92:150,bg=n.conquered?112:122,bb=n.conquered?82:92;
        SDL_Rect body{(int)sx-sz/3,(int)sy-sz/4,sz*2/3,sz/2};SDL_SetRenderDrawColor(r,br,bg,bb,220);SDL_RenderFillRect(r,&body);
        SDL_RenderCopy(r,sheet,&src,&dst);
        SDL_SetRenderDrawColor(r,n.conquered?120:210,n.conquered?150:150,n.conquered?110:70,230);
        SDL_Rect dot{(int)sx-2,(int)sy+sz/2-3,4,4};SDL_RenderFillRect(r,&dot);
        if(n.sleeping){float zt=std::sin(n.phase*2.0f)*4;draw5(r,"Z",(int)sx+8,(int)sy-sz-4+zt,2,245,240,220);draw5(r,"Z",(int)sx+18,(int)sy-sz-15+zt*.7f,1,220,226,240);}
    }
}
void NpcSystem::draw_zzz(SDL_Renderer*r,int W,int H,const NpcCamera&cam,float time) const{
    float f=W*.5f/fov_tan();
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
    for(auto&n:list_){
        if(!n.sleeping)continue;
        // Sleeping Zzz only for NPCs close to the player (his own camp area),
        // not for every sleeper across the whole island.
        if(std::hypot(n.x-cam.x,n.y-cam.y)>1500.0f)continue;
        float dx=n.x-cam.x,dy=n.y-cam.y,dz=42.0f-cam.z;float d=fx*dx+fy*dy+fz*dz;if(d<1)continue;
        int sx=(int)(W*.5f+f*(rx*dx+ry*dy)/d),sy=(int)(H*.5f-f*(ux*dx+uy*dy+uz*dz)/d);
        if(sx<-20||sx>W+20||sy<-20||sy>H+20)continue;
        float bob=std::sin(time*2.0f+n.phase)*4.0f;
        draw5(r,"Z",sx+12,sy-10+bob,2,245,240,220);
        draw5(r,"Z",sx+22,sy-22+bob*0.7f,1,220,226,240);
        draw5(r,"Z",sx+30,sy-30+bob*0.5f,1,190,200,230);
    }
}
// Healing grenade burst: expanding light-blue ring + light-blue healing cross
// particles flying out and up (screen space, drawn after the 3D scene).
void NpcSystem::draw_heal_effects(SDL_Renderer*r,int W,int H,const NpcCamera&cam) const{
    if(heal_bursts_.empty())return;
    float f=W*.5f/fov_tan();
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    auto proj=[&](float wx,float wy,float wz,float&sx,float&sy)->bool{
        float dx=wx-cam.x,dy=wy-cam.y,dz=wz-cam.z;float d=fx*dx+fy*dy+fz*dz;
        if(d<8.0f)return false;
        sx=W*.5f+f*(rx*dx+ry*dy)/d;sy=H*.5f-f*(ux*dx+uy*dy+uz*dz)/d;return true;
    };
    for(auto&b:heal_bursts_){
        float u=std::clamp(b.t/b.dur,0.0f,1.0f);
        float fade=1.0f-u;
        if(b.kind==1){
            // POMEGRANADE explosion: fire ring, flash, sparks and smoke puffs
            int alpha=(int)(230*fade);
            float fdist=std::max(40.0f,std::hypot(b.x-cam.x,b.y-cam.y));
            float rad=30.0f+240.0f*u;
            const int SEG=28;int px0=0,py0=0;bool has=false;
            for(int i=0;i<=SEG;i++){
                float a=i*6.2831853f/SEG;
                float sx,sy;bool ok=proj(b.x+std::cos(a)*rad,b.y+std::sin(a)*rad,6.0f,sx,sy);
                if(ok&&has){SDL_SetRenderDrawColor(r,255,150,50,(Uint8)alpha);SDL_RenderDrawLine(r,px0,py0,(int)sx,(int)sy);}
                has=ok;px0=(int)sx;py0=(int)sy;
            }
            // fire sparks flying out and up
            const int NP=18;
            for(int k=0;k<NP;k++){
                float ang=k*6.2831853f/NP+b.x*0.017f;
                float dist=30.0f+260.0f*u*(0.55f+0.45f*std::fmod(k*0.41f,1.0f));
                float hz=20.0f+260.0f*std::sin(3.14159265f*std::min(1.0f,u*1.2f))+40.0f*std::fmod(k*0.57f,1.0f);
                float sx,sy;if(!proj(b.x+std::cos(ang)*dist,b.y+std::sin(ang)*dist,hz,sx,sy))continue;
                int sz=(int)std::clamp(f*22.0f/fdist*(0.5f+0.7f*fade),3.0f,16.0f);
                int cx=(int)sx,cy=(int)sy;
                SDL_SetRenderDrawColor(r,255,160,50,(Uint8)alpha);
                SDL_Rect p{cx-sz/2,cy-sz/2,sz+1,sz+1};SDL_RenderFillRect(r,&p);
                SDL_SetRenderDrawColor(r,255,235,150,(Uint8)alpha);
                SDL_Rect q{cx-sz/4,cy-sz/4,std::max(1,sz/2),std::max(1,sz/2)};SDL_RenderFillRect(r,&q);
            }
            // smoke puffs rising
            for(int k=0;k<6;k++){
                float ang=k*1.047f+b.x*0.01f;
                float dist=20.0f+100.0f*u;
                float hz=60.0f+180.0f*u;
                float sx,sy;if(!proj(b.x+std::cos(ang)*dist,b.y+std::sin(ang)*dist,hz,sx,sy))continue;
                int sz=(int)std::clamp(f*80.0f/fdist*(0.5f+0.8f*u),8.0f,60.0f);
                SDL_SetRenderDrawColor(r,70,66,64,(Uint8)(int)(110*fade));
                SDL_Rect s{(int)sx-sz/2,(int)sy-sz/2,sz,sz};SDL_RenderFillRect(r,&s);
            }
            // initial fireball flash
            if(u<0.35f){
                float sx,sy;if(proj(b.x,b.y,40.0f,sx,sy)){
                    int a2=(int)(210*(1.0f-u/0.35f));
                    float rr=40.0f+100.0f*(u/0.35f);
                    SDL_SetRenderDrawColor(r,255,190,80,(Uint8)a2);
                    SDL_Rect c{(int)(sx-rr/2),(int)(sy-rr/2),(int)rr,(int)rr};SDL_RenderFillRect(r,&c);
                }
            }
            continue;
        }
        int alpha=(int)(220*fade);
        float fdist=std::max(40.0f,std::hypot(b.x-cam.x,b.y-cam.y));
        // expanding ring on the ground
        float rad=140.0f+560.0f*u;
        const int SEG=28;int px0=0,py0=0;bool has=false;
        for(int i=0;i<=SEG;i++){
            float a=i*6.2831853f/SEG;
            float sx,sy;bool ok=proj(b.x+std::cos(a)*rad,b.y+std::sin(a)*rad,6.0f,sx,sy);
            if(ok&&has){SDL_SetRenderDrawColor(r,140,220,250,(Uint8)alpha);SDL_RenderDrawLine(r,px0,py0,(int)sx,(int)sy);}
            has=ok;px0=(int)sx;py0=(int)sy;
        }
        // light-blue healing crosses flying out and up
        const int NP=14;
        for(int k=0;k<NP;k++){
            float ang=k*6.2831853f/NP+b.x*0.013f;
            float dist=80.0f+520.0f*u*(0.6f+0.4f*std::fmod(k*0.37f,1.0f));
            float hz=30.0f+220.0f*std::sin(3.14159265f*std::min(1.0f,u*1.15f))+40.0f*std::fmod(k*0.53f,1.0f);
            float sx,sy;if(!proj(b.x+std::cos(ang)*dist,b.y+std::sin(ang)*dist,hz,sx,sy))continue;
            float sz=f*26.0f/fdist*(0.6f+0.6f*fade);
            int arm=(int)std::clamp(sz,3.0f,20.0f);
            int cx=(int)sx,cy=(int)sy;
            SDL_SetRenderDrawColor(r,170,235,255,(Uint8)alpha);
            SDL_Rect v{cx-arm/2,cy-arm,arm+1,arm*2+1};SDL_RenderFillRect(r,&v);
            SDL_Rect hh{cx-arm,cy-arm/2,arm*2+1,arm+1};SDL_RenderFillRect(r,&hh);
            SDL_SetRenderDrawColor(r,235,252,255,(Uint8)alpha);
            SDL_Rect v2{cx-arm/2+1,cy-arm+1,std::max(1,arm-1),arm*2-1};SDL_RenderFillRect(r,&v2);
            SDL_Rect h2{cx-arm+1,cy-arm/2+1,arm*2-1,std::max(1,arm-1)};SDL_RenderFillRect(r,&h2);
        }
        // initial flash at the centre
        if(u<0.30f){
            float sx,sy;if(proj(b.x,b.y,30.0f,sx,sy)){
                int a2=(int)(170*(1.0f-u/0.30f));
                float rr=60.0f+120.0f*(u/0.30f);
                SDL_SetRenderDrawColor(r,150,225,255,(Uint8)a2);
                SDL_Rect c{(int)(sx-rr/2),(int)(sy-rr/2),(int)rr,(int)rr};SDL_RenderFillRect(r,&c);
            }
        }
    }
}
// Floating colourful notes, halos and sparkles drifting from the test
// musician's guitar (screen-space overlay after the 3D frame).
void NpcSystem::draw_music_effects(SDL_Renderer*r,int W,int H,const NpcCamera&cam) const{
    bool any=false;
    for(auto&n:list_){
        if(n.musician&&n.health>0.0f&&n.music_playing&&n.guitar_anim>0.45f&&std::hypot(n.x-cam.x,n.y-cam.y)<2600.0f){any=true;break;}
    }
    if(!any)return;
    float f=W*.5f/fov_tan();
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
    auto proj=[&](float wx,float wy,float wz,float&sx,float&sy,float&dep)->bool{
        float dx=wx-cam.x,dy=wy-cam.y,dz=wz-cam.z;
        dep=fx*dx+fy*dy+fz*dz;
        if(dep<6.0f)return false;
        sx=W*.5f+f*(rx*dx+ry*dy)/dep;
        sy=H*.5f-f*(ux*dx+uy*dy+uz*dz)/dep;
        return true;
    };
    struct MC { Uint8 r,g,b,a; };
    static std::vector<SDL_Vertex> vb;vb.clear();vb.reserve(7000);
    auto pushV=[&](float x,float y,MC c){
        SDL_Vertex v{};v.position={x,y};v.color={c.r,c.g,c.b,c.a};v.tex_coord={0.0f,0.0f};vb.push_back(v);
    };
    auto pushTri=[&](float ax,float ay,float bx,float by,float cx,float cy,MC c){
        pushV(ax,ay,c);pushV(bx,by,c);pushV(cx,cy,c);
    };
    static const Uint8 PAL[6][3]={
        {112,236,255},{255,196,96},{255,126,214},
        {174,152,255},{132,255,184},{255,240,132}
    };
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    for(auto&n:list_){
        if(!(n.musician&&n.health>0.0f&&n.music_playing&&n.guitar_anim>0.45f&&std::hypot(n.x-cam.x,n.y-cam.y)<2600.0f))continue;
        float cf=n.dfx,sf=n.dfy,fl=std::hypot(cf,sf);
        if(fl<1e-4f){cf=1.0f;sf=0.0f;}else{cf/=fl;sf/=fl;}
        float tt=n.music_time;
        // Soft pulsing aura around the guitar so the musician reads at a glance.
        {
            float gxw=n.x+cf*18.0f-sf*(-2.0f),gyw=n.y+sf*18.0f+cf*(-2.0f),gzw=n.z+42.0f;
            float gsx,gsy,gdep;
            if(proj(gxw,gyw,gzw,gsx,gsy,gdep)){
                int ci=(n.music_song*2)%6;
                Uint8 cr=PAL[ci][0],cg=PAL[ci][1],cb=PAL[ci][2];
                float rr=std::clamp(f*22.0f/gdep,10.0f,48.0f)*(1.0f+0.06f*std::sin(tt*4.2f));
                auto glowDisc=[&](float r2,MC col){
                    float px=0.0f,py=0.0f;bool have=false;
                    for(int i=0;i<=16;i++){
                        float ang=(float)i*6.2831853f/16.0f;
                        float ox=gsx+std::cos(ang)*r2,oy=gsy+std::sin(ang)*r2*1.12f;
                        if(have)pushTri(gsx,gsy,px,py,ox,oy,col);
                        px=ox;py=oy;have=true;
                    }
                };
                glowDisc(rr*1.35f,MC{cr,cg,cb,(Uint8)(34.0f+10.0f*std::sin(tt*2.3f))});
                glowDisc(rr*0.90f,MC{255,246,214,(Uint8)(20.0f+8.0f*std::sin(tt*3.1f))});
                glowDisc(rr*0.52f,MC{cr,cg,cb,(Uint8)(26.0f+10.0f*std::sin(tt*2.7f))});
            }
        }
        for(int k=0;k<12;k++){
            float life=std::fmod(tt*0.17f+(float)k*0.381966f,1.0f);
            if(life<0.0f)life+=1.0f;
            float sideSign=(k&1)?1.0f:-1.0f;
            float side=sideSign*(13.0f+34.0f*life+5.0f*std::sin(tt*1.1f+(float)k*1.7f));
            float up=28.0f+78.0f*life+8.0f*std::sin(tt*1.8f+(float)k*0.9f);
            float fw=18.0f+8.0f*std::sin(life*5.0f+(float)k*0.8f);
            float wx=n.x+cf*fw-sf*side,wy=n.y+sf*fw+cf*side,wz=n.z+up;
            float sx,sy,dep;if(!proj(wx,wy,wz,sx,sy,dep))continue;
            float al=std::clamp(std::sin(3.14159265f*life)*1.25f,0.0f,1.0f);
            if(al<0.03f)continue;
            al=std::sqrt(al);
            int ci=(k+n.music_song*2)%6;
            Uint8 cr=PAL[ci][0],cg=PAL[ci][1],cb=PAL[ci][2];
            Uint8 a=(Uint8)(232.0f*al);
            float sz=std::clamp(f*9.0f/dep,6.0f,22.0f)*(0.62f+0.44f*life);
            float rot=0.18f*std::sin(tt*1.5f+(float)k*1.9f)+sideSign*0.10f;
            float ca=std::cos(rot),sa=std::sin(rot);
            auto T=[&](float lx,float ly,float&ox,float&oy){ox=sx+(lx*ca-ly*sa)*sz;oy=sy+(lx*sa+ly*ca)*sz;};
            auto emitEllipse=[&](float ex,float ey,float erx,float ery,float tilt,MC col,int seg){
                float ct=std::cos(tilt),st=std::sin(tilt);
                float c0x,c0y;T(ex,ey,c0x,c0y);
                float px=0.0f,py=0.0f;bool have=false;
                for(int i=0;i<=seg;i++){
                    float ang=(float)i*6.2831853f/(float)seg;
                    float u=std::cos(ang)*erx,v=std::sin(ang)*ery;
                    float lx=ex+u*ct-v*st,ly=ey+u*st+v*ct;
                    float ox,oy;T(lx,ly,ox,oy);
                    if(have)pushTri(c0x,c0y,px,py,ox,oy,col);
                    px=ox;py=oy;have=true;
                }
            };
            auto emitQuad=[&](float x0,float y0,float x1,float y1,float w,MC col){
                float dx=x1-x0,dy=y1-y0,dl=std::hypot(dx,dy);if(dl<1e-4f)return;
                float nx=-dy/dl*w*0.5f,ny=dx/dl*w*0.5f;
                float ax,ay,bx,by,cx,cy,dxp,dyp;
                T(x0+nx,y0+ny,ax,ay);T(x0-nx,y0-ny,bx,by);T(x1-nx,y1-ny,cx,cy);T(x1+nx,y1+ny,dxp,dyp);
                pushTri(ax,ay,bx,by,cx,cy,col);pushTri(ax,ay,cx,cy,dxp,dyp,col);
            };
            MC mainc{cr,cg,cb,a};
            MC lightc{(Uint8)std::min(255,(int)cr+55),(Uint8)std::min(255,(int)cg+55),(Uint8)std::min(255,(int)cb+55),a};
            emitEllipse(0.0f,0.0f,1.05f,0.92f,0.0f,MC{cr,cg,cb,(Uint8)(a*0.15f)},14);
            emitEllipse(0.0f,0.0f,0.66f,0.58f,0.0f,MC{cr,cg,cb,(Uint8)(a*0.14f)},12);
            bool dbl=(k%4==2);
            if(dbl){
                emitEllipse(-0.52f,0.56f,0.40f,0.27f,-0.35f,mainc,12);
                emitEllipse(0.42f,0.38f,0.40f,0.27f,-0.35f,mainc,12);
                emitEllipse(-0.55f,0.52f,0.22f,0.14f,-0.35f,lightc,10);
                emitEllipse(0.39f,0.34f,0.22f,0.14f,-0.35f,lightc,10);
                emitQuad(0.02f,0.56f,0.02f,-0.74f,0.15f,mainc);
                emitQuad(0.96f,0.38f,0.96f,-0.92f,0.15f,mainc);
                emitQuad(0.02f,-0.74f,0.96f,-0.92f,0.19f,lightc);
            }else{
                emitEllipse(-0.32f,0.55f,0.42f,0.29f,-0.35f,mainc,12);
                emitEllipse(-0.35f,0.51f,0.23f,0.14f,-0.35f,lightc,10);
                emitQuad(0.02f,0.55f,0.02f,-0.86f,0.15f,mainc);
                emitQuad(0.02f,-0.86f,0.20f,-0.70f,0.15f,mainc);
                emitQuad(0.20f,-0.70f,0.42f,-0.49f,0.13f,mainc);
                emitQuad(0.42f,-0.49f,0.52f,-0.24f,0.10f,mainc);
            }
        }
        for(int k=0;k<16;k++){
            float ph=std::fmod(tt*0.34f+(float)k*0.6180339f,1.0f);
            if(ph<0.0f)ph+=1.0f;
            float ang=(float)k*2.39996f+tt*0.45f;
            float rad=11.0f+38.0f*ph+8.0f*std::sin(tt+(float)k);
            float up=26.0f+74.0f*ph+12.0f*std::sin((float)k*1.3f);
            float wx=n.x+cf*18.0f+std::cos(ang)*rad;
            float wy=n.y+sf*18.0f+std::sin(ang)*rad;
            float wz=n.z+up;
            float sx,sy,dep;if(!proj(wx,wy,wz,sx,sy,dep))continue;
            float al=std::sin(3.14159265f*ph);if(al<0.05f)continue;
            al=std::sqrt(al);
            float s=std::clamp(f*2.0f/dep,1.6f,6.5f)*(0.6f+0.7f*al);
            Uint8 sr=255,sg=245,sb=200;
            if(k%3==1){sr=140;sg=235;sb=255;}else if(k%3==2){sr=255;sg=180;sb=235;}
            MC core{sr,sg,sb,(Uint8)(230.0f*al)};
            MC glow{sr,sg,sb,(Uint8)(80.0f*al)};
            auto diamond=[&](float rx2,float ry2,MC col){
                pushTri(sx,sy-ry2,sx+rx2,sy,sx,sy+ry2,col);
                pushTri(sx,sy-ry2,sx-rx2,sy,sx,sy+ry2,col);
            };
            diamond(s*1.8f,s*1.8f,glow);
            diamond(s*0.52f,s*1.75f,core);
            diamond(s*1.75f,s*0.52f,core);
        }
    }
    if(!vb.empty())SDL_RenderGeometry(r,nullptr,vb.data(),(int)vb.size(),nullptr,0);
}
void NpcSystem::draw_arrows(SDL_Renderer*r,int W,int H,const NpcCamera&cam) const{
    if(npc_arrows_.empty())return;
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw;
    float ux=-sp*cyw,uy=-sp*syw,uz=cp;
    float focal=W*0.5f/fov_tan();
    auto proj=[&](float x,float y,float z,float&sx,float&sy)->bool{
        float dx=x-cam.x,dy=y-cam.y,dz=z-cam.z;
        float cz=fx*dx+fy*dy+fz*dz;if(cz<2.0f)return false;
        float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;
        sx=W*0.5f+focal*xx/cz;sy=H*0.5f-focal*yy/cz;return true;
    };
    for(auto&a:npc_arrows_){
        if(a.bullet){
            float hx=a.x+a.dx*10.0f,hy=a.y+a.dy*10.0f,hz=a.z+a.dz*10.0f;
            float tx=a.x-a.dx*24.0f,ty=a.y-a.dy*24.0f,tz=a.z-a.dz*24.0f;
            float x0,y0,x1,y1;
            if(!proj(tx,ty,tz,x0,y0)||!proj(hx,hy,hz,x1,y1))continue;
            float dist=std::max(40.0f,std::hypot(a.x-cam.x,a.y-cam.y));
            int th=std::clamp((int)(focal*1.6f/dist),2,5);
            SDL_SetRenderDrawColor(r,255,196,80,220);
            for(int o=-th/2;o<=th/2;o++)SDL_RenderDrawLine(r,(int)x0+o,(int)y0,(int)x1+o,(int)y1);
            SDL_SetRenderDrawColor(r,255,246,210,255);
            int hsz=std::clamp(th+1,2,5);
            SDL_Rect hr{(int)x1-hsz/2,(int)y1-hsz/2,hsz,hsz};SDL_RenderFillRect(r,&hr);
            if(a.travel<55.0f){
                int fs=std::clamp(th*3,5,13);
                SDL_Rect fr{(int)x1-fs/2,(int)y1-fs/2,fs,fs};SDL_RenderFillRect(r,&fr);
            }
            continue;
        }
        float hx=a.x+a.dx*22.0f,hy=a.y+a.dy*22.0f,hz=a.z+a.dz*22.0f;
        float tx=a.x-a.dx*14.0f,ty=a.y-a.dy*14.0f,tz=a.z-a.dz*14.0f;
        float x0,y0,x1,y1;
        if(!proj(tx,ty,tz,x0,y0)||!proj(hx,hy,hz,x1,y1))continue;
        float dist=std::max(40.0f,std::hypot(a.x-cam.x,a.y-cam.y));
        int th=std::clamp((int)(focal*1.4f/dist),2,6);
        SDL_SetRenderDrawColor(r,188,148,88,255);
        for(int o=-th/2;o<=th/2;o++)SDL_RenderDrawLine(r,(int)x0+o,(int)y0,(int)x1+o,(int)y1);
        SDL_SetRenderDrawColor(r,238,241,246,255);
        int hsz=std::clamp(th+2,3,7);
        SDL_Rect hr{(int)x1-hsz/2,(int)y1-hsz/2,hsz,hsz};SDL_RenderFillRect(r,&hr);
        SDL_SetRenderDrawColor(r,224,228,232,255);
        SDL_Rect fr{(int)x0-1,(int)y0-2,3,5};SDL_RenderFillRect(r,&fr);
    }
}
void NpcSystem::draw_grenades(SDL_Renderer*r,int W,int H,const NpcCamera&cam) const{
    if(heal_grenades_.empty())return;
    float f=W*.5f/fov_tan();
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
    auto proj=[&](float wx,float wy,float wz,float&sx,float&sy,float&depth)->bool{
        float dx=wx-cam.x,dy=wy-cam.y,dz=wz-cam.z;
        depth=fx*dx+fy*dy+fz*dz;
        if(depth<4.0f)return false;
        sx=W*0.5f+f*(rx*dx+ry*dy)/depth;
        sy=H*0.5f-f*(ux*dx+uy*dy+uz*dz)/depth;
        return true;
    };
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    for(auto&g:heal_grenades_){
        if(g.kind!=1)continue;
        float u=std::clamp(g.dur>1e-5f?g.t/g.dur:1.0f,0.0f,1.0f);
        float gx=g.sx+(g.tx-g.sx)*u,gy=g.sy+(g.ty-g.sy)*u;
        float gz=52.0f*(1.0f-u)+18.0f*u+std::sin(3.14159265f*u)*150.0f;
        float yaw=u*6.2831853f*2.6f+g.sx*0.011f;
        float pit=u*6.2831853f*1.9f+g.sy*0.013f;
        float rol=u*6.2831853f*1.3f;
        float cY=std::cos(yaw),sY=std::sin(yaw),cP=std::cos(pit),sP=std::sin(pit),cR=std::cos(rol),sR=std::sin(rol);
        auto xf=[&](float x,float y,float z,float&ox,float&oy,float&oz){
            float x1=x*cR+z*sR,z1=-x*sR+z*cR;
            float y1=y*cP-z1*sP,z2=y*sP+z1*cP;
            ox=x1*cY-y1*sY;oy=x1*sY+y1*cY;oz=z2;
        };
        struct Tri2D { float x[3],y[3],d; uint8_t r,g,b; };
        static std::vector<Tri2D> buf;buf.clear();
        for(int i=0;i<POMEGRANADE_TRI_COUNT;i++){
            const PomegranadeTri&t=POMEGRANADE_TRIS[i];
            const float vx[3]={t.ax,t.bx,t.cx},vy[3]={t.ay,t.by,t.cy},vz[3]={t.az,t.bz,t.cz};
            Tri2D q{};bool ok=true;float dep=0.0f;
            for(int k=0;k<3;k++){
                float wx,wy,wz;xf(vx[k],vy[k],vz[k],wx,wy,wz);
                if(!proj(gx+wx,gy+wy,gz+wz,q.x[k],q.y[k],q.d)){ok=false;break;}
                dep+=q.d;
            }
            if(!ok)continue;
            q.d=dep/3.0f;q.r=t.r;q.g=t.g;q.b=t.b;
            buf.push_back(q);
        }
        std::sort(buf.begin(),buf.end(),[](const Tri2D&a,const Tri2D&b){return a.d>b.d;});
        for(auto&t:buf){
            SDL_Vertex v[3];
            for(int k=0;k<3;k++){
                v[k].position={t.x[k],t.y[k]};
                v[k].color={t.r,t.g,t.b,255};
                v[k].tex_coord={0.0f,0.0f};
            }
            SDL_RenderGeometry(r,nullptr,v,3,nullptr,0);
        }
    }
}
static void npc_weapon_box(std::vector<NpcMeshTri>&out,float x0,float x1,float y0,float y1,float z0,float z1,uint8_t r,uint8_t g,uint8_t b,uint8_t group,uint8_t shade=255){
    float c[8][3]={{x0,y0,z0},{x1,y0,z0},{x1,y1,z0},{x0,y1,z0},{x0,y0,z1},{x1,y0,z1},{x1,y1,z1},{x0,y1,z1}};
    static const int f[6][4]={{0,1,2,3},{4,7,6,5},{0,4,5,1},{2,6,7,3},{1,5,6,2},{3,7,4,0}};
    for(int i=0;i<6;i++){
        int a=f[i][0],b=f[i][1],cc=f[i][2],d=f[i][3];
        out.push_back({c[a][0],c[a][1],c[a][2],c[b][0],c[b][1],c[b][2],c[cc][0],c[cc][1],c[cc][2],r,g,b,shade,group,(uint8_t)0});
        out.push_back({c[a][0],c[a][1],c[a][2],c[cc][0],c[cc][1],c[cc][2],c[d][0],c[d][1],c[d][2],r,g,b,shade,group,(uint8_t)0});
    }
}
static void npc_append_native_weapons(std::vector<NpcMeshTri>&out){
    // Groups 20/21: axe handle/head (attached to the right arm in the shader).
    npc_weapon_box(out,17.4f,20.6f,-29.6f,-26.4f,35.0f,62.0f,126,84,44,20);
    npc_weapon_box(out,18.0f,27.0f,-29.8f,-26.2f,55.0f,61.5f,172,180,192,21);
    npc_weapon_box(out,25.0f,32.5f,-29.4f,-26.6f,52.0f,64.5f,204,212,222,21);
    npc_weapon_box(out,30.5f,33.8f,-29.1f,-26.9f,54.0f,62.5f,238,242,248,21);
    // Groups 22/23: bow stave/string.  The bow is held upright in the hand.
    for(int i=0;i<8;i++){
        float z0=24.0f+i*5.0f,z1=z0+5.0f,zm=(z0+z1)*0.5f;
        float u=(zm-44.0f)/20.0f;float xc=14.0f+4.0f*(1.0f-u*u);
        npc_weapon_box(out,xc-0.8f,xc+0.8f,-29.2f,-26.8f,z0,z1,138,92,46,22);
    }
    npc_weapon_box(out,13.5f,14.3f,-28.35f,-27.65f,24.0f,64.0f,224,224,214,23);
    // Groups 24/25: musket (wood stock + steel barrel).
    npc_weapon_box(out,6.0f,24.0f,-30.0f,-26.0f,41.0f,45.5f,102,68,38,24);
    npc_weapon_box(out,24.0f,54.0f,-29.2f,-26.8f,42.5f,44.8f,88,92,100,25);
    npc_weapon_box(out,10.0f,16.0f,-29.8f,-26.2f,38.5f,41.5f,88,56,32,24);
    // Groups 26/27: rifle (longer stock, barrel and scope).
    npc_weapon_box(out,6.0f,26.0f,-29.8f,-26.2f,41.8f,45.2f,88,60,34,26);
    npc_weapon_box(out,26.0f,62.0f,-28.8f,-27.2f,42.9f,44.3f,118,122,130,27);
    npc_weapon_box(out,15.0f,24.0f,-28.7f,-27.3f,44.9f,46.1f,42,44,50,27);
    // Group 28: authored pomegranade.blend model held in the throwing hand.
    for(int i=0;i<POMEGRANADE_TRI_COUNT;i++){
        const PomegranadeTri&t=POMEGRANADE_TRIS[i];
        const float S=0.75f, CX=17.5f, CY=-28.0f, CZ=42.0f;
        out.push_back({CX+t.ax*S,CY+t.ay*S,CZ+t.az*S,
                       CX+t.bx*S,CY+t.by*S,CZ+t.bz*S,
                       CX+t.cx*S,CY+t.cy*S,CZ+t.cz*S,
                       t.r,t.g,t.b,(uint8_t)255,(uint8_t)28,(uint8_t)0});
    }
    // Group 29: combat medic kit (white satchel with a red cross).
    npc_weapon_box(out,12.0f,20.0f,-32.0f,-25.0f,37.0f,46.0f,232,228,214,29);
    npc_weapon_box(out,12.6f,19.4f,-32.4f,-31.6f,40.4f,42.6f,190,44,44,29);
    npc_weapon_box(out,15.0f,17.0f,-32.4f,-31.6f,38.0f,45.0f,190,44,44,29);
}
void NpcSystem::collect_player_body_gl(GlScene&gl,float x,float y,float z,float yaw,bool headless,int faction,int weapon,float swing,float block,bool walking,float walk_phase,int cutMask,int regrowMask,float regrowProgress) const{
    static GlNpcMesh euro_mesh;static bool ready=false;
    if(!ready){
        std::vector<NpcMeshTri> extra(NPC_EURO_TRIS,NPC_EURO_TRIS+NPC_EURO_TRI_COUNT);
        npc_append_native_weapons(extra);
        std::vector<GlNpcVertex> v;v.reserve(extra.size()*3);
        for(size_t i=0;i<extra.size();i++){
            const NpcMeshTri&t=extra[i];
            float X[3]={t.ax,t.bx,t.cx},Y[3]={t.ay,t.by,t.cy},Z[3]={t.az,t.bz,t.cz};
            for(int k=0;k<3;k++){
                GlNpcVertex q{};q.x=X[k];q.y=Y[k];q.z=Z[k];
                q.r=t.r/255.0f;q.g=t.g/255.0f;q.b=t.b/255.0f;
                q.shade=t.shade/255.0f;q.group=(float)t.group;q.slot=(float)t.slot;
                v.push_back(q);
            }
        }
        euro_mesh=gl.createNpcMesh(v);ready=true;
    }
    GlNpcInstance in{};
    in.x=x;in.y=y;in.z=z;in.cf=std::cos(yaw);in.sf=std::sin(yaw);
    float sw=walking?std::sin(walk_phase):0.0f;
    bool oneLegCut=(((cutMask&8)!=0)^((cutMask&16)!=0));
    in.cArm=std::cos(sw*0.55f);in.sArm=std::sin(sw*0.55f);
    in.cLeg=std::cos(sw*0.60f);in.sLeg=std::sin(sw*0.60f);
    in.bob=walking?(oneLegCut?std::fabs(std::sin(walk_phase*1.7f))*8.0f:std::fabs(sw)*1.9f):0.0f;
    in.sleeping=0.0f;in.hurt=0.0f;in.useFac=1.0f;
    int fac=faction;if(fac<1||fac>4)fac=1;
    in.coatR=NPC_FAC_COAT[fac][0]/255.0f;in.coatG=NPC_FAC_COAT[fac][1]/255.0f;in.coatB=NPC_FAC_COAT[fac][2]/255.0f;
    in.accR=NPC_FAC_ACC[fac][0]/255.0f;in.accG=NPC_FAC_ACC[fac][1]/255.0f;in.accB=NPC_FAC_ACC[fac][2]/255.0f;
    in.weapon=std::clamp(weapon,0,4);in.swing=std::clamp(swing,0.0f,1.0f);in.block=std::clamp(block,0.0f,1.0f);in.pad=0.0f;
    in.headless=headless?1.0f:0.0f;in.cutMask=(float)(cutMask|(regrowMask<<6));in.regrow=std::clamp(regrowProgress,0.0f,1.0f);
    std::vector<GlNpcInstance> inst;inst.push_back(in);
    gl.drawNpcInstances(euro_mesh,inst,
        NPC_EURO_MODEL_HIP_X,NPC_EURO_MODEL_HIP_Z,NPC_EURO_MODEL_ARM_X,NPC_EURO_MODEL_ARM_Z,NPC_EURO_MODEL_SHOULDER_Y);
}
void NpcSystem::spawn_player_arm_part(int arm,float x,float y,float z,float yaw,float srcx,float srcy,int faction){
    spawn_player_part(arm==0?1:2,x,y,z,yaw,srcx,srcy,faction);
}
void NpcSystem::spawn_player_part(int part,float x,float y,float z,float yaw,float srcx,float srcy,int faction){
    if(part<1||part>5)return;
    DetachedPart dp{};
    dp.kind=part;dp.fac=faction;dp.landed=false;
    float cf=std::cos(yaw),sf=std::sin(yaw);
    float lx=2.0f,ly=0.0f,lz=23.0f;
    if(part==1||part==2){int a=part-1;lx=5.0f;ly=(a==0?14.0f:-14.0f);lz=43.0f;}
    else if(part==3||part==4){int l=part-3;lx=2.0f;ly=(l==0?2.5f:-2.5f);lz=22.0f;}
    else{lx=1.5f;ly=0.0f;lz=34.0f;}
    dp.x=x+lx*cf-ly*sf;dp.y=y+lx*sf+ly*cf;dp.z=z+lz;
    float ux=std::cos(yaw),uy=std::sin(yaw);
    float dl=std::hypot(x-srcx,y-srcy);
    if(dl>1e-4f){ux=(x-srcx)/dl;uy=(y-srcy)/dl;}
    float side=(((int)std::floor((x+y)*0.013f+(float)part*3.7f)&1)?1.0f:-1.0f);
    float kick=(part==5)?205.0f:245.0f;
    dp.vx=ux*kick-uy*side*105.0f;dp.vy=uy*kick+ux*side*105.0f;
    dp.vz=190.0f+((float)((part*37)%3))*35.0f;
    dp.yaw=std::atan2(-uy,-ux);dp.spin=side*(5.0f+0.8f*(float)part);
    dp.land_z=z+4.0f;
    detached_parts_.push_back(dp);
}
void NpcSystem::collect_gl(GlScene&gl,const NpcCamera&cam,float px,float py) const{
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw;
    static GlNpcMesh native_mesh,euro_mesh,unarmored_mesh;static bool mesh_ready=false;
    if(!mesh_ready){
        auto build=[&](const NpcMeshTri* tris,int count)->GlNpcMesh{
            std::vector<GlNpcVertex> v;v.reserve((size_t)count*3);
            for(int i=0;i<count;i++){
                const NpcMeshTri&t=tris[i];
                float X[3]={t.ax,t.bx,t.cx},Y[3]={t.ay,t.by,t.cy},Z[3]={t.az,t.bz,t.cz};
                for(int k=0;k<3;k++){
                    GlNpcVertex q{};
                    q.x=X[k];q.y=Y[k];q.z=Z[k];
                    q.r=t.r/255.0f;q.g=t.g/255.0f;q.b=t.b/255.0f;
                    q.shade=t.shade/255.0f;q.group=(float)t.group;q.slot=(float)t.slot;
                    v.push_back(q);
                }
            }
            return gl.createNpcMesh(v);
        };
        {
            std::vector<NpcMeshTri> extra(NPC_NATIVE_TRIS,NPC_NATIVE_TRIS+NPC_NATIVE_TRI_COUNT);
            npc_append_native_weapons(extra);
            native_mesh=build(extra.data(),(int)extra.size());
        }
        {
            std::vector<NpcMeshTri> extra(NPC_EURO_TRIS,NPC_EURO_TRIS+NPC_EURO_TRI_COUNT);
            npc_append_native_weapons(extra);
            euro_mesh=build(extra.data(),(int)extra.size());
        }
        {
            std::vector<NpcMeshTri> extra(NPC_UNARMORED_TRIS,NPC_UNARMORED_TRIS+NPC_UNARMORED_TRI_COUNT);
            npc_append_native_weapons(extra);
            unarmored_mesh=build(extra.data(),(int)extra.size());
        }
        mesh_ready=true;
    }
    static std::vector<GlNpcInstance> native_inst,euro_inst,unarmored_inst;
    native_inst.clear();euro_inst.clear();unarmored_inst.clear();
    native_inst.reserve(64);euro_inst.reserve(64);unarmored_inst.reserve(16);
    std::vector<GlInstance> gore_boxes;
    std::vector<GlVertex> guitar_verts;
    std::vector<GlVertex> bottle_verts;
    guitar_verts.reserve(512);
    bottle_verts.reserve(512);
    auto push_gore=[&](float x,float y,float z,float sx,float sy,float sz,float rot,float r,float g,float b){
        GlInstance bi{};bi.x=x;bi.y=y;bi.z=z;bi.sx=sx;bi.sy=sy;bi.sz=sz;bi.rot=rot;
        bi.tr=r;bi.tg=g;bi.tb=b;bi.cr=bi.cg=bi.cb=1.0f;gore_boxes.push_back(bi);
    };
    for(auto&n:list_){
        float dx=n.x-px,dy=n.y-py;
        if(dx*dx+dy*dy>3200.0f*3200.0f)continue;
        float depth=fx*(n.x-cam.x)+fy*(n.y-cam.y)+fz*(0.0f-cam.z);
        float side=rx*(n.x-cam.x)+ry*(n.y-cam.y);
        if(depth<-90.0f)continue;
        if(depth>0.0f&&std::fabs(side)>depth*1.05f+90.0f)continue;
        int fac=0;
        if(settlements_&&n.home_settlement>=0&&n.home_settlement<settlements_->count()){
            const Settlement*ss=settlements_->get(n.home_settlement);if(ss)fac=ss->faction;
        }
        bool euro=(fac>=1&&fac<=4);
        float cf=n.dfx,sf=n.dfy;float fl=std::hypot(cf,sf);
        if(fl<1e-4f){cf=0.0f;sf=1.0f;}else{cf/=fl;sf/=fl;}
        float sw=n.walking?std::sin(n.walk_phase):0.0f;
        float legA=sw*0.60f,armA=sw*0.55f;
        bool sleeping=n.sleeping;
        GlNpcInstance in{};
        in.x=n.x;in.y=n.y;in.z=n.z;
        in.cf=cf;in.sf=sf;
        in.cArm=std::cos(armA);in.sArm=std::sin(armA);
        in.cLeg=std::cos(legA);in.sLeg=std::sin(legA);
        if(n.musician){in.cArm=1.0f;in.sArm=0.0f;in.cLeg=1.0f;in.sLeg=0.0f;}
        if(n.dancer){in.cArm=1.0f;in.sArm=0.0f;in.cLeg=1.0f;in.sLeg=0.0f;}
        bool bothLegs=n.leg_cut[0]&&n.leg_cut[1];
        bool bothArms=n.arm_cut[0]&&n.arm_cut[1];
        int lost=npc_parts_lost(n);
        float bodyDrop=(n.torso_cut?22.0f:0.0f)+(bothLegs?23.0f:0.0f);
        in.bob=(n.walking&&!sleeping)?((n.leg_cut[0]!=n.leg_cut[1])?std::fabs(std::sin(n.walk_phase*1.7f))*8.0f:std::fabs(sw)*1.9f):0.0f;
        in.sleeping=sleeping?1.0f:0.0f;
        in.sleepYaw=(n.bed_has&&n.bed_axis_x)?-1.5707963f:0.0f;
        in.sleepZ=(n.sleep_ground?0.0f:(n.bed_z+n.bed_top_z))+4.8f;
        in.hurt=(n.hurt>0.0f)?1.0f:0.0f;
        in.useFac=euro?1.0f:0.0f;
        int wk=0;
        if(n.musician)wk=(n.guitar_anim>0.03f)?7:0;
        else if(n.dancer&&n.on_deck)wk=8;
        else if(n.role>0&&!bothArms){
            if(n.template_unit&&n.template_type==3)wk=(n.ammo>0)?6:0;
            else if(n.grenadier)wk=(n.ammo>0&&n.attack_anim<=0.05f)?5:0;
            else if(n.musket)wk=(n.rifleman||n.sniper)?4:3;
            else wk=(n.role==2?2:1);
        }
        float wswing=0.0f;
        if(n.attack_anim>0.0f){float p=1.0f-std::clamp(n.attack_anim/0.36f,0.0f,1.0f);wswing=0.001f+0.998f*p;}
        float wcharge=0.0f;
        if(n.attack_windup>0.0f&&n.attack_windup_total>0.0f)wcharge=1.0f-std::clamp(n.attack_windup/n.attack_windup_total,0.0f,1.0f);
        in.weapon=n.sleeping?0.0f:(float)wk;
        in.swing=wswing;
        in.block=n.blocking?std::max(n.block_anim,0.60f):n.block_anim;
        in.pad=sleeping?(n.bed_has?n.bed_pillow:0.0f):wcharge;
        if(n.musician){
            in.weapon=(n.guitar_anim>0.03f)?7.0f:0.0f;
            in.swing=std::clamp(n.guitar_anim,0.0f,1.0f);
            in.block=0.0f;in.pad=n.music_time;
        }else if(n.dancer&&n.on_deck){
            in.weapon=8.0f;in.swing=0.0f;in.block=0.0f;in.pad=n.party_time;
            in.bob=std::fabs(std::sin(n.party_time*5.6f+n.dancer_style*0.7f))*4.6f;
        }
        in.headless=n.headless?1.0f:0.0f;
        int cutMask=0;
        if(n.torso_cut)cutMask|=1;
        if(n.arm_cut[0])cutMask|=2;
        if(n.arm_cut[1])cutMask|=4;
        if(n.leg_cut[0])cutMask|=8;
        if(n.leg_cut[1])cutMask|=16;
        if(n.arm_cut[1]&&!n.arm_cut[0])cutMask|=32;
        in.cutMask=(float)(cutMask|((int)n.regrow_mask<<6));
        in.regrow=(n.regrow_t>0.0f)?std::clamp(1.0f-n.regrow_t/0.6f,0.0f,1.0f):1.0f;
        float byaw=std::atan2(n.dfy,n.dfx);
        auto push_voxel_head=[&](float hx,float hy,float hz,float yaw){
            float hc=std::cos(yaw),hs=std::sin(yaw);
            auto hbox=[&](float lx,float ly,float lz,float sx,float sy,float sz,float r,float g,float b){
                float wx=hx+lx*hc-ly*hs,wy=hy+lx*hs+ly*hc;
                push_gore(wx,wy,hz+lz,sx,sy,sz,yaw,r,g,b);
            };
            hbox(0.0f,0.0f,0.0f,15.0f,15.0f,15.0f,0.60f,0.45f,0.31f);
            hbox(-0.5f,0.0f,6.2f,15.6f,15.6f,4.4f,0.20f,0.105f,0.055f);
            hbox(-6.8f,0.0f,1.0f,2.5f,15.4f,12.0f,0.18f,0.095f,0.05f);
            hbox(7.7f,-3.4f,1.5f,1.2f,2.8f,2.6f,0.93f,0.92f,0.87f);
            hbox(7.7f,3.4f,1.5f,1.2f,2.8f,2.6f,0.93f,0.92f,0.87f);
            hbox(8.4f,-3.4f,1.4f,0.8f,1.4f,1.4f,0.06f,0.05f,0.05f);
            hbox(8.4f,3.4f,1.4f,0.8f,1.4f,1.4f,0.06f,0.05f,0.05f);
            hbox(7.7f,0.0f,-3.4f,1.1f,5.2f,1.4f,0.28f,0.06f,0.05f);
            hbox(8.6f,0.0f,-0.5f,2.0f,2.0f,2.4f,0.66f,0.50f,0.36f);
        };
        auto blood_jet=[&](float bx,float by,float bz,float phase,int drops,float spread,float sizeMul){
            for(int k=0;k<drops;k++){
                float ph=std::fmod(n.blood_t*1.35f+phase+(float)k*0.173f,1.0f);
                float zrel=205.0f*ph-250.0f*ph*ph;
                if(zrel<2.0f)continue;
                float ang=(float)k*2.39996f+phase*3.1f+n.blood_t*1.8f;
                float rad=6.0f+ph*spread;
                float sz=(3.0f+3.8f*(1.0f-ph))*sizeMul;
                push_gore(bx+std::cos(ang)*rad,by+std::sin(ang)*rad,bz+zrel,sz,sz,sz,ang,0.62f,0.035f,0.045f);
            }
        };
        if(n.headless){
            if(!n.torso_cut){
                float nz=n.z+46.0f-(bothLegs?23.0f:0.0f);
                push_gore(n.x,n.y,nz,10.0f,10.0f,6.0f,byaw,0.52f,0.05f,0.06f);
                blood_jet(n.x,n.y,nz,0.0f,8+2*lost,85.0f,1.0f+0.06f*lost);
            }
        }else if(n.torso_cut){
            push_voxel_head(n.x,n.y,n.z+31.0f-(bothLegs?23.0f:0.0f),byaw);
        }
        if(n.torso_cut){
            float tz=n.z+23.0f-(bothLegs?23.0f:0.0f);
            push_gore(n.x,n.y,tz,12.0f,6.0f,6.0f,byaw,0.52f,0.05f,0.06f);
            blood_jet(n.x,n.y,tz,0.21f,6+2*lost,70.0f,1.0f+0.06f*lost);
        }
        if(n.arm_cut[0]||n.arm_cut[1]){
            for(int a=0;a<2;a++)if(n.arm_cut[a]){
                float ly=(a==0?12.0f:-12.0f);
                float wx=n.x+1.2f*cf-ly*sf,wy=n.y+1.2f*sf+ly*cf;
                float wz=n.z+41.0f-bodyDrop;
                push_gore(wx,wy,wz,7.0f,7.0f,7.0f,byaw,0.52f,0.05f,0.06f);
                blood_jet(wx,wy,wz,0.37f+a*0.23f,5+2*lost,55.0f,1.0f+0.06f*lost);
            }
        }
        if(n.leg_cut[0]||n.leg_cut[1]){
            for(int l=0;l<2;l++)if(n.leg_cut[l]){
                float ly=(l==0?2.5f:-2.5f);
                float wx=n.x+1.5f*cf-ly*sf,wy=n.y+1.5f*sf+ly*cf;
                float wz=n.z+22.0f;
                push_gore(wx,wy,wz,6.0f,6.0f,6.0f,byaw,0.52f,0.05f,0.06f);
                blood_jet(wx,wy,wz,0.53f+l*0.19f,5+2*lost,50.0f,1.0f+0.06f*lost);
            }
        }
        if(fac>=1&&fac<=4){
            in.coatR=NPC_FAC_COAT[fac][0]/255.0f;in.coatG=NPC_FAC_COAT[fac][1]/255.0f;in.coatB=NPC_FAC_COAT[fac][2]/255.0f;
            in.accR=NPC_FAC_ACC[fac][0]/255.0f;in.accG=NPC_FAC_ACC[fac][1]/255.0f;in.accB=NPC_FAC_ACC[fac][2]/255.0f;
        } else {in.coatR=in.coatG=in.coatB=1.0f;in.accR=in.accG=in.accB=1.0f;}
        if(n.no_armor)unarmored_inst.push_back(in);
        else if(euro)euro_inst.push_back(in);else native_inst.push_back(in);
        if(n.musician&&n.guitar_anim>0.01f&&!n.torso_cut&&!n.headless&&!(n.arm_cut[0]&&n.arm_cut[1])){
            float gp=std::clamp(n.guitar_anim,0.0f,1.0f);
            float ge=gp*gp*(3.0f-2.0f*gp);
            float arc=std::sin(ge*3.14159265f);
            float t=n.music_time;
            float strum=std::sin(t*10.5f);
            float lx=-12.0f*(1.0f-ge)+18.5f*ge+10.0f*arc+ge*0.7f*strum;
            float ly=-8.0f*(1.0f-ge)-3.0f*ge-16.0f*arc;
            float lz=34.0f*(1.0f-ge)+40.5f*ge+3.0f*arc+ge*0.8f*std::sin(t*2.2f)+ge*0.4f*std::sin(t*5.2f);
            float roll=-1.15f*(1.0f-ge)-0.35f*ge-0.30f*arc+ge*0.035f*std::sin(t*1.9f)+ge*0.018f*strum;
            float yaw=-1.35f*(1.0f-ge)-0.35f*arc+ge*0.05f*std::sin(t*1.35f);
            float pitch=ge*0.06f*std::sin(t*2.6f);
            float cr=std::cos(roll),sr=std::sin(roll),cy=std::cos(yaw),sy=std::sin(yaw),cp=std::cos(pitch),sp=std::sin(pitch);
            auto guitar_point=[&](float gx,float gy,float gz,float &wx,float &wy,float &wz){
                float y1=gy*cr-gz*sr;
                float z1=gy*sr+gz*cr;
                float x2=gx*cy-y1*sy;
                float y2=gx*sy+y1*cy;
                float x3=x2*cp+z1*sp;
                float z3=-x2*sp+z1*cp;
                float nlx=lx+x3,nly=ly+y2,nlz=lz+z3;
                wx=n.x+nlx*cf-nly*sf;
                wy=n.y+nlx*sf+nly*cf;
                wz=n.z+nlz;
            };
            for(int gi=0;gi<GUITAR_TRI_COUNT;gi++){
                const GuitarTri &gtri=GUITAR_TRIS[gi];
                const float gx[3]={gtri.ax,gtri.bx,gtri.cx},gy[3]={gtri.ay,gtri.by,gtri.cy},gz[3]={gtri.az,gtri.bz,gtri.cz};
                for(int k=0;k<3;k++){
                    GlVertex q{};
                    guitar_point(gx[k],gy[k],gz[k],q.x,q.y,q.z);
                    q.r=gtri.r/255.0f;q.g=gtri.g/255.0f;q.b=gtri.b/255.0f;q.a=1.0f;
                    q.u=q.v=0.0f;q.aux0=0.0f;q.aux1=1.0f;
                    guitar_verts.push_back(q);
                }
            }
        }
    }
    // Party bottles fly around the dancers in ship-local coordinates.
    if(!party_bottles_.empty()){
        float sca=std::cos(party_ship_angle_),ssa=std::sin(party_ship_angle_);
        for(const auto&b:party_bottles_){
            float cx=std::cos(b.rotx),sx=std::sin(b.rotx);
            float cy=std::cos(b.roty),sy=std::sin(b.roty);
            float cz=std::cos(b.rotz),sz=std::sin(b.rotz);
            auto bottle_pt=[&](float gx,float gy,float gz,float&wx,float&wy,float&wz){
                float y1=gy*cx-gz*sx;
                float z1=gy*sx+gz*cx;
                float x2=gx*cy+z1*sy;
                float z2=-gx*sy+z1*cy;
                float x3=x2*cz-y1*sz;
                float y3=x2*sz+y1*cz;
                float lx=b.x+x3,ly=b.y+y3,lz=b.z+z2;
                wx=party_ship_x_+lx*sca-ly*ssa;
                wy=party_ship_y_+lx*ssa+ly*sca;
                wz=lz;
            };
            for(int gi=0;gi<BOTTLE_TRI_COUNT;gi++){
                const BottleTri&bt=BOTTLE_TRIS[gi];
                const float gx[3]={bt.ax,bt.bx,bt.cx},gy[3]={bt.ay,bt.by,bt.cy},gz[3]={bt.az,bt.bz,bt.cz};
                for(int k=0;k<3;k++){
                    GlVertex q{};
                    bottle_pt(gx[k],gy[k],gz[k],q.x,q.y,q.z);
                    q.r=bt.r/255.0f;q.g=bt.g/255.0f;q.b=bt.b/255.0f;q.a=1.0f;
                    q.u=q.v=0.0f;q.aux0=0.0f;q.aux1=1.0f;
                    bottle_verts.push_back(q);
                }
            }
        }
    }
    // Detached body parts live at system scope: they fly, bounce and land
    // independently of the NPC, so they persist even if the NPC dies.
    for(const auto&p:detached_parts_){
        float px=p.x,py=p.y,pz=p.z;
        float pyaw=p.yaw,pc=std::cos(pyaw),ps=std::sin(pyaw);
        auto lbox=[&](float lx,float lz,float sx,float sy,float sz,float r,float g,float b){
            push_gore(px+lx*pc,py+lx*ps,pz+lz,sx,sy,sz,pyaw,r,g,b);
        };
        auto gjet=[&](float bx,float by,float bz,float phase,int drops,float spread,float sizeMul){
            float bt=clock_;
            for(int k=0;k<drops;k++){
                float ph=std::fmod(bt*1.35f+phase+(float)k*0.173f,1.0f);
                float zrel=205.0f*ph-250.0f*ph*ph;
                if(zrel<2.0f)continue;
                float ang=(float)k*2.39996f+phase*3.1f+bt*1.8f;
                float rad=6.0f+ph*spread;
                float sz=(3.0f+3.8f*(1.0f-ph))*sizeMul;
                push_gore(bx+std::cos(ang)*rad,by+std::sin(ang)*rad,bz+zrel,sz,sz,sz,ang,0.62f,0.035f,0.045f);
            }
        };
        if(p.kind==0){
            auto hbox=[&](float lx,float ly,float lz,float sx,float sy,float sz,float r,float g,float b){
                float wx=px+lx*pc-ly*ps,wy=py+lx*ps+ly*pc;
                push_gore(wx,wy,pz+lz,sx,sy,sz,pyaw,r,g,b);
            };
            hbox(0.0f,0.0f,0.0f,15.0f,15.0f,15.0f,0.60f,0.45f,0.31f);
            hbox(-0.5f,0.0f,6.2f,15.6f,15.6f,4.4f,0.20f,0.105f,0.055f);
            hbox(-6.8f,0.0f,1.0f,2.5f,15.4f,12.0f,0.18f,0.095f,0.05f);
            hbox(7.7f,-3.4f,1.5f,1.2f,2.8f,2.6f,0.93f,0.92f,0.87f);
            hbox(7.7f,3.4f,1.5f,1.2f,2.8f,2.6f,0.93f,0.92f,0.87f);
            hbox(8.4f,-3.4f,1.4f,0.8f,1.4f,1.4f,0.06f,0.05f,0.05f);
            hbox(8.4f,3.4f,1.4f,0.8f,1.4f,1.4f,0.06f,0.05f,0.05f);
            hbox(7.7f,0.0f,-3.4f,1.1f,5.2f,1.4f,0.28f,0.06f,0.05f);
            hbox(8.6f,0.0f,-0.5f,2.0f,2.0f,2.4f,0.66f,0.50f,0.36f);
            gjet(px,py,pz-3.0f,0.67f,4,22.0f,1.0f);
        }else if(p.kind==1||p.kind==2){
            lbox(0.0f,0.0f,20.0f,7.0f,7.0f,0.60f,0.45f,0.31f);
            lbox(10.0f,0.0f,4.0f,7.2f,7.2f,0.55f,0.40f,0.27f);
            lbox(-10.0f,0.0f,3.5f,7.3f,7.3f,0.55f,0.05f,0.06f);
            gjet(px-10.0f*pc,py-10.0f*ps,pz,0.37f,4,32.0f,1.0f);
        }else if(p.kind==3||p.kind==4){
            if(p.landed){
                lbox(0.0f,0.0f,21.0f,8.0f,7.0f,0.28f,0.22f,0.17f);
                lbox(9.5f,0.0f,5.0f,8.2f,7.2f,0.14f,0.11f,0.09f);
                lbox(-10.0f,0.0f,3.2f,7.4f,7.4f,0.55f,0.05f,0.06f);
            }else{
                lbox(0.0f,0.0f,8.0f,8.0f,21.0f,0.28f,0.22f,0.17f);
                lbox(0.0f,-10.0f,8.0f,8.0f,5.0f,0.14f,0.11f,0.09f);
                lbox(0.0f,10.0f,5.0f,7.5f,7.5f,0.55f,0.05f,0.06f);
            }
            gjet(px,py,pz+3.0f,0.53f,4,30.0f,1.0f);
        }else{
            float cr=0.42f,cg=0.32f,cb=0.22f;
            if(p.fac>=1&&p.fac<=4){cr=NPC_FAC_COAT[p.fac][0]/255.0f;cg=NPC_FAC_COAT[p.fac][1]/255.0f;cb=NPC_FAC_COAT[p.fac][2]/255.0f;}
            lbox(0.0f,0.0f,18.0f,14.0f,10.0f,cr,cg,cb);
            lbox(-8.0f,0.0f,3.5f,12.0f,8.0f,0.55f,0.05f,0.06f);
            lbox(8.0f,0.0f,3.5f,12.0f,8.0f,0.55f,0.05f,0.06f);
            gjet(px-8.0f*pc,py-8.0f*ps,pz,0.41f,4,35.0f,1.0f);
        }
    }
    if(!native_inst.empty())gl.drawNpcInstances(native_mesh,native_inst,
        NPC_NATIVE_MODEL_HIP_X,NPC_NATIVE_MODEL_HIP_Z,NPC_NATIVE_MODEL_ARM_X,NPC_NATIVE_MODEL_ARM_Z,NPC_NATIVE_MODEL_SHOULDER_Y);
    if(!euro_inst.empty())gl.drawNpcInstances(euro_mesh,euro_inst,
        NPC_EURO_MODEL_HIP_X,NPC_EURO_MODEL_HIP_Z,NPC_EURO_MODEL_ARM_X,NPC_EURO_MODEL_ARM_Z,NPC_EURO_MODEL_SHOULDER_Y);
    if(!unarmored_inst.empty())gl.drawNpcInstances(unarmored_mesh,unarmored_inst,
        NPC_UNARMORED_MODEL_HIP_X,NPC_UNARMORED_MODEL_HIP_Z,NPC_UNARMORED_MODEL_ARM_X,NPC_UNARMORED_MODEL_ARM_Z,NPC_UNARMORED_MODEL_SHOULDER_Y);
    if(!guitar_verts.empty())gl.drawWorldMesh(guitar_verts);
    if(!bottle_verts.empty())gl.drawWorldMesh(bottle_verts);
    if(!gore_boxes.empty())gl.drawBoxes(gore_boxes);
}
void NpcSystem::collect(int W,int H,const NpcCamera&cam,float px,float py,
                        SDL_Texture *sheet,SDL_Texture *silhouette,std::vector<SceneTri>&out) const{
    (void)sheet;(void)silhouette;
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw;
    for(auto&n:list_){
        float dx=n.x-px,dy=n.y-py;
        if(dx*dx+dy*dy>3200.0f*3200.0f)continue;
        float depth=fx*(n.x-cam.x)+fy*(n.y-cam.y)+fz*(0.0f-cam.z);
        float side=rx*(n.x-cam.x)+ry*(n.y-cam.y);
        if(depth<-90.0f)continue;
        if(depth>0.0f&&std::fabs(side)>depth*1.05f+90.0f)continue;
        // A camp owned by a European power wears that power's colours.
        int fac=0;
        if(settlements_&&n.home_settlement>=0&&n.home_settlement<settlements_->count()){
            const Settlement*ss=settlements_->get(n.home_settlement);if(ss)fac=ss->faction;
        }
        bool euro=(fac>=1&&fac<=4);
        const NpcMeshTri* mtris=euro?NPC_EURO_TRIS:NPC_NATIVE_TRIS;
        int mtricount=euro?NPC_EURO_TRI_COUNT:NPC_NATIVE_TRI_COUNT;
        float hipx=euro?NPC_EURO_MODEL_HIP_X:NPC_NATIVE_MODEL_HIP_X;
        float hipz=euro?NPC_EURO_MODEL_HIP_Z:NPC_NATIVE_MODEL_HIP_Z;
        float armx=euro?NPC_EURO_MODEL_ARM_X:NPC_NATIVE_MODEL_ARM_X;
        float armz=euro?NPC_EURO_MODEL_ARM_Z:NPC_NATIVE_MODEL_ARM_Z;
        float shy=euro?NPC_EURO_MODEL_SHOULDER_Y:NPC_NATIVE_MODEL_SHOULDER_Y;
        float cf=n.dfx,sf=n.dfy;float fl=std::hypot(cf,sf);
        if(fl<1e-4f){cf=0.0f;sf=1.0f;}else{cf/=fl;sf/=fl;}
        bool sleeping=n.sleeping;
        float sw=n.walking?std::sin(n.walk_phase):0.0f;
        float legA=sw*0.60f,armA=sw*0.55f;
        float bob=(n.walking&&!sleeping)?std::fabs(std::sin(n.walk_phase))*1.9f:0.0f;
        bool hurt=n.hurt>0.0f;
        for(int ti=0;ti<mtricount;ti++){
            const NpcMeshTri&t=mtris[ti];
            int cr=t.r,cg=t.g,cb=t.b;
            if(fac>=1&&fac<=4){
                if(t.slot==1){
                    cr=NPC_FAC_COAT[fac][0]*t.shade/255;cg=NPC_FAC_COAT[fac][1]*t.shade/255;cb=NPC_FAC_COAT[fac][2]*t.shade/255;
                } else if(t.slot==2){
                    cr=NPC_FAC_ACC[fac][0]*t.shade/255;cg=NPC_FAC_ACC[fac][1]*t.shade/255;cb=NPC_FAC_ACC[fac][2]*t.shade/255;
                }
            }
            if(hurt){
                cr=(int)(cr*0.55f+200*0.45f);cg=(int)(cg*0.55f+40*0.45f);cb=(int)(cb*0.55f+30*0.45f);
            }
            Uint8 rr=(Uint8)std::clamp(cr,0,255),gg=(Uint8)std::clamp(cg,0,255),bb=(Uint8)std::clamp(cb,0,255);
            float pp[3][3]={{t.ax,t.ay,t.az},{t.bx,t.by,t.bz},{t.cx,t.cy,t.cz}};
            for(int vi=0;vi<3;vi++){
                float x=pp[vi][0],y=pp[vi][1],z=pp[vi][2];
                if(sleeping){
                    if(t.group==1||t.group==2){
                        // Fold the arms down along the body for lying on the back.
                        const float a=1.5707963f;
                        float dx2=x-armx,dz2=z-armz;
                        x=armx+dx2*std::cos(a)+dz2*std::sin(a);
                        z=armz-dx2*std::sin(a)+dz2*std::cos(a);
                    }
                    pp[vi][0]=x;pp[vi][1]=y;pp[vi][2]=z;
                } else {
                    if(t.group==1||t.group==2){
                        int sgn=(t.group==1?1:-1);
                        float px2=armx,py2=sgn*shy;
                        float dx2=x-px2,dy2=y-py2;
                        x=px2+dx2*std::cos(armA)-dy2*std::sin(armA);
                        y=py2+dx2*std::sin(armA)+dy2*std::cos(armA);
                    } else if(t.group==3||t.group==4){
                        float a=(t.group==3?-legA:legA);
                        float px2=hipx,pz2=hipz;
                        float dx2=x-px2,dz2=z-pz2;
                        x=px2+dx2*std::cos(a)+dz2*std::sin(a);
                        z=pz2-dx2*std::sin(a)+dz2*std::cos(a);
                    }
                    z+=bob;
                    pp[vi][0]=x;pp[vi][1]=y;pp[vi][2]=z;
                }
            }
            float wp[3][3];
            if(sleeping){
                const float ss=0.80f;
                float syaw=(n.bed_has&&n.bed_axis_x)?-1.5707963f:0.0f;
                float scy=std::cos(syaw),ssy=std::sin(syaw);
                float base=(n.sleep_ground?0.0f:(n.bed_z+n.bed_top_z))+4.8f;
                for(int vi=0;vi<3;vi++){
                    float lx=pp[vi][1]*ss,ly=(pp[vi][2]-32.0f)*ss;
                    float pl=(n.bed_has&&n.bed_pillow>0.0f)?std::clamp((ly-6.0f)/10.0f,0.0f,1.0f)*n.bed_pillow:0.0f;
                    wp[vi][0]=n.x+lx*scy-ly*ssy;
                    wp[vi][1]=n.y+lx*ssy+ly*scy;
                    wp[vi][2]=n.z+base+pp[vi][0]*ss+pl;
                }
            } else {
                for(int vi=0;vi<3;vi++){
                    float x=pp[vi][0],y=pp[vi][1];
                    wp[vi][0]=n.x+(x*cf-y*sf);
                    wp[vi][1]=n.y+(x*sf+y*cf);
                    wp[vi][2]=n.z+pp[vi][2];
                }
            }
            addSolidTri(out,wp,rr,gg,bb,cam,W,H,t.slot==3?2.2f:(t.slot==4?0.9f:0.0f));
        }
    }
    // Healing grenades: the MEDICINE item icon extruded into a 3D packet: the
    // same icon on both faces, black walls where the alpha silhouette ends.
    if((med_icon_&&med_w_>0&&med_h_>0&&!med_alpha_.empty())||(pome_icon_&&pome_w_>0&&pome_h_>0&&!pome_alpha_.empty())){
        float fwx=cyw,fwy=syw;               // camera forward (horizontal)
        float rgx=-syw,rgy=cyw;              // camera right (horizontal)
        for(auto&g:heal_grenades_){
            SDL_Texture* gicon=(g.kind==1)?pome_icon_:med_icon_;
            const std::vector<uint8_t>& galpha=(g.kind==1)?pome_alpha_:med_alpha_;
            int gw=(g.kind==1)?pome_w_:med_w_, gh=(g.kind==1)?pome_h_:med_h_;
            if(!gicon||gw<=0||gh<=0||galpha.empty())continue;
            float u=std::clamp(g.t/g.dur,0.0f,1.0f);
            float x=g.sx+(g.tx-g.sx)*u, y=g.sy+(g.ty-g.sy)*u;
            float z=52.0f*(1.0f-u)+18.0f*u+std::sin(3.14159265f*u)*150.0f;
            const int NCELL=10;
            float size=46.0f,cs=size/NCELL,thick=9.0f;
            auto occ=[&](int i,int j)->bool{
                if(i<0||j<0||i>=NCELL||j>=NCELL)return false;
                int mx=(int)((i+0.5f)/NCELL*gw),my=(int)((j+0.5f)/NCELL*gh);
                if(mx<0||my<0||mx>=gw||my>=gh)return false;
                return galpha[(size_t)my*gw+mx]>30;
            };
            auto corner=[&](float lx,float ly,float depth,float o[3]){
                o[0]=x+rgx*lx+fwx*depth;o[1]=y+rgy*lx+fwy*depth;o[2]=z+ly;
            };
            for(int j=0;j<NCELL;j++)for(int i=0;i<NCELL;i++){
                if(!occ(i,j))continue;
                float lx=-size/2+i*cs, ly=-size/2+j*cs;
                float u0=(float)i/NCELL,u1=(float)(i+1)/NCELL;
                float v0=1.0f-(float)(j+1)/NCELL,v1=1.0f-(float)j/NCELL;
                float uvF[4][2]={{u0,v0},{u1,v0},{u1,v1},{u0,v1}};
                float lc[4][2]={{lx,ly+cs},{lx+cs,ly+cs},{lx+cs,ly},{lx,ly}};
                float qF[4][3],qB[4][3];
                for(int k=0;k<4;k++)corner(lc[k][0],lc[k][1],-thick*0.5f,qF[k]);
                addQuadRaw(out,qF,uvF,gicon,cam,W,H);
                for(int k=0;k<4;k++)corner(lc[k][0],lc[k][1],thick*0.5f,qB[k]);
                addQuadRaw(out,qB,uvF,gicon,cam,W,H);
                static const int nb[4][2]={{-1,0},{1,0},{0,-1},{0,1}};
                for(int d=0;d<4;d++){
                    int ni=i+nb[d][0],nj=j+nb[d][1];
                    if(occ(ni,nj))continue;
                    float e0[2],e1[2];
                    if(d==0){e0[0]=lx;e0[1]=ly;e1[0]=lx;e1[1]=ly+cs;}
                    else if(d==1){e0[0]=lx+cs;e0[1]=ly;e1[0]=lx+cs;e1[1]=ly+cs;}
                    else if(d==2){e0[0]=lx;e0[1]=ly;e1[0]=lx+cs;e1[1]=ly;}
                    else{e0[0]=lx;e0[1]=ly+cs;e1[0]=lx+cs;e1[1]=ly+cs;}
                    float wq[4][3];
                    corner(e0[0],e0[1],-thick*0.5f,wq[0]);
                    corner(e1[0],e1[1],-thick*0.5f,wq[1]);
                    corner(e1[0],e1[1], thick*0.5f,wq[2]);
                    corner(e0[0],e0[1], thick*0.5f,wq[3]);
                    static const float zerouv[4][2]={{0,0},{0,0},{0,0},{0,0}};
                    size_t before=out.size();
                    addQuadRaw(out,wq,zerouv,nullptr,cam,W,H);
                    for(size_t t=before;t<out.size();t++){out[t].r=12;out[t].g=12;out[t].b=14;}
                }
            }
        }
    }
}

#include "saveio.hpp"
int NpcSystem::pick_conquered(const NpcCamera&cam,float reach) const{
    float cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float dx=std::cos(cam.yaw)*cp,dy=std::sin(cam.yaw)*cp,dz=sp;
    float best=reach+1.0f;int hit=-1;
    for(size_t i=0;i<list_.size();i++){
        const Npc&n=list_[i];if(!n.conquered)continue;
        float ox=cam.x-n.x,oy=cam.y-n.y,oz=cam.z-32.0f;
        float t=-(ox*dx+oy*dy+oz*dz);if(t<0.0f||t>reach)continue;
        float px=ox+dx*t,py=oy+dy*t,pz=oz+dz*t;
        if(px*px+py*py+pz*pz<24.0f*24.0f&&t<best){best=t;hit=(int)i;}
    }
    return hit;
}
int NpcSystem::inv_item(int idx,int slot,int&count,int*grade) const{
    if(idx<0||idx>=(int)list_.size()||slot<0||slot>=16)return 0;count=list_[idx].inv_count[slot];if(grade)*grade=list_[idx].inv_grade[slot];return list_[idx].inv[slot];
}
bool NpcSystem::inv_take(int idx,int slot,int&id,int&count,int*grade){
    if(idx<0||idx>=(int)list_.size()||slot<0||slot>=16)return false;
    id=list_[idx].inv[slot];count=list_[idx].inv_count[slot];if(grade)*grade=list_[idx].inv_grade[slot];list_[idx].inv[slot]=0;list_[idx].inv_count[slot]=0;return id!=0&&count>0;
}
bool NpcSystem::inv_add(int idx,int id,int count,int grade){
    if(idx<0||idx>=(int)list_.size()||id<=0||count<=0)return false;
    auto &n=list_[idx];
    for(int i=0;i<16&&count>0;i++)if(n.inv[i]==id&&n.inv_count[i]<100){int k=std::min(count,100-n.inv_count[i]);if(grade>=0){if(n.inv_grade[i]<0)n.inv_grade[i]=grade;else n.inv_grade[i]=quality_merge(n.inv_grade[i],n.inv_count[i],grade,k);}n.inv_count[i]+=k;count-=k;}
    for(int i=0;i<16&&count>0;i++)if(n.inv[i]==0){int k=std::min(count,100);n.inv[i]=id;n.inv_count[i]=k;n.inv_grade[i]=grade;count-=k;}
    return count==0;
}
std::string NpcSystem::npc_name(int idx) const{return idx>=0&&idx<(int)list_.size()?list_[idx].name:"";}
bool NpcSystem::npc_is_musician(int idx) const{return idx>=0&&idx<(int)list_.size()&&list_[idx].musician;}
int NpcSystem::npc_role(int idx) const{return idx>=0&&idx<(int)list_.size()?list_[idx].role:0;}
float NpcSystem::npc_hunger(int idx) const{return idx>=0&&idx<(int)list_.size()?list_[idx].hunger:0;}
int NpcSystem::npc_settlement_id(int idx) const{return idx>=0&&idx<(int)list_.size()?list_[idx].settlement_id:(-1);}
std::string NpcSystem::npc_settlement_name(int idx) const{return idx>=0&&idx<(int)list_.size()?list_[idx].settlement_name:"";}
float NpcSystem::npc_skill(int idx,int skill) const{if(idx<0||idx>=(int)list_.size())return 0;auto&n=list_[idx];return skill==0?n.axe_skill:skill==1?n.farming_skill:skill==2?n.shooting_skill:skill==3?n.movement_skill:skill==4?n.research_skill:n.smithing_skill;}
// ---- Daily horse care in European wheat settlements: the farmer has a
// random chance of feeding two horses wheat (taken from the camp's own
// wheat), which triggers reproduction.  Only while the settlement has 10 or
// fewer horses around it. -------------------------------------------------
void NpcSystem::settlement_horses_daily(){
    if(!settlements_||!horses_||!chests_)return;
    for(int si=0;si<settlements_->count();si++){
        const Settlement*sm=settlements_->get(si);if(!sm)continue;
        int f=sm->faction;if(f<1||f>4)continue;
        bool wheat=(sm->food_kind==0);
        if(!wheat)for(auto&fl:sm->fields)if(fl.active&&(fl.kind==0||fl.target_kind==0)){wheat=true;break;}
        if(!wheat)continue;
        float camp_r=std::max(100.0f,sm->ring*32.0f*1.15f);
        float area=camp_r+500.0f;
        int cnt=horses_->count_horses_near(sm->x,sm->y,area);
        if(cnt>10)continue;   // feed only while 10 or fewer horses
        if(frand()>=0.35f)continue;   // random chance the farmer feeds them today
        // two wheat-feed units from the camp's own supply: raw wheat if the
        // chest has it, otherwise bread baked from the camp's wheat harvest
        static const int FEED_IDS[2]={ITEM_WHEAT,ITEM_BREAD};
        int need=2;
        for(int k=0;k<chests_->count()&&need>0;k++){
            const ChestEntity*c=chests_->get(k);if(!c)continue;
            float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;
            if(std::hypot(cx-sm->x,cy-sm->y)>2500.0f)continue;
            for(int id:FEED_IDS){
                if(need<=0)break;
                int have=chests_->count_of(k,id);if(have<=0)continue;
                int g=3;int got=chests_->take(k,id,std::min(need,have),g);
                need-=got;
            }
        }
        if(need>0){
            for(auto&q:list_){
                if(need<=0)break;
                if(q.health<=0||q.home_settlement!=si||q.role!=0||q.job!=0)continue;
                for(int id:FEED_IDS){
                    if(need<=0)break;
                    int have=npc_item_count(q,id);if(have<=0)continue;
                    int g=3;int got=npc_take_item(q,id,std::min(need,have),&g);
                    need-=got;
                }
            }
        }
        if(need>0)continue;
        if(horses_->start_npc_breeding(sm->x,sm->y,area)){
            if(std::getenv("BP_TRACE"))fprintf(stderr,"HORSES fed camp=%d (%s) count=%d -> breeding\n",si,faction_name(f),cnt);
        }
    }
}
// ---- AI research: European empires hire one researcher per settlement, the
// commander builds the research bench, and the empire randomly researches one
// card at a time until the whole tree is done. ------------------------------
int NpcSystem::faction_coins(int fac) const{
    if(!chests_||!settlements_)return 0;
    ensure_chest_cache();
    int total=0;
    for(int k=0;k<chests_->count();k++){
        if(chest_owner_fac(k)!=fac)continue;
        total+=chests_->count_of(k,ITEM_COIN);
    }
    return total;
}
int NpcSystem::faction_take_coins(int fac,int amount){
    if(!chests_||!settlements_||amount<=0)return 0;
    if(faction_coins(fac)<amount)return 0;
    ensure_chest_cache();
    int left=amount;
    for(int k=0;k<chests_->count()&&left>0;k++){
        if(chest_owner_fac(k)!=fac)continue;
        int have=chests_->count_of(k,ITEM_COIN);if(have<=0)continue;
        int g=3;int got=chests_->take(k,ITEM_COIN,std::min(left,have),g);
        left-=got;
    }
    return amount-left;
}
int NpcSystem::ai_research_done(int f) const{return (f>=1&&f<=4)?ai_res_[f].doneCount():0;}
int NpcSystem::ai_research_spent(int f) const{return (f>=1&&f<=4)?ai_spent_[f]:0;}
int NpcSystem::ai_research_active(int f) const{return (f>=1&&f<=4)?ai_res_[f].active:-1;}
float NpcSystem::ai_research_pts(int f) const{return (f>=1&&f<=4)?ai_res_[f].pts:0.0f;}
int NpcSystem::ai_research_researchers(int f) const{
    int n=0;
    for(auto&q:list_){
        if(q.health<=0||q.role!=0||q.job!=3)continue;
        const Settlement*qs=settlements_?settlements_->get(q.home_settlement):nullptr;
        if(qs&&qs->faction==f)n++;
    }
    return n;
}
int NpcSystem::ai_research_benches(int f) const{
    int n=0;
    if(!settlements_||!workbenches_)return 0;
    for(int si=0;si<settlements_->count();si++){
        const Settlement*s=settlements_->get(si);
        if(!s||s->faction!=f)continue;
        if(workbenches_->has_kind_near(s->x,s->y,7,2500.0f))n++;
    }
    return n;
}
void NpcSystem::work_researcher(Npc&n,int idx,float dt){
    (void)idx;
    if(!workbenches_||!settlements_)return;
    const Settlement*hs=settlements_->get(n.home_settlement);
    int f=hs?hs->faction:0;
    if(f<1||f>4||f==player_faction_)return;   // player's own researchers use the research UI
    float bx=0,by=0;
    if(workbenches_->nearest_kind(n.home_x,n.home_y,7,2500.0f,bx,by))
        walk_to(n,bx,by,34.0f,dt);
}
void NpcSystem::work_commander(Npc&n,int idx,float dt){
    (void)idx;
    (void)dt;
    for(size_t i=0;i<bench_orders_.size();i++){
        BenchOrder&o=bench_orders_[i];
        if(o.si!=n.home_settlement)continue;
        float tx=(o.tx+.5f)*32.0f,ty=(o.ty+.5f)*32.0f;
        if(walk_to(n,tx,ty,26.0f,dt))return;
        int f=0;
        if(settlements_){const Settlement*s=settlements_->get(o.si);if(s)f=s->faction;}
        bool ok=workbenches_&&workbenches_->place(o.tx,o.ty,0,o.rot,7);
        if(std::getenv("BP_TRACE"))fprintf(stderr,"AI BENCH %s camp=%d tile=%d,%d %s\n",faction_name(f),o.si,o.tx,o.ty,ok?"placed":"FAILED");
        bench_orders_.erase(bench_orders_.begin()+i);
        return;
    }
}
void NpcSystem::ai_research_update(float dt){
    if(!settlements_||!chests_||!workbenches_)return;
    ai_order_timer_-=dt;
    bool do_orders=false;
    if(ai_order_timer_<=0.0f){ai_order_timer_=std::max(1.0f,dt*2.0f);do_orders=true;}
    int pf=player_faction_;
    for(int f=1;f<=4;f++){
        if(f==pf){ai_reserve_[f]=0;continue;}
        // progress with this empire's researchers (all settlements contribute)
        int rn=0;float rs=0.0f;
        for(auto&q:list_){
            if(q.health<=0||q.role!=0||q.job!=3)continue;
            const Settlement*qs=settlements_->get(q.home_settlement);
            if(!qs||qs->faction!=f)continue;
            rn++;rs+=std::max(0.25f,q.research_skill);
        }
        ai_res_[f].update(dt,rn,rs);
        if(ai_res_[f].justCompleted>=0){
            if(std::getenv("BP_TRACE"))fprintf(stderr,"AI RESEARCH %s completed %s (%d/%d)\n",faction_name(f),ai_res_[f].card(ai_res_[f].justCompleted).name,ai_res_[f].doneCount(),ResearchSystem::N);
            ai_res_[f].justCompleted=-1;
        }
        if(!do_orders)continue;   // heavy economic pass runs about once a second
        // Every AI European camp sets up its own export supply line: one
        // non-sellable chest becomes COIN, and every sellable chest-category
        // resource in the camp is toggled ON for its Courier.
        for(int si=0;si<settlements_->count();si++){
            Settlement*sm=settlements_->get_mut(si);
            if(!sm||sm->faction!=f||sm->faction==player_faction_)continue;
            float er=std::max(1200.0f,sm->clear_radius+260.0f);
            if(!chests_->has_coin_chest(sm->x,sm->y,er)){
                int cand=-1;double bestScore=1e18;
                for(int k=0;k<chests_->count();k++){
                    const ChestEntity*c=chests_->get(k);if(!c)continue;
                    if(c->filter==CHEST_FILTER_COIN)continue;
                    float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;
                    float d=std::hypot(cx-sm->x,cy-sm->y);
                    if(d>er)continue;
                    bool sellableCat=false;
                    if(c->cat_filter<0&&market_base_price(-c->cat_filter)>0) sellableCat=true;
                    if(c->cat_filter==0&&c->filter>0&&market_base_price(c->filter)>0) sellableCat=true;
                    if(c->cat_filter==1||c->cat_filter==2||c->cat_filter==6){
                        for(int j=0;j<64;j++)if(c->ids[j]>0&&c->counts[j]>0&&market_base_price(c->ids[j])>0)sellableCat=true;
                    }
                    int score=sellableCat?1000:0;
                    if(c->cat_filter==3)score+=0;
                    else if(c->cat_filter<0)score+=40;
                    else if(c->cat_filter==4)score+=20;
                    else if(c->cat_filter==1||c->cat_filter==2||c->cat_filter==6)score+=60;
                    bool empty=true;for(int j=0;j<64;j++)if(c->ids[j]>0&&c->counts[j]>0){empty=false;break;}
                    if(!empty)score+=30;
                    score+=(int)(d/512.0f);
                    if(score<bestScore){bestScore=score;cand=k;}
                }
                if(cand>=0){
                    ChestEntity*c=chests_->get(cand);
                    if(c){
                        // Move existing contents into other accepting camp chests.
                        for(int j=0;j<64;j++){
                            int id=c->ids[j];if(id<=0||c->counts[j]<=0)continue;
                            int cnt=c->counts[j],gr=c->grades[j];
                            for(int k=0;k<chests_->count()&&cnt>0;k++){
                                if(k==cand||!chests_->accepts(k,id))continue;
                                ChestEntity*o=chests_->get(k);if(!o)continue;
                                float ox=(o->bx+.5f)*32.0f,oy=(o->by+.5f)*32.0f;
                                if(std::hypot(ox-sm->x,oy-sm->y)>er*1.5f)continue;
                                int got=chests_->add(k,id,cnt,gr);cnt-=got;
                            }
                            c->ids[j]=0;c->counts[j]=0;c->grades[j]=-1;
                        }
                        c->filter=CHEST_FILTER_COIN;c->cat_filter=0;
                        if(std::find(c->filter_items.begin(),c->filter_items.end(),CHEST_FILTER_COIN)==c->filter_items.end())c->filter_items.push_back(CHEST_FILTER_COIN);
                        if(std::getenv("BP_TRACE"))fprintf(stderr,"AI COIN CHEST %s camp=%d chest=%d\n",faction_name(f),si,cand);
                    }
                }
            }
            std::vector<int> avail=chests_->sellable_resources_in_radius(sm->x,sm->y,er);
            for(int item:avail){
                if(!sm->export_enabled_item(item)){
                    sm->export_enabled.push_back(item);
                    if(std::getenv("BP_TRACE"))fprintf(stderr,"AI EXPORT %s camp=%d item=%d\n",faction_name(f),si,item);
                }
            }
        }
        int coinsPool=faction_coins(f);
        {
            // hire a researcher + order his bench for every settlement of f
            for(int si=0;si<settlements_->count();si++){
                Settlement*sm=settlements_->get_mut(si);
                if(!sm||sm->faction!=f)continue;
                bool has_bench=workbenches_->has_kind_near(sm->x,sm->y,7,2500.0f);
                bool has_res=false;
                for(auto&q:list_)if(q.health>0&&q.role==0&&q.job==3&&q.home_settlement==si){has_res=true;break;}
                bool pending=false;
                for(auto&o:bench_orders_)if(o.si==si){pending=true;break;}
                int cost=(has_res?0:100)+((has_bench||pending)?0:100);
                if(cost<=0)continue;
                if(coinsPool<cost)continue;
                if(!has_res){
                    Npc*pick=nullptr;Npc*heir=nullptr;size_t hn=(size_t)-1;
                    for(auto&q:list_){
                        if(q.health<=0||q.home_settlement!=si||q.role>0||q.job!=0)continue;
                        if(!pick){pick=&q;continue;}
                        if(q.fields.size()<hn){hn=q.fields.size();heir=&q;}
                    }
                    if(!pick)continue;
                    if(!heir)for(auto&q:list_){
                        if(&q==pick)continue;
                        if(q.health<=0||q.home_settlement!=si||q.role>0||q.job!=0)continue;
                        if(q.fields.size()<hn){hn=q.fields.size();heir=&q;}
                    }
                    if(faction_take_coins(f,100)<100)continue;
                    ai_spent_[f]+=100;
                    coinsPool-=100;
                    if(heir){
                        int hi=(int)(heir-list_.data());
                        for(int fi:pick->fields){
                            heir->fields.push_back(fi);
                            if(fi>=0&&fi<(int)sm->field_owner.size())sm->field_owner[fi]=hi;
                        }
                    }
                    pick->fields.clear();pick->task_fi=-1;pick->task_action=0;
                    workbenches_->release_owner((int)(pick-list_.data()));
                    pick->bench_idx=-1;pick->produce_acc=0.0f;pick->job=3;
                    has_res=true;
                    if(std::getenv("BP_TRACE"))fprintf(stderr,"AI HIRE %s researcher %s camp=%d cost=100\n",faction_name(f),pick->name.c_str(),si);
                }
                if(!has_bench&&!pending){
                    int bx0=(int)std::floor(sm->x/32.0f),by0=(int)std::floor(sm->y/32.0f);
                    float ring_tiles=(sm->ring+2.0f)*32.0f;
                    auto tile_free=[&](int tx,int ty,float min_r)->bool{
                        for(auto&fl:sm->fields)if(std::abs(fl.tx-tx)<=1&&std::abs(fl.ty-ty)<=1)return false;
                        float wx=(tx+.5f)*32.0f,wy=(ty+.5f)*32.0f;
                        if(std::hypot(wx-sm->x,wy-sm->y)<min_r)return false;
                        for(auto&b:sm->beds)if(std::hypot(wx-b.x,wy-b.y)<80.0f)return false;
                        for(int ox=-1;ox<=1;ox++)for(int oy=-1;oy<=1;oy++){
                            if(chests_->occupied(tx+ox,ty+oy))return false;
                            if(workbenches_->occupied(tx+ox,ty+oy,0))return false;
                        }
                        return true;
                    };
                    bool found=false;int ftx=0,fty=0,frot=0;
                    for(float r=sm->ring+3.0f;r<=sm->ring+30.0f&&!found;r+=0.5f)
                        for(int a=0;a<24&&!found;a++){
                            float ang=a*6.2831853f/24.0f;
                            int tx=bx0+(int)std::lround(std::cos(ang)*r),ty=by0+(int)std::lround(std::sin(ang)*r);
                            if(!tile_free(tx,ty,ring_tiles+35.0f))continue;
                            if(tile_free(tx+1,ty,ring_tiles+35.0f)){ftx=tx;fty=ty;frot=0;found=true;}
                            else if(tile_free(tx,ty+1,ring_tiles+35.0f)){ftx=tx;fty=ty;frot=1;found=true;}
                        }
                    if(found&&coinsPool>=100&&faction_take_coins(f,100)>=100){
                        coinsPool-=100;ai_spent_[f]+=100;
                        BenchOrder o;o.si=si;o.tx=ftx;o.ty=fty;o.rot=frot;bench_orders_.push_back(o);
                        if(std::getenv("BP_TRACE"))fprintf(stderr,"AI ORDER %s bench camp=%d tile=%d,%d rot=%d cost=100\n",faction_name(f),si,ftx,fty,frot);
                    } else if(!found&&std::getenv("BP_TRACE")){
                        fprintf(stderr,"AI ORDER %s bench camp=%d NO FREE TILE\n",faction_name(f),si);
                    }
                }
            }
        }
        // pick the random next card and try to pay for it
        if(ai_res_[f].active<0){
            if(ai_target_[f]<0||ai_res_[f].state(ai_target_[f])!=1){
                std::vector<int> av;
                for(int i=0;i<ResearchSystem::N;i++)if(ai_res_[f].state(i)==1)av.push_back(i);
                ai_target_[f]=av.empty()?-1:av[(int)(frand()*av.size())%av.size()];
            }
            if(ai_target_[f]>=0){
                int cost=ai_res_[f].card(ai_target_[f]).cost;
                if(coinsPool>=cost&&faction_take_coins(f,cost)>=cost){
                    coinsPool-=cost;
                    ai_spent_[f]+=cost;
                    ai_res_[f].start(ai_target_[f]);
                    if(std::getenv("BP_TRACE"))fprintf(stderr,"AI RESEARCH %s starts %s cost=%d\n",faction_name(f),ai_res_[f].card(ai_target_[f]).name,cost);
                    ai_target_[f]=-1;
                }
            }
        }
        // reserve gold for the next research purchase so recruiting soldiers
        // doesn't eat it every frame
        int reserve=0;
        for(int si=0;si<settlements_->count();si++){
            const Settlement*sm=settlements_->get(si);
            if(!sm||sm->faction!=f)continue;
            bool has_bench=workbenches_->has_kind_near(sm->x,sm->y,7,2500.0f);
            bool has_res=false;
            for(auto&q:list_)if(q.health>0&&q.role==0&&q.job==3&&q.home_settlement==si){has_res=true;break;}
            bool pending=false;for(auto&o:bench_orders_)if(o.si==si){pending=true;break;}
            int c=(has_res?0:100)+((has_bench||pending)?0:100);
            if(c>0){reserve=c;break;}
        }
        if(reserve==0&&ai_res_[f].active<0&&ai_target_[f]>=0)
            reserve=ai_res_[f].card(ai_target_[f]).cost;
        ai_reserve_[f]=reserve;
    }
}
void NpcSystem::save(std::ostream&o) const{
    wpod(o,war_alarms_);wpod(o,captures_);wpod(o,(uint32_t)list_.size());
    for(auto&n:list_){
        wpod(o,n.x);wpod(o,n.y);wpod(o,n.z);wpod(o,n.tx);wpod(o,n.ty);wpod(o,n.fx);wpod(o,n.fy);wpod(o,n.dfx);wpod(o,n.dfy);
        wpod(o,n.speed);wpod(o,n.wait);wpod(o,n.hurt);wpod(o,n.health);wpod(o,n.hunger);wpod(o,n.axe_skill);
        wpod(o,n.food_si);wpod(o,n.next_field);wpod(o,n.task_fi);wpod(o,n.task_action);wpod(o,n.work_timer);wpod(o,n.produce_acc);wpod(o,n.bench_idx);wpod(o,n.orchard_group);wpod(o,n.known_style);wpod(o,n.phase);wpod(o,n.variant);
        wpod(o,n.home_settlement);wpod(o,n.role);wpod(o,n.job);wpod(o,n.chat_cd);wpod(o,n.sleeping);wpod(o,n.bed_x);wpod(o,n.bed_y);wpod(o,n.warrior_idx);wpod(o,n.attack_cd);wpod(o,n.home_x);wpod(o,n.home_y);wpod(o,n.home_r);wpod(o,n.ammo);wpod(o,(int)(n.musket?1:0));
        wpod(o,n.conquered);wstr(o,n.settlement_name);wpod(o,n.settlement_id);wstr(o,n.name);
        wpod(o,n.farming_skill);wpod(o,n.shooting_skill);wpod(o,n.movement_skill);wpod(o,n.research_skill);wpod(o,n.smithing_skill);
        for(int j=0;j<16;j++){wpod(o,n.inv[j]);wpod(o,n.inv_count[j]);wpod(o,n.inv_grade[j]);}
        wpod(o,(uint32_t)n.delivery_orders.size());for(int v:n.delivery_orders)wpod(o,v);
        wpod(o,(uint32_t)n.delivery_counts.size());for(int v:n.delivery_counts)wpod(o,v);
        wpod(o,n.delivery_horse);wpod(o,n.delivery_phase);wpod(o,n.delivery_cash);
        wpod(o,(uint32_t)n.fields.size());for(int v:n.fields)wpod(o,v);
        wpod(o,n.scout_phase);wpod(o,n.scout_target);wpod(o,n.scout_timer);wpod(o,n.attack_target);
        wpod(o,(int)(n.moustache?1:0));wpod(o,(int)(n.sniper?1:0));wpod(o,(int)(n.medic?1:0));wpod(o,(int)(n.grenadier?1:0));
        wpod(o,(uint32_t)n.reports.size());for(auto&r:n.reports){wpod(o,r.clock);wpod(o,r.settlement);wstr(o,r.city);wpod(o,r.people);wpod(o,r.warriors);wpod(o,(int)(r.delivered?1:0));}
        wpod(o,(int)(n.template_unit?1:0));wpod(o,n.template_posture);wpod(o,n.template_slot);wpod(o,n.template_type);wpod(o,n.template_weapon);wpod(o,n.template_armor);
        wpod(o,n.post_x);wpod(o,n.post_y);wpod(o,n.post_fx);wpod(o,n.post_fy);wpod(o,(int)(n.template_arrived?1:0));wpod(o,n.roam_timer);wpod(o,n.roam_x);wpod(o,n.roam_y);
    }
    wpod(o,(uint32_t)bench_orders_.size());
    for(auto&b:bench_orders_){wpod(o,b.si);wpod(o,b.tx);wpod(o,b.ty);wpod(o,b.rot);}
    for(int f=1;f<=4;f++)ai_res_[f].save(o);
}
void NpcSystem::load(std::istream&i,uint32_t ver){
    list_.clear();detached_parts_.clear();npc_arrows_.clear();reset_player_parts();rpod(i,war_alarms_);rpod(i,captures_);uint32_t n=0;rpod(i,n);
    for(uint32_t k=0;k<n;k++){
        Npc x;rpod(i,x.x);rpod(i,x.y);rpod(i,x.z);rpod(i,x.tx);rpod(i,x.ty);rpod(i,x.fx);rpod(i,x.fy);rpod(i,x.dfx);rpod(i,x.dfy);
        rpod(i,x.speed);rpod(i,x.wait);rpod(i,x.hurt);rpod(i,x.health);rpod(i,x.hunger);rpod(i,x.axe_skill);
        rpod(i,x.food_si);rpod(i,x.next_field);rpod(i,x.task_fi);rpod(i,x.task_action);rpod(i,x.work_timer);rpod(i,x.produce_acc);rpod(i,x.bench_idx);rpod(i,x.orchard_group);rpod(i,x.known_style);rpod(i,x.phase);rpod(i,x.variant);
        rpod(i,x.home_settlement);rpod(i,x.role);rpod(i,x.job);rpod(i,x.chat_cd);rpod(i,x.sleeping);rpod(i,x.bed_x);rpod(i,x.bed_y);rpod(i,x.warrior_idx);rpod(i,x.attack_cd);rpod(i,x.home_x);rpod(i,x.home_y);rpod(i,x.home_r);rpod(i,x.ammo);int _mk=0;rpod(i,_mk);x.musket=_mk!=0;
        rpod(i,x.conquered);x.settlement_name=rstr(i);rpod(i,x.settlement_id);x.name=rstr(i);
        if(x.name=="TEST MUSICIAN"){x.musician=true;x.no_armor=true;x.passive_static=false;x.role=0;x.job=-1;x.speed=0.0f;}
        else if(x.name.rfind("DECK DANCER",0)==0){x.dancer=true;x.dancer_style=(x.name.size()&&x.name.back()=='2')?1:0;x.no_armor=true;x.passive_static=false;x.role=0;x.job=-1;x.speed=0.0f;}
        rpod(i,x.farming_skill);rpod(i,x.shooting_skill);rpod(i,x.movement_skill);rpod(i,x.research_skill);rpod(i,x.smithing_skill);
        for(int j=0;j<16;j++){rpod(i,x.inv[j]);rpod(i,x.inv_count[j]);rpod(i,x.inv_grade[j]);}
        uint32_t dm=0;rpod(i,dm);x.delivery_orders.resize(dm);for(uint32_t j=0;j<dm;j++)rpod(i,x.delivery_orders[j]);
        uint32_t cm=0;rpod(i,cm);x.delivery_counts.resize(cm);for(uint32_t j=0;j<cm;j++)rpod(i,x.delivery_counts[j]);
        rpod(i,x.delivery_horse);rpod(i,x.delivery_phase);rpod(i,x.delivery_cash);
        x.delivery_orders.clear();x.delivery_counts.clear();x.delivery_horse=-1;x.delivery_phase=0;x.delivery_cash=0;
        x.ride_horse=-1;x.ride_mounted=false;x.rider_at_stop=false;
        uint32_t m=0;rpod(i,m);x.fields.resize(m);for(uint32_t j=0;j<m;j++)rpod(i,x.fields[j]);
        rpod(i,x.scout_phase);rpod(i,x.scout_target);rpod(i,x.scout_timer);rpod(i,x.attack_target);
        {int _mo=0;rpod(i,_mo);x.moustache=_mo!=0;}
        {int _sn=0;rpod(i,_sn);x.sniper=_sn!=0;}
        {int _md=0;rpod(i,_md);x.medic=_md!=0;}
        {int _gr=0;rpod(i,_gr);x.grenadier=_gr!=0;}
        uint32_t rm=0;rpod(i,rm);x.reports.resize(rm);for(uint32_t j=0;j<rm;j++){rpod(i,x.reports[j].clock);rpod(i,x.reports[j].settlement);x.reports[j].city=rstr(i);rpod(i,x.reports[j].people);rpod(i,x.reports[j].warriors);int dl=0;rpod(i,dl);x.reports[j].delivered=dl!=0;}
        if(ver>=50){
            int tu=0;rpod(i,tu);x.template_unit=tu!=0;
            rpod(i,x.template_posture);rpod(i,x.template_slot);rpod(i,x.template_type);rpod(i,x.template_weapon);rpod(i,x.template_armor);
            rpod(i,x.post_x);rpod(i,x.post_y);rpod(i,x.post_fx);rpod(i,x.post_fy);
            int ar=0;rpod(i,ar);x.template_arrived=ar!=0;
            rpod(i,x.roam_timer);rpod(i,x.roam_x);rpod(i,x.roam_y);
        }
        list_.push_back(x);
    }
    uint32_t bo=0;rpod(i,bo);bench_orders_.resize(bo);
    for(uint32_t j=0;j<bo;j++){rpod(i,bench_orders_[j].si);rpod(i,bench_orders_[j].tx);rpod(i,bench_orders_[j].ty);rpod(i,bench_orders_[j].rot);}
    for(int f=1;f<=4;f++)ai_res_[f].load(i);
}
