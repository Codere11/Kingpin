#include "workbench.hpp"
#include "workbench_assets.hpp"
#include "stations_assets.hpp"
#include "jobs_post_assets.hpp"
#include "pigeon_coop_assets.hpp"
#include <cmath>
#include <algorithm>

static const float WB=32.0f, WV=7.5f, WZ=7.0f;
static float wb_height(int kind){return (kind==0?5.0f:(kind==1?7.0f:(kind==3?5.0f:(kind==4?18.0f:(kind==5?8.0f:(kind==6?12.0f:11.0f))))))*WZ;}
void WorkbenchSystem::footprint(const Workbench&w,int cells[2][2]){
    cells[0][0]=w.bx;cells[0][1]=w.by;
    if(w.kind==3||w.kind==4||w.kind==5){cells[1][0]=w.bx;cells[1][1]=w.by;}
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
    list_.push_back(w);return true;
}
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
        if(w.kind==3||w.kind==4||w.kind==5)continue;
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
    out.item=(k==0?39:(k==1?42:(k==3?41:(k==4?53:(k==5?66:(k==6?83:43))))));
    list_.erase(list_.begin()+besti);
    return out;
}
void WorkbenchSystem::collect(int W,int H,const WorkbenchCamera&cam,float px,float py,
                              SDL_Texture *tobaccoLeaf,const IconMask&tobaccoMask,float now,std::vector<SceneTri>&out) const {
    for(auto &w:list_){
        float cx=(w.kind==3?(w.bx+0.5f):(w.rot==0?(w.bx+1):(w.bx+0.5f)))*WB;
        float cy=(w.kind==3?(w.by+0.5f):(w.rot==0?(w.by+0.5f):(w.by+1)))*WB;
        if(std::hypot(cx-px,cy-py)>22*WB)continue;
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
                float f=W*.5f/std::tan(39.f*3.14159265f/180.f);
                float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
                float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
                float dx=q[j][0]-cam.x,dy=q[j][1]-cam.y,dz=zz[j]-cam.z;d=fx*dx+fy*dy+fz*dz;
                if(d<4)return false;float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;
                sx=W*.5f+f*xx/d;sy=H*.5f-f*yy/d;return true;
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
        if(w.kind==6){
            for(int i=0;i<PIGEON_COOP_BOX_COUNT;i++){
                const PigeonCoopBox&b=PIGEON_COOP_BOXES[i];
                float lx=b.x,ly=b.y,lz=b.z,sx=b.sx,sy=b.sy,sz=b.sz;
                if(w.rot){float t=lx;lx=-ly;ly=t;t=sx;sx=sy;sy=t;}
                float x0=cx+lx-sx/2,x1=cx+lx+sx/2,y0=cy+ly-sy/2,y1=cy+ly+sy/2;
                float z0=w.bz*WB+lz,z1=z0+sz;
                addTri(out,x0,y0,z1,x1,y0,z1,x1,y1,z1,x0,y1,z1,b.r,b.g,b.b,cam,W,H);
                addTri(out,x0,y0,z0,x0,y1,z0,x1,y1,z0,x1,y0,z0,b.r/2,b.g/2,b.b/2,cam,W,H);
                addTri(out,x0,y0,z0,x1,y0,z0,x1,y0,z1,x0,y0,z1,b.r*7/10,b.g*7/10,b.b*7/10,cam,W,H);
                addTri(out,x1,y1,z0,x0,y1,z0,x0,y1,z1,x1,y1,z1,b.r*7/10,b.g*7/10,b.b*7/10,cam,W,H);
                addTri(out,x0,y1,z0,x0,y0,z0,x0,y0,z1,x0,y1,z1,b.r*6/10,b.g*6/10,b.b*6/10,cam,W,H);
                addTri(out,x1,y0,z0,x1,y1,z0,x1,y1,z1,x1,y0,z1,b.r*8/10,b.g*8/10,b.b*8/10,cam,W,H);
            }
            continue;
        }
        if(w.kind==5){
            auto postBox=[&](float lx,float ly,float z,float sx,float sy,float sz,Uint8 r,Uint8 g,Uint8 b){
                float x0=cx+lx-sx/2,x1=cx+lx+sx/2,y0=cy+ly-sy/2,y1=cy+ly+sy/2;
                float z0=w.bz*WB+z,z1=z0+sz;
                addTri(out,x0,y0,z1,x1,y0,z1,x1,y1,z1,x0,y1,z1,r,g,b,cam,W,H);
                addTri(out,x0,y0,z0,x0,y1,z0,x1,y1,z0,x1,y0,z0,r/2,g/2,b/2,cam,W,H);
                addTri(out,x0,y0,z0,x1,y0,z0,x1,y0,z1,x0,y0,z1,r*7/10,g*7/10,b*7/10,cam,W,H);
                addTri(out,x1,y1,z0,x0,y1,z0,x0,y1,z1,x1,y1,z1,r*7/10,g*7/10,b*7/10,cam,W,H);
                addTri(out,x0,y1,z0,x0,y0,z0,x0,y0,z1,x0,y1,z1,r*6/10,g*6/10,b*6/10,cam,W,H);
                addTri(out,x1,y0,z0,x1,y1,z0,x1,y1,z1,x1,y0,z1,r*8/10,g*8/10,b*8/10,cam,W,H);
            };
            postBox(-17,-1,0,7,7,52,104,66,36);
            postBox( 17,-1,0,7,7,52,104,66,36);
            postBox(  0,-1,48,42,5,5,154,104,56);
            postBox(  0,-1,29,34,4,4,178,124,68);
            postBox(-17,6,52,9,4,4,92,58,30);
            postBox( 17,6,52,9,4,4,92,58,30);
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
                float sx[4],sy[4],dd[4];float f=W*.5f/std::tan(39.f*3.14159265f/180.f);
                float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
                float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
                for(int j=0;j<4;j++){float dx=p[j][0]-cam.x,dy=p[j][1]-cam.y,dz=p[j][2]-cam.z;dd[j]=fx*dx+fy*dy+fz*dz;
                    if(dd[j]<4)return;float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;sx[j]=W*.5f+f*xx/dd[j];sy[j]=H*.5f-f*yy/dd[j];}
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
        } else if(w.kind==0){
        for(int i=0;i<WORKBENCH_VOXEL_COUNT;i++){
            auto &v=WORKBENCH_VOXELS[i];
            float lx=v.x*WV,ly=v.y*WV,lz=v.z*WZ;
            emit(v.x,v.y,v.z,v.r,v.g,v.b);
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
void WorkbenchSystem::save(std::ostream&o) const{
    wpod(o,(uint32_t)list_.size());for(auto&w:list_){wpod(o,w.bx);wpod(o,w.by);wpod(o,w.bz);wpod(o,w.rot);wpod(o,w.kind);}
}
void WorkbenchSystem::load(std::istream&i){
    list_.clear();uint32_t n=0;rpod(i,n);for(uint32_t k=0;k<n;k++){Workbench w;rpod(i,w.bx);rpod(i,w.by);rpod(i,w.bz);rpod(i,w.rot);rpod(i,w.kind);list_.push_back(w);}
}
