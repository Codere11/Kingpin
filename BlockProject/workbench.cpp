#include "workbench.hpp"
#include "workbench_assets.hpp"
#include <cmath>
#include <algorithm>

static const float WB=32.0f, WV=7.5f, WZ=7.0f;
void WorkbenchSystem::footprint(const Workbench&w,int cells[2][2]){
    cells[0][0]=w.bx;cells[0][1]=w.by;
    if(w.rot==0){cells[1][0]=w.bx+1;cells[1][1]=w.by;}
    else{cells[1][0]=w.bx;cells[1][1]=w.by+1;}
}
bool WorkbenchSystem::occupied(int x,int y,int z) const {
    for(auto &w:list_){
        int c[2][2];footprint(w,c);
        for(int i=0;i<2;i++)if(c[i][0]==x&&c[i][1]==y&&w.bz==z)return true;
    }
    return false;
}
bool WorkbenchSystem::place(int bx,int by,int bz,int rot){
    Workbench w{bx,by,bz,rot&1};
    int c[2][2];footprint(w,c);
    for(int i=0;i<2;i++)if(occupied(c[i][0],c[i][1],bz))return false;
    for(auto &o:list_)if(o.bx==bx&&o.by==by&&o.bz==bz&&o.rot==(rot&1))return false;
    list_.push_back(w);return true;
}
bool WorkbenchSystem::overlaps_player(int bx,int by,int bz,int rot,float x,float y,float z,float r,float h) const {
    Workbench w{bx,by,bz,rot};int c[2][2];footprint(w,c);
    float x0=1e30,x1=-1e30,y0=1e30,y1=-1e30;
    for(int i=0;i<2;i++){x0=std::min(x0,c[i][0]*WB);x1=std::max(x1,(c[i][0]+1)*WB);
        y0=std::min(y0,c[i][1]*WB);y1=std::max(y1,(c[i][1]+1)*WB);}
    float z0=bz*WB,z1=z0+5.0f*WZ;
    return x+r>x0&&x-r<x1&&y+r>y0&&y-r<y1&&z+h>z0&&z<z1;
}
void WorkbenchSystem::collide_player(float &x,float &y,float &z,float &vz,float r,float h) const {
    for(auto &w:list_){
        int c[2][2];footprint(w,c);
        float x0=1e30,x1=-1e30,y0=1e30,y1=-1e30;
        for(int i=0;i<2;i++){x0=std::min(x0,c[i][0]*WB);x1=std::max(x1,(c[i][0]+1)*WB);
            y0=std::min(y0,c[i][1]*WB);y1=std::max(y1,(c[i][1]+1)*WB);}
        float z0=w.bz*WB,z1=z0+WB;
        if(!(x+r>x0&&x-r<x1&&y+r>y0&&y-r<y1&&z+h>z0&&z<z1))continue;
        if(vz<=0.0f&&z>=z1-10.0f){z=z1;vz=0.0f;continue;}
        float overL=(x+r)-x0,overR=x1-(x-r),overT=(y+r)-y0,overB=y1-(y-r);
        float mx=std::min(overL,overR),my=std::min(overT,overB);
        if(mx<my){if(overL<overR)x=x0-r;else x=x1+r;}
        else{if(overT<overB)y=y0-r;else y=y1+r;}
    }
}
static void addTri(std::vector<SceneTri>&out,float ax,float ay,float az,float bx,float by,float bz,
                   float cx,float cy,float cz,float dx,float dy,float dz,
                   Uint8 r,Uint8 g,Uint8 b,const WorkbenchCamera&cam,int W,int H){
    float f=W*.5f/std::tan(39.f*3.14159265f/180.f);
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
    auto proj=[&](float wx,float wy,float wz,float&sx,float&sy,float&d){
        float dx=wx-cam.x,dy=wy-cam.y,dz=wz-cam.z;d=fx*dx+fy*dy+fz*dz;
        if(d<4)return false;float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;
        sx=W*.5f+f*xx/d;sy=H*.5f-f*yy/d;return true;
    };
    float p0x,p0y,p1x,p1y,p2x,p2y,p3x,p3y,d;
    if(!proj(ax,ay,az,p0x,p0y,d)||!proj(bx,by,bz,p1x,p1y,d)||
       !proj(cx,cy,cz,p2x,p2y,d)||!proj(dx,dy,dz,p3x,p3y,d))return;
    SceneTri t;t.d=d;t.r=r;t.g=g;t.b=b;
    t.x[0]=p0x;t.y[0]=p0y;t.x[1]=p1x;t.y[1]=p1y;t.x[2]=p2x;t.y[2]=p2y;out.push_back(t);
    SceneTri u;u.d=d;u.r=r;u.g=g;u.b=b;
    u.x[0]=p0x;u.y[0]=p0y;u.x[1]=p2x;u.y[1]=p2y;u.x[2]=p3x;u.y[2]=p3y;out.push_back(u);
}
WorkbenchStrike WorkbenchSystem::axe_hit(const WorkbenchCamera&cam,float reach){
    WorkbenchStrike out;
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float dx=cyw*cp,dy=syw*cp,dz=sp;
    float best=reach+1.0f;int besti=-1;
    for(size_t idx=0;idx<list_.size();idx++){
        Workbench &w=list_[idx];int c[2][2];footprint(w,c);
        float x0=1e30,x1=-1e30,y0=1e30,y1=-1e30;
        for(int i=0;i<2;i++){x0=std::min(x0,c[i][0]*WB);x1=std::max(x1,(c[i][0]+1)*WB);
            y0=std::min(y0,c[i][1]*WB);y1=std::max(y1,(c[i][1]+1)*WB);}
        float z0=w.bz*WB,z1=z0+5.0f*WZ;
        // slab ray/AABB test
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
    out.hit=true;out.broken=true;
    list_.erase(list_.begin()+besti);
    return out;
}
void WorkbenchSystem::collect(int W,int H,const WorkbenchCamera&cam,float px,float py,
                              std::vector<SceneTri>&out) const {
    for(auto &w:list_){
        float cx=(w.rot==0?(w.bx+1):(w.bx+0.5f))*WB;
        float cy=(w.rot==0?(w.by+0.5f):(w.by+1))*WB;
        if(std::hypot(cx-px,cy-py)>22*WB)continue;
        for(int i=0;i<WORKBENCH_VOXEL_COUNT;i++){
            auto &v=WORKBENCH_VOXELS[i];
            float lx=v.x*WV,ly=v.y*WV,lz=v.z*WZ;
            if(w.rot){float t=lx;lx=-ly;ly=t;}
            float wx=cx+lx,wy=cy+ly,z0=w.bz*WB+lz,z1=z0+WZ;
            float x0=wx-WV/2,x1=wx+WV/2,y0=wy-WV/2,y1=wy+WV/2;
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
