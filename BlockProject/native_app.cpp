// BlockProject standalone C++ first-person app: terrain, controls, jump,
// crouch, C++ HUD and a textured block hand.  No Python in the frame.
#include <SDL2/SDL.h>
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <vector>
#include <fstream>
#include <string>
#include "world.hpp"
#include "atlas.hpp"
#include "ground_backend.hpp"
#include "biomes.hpp"
#include "hand.hpp"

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

static void hquad(SDL_Renderer*r, float ax,float ay,float bx,float by,float cx,float cy,float dx,float dy, Uint8 cr,Uint8 cg,Uint8 cb){
    SDL_Vertex v[6]; int t[6]={0,1,2,0,2,3}; float X[4]={ax,bx,cx,dx},Y[4]={ay,by,cy,dy};
    for(int i=0;i<6;i++){v[i].position={X[t[i]],Y[t[i]]};v[i].color={cr,cg,cb,255};v[i].tex_coord={0,0};}
    SDL_RenderGeometry(r,nullptr,v,6,nullptr,0);
}

static void hquadtex(SDL_Renderer*r, SDL_Texture*tx, float ax,float ay,float bx,float by,float cx,float cy,float dx,float dy){
    SDL_Vertex v[6]; int t[6]={0,1,2,0,2,3}; float X[4]={ax,bx,cx,dx},Y[4]={ay,by,cy,dy};
    float U[4]={0,1,1,0},V[4]={0,0,1,1};
    for(int i=0;i<6;i++){v[i].position={X[t[i]],Y[t[i]]};v[i].color={255,255,255,255};v[i].tex_coord={U[t[i]],V[t[i]]};}
    SDL_RenderGeometry(r,tx,v,6,nullptr,0);
}
// First-person hand in true camera-space perspective.  The fingers extend
// FORWARD along +z, so they foreshorten into the screen instead of standing
// up like a flat screen-space card.
struct HandCfg { float x, y, z, yaw, pitch, roll, sw, len, sd; float palm_len, palm_w, palm_d; int finger_side; float finger_out; };
static HandCfg HC{89.0f, 109.0f, 0.0f, 63.0f, -5.0f, -13.0f,
                 36.0f, 227.5f, 94.0f, 75.833f, 78.0f, 134.0f, 3, 0.0f};
static bool FACE_DEBUG=false;
static bool FREEZE=false;
static void log_hand(){
    std::ofstream f("/tmp/hand_calibration.log");
    f << "x=" << HC.x << " y=" << HC.y << " z=" << HC.z
      << " yaw=" << HC.yaw << " pitch=" << HC.pitch << " roll=" << HC.roll
      << " width=" << HC.sw << " length=" << HC.len << " depth=" << HC.sd
      << " palm_len=" << HC.palm_len << " palm_w=" << HC.palm_w
      << " palm_d=" << HC.palm_d << " finger_side=" << HC.finger_side
      << " finger_out=" << HC.finger_out << "\n";
}
static void adjust_hand(SDL_Keycode k){
    const float d=2.0f, r=1.0f;
    if(k==SDLK_LEFT) HC.x-=d; else if(k==SDLK_RIGHT) HC.x+=d;
    else if(k==SDLK_UP) HC.y-=d; else if(k==SDLK_DOWN) HC.y+=d;
    else if(k==SDLK_PAGEUP) HC.z+=d; else if(k==SDLK_PAGEDOWN) HC.z-=d;
    else if(k==SDLK_LEFTBRACKET) HC.yaw-=r; else if(k==SDLK_RIGHTBRACKET) HC.yaw+=r;
    else if(k==SDLK_COMMA) HC.pitch-=r; else if(k==SDLK_PERIOD) HC.pitch+=r;
    else if(k==SDLK_SEMICOLON) HC.roll-=r; else if(k==SDLK_QUOTE) HC.roll+=r;
    else if(k==SDLK_MINUS) HC.sw=std::max(1.0f,HC.sw-2); else if(k==SDLK_EQUALS) HC.sw+=2;
    else if(k==SDLK_9) HC.len=std::max(1.0f,HC.len-2); else if(k==SDLK_0) HC.len+=2;
    else if(k==SDLK_k) HC.sd=std::max(1.0f,HC.sd-2); else if(k==SDLK_m) HC.sd+=2;
    else if(k==SDLK_g) HC.palm_len=std::max(1.0f,HC.palm_len-2);
    else if(k==SDLK_h) HC.palm_len+=2;
    else if(k==SDLK_b) HC.palm_w=std::max(1.0f,HC.palm_w-2);
    else if(k==SDLK_n) HC.palm_w+=2;
    else if(k==SDLK_v) HC.palm_d=std::max(1.0f,HC.palm_d-2);
    else if(k==SDLK_c) HC.palm_d+=2;
    else if(k==SDLK_t) HC.finger_side=(HC.finger_side+1)%6;
    else if(k>=SDLK_1 && k<=SDLK_6) HC.finger_side=int(k-SDLK_1);
    else if(k==SDLK_r) HC.finger_out+=2.0f;
    else if(k==SDLK_f) HC.finger_out-=2.0f;
    else return;
    log_hand();
}
static void draw_hand3d(SDL_Renderer*r,int W,int H,SDL_Texture*hand,SDL_Texture*axe,float swing){
    (void)hand;(void)axe;(void)swing;
    // Bright steel voxel axe.  Texture-pixel coordinates from the old 64x96
    // axe are mapped onto the same perspective plane and extruded into boxes.
    float w=W,h=H;
    float focal=std::min(w,h)/(2.0f*std::tan(78.0f*3.14159265f/360.0f));
    float basex=0.90f, basey=-0.35f, basez=0.85f, yaw=0.50f;
    float ca=std::cos(yaw), sa=std::sin(yaw);
    auto P3=[&](float px,float py,float pz,float &ox,float &oy,float &d){
        float lx=px/64.0f-0.5f, ly=1.0f-py/48.0f, lz=pz/64.0f;
        float x=basex+lx*ca+lz*sa;
        float z=basez-lx*sa+lz*ca;
        float y=basey+ly;
        d=z; ox=w*0.5f+focal*x/z; oy=h*0.5f-focal*y/z;
    };
    auto box=[&](float cx,float cy,float cz,float sx,float sy,float sz,
                 Uint8 r0,Uint8 g0,Uint8 b0){
        float p[8][2],pd[8];int k=0;
        for(int dz=0;dz<2;dz++)for(int dy=0;dy<2;dy++)for(int dx=0;dx<2;dx++)
            P3(cx+(dx?sx/2:-sx/2),cy+(dy?sy/2:-sy/2),cz+(dz?sz/2:-sz/2),
               p[k][0],p[k][1],pd[k]),k++;
        int faces[6][4]={{0,1,3,2},{4,5,7,6},{0,1,5,4},{2,3,7,6},{0,2,6,4},{1,3,7,5}};
        for(int i=0;i<5;i++)for(int j=i+1;j<6;j++){
            float di=(pd[faces[i][0]]+pd[faces[i][1]]+pd[faces[i][2]]+pd[faces[i][3]])*.25f;
            float dj=(pd[faces[j][0]]+pd[faces[j][1]]+pd[faces[j][2]]+pd[faces[j][3]])*.25f;
            if(dj>di)for(int q=0;q<4;q++)std::swap(faces[i][q],faces[j][q]);
        }
        for(int i=0;i<6;i++){int*q=faces[i];
            Uint8 cr=(i<2)?r0:r0*75/100, cg=(i<2)?g0:g0*75/100, cb=(i<2)?b0:b0*75/100;
            hquad(r,p[q[0]][0],p[q[0]][1],p[q[1]][0],p[q[1]][1],
                  p[q[2]][0],p[q[2]][1],p[q[3]][0],p[q[3]][1],cr,cg,cb);
        }
    };
    // Wooden handle from texture (47,91) to (27,26), split into voxel blocks.
    for(int i=0;i<7;i++){
        float t=i/6.0f;
        float px=47+(27-47)*t, py=91+(26-91)*t;
        box(px,py,0,10,13,10,122,82,44);
    }
    for(int i=0;i<3;i++){
        float t=i/3.0f;
        float px=47+(27-47)*t, py=91+(26-91)*t;
        box(px,py,0,11,3,11,70,44,26);
    }
    // Steel head: eye/poll, broad blade, bright cutting edge.
    box(28,25,0,20,18,12,78,84,92);      // poll/eye block
    box(22,24,0,18,20,12,168,176,186);    // main steel cheek
    box(13,23,0,14,20,12,190,198,208);    // blade body
    box(7,24,0,8,15,12,236,240,244);      // bright edge
    box(17,15,0,12,8,12,214,222,232);     // top horn
}

struct GhostCam { float x,y,z,yaw,pitch; };
static bool project_cam(const GhostCam&c,float wx,float wy,float wz,int W,int H,float&sx,float&sy){
    float cy=std::cos(c.yaw),syaw=std::sin(c.yaw),cp=std::cos(c.pitch),sp=std::sin(c.pitch);
    float fx=cy*cp,fy=syaw*cp,fz=sp,rx=-syaw,ry=cy,ux=-sp*cy,uy=-sp*syaw,uz=cp;
    float dx=wx-c.x,dy=wy-c.y,dz=wz-c.z;float cz=fx*dx+fy*dy+fz*dz;if(cz<1)return false;
    float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;float f=W*.5f/std::tan(39.f*3.14159265f/180.f);
    sx=W*.5f+f*xx/cz;sy=H*.5f-f*yy/cz;return true;
}
static void debug_hand_cube(SDL_Renderer*r,const GhostCam&c,int W,int H,float hx,float hy,float hz){
    float S=80;float p[8][2];int k=0;
    for(int dz=0;dz<2;dz++)for(int dy=0;dy<2;dy++)for(int dx=0;dx<2;dx++)
        project_cam(c,hx+(dx?S:-S),hy+(dy?S:-S),hz+(dz?S:-S),W,H,p[k][0],p[k][1]),k++;
    int faces[6][4]={{0,1,3,2},{4,5,7,6},{0,1,5,4},{2,3,7,6},{0,2,6,4},{1,3,7,5}};
    Uint8 cols[6][3]={{230,60,60},{60,90,230},{60,200,90},{230,210,60},{220,60,220},{60,210,220}};
    for(int i=0;i<6;i++){int*q=faces[i];hquad(r,p[q[0]][0],p[q[0]][1],p[q[1]][0],p[q[1]][1],p[q[2]][0],p[q[2]][1],p[q[3]][0],p[q[3]][1],cols[i][0],cols[i][1],cols[i][2]);}
}

int main(){
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS)) return 1;
    SDL_Window*win=SDL_CreateWindow("BlockProject Native",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,W,H,SDL_WINDOW_RESIZABLE);
    SDL_Renderer*ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC);
    TerrainWorld world(20240501, 0.0f, 0.0f, 0.0f);
    bp_set_spawn(0.0f, 0.0f);
    BlockAtlas atlas;
    bp_load_atlas(ren, atlas);
    SDL_Texture *hand = bp_make_minecraft_skin(ren);
    SDL_Texture *axe = bp_make_axe_texture(ren);
    log_hand();
    int selected = 0;
    bool inventory = false;
    int inv[8]={1,2,3,4,5,6,7,8};
    Player p; bool run=true; bool capture=true; bool jumpLatch=false;
    SDL_SetRelativeMouseMode(SDL_TRUE); SDL_ShowCursor(SDL_DISABLE);
    GhostCam gc{p.x,p.y,56.0f,0.0f,-0.18f};
    bool ghost=false;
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
            if(!FREEZE && e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_p){FACE_DEBUG=!FACE_DEBUG;}
            if(!FREEZE && e.type==SDL_KEYDOWN && !inventory) adjust_hand(e.key.keysym.sym);
            if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_e){inventory=!inventory;SDL_SetRelativeMouseMode(inventory?SDL_FALSE:SDL_TRUE);SDL_ShowCursor(inventory?SDL_ENABLE:SDL_DISABLE);if(!inventory)capture=true;}
            if(e.type==SDL_MOUSEWHEEL){selected=(selected-e.wheel.y+8)%8;}
            if(!FREEZE && e.type==SDL_MOUSEMOTION && capture){
                if(ghost){gc.yaw+=e.motion.xrel*0.0032f;gc.pitch=std::max(-1.2f,std::min(1.2f,gc.pitch-e.motion.yrel*0.0028f));}
                else {p.yaw+=e.motion.xrel*0.0032f;p.pitch=std::max(-1.2f,std::min(1.2f,p.pitch-e.motion.yrel*0.0028f));}
            }
            if(e.type==SDL_MOUSEBUTTONDOWN && e.button.button==1 && !capture){capture=true;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);}
        }
        const Uint8*k=SDL_GetKeyboardState(nullptr);
        float dt=std::min(0.05f,(SDL_GetTicks()/1000.0f)-last);last=SDL_GetTicks()/1000.0f;
        if(ghost){
            float sp=420.0f;
            float fx=std::cos(gc.yaw),fy=std::sin(gc.yaw),rx=-fy,ry=fx;
            if(k[SDL_SCANCODE_W]){gc.x+=fx*sp*dt;gc.y+=fy*sp*dt;}
            if(k[SDL_SCANCODE_S]){gc.x-=fx*sp*dt;gc.y-=fy*sp*dt;}
            if(k[SDL_SCANCODE_D]){gc.x+=rx*sp*dt;gc.y+=ry*sp*dt;}
            if(k[SDL_SCANCODE_A]){gc.x-=rx*sp*dt;gc.y-=ry*sp*dt;}
            if(k[SDL_SCANCODE_SPACE])gc.z+=sp*dt;
            if(k[SDL_SCANCODE_LCTRL])gc.z-=sp*dt;
        } else {
        float sp=220.0f*(p.crouch?0.45f:1.0f);
        float fx=std::cos(p.yaw),fy=std::sin(p.yaw),rx=-fy,ry=fx;
        if(k[SDL_SCANCODE_W]){p.x+=fx*sp*dt;p.y+=fy*sp*dt;}
        if(k[SDL_SCANCODE_S]){p.x-=fx*sp*dt;p.y-=fy*sp*dt;}
        if(k[SDL_SCANCODE_D]){p.x+=rx*sp*dt;p.y+=ry*sp*dt;}
        if(k[SDL_SCANCODE_A]){p.x-=rx*sp*dt;p.y-=ry*sp*dt;}
        }
        p.crouch=k[SDL_SCANCODE_LCTRL]||k[SDL_SCANCODE_RCTRL];
        // The ocean is impassable: keep the player west of the local coast.
        {
            float limit = bp_coast_at(p.y, 20240501, 0.0f, 0.0f) - 16.0f;
            if (p.x > limit) p.x = limit;
        }
        if(k[SDL_SCANCODE_SPACE]&&!jumpLatch&&p.z<=0.01f){p.vz=190.0f;jumpLatch=true;}
        if(!k[SDL_SCANCODE_SPACE])jumpLatch=false;
        p.vz-=520.0f*dt;p.z+=p.vz*dt;if(p.z<0){p.z=0;p.vz=0;}
        SDL_SetRenderDrawColor(ren,92,132,172,255);SDL_RenderClear(ren);
        if(ghost){
            bp_draw_ground(ren, world, atlas, gc.x, gc.y, gc.yaw, gc.pitch,
                           gc.z, W, H, 28);
            debug_hand_cube(ren, gc, W, H, p.x + 240.0f, p.y, 80.0f);
        } else {
            bp_draw_ground(ren, world, atlas, p.x, p.y, p.yaw, p.pitch,
                           p.z + (p.crouch ? 38.0f : 56.0f), W, H, 28);
            if(!inventory) draw_hand3d(ren,W,H,hand,axe,0.0f);
        }
        // C++ HUD: crosshair, bars, scrollable hotbar.
        if(!inventory){
            SDL_SetRenderDrawColor(ren,238,238,238,255);
            SDL_RenderDrawLine(ren,W/2-10,H/2,W/2-4,H/2);SDL_RenderDrawLine(ren,W/2+4,H/2,W/2+10,H/2);
            SDL_RenderDrawLine(ren,W/2,H/2-10,W/2,H/2-4);SDL_RenderDrawLine(ren,W/2,H/2+4,W/2,H/2+10);
            SDL_Rect bar{W/2-105,H-64,210,8};SDL_SetRenderDrawColor(ren,22,22,26,255);SDL_RenderFillRect(ren,&bar);
            bar.w=150;SDL_SetRenderDrawColor(ren,86,156,214,255);SDL_RenderFillRect(ren,&bar);
            bar={W/2-105,H-52,210,8};SDL_SetRenderDrawColor(ren,22,22,26,255);SDL_RenderFillRect(ren,&bar);
            bar.w=170;SDL_SetRenderDrawColor(ren,214,138,60,255);SDL_RenderFillRect(ren,&bar);
            int n=8,slot=58,pad=8,panelW=n*slot+(n+1)*pad;int x0=(W-panelW)/2,y0=H-slot-16;
            SDL_Rect panel{x0,y0,panelW,slot+2*pad};SDL_SetRenderDrawColor(ren,28,28,34,255);SDL_RenderFillRect(ren,&panel);
            for(int i=0;i<n;i++){SDL_Rect s{x0+pad+i*(slot+pad),y0+pad,slot,slot};
                SDL_SetRenderDrawColor(ren,i==selected?74:38,i==selected?66:38,i==selected?52:42,255);SDL_RenderFillRect(ren,&s);
                SDL_SetRenderDrawColor(ren,i==selected?214:74,i==selected?176:70,i==selected?92:62,255);SDL_RenderDrawRect(ren,&s);}
        } else {
            SDL_SetRenderDrawColor(ren,15,15,20,235);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(ren,&full);
            SDL_Rect panel{W/2-420,H/2-260,840,520};SDL_SetRenderDrawColor(ren,30,30,38,255);SDL_RenderFillRect(ren,&panel);
            SDL_SetRenderDrawColor(ren,170,140,84,255);SDL_RenderDrawRect(ren,&panel);
            SDL_Rect card{panel.x+24,panel.y+24,260,472};SDL_SetRenderDrawColor(ren,40,38,46,255);SDL_RenderFillRect(ren,&card);
            SDL_SetRenderDrawColor(ren,214,176,92,255);SDL_RenderDrawRect(ren,&card);
            SDL_Rect face{card.x+70,card.y+36,120,120};SDL_SetRenderDrawColor(ren,196,144,104,255);SDL_RenderFillRect(ren,&face);
            SDL_Rect eyes1{face.x+28,face.y+38,16,8},eyes2{face.x+76,face.y+38,16,8};SDL_SetRenderDrawColor(ren,30,24,20,255);SDL_RenderFillRect(ren,&eyes1);SDL_RenderFillRect(ren,&eyes2);
            SDL_Rect mouth{face.x+36,face.y+78,48,6};SDL_SetRenderDrawColor(ren,120,60,52,255);SDL_RenderFillRect(ren,&mouth);
            for(int i=0;i<4;i++){SDL_Rect st{card.x+28,card.y+190+i*58,204,36};SDL_SetRenderDrawColor(ren,56,52,62,255);SDL_RenderFillRect(ren,&st);SDL_SetRenderDrawColor(ren,120,170,220,255);SDL_Rect fill=st;fill.w=80+i*24;SDL_RenderFillRect(ren,&fill);}
            int gx=panel.x+320,gy=panel.y+40;for(int i=0;i<24;i++){SDL_Rect s{gx+(i%8)*62,gy+(i/8)*62,54,54};SDL_SetRenderDrawColor(ren,56,54,62,255);SDL_RenderFillRect(ren,&s);SDL_SetRenderDrawColor(ren,110,98,76,255);SDL_RenderDrawRect(ren,&s);}
            SDL_SetRenderDrawColor(ren,214,176,92,255);SDL_Rect sel{gx+((selected%8)*62)-4,gy+((selected/8)*62)-4,62,62};SDL_RenderDrawRect(ren,&sel);
            for(int i=0;i<24;i++){int v=inv[i%8];SDL_Rect ic{gx+(i%8)*62+12,gy+(i/8)*62+12,30,30};SDL_SetRenderDrawColor(ren,80+v*18,110+v*10,60+v*14,255);SDL_RenderFillRect(ren,&ic);}
            SDL_Rect hint{panel.x+320,panel.y+430,430,30};SDL_SetRenderDrawColor(ren,20,20,25,255);SDL_RenderFillRect(ren,&hint);
        }
        SDL_RenderPresent(ren);
        SDL_Delay(1);
    }
    if(hand)SDL_DestroyTexture(hand);
    SDL_DestroyRenderer(ren);SDL_DestroyWindow(win);SDL_Quit();return 0;
}
