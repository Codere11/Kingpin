#include "farming.hpp"
#include "plants_assets.hpp"
#include <cmath>
#include <algorithm>
static const float TS=32.0f;
static void addBox(std::vector<SceneTri>&out,float x,float y,float z,float w,float h,float d,
                   Uint8 r,Uint8 g,Uint8 b,const FarmCamera&cam,int W,int H){
    float x0=x-w/2,x1=x+w/2,y0=y-d/2,y1=y+d/2,z0=z,z1=z+h;
    auto face=[&](float ax,float ay,float az,float bx,float by,float bz,float cx,float cy,float cz,float dx,float dy,float dz,Uint8 cr,Uint8 cg,Uint8 cb){
        float f=W*.5f/std::tan(39.f*3.14159265f/180.f),cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
        float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
        auto pj=[&](float wx,float wy,float wz,float&sx,float&sy,float&dd){float dx=wx-cam.x,dy=wy-cam.y,dz=wz-cam.z;dd=fx*dx+fy*dy+fz*dz;if(dd<0.25f)return false;float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;sx=W*.5f+f*xx/dd;sy=H*.5f-f*yy/dd;return true;};
        float sx[4],sy[4],dd[4];if(!pj(ax,ay,az,sx[0],sy[0],dd[0])||!pj(bx,by,bz,sx[1],sy[1],dd[1])||!pj(cx,cy,cz,sx[2],sy[2],dd[2])||!pj(dx,dy,dz,sx[3],sy[3],dd[3]))return;
        SceneTri t;t.d=dd[0];t.r=cr;t.g=cg;t.b=cb;t.x[0]=sx[0];t.y[0]=sy[0];t.x[1]=sx[1];t.y[1]=sy[1];t.x[2]=sx[2];t.y[2]=sy[2];out.push_back(t);
        SceneTri u;u.d=dd[0];u.r=cr;u.g=cg;u.b=cb;u.x[0]=sx[0];u.y[0]=sy[0];u.x[1]=sx[2];u.y[1]=sy[2];u.x[2]=sx[3];u.y[2]=sy[3];out.push_back(u);
    };
    face(x0,y0,z1,x1,y0,z1,x1,y1,z1,x0,y1,z1,r,g,b);face(x0,y0,z0,x0,y1,z0,x1,y1,z0,x1,y0,z0,r/2,g/2,b/2);
    face(x0,y0,z0,x1,y0,z0,x1,y0,z1,x0,y0,z1,r*7/10,g*7/10,b*7/10);face(x1,y1,z0,x0,y1,z0,x0,y1,z1,x1,y1,z1,r*7/10,g*7/10,b*7/10);
    face(x0,y1,z0,x0,y0,z0,x0,y0,z1,x0,y1,z1,r*6/10,g*6/10,b*6/10);face(x1,y0,z0,x1,y1,z0,x1,y1,z1,x1,y0,z1,r*8/10,g*8/10,b*8/10);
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
void FarmingSystem::collect(int W,int H,const FarmCamera&cam,float px,float py,std::vector<SceneTri>&out) const {
    for(auto &p:plots_){
        float x=p.tx*TS+16,y=p.ty*TS+16;if(std::hypot(x-px,y-py)>9000.0f)continue;
        addBox(out,x,y,0,30,0.08f,30,64,42,28,cam,W,H);
        addBox(out,x,y,0.04f,26,0.03f,3,42,28,18,cam,W,H);
        if(p.kind<0)continue;
        float growth=std::min(1.0f,std::max(0.0f,p.age)/180.0f),s=0.42f+0.57f*growth,V=3.0f*s;
        for(int i=0;i<PLANT_VOXEL_COUNT;i++){
            auto &v=PLANT_VOXELS[i];if((int)v.kind!=p.kind)continue;
            addBox(out,x+v.x*V,y+v.y*V,v.z*V,V,V,V,v.r,v.g,v.b,cam,W,H);
        }
    }
}
