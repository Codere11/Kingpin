#include "plants.hpp"
#include "biomes.hpp"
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
    float s=0.42f+stage*0.19f;
    float g=64+stage*10,b=40+stage*6;
    if(kind==0){ // wheat
        box(out,x,y,0,2.2f*s,30*s,2.2f*s,74,118,48);
        box(out,x+sway,y,26*s,9*s,13*s,8*s,214,176,52);
        box(out,x-5*s+sway,y,31*s,2*s,10*s,2*s,184,142,34);
        box(out,x+5*s+sway,y,31*s,2*s,10*s,2*s,184,142,34);
        for(int i=0;i<3;i++)box(out,x+(i-1)*3*s,y,35*s,2*s,4*s,2*s,230,190,58);
        quad(out,x-7*s,y,4*s,x,y,12*s,x+7*s,y,4*s,x,y,0,72,120,42);
    } else if(kind==1){ // tobacco
        box(out,x,y,0,2.8f*s,34*s,2.8f*s,70,104,42);
        for(int i=0;i<3;i++){
            float z=(8+i*8)*s, d=(i%2?1:-1);
            quad(out,x,y,z,x+10*s*d,y,z+3*s,x+13*s*d,y,z+1,x,y,z-2,64,126,48);
            quad(out,x,y,z,x-4*s,y,z+3*s,x-8*s,y,z+1,x,y,z-2,80,150,54);
        }
        box(out,x+sway,y,35*s,6*s,7*s,6*s,224,108,132);
        box(out,x+sway,y,41*s,3*s,4*s,3*s,242,164,174);
    } else if(kind==2){ // berries
        box(out,x,y,0,2.5f*s,16*s,2.5f*s,58,100,42);
        for(int i=0;i<5;i++){
            float a=i*2.1f,xx=x+std::cos(a)*7*s,yy=y+std::sin(a)*7*s;
            box(out,xx,yy,8*s,3*s,4*s,3*s,176,42,42);
            box(out,xx,yy,11*s,1.5f*s,1.5f*s,1.5f*s,232,92,82);
        }
        box(out,x-4*s,y,12*s,7*s,8*s,7*s,48,88,38);
        box(out,x+4*s,y,13*s,7*s,8*s,7*s,48,88,38);
    } else if(kind==3){ // mushroom
        box(out,x,y,0,3*s,15*s,3*s,204,190,156);
        box(out,x,y,13*s,15*s,8*s,15*s,164,40,38);
        box(out,x,y,21*s,9*s,4*s,9*s,204,58,46);
        box(out,x-4*s,y,21*s,2*s,2*s,2*s,238,220,194);
        box(out,x+4*s,y,23*s,2*s,2*s,2*s,238,220,194);
    } else if(kind==4){ // cactus
        box(out,x,y,0,5*s,34*s,5*s,52,132,58);
        box(out,x-7*s,y,14*s,3*s,12*s,3*s,44,116,52);
        box(out,x+7*s,y,18*s,3*s,10*s,3*s,44,116,52);
        for(int i=0;i<4;i++)box(out,x+((i%2)?2:-2)*s,y+((i%2)?2:-2)*s,(16+i*5)*s,1*s,1*s,1*s,198,188,120);
    } else if(kind==5){ // agave
        for(int i=0;i<7;i++){
            float a=i*2*3.14159265f/7,dx=std::cos(a),dy=std::sin(a);
            quad(out,x,y,2*s,x+dx*14*s,y+dy*14*s,16*s,x+dx*8*s,y+dy*8*s,4*s,x,y,2*s,66,124,70);
        }
        box(out,x,y,12*s,4*s,13*s,4*s,92,144,82);
    } else if(kind==6){ // cotton
        box(out,x,y,0,2.6f*s,23*s,2.6f*s,82,102,54);
        for(int i=0;i<3;i++)box(out,x+(i-1)*7*s,y,18*s,7*s,8*s,7*s,236,236,220);
        for(int i=0;i<3;i++)box(out,x+(i-1)*6*s,y+4*s,13*s,5*s,5*s,5*s,220,218,198);
    } else if(kind==7){ // chili
        box(out,x,y,0,3*s,22*s,3*s,58,108,46);
        box(out,x-6*s,y,14*s,7*s,7*s,7*s,52,96,42);
        box(out,x+6*s,y,16*s,7*s,7*s,7*s,52,96,42);
        for(int i=0;i<4;i++)box(out,x+((i%2)?5:-5)*s,y+(i>1?4:-3)*s,(17+i*2)*s,2*s,7*s,2*s,204,48,32);
    } else if(kind==8){ // hardberry
        box(out,x,y,0,2.5f*s,18*s,2.5f*s,42,78,52);
        for(int i=0;i<6;i++){float a=i*1.7f;box(out,x+std::cos(a)*8*s,y+std::sin(a)*8*s,(10+(i%3)*4)*s,3*s,3*s,3*s,172,48,64);}
    } else if(kind==9){ // pipeleaf
        box(out,x,y,0,2.4f*s,28*s,2.4f*s,64,98,52);
        for(int i=0;i<4;i++){
            float z=(7+i*5)*s,d=(i%2?1:-1);
            quad(out,x,y,z,x+10*s*d,y,z+2*s,x+14*s*d,y,z,x,y,z-3,78,132,58);
        }
        box(out,x+sway*2,y,30*s,6*s,6*s,6*s,156,82,184);
    } else if(kind==10){ // banana wild
        box(out,x,y,0,3*s,30*s,3*s,82,126,52);
        for(int i=0;i<4;i++){
            float a=i*1.57f,dx=std::cos(a),dy=std::sin(a);
            quad(out,x,y,8*s,x+dx*16*s,y+dy*16*s,17*s,x+dx*10*s,y+dy*10*s,8*s,x,y,8*s,74,142,58);
        }
        for(int i=0;i<3;i++)box(out,x+(i-1)*3*s,y+sway,22*s,4*s,8*s,4*s,232,194,48);
    } else if(kind==11){ // cocoa wild
        box(out,x,y,0,3*s,28*s,3*s,78,110,50);
        for(int i=0;i<4;i++){float a=i*1.57f;quad(out,x,y,8*s,x+std::cos(a)*15*s,y+std::sin(a)*15*s,16*s,x+std::cos(a)*10*s,y+std::sin(a)*10*s,8*s,x,y,8*s,72,134,54);}
        box(out,x,y,20*s,7*s,12*s,7*s,142,82,44);
        box(out,x,y,29*s,4*s,4*s,4*s,174,108,58);
    } else { // flowers 12..16
        Uint8 pr=210,pg=70,pb=98;
        if(kind==12){pr=224;pg=58;pb=72;} else if(kind==13){pr=136;pg=86;pb=204;}
        else if(kind==14){pr=246;pg=220;pb=92;} else if(kind==15){pr=236;pg=128;pb=154;}
        else if(kind==16){pr=248;pg=184;pb=54;}
        box(out,x+sway,y,0,2*s,24*s,2*s,70,128,58);
        box(out,x+sway,y,23*s,10*s,5*s,10*s,pr,pg,pb);
        box(out,x+sway-4*s,y,25*s,3*s,3*s,3*s,250,244,210);
        box(out,x+sway+4*s,y,25*s,3*s,3*s,3*s,250,244,210);
        box(out,x+sway,y-4*s,25*s,3*s,3*s,3*s,250,244,210);
        box(out,x+sway,y+4*s,25*s,3*s,3*s,3*s,250,244,210);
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
