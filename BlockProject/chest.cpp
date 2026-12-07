#include "chest.hpp"
#include "chest_assets.hpp"
#include "biomes.hpp"
#include "trees.hpp"
#include "quality.hpp"
#include <cmath>
#include <algorithm>
static const float CB=32.0f, CS=4.0f, CH=24.0f;
static void addTri(std::vector<SceneTri>&out,float ax,float ay,float az,float bx,float by,float bz,
                   float cx,float cy,float cz,float dx,float dy,float dz,
                   Uint8 r,Uint8 g,Uint8 b,const ChestCamera&cam,int W,int H){
    float f=W*.5f/std::tan(39.f*3.14159265f/180.f);
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
    auto proj=[&](float wx,float wy,float wz,float&sx,float&sy,float&d){float dx=wx-cam.x,dy=wy-cam.y,dz=wz-cam.z;d=fx*dx+fy*dy+fz*dz;if(d<4)return false;float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;sx=W*.5f+f*xx/d;sy=H*.5f-f*yy/d;return true;};
    float p0x,p0y,p1x,p1y,p2x,p2y,p3x,p3y,d;
    if(!proj(ax,ay,az,p0x,p0y,d)||!proj(bx,by,bz,p1x,p1y,d)||!proj(cx,cy,cz,p2x,p2y,d)||!proj(dx,dy,dz,p3x,p3y,d))return;
    SceneTri t;t.d=d;t.r=r;t.g=g;t.b=b;t.x[0]=p0x;t.y[0]=p0y;t.x[1]=p1x;t.y[1]=p1y;t.x[2]=p2x;t.y[2]=p2y;out.push_back(t);
    SceneTri u;u.d=d;u.r=r;u.g=g;u.b=b;u.x[0]=p0x;u.y[0]=p0y;u.x[1]=p2x;u.y[1]=p2y;u.x[2]=p3x;u.y[2]=p3y;out.push_back(u);
}
bool ChestSystem::place(int bx,int by){
    if(occupied(bx,by))return false;
    ChestEntity c;c.bx=bx;c.by=by;for(int i=0;i<64;i++)c.grades[i]=-1;
    GroundSample gs;bp_ground_sample(bx*CB+16,by*CB+16,(int)seed_,0,0,0,&gs);
    int b=gs.biome;
    // Python chest_filter_items: the biome's food, leaf, products and wood.
    c.filter_items={0,CHEST_FILTER_DELIVERIES};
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
bool ChestSystem::occupied(int bx,int by) const {
    for(auto &c:list_)if(c.bx==bx&&c.by==by)return true;return false;
}
bool ChestSystem::overlaps_player(int bx,int by,float x,float y,float z,float r,float h) const {
    float x0=bx*CB,x1=x0+CB,y0=by*CB,y1=y0+CB,z0=0,z1=CH;
    return x+r>x0&&x-r<x1&&y+r>y0&&y-r<y1&&z+h>z0&&z<z1;
}
void ChestSystem::collide_player(float &x,float &y,float &z,float &vz,float r,float h) const {
    for(auto &c:list_){
        float x0=c.bx*CB,x1=x0+CB,y0=c.by*CB,y1=y0+CB,z1=CH;
        if(!(x+r>x0&&x-r<x1&&y+r>y0&&y-r<y1&&z+h>0&&z<z1))continue;
        if(vz<=0&&z>=z1-10){z=z1;vz=0;continue;}
        float oL=(x+r)-x0,oR=x1-(x-r),oT=(y+r)-y0,oB=y1-(y-r);
        float mx=std::min(oL,oR),my=std::min(oT,oB);
        if(mx<my){if(oL<oR)x=x0-r;else x=x1+r;}else{if(oT<oB)y=y0-r;else y=y1+r;}
    }
}
static int chest_category(int id){
    // Food, leaf, seed, wood, ingredient, finished goods, tools.
    // A chest holds one category only, even when its lid is ANY.
    if(id==8||id==5||id==29||id==30||id==18||id==28||id==84||id==89)return 1;
    if(id==7||id==6||id==31||id==32||id==20||id==25||id==16||id==85||id==90)return 2;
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
bool ChestSystem::accepts(int index,int item) const{
    if(index<0||index>=(int)list_.size()||item<=0)return false;
    const ChestEntity&c=list_[index];
    if(c.filter==CHEST_FILTER_DELIVERIES)return true;
    if(c.filter!=0&&c.filter!=item)return false;
    int cat=chest_category(item);
    for(int j=0;j<64;j++)if(c.ids[j]>0&&c.counts[j]>0)return chest_category(c.ids[j])==cat;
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
    int best=-1;float bd=maxdist<0.0f?1e30f:maxdist;
    for(int i=0;i<(int)list_.size();i++){
        const auto&c=list_[i];if(c.filter!=0&&c.filter!=CHEST_FILTER_DELIVERIES&&c.filter!=item)continue;
        if(count_of(i,item)<need)continue;
        float d=std::hypot((c.bx+.5f)*CB-x,(c.by+.5f)*CB-y);
        if(d<bd){bd=d;best=i;}
    }
    return best;
}
int ChestSystem::find_accepting(float x,float y,int item,float maxdist) const{
    int best=-1;float bd=maxdist<0.0f?1e30f:maxdist;
    for(int i=0;i<(int)list_.size();i++){
        if(!accepts(i,item))continue;
        float d=std::hypot((list_[i].bx+.5f)*CB-x,(list_[i].by+.5f)*CB-y);
        if(d<bd){bd=d;best=i;}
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
    int best=-1;float bd=maxdist<0.0f?1e30f:maxdist;
    int cat=chest_category(item);
    // 1. A chest explicitly filtered to this item.
    for(int i=0;i<(int)list_.size();i++){
        const auto&c=list_[i];if(c.filter!=item||!accepts(i,item))continue;
        float d=std::hypot((c.bx+.5f)*CB-x,(c.by+.5f)*CB-y);if(d<bd){bd=d;best=i;}
    }
    if(best>=0)return best;
    // 2. An ANY chest already holding this category is the category chest.
    bd=maxdist<0.0f?1e30f:maxdist;
    for(int i=0;i<(int)list_.size();i++){
        const auto&c=list_[i];if(c.filter!=0||!accepts(i,item))continue;
        bool has=false,other=false;
        for(int j=0;j<64;j++)if(c.ids[j]>0&&c.counts[j]>0){if(chest_category(c.ids[j])==cat)has=true;else other=true;}
        if(!has||other)continue;
        float d=std::hypot((c.bx+.5f)*CB-x,(c.by+.5f)*CB-y);if(d<bd){bd=d;best=i;}
    }
    if(best>=0)return best;
    // 3. Any empty chest takes the leftovers that have no category chest.
    for(int i=0;i<(int)list_.size();i++){
        const auto&c=list_[i];if(c.filter!=0||!accepts(i,item))continue;
        bool empty=true;for(int j=0;j<64;j++)if(c.ids[j]>0&&c.counts[j]>0){empty=false;break;}
        if(!empty)continue;
        float d=std::hypot((c.bx+.5f)*CB-x,(c.by+.5f)*CB-y);if(d<bd){bd=d;best=i;}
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
    int best=-1;float bd=radius;
    for(int i=0;i<(int)list_.size();i++){
        const auto&c=list_[i];if(c.filter!=0&&c.filter!=CHEST_FILTER_DELIVERIES&&c.filter!=item)continue;
        if(count_of(i,item)<need)continue;
        float d=std::hypot((c.bx+.5f)*CB-x,(c.by+.5f)*CB-y);if(d<bd){bd=d;best=i;}
    }
    return best;
}
int ChestSystem::find_delivery_chest(float x,float y,float radius) const{
    int best=-1;float bd=radius;
    for(int i=0;i<(int)list_.size();i++){
        if(list_[i].filter!=CHEST_FILTER_DELIVERIES)continue;
        float d=std::hypot((list_[i].bx+.5f)*CB-x,(list_[i].by+.5f)*CB-y);if(d<bd){bd=d;best=i;}
    }
    return best;
}
int ChestSystem::find_food(float x,float y,float maxdist) const{
    int best=-1;float bd=maxdist<0.0f?1e30f:maxdist;
    for(int i=0;i<(int)list_.size();i++){
        if(!has_food(i))continue;
        float d=std::hypot((list_[i].bx+.5f)*CB-x,(list_[i].by+.5f)*CB-y);
        if(d<bd){bd=d;best=i;}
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
        float x0=c.bx*CB,x1=x0+CB,y0=c.by*CB,y1=y0+CB,z0=0,z1=CH;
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
        if(std::hypot(cx-px,cy-py)>22*CB)continue;
        for(int i=0;i<CHEST_VOXEL_COUNT;i++){
            auto &v=CHEST_VOXELS[i];
            float lx=v.x*CS,ly=v.y*CS,lz=v.z*CS;
            if(v.part==1){
                // Lift the complete lid straight up and slightly back.  A
                // hinge rotation was making the lid vanish into the base and
                // exposing only the latch.
                lz += c.open*14.0f;
                ly -= c.open*2.0f;
            }
            float wx=cx+lx,wy=cy+ly,z0=lz,z1=z0+CS;
            float x0=wx-CS/2,x1=wx+CS/2,y0=wy-CS/2,y1=wy+CS/2;
            Uint8 r=v.r,g=v.g,b=v.b;
            addTri(out,x0,y0,z1,x1,y0,z1,x1,y1,z1,x0,y1,z1,r,g,b,cam,W,H);
            addTri(out,x0,y0,z0,x0,y1,z0,x1,y1,z0,x1,y0,z0,r/2,g/2,b/2,cam,W,H);
            addTri(out,x0,y0,z0,x1,y0,z0,x1,y0,z1,x0,y0,z1,r*7/10,g*7/10,b*7/10,cam,W,H);
            addTri(out,x1,y1,z0,x0,y1,z0,x0,y1,z1,x1,y1,z1,r*7/10,g*7/10,b*7/10,cam,W,H);
            addTri(out,x0,y1,z0,x0,y0,z0,x0,y0,z1,x0,y1,z1,r*6/10,g*6/10,b*6/10,cam,W,H);
            addTri(out,x1,y0,z0,x1,y1,z0,x1,y1,z1,x1,y0,z1,r*8/10,g*8/10,b*8/10,cam,W,H);
        }
    }
}

#include "saveio.hpp"
void ChestSystem::save(std::ostream&o) const{
    wpod(o,(uint32_t)list_.size());
    for(auto&c:list_){
        wpod(o,c.bx);wpod(o,c.by);wpod(o,c.want_open);wpod(o,c.open);wpod(o,c.filter);
        for(int j=0;j<64;j++){wpod(o,c.ids[j]);wpod(o,c.counts[j]);wpod(o,c.grades[j]);}
        wpod(o,(uint32_t)c.filter_items.size());for(int v:c.filter_items)wpod(o,v);
    }
}
void ChestSystem::load(std::istream&i){
    list_.clear();uint32_t n=0;rpod(i,n);
    for(uint32_t k=0;k<n;k++){
        ChestEntity c;rpod(i,c.bx);rpod(i,c.by);rpod(i,c.want_open);rpod(i,c.open);rpod(i,c.filter);
        for(int j=0;j<64;j++){rpod(i,c.ids[j]);rpod(i,c.counts[j]);rpod(i,c.grades[j]);}
        uint32_t m=0;rpod(i,m);c.filter_items.resize(m);for(uint32_t j=0;j<m;j++)rpod(i,c.filter_items[j]);
        if(std::find(c.filter_items.begin(),c.filter_items.end(),CHEST_FILTER_DELIVERIES)==c.filter_items.end())c.filter_items.push_back(CHEST_FILTER_DELIVERIES);
        list_.push_back(c);
    }
}
