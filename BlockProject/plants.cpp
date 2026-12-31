#include "fov.hpp"
#include "plants.hpp"
#include "biomes.hpp"
#include "plants_assets.hpp"
#include "gl_scene.hpp"
#include <cmath>
#include <vector>
#include <algorithm>
#include <cstdint>
static const float TS=32.0f;
static uint32_t ph(uint32_t x,uint32_t y,uint32_t s){
    uint32_t h=x*73856093u^y*19349663u^s*2654435761u;
    h=(h^(h>>13))*1274126177u; return h^(h>>16);
}
static float hf(uint32_t h){return (h&0xFFFFFF)/16777216.0f;}
struct PF { float X[4],Y[4],Z[4],d; Uint8 r,g,b; };
static void box(std::vector<PF>&out,float x,float y,float z,float w,float h,float d,
                Uint8 r,Uint8 g,Uint8 b){
    float x0=x-w/2,x1=x+w/2,y0=y-d/2,y1=y+d/2,z0=z,z1=z+h;
    auto face=[&](float ax,float ay,float az,float bx,float by,float bz,
                  float cx,float cy,float cz,float dx,float dy,float dz,
                  Uint8 rr,Uint8 gg,Uint8 bb){
        out.push_back({{ax,bx,cx,dx},{ay,by,cy,dy},{az,bz,cz,dz},0,rr,gg,bb});
    };
    face(x0,y0,z1,x1,y0,z1,x1,y1,z1,x0,y1,z1,r,g,b);
    face(x0,y0,z0,x0,y1,z0,x1,y1,z0,x1,y0,z0,r/2,g/2,b/2);
    face(x0,y0,z0,x1,y0,z0,x1,y0,z1,x0,y0,z1,r*7/10,g*7/10,b*7/10);
    face(x1,y1,z0,x0,y1,z0,x0,y1,z1,x1,y1,z1,r*7/10,g*7/10,b*7/10);
    face(x0,y1,z0,x0,y0,z0,x0,y0,z1,x0,y1,z1,r*6/10,g*6/10,b*6/10);
    face(x1,y0,z0,x1,y1,z0,x1,y1,z1,x1,y0,z1,r*8/10,g*8/10,b*8/10);
}
static void quad(std::vector<PF>&out,float ax,float ay,float az,float bx,float by,float bz,
                 float cx,float cy,float cz,float dx,float dy,float dz,
                 Uint8 r,Uint8 g,Uint8 b){
    out.push_back({{ax,bx,cx,dx},{ay,by,cy,dy},{az,bz,cz,dz},0,r,g,b});
}
// A wild plant is a small voxel plant, not a billboard.  Each kind gets a
// distinct silhouette: grain heads, broad tobacco leaves, berry clusters,
// mushroom caps, cactus arms, agave rosettes, cotton bolls and flowers.
static void plant_mesh(std::vector<PF>&out,int kind,float x,float y,float stage,float sway){
    // Models are authored in Blender as a true voxel grid.  The C++ renderer
    // only scales and places those authored cubes; it does not invent shapes.
    float s=0.42f+stage*0.19f;
    const float V=3.0f*s;
    for(int i=0;i<PLANT_VOXEL_COUNT;i++){
        const PlantVoxelAsset &v=PLANT_VOXELS[i];
        if((int)v.kind!=kind)continue;
        box(out,x+v.x*V+sway,y+v.y*V,v.z*V,
            V,V,V,v.r,v.g,v.b);
    }
}

static uint64_t plant_key(int tx,int ty){
    return ((uint64_t)(uint32_t)tx<<32)|(uint32_t)ty;
}
PlantTile PlantSystem::at(int tx,int ty,float now) const {
    PlantTile out;
    auto it=gone_.find(plant_key(tx,ty));
    if(it!=gone_.end()&&now<it->second)return out;
    uint32_t hh=ph((uint32_t)tx,(uint32_t)ty,(uint32_t)seed_);
    float wx=tx*TS+16,wy=ty*TS+16;
    if(blocked_&&blocked_(wx,wy))return out;
    TileInfo gs = bp_tile_info(tx, ty, seed_);
    int b = gs.biome;
    // Tropical bananas/cocoa are TREE fruit, not ground plants.  Do not
    // spawn the small ground variants here as duplicates.  Barren rock gets
    // its metal-red hardberries/pipeleaf; desert gets cactus/agave.
    if(b<0||b==10||b==12||b==14||b==15||b==16)return out;
    float density=(b==11)?45.0f:4.0f;
    if(hh%1000u>=(uint32_t)density)return out;
    uint32_t r=(hh>>8);
    int kind=-1;
    if(b==11){
        static const int fl[5]={14,12,13,15,16};
        kind=fl[(r%100)%5];
        if((r%100)<5)kind=17;
    } else if(gs.snow){kind=(hh>>8)&1?3:2;}
    else if(b==9){kind=((hh>>8)&1)?9:8;}
    else if(b==6){kind=((hh>>8)&1)?5:4;}
    else if(b==7&&((hh>>4)&3)==0){kind=6;}
    else {kind=((hh>>8)&1)?1:0;}
    if(kind<0)return out;
    out.kind=kind;out.stage=(int)((hh>>4)&3);return out;
}
bool PlantSystem::harvest(const PlantCamera&cam,float now,float reach,PlantHarvest&out){
    float cp=std::cos(cam.pitch); float dz=std::sin(cam.pitch);
    if(dz>=-0.0001f)return false;
    float t=-cam.z/dz; if(t<0.0f||t>reach)return false;
    float wx=cam.x+std::cos(cam.yaw)*cp*t;
    float wy=cam.y+std::sin(cam.yaw)*cp*t;
    int tx=(int)std::floor(wx/TS),ty=(int)std::floor(wy/TS);
    PlantTile p=at(tx,ty,now);
    if(p.kind<0)return false;
    gone_[plant_key(tx,ty)]=now+180.0f; // Python REGEN
    out.hit=true;out.kind=p.kind;out.stage=p.stage;return true;
}

void PlantSystem::draw(SDL_Renderer*r,int W,int H,const PlantCamera&cam,float px,float py,
                       float now,float radius) const {
    const int T=32;
    int tx0=(int)std::floor((px-radius)/T),tx1=(int)std::ceil((px+radius)/T);
    int ty0=(int)std::floor((py-radius)/T),ty1=(int)std::ceil((py+radius)/T);
    float f=W*.5f/fov_tan();
    float cy=std::cos(cam.yaw),sy=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cy*cp,fy=sy*cp,fz=sp,rx=-sy,ry=cy,ux=-sp*cy,uy=-sp*sy,uz=cp;
    struct CV{float x,y,z;};
    struct Poly{float X[6],Y[6],d;Uint8 r,g,b;int n;};
    std::vector<PF> faces;
    for(int ty=ty0;ty<=ty1;ty++)for(int tx=tx0;tx<=tx1;tx++){
        float wx=tx*TS+16,wy=ty*TS+16;
        if(std::hypot(wx-px,wy-py)>radius)continue;
        PlantTile pt=at(tx,ty,now);
        if(pt.kind<0)continue;
        plant_mesh(faces,pt.kind,wx,wy,(float)pt.stage,0.0f);
    }
    std::vector<Poly> polys;polys.reserve(faces.size());
    for(auto &p:faces){
        CV v[4];
        for(int j=0;j<4;j++){
            float dx=p.X[j]-cam.x,dy=p.Y[j]-cam.y,dz=p.Z[j]-cam.z;
            v[j]={rx*dx+ry*dy,ux*dx+uy*dy+uz*dz,fx*dx+fy*dy+fz*dz};
        }
        CV q[6];int n=0;
        for(int j=0;j<4;j++){
            CV a=v[j],b=v[(j+1)%4];bool ai=a.z>=.15f,bi=b.z>=.15f;
            if(ai)q[n++]=a;
            if(ai!=bi){float t=(.15f-a.z)/(b.z-a.z);q[n++]={a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,.15f};}
        }
        if(n<3)continue;
        Poly o;o.n=n;o.r=p.r;o.g=p.g;o.b=p.b;float sum=0;
        for(int j=0;j<n;j++){o.X[j]=W*.5f+f*q[j].x/q[j].z;o.Y[j]=H*.5f-f*q[j].y/q[j].z;sum+=q[j].z;}
        o.d=sum/n;polys.push_back(o);
    }
    std::sort(polys.begin(),polys.end(),[](const Poly&a,const Poly&b){return a.d>b.d;});
    std::vector<SDL_Vertex> vv;vv.reserve(polys.size()*9);
    for(auto &p:polys){
        for(int i=1;i<p.n-1;i++){
            int tri[3]={0,i,i+1};
            for(int k=0;k<3;k++){
                int j=tri[k];SDL_Vertex v;v.position={p.X[j],p.Y[j]};
                v.color={p.r,p.g,p.b,255};v.tex_coord={0,0};vv.push_back(v);
            }
        }
    }
    if(!vv.empty())SDL_RenderGeometry(r,nullptr,vv.data(),(int)vv.size(),nullptr,0);
}
void PlantSystem::draw_gl(GlScene&gl,const PlantCamera&cam,float px,float py,
                          float now,float radius) const{
    (void)cam;
    static std::vector<GlInstance> by_kind[24];
    for(int i=0;i<24;i++)by_kind[i].clear();
    const int T=32;
    int tx0=(int)std::floor((px-radius)/T),tx1=(int)std::ceil((px+radius)/T);
    int ty0=(int)std::floor((py-radius)/T),ty1=(int)std::ceil((py+radius)/T);
    for(int ty=ty0;ty<=ty1;ty++)for(int tx=tx0;tx<=tx1;tx++){
        float wx=tx*TS+16,wy=ty*TS+16;
        if(std::hypot(wx-px,wy-py)>radius)continue;
        PlantTile pt=at(tx,ty,now);
        if(pt.kind<0||pt.kind>=24)continue;
        float s=0.42f+pt.stage*0.19f,V=3.0f*s;
        GlInstance in{};in.x=wx;in.y=wy;in.z=0.0f;
        in.sx=in.sy=in.sz=V;in.tr=in.tg=in.tb=1;in.cr=in.cg=in.cb=1;
        by_kind[pt.kind].push_back(in);
    }
    for(int k=0;k<24;k++)if(!by_kind[k].empty())gl.drawCropInstances(k,by_kind[k]);
}
