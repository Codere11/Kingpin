// BlockProject standalone C++ first-person app: terrain, controls, jump,
// crouch, C++ HUD and a textured block hand.  No Python in the frame.
#include <SDL2/SDL.h>
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <vector>
#include "terrain.hpp"

static const int W=1280,H=720,BLOCK=32;
struct Player { float x=0,y=0,z=0,vz=0; float yaw=0,pitch=-0.12f; bool crouch=false; };

static void project(const Player&p,int vw,int vh,float wx,float wy,float wz,float &sx,float &sy,float &cz){
    float cy=std::cos(p.yaw), syaw=std::sin(p.yaw), cp=std::cos(p.pitch), sp=std::sin(p.pitch);
    float fx=cy*cp, fy=syaw*cp, fz=sp;
    float rx=-syaw, ry=cy;
    float ux=-sp*cy, uy=-sp*syaw, uz=cp;
    float dz=wx-p.x, dy=wy-p.y, dh=wz-(p.z + (p.crouch?38.0f:56.0f));
    cz=fx*dz+fy*dy+fz*dh;
    if(cz<8.0f) return;
    float xx=rx*dz+ry*dy;
    float yy=ux*dz+uy*dy+uz*dh;
    float focal=vw*0.5f/std::tan(39.0f*3.14159265f/180.0f);
    sx=vw*0.5f+focal*xx/cz; sy=vh*0.5f-focal*yy/cz; cz=cz;
}
static SDL_Texture* load(SDL_Renderer*r,const char*path){
    SDL_Surface*s=SDL_LoadBMP(path); if(!s) return nullptr;
    SDL_Texture*t=SDL_CreateTextureFromSurface(r,s); SDL_FreeSurface(s); return t;
}
static void quad(SDL_Renderer*r,SDL_Texture*tx,float ax,float ay,float bx,float by,
                 float cx,float cy,float dx,float dy,float u0,float v0,float u1,float v1,
                 Uint8 alpha=255){
    SDL_Vertex v[6]; int tri[6]={0,1,2,0,2,3};
    float X[4]={ax,bx,cx,dx},Y[4]={ay,by,cy,dy};
    float U[4]={u0,u1,u1,u0},V[4]={v0,v0,v1,v1};
    for(int i=0;i<6;i++){v[i].position={X[tri[i]],Y[tri[i]]};v[i].color={255,255,255,alpha};v[i].tex_coord={U[tri[i]],V[tri[i]]};}
    SDL_RenderGeometry(r,tx,v,6,nullptr,0);
}
int main(){
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS)) return 1;
    SDL_Window*win=SDL_CreateWindow("BlockProject Native",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,W,H,SDL_WINDOW_RESIZABLE);
    SDL_Renderer*ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC);
    // Five real BlockProject material layers, exactly as the GPU renderer.
    const char*paths[5]={"atlas_0.bmp","atlas_1.bmp","atlas_2.bmp",
                         "atlas_3.bmp","atlas_4.bmp"};
    SDL_Texture*tex[5]={};
    for(int i=0;i<5;i++){
        SDL_Surface*s=SDL_LoadBMP(paths[i]);
        if(s){tex[i]=SDL_CreateTextureFromSurface(ren,s);SDL_SetTextureBlendMode(tex[i],SDL_BLENDMODE_BLEND);SDL_FreeSurface(s);}
    }
    Player p; bool run=true; bool capture=false; bool jumpLatch=false;
    SDL_SetRelativeMouseMode(SDL_FALSE);
    float last=SDL_GetTicks()/1000.0f;
    while(run){
        SDL_Event e;
        while(SDL_PollEvent(&e)){
            if(e.type==SDL_QUIT) run=false;
            if(e.type==SDL_KEYDOWN){
                if(e.key.keysym.sym==SDLK_ESCAPE) run=false;
                if(e.key.keysym.sym==SDLK_F1){capture=!capture;SDL_SetRelativeMouseMode(capture?SDL_TRUE:SDL_FALSE);SDL_ShowCursor(capture?SDL_DISABLE:SDL_ENABLE);}
            }
            if(e.type==SDL_MOUSEMOTION && capture){p.yaw+=e.motion.xrel*0.0032f;p.pitch=std::max(-1.2f,std::min(1.2f,p.pitch-e.motion.yrel*0.0028f));}
            if(e.type==SDL_MOUSEBUTTONDOWN && e.button.button==1 && !capture){capture=true;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);}
        }
        const Uint8*k=SDL_GetKeyboardState(nullptr);
        float dt=std::min(0.05f,(SDL_GetTicks()/1000.0f)-last);last=SDL_GetTicks()/1000.0f;
        float sp=220.0f*(p.crouch?0.45f:1.0f);
        float fx=std::cos(p.yaw),fy=std::sin(p.yaw),rx=-fy,ry=fx;
        if(k[SDL_SCANCODE_W]){p.x+=fx*sp*dt;p.y+=fy*sp*dt;}
        if(k[SDL_SCANCODE_S]){p.x-=fx*sp*dt;p.y-=fy*sp*dt;}
        if(k[SDL_SCANCODE_D]){p.x+=rx*sp*dt;p.y+=ry*sp*dt;}
        if(k[SDL_SCANCODE_A]){p.x-=rx*sp*dt;p.y-=ry*sp*dt;}
        p.crouch=k[SDL_SCANCODE_LCTRL]||k[SDL_SCANCODE_RCTRL];
        if(k[SDL_SCANCODE_SPACE]&&!jumpLatch&&p.z<=0.01f){p.vz=190.0f;jumpLatch=true;}
        if(!k[SDL_SCANCODE_SPACE])jumpLatch=false;
        p.vz-=520.0f*dt;p.z+=p.vz*dt;if(p.z<0){p.z=0;p.vz=0;}
        SDL_SetRenderDrawColor(ren,92,132,172,255);SDL_RenderClear(ren);
        // C++-owned coast/biome material grid, rendered as textured ground.
        int range=28; float coastEdge=0, ay=0, ash=0; int seed=20240501;
        std::vector<uint8_t> mats((2*range+1)*(2*range+1));
        bp_fill_materials(mats.data(),(int)std::floor(p.x/BLOCK)-range,(int)std::floor(p.y/BLOCK)-range,
                          2*range+1,2*range+1,(float)BLOCK,seed,coastEdge,ay,ash);
        for(int gy=0;gy<2*range+1;gy++)for(int gx=0;gx<2*range+1;gx++){
            int tx=(int)std::floor(p.x/BLOCK)-range+gx,ty=(int)std::floor(p.y/BLOCK)-range+gy;
            float x0=tx*BLOCK,y0=ty*BLOCK;
            float sx[4],sy[4],cz=0;
            project(p,W,H,x0,y0,0,sx[0],sy[0],cz);if(cz<8)continue;
            project(p,W,H,x0+BLOCK,y0,0,sx[1],sy[1],cz);if(cz<8)continue;
            project(p,W,H,x0+BLOCK,y0+BLOCK,0,sx[2],sy[2],cz);if(cz<8)continue;
            project(p,W,H,x0,y0+BLOCK,0,sx[3],sy[3],cz);if(cz<8)continue;
            // atlas_0..3 are BIOME CHUNKS, not material textures.  Using
            // them as grass/snow/desert layers produces alternating biome
            // patches.  Use one neutral land texture and the continuous
            // climate color; keep real sand/ocean layers only for the coast.
            uint8_t bc[3]; bp_biome_color(x0,y0,seed,bc);
            float wts[5]; bp_biome_weights(x0,y0,seed,wts);
            int layer = (wts[4] > 0.5f) ? 4 : (wts[1] > 0.5f ? 1 : 0);
            if(tex[layer]){
                SDL_SetTextureColorMod(tex[layer],bc[0],bc[1],bc[2]);
                quad(ren,tex[layer],sx[0],sy[0],sx[1],sy[1],sx[2],sy[2],sx[3],sy[3],
                     (tx&15)/16.0f,(ty&15)/16.0f,((tx&15)+1)/16.0f,((ty&15)+1)/16.0f);
                SDL_SetTextureColorMod(tex[layer],255,255,255);
            }
        }
        // C++ HUD: crosshair, bars, hotbar and textured block hand.
        SDL_SetRenderDrawColor(ren,238,238,238,255);
        SDL_RenderDrawLine(ren,W/2-10,H/2,W/2-4,H/2);SDL_RenderDrawLine(ren,W/2+4,H/2,W/2+10,H/2);
        SDL_RenderDrawLine(ren,W/2,H/2-10,W/2,H/2-4);SDL_RenderDrawLine(ren,W/2,H/2+4,W/2,H/2+10);
        SDL_Rect bar{W/2-105,H-64,210,8};SDL_SetRenderDrawColor(ren,22,22,26,255);SDL_RenderFillRect(ren,&bar);
        bar.w=150;SDL_SetRenderDrawColor(ren,86,156,214,255);SDL_RenderFillRect(ren,&bar);
        bar={W/2-105,H-52,210,8};SDL_SetRenderDrawColor(ren,22,22,26,255);SDL_RenderFillRect(ren,&bar);
        bar.w=170;SDL_SetRenderDrawColor(ren,214,138,60,255);SDL_RenderFillRect(ren,&bar);
        int n=8,slot=58,pad=8,panelW=n*slot+(n+1)*pad;int x0=(W-panelW)/2,y0=H-slot-16;
        SDL_Rect panel{x0,y0,panelW,slot+2*pad};SDL_SetRenderDrawColor(ren,28,28,34,255);SDL_RenderFillRect(ren,&panel);
        for(int i=0;i<n;i++){SDL_Rect s{x0+pad+i*(slot+pad),y0+pad,slot,slot};SDL_SetRenderDrawColor(ren,i==0?74:38,i==0?66:38,i==0?52:42,255);SDL_RenderFillRect(ren,&s);}
        if(tex[0]){float hx=W-260,hy=H-210;quad(ren,tex[0],hx,hy,hx+180,hy-40,hx+150,hy+170,hx-30,hy+120,0.25f,0.25f,0.5f,0.5f);}
        SDL_RenderPresent(ren);
        SDL_Delay(1);
    }
    for(int i=0;i<5;i++) if(tex[i]) SDL_DestroyTexture(tex[i]);
    SDL_DestroyRenderer(ren);SDL_DestroyWindow(win);SDL_Quit();return 0;
}
