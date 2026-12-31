#include "fov.hpp"
#include "chest.hpp"
#include "chest_mesh_assets.hpp"
#include "gl_scene.hpp"
#include "biomes.hpp"
#include "trees.hpp"
#include "quality.hpp"
#include "market.hpp"
#include <cmath>
#include <algorithm>
static const float CB=32.0f, CS=4.0f, CH=28.0f;
static void addTri(std::vector<SceneTri>&out,float ax,float ay,float az,float bx,float by,float bz,
                   float cx,float cy,float cz,float dx,float dy,float dz,
                   Uint8 r,Uint8 g,Uint8 b,const ChestCamera&cam,int W,int H){
    float f=W*.5f/fov_tan();
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
    auto proj=[&](float wx,float wy,float wz,float&sx,float&sy,float&d){float dx=wx-cam.x,dy=wy-cam.y,dz=wz-cam.z;d=fx*dx+fy*dy+fz*dz;if(d<4)return false;float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;sx=W*.5f+f*xx/d;sy=H*.5f-f*yy/d;return true;};
    float p0x,p0y,p1x,p1y,p2x,p2y,p3x,p3y,d0,d1,d2,d3;
    if(!proj(ax,ay,az,p0x,p0y,d0)||!proj(bx,by,bz,p1x,p1y,d1)||!proj(cx,cy,cz,p2x,p2y,d2)||!proj(dx,dy,dz,p3x,p3y,d3))return;
    SceneTri t;t.d=(d0+d1+d2)/3.0f;t.r=r;t.g=g;t.b=b;t.x[0]=p0x;t.y[0]=p0y;t.x[1]=p1x;t.y[1]=p1y;t.x[2]=p2x;t.y[2]=p2y;out.push_back(t);
    SceneTri u;u.d=(d0+d2+d3)/3.0f;u.r=r;u.g=g;u.b=b;u.x[0]=p0x;u.y[0]=p0y;u.x[1]=p2x;u.y[1]=p2y;u.x[2]=p3x;u.y[2]=p3y;out.push_back(u);
}
bool ChestSystem::place(int bx,int by,int bz){
    if(bz<0)return false;
    if(occupied(bx,by))return false;
    ChestEntity c;c.bx=bx;c.by=by;c.bz=bz;for(int i=0;i<64;i++)c.grades[i]=-1;
    GroundSample gs;bp_ground_sample(bx*CB+16,by*CB+16,(int)seed_,0,0,0,&gs);
    int b=gs.biome;
    // Python chest_filter_items: the biome's food, leaf, products and wood.
    c.filter_items={0,CHEST_FILTER_COIN};
    auto add=[&](int id){if(std::find(c.filter_items.begin(),c.filter_items.end(),id)==c.filter_items.end())c.filter_items.push_back(id);};
    if(b==0){add(29);add(31);} // snow: berries / red mushroom
    else if(b==6){add(30);add(32);} // desert: cactus fruit / agave
    else if(b==9){add(18);add(20);} // barren: hardberries / pipeleaf
    else if(b==10){add(5);add(6);} // tropics: bananas / cocoa
    else if(b==11){add(27);add(28);} // flowers: honeycomb / honey
    else if(b==12){add(84);add(85);add(86);} // Black Forest: blackberry / resin / blackwood
    else if(b==13){add(89);add(90);add(91);} // Blast Forest: boom berry / pomegranate / redwood
    else if(b==14){for(int id=99;id<=118;id++)add(id);} // Colorful Forest: all 20 wood types
    else if(b==15){for(int id=119;id<=138;id++)add(id);} // Masonry: all 20 stone types
    else if(b==16){for(int id=140;id<=159;id++)add(id);} // Clay biome: all 20 clay types
    else if(b==7){add(8);add(7);add(14);add(16);} // savanna
    else {add(8);add(7);} // temperate: bread / tobacco
    add(2); // wood
    for(int i=54;i<=64;i++)add(i); // finished artisan/brew goods
    list_.push_back(c);return true;
}
bool ChestSystem::occupied(int bx,int by,int bz) const {
    for(auto &c:list_)if(c.bx==bx&&c.by==by&&(bz<0||c.bz==bz))return true;return false;
}
bool ChestSystem::overlaps_player(int bx,int by,float x,float y,float z,float r,float h,int bz) const {
    float x0=bx*CB,x1=x0+CB,y0=by*CB,y1=y0+CB,z0=bz*CB,z1=z0+CH;
    return x+r>x0&&x-r<x1&&y+r>y0&&y-r<y1&&z+h>z0&&z<z1;
}
void ChestSystem::collide_player(float &x,float &y,float &z,float &vz,float r,float h) const {
    for(auto &c:list_){
        float x0=c.bx*CB,x1=x0+CB,y0=c.by*CB,y1=y0+CB,z0=c.bz*CB,z1=z0+CH;
        if(!(x+r>x0&&x-r<x1&&y+r>y0&&y-r<y1&&z+h>z0&&z<z1))continue;
        if(vz<=0&&z>=z1-10){z=z1;vz=0;continue;}
        float oL=(x+r)-x0,oR=x1-(x-r),oT=(y+r)-y0,oB=y1-(y-r);
        float mx=std::min(oL,oR),my=std::min(oT,oB);
        if(mx<my){if(oL<oR)x=x0-r;else x=x1+r;}else{if(oT<oB)y=y0-r;else y=y1+r;}
    }
}
static int chest_category(int id){
    // Food, leaf, seed, wood, ingredient, finished goods, tools.
    // A chest holds one category only, even when its lid is ANY.
    if(id==8||id==5||id==29||id==30||id==18||id==28||id==84||id==89||id==16)return 1;
    if(id==7||id==6||id==31||id==32||id==20||id==25||id==85||id==90)return 2;
    if((id>=9&&id<=26)||id==33||id==87||id==88||id==92||id==93)return 3;
    if((id>=2&&id<=4)||id==86||id==91||(id>=99&&id<=118))return 4;
    if((id>=119&&id<=138)||(id>=140&&id<=159))return 4;
    if(id==94||id==95||id==96)return 6;
    if(id==14||id==27||id==40)return 5;
    if(id>=54&&id<=64)return 6;
    if(id>=67&&id<=82)return 6;
    if(id>=94&&id<=98)return 6;
    return 7;
}
static int product_family(int id){
    switch(id){
        case 54:case 79:return 54; // cigar / honey cigar
        case 55:return 55;
        case 56:return 56;
        case 57:case 78:return 57; // chocolate / chili chocolate
        case 58:case 80:return 58; // highflower joint
        case 59:case 67:case 69:case 71:case 72:case 73:return 59; // beer styles
        case 60:return 60;
        case 61:case 68:case 70:return 61; // mezcal styles
        case 62:return 62;
        case 63:return 63;
        case 64:case 81:case 82:return 64; // mead styles
        default:return id;
    }
}
static bool specific_cat_ok(int item,int wanted){
    return item==wanted||product_family(item)==product_family(wanted);
}
bool ChestSystem::accepts(int index,int item) const{
    if(index<0||index>=(int)list_.size()||item<=0)return false;
    const ChestEntity&c=list_[index];
    if(c.filter==CHEST_FILTER_COIN)return item==ITEM_COIN;
    int cat=chest_category(item);
    if(c.cat_filter<0){if(!specific_cat_ok(item,-c.cat_filter))return false;}
    else if(c.cat_filter&&cat!=c.cat_filter)return false;
    if(c.filter!=0&&c.filter!=item)return false;
    for(int j=0;j<64;j++)if(c.ids[j]>0&&c.counts[j]>0)return c.cat_filter<0?true:chest_category(c.ids[j])==cat;
    return true;
}
int ChestSystem::count_of(int index,int item) const{
    if(index<0||index>=(int)list_.size())return 0;int n=0;const auto&c=list_[index];
    for(int j=0;j<64;j++)if(c.ids[j]==item)n+=c.counts[j];return n;
}
int ChestSystem::add(int index,int item,int count,int grade){
    if(index<0||index>=(int)list_.size()||item<=0||count<=0||!accepts(index,item))return 0;
    auto&c=list_[index];int left=count;
    for(int j=0;j<64&&left>0;j++)if(c.ids[j]==item&&c.counts[j]<100){
        int n=std::min(left,100-c.counts[j]);
        if(grade>=0){if(c.grades[j]<0)c.grades[j]=grade;else c.grades[j]=quality_merge(c.grades[j],c.counts[j],grade,n);}
        c.counts[j]+=n;left-=n;
    }
    for(int j=0;j<64&&left>0;j++)if(c.ids[j]==0||c.counts[j]<=0){
        int n=std::min(left,100);c.ids[j]=item;c.counts[j]=n;c.grades[j]=grade;left-=n;
    }
    return count-left;
}
int ChestSystem::take(int index,int item,int count,int &grade){
    grade=3;if(index<0||index>=(int)list_.size()||item<=0||count<=0)return 0;
    auto&c=list_[index];int left=count,total=0;long long gsum=0;
    for(int j=0;j<64&&left>0;j++)if(c.ids[j]==item&&c.counts[j]>0){
        int n=std::min(left,c.counts[j]);int g=c.grades[j]>=0?c.grades[j]:3;
        c.counts[j]-=n;left-=n;total+=n;gsum+=(long long)g*n;
        if(c.counts[j]<=0){c.ids[j]=0;c.counts[j]=0;c.grades[j]=-1;}
    }
    if(total>0)grade=(int)std::llround((double)gsum/total);
    return total;
}
int ChestSystem::find_with(float x,float y,int item,int need,float maxdist) const{
    int best=-1;float bd=maxdist<0.0f?1e30f:maxdist*maxdist;
    for(int i=0;i<(int)list_.size();i++){
        const auto&c=list_[i];
        if(c.filter==CHEST_FILTER_COIN){if(item!=ITEM_COIN)continue;}
        else if(c.filter!=0&&c.filter!=item)continue;
        float dx=(c.bx+.5f)*CB-x,dy=(c.by+.5f)*CB-y;float d2=dx*dx+dy*dy;
        if(d2>=bd)continue;
        if(count_of(i,item)<need)continue;
        bd=d2;best=i;
    }
    return best;
}
int ChestSystem::find_accepting(float x,float y,int item,float maxdist) const{
    int best=-1;float bd=maxdist<0.0f?1e30f:maxdist*maxdist;
    for(int i=0;i<(int)list_.size();i++){
        const auto&c=list_[i];
        float dx=(c.bx+.5f)*CB-x,dy=(c.by+.5f)*CB-y;float d2=dx*dx+dy*dy;
        if(d2>=bd)continue;
        if(!accepts(i,item))continue;
        bd=d2;best=i;
    }
    return best;
}
bool ChestSystem::has_food(int index) const{
    if(index<0||index>=(int)list_.size())return false;const auto&c=list_[index];
    for(int j=0;j<64;j++)if(c.ids[j]>0&&c.counts[j]>0&&chest_category(c.ids[j])==1)return true;
    return false;
}
int ChestSystem::category_of(int item) const{return chest_category(item);}
int ChestSystem::find_deposit(float x,float y,int item,float maxdist) const{
    // A camp's category chests (leaves, food, seeds, finished goods, gold)
    // keep their category: a chest already holding this category is used
    // even if empty elsewhere; an empty generic chest is only taken when no
    // local category chest exists (e.g. the camp's own goods chest emptied by
    // the courier) — never let another category's surplus squat in it.
    int cat=chest_category(item);
    const float LOCAL2=2500.0f*2500.0f;
    const float MD2=maxdist<0.0f?1e30f:maxdist*maxdist;
    int best_cat=-1,best_empty=-1;float d_cat=1e30f,d_empty=1e30f;
    for(int i=0;i<(int)list_.size();i++){
        const auto&c=list_[i];
        float dx=(c.bx+.5f)*CB-x,dy=(c.by+.5f)*CB-y;float d=dx*dx+dy*dy;
        if(d>MD2)continue;
        if(d>=d_empty&&d>=d_cat+6.0e5f)continue;
        bool empty=true,has=false,other=false,room=false;
        for(int j=0;j<64;j++){
            int id=c.ids[j];
            if(id<=0||c.counts[j]<=0){room=true;continue;}
            empty=false;
            if(id==item&&c.counts[j]<100)room=true;
            if(chest_category(id)==cat)has=true;else other=true;
        }
        if(c.filter==item){
            if(!room)continue;
            if(!accepts(i,item))continue;
            if(d<d_cat){d_cat=d;best_cat=i;}
            continue;
        }
        if(c.filter!=0)continue;
        if(c.cat_filter){
            if(c.cat_filter<0){
                if(!accepts(i,item))continue;
                if(room&&d<d_cat){d_cat=d;best_cat=i;}
                continue;
            }
            if(c.cat_filter!=cat)continue;
            if(room&&accepts(i,item)&&d<d_cat){d_cat=d;best_cat=i;}
            continue;
        }
        if(!empty&&has&&!other){
            if(room&&accepts(i,item)&&d<d_cat){d_cat=d;best_cat=i;}
            continue;
        }
        if(empty&&d<d_empty){d_empty=d;best_empty=i;}
    }
    if(best_cat>=0&&(d_cat<=LOCAL2||best_empty<0||d_empty>LOCAL2))return best_cat;
    if(best_empty>=0)return best_empty;
    return best_cat;
}
int ChestSystem::find_proper_deposit(float x,float y,int item,float maxdist) const{
    int best=-1;float bd=maxdist<0.0f?1e30f:maxdist*maxdist;
    int cat=chest_category(item);
    for(int i=0;i<(int)list_.size();i++){
        const auto&c=list_[i];
        float dx=(c.bx+.5f)*CB-x,dy=(c.by+.5f)*CB-y;float d2=dx*dx+dy*dy;
        if(d2>=bd)continue;
        bool room=false;
        for(int j=0;j<64;j++){
            int id=c.ids[j];
            if(id<=0||c.counts[j]<=0){room=true;continue;}
            if(id==item&&c.counts[j]<100)room=true;
        }
        if(!room)continue;
        bool proper=false;
        if(c.cat_filter<0)proper=specific_cat_ok(item,-c.cat_filter);
        else if(c.cat_filter>0)proper=(cat==c.cat_filter);
        else if(c.filter==item)proper=true;
        if(!proper)continue;
        if(!accepts(i,item))continue;
        bd=d2;best=i;
    }
    return best;
}
std::vector<int> ChestSystem::items_in_radius(float x,float y,float radius) const{
    std::vector<int> out;
    for(const auto&c:list_){
        float d=std::hypot((c.bx+.5f)*CB-x,(c.by+.5f)*CB-y);if(d>radius)continue;
        for(int j=0;j<64;j++)if(c.ids[j]>0&&c.counts[j]>0&&std::find(out.begin(),out.end(),c.ids[j])==out.end())out.push_back(c.ids[j]);
    }
    return out;
}
int ChestSystem::find_with_radius(float x,float y,float radius,int item,int need) const{
    int best=-1;float bd=radius*radius;
    for(int i=0;i<(int)list_.size();i++){
        const auto&c=list_[i];
        if(c.filter==CHEST_FILTER_COIN){if(item!=ITEM_COIN)continue;}
        else if(c.filter!=0&&c.filter!=item)continue;
        float dx=(c.bx+.5f)*CB-x,dy=(c.by+.5f)*CB-y;float d2=dx*dx+dy*dy;if(d2>=bd)continue;
        if(count_of(i,item)<need)continue;
        bd=d2;best=i;
    }
    return best;
}
int ChestSystem::find_coin_chest(float x,float y,float radius) const{
    int best=-1;float bd=radius;
    for(int i=0;i<(int)list_.size();i++){
        if(list_[i].filter!=CHEST_FILTER_COIN)continue;
        float d=std::hypot((list_[i].bx+.5f)*CB-x,(list_[i].by+.5f)*CB-y);if(d<bd){bd=d;best=i;}
    }
    return best;
}
int ChestSystem::find_delivery_chest(float x,float y,float radius) const{return find_coin_chest(x,y,radius);}
bool ChestSystem::has_coin_chest(float x,float y,float radius) const{return find_coin_chest(x,y,radius)>=0;}
std::vector<int> ChestSystem::sellable_resources_in_radius(float x,float y,float radius) const{
    std::vector<int> out;
    auto add=[&](int id){
        if(id<=0||market_base_price(id)<=0.0f)return;
        if(std::find(out.begin(),out.end(),id)==out.end())out.push_back(id);
    };
    for(const auto&c:list_){
        float d=std::hypot((c.bx+.5f)*CB-x,(c.by+.5f)*CB-y);
        if(d>radius)continue;
        if(c.filter==CHEST_FILTER_COIN)continue;
        if(c.cat_filter<0)add(-c.cat_filter);
        else if(c.filter>0)add(c.filter);
        else if(c.cat_filter>0){
            // Generic category: its sellable contents are the resources.
            for(int j=0;j<64;j++)if(c.ids[j]>0&&c.counts[j]>0)add(c.ids[j]);
        }
    }
    std::sort(out.begin(),out.end());
    return out;
}
int ChestSystem::find_food(float x,float y,float maxdist) const{
    int best=-1;float bd=maxdist<0.0f?1e30f:maxdist*maxdist;
    for(int i=0;i<(int)list_.size();i++){
        const auto&c=list_[i];
        if(c.filter==CHEST_FILTER_COIN)continue;
        float dx=(c.bx+.5f)*CB-x,dy=(c.by+.5f)*CB-y;float d2=dx*dx+dy*dy;
        if(d2>=bd)continue;
        if(!has_food(i))continue;
        bd=d2;best=i;
    }
    return best;
}
int ChestSystem::nearest(float x,float y,float distance) const {
    int best=-1;float bd=distance;
    for(size_t i=0;i<list_.size();i++){float d=std::hypot((list_[i].bx+.5f)*CB-x,(list_[i].by+.5f)*CB-y);if(d<=bd){bd=d;best=(int)i;}}
    return best;
}
void ChestSystem::set_open(int index,bool open){if(index>=0&&index<(int)list_.size())list_[index].want_open=open;}
void ChestSystem::update(float dt){
    for(auto &c:list_){float target=c.want_open?1.0f:0.0f;c.open+=(target-c.open)*std::min(1.0f,dt*7.0f);if(std::fabs(target-c.open)<.01f)c.open=target;}
}
void ChestSystem::cycle_filter(int index,int dir){
    ChestEntity*c=get(index);if(!c||c->filter_items.empty())return;
    c->cat_filter=0;
    int pos=0;for(size_t i=0;i<c->filter_items.size();i++)if(c->filter_items[i]==c->filter)pos=(int)i;
    pos=(pos+dir+(int)c->filter_items.size())%(int)c->filter_items.size();c->filter=c->filter_items[pos];
}
ChestEntity* ChestSystem::get(int index){if(index<0||index>=(int)list_.size())return nullptr;return &list_[index];}
ChestStrike ChestSystem::axe_hit(const ChestCamera&cam,float reach){
    ChestStrike out;
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float dx=cyw*cp,dy=syw*cp,dz=sp;
    float best=reach+1.0f;int besti=-1;
    for(size_t idx=0;idx<list_.size();idx++){
        auto &c=list_[idx];
        float x0=c.bx*CB,x1=x0+CB,y0=c.by*CB,y1=y0+CB,z0=c.bz*CB,z1=z0+CH;
        float tmin=0.0f,tmax=reach;
        auto slab=[&](float o,float d,float lo,float hi)->bool{
            if(std::fabs(d)<1e-6f)return o>=lo&&o<=hi;
            float a=(lo-o)/d,b=(hi-o)/d;if(a>b)std::swap(a,b);
            tmin=std::max(tmin,a);tmax=std::min(tmax,b);return tmin<=tmax;
        };
        if(!slab(cam.x,dx,x0,x1)||!slab(cam.y,dy,y0,y1)||!slab(cam.z,dz,z0,z1))continue;
        if(tmin<best){best=tmin;besti=(int)idx;}
    }
    if(besti<0)return out;
    out.hit=true;out.broken=true;out.item=44;
    // The chest itself is recovered. Its contents are deliberately discarded:
    // chopping a loaded chest destroys what was inside it.
    list_.erase(list_.begin()+besti);
    return out;
}
void ChestSystem::collect(int W,int H,const ChestCamera&cam,float px,float py,std::vector<SceneTri>&out) const {
    for(auto &c:list_){
        float cx=(c.bx+.5f)*CB,cy=(c.by+.5f)*CB;
        float cz=(float)c.bz*CB;
        float dist=std::hypot(cx-px,cy-py);
        if(dist>5200.0f)continue;   // same reach as the trees / people (fog ends at 5000)
        if(false&&dist>1600.0f){
            // Far LOD: simple wooden chest box (the Blender mesh is 2027 tris).
            float x0=cx-17.0f,x1=cx+17.0f,y0=cy-16.0f,y1=cy+16.0f,z0=cz,z1=cz+CH;
            auto face=[&](float ax,float ay,float az,float bx,float by,float bz,
                          float x2,float y2,float z2,float x3,float y3,float z3,Uint8 r,Uint8 g,Uint8 b){
                addTri(out,ax,ay,az,bx,by,bz,x2,y2,z2,x3,y3,z3,r,g,b,cam,W,H);
            };
            face(x0,y0,z1,x1,y0,z1,x1,y1,z1,x0,y1,z1,146,94,50);
            face(x0,y0,z0,x0,y1,z0,x1,y1,z0,x1,y0,z0,64,40,22);
            face(x0,y0,z0,x1,y0,z0,x1,y0,z1,x0,y0,z1,104,66,36);
            face(x1,y1,z0,x0,y1,z0,x0,y1,z1,x1,y1,z1,104,66,36);
            face(x0,y1,z0,x0,y0,z0,x0,y0,z1,x0,y1,z1,84,52,28);
            face(x1,y0,z0,x1,y1,z0,x1,y1,z1,x1,y0,z1,118,76,42);
            continue;
        }
        // Blender chest mesh: when it opens, the lid (part 1) and the rim
        // cubes Front/Left/Right/Cube.003 lift straight up together.
        float lift=c.open*10.0f;
        for(int i=0;i<CHEST_MESH_TRI_COUNT;i++){
            const ChestMeshTri&t=CHEST_MESH_TRIS[i];
            float dz=t.part?lift:0.0f;
            addTri(out,cx+t.ax,cy+t.ay,cz+t.az+dz,cx+t.bx,cy+t.by,cz+t.bz+dz,
                   cx+t.cx,cy+t.cy,cz+t.cz+dz,cx+t.cx,cy+t.cy,cz+t.cz+dz,t.r,t.g,t.b,cam,W,H);
        }
    }
}

#include "saveio.hpp"
void ChestSystem::collect_gl(GlScene&gl,const ChestCamera&cam,float px,float py) const{
    (void)cam;
    static GlMesh body_mesh,lid_mesh;static bool mesh_ready=false;
    if(!mesh_ready){
        std::vector<GlVertex> bv,lv;
        auto addTriTo=[&](std::vector<GlVertex>&v,const ChestMeshTri&t){
            GlVertex q[3];float X[3]={t.ax,t.bx,t.cx},Y[3]={t.ay,t.by,t.cy},Z[3]={t.az,t.bz,t.cz};
            for(int i=0;i<3;i++){
                q[i].x=X[i];q[i].y=Y[i];q[i].z=Z[i];
                q[i].r=t.r/255.0f;q[i].g=t.g/255.0f;q[i].b=t.b/255.0f;q[i].a=1;
                q[i].u=q[i].v=0;q[i].aux0=0;q[i].aux1=1;
            }
            v.push_back(q[0]);v.push_back(q[1]);v.push_back(q[2]);
        };
        for(int i=0;i<CHEST_MESH_TRI_COUNT;i++){
            const ChestMeshTri&t=CHEST_MESH_TRIS[i];
            addTriTo(t.part?lv:bv,t);
        }
        body_mesh=gl.createMesh(bv);lid_mesh=gl.createMesh(lv);mesh_ready=true;
    }
    static std::vector<GlInstance> bodies,lids;
    bodies.clear();lids.clear();
    for(auto&c:list_){
        float cx=(c.bx+.5f)*CB,cy=(c.by+.5f)*CB,cz=(float)c.bz*CB;
        if(std::hypot(cx-px,cy-py)>5200.0f)continue;
        GlInstance in{};in.x=cx;in.y=cy;in.z=cz;in.sx=in.sy=in.sz=1;
        in.tr=in.tg=in.tb=1;in.cr=in.cg=in.cb=1;
        bodies.push_back(in);
        if(c.open>0.001f){in.z=cz+c.open*10.0f;lids.push_back(in);}
        else lids.push_back(in);
    }
    if(!bodies.empty())gl.drawInstances(body_mesh,bodies,nullptr,0);
    if(!lids.empty())gl.drawInstances(lid_mesh,lids,nullptr,0);
}
void ChestSystem::save(std::ostream&o) const{
    wpod(o,(uint32_t)list_.size());
    for(auto&c:list_){
        wpod(o,c.bx);wpod(o,c.by);wpod(o,c.bz);wpod(o,c.want_open);wpod(o,c.open);wpod(o,c.filter);wpod(o,c.cat_filter);
        for(int j=0;j<64;j++){wpod(o,c.ids[j]);wpod(o,c.counts[j]);wpod(o,c.grades[j]);}
        wpod(o,(uint32_t)c.filter_items.size());for(int v:c.filter_items)wpod(o,v);
    }
}
void ChestSystem::load(std::istream&i){
    list_.clear();uint32_t n=0;rpod(i,n);
    for(uint32_t k=0;k<n;k++){
        ChestEntity c;rpod(i,c.bx);rpod(i,c.by);rpod(i,c.bz);rpod(i,c.want_open);rpod(i,c.open);rpod(i,c.filter);rpod(i,c.cat_filter);
        for(int j=0;j<64;j++){rpod(i,c.ids[j]);rpod(i,c.counts[j]);rpod(i,c.grades[j]);}
        uint32_t m=0;rpod(i,m);c.filter_items.resize(m);for(uint32_t j=0;j<m;j++)rpod(i,c.filter_items[j]);
        if(std::find(c.filter_items.begin(),c.filter_items.end(),CHEST_FILTER_COIN)==c.filter_items.end()){c.filter_items.push_back(CHEST_FILTER_COIN);}
        if(std::find(c.filter_items.begin(),c.filter_items.end(),0)==c.filter_items.end())c.filter_items.insert(c.filter_items.begin(),0);
        list_.push_back(c);
    }
}
