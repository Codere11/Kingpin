#include "npc.hpp"
#include <set>
#include <algorithm>
#include "settlements.hpp"
#include "workbench.hpp"
#include "chest.hpp"
#include "trees.hpp"
#include "biomes.hpp"
#include <cmath>
#include <algorithm>
#include <map>
#include "quality.hpp"
#include "delivery.hpp"
#include "ship.hpp"
#include "horse.hpp"
static const float NPC_W=64.0f, NPC_H=64.0f, NPC_R=13.0f;
static const int NPC_FRAME=32, NPC_DIRS=8, NPC_VARIANTS=4;
void draw5(SDL_Renderer*,const std::string&,int,int,int,Uint8,Uint8,Uint8);
static const int NPC_ROWS=4;
static const float NPC_SHEET_W=NPC_FRAME*NPC_DIRS*NPC_VARIANTS;
static int crop_seed_item(int kind){
    switch(kind){case 0:return 33;case 1:return 9;case 2:return 10;case 3:return 11;case 4:return 12;case 5:return 13;case 6:return 15;case 7:return 17;case 8:return 19;case 9:return 21;case 10:return 22;case 11:return 23;case 17:return 24;case 16:return 26;case 18:return 87;case 19:return 88;case 20:return 92;case 21:return 93;default:return 0;}
}
static int crop_food_item(int kind){
    switch(kind){case 0:return 8;case 2:return 29;case 4:return 30;case 8:return 18;case 10:return 5;case 7:return 16;case 18:return 84;case 20:return 89;default:return 0;}
}
static bool is_food_id(int id){return id==8||id==29||id==30||id==18||id==5||id==28||id==84||id==89;}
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
static bool npc_is_food(int id){return id==8||id==5||id==29||id==30||id==18||id==28||id==84||id==89;}
static bool npc_is_leaf(int id){return id==7||id==6||id==31||id==32||id==20||id==25||id==16||id==85||id==90;}
static bool npc_is_seed(int id){return (id>=9&&id<=26)||id==33||id==87||id==88||id==92||id==93;}
static bool npc_is_artisan_out(int id){return (id>=54&&id<=58)||id==78||id==79||id==80||id==94||id==95||id==96;}
static bool npc_is_drink(int id){return (id>=59&&id<=64)||(id>=67&&id<=73)||id==81||id==82||id==97||id==98;}
static bool npc_is_good(int id){return (id>=54&&id<=64)||(id>=67&&id<=82)||id==94||id==95||id==96||id==97||id==98;}
static bool walk_to(NpcSystem::Npc&n,float x,float y,float stop,float dt){
    float dx=x-n.x,dy=y-n.y,d=std::sqrt(dx*dx+dy*dy);
    if(d<=stop+0.35f)return false;
    float st=std::min(d-stop,n.speed*0.52f*dt);
    if(st>0.0f){n.x+=dx/d*st;n.y+=dy/d*st;n.fx=dx/d;n.fy=dy/d;n.dfx=n.fx;n.dfy=n.fy;}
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
    for(int i=0;i<16;i++){
        if(n.inv_count[i]<=0||n.inv[i]<=0)continue;int id=n.inv[i],amount=0;
        if(npc_is_food(id)){amount=std::max(0,food_total-keep_food);}
        else if(npc_is_leaf(id)||npc_is_good(id)||(id>=2&&id<=4)){amount=n.inv_count[i];}
        else if(npc_is_seed(id)){amount=std::max(0,seed_total-keep_seed);}
        else continue;
        amount=std::min(amount,n.inv_count[i]);if(amount<=0)continue;
        int ci=cs->find_deposit(n.x,n.y,id);if(ci<0)continue;
        if(chest_go(cs,ci,n,dt))return true;
        int g=n.inv_grade[i];int got=cs->add(ci,id,amount,g);
        if(got>0){npc_take_item(n,id,got);return true;}
    }
    return false;
}
static bool chest_fetch(NpcSystem::Npc&n,ChestSystem*cs,int id,int need,float dt){
    if(!cs||need<=0||npc_item_count(n,id)>=need)return false;
    int ci=cs->find_with(n.x,n.y,id,need-npc_item_count(n,id));
    if(ci<0)return false;
    if(chest_go(cs,ci,n,dt))return true;
    int g=3;int got=cs->take(ci,id,need-npc_item_count(n,id),g);
    if(got>0)add_npc_item(n,id,got,g);
    return got>0;
}
static bool chest_eat(NpcSystem::Npc&n,ChestSystem*cs,float dt){
    if(!cs||n.hunger<50.0f)return false;
    if(take_any_food(n)){n.hunger=std::max(0.0f,n.hunger-50.0f);return false;}
    int ci=cs->find_food(n.x,n.y);if(ci<0)return false;
    if(chest_go(cs,ci,n,dt))return true;
    static const int foods[]={8,5,29,30,18,28};
    for(int id:foods){
        if(cs->count_of(ci,id)<=0)continue;
        int g=3,got=cs->take(ci,id,1,g);if(got>0){add_npc_item(n,id,got,g);take_any_food(n);n.hunger=std::max(0.0f,n.hunger-50.0f);return true;}
    }
    return false;
}
static bool deposit_finished(NpcSystem::Npc&n,ChestSystem*cs,float dt,bool artisan){
    if(!cs)return false;
    for(int i=0;i<16;i++){
        int id=n.inv[i];if(n.inv_count[i]<=0)continue;
        if(artisan?!npc_is_artisan_out(id):!npc_is_drink(id))continue;
        int ci=cs->find_deposit(n.x,n.y,id);if(ci<0)continue;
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
static void addQuadRaw(std::vector<SceneTri>&out,
                            const float q[4][3],const float uv[4][2],
                            SDL_Texture*tex,const NpcCamera&cam,int W,int H){
    float f=W*.5f/std::tan(39.f*3.14159265f/180.f);
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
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

NpcSystem::NpcSystem(SettlementSystem& settlements,int seed):rng_((unsigned)seed),seed_((uint32_t)seed),settlements_(&settlements){
    for(int si=0;si<settlements.count();si++){
        const Settlement*s=settlements.get(si);if(!s)continue;
        int count=std::max(3,std::min(12,s->people));
        float camp_r=std::max(100.0f,s->ring*32.0f*1.15f);
        for(int j=0;j<count;j++){
            Npc n;n.home_settlement=si;n.home_x=s->x;n.home_y=s->y;n.home_r=camp_r;
            for(int g=0;g<16;g++)n.inv_grade[g]=-1;
            n.name="VILLAGER "+std::to_string(j+1);n.farming_skill=0.25f;n.movement_skill=0.0f;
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
            int gi=0;
            for(auto &kv:groups){
                int owner=camp_start+(gi++%(int)count);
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
            if(!s->beds.empty()){auto &b=s->beds[(w+count)%s->beds.size()];n.bed_x=b.x;n.bed_y=b.y;}else{n.bed_x=s->x;n.bed_y=s->y;}n.axe_skill=0.5f;n.health=147.5f;n.name="WARRIOR "+std::to_string(w+1);n.shooting_skill=0.5f;n.movement_skill=0.0f;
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
}
static float npc_dist2(float ax,float ay,float bx,float by){float x=ax-bx,y=ay-by;return x*x+y*y;}
float NpcSystem::combat(float px,float py,float pz,float dt,SettlementSystem& settlements){
    float damage=0.0f;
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
    for(auto &n:list_){
        if(n.role<=0)continue;
        const Settlement*s=settlements.get(n.home_settlement);if(!s||s->conquered)continue;
        float dx=px-n.x,dy=py-n.y,d=std::sqrt(dx*dx+dy*dy);
        if(d<0.001f)continue;
        if(d<650.0f){
            n.fx=dx/d;n.fy=dy/d;n.dfx=n.fx;n.dfy=n.fy;
            float stop=n.role==2?280.0f:55.0f;
            if(d>stop){float step=std::min(d-stop,n.speed*(n.role==2?0.45f:0.7f)*dt);n.x+=dx/d*step;n.y+=dy/d*step;}
            if(n.attack_cd<=0.0f&&((n.role==2&&d<620.0f)||(n.role==1&&d<75.0f))){
                damage+=n.role==2?12.0f:std::round(10.0f*(0.75f+0.25f*n.axe_skill));
                n.attack_cd=n.role==2?1.35f:(2.0f+(0.1f-2.0f)*n.axe_skill);
            }
        }
    }
    return damage;
}
void NpcSystem::mark_settlement_conquered(int si,const std::string&name){
    int workers=0;for(auto &n:list_)if(n.home_settlement==si){n.conquered=true;n.settlement_id=si;n.settlement_name=name;if(n.role==0)workers++;}
    if(settlements_&&si>=0&&si<settlements_->count())settlements_->mark_conquered(si);
    Settlement* sm=settlements_?settlements_->get_mut(si):nullptr;if(sm){for(int j=0;j<8;j++)sm->jobs[j]=0;sm->jobs[0]=workers;sync_jobs(si,sm->jobs);}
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
bool NpcSystem::axe_hit(const NpcCamera& cam,float reach){
    float cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float dx=std::cos(cam.yaw)*cp,dy=std::sin(cam.yaw)*cp,dz=sp;
    float best=reach+1.0f;int hit=-1;
    for(size_t idx=0;idx<list_.size();idx++){
        auto &n=list_[idx];
        float ox=cam.x-n.x,oy=cam.y-n.y,oz=cam.z-32.0f;
        float t=-(ox*dx+oy*dy+oz*dz);
        if(t<0.0f||t>reach)continue;
        float px=ox+dx*t,py=oy+dy*t,pz=oz+dz*t;
        if(px*px+py*py+pz*pz<22.0f*22.0f&&t<best){best=t;hit=(int)idx;}
    }
    if(hit<0)return false;
    auto &n=list_[hit];
    n.health-=34.0f;
    n.hurt=1.2f;
    if(n.health<=0.0f){if(workbenches_)workbenches_->npc_removed(hit);list_.erase(list_.begin()+hit);}
    return true;
}
bool NpcSystem::damage_at(float x,float y,float z,float damage){
    for(size_t i=0;i<list_.size();i++){
        auto &n=list_[i];
        if(z<-8.0f||z>78.0f)continue;
        float dx=x-n.x,dy=y-n.y;
        if(dx*dx+dy*dy>26.0f*26.0f)continue;
        n.health-=damage;n.hurt=1.2f;
        if(n.health<=0.0f){if(workbenches_)workbenches_->npc_removed((int)i);list_.erase(list_.begin()+i);}
        return true;
    }
    return false;
}
int NpcSystem::conquered_workers(int si) const{int n=0;for(auto&x:list_)if(x.home_settlement==si&&x.conquered&&x.role==0)n++;return n;}
bool NpcSystem::assign_field(int si,int fi){
    Npc* best=nullptr;size_t bestn=(size_t)-1;
    for(auto &n:list_)if(n.home_settlement==si&&n.conquered&&n.role==0&&n.job==0){if(n.fields.size()<bestn){bestn=n.fields.size();best=&n;}}
    if(!best)return false;best->fields.push_back(fi);return true;
}
bool NpcSystem::assign_group(int si,int group){
    Settlement* sm=settlements_?settlements_->get_mut(si):nullptr;if(!sm)return false;
    std::vector<int> tiles;for(size_t fi=0;fi<sm->fields.size();fi++)if(sm->fields[fi].group==group)tiles.push_back((int)fi);
    if(tiles.empty())return false;
    Npc* best=nullptr;size_t bestn=(size_t)-1;
    for(auto &n:list_)if(n.home_settlement==si&&n.conquered&&n.role==0&&n.job==0){
        size_t groups=0;std::set<int> gs;for(int fi:n.fields)if(fi>=0&&fi<(int)sm->fields.size())gs.insert(sm->fields[fi].group);
        groups=gs.size();if(groups<bestn){bestn=groups;best=&n;}
    }
    if(!best)return false;
    for(auto &n:list_){
        n.fields.erase(std::remove_if(n.fields.begin(),n.fields.end(),[&](int fi){
            return fi>=0&&fi<(int)sm->fields.size()&&sm->fields[fi].group==group;
        }),n.fields.end());
    }
    for(int fi:tiles){best->fields.push_back(fi);sm->field_owner[fi]=-1;}
    for(size_t i=0;i<list_.size();i++)if(&list_[i]==best)for(int fi:tiles)sm->field_owner[fi]=(int)i;
    return true;
}
bool NpcSystem::assign_orchard_group(int si,int group){
    Settlement* sm=settlements_?settlements_->get_mut(si):nullptr;if(!sm)return false;
    Npc* best=nullptr;
    // A logger takes at most one orchard.  Prefer an already-assigned logger
    // who has no orchard yet.
    for(auto &n:list_)if(n.home_settlement==si&&n.conquered&&n.role==0&&n.job==1&&n.orchard_group<0){best=&n;break;}
    if(!best){
        // No logger exists yet.  Promote the farmer with the fewest field
        // obligations so the new orchard does not sit unassigned forever.
        size_t fewest=(size_t)-1;
        for(auto &n:list_)if(n.home_settlement==si&&n.conquered&&n.role==0&&n.job==0){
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
    for(auto &f:sm->fields)if(f.group==group){
        f.type=1;
        f.span=((f.tx-minx)%3==0&&(f.ty-miny)%3==0)?1:0;
    }
    return true;
}
void NpcSystem::sync_jobs(int si,const int jobs[8]){
    int ji=0,left=jobs[0];
    for(size_t ni=0;ni<list_.size();++ni){
        auto &n=list_[ni];
        if(n.home_settlement!=si||!n.conquered||n.role!=0)continue;
        while(ji<8&&left<=0){ji++;if(ji<8)left=jobs[ji];}
        if(ji>=8)break;int old=n.job;n.job=ji;left--;
        if(old!=n.job){
            if(workbenches_)workbenches_->release_owner((int)ni);
            n.bench_idx=-1;n.produce_acc=0.0f;if(old==1)n.orchard_group=-1;
            if(old==5){if(horses_&&n.delivery_horse>=0)horses_->release_delivery_horse(n.delivery_horse);if(delivery_&&!n.delivery_orders.empty())delivery_->release_trip(n.delivery_orders,15.0f);n.delivery_horse=-1;n.delivery_orders.clear();n.delivery_counts.clear();n.delivery_phase=0;n.delivery_cash=0;}
        }
    }
    // Give each designated orchard to one logger after job assignment.
    if(Settlement* sm=settlements_?settlements_->get_mut(si):nullptr){
        std::set<int> groups;for(auto&f:sm->fields)if(f.active&&f.type==1)groups.insert(f.group);
        for(int g:groups){bool owned=false;for(auto&n:list_)if(n.home_settlement==si&&n.job==1&&n.orchard_group==g)owned=true;if(!owned)assign_orchard_group(si,g);}
    }
}
void NpcSystem::work_logger(Npc&n,int idx,float dt){
    Settlement* sm=settlements_?settlements_->get_mut(n.food_si):nullptr;
    if(!sm||n.orchard_group<0)return;
    int cut_fi=-1,plant_fi=-1;
    for(size_t i=0;i<sm->fields.size();i++){
        auto&f=sm->fields[i];if(!f.active||f.type!=1||f.group!=n.orchard_group)continue;
        // Only the pre-marked 3x3 anchors are tree slots.
        if(f.span!=1)continue;
        if(f.kind>=1&&f.age>=180.0f&&cut_fi<0)cut_fi=(int)i;
        if(f.kind<0&&plant_fi<0)plant_fi=(int)i;
    }
    if(cut_fi<0&&plant_fi<0){
        // Stay with the orchard while saplings grow.
        float tx=0,ty=0;int count=0;
        for(auto&f:sm->fields)if(f.active&&f.type==1&&f.group==n.orchard_group){tx+=f.tx*32.0f+16.0f;ty+=f.ty*32.0f+16.0f;count++;}
        if(count){tx/=count;ty/=count;walk_to(n,tx,ty,40.0f,dt);}
        return;
    }
    int fi=cut_fi>=0?cut_fi:plant_fi;auto&f=sm->fields[fi];
    float tx=f.tx*32.0f+16.0f,ty=f.ty*32.0f+16.0f;
    if(walk_to(n,tx,ty,20.0f,dt))return;
    if(cut_fi>=0){
        n.work_timer+=dt;
        if(n.work_timer<1.8f)return;
        n.work_timer=0.0f;
        int amount=10+(int)(frand()*21.0f);
        add_npc_item(n,ITEM_WOOD,amount);
        int lvl=(int)n.farming_skill;n.farming_skill=std::min(8.0f,n.farming_skill+(lvl<5?0.30f:0.01f));
        f.kind=-1;f.age=0.0f;
        chest_deposit_surplus(n,chests_,dt,10,10);
    } else {
        f.kind=0;f.age=0.0f;
    }
}
void NpcSystem::work_artisan(Npc&n,int idx,float dt){
    if(!workbenches_||!chests_)return;
    if(n.bench_idx<0||workbenches_->owner_of(n.bench_idx)!=idx)n.bench_idx=workbenches_->claim(1,idx,n.x,n.y);
    if(n.bench_idx<0)return;
    float bx,by;if(!workbenches_->bench_pos(n.bench_idx,bx,by)){n.bench_idx=-1;return;}
    // Pull missing dusts from the artisan chest before deciding whether this
    // is a gunpowder batch.  Without this, finished dust is deposited first
    // and the two halves never meet.
    if(npc_item_count(n,ITEM_BLACK_DUST)<10){
        int ci=chests_->find_with(n.x,n.y,ITEM_BLACK_DUST,10);
        if(ci>=0){chest_fetch(n,chests_,ITEM_BLACK_DUST,10,dt);return;}
    }
    if(npc_item_count(n,ITEM_BOOM_DUST)<10){
        int ci=chests_->find_with(n.x,n.y,ITEM_BOOM_DUST,10);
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
    bool has_out=false;for(int i=0;i<16;i++)if(n.inv_count[i]>0&&npc_is_artisan_out(n.inv[i]))has_out=true;
    if(has_out){deposit_finished(n,chests_,dt,true);return;}
    int leaf=0;
    for(int id:{7,31,20,6,25,85,89})if(npc_item_count(n,id)>=10){leaf=id;break;}
    if(!leaf){
        for(int id:{7,31,20,6,25,85,89})if(chests_->find_with(n.x,n.y,id,10)>=0){chest_fetch(n,chests_,id,10,dt);return;}
        walk_to(n,bx,by,26.0f,dt);return;
    }
    if(walk_to(n,bx,by,26.0f,dt))return;
    n.produce_acc+=dt;
    if(n.produce_acc<4.0f)return;
    n.produce_acc=0.0f;
    int lg=3;if(npc_take_item(n,leaf,10,&lg)!=10)return;
    int out=artisan_product_for(leaf);if(!out)return;
    // A master may invent one local style.  The roll is the Python 25%
    // chance and a recipe already known by a living master is not repeated.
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
    int hands=leaf_grade(n.farming_skill);int og=quality_clamp((int)std::llround((hands+lg)/2.0));
    add_npc_item(n,out,10,og);
    if(ship_)ship_->unlock_item(out);
    n.farming_skill=std::min(8.0f,n.farming_skill+0.05f);
}
void NpcSystem::work_brewer(Npc&n,int idx,float dt){
    if(!workbenches_||!chests_)return;
    if(n.bench_idx<0||workbenches_->owner_of(n.bench_idx)!=idx)n.bench_idx=workbenches_->claim(2,idx,n.x,n.y);
    if(n.bench_idx<0)return;
    float bx,by;if(!workbenches_->bench_pos(n.bench_idx,bx,by)){n.bench_idx=-1;return;}
    bool has_out=false;for(int i=0;i<16;i++)if(n.inv_count[i]>0&&npc_is_drink(n.inv[i]))has_out=true;
    if(has_out){deposit_finished(n,chests_,dt,false);return;}
    int mash=0;
    for(int id:MASH_ITEMS)if(npc_item_count(n,id)>=5){mash=id;break;}
    if(!mash){
        for(int id:MASH_ITEMS)if(chests_->find_with(n.x,n.y,id,5)>=0){chest_fetch(n,chests_,id,5,dt);return;}
        walk_to(n,bx,by,26.0f,dt);return;
    }
    if(walk_to(n,bx,by,26.0f,dt))return;
    n.produce_acc+=dt;
    if(n.produce_acc<4.0f)return;
    n.produce_acc=0.0f;
    int mg=3;if(npc_take_item(n,mash,5,&mg)!=5)return;
    int out=brew_product_for(mash);if(!out)return;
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
    int hands=leaf_grade(n.farming_skill);int og=quality_clamp((int)std::llround((hands+mg)/2.0));
    add_npc_item(n,out,5,og);
    if(ship_)ship_->unlock_item(out);
    n.farming_skill=std::min(8.0f,n.farming_skill+0.025f);
}
static bool delivery_move_to(NpcSystem::Npc&n,float tx,float ty,float stop,float dt){
    float dx=tx-n.x,dy=ty-n.y,d=std::sqrt(dx*dx+dy*dy);
    if(d<=stop)return false;
    float step=std::min(d-stop,520.0f*dt);
    if(step>0.0f){n.x+=dx/d*step;n.y+=dy/d*step;n.fx=dx/d;n.fy=dy/d;n.dfx=n.fx;n.dfy=n.fy;}
    return true;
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
    if(job==0){work_artisan(n,idx,dt);return true;}
    if(job==6){work_brewer(n,idx,dt);return true;}
    return false;
}
void NpcSystem::update(float dt,float px,float py,float yaw,float pitch){
    chat_timer=std::max(0.0f,chat_timer-dt);
    bool night=clock_>=600.0f;
    bool redistribute=clock_>=480.0f&&clock_<600.0f;
    for(size_t ni=0;ni<list_.size();++ni){
        auto &n=list_[ni];int idx=(int)ni;
        n.phase+=dt*5.0f;
        if(night){
            float dx=n.bed_x-n.x,dy=n.bed_y-n.y,d=std::sqrt(dx*dx+dy*dy);
            if(d>9.0f){float st=std::min(d-6.0f,n.speed*0.7f*dt);n.x+=dx/d*st;n.y+=dy/d*st;n.fx=dx/d;n.fy=dy/d;n.dfx=n.fx;n.dfy=n.fy;}
            else n.sleeping=true;
            continue;
        }
        n.sleeping=false;
        n.speed=220.0f*(0.75f+0.75f*n.movement_skill);
        n.hurt=std::max(0.0f,n.hurt-dt);
        n.attack_cd=std::max(0.0f,n.attack_cd-dt);
        n.hunger=std::min(130.0f,n.hunger+dt*0.35f);
        n.work_timer=std::max(0.0f,n.work_timer-dt);
        if(redistribute){
            if(chest_eat(n,chests_,dt))continue;
            chest_deposit_surplus(n,chests_,dt,10,10);
            continue;
        }
        if(chest_eat(n,chests_,dt))continue;
        Settlement* sm=settlements_?settlements_->get_mut(n.food_si):nullptr;
        if(n.conquered&&(n.job==2||n.job==6)){
            int want=n.job==2?1:2;
            bool has=workbenches_&&workbenches_->has_kind_near(n.home_x,n.home_y,want,1.0e9f);
            if(!has){
                n.chat_cd=std::max(0.0f,n.chat_cd-dt);
                float dx=px-n.x,dy=py-n.y,d=std::sqrt(dx*dx+dy*dy);
                if(d>80.0f&&d<1200.0f){float st=std::min(d-60.0f,n.speed*0.8f*dt);n.x+=dx/d*st;n.y+=dy/d*st;n.fx=dx/d;n.fy=dy/d;n.dfx=n.fx;n.dfy=n.fy;}
                if(n.chat_cd<=0.0f&&d<260.0f){
                    float cp=std::cos(pitch),sp=std::sin(pitch);float fwx=std::cos(yaw)*cp,fwy=std::sin(yaw)*cp;
                    float vx=(n.x-px)/std::max(1.0f,d),vy=(n.y-py)/std::max(1.0f,d);
                    if(fwx*vx+fwy*vy>0.88f){chat_text_=n.job==2?"I DON'T HAVE AN ARTISAN'S TABLE TO WORK ON.":"I DON'T HAVE A BREWER'S TABLE TO WORK ON.";chat_timer=6.0f;n.chat_cd=180.0f;}
                }
                continue;
            }
            craft_bench_errand(n,n.job==2?0:6,idx,dt);
            continue;
        }
        if(n.job==1){work_logger(n,idx,dt);continue;}
        if(n.job==2){work_artisan(n,idx,dt);continue;}
        if(n.job==6){work_brewer(n,idx,dt);continue;}
        if(n.job==5){work_delivery(n,idx,dt);continue;}
        if(n.job!=0){continue;}
        if(sm){
            // Farmers tend one tile at a time.  Pick a real task, walk to the
            // tile, then perform exactly one action; there is no remote
            // harvesting or replanting.
            int task_fi=-1,task_action=0;
            if(n.task_fi>=0){task_fi=n.task_fi;task_action=n.task_action;}
            else if(!n.fields.empty()){
                for(int pass=0;pass<3&&task_fi<0;pass++){
                    for(size_t k=0;k<n.fields.size();k++){
                        int fi=n.fields[(n.next_field+(int)k)%n.fields.size()];
                        if(fi<0||fi>=(int)sm->fields.size())continue;
                        auto &f=sm->fields[fi];
                        if(!f.active||f.type==1)continue;
                        if(pass==0&&f.kind>=0&&f.age>=180.0f){task_fi=fi;task_action=1;n.task_action=1;break;}
                        if(pass==1&&!f.tilled){task_fi=fi;task_action=3;n.task_action=3;break;}
                        if(pass==2&&f.tilled&&f.kind<0){task_fi=fi;task_action=2;n.task_action=2;break;}
                    }
                }
            }
            if(task_fi>=0){
                n.task_fi=task_fi;n.task_action=task_action;
                auto &f=sm->fields[task_fi];
                float tx=f.tx*32.0f+16.0f,ty=f.ty*32.0f+16.0f;
                float dx=tx-n.x,dy=ty-n.y,d=std::sqrt(dx*dx+dy*dy);
                if(d>18.0f){
                    float step=std::min(d-8.0f,n.speed*0.5f*dt);
                    if(step>0.0f){n.x+=dx/d*step;n.y+=dy/d*step;n.fx=dx/d;n.fy=dy/d;n.dfx=n.fx;n.dfy=n.fy;}
                    continue;
                } else if(n.work_timer<=0.0f){
                    int kind=(f.target_kind>=0?f.target_kind:(f.span==2?sm->food_kind:sm->leaf_kind));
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
                        add_npc_item(n,leaf,yield,lg);
                        int seed_n=1;
                        if(sm&&sm->conquered)seed_n=std::max(1,(int)std::round(1.0f+settlements_->crop_seed_bonus(n.food_si,kind)));
                        add_npc_item(n,crop_seed_item(kind),seed_n);
                        {int lvl=(int)n.farming_skill;float rate=(lvl<5?0.30f:0.01f);n.farming_skill=std::min(8.0f,n.farming_skill+rate);}
                        f.kind=-1;f.age=0.0f;
                    } else if(task_action==3){
                        f.tilled=true;
                    } else if(f.tilled){
                        int seed=crop_seed_item(kind);
                        if(seed&&take_npc_item(n,seed,1)){f.kind=kind;f.age=0.0f;int lvl=(int)n.farming_skill;n.farming_skill=std::min(8.0f,n.farming_skill+(lvl<5?0.30f:0.01f));}
                    }
                    n.task_fi=-1;n.task_action=0;n.work_timer=0.45f;
                    for(size_t k=0;k<n.fields.size();k++)if(n.fields[k]==task_fi){n.next_field=(int)((k+1)%n.fields.size());break;}
                    chest_deposit_surplus(n,chests_,dt,10,10);
                    continue;
                } else n.task_fi=task_fi;
            }
            if(n.hunger>=100.0f)n.health=0.0f;
        }
        if(n.role>0)continue;
        if(n.wait>0.0f){
            n.wait-=dt;
            if(n.wait<=0.0f)retarget(n,n.home_x,n.home_y,n.home_r);
            continue;
        }
        float dx=n.tx-n.x,dy=n.ty-n.y,d=std::sqrt(dx*dx+dy*dy);
        if(d<7.0f){n.wait=0.45f+frand()*1.1f;retarget(n,n.home_x,n.home_y,n.home_r);continue;}
        float step=std::min(d,n.speed*dt);
        if(step>0.0001f){
            n.x+=dx/d*step;n.y+=dy/d*step;n.fx=dx/d;n.fy=dy/d;n.dfx=n.fx;n.dfy=n.fy;
        }
    }
    for(int i=(int)list_.size()-1;i>=0;--i)if(list_[i].health<=0.0f){
        if(horses_&&list_[i].delivery_horse>=0)horses_->release_delivery_horse(list_[i].delivery_horse);
        if(delivery_&&!list_[i].delivery_orders.empty())delivery_->release_trip(list_[i].delivery_orders,20.0f);
        if(workbenches_)workbenches_->npc_removed(i);list_.erase(list_.begin()+i);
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
    float f=W*.5f/std::tan(39.f*3.14159265f/180.f);
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
    for(auto&n:list_){
        if(!n.sleeping)continue;
        float dx=n.x-cam.x,dy=n.y-cam.y,dz=42.0f-cam.z;float d=fx*dx+fy*dy+fz*dz;if(d<1)continue;
        int sx=(int)(W*.5f+f*(rx*dx+ry*dy)/d),sy=(int)(H*.5f-f*(ux*dx+uy*dy+uz*dz)/d);
        if(sx<-20||sx>W+20||sy<-20||sy>H+20)continue;
        float bob=std::sin(time*2.0f+n.phase)*4.0f;
        draw5(r,"Z",sx+12,sy-10+bob,2,245,240,220);
        draw5(r,"Z",sx+22,sy-22+bob*0.7f,1,220,226,240);
        draw5(r,"Z",sx+30,sy-30+bob*0.5f,1,190,200,230);
    }
}
void NpcSystem::collect(int W,int H,const NpcCamera&cam,float px,float py,
                        SDL_Texture *sheet,SDL_Texture *silhouette,std::vector<SceneTri>&out) const{
    if(!sheet)return;
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw;
    for(auto&n:list_){
        float dx=n.x-px,dy=n.y-py;
        if(dx*dx+dy*dy>3200.0f*3200.0f)continue;
        float depth=fx*(n.x-cam.x)+fy*(n.y-cam.y)+fz*(0.0f-cam.z);
        float side=rx*(n.x-cam.x)+ry*(n.y-cam.y);
        if(depth<-70.0f)continue;
        if(depth>0.0f&&std::fabs(side)>depth*1.05f+70.0f)continue;
        float ang=std::atan2(n.dfy,n.dfx);
        if(ang<0.0f)ang+=6.2831853f;
        int dir=(int)std::floor(ang/(6.2831853f/NPC_DIRS)+0.5f)%NPC_DIRS;
        if(dir<0)dir+=NPC_DIRS;
        int frame=n.variant*NPC_DIRS+dir;
        float u0=frame*(float)NPC_FRAME/NPC_SHEET_W+0.5f/NPC_SHEET_W;
        float u1=(frame+1)*(float)NPC_FRAME/NPC_SHEET_W-0.5f/NPC_SHEET_W;
        int frame_row=n.sleeping?2:(n.hurt>0.0f?1:(n.role>0?3:0));
        float vtop=(frame_row*NPC_FRAME+0.5f)/(NPC_FRAME*NPC_ROWS);
        float vbottom=((frame_row+1)*NPC_FRAME-0.5f)/(NPC_FRAME*NPC_ROWS);
        float bob=std::sin(n.phase)*1.6f;
        float uv[4][2]={{u0,vbottom},{u1,vbottom},{u1,vtop},{u0,vtop}};
        if(n.sleeping){
            // Lying on the bedroll, face up: the closed-eyes sleep frame is
            // projected as a flat world-space card on the ground.
            float hw=NPC_W*.55f;
            float z=3.0f;
            float q[4][3]={{n.x-hw,n.y-hw,z},{n.x+hw,n.y-hw,z},
                           {n.x+hw,n.y+hw,z},{n.x-hw,n.y+hw,z}};
            addTexturedQuad(out,q,uv,sheet,cam,W,H,3);
            continue;
        }
        float z0=0.0f+bob,z1=NPC_H+bob;
        // Camera-facing card.  The baked Python frame carries the real
        // silhouette; the black copy behind it is the extruded short side.
        float rightx=-syw,righty=cyw;
        float hw=NPC_W*.5f;
        float q[4][3]={{n.x-rightx*hw,n.y-righty*hw,z0},
                       {n.x+rightx*hw,n.y+righty*hw,z0},
                       {n.x+rightx*hw,n.y+righty*hw,z1},
                       {n.x-rightx*hw,n.y-righty*hw,z1}};
        if(silhouette){
            float sw=hw+0.35f,sh=NPC_H+0.7f;
            float fwx=std::cos(cam.yaw),fwy=std::sin(cam.yaw);
            float bx=n.x-fwx*1.25f,by=n.y-fwy*1.25f;
            float bq[4][3]={{bx-rightx*sw,by-righty*sw,z0-0.35f},
                            {bx+rightx*sw,by+righty*sw,z0-0.35f},
                            {bx+rightx*sw,by+righty*sw,z0-0.35f+sh},
                            {bx-rightx*sw,by-righty*sw,z0-0.35f+sh}};
            addTexturedQuad(out,bq,uv,silhouette,cam,W,H,3,100.0f);
        }
        addTexturedQuad(out,q,uv,sheet,cam,W,H,4);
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
int NpcSystem::npc_role(int idx) const{return idx>=0&&idx<(int)list_.size()?list_[idx].role:0;}
float NpcSystem::npc_hunger(int idx) const{return idx>=0&&idx<(int)list_.size()?list_[idx].hunger:0;}
int NpcSystem::npc_settlement_id(int idx) const{return idx>=0&&idx<(int)list_.size()?list_[idx].settlement_id:(-1);}
std::string NpcSystem::npc_settlement_name(int idx) const{return idx>=0&&idx<(int)list_.size()?list_[idx].settlement_name:"";}
float NpcSystem::npc_skill(int idx,int skill) const{if(idx<0||idx>=(int)list_.size())return 0;auto&n=list_[idx];return skill==0?n.axe_skill:skill==1?n.farming_skill:skill==2?n.shooting_skill:skill==3?n.movement_skill:skill==4?n.research_skill:n.smithing_skill;}
void NpcSystem::save(std::ostream&o) const{
    wpod(o,war_alarms_);wpod(o,captures_);wpod(o,(uint32_t)list_.size());
    for(auto&n:list_){
        wpod(o,n.x);wpod(o,n.y);wpod(o,n.z);wpod(o,n.tx);wpod(o,n.ty);wpod(o,n.fx);wpod(o,n.fy);wpod(o,n.dfx);wpod(o,n.dfy);
        wpod(o,n.speed);wpod(o,n.wait);wpod(o,n.hurt);wpod(o,n.health);wpod(o,n.hunger);wpod(o,n.axe_skill);
        wpod(o,n.food_si);wpod(o,n.next_field);wpod(o,n.task_fi);wpod(o,n.task_action);wpod(o,n.work_timer);wpod(o,n.produce_acc);wpod(o,n.bench_idx);wpod(o,n.orchard_group);wpod(o,n.known_style);wpod(o,n.phase);wpod(o,n.variant);
        wpod(o,n.home_settlement);wpod(o,n.role);wpod(o,n.job);wpod(o,n.chat_cd);wpod(o,n.sleeping);wpod(o,n.bed_x);wpod(o,n.bed_y);wpod(o,n.warrior_idx);wpod(o,n.attack_cd);wpod(o,n.home_x);wpod(o,n.home_y);wpod(o,n.home_r);
        wpod(o,n.conquered);wstr(o,n.settlement_name);wpod(o,n.settlement_id);wstr(o,n.name);
        wpod(o,n.farming_skill);wpod(o,n.shooting_skill);wpod(o,n.movement_skill);wpod(o,n.research_skill);wpod(o,n.smithing_skill);
        for(int j=0;j<16;j++){wpod(o,n.inv[j]);wpod(o,n.inv_count[j]);wpod(o,n.inv_grade[j]);}
        wpod(o,(uint32_t)n.delivery_orders.size());for(int v:n.delivery_orders)wpod(o,v);
        wpod(o,(uint32_t)n.delivery_counts.size());for(int v:n.delivery_counts)wpod(o,v);
        wpod(o,n.delivery_horse);wpod(o,n.delivery_phase);wpod(o,n.delivery_cash);
        wpod(o,(uint32_t)n.fields.size());for(int v:n.fields)wpod(o,v);
    }
}
void NpcSystem::load(std::istream&i){
    list_.clear();rpod(i,war_alarms_);rpod(i,captures_);uint32_t n=0;rpod(i,n);
    for(uint32_t k=0;k<n;k++){
        Npc x;rpod(i,x.x);rpod(i,x.y);rpod(i,x.z);rpod(i,x.tx);rpod(i,x.ty);rpod(i,x.fx);rpod(i,x.fy);rpod(i,x.dfx);rpod(i,x.dfy);
        rpod(i,x.speed);rpod(i,x.wait);rpod(i,x.hurt);rpod(i,x.health);rpod(i,x.hunger);rpod(i,x.axe_skill);
        rpod(i,x.food_si);rpod(i,x.next_field);rpod(i,x.task_fi);rpod(i,x.task_action);rpod(i,x.work_timer);rpod(i,x.produce_acc);rpod(i,x.bench_idx);rpod(i,x.orchard_group);rpod(i,x.known_style);rpod(i,x.phase);rpod(i,x.variant);
        rpod(i,x.home_settlement);rpod(i,x.role);rpod(i,x.job);rpod(i,x.chat_cd);rpod(i,x.sleeping);rpod(i,x.bed_x);rpod(i,x.bed_y);rpod(i,x.warrior_idx);rpod(i,x.attack_cd);rpod(i,x.home_x);rpod(i,x.home_y);rpod(i,x.home_r);
        rpod(i,x.conquered);x.settlement_name=rstr(i);rpod(i,x.settlement_id);x.name=rstr(i);
        rpod(i,x.farming_skill);rpod(i,x.shooting_skill);rpod(i,x.movement_skill);rpod(i,x.research_skill);rpod(i,x.smithing_skill);
        for(int j=0;j<16;j++){rpod(i,x.inv[j]);rpod(i,x.inv_count[j]);rpod(i,x.inv_grade[j]);}
        uint32_t dm=0;rpod(i,dm);x.delivery_orders.resize(dm);for(uint32_t j=0;j<dm;j++)rpod(i,x.delivery_orders[j]);
        uint32_t cm=0;rpod(i,cm);x.delivery_counts.resize(cm);for(uint32_t j=0;j<cm;j++)rpod(i,x.delivery_counts[j]);
        rpod(i,x.delivery_horse);rpod(i,x.delivery_phase);rpod(i,x.delivery_cash);
        x.delivery_orders.clear();x.delivery_counts.clear();x.delivery_horse=-1;x.delivery_phase=0;x.delivery_cash=0;
        uint32_t m=0;rpod(i,m);x.fields.resize(m);for(uint32_t j=0;j<m;j++)rpod(i,x.fields[j]);list_.push_back(x);
    }
}
