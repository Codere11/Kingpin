#include "fov.hpp"
#include "farming.hpp"
#include "plants_assets.hpp"
#include <cmath>
#include <algorithm>
#include "soil.hpp"
#include "plants_mask.hpp"
#include "gl_scene.hpp"
static const float TS=32.0f;
static void addBox(std::vector<SceneTri>&out,float x,float y,float z,float w,float h,float d,
                   Uint8 r,Uint8 g,Uint8 b,const FarmCamera&cam,int W,int H,uint8_t faces=0x3F){
    float x0=x-w/2,x1=x+w/2,y0=y-d/2,y1=y+d/2,z0=z,z1=z+h;
    auto face=[&](float ax,float ay,float az,float bx,float by,float bz,float cx,float cy,float cz,float dx,float dy,float dz,Uint8 cr,Uint8 cg,Uint8 cb){
        float f=W*.5f/fov_tan(),cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
        float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
        struct CV{float x,y,z;};CV p[4];
        float wx[4]={ax,bx,cx,dx},wy[4]={ay,by,cy,dy},wz[4]={az,bz,cz,dz};
        for(int i=0;i<4;i++){float ddx=wx[i]-cam.x,ddy=wy[i]-cam.y,ddz=wz[i]-cam.z;p[i]={rx*ddx+ry*ddy,ux*ddx+uy*ddy+uz*ddz,fx*ddx+fy*ddy+fz*ddz};}
        CV q[5];int n=0;
        for(int i=0;i<4;i++){CV a=p[i],b=p[(i+1)%4];bool ai=a.z>=.15f,bi=b.z>=.15f;if(ai)q[n++]=a;
            if(ai!=bi){float t=(.15f-a.z)/(b.z-a.z);q[n++]={a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,.15f};}}
        if(n<3)return;float sx[5],sy[5],sd[5];
        for(int i=0;i<n;i++){sx[i]=W*.5f+f*q[i].x/q[i].z;sy[i]=H*.5f-f*q[i].y/q[i].z;sd[i]=q[i].z;}
        for(int i=1;i<n-1;i++){SceneTri t;t.d=(sd[0]+sd[i]+sd[i+1])/3;t.r=cr;t.g=cg;t.b=cb;
            t.x[0]=sx[0];t.y[0]=sy[0];t.x[1]=sx[i];t.y[1]=sy[i];t.x[2]=sx[i+1];t.y[2]=sy[i+1];out.push_back(t);}
    };
    if(faces&(1u<<4))face(x0,y0,z1,x1,y0,z1,x1,y1,z1,x0,y1,z1,r,g,b);
    if(faces&(1u<<5))face(x0,y0,z0,x0,y1,z0,x1,y1,z0,x1,y0,z0,r/2,g/2,b/2);
    if(faces&(1u<<3))face(x0,y0,z0,x1,y0,z0,x1,y0,z1,x0,y0,z1,r*7/10,g*7/10,b*7/10);
    if(faces&(1u<<2))face(x1,y1,z0,x0,y1,z0,x0,y1,z1,x1,y1,z1,r*7/10,g*7/10,b*7/10);
    if(faces&(1u<<1))face(x0,y1,z0,x0,y0,z0,x0,y0,z1,x0,y1,z1,r*6/10,g*6/10,b*6/10);
    if(faces&(1u<<0))face(x1,y0,z0,x1,y1,z0,x1,y1,z1,x1,y0,z1,r*8/10,g*8/10,b*8/10);
}
int FarmingSystem::find(int x,int y) const {auto it=index_.find(key(x,y));return it==index_.end()?-1:it->second;}
bool FarmingSystem::has(int tx,int ty) const {return find(tx,ty)>=0;}
int FarmingSystem::kind_at(int tx,int ty) const {int i=find(tx,ty);return i<0?-1:plots_[i].kind;}
bool FarmingSystem::till(int tx,int ty){
    if(find(tx,ty)>=0)return false;
    Plot p;p.tx=tx;p.ty=ty;plots_.push_back(p);index_[key(tx,ty)]=(int)plots_.size()-1;return true;
}
bool FarmingSystem::plant(int tx,int ty,int kind){
    int i=find(tx,ty);if(i<0||plots_[i].kind>=0)return false;
    plots_[i].kind=kind;plots_[i].age=0;return true;
}
bool FarmingSystem::harvest(int tx,int ty,int &kind){
    int i=find(tx,ty);if(i<0||plots_[i].kind<0||plots_[i].age<180.0f)return false;
    kind=plots_[i].kind;plots_[i].kind=-1;plots_[i].age=0;return true;
}
void FarmingSystem::update(float dt){for(auto &p:plots_)if(p.kind>=0)p.age+=dt;}
void FarmingSystem::collect(int W,int H,const FarmCamera&cam,float px,float py,SDL_Texture*soilTex,std::vector<SceneTri>&out) const {
    for(auto &p:plots_){
        float x=p.tx*TS+16,y=p.ty*TS+16;if(std::hypot(x-px,y-py)>9000.0f)continue;
        addBox(out,x,y,0,32.25f,0.24f,32.25f,64,42,28,cam,W,H);
        soil_top(out,x,y,0.25f,32.25f,32.25f,soilTex,cam,W,H);
        if(p.kind<0)continue;
        float growth=std::min(1.0f,std::max(0.0f,p.age)/180.0f),s=0.42f+0.57f*growth,V=3.0f*s;
        for(int i=0;i<PLANT_VOXEL_COUNT;i++){
            auto &v=PLANT_VOXELS[i];if((int)v.kind!=p.kind)continue;
            uint8_t fm=plant_face_masks()[i];
            if(fm)addBox(out,x+v.x*V,y+v.y*V,0.25f+v.z*V,V,V,V,v.r,v.g,v.b,cam,W,H,fm);
        }
    }
}

void FarmingSystem::collect_gl(GlScene&gl,const FarmCamera&cam,float px,float py) const{
    static std::vector<GlInstance> soil_tiles,boxes;
    static std::vector<GlInstance> crops[24];
    soil_tiles.clear();boxes.clear();for(int i=0;i<24;i++)crops[i].clear();
    for(auto&p:plots_){
        float x=p.tx*TS+16,y=p.ty*TS+16;
        if(std::hypot(x-px,y-py)>9000.0f)continue;
        GlInstance b{};b.x=x;b.y=y;b.z=0.12f;
        b.sx=32.25f;b.sy=32.25f;b.sz=0.24f;
        b.tr=64/255.0f;b.tg=42/255.0f;b.tb=28/255.0f;b.cr=b.cg=b.cb=1.0f;
        boxes.push_back(b);
        GlInstance st{};st.x=x;st.y=y;st.z=0.25f;
        st.sx=32.25f;st.sy=32.25f;st.sz=1.0f;
        st.tr=st.tg=st.tb=1.0f;st.cr=st.cg=st.cb=1.0f;
        soil_tiles.push_back(st);
        if(p.kind<0||p.kind>=24)continue;
        float growth=std::min(1.0f,std::max(0.0f,p.age)/180.0f);
        float V=3.0f*(0.42f+0.57f*growth);
        GlInstance ci{};ci.x=x;ci.y=y;ci.z=0.25f;
        ci.sx=ci.sy=ci.sz=V;ci.tr=ci.tg=ci.tb=1.0f;ci.cr=ci.cg=ci.cb=1.0f;
        crops[p.kind].push_back(ci);
    }
    gl.drawSoilTiles(soil_tiles);
    for(int k=0;k<24;k++)if(!crops[k].empty())gl.drawCropInstances(k,crops[k]);
    gl.drawBoxes(boxes);
}
#include "saveio.hpp"

void FarmingSystem::save(std::ostream&o) const{
    wpod(o,(uint32_t)plots_.size());
    for(auto&p:plots_){wpod(o,p.tx);wpod(o,p.ty);wpod(o,p.kind);wpod(o,p.age);}
}
void FarmingSystem::load(std::istream&i){
    plots_.clear();index_.clear();uint32_t n=0;rpod(i,n);
    for(uint32_t k=0;k<n;k++){Plot p;rpod(i,p.tx);rpod(i,p.ty);rpod(i,p.kind);rpod(i,p.age);index_[key(p.tx,p.ty)]=(int)plots_.size();plots_.push_back(p);}
}
