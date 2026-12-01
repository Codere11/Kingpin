#include "trees.hpp"
#include "biomes.hpp"
#include <cmath>
#include <vector>
#include <algorithm>
#include <cstdint>

static uint32_t th(uint32_t x,uint32_t y,uint32_t s){uint32_t h=x*374761393u+y*668265263u+s*1013904223u;h=(h^(h>>13))*1274126177u;return h^(h>>16);}
static float fr(uint32_t h){return (h&0xFFFFFF)/16777216.0f;}

TreeSystem::TreeSystem(int seed):seed_(seed){}
void TreeSystem::addBox(std::vector<float>&v,std::vector<uint8_t>&c,float x,float y,float z,float w,float h,float d,uint8_t r,uint8_t g,uint8_t b) const {
    float x0=x-w/2,x1=x+w/2,y0=y-d/2,y1=y+d/2,z0=z,z1=z+h;
    auto face=[&](float ax,float ay,float az,float bx,float by,float bz,float cx,float cy,float cz,float dx,float dy,float dz,Uint8 rr,Uint8 gg,Uint8 bb){
        float p[4][3]={{ax,ay,az},{bx,by,bz},{cx,cy,cz},{dx,dy,dz}};
        float vv[12]={p[0][0],p[0][1],p[0][2],p[1][0],p[1][1],p[1][2],p[2][0],p[2][1],p[2][2],p[3][0],p[3][1],p[3][2]};
        v.insert(v.end(),vv,vv+12); c.push_back(rr);c.push_back(gg);c.push_back(bb);
    };
    // top/bottom and four sides; geometry is later split into two triangles
    face(x0,y0,z1,x1,y0,z1,x1,y1,z1,x0,y1,z1,r,g,b);
    face(x0,y0,z0,x0,y1,z0,x1,y1,z0,x1,y0,z0,r/2,g/2,b/2);
    face(x0,y0,z0,x1,y0,z0,x1,y0,z1,x0,y0,z1,r*7/10,g*7/10,b*7/10);
    face(x1,y1,z0,x0,y1,z0,x0,y1,z1,x1,y1,z1,r*7/10,g*7/10,b*7/10);
    face(x0,y1,z0,x0,y0,z0,x0,y0,z1,x0,y1,z1,r*6/10,g*6/10,b*6/10);
    face(x1,y0,z0,x1,y1,z0,x1,y1,z1,x1,y0,z1,r*8/10,g*8/10,b*8/10);
}
void TreeSystem::addTree(std::vector<float>&v,std::vector<uint8_t>&c,float x,float y,uint8_t sp,uint8_t var,float r,bool snowy) const {
    float h=r*2.1f, tr=r*0.12f;
    uint8_t wood_r=102,wood_g=76,wood_b=48;
    if(sp==8){ // palm
        wood_r=222;wood_g=216;wood_b=198;
    } else if(sp==9){wood_r=74;wood_g=62;wood_b=48;}
    else if(sp==10){wood_r=30;wood_g=30;wood_b=34;}
    addBox(v,c,x,y,0,tr*2,h*0.72f,tr*2,wood_r,wood_g,wood_b);
    if(sp==0){ // bare
        addBox(v,c,x-r*.12,y,0,tr*1.3,h*.8,tr*1.3,wood_r/2,wood_g/2,wood_b/2);
        addBox(v,c,x+r*.2,y,0,tr,h*.55,tr,wood_r,wood_g,wood_b);
        return;
    }
    if(sp==5){ // cactus
        addBox(v,c,x,y,0,r*.24,h*.8,r*.24,52,120,62);
        addBox(v,c,x-r*.32,y,0,r*.20,h*.45,r*.20,42,102,52);
        addBox(v,c,x+r*.32,y,0,r*.20,h*.45,r*.20,42,102,52);
        return;
    }
    if(sp==3){ // conifer tiers
        for(int k=0;k<3;k++){
            float rr=r*(1-k*.22f), zz=h*.55f+k*r*.55f;
            addBox(v,c,x,y,zz-rr*.5f,rr*1.5f,rr*1.4f,rr*1.5f,48+k*8,96+k*8,50+k*6);
        }
        return;
    }
    if(sp==7){ // acacia flat canopy
        addBox(v,c,x,y,h*.70f,r*2.0f,r*.22f,r*1.5f,146,136,72);
        addBox(v,c,x-r*.5f,y,h*.55f,r*.54f,r*.16f,r*.8f,132,124,64);
        addBox(v,c,x+r*.5f,y,h*.55f,r*.54f,r*.16f,r*.8f,132,124,64);
        return;
    }
    if(sp==8){ // palm fronds
        for(int k=0;k<7;k++){
            float a=k*2*3.14159265f/7;
            addBox(v,c,x+std::cos(a)*r*.45f,y+std::sin(a)*r*.45f,h*.78f,r*.34f,r*.16f,r*.20f,62,142,64);
        }
        if(var==1) addBox(v,c,x,y,h*.72f,r*.18f,r*.28f,r*.18f,238,196,52); // banana
        if(var==2) addBox(v,c,x,y,h*.70f,r*.18f,r*.30f,r*.18f,142,82,44); // cocoa
        return;
    }
    if(sp==9||sp==10){ // ironwood / blackwood
        uint8_t cr=sp==9?88:22, cg=sp==9?88:20, cb=sp==9?84:24;
        addBox(v,c,x,y,h*.65f,r*.9f,r*.55f,r*.9f,cr,cg,cb);
        addBox(v,c,x,y,h*.85f,r*.55f,r*.25f,r*.55f,cr*8/10,cg*8/10,cb*8/10);
        return;
    }
    if(sp==1){ // jungle
        addBox(v,c,x,y,h*.65f,r*1.2f,r*.7f,r*1.2f,42,108,48);
        addBox(v,c,x-r*.35f,y,h*.55f,r*.6f,r*.55f,r*.6f,54,126,56);
        addBox(v,c,x+r*.35f,y,h*.55f,r*.6f,r*.55f,r*.6f,54,126,56);
        return;
    }
    // broadleaf clusters
    uint8_t cr=64,cg=124,cb=58;
    addBox(v,c,x,y,h*.72f,r*.95f,r*.52f,r*.95f,cr,cg,cb);
    addBox(v,c,x-r*.38f,y,h*.62f,r*.52f,r*.42f,r*.52f,cr-6,cg-8,cb-4);
    addBox(v,c,x+r*.38f,y,h*.62f,r*.52f,r*.42f,r*.52f,cr-6,cg-8,cb-4);
    if(snowy) addBox(v,c,x,y,h*.86f,r*.7f,r*.10f,r*.7f,225,232,242);
}
void TreeSystem::draw(SDL_Renderer*r,int W,int H,const TreeCamera&cam,float px,float py,float radius){
    const int cell=128;
    int x0=(int)std::floor((px-radius)/cell),x1=(int)std::ceil((px+radius)/cell);
    int y0=(int)std::floor((py-radius)/cell),y1=(int)std::ceil((py+radius)/cell);
    struct Tri{float x[3],y[3],z[3];Uint8 r,g,b;};
    std::vector<Tri> tris;
    float f=W*.5f/std::tan(39.f*3.14159265f/180.f);
    float cy=std::cos(cam.yaw),sy=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cy*cp,fy=sy*cp,fz=sp,rx=-sy,ry=cy,ux=-sp*cy,uy=-sp*sy,uz=cp;
    auto proj=[&](float wx,float wy,float wz,float&sx,float&syout,float&d){
        float dx=wx-cam.x,dy=wy-cam.y,dz=wz-cam.z;
        d=fx*dx+fy*dy+fz*dz; if(d<8)return false;
        float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;
        sx=W*.5f+f*xx/d; syout=H*.5f-f*yy/d; return true;
    };
    for(int gy=y0;gy<=y1;gy++)for(int gx=x0;gx<=x1;gx++){
        uint32_t hs=th(gx,gy,seed_);
        if(fr(hs)>0.42f)continue;
        float wx=(gx+0.15f+0.7f*fr(hs*1664525u+1013904223u))*cell;
        float wy=(gy+0.15f+0.7f*fr(hs*22695477u+1u))*cell;
        if(std::hypot(wx-px,wy-py)>radius)continue;
        GroundSample gs; bp_ground_sample(wx,wy,seed_,0,0,0,&gs);
        if(gs.biome<0)continue;
        int b=gs.biome; uint8_t species=2; uint8_t var=0;
        if(b==0)species=0; else if(b==1)species=(fr(hs*3u)>.5?0:4);
        else if(b==2)species=3; else if(b==3||b==4||b==5||b==11)species=4;
        else if(b==6)species=5; else if(b==7)species=3; else if(b==8)species=1;
        else if(b==9)species=9; else if(b==12)species=10;
        else if(b==10){float q=fr(hs*5u);species=8;var=(q<.05?2:(q<.20?1:0));}
        // SettleWest trees are large silhouettes; the player eye is 56 units,
        // so the trunk/canopy must be substantially taller than the player.
        float rad=38.0f+fr(hs*7u)*30.0f;
        std::vector<float> verts; std::vector<uint8_t> cols;
        addTree(verts,cols,wx,wy,species,var,rad, gs.weights[2]>.5f);
        for(size_t i=0;i+11<verts.size();i+=12){
            float ax=verts[i],ay=verts[i+1],az=verts[i+2],bx=verts[i+3],by=verts[i+4],bz=verts[i+5];
            float cx=verts[i+6],cyv=verts[i+7],cz=verts[i+8],dx=verts[i+9],dy=verts[i+10],dz=verts[i+11];
            float p0x,p0y,p1x,p1y,p2x,p2y,p3x,p3y,d;
            if(!proj(ax,ay,az,p0x,p0y,d)||!proj(bx,by,bz,p1x,p1y,d)||!proj(cx,cyv,cz,p2x,p2y,d)||!proj(dx,dy,dz,p3x,p3y,d))continue;
            tris.push_back({{p0x,p1x,p2x},{p0y,p1y,p2y},{d,d,d},cols[i/12*3],cols[i/12*3+1],cols[i/12*3+2]});
            tris.push_back({{p0x,p2x,p3x},{p0y,p2y,p3y},{d,d,d},cols[i/12*3],cols[i/12*3+1],cols[i/12*3+2]});
        }
    }
    std::sort(tris.begin(),tris.end(),[](const Tri&a,const Tri&b){return a.z[0]>b.z[0];});
    std::vector<SDL_Vertex> vv; vv.reserve(tris.size()*3);
    for(auto&t:tris){for(int k=0;k<3;k++){SDL_Vertex v;v.position={t.x[k],t.y[k]};v.color={t.r,t.g,t.b,255};v.tex_coord={0,0};vv.push_back(v);}}
    if(!vv.empty())SDL_RenderGeometry(r,nullptr,vv.data(),(int)vv.size(),nullptr,0);
}
