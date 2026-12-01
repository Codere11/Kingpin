#include "plants.hpp"
#include "biomes.hpp"
#include "plants_assets.hpp"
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

void PlantSystem::draw(SDL_Renderer*r,int W,int H,const PlantCamera&cam,float px,float py,
                       float now,float radius) const {
    const int T=32;
    int tx0=(int)std::floor((px-radius)/T),tx1=(int)std::ceil((px+radius)/T);
    int ty0=(int)std::floor((py-radius)/T),ty1=(int)std::ceil((py+radius)/T);
    float f=W*.5f/std::tan(39.f*3.14159265f/180.f);
    float cy=std::cos(cam.yaw),sy=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cy*cp,fy=sy*cp,fz=sp,rx=-sy,ry=cy,ux=-sp*cy,uy=-sp*sy,uz=cp;
    auto proj=[&](float wx,float wy,float wz,float&sx,float&syout,float&d){
        float dx=wx-cam.x,dy=wy-cam.y,dz=wz-cam.z;d=fx*dx+fy*dy+fz*dz;
        if(d<5)return false;float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;
        sx=W*.5f+f*xx/d;syout=H*.5f-f*yy/d;return true;
    };
    std::vector<PF> faces;
    for(int ty=ty0;ty<=ty1;ty++)for(int tx=tx0;tx<=tx1;tx++){
        uint32_t hh=ph((uint32_t)tx,(uint32_t)ty,(uint32_t)seed_);
        GroundSample gs; bp_ground_sample(tx*TS+16,ty*TS+16,seed_,0,0,0,&gs);
        int b=gs.biome;
        // Python wildcrop only grows on grassy tiles; bare rock, black forest,
        // beach, ocean and dry desert are excluded.
        if(b<0||b==6||b==9||b==12)continue;
        float wx=tx*TS+16,wy=ty*TS+16;
        if(std::hypot(wx-px,wy-py)>radius)continue;
        float density=4.0f;
        int kind=-1;
        if(b==11){density=45.0f;}
        if(hh%1000u >= (uint32_t)density)continue;
        uint32_t r=(hh>>8);
        if(b==11){
            static const int fl[6]={14,12,13,15,16,17};
            kind=fl[(r%100)%5]; if((r%100)<5)kind=17; // honeyflower
        } else if(gs.weights[2]>.5f){kind=(hh>>8)&1?3:2;}
        else if(b==10){kind=(hh>>8)&1?11:10;}
        else if(b==7 && ((hh>>4)&3)==0){kind=6;}
        else {
            // food slot or leaf slot: wheat/tobacco default.
            kind=((hh>>8)&1)?1:0;
            if(gs.weights[1]>.55f)kind=((hh>>8)&1)?5:4;
        }
        if(kind<0)continue;
        float stage=(float)((hh>>4)&3);
        float sway=std::sin(now*1.3f+tx*.7f+ty*.3f)*1.2f;
        plant_mesh(faces,kind,wx,wy,stage,sway);
    }
    for(auto &p:faces){
        float sum=0; bool ok=true;
        for(int j=0;j<4;j++){
            float sx,sy,d;if(!proj(p.X[j],p.Y[j],p.Z[j],sx,sy,d)){ok=false;break;}
            sum+=d;p.X[j]=sx;p.Y[j]=sy;
        }
        if(ok)p.d=sum/4; else p.d=-1;
    }
    std::sort(faces.begin(),faces.end(),[](const PF&a,const PF&b){return a.d>b.d;});
    std::vector<SDL_Vertex> vv; vv.reserve(faces.size()*6);
    for(auto &p:faces){
        if(p.d<0)continue;
        int tri[6]={0,1,2,0,2,3};
        for(int i=0;i<6;i++){
            int j=tri[i];
            SDL_Vertex v;v.position={p.X[j],p.Y[j]};
            v.color={p.r,p.g,p.b,255};v.tex_coord={0,0};vv.push_back(v);
        }
    }
    if(!vv.empty())SDL_RenderGeometry(r,nullptr,vv.data(),(int)vv.size(),nullptr,0);
}
