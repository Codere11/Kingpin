// BlockProject standalone C++ first-person app: terrain, controls, jump,
// crouch, C++ HUD and a textured block hand.  No Python in the frame.
#include <SDL2/SDL.h>
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <vector>
#include <fstream>
#include <string>
#include <map>
#include <array>
#include <cstdlib>
#include <random>
#include <ctime>
#include <cstdint>
#include <unistd.h>
#include <filesystem>
#include "saveio.hpp"
#include "quality.hpp"
#include "world.hpp"
#include "atlas.hpp"
#include "ground_backend.hpp"
#include "biomes.hpp"
#include "hand.hpp"
#include "trees.hpp"
#include "stones.hpp"
#include "clays.hpp"
#include "stone_clumps.hpp"
#include "blocks.hpp"
#include "plants.hpp"
#include "workbench.hpp"
#include "chest.hpp"
#include "settlements.hpp"
#include "npc.hpp"
#include "weapons.hpp"
#include "ship.hpp"
#include "horse.hpp"
#include "pigeon.hpp"
#include "delivery.hpp"
#include "farming.hpp"
#include "map.hpp"
#include "held_items_assets.hpp"

static const int W=1280,H=720,BLOCK=32;
static uint32_t g_world_seed=20240501u;
static const float PITCH_LIMIT=1.5707963f; // +/- 90 degrees: full vertical look
static const float AXE_CD_LO=2.00f, AXE_CD_HI=0.10f, SWING_ANIM=0.32f;
static const float SKILL_BAND=0.125f;
static const float LEVEL_RATES[5]={0.30f,0.25f,0.20f,0.15f,0.10f};
static float axe_cooldown(float axe){
    axe=std::clamp(axe,0.0f,1.0f);
    return AXE_CD_LO+(AXE_CD_HI-AXE_CD_LO)*axe; // Python Skills.axe_cooldown()
}
static int skill_level(float value,float lo,float hi,int bands){
    return std::clamp((int)((value-lo)/(hi-lo)*(float)bands),0,bands);
}

struct Player { float x=0,y=0,z=0,vz=0; float yaw=0,pitch=-0.12f; bool crouch=false;
    float health=100.0f, max_health=100.0f, hunger=100.0f, max_hunger=100.0f;
    float hurt_flash=0.0f, stamina=30.0f, max_stamina=30.0f;
    float swing_cd=0.0f, swing_anim=0.0f;
    float axe_skill=0.0f, farming_skill=0.0f;
    float movement_skill=0.0f, research_skill=1.0f, smithing_skill=0.0f; };
static void gain_axe(Player &p){
    // Python Skills.gain_axe(): the level under the player's feet sets the
    // learning rate.  Levels 0..4 are fast; level 5 and above use TAIL_RATE.
    int lvl=(int)(p.axe_skill/SKILL_BAND);
    float rate=(lvl<5)?LEVEL_RATES[lvl]:0.01f;
    // Python's per-level curve, slowed deliberately: the native shell has
    // far fewer actions than a full Python day, so 0.30 per swing reached the
    // top of the axe tree almost immediately.
    p.axe_skill=std::min(1.0f,p.axe_skill+rate*0.20f);
}
static const char* item_name(int id){
    if(const char*wn=wood_item_name(id))return wn;
    if(const char*sn=stone_item_name(id))return sn;
    if(const char*cn=clay_item_name(id))return cn;
    if(id==ITEM_PICKAXE)return "PICKAXE";
    switch(id){
        case ITEM_AXE:return "AXE"; case ITEM_WOOD:return "WOOD"; case ITEM_IRONWOOD:return "IRON";
        case ITEM_TROPICAL_WOOD:return "TROPICAL"; case ITEM_BANANAS:return "BANANAS"; case ITEM_COCOA:return "COCOA";
        case ITEM_TOBACCO:return "TOBACCO"; case ITEM_BREAD:return "BREAD"; case ITEM_SEED_BAG:return "TOBACCO SEEDS";
        case ITEM_BERRY_SEED:return "BERRY SEEDS"; case ITEM_MUSHROOM_SPORE:return "MUSHROOM SPORES";
        case ITEM_CACTUS_SEED:return "CACTUS SEEDS"; case ITEM_AGAVE_SEED:return "AGAVE SEEDS";
        case ITEM_COTTON:return "COTTON"; case ITEM_COTTON_SEED:return "COTTON SEEDS";
        case ITEM_CHILI:return "CHILI"; case ITEM_CHILI_SEED:return "CHILI SEEDS";
        case ITEM_HARDBERRIES:return "HARDBERRIES"; case ITEM_HARDBERRY_SEED:return "HARDBERRY SEEDS";
        case ITEM_PIPELEAF:return "PIPELEAF"; case ITEM_PIPELEAF_SEED:return "PIPELEAF SEEDS";
        case ITEM_BANANA_SEED:return "BANANA SEEDS"; case ITEM_COCOA_SEED:return "COCOA SEEDS";
        case ITEM_HONEYFLOWER_SEED:return "HONEYFLOWER SEEDS"; case ITEM_HIGHFLOWER:return "HIGHFLOWER";
        case ITEM_HIGHFLOWER_SEED:return "HIGHFLOWER SEEDS"; case ITEM_HONEYCOMB:return "HONEYCOMB";
        case ITEM_RAW_HONEY:return "RAW HONEY"; case ITEM_BERRIES:return "BERRIES";
        case ITEM_CACTUS_FRUIT:return "CACTUS FRUIT"; case ITEM_RED_MUSHROOM:return "RED MUSHROOM";
        case ITEM_AGAVE:return "AGAVE"; case ITEM_WHEAT_SEED:return "WHEAT SEEDS";
        case ITEM_ROSE:return "ROSE"; case ITEM_TULIP:return "TULIP"; case ITEM_VIOLET:return "VIOLET";
        case ITEM_DAISY:return "DAISY"; case ITEM_POPPY:return "POPPY";
        case ITEM_WORKBENCH:return "WORKBENCH"; case ITEM_WHEAT:return "WHEAT";
        case ITEM_CAMPFIRE:return "CAMPFIRE"; case ITEM_ARTISAN_TABLE:return "ARTISAN TABLE";
        case ITEM_BREWER_TABLE:return "BREWER TABLE"; case ITEM_CHEST:return "CHEST"; case ITEM_SHOVEL:return "SHOVEL"; case ITEM_BEDROLL:return "BEDROLL"; case ITEM_MUSKET:return "MUSKET"; case ITEM_DOUBLE_SHOT:return "DOUBLE-SHOT"; case ITEM_RIFLE:return "RIFLE"; case ITEM_BOW:return "BOW"; case ITEM_ARROW:return "ARROWS"; case ITEM_AMMO:return "AMMO"; case ITEM_JOBS_POST:return "JOBS POST"; case ITEM_CIGAR:return "CIGAR"; case ITEM_DRIED_MUSHROOM:return "DRIED MUSHROOM"; case ITEM_CRUSHED_PIPELEAF:return "CRUSHED PIPELEAF"; case ITEM_CHOCOLATE:return "CHOCOLATE"; case ITEM_HIGHFLOWER_JOINT:return "HIGHFLOWER JOINT"; case ITEM_BEER:return "BEER"; case ITEM_LIQUEUR:return "LIQUEUR"; case ITEM_MEZCAL:return "MEZCAL"; case ITEM_STEELKA:return "STEELKA"; case ITEM_BANANA_LIQUEUR:return "BANANA LIQUEUR"; case ITEM_MEAD:return "MEAD"; case ITEM_COIN:return "COIN"; case ITEM_HITCHING_POST:return "HITCHING POST"; case ITEM_PIGEON_COOP:return "PIGEON COOP"; case ITEM_BLACKBERRY:return "BLACKBERRY"; case ITEM_BLACK_RESIN:return "BLACK RESIN"; case ITEM_BLACKWOOD:return "BLACKWOOD"; case ITEM_BOOM_BERRY:return "BOOM BERRY"; case ITEM_POMEGRENADE:return "POMEGRENADE"; case ITEM_REDWOOD:return "REDWOOD"; case ITEM_BOOM_BERRY_SEED:return "BOOM BERRY SEEDS"; case ITEM_POMEGRENADE_SEED:return "POMEGRENADE SEEDS"; case ITEM_BLACK_DUST:return "BLACK DUST"; case ITEM_BOOM_DUST:return "BOOM DUST"; case ITEM_GUNPOWDER:return "GUNPOWDER"; case ITEM_BLACKBERRY_LIQUEUR:return "BLACKBERRY LIQUEUR"; case ITEM_BOOM_LIQUEUR:return "BOOM LIQUEUR"; case ITEM_BLACKBERRY_SEED:return "BLACKBERRY SEEDS"; case ITEM_BLACK_RESIN_SEED:return "BLACK RESIN SEEDS"; case ITEM_CHILI_BEER:return "CHILI BEER"; case ITEM_CHILI_MEZCAL:return "CHILI MEZCAL"; case ITEM_STEEL_ALE:return "STEEL ALE"; case ITEM_STEELWORM:return "STEELWORM"; case ITEM_BANANALE:return "BANANALE"; case ITEM_BRAGGOT:return "BRAGGOT"; case ITEM_CHOCOLATE_STOUT:return "CHOCOLATE STOUT"; case ITEM_BANANA_BREAD:return "BANANA BREAD"; case ITEM_HONEY_TOAST:return "HONEY TOAST"; case ITEM_BERRY_TART:return "BERRY TART"; case ITEM_MEAT_PIE:return "MEAT PIE"; case ITEM_CHILI_CHOCOLATE:return "CHILI CHOCOLATE"; case ITEM_HONEY_CIGAR:return "HONEY CIGAR"; case ITEM_HIGHFLOWER_TEA:return "HIGHFLOWER TEA"; case ITEM_MELOMEL:return "MELOMEL"; case ITEM_CACTUS_MEAD:return "CACTUS MEAD"; case ITEM_BLOSSOMWOOD:return "BLOSSOMWOOD"; case ITEM_LILACWOOD:return "LILACWOOD"; case ITEM_GOLDENWOOD:return "GOLDENWOOD"; case ITEM_TEALWOOD:return "TEALWOOD";
        default:return "HAND";
    }
}

static int field_crop_item(int k){static const int a[22]={8,7,29,31,30,32,14,16,18,20,5,6,0,0,0,0,25,28,84,85,89,90};return k>=0&&k<22?a[k]:0;}
static const char* field_crop_name(int k){static const char*n[22]={"WHEAT","TOBACCO","BERRIES","MUSHROOM","CACTUS","AGAVE","COTTON","CHILI","HARDBERRY","PIPELEAF","BANANA","COCOA","","","","","HIGHFLOWER","HONEYFLOWER","BLACKBERRY","BLACK RESIN","BOOM BERRY","POMEGRENADE"};return k>=0&&k<22?n[k]:"?";}
static int seed_kind(int id){
    switch(id){
        case ITEM_SEED_BAG:return 1; case ITEM_WHEAT_SEED:return 0; case ITEM_BERRY_SEED:return 2;
        case ITEM_MUSHROOM_SPORE:return 3; case ITEM_CACTUS_SEED:return 4; case ITEM_AGAVE_SEED:return 5;
        case ITEM_COTTON_SEED:return 6; case ITEM_CHILI_SEED:return 7; case ITEM_HARDBERRY_SEED:return 8;
        case ITEM_PIPELEAF_SEED:return 9; case ITEM_BANANA_SEED:return 10; case ITEM_COCOA_SEED:return 11;
        case ITEM_HONEYFLOWER_SEED:return 17; case ITEM_HIGHFLOWER_SEED:return 16;
        case ITEM_BLACKBERRY_SEED:return 18; case ITEM_BLACK_RESIN_SEED:return 19;
        case ITEM_BOOM_BERRY_SEED:return 20; case ITEM_POMEGRENADE_SEED:return 21;
        default:return -1;
    }
}
static bool biome_allows_crop(int kind,int tx,int ty){
    GroundSample gs;bp_ground_sample(tx*32+16,ty*32+16,(int)g_world_seed,0,0,0,&gs);int b=gs.biome;
    if(kind==8||kind==9)return b==9;
    if(kind==10||kind==11)return b==10;
    if(kind==4||kind==5)return b==6;
    if(kind==2||kind==3)return b==0;
    if(kind==17||kind==16)return b==11;
    if(kind==18||kind==19)return b==12;
    if(kind==20||kind==21)return b==13;
    if(b==14||b==15||b==16)return false;
    if(kind==6)return b==7;
    if(kind==7)return b==7||b==4||b==3;
    return kind==0||kind==1;
}
static bool is_food_item(int id){
    // Python economy.FOOD items that exist in this native inventory.
    return id==ITEM_BREAD||id==ITEM_BERRIES||id==ITEM_CACTUS_FRUIT||id==ITEM_BLACKBERRY||id==ITEM_BOOM_BERRY||
           id==ITEM_HARDBERRIES||id==ITEM_BANANAS||id==ITEM_RAW_HONEY;
}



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
    SDL_Texture*t=SDL_CreateTextureFromSurface(r,s); SDL_FreeSurface(s);
    if(t){SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND);
#if SDL_VERSION_ATLEAST(2,0,12)
        SDL_SetTextureScaleMode(t,SDL_ScaleModeNearest);
#endif
    }
    return t;
}
static IconMask load_icon_mask(const char*path){
    IconMask m;
    SDL_Surface*raw=SDL_LoadBMP(path);if(!raw)return m;
    SDL_Surface*s=SDL_ConvertSurfaceFormat(raw,SDL_PIXELFORMAT_RGBA32,0);SDL_FreeSurface(raw);
    if(!s)return m;m.w=s->w;m.h=s->h;m.alpha.assign(m.w*m.h,0);
    for(int y=0;y<m.h;y++)for(int x=0;x<m.w;x++){
        Uint8 r,g,b,a;Uint32 c=((Uint32*)((Uint8*)s->pixels+y*s->pitch))[x];SDL_GetRGBA(c,s->format,&r,&g,&b,&a);
        m.alpha[y*m.w+x]=a;
    }
    SDL_FreeSurface(s);return m;
}
static void sort_scene_depth(std::vector<SceneTri>&v){
    if(v.size()<256){std::sort(v.begin(),v.end(),[](const SceneTri&a,const SceneTri&b){return a.d>b.d;});return;}
    float mn=v[0].d,mx=v[0].d;for(auto&t:v){if(t.d<mn)mn=t.d;if(t.d>mx)mx=t.d;}
    const int B=512;std::vector<int> count(B+1,0);
    float range=std::max(1e-5f,mx-mn);
    for(auto&t:v){int k=(int)((mx-t.d)/range*B);if(k<0)k=0;if(k>=B)k=B-1;count[k+1]++;}
    for(int i=0;i<B;i++)count[i+1]+=count[i];
    std::vector<SceneTri> out(v.size());
    for(auto&t:v){int k=(int)((mx-t.d)/range*B);if(k<0)k=0;if(k>=B)k=B-1;out[count[k]++]=t;}
    v.swap(out);
}
static SDL_Texture* item_icon_tex(SDL_Renderer*r,int id){
    static std::map<int,SDL_Texture*> cache;
    auto it=cache.find(id);
    if(it!=cache.end())return it->second;
    char path[96];std::snprintf(path,sizeof(path),"item_icons/%d.bmp",id);
    SDL_Texture*t=load(r,path);cache[id]=t;return t;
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

static bool is_tilted_held(int id){
    return id==ITEM_TOBACCO||id==ITEM_BREAD||id==ITEM_SEED_BAG||
           id==ITEM_WHEAT_SEED||id==ITEM_WHEAT||id==ITEM_AGAVE||id==ITEM_CACTUS_FRUIT||
           id==ITEM_BERRY_SEED||id==ITEM_MUSHROOM_SPORE||id==ITEM_CACTUS_SEED||
           id==ITEM_AGAVE_SEED||id==ITEM_COTTON_SEED||id==ITEM_CHILI_SEED||
           id==ITEM_HARDBERRY_SEED||id==ITEM_PIPELEAF_SEED||id==ITEM_BANANA_SEED||
           id==ITEM_COCOA_SEED||id==ITEM_HONEYFLOWER_SEED||id==ITEM_HIGHFLOWER_SEED||
           id==ITEM_AMMO||id==ITEM_ARROW||id==ITEM_COIN||id>=ITEM_CIGAR;
}
static void draw_tilted_icon(SDL_Renderer*r,int W,int H,int id){
    SDL_Texture*t=item_icon_tex(r,id);
    if(!t)return;
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    float cx=W*0.66f,cy=H*0.69f;
    // A deliberately skewed hand-space card: the exact 2D icon, not a redraw.
    float x0=cx-86, y0=cy-92;
    float x1=cx+78, y1=cy-112;
    float x2=cx+104,y2=cy+84;
    float x3=cx-60, y3=cy+104;
    // Exact image only: the tilt supplies the 3D feel.  No backing card,
    // rectangle, border or hand-drawn outline.
    hquadtex(r,t,x0,y0,x1,y1,x2,y2,x3,y3);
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
static void draw_axe_view(SDL_Renderer*r,int W,int H,SDL_Texture*hand,SDL_Texture*axe,float swing){
    (void)hand;(void)axe;
    // One-stick handle and one connected steel axe head, extruded into 3D.
    float w=W,h=H;
    float focal=std::min(w,h)/(2.0f*std::tan(78.0f*3.14159265f/360.0f));
    float basex=0.90f, basey=-0.35f, basez=0.85f, yaw=0.50f;
    float ca=std::cos(yaw), sa=std::sin(yaw);
    auto P3=[&](float px,float py,float pz,float &ox,float &oy,float &d){
        float lx=px/64.0f-0.5f, ly=1.0f-py/48.0f, lz=pz/64.0f;
        float x=basex+lx*ca+lz*sa, z=basez-lx*sa+lz*ca, y=basey+ly;
        d=z; ox=w*0.5f+focal*x/z; oy=h*0.5f-focal*y/z;
        if(swing>0.001f){
            // swing pivots around the lower-right grip
            float pivx=w*0.72f,pivy=h*0.86f;
            float ang=-1.45f*std::sin(swing*3.14159265f);
            float ca2=std::cos(ang),sa2=std::sin(ang);
            float dx2=ox-pivx,dy2=oy-pivy;
            ox=pivx+dx2*ca2-dy2*sa2;oy=pivy+dx2*sa2+dy2*ca2;
        }
    };
    auto prism=[&](const float*xy,int n,float depth,Uint8 fr,Uint8 fg,Uint8 fb,
                   Uint8 sr,Uint8 sg,Uint8 sb){
        // front/back faces
        for(int side=0;side<2;side++){
            float z=side?depth:-depth; Uint8 cr=side?fr:fr*75/100,cg=side?fg:fg*75/100,cb=side?fb:fb*75/100;
            for(int i=1;i<n-1;i++){
                float p0[2],p1[2],p2[2],d;
                P3(xy[0],xy[1],z,p0[0],p0[1],d);P3(xy[2*i],xy[2*i+1],z,p1[0],p1[1],d);P3(xy[2*i+2],xy[2*i+3],z,p2[0],p2[1],d);
                hquad(r,p0[0],p0[1],p1[0],p1[1],p2[0],p2[1],p2[0],p2[1],cr,cg,cb);
            }
        }
        // sides
        for(int i=0;i<n;i++){
            int j=(i+1)%n;
            float a[2],b[2],c[2],d[2],dd;
            P3(xy[2*i],xy[2*i+1],-depth,a[0],a[1],dd);P3(xy[2*j],xy[2*j+1],-depth,b[0],b[1],dd);
            P3(xy[2*j],xy[2*j+1],depth,c[0],c[1],dd);P3(xy[2*i],xy[2*i+1],depth,d[0],d[1],dd);
            hquad(r,a[0],a[1],b[0],b[1],c[0],c[1],d[0],d[1],sr,sg,sb);
        }
    };
    // Handle: one extruded stick from texture (47,91) to (27,26).
    float ax=47,ay=91,bx=27,by=26,dx=bx-ax,dy=by-ay,len=std::sqrt(dx*dx+dy*dy);
    float nx=-dy/len*5.0f, ny=dx/len*5.0f;
    float stick[]={ax+nx,ay+ny,bx+nx,by+ny,bx-nx,by-ny,ax-nx,ay-ny};
    prism(stick,4,5.0f,122,82,44,62,40,24);
    // Steel head: one connected silhouette with eye, blade and cutting edge.
    float steel[]={
        23,10, 13,13, 5,22, 7,33, 17,35, 27,31,
        35,27, 35,18, 29,16, 25,20, 20,18
    };
    prism(steel,11,7.0f,236,240,244,120,128,138);
    // Bright cutting edge, still part of the same head silhouette.
    float edge[]={17,14, 8,22, 10,31, 17,32};
    prism(edge,4,7.5f,255,255,255,190,198,208);
}



static void draw_weapon_view(SDL_Renderer*r,int W,int H,SDL_Texture*tex,int id,const WeaponState&ws){
    if(!tex)return;
    int frame=0;
    if(id==ITEM_BOW){
        frame=(int)std::floor(std::clamp(ws.bow_charge/1.1f,0.0f,0.999f)*6.0f);
        if(frame>5)frame=5;
    } else {
        bool recoil=ws.gun_cd>0.05f;
        if(ws.aim_t>0.66f)frame=recoil?3:2;
        else if(ws.aim_t>0.33f)frame=1;
        else frame=recoil?4:0;
    }
    SDL_Rect src{frame*400,0,400,225},dst{0,0,W,H};
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    SDL_RenderCopy(r,tex,&src,&dst);
}
static void draw_shovel_view(SDL_Renderer*r,int W,int H,float swing){
    // Same 3D hand-space footprint and swing pivot as the axe, with a long
    // wooden handle and a broad steel spade blade.
    float w=W,h=H;
    float focal=std::min(w,h)/(2.0f*std::tan(78.0f*3.14159265f/360.0f));
    float basex=0.90f,basey=-0.35f,basez=0.85f,yaw=0.50f;
    float ca=std::cos(yaw),sa=std::sin(yaw);
    auto P3=[&](float px,float py,float pz,float &ox,float &oy,float &d){
        float lx=px/64.0f-0.5f, ly=1.0f-py/48.0f, lz=pz/64.0f;
        float x=basex+lx*ca+lz*sa,z=basez-lx*sa+lz*ca,y=basey+ly;d=z;
        ox=w*.5f+focal*x/z;oy=h*.5f-focal*y/z;
        if(swing>0.001f){
            float pivx=w*.72f,pivy=h*.86f;
            float ang=-1.45f*std::sin(swing*3.14159265f);
            float c2=std::cos(ang),s2=std::sin(ang);
            float dx=ox-pivx,dy=oy-pivy;
            ox=pivx+dx*c2-dy*s2;oy=pivy+dx*s2+dy*c2;
        }
    };
    auto prism=[&](const float*xy,int n,float depth,Uint8 fr,Uint8 fg,Uint8 fb,Uint8 sr,Uint8 sg,Uint8 sb){
        for(int side=0;side<2;side++){
            float z=side?depth:-depth;Uint8 cr=side?fr:fr*75/100,cg=side?fg:fg*75/100,cb=side?fb:fb*75/100;
            for(int i=1;i<n-1;i++){
                float a[2],b[2],c[2],d;P3(xy[0],xy[1],z,a[0],a[1],d);P3(xy[2*i],xy[2*i+1],z,b[0],b[1],d);P3(xy[2*i+2],xy[2*i+3],z,c[0],c[1],d);
                hquad(r,a[0],a[1],b[0],b[1],c[0],c[1],c[0],c[1],cr,cg,cb);
            }
        }
        for(int i=0;i<n;i++){int j=(i+1)%n;float a[2],b[2],c[2],d[2],dd;
            P3(xy[2*i],xy[2*i+1],-depth,a[0],a[1],dd);P3(xy[2*j],xy[2*j+1],-depth,b[0],b[1],dd);
            P3(xy[2*j],xy[2*j+1],depth,c[0],c[1],dd);P3(xy[2*i],xy[2*i+1],depth,d[0],d[1],dd);
            hquad(r,a[0],a[1],b[0],b[1],c[0],c[1],d[0],d[1],sr,sg,sb);}
    };
    float ax=48,ay=96,bx=27,by=17,dx=bx-ax,dy=by-ay,len=std::sqrt(dx*dx+dy*dy);
    float nx=-dy/len*5.5f,ny=dx/len*5.5f;
    float stick[]={ax+nx,ay+ny,bx+nx,by+ny,bx-nx,by-ny,ax-nx,ay-ny};
    prism(stick,4,5.5f,128,86,46,64,42,24);
    // Broad spade head with a socket and a bright cutting edge.
    float blade[]={ 24,7, 13,10, 5,18, 4,29, 9,36, 19,37, 29,32, 34,23, 34,15, 29,11 };
    prism(blade,10,7.0f,182,192,202,104,114,126);
    float edge[]={ 8,27, 9,34, 18,35, 27,31, 31,25 };
    prism(edge,5,7.4f,236,244,250,154,168,182);
    float socket[]={ 23,9, 19,13, 22,18, 27,17, 28,12 };
    prism(socket,5,7.8f,120,82,42,68,46,26);
}
static void draw_shovel_sprite(SDL_Renderer*r,int W,int H,SDL_Texture*tex,float swing){
    if(!tex)return;
    float sz=std::min(W,H)*0.58f;
    SDL_Rect dst{(int)(W*0.56f),(int)(H*0.34f),(int)sz,(int)sz};
    double angle=-16.0 - swing*34.0;
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    SDL_RenderCopyEx(r,tex,nullptr,&dst,angle,nullptr,SDL_FLIP_VERTICAL);
}
static void held_fruit_box(SDL_Renderer*r,int W,int H,float bx,float by,float bz,
                           float sx,float sy,float sz,Uint8 cr,Uint8 cg,Uint8 cb){
    float focal=620.0f,cx=W*0.64f,cy=H*0.70f;
    float yaw=-0.52f,pitch=-0.26f,roll=0.08f;
    float cyw=std::cos(yaw),syw=std::sin(yaw),cpt=std::cos(pitch),spt=std::sin(pitch),crl=std::cos(roll),srl=std::sin(roll);
    auto P=[&](float x,float y,float z,float&ox,float&oy,float&d){
        float x1=x*cyw+z*syw,z1=-x*syw+z*cyw;
        float y1=y*cpt-z1*spt,z2=y*spt+z1*cpt;
        float xr=x1*crl-y1*srl,yr=x1*srl+y1*crl;
        float zp=z2+480.0f;d=z2;ox=cx+focal*xr/zp;oy=cy+focal*yr/zp;
    };
    float p[8][2],pd[8];int k=0;
    for(int dz=0;dz<2;dz++)for(int dy=0;dy<2;dy++)for(int dx=0;dx<2;dx++)
        P(bx+(dx?sx/2:-sx/2),by+(dy?sy/2:-sy/2),bz+(dz?sz/2:-sz/2),p[k][0],p[k][1],pd[k]),k++;
    int faces[6][4]={{0,1,3,2},{4,5,7,6},{0,1,5,4},{2,3,7,6},{0,2,6,4},{1,3,7,5}};
    for(int i=0;i<5;i++)for(int j=i+1;j<6;j++){
        float di=(pd[faces[i][0]]+pd[faces[i][1]]+pd[faces[i][2]]+pd[faces[i][3]])*.25f;
        float dj=(pd[faces[j][0]]+pd[faces[j][1]]+pd[faces[j][2]]+pd[faces[j][3]])*.25f;
        if(dj>di)for(int q=0;q<4;q++)std::swap(faces[i][q],faces[j][q]);
    }
    for(int i=0;i<6;i++){int*q=faces[i];Uint8 rr=(i<2)?cr:cr*75/100,gg=(i<2)?cg:cg*75/100,bb=(i<2)?cb:cb*75/100;
        hquad(r,p[q[0]][0],p[q[0]][1],p[q[1]][0],p[q[1]][1],p[q[2]][0],p[q[2]][1],p[q[3]][0],p[q[3]][1],rr,gg,bb);}
}
static void draw_banana_item(SDL_Renderer*r,int W,int H){
    for(int b=0;b<3;b++){
        float bx=(b-1)*34.0f,by=34.0f;
        held_fruit_box(r,W,H,bx,by-14,0,8,44,8,88,126,58);
        for(int j=0;j<3;j++)
            held_fruit_box(r,W,H,bx+(j-1)*7.0f,by+j*24.0f,0,24,32,22,
                           j==2?252:240,j==2?220:202,j==2?72:54);
    }
}
static void draw_cocoa_item(SDL_Renderer*r,int W,int H){
    for(int b=0;b<3;b++){
        float bx=(b-1)*34.0f,by=(b%2)*8.0f;
        held_fruit_box(r,W,H,bx,by-10,0,8,30,8,84,102,58);
        held_fruit_box(r,W,H,bx,by+16,0,24,44,22,142,82,44);
        held_fruit_box(r,W,H,bx,by+16,0,13,28,24,166,102,54);
    }
}
static void draw_held_asset_item(SDL_Renderer*r,int W,int H,int id){
    const float S=4.0f;
    for(int i=0;i<HELD_ITEM_VOXEL_COUNT;i++){
        const HeldItemVoxel &v=HELD_ITEM_VOXELS[i];
        if(v.id!=id)continue;
        held_fruit_box(r,W,H,v.x*S,v.z*S,v.y*S,S,S,S,v.r,v.g,v.b);
    }
}
static bool has_held_asset(int id){
    return id==ITEM_TOBACCO||id==ITEM_BREAD||id==ITEM_SEED_BAG||
           id==ITEM_WHEAT_SEED||id==ITEM_WHEAT;
}
static void draw_held_crop_item(SDL_Renderer*r,int W,int H,int id){
    if(is_tilted_held(id)){draw_tilted_icon(r,W,H,id);return;}
    if(has_held_asset(id)){draw_held_asset_item(r,W,H,id);return;}
    auto B=[&](float x,float y,float z,float sx,float sy,float sz,Uint8 cr,Uint8 cg,Uint8 cb){
        held_fruit_box(r,W,H,x,y,z,sx,sy,sz,cr,cg,cb);
    };
    // Small, deliberately three-dimensional hand models for harvested items.
    switch(id){
        case ITEM_TOBACCO:
            // Cured tobacco bundle: brown leaves tied with a dark cord.
            B(0,-14,0,34,12,24,112,68,34);
            B(-15,6,0,20,58,18,148,94,46);
            B(15,5,0,20,58,18,172,112,58);
            B(0,12,0,30,8,22,84,50,28);
            B(0,24,0,12,6,12,224,166,92);
            B(0,-26,0,34,5,20,64,38,22);
            break;
        case ITEM_PIPELEAF:
            B(0,0,0,34,6,22,56,140,58);
            B(-14,10,0,20,85,16,92,184,76);
            B(14,10,0,20,85,16,44,120,52);
            B(0,14,0,16,6,20,176,238,132);
            break;
        case ITEM_HIGHFLOWER:
            B(0,-12,0,8,42,8,62,112,48);
            B(0,12,0,30,12,24,150,72,192);
            B(0,20,0,12,8,12,214,148,236);
            break;
        case ITEM_SHOVEL:
            B(0,-20,0,6,78,6,122,82,44);
            B(0,10,0,30,10,8,120,128,138);
            B(0,20,0,36,8,10,190,198,206);
            break;
        case ITEM_BEDROLL:
            B(0,0,0,46,6,58,118,78,44);
            B(0,6,0,40,4,50,244,242,236);
            B(0,9,0,26,3,34,228,226,220);
            B(-15,9,0,9,4,14,252,250,246);
            break;
        case ITEM_CHEST:
            B(0,0,0,44,26,28,126,84,46);
            B(0,18,0,44,5,28,190,132,72);
            B(0,0,0,6,30,30,92,58,32);
            B(-12,10,0,8,8,6,176,176,168);B(12,10,0,8,8,6,176,176,168);
            B(0,10,0,10,8,8,210,160,86);
            break;
        case ITEM_CAMPFIRE:
            B(0,-14,0,38,7,8,86,54,28);B(0,8,0,38,7,8,120,78,38);
            B(0,20,0,12,12,12,238,112,38);B(0,28,0,8,12,8,255,198,64);
            break;
        case ITEM_ARTISAN_TABLE:
            B(0,8,0,58,10,30,150,100,52);B(0,18,0,58,5,30,204,146,78);
            B(-24,-8,0,6,34,26,92,58,32);B(24,-8,0,6,34,26,92,58,32);
            B(-9,23,0,18,5,16,118,70,32);B(10,23,0,18,5,16,156,94,42);
            break;
        case ITEM_BREWER_TABLE:
            B(0,8,0,58,10,30,150,100,52);B(0,18,0,58,5,30,204,146,78);
            B(-24,-8,0,6,34,26,92,58,32);B(24,-8,0,6,34,26,92,58,32);
            B(0,24,0,30,18,22,126,82,44);B(0,36,0,34,4,24,190,198,206);
            break;
        case ITEM_WORKBENCH:
            B(0,8,0,58,10,30,150,100,52);
            B(0,18,0,58,5,30,204,146,78);
            B(-24,-8,0,6,34,26,92,58,32);B(24,-8,0,6,34,26,92,58,32);
            B(-24,-8,0,6,10,26,150,100,52);B(24,-8,0,6,10,26,150,100,52);
            B(0,-8,0,46,5,24,120,78,38);
            B(-12,22,0,10,10,10,120,128,138);B(10,22,0,10,10,10,190,198,206);
            break;
        case ITEM_BREAD:
            B(0,0,0,44,24,26,176,116,62);
            B(0,14,0,34,6,22,224,172,82);
            B(-10,18,0,5,4,22,84,48,22);B(10,18,0,5,4,22,84,48,22);
            break;
        case ITEM_SEED_BAG:
            B(0,0,0,30,36,24,224,208,172);
            B(0,20,0,18,8,18,112,68,34);
            B(0,28,0,8,12,8,64,112,48);
            break;
        case ITEM_COTTON:
            B(0,-14,0,14,34,14,64,112,52);
            B(-14,8,0,24,24,22,242,238,220);
            B(14,8,0,24,24,22,236,232,214);
            B(0,18,0,22,22,22,250,248,232);
            break;
        case ITEM_CHILI:
            B(0,-8,0,12,46,12,58,112,48);
            B(-14,10,0,18,30,16,204,42,34);
            B(14,10,0,18,30,16,228,64,44);
            break;
        case ITEM_HARDBERRIES: case ITEM_BERRIES:
            B(0,-14,0,10,38,10,64,116,52);
            B(-15,8,0,24,22,22,176,42,54);
            B(15,4,0,24,22,22,214,62,74);
            B(0,22,0,20,20,20,240,96,106);
            break;
        case ITEM_CACTUS_FRUIT:
            B(0,0,0,30,34,24,58,138,70);
            B(0,20,0,18,16,16,228,106,138);
            B(-10,10,0,4,4,4,242,238,220);B(10,6,0,4,4,4,242,238,220);
            break;
        case ITEM_RED_MUSHROOM:
            B(0,-10,0,14,30,14,224,208,172);
            B(0,14,0,38,14,28,174,42,42);
            B(-12,20,0,5,5,5,242,238,220);B(12,18,0,5,5,5,242,238,220);
            break;
        case ITEM_AGAVE:
            B(-16,0,0,34,8,20,66,138,72);
            B(16,0,0,34,8,20,92,168,86);
            B(0,10,0,24,8,18,132,204,96);
            break;
        case ITEM_HONEYCOMB:
            for(int i=0;i<3;i++)B((i-1)*14,(i%2)*10,0,18,18,20,238,184,48);
            break;
        case ITEM_RAW_HONEY:
            B(0,-2,0,34,34,26,232,170,42);
            B(0,18,0,38,7,28,255,222,112);
            B(0,-18,0,36,6,28,112,68,34);
            break;
        case ITEM_WHEAT_SEED:
            B(-14,0,0,12,12,12,224,176,54);B(14,0,0,12,12,12,204,152,42);B(0,10,0,12,12,12,248,212,92);
            break;
        case ITEM_BERRY_SEED: case ITEM_MUSHROOM_SPORE: case ITEM_CACTUS_SEED:
        case ITEM_AGAVE_SEED: case ITEM_COTTON_SEED: case ITEM_CHILI_SEED:
        case ITEM_HARDBERRY_SEED: case ITEM_PIPELEAF_SEED: case ITEM_BANANA_SEED:
        case ITEM_COCOA_SEED: case ITEM_HONEYFLOWER_SEED: case ITEM_HIGHFLOWER_SEED:
            for(int i=0;i<5;i++)B((i%3-1)*13,((i/3)*12-6),0,11,11,11,
                (i%2)?176:132,(i%2)?112:154,(i%2)?54:58);
            break;
        default: { // flowers
            B(0,-14,0,8,46,8,70,128,56);
            Uint8 cr=210,cg=70,cb=98;
            if(id==ITEM_TULIP){cr=228;cg=104;cb=140;} else if(id==ITEM_VIOLET){cr=142;cg=82;cb=190;}
            else if(id==ITEM_DAISY){cr=246;cg=238;cb=206;} else if(id==ITEM_POPPY){cr=218;cg=42;cb=38;}
            for(int i=0;i<4;i++)B((i-1.5f)*10,18,0,14,14,14,cr,cg,cb);
            B(0,18,0,10,10,10,250,238,160);
        }
    }
}
static void draw_held_item(SDL_Renderer*r,int W,int H,int id){
    if(id<=0||id==ITEM_AXE)return;
    if(id==ITEM_BANANAS){draw_banana_item(r,W,H);return;}
    if(id==ITEM_COCOA){draw_cocoa_item(r,W,H);return;}
    if(id==ITEM_BANANAS){
        float cx=W*0.64f,cy=H*0.70f;
        for(int b=0;b<3;b++){
            float bx=cx+(b-1)*28.0f, by=cy+
                18.0f;
            for(int j=0;j<3;j++){
                float x0=bx+j*22.0f,y0=by-j*15.0f,x1=bx+(j+1)*22.0f,y1=by-(j+1)*15.0f;
                float w=10.0f-j*2.0f;
                hquad(r,x0-w,y0,x0+w,y0,x1+w*0.7f,y1,x1-w*0.7f,y1,240,202,54);
                hquad(r,x0-w*0.4f,y0-3,x0+w*0.4f,y0-3,x1+w*0.3f,y1-3,x1-w*0.3f,y1-3,252,224,96);
            }
        }
        SDL_SetRenderDrawColor(r,88,126,58,255);
        SDL_RenderDrawLine(r,(int)cx-30,(int)cy+58,(int)cx+30,(int)cy+22);
        return;
    }
    if(id>=ITEM_TOBACCO && !is_wood_item(id) && !is_stone_item(id) && !is_clay_item(id)){
        draw_held_crop_item(r,W,H,id);
        return;
    }
    if(id==ITEM_COCOA){
        float cx=W*0.64f,cy=H*0.71f;
        for(int b=0;b<3;b++){
            float x=cx+(b-1)*34.0f,y=cy+(b%2)*12.0f;
            float w=18.0f,h=34.0f;
            hquad(r,x-w,y-h,x+w,y-h,x+w*0.7f,y+h,x-w*0.7f,y+h,142,82,44);
            hquad(r,x-w*0.7f,y-h+4,x+w*0.7f,y-h+4,x+w*0.4f,y+h-4,x-w*0.4f,y+h-4,166,102,54);
        }
        SDL_SetRenderDrawColor(r,82,52,30,255);
        SDL_RenderDrawLine(r,(int)cx-40,(int)cy-36,(int)cx+40,(int)cy-36);
        return;
    }
    static std::map<int,SDL_Texture*> cache;
    SDL_Texture *tx=nullptr;
    auto it=cache.find(id);
    if(it==cache.end()){tx=bp_make_item_texture(r,id);cache[id]=tx;}
    else tx=it->second;
    if(!tx)return;
    // Equal-sided textured cube, held around the axe's lower-right position.
    float cx=W*0.68f, cy=H*0.73f, focal=620.0f;
    float yaw=-0.52f, pitch=-0.26f, roll=0.08f;
    float cyw=std::cos(yaw),syw=std::sin(yaw),cpt=std::cos(pitch),spt=std::sin(pitch),crl=std::cos(roll),srl=std::sin(roll);
    auto P=[&](float x,float y,float z,float&ox,float&oy,float&d,float*cam){
        float x1=x*cyw+z*syw, z1=-x*syw+z*cyw;
        float y1=y*cpt-z1*spt, z2=y*spt+z1*cpt;
        float xr=x1*crl-y1*srl, yr=x1*srl+y1*crl;
        float zp=z2+480.0f; d=z2;
        cam[0]=xr;cam[1]=yr;cam[2]=z2;
        ox=cx+focal*xr/zp; oy=cy+focal*yr/zp;
    };
    float S=96.0f;
    float p[8][2],pd[8],C[8][3]; int k=0;
    for(int dz=0;dz<2;dz++)for(int dy=0;dy<2;dy++)for(int dx=0;dx<2;dx++)
        P(dx?S/2:-S/2,dy?S/2:-S/2,dz?S/2:-S/2,p[k][0],p[k][1],pd[k],C[k]),k++;
    int faces[6][4]={{0,1,3,2},{4,5,7,6},{0,1,5,4},{2,3,7,6},{0,2,6,4},{1,3,7,5}};
    for(int i=0;i<5;i++)for(int j=i+1;j<6;j++){
        float di=(pd[faces[i][0]]+pd[faces[i][1]]+pd[faces[i][2]]+pd[faces[i][3]])*.25f;
        float dj=(pd[faces[j][0]]+pd[faces[j][1]]+pd[faces[j][2]]+pd[faces[j][3]])*.25f;
        if(dj>di)for(int q=0;q<4;q++)std::swap(faces[i][q],faces[j][q]);
    }
    for(int i=0;i<6;i++){int*q=faces[i];hquadtex(r,tx,p[q[0]][0],p[q[0]][1],p[q[1]][0],p[q[1]][1],p[q[2]][0],p[q[2]][1],p[q[3]][0],p[q[3]][1]);}
    // Outline only edges belonging to a camera-facing face; back-facing
    // edges are hidden by the cube and must not show through.
    int base[6][4]={{0,1,3,2},{4,5,7,6},{0,1,5,4},{2,3,7,6},{0,2,6,4},{1,3,7,5}};
    bool vis[6]={};
    for(int i=0;i<6;i++){
        float* a=C[base[i][0]],*b=C[base[i][1]],*c=C[base[i][2]];
        float ux=b[0]-a[0],uy=b[1]-a[1],uz=b[2]-a[2];
        float vx=c[0]-a[0],vy=c[1]-a[1],vz=c[2]-a[2];
        float nx=uy*vz-uz*vy, ny=uz*vx-ux*vz, nz=ux*vy-uy*vx;
        float mx=(a[0]+b[0]+c[0])/3,my=(a[1]+b[1]+c[1])/3,mz=(a[2]+b[2]+c[2])/3;
        vis[i]=(nx*mx+ny*my+nz*mz)<0.0f;
    }
    int edges[12][2]={{0,1},{1,3},{3,2},{2,0},{4,5},{5,7},{7,6},{6,4},{0,4},{1,5},{2,6},{3,7}};
    SDL_SetRenderDrawColor(r,18,14,10,255);
    for(int e=0;e<12;e++){
        bool draw=false;
        for(int f=0;f<6&&!draw;f++)if(vis[f])
            for(int q=0;q<4;q++)if((base[f][q]==edges[e][0]&&base[f][(q+1)%4]==edges[e][1])||(base[f][q]==edges[e][1]&&base[f][(q+1)%4]==edges[e][0]))draw=true;
        if(draw)SDL_RenderDrawLine(r,(int)p[edges[e][0]][0],(int)p[edges[e][0]][1],(int)p[edges[e][1]][0],(int)p[edges[e][1]][1]);
    }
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


static void draw_hand_view(SDL_Renderer*r,int W,int H,SDL_Texture*skin){
    float cx=W*HC.x/100.0f, cy=H*HC.y/100.0f;
    float ry=HC.yaw*3.14159265f/180.0f, rx=HC.pitch*3.14159265f/180.0f, rr=HC.roll*3.14159265f/180.0f;
    float cyaw=std::cos(ry),syaw=std::sin(ry),cxr=std::cos(rx),sxr=std::sin(rx),cr=std::cos(rr),sr=std::sin(rr);
    auto P=[&](float x,float y,float z,float&ox,float&oy,float&d){
        float x1=x*cyaw+z*syaw,z1=-x*syaw+z*cyaw,yy=y*cxr-z1*sxr,zz=y*sxr+z1*cxr;
        float xr=x1*cr-yy*sr,yr=x1*sr+yy*cr,zp=zz+420.0f+HC.z;d=zz;
        ox=cx+620.0f*xr/zp;oy=cy+620.0f*yr/zp;
    };
    auto segment=[&](float y0,float y1,float w,float d){
        float p[8][2],pd[8];int k=0;
        for(int dz=0;dz<2;dz++)for(int dy=0;dy<2;dy++)for(int dx=0;dx<2;dx++)
            P(dx?w/2:-w/2,dy?y1:y0,dz?d/2:-d/2,p[k][0],p[k][1],pd[k]),k++;
        int faces[6][4]={{0,1,3,2},{4,5,7,6},{0,1,5,4},{2,3,7,6},{0,2,6,4},{1,3,7,5}};
        for(int i=0;i<5;i++)for(int j=i+1;j<6;j++){
            float di=(pd[faces[i][0]]+pd[faces[i][1]]+pd[faces[i][2]]+pd[faces[i][3]])*.25f;
            float dj=(pd[faces[j][0]]+pd[faces[j][1]]+pd[faces[j][2]]+pd[faces[j][3]])*.25f;
            if(dj>di)for(int q=0;q<4;q++)std::swap(faces[i][q],faces[j][q]);
        }
        for(int i=0;i<6;i++){int*q=faces[i];hquadtex(r,skin,p[q[0]][0],p[q[0]][1],p[q[1]][0],p[q[1]][1],p[q[2]][0],p[q[2]][1],p[q[3]][0],p[q[3]][1]);}
    };
    segment(-HC.len,-HC.len+HC.palm_len,HC.palm_w,HC.palm_d);
    segment(-HC.len+HC.palm_len,0.0f,HC.sw,HC.sd);
}


static const std::map<char,std::array<const char*,7>>& font5(){
    static const std::map<char,std::array<const char*,7>> F={
        {'P',{"11110","10001","10001","11110","10000","10000","10000"}},
        {'L',{"10000","10000","10000","10000","10000","10000","11111"}},
        {'A',{"01110","10001","10001","11111","10001","10001","10001"}},
        {'Y',{"10001","10001","01010","00100","00100","00100","00100"}},
        {'E',{"11111","10000","10000","11110","10000","10000","11111"}},
        {'R',{"11110","10001","10001","11110","10100","10010","10001"}},
        {'M',{"10001","11011","10101","10101","10001","10001","10001"}},
        {'B',{"11110","10001","10001","11110","10001","10001","11110"}},
        {'T',{"11111","00100","00100","00100","00100","00100","00100"}},
        {'I',{"11111","00100","00100","00100","00100","00100","11111"}},
        {'N',{"10001","11001","10101","10011","10001","10001","10001"}},
        {'V',{"10001","10001","10001","10001","10001","01010","00100"}},
        {'S',{"01111","10000","10000","01110","00001","00001","11110"}},
        {'D',{"11110","10001","10001","10001","10001","10001","11110"}},
        {'X',{"10001","10001","01010","00100","01010","10001","10001"}},
        {'0',{"01110","10001","10011","10101","11001","10001","01110"}},
        {'1',{"00100","01100","00100","00100","00100","00100","11111"}},
        {'2',{"01110","10001","00001","00010","00100","01000","11111"}},
        {'3',{"11110","00001","00001","01110","00001","00001","11110"}},
        {'6',{"00110","01000","10000","11110","10001","10001","01110"}},
        {'8',{"01110","10001","10001","01110","10001","10001","01110"}},
        {'9',{"01110","10001","10001","01111","00001","00010","01100"}},
        {'4',{"00010","00110","01010","10010","11111","00010","00010"}},
        {'5',{"11111","10000","11110","00001","00001","10001","01110"}},
        {'7',{"11111","00001","00010","00100","01000","01000","01000"}},
        {'G',{"01110","10001","10000","10111","10001","10001","01110"}},
        {'H',{"10001","10001","10001","11111","10001","10001","10001"}},
        {'C',{"01111","10000","10000","10000","10000","10000","01111"}},
        {'K',{"10001","10010","10100","11000","10100","10010","10001"}},
        {'F',{"11111","10000","10000","11110","10000","10000","10000"}},
        {'O',{"01110","10001","10001","10001","10001","10001","01110"}},
        {'U',{"10001","10001","10001","10001","10001","10001","01110"}},
        {'W',{"10001","10001","10001","10101","10101","11011","10001"}},
        {'X',{"10001","10001","01010","00100","01010","10001","10001"}},
        {'Q',{"01110","10001","10001","10001","10101","10010","01101"}},
        {'J',{"00111","00010","00010","00010","10010","10010","01100"}},
        {'Z',{"11111","00001","00010","00100","01000","10000","11111"}},
        {'+',{"00000","00100","00100","11111","00100","00100","00000"}},
        {'-',{"00000","00000","00000","11111","00000","00000","00000"}},
        {':',{"00000","00100","00100","00000","00100","00100","00000"}},
        {'>',{"10000","01000","00100","00010","00100","01000","10000"}},
        {'<',{"00001","00010","00100","01000","00100","00010","00001"}},
        {'%',{"11001","11010","00100","00100","01000","01011","10011"}},
    };
    return F;
}
void draw5(SDL_Renderer*r,const std::string&txt,int x,int y,int sc,Uint8 cr,Uint8 cg,Uint8 cb){
    auto &F=font5(); int cx=x;
    for(char ch:txt){
        auto it=F.find(ch);
        if(it==F.end()){cx+=4*sc;continue;}
        for(int row=0;row<7;row++)for(int col=0;col<5;col++)
            if(it->second[row][col]=='1'){SDL_Rect p{cx+col*sc,y+row*sc,sc,sc};SDL_SetRenderDrawColor(r,cr,cg,cb,255);SDL_RenderFillRect(r,&p);}
        cx+=6*sc;
    }
}

static void grade_tooltip(SDL_Renderer*r,int id,int grade,int x,int y){
    if(id<=0||grade<0)return;
    std::string t=item_name(id);for(char&c:t)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');
    t+=std::string("  GRADE ")+quality_letter(grade);
    int w=(int)t.size()*6;
    SDL_Rect bg{x-4,y-4,w+10,20};SDL_SetRenderDrawColor(r,8,7,7,235);SDL_RenderFillRect(r,&bg);
    SDL_SetRenderDrawColor(r,150,126,76,255);SDL_RenderDrawRect(r,&bg);
    draw5(r,t,x,y,1,245,238,214);
}
static void alpha_quad(SDL_Renderer*r,float ax,float ay,float bx,float by,
                       float cx,float cy,float dx,float dy,
                       Uint8 cr,Uint8 cg,Uint8 cb,Uint8 a){
    SDL_Vertex v[6]; int t[6]={0,1,2,0,2,3};
    float X[4]={ax,bx,cx,dx},Y[4]={ay,by,cy,dy};
    for(int i=0;i<6;i++){v[i].position={X[t[i]],Y[t[i]]};v[i].color={cr,cg,cb,a};v[i].tex_coord={0,0};}
    SDL_RenderGeometry(r,nullptr,v,6,nullptr,0);
}
static void alpha_line(SDL_Renderer*r,float x0,float y0,float x1,float y1,
                       float width,Uint8 cr,Uint8 cg,Uint8 cb,Uint8 a){
    float dx=x1-x0,dy=y1-y0,len=std::sqrt(dx*dx+dy*dy);
    if(len<0.01f)return;
    float nx=-dy/len*width*0.5f,ny=dx/len*width*0.5f;
    alpha_quad(r,x0+nx,y0+ny,x1+nx,y1+ny,x1-nx,y1-ny,x0-nx,y0-ny,cr,cg,cb,a);
}
struct Vein { std::vector<SDL_FPoint> pts; std::vector<float> cum; float start; };
static std::vector<Vein> make_veins(int W,int H){
    std::vector<Vein> out; uint32_t h=9173u;
    auto rnd=[&](){h^=h<<13;h^=h>>17;h^=h<<5;return (h&0xFFFFFF)/16777216.0f;};
    float cx=W*0.5f,cy=H*0.5f,diag=std::sqrt((float)W*W+(float)H*H);
    for(int k=0;k<13;k++){
        int edge=(int)(rnd()*4); float x,y;
        if(edge==0){x=rnd()*W;y=-12;}else if(edge==1){x=W+12;y=rnd()*H;}
        else if(edge==2){x=rnd()*W;y=H+12;}else{x=-12;y=rnd()*H;}
        float ang=std::atan2(cy-y,cx-x)+(rnd()-.5f)*1.1f;
        Vein v; v.start=rnd()*.74f; v.pts.push_back({x,y});
        float target=(.34f+.28f*rnd())*diag,trav=0;
        while(trav<target){
            ang+=(rnd()-.5f); float nx=x+std::cos(ang)*18,ny=y+std::sin(ang)*18;
            v.pts.push_back({nx,ny}); trav+=std::hypot(nx-x,ny-y); x=nx;y=ny;
        }
        v.cum.push_back(0); for(size_t i=1;i<v.pts.size();i++)
            v.cum.push_back(v.cum.back()+std::hypot(v.pts[i].x-v.pts[i-1].x,v.pts[i].y-v.pts[i-1].y));
        out.push_back(std::move(v));
    }
    return out;
}
static void draw_damage_veins(SDL_Renderer*r,int W,int H,float damage,float hit_flash,float now){
    static std::vector<Vein> veins; static int vw=0,vh=0;
    if(vw!=W||vh!=H){veins=make_veins(W,H);vw=W;vh=H;}
    damage=std::clamp(damage,0.0f,1.0f);
    float low=std::max(0.0f,damage-.08f);
    float strength=std::min(1.0f,std::max(damage,low*1.8f)+0.5f*hit_flash);
    if(strength<=0.002f)return;
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    // Layered edge stain, stronger at the corners.
    for(int i=0;i<7;i++){
        float t=i/7.0f; int inset=(int)(std::min(W,H)*0.20f*(1.0f-t));
        Uint8 a=(Uint8)(strength*(25.0f-3.0f*i));
        if(inset<=0)continue;
        SDL_SetRenderDrawColor(r,110,0,0,a);
        SDL_Rect top{0,0,W,inset/2},bot{0,H-inset/2,W,inset/2};
        SDL_Rect left{0,0,inset/2,H},right{W-inset/2,0,inset/2,H};
        SDL_RenderFillRect(r,&top);SDL_RenderFillRect(r,&bot);
        SDL_RenderFillRect(r,&left);SDL_RenderFillRect(r,&right);
    }
    float pulse=0.5f+0.5f*std::sin(now*(3.0f+11.0f*damage));
    float intensity=std::min(1.0f,std::max(damage,low*1.8f)+0.5f*hit_flash);
    if(intensity<=.02f)return;
    float phase=now*(4.0f+13.0f*intensity);
    for(auto &v:veins){
        if(intensity<=v.start)continue;
        float span=1.0f-v.start,reach=(intensity-v.start)/span;
        reach=std::min(1.0f,reach+0.05f*std::sin(phase*.7f+v.start*9.0f));
        if(reach<=0)continue;
        float total=v.cum.back(),maxd=reach*total;
        for(size_t j=0;j+1<v.pts.size();j++){
            if(v.cum[j]>=maxd)break;
            float x0=v.pts[j].x,y0=v.pts[j].y,x1=v.pts[j+1].x,y1=v.pts[j+1].y;
            if(v.cum[j+1]>maxd){float t=(maxd-v.cum[j])/(v.cum[j+1]-v.cum[j]);x1=x0+(x1-x0)*t;y1=y0+(y1-y0)*t;}
            float s=v.cum[j]/total,wave=std::max(0.0f,std::sin(phase-s*7.0f));wave*=wave;
            float thick=1.0f+3.0f*intensity+(1.5f+4.0f*intensity)*wave;
            float hot=.3f+.7f*wave;
            alpha_line(r,x0,y0,x1,y1,thick*1.8f,(Uint8)(20+70*hot),(Uint8)(4*hot),(Uint8)(2+8*hot),(Uint8)(60*strength));
            alpha_line(r,x0,y0,x1,y1,std::max(1.0f,thick*.55f),(Uint8)(40*intensity+150*hot),(Uint8)(14*hot),(Uint8)(18*hot),(Uint8)(120*strength));
        }
    }
    (void)pulse;
}
static void draw_level_fx(SDL_Renderer*r,int W,int H,float timer,float life,int level){
    if(timer<=0.0f)return;
    float t=std::clamp(1.0f-timer/life,0.0f,1.0f),fade=1.0f-t;
    float cx=W*.5f,cy=H*.5f;
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    // soft gold body glow
    for(int i=8;i>=1;i--){
        int rad=(int)((18+i*11)*(0.7f+0.5f*t));
        Uint8 a=(Uint8)(14*fade);
        SDL_SetRenderDrawColor(r,250,216,128,a);
        SDL_Rect q{(int)(cx-rad),(int)(cy-rad),rad*2,rad*2};
        SDL_RenderDrawRect(r,&q);
    }
    // three expanding rings
    for(int k=0;k<3;k++){
        float p=t-k*.10f; if(p<0||p>1)continue;
        float rad=18+p*(100+k*45);
        int seg=64; Uint8 a=(Uint8)(210*(1-p)*fade);
        for(int i=0;i<seg;i++){
            float a0=i*2*3.14159265f/seg,a1=(i+1)*2*3.14159265f/seg;
            alpha_line(r,cx+std::cos(a0)*rad,cy+std::sin(a0)*rad,
                       cx+std::cos(a1)*rad,cy+std::sin(a1)*rad,2.2f,255,220,112,a);
        }
    }
    // rising sparks
    for(int i=0;i<14;i++){
        float ang=i*2*3.14159265f/14+.3f;
        float out=25+t*(85+(i%4)*18);
        float rise=t*(55+(i%3)*20);
        float sx=cx+std::cos(ang)*out,sy=cy+std::sin(ang)*out-rise;
        float sz=2.5f+(i%3);
        Uint8 a=(Uint8)(230*fade);
        alpha_quad(r,sx-sz,sy-sz,sx+sz,sy-sz,sx+sz,sy+sz,sx-sz,sy+sz,255,238,150,a);
        alpha_line(r,sx,sy+sz*1.6f,sx,sy-sz*1.6f,1.0f,255,246,204,(Uint8)(120*fade));
    }
    // golden rays across the centre
    for(int i=0;i<10;i++){
        float ang=i*2*3.14159265f/10;
        float rad=40+t*90;
        alpha_line(r,cx+std::cos(ang)*18,cy+std::sin(ang)*18,
                   cx+std::cos(ang)*rad,cy+std::sin(ang)*rad,1.5f,255,226,128,(Uint8)(90*fade));
    }
    std::string txt="AXE LVL "+std::to_string(level);
    int tw=(int)txt.size()*6*3-3;
    draw5(r,txt,(int)cx-tw/2,(int)(cy+72),3,255,234,154);
}

static void draw_naming_overlay(SDL_Renderer*r,int W,int H,const std::string&text,const std::string&placeholder){
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r,8,8,12,225);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(r,&full);
    int px=W/2-330,py=H/2-150;
    SDL_Rect panel{px,py,660,300};SDL_SetRenderDrawColor(r,30,28,34,250);SDL_RenderFillRect(r,&panel);
    SDL_SetRenderDrawColor(r,214,176,92,255);SDL_RenderDrawRect(r,&panel);
    draw5(r,"SETTLEMENT TAKEN",px+118,py+32,3,238,224,190);
    draw5(r,"NAME THIS SETTLEMENT",px+180,py+82,2,190,182,164);
    SDL_Rect box{px+80,py+120,500,52};SDL_SetRenderDrawColor(r,18,18,22,255);SDL_RenderFillRect(r,&box);
    SDL_SetRenderDrawColor(r,140,120,76,255);SDL_RenderDrawRect(r,&box);
    std::string shown=text.empty()?placeholder:text;
    for(char&c:shown)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');
    draw5(r,shown.c_str(),box.x+18,box.y+17,2,text.empty()?150:238,text.empty()?144:224,text.empty()?128:190);
    draw5(r,"ENTER CONFIRM    ESC USE DEFAULT",px+118,py+220,2,178,170,154);
}
static void draw_game_over(SDL_Renderer*r,int W,int H,int mx,int my){
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r,7,6,9,235);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(r,&full);
    draw5(r,"GAME OVER",W/2-150,H/2-130,6,238,92,72);
    int rx=W/2-170,ry=H/2+20,rw=340,rh=54;
    bool rhot=mx>=rx&&mx<=rx+rw&&my>=ry&&my<=ry+rh;
    SDL_Rect rb{rx,ry,rw,rh};
    SDL_SetRenderDrawColor(r,rhot?84:52,rhot?70:44,rhot?48:34,255);SDL_RenderFillRect(r,&rb);
    SDL_SetRenderDrawColor(r,214,176,92,255);SDL_RenderDrawRect(r,&rb);
    draw5(r,"RESTART",rx+118,ry+14,2,255,232,160);
    int qy=ry+84;
    bool qhot=mx>=rx&&mx<=rx+rw&&my>=qy&&my<=qy+rh;
    SDL_Rect qb{rx,qy,rw,rh};
    SDL_SetRenderDrawColor(r,qhot?78:52,qhot?46:40,qhot?40:34,255);SDL_RenderFillRect(r,&qb);
    SDL_SetRenderDrawColor(r,190,110,92,255);SDL_RenderDrawRect(r,&qb);
    draw5(r,"QUIT GAME",rx+118,qy+14,2,248,198,168);
}
static std::string save_dir(){
    const char*home=std::getenv("HOME");std::string d=home?home:".";
    d+="/.local/share/SettleWest/saves";std::filesystem::create_directories(d);return d;
}
static std::string save_path(int slot){return save_dir()+"/slot"+std::to_string(slot+1)+".sav";}
static bool save_exists(int slot){return std::filesystem::exists(save_path(slot));}
struct MenuChoice { bool quit=false,load=false; int slot=-1; };
static bool read_save_seed(const std::string&path,uint32_t&seed){
    std::ifstream in(path,std::ios::binary);if(!in)return false;char magic[6];sread(in,magic,6);
    if(std::string(magic,6)!="SWCP21")return false;uint32_t ver=0;rpod(in,ver);if(ver<21)return false;rpod(in,seed);return true;
}
static uint32_t fresh_world_seed(){
    std::random_device rd;uint32_t s=((uint32_t)rd()^((uint32_t)std::time(nullptr)<<1));if(s==0)s=1;return s;
}
static bool save_game(const std::string&path,const Player&p,const int hotbar[8],const int hc[8],
                      const int inv[32],const int ic[32],const int hg[8],const int ig[32],int selected,const WeaponState&ws,int captured,float world_clock,uint32_t world_seed,
                      const BlockWorld&blocks,const WorkbenchSystem&wb,const ChestSystem&chests,
                      const FarmingSystem&farms,const SettlementSystem&settlements,const NpcSystem&npcs,const ShipSystem&ship,const HorseSystem&horses,const DeliverySystem&deliveries,const StoneSystem&stones,const StoneSystem&clays){
    std::ofstream o(path,std::ios::binary);if(!o)return false;
    const char magic[6]={'S','W','C','P','2','1'};swrite(o,magic,6);uint32_t ver=21;wpod(o,ver);wpod(o,world_seed);
    wpod(o,p.x);wpod(o,p.y);wpod(o,p.z);wpod(o,p.vz);wpod(o,p.yaw);wpod(o,p.pitch);wpod(o,p.crouch);
    wpod(o,p.health);wpod(o,p.max_health);wpod(o,p.hunger);wpod(o,p.max_hunger);wpod(o,p.hurt_flash);
    wpod(o,p.stamina);wpod(o,p.max_stamina);wpod(o,p.swing_cd);wpod(o,p.swing_anim);
    wpod(o,p.axe_skill);wpod(o,p.farming_skill);wpod(o,p.movement_skill);wpod(o,p.research_skill);wpod(o,p.smithing_skill);
    for(int i=0;i<8;i++){wpod(o,hotbar[i]);wpod(o,hc[i]);}
    for(int i=0;i<32;i++){wpod(o,inv[i]);wpod(o,ic[i]);}
    for(int i=0;i<8;i++)wpod(o,hg[i]);for(int i=0;i<32;i++)wpod(o,ig[i]);
    wpod(o,selected);wpod(o,captured);wpod(o,world_clock);
    for(int i=0;i<3;i++)wpod(o,ws.mags[i]);wpod(o,ws.reload);wpod(o,ws.reload_total);wpod(o,ws.reload_slot);wpod(o,ws.gun_cd);wpod(o,ws.bow_charge);wpod(o,ws.bow_holding);wpod(o,ws.aim);wpod(o,ws.aim_t);
    blocks.save(o);wb.save(o);chests.save(o);farms.save(o);settlements.save(o);npcs.save(o);ship.save(o);horses.save(o);deliveries.save(o);stones.save(o);clays.save(o);
    return o.good();
}
static bool load_game(const std::string&path,Player&p,int hotbar[8],int hc[8],int inv[32],int ic[32],int&selected,
                      WeaponState&ws,int&captured,float&world_clock,uint32_t& world_seed,BlockWorld&blocks,WorkbenchSystem&wb,ChestSystem&chests,
                      FarmingSystem&farms,SettlementSystem&settlements,NpcSystem&npcs,ShipSystem&ship,HorseSystem&horses,DeliverySystem&deliveries,StoneSystem&stones,StoneSystem&clays,int hg[8],int ig[32]){
    std::ifstream in(path,std::ios::binary);if(!in)return false;
    char magic[6];sread(in,magic,6);if(std::string(magic,6)!="SWCP21")return false;uint32_t ver;rpod(in,ver);if(ver<21)return false;rpod(in,world_seed);
    rpod(in,p.x);rpod(in,p.y);rpod(in,p.z);rpod(in,p.vz);rpod(in,p.yaw);rpod(in,p.pitch);rpod(in,p.crouch);
    rpod(in,p.health);rpod(in,p.max_health);rpod(in,p.hunger);rpod(in,p.max_hunger);rpod(in,p.hurt_flash);
    rpod(in,p.stamina);rpod(in,p.max_stamina);rpod(in,p.swing_cd);rpod(in,p.swing_anim);
    rpod(in,p.axe_skill);rpod(in,p.farming_skill);rpod(in,p.movement_skill);rpod(in,p.research_skill);rpod(in,p.smithing_skill);
    for(int i=0;i<8;i++){rpod(in,hotbar[i]);rpod(in,hc[i]);}
    for(int i=0;i<32;i++){rpod(in,inv[i]);rpod(in,ic[i]);}
    for(int i=0;i<8;i++)rpod(in,hg[i]);for(int i=0;i<32;i++)rpod(in,ig[i]);
    rpod(in,selected);rpod(in,captured);rpod(in,world_clock);
    for(int i=0;i<3;i++)rpod(in,ws.mags[i]);rpod(in,ws.reload);rpod(in,ws.reload_total);rpod(in,ws.reload_slot);rpod(in,ws.gun_cd);rpod(in,ws.bow_charge);rpod(in,ws.bow_holding);rpod(in,ws.aim);rpod(in,ws.aim_t);
    blocks.load(in);wb.load(in);chests.load(in);farms.load(in);settlements.load(in);npcs.load(in);ship.load(in);horses.load(in);deliveries.load(in);stones.load(in);clays.load(in);
    return in.good();
}
static MenuChoice show_cpp_menu(SDL_Window*win,SDL_Renderer*ren){
    MenuChoice out;bool run=true;int hover=-1;int mx=0,my=0;std::string toast="";
    while(run){
        SDL_Event e;while(SDL_PollEvent(&e)){
            if(e.type==SDL_QUIT){out.quit=true;return out;}
            if(e.type==SDL_MOUSEMOTION){mx=e.motion.x;my=e.motion.y;}
            if(e.type==SDL_KEYDOWN){if(e.key.keysym.sym==SDLK_ESCAPE){out.quit=true;return out;}
                if(e.key.keysym.sym==SDLK_RETURN){for(int i=0;i<3;i++)if(!save_exists(i)){out.slot=i;return out;}}}
            if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT){mx=e.button.x;my=e.button.y;
                int cx=W/2-220,ny=210;if(mx>=cx&&mx<=cx+440&&my>=150&&my<=202){
                    for(int i=0;i<3;i++)if(!save_exists(i)){out.slot=i;return out;}
                    toast="ALL SAVE SLOTS FULL";}
                for(int i=0;i<3;i++){int y=ny+i*70;int sx=cx+330;
                    if(mx>=sx&&mx<=sx+40&&my>=y&&my<=y+50){std::filesystem::remove(save_path(i));toast="SAVE DELETED";}
                    else if(mx>=cx&&mx<=cx+310&&my>=y&&my<=y+50){if(save_exists(i)){out.slot=i;out.load=true;return out;}else toast="EMPTY SLOT";}
                }
                if(mx>=cx&&mx<=cx+440&&my>=H-110&&my<=H-58){out.quit=true;return out;}
            }
        }
        SDL_SetRenderDrawColor(ren,14,12,16,255);SDL_RenderClear(ren);
        SDL_Rect panel{W/2-360,70,720,600};SDL_SetRenderDrawColor(ren,24,22,28,255);SDL_RenderFillRect(ren,&panel);
        SDL_SetRenderDrawColor(ren,120,98,56,255);SDL_RenderDrawRect(ren,&panel);
        draw5(ren,"SETTLEWEST",W/2-160,96,5,226,188,98);
        draw5(ren,"TAKE  -  MANAGE  -  SELL",W/2-150,142,2,168,156,138);
        int cx=W/2-220;
        SDL_Rect nb{cx,150,440,52};bool nh=mx>=cx&&mx<=cx+440&&my>=150&&my<=202;
        SDL_SetRenderDrawColor(ren,nh?92:48,nh?76:40,nh?40:24,255);SDL_RenderFillRect(ren,&nb);
        SDL_SetRenderDrawColor(ren,nh?236:110,nh?196:90,nh?110:54,255);SDL_RenderDrawRect(ren,&nb);
        draw5(ren,"NEW GAME",W/2-62,166,2,226,188,98);
        for(int i=0;i<3;i++){
            int y=210+i*70;bool has=save_exists(i);bool hh=mx>=cx&&mx<=cx+310&&my>=y&&my<=y+50;
            SDL_Rect r{cx,y,310,50};SDL_SetRenderDrawColor(ren,hh?54:28,hh?70:32,hh?48:28,255);SDL_RenderFillRect(ren,&r);
            SDL_SetRenderDrawColor(ren,hh?236:110,hh?196:90,hh?110:54,255);SDL_RenderDrawRect(ren,&r);
            std::string label="SLOT "+std::to_string(i+1)+(has?"   SAVED":"   EMPTY");
            draw5(ren,label.c_str(),cx+22,y+14,2,has?238:160,has?230:150,has?214:134);
            SDL_Rect x{cx+330,y,40,50};SDL_SetRenderDrawColor(ren,66,26,24,255);SDL_RenderFillRect(ren,&x);
            SDL_SetRenderDrawColor(ren,180,74,64,255);SDL_RenderDrawRect(ren,&x);draw5(ren,"X",cx+345,y+14,2,238,210,190);
        }
        SDL_Rect qb{cx,H-110,440,52};bool qh=mx>=cx&&mx<=cx+440&&my>=H-110&&my<=H-58;
        SDL_SetRenderDrawColor(ren,qh?78:52,qh?46:40,qh?40:34,255);SDL_RenderFillRect(ren,&qb);
        SDL_SetRenderDrawColor(ren,190,110,92,255);SDL_RenderDrawRect(ren,&qb);
        draw5(ren,"QUIT",W/2-28,H-96,2,248,198,168);
        if(!toast.empty())draw5(ren,toast.c_str(),W/2-110,H-150,2,220,170,120);
        draw5(ren,"ENTER NEW GAME    ESC QUIT",cx+54,H-36,2,150,142,126);
        SDL_RenderPresent(ren);SDL_Delay(16);
    }
    return out;
}
int main(int argc,char**argv){
    int cli_slot=-1;bool cli_load=false,cli_new=false;
    // Launcher mode: no arguments means show the real Python SettleWest
    // menu, then this same binary is re-entered with --slot/--load or
    // --slot/--new.  Arguments bypass the menu (used by the launcher).
    if(argc==1){
        char exe[1024];ssize_t n=readlink("/proc/self/exe",exe,sizeof(exe)-1);
        if(n>0){
            exe[n]=0;std::filesystem::path dir=std::filesystem::path(exe).parent_path();
            std::filesystem::path launcher=dir/"launcher.py";
            const char*env=getenv("SETTLEWEST_PYTHON");std::string py=env?env:(std::string(getenv("HOME")?getenv("HOME"):".")+"/.kingpin-buildenv/bin/python3");
            if(std::filesystem::exists(launcher)&&access(py.c_str(),X_OK)==0)
                execl(py.c_str(),py.c_str(),launcher.c_str(),(char*)nullptr);
        }
    }
    for(int i=1;i<argc;i++){
        if(std::string(argv[i])=="--slot"&&i+1<argc)cli_slot=std::atoi(argv[++i]);
        else if(std::string(argv[i])=="--load")cli_load=true;
        else if(std::string(argv[i])=="--new")cli_new=true;
    }
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS)) return 1;
    SDL_Window*win=SDL_CreateWindow("SettleWest",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,W,H,SDL_WINDOW_RESIZABLE);
    if(win)SDL_RaiseWindow(win);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"0");
    SDL_Renderer*ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_ACCELERATED);
    SDL_RenderSetLogicalSize(ren,W,H);
    bool fullscreen=false;
    auto set_fullscreen=[&](bool fs){
        fullscreen=fs;
        SDL_SetWindowFullscreen(win,fs?SDL_WINDOW_FULLSCREEN_DESKTOP:0);
        if(!fs){SDL_SetWindowSize(win,W,H);SDL_SetWindowPosition(win,SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED);}
    };
    auto logical_point=[&](int wx,int wy,int&lx,int&ly){
        float fx=(float)wx,fy=(float)wy;
        SDL_RenderWindowToLogical(ren,wx,wy,&fx,&fy);
        lx=std::clamp((int)std::lround(fx),0,W-1);ly=std::clamp((int)std::lround(fy),0,H-1);
    };
    MenuChoice choice;
    if(cli_slot>=0){choice.slot=cli_slot;choice.load=cli_load;choice.quit=false;}
    else choice=show_cpp_menu(win,ren);
    if(choice.quit){SDL_DestroyRenderer(ren);SDL_DestroyWindow(win);SDL_Quit();return 0;}
    int game_slot=choice.slot;
    uint32_t world_seed=fresh_world_seed();
    if(choice.load)read_save_seed(save_path(game_slot),world_seed);
    g_world_seed=world_seed;
    TerrainWorld world((int)world_seed);
    TreeSystem trees((int)world_seed);
    StoneSystem stones(world_seed,ITEM_SANDSTONE,ITEM_BRECCIA,15,0x5704E);
    StoneSystem clays(world_seed,ITEM_TERRACOTTA,ITEM_BLACK_CLAY,16,0xC1A7);
    PigeonSystem pigeons(trees,world_seed);
    PlantSystem plants((int)world_seed);
    SettlementSystem settlements((int)world_seed);
    ShipSystem ship;
    HorseSystem horses(world_seed);
    NpcSystem npcs(settlements,(int)world_seed);
    MapSystem worldmap(world_seed);
    trees.set_blocked([&](float x,float y){return settlements.blocked(x,y);});
    plants.set_blocked([&](float x,float y){return settlements.blocked(x,y);});
    bp_set_spawn(0.0f, 0.0f);
    BlockAtlas atlas;
    bp_load_atlas(ren, atlas);
    SDL_Texture *hand = bp_make_minecraft_skin(ren);
    SDL_Texture *axe = bp_make_axe_texture(ren);
    SDL_Texture *shovelHeld = load(ren,"shovel_held.bmp");
    SDL_Texture *soilTex = load(ren,"tilled_soil.bmp");
    SDL_Texture *npcSheet = load(ren,"npc_sheet.bmp");
    SDL_Texture *npcSilhouette = load(ren,"npc_silhouette.bmp");
    SDL_Texture *weaponTex[4]={load(ren,"weapon_47.bmp"),load(ren,"weapon_48.bmp"),load(ren,"weapon_49.bmp"),load(ren,"weapon_50.bmp")};
    SDL_Texture *bananaIcon = load(ren,"banana32.bmp");
    SDL_Texture *orchardIcon = load(ren,"map_icons/orchard.bmp");
    SDL_Texture *cocoaIcon = load(ren,"cocoa32.bmp");
    std::map<int,SDL_Texture*> blockTex;
    for(int id:{ITEM_WOOD,ITEM_IRONWOOD,ITEM_TROPICAL_WOOD,ITEM_BLACKWOOD,ITEM_REDWOOD,
                ITEM_BLOSSOMWOOD,ITEM_LILACWOOD,ITEM_GOLDENWOOD,ITEM_TEALWOOD,
                ITEM_MEADOWWOOD,ITEM_EVERGREENWOOD,ITEM_AMBERWOOD,ITEM_SUNWOOD,
                ITEM_SKYWOOD,ITEM_NIGHTWOOD,ITEM_DARK_OAK,ITEM_DARK_REDWOOD,
                ITEM_LIGHT_BIRCH,ITEM_APRICOTWOOD,ITEM_COPPERWOOD,ITEM_WISTERIAWOOD,
                ITEM_ROSEWOOD,ITEM_IVORYWOOD,ITEM_WALNUT,ITEM_CORALWOOD})
        blockTex[id]=bp_make_item_texture(ren,id);
    for(int id=ITEM_SANDSTONE;id<=ITEM_BRECCIA;id++)
        blockTex[id]=bp_make_item_texture(ren,id);
    for(int id=ITEM_TERRACOTTA;id<=ITEM_BLACK_CLAY;id++)
        blockTex[id]=bp_make_item_texture(ren,id);
    IconMask tobaccoMask=load_icon_mask("item_icons/7.bmp");
    SDL_Texture *portrait = nullptr;
    SDL_Surface *psurf = SDL_LoadBMP("settlewest_player_portrait.bmp");
    if(psurf){portrait=SDL_CreateTextureFromSurface(ren,psurf);SDL_FreeSurface(psurf);}
    if(!portrait) portrait = bp_make_player_topdown(ren);
    auto item_icon=[&](int id,const SDL_Rect&rr){
        if(id==0)return;
        SDL_Rect r=rr;
        if(id==ITEM_AXE && axe){SDL_RenderCopy(ren,axe,nullptr,&r);return;}
        if(id>=ITEM_TOBACCO){
            SDL_Texture*t=item_icon_tex(ren,id);
            if(t){SDL_RenderCopy(ren,t,nullptr,&r);return;}
        }
        if(is_wood_item(id)){
            static std::map<int,SDL_Texture*> woodIcons;
            auto it=woodIcons.find(id);
            if(it==woodIcons.end()){SDL_Texture*t=bp_make_item_texture(ren,id);woodIcons[id]=t;it=woodIcons.find(id);}
            if(it!=woodIcons.end()){SDL_RenderCopy(ren,it->second,nullptr,&r);return;}
        } else if(id==ITEM_BANANAS && bananaIcon){
            SDL_RenderCopy(ren,bananaIcon,nullptr,&r);
        } else if(id==ITEM_BANANAS){
            static const char* art[16]={
                "................",
                "................",
                "..........Y.....",
                ".........YYY....",
                "........YYYYY...",
                ".......YYYYY....",
                "......YYYYY.....",
                ".....YYYYY......",
                "....YYYYY.......",
                "...YYYYY........",
                "...YYYY.........",
                "...YYY..........",
                "...YYY..........",
                "....YYY.........",
                ".....DD.........",
                "................"};
            float u=r.w/16.0f;
            for(int y=0;y<16;y++)for(int x=0;x<16;x++){
                char c=art[y][x];if(c=='.')continue;
                Uint8 cr=242,cg=202,cb=54;
                if(c=='D'){cr=104;cg=70;cb=20;}
                if(c=='H'){cr=255;cg=236;cb=112;}
                SDL_Rect q{(int)(r.x+x*u),(int)(r.y+y*u),(int)(u+0.9f),(int)(u+0.9f)};
                SDL_SetRenderDrawColor(ren,cr,cg,cb,255);SDL_RenderFillRect(ren,&q);
            }
            // A single bright edge along the inside of the curve.
            SDL_SetRenderDrawColor(ren,255,238,128,255);
            for(int i=0;i<6;i++){SDL_Rect q{(int)(r.x+(7+i*0.45f)*u),(int)(r.y+(5+i)*u),(int)(1.6f*u),(int)(u)};SDL_RenderFillRect(ren,&q);}
        } else if(id==ITEM_COCOA && cocoaIcon){
            SDL_RenderCopy(ren,cocoaIcon,nullptr,&r);
        } else if(id==ITEM_COCOA){
            static const char* art[16]={
                "................",
                "................",
                "...WW...WW...WW.",
                "..WWWW.WWWW.WWWW",
                "..WWWW.WWWW.WWWW",
                "..WWWW.WWWW.WWWW",
                "..WWWW.WWWW.WWWW",
                "...WW...WW...WW.",
                "................",
                "................",
                "................",
                "................",
                "................",
                "................",
                "................",
                "................"};
            float u=r.w/16.0f;
            for(int y=0;y<16;y++)for(int x=0;x<16;x++){
                char c=art[y][x];if(c=='.')continue;
                Uint8 cr=246,cg=242,cb=226;
                if(c=='G'){cr=190;cg=184;cb=166;}
                SDL_Rect q{(int)(r.x+x*u),(int)(r.y+y*u),(int)(u+0.9f),(int)(u+0.9f)};
                SDL_SetRenderDrawColor(ren,cr,cg,cb,255);SDL_RenderFillRect(ren,&q);
            }
            // Soft grey shading on the lower half of each bean.
            SDL_SetRenderDrawColor(ren,206,200,184,255);
            for(int b=0;b<3;b++){
                SDL_Rect q{(int)(r.x+(2+b*4)*u),(int)(r.y+6*u),(int)(4*u),(int)(u)};SDL_RenderFillRect(ren,&q);
            }
        }
    };
    log_hand();
    int selected = 0;
    int last_axe_level=0;
    float level_fx=0.0f, level_fx_life=1.4f;
    int level_fx_level=0;
    bool inventory = false;
    bool crafting = false;
    bool workbench_menu = false;
    int wb_scroll=0;
    bool chest_menu=false;
    int open_chest=-1;
    bool npc_menu=false;
    int open_npc=-1;
    bool jobs_menu=false;int jobs_si=-1;
    bool field_menu=false;int field_si=-1;int field_crop=0;
    bool market_menu=false;int market_selected=0,market_scroll=0;
    int market_drag_zone=-1,market_drag_slot=-1,market_drag_id=0,market_drag_count=0,market_drag_grade=-1;
    float field_cam_x=0,field_cam_y=0,field_zoom=1.0f;int field_tool=0;bool field_drag=false,field_erase=false,field_drag_moved=false;int field_start_tx=0,field_start_ty=0;
    int npc_drag_zone=-1,npc_drag_idx=-1,npc_drag_id=0,npc_drag_count=0,npc_drag_grade=-1;
    int chest_held_id=0,chest_held_count=0,chest_held_grade=-1,chest_from_zone=-1,chest_from_idx=-1;
    int inv[32]={0};
    int inv_count[32]={0};
    int inv_grade[32];for(int i=0;i<32;i++)inv_grade[i]=-1;
    int hotbar[8]={ITEM_AXE,ITEM_PICKAXE,0,0,0,0,0,0};
    int hotbar_count[8]={1,1,0,0,0,0,0,0};
    int hotbar_grade[8];for(int i=0;i<8;i++)hotbar_grade[i]=-1;
    RangedSystem ranged;WeaponState wstate;
    BlockWorld blocks;
    WorkbenchSystem workbenches;
    pigeons.set_workbenches(&workbenches);
    npcs.set_workbenches(&workbenches);
    ChestSystem chests(world_seed);
    DeliverySystem deliveries;
    deliveries.set_systems(&settlements,&chests,&ship,&horses);
    worldmap.set_delivery(&deliveries);
    npcs.set_chests(&chests);
    npcs.set_delivery(&deliveries);
    npcs.set_ship(&ship);
    npcs.set_horses(&horses);
    FarmingSystem farms;
    auto add_drop=[&](int id,int amount,int grade=-1){
        int left=amount;
        auto mergeg=[&](int &g,int oldc,int n){if(grade>=0){if(g<0)g=grade;else g=quality_merge(g,oldc,grade,n);}};
        // Fill existing stacks up to 100, hotbar first.
        for(int i=0;i<8&&left>0;i++)if(hotbar[i]==id&&hotbar_count[i]<100){int n=std::min(left,100-hotbar_count[i]);mergeg(hotbar_grade[i],hotbar_count[i],n);hotbar_count[i]+=n;left-=n;}
        for(int i=0;i<32&&left>0;i++)if(inv[i]==id&&inv_count[i]<100){int n=std::min(left,100-inv_count[i]);mergeg(inv_grade[i],inv_count[i],n);inv_count[i]+=n;left-=n;}
        // Then empty hotbar slots, then inventory slots, one 100-cap stack each.
        for(int i=0;i<8&&left>0;i++)if(hotbar[i]==0){int n=std::min(left,100);hotbar[i]=id;hotbar_count[i]=n;hotbar_grade[i]=grade;left-=n;}
        for(int i=0;i<32&&left>0;i++)if(inv[i]==0){int n=std::min(left,100);inv[i]=id;inv_count[i]=n;inv_grade[i]=grade;left-=n;}
    };
    auto count_item=[&](int id){
        int n=0;for(int i=0;i<8;i++)if(hotbar[i]==id)n+=hotbar_count[i];
        for(int i=0;i<32;i++)if(inv[i]==id)n+=inv_count[i];return n;
    };
    auto consume_item=[&](int id,int amount){
        int left=amount;
        for(int i=0;i<8&&left>0;i++)if(hotbar[i]==id){int n=std::min(left,hotbar_count[i]);hotbar_count[i]-=n;left-=n;if(hotbar_count[i]<=0){hotbar[i]=0;hotbar_count[i]=0;}}
        for(int i=0;i<32&&left>0;i++)if(inv[i]==id){int n=std::min(left,inv_count[i]);inv_count[i]-=n;left-=n;if(inv_count[i]<=0){inv[i]=0;inv_count[i]=0;}}
    };
    auto add_harvest=[&](const PlantHarvest&ph){
        auto A=[&](int id,int n){if(id&&n>0)add_drop(id,n);};
        int k=ph.kind,s=ph.stage;
        if(k>=12&&k<=17){ // flowers; honeyflower gives honeycomb + raw honey
            if(k==17){
                A(ITEM_HONEYCOMB,1+(s>=2?1:0));
                A(ITEM_RAW_HONEY,2+s+(std::rand()%2));
            } else {
                static const int fl[5]={ITEM_ROSE,ITEM_TULIP,ITEM_VIOLET,ITEM_DAISY,ITEM_POPPY};
                A(fl[k-12],1+s);
            }
        } else if(k==6){A(ITEM_COTTON,5+(std::rand()%6));A(ITEM_COTTON_SEED,1+(std::rand()%3));}
        else if(k==0){A(ITEM_BREAD,1+(std::rand()%3));A(ITEM_WHEAT,1+(std::rand()%3));A(ITEM_WHEAT_SEED,1+(s>=2?1:0));}
        else if(k==2){A(ITEM_BERRIES,2+(std::rand()%4));A(ITEM_BERRY_SEED,1+(s>=2?1:0));}
        else if(k==4){A(ITEM_CACTUS_FRUIT,1+(std::rand()%2));A(ITEM_CACTUS_SEED,1+(s>=2?1:0));}
        else if(k==8){A(ITEM_HARDBERRIES,1+(std::rand()%2));A(ITEM_HARDBERRY_SEED,1+(s>=2?1:0));}
        else if(k==10){A(ITEM_BANANAS,1+(std::rand()%2));A(ITEM_BANANA_SEED,1+(s>=2?1:0));}
        else if(k==1){A(ITEM_TOBACCO,1+s+(std::rand()%2));A(ITEM_SEED_BAG,1);}
        else if(k==3){A(ITEM_RED_MUSHROOM,1+s+(std::rand()%2));A(ITEM_MUSHROOM_SPORE,1);}
        else if(k==5){A(ITEM_AGAVE,1+s+(std::rand()%2));A(ITEM_AGAVE_SEED,1);}
        else if(k==7){A(ITEM_CHILI,1+s+(std::rand()%2));A(ITEM_CHILI_SEED,1);}
        else if(k==9){A(ITEM_PIPELEAF,1+s+(std::rand()%2));A(ITEM_PIPELEAF_SEED,1);}
        else if(k==11){A(ITEM_COCOA,1+s+(std::rand()%2));A(ITEM_COCOA_SEED,1);}
    };
    auto add_farm_yield=[&](int kind,float farming_skill){
        auto A=[&](int id,int n){if(id&&n>0)add_drop(id,n,is_leaf_item(id)?leaf_grade(farming_skill):-1);};
        int seed=0;static const int seeds[22]={33,9,10,11,12,13,15,17,19,21,22,23,0,0,0,0,26,24,87,88,92,93};
        if(kind>=0&&kind<22)seed=seeds[kind];
        if(kind==6){A(ITEM_COTTON,5+(std::rand()%6));A(ITEM_COTTON_SEED,1+(std::rand()%3));return;}
        if(kind==1){A(ITEM_TOBACCO,3+(std::rand()%4));A(seed,2+(std::rand()%4));return;}
        if(kind==3){A(ITEM_RED_MUSHROOM,3+(std::rand()%4));A(seed,2+(std::rand()%4));return;}
        if(kind==5){A(ITEM_AGAVE,3+(std::rand()%4));A(seed,2+(std::rand()%4));return;}
        if(kind==7){A(ITEM_CHILI,3+(std::rand()%4));A(seed,2+(std::rand()%4));return;}
        if(kind==8){A(ITEM_HARDBERRIES,2+(std::rand()%3));A(seed,2+(std::rand()%4));return;}
        if(kind==9){A(ITEM_PIPELEAF,3+(std::rand()%4));A(seed,2+(std::rand()%4));return;}
        if(kind==10){A(ITEM_BANANAS,1+(std::rand()%2));A(seed,1+(std::rand()%3));return;}
        if(kind==11){A(ITEM_COCOA,1+(std::rand()%2));A(seed,1+(std::rand()%3));return;}
        if(kind==0){A(ITEM_BREAD,1+(std::rand()%3));A(ITEM_WHEAT,1+(std::rand()%3));A(seed,1+(std::rand()%3));return;}
        if(kind==2){A(ITEM_BERRIES,2+(std::rand()%4));A(seed,1+(std::rand()%3));return;}
        if(kind==4){A(ITEM_CACTUS_FRUIT,1+(std::rand()%2));A(seed,1+(std::rand()%3));return;}
        if(kind==18){A(ITEM_BLACKBERRY,2+(std::rand()%4));A(seed,1+(std::rand()%3));return;}
        if(kind==19){A(ITEM_BLACK_RESIN,2+(std::rand()%3));A(seed,1+(std::rand()%3));return;}
        if(kind==20){A(ITEM_BOOM_BERRY,2+(std::rand()%4));A(seed,1+(std::rand()%3));return;}
        if(kind==21){A(ITEM_POMEGRENADE,2+(std::rand()%3));A(seed,1+(std::rand()%3));return;}
        if(kind==16||kind==17){if(seed)A(seed,1+(std::rand()%3));}
    };
    auto wood_total=[&](){
        int total=0;
        for(int i=0;i<8;i++)if(is_wood_item(hotbar[i]))total+=hotbar_count[i];
        for(int i=0;i<32;i++)if(is_wood_item(inv[i]))total+=inv_count[i];
        return total;
    };
    auto take_wood=[&](int need){
        if(wood_total()<need)return false;
        int left=need;
        for(int i=0;i<8&&left>0;i++)if(is_wood_item(hotbar[i])){int n=std::min(left,hotbar_count[i]);hotbar_count[i]-=n;left-=n;if(hotbar_count[i]<=0){hotbar[i]=0;hotbar_count[i]=0;}}
        for(int i=0;i<32&&left>0;i++)if(is_wood_item(inv[i])){int n=std::min(left,inv_count[i]);inv_count[i]-=n;left-=n;if(inv_count[i]<=0){inv[i]=0;inv_count[i]=0;}}
        return true;
    };
    int drag_zone=-1, drag_idx=-1, mouse_x=W/2, mouse_y=H/2;
    float world_clock=0.0f;
    Player p; bool run=true; bool capture=true; bool jumpLatch=false; bool paused=false;
    auto teleport_to_biome=[&](int wanted){
        // Ring 4 begins outside the old R3 radius.  Scan the inner edge in a
        // deterministic circle so the debug keys always land on a valid
        // Colorful (14) or Masonry (15) tile, never in the ocean.
        for(int pass=0;pass<8;pass++){
            float r=1000000.0f+pass*25000.0f;
            for(int i=0;i<360;i++){
                float a=i*3.14159265f/180.0f;
                float x=std::cos(a)*r,y=std::sin(a)*r;
                GroundSample g;bp_ground_sample(x,y,(int)world_seed,0,0,0,&g);
                if(g.biome==wanted){
                    p.x=x;p.y=y;p.z=0.0f;p.vz=0.0f;p.yaw=a;p.pitch=-0.18f;
                    stones.ensure_around(p.x,p.y,3200.0f);
            clays.ensure_around(p.x,p.y,3200.0f);
                    return true;
                }
            }
        }
        return false;
    };
    int pause_page=0,pause_hover=-1;bool volume_drag=false;float master_volume=1.0f;
    bool riding=false;
    bool game_over=false,restart_game=false;
    bool naming_open=false;int naming_si=-1;std::string naming_text,naming_placeholder;int captured_count=0;

    if(choice.load){
        if(!load_game(save_path(game_slot),p,hotbar,hotbar_count,inv,inv_count,selected,wstate,captured_count,world_clock,world_seed,blocks,workbenches,chests,farms,settlements,npcs,ship,horses,deliveries,stones,clays,hotbar_grade,inv_grade)){
            /* a corrupt slot falls back to a fresh world */
        }
    }
    // New games keep the previous origin spawn, but ensure a random seed
    // does not put the player in the sea.
    if(!choice.load){
        float sx=0.0f;GroundSample sg;
        for(int i=0;i<20;i++){bp_ground_sample(sx,0.0f,(int)world_seed,0,0,0,&sg);if(sg.biome>=0)break;sx-=64.0f;}
        if(sg.biome<0)sx=std::min(0.0f,bp_coast_at(0.0f,(int)world_seed,0,0)-160.0f);
        p.x=sx;p.y=0.0f;
    }
    SDL_SetRelativeMouseMode(SDL_TRUE);
    SDL_CaptureMouse(SDL_TRUE);
    SDL_SetWindowMouseGrab(win, SDL_TRUE);
    SDL_ShowCursor(SDL_DISABLE);
    float pigeon_last_x=p.x,pigeon_last_y=p.y;
    GhostCam gc{p.x,p.y,56.0f,0.0f,-0.18f};
    bool ghost=false;
    SDL_SetRelativeMouseMode(SDL_FALSE);
    float last=SDL_GetTicks()/1000.0f;
    const bool PROF=std::getenv("BP_PROFILE")!=nullptr;
    const Uint64 PFREQ=SDL_GetPerformanceFrequency();
    double pacc[12]={},pmax[12]={};int pframe=0;size_t pscene=0;
    auto pmark=[&](int i,Uint64 &start){
        if(!PROF)return;Uint64 n=SDL_GetPerformanceCounter();double ms=(n-start)*1000.0/(double)PFREQ;pacc[i]+=ms;if(ms>pmax[i])pmax[i]=ms;start=n;
    };
    auto pscene_mark=[&](size_t n){if(PROF)pscene=std::max(pscene,n);};
    while(run){
        Uint64 pframe_start=SDL_GetPerformanceCounter();
        SDL_Event e;
        while(SDL_PollEvent(&e)){
            if(e.type==SDL_QUIT) run=false;
            if(game_over){
                if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT){
                    int gx,gy;logical_point(e.button.x,e.button.y,gx,gy);
                    int rx=W/2-170,ry=H/2+20,rw=340,rh=54;
                    if(gx>=rx&&gx<=rx+rw&&gy>=ry&&gy<=ry+rh){restart_game=true;run=false;}
                    else if(gx>=rx&&gx<=rx+rw&&gy>=ry+84&&gy<=ry+84+rh)run=false;
                }
                if(e.type==SDL_KEYDOWN&&(e.key.keysym.sym==SDLK_r||e.key.keysym.sym==SDLK_RETURN)){restart_game=true;run=false;}
                if(e.type==SDL_KEYDOWN&&(e.key.keysym.sym==SDLK_q||e.key.keysym.sym==SDLK_ESCAPE))run=false;
                continue;
            }
            if(naming_open){
                if(e.type==SDL_KEYDOWN){
                    SDL_Keycode k=e.key.keysym.sym;
                    if(k==SDLK_BACKSPACE&&!naming_text.empty())naming_text.pop_back();
                    else if(k==SDLK_SPACE&&naming_text.size()<24)naming_text+=' ';
                    else if(k>=SDLK_a&&k<=SDLK_z&&naming_text.size()<24){
                        bool sh=(SDL_GetModState()&KMOD_SHIFT)!=0;
                        char c=(char)('a'+(k-SDLK_a));if(sh)c=(char)(c-'a'+'A');naming_text+=c;
                    } else if(k>=SDLK_0&&k<=SDLK_9&&naming_text.size()<24){
                        naming_text+=(char)('0'+(k-SDLK_0));
                    }
                    if(k==SDLK_RETURN||k==SDLK_KP_ENTER){
                        std::string nm=naming_text.empty()?naming_placeholder:naming_text;
                        settlements.set_name(naming_si,nm);npcs.mark_settlement_conquered(naming_si,nm);ship.unlock_settlement(settlements,naming_si);
                        naming_open=false;SDL_StopTextInput();
                    }
                    if(k==SDLK_ESCAPE){
                        settlements.set_name(naming_si,naming_placeholder);
                        npcs.mark_settlement_conquered(naming_si,naming_placeholder);ship.unlock_settlement(settlements,naming_si);
                        naming_open=false;SDL_StopTextInput();
                    }
                }
                continue;
            }
            if(npc_menu){
                if(e.type==SDL_MOUSEMOTION){int gx,gy;logical_point(e.motion.x,e.motion.y,gx,gy);mouse_x=gx;mouse_y=gy;}
                if(e.type==SDL_KEYDOWN&&(e.key.keysym.sym==SDLK_e||e.key.keysym.sym==SDLK_ESCAPE)){
                    if(npc_drag_count>0){
                        if(npc_drag_zone==0)npcs.inv_add(open_npc,npc_drag_id,npc_drag_count,npc_drag_grade);
                        else add_drop(npc_drag_id,npc_drag_count,npc_drag_grade);
                    }
                    npc_drag_count=0;npc_drag_zone=-1;
                    npc_menu=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);continue;
                }
                int px=std::max(16,W/2-600),py=std::max(16,H/2-340),step=56,slotpx=50;
                int ix0=px+350,iy0=py+116,hoty=py+48,npcy=py+404;
                auto slot_at=[&](int &zone,int &idx)->bool{
                    for(int i=0;i<32;i++){int sx=ix0+(i%8)*step,sy=iy0+(i/8)*step;if(mouse_x>=sx&&mouse_x<sx+slotpx&&mouse_y>=sy&&mouse_y<sy+slotpx){zone=1;idx=i;return true;}}
                    for(int i=0;i<8;i++){int sx=ix0+i*step,sy=hoty;if(mouse_x>=sx&&mouse_x<sx+slotpx&&mouse_y>=sy&&mouse_y<sy+slotpx){zone=0;idx=i;return true;}}
                    for(int i=0;i<16;i++){int sx=ix0+(i%8)*step,sy=npcy+(i/8)*step;if(mouse_x>=sx&&mouse_x<sx+slotpx&&mouse_y>=sy&&mouse_y<sy+slotpx){zone=2;idx=i;return true;}}
                    return false;
                };
                if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT&&npc_drag_count==0){
                    int zone=-1,idx=-1;if(slot_at(zone,idx)){
                        if(zone==2){int id,ct,g=-1;if(npcs.inv_take(open_npc,idx,id,ct,&g)){npc_drag_id=id;npc_drag_count=ct;npc_drag_grade=g;npc_drag_zone=2;npc_drag_idx=idx;}}
                        else{int*id=(zone==0?&hotbar[idx]:&inv[idx]);int*ct=(zone==0?&hotbar_count[idx]:&inv_count[idx]);int*g=(zone==0?&hotbar_grade[idx]:&inv_grade[idx]);if(*id>0&&*ct>0){npc_drag_id=*id;npc_drag_count=*ct;npc_drag_grade=*g;npc_drag_zone=zone;npc_drag_idx=idx;*id=0;*ct=0;*g=-1;}}
                    }
                }
                if(e.type==SDL_MOUSEBUTTONUP&&e.button.button==SDL_BUTTON_LEFT&&npc_drag_count>0){
                    int zone=-1,idx=-1;bool over=slot_at(zone,idx);
                    bool done=false;
                    if(over){
                        if(zone==2&&npc_drag_zone!=2){done=npcs.inv_add(open_npc,npc_drag_id,npc_drag_count,npc_drag_grade);}
                        else if(zone!=2&&npc_drag_zone==2){add_drop(npc_drag_id,npc_drag_count,npc_drag_grade);done=true;}
                        else if(zone==npc_drag_zone&&idx==npc_drag_idx){
                            if(npc_drag_zone==2)npcs.inv_add(open_npc,npc_drag_id,npc_drag_count,npc_drag_grade);
                            else add_drop(npc_drag_id,npc_drag_count,npc_drag_grade);
                            done=true;
                        }
                    }
                    if(!done){
                        if(npc_drag_zone==2)npcs.inv_add(open_npc,npc_drag_id,npc_drag_count,npc_drag_grade);
                        else add_drop(npc_drag_id,npc_drag_count,npc_drag_grade);
                    }
                    npc_drag_count=0;npc_drag_zone=-1;npc_drag_idx=-1;npc_drag_grade=-1;
                }
                continue;
            }
            if(market_menu){
                if(e.type==SDL_MOUSEMOTION){int gx,gy;logical_point(e.motion.x,e.motion.y,gx,gy);mouse_x=gx;mouse_y=gy;continue;}
                if(e.type==SDL_MOUSEBUTTONDOWN||e.type==SDL_MOUSEBUTTONUP){int gx,gy;logical_point(e.button.x,e.button.y,gx,gy);mouse_x=gx;mouse_y=gy;}
                if(e.type==SDL_KEYDOWN&&(e.key.keysym.sym==SDLK_e||e.key.keysym.sym==SDLK_ESCAPE)){if(market_drag_count>0){add_drop(market_drag_id,market_drag_count,market_drag_grade);market_drag_count=0;}market_menu=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);continue;}
                if(e.type==SDL_MOUSEWHEEL){market_scroll=std::clamp(market_scroll-e.wheel.y,0,std::max(0,ship.sellables()-10));continue;}
                if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT){
                    int px=20,py=20,pw=1240,ph=680;int lx=px+20,slot=38,pad=4;
                    int hoty=py+50,invy=py+96,holdy=py+330;
                    int rx=px+470,rw=pw-490,gy=py+52,rowh=44,rows=10;
                    // Sell button first.
                    SDL_Rect sell{rx+rw/2-100,py+610,200,42};
                    if(mouse_x>=sell.x&&mouse_x<sell.x+sell.w&&mouse_y>=sell.y&&mouse_y<sell.y+sell.h){
                        int id=ship.sellable_id(market_selected);int coins=ship.sell_all(id);
                        if(coins>0)add_drop(ITEM_COIN,coins);
                        continue;
                    }
                    // Goods row.
                    if(mouse_x>=rx&&mouse_x<rx+rw&&mouse_y>=gy&&mouse_y<gy+rows*rowh){
                        int idx=market_scroll+(mouse_y-gy)/rowh;
                        if(idx>=0&&idx<ship.sellables()){market_selected=idx;continue;}
                    }
                    int zone=-1,idx=-1;
                    auto hit=[&](int z,int i,int x,int y){
                        if(mouse_x>=x&&mouse_x<x+slot&&mouse_y>=y&&mouse_y<y+slot){zone=z;idx=i;return true;}return false;
                    };
                    for(int i=0;i<8&&zone<0;i++)hit(0,i,lx+pad+i*(slot+pad),hoty);
                    for(int i=0;i<32&&zone<0;i++)hit(1,i,lx+pad+(i%8)*(slot+pad),invy+(i/8)*(slot+pad));
                    for(int i=0;i<32&&zone<0;i++)hit(2,i,lx+pad+(i%8)*(slot+pad),holdy+(i/8)*(slot+pad));
                    if(zone<0||market_drag_count>0)continue;
                    if(zone==2){int id,ct,gg;if(ship.hold_take(idx,id,ct,gg)){market_drag_id=id;market_drag_count=ct;market_drag_grade=gg;market_drag_zone=zone;market_drag_slot=idx;}}
                    else{int*id=(zone==0?&hotbar[idx]:&inv[idx]);int*ct=(zone==0?&hotbar_count[idx]:&inv_count[idx]);int*gg=(zone==0?&hotbar_grade[idx]:&inv_grade[idx]);if(*id>0&&*ct>0){market_drag_id=*id;market_drag_count=*ct;market_drag_grade=*gg;market_drag_zone=zone;market_drag_slot=idx;*id=0;*ct=0;*gg=-1;}}
                    continue;
                }
                if(e.type==SDL_MOUSEBUTTONUP&&e.button.button==SDL_BUTTON_LEFT&&market_drag_count>0){
                    int px=20,py=20,pw=1240,ph=680;int lx=px+20,slot=38,pad=4;
                    int hoty=py+50,invy=py+96,holdy=py+330;
                    int zone=-1,idx=-1;auto hit=[&](int z,int i,int x,int y){if(mouse_x>=x&&mouse_x<x+slot&&mouse_y>=y&&mouse_y<y+slot){zone=z;idx=i;return true;}return false;};
                    for(int i=0;i<8&&zone<0;i++)hit(0,i,lx+pad+i*(slot+pad),hoty);
                    for(int i=0;i<32&&zone<0;i++)hit(1,i,lx+pad+(i%8)*(slot+pad),invy+(i/8)*(slot+pad));
                    for(int i=0;i<32&&zone<0;i++)hit(2,i,lx+pad+(i%8)*(slot+pad),holdy+(i/8)*(slot+pad));
                    if(zone==2){if(ship.hold_add(market_drag_id,market_drag_count,market_drag_grade)){market_drag_count=0;market_drag_id=0;market_drag_grade=-1;market_drag_zone=-1;market_drag_slot=-1;}}
                    else if(zone==0||zone==1){
                        int*id=(zone==0?&hotbar[idx]:&inv[idx]);int*ct=(zone==0?&hotbar_count[idx]:&inv_count[idx]);int*gg=(zone==0?&hotbar_grade[idx]:&inv_grade[idx]);
                        if(*id==0){*id=market_drag_id;*ct=market_drag_count;*gg=market_drag_grade;market_drag_count=0;market_drag_id=0;market_drag_grade=-1;market_drag_zone=-1;market_drag_slot=-1;}
                        else if(*id==market_drag_id){int n=std::min(100-*ct,market_drag_count);if(*gg>=0&&market_drag_grade>=0)*gg=quality_merge(*gg,*ct,market_drag_grade,n);*ct+=n;market_drag_count-=n;if(market_drag_count<=0){market_drag_id=0;market_drag_grade=-1;market_drag_zone=-1;market_drag_slot=-1;}}
                    }
                    continue;
                }
                continue;
            }
            if(field_menu){
                if(e.type==SDL_MOUSEMOTION){int gx,gy;logical_point(e.motion.x,e.motion.y,gx,gy);mouse_x=gx;mouse_y=gy;}
                if(e.type==SDL_KEYDOWN&&(e.key.keysym.sym==SDLK_b||e.key.keysym.sym==SDLK_ESCAPE)){field_menu=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);continue;}
                if(e.type==SDL_MOUSEWHEEL){field_zoom=std::clamp(field_zoom*(e.wheel.y>0?1.15f:1.0f/1.15f),0.45f,2.8f);continue;}
                Settlement* sm=settlements.get_mut(field_si);
                if(sm){
                    int scale=(int)(32*field_zoom);int tx=(int)std::floor((field_cam_x+(mouse_x-W/2)/field_zoom)/32);
                    int ty=(int)std::floor((field_cam_y+(mouse_y-H/2)/field_zoom)/32);
                    // Toolbar at the bottom.
                    if(mouse_y>H-100){
                        if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==1){
                            for(int i=0;i<2;i++){int bx=W/2-170+i*180;if(mouse_x>=bx&&mouse_x<bx+160){field_tool=i;break;}}
                        }
                        continue;
                    }
                    if(e.type==SDL_MOUSEBUTTONDOWN&&(e.button.button==1||e.button.button==3)){
                        field_drag=true;field_erase=(e.button.button==3);field_drag_moved=false;field_start_tx=tx;field_start_ty=ty;continue;
                    }
                    if(e.type==SDL_MOUSEMOTION&&field_drag){if(std::abs(tx-field_start_tx)>0||std::abs(ty-field_start_ty)>0)field_drag_moved=true;continue;}
                    if(e.type==SDL_MOUSEBUTTONUP&&field_drag&&(e.button.button==1||e.button.button==3)){
                        int x0=std::min(tx,field_start_tx),x1=std::max(tx,field_start_tx);
                        int y0=std::min(ty,field_start_ty),y1=std::max(ty,field_start_ty);
                        if(!field_drag_moved){x1=x0;y1=y0;}
                        int maxgroup=0;for(auto&f:sm->fields)maxgroup=std::max(maxgroup,f.group);int newgroup=maxgroup+1;
                        bool multi=(field_drag_moved||x0!=x1||y0!=y1);int merge_group=multi?newgroup:-1;
                        for(int yy=y0;yy<=y1;yy++)for(int xx=x0;xx<=x1;xx++){
                            float wx=xx*32.0f+16.0f,wy=yy*32.0f+16.0f;
                            if(std::hypot(wx-sm->x,wy-sm->y)>sm->clear_radius)continue;
                            SettlementField* found=nullptr;
                            for(auto&f:sm->fields)if(f.tx==xx&&f.ty==yy){found=&f;break;}
                            if(field_erase){if(found){int gg=found->group;for(auto&f2:sm->fields)if(f2.group==gg)f2.active=false;}continue;}
                            if(!found){
                                SettlementField nf{xx,yy,-1,1,0.0f,merge_group>=0?merge_group:newgroup,field_tool==1?-1:field_crop,true,field_tool,false};
                                nf.kind=-1;sm->fields.push_back(nf);sm->field_owner.push_back(-1);
                            } else {
                                // A plain click on an orchard must never cycle
                                // it into a crop field. Its tree icon is fixed.
                                if(!multi&&found->type==1){field_drag=false;continue;}
                                int gg=found->group;int target=field_tool==1?-1:field_crop;
                                if(!multi){
                                    static const int crops[18]={0,1,2,3,4,5,6,7,8,9,10,11,16,17,18,19,20,21};
                                    int cur=found->target_kind;int pos=-1;for(int q=0;q<18;q++)if(crops[q]==cur)pos=q;
                                    for(int step=1;step<18;step++){int cand=crops[(pos+step+18)%18];if(biome_allows_crop(cand,found->tx,found->ty)){target=cand;break;}}
                                }
                                for(auto&f2:sm->fields)if(f2.group==gg){
                                    f2.active=true;f2.type=field_tool;f2.target_kind=target;if(merge_group>=0)f2.group=merge_group;
                                    if(field_tool==1){f2.kind=-1;}
                                }
                            }
                        }
                        if(!field_erase&&(multi||sm->fields.size()>0)){
                            int gg=merge_group>=0?merge_group:newgroup;
                            if(field_tool==1)npcs.assign_orchard_group(field_si,gg);
                            else npcs.assign_group(field_si,gg);
                        }
                        field_drag=false;continue;
                    }
                }
                continue;
            }
            if(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_b&&!inventory&&!crafting&&!workbench_menu&&!chest_menu&&!npc_menu&&!jobs_menu&&!field_menu&&!paused&&!game_over&&!naming_open){
                int si=settlements.conquered_area_index(p.x,p.y);
                if(si>=0){field_menu=true;field_si=si;field_cam_x=p.x;field_cam_y=p.y;field_zoom=1.0f;field_tool=0;field_crop=settlements.get(si)->food_kind;SDL_SetRelativeMouseMode(SDL_FALSE);SDL_ShowCursor(SDL_DISABLE);}
                continue;
            }
            if(jobs_menu){
                if(e.type==SDL_MOUSEMOTION){int gx,gy;logical_point(e.motion.x,e.motion.y,gx,gy);mouse_x=gx;mouse_y=gy;}
                if(e.type==SDL_KEYDOWN&&(e.key.keysym.sym==SDLK_e||e.key.keysym.sym==SDLK_ESCAPE)){jobs_menu=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);continue;}
                if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT){
                    Settlement* sm=settlements.get_mut(jobs_si);
                    if(sm){
                        static const char*keys[8]={"farmers","loggers","artisans","researchers","doctors","deliverymen","brewers","miners"};
                        int total=npcs.conquered_workers(jobs_si);
                        int used=0;for(int j=0;j<8;j++)used+=sm->jobs[j];
                        int px=W/2-310,py=H/2-180;
                        for(int i=0;i<8;i++){
                            int col=i/4,row=i%4;int lx=px+22+col*316,ry=py+66+row*52;
                            int minus=lx+170,plus=lx+218;
                            if(mouse_x>=minus&&mouse_x<minus+38&&mouse_y>=ry&&mouse_y<ry+34&&sm->jobs[i]>0){sm->jobs[i]--;npcs.sync_jobs(jobs_si,sm->jobs);}
                            if(mouse_x>=plus&&mouse_x<plus+38&&mouse_y>=ry&&mouse_y<ry+34&&used<total){sm->jobs[i]++;npcs.sync_jobs(jobs_si,sm->jobs);}
                        }
                    }
                }
                continue;
            }
            if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_F11){set_fullscreen(!fullscreen);continue;}
            if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_ESCAPE){
                if(npc_menu){npc_menu=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);continue;}
                if(jobs_menu){jobs_menu=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);continue;}
                if(paused){
                    if(pause_page==1){pause_page=0;continue;}
                    paused=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);continue;
                }
                paused=!paused;
                if(paused){
                    worldmap.close();inventory=false;crafting=false;workbench_menu=false;
                    if(chest_menu){chests.set_open(open_chest,false);chest_menu=false;open_chest=-1;if(chest_held_count>0){add_drop(chest_held_id,chest_held_count,chest_held_grade);chest_held_count=0;chest_held_id=0;chest_held_grade=-1;}}
                    pause_page=0;pause_hover=-1;volume_drag=false;
                    SDL_SetRelativeMouseMode(SDL_FALSE);SDL_ShowCursor(SDL_DISABLE);
                    int gmx=0,gmy=0;SDL_GetMouseState(&gmx,&gmy);logical_point(gmx,gmy,mouse_x,mouse_y);
                }else{
                    SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);
                }
                capture=true;
                continue;
            }
            if(paused){
                int lx,ly;logical_point(e.type==SDL_MOUSEMOTION?e.motion.x:(e.type==SDL_MOUSEBUTTONDOWN||e.type==SDL_MOUSEBUTTONUP?e.button.x:mouse_x),
                                        e.type==SDL_MOUSEMOTION?e.motion.y:(e.type==SDL_MOUSEBUTTONDOWN||e.type==SDL_MOUSEBUTTONUP?e.button.y:mouse_y),lx,ly);
                if(e.type==SDL_MOUSEMOTION||e.type==SDL_MOUSEBUTTONDOWN||e.type==SDL_MOUSEBUTTONUP){mouse_x=lx;mouse_y=ly;}
                int mpx=W/2-160,mpy=H/2-146,opx=W/2-180,opy=H/2-123;
                SDL_Rect main_rects[4]={{mpx+40,mpy+62,240,40},{mpx+40,mpy+110,240,40},{mpx+40,mpy+158,240,40},{mpx+40,mpy+206,240,40}};
                SDL_Rect volume{opx+36,opy+68,288,40},full_btn{opx+36,opy+116,288,40},back_btn{opx+36,opy+174,288,40};
                pause_hover=-1;
                if(pause_page==0){for(int i=0;i<4;i++)if(mouse_x>=main_rects[i].x&&mouse_x<main_rects[i].x+main_rects[i].w&&mouse_y>=main_rects[i].y&&mouse_y<main_rects[i].y+main_rects[i].h)pause_hover=i;}
                else{if(mouse_x>=volume.x&&mouse_x<volume.x+volume.w&&mouse_y>=volume.y&&mouse_y<volume.y+volume.h)pause_hover=0;else if(mouse_x>=full_btn.x&&mouse_x<full_btn.x+full_btn.w&&mouse_y>=full_btn.y&&mouse_y<full_btn.y+full_btn.h)pause_hover=1;else if(mouse_x>=back_btn.x&&mouse_x<back_btn.x+back_btn.w&&mouse_y>=back_btn.y&&mouse_y<back_btn.y+back_btn.h)pause_hover=2;}
                if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT){
                    if(pause_page==0){
                        if(pause_hover==0){paused=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);}
                        else if(pause_hover==1)pause_page=1;
                        else if(pause_hover==2){p.max_health=100.0f;p.health=p.max_health;p.hunger=std::max(p.hunger,60.0f);p.hurt_flash=0.0f;p.x=0.0f;p.y=0.0f;p.z=0.0f;p.vz=0.0f;game_over=false;paused=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);}
                        else if(pause_hover==3)run=false;
                    }else{
                        if(pause_hover==0){volume_drag=true;master_volume=std::clamp((mouse_x-volume.x)/(float)volume.w,0.0f,1.0f);}
                        else if(pause_hover==1)set_fullscreen(!fullscreen);
                        else if(pause_hover==2)pause_page=0;
                    }
                }
                if(e.type==SDL_MOUSEBUTTONUP&&e.button.button==SDL_BUTTON_LEFT)volume_drag=false;
                if(e.type==SDL_MOUSEMOTION&&volume_drag&&pause_page==1)master_volume=std::clamp((mouse_x-volume.x)/(float)volume.w,0.0f,1.0f);
                if(e.type==SDL_KEYDOWN){
                    if(e.key.keysym.sym==SDLK_ESCAPE){if(pause_page==1)pause_page=0;else{paused=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);}}
                    else if(pause_page==0&&e.key.keysym.sym==SDLK_o)pause_page=1;
                    else if(pause_page==0&&e.key.keysym.sym==SDLK_r){p.max_health=100.0f;p.health=p.max_health;p.hunger=std::max(p.hunger,60.0f);p.hurt_flash=0.0f;p.x=0.0f;p.y=0.0f;p.z=0.0f;p.vz=0.0f;game_over=false;paused=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);}
                    else if(pause_page==0&&e.key.keysym.sym==SDLK_q)run=false;
                }
                continue;
            }            // Ranged weapons use the raw mouse directly: right button holds
            // the sight line, left fires (bow charges and fires on release).
            if(!inventory&&!crafting&&!workbench_menu&&!chest_menu&&!market_menu&&!paused&&is_ranged_weapon(hotbar[selected])){
                if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_RIGHT){wstate.aim=true;continue;}
                if(e.type==SDL_MOUSEBUTTONUP&&e.button.button==SDL_BUTTON_RIGHT){wstate.aim=false;continue;}
                if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT){
                    if(hotbar[selected]==ITEM_BOW){wstate.bow_holding=true;wstate.bow_charge=0.0f;}
                    else{
                        {
                            int ammo_tmp=count_item(ITEM_AMMO),arrow_tmp=count_item(ITEM_ARROW);
                            ranged.fire(hotbar[selected],WeaponCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},wstate,p.axe_skill,ammo_tmp,arrow_tmp);
                            int used=count_item(ITEM_AMMO)-ammo_tmp;if(used>0)consume_item(ITEM_AMMO,used);
                            int ua=count_item(ITEM_ARROW)-arrow_tmp;if(ua>0)consume_item(ITEM_ARROW,ua);
                        }
                    }
                    continue;
                }
                if(e.type==SDL_MOUSEBUTTONUP&&e.button.button==SDL_BUTTON_LEFT&&wstate.bow_holding){
                    {
                        int ammo_tmp=count_item(ITEM_AMMO),arrow_tmp=count_item(ITEM_ARROW);
                        ranged.fire(ITEM_BOW,WeaponCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},wstate,p.axe_skill,ammo_tmp,arrow_tmp);
                        int used=count_item(ITEM_AMMO)-ammo_tmp;if(used>0)consume_item(ITEM_AMMO,used);
                        int ua=count_item(ITEM_ARROW)-arrow_tmp;if(ua>0)consume_item(ITEM_ARROW,ua);
                    }
                    wstate.bow_holding=false;wstate.bow_charge=0.0f;
                    continue;
                }
            }
            if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_m && !paused){
                worldmap.toggle(p.x,p.y);
                if(worldmap.is_open()){
                    inventory=false;crafting=false;workbench_menu=false;
                    if(chest_menu){chests.set_open(open_chest,false);chest_menu=false;open_chest=-1;}
                    SDL_SetRelativeMouseMode(SDL_FALSE);SDL_ShowCursor(SDL_DISABLE);
                    int gmx=0,gmy=0;SDL_GetMouseState(&gmx,&gmy);worldmap.mouse_move(gmx,gmy);
                }else{
                    SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);
                }
                capture=true;
            }
            if(worldmap.is_open()){
                if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_ESCAPE){
                    worldmap.close();SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);
                }
                if(e.type==SDL_MOUSEMOTION){int gx,gy;logical_point(e.motion.x,e.motion.y,gx,gy);worldmap.mouse_move(gx,gy);}
                if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT){int gx,gy;logical_point(e.button.x,e.button.y,gx,gy);worldmap.mouse_down(gx,gy,W,H,settlements,ship.anchor_x(),ship.anchor_y());}
                if(e.type==SDL_MOUSEBUTTONUP&&e.button.button==SDL_BUTTON_LEFT){int gx,gy;logical_point(e.button.x,e.button.y,gx,gy);worldmap.mouse_up(gx,gy,W,H,settlements,ship.anchor_x(),ship.anchor_y());}
                if(e.type==SDL_MOUSEWHEEL){ worldmap.zoom(e.wheel.y>0?1.16f:1.0f/1.16f); }
                continue;
            }
            if(e.type==SDL_KEYDOWN){
                if(e.key.keysym.sym>=SDLK_1&&e.key.keysym.sym<=SDLK_8)selected=(int)(e.key.keysym.sym-SDLK_1);
                if(e.key.keysym.sym==SDLK_F1){capture=!capture;SDL_SetRelativeMouseMode(capture?SDL_TRUE:SDL_FALSE);SDL_ShowCursor(capture?SDL_DISABLE:SDL_ENABLE);}
            }
            if(!FREEZE && e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_p){FACE_DEBUG=!FACE_DEBUG;}
            if(!FREEZE && e.type==SDL_KEYDOWN && !inventory && !crafting &&
               !(e.key.keysym.sym>=SDLK_1&&e.key.keysym.sym<=SDLK_8) && e.key.keysym.sym!=SDLK_c && e.key.keysym.sym!=SDLK_m) adjust_hand(e.key.keysym.sym);
            if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_F5){
                teleport_to_biome(14); // Colorful Forest
            }
            if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_F9){
                save_game(save_path(game_slot),p,hotbar,hotbar_count,inv,inv_count,hotbar_grade,inv_grade,selected,wstate,captured_count,world_clock,world_seed,blocks,workbenches,chests,farms,settlements,npcs,ship,horses,deliveries,stones,clays);
            }
            if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_F3){
                teleport_to_biome(15); // Masonry stone biome
            }
            if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_F4){p.x=100000.0f;p.y=-395000.0f;p.z=0.0f;}
            if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_F6){p.x=100000.0f;p.y=-495000.0f;p.z=0.0f;}
            if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_F7){int si=settlements.nearest(p.x,p.y);const Settlement*st=settlements.get(si);if(st){p.x=st->x;p.y=st->y;p.z=0.0f;}}
            if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_e){
                if(market_menu){if(market_drag_count>0){add_drop(market_drag_id,market_drag_count,market_drag_grade);market_drag_count=0;}market_menu=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);continue;}
                if(riding){float hx,hy;if(horses.mounted_position(hx,hy)){p.x=hx-28.0f;p.y=hy;}horses.dismount();riding=false;p.z=0.0f;p.vz=0.0f;continue;}
                {int hi=horses.nearest(p.x,p.y,190.0f);if(hi>=0){horses.mount(hi);riding=true;float hx,hy;horses.mounted_position(hx,hy);p.x=hx;p.y=hy;p.z=62.0f;p.vz=0.0f;continue;}}
                if(npc_menu){npc_menu=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);continue;}
                if(jobs_menu){jobs_menu=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);continue;}
                if(ship.near(p.x,p.y,260.0f)){market_menu=true;market_selected=0;market_scroll=0;inventory=false;crafting=false;workbench_menu=false;SDL_SetRelativeMouseMode(SDL_FALSE);SDL_ShowCursor(SDL_DISABLE);continue;}
                int jp=workbenches.jobs_post_near(p.x,p.y,140.0f);
                if(jp>=0){
                    int si=settlements.conquered_area_index(p.x,p.y);
                    if(si>=0){jobs_menu=true;jobs_si=si;inventory=false;crafting=false;workbench_menu=false;SDL_SetRelativeMouseMode(SDL_FALSE);SDL_ShowCursor(SDL_DISABLE);}
                    continue;
                }
                if(chest_menu){
                    chests.set_open(open_chest,false);chest_menu=false;open_chest=-1;
                    if(chest_held_count>0){add_drop(chest_held_id,chest_held_count,chest_held_grade);chest_held_count=0;chest_held_id=0;chest_held_grade=-1;}
                } else {
                    int ci=chests.nearest(p.x,p.y,110.0f);
                    if(ci>=0){chest_menu=true;open_chest=ci;chests.set_open(ci,true);inventory=false;crafting=false;workbench_menu=false;}
                    else if(workbench_menu){workbench_menu=false;}
                    else if(workbenches.near(p.x,p.y,140.0f)){workbench_menu=true;inventory=false;crafting=false;wb_scroll=0;}
                    else {inventory=!inventory;if(inventory)crafting=false;if(!inventory)capture=true;}
                }
            }
            if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_c){workbench_menu=false;if(chest_menu){chests.set_open(open_chest,false);chest_menu=false;open_chest=-1;if(chest_held_count>0){add_drop(chest_held_id,chest_held_count,chest_held_grade);chest_held_count=0;chest_held_id=0;chest_held_grade=-1;}}crafting=!crafting;if(crafting){inventory=false;}capture=true;}
            if(e.type==SDL_MOUSEWHEEL){
                if(workbench_menu)wb_scroll=std::clamp(wb_scroll-e.wheel.y,0,5);
                else selected=(selected-e.wheel.y+8)%8;
            }
            if((inventory||crafting||workbench_menu||chest_menu||npc_menu||jobs_menu||market_menu) && e.type==SDL_MOUSEMOTION){mouse_x=std::clamp(mouse_x+e.motion.xrel,0,W-1);mouse_y=std::clamp(mouse_y+e.motion.yrel,0,H-1);}
            if(crafting && e.type==SDL_MOUSEBUTTONDOWN && e.button.button==1){
                int px=W/2-330,py=H/2-190;
                if(mouse_x>=px+40&&mouse_x<=px+430&&mouse_y>=py+210&&mouse_y<=py+270){
                    int total=0;
                    for(int i=0;i<8;i++)if(is_wood_item(hotbar[i]))total+=hotbar_count[i];
                    for(int i=0;i<32;i++)if(is_wood_item(inv[i]))total+=inv_count[i];
                    if(total>=100){
                        int left=100;
                        for(int i=0;i<8&&left>0;i++)if(is_wood_item(hotbar[i])){int n=std::min(left,hotbar_count[i]);hotbar_count[i]-=n;left-=n;if(hotbar_count[i]<=0){hotbar[i]=0;hotbar_count[i]=0;}}
                        for(int i=0;i<32&&left>0;i++)if(is_wood_item(inv[i])){int n=std::min(left,inv_count[i]);inv_count[i]-=n;left-=n;if(inv_count[i]<=0){inv[i]=0;inv_count[i]=0;}}
                        add_drop(ITEM_WORKBENCH,1);
                    }
                }
            }
            if(chest_menu && e.type==SDL_MOUSEBUTTONDOWN && (e.button.button==1||e.button.button==3)){
                ChestEntity* ch=chests.get(open_chest);if(!ch){chest_menu=false;open_chest=-1;}
                else{
                    const int slot=40,pad=5,filterH=28;
                    int pw=8*slot+9*pad;
                    int chestH=8*slot+9*pad, playerH=5*slot+6*pad;
                    int totalH=22+filterH+chestH+12+22+playerH+14;
                    int x0=W/2-pw/2,y0=H/2-totalH/2;
                    int ax=x0+pw/2-70,ay=y0+26;
                    if(mouse_y>=ay-10&&mouse_y<=ay+18&&mouse_x>=ax&&mouse_x<=ax+140){
                        if(mouse_x<ax+28)chests.cycle_filter(open_chest,-1);
                        else if(mouse_x>ax+112)chests.cycle_filter(open_chest,1);
                        continue;
                    }
                    int zone=-1,idx=-1;
                    int cy0=y0+22+filterH+pad, py0=y0+22+filterH+chestH+12+22+pad;
                    if(mouse_x>=x0+pad&&mouse_x<x0+pad+8*slot&&mouse_y>=cy0&&mouse_y<cy0+8*slot){
                        int ix=(mouse_x-(x0+pad))/(slot+pad),iy=(mouse_y-cy0)/(slot+pad);
                        if(ix>=0&&ix<8&&iy>=0&&iy<8){zone=0;idx=iy*8+ix;}
                    } else if(mouse_x>=x0+pad&&mouse_x<x0+pad+8*slot&&mouse_y>=py0&&mouse_y<py0+5*slot){
                        int ix=(mouse_x-(x0+pad))/(slot+pad),iy=(mouse_y-py0)/(slot+pad);
                        if(ix>=0&&ix<8&&iy>=0&&iy<5){zone=1;idx=iy*8+ix;}
                    }
                    if(zone<0)continue;
                    int* id;int* ct;int* gr;
                    if(zone==0){id=&ch->ids[idx];ct=&ch->counts[idx];gr=&ch->grades[idx];}
                    else if(idx<8){id=&hotbar[idx];ct=&hotbar_count[idx];gr=&hotbar_grade[idx];}
                    else{id=&inv[idx-8];ct=&inv_count[idx-8];gr=&inv_grade[idx-8];}
                    if(zone==0&&chest_held_count>0&&!chests.accepts(open_chest,chest_held_id))continue;
                    if(e.button.button==3){
                        if(chest_held_count<=0&&*ct>0){int n=(*ct+1)/2;chest_held_id=*id;chest_held_count=n;chest_held_grade=*gr;*ct-=n;if(*ct<=0){*id=0;*ct=0;*gr=-1;}}
                        else if(chest_held_count>0&&*ct==0){*id=chest_held_id;*ct=1;*gr=chest_held_grade;chest_held_count--;if(chest_held_count<=0){chest_held_id=0;chest_held_grade=-1;}}
                    } else if(chest_held_count<=0){
                        if(*ct>0){chest_held_id=*id;chest_held_count=*ct;chest_held_grade=*gr;*id=0;*ct=0;*gr=-1;}
                    } else {
                        if(*ct==0){*id=chest_held_id;*ct=chest_held_count;*gr=chest_held_grade;chest_held_id=0;chest_held_count=0;chest_held_grade=-1;}
                        else if(*id==chest_held_id){int old=*ct;int n=std::min(100-*ct,chest_held_count);if(*gr>=0&&chest_held_grade>=0)*gr=quality_merge(*gr,old,chest_held_grade,n);*ct+=n;chest_held_count-=n;if(chest_held_count<=0){chest_held_id=0;chest_held_grade=-1;}}
                        else {std::swap(*id,chest_held_id);std::swap(*ct,chest_held_count);std::swap(*gr,chest_held_grade);}
                    }
                }
            }
            if(workbench_menu && e.type==SDL_MOUSEBUTTONDOWN && e.button.button==1){
                int px=W/2-360,py=H/2-210;
                int costs[9]={50,100,100,50,25,50,50,75,75};int items[9]={ITEM_CAMPFIRE,ITEM_ARTISAN_TABLE,ITEM_BREWER_TABLE,ITEM_CHEST,ITEM_SHOVEL,ITEM_JOBS_POST,ITEM_HITCHING_POST,ITEM_PIGEON_COOP,ITEM_PICKAXE};
                for(int r=0;r<4;r++){
                    int i=wb_scroll+r;if(i>=9)break;
                    int by=py+108+r*70;
                    if(mouse_x>=px+500&&mouse_x<=px+660&&mouse_y>=by&&mouse_y<=by+48){
                        if(take_wood(costs[i]))add_drop(items[i],1);
                    }
                }
            }
            if(inventory && e.type==SDL_MOUSEBUTTONDOWN && e.button.button==1){
                int px=W/2-460,py=H/2-270,tx=px+340,ty=py+16;int gx=tx,gy=py+100;int hit=-1,zone=-1;
                if(mouse_y>=ty+22&&mouse_y<ty+22+54){int i=(mouse_x-tx)/(54+6);if(i>=0&&i<8){hit=i;zone=0;}}
                else if(mouse_x>=gx&&mouse_y>=gy){int ix=(mouse_x-gx)/60,iy=(mouse_y-gy)/60;if(ix>=0&&ix<8&&iy>=0&&iy<4){hit=iy*8+ix;zone=1;}}
                if(zone>=0){drag_zone=zone;drag_idx=hit;}
            }
            if(inventory && e.type==SDL_MOUSEBUTTONUP && e.button.button==1 && drag_zone>=0){
                int px=W/2-460,py=H/2-270,tx=px+340,ty=py+16;int gx=tx,gy=py+100;int hit=-1,zone=-1;
                if(mouse_y>=ty+22&&mouse_y<ty+22+54){int i=(mouse_x-tx)/(54+6);if(i>=0&&i<8){hit=i;zone=0;}}
                else if(mouse_x>=gx&&mouse_y>=gy){int ix=(mouse_x-gx)/60,iy=(mouse_y-gy)/60;if(ix>=0&&ix<8&&iy>=0&&iy<4){hit=iy*8+ix;zone=1;}}
                if(zone>=0){int*src=(drag_zone==0?&hotbar[drag_idx]:&inv[drag_idx]);int*dst=(zone==0?&hotbar[hit]:&inv[hit]);int tmp=*src;*src=*dst;*dst=tmp;}
                drag_zone=-1;drag_idx=-1;
            }
            if(!FREEZE && e.type==SDL_MOUSEMOTION && capture && !crafting && !inventory && !workbench_menu && !chest_menu && !paused){
                if(ghost){gc.yaw+=e.motion.xrel*0.0032f;gc.pitch=std::max(-PITCH_LIMIT,std::min(PITCH_LIMIT,gc.pitch-e.motion.yrel*0.0028f));}
                else {p.yaw+=e.motion.xrel*0.0032f;p.pitch=std::max(-PITCH_LIMIT,std::min(PITCH_LIMIT,p.pitch-e.motion.yrel*0.0028f));}
            }
            // Left-click a CONQUERED person to open their card/inventory.
            if(!npc_menu && !workbench_menu && !chest_menu && !market_menu && !inventory && !crafting && !paused &&
               e.type==SDL_MOUSEBUTTONDOWN && e.button.button==SDL_BUTTON_LEFT && capture){
                int ni=npcs.pick_conquered(NpcCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},6.0f*BLOCK);
                if(ni>=0){npc_menu=true;open_npc=ni;SDL_SetRelativeMouseMode(SDL_FALSE);SDL_ShowCursor(SDL_DISABLE);continue;}
            }
            bool farmAction=false;
            if(!workbench_menu && !chest_menu && !inventory && !crafting && !paused &&
               e.type==SDL_MOUSEBUTTONDOWN && (e.button.button==1||e.button.button==3) && capture){
                BlockCamera bc{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch};BlockHit bh;
                if(blocks.raycast(bc,6.0f*BLOCK,bh)){
                    int tx=bh.bx,ty=bh.by;
                    int sel=hotbar[selected];
                    if(sel==ITEM_SHOVEL){
                        if(farms.till(tx,ty)){p.swing_anim=SWING_ANIM;farmAction=true;}
                    } else {
                        // Harvest mature crops first, even when a seed is held.
                        int cropKind=-1;
                        if(farms.harvest(tx,ty,cropKind)||settlements.harvest_at(tx,ty,cropKind)){
                            add_farm_yield(cropKind,p.farming_skill);p.farming_skill=std::min(8.0f,p.farming_skill+0.01f);farmAction=true;
                        } else {
                            int kind=seed_kind(sel);
                            if(kind>=0&&hotbar_count[selected]>0&&biome_allows_crop(kind,tx,ty)){
                                bool ok=farms.plant(tx,ty,kind)||settlements.plant_at(tx,ty,kind);
                                if(ok){hotbar_count[selected]--;if(hotbar_count[selected]<=0){hotbar[selected]=0;hotbar_count[selected]=0;}p.farming_skill=std::min(8.0f,p.farming_skill+0.01f);farmAction=true;}
                            }
                        }
                    }
                }
            }
            // Breeding: three wheat in the selected hand.  First click picks
            // the first horse, second click a nearby second horse.  A valid pair
            // starts the heart animation and consumes the three wheat.
            if(!workbench_menu && !chest_menu && !inventory && !crafting && !riding && !paused &&
               e.type==SDL_MOUSEBUTTONDOWN && e.button.button==SDL_BUTTON_LEFT && capture &&
               hotbar[selected]==ITEM_WHEAT && hotbar_count[selected]>=3){
                int hi=horses.pick(p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch,6.0f*BLOCK);
                if(hi>=0){
                    int br=horses.breed_click(hi,p.x,p.y,hotbar_count[selected]);
                    if(br==1){
                        hotbar_count[selected]-=3;
                        if(hotbar_count[selected]<=0){hotbar[selected]=0;hotbar_count[selected]=0;}
                    }
                    continue;
                }
            }
            bool plantPicked=false;
            if(!workbench_menu && !chest_menu && !farmAction && e.type==SDL_MOUSEBUTTONDOWN && capture && !inventory &&
               (e.button.button==SDL_BUTTON_LEFT||e.button.button==SDL_BUTTON_RIGHT)){
                PlantHarvest ph; float nowp=SDL_GetTicks()/1000.0f;
                if(plants.harvest(PlantCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},nowp,220.0f,ph)){
                    add_harvest(ph);
                    p.farming_skill=std::min(8.0f,p.farming_skill+0.01f); // Python gain_farming(0.02) * FARM_SLOW 0.5
                    plantPicked=true;
                }
            }
            bool foodEaten=false;
            if(!workbench_menu && !chest_menu && !farmAction && !plantPicked && e.type==SDL_MOUSEBUTTONDOWN && capture && !inventory &&
               e.button.button==SDL_BUTTON_LEFT && is_food_item(hotbar[selected]) && hotbar_count[selected]>0){
                // Python: player.eat(g.eat_restore), where eat_restore is 35.
                p.hunger=std::min(p.max_hunger,p.hunger+35.0f);
                hotbar_count[selected]--;
                if(hotbar_count[selected]<=0){hotbar[selected]=0;hotbar_count[selected]=0;}
                foodEaten=true;
            }
            if(!plantPicked && !foodEaten && !farmAction && !workbench_menu && !chest_menu && e.type==SDL_MOUSEBUTTONDOWN && capture && !inventory && !crafting &&
               e.button.button==SDL_BUTTON_RIGHT && hotbar[selected]==ITEM_CHEST && hotbar_count[selected]>0){
                BlockCamera bc{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch};BlockHit bh;
                if(blocks.raycast(bc,6.0f*BLOCK,bh)){
                    int tx=bh.bx,ty=bh.by,tz=bh.bz;if(bh.block){tx+=bh.nx;ty+=bh.ny;tz+=bh.nz;}else tz=0;
                    if(tz==0&&!blocks.occupied(tx,ty,0)&&!workbenches.occupied(tx,ty,0)&&!chests.occupied(tx,ty)&&
                       !chests.overlaps_player(tx,ty,p.x,p.y,p.z,12.0f,58.0f)){
                        if(chests.place(tx,ty)){hotbar_count[selected]--;if(hotbar_count[selected]<=0){hotbar[selected]=0;hotbar_count[selected]=0;}}
                    }
                }
            }
            if(!plantPicked && !foodEaten && !farmAction && !workbench_menu && !chest_menu && e.type==SDL_MOUSEBUTTONDOWN && capture && !inventory && !crafting &&
               e.button.button==SDL_BUTTON_RIGHT &&
               (hotbar[selected]==ITEM_WORKBENCH||hotbar[selected]==ITEM_ARTISAN_TABLE||
                hotbar[selected]==ITEM_BREWER_TABLE||hotbar[selected]==ITEM_CAMPFIRE||hotbar[selected]==ITEM_JOBS_POST||hotbar[selected]==ITEM_HITCHING_POST||hotbar[selected]==ITEM_PIGEON_COOP) && hotbar_count[selected]>0){
                int item=hotbar[selected];
                int kind=item==ITEM_WORKBENCH?0:(item==ITEM_ARTISAN_TABLE?1:(item==ITEM_BREWER_TABLE?2:(item==ITEM_JOBS_POST?4:(item==ITEM_HITCHING_POST?5:(item==ITEM_PIGEON_COOP?6:3)))));
                BlockCamera bc{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch};
                BlockHit bh;
                if(blocks.raycast(bc,6.0f*BLOCK,bh)){
                    int tx=bh.bx,ty=bh.by,tz=bh.bz;
                    if(bh.block){tx+=bh.nx;ty+=bh.ny;tz+=bh.nz;}
                    else tz=0;
                    int rot=(std::abs(std::cos(p.yaw))>=std::abs(std::sin(p.yaw)))?0:1;
                    bool free=true;
                    int c[2][2];c[0][0]=tx;c[0][1]=ty;c[1][0]=((kind==3||kind==4||kind==5)?tx:(rot?tx:tx+1));c[1][1]=((kind==3||kind==4||kind==5)?ty:(rot?ty+1:ty));
                    for(int i=0;i<2;i++)if(blocks.occupied(c[i][0],c[i][1],tz)||workbenches.occupied(c[i][0],c[i][1],tz))free=false;
                    if(tz>=0&&free&&!workbenches.overlaps_player(tx,ty,tz,rot,p.x,p.y,p.z,12.0f,58.0f,kind)){
                        if(workbenches.place(tx,ty,tz,rot,kind)){
                            hotbar_count[selected]--;if(hotbar_count[selected]<=0){hotbar[selected]=0;hotbar_count[selected]=0;}
                            if(kind==5)horses.hitch_nearest((tx+0.5f)*32.0f,(ty+0.5f)*32.0f,900.0f);
                        }
                    }
                }
            }
            if(!plantPicked && !foodEaten && !farmAction && !workbench_menu && !chest_menu && e.type==SDL_MOUSEBUTTONDOWN && capture && !inventory &&
               e.button.button==SDL_BUTTON_RIGHT && hotbar[selected]==ITEM_BEDROLL && hotbar_count[selected]>0){
                BlockCamera bc{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch};BlockHit bh;
                if(blocks.raycast(bc,6.0f*BLOCK,bh)&&!bh.block){
                    float wx=(bh.bx+.5f)*BLOCK,wy=(bh.by+.5f)*BLOCK;
                    if(settlements.place_bedroll(wx,wy)){hotbar_count[selected]--;if(hotbar_count[selected]<=0){hotbar[selected]=0;hotbar_count[selected]=0;}}
                }
            }
            if(!plantPicked && !foodEaten && !farmAction && !workbench_menu && !chest_menu && e.type==SDL_MOUSEBUTTONDOWN && capture && !inventory &&
               (e.button.button==SDL_BUTTON_RIGHT ||
                (e.button.button==SDL_BUTTON_LEFT &&
                 (is_wood_item(hotbar[selected])||is_stone_item(hotbar[selected])||is_clay_item(hotbar[selected]))))){
                BlockCamera bc{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch};
                BlockHit bh; int id=hotbar[selected];
                bool wood=is_wood_item(id);
                bool buildable=wood||is_stone_item(id)||is_clay_item(id);
                if(buildable&&hotbar_count[selected]>0&&blocks.raycast(bc,6.0f*BLOCK,bh)){
                    int tx=bh.bx,ty=bh.by,tz=bh.bz;
                    if(bh.block){tx+=bh.nx;ty+=bh.ny;tz+=bh.nz;}
                    else tz=0;
                    if(tz>=0){
                        if(blocks.place(tx,ty,tz,id)){
                            if(wood)trees.remove_stump_at((tx+0.5f)*BLOCK,(ty+0.5f)*BLOCK);
                            // Allow placing the block wherever the crosshair points;
                            // if it intersects the player, stand on top of it.
                            if(blocks.overlaps_player(tx,ty,tz,p.x,p.y,p.z,12.0f,58.0f)){
                                p.z=(float)(tz+1)*BLOCK; p.vz=0.0f;
                            }
                            hotbar_count[selected]--;
                            if(hotbar_count[selected]<=0){hotbar[selected]=0;hotbar_count[selected]=0;}
                        }
                    }
                }
            }
            if(!workbench_menu && !chest_menu && !farmAction && !plantPicked && !foodEaten && e.type==SDL_MOUSEBUTTONDOWN && e.button.button==1 && capture && !inventory && hotbar[selected]==ITEM_AXE && p.swing_cd<=0.0f){
                // Python: Player.start_swing() sets swing_cd from the current
                // axe skill; resolve_swing() then grants the axe gain.
                p.swing_cd=axe_cooldown(p.axe_skill);
                p.swing_anim=SWING_ANIM;
                float now=SDL_GetTicks()/1000.0f;
                gain_axe(p); // exactly one gain per committed swing
                int axeLvlNow=skill_level(p.axe_skill,0.0f,1.0f,8);
                if(axeLvlNow>last_axe_level){last_axe_level=axeLvlNow;level_fx=level_fx_life;level_fx_level=axeLvlNow;}
                BlockStrike bs=blocks.axe_hit(BlockCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},now);
                if(bs.hit){
                    if(bs.broken)add_drop(bs.type,1);
                } else {
                    WorkbenchStrike ws=workbenches.axe_hit(WorkbenchCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},6.0f*BLOCK);
                    if(ws.hit){if(ws.broken)add_drop(ws.item?ws.item:ITEM_WORKBENCH,1);}
                    else {
                    ChestStrike cs=chests.axe_hit(ChestCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},6.0f*BLOCK);
                    if(cs.hit){if(cs.broken)add_drop(cs.item?cs.item:ITEM_CHEST,1);}
                    else {
                    BedrollStrike br=settlements.axe_hit_bedroll(SettlementCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},6.0f*BLOCK);
                    if(br.hit){if(br.broken)add_drop(br.item?br.item:ITEM_BEDROLL,1);}
                    else {
                    BedrollStrike cf=settlements.axe_hit_campfire(SettlementCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},6.0f*BLOCK);
                    if(cf.hit){if(cf.broken)add_drop(cf.item?cf.item:ITEM_CAMPFIRE,1);}
                    else {
                    bool npcHit=npcs.axe_hit(NpcCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},6.0f*BLOCK);
                    if(!npcHit){
                    TreeHitResult hr=trees.hit(TreeCamera{p.x,p.y,p.z+56.0f,p.yaw,p.pitch},p.x,p.y,now);
                    if(hr.hit && hr.felled && hr.drop_id){
                        add_drop(hr.drop_id,hr.drop_amount);
                        if(hr.extra_id)add_drop(hr.extra_id,hr.extra_amount,hr.extra_grade);
                        log_hand();
                    }
                    }
                    }
                    }
                    }
                    }
                }
            }
            if(!workbench_menu && !chest_menu && !farmAction && !plantPicked && !foodEaten && e.type==SDL_MOUSEBUTTONDOWN && e.button.button==1 && capture && !inventory && hotbar[selected]==ITEM_PICKAXE && p.swing_cd<=0.0f){
                p.swing_cd=axe_cooldown(p.axe_skill);
                p.swing_anim=SWING_ANIM;
                float now=SDL_GetTicks()/1000.0f;
                StoneHit sh=stones.pickaxe_hit(StoneCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},6.0f*BLOCK);
                if(!sh.hit)sh=clays.pickaxe_hit(StoneCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},6.0f*BLOCK);
                if(sh.hit){add_drop(sh.item,1);}
                else{
                    BlockStrike bs=blocks.pickaxe_hit(BlockCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},now);
                    if(bs.hit&&bs.broken)add_drop(bs.type,1);
                }
                gain_axe(p);
            }
            if(e.type==SDL_MOUSEBUTTONDOWN && e.button.button==1 && !capture){capture=true;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);}
        }
        if(game_over){
            int wmx,wmy, mx,my;SDL_GetMouseState(&wmx,&wmy);logical_point(wmx,wmy,mx,my);
            draw_game_over(ren,W,H,mx,my);SDL_RenderPresent(ren);SDL_Delay(16);continue;
        }
        if(naming_open){
            draw_naming_overlay(ren,W,H,naming_text,naming_placeholder);SDL_RenderPresent(ren);SDL_Delay(16);continue;
        }
        if(!inventory&&!crafting&&!workbench_menu&&!chest_menu&&!npc_menu&&!jobs_menu&&!field_menu&&!market_menu&&!paused&&!game_over&&!naming_open&&!worldmap.is_open()){
            SDL_SetRelativeMouseMode(SDL_TRUE);
            SDL_CaptureMouse(SDL_TRUE);
            SDL_SetWindowMouseGrab(win, SDL_TRUE);
            SDL_ShowCursor(SDL_DISABLE);
        }
        const Uint8*k=SDL_GetKeyboardState(nullptr);
        if(field_menu){
            float spd=520.0f/field_zoom*std::min(0.05f,(SDL_GetTicks()/1000.0f)-last);
            if(k[SDL_SCANCODE_W])field_cam_y-=spd;if(k[SDL_SCANCODE_S])field_cam_y+=spd;
            if(k[SDL_SCANCODE_A])field_cam_x-=spd;if(k[SDL_SCANCODE_D])field_cam_x+=spd;
        }
        float dt=std::min(0.05f,(SDL_GetTicks()/1000.0f)-last);last=SDL_GetTicks()/1000.0f;
        world_clock=std::fmod(world_clock+dt,900.0f);npcs.set_clock(world_clock);
        for(int style_id=67;style_id<=82;style_id++)ship.set_local_known(style_id,settlements.style_known(style_id));
        worldmap.update(p.x,p.y,dt);
        deliveries.update(dt);
        if(worldmap.is_open()||paused||market_menu)dt=0.0f;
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
        p.swing_cd=std::max(0.0f,p.swing_cd-dt);
        p.swing_anim=std::max(0.0f,p.swing_anim-dt);
        level_fx=std::max(0.0f,level_fx-dt);
        p.hurt_flash=std::max(0.0f,p.hurt_flash-dt);
        p.hunger=std::max(0.0f,p.hunger-dt*(100.0f/600.0f));
        if(p.hunger<=0.0f)p.health=std::max(0.0f,p.health-dt*2.0f);
        else if(p.hunger>=80.0f)p.health=std::min(p.max_health,p.health+dt*1.5f);
        bool sprint=(k[SDL_SCANCODE_LSHIFT]||k[SDL_SCANCODE_RSHIFT])&&p.stamina>0.1f;
        float sf=0.55f+0.45f*(p.stamina/p.max_stamina);
        float sp=220.0f*(p.crouch?0.45f:1.0f)*sf*(sprint?1.65f:1.0f)*(0.75f+0.75f*p.movement_skill);
        if(wstate.aim&&is_ranged_weapon(hotbar[selected]))sp*=0.65f;
        if(sprint)p.stamina=std::max(0.0f,p.stamina-14.0f*dt);
        else p.stamina=std::min(p.max_stamina,p.stamina+8.0f*dt);
        float fx=std::cos(p.yaw),fy=std::sin(p.yaw),rx=-fy,ry=fx;
        bool walking=false;
        if(riding){
            float forward=(k[SDL_SCANCODE_W]?1.0f:0.0f)-(k[SDL_SCANCODE_S]?1.0f:0.0f);
            float strafe=(k[SDL_SCANCODE_D]?1.0f:0.0f)-(k[SDL_SCANCODE_A]?1.0f:0.0f);
            bool horse_sprint=(k[SDL_SCANCODE_LSHIFT]||k[SDL_SCANCODE_RSHIFT]);
            horses.ride_move(forward,strafe,p.yaw,dt,horse_sprint);
            float hx,hy;if(horses.mounted_position(hx,hy)){p.x=hx;p.y=hy;p.z=62.0f;p.vz=0.0f;}
            walking=(forward!=0.0f||strafe!=0.0f);
        } else {
            if(!field_menu&&k[SDL_SCANCODE_W]){p.x+=fx*sp*dt;p.y+=fy*sp*dt;}
            if(!field_menu&&k[SDL_SCANCODE_S]){p.x-=fx*sp*dt;p.y-=fy*sp*dt;}
            if(!field_menu&&k[SDL_SCANCODE_D]){p.x+=rx*sp*dt;p.y+=ry*sp*dt;}
            if(!field_menu&&k[SDL_SCANCODE_A]){p.x-=rx*sp*dt;p.y-=ry*sp*dt;}
            walking=(k[SDL_SCANCODE_W]||k[SDL_SCANCODE_S]||k[SDL_SCANCODE_D]||k[SDL_SCANCODE_A]);
        }
        if(walking)p.movement_skill=std::min(1.0f,p.movement_skill+(sp*dt/200000.0f));
        }
        p.crouch=k[SDL_SCANCODE_LCTRL]||k[SDL_SCANCODE_RCTRL];
        // The ocean is impassable: keep the player west of the local coast.
        {
            float limit = bp_coast_at(p.y, (int)world_seed, 0.0f, 0.0f) - 16.0f;
            if (p.x > limit) p.x = limit;
        }
        trees.collide(p.x, p.y, 12.0f);
        bool onGround=(p.z<=0.01f)||blocks.grounded(p.x,p.y,p.z,12.0f);
        if(!riding&&k[SDL_SCANCODE_SPACE]&&!jumpLatch&&onGround){p.vz=190.0f;jumpLatch=true;}
        if(!k[SDL_SCANCODE_SPACE])jumpLatch=false;
        if(!riding){
            p.vz-=520.0f*dt;p.z+=p.vz*dt;if(p.z<0){p.z=0;p.vz=0;}
            blocks.collide_player(p.x,p.y,p.z,p.vz,12.0f,58.0f);
            workbenches.collide_player(p.x,p.y,p.z,p.vz,12.0f,58.0f);
            chests.collide_player(p.x,p.y,p.z,p.vz,12.0f,58.0f);
        }
        trees.update(SDL_GetTicks()/1000.0f);
        bool player_moving=std::hypot(p.x-pigeon_last_x,p.y-pigeon_last_y)>0.8f;
        pigeon_last_x=p.x;pigeon_last_y=p.y;
        bool bread_held=hotbar[selected]==ITEM_BREAD&&hotbar_count[selected]>0;
        pigeons.update(p.x,p.y,p.z,p.yaw,player_moving,bread_held,hotbar_count[selected],dt,SDL_GetTicks()/1000.0f);
        int fed=pigeons.take_fed_count();
        if(fed>0&&hotbar[selected]==ITEM_BREAD){
            int n=std::min(fed,hotbar_count[selected]);hotbar_count[selected]-=n;
            if(hotbar_count[selected]<=0){hotbar[selected]=0;hotbar_count[selected]=0;}
        }
        chests.update(dt);
        settlements.update(dt);
        horses.update(dt);
        horses.update_look(HorseCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},dt);
        settlements.collide_player(p.x,p.y,12.0f);
        ship.collide_player(p.x,p.y,12.0f);
        npcs.update(dt,p.x,p.y,p.yaw,p.pitch);
        npcs.collide_player(p.x,p.y,12.0f);
        stones.collide(p.x,p.y,12.0f);
        clays.collide(p.x,p.y,12.0f);
        {
            int ammo_tmp=count_item(ITEM_AMMO);int before=ammo_tmp;
            ranged.update(dt,wstate,WeaponCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},npcs,ammo_tmp);
            if(before>ammo_tmp)consume_item(ITEM_AMMO,before-ammo_tmp);
        }
        {
            float hit=npcs.combat(p.x,p.y,p.z,dt,settlements);
            if(hit>0.0f){p.health=std::max(0.0f,p.health-hit);p.hurt_flash=0.16f;}
            if(p.health<=0.0f&&!game_over){
                game_over=true;SDL_SetRelativeMouseMode(SDL_FALSE);SDL_ShowCursor(SDL_ENABLE);SDL_SetWindowMouseGrab(win,SDL_FALSE);
            }
            if(!game_over&&!naming_open){
                int cap=npcs.poll_capture(p.x,p.y,settlements);
                if(cap>=0){naming_si=cap;captured_count++;naming_placeholder="Settlement "+std::to_string(captured_count);naming_text.clear();
                    npcs.mark_settlement_conquered(cap,naming_placeholder);ship.unlock_settlement(settlements,cap);
                    naming_open=true;}
            }
        }
        farms.update(dt);
        float daylight=1.0f;
        if(world_clock>=540.0f&&world_clock<660.0f)daylight=1.0f-(world_clock-540.0f)/120.0f;
        else if(world_clock>=660.0f&&world_clock<840.0f)daylight=0.0f;
        else if(world_clock>=840.0f)daylight=(world_clock-840.0f)/60.0f;
        Uint8 skyR=(Uint8)(12+80*daylight),skyG=(Uint8)(18+114*daylight),skyB=(Uint8)(42+130*daylight);
        SDL_SetRenderDrawColor(ren,skyR,skyG,skyB,255);SDL_RenderClear(ren);
        if(ghost){
            bp_draw_ground(ren, world, atlas, gc.x, gc.y, gc.yaw, gc.pitch,
                           gc.z, W, H, 48, 320);
            debug_hand_cube(ren, gc, W, H, p.x + 240.0f, p.y, 80.0f);
        } else {
            Uint64 ps=SDL_GetPerformanceCounter();
            bp_draw_ground(ren, world, atlas, p.x, p.y, p.yaw, p.pitch,
                           p.z + (p.crouch ? 38.0f : 56.0f), W, H, 48, 320);
            pmark(0,ps);
            plants.draw(ren,W,H,PlantCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,SDL_GetTicks()/1000.0f,1000.0f);
            pmark(1,ps);
            std::vector<SceneTri> scene;scene.reserve(40000);
            float nowr=SDL_GetTicks()/1000.0f;
            pscene_mark(scene.size());
            stones.ensure_around(p.x,p.y,3200.0f);
            clays.ensure_around(p.x,p.y,3200.0f);
            trees.collect(W,H,TreeCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,nowr,760.0f,scene);
            trees.collect_far(W,H,TreeCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,nowr,760.0f,10000.0f,scene);
            pmark(2,ps);
            blocks.collect(W,H,BlockCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},
                           blockTex,p.x,p.y,nowr,scene);
            stones.collect(W,H,StoneCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,blockTex,scene);
            clays.collect(W,H,StoneCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,blockTex,scene);
            pmark(3,ps);
            workbenches.collect(W,H,WorkbenchCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,item_icon_tex(ren,ITEM_TOBACCO),tobaccoMask,nowr,scene);
            pmark(4,ps);
            chests.collect(W,H,ChestCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,scene);
            pmark(5,ps);
            settlements.collect(W,H,SettlementCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,nowr,soilTex,scene);
            ship.collect(W,H,ShipCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,scene);
            horses.collect(W,H,HorseCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,scene);
            pigeons.collect(W,H,PigeonCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,scene);
            // Orchard trees are the SAME world-tree meshes as wild trees,
            // just scaled from sapling to full size over three minutes.
            for(int si=0;si<settlements.count();si++){
                const Settlement* os=settlements.get(si);if(!os)continue;
                for(auto &f:os->fields){
                    if(!f.active||f.type!=1||f.kind<0)continue;
                    float wx=f.tx*32.0f+16.0f,wy=f.ty*32.0f+16.0f;
                    if(std::hypot(wx-p.x,wy-p.y)>2600.0f)continue;
                    float fr=std::min(1.0f,f.age/180.0f),rr=24.0f+(72.0f-24.0f)*fr;
                    GroundSample gs;bp_ground_sample(wx,wy,(int)world_seed,0,0,0,&gs);
                    bool snowy=gs.weights[2]>0.5f;
                    uint8_t sp=snowy?0:4;
                    trees.append_tree(W,H,TreeCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},wx,wy,rr,sp,0,snowy,scene);
                }
            }
            pmark(6,ps);
            npcs.collect(W,H,NpcCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,npcSheet,npcSilhouette,scene);
            ranged.collect(W,H,WeaponCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},scene);
            farms.collect(W,H,FarmCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,soilTex,scene);
            pmark(7,ps);pscene_mark(scene.size());
            sort_scene_depth(scene);
            pmark(8,ps);
            // Batch triangles by texture.  A draw call per triangle brought the
            // renderer to its knees near settlements, even though the triangle
            // count itself was modest.
            SDL_Texture *batch_tex=nullptr;
            std::vector<SDL_Vertex> batch;batch.reserve(scene.size()*3);
            auto flush_batch=[&](){
                if(batch.empty())return;
                SDL_RenderGeometry(ren,batch_tex,batch.data(),(int)batch.size(),nullptr,0);
                batch.clear();
            };
            for(auto &t:scene){
                if(t.tex!=batch_tex){flush_batch();batch_tex=t.tex;}
                for(int j=0;j<3;j++){
                    SDL_Vertex v;v.position={t.x[j],t.y[j]};v.color={t.r,t.g,t.b,255};v.tex_coord={t.u[j],t.v[j]};batch.push_back(v);
                }
            }
            flush_batch();
            int nightAlpha=(int)((1.0f-daylight)*125.0f);
            if(nightAlpha>0){
                SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
                SDL_SetRenderDrawColor(ren,6,10,30,(Uint8)nightAlpha);
                SDL_Rect nr{0,0,W,H};SDL_RenderFillRect(ren,&nr);
            }
            npcs.draw_zzz(ren,W,H,NpcCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},world_clock);
            horses.draw_hearts(ren,W,H,HorseCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},SDL_GetTicks()/1000.0f);
            pigeons.draw_hearts(ren,W,H,PigeonCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},SDL_GetTicks()/1000.0f);
            pmark(9,ps);
            if(!inventory && !crafting && !workbench_menu && !chest_menu && !npc_menu && !market_menu && !paused){
            if(hotbar[selected]==ITEM_AXE) draw_axe_view(ren,W,H,hand,axe,p.swing_anim>0.0f?1.0f-p.swing_anim/0.32f:0.0f);
            else if(is_ranged_weapon(hotbar[selected])){
                int wsidx=hotbar[selected]==ITEM_MUSKET?0:(hotbar[selected]==ITEM_DOUBLE_SHOT?1:(hotbar[selected]==ITEM_RIFLE?2:3));
                draw_weapon_view(ren,W,H,weaponTex[wsidx],hotbar[selected],wstate);
            }
            else if(hotbar[selected]==ITEM_SHOVEL) draw_shovel_sprite(ren,W,H,shovelHeld,p.swing_anim>0.0f?1.0f-p.swing_anim/0.32f:0.0f);
            else if(hotbar[selected]>0) draw_held_item(ren,W,H,hotbar[selected]);
            else draw_hand_view(ren,W,H,hand);
        }
        }
        draw_damage_veins(ren,W,H,1.0f-p.health/p.max_health,p.hurt_flash,SDL_GetTicks()/1000.0f);
        // C++ HUD: crosshair, bars, scrollable hotbar.
        if(!inventory && !crafting && !workbench_menu && !chest_menu && !market_menu && !paused){
            SDL_SetRenderDrawColor(ren,238,238,238,255);
            SDL_RenderDrawLine(ren,W/2-10,H/2,W/2-4,H/2);SDL_RenderDrawLine(ren,W/2+4,H/2,W/2+10,H/2);
            SDL_RenderDrawLine(ren,W/2,H/2-10,W/2,H/2-4);SDL_RenderDrawLine(ren,W/2,H/2+4,W/2,H/2+10);
            if(is_ranged_weapon(hotbar[selected])){
                char line[64];
                if(wstate.reloading()||wstate.reload_slot>=0)std::snprintf(line,sizeof(line),"RELOADING");
                else if(hotbar[selected]==ITEM_BOW)std::snprintf(line,sizeof(line),"ARROWS %d",count_item(ITEM_ARROW));
                else std::snprintf(line,sizeof(line),"MAG %d",wstate.mags[weapon_slot(hotbar[selected])]);
                draw5(ren,line,W/2-70,H-100,2,238,224,190);
                if(wstate.aim)draw5(ren,"AIM",W/2-24,H/2+30,2,238,224,190);
            }
            // Python HUD: hunger, stamina, and swing, stacked above hotbar.
            int bw=210,bh=8,bx=W/2-bw/2,by=H-58-16;
            auto pybar=[&](int y,float ratio,Uint8 rr,Uint8 gg,Uint8 bb,bool highlight=false){
                SDL_Rect back{bx-1,y-1,bw+2,bh+2};SDL_SetRenderDrawColor(ren,22,22,26,255);SDL_RenderFillRect(ren,&back);
                SDL_Rect b{bx,y,(int)(bw*std::clamp(ratio,0.0f,1.0f)),bh};SDL_SetRenderDrawColor(ren,rr,gg,bb,255);SDL_RenderFillRect(ren,&b);
                if(highlight&&b.w>0){SDL_Rect hi{bx,y,b.w,2};SDL_SetRenderDrawColor(ren,250,214,138,255);SDL_RenderFillRect(ren,&hi);}
                SDL_Rect border{bx,y,bw,bh};SDL_SetRenderDrawColor(ren,70,70,78,255);SDL_RenderDrawRect(ren,&border);
            };
            float hungerRatio=p.hunger/p.max_hunger;
            pybar(by-52,hungerRatio,hungerRatio>0.25f?214:196,hungerRatio>0.25f?138:64,hungerRatio>0.25f?60:52);
            pybar(by-64,p.stamina/p.max_stamina,p.stamina<=0.1f?196:86,p.stamina<=0.1f?64:156,p.stamina<=0.1f?52:214);
            if(is_ranged_weapon(hotbar[selected])&&hotbar[selected]!=ITEM_BOW){
                float rr=1.0f;
                if(wstate.reload>0.0f&&wstate.reload_total>0.0f)rr=1.0f-wstate.reload/wstate.reload_total;
                pybar(by-76,rr,rr>=0.999f?112:198,rr>=0.999f?190:112,rr>=0.999f?100:54,true);
            } else {
                float cdmax=axe_cooldown(p.axe_skill);
                pybar(by-76,1.0f-std::min(1.0f,p.swing_cd/cdmax),p.swing_cd<=0.001f?112:198,p.swing_cd<=0.001f?190:112,p.swing_cd<=0.001f?100:54,true);
            }
        } else if(inventory) {
            SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(ren,10,10,16,145);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(ren,&full);
            SDL_Rect panel{W/2-460,H/2-270,920,540};SDL_SetRenderDrawColor(ren,28,28,36,232);SDL_RenderFillRect(ren,&panel);
            SDL_SetRenderDrawColor(ren,170,140,84,255);SDL_RenderDrawRect(ren,&panel);
            SDL_Rect card{panel.x+18,panel.y+18,260,472};SDL_SetRenderDrawColor(ren,40,38,46,220);SDL_RenderFillRect(ren,&card);
            SDL_SetRenderDrawColor(ren,214,176,92,255);SDL_RenderDrawRect(ren,&card);
            if(level_fx>0.0f){Uint8 a=(Uint8)(180*(level_fx/level_fx_life));SDL_SetRenderDrawColor(ren,255,226,128,a);SDL_Rect glow{card.x-3,card.y-3,card.w+6,card.h+6};SDL_RenderDrawRect(ren,&glow);}
            if(portrait){
                // Same visual footprint as the original 120x120 portrait, but
                // zoomed 3x by cropping the center of the source texture.
                // Keep the whole top-down player and face visible: crop just
                // the transparent margins, then scale into the original box.
                SDL_Rect src{25,15,130,130}, pr{card.x+70,card.y+30,120,120};
                SDL_RenderCopy(ren,portrait,&src,&pr);
            }
            draw5(ren,"PLAYER",card.x+24,card.y+166,3,238,224,190);
            draw5(ren,"MBTI INTP",card.x+24,card.y+206,2,186,176,158);
            int total_levels=(int)(p.movement_skill/.125f)+(int)(p.axe_skill/.125f)
                            +(int)p.farming_skill
                            +(int)p.research_skill+(int)p.smithing_skill;
            {char l[32];std::snprintf(l,sizeof(l),"LEVEL %d",total_levels);draw5(ren,l,card.x+24,card.y+240,2,186,176,158);}
            const char*skills[]={"AXE","FARMING","MOVEMENT","RESEARCH","SMITHING"};
            int sklv[5]={skill_level(p.axe_skill,0,1,8),
                         skill_level(p.farming_skill,0,8,8),skill_level(p.movement_skill,0,1,8),
                         skill_level(p.research_skill,1,10,9),skill_level(p.smithing_skill,0,8,8)};
            for(int i=0;i<5;i++){char line[32];std::snprintf(line,sizeof(line),"%s LVL %d",skills[i],sklv[i]);draw5(ren,line,card.x+24,card.y+278+i*27,2,206,198,178);}
            // Top hotbar inside the inventory.
            int hov_id=0,hov_grade=-1;
            int slot=54,pad=6,tx=panel.x+340,ty=panel.y+16;
            for(int i=0;i<8;i++){SDL_Rect r{tx+i*(slot+pad),ty+22,slot,slot};
                SDL_SetRenderDrawColor(ren,i==selected?74:38,i==selected?66:38,i==selected?52:42,230);SDL_RenderFillRect(ren,&r);
                SDL_SetRenderDrawColor(ren,i==selected?214:74,i==selected?176:70,i==selected?92:62,255);SDL_RenderDrawRect(ren,&r);
                if(mouse_x>=r.x&&mouse_x<r.x+r.w&&mouse_y>=r.y&&mouse_y<r.y+r.h){hov_id=hotbar[i];hov_grade=hotbar_grade[i];}
                if(hotbar[i]>0){SDL_Rect ic{r.x+7,r.y+3,r.w-14,r.h-6};item_icon(hotbar[i],ic);
                    if(hotbar_count[i]>1){char b[12];std::snprintf(b,sizeof(b),"%d",hotbar_count[i]);draw5(ren,b,r.x+r.w-18,r.y+r.h-18,1,245,238,214);}
                    if(hotbar_grade[i]>=0)draw5(ren,quality_letter(hotbar_grade[i]),r.x+2,r.y+2,1,250,220,120);}
            }
            // Main inventory grid.
            int gx=tx,gy=panel.y+100;
            for(int i=0;i<32;i++){SDL_Rect r{gx+(i%8)*60,gy+(i/8)*60,54,54};
                SDL_SetRenderDrawColor(ren,36,36,44,220);SDL_RenderFillRect(ren,&r);
                SDL_SetRenderDrawColor(ren,110,98,76,255);SDL_RenderDrawRect(ren,&r);
                if(mouse_x>=r.x&&mouse_x<r.x+r.w&&mouse_y>=r.y&&mouse_y<r.y+r.h){hov_id=inv[i];hov_grade=inv_grade[i];}
                if(inv[i]>0){SDL_Rect ic{r.x+7,r.y+3,r.w-14,r.h-6};item_icon(inv[i],ic);
                    if(inv_count[i]>1){char b[12];std::snprintf(b,sizeof(b),"%d",inv_count[i]);draw5(ren,b,r.x+r.w-18,r.y+r.h-18,1,245,238,214);}
                    if(inv_grade[i]>=0)draw5(ren,quality_letter(inv_grade[i]),r.x+2,r.y+2,1,250,220,120);}
            }
            if(drag_zone>=0){int id=(drag_zone==0?hotbar[drag_idx]:inv[drag_idx]);
                SDL_Rect ic{mouse_x-22,mouse_y-22,44,44};item_icon(id,ic);}
            if(hov_id>0)grade_tooltip(ren,hov_id,hov_grade,mouse_x+20,mouse_y+20);
            draw5(ren,"E TO CLOSE",tx,panel.y+500,2,160,154,140);
        }
        if(crafting){
            SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(ren,10,10,16,155);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(ren,&full);
            int px=W/2-330,py=H/2-190;
            SDL_SetRenderDrawColor(ren,30,28,34,245);SDL_Rect panel{px,py,660,380};SDL_RenderFillRect(ren,&panel);
            SDL_SetRenderDrawColor(ren,214,176,92,255);SDL_RenderDrawRect(ren,&panel);
            draw5(ren,"CRAFTING",px+24,py+22,3,238,224,190);
            draw5(ren,"WORKBENCH",px+24,py+72,2,214,176,92);
            SDL_Rect icon{px+42,py+108,104,104};
            SDL_SetRenderDrawColor(ren,20,18,16,255);SDL_RenderFillRect(ren,&icon);
            SDL_SetRenderDrawColor(ren,120,100,70,255);SDL_RenderDrawRect(ren,&icon);
            item_icon(ITEM_WORKBENCH,icon);
            draw5(ren,"100 ANY WOOD",px+170,py+128,2,206,198,178);
            draw5(ren,"PLACES AS 2X1",px+170,py+158,1,160,154,140);
            // CRAFT button
            SDL_Rect btn{px+40,py+210,390,60};
            SDL_SetRenderDrawColor(ren,72,58,38,255);SDL_RenderFillRect(ren,&btn);
            SDL_SetRenderDrawColor(ren,224,184,92,255);SDL_RenderDrawRect(ren,&btn);
            draw5(ren,"CRAFT",btn.x+116,btn.y+14,3,255,232,160);
            int total=0;for(int i=0;i<8;i++)if(is_wood_item(hotbar[i]))total+=hotbar_count[i];
            for(int i=0;i<32;i++)if(is_wood_item(inv[i]))total+=inv_count[i];
            draw5(ren,total>=100?"READY":"NEED 100 WOOD",px+40,py+300,2,total>=100?112:196,total>=100?190:64,total>=100?100:52);
            draw5(ren,"C TO CLOSE",px+270,py+340,2,160,154,140);
        }
        if(workbench_menu){
            SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(ren,10,10,16,155);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(ren,&full);
            int px=W/2-360,py=H/2-210;
            SDL_SetRenderDrawColor(ren,30,28,34,248);SDL_Rect panel{px,py,720,430};SDL_RenderFillRect(ren,&panel);
            SDL_SetRenderDrawColor(ren,214,176,92,255);SDL_RenderDrawRect(ren,&panel);
            draw5(ren,"WORKBENCH",px+24,py+22,3,238,224,190);
            draw5(ren,"ONLY WORKBENCH RECIPES",px+24,py+70,1,160,154,140);
            int items[9]={ITEM_CAMPFIRE,ITEM_ARTISAN_TABLE,ITEM_BREWER_TABLE,ITEM_CHEST,ITEM_SHOVEL,ITEM_JOBS_POST,ITEM_HITCHING_POST,ITEM_PIGEON_COOP,ITEM_PICKAXE};
            const char*names[9]={"CAMPFIRE","ARTISAN TABLE","BREWER TABLE","CHEST","SHOVEL","JOBS POST","HITCHING POST","PIGEON COOP","PICKAXE"};
            const int costs[9]={50,100,100,50,25,50,50,75,75};
            for(int r=0;r<4;r++){
                int i=wb_scroll+r;if(i>=9)break;
                int ry=py+108+r*70;
                SDL_Rect row{px+24,ry,672,70};SDL_SetRenderDrawColor(ren,40,38,46,255);SDL_RenderFillRect(ren,&row);
                SDL_SetRenderDrawColor(ren,110,98,76,255);SDL_RenderDrawRect(ren,&row);
                SDL_Rect ic{row.x+10,row.y+8,54,54};
                SDL_SetRenderDrawColor(ren,20,18,16,255);SDL_RenderFillRect(ren,&ic);item_icon(items[i],ic);
                draw5(ren,names[i],row.x+78,row.y+12,2,226,214,186);
                char cost[24];std::snprintf(cost,sizeof(cost),"%d WOOD",costs[i]);draw5(ren,cost,row.x+78,row.y+42,1,170,162,142);
                SDL_Rect btn{px+500,ry,150,48};SDL_SetRenderDrawColor(ren,72,58,38,255);SDL_RenderFillRect(ren,&btn);
                SDL_SetRenderDrawColor(ren,224,184,92,255);SDL_RenderDrawRect(ren,&btn);
                draw5(ren,"CRAFT",btn.x+25,btn.y+12,2,255,232,160);
            }
            draw5(ren,"E TO CLOSE",px+280,py+535,2,160,154,140);
            if(wb_scroll>0)draw5(ren,"^",px+680,py+90,2,238,224,190);
            if(wb_scroll<5)draw5(ren,"V",px+680,py+485,2,238,224,190);
        }
        if(chest_menu){
            ChestEntity* ch=chests.get(open_chest);
            if(ch){
                SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
                SDL_SetRenderDrawColor(ren,8,8,12,175);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(ren,&full);
                const int slot=40,pad=5,filterH=28;
                int pw=8*slot+9*pad;
                int chestH=8*slot+9*pad,playerH=5*slot+6*pad;
                int totalH=22+filterH+chestH+12+22+playerH+14;
                int x0=W/2-pw/2,y0=H/2-totalH/2;
                SDL_Rect panel{x0,y0,pw,totalH};SDL_SetRenderDrawColor(ren,30,28,34,248);SDL_RenderFillRect(ren,&panel);
                SDL_SetRenderDrawColor(ren,214,176,92,255);SDL_RenderDrawRect(ren,&panel);
                draw5(ren,"CHEST",x0+12,y0+4,2,238,224,190);
                int hov_id=0,hov_grade=-1;
                int ax=x0+pw/2-70,ay=y0+26;
                SDL_Rect left{ax,ay-10,28,28},right{ax+112,ay-10,28,28},mid{ax+32,ay-10,76,28};
                SDL_SetRenderDrawColor(ren,70,60,44,255);SDL_RenderFillRect(ren,&left);SDL_RenderFillRect(ren,&right);
                SDL_SetRenderDrawColor(ren,214,176,92,255);SDL_RenderDrawRect(ren,&left);SDL_RenderDrawRect(ren,&right);SDL_RenderDrawRect(ren,&mid);
                draw5(ren,"<",left.x+8,left.y+4,2,238,224,190);draw5(ren,">",right.x+8,right.y+4,2,238,224,190);
                const char*flabel=ch->filter==CHEST_FILTER_DELIVERIES?"DELIVERIES":(ch->filter?item_name(ch->filter):"ANY");
                draw5(ren,flabel,mid.x+8,mid.y+4,1,238,224,190);
                int cy0=y0+22+filterH+pad;
                for(int i=0;i<64;i++){
                    SDL_Rect r{x0+pad+(i%8)*(slot+pad),cy0+(i/8)*(slot+pad),slot,slot};
                    SDL_SetRenderDrawColor(ren,38,36,42,245);SDL_RenderFillRect(ren,&r);
                    SDL_SetRenderDrawColor(ren,104,92,70,255);SDL_RenderDrawRect(ren,&r);
                    if(mouse_x>=r.x&&mouse_x<r.x+r.w&&mouse_y>=r.y&&mouse_y<r.y+r.h){hov_id=ch->ids[i];hov_grade=ch->grades[i];}
                    if(ch->ids[i]>0){SDL_Rect ic{r.x+4,r.y+3,r.w-8,r.h-6};item_icon(ch->ids[i],ic);
                        if(ch->counts[i]>1){char b[12];std::snprintf(b,sizeof(b),"%d",ch->counts[i]);draw5(ren,b,r.x+r.w-16,r.y+r.h-16,1,245,238,214);}
                        if(ch->grades[i]>=0)draw5(ren,quality_letter(ch->grades[i]),r.x+2,r.y+2,1,250,220,120);}
                }
                int py=y0+22+filterH+chestH+12+22;
                draw5(ren,"INVENTORY",x0+12,py-20,2,238,224,190);
                int py0=py+pad;
                for(int i=0;i<40;i++){
                    SDL_Rect r{x0+pad+(i%8)*(slot+pad),py0+(i/8)*(slot+pad),slot,slot};
                    SDL_SetRenderDrawColor(ren,36,36,44,245);SDL_RenderFillRect(ren,&r);
                    SDL_SetRenderDrawColor(ren,104,92,70,255);SDL_RenderDrawRect(ren,&r);
                    int id=(i<8?hotbar[i]:inv[i-8]),cnt=(i<8?hotbar_count[i]:inv_count[i-8]);
                    if(mouse_x>=r.x&&mouse_x<r.x+r.w&&mouse_y>=r.y&&mouse_y<r.y+r.h){hov_id=id;hov_grade=(i<8?hotbar_grade[i]:inv_grade[i-8]);}
                    if(id>0){SDL_Rect ic{r.x+4,r.y+3,r.w-8,r.h-6};item_icon(id,ic);
                        if(cnt>1){char b[12];std::snprintf(b,sizeof(b),"%d",cnt);draw5(ren,b,r.x+r.w-16,r.y+r.h-16,1,245,238,214);}
                        int gg=(i<8?hotbar_grade[i]:inv_grade[i-8]);if(gg>=0)draw5(ren,quality_letter(gg),r.x+2,r.y+2,1,250,220,120);}
                }
                if(chest_held_count>0){SDL_Rect ic{mouse_x-18,mouse_y-18,36,36};item_icon(chest_held_id,ic);draw5(ren,std::to_string(chest_held_count),mouse_x+4,mouse_y+4,1,245,238,214);if(chest_held_grade>=0)draw5(ren,quality_letter(chest_held_grade),mouse_x-22,mouse_y-22,1,250,220,120);}
                if(hov_id>0)grade_tooltip(ren,hov_id,hov_grade,mouse_x+20,mouse_y+20);
                draw5(ren,"E TO CLOSE",x0+100,y0+totalH-18,2,160,154,140);
            }
        }
        // Bottom hotbar is hidden while the inventory is open (it is at the top then).
        if(!inventory && !crafting && !workbench_menu && !chest_menu && !market_menu && !paused) {
            int n=8,slot=58,pad=8,panelW=n*slot+(n+1)*pad;int x0=(W-panelW)/2,y0=H-slot-16;
            SDL_Rect panel{x0,y0,panelW,slot+2*pad};SDL_SetRenderDrawColor(ren,28,28,34,235);SDL_RenderFillRect(ren,&panel);
            for(int i=0;i<n;i++){SDL_Rect s{x0+pad+i*(slot+pad),y0+pad,slot,slot};
                SDL_SetRenderDrawColor(ren,i==selected?74:38,i==selected?66:38,i==selected?52:42,230);SDL_RenderFillRect(ren,&s);
                SDL_SetRenderDrawColor(ren,i==selected?214:74,i==selected?176:70,i==selected?92:62,255);SDL_RenderDrawRect(ren,&s);
                if(hotbar[i]>0){SDL_Rect ic{s.x+8,s.y+4,s.w-16,s.h-8};item_icon(hotbar[i],ic);
                    if(hotbar_count[i]>1){char b[12];std::snprintf(b,sizeof(b),"%d",hotbar_count[i]);draw5(ren,b,s.x+s.w-18,s.y+s.h-18,1,245,238,214);}
                    if(hotbar_grade[i]>=0)draw5(ren,quality_letter(hotbar_grade[i]),s.x+2,s.y+2,1,250,220,120);}
            }
            draw5(ren,item_name(hotbar[selected]),x0,y0-16,2,238,224,190);
        }
        if(paused){
            SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(ren,0,0,0,175);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(ren,&full);
            int mpx=W/2-160,mpy=H/2-146;
            if(pause_page==0){
                SDL_Rect panel{mpx,mpy,320,292};SDL_SetRenderDrawColor(ren,20,20,24,246);SDL_RenderFillRect(ren,&panel);
                SDL_SetRenderDrawColor(ren,72,72,80,255);SDL_RenderDrawRect(ren,&panel);SDL_Rect inner{mpx+1,mpy+1,318,290};SDL_RenderDrawRect(ren,&inner);
                auto ctext=[&](const std::string&txt,int y,int sc,Uint8 cr,Uint8 cg,Uint8 cb){int tw=(int)txt.size()*6*sc;draw5(ren,txt,W/2-tw/2,y,sc,cr,cg,cb);};
                ctext("PAUSED",mpy+14,3,216,216,222);
                const char*names[4]={"RESUME","OPTIONS","RESPAWN","EXIT GAME"};
                Uint8 cols[4][3]={{58,104,62},{58,74,104},{96,76,48},{124,58,58}};
                for(int i=0;i<4;i++){
                    SDL_Rect r{mpx+40,mpy+62+i*48,240,40};
                    bool hov=pause_hover==i;Uint8 cr=cols[i][0],cg=cols[i][1],cb=cols[i][2];
                    if(hov){cr=(Uint8)std::min(255,cr+26);cg=(Uint8)std::min(255,cg+26);cb=(Uint8)std::min(255,cb+26);}
                    SDL_SetRenderDrawColor(ren,cr,cg,cb,255);SDL_RenderFillRect(ren,&r);
                    SDL_SetRenderDrawColor(ren,hov?222:72,hov?176:72,hov?88:80,255);SDL_RenderDrawRect(ren,&r);
                    int tw=(int)std::string(names[i]).size()*6*2;draw5(ren,names[i],r.x+(r.w-tw)/2,r.y+13,2,216,216,222);
                }
                ctext("ESC TO RESUME",mpy+270,1,138,138,148);
            }else{
                int opx=W/2-180,opy=H/2-123;
                SDL_Rect panel{opx,opy,360,246};SDL_SetRenderDrawColor(ren,20,20,24,246);SDL_RenderFillRect(ren,&panel);
                SDL_SetRenderDrawColor(ren,72,72,80,255);SDL_RenderDrawRect(ren,&panel);SDL_Rect inner{opx+1,opy+1,358,244};SDL_RenderDrawRect(ren,&inner);
                auto ctext=[&](const std::string&txt,int y,int sc,Uint8 cr,Uint8 cg,Uint8 cb){int tw=(int)txt.size()*6*sc;draw5(ren,txt,W/2-tw/2,y,sc,cr,cg,cb);};
                ctext("OPTIONS",opy+14,3,216,216,222);
                SDL_Rect volume{opx+36,opy+68,288,40};
                SDL_SetRenderDrawColor(ren,46,46,52,255);SDL_RenderFillRect(ren,&volume);
                SDL_Rect fill{volume.x,volume.y,(int)(volume.w*std::clamp(master_volume,0.0f,1.0f)),volume.h};
                SDL_SetRenderDrawColor(ren,86,138,74,255);SDL_RenderFillRect(ren,&fill);
                SDL_SetRenderDrawColor(ren,pause_hover==0?222:72,pause_hover==0?176:72,pause_hover==0?88:80,255);SDL_RenderDrawRect(ren,&volume);
                std::string vt="MASTER SOUND: "+std::to_string((int)std::lround(master_volume*100.0f))+"%";
                int vtw=(int)vt.size()*6*2;draw5(ren,vt,volume.x+(volume.w-vtw)/2,volume.y+13,2,216,216,222);
                SDL_Rect fullbtn{opx+36,opy+116,288,40};
                SDL_SetRenderDrawColor(ren,46,46,52,255);SDL_RenderFillRect(ren,&fullbtn);
                SDL_SetRenderDrawColor(ren,pause_hover==1?222:72,pause_hover==1?176:72,pause_hover==1?88:80,255);SDL_RenderDrawRect(ren,&fullbtn);
                std::string ft="FULLSCREEN: "+(fullscreen?std::string("YES"):std::string("NO"));
                int ftw=(int)ft.size()*6*2;draw5(ren,ft,fullbtn.x+(fullbtn.w-ftw)/2,fullbtn.y+13,2,216,216,222);
                SDL_Rect back{opx+36,opy+174,288,40};
                SDL_SetRenderDrawColor(ren,58,54,48,255);SDL_RenderFillRect(ren,&back);
                SDL_SetRenderDrawColor(ren,pause_hover==2?222:72,pause_hover==2?176:72,pause_hover==2?88:80,255);SDL_RenderDrawRect(ren,&back);
                draw5(ren,"BACK",back.x+120,back.y+13,2,216,216,222);
                ctext("CHANGES APPLY IMMEDIATELY",opy+224,1,138,138,148);
            }
        }
        if(inventory||crafting||workbench_menu||chest_menu||npc_menu||jobs_menu||field_menu||paused){
            // In-game mouse cursor.  Drawn by the game, while the real mouse
            // remains in relative mode so the camera can still move.
            SDL_SetRenderDrawColor(ren,245,240,220,255);
            SDL_RenderDrawLine(ren,mouse_x,mouse_y,mouse_x+16,mouse_y+5);
            SDL_RenderDrawLine(ren,mouse_x+16,mouse_y+5,mouse_x+7,mouse_y+14);
            SDL_RenderDrawLine(ren,mouse_x+7,mouse_y+14,mouse_x,mouse_y);
            SDL_SetRenderDrawColor(ren,20,20,24,255);
            SDL_RenderDrawLine(ren,mouse_x+2,mouse_y+2,mouse_x+12,mouse_y+6);
        }
        if(worldmap.is_open()){
            worldmap.draw(ren,W,H,p.x,p.y,p.yaw,settlements,ship.anchor_x(),ship.anchor_y());
            draw5(ren,"MAP",W/2-30,H/2-320,3,238,224,190);
            draw5(ren,"M CLOSE",30,H-40,2,238,224,190);
            draw5(ren,"WASD PAN  Q/E ZOOM  C CENTER",30,H-70,1,190,182,164);
        }
        if(npc_menu){
            SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(ren,8,8,12,225);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(ren,&full);
            int px=std::max(16,W/2-600),py=std::max(16,H/2-340);
            int pw=std::min(1200,W-32),ph=std::min(680,H-32);
            SDL_Rect panel{px,py,pw,ph};SDL_SetRenderDrawColor(ren,28,28,36,248);SDL_RenderFillRect(ren,&panel);
            SDL_SetRenderDrawColor(ren,170,140,84,255);SDL_RenderDrawRect(ren,&panel);
            std::string nm=npcs.npc_name(open_npc);for(char&c:nm)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');
            draw5(ren,nm.c_str(),px+30,py+28,3,238,224,190);
            std::string role=npcs.npc_role(open_npc)==1?"WARRIOR":(npcs.npc_role(open_npc)==2?"ARCHER":"FARMER");
            draw5(ren,role.c_str(),px+30,py+66,2,196,182,150);
            char hb[64];std::snprintf(hb,sizeof(hb),"HUNGER %d",(int)npcs.npc_hunger(open_npc));draw5(ren,hb,px+30,py+94,2,206,198,178);
            std::string sn=npcs.npc_settlement_name(open_npc);if(sn.empty())sn="SETTLEMENT "+std::to_string(npcs.npc_settlement_id(open_npc)+1);for(char&c:sn)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');draw5(ren,sn.c_str(),px+30,py+122,2,150,142,126);
            draw5(ren,"CONQUERED NPC",px+30,py+150,2,226,150,112);
            const char*skilln[]={"AXE","FARMING","SHOOTING","MOVEMENT","RESEARCH","SMITHING"};
            for(int i=0;i<6;i++){
                char line[64];int lv=(int)(npcs.npc_skill(open_npc,i)*8.0f);if(i==4)lv=(int)npcs.npc_skill(open_npc,i);
                std::snprintf(line,sizeof(line),"%s LVL %d",skilln[i],lv);
                draw5(ren,line,px+30,py+202+i*26,2,206,198,178);
            }
            int step=56,slotpx=50;
            int rx=px+350,hoty=py+48,invy=py+116,npcy=py+404;
            int hov_id=0,hov_grade=-1;
            draw5(ren,"YOUR INVENTORY",rx,py+20,2,238,224,190);
            auto slot=[&](int x,int y,int id,int ct,bool npc,int grade=-1){
                SDL_Rect r{x,y,slotpx,slotpx};SDL_SetRenderDrawColor(ren,npc?42:36,npc?40:34,npc?34:30,245);SDL_RenderFillRect(ren,&r);
                SDL_SetRenderDrawColor(ren,120,100,62,255);SDL_RenderDrawRect(ren,&r);
                if(mouse_x>=x&&mouse_x<x+slotpx&&mouse_y>=y&&mouse_y<y+slotpx){hov_id=id;hov_grade=grade;}
                if(id>0){SDL_Rect ic{x+5,y+3,slotpx-9,slotpx-8};item_icon(id,ic);if(ct>1)draw5(ren,std::to_string(ct),x+slotpx-17,y+slotpx-17,1,245,238,214);if(grade>=0)draw5(ren,quality_letter(grade),x+2,y+2,1,250,220,120);}
            };
            // Hotbar and player inventory sit together on the right, fully visible.
            for(int i=0;i<8;i++)slot(rx+i*step,hoty,hotbar[i],hotbar_count[i],false,hotbar_grade[i]);
            for(int i=0;i<32;i++)slot(rx+(i%8)*step,invy+(i/8)*step,inv[i],inv_count[i],false,inv_grade[i]);
            draw5(ren,"THEIR INVENTORY",rx,py+368,2,238,224,190);
            for(int i=0;i<16;i++){int ct=0,gg=-1;int id=npcs.inv_item(open_npc,i,ct,&gg);slot(rx+(i%8)*step,npcy+(i/8)*step,id,ct,true,gg);}
            if(hov_id>0)grade_tooltip(ren,hov_id,hov_grade,mouse_x+20,mouse_y+20);
            if(npc_drag_count>0){SDL_Rect ic{mouse_x-18,mouse_y-18,36,36};item_icon(npc_drag_id,ic);draw5(ren,std::to_string(npc_drag_count),mouse_x+4,mouse_y+4,1,245,238,214);if(npc_drag_grade>=0)draw5(ren,quality_letter(npc_drag_grade),mouse_x-22,mouse_y-22,1,250,220,120);}
            draw5(ren,"CLICK AND DRAG ITEMS TO TRANSFER   E/ESC CLOSE",px+30,py+ph-28,2,170,160,140);
        }
        if(market_menu){
            SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(ren,8,8,12,220);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(ren,&full);
            int px=20,py=20,pw=1240,ph=680;SDL_Rect panel{px,py,pw,ph};
            SDL_SetRenderDrawColor(ren,26,24,28,248);SDL_RenderFillRect(ren,&panel);
            SDL_SetRenderDrawColor(ren,170,140,84,255);SDL_RenderDrawRect(ren,&panel);
            int lx=px+20,slotpx=38,pad=4;
            int hoty=py+50,invy=py+96,holdy=py+330;
            int rx=px+470,rw=pw-490,gy=py+52,rowh=44,rows=10;
            draw5(ren,"YOUR PACK",lx,py+18,2,226,200,150);
            draw5(ren,"SHIP HOLD",lx,py+300,2,226,200,150);
            draw5(ren,"THE MARKET",rx,py+18,3,238,224,190);
            {char cb[64];std::snprintf(cb,sizeof(cb),"COINS %d",count_item(ITEM_COIN));draw5(ren,cb,rx+rw-150,py+22,2,232,200,118);}
            int hov_id=0,hov_grade=-1;
            auto drawslot=[&](int x,int y,int id,int ct,int grade){
                SDL_Rect r{x,y,slotpx,slotpx};SDL_SetRenderDrawColor(ren,38,36,40,245);SDL_RenderFillRect(ren,&r);
                SDL_SetRenderDrawColor(ren,120,100,62,255);SDL_RenderDrawRect(ren,&r);
                if(mouse_x>=x&&mouse_x<x+slotpx&&mouse_y>=y&&mouse_y<y+slotpx){hov_id=id;hov_grade=grade;}
                if(id>0){SDL_Rect ic{x+4,y+3,slotpx-8,slotpx-6};item_icon(id,ic);if(ct>1){char b[12];std::snprintf(b,sizeof(b),"%d",ct);draw5(ren,b,x+slotpx-16,y+slotpx-16,1,245,238,214);}if(grade>=0)draw5(ren,quality_letter(grade),x+2,y+2,1,250,220,120);}
            };
            for(int i=0;i<8;i++)drawslot(lx+pad+i*(slotpx+pad),hoty,hotbar[i],hotbar_count[i],hotbar_grade[i]);
            for(int i=0;i<32;i++)drawslot(lx+pad+(i%8)*(slotpx+pad),invy+(i/8)*(slotpx+pad),inv[i],inv_count[i],inv_grade[i]);
            for(int i=0;i<32;i++){int ct=0,gg=-1;int id=ship.hold_item(i,ct,gg);drawslot(lx+pad+(i%8)*(slotpx+pad),holdy+(i/8)*(slotpx+pad),id,ct,gg);}
            int goods=ship.sellables();
            for(int i=0;i<rows;i++){
                int gi=market_scroll+i;if(gi>=goods)break;
                int id=ship.sellable_id(gi);
                SDL_Rect r{rx,gy+i*rowh,rw,rowh-5};
                bool sel=(gi==market_selected);bool hov=mouse_x>=r.x&&mouse_x<r.x+r.w&&mouse_y>=r.y&&mouse_y<r.y+r.h;
                SDL_SetRenderDrawColor(ren,(sel||hov)?54:34,(sel||hov)?46:32,(sel||hov)?38:36,245);SDL_RenderFillRect(ren,&r);
                SDL_SetRenderDrawColor(ren,sel?214:105,sel?176:90,sel?92:62,255);SDL_RenderDrawRect(ren,&r);
                SDL_Rect ic{r.x+8,r.y+5,30,30};item_icon(id,ic);
                draw5(ren,item_name(id),r.x+46,r.y+6,2,226,214,190);
                char pr[64];std::snprintf(pr,sizeof(pr),"B: %d C / 10",ship.per_ten(id));
                draw5(ren,pr,r.x+r.w-150,r.y+6,2,232,200,118);
                char hv[64];std::snprintf(hv,sizeof(hv),"IN HOLD: %d",ship.hold_count(id));
                draw5(ren,hv,r.x+46,r.y+24,1,160,152,138);
            }
            if(goods>rows){
                SDL_Rect bar{rx+rw-5,gy,4,rows*rowh-5};SDL_SetRenderDrawColor(ren,44,42,38,255);SDL_RenderFillRect(ren,&bar);
                int maxs=std::max(1,goods-rows);int kh=std::max(18,bar.h*rows/std::max(1,goods));int ky=bar.y+(bar.h-kh)*market_scroll/maxs;
                SDL_SetRenderDrawColor(ren,214,176,92,255);SDL_Rect knob{bar.x,ky,bar.w,kh};SDL_RenderFillRect(ren,&knob);
            }
            int sel=std::clamp(market_selected,0,std::max(0,goods-1));int sid=ship.sellable_id(sel);
            SDL_Rect info{rx,gy+rows*rowh+8,rw,80};SDL_SetRenderDrawColor(ren,30,28,32,240);SDL_RenderFillRect(ren,&info);
            SDL_SetRenderDrawColor(ren,120,100,62,255);SDL_RenderDrawRect(ren,&info);
            draw5(ren,item_name(sid),info.x+12,info.y+10,2,238,224,190);
            char ip[96];std::snprintf(ip,sizeof(ip),"B PRICE: %d COIN PER 10   |   QUALITY: EACH GRADE +/-5%%",ship.per_ten(sid));
            draw5(ren,ip,info.x+12,info.y+38,1,206,184,122);
            draw5(ren,"DRAG GOODS FROM YOUR PACK INTO SHIP HOLD",lx,py+560,1,178,168,148);
            SDL_Rect sell{rx+rw/2-100,py+610,200,42};
            bool shov=mouse_x>=sell.x&&mouse_x<sell.x+sell.w&&mouse_y>=sell.y&&mouse_y<sell.y+sell.h;
            SDL_SetRenderDrawColor(ren,shov?58:44,shov?104:46,shov?62:52,255);SDL_RenderFillRect(ren,&sell);
            SDL_SetRenderDrawColor(ren,214,176,92,255);SDL_RenderDrawRect(ren,&sell);
            char sl[64];std::snprintf(sl,sizeof(sl),"SELL ALL (%d)",sid?ship.hold_count(sid):0);draw5(ren,sl,sell.x+42,sell.y+13,2,238,224,190);
            draw5(ren,"E/ESC CLOSE   WHEEL SCROLL",px+30,py+ph-28,2,170,160,140);
            if(hov_id>0)grade_tooltip(ren,hov_id,hov_grade,mouse_x+20,mouse_y+20);
            if(market_drag_count>0){SDL_Rect ic{mouse_x-18,mouse_y-18,36,36};item_icon(market_drag_id,ic);draw5(ren,std::to_string(market_drag_count),mouse_x+4,mouse_y+4,1,245,238,214);if(market_drag_grade>=0)draw5(ren,quality_letter(market_drag_grade),mouse_x-22,mouse_y-22,1,250,220,120);}
        }
        if(market_menu){
            SDL_SetRenderDrawColor(ren,245,240,220,255);
            SDL_RenderDrawLine(ren,mouse_x,mouse_y,mouse_x+16,mouse_y+5);
            SDL_RenderDrawLine(ren,mouse_x+16,mouse_y+5,mouse_x+7,mouse_y+14);
            SDL_RenderDrawLine(ren,mouse_x+7,mouse_y+14,mouse_x,mouse_y);
            SDL_SetRenderDrawColor(ren,20,20,24,255);
            SDL_RenderDrawLine(ren,mouse_x+2,mouse_y+2,mouse_x+12,mouse_y+6);
        }
        if(npc_menu){
            SDL_SetRenderDrawColor(ren,245,240,220,255);
            SDL_RenderDrawLine(ren,mouse_x,mouse_y,mouse_x+16,mouse_y+5);
            SDL_RenderDrawLine(ren,mouse_x+16,mouse_y+5,mouse_x+7,mouse_y+14);
            SDL_RenderDrawLine(ren,mouse_x+7,mouse_y+14,mouse_x,mouse_y);
            SDL_SetRenderDrawColor(ren,20,20,24,255);
            SDL_RenderDrawLine(ren,mouse_x+2,mouse_y+2,mouse_x+12,mouse_y+6);
        }
        if(jobs_menu){
            Settlement* sm=settlements.get_mut(jobs_si);
            if(sm){
                SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
                SDL_SetRenderDrawColor(ren,8,8,12,200);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(ren,&full);
                int px=W/2-310,py=H/2-180;SDL_Rect panel{px,py,620,360};
                SDL_SetRenderDrawColor(ren,26,25,31,248);SDL_RenderFillRect(ren,&panel);
                SDL_SetRenderDrawColor(ren,170,140,84,255);SDL_RenderDrawRect(ren,&panel);
                draw5(ren,"JOBS",px+282,py+18,3,238,224,190);
                static const char*labels[8]={"FARMERS","LOGGERS","ARTISANS","RESEARCHERS","DOCTORS","DELIVERYMEN","BREWERS","MINERS"};
                int total=npcs.conquered_workers(jobs_si),used=0;for(int j=0;j<8;j++)used+=sm->jobs[j];
                for(int i=0;i<8;i++){
                    int col=i/4,row=i%4;int lx=px+22+col*316,ry=py+66+row*52;int val=sm->jobs[i];
                    draw5(ren,labels[i],lx,ry+8,2,206,184,122);
                    SDL_Rect minus{lx+170,ry,38,34},plus{lx+218,ry,38,34};
                    SDL_SetRenderDrawColor(ren,44,46,52,255);SDL_RenderFillRect(ren,&minus);SDL_RenderFillRect(ren,&plus);
                    SDL_SetRenderDrawColor(ren,140,120,76,255);SDL_RenderDrawRect(ren,&minus);SDL_RenderDrawRect(ren,&plus);
                    draw5(ren,"-",minus.x+14,minus.y+7,2,238,230,214);draw5(ren,"+",plus.x+14,plus.y+7,2,238,230,214);
                    char vb[16];std::snprintf(vb,sizeof(vb),"%d",val);draw5(ren,vb,lx+140,ry+8,2,238,230,214);
                }
                char ub[64];std::snprintf(ub,sizeof(ub),"UNEMPLOYED: %d",std::max(0,total-used));draw5(ren,ub,px+26,py+330,2,176,168,152);
                draw5(ren,"E/ESC CLOSE",px+460,py+330,2,160,154,140);
            }
        }
        if(jobs_menu){
            SDL_SetRenderDrawColor(ren,245,240,220,255);
            SDL_RenderDrawLine(ren,mouse_x,mouse_y,mouse_x+16,mouse_y+5);
            SDL_RenderDrawLine(ren,mouse_x+16,mouse_y+5,mouse_x+7,mouse_y+14);
            SDL_RenderDrawLine(ren,mouse_x+7,mouse_y+14,mouse_x,mouse_y);
            SDL_SetRenderDrawColor(ren,20,20,24,255);
            SDL_RenderDrawLine(ren,mouse_x+2,mouse_y+2,mouse_x+12,mouse_y+6);
        }
        if(npcs.chat_active()){
            std::string msg=npcs.chat_text();
            int tw=(int)msg.size()*6*2;int bx=W/2-tw/2-16,by=H/2+150;
            SDL_Rect shadow{bx+5,by+5,tw+32,48};SDL_SetRenderDrawColor(ren,8,7,7,220);SDL_RenderFillRect(ren,&shadow);
            SDL_Rect box{bx,by,tw+32,48};SDL_SetRenderDrawColor(ren,34,30,24,245);SDL_RenderFillRect(ren,&box);
            SDL_SetRenderDrawColor(ren,210,176,98,255);SDL_RenderDrawRect(ren,&box);
            draw5(ren,msg,bx+16,by+16,2,245,238,214);
        }
        if(field_menu){
            Settlement* sm=settlements.get_mut(field_si);
            if(sm){
                SDL_SetRenderDrawColor(ren,18,20,24,255);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(ren,&full);
                float sc=field_zoom;int tile=32;
                SDL_SetRenderDrawColor(ren,58,88,58,255);SDL_Rect bg{0,0,W,H};SDL_RenderFillRect(ren,&bg);
                int tx0=(int)std::floor((field_cam_x-W/(2*sc))/tile)-1,tx1=(int)std::ceil((field_cam_x+W/(2*sc))/tile)+1;
                int ty0=(int)std::floor((field_cam_y-H/(2*sc))/tile)-1,ty1=(int)std::ceil((field_cam_y+H/(2*sc))/tile)+1;
                static const Uint8 pal[13][3]={{228,240,252},{150,174,104},{192,220,240},{128,198,82},{84,174,74},{66,144,84},{246,212,132},{232,198,92},{42,170,82},{158,158,150},{34,184,104},{196,128,222},{52,44,66}};
                for(int ty=ty0;ty<=ty1;ty++)for(int tx=tx0;tx<=tx1;tx++){
                    GroundSample gs;bp_ground_sample(tx*32+16,ty*32+16,(int)world_seed,0,0,0,&gs);
                    int sx=(int)(W*.5f+(tx*32-field_cam_x)*sc),sy=(int)(H*.5f+(ty*32-field_cam_y)*sc);
                    int sz=(int)(32*sc)+1;Uint8 rr=60,gg=70,bb=50;if(gs.biome>=0&&gs.biome<13){rr=pal[gs.biome][0];gg=pal[gs.biome][1];bb=pal[gs.biome][2];}
                    SDL_Rect r{sx,sy,sz,sz};SDL_SetRenderDrawColor(ren,rr,gg,bb,255);SDL_RenderFillRect(ren,&r);
                    if(gs.biome>=0&&gs.biome<17&&atlas.layer[gs.biome]){
                        int sox=(int)((tx*37)%480),soy=(int)((ty*53)%480);SDL_Rect src{sox,soy,32,32};SDL_SetTextureAlphaMod(atlas.layer[gs.biome],80);SDL_RenderCopy(ren,atlas.layer[gs.biome],&src,&r);SDL_SetTextureAlphaMod(atlas.layer[gs.biome],255);
                    }
                    SDL_SetRenderDrawColor(ren,245,245,238,110);SDL_RenderDrawRect(ren,&r);
                }
                // fields/orchards: soil per block, one crop icon per logical field
                struct GroupBox{float x0=1e30f,y0=1e30f,x1=-1e30f,y1=-1e30f;int type=0,target=-1;};std::map<int,GroupBox> groups;
                for(auto &f:sm->fields){
                    if(!f.active)continue;
                    int sx=(int)(W*.5f+(f.tx*32-field_cam_x)*sc),sy=(int)(H*.5f+(f.ty*32-field_cam_y)*sc);int sz=(int)(32*sc)+1;SDL_Rect r{sx,sy,sz,sz};
                    if(!f.tilled)SDL_SetRenderDrawColor(ren,52,64,38,235);
                    else SDL_SetRenderDrawColor(ren,f.type==1?38:76,f.type==1?88:50,f.type==1?42:30,235);SDL_RenderFillRect(ren,&r);
                    SDL_SetRenderDrawColor(ren,180,150,90,150);SDL_RenderDrawRect(ren,&r);
                    auto &g=groups[f.group];g.x0=std::min(g.x0,(float)f.tx);g.y0=std::min(g.y0,(float)f.ty);g.x1=std::max(g.x1,(float)f.tx);g.y1=std::max(g.y1,(float)f.ty);g.type=f.type;g.target=f.target_kind>=0?f.target_kind:f.kind;
                }
                for(auto &kv:groups){
                    auto &g=kv.second;int kind=g.target;int id=field_crop_item(kind);float gx=(g.x0+g.x1+1)*16.0f,gy=(g.y0+g.y1+1)*16.0f;int sx=(int)(W*.5f+(gx-field_cam_x)*sc),sy=(int)(H*.5f+(gy-field_cam_y)*sc);int sz=(int)(std::max(64.0f,std::min(150.0f,(g.x1-g.x0+1)*32*sc*.55f)));
                    if(g.type>=1){
                        if(orchardIcon){SDL_Rect ir{sx-sz/2,sy-sz/2,sz,sz};SDL_RenderCopy(ren,orchardIcon,nullptr,&ir);}
                        else {SDL_SetRenderDrawColor(ren,32,92,48,255);SDL_RenderDrawLine(ren,sx,sy+sz/2,sx,sy-sz/4);SDL_SetRenderDrawColor(ren,52,130,62,255);SDL_Rect c{sx-sz/4,sy-sz/2,sz/2,sz/2};SDL_RenderFillRect(ren,&c);}
                    }
                    else if(id){SDL_Texture*ic=item_icon_tex(ren,id);if(ic){SDL_Rect ir{sx-sz/2,sy-sz/2,sz,sz};SDL_RenderCopy(ren,ic,nullptr,&ir);}}
                }
                for(auto &b:sm->beds){int sx=(int)(W*.5f+(b.x-field_cam_x)*sc),sy=(int)(H*.5f+(b.y-field_cam_y)*sc);SDL_Rect mat{sx-14,sy-8,28,16};SDL_SetRenderDrawColor(ren,116,78,46,255);SDL_RenderFillRect(ren,&mat);SDL_Rect sheet{sx-11,sy-5,22,10};SDL_SetRenderDrawColor(ren,236,232,218,255);SDL_RenderFillRect(ren,&sheet);SDL_Rect pillow{sx-10,sy-4,5,8};SDL_SetRenderDrawColor(ren,252,250,246,255);SDL_RenderFillRect(ren,&pillow);SDL_SetRenderDrawColor(ren,170,88,64,255);SDL_Rect blanket{sx+1,sy-4,9,8};SDL_RenderFillRect(ren,&blanket);}
                {int sx=(int)(W*.5f+(sm->x-field_cam_x)*sc),sy=(int)(H*.5f+(sm->y-field_cam_y)*sc);SDL_SetRenderDrawColor(ren,72,46,26,255);SDL_RenderDrawLine(ren,sx-12,sy-7,sx+12,sy+7);SDL_RenderDrawLine(ren,sx-12,sy+7,sx+12,sy-7);SDL_RenderDrawLine(ren,sx-12,sy-7,sx+12,sy-7);SDL_RenderDrawLine(ren,sx-12,sy+7,sx+12,sy+7);SDL_SetRenderDrawColor(ren,250,120,40,255);SDL_Rect flame{sx-5,sy-14,10,12};SDL_RenderFillRect(ren,&flame);SDL_SetRenderDrawColor(ren,255,220,90,255);SDL_Rect inner{sx-2,sy-10,4,7};SDL_RenderFillRect(ren,&inner);}
                npcs.draw_topdown(ren,W,H,npcSheet,field_cam_x,field_cam_y,sc);
                // drag preview
                if(field_drag){int scale=(int)(32*sc);int stx=(int)std::floor((field_cam_x+(mouse_x-W/2)/sc)/32),sty=(int)std::floor((field_cam_y+(mouse_y-H/2)/sc)/32);int x0=std::min(stx,field_start_tx),x1=std::max(stx,field_start_tx);int y0=std::min(sty,field_start_ty),y1=std::max(sty,field_start_ty);SDL_Rect r{(int)(W*.5f+(x0*32-field_cam_x)*sc),(int)(H*.5f+(y0*32-field_cam_y)*sc),(int)((x1-x0+1)*32*sc),(int)((y1-y0+1)*32*sc)};SDL_SetRenderDrawColor(ren,field_erase?240:230,field_erase?90:240,field_erase?70:150,110);SDL_RenderFillRect(ren,&r);SDL_SetRenderDrawColor(ren,field_erase?255:245,field_erase?120:250,field_erase?100:180,255);SDL_RenderDrawRect(ren,&r);}
                // compact bottom-centre field/orchard selector
                SDL_Rect bar{0,H-104,W,104};SDL_SetRenderDrawColor(ren,20,19,17,245);SDL_RenderFillRect(ren,&bar);SDL_SetRenderDrawColor(ren,150,120,72,255);SDL_RenderDrawLine(ren,0,H-104,W,H-104);
                for(int i=0;i<2;i++){SDL_Rect b{W/2-170+i*180,H-88,160,56};SDL_SetRenderDrawColor(ren,field_tool==i?84:44,field_tool==i?70:42,field_tool==i?44:36,255);SDL_RenderFillRect(ren,&b);SDL_SetRenderDrawColor(ren,220,176,90,255);SDL_RenderDrawRect(ren,&b);if(i==1&&orchardIcon){SDL_Rect ir{b.x+8,b.y+7,42,42};SDL_RenderCopy(ren,orchardIcon,nullptr,&ir);draw5(ren,"ORCHARD",b.x+56,b.y+18,2,240,226,190);}else draw5(ren,i?"ORCHARD":"FIELD",b.x+26,b.y+18,2,240,226,190);}
                draw5(ren,"B/ESC EXIT    WASD PAN    WHEEL ZOOM    LEFT DRAG DESIGNATE    RIGHT DRAG CLEAR",28,H-116,1,210,198,174);
                draw5(ren,"CLICK A FIELD TO CYCLE ITS CROP",W/2-170,H-134,1,210,198,174);
            }
        }
        if(field_menu){
            SDL_SetRenderDrawColor(ren,245,240,220,255);
            SDL_RenderDrawLine(ren,mouse_x,mouse_y,mouse_x+16,mouse_y+5);
            SDL_RenderDrawLine(ren,mouse_x+16,mouse_y+5,mouse_x+7,mouse_y+14);
            SDL_RenderDrawLine(ren,mouse_x+7,mouse_y+14,mouse_x,mouse_y);
            SDL_SetRenderDrawColor(ren,20,20,24,255);
            SDL_RenderDrawLine(ren,mouse_x+2,mouse_y+2,mouse_x+12,mouse_y+6);
        }
        if(!worldmap.is_open() && !inventory && !crafting && !workbench_menu && !chest_menu && !npc_menu && !jobs_menu && !field_menu && !market_menu && !paused)
            {Uint64 mm=SDL_GetPerformanceCounter();worldmap.draw_minimap(ren,W,H,p.x,p.y,p.yaw,settlements);pmark(10,mm);}
        draw_level_fx(ren,W,H,level_fx,level_fx_life,level_fx_level);
        SDL_RenderPresent(ren);
        pmark(11,pframe_start);
        if(PROF){pframe++;if(pframe>=120){fprintf(stderr,"PROF frame=%.2fms [ground=%.2f plants=%.2f trees=%.2f blocks=%.2f wb=%.2f chest=%.2f settle=%.2f farms=%.2f sort=%.2f draw=%.2f mini=%.2f] maxframe=%.1f maxground=%.1f maxsettle=%.1f maxsort=%.1f maxdraw=%.1f maxmini=%.1f scene=%zu\n",pacc[11]/pframe,pacc[0]/pframe,pacc[1]/pframe,pacc[2]/pframe,pacc[3]/pframe,pacc[4]/pframe,pacc[5]/pframe,pacc[6]/pframe,pacc[7]/pframe,pacc[8]/pframe,pacc[9]/pframe,pacc[10]/pframe,pmax[11],pmax[0],pmax[6],pmax[8],pmax[9],pmax[10],pscene);for(int i=0;i<12;i++){pacc[i]=0;pmax[i]=0;}pframe=0;pscene=0;}}
        SDL_Delay(1);
    }
    if(!restart_game)save_game(save_path(game_slot),p,hotbar,hotbar_count,inv,inv_count,hotbar_grade,inv_grade,selected,wstate,captured_count,world_clock,world_seed,blocks,workbenches,chests,farms,settlements,npcs,ship,horses,deliveries,stones,clays);
    if(restart_game){
        char path[1024];ssize_t n=readlink("/proc/self/exe",path,sizeof(path)-1);
        if(n>0){path[n]=0;SDL_DestroyRenderer(ren);SDL_DestroyWindow(win);SDL_Quit();execl(path,path,(char*)nullptr);}
    }
    if(hand)SDL_DestroyTexture(hand);
    if(portrait)SDL_DestroyTexture(portrait);
    SDL_DestroyRenderer(ren);SDL_DestroyWindow(win);SDL_Quit();return 0;
}
