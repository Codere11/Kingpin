#include "fov.hpp"
#include "workbench.hpp"
#include "workbench_assets.hpp"
#include "stations_assets.hpp"
#include "jobs_post_assets.hpp"
#include "pigeon_coop_assets.hpp"
#include "horse_post_assets.hpp"
#include "wall_assets.hpp"
#include "bed_assets.hpp"
#include "gl_scene.hpp"
#include <cmath>
#include <algorithm>
#include <unordered_set>

static const float WB=32.0f, WV=7.5f, WZ=7.0f;
static uint64_t wb_cell_key(int x,int y,int z){
    return ((uint64_t)(uint32_t)(x&0x1FFFFF)<<42)|((uint64_t)(uint32_t)(y&0x1FFFFF)<<21)|(uint64_t)(uint32_t)(z&0x1FFFFF);
}
static float wb_height(int kind){
    if(kind==8)return 64.0f;
    if(kind==9)return 16.3f;
    if(kind==4)return 3.1f*WB;
    return ((kind==0||kind==7)?3.4f:(kind==1?7.0f:(kind==3?5.0f:(kind==5?8.0f:(kind==6?24.0f:11.0f)))))*WZ;
}
void WorkbenchSystem::footprint(const Workbench&w,int cells[2][2]){
    cells[0][0]=w.bx;cells[0][1]=w.by;
    if(w.kind==3||w.kind==4||w.kind==5||w.kind==8){cells[1][0]=w.bx;cells[1][1]=w.by;}
    else if(w.rot==0){cells[1][0]=w.bx+1;cells[1][1]=w.by;}
    else{cells[1][0]=w.bx;cells[1][1]=w.by+1;}
}
bool WorkbenchSystem::occupied(int x,int y,int z) const {
    for(auto &w:list_){
        int c[2][2];footprint(w,c);
        for(int i=0;i<2;i++)if(c[i][0]==x&&c[i][1]==y&&w.bz==z)return true;
    }
    return false;
}
bool WorkbenchSystem::place(int bx,int by,int bz,int rot,int kind){
    Workbench w{bx,by,bz,rot&1,kind};
    int c[2][2];footprint(w,c);
    for(int i=0;i<2;i++)if(occupied(c[i][0],c[i][1],bz))return false;
    for(auto &o:list_)if(o.bx==bx&&o.by==by&&o.bz==bz&&o.rot==(rot&1)&&o.kind==kind)return false;
    list_.push_back(w);
    if(kind==8)wall_cells_.insert(wb_cell_key(bx,by,bz));
    return true;
}
bool WorkbenchSystem::remove_kind_at(int kind,int bx,int by,int bz){
    for(size_t i=0;i<list_.size();i++){
        Workbench&w=list_[i];
        if(w.kind!=kind||w.bx!=bx||w.by!=by||w.bz!=bz)continue;
        if(kind==8)wall_cells_.erase(wb_cell_key(w.bx,w.by,w.bz));
        list_.erase(list_.begin()+i);
        return true;
    }
    return false;
}
bool WorkbenchSystem::remove_wall(int bx,int by,int bz){return remove_kind_at(8,bx,by,bz);}
int WorkbenchSystem::claim(int kind,int owner,float x,float y){
    int best=-1;float bd=1e30f;
    for(int i=0;i<(int)list_.size();i++){
        auto&w=list_[i];if(w.kind!=kind)continue;if(w.owner>=0&&w.owner!=owner)continue;
        float cx=(w.bx+.5f)*WB,cy=(w.by+.5f)*WB,d=std::hypot(cx-x,cy-y);
        if(d<bd){bd=d;best=i;}
    }
    if(best>=0)list_[best].owner=owner;
    return best;
}
bool WorkbenchSystem::bench_pos(int index,float&x,float&y) const{
    if(index<0||index>=(int)list_.size())return false;auto&w=list_[index];
    x=(w.bx+.5f)*WB;y=(w.by+.5f)*WB;
    if(w.kind!=3&&w.kind!=4){if(w.rot==0)x=(w.bx+1.0f)*WB;else y=(w.by+1.0f)*WB;}
    return true;
}
int WorkbenchSystem::owner_of(int index) const{return index>=0&&index<(int)list_.size()?list_[index].owner:-1;}
void WorkbenchSystem::release_owner(int owner){for(auto&w:list_)if(w.owner==owner)w.owner=-1;}
void WorkbenchSystem::npc_removed(int index){for(auto&w:list_){if(w.owner==index)w.owner=-1;else if(w.owner>index)--w.owner;}}
bool WorkbenchSystem::near(float x,float y,float distance) const {
    for(auto &w:list_){
        // Only the player's WORKBENCH (kind 0) opens the workbench menu;
        // artisan/brewer tables, campfires, posts, coops and research benches
        // are not workbenches.
        if(w.kind!=0)continue;
        float cx=(w.rot==0?(w.bx+1):(w.bx+0.5f))*WB;
        float cy=(w.rot==0?(w.by+0.5f):(w.by+1))*WB;
        if(std::hypot(cx-x,cy-y)<=distance)return true;
    }
    return false;
}
int WorkbenchSystem::jobs_post_near(float x,float y,float distance) const{
    for(size_t i=0;i<list_.size();i++){auto&w=list_[i];if(w.kind!=4)continue;float cx=(w.bx+.5f)*WB,cy=(w.by+.5f)*WB;if(std::hypot(cx-x,cy-y)<=distance)return (int)i;}return -1;
}
std::vector<Workbench> WorkbenchSystem::pigeon_coops() const{
    std::vector<Workbench> out;for(const auto&w:list_)if(w.kind==6)out.push_back(w);return out;
}
bool WorkbenchSystem::has_kind_near(float x,float y,int kind,float distance) const{
    for(auto&w:list_)if(w.kind==kind){float cx=(w.bx+.5f)*WB,cy=(w.by+.5f)*WB;if(std::hypot(cx-x,cy-y)<=distance)return true;}return false;
}
bool WorkbenchSystem::wall_blocks(int bx,int by,float feet_z) const{
    if(wall_cells_.empty())return false;
    int bz0=(int)std::floor(feet_z/32.0f);
    for(int bz=std::max(0,bz0-1);bz<=bz0+1;bz++){
        if(!wall_cells_.count(wb_cell_key(bx,by,bz)))continue;
        float z0=bz*32.0f,z1=z0+64.0f;
        if(z0<feet_z+58.0f&&z1>feet_z+1.0f)return true;
    }
    return false;
}
bool WorkbenchSystem::nearest_kind(float x,float y,int kind,float maxdist,float&ox,float&oy) const{
    bool found=false;float bd=maxdist;
    for(auto&w:list_)if(w.kind==kind){
        float cx=(w.bx+.5f)*WB,cy=(w.by+.5f)*WB;
        float d=std::hypot(cx-x,cy-y);
        if(d<=bd){bd=d;ox=cx;oy=cy;found=true;}
    }
    return found;
}
bool WorkbenchSystem::overlaps_player(int bx,int by,int bz,int rot,float x,float y,float z,float r,float h,int kind) const {
    Workbench w{bx,by,bz,rot,kind};int c[2][2];footprint(w,c);
    float x0=1e30,x1=-1e30,y0=1e30,y1=-1e30;
    for(int i=0;i<2;i++){x0=std::min(x0,c[i][0]*WB);x1=std::max(x1,(c[i][0]+1)*WB);
        y0=std::min(y0,c[i][1]*WB);y1=std::max(y1,(c[i][1]+1)*WB);}
    float z0=bz*WB,z1=z0+wb_height(kind);
    return x+r>x0&&x-r<x1&&y+r>y0&&y-r<y1&&z+h>z0&&z<z1;
}
void WorkbenchSystem::collide_player(float &x,float &y,float &z,float &vz,float r,float h) const {
    for(auto &w:list_){
        int c[2][2];footprint(w,c);
        float x0=1e30,x1=-1e30,y0=1e30,y1=-1e30;
        for(int i=0;i<2;i++){x0=std::min(x0,c[i][0]*WB);x1=std::max(x1,(c[i][0]+1)*WB);
            y0=std::min(y0,c[i][1]*WB);y1=std::max(y1,(c[i][1]+1)*WB);}
        float z0=w.bz*WB,z1=z0+wb_height(w.kind);
        if(!(x+r>x0&&x-r<x1&&y+r>y0&&y-r<y1&&z+h>z0&&z<z1))continue;
        if(vz<=0.0f&&z>=z1-10.0f){z=z1;vz=0.0f;continue;}
        float overL=(x+r)-x0,overR=x1-(x-r),overT=(y+r)-y0,overB=y1-(y-r);
        float mx=std::min(overL,overR),my=std::min(overT,overB);
        if(mx<my){if(overL<overR)x=x0-r;else x=x1+r;}
        else{if(overT<overB)y=y0-r;else y=y1+r;}
    }
}
struct WbBasis{float f,fx,fy,fz,rx,ry,ux,uy,uz;};
static WbBasis wb_basis(const WorkbenchCamera&cam,int W,int H){
    static float l_yaw=1e9f,l_pitch=1e9f;static int lW=-1,lH=-1;static WbBasis B{};
    if(lW!=W||lH!=H||l_yaw!=cam.yaw||l_pitch!=cam.pitch){
        lW=W;lH=H;l_yaw=cam.yaw;l_pitch=cam.pitch;
        float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
        B.f=W*.5f/fov_tan();B.fx=cyw*cp;B.fy=syw*cp;B.fz=sp;
        B.rx=-syw;B.ry=cyw;B.ux=-sp*cyw;B.uy=-sp*syw;B.uz=cp;
    }
    return B;
}
static void addTri(std::vector<SceneTri>&out,float ax,float ay,float az,float bx,float by,float bz,
                   float cx,float cy,float cz,float dx,float dy,float dz,
                   Uint8 r,Uint8 g,Uint8 b,const WorkbenchCamera&cam,int W,int H,float depthBias=0.0f){
    const WbBasis B=wb_basis(cam,W,H);
    float f=B.f,fx=B.fx,fy=B.fy,fz=B.fz,rx=B.rx,ry=B.ry,ux=B.ux,uy=B.uy,uz=B.uz;
    auto proj=[&](float wx,float wy,float wz,float&sx,float&sy,float&d){
        float dx2=wx-cam.x,dy2=wy-cam.y,dz2=wz-cam.z;d=fx*dx2+fy*dy2+fz*dz2;
        if(d<4)return false;float xx=rx*dx2+ry*dy2,yy=ux*dx2+uy*dy2+uz*dz2;
        sx=W*.5f+f*xx/d;sy=H*.5f-f*yy/d;return true;
    };
    float p0x,p0y,p1x,p1y,p2x,p2y,p3x,p3y,d0,d1,d2,d3;
    if(!proj(ax,ay,az,p0x,p0y,d0)||!proj(bx,by,bz,p1x,p1y,d1)||
       !proj(cx,cy,cz,p2x,p2y,d2)||!proj(dx,dy,dz,p3x,p3y,d3))return;
    SceneTri t;t.d=(d0+d1+d2)/3.0f-depthBias;t.r=r;t.g=g;t.b=b;
    t.x[0]=p0x;t.y[0]=p0y;t.x[1]=p1x;t.y[1]=p1y;t.x[2]=p2x;t.y[2]=p2y;out.push_back(t);
    if(std::fabs(dx-cx)<1e-4f&&std::fabs(dy-cy)<1e-4f&&std::fabs(dz-cz)<1e-4f)return;
    SceneTri u;u.d=(d0+d2+d3)/3.0f-depthBias;u.r=r;u.g=g;u.b=b;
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
        float z0=w.bz*WB,z1=z0+wb_height(w.kind);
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
    int k=list_[besti].kind;
    if(k==8)wall_cells_.erase(wb_cell_key(list_[besti].bx,list_[besti].by,list_[besti].bz));
    out.item=(k==0?39:(k==1?42:(k==3?41:(k==4?53:(k==5?66:(k==6?83:(k==8?163:(k==9?164:43))))))));
    list_.erase(list_.begin()+besti);
    return out;
}
void WorkbenchSystem::collect(int W,int H,const WorkbenchCamera&cam,float px,float py,
                              SDL_Texture *tobaccoLeaf,const IconMask&tobaccoMask,float now,std::vector<SceneTri>&out) const {
    const WbBasis FB=wb_basis(cam,W,H);
    float fcy=std::cos(cam.yaw),fsy=std::sin(cam.yaw);
    float vfx=FB.fx,vfy=FB.fy,vfz=FB.fz,vrx=FB.rx,vry=FB.ry;
    std::unordered_set<uint64_t> wallset[2];
    {auto key3=[&](int bx,int by,int bz){return ((uint64_t)(uint32_t)(bx&0x1FFFFF)<<30)|((uint64_t)(uint32_t)(by&0x1FFFFF)<<9)|(uint64_t)(bz&0x1FF);};
     for(auto&o:list_)if(o.kind==8)wallset[o.rot&1].insert(key3(o.bx,o.by,o.bz));}
    auto wall_key=[&](int bx,int by,int bz){return ((uint64_t)(uint32_t)(bx&0x1FFFFF)<<30)|((uint64_t)(uint32_t)(by&0x1FFFFF)<<9)|(uint64_t)(bz&0x1FF);};
    for(auto &w:list_){
        float cx=(w.kind==3||w.kind==4||w.kind==5||w.kind==8?(w.bx+0.5f):(w.rot==0?(w.bx+1):(w.bx+0.5f)))*WB;
        float cy=(w.kind==3||w.kind==4||w.kind==5||w.kind==8?(w.by+0.5f):(w.rot==0?(w.by+0.5f):(w.by+1)))*WB;
        float dist=std::hypot(cx-px,cy-py);
        if(dist>5200.0f)continue;   // same reach as the trees / people (fog ends at 5000)
        {
            float ddx=cx-cam.x,ddy=cy-cam.y;
            float vd=vfx*ddx+vfy*ddy+vfz*(0.0f-cam.z);
            float vs=vrx*ddx+vry*ddy;
            if(vd<-260.0f)continue;
            if(vd>0.0f&&std::fabs(vs)>vd*1.15f+300.0f+wb_height(w.kind))continue;
        }
        if(false&&dist>1800.0f&&(w.kind==0||w.kind==7||w.kind==1)){
            // Far LOD for the heavy meshes (workbench.blend = 1703 tris,
            // tobacco leaf decals): simple coloured box silhouette.
            float hw,hd,h,r,g,b;
            if(w.kind==0||w.kind==7){hw=30.0f;hd=20.0f;h=23.8f;r=132;g=92;b=54;}
            else {hw=27.0f;hd=12.0f;h=42.0f;r=116;g=82;b=46;}
            if(w.rot){float t=hw;hw=hd;hd=t;}
            Uint8 rr=(Uint8)r,gg=(Uint8)g,bb=(Uint8)b;
            float x0=cx-hw,x1=cx+hw,y0=cy-hd,y1=cy+hd,z0=w.bz*WB,z1=z0+h;
            auto face=[&](float ax,float ay,float az,float bx,float by,float bz,
                          float x2,float y2,float z2,float x3,float y3,float z3,Uint8 r8,Uint8 g8,Uint8 b8){
                addTri(out,ax,ay,az,bx,by,bz,x2,y2,z2,x3,y3,z3,r8,g8,b8,cam,W,H);
            };
            face(x0,y0,z1,x1,y0,z1,x1,y1,z1,x0,y1,z1,(Uint8)std::min(255,(int)(rr+24)),(Uint8)std::min(255,(int)(gg+24)),(Uint8)std::min(255,(int)(bb+18)));
            face(x0,y0,z0,x0,y1,z0,x1,y1,z0,x1,y0,z0,rr/2,gg/2,bb/2);
            face(x0,y0,z0,x1,y0,z0,x1,y0,z1,x0,y0,z1,rr*7/10,gg*7/10,bb*7/10);
            face(x1,y1,z0,x0,y1,z0,x0,y1,z1,x1,y1,z1,rr*7/10,gg*7/10,bb*7/10);
            face(x0,y1,z0,x0,y0,z0,x0,y0,z1,x0,y1,z1,rr*6/10,gg*6/10,bb*6/10);
            face(x1,y0,z0,x1,y1,z0,x1,y1,z1,x1,y0,z1,rr*8/10,gg*8/10,bb*8/10);
            continue;
        }
        float hx=(w.kind==3?4.0f:WV);
        auto emit=[&](float vx,float vy,float vz,Uint8 rr,Uint8 gg,Uint8 bb){
            float lx=vx*hx,ly=vy*hx,lz=vz*WZ;
            if(w.rot){float t=lx;lx=-ly;ly=t;}
            float wx=cx+lx,wy=cy+ly,z0=w.bz*WB+lz,z1=z0+WZ;
            float x0=wx-hx/2,x1=wx+hx/2,y0=wy-hx/2,y1=wy+hx/2;
            addTri(out,x0,y0,z1,x1,y0,z1,x1,y1,z1,x0,y1,z1,rr,gg,bb,cam,W,H);
            addTri(out,x0,y0,z0,x0,y1,z0,x1,y1,z0,x1,y0,z0,rr/2,gg/2,bb/2,cam,W,H);
            addTri(out,x0,y0,z0,x1,y0,z0,x1,y0,z1,x0,y0,z1,rr*7/10,gg*7/10,bb*7/10,cam,W,H);
            addTri(out,x1,y1,z0,x0,y1,z0,x0,y1,z1,x1,y1,z1,rr*7/10,gg*7/10,bb*7/10,cam,W,H);
            addTri(out,x0,y1,z0,x0,y0,z0,x0,y0,z1,x0,y1,z1,rr*6/10,gg*6/10,bb*6/10,cam,W,H);
            addTri(out,x1,y0,z0,x1,y1,z0,x1,y1,z1,x1,y0,z1,rr*8/10,gg*8/10,bb*8/10,cam,W,H);
        };
        auto emitTex=[&](float lx0,float ly0,float lx1,float ly1,float z){
            float t[4][2]={{lx0,ly0},{lx1,ly0},{lx1,ly1},{lx0,ly1}};
            float q[4][2],zz[4];
            for(int j=0;j<4;j++){
                float lx=t[j][0]*hx,ly=t[j][1]*hx;
                if(w.rot){float u=lx;lx=-ly;ly=u;}
                q[j][0]=cx+lx;q[j][1]=cy+ly;zz[j]=w.bz*WB+z*WZ+0.5f;
            }
            auto pj=[&](int j,float&sx,float&sy,float&d){
                float dx=q[j][0]-cam.x,dy=q[j][1]-cam.y,dz=zz[j]-cam.z;d=FB.fx*dx+FB.fy*dy+FB.fz*dz;
                if(d<4)return false;float xx=FB.rx*dx+FB.ry*dy,yy=FB.ux*dx+FB.uy*dy+FB.uz*dz;
                sx=W*.5f+FB.f*xx/d;sy=H*.5f-FB.f*yy/d;return true;
            };
            float sx[4],sy[4],dd[4];for(int j=0;j<4;j++)if(!pj(j,sx[j],sy[j],dd[j]))return;
            auto tri=[&](int a,int b,int c,float u0,float v0,float u1,float v1,float u2,float v2){
                SceneTri o;o.tex=tobaccoLeaf;o.d=dd[a];o.r=o.g=o.b=255;
                o.x[0]=sx[a];o.y[0]=sy[a];o.u[0]=u0;o.v[0]=v0;
                o.x[1]=sx[b];o.y[1]=sy[b];o.u[1]=u1;o.v[1]=v1;
                o.x[2]=sx[c];o.y[2]=sy[c];o.u[2]=u2;o.v[2]=v2;out.push_back(o);
            };
            tri(0,1,2,0,0,1,0,1,1);tri(0,2,3,0,0,1,1,0,1);
        };
        if(w.kind==8){
            // Blender palisade wall mesh: 1 block wide, 2 blocks tall.
            // Corners: if a perpendicular wall sits in the next cell beyond
            // this wall's end, stretch that end to the neighbour wall's centre
            // plane so the palisade turns the corner seamlessly.
            float z0=w.bz*WB;
            auto has_perp=[&](int nx,int ny)->bool{
                return wallset[(w.rot&1)^1].count(wall_key(nx,ny,w.bz))>0;
            };
            bool extNeg=false,extPos=false;
            if((w.rot&1)==0){extPos=has_perp(w.bx+1,w.by);extNeg=has_perp(w.bx-1,w.by);}
            else{extPos=has_perp(w.bx,w.by+1);extNeg=has_perp(w.bx,w.by-1);}
            float xm0=WALL_X_MIN-(extNeg?16.0f:0.0f),xm1=WALL_X_MAX+(extPos?16.0f:0.0f);
            if(false&&dist>1000.0f){
                // Far LOD: one cheap palisade box (10 tris) instead of 252.
                auto LP=[&](float lx,float ly,float lz,float&ox,float&oy,float&oz){
                    if(w.rot){ox=cx-ly;oy=cy+lx;}else{ox=cx+lx;oy=cy+ly;}oz=z0+lz;
                };
                auto face=[&](float llx0,float lly0,float llz0,float llx1,float lly1,float llz1,
                              float llx2,float lly2,float llz2,float llx3,float lly3,float llz3,
                              Uint8 rr,Uint8 gg,Uint8 bb){
                    float a[3],b[3],c[3],d[3];
                    LP(llx0,lly0,llz0,a[0],a[1],a[2]);LP(llx1,lly1,llz1,b[0],b[1],b[2]);
                    LP(llx2,lly2,llz2,c[0],c[1],c[2]);LP(llx3,lly3,llz3,d[0],d[1],d[2]);
                    addTri(out,a[0],a[1],a[2],b[0],b[1],b[2],c[0],c[1],c[2],d[0],d[1],d[2],rr,gg,bb,cam,W,H);
                };
                const float yd=4.7f,H=60.8f;
                face(xm0, yd,0.0f,xm1, yd,0.0f,xm1, yd,H,xm0, yd,H,116,74,38);
                face(xm0,-yd,0.0f,xm0,-yd,H,xm1,-yd,H,xm1,-yd,0.0f,84,52,26);
                face(xm0, yd,H,xm1, yd,H,xm1,-yd,H,xm0,-yd,H,146,94,50);
                face(xm0,-yd,0.0f,xm0, yd,0.0f,xm0, yd,H,xm0,-yd,H,96,60,30);
                face(xm1,-yd,0.0f,xm1,-yd,H,xm1, yd,H,xm1, yd,0.0f,104,64,32);
                continue;
            }
            float xs=(xm1-xm0)/(WALL_X_MAX-WALL_X_MIN);
            auto mapx=[&](float vx){return xm0+(vx-WALL_X_MIN)*xs;};
            for(int i=0;i<WALL_TRI_COUNT;i++){
                const WallMeshTri&t=WALL_TRIS[i];
                float ax=mapx(t.ax),ay=t.ay,az=t.az,bx=mapx(t.bx),by=t.by,bz=t.bz,xx=mapx(t.cx),yy=t.cy,zz=t.cz;
                if(w.rot){float s1=ax;ax=-ay;ay=s1;s1=bx;bx=-by;by=s1;s1=xx;xx=-yy;yy=s1;}
                addTri(out,cx+ax,cy+ay,z0+az,cx+bx,cy+by,z0+bz,cx+xx,cy+yy,z0+zz,cx+xx,cy+yy,z0+zz,t.r,t.g,t.b,cam,W,H);
            }
            continue;
        }
        if(w.kind==9){
            // Blender bed mesh: 2 cells long, 1 cell wide, 16 tall.
            float z0=w.bz*WB;
            for(int i=0;i<BED_TRI_COUNT;i++){
                const BedMeshTri&t=BED_TRIS[i];
                float ax=t.ax,ay=t.ay,az=t.az,bx=t.bx,by=t.by,bz=t.bz,xx=t.cx,yy=t.cy,zz=t.cz;
                if(w.rot){float s1=ax;ax=-ay;ay=s1;s1=bx;bx=-by;by=s1;s1=xx;xx=-yy;yy=s1;}
                float bias=(t.slot==3?2.2f:(t.slot==2?1.3f:(t.slot==1?0.5f:0.0f)));
                addTri(out,cx+ax,cy+ay,z0+az,cx+bx,cy+by,z0+bz,cx+xx,cy+yy,z0+zz,cx+xx,cy+yy,z0+zz,t.r,t.g,t.b,cam,W,H,bias);
            }
            continue;
        }
        if(w.kind==6){
            // New pigeon coop mesh from ~/Documents/pigeon_coop.blend
            // (blender/export_pigeon_coop.py): pole + coop box + roof.
            for(int i=0;i<PIGEON_COOP_TRI_COUNT;i++){
                const PigeonCoopTri&t=PIGEON_COOP_TRIS[i];
                float ax=t.ax,ay=t.ay,az=t.az,bx=t.bx,by=t.by,bz=t.bz,xx=t.cx,yy=t.cy,zz=t.cz;
                if(w.rot){float s1=ax;ax=-ay;ay=s1;s1=bx;bx=-by;by=s1;s1=xx;xx=-yy;yy=s1;}
                float z0=w.bz*WB;
                addTri(out,cx+ax,cy+ay,z0+az,cx+bx,cy+by,z0+bz,cx+xx,cy+yy,z0+zz,cx+xx,cy+yy,z0+zz,t.r,t.g,t.b,cam,W,H);
            }
            continue;
        }
        if(w.kind==5){
            float z0=w.bz*WB;
            for(int i=0;i<HORSE_POST_TRI_COUNT;i++){
                const HorsePostTri&t=HORSE_POST_TRIS[i];
                float ax=t.ax,ay=t.ay,az=t.az,bx=t.bx,by=t.by,bz=t.bz,xx=t.cx,yy=t.cy,zz=t.cz;
                if(w.rot){float s1=ax;ax=-ay;ay=s1;s1=bx;bx=-by;by=s1;s1=xx;xx=-yy;yy=s1;}
                addTri(out,cx+ax,cy+ay,z0+az,cx+bx,cy+by,z0+bz,cx+xx,cy+yy,z0+zz,cx+xx,cy+yy,z0+zz,t.r,t.g,t.b,cam,W,H);
            }
            continue;
        }
        if(w.kind==1&&tobaccoLeaf&&tobaccoMask.w>0){
            // Extrude the exact Python tobacco sprite into a physical leaf:
            // alpha-shaped top/bottom, black silhouette walls, random scatter.
            auto lw=[&](float lx,float ly,float z,float &wx,float &wy,float &wz){
                if(w.rot){float t=lx;lx=-ly;ly=t;}
                wx=cx+lx;wy=cy+ly;wz=w.bz*WB+z;
            };
            auto addWQuad=[&](float p[4][3],float u0,float v0,float u1,float v1,
                              SDL_Texture*tex,Uint8 rr,Uint8 gg,Uint8 bb){
                float sx[4],sy[4],dd[4];
                for(int j=0;j<4;j++){float dx=p[j][0]-cam.x,dy=p[j][1]-cam.y,dz=p[j][2]-cam.z;dd[j]=FB.fx*dx+FB.fy*dy+FB.fz*dz;
                    if(dd[j]<4)return;float xx=FB.rx*dx+FB.ry*dy,yy=FB.ux*dx+FB.uy*dy+FB.uz*dz;sx[j]=W*.5f+FB.f*xx/dd[j];sy[j]=H*.5f-FB.f*yy/dd[j];}
                auto tri=[&](int a,int b,int c,float uu0,float vv0,float uu1,float vv1,float uu2,float vv2){
                    SceneTri o;o.tex=tex;o.d=dd[a];o.r=rr;o.g=gg;o.b=bb;
                    o.x[0]=sx[a];o.y[0]=sy[a];o.u[0]=uu0;o.v[0]=vv0;
                    o.x[1]=sx[b];o.y[1]=sy[b];o.u[1]=uu1;o.v[1]=vv1;
                    o.x[2]=sx[c];o.y[2]=sy[c];o.u[2]=uu2;o.v[2]=vv2;out.push_back(o);
                };
                tri(0,1,2,u0,v0,u1,v0,u1,v1);tri(0,2,3,u0,v0,u1,v1,u0,v1);
            };
            auto leaf=[&](float ox,float oy,float ang,float scale){
                const int N=16;float size=24.0f*scale,cs=size/N;
                float z0=5.0f*WZ+0.35f,z1=z0+2.3f;
                float ca=std::cos(ang),sa=std::sin(ang);
                auto rot=[&](float lx,float ly,float &rx,float &ry){rx=ox+lx*ca-ly*sa;ry=oy+lx*sa+ly*ca;};
                auto occupied=[&](int i,int j)->bool{
                    if(i<0||j<0||i>=N||j>=N)return false;
                    int px=(int)((i+0.5f)/N*tobaccoMask.w),py=(int)((j+0.5f)/N*tobaccoMask.h);
                    return tobaccoMask.alpha[py*tobaccoMask.w+px]>30;
                };
                for(int j=0;j<N;j++)for(int i=0;i<N;i++){
                    if(!occupied(i,j))continue;
                    float u0=(float)i/N,v0=(float)j/N,u1=(float)(i+1)/N,v1=(float)(j+1)/N;
                    float lx=-size/2+i*cs,ly=-size/2+j*cs;
                    float c[4][2];rot(lx,ly,c[0][0],c[0][1]);rot(lx+cs,ly,c[1][0],c[1][1]);
                    rot(lx+cs,ly+cs,c[2][0],c[2][1]);rot(lx,ly+cs,c[3][0],c[3][1]);
                    float p[4][3];for(int q=0;q<4;q++){lw(c[q][0],c[q][1],z1,p[q][0],p[q][1],p[q][2]);}
                    addWQuad(p,u0,v0,u1,v1,tobaccoLeaf,255,255,255);
                    for(int q=0;q<4;q++){lw(c[q][0],c[q][1],z0,p[q][0],p[q][1],p[q][2]);}
                    addWQuad(p,u0,v0,u1,v1,tobaccoLeaf,255,255,255);
                    // black silhouette walls where the alpha mask ends
                    float nb[4][2]={{-1,0},{1,0},{0,-1},{0,1}};
                    for(int d=0;d<4;d++){
                        int ni=i+(int)nb[d][0],nj=j+(int)nb[d][1];
                        if(occupied(ni,nj))continue;
                        float w0[3],w1[3],w2[3],w3[3];
                        if(d==0){lw(c[0][0],c[0][1],z0,w0[0],w0[1],w0[2]);lw(c[3][0],c[3][1],z0,w1[0],w1[1],w1[2]);lw(c[3][0],c[3][1],z1,w2[0],w2[1],w2[2]);lw(c[0][0],c[0][1],z1,w3[0],w3[1],w3[2]);}
                        else if(d==1){lw(c[1][0],c[1][1],z0,w0[0],w0[1],w0[2]);lw(c[2][0],c[2][1],z0,w1[0],w1[1],w1[2]);lw(c[2][0],c[2][1],z1,w2[0],w2[1],w2[2]);lw(c[1][0],c[1][1],z1,w3[0],w3[1],w3[2]);}
                        else if(d==2){lw(c[0][0],c[0][1],z0,w0[0],w0[1],w0[2]);lw(c[1][0],c[1][1],z0,w1[0],w1[1],w1[2]);lw(c[1][0],c[1][1],z1,w2[0],w2[1],w2[2]);lw(c[0][0],c[0][1],z1,w3[0],w3[1],w3[2]);}
                        else{lw(c[3][0],c[3][1],z0,w0[0],w0[1],w0[2]);lw(c[2][0],c[2][1],z0,w1[0],w1[1],w1[2]);lw(c[2][0],c[2][1],z1,w2[0],w2[1],w2[2]);lw(c[3][0],c[3][1],z1,w3[0],w3[1],w3[2]);}
                        float quad[4][3]={{w0[0],w0[1],w0[2]},{w1[0],w1[1],w1[2]},{w2[0],w2[1],w2[2]},{w3[0],w3[1],w3[2]}};
                        addWQuad(quad,0,0,0,0,nullptr,24,18,12);
                    }
                }
            };
            leaf(-17,-4,0.35f,0.78f);
            leaf(3,-7,-0.55f,0.72f);
            leaf(16,5,0.9f,0.65f);
            leaf(-5,8,-1.1f,0.58f);
        }
        if(w.kind==4){
            for(int i=0;i<JOBS_POST_BOX_COUNT;i++){
                auto &v=JOBS_POST_BOXES[i];
                float sx=v.sx*WB,sy=v.sy*WB,sz=v.sz*WB;
                float lx=v.x*WB,ly=v.y*WB,lz=w.bz*WB+v.z*WB;
                auto jp=[&](float x,float y,float z,float &ox,float &oy,float &oz){if(w.rot){float t=x;x=-y;y=t;}ox=cx+x;oy=cy+y;oz=z;};
                float p[8][3];int q=0;for(int dz=0;dz<2;dz++)for(int dy=0;dy<2;dy++)for(int dx=0;dx<2;dx++)jp(lx+(dx?.5f:-.5f)*sx,ly+(dy?.5f:-.5f)*sy,lz+(dz?.5f:-.5f)*sz,p[q][0],p[q][1],p[q][2]),q++;
                static const int ff[6][4]={{0,1,3,2},{4,5,7,6},{0,1,5,4},{2,3,7,6},{0,2,6,4},{1,3,7,5}};
                for(int fi=0;fi<6;fi++){const int*a=ff[fi];Uint8 cr=fi<2?v.r:v.r*3/4,cg=fi<2?v.g:v.g*3/4,cb=fi<2?v.b:v.b*3/4;
                    addTri(out,p[a[0]][0],p[a[0]][1],p[a[0]][2],p[a[1]][0],p[a[1]][1],p[a[1]][2],p[a[2]][0],p[a[2]][1],p[a[2]][2],p[a[3]][0],p[a[3]][1],p[a[3]][2],cr,cg,cb,cam,W,H);}
            }
        } else if(w.kind==0||w.kind==7){
            // New workbench mesh from ~/Documents/workbench.blend
            // (blender/export_workbench.py): table top, 4 legs and tools.
            // Only the player's workbench (kind 0) and the AI research bench
            // (kind 7) use it; the artisan/brewer tables keep their own
            // station models.
            for(int i=0;i<WORKBENCH_TRI_COUNT;i++){
                const WorkbenchTri&t=WORKBENCH_TRIS[i];
                float ax=t.ax,ay=t.ay,az=t.az,bx=t.bx,by=t.by,bz=t.bz,xx=t.cx,yy=t.cy,zz=t.cz;
                if(w.rot){float s1=ax;ax=-ay;ay=s1;s1=bx;bx=-by;by=s1;s1=xx;xx=-yy;yy=s1;}
                float z0=w.bz*WB;
                addTri(out,cx+ax,cy+ay,z0+az,cx+bx,cy+by,z0+bz,cx+xx,cy+yy,z0+zz,cx+xx,cy+yy,z0+zz,t.r,t.g,t.b,cam,W,H);
            }
        } else {
            for(int i=0;i<STATION_VOXEL_COUNT;i++){
                auto &v=STATION_VOXELS[i];
                if((int)v.kind!=w.kind)continue;
                // Artisan leaves are the exact Python tobacco-icon decals
                // above, not the brown block placeholders from the asset.
                if(w.kind==1&&v.z>=5.0f)continue;
                float zz=v.z;Uint8 rr=v.r,gg=v.g,bb=v.b;
                if(w.kind==3 && v.r>200 && v.g>55 && v.b<180){
                    float flick=0.5f+0.5f*std::sin(now*9.0f+v.x*.9f+v.y*.7f+v.z*1.7f);
                    zz += 0.12f+flick*0.34f;
                    rr=(Uint8)std::min(255,(int)(v.r+flick*10));
                    gg=(Uint8)std::min(255,(int)(v.g+flick*60));
                    bb=(Uint8)std::min(255,(int)(v.b+flick*30));
                }
                emit(v.x,v.y,zz,rr,gg,bb);
            }
        }
        }
    }

#include "saveio.hpp"
static GlMesh wb_wall_mesh,wb_bed_mesh,wb_coop_mesh,wb_table_mesh,wb_post_mesh;static bool wb_wall_ready=false,wb_bed_ready=false,wb_coop_ready=false,wb_table_ready=false,wb_post_ready=false;
static void wb_emit_tri(std::vector<GlVertex>&v,float ax,float ay,float az,float bx,float by,float bz,float cx,float cy,float cz,Uint8 r,Uint8 g,Uint8 b){
    GlVertex q[3];float X[3]={ax,bx,cx},Y[3]={ay,by,cy},Z[3]={az,bz,cz};
    for(int i=0;i<3;i++){
        q[i].x=X[i];q[i].y=Y[i];q[i].z=Z[i];
        q[i].r=r/255.0f;q[i].g=g/255.0f;q[i].b=b/255.0f;q[i].a=1;
        q[i].u=q[i].v=0;q[i].aux0=0;q[i].aux1=1;
    }
    v.push_back(q[0]);v.push_back(q[1]);v.push_back(q[2]);
}
static void wb_build_meshes(GlScene&gl){
    if(!wb_wall_ready){
        std::vector<GlVertex> v;v.reserve(WALL_TRI_COUNT*3);
        for(int i=0;i<WALL_TRI_COUNT;i++){
            const WallMeshTri&t=WALL_TRIS[i];
            wb_emit_tri(v,t.ax,t.ay,t.az,t.bx,t.by,t.bz,t.cx,t.cy,t.cz,t.r,t.g,t.b);
        }
        wb_wall_mesh=gl.createMesh(v);wb_wall_ready=true;
    }
    if(!wb_bed_ready){
        std::vector<GlVertex> v;v.reserve(BED_TRI_COUNT*3);
        for(int i=0;i<BED_TRI_COUNT;i++){
            const BedMeshTri&t=BED_TRIS[i];
            float bias=(t.slot==3?0.55f:(t.slot==2?0.35f:(t.slot==1?0.15f:0.0f)));
            wb_emit_tri(v,t.ax,t.ay,t.az+bias,t.bx,t.by,t.bz+bias,t.cx,t.cy,t.cz+bias,t.r,t.g,t.b);
        }
        wb_bed_mesh=gl.createMesh(v);wb_bed_ready=true;
    }
    if(!wb_coop_ready){
        std::vector<GlVertex> v;v.reserve(PIGEON_COOP_TRI_COUNT*3);
        for(int i=0;i<PIGEON_COOP_TRI_COUNT;i++){
            const PigeonCoopTri&t=PIGEON_COOP_TRIS[i];
            wb_emit_tri(v,t.ax,t.ay,t.az,t.bx,t.by,t.bz,t.cx,t.cy,t.cz,t.r,t.g,t.b);
        }
        wb_coop_mesh=gl.createMesh(v);wb_coop_ready=true;
    }
    if(!wb_table_ready){
        std::vector<GlVertex> v;v.reserve(WORKBENCH_TRI_COUNT*3);
        for(int i=0;i<WORKBENCH_TRI_COUNT;i++){
            const WorkbenchTri&t=WORKBENCH_TRIS[i];
            wb_emit_tri(v,t.ax,t.ay,t.az,t.bx,t.by,t.bz,t.cx,t.cy,t.cz,t.r,t.g,t.b);
        }
        wb_table_mesh=gl.createMesh(v);wb_table_ready=true;
    }
    if(!wb_post_ready){
        std::vector<GlVertex> v;v.reserve(HORSE_POST_TRI_COUNT*3);
        for(int i=0;i<HORSE_POST_TRI_COUNT;i++){
            const HorsePostTri&t=HORSE_POST_TRIS[i];
            wb_emit_tri(v,t.ax,t.ay,t.az,t.bx,t.by,t.bz,t.cx,t.cy,t.cz,t.r,t.g,t.b);
        }
        wb_post_mesh=gl.createMesh(v);wb_post_ready=true;
    }
}
void WorkbenchSystem::collect_gl(GlScene&gl,const WorkbenchCamera&cam,float px,float py,
                                 SDL_Texture*tobaccoLeaf,const IconMask&tobaccoMask,float now) const{
    wb_build_meshes(gl);
    const float PI2=1.57079632679f;
    float fcy=std::cos(cam.yaw),fsy=std::sin(cam.yaw),fcp=std::cos(cam.pitch),fsp=std::sin(cam.pitch);
    float vfx=fcy*fcp,vfy=fsy*fcp,vfz=fsp,vrx=-fsy,vry=fcy;
    std::unordered_set<uint64_t> wset[2];
    auto wkey=[&](int bx,int by,int bz){return ((uint64_t)(uint32_t)(bx&0x1FFFFF)<<30)|((uint64_t)(uint32_t)(by&0x1FFFFF)<<9)|(uint64_t)(bz&0x1FF);};
    for(auto&o:list_)if(o.kind==8)wset[o.rot&1].insert(wkey(o.bx,o.by,o.bz));
    static std::vector<GlInstance> walls,beds,coops,tables,posts,boxes;
    walls.clear();beds.clear();coops.clear();tables.clear();posts.clear();boxes.clear();
    std::vector<GlVertex> leaf_verts;
    auto addBox=[&](float x,float y,float zbase,float w,float h,float d,Uint8 r,Uint8 g,Uint8 b){
        GlInstance bi{};bi.x=x;bi.y=y;bi.z=zbase+h*0.5f;
        bi.sx=w;bi.sy=d;bi.sz=h;
        bi.tr=r/255.0f;bi.tg=g/255.0f;bi.tb=b/255.0f;bi.cr=bi.cg=bi.cb=1.0f;
        boxes.push_back(bi);
    };
    for(auto&w:list_){
        float cx=(w.kind==3||w.kind==4||w.kind==5||w.kind==8?(w.bx+0.5f):(w.rot==0?(w.bx+1):(w.bx+0.5f)))*WB;
        float cy=(w.kind==3||w.kind==4||w.kind==5||w.kind==8?(w.by+0.5f):(w.rot==0?(w.by+0.5f):(w.by+1)))*WB;
        float dist=std::hypot(cx-px,cy-py);
        if(dist>5200.0f)continue;
        {
            float ddx=cx-cam.x,ddy=cy-cam.y;
            float vd=vfx*ddx+vfy*ddy+vfz*(0.0f-cam.z);
            float vs=vrx*ddx+vry*ddy;
            if(vd<-260.0f)continue;
            if(vd>0.0f&&std::fabs(vs)>vd*1.15f+300.0f+wb_height(w.kind))continue;
        }
        float z0=w.bz*WB;
        if(w.kind==8){
            auto has_perp=[&](int nx,int ny)->bool{return wset[(w.rot&1)^1].count(wkey(nx,ny,w.bz))>0;};
            bool extNeg=false,extPos=false;
            if((w.rot&1)==0){extPos=has_perp(w.bx+1,w.by);extNeg=has_perp(w.bx-1,w.by);}
            else{extPos=has_perp(w.bx,w.by+1);extNeg=has_perp(w.bx,w.by-1);}
            float xm0=WALL_X_MIN-(extNeg?16.0f:0.0f),xm1=WALL_X_MAX+(extPos?16.0f:0.0f);
            float sx=(xm1-xm0)/(WALL_X_MAX-WALL_X_MIN);
            float c=(xm0+xm1)*0.5f;
            GlInstance in{};
            in.sx=sx;in.sy=1;in.sz=1;in.rot=w.rot?PI2:0;
            in.x=cx+(w.rot?0.0f:c);in.y=cy+(w.rot?c:0.0f);in.z=z0;
            in.tr=in.tg=in.tb=1;in.cr=in.cg=in.cb=1;
            walls.push_back(in);
            continue;
        }
        if(w.kind==9){
            GlInstance in{};in.x=cx;in.y=cy;in.z=z0;in.sx=in.sy=in.sz=1;in.rot=w.rot?PI2:0;
            in.tr=in.tg=in.tb=1;in.cr=in.cg=in.cb=1;beds.push_back(in);continue;
        }
        if(w.kind==6){
            GlInstance in{};in.x=cx;in.y=cy;in.z=z0;in.sx=in.sy=in.sz=1;in.rot=w.rot?PI2:0;
            in.tr=in.tg=in.tb=1;in.cr=in.cg=in.cb=1;coops.push_back(in);continue;
        }
        if(w.kind==0||w.kind==7){
            GlInstance in{};in.x=cx;in.y=cy;in.z=z0;in.sx=in.sy=in.sz=1;in.rot=w.rot?PI2:0;
            in.tr=in.tg=in.tb=1;in.cr=in.cg=in.cb=1;tables.push_back(in);continue;
        }
        if(w.kind==5){
            GlInstance in{};in.x=cx;in.y=cy;in.z=z0;in.sx=in.sy=in.sz=1;in.rot=w.rot?PI2:0;
            in.tr=in.tg=in.tb=1;in.cr=in.cg=in.cb=1;posts.push_back(in);continue;
        }
        if(w.kind==4){
            for(int i=0;i<JOBS_POST_BOX_COUNT;i++){
                auto&v=JOBS_POST_BOXES[i];
                float lx=v.x*WB,ly=v.y*WB,lz=v.z*WB;
                if(w.rot){float t=lx;lx=-ly;ly=t;}
                float bh=v.sz*WB;
                addBox(cx+lx,cy+ly,z0+lz-bh*0.5f,v.sx*WB,bh,v.sy*WB,v.r,v.g,v.b);
            }
            continue;
        }
        if(w.kind==1&&tobaccoLeaf&&tobaccoMask.w>0){
            auto lw=[&](float lx,float ly,float z,float&wx,float&wy,float&wz){
                if(w.rot){float t=lx;lx=-ly;ly=t;}
                wx=cx+lx;wy=cy+ly;wz=z0+z;
            };
            auto addLeafQuad=[&](float p[4][3],float u0,float v0,float u1,float v1){
                float uvs[4][2]={{u0,v0},{u1,v0},{u1,v1},{u0,v1}};
                GlVertex q[4];
                for(int k=0;k<4;k++){
                    q[k].x=p[k][0];q[k].y=p[k][1];q[k].z=p[k][2];
                    q[k].r=q[k].g=q[k].b=1;q[k].a=1;
                    q[k].u=uvs[k][0];q[k].v=uvs[k][1];q[k].aux0=0;q[k].aux1=1;
                }
                int ord[6]={0,1,2,0,2,3};for(int k:ord)leaf_verts.push_back(q[k]);
            };
            auto leaf=[&](float ox,float oy,float ang,float scale){
                const int N=16;float size=24.0f*scale,cs=size/N;
                float lz0=5.0f*WZ+0.35f,lz1=lz0+2.3f;
                float ca=std::cos(ang),sa=std::sin(ang);
                auto rot=[&](float lx,float ly,float&rx,float&ry){rx=ox+lx*ca-ly*sa;ry=oy+lx*sa+ly*ca;};
                auto occupied=[&](int i,int j)->bool{
                    if(i<0||j<0||i>=N||j>=N)return false;
                    int px=(int)((i+0.5f)/N*tobaccoMask.w),py=(int)((j+0.5f)/N*tobaccoMask.h);
                    return tobaccoMask.alpha[py*tobaccoMask.w+px]>30;
                };
                for(int j=0;j<N;j++)for(int i=0;i<N;i++){
                    if(!occupied(i,j))continue;
                    float u0=(float)i/N,v0=(float)j/N,u1=(float)(i+1)/N,v1=(float)(j+1)/N;
                    float lx=-size/2+i*cs,ly=-size/2+j*cs;
                    float c[4][2];rot(lx,ly,c[0][0],c[0][1]);rot(lx+cs,ly,c[1][0],c[1][1]);
                    rot(lx+cs,ly+cs,c[2][0],c[2][1]);rot(lx,ly+cs,c[3][0],c[3][1]);
                    float p[4][3];for(int q=0;q<4;q++)lw(c[q][0],c[q][1],lz1,p[q][0],p[q][1],p[q][2]);
                    addLeafQuad(p,u0,v0,u1,v1);
                    for(int q=0;q<4;q++)lw(c[q][0],c[q][1],lz0,p[q][0],p[q][1],p[q][2]);
                    addLeafQuad(p,u0,v0,u1,v1);
                    float nb[4][2]={{-1,0},{1,0},{0,-1},{0,1}};
                    for(int d=0;d<4;d++){
                        int ni=i+(int)nb[d][0],nj=j+(int)nb[d][1];
                        if(occupied(ni,nj))continue;
                        float w0[3],w1[3],w2[3],w3[3];
                        if(d==0){lw(c[0][0],c[0][1],lz0,w0[0],w0[1],w0[2]);lw(c[3][0],c[3][1],lz0,w1[0],w1[1],w1[2]);lw(c[3][0],c[3][1],lz1,w2[0],w2[1],w2[2]);lw(c[0][0],c[0][1],lz1,w3[0],w3[1],w3[2]);}
                        else if(d==1){lw(c[1][0],c[1][1],lz0,w0[0],w0[1],w0[2]);lw(c[2][0],c[2][1],lz0,w1[0],w1[1],w1[2]);lw(c[2][0],c[2][1],lz1,w2[0],w2[1],w2[2]);lw(c[1][0],c[1][1],lz1,w3[0],w3[1],w3[2]);}
                        else if(d==2){lw(c[0][0],c[0][1],lz0,w0[0],w0[1],w0[2]);lw(c[1][0],c[1][1],lz0,w1[0],w1[1],w1[2]);lw(c[1][0],c[1][1],lz1,w2[0],w2[1],w2[2]);lw(c[0][0],c[0][1],lz1,w3[0],w3[1],w3[2]);}
                        else{lw(c[3][0],c[3][1],lz0,w0[0],w0[1],w0[2]);lw(c[2][0],c[2][1],lz0,w1[0],w1[1],w1[2]);lw(c[2][0],c[2][1],lz1,w2[0],w2[1],w2[2]);lw(c[3][0],c[3][1],lz1,w3[0],w3[1],w3[2]);}
                        float quad[4][3]={{w0[0],w0[1],w0[2]},{w1[0],w1[1],w1[2]},{w2[0],w2[1],w2[2]},{w3[0],w3[1],w3[2]}};
                        GlVertex qv[4];
                        for(int k=0;k<4;k++){qv[k].x=quad[k][0];qv[k].y=quad[k][1];qv[k].z=quad[k][2];qv[k].r=24/255.0f;qv[k].g=18/255.0f;qv[k].b=12/255.0f;qv[k].a=1;qv[k].u=qv[k].v=0;qv[k].aux0=0;qv[k].aux1=1;}
                        int ord[6]={0,1,2,0,2,3};for(int k:ord)leaf_verts.push_back(qv[k]);
                    }
                }
            };
            leaf(-17,-4,0.35f,0.78f);leaf(3,-7,-0.55f,0.72f);leaf(16,5,0.9f,0.65f);leaf(-5,8,-1.1f,0.58f);
            // fall through to station boxes for kind 1 (z < 5)
        }
        {
            for(int i=0;i<STATION_VOXEL_COUNT;i++){
                auto&v=STATION_VOXELS[i];
                if((int)v.kind!=w.kind)continue;
                if(w.kind==1&&v.z>=5.0f)continue;
                float hx=(w.kind==3?4.0f:WV);
                float lx=v.x*hx,ly=v.y*hx;
                float zz=v.z*WZ;Uint8 rr=v.r,gg=v.g,bb=v.b;
                if(w.kind==3&&v.r>200&&v.g>55&&v.b<180){
                    float flick=0.5f+0.5f*std::sin(now*9.0f+v.x*.9f+v.y*.7f+v.z*1.7f);
                    zz+=0.12f+flick*0.34f;
                    rr=(Uint8)std::min(255,(int)(v.r+flick*10));
                    gg=(Uint8)std::min(255,(int)(v.g+flick*60));
                    bb=(Uint8)std::min(255,(int)(v.b+flick*30));
                }
                if(w.rot){float t=lx;lx=-ly;ly=t;}
                addBox(cx+lx,cy+ly,z0+zz,hx,WZ,hx,rr,gg,bb);
            }
        }
    }
    if(!walls.empty())gl.drawInstances(wb_wall_mesh,walls,nullptr,0);
    if(!beds.empty())gl.drawInstances(wb_bed_mesh,beds,nullptr,0);
    if(!coops.empty())gl.drawInstances(wb_coop_mesh,coops,nullptr,0);
    if(!tables.empty())gl.drawInstances(wb_table_mesh,tables,nullptr,0);
    if(!posts.empty())gl.drawInstances(wb_post_mesh,posts,nullptr,0);
    gl.drawBoxes(boxes);
    if(!leaf_verts.empty())gl.drawWorldMesh(leaf_verts,tobaccoLeaf);
}
void WorkbenchSystem::save(std::ostream&o) const{
    wpod(o,(uint32_t)list_.size());for(auto&w:list_){wpod(o,w.bx);wpod(o,w.by);wpod(o,w.bz);wpod(o,w.rot);wpod(o,w.kind);}
}
void WorkbenchSystem::load(std::istream&i){
    list_.clear();wall_cells_.clear();uint32_t n=0;rpod(i,n);for(uint32_t k=0;k<n;k++){Workbench w;rpod(i,w.bx);rpod(i,w.by);rpod(i,w.bz);rpod(i,w.rot);rpod(i,w.kind);list_.push_back(w);if(w.kind==8)wall_cells_.insert(wb_cell_key(w.bx,w.by,w.bz));}
}
