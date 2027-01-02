#include "fov.hpp"
#include "ship.hpp"
#include "biomes.hpp"
#include "ship_mesh_assets.hpp"
#include "gl_scene.hpp"
#include "saveio.hpp"
#include "trees.hpp"
#include "quality.hpp"
#include "settlements.hpp"
#include "market.hpp"
#include <cmath>
#include <algorithm>

static const float SHIP_SCALE=1.0f;

static void addBox(std::vector<SceneTri>&out,float x,float y,float z,float w,float h,float d,
                   unsigned char r,unsigned char g,unsigned char b,const ShipCamera&cam,int W,int H){
    float x0=x-w/2,x1=x+w/2,y0=y-d/2,y1=y+d/2,z0=z,z1=z+h;
    auto face=[&](float ax,float ay,float az,float bx,float by,float bz,
                  float cx,float cy,float cz,float dx,float dy,float dz,
                  unsigned char rr,unsigned char gg,unsigned char bb){
        float f=W*.5f/fov_tan();
        float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
        float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
        float wx[4]={ax,bx,cx,dx},wy[4]={ay,by,cy,dy},wz[4]={az,bz,cz,dz};
        float sx[4],sy[4],dd[4];
        for(int i=0;i<4;i++){
            float dxw=wx[i]-cam.x,dyw=wy[i]-cam.y,dzw=wz[i]-cam.z;
            dd[i]=fx*dxw+fy*dyw+fz*dzw;
            if(dd[i]<4.0f)return;
            float xx=rx*dxw+ry*dyw,yy=ux*dxw+uy*dyw+uz*dzw;
            sx[i]=W*.5f+f*xx/dd[i];sy[i]=H*.5f-f*yy/dd[i];
        }
        auto tri=[&](int a,int b,int c){
            SceneTri t;t.d=(dd[a]+dd[b]+dd[c])/3.0f;t.r=rr;t.g=gg;t.b=bb;
            t.x[0]=sx[a];t.y[0]=sy[a];t.x[1]=sx[b];t.y[1]=sy[b];t.x[2]=sx[c];t.y[2]=sy[c];out.push_back(t);
        };
        tri(0,1,2);tri(0,2,3);
    };
    face(x0,y0,z1,x1,y0,z1,x1,y1,z1,x0,y1,z1,r,g,b);
    face(x0,y0,z0,x0,y1,z0,x1,y1,z0,x1,y0,z0,r/2,g/2,b/2);
    face(x0,y0,z0,x1,y0,z0,x1,y0,z1,x0,y0,z1,r*7/10,g*7/10,b*7/10);
    face(x1,y1,z0,x0,y1,z0,x0,y1,z1,x1,y1,z1,r*7/10,g*7/10,b*7/10);
    face(x0,y1,z0,x0,y0,z0,x0,y0,z1,x0,y1,z1,r*6/10,g*6/10,b*6/10);
    face(x1,y0,z0,x1,y1,z0,x1,y1,z1,x1,y0,z1,r*8/10,g*8/10,b*8/10);
}

void ShipSystem::collide_player(float&x,float&y,float r) const{
    // Oriented hull footprint: keep the player outside the ship even when
    // the ship is rotated parallel to an arbitrary shoreline.
    float dx=x-anchor_x(),dy=y-anchor_y();
    float ca=std::cos(angle_),sa=std::sin(angle_);
    float lx=dx*ca+dy*sa, ly=-dx*sa+dy*ca;
    float x0=SHIP_COLLIDE_X0-r,x1=SHIP_COLLIDE_X1+r,y0=SHIP_COLLIDE_Y0-r,y1=SHIP_COLLIDE_Y1+r;
    if(lx<=x0||lx>=x1||ly<=y0||ly>=y1)return;
    float dl=lx-x0,dr=x1-lx,db=ly-y0,dt=y1-ly;
    float m=std::min(std::min(dl,dr),std::min(db,dt));
    if(m==dl)lx=x0;else if(m==dr)lx=x1;else if(m==db)ly=y0;else ly=y1;
    x=anchor_x()+lx*ca-ly*sa;
    y=anchor_y()+lx*sa+ly*ca;
}

void ShipSystem::collide_deck(float&lx,float&ly,float r) const{
    for(int it=0;it<3;it++){
        for(int i=0;i<SHIP_OBSTACLE_COUNT;i++){
            const ShipObstacle&o=SHIP_OBSTACLES[i];
            // Only tall structures that intersect a walking/tall player;
            // low trim/railings belong to the clamped deck edge.
            if(o.z1<=SHIP_DECK_Z+20.0f||o.z0>=SHIP_DECK_Z+68.0f)continue;
            float x0=o.x0-r,x1=o.x1+r,y0=o.y0-r,y1=o.y1+r;
            if(lx<=x0||lx>=x1||ly<=y0||ly>=y1)continue;
            float dl=lx-x0,dr=x1-lx,db=ly-y0,dt=y1-ly;
            float m=std::min(std::min(dl,dr),std::min(db,dt));
            if(m==dl)lx=x0;else if(m==dr)lx=x1;else if(m==db)ly=y0;else ly=y1;
        }
    }
    lx=std::clamp(lx,SHIP_WALK_X0,SHIP_WALK_X1);
    ly=std::clamp(ly,SHIP_WALK_Y0,SHIP_WALK_Y1);
}

static double market_base(int id){return market_base_price(id);}
bool ShipSystem::near(float x,float y,float distance) const{return std::hypot(x-anchor_x(),y-anchor_y())<=distance;}
int ShipSystem::hold_count(int id) const{int n=0;for(int i=0;i<32;i++)if(hold_ids[i]==id)n+=hold_counts[i];return n;}
int ShipSystem::hold_item(int slot,int&count,int&grade) const{if(slot<0||slot>=32)return 0;count=hold_counts[slot];grade=hold_grades[slot];return hold_ids[slot];}
bool ShipSystem::hold_take(int slot,int&id,int&count,int&grade){if(slot<0||slot>=32)return false;id=hold_ids[slot];count=hold_counts[slot];grade=hold_grades[slot];hold_ids[slot]=0;hold_counts[slot]=0;hold_grades[slot]=-1;return id>0&&count>0;}
bool ShipSystem::hold_add(int id,int count,int grade){
    if(id<=0||count<=0)return false;int left=count;
    for(int i=0;i<32&&left>0;i++)if(hold_ids[i]==id&&hold_counts[i]<100){int n=std::min(left,100-hold_counts[i]);if(grade>=0){if(hold_grades[i]<0)hold_grades[i]=grade;else hold_grades[i]=quality_merge(hold_grades[i],hold_counts[i],grade,n);}hold_counts[i]+=n;left-=n;}
    for(int i=0;i<32&&left>0;i++)if(hold_ids[i]==0||hold_counts[i]<=0){int n=std::min(left,100);hold_ids[i]=id;hold_counts[i]=n;hold_grades[i]=grade;left-=n;}
    return left==0;
}
static bool is_local_style_id(int id){return id>=67&&id<=82;}
static bool is_initial_market(int id){return id==ITEM_CIGAR||id==ITEM_MEZCAL||id==ITEM_LIQUEUR||id==ITEM_BEER||id==ITEM_DRIED_MUSHROOM;}
static bool item_in_market(int id){return market_item_known(id);}
void ShipSystem::refresh_market(){
    visible_market_.clear();
    // The homeland starts with exactly these five goods.  Everything else
    // has to become accessible through conquest or an NPC discovery.
    for(int id:{ITEM_CIGAR,ITEM_MEZCAL,ITEM_LIQUEUR,ITEM_BEER,ITEM_DRIED_MUSHROOM})visible_market_.push_back(id);
    for(int i=0;i<market_count();i++){
        int id=market_id_at(i);
        if(is_initial_market(id))continue;
        if(is_local_style_id(id)){
            if(!local_known_[id-67]&&!unlocked_.count(id))continue;
        }else if(!unlocked_.count(id))continue;
        visible_market_.push_back(id);
    }
}
void ShipSystem::unlock_item(int id){
    if(id<=0||!item_in_market(id))return;
    if(unlocked_.insert(id).second)refresh_market();
}
bool ShipSystem::item_unlocked(int id) const{return is_initial_market(id)||unlocked_.count(id)>0;}
static int crop_market_item(int k){
    static const int a[22]={8,7,29,31,30,32,14,16,18,20,5,6,0,0,0,0,25,28,84,85,89,90};
    return (k>=0&&k<22)?a[k]:0;
}
void ShipSystem::unlock_settlement(const SettlementSystem& settlements,int index){
    const Settlement*s=settlements.get(index);if(!s)return;
    unlock_item(crop_market_item(s->food_kind));
    unlock_item(crop_market_item(s->leaf_kind));
    for(const auto&f:s->fields)if(f.active)unlock_item(crop_market_item(f.target_kind>=0?f.target_kind:f.kind));
}
void ShipSystem::set_seed(int seed){seed_=seed;bp_ship_anchor(seed_,ax_,ay_);angle_=bp_shore_tangent_angle(ax_,ay_,seed_);}
void ShipSystem::set_anchor(float x,float y,float angle){ax_=x;ay_=y;angle_=angle;}
float ShipSystem::anchor_x() const{return ax_;}
float ShipSystem::anchor_y() const{return ay_;}
float ShipSystem::ship_angle() const{return angle_;}
void ShipSystem::set_local_known(int id,bool known){
    if(!is_local_style_id(id))return;bool before=local_known_[id-67];if(before==known)return;
    local_known_[id-67]=known;if(known)unlocked_.insert(id);refresh_market();
}
int ShipSystem::sellables() const{return (int)visible_market_.size();}
int ShipSystem::sellable_id(int index) const{return index>=0&&index<(int)visible_market_.size()?visible_market_[index]:0;}
int ShipSystem::per_ten(int id) const{
    if(!item_unlocked(id))return 0;
    if(market_)return market_->per_ten(market_faction_,id);
    double b=market_base(id);return (int)std::llround(b*10.0);
}
int ShipSystem::sell_all(int id){
    if(!item_unlocked(id))return 0;double b=market_base(id);if(b<=0.0)return 0;double total=0.0;
    for(int i=0;i<32;i++)if(hold_ids[i]==id&&hold_counts[i]>0){
        int g=hold_grades[i]>=0?hold_grades[i]:4;
        if(market_)total+=(double)market_->sell(market_faction_,id,hold_counts[i],g);
        else total+=b*(1.0+0.05*(g-4))*hold_counts[i];
        hold_ids[i]=0;hold_counts[i]=0;hold_grades[i]=-1;
    }
    return (int)std::llround(total);
}
void ShipSystem::save(std::ostream&o) const{for(int i=0;i<32;i++){wpod(o,hold_ids[i]);wpod(o,hold_counts[i]);wpod(o,hold_grades[i]);}wpod(o,(uint32_t)unlocked_.size());for(int id:unlocked_)wpod(o,id);}
void ShipSystem::load(std::istream&i){unlocked_.clear();for(int j=0;j<32;j++){rpod(i,hold_ids[j]);rpod(i,hold_counts[j]);rpod(i,hold_grades[j]);}uint32_t n=0;rpod(i,n);for(uint32_t j=0;j<n;j++){int id=0;rpod(i,id);unlocked_.insert(id);}refresh_market();}
void ShipSystem::collect_gl(GlScene& gl,float px,float py) const{
    if(std::hypot(anchor_x()-px,anchor_y()-py)>5600.0f)return;
    const float ca=std::cos(angle_),sa=std::sin(angle_);
    std::vector<GlVertex> v;v.reserve(SHIP_TRI_COUNT*3);
    for(int i=0;i<SHIP_TRI_COUNT;i++){
        const ShipMeshTri&t=SHIP_TRIS[i];
        float X[3]={t.ax*SHIP_SCALE,t.bx*SHIP_SCALE,t.cx*SHIP_SCALE};
        float Y[3]={t.ay*SHIP_SCALE,t.by*SHIP_SCALE,t.cy*SHIP_SCALE};
        float Z[3]={t.az*SHIP_SCALE,t.bz*SHIP_SCALE,t.cz*SHIP_SCALE};
        for(int k=0;k<3;k++){
            GlVertex q{};
            q.x=anchor_x()+X[k]*ca-Y[k]*sa;
            q.y=anchor_y()+X[k]*sa+Y[k]*ca;
            q.z=Z[k];
            q.r=t.r/255.0f;q.g=t.g/255.0f;q.b=t.b/255.0f;q.a=1.0f;
            q.u=q.v=0.0f;q.aux0=0.0f;q.aux1=1.0f;
            v.push_back(q);
        }
    }
    gl.drawWorldMesh(v);
}
void ShipSystem::collect(int W,int H,const ShipCamera&cam,float px,float py,std::vector<SceneTri>&out) const{
    if(std::hypot(anchor_x()-px,anchor_y()-py)>5600.0f)return;
    const float f=W*.5f/fov_tan();
    const float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    const float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
    const float ca=std::cos(angle_),sa=std::sin(angle_);
    const float NEAR=6.0f;
    struct CV{float x,y,d;};
    for(int i=0;i<SHIP_TRI_COUNT;i++){
        const ShipMeshTri&t=SHIP_TRIS[i];
        float X[3]={t.ax*SHIP_SCALE,t.bx*SHIP_SCALE,t.cx*SHIP_SCALE};
        float Y[3]={t.ay*SHIP_SCALE,t.by*SHIP_SCALE,t.cy*SHIP_SCALE};
        float Z[3]={t.az*SHIP_SCALE,t.bz*SHIP_SCALE,t.cz*SHIP_SCALE};
        CV in[3];
        for(int k=0;k<3;k++){
            float wx=anchor_x()+X[k]*ca-Y[k]*sa;
            float wy=anchor_y()+X[k]*sa+Y[k]*ca;
            float dxw=wx-cam.x,dyw=wy-cam.y,dzw=Z[k]-cam.z;
            in[k].x=rx*dxw+ry*dyw;
            in[k].y=ux*dxw+uy*dyw+uz*dzw;
            in[k].d=fx*dxw+fy*dyw+fz*dzw;
        }
        CV poly[6];int pn=0;
        for(int k=0;k<3;k++){
            CV a=in[k],b=in[(k+1)%3];
            bool ain=a.d>=NEAR,bin=b.d>=NEAR;
            if(ain)poly[pn++]=a;
            if(ain!=bin){
                float u=(NEAR-a.d)/(b.d-a.d);
                poly[pn++]={a.x+(b.x-a.x)*u,a.y+(b.y-a.y)*u,NEAR};
            }
        }
        if(pn<3)continue;
        float sx[6],sy[6];
        for(int k=0;k<pn;k++){
            sx[k]=W*.5f+f*poly[k].x/poly[k].d;
            sy[k]=H*.5f-f*poly[k].y/poly[k].d;
        }
        for(int k=1;k<pn-1;k++){
            SceneTri st;st.d=(poly[0].d+poly[k].d+poly[k+1].d)/3.0f;st.r=t.r;st.g=t.g;st.b=t.b;
            st.x[0]=sx[0];st.y[0]=sy[0];st.x[1]=sx[k];st.y[1]=sy[k];st.x[2]=sx[k+1];st.y[2]=sy[k+1];
            out.push_back(st);
        }
    }
}
