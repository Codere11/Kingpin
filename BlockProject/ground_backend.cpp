#include "ground_backend.hpp"
#include "biomes.hpp"
#include <cmath>
#include <algorithm>
static void q(SDL_Renderer*r,SDL_Texture*t,float ax,float ay,float bx,float by,
              float cx,float cy,float dx,float dy,float u0,float v0,float u1,float v1,Uint8 a=255){
    SDL_Vertex v[6];int tr[6]={0,1,2,0,2,3};
    float X[4]={ax,bx,cx,dx},Y[4]={ay,by,cy,dy},U[4]={u0,u1,u1,u0},V[4]={v0,v0,v1,v1};
    for(int i=0;i<6;i++){v[i].position={X[tr[i]],Y[tr[i]]};v[i].color={255,255,255,a};v[i].tex_coord={U[tr[i]],V[tr[i]]};}
    SDL_RenderGeometry(r,t,v,6,nullptr,0);
}
static bool proj(float px,float py,float yaw,float pitch,float eye_z,int vw,int vh,
                 float wx,float wy,float&sx,float&sy){
    float cy=std::cos(yaw),syaw=std::sin(yaw),cp=std::cos(pitch),sp=std::sin(pitch);
    float fx=cy*cp,fy=syaw*cp,fz=sp,rx=-syaw,ry=cy,ux=-sp*cy,uy=-sp*syaw,uz=cp;
    float dx=wx-px,dy=wy-py,dz=-eye_z,cz=fx*dx+fy*dy+fz*dz;if(cz<.2f)return false;
    float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;
    float f=vw*.5f/std::tan(39.f*3.14159265f/180.f);
    sx=vw*.5f+f*xx/cz;sy=vh*.5f-f*yy/cz;return true;
}
void bp_draw_ground(SDL_Renderer*r,const TerrainWorld&w,const BlockAtlas&a,
                    float px,float py,float yaw,float pitch,float eye_z,
                    int vw,int vh,int range,int far_range){
    int center_x=(int)std::floor(px/32.f),center_y=(int)std::floor(py/32.f);
    // Far terrain is drawn as large low-detail chunks.  A full-resolution
    // grid out there would be thousands of quads per frame for no benefit.
    if(far_range>range){
        const int chunk=8;
        int firstx=center_x-far_range,firsty=center_y-far_range;
        int lastx=center_x+far_range,lasty=center_y+far_range;
        auto overlap_near=[&](int x0,int y0,int x1,int y1){
            return x1>=center_x-range&&x0<=center_x+range&&
                   y1>=center_y-range&&y0<=center_y+range;
        };
        for(int cy=firsty;cy<=lasty;cy+=chunk)for(int cx=firstx;cx<=lastx;cx+=chunk){
            int x0=cx,y0=cy,x1=cx+chunk-1,y1=cy+chunk-1;
            if(overlap_near(x0,y0,x1,y1))continue;
            float wx=x0*32.f,wy=y0*32.f,wx1=(cx+chunk)*32.f,wy1=(cy+chunk)*32.f;
            float sx[4],sy[4];
            if(!proj(px,py,yaw,pitch,eye_z,vw,vh,wx,wy,sx[0],sy[0]))continue;
            if(!proj(px,py,yaw,pitch,eye_z,vw,vh,wx1,wy,sx[1],sy[1]))continue;
            if(!proj(px,py,yaw,pitch,eye_z,vw,vh,wx1,wy1,sx[2],sy[2]))continue;
            if(!proj(px,py,yaw,pitch,eye_z,vw,vh,wx,wy1,sx[3],sy[3]))continue;
            // Discard chunks completely outside the screen.
            if((sx[0]<0&&sx[1]<0&&sx[2]<0&&sx[3]<0)||
               (sx[0]>vw&&sx[1]>vw&&sx[2]>vw&&sx[3]>vw)||
               (sy[0]<0&&sy[1]<0&&sy[2]<0&&sy[3]<0)||
               (sy[0]>vh&&sy[1]>vh&&sy[2]>vh&&sy[3]>vh))continue;
            GroundSample gs;bp_ground_sample((cx+chunk*.5f)*32.f,(cy+chunk*.5f)*32.f,w.seed(),0,0,0,&gs);
            int layer=gs.biome>=0?gs.biome:(gs.biome==-1?13:12);
            if(!a.layer[layer])continue;
            SDL_SetTextureColorMod(a.layer[layer],gs.rgb[0],gs.rgb[1],gs.rgb[2]);
            q(r,a.layer[layer],sx[0],sy[0],sx[1],sy[1],sx[2],sy[2],sx[3],sy[3],0,0,1,1);
            SDL_SetTextureColorMod(a.layer[layer],255,255,255);
        }
    }
    int n=2*range+1;
    for(int gy=0;gy<n;gy++)for(int gx=0;gx<n;gx++){
        int tx=(int)std::floor(px/32.f)-range+gx,ty=(int)std::floor(py/32.f)-range+gy;
        float x0=tx*32.f,y0=ty*32.f,sx[4],sy[4];
        if(!proj(px,py,yaw,pitch,eye_z,vw,vh,x0,y0,sx[0],sy[0]))continue;
        if(!proj(px,py,yaw,pitch,eye_z,vw,vh,x0+32,y0,sx[1],sy[1]))continue;
        if(!proj(px,py,yaw,pitch,eye_z,vw,vh,x0+32,y0+32,sx[2],sy[2]))continue;
        if(!proj(px,py,yaw,pitch,eye_z,vw,vh,x0,y0+32,sx[3],sy[3]))continue;
        GroundSample gs; bp_ground_sample(x0,y0,w.seed(),0,0,0,&gs);
        int layer=gs.biome>=0?gs.biome:(gs.biome==-1?13:12);
        if(!a.layer[layer])continue;
        SDL_SetTextureColorMod(a.layer[layer],gs.rgb[0],gs.rgb[1],gs.rgb[2]);
        q(r,a.layer[layer],sx[0],sy[0],sx[1],sy[1],sx[2],sy[2],sx[3],sy[3],
          (tx&15)/16.f,(ty&15)/16.f,((tx&15)+1)/16.f,((ty&15)+1)/16.f);
        SDL_SetTextureColorMod(a.layer[layer],255,255,255);
    }
}
