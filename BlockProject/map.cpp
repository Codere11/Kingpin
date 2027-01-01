#include <cstdio>
#include <cstdlib>
#include "map.hpp"
#include "factions.hpp"
#include "biomes.hpp"
#include "delivery.hpp"
#include "chest.hpp"
#include "npc.hpp"
#include <cmath>
#include <cstring>
#include <algorithm>
#include <vector>
#include <cstdint>
#include <string>
#include <map>
#include <ostream>
#include <istream>
#include <fstream>
void draw5(SDL_Renderer*,const std::string&,int,int,int,Uint8,Uint8,Uint8);
static const int N=160;
static const float MIN_HALF=6000.0f,MAX_HALF=BP_WORLD_HALF;
static const float MIN_TEAM_HALF=100.0f,MAX_TEAM_HALF=1000000.0f;
static const float TEAM_GRID_WORLD=2000.0f;
static const float TEAM_REF_HALF=BP_WORLD_HALF*0.15f;
static const Uint8 PAPER[3]={72,66,54},OCEAN[3]={30,92,150},BORDER[3]={18,16,20};
static const Uint8 SNOW[3]={236,246,255},DESERT[3]={246,214,132},FOREST[3]={104,184,96},SAVANNA[3]={232,198,92};
static const Uint8 BARREN[3]={158,158,150},TROPICS[3]={42,178,96},FLOWER[3]={190,120,214},BLACK[3]={52,44,66},BLAST[3]={184,78,48},COLORFUL[3]={104,190,142},STONE[3]={150,144,132},CLAY[3]={186,132,100};
static const Uint8 TREE[3]={58,156,78},TRUNK[3]={126,88,50},CACTUS[3]={64,178,94},BANANA[3]={255,218,64},ACACIA[3]={190,174,78};
static const Uint8 FLOWER_P[3]={142,74,196},FLOWER_L[3]={204,142,240};
static const Uint8 TAIGA_S[3]={40,96,80};
static void put(std::vector<Uint8>&p,int x,int y,const Uint8 c[3]){if(x<0||y<0||x>=N||y>=N)return;int o=(y*N+x)*4;p[o]=c[0];p[o+1]=c[1];p[o+2]=c[2];p[o+3]=255;}
static void line(std::vector<Uint8>&p,int x0,int y0,int x1,int y1,const Uint8 c[3]){int dx=std::abs(x1-x0),sx=x0<x1?1:-1,dy=-std::abs(y1-y0),sy=y0<y1?1:-1,err=dx+dy;for(;;){put(p,x0,y0,c);if(x0==x1&&y0==y1)break;int e2=2*err;if(e2>=dy){err+=dy;x0+=sx;}if(e2<=dx){err+=dx;y0+=sy;}}}
static int cls(const GroundSample&g){return g.biome;}
static void biome_col(int b,Uint8*c){
    if(b==-1){c[0]=30;c[1]=92;c[2]=150;return;}
    if(b==-2){c[0]=236;c[1]=210;c[2]=158;return;}
    static const Uint8 p[17][3]={
        {214,210,198},{150,174,104},{72,132,110},{128,198,82},{84,174,74},
        {66,144,84},{246,212,132},{232,198,92},{42,170,82},{158,158,150},
        {34,184,104},{196,128,222},{52,44,66},{184,78,48},{104,190,142},{150,144,132},{186,132,100}};
    c[0]=p[b][0];c[1]=p[b][1];c[2]=p[b][2];
}
static const Uint8* stroke(int b){if(b==0)return SNOW;if(b==2)return TAIGA_S;if(b==6)return DESERT;if(b==7)return SAVANNA;if(b==9)return BARREN;if(b==10)return TROPICS;if(b==11)return FLOWER;if(b==12)return BLACK;if(b==13)return BLAST;if(b==14)return COLORFUL;if(b==15)return STONE;if(b==16)return CLAY;return FOREST;}
struct MapIcon { int w=0,h=0; std::vector<uint8_t> px; };
// ---- messenger pigeon icon (two wing-flap frames, side view facing right) ----
static void ic_set(std::vector<Uint8>&p,int S,int x,int y,int r,int g,int b){
    if(x<0||y<0||x>=S||y>=S)return;
    int o=(y*S+x)*4;p[o]=(Uint8)r;p[o+1]=(Uint8)g;p[o+2]=(Uint8)b;p[o+3]=255;
}
static void ic_ellipse(std::vector<Uint8>&p,int S,float cx,float cy,float rx,float ry,int r,int g,int b){
    for(int y=(int)std::floor(cy-ry);y<=(int)std::ceil(cy+ry);y++)
    for(int x=(int)std::floor(cx-rx);x<=(int)std::ceil(cx+rx);x++){
        float dx=(x+0.5f-cx)/rx,dy=(y+0.5f-cy)/ry;
        if(dx*dx+dy*dy<=1.0f)ic_set(p,S,x,y,r,g,b);
    }
}
static void ic_tri(std::vector<Uint8>&p,int S,float ax,float ay,float bx,float by,float cx,float cy,int r,int g,int b){
    float minx=std::min(ax,std::min(bx,cx)),maxx=std::max(ax,std::max(bx,cx));
    float miny=std::min(ay,std::min(by,cy)),maxy=std::max(ay,std::max(by,cy));
    auto e=[&](float x1,float y1,float x2,float y2,float px,float py){return (px-x1)*(y2-y1)-(py-y1)*(x2-x1);};
    for(int y=(int)std::floor(miny);y<=(int)std::ceil(maxy);y++)
    for(int x=(int)std::floor(minx);x<=(int)std::ceil(maxx);x++){
        float px=x+0.5f,py=y+0.5f;
        float d1=e(ax,ay,bx,by,px,py),d2=e(bx,by,cx,cy,px,py),d3=e(cx,cy,ax,ay,px,py);
        bool neg=(d1<0)||(d2<0)||(d3<0),pos=(d1>0)||(d2>0)||(d3>0);
        if(!(neg&&pos))ic_set(p,S,x,y,r,g,b);
    }
}
static SDL_Texture* make_pigeon_icon(SDL_Renderer*r,int frame){
    const int S=32;std::vector<Uint8> p((size_t)S*S*4,0);
    ic_tri(p,S,10,17,1,12,1,21,196,198,212);                  // tail
    ic_tri(p,S,10,17,2,15,2,18,216,218,230);
    ic_ellipse(p,S,16,17,8,4.5f,236,236,244);                 // body
    ic_ellipse(p,S,16,18.4f,6.5f,2.6f,206,208,220);
    ic_ellipse(p,S,21,13,3.4f,3.6f,236,236,244);              // neck
    ic_ellipse(p,S,23.5f,10.5f,3.3f,3.1f,244,244,250);        // head
    ic_tri(p,S,26,9.4f,31,11.2f,26,12.8f,238,158,66);         // beak
    ic_ellipse(p,S,24.8f,10.2f,1.15f,1.15f,26,26,34);         // eye
    if(frame==0){                                             // wings up
        ic_tri(p,S,10,17,22,15,11,0,118,122,140);
        ic_tri(p,S,11,16.5f,20,15,12,2,184,188,206);
        ic_tri(p,S,12,16,18,15,12,6,210,214,228);
    }else{                                                    // wings down
        ic_tri(p,S,10,18,22,16,12,31,118,122,140);
        ic_tri(p,S,11,18,20,16.5f,13,29,184,188,206);
        ic_tri(p,S,12,18.5f,18,17,13,25,210,214,228);
    }
    SDL_Texture*t=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,S,S);
    if(!t)return nullptr;
    SDL_UpdateTexture(t,nullptr,p.data(),S*4);
    SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND);
    return t;
}
static MapIcon load_map_icon(const char*name){
    MapIcon o;char path[128];std::snprintf(path,sizeof(path),"map_icons/%s.bmp",name);
    SDL_Surface*raw=SDL_LoadBMP(path);if(!raw)return o;
    SDL_Surface*s=SDL_ConvertSurfaceFormat(raw,SDL_PIXELFORMAT_RGBA32,0);SDL_FreeSurface(raw);
    if(!s)return o;o.w=s->w;o.h=s->h;o.px.resize(o.w*o.h*4);
    for(int y=0;y<o.h;y++)for(int x=0;x<o.w;x++){
        Uint8 r,g,b,a;Uint32 c=((Uint32*)((Uint8*)s->pixels+y*s->pitch))[x];SDL_GetRGBA(c,s->format,&r,&g,&b,&a);
        int q=(y*o.w+x)*4;o.px[q]=r;o.px[q+1]=g;o.px[q+2]=b;o.px[q+3]=a;
    }
    SDL_FreeSurface(s);return o;
}
static void blit_icon(std::vector<Uint8>&p,const MapIcon&ic,int x,int y){
    for(int j=0;j<ic.h;j++)for(int i=0;i<ic.w;i++){
        const Uint8*c=&ic.px[(j*ic.w+i)*4];if(c[3]<16)continue;
        int xx=x+i-ic.w/2,yy=y+j-ic.h/2;if(xx<0||yy<0||xx>=N||yy>=N)continue;
        int o=(yy*N+xx)*4;p[o]=c[0];p[o+1]=c[1];p[o+2]=c[2];p[o+3]=255;
    }
}
static std::map<std::pair<const MapIcon*,int>,SDL_Texture*> g_icon_tex_plain;
static void screen_icon_cached(SDL_Renderer*r,const MapIcon&ic,int x,int y,int sc){
    auto key=std::make_pair(&ic,sc);auto it=g_icon_tex_plain.find(key);
    if(it==g_icon_tex_plain.end()){
        int w=ic.w*sc,h=ic.h*sc;
        SDL_Surface*s=SDL_CreateRGBSurfaceWithFormat(0,w,h,32,SDL_PIXELFORMAT_RGBA32);
        SDL_FillRect(s,nullptr,SDL_MapRGBA(s->format,0,0,0,0));
        for(int j=0;j<ic.h;j++)for(int i=0;i<ic.w;i++){const Uint8*q=&ic.px[(j*ic.w+i)*4];if(q[3]<24)continue;SDL_Rect p{i*sc,j*sc,sc,sc};SDL_FillRect(s,&p,SDL_MapRGBA(s->format,q[0],q[1],q[2],q[3]));}
        SDL_Texture*t=SDL_CreateTextureFromSurface(r,s);SDL_FreeSurface(s);
        if(t)SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND);
        it=g_icon_tex_plain.emplace(key,t).first;
    }
    if(it->second){SDL_Rect d{x-ic.w*sc/2,y-ic.h*sc/2,ic.w*sc,ic.h*sc};SDL_RenderCopy(r,it->second,nullptr,&d);}
}
static void screen_icon(SDL_Renderer*r,const MapIcon&ic,int x,int y,int sc){
    for(int j=0;j<ic.h;j++)for(int i=0;i<ic.w;i++){
        const Uint8*q=&ic.px[(j*ic.w+i)*4];if(q[3]<24)continue;
        SDL_Rect p{x+(i-ic.w/2)*sc,y+(j-ic.h/2)*sc,sc,sc};
        SDL_SetRenderDrawColor(r,q[0],q[1],q[2],255);SDL_RenderFillRect(r,&p);
    }
}
// Icon with a 2 px black silhouette, rendered from a cached texture (a per-pixel
// SDL_RenderFillRect loop asked for 512 draw calls per marker -- with the map
// zoomed out to 100 camps that alone stalled the map).
static std::map<const MapIcon*,std::pair<SDL_Texture*,int>> g_icon_tex;
static void screen_icon_outlined(SDL_Renderer*r,const MapIcon&ic,int x,int y,int sc){
    auto it=g_icon_tex.find(&ic);
    if(it==g_icon_tex.end()||it->second.second!=sc){
        int w=ic.w*sc+4,h=ic.h*sc+4;
        SDL_Surface*s=SDL_CreateRGBSurfaceWithFormat(0,w,h,32,SDL_PIXELFORMAT_RGBA32);
        SDL_FillRect(s,nullptr,SDL_MapRGBA(s->format,0,0,0,0));
        for(int pass=0;pass<2;pass++){
            for(int j=0;j<ic.h;j++)for(int i=0;i<ic.w;i++){
                const Uint8*q=&ic.px[(j*ic.w+i)*4];
                if(q[3]<24)continue;
                SDL_Rect p = (pass==0) ? SDL_Rect{i*sc,j*sc,sc+4,sc+4}
                                       : SDL_Rect{i*sc+2,j*sc+2,sc,sc};
                SDL_FillRect(s,&p,SDL_MapRGBA(s->format,
                    pass==0?8:q[0],pass==0?7:q[1],pass==0?7:q[2],255));
            }
        }
        SDL_Texture*t=SDL_CreateTextureFromSurface(r,s);
        SDL_FreeSurface(s);
        if(t)SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND);
        g_icon_tex[&ic]={t,sc};
        it=g_icon_tex.find(&ic);
    }
    SDL_Texture*t=it->second.first;
    if(!t)return;
    SDL_Rect dst{x-(ic.w*sc)/2-2,y-(ic.h*sc)/2-2,ic.w*sc+4,ic.h*sc+4};
    SDL_RenderCopy(r,t,nullptr,&dst);
}
static void tree_icon(std::vector<Uint8>&p,int x,int y,bool snow){put(p,x,y+1,TRUNK);put(p,x+1,y+1,TRUNK);line(p,x-3,y+1,x+4,y+1,snow?SNOW:TREE);line(p,x-2,y,x+3,y,snow?SNOW:TREE);put(p,x,y-1,snow?SNOW:TREE);put(p,x+1,y-1,snow?SNOW:TREE);}
static void black_tree(std::vector<Uint8>&p,int x,int y){const Uint8 t[3]={42,38,44},c[3]={34,30,38};put(p,x,y+1,t);put(p,x+1,y+1,t);line(p,x-3,y+1,x+4,y+1,c);line(p,x-2,y,x+3,y,c);put(p,x,y-1,c);}
static void cactus(std::vector<Uint8>&p,int x,int y){put(p,x,y-3,CACTUS);put(p,x+1,y-3,CACTUS);put(p,x,y-2,CACTUS);put(p,x+1,y-2,CACTUS);put(p,x,y-1,CACTUS);put(p,x+1,y-1,CACTUS);put(p,x,y,CACTUS);put(p,x+1,y,CACTUS);put(p,x-2,y-1,CACTUS);put(p,x+2,y-1,CACTUS);}
static void acacia(std::vector<Uint8>&p,int x,int y){put(p,x,y+1,TRUNK);put(p,x+1,y+1,TRUNK);line(p,x-4,y+1,x+5,y+1,ACACIA);line(p,x-2,y-2,x+3,y-2,ACACIA);line(p,x-3,y,x+4,y,const_cast<Uint8*>(SNOW));}
static void banana_icon(std::vector<Uint8>&p,int x,int y){put(p,x-3,y,BANANA);put(p,x-2,y-1,BANANA);put(p,x-1,y-2,BANANA);put(p,x,y-2,BANANA);put(p,x+1,y-1,BANANA);put(p,x+2,y,BANANA);}
static void flower_icon(std::vector<Uint8>&p,int x,int y){put(p,x,y,FLOWER_P);put(p,x-2,y-1,FLOWER_P);put(p,x+2,y-1,FLOWER_P);put(p,x-1,y+1,FLOWER_P);put(p,x+1,y+1,FLOWER_P);put(p,x,y-2,FLOWER_L);}
static const char* crop_product_name(int k){
    static const char*names[22]={"WHEAT","TOBACCO","BERRIES","MUSHROOM","CACTUS","AGAVE","COTTON","CHILI","HARDBERRY","PIPELEAF","BANANA","COCOA","","","","","HIGHFLOWER","HONEYFLOWER","BLACKBERRY","BLACK RESIN","BOOM BERRY","POMEGRENADE"};
    return (k>=0&&k<22)?names[k]:"";
}
static const char* style_product_name(int id){
    static const char*names[16]={
        "CHILI BEER","CHILI MEZCAL","STEEL ALE","STEELWORM","BANANALE","BRAGGOT","CHOCOLATE STOUT","BANANA BREAD",
        "HONEY TOAST","BERRY TART","MEAT PIE","CHILI CHOCOLATE","HONEY CIGAR","HIGHFLOWER TEA","MELOMEL","CACTUS MEAD"};
    return (id>=67&&id<=82)?names[id-67]:"";
}
static void ship_icon(SDL_Renderer*r,int px,int py){
    // Exact Python map._ship_icon: brown hull, mast, cream sail, grey edging.
    auto tri=[&](float ax,float ay,float bx,float by,float cx,float cy,Uint8 cr,Uint8 cg,Uint8 cb){
        SDL_Vertex v[3];
        v[0].position={ax,ay};v[1].position={bx,by};v[2].position={cx,cy};
        for(int i=0;i<3;i++){v[i].color={cr,cg,cb,255};v[i].tex_coord={0,0};}
        SDL_RenderGeometry(r,nullptr,v,3,nullptr,0);
    };
    auto line2=[&](int x0,int y0,int x1,int y1,Uint8 cr,Uint8 cg,Uint8 cb){
        SDL_SetRenderDrawColor(r,cr,cg,cb,255);
        SDL_RenderDrawLine(r,x0,y0,x1,y1);SDL_RenderDrawLine(r,x0+1,y0,x1+1,y1);
    };
    // hull: (px-13,py+3) -> (px+13,py+3) -> (px+8,py+9) -> (px-8,py+9)
    tri(px-13,py+3,px+13,py+3,px+8,py+9,116,86,56);
    tri(px-13,py+3,px+8,py+9,px-8,py+9,116,86,56);
    line2(px,py-12,px,py+4,70,54,38);
    tri(px+2,py-12,px+13,py-2,px+2,py+3,238,234,218);
    // thin edging on the sail
    SDL_SetRenderDrawColor(r,170,160,140,255);
    SDL_RenderDrawLine(r,px+2,py-12,px+13,py-2);
    SDL_RenderDrawLine(r,px+13,py-2,px+2,py+3);
    SDL_RenderDrawLine(r,px+2,py+3,px+2,py-12);
}
static void rock_icon(std::vector<Uint8>&p,int x,int y){const Uint8 d[3]={66,66,64},m[3]={116,116,112},l[3]={174,174,168};line(p,x-4,y+2,x-2,y-1,m);line(p,x-2,y-1,x+2,y-3,m);line(p,x+2,y-3,x+4,y,m);line(p,x+4,y,x+4,y+2,m);line(p,x-4,y+2,x+4,y+2,d);line(p,x-3,y-1,x-1,y-3,l);}
static void player_marker(SDL_Renderer*r,int x,int y,float yaw,int scale){
    float fx=std::cos(yaw),fy=std::sin(yaw),px=-fy,py=fx;
    int tx=x+(int)(fx*scale*1.5f),ty=y+(int)(fy*scale*1.5f);
    int ax=x-(int)(fx*scale*.7f)+(int)(px*scale*.8f),ay=y-(int)(fy*scale*.7f)+(int)(py*scale*.8f);
    int bx=x-(int)(fx*scale*.7f)-(int)(px*scale*.8f),by=y-(int)(fy*scale*.7f)-(int)(py*scale*.8f);
    SDL_Vertex v[3];v[0].position={(float)tx,(float)ty};v[1].position={(float)ax,(float)ay};v[2].position={(float)bx,(float)by};
    for(int i=0;i<3;i++){v[i].color={250,248,238,255};v[i].tex_coord={0,0};}
    SDL_RenderGeometry(r,nullptr,v,3,nullptr,0);
    SDL_SetRenderDrawColor(r,16,14,12,255);
    SDL_RenderDrawLine(r,tx,ty,ax,ay);SDL_RenderDrawLine(r,ax,ay,bx,by);SDL_RenderDrawLine(r,bx,by,tx,ty);
}
static void map_geom(int W,int H,int&x0,int&y0,int&size){
    size=std::min(W-120,H-120);x0=W/2-size/2;y0=H/2-size/2;
}
static void team_mode_geom(int W,int H,int&ox,int&oy,int&dx,int&dy,int&bw,int&bh){
    int x0,y0,size;map_geom(W,H,x0,y0,size);
    bw=190;bh=36;int gap=12;int total=bw*2+gap;
    ox=x0+size/2-total/2;oy=y0+12;dx=ox+bw+gap;dy=oy;
}
struct TeamLayout {
    int x0,y0,size,rows,cols,cw,ch,gap,gx,gy,gridW,gridH;
    int saveX,saveY,saveW,saveH,clearX,clearY,palY,palCW,palCH,palGap;
    int eqX,eqY,eqW,eqH,armorX,armorY,armorW,armorH,armorGap;
    int weaponX,weaponY,weaponW,weaponH,boostX,boostY,boostW,boostH;
};
static TeamLayout team_layout(int mode){
    TeamLayout L{};
    L.x0=0;L.y0=0;L.size=600;
    L.rows=mode==0?3:2;L.cols=5;L.gap=8;
    L.gridW=552;
    L.cw=(L.gridW-4*L.gap)/5;L.ch=56;
    L.gx=(600-L.gridW)/2;L.gy=64;
    L.gridH=L.rows*L.ch+(L.rows-1)*L.gap;
    L.saveW=180;L.saveH=30;int btnGap=14;int total=L.saveW*2+btnGap;
    int bx=(600-total)/2;
    L.saveX=bx;L.saveY=L.gy+L.gridH+10;L.clearX=bx+L.saveW+btnGap;L.clearY=L.saveY;
    L.palY=L.saveY+L.saveH+12;L.palGap=8;L.palCH=58;L.palCW=(L.gridW-2*L.palGap)/3;
    L.eqX=24;L.eqY=L.palY+2*L.palCH+L.palGap+8;L.eqW=552;L.eqH=154;
    L.armorW=160;L.armorH=26;L.armorGap=8;
    L.armorX=(600-L.armorW)/2;L.armorY=L.eqY+20;
    L.weaponW=150;L.weaponH=50;L.weaponX=L.armorX-16-L.weaponW;
    L.weaponY=L.armorY+(L.armorH+L.armorGap)+L.armorH/2-L.weaponH/2;
    L.boostW=150;L.boostH=50;L.boostX=L.armorX+L.armorW+16;L.boostY=L.weaponY;
    return L;
}
struct TeamXf { int x0,y0,size; float sc,offX,offY; };
static void team_panel_grid(int n,int&cols,int&rows,int&boardW,int&boardH){
    const int gap=80;
    if(n<=1){cols=1;rows=1;}
    else if(n==2){cols=2;rows=1;}
    else if(n<=4){cols=2;rows=2;}
    else {cols=3;rows=(n+2)/3;}
    boardW=cols*600+(cols-1)*gap;
    boardH=rows*600+(rows-1)*gap;
}
static TeamXf team_xf(int W,int H,float cx,float cy,float half,float ax,float ay,float boardW,float boardH){
    TeamXf t{};
    map_geom(W,H,t.x0,t.y0,t.size);
    float zc=half/TEAM_REF_HALF;
    t.sc=(float)t.size/(600.0f*zc);
    t.offX=300.0f*zc-boardW*0.5f+(ax-cx)/100.0f;
    t.offY=300.0f*zc-boardH*0.5f+(ay-cy)/100.0f;
    return t;
}
static const char* TEAM_CLASS_NAME[6]={"RIFLEMAN","SNIPER","MEDIC","GRENADIER","AXEMAN","ARCHER"};
static const Uint8 TEAM_CLASS_RGB[6][3]={{142,174,200},{110,150,100},{224,94,86},{226,158,68},{184,126,84},{176,138,204}};
static const char* TEAM_ARMOR_NAME[4]={"HEAD","TORSO","ARMS","LEGS"};
static int team_weapon_count(int type){return type==1?2:1;}
static const char* team_weapon_name(int type,int idx){
    if(type==1)return idx==1?"RIFLE":"MUSKET";
    if(type==2)return "SNIPER RIFLE";
    if(type==3)return "MEDIC KIT";
    if(type==4)return "POMEGRANADE";
    if(type==5)return "AXE";
    if(type==6)return "BOW";
    return "NONE";
}
static std::string team_template_path(){
    const char*h=std::getenv("HOME");
    if(h&&*h)return std::string(h)+"/.local/share/SettleWest/team_templates.dat";
    return "team_templates.dat";
}
static void draw_soldier_icon(SDL_Renderer*r,int type,int cx,int cy,float s,Uint8 cr,Uint8 cg,Uint8 cb){
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    auto line=[&](float x0,float y0,float x1,float y1,Uint8 R,Uint8 G,Uint8 B){
        SDL_SetRenderDrawColor(r,R,G,B,255);SDL_RenderDrawLine(r,(int)std::lround(x0),(int)std::lround(y0),(int)std::lround(x1),(int)std::lround(y1));
    };
    auto thick=[&](float x0,float y0,float x1,float y1,Uint8 R,Uint8 G,Uint8 B,int w){
        for(int o=-w/2;o<=w/2;o++){
            if(std::abs((int)(x1-x0))>=std::abs((int)(y1-y0)))line(x0,y0+o,x1,y1+o,R,G,B);
            else line(x0+o,y0,x1+o,y1,R,G,B);
        }
    };
    if(type==1){
        thick(cx-s*0.9f,cy+s*0.55f,cx+s*0.9f,cy-s*0.45f,cr,cg,cb,3);
        thick(cx-s*0.75f,cy+s*0.35f,cx-s*0.95f,cy+s*0.75f,190,150,102,4);
        line(cx+s*0.15f,cy-s*0.1f,cx+s*0.45f,cy-s*0.55f,235,235,225);
    }else if(type==2){
        for(int i=0;i<20;i++){float a0=i*6.2831853f/20.0f,a1=(i+1)*6.2831853f/20.0f;line(cx+std::cos(a0)*s*0.72f,cy+std::sin(a0)*s*0.72f,cx+std::cos(a1)*s*0.72f,cy+std::sin(a1)*s*0.72f,cr,cg,cb);}
        line(cx-s,cy,cx+s,cy,235,235,225);line(cx,cy-s,cx,cy+s,235,235,225);
        SDL_SetRenderDrawColor(r,245,238,214,255);SDL_Rect d{cx-2,cy-2,5,5};SDL_RenderFillRect(r,&d);
    }else if(type==3){
        SDL_SetRenderDrawColor(r,245,238,214,255);
        SDL_Rect h{cx-(int)(s*0.85f),cy-(int)(s*0.28f),(int)(s*1.7f),(int)(s*0.56f)};SDL_RenderFillRect(r,&h);
        SDL_Rect v{cx-(int)(s*0.28f),cy-(int)(s*0.85f),(int)(s*0.56f),(int)(s*1.7f)};SDL_RenderFillRect(r,&v);
        SDL_SetRenderDrawColor(r,cr,cg,cb,255);SDL_Rect oh{cx-(int)(s*0.95f),cy-(int)(s*0.4f),(int)(s*1.9f),(int)(s*0.16f)};SDL_RenderFillRect(r,&oh);
    }else if(type==4){
        SDL_SetRenderDrawColor(r,cr,cg,cb,255);
        SDL_Rect r1{cx-(int)(s*0.62f),cy-(int)(s*0.55f),(int)(s*1.24f),(int)(s*1.1f)};SDL_RenderFillRect(r,&r1);
        SDL_SetRenderDrawColor(r,(Uint8)std::min(255,(int)cr+35),(Uint8)std::min(255,(int)cg+35),(Uint8)std::min(255,(int)cb+35),255);
        SDL_Rect r2{cx-(int)(s*0.48f),cy-(int)(s*0.35f),(int)(s*0.3f),(int)(s*0.55f)};SDL_RenderFillRect(r,&r2);
        line(cx,cy-s*0.55f,cx+s*0.15f,cy-s*0.95f,236,210,126);
        line(cx+s*0.15f,cy-s*0.95f,cx+s*0.42f,cy-s*0.82f,245,160,70);
    }else if(type==5){
        thick(cx-s*0.55f,cy+s*0.95f,cx+s*0.38f,cy-s*0.72f,178,128,78,3);
        thick(cx+s*0.10f,cy-s*0.72f,cx+s*0.72f,cy-s*0.05f,cr,cg,cb,5);
        thick(cx+s*0.20f,cy-s*0.36f,cx+s*0.62f,cy-s*0.60f,235,235,225,3);
    }else if(type==6){
        for(int i=0;i<10;i++){
            float a0=-1.15f+i*(2.3f/10.0f),a1=-1.15f+(i+1)*(2.3f/10.0f);
            line(cx-s*0.25f+std::cos(a0)*s*0.95f,cy+std::sin(a0)*s*0.95f,cx-s*0.25f+std::cos(a1)*s*0.95f,cy+std::sin(a1)*s*0.95f,cr,cg,cb);
        }
        line(cx-s*0.25f+std::cos(-1.15f)*s*0.95f,cy+std::sin(-1.15f)*s*0.95f,cx-s*0.25f+std::cos(1.15f)*s*0.95f,cy+std::sin(1.15f)*s*0.95f,235,235,225);
        thick(cx-s*0.65f,cy,cx+s*0.95f,cy,235,235,225,2);
        line(cx+s*0.95f,cy,cx+s*0.62f,cy-s*0.24f,245,238,214);
        line(cx+s*0.95f,cy,cx+s*0.62f,cy+s*0.24f,245,238,214);
    }
}
void MapSystem::ensure_team_templates(){
    if(team_tpl_loaded_)return;
    team_tpl_loaded_=true;
    team_saved_.clear();
    for(int i=0;i<15;i++){team_off_armor_[i]=0;team_off_weapon_[i]=0;}
    for(int i=0;i<10;i++){team_def_armor_[i]=0;team_def_weapon_[i]=0;}
    std::ifstream f(team_template_path(),std::ios::binary);
    if(!f)return;
    char magic[4]{};f.read(magic,4);
    if(std::memcmp(magic,"TPLV",4)==0){
        uint32_t cnt=0;if(!f.read((char*)&cnt,sizeof(cnt))||cnt>10000)return;
        team_saved_.resize(cnt);
        for(uint32_t k=0;k<cnt;k++){
            TeamSavedTemplate&r=team_saved_[k];
            if(!f.read((char*)&r.x,sizeof(r.x))||!f.read((char*)&r.y,sizeof(r.y)))return;
            if(!f.read((char*)r.off,sizeof(r.off)))return;
            if(!f.read((char*)r.def,sizeof(r.def)))return;
            if(!f.read((char*)r.off_armor,sizeof(r.off_armor)))return;
            if(!f.read((char*)r.off_weapon,sizeof(r.off_weapon)))return;
            if(!f.read((char*)r.def_armor,sizeof(r.def_armor)))return;
            if(!f.read((char*)r.def_weapon,sizeof(r.def_weapon)))return;
            for(int i=0;i<15;i++){r.off[i]=(r.off[i]>=0&&r.off[i]<=6)?r.off[i]:0;r.off_armor[i]&=15;r.off_weapon[i]=(r.off_weapon[i]>=0&&r.off_weapon[i]<=1)?r.off_weapon[i]:0;}
            for(int i=0;i<10;i++){r.def[i]=(r.def[i]>=0&&r.def[i]<=6)?r.def[i]:0;r.def_armor[i]&=15;r.def_weapon[i]=(r.def_weapon[i]>=0&&r.def_weapon[i]<=1)?r.def_weapon[i]:0;}
            auto sync=[&](int* types,int* arm,int* wp,int n){
                for(int i=0;i<n;i++){int t=types[i];if(t<=0)continue;for(int j=i+1;j<n;j++)if(types[j]==t){arm[j]=arm[i];wp[j]=wp[i];}}
            };
            sync(r.off,r.off_armor,r.off_weapon,15);
            sync(r.def,r.def_armor,r.def_weapon,10);
        }
        return;
    }
    bool with_eq=std::memcmp(magic,"TPLU",4)==0;
    if(!with_eq&&std::memcmp(magic,"TPLT",4)!=0)return;
    for(int i=0;i<15;i++){int v=0;if(!f.read((char*)&v,sizeof(v))){return;}team_off_[i]=(v>=0&&v<=6)?v:0;}
    for(int i=0;i<10;i++){int v=0;if(!f.read((char*)&v,sizeof(v))){return;}team_def_[i]=(v>=0&&v<=6)?v:0;}
    if(!with_eq)return;
    for(int i=0;i<15;i++){int a=0,w=0;if(!f.read((char*)&a,sizeof(a)))return;if(!f.read((char*)&w,sizeof(w)))return;team_off_armor_[i]=a&15;team_off_weapon_[i]=(w>=0&&w<=1)?w:0;}
    for(int i=0;i<10;i++){int a=0,w=0;if(!f.read((char*)&a,sizeof(a)))return;if(!f.read((char*)&w,sizeof(w)))return;team_def_armor_[i]=a&15;team_def_weapon_[i]=(w>=0&&w<=1)?w:0;}
    auto sync=[&](int* types,int* arm,int* wp,int n){
        for(int i=0;i<n;i++){int t=types[i];if(t<=0)continue;for(int j=i+1;j<n;j++)if(types[j]==t){arm[j]=arm[i];wp[j]=wp[i];}}
    };
    sync(team_off_,team_off_armor_,team_off_weapon_,15);
    sync(team_def_,team_def_armor_,team_def_weapon_,10);
}
bool MapSystem::save_team_templates(){
    std::ofstream f(team_template_path(),std::ios::binary|std::ios::trunc);
    if(!f)return false;
    f.write("TPLV",4);
    uint32_t cnt=(uint32_t)team_saved_.size();
    f.write((const char*)&cnt,sizeof(cnt));
    for(auto&r:team_saved_){
        f.write((const char*)&r.x,sizeof(r.x));f.write((const char*)&r.y,sizeof(r.y));
        f.write((const char*)r.off,sizeof(r.off));f.write((const char*)r.def,sizeof(r.def));
        f.write((const char*)r.off_armor,sizeof(r.off_armor));f.write((const char*)r.off_weapon,sizeof(r.off_weapon));
        f.write((const char*)r.def_armor,sizeof(r.def_armor));f.write((const char*)r.def_weapon,sizeof(r.def_weapon));
    }
    return f.good();
}
void MapSystem::deploy_saved_templates(){
    ensure_team_templates();
    if(!npcs_||!settlements_)return;
    for(auto&r:team_saved_){
        for(int si=0;si<settlements_->count();si++){
            const Settlement*s=settlements_->get(si);if(!s)continue;
            if((int)std::lround(s->x)!=r.x||(int)std::lround(s->y)!=r.y)continue;
            if(!npcs_->has_template_units(si))npcs_->apply_team_template(si,r.off,r.def,r.off_armor,r.off_weapon,r.def_armor,r.def_weapon);
            break;
        }
    }
}
void MapSystem::sync_team_template_from_selection(){
    ensure_team_templates();
    team_panels_.clear();
    auto find_record=[&](int sx,int sy)->TeamSavedTemplate*{
        for(auto&r:team_saved_)if(r.x==sx&&r.y==sy)return &r;
        return nullptr;
    };
    if(selected_si_.empty()||!settlements_){
        TeamPanelTemplate P;P.name="NO SETTLEMENT";
        std::memcpy(P.off,team_off_,sizeof(P.off));std::memcpy(P.def,team_def_,sizeof(P.def));
        std::memcpy(P.off_armor,team_off_armor_,sizeof(P.off_armor));std::memcpy(P.off_weapon,team_off_weapon_,sizeof(P.off_weapon));
        std::memcpy(P.def_armor,team_def_armor_,sizeof(P.def_armor));std::memcpy(P.def_weapon,team_def_weapon_,sizeof(P.def_weapon));
        team_panels_.push_back(P);
    }else{
        for(int si:selected_si_){
            if(team_panels_.size()>=12)break;
            const Settlement*s=settlements_->get(si);if(!s)continue;
            int sx=(int)std::lround(s->x),sy=(int)std::lround(s->y);
            TeamPanelTemplate tmp;
            if(TeamSavedTemplate*r=find_record(sx,sy)){
                std::memcpy(tmp.off,r->off,sizeof(tmp.off));std::memcpy(tmp.def,r->def,sizeof(tmp.def));
                std::memcpy(tmp.off_armor,r->off_armor,sizeof(tmp.off_armor));std::memcpy(tmp.off_weapon,r->off_weapon,sizeof(tmp.off_weapon));
                std::memcpy(tmp.def_armor,r->def_armor,sizeof(tmp.def_armor));std::memcpy(tmp.def_weapon,r->def_weapon,sizeof(tmp.def_weapon));
            }
            int same=-1;
            for(size_t pi=0;pi<team_panels_.size();pi++){
                const TeamPanelTemplate&q=team_panels_[pi];
                if(std::memcmp(tmp.off,q.off,sizeof(tmp.off))==0&&std::memcmp(tmp.def,q.def,sizeof(tmp.def))==0&&
                   std::memcmp(tmp.off_armor,q.off_armor,sizeof(tmp.off_armor))==0&&std::memcmp(tmp.off_weapon,q.off_weapon,sizeof(tmp.off_weapon))==0&&
                   std::memcmp(tmp.def_armor,q.def_armor,sizeof(tmp.def_armor))==0&&std::memcmp(tmp.def_weapon,q.def_weapon,sizeof(tmp.def_weapon))==0){same=(int)pi;break;}
            }
            if(same>=0){team_panels_[same].settlement_indices.push_back(si);}
            else{
                tmp.settlement_index=si;tmp.sx=sx;tmp.sy=sy;
                tmp.settlement_indices.push_back(si);
                tmp.name=s->name.empty()?("SETTLEMENT "+std::to_string(si+1)):s->name;
                team_panels_.push_back(tmp);
            }
        }
        if(team_panels_.empty()){
            TeamPanelTemplate P;P.name="NO SETTLEMENT";team_panels_.push_back(P);
        }
        for(auto&P:team_panels_){
            if(P.settlement_indices.size()>1)P.name=P.name+" +"+std::to_string(P.settlement_indices.size()-1);
        }
    }
    team_active_panel_=0;team_sel_=-1;team_paint_=0;
    int n=(int)team_panels_.size(),cols=1,rows=1,bw=600,bh=600;
    team_panel_grid(n,cols,rows,bw,bh);
    float fit=(n<=1)?1.0f:(std::max((float)bw,(float)bh)/600.0f*1.06f);
    cx_=team_anchor_x_;cy_=team_anchor_y_;
    half_=std::clamp(TEAM_REF_HALF*fit,MIN_TEAM_HALF,MAX_TEAM_HALF);
}
static void order_list_geom(int&ox,int&oy,int&ow,int&rowh){ox=18;oy=78;ow=300;rowh=28;}
static void order_editor_geom(int W,int H,int&ex,int&ey,int&ew,int&eh){
    ew=360;eh=294;ex=W-ew-18;ey=H-eh-78;
}
static void export_popup_geom(int W,int H,int&px,int&py,int&pw){
    (void)H;pw=360;px=W-pw-20;py=88;
}
static float export_radius(const Settlement&s){
    return std::max(1200.0f,s.clear_radius+260.0f);
}
bool MapSystem::logistics_visible(const Settlement&s) const{
    if(!s.conquered)return false;
    if(player_faction_>0&&s.faction!=player_faction_)return false;
    if(!chests_)return false;
    float r=export_radius(s);
    if(!chests_->has_coin_chest(s.x,s.y,r))return false;
    return !chests_->sellable_resources_in_radius(s.x,s.y,r).empty();
}
bool MapSystem::settlement_selected(int si) const{
    return std::find(selected_si_.begin(),selected_si_.end(),si)!=selected_si_.end();
}
void MapSystem::toggle_settlement_selected(int si,bool shift){
    if(si<0)return;
    auto it=std::find(selected_si_.begin(),selected_si_.end(),si);
    if(it!=selected_si_.end()){selected_si_.erase(it);return;}
    if(!shift)selected_si_.clear();
    selected_si_.push_back(si);
}
std::vector<int> MapSystem::settlement_resources(const Settlement&s) const{
    if(!chests_)return {};
    return chests_->sellable_resources_in_radius(s.x,s.y,export_radius(s));
}
int MapSystem::territory_at(float wx,float wy,const SettlementSystem& settlements) const{
    int best=-1;float bd=1e30f;
    for(int i=0;i<settlements.count();i++){
        const Settlement*s=settlements.get(i);if(!s)continue;
        float dx=wx-s->x,dy=wy-s->y;float d=dx*dx+dy*dy;
        if(d<bd){bd=d;best=i;}
    }
    return best;
}
void MapSystem::ensure_discovery_size(int n){
    if(n<0)n=0;
    if((int)visited_.size()<n){visited_.resize(n,0);}
    if((int)visited_biome_.size()<n){visited_biome_.resize(n,-1);}
}
void MapSystem::discover_home(int si,int faction){
    ensure_discovery_size(si+1);
    if(si>=0&&si<(int)visited_.size()){
        visited_[si]=1;
        if(visited_biome_[si]<0&&settlements_){
            const Settlement*s=settlements_->get(si);
            if(s){GroundSample gs;bp_ground_sample(s->x,s->y,(int)seed_,0,0,0,&gs);visited_biome_[si]=gs.biome;}
        }
    }
    if(faction>0&&faction<5)known_fac_[faction]=1;
    discovery_changed_=true;chart_disc_sig_=0;mini_disc_sig_=0;terr_sig_=0;
}
void MapSystem::discover_territory(int si){
    ensure_discovery_size(si+1);
    if(si<0||si>=(int)visited_.size())return;
    if(visited_[si])return;
    visited_[si]=1;
    if(visited_biome_[si]<0&&settlements_){
        const Settlement*s=settlements_->get(si);
        if(s){GroundSample gs;bp_ground_sample(s->x,s->y,(int)seed_,0,0,0,&gs);visited_biome_[si]=gs.biome;}
    }
    if(settlements_){
        const Settlement*s=settlements_->get(si);
        if(s&&s->faction>0&&s->faction<5){
            known_fac_[s->faction]=1;
            if(std::getenv("BP_TRACE"))fprintf(stderr,"DISCOVER territory=%d faction=%d biome=%d\n",si,s->faction,visited_biome_[si]);
        } else if(std::getenv("BP_TRACE"))fprintf(stderr,"DISCOVER territory=%d faction=0 biome=%d\n",si,visited_biome_[si]);
    }
    discovery_changed_=true;chart_disc_sig_=0;mini_disc_sig_=0;terr_sig_=0;
}
bool MapSystem::territory_visited(int si) const{
    return si>=0&&si<(int)visited_.size()&&visited_[si]!=0;
}
int MapSystem::territory_biome(int si) const{
    if(si<0||si>=(int)visited_biome_.size())return -1;
    return visited_biome_[si];
}
uint32_t MapSystem::discovery_sig() const{
    uint32_t h=2166136261u;
    for(uint8_t v:visited_){h^=(uint32_t)v;h*=16777619u;}
    h^=(uint32_t)visited_.size();h*=16777619u;
    for(int f=0;f<5;f++){h^=(uint32_t)known_fac_[f];h*=16777619u;}
    return h;
}
void MapSystem::save(std::ostream&o) const{
    uint32_t n=(uint32_t)visited_.size();o.write((const char*)&n,4);
    if(n)o.write((const char*)visited_.data(),n);
    for(uint32_t i=0;i<n;i++){int32_t b=i<(uint32_t)visited_biome_.size()?visited_biome_[i]:-1;o.write((const char*)&b,4);}
    for(int f=0;f<5;f++)o.write((const char*)&known_fac_[f],1);
}
void MapSystem::load(std::istream&i){
    selected_si_.clear();
    uint32_t n=0;if(!i.read((char*)&n,4)||n>100000)return;
    visited_.assign(n,0);if(n)i.read((char*)visited_.data(),n);
    visited_biome_.assign(n,-1);
    for(uint32_t k=0;k<n;k++){int32_t b=-1;i.read((char*)&b,4);visited_biome_[k]=b;}
    for(int f=0;f<5;f++)i.read((char*)&known_fac_[f],1);
    discovery_changed_=true;chart_disc_sig_=0;mini_disc_sig_=0;terr_sig_=0;
}
int MapSystem::hit_settlement(int x,int y,int W,int H,const SettlementSystem&settlements) const{
    int x0,y0,size;map_geom(W,H,x0,y0,size);
    if(x<x0||y<y0||x>x0+size||y>y0+size)return -1;
    for(int i=0;i<settlements.count();i++){
        const Settlement*s=settlements.get(i);if(!s)continue;
        if(!territory_visited(i))continue;
        if(logistics_&&!logistics_visible(*s))continue;
        int mx=x0+(int)((s->x-vx0_)/vw_*size);
        int my=y0+(int)((s->y-vy0_)/vh_*size);
        if(std::abs(x-mx)<=22&&std::abs(y-my)<=22)return i;
    }
    return -1;
}
bool MapSystem::hit_ship(int x,int y,int W,int H,float ship_x,float ship_y) const{
    int x0,y0,size;map_geom(W,H,x0,y0,size);
    int sx=x0+(int)((ship_x-vx0_)/vw_*size);
    int sy=y0+(int)((ship_y-vy0_)/vh_*size);
    sx=std::clamp(sx,x0+14,x0+size-14);sy=std::clamp(sy,y0+14,y0+size-14);
    return std::abs(x-sx)<=22&&std::abs(y-sy)<=22;
}
void MapSystem::team_click(int x,int y,int W,int H){
    int ox,oy,dx,dy,bw2,bh2;team_mode_geom(W,H,ox,oy,dx,dy,bw2,bh2);
    if(x>=ox&&x<ox+bw2&&y>=oy&&y<oy+bh2){if(team_mode_!=0)for(auto&q:team_panels_)q.sel=-1;team_mode_=0;return;}
    if(x>=dx&&x<dx+bw2&&y>=dy&&y<dy+bh2){if(team_mode_!=1)for(auto&q:team_panels_)q.sel=-1;team_mode_=1;return;}
    ensure_team_templates();
    if(team_panels_.empty())return;
    int npan=(int)team_panels_.size(),cols=1,rows=1,bw=600,bh=600;
    team_panel_grid(npan,cols,rows,bw,bh);
    TeamLayout L=team_layout(team_mode_);
    TeamXf tx=team_xf(W,H,cx_,cy_,half_,team_anchor_x_,team_anchor_y_,(float)bw,(float)bh);
    float boardX=(x-tx.x0)/tx.sc-tx.offX,boardY=(y-tx.y0)/tx.sc-tx.offY;
    const int pgap=80;int pi=-1;float bx=0,by=0;
    for(int q=0;q<npan;q++){
        float px0=(float)((q%cols)*(600+pgap)),py0=(float)((q/cols)*(600+pgap));
        float lx=boardX-px0,ly=boardY-py0;
        if(lx>=0&&lx<600&&ly>=0&&ly<600){pi=q;bx=lx;by=ly;break;}
    }
    if(pi<0)return;
    TeamPanelTemplate&P=team_panels_[pi];
    team_active_panel_=pi;
    int nslots=team_mode_==0?15:10;
    int* arr=team_mode_==0?P.off:P.def;
    int* armor=team_mode_==0?P.off_armor:P.def_armor;
    int* wpn=team_mode_==0?P.off_weapon:P.def_weapon;
    auto set_slot_type=[&](int idx,int typ){
        if(typ<=0||arr[idx]==typ)return;
        int src=-1;for(int j=0;j<nslots;j++)if(j!=idx&&arr[j]==typ){src=j;break;}
        armor[idx]=src>=0?armor[src]:0;
        wpn[idx]=src>=0?wpn[src]:0;
        arr[idx]=typ;
    };
    for(int i=0;i<nslots;i++){
        int rr=i/5,cc=i%5;
        int sx=L.gx+cc*(L.cw+L.gap),sy=L.gy+rr*(L.ch+L.gap);
        if(bx>=sx&&bx<sx+L.cw&&by>=sy&&by<sy+L.ch){
            P.sel=i;
            if(team_paint_>0)set_slot_type(i,team_paint_);
            return;
        }
    }
    if(bx>=L.saveX&&bx<L.saveX+L.saveW&&by>=L.saveY&&by<L.saveY+L.saveH){
        ensure_team_templates();
        if(P.settlement_indices.empty()||!settlements_){
            team_toast_="SELECT SETTLEMENT ON MAP";team_toast_until_=SDL_GetTicks()+1800;return;
        }
        int savedCount=0;
        for(int si:P.settlement_indices){
            const Settlement*s=settlements_->get(si);if(!s)continue;
            int sx=(int)std::lround(s->x),sy=(int)std::lround(s->y);
            TeamSavedTemplate* rec=nullptr;
            for(auto&r:team_saved_)if(r.x==sx&&r.y==sy){rec=&r;break;}
            if(!rec){TeamSavedTemplate nr{};nr.x=sx;nr.y=sy;team_saved_.push_back(nr);rec=&team_saved_.back();}
            std::memcpy(rec->off,P.off,sizeof(rec->off));
            std::memcpy(rec->def,P.def,sizeof(rec->def));
            std::memcpy(rec->off_armor,P.off_armor,sizeof(rec->off_armor));
            std::memcpy(rec->off_weapon,P.off_weapon,sizeof(rec->off_weapon));
            std::memcpy(rec->def_armor,P.def_armor,sizeof(rec->def_armor));
            std::memcpy(rec->def_weapon,P.def_weapon,sizeof(rec->def_weapon));
            savedCount++;
        }
        bool ok=savedCount>0&&save_team_templates();
        if(ok&&npcs_){
            for(int si:P.settlement_indices)npcs_->apply_team_template(si,P.off,P.def,P.off_armor,P.off_weapon,P.def_armor,P.def_weapon);
        }
        team_toast_=ok?(savedCount>1?("TEMPLATE SAVED x"+std::to_string(savedCount)):"TEMPLATE SAVED"):"SAVE FAILED";
        team_toast_until_=SDL_GetTicks()+1800;return;
    }
    if(bx>=L.clearX&&bx<L.clearX+L.saveW&&by>=L.saveY&&by<L.saveY+L.saveH){
        for(int i=0;i<nslots;i++){arr[i]=0;armor[i]=0;wpn[i]=0;}
        P.sel=-1;team_paint_=0;team_toast_="TEMPLATE CLEARED";team_toast_until_=SDL_GetTicks()+1800;return;
    }
    for(int k=0;k<6;k++){
        int rr=k/3,cc=k%3;
        int px=L.gx+cc*(L.palCW+L.palGap),py=L.palY+rr*(L.palCH+L.palGap);
        if(bx>=px&&bx<px+L.palCW&&by>=py&&by<py+L.palCH){
            team_paint_=k+1;
            if(P.sel>=0&&P.sel<nslots)set_slot_type(P.sel,k+1);
            return;
        }
    }
    bool has_sel=P.sel>=0&&P.sel<nslots;
    bool eq_active=has_sel&&arr[P.sel]>0;
    for(int r=0;r<4;r++){
        int ax=L.armorX,ay=L.armorY+r*(L.armorH+L.armorGap);
        if(bx>=ax&&bx<ax+L.armorW&&by>=ay&&by<ay+L.armorH){
            if(eq_active){
                int typ=arr[P.sel];
                int nm=armor[P.sel]^(1<<r);
                for(int j=0;j<nslots;j++)if(arr[j]==typ)armor[j]=nm;
            }
            return;
        }
    }
    if(bx>=L.weaponX&&bx<L.weaponX+L.weaponW&&by>=L.weaponY&&by<L.weaponY+L.weaponH){
        if(eq_active){
            int typ=arr[P.sel];
            int cnt=team_weapon_count(typ);
            if(cnt>1){
                int nw=(wpn[P.sel]+1)%cnt;
                for(int j=0;j<nslots;j++)if(arr[j]==typ)wpn[j]=nw;
            }
        }
        return;
    }
    if(bx>=L.boostX&&bx<L.boostX+L.boostW&&by>=L.boostY&&by<L.boostY+L.boostH)return;
}
void MapSystem::mouse_down(int x,int y,int W,int H,const SettlementSystem&settlements,float ship_x,float ship_y){
    if(!open_)return;mouse_x_=x;mouse_y_=y;
    if(diplo_si_>=0){
        int pw=600,ph=340,px=W/2-pw/2,py=H/2-ph/2;
        int bx=px+176,byy=py+150,bw=260,bh=44;
        if(x>=px&&x<px+pw&&y>=py&&y<py+ph){
            const Settlement*ds=settlements.get(diplo_si_);
            if(ds&&ds->faction>0&&pigeon_count_>0){
                bool atwar=diplomacy_&&diplomacy_->atWar(ds->faction);
                bool allied=diplomacy_&&diplomacy_->allied(ds->faction);
                if(x>=bx&&x<bx+bw&&y>=byy&&y<byy+bh){
                    // row 1: DECLARE WAR (peace, not allied) / OFFER PEACE (at war)
                    if(atwar){diplo_action_=2;diplo_faction_=ds->faction;diplo_si_=-1;}
                    else if(!allied){diplo_action_=1;diplo_faction_=ds->faction;diplo_si_=-1;}
                } else if(!atwar&&!allied&&x>=bx&&x<bx+bw&&y>=byy+52&&y<byy+52+bh){
                    // row 2: PROPOSE ALLIANCE
                    diplo_action_=3;diplo_faction_=ds->faction;diplo_si_=-1;
                }
            }
            return;
        }
        diplo_si_=-1;
        return;
    }
    int bw=210,bh=40,by=H-58,bxL=W/2-321,bxM=bxL+216,bxR=bxM+216;
    if(x>=bxL&&x<bxL+bw&&y>=by&&y<by+bh){logistics_=!logistics_;if(logistics_){territory_=false;teams_=false;}export_si_=-1;selected_order_=-1;dragging_=false;drag_from_=-1;return;}
    if(x>=bxM&&x<bxM+bw&&y>=by&&y<by+bh){territory_=!territory_;if(territory_){logistics_=false;teams_=false;}export_si_=-1;selected_order_=-1;dragging_=false;drag_from_=-1;return;}
    if(x>=bxR&&x<bxR+bw&&y>=by&&y<by+bh){teams_=!teams_;if(teams_){logistics_=false;territory_=false;team_anchor_x_=cx_;team_anchor_y_=cy_;sync_team_template_from_selection();}export_si_=-1;selected_order_=-1;dragging_=false;drag_from_=-1;return;}
    if(teams_){team_click(x,y,W,H);return;}
    if(logistics_&&export_si_>=0){
        const Settlement*es=settlements.get(export_si_);
        if(!es||!logistics_visible(*es)){export_si_=-1;}
        else{
            std::vector<int> res=settlement_resources(*es);
            int px,py,pw;export_popup_geom(W,H,px,py,pw);
            int rowH=34;int ph=66+(int)res.size()*rowH+16;
            bool inside=(x>=px&&x<px+pw&&y>=py&&y<py+ph);
            if(inside){
                int ly=y-(py+58);
                if(ly>=0&&x>=px+8&&x<px+pw-8){
                    int idx=ly/rowH;
                    if(idx>=0&&idx<(int)res.size()&&settlements_mut_){
                        if(Settlement*em=settlements_mut_->get_mut(export_si_)){
                            em->toggle_export_item(res[idx]);
                            if(std::getenv("BP_TRACE"))fprintf(stderr,"EXPORT TOGGLE camp=%d item=%d on=%d\n",export_si_,res[idx],em->export_enabled_item(res[idx])?1:0);
                        }
                    }
                }
                return;
            }else export_si_=-1;
        }
    }
    if(!logistics_){
        // Main map click: toggle settlement selection. Shift-click extends the
        // selection; clicking a selected settlement unselects it. Keeping the
        // old diplomacy popup on a first non-shift click of a known foreign
        // European settlement preserves access to diplomacy.
        int x0,y0,size;map_geom(W,H,x0,y0,size);
        int hit=-1;
        if(x>=x0&&y>=y0&&x<=x0+size&&y<=y0+size){
            for(int i=0;i<settlements.count();i++){
                const Settlement*s=settlements.get(i);if(!s)continue;
                if(!territory_visited(i))continue;
                int mx=x0+(int)((s->x-vx0_)/vw_*size);
                int my=y0+(int)((s->y-vy0_)/vh_*size);
                if(std::abs(x-mx)<=22&&std::abs(y-my)<=22){hit=i;break;}
            }
        }
        if(hit>=0){
            bool shift=(SDL_GetModState()&KMOD_SHIFT)!=0;
            bool was=settlement_selected(hit);
            toggle_settlement_selected(hit,shift);
            dragging_=false;drag_from_=-1;selected_order_=-1;
            const Settlement*s=settlements.get(hit);
            if(!was&&!shift&&s&&s->faction>0&&s->faction!=player_faction_&&faction_known(s->faction)){
                diplo_si_=hit;diplo_open_t_=SDL_GetTicks()/1000.0f;
            }
            return;
        }
        return;
    }
    int si=hit_settlement(x,y,W,H,settlements);
    if(si>=0){
        const Settlement*es=settlements.get(si);
        if(es&&logistics_visible(*es)){export_si_=si;selected_order_=-1;dragging_=false;drag_from_=-1;}
    }
}
void MapSystem::mouse_right_down(int x,int y,int W,int H){
    if(!open_||!teams_)return;
    mouse_x_=x;mouse_y_=y;
    ensure_team_templates();
    if(team_panels_.empty())return;
    int npan=(int)team_panels_.size(),cols=1,rows=1,bw=600,bh=600;
    team_panel_grid(npan,cols,rows,bw,bh);
    TeamLayout L=team_layout(team_mode_);
    TeamXf tx=team_xf(W,H,cx_,cy_,half_,team_anchor_x_,team_anchor_y_,(float)bw,(float)bh);
    float boardX=(x-tx.x0)/tx.sc-tx.offX,boardY=(y-tx.y0)/tx.sc-tx.offY;
    const int pgap=80;int pi=-1;float bx=0,by=0;
    for(int q=0;q<npan;q++){
        float px0=(float)((q%cols)*(600+pgap)),py0=(float)((q/cols)*(600+pgap));
        float lx=boardX-px0,ly=boardY-py0;
        if(lx>=0&&lx<600&&ly>=0&&ly<600){pi=q;bx=lx;by=ly;break;}
    }
    if(pi<0)return;
    TeamPanelTemplate&P=team_panels_[pi];
    int nslots=team_mode_==0?15:10;
    int* arr=team_mode_==0?P.off:P.def;
    int* armor=team_mode_==0?P.off_armor:P.def_armor;
    int* wpn=team_mode_==0?P.off_weapon:P.def_weapon;
    for(int i=0;i<nslots;i++){
        int rr=i/5,cc=i%5;
        int sx=L.gx+cc*(L.cw+L.gap),sy=L.gy+rr*(L.ch+L.gap);
        if(bx>=sx&&bx<sx+L.cw&&by>=sy&&by<sy+L.ch){arr[i]=0;armor[i]=0;wpn[i]=0;return;}
    }
}
void MapSystem::mouse_up(int x,int y,int W,int H,const SettlementSystem&settlements,float ship_x,float ship_y){
    (void)x;(void)y;(void)W;(void)H;(void)settlements;(void)ship_x;(void)ship_y;
    dragging_=false;drag_from_=-1;
}
void MapSystem::toggle(float px,float py){
    open_=!open_;if(!open_){dragging_=false;drag_from_=-1;}
    if(open_){cx_=px;cy_=py;half_=BP_WORLD_HALF*0.15f;if(teams_){team_anchor_x_=cx_;team_anchor_y_=cy_;}}
}
void MapSystem::click(int x,int y,int W,int H){
    if(!open_)return;mouse_x_=x;mouse_y_=y;
    int bw=210,bh=40,by=H-58,bxL=W/2-321,bxM=bxL+216,bxR=bxM+216;
    if(x>=bxL&&x<bxL+bw&&y>=by&&y<by+bh){logistics_=!logistics_;if(logistics_){territory_=false;teams_=false;}export_si_=-1;}
    if(x>=bxM&&x<bxM+bw&&y>=by&&y<by+bh){territory_=!territory_;if(territory_){logistics_=false;teams_=false;}export_si_=-1;}
    if(x>=bxR&&x<bxR+bw&&y>=by&&y<by+bh){teams_=!teams_;if(teams_){logistics_=false;territory_=false;team_anchor_x_=cx_;team_anchor_y_=cy_;sync_team_template_from_selection();}export_si_=-1;}
    if(teams_){team_click(x,y,W,H);}
}
void MapSystem::zoom(float factor){
    if(!open_)return;
    float mn=teams_?MIN_TEAM_HALF:MIN_HALF,mx=teams_?MAX_TEAM_HALF:MAX_HALF;
    half_=std::clamp(half_/factor,mn,mx);
}
void MapSystem::update(float px,float py,float dt){
    if(settlements_){
        int n=settlements_->count();ensure_discovery_size(n);
        int owner=territory_at(px,py,*settlements_);
        if(owner>=0){
            if(!visited_[owner]){
                visited_[owner]=1;
                GroundSample gs;bp_ground_sample(px,py,(int)seed_,0,0,0,&gs);
                visited_biome_[owner]=gs.biome;
                const Settlement*s=settlements_->get(owner);
                if(s&&s->faction>0&&s->faction<5)known_fac_[s->faction]=1;
                discovery_changed_=true;chart_disc_sig_=0;mini_disc_sig_=0;terr_sig_=0;
                if(std::getenv("BP_TRACE"))fprintf(stderr,"DISCOVER territory=%d faction=%d biome=%d\n",owner,s?s->faction:0,gs.biome);
            } else if(visited_biome_[owner]<0){
                GroundSample gs;bp_ground_sample(px,py,(int)seed_,0,0,0,&gs);visited_biome_[owner]=gs.biome;
            }
        }
    }
    if(!open_)return;
    const Uint8*k=SDL_GetKeyboardState(nullptr);float sp=half_*0.9f*dt;
    if(k[SDL_SCANCODE_A]||k[SDL_SCANCODE_LEFT])cx_-=sp;
    if(k[SDL_SCANCODE_D]||k[SDL_SCANCODE_RIGHT])cx_+=sp;
    if(k[SDL_SCANCODE_W]||k[SDL_SCANCODE_UP])cy_-=sp;
    if(k[SDL_SCANCODE_S]||k[SDL_SCANCODE_DOWN])cy_+=sp;
    if(k[SDL_SCANCODE_Q])half_=std::min(teams_?MAX_TEAM_HALF:MAX_HALF,half_*1.03f);
    if(k[SDL_SCANCODE_E])half_=std::max(teams_?MIN_TEAM_HALF:MIN_HALF,half_/1.03f);
    if(k[SDL_SCANCODE_C]){cx_=px;cy_=py;}
    half_=std::clamp(half_,teams_?MIN_TEAM_HALF:MIN_HALF,teams_?MAX_TEAM_HALF:MAX_HALF);
    if(!teams_){
        float lim=std::max(0.0f,BP_WORLD_HALF-half_);cx_=std::clamp(cx_,-lim,lim);cy_=std::clamp(cy_,-lim,lim);
    }
}
void MapSystem::draw_minimap(SDL_Renderer*r,int W,int H,float px,float py,float yaw,const SettlementSystem&settlements){
    const int MN=64;const float half=10000.0f;
    uint32_t msig=discovery_sig();
    if(!mini_tex_||msig!=mini_disc_sig_||std::hypot(px-mini_px_,py-mini_py_)>600.0f){
        mini_px_=px;mini_py_=py;mini_disc_sig_=msig;
        std::vector<Uint8> p(MN*MN*4,0);std::vector<int> c(MN*MN);std::vector<uint8_t> visv(MN*MN,0);
        for(int j=0;j<MN;j++)for(int i=0;i<MN;i++){
            float wx=px-half+(i+.5f)*2*half/MN,wy=py-half+(j+.5f)*2*half/MN;
            int bm=bp_tile_info((int)std::floor(wx/32.f),(int)std::floor(wy/32.f),(int)seed_).biome;
            int owner=territory_at(wx,wy,settlements);
            int o=(j*MN+i)*4;
            c[j*MN+i]=bm;
            if(owner<0||!territory_visited(owner)){
                if(bm==-1){Uint8 rgb[3];biome_col(-1,rgb);p[o]=rgb[0];p[o+1]=rgb[1];p[o+2]=rgb[2];p[o+3]=255;}
                else{p[o]=94;p[o+1]=94;p[o+2]=100;p[o+3]=255;}
                continue;
            }
            visv[j*MN+i]=1;
            Uint8 rgb[3];biome_col(bm,rgb);
            p[o]=rgb[0];p[o+1]=rgb[1];p[o+2]=rgb[2];p[o+3]=255;
        }
        for(int j=0;j<MN;j++)for(int i=0;i<MN;i++){
            int idx=j*MN+i;if(visv[idx]||c[idx]==-1)continue;
            bool coast=false;
            for(int dy=-1;dy<=1&&!coast;dy++)for(int dx=-1;dx<=1;dx++){
                if(!dx&&!dy)continue;
                int ni=i+dx,nj=j+dy;if(ni<0||nj<0||ni>=MN||nj>=MN)continue;
                if(c[nj*MN+ni]==-1){coast=true;break;}
            }
            if(coast){int o=idx*4;p[o]=8;p[o+1]=8;p[o+2]=10;}
        }
        static MapIcon sn=load_map_icon("snowtree"),fr=load_map_icon("forest"),bt=load_map_icon("blacktree"),bl=load_map_icon("blasttree"),ca=load_map_icon("cactus"),ac=load_map_icon("acacia"),pa=load_map_icon("palm"),fl=load_map_icon("flower"),ro=load_map_icon("rock"),rgb=load_map_icon("rgbtree"),sc=load_map_icon("stoneclump"),cc=load_map_icon("clayclump");
        auto blitMini=[&](const MapIcon&ic,int x,int y){
            for(int j=0;j<ic.h;j++)for(int i=0;i<ic.w;i++){
                const Uint8*q=&ic.px[(j*ic.w+i)*4];if(q[3]<24)continue;
                int xx=x+i-ic.w/2,yy=y+j-ic.h/2;if(xx<0||yy<0||xx>=MN||yy>=MN)continue;
                int o=(yy*MN+xx)*4;p[o]=q[0];p[o+1]=q[1];p[o+2]=q[2];p[o+3]=255;
            }
        };
        for(int j=8;j<MN;j+=14)for(int i=8;i<MN;i+=14){
            int idx=j*MN+i;
            if(!visv[idx])continue;
            int b=c[idx];if(b<0)continue;const MapIcon*ic=&fr;
            if(b==0||b==2)ic=&sn;else if(b==6)ic=&ca;else if(b==7)ic=&ac;else if(b==9)ic=&ro;else if(b==10)ic=&pa;else if(b==11)ic=&fl;else if(b==12)ic=&bt;else if(b==13)ic=&bl;else if(b==14)ic=&rgb;else if(b==15)ic=&sc;else if(b==16)ic=&cc;
            blitMini(*ic,i,j);
        }
        // round alpha mask
        for(int j=0;j<MN;j++)for(int i=0;i<MN;i++){
            float dx=(i+.5f)-MN*.5f,dy=(j+.5f)-MN*.5f;
            if(dx*dx+dy*dy>MN*.5f*MN*.5f)p[(j*MN+i)*4+3]=0;
        }
        if(!mini_tex_)mini_tex_=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,MN,MN);
        SDL_UpdateTexture(mini_tex_,nullptr,p.data(),MN*4);SDL_SetTextureBlendMode(mini_tex_,SDL_BLENDMODE_BLEND);
    }
    int size=176,x0=18,y0=18,cx=x0+size/2,cy=y0+size/2;
    // circular dark backing
    for(int y=0;y<size;y++){
        float dy=(y-size/2.0f)/(size/2.0f);float span=std::sqrt(std::max(0.0f,1.0f-dy*dy))*size/2.0f;
        SDL_RenderDrawLine(r,cx-(int)span,cy-size/2+y,cx+(int)span,cy-size/2+y);
    }
    SDL_SetRenderDrawColor(r,214,176,92,255);
    SDL_Rect dst{x0,y0,size,size};SDL_RenderCopy(r,mini_tex_,nullptr,&dst);
    // gold circular border
    for(int i=0;i<72;i++){float a0=i*6.2831853f/72,a1=(i+1)*6.2831853f/72;SDL_RenderDrawLine(r,cx+(int)(std::cos(a0)*size/2),cy+(int)(std::sin(a0)*size/2),cx+(int)(std::cos(a1)*size/2),cy+(int)(std::sin(a1)*size/2));}
    player_marker(r,cx,cy,yaw,9);
    static MapIcon minicamp=load_map_icon("campfire"),miniflag=load_map_icon("flag");
    for(int i=0;i<settlements.count();i++){const Settlement*s=settlements.get(i);if(!s)continue;
        if(!territory_visited(i))continue;
        float dx=s->x-px,dy=s->y-py;if(std::fabs(dx)>half||std::fabs(dy)>half)continue;
        int sx=cx+(int)(dx/(2*half)*size),sy=cy+(int)(dy/(2*half)*size);
        float ddx=sx-cx,ddy=sy-cy;if(ddx*ddx+ddy*ddy>(size*.5f-12)*(size*.5f-12))continue;
        screen_icon_outlined(r,s->conquered?miniflag:minicamp,sx,sy,1);
    }
}

void MapSystem::draw(SDL_Renderer*r,int W,int H,float px,float py,float yaw,const SettlementSystem&settlements,float ship_x,float ship_y){
    if(!open_)return;
    // The chart covers 1.6x the view: panning and zooming just crop/scale it,
    // and it is only rebuilt when the view leaves the chart or gets much
    // smaller than it.
    uint32_t discSig=discovery_sig();
    bool need_chart=!teams_&&(!tex_
        ||discSig!=chart_disc_sig_
        ||half_>chart_half_*0.95f
        ||half_<chart_half_*0.30f
        ||std::fabs(cx_-chart_cx_)+half_>chart_half_*0.95f
        ||std::fabs(cy_-chart_cy_)+half_>chart_half_*0.95f);
    if(need_chart){
        chart_disc_sig_=discSig;
        chart_cx_=cx_;chart_cy_=cy_;chart_half_=half_*1.6f;
        std::vector<Uint8>p(N*N*4,0);std::vector<int>c(N*N);
        std::vector<int> ownv((size_t)N*N,-1);
        const int CH=1; const int CN=N/CH;
        std::vector<int> coarse(CN*CN);
        float step=2*chart_half_/N,x0=chart_cx_-chart_half_,y0=chart_cy_-chart_half_;
        for(int j=0;j<N;j++)for(int i=0;i<N;i++){
            ownv[(size_t)j*N+i]=territory_at(x0+(i+.5f)*step,y0+(j+.5f)*step,settlements);
        }
        // When zoomed out one chart pixel can be several biome cells wide:
        // majority-vote a small grid of samples per pixel instead of aliasing.
        int sub=step>6000.0f?3:(step>2600.0f?2:1);
        for(int cj=0;cj<CN;cj++)for(int ci=0;ci<CN;ci++){
            int bm=-3;
            if(sub==1){
                float wx=x0+(ci+.5f)*step,wy=y0+(cj+.5f)*step;
                bm=bp_tile_info((int)std::floor(wx/32.f),(int)std::floor(wy/32.f),(int)seed_).biome;
            }else{
                int hist[19]={0};int centreB=0;
                for(int b=0;b<sub;b++)for(int a=0;a<sub;a++){
                    float wx=x0+(ci+(a+.5f)/sub)*step,wy=y0+(cj+(b+.5f)/sub)*step;
                    int t=bp_tile_info((int)std::floor(wx/32.f),(int)std::floor(wy/32.f),(int)seed_).biome;
                    hist[t+2]++;
                    if(b==sub/2&&a==sub/2)centreB=t;
                }
                int bestc=-1;
                for(int k=0;k<19;k++)if(hist[k]>bestc){bestc=hist[k];bm=k-2;}
                // ties: prefer the centre sample, and never let sea win a tie
                if(hist[centreB+2]==bestc)bm=centreB;
                if(bm<0)for(int k=2;k<19;k++)if(hist[k]==bestc){bm=k-2;break;}
            }
            coarse[cj*CN+ci]=bm;
        }
        static const Uint8 UNEXPLORED[3]={94,94,100};
        static const Uint8 COAST_BLACK[3]={8,8,10};
        auto visible=[&](int idx){int o=ownv[(size_t)idx];return o>=0&&territory_visited(o);};
        for(int j=0;j<N;j++)for(int i=0;i<N;i++){
            int ci=(i/CH),cj=(j/CH);int cc=coarse[cj*CN+ci];c[j*N+i]=cc;
            if(!visible(j*N+i)){
                if(cc==-1){Uint8 rgb[3];biome_col(-1,rgb);put(p,i,j,rgb);}
                else put(p,i,j,UNEXPLORED);
            }else {Uint8 rgb[3];biome_col(cc,rgb);put(p,i,j,rgb);}
        }
        // Unexplored shore: plain grey island silhouette with a black coastline.
        for(int j=0;j<N;j++)for(int i=0;i<N;i++){
            int idx=j*N+i;
            if(!visible(idx)&&c[idx]!=-1){
                bool coast=false;
                for(int dy=-1;dy<=1&&!coast;dy++)for(int dx=-1;dx<=1;dx++){
                    if(!dx&&!dy)continue;
                    int ni=i+dx,nj=j+dy;if(ni<0||nj<0||ni>=N||nj>=N)continue;
                    if(c[nj*N+ni]==-1){coast=true;break;}
                }
                if(coast){put(p,i,j,COAST_BLACK);continue;}
            }
            if(!visible(idx))continue;
            int k=c[idx];
            if(i+1<N&&visible(idx+1)&&c[idx+1]!=k){put(p,i,j,BORDER);put(p,i+1,j,BORDER);}
            if(j+1<N&&visible(idx+N)&&c[idx+N]!=k){put(p,i,j,BORDER);put(p,i,j+1,BORDER);}
        }
        // sparse grass/sand/snow strokes, exact map.py language
        for(int j=1;j<N;j+=4)for(int i=1;i<N;i+=4){
            if(!visible(j*N+i))continue;
            int k=c[j*N+i];const Uint8*cc=stroke(k);
            if(k>=0)line(p,i,j,i+2,j,cc);
        }
        // Biome icons are NOT baked into the chart any more (baking made them
        // 96 px blobs at default zoom and made them jump when the chart was
        // rebuilt).  Record their world positions; draw() blits them in screen
        // space at a constant size, glued to the terrain at every zoom.
        icon_spots_.clear();
        {
            // World-anchored grid (multiples of S from the world origin) so an
            // icon stays on the same spot when the zoom level changes; S only
            // doubles/halves, so finer levels are a sub-grid of coarser ones.
            float S=57600.0f/BP_WORLD_SCALE;
            while(S>12.0f*step)S*=0.5f;
            while(S<6.0f*step)S*=2.0f;
            int i0=(int)std::floor((chart_cx_-chart_half_)/S),i1=(int)std::ceil((chart_cx_+chart_half_)/S);
            int j0=(int)std::floor((chart_cy_-chart_half_)/S),j1=(int)std::ceil((chart_cy_+chart_half_)/S);
            for(int j=j0;j<=j1;j++)for(int i=i0;i<=i1;i++){
                float wx=i*S,wy=j*S;
                if(std::fabs(wx)>BP_WORLD_HALF||std::fabs(wy)>BP_WORLD_HALF)continue;
                int bm=bp_tile_info((int)std::floor(wx/32.f),(int)std::floor(wy/32.f),(int)seed_).biome;
                if(bm<0)continue;
                int oi=territory_at(wx,wy,settlements);
                icon_spots_.push_back({wx,wy,bm,oi});
            }
        }
        dbg_px_=p;dbg_x0_=x0;dbg_y0_=y0;dbg_step_=step;
        if(!tex_)tex_=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,N,N);
        SDL_UpdateTexture(tex_,nullptr,p.data(),N*4);SDL_SetTextureBlendMode(tex_,SDL_BLENDMODE_BLEND);
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"0");
    }
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r,20,19,18,235);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(r,&full);
    int size=std::min(W-120,H-120),x0=W/2-size/2,y0=H/2-size/2;
    SDL_Rect panel{x0-10,y0-10,size+20,size+20};
    SDL_SetRenderDrawColor(r,(logistics_||teams_)?36:58,(logistics_||teams_)?38:50,(logistics_||teams_)?43:38,255);SDL_RenderFillRect(r,&panel);
    SDL_SetRenderDrawColor(r,(logistics_||teams_)?102:150,(logistics_||teams_)?106:116,(logistics_||teams_)?112:70,255);SDL_RenderDrawRect(r,&panel);
    SDL_Rect src{0,0,N,N};
    SDL_Rect dstrect{x0,y0,size,size};
    float stepc=2*chart_half_/(float)N;
    if(teams_){
        vx0_=cx_-half_;vy0_=cy_-half_;vw_=vh_=2.0f*half_;
    }else{
        float cx0=(cx_-half_-(chart_cx_-chart_half_))/(2*chart_half_)*(float)N;
        float cy0=(cy_-half_-(chart_cy_-chart_half_))/(2*chart_half_)*(float)N;
        float cw=2*half_/(2*chart_half_)*(float)N;
        src=(SDL_Rect){(int)std::lround(cx0),(int)std::lround(cy0),(int)std::lround(cw),(int)std::lround(cw)};
        if(src.w<1)src.w=1; if(src.h<1)src.h=1;
        if(src.x<0){src.w+=src.x;src.x=0;} if(src.y<0){src.h+=src.y;src.y=0;}
        if(src.x+src.w>N)src.w=N-src.x; if(src.y+src.h>N)src.h=N-src.y;
        // The markers use the SAME rectangle that is actually copied from the
        // chart (integer crop), so a camp can never drift off its own pixel.
        vx0_=chart_cx_-chart_half_+src.x*stepc;vy0_=chart_cy_-chart_half_+src.y*stepc;
        vw_=src.w*stepc;vh_=src.h*stepc;
    }
    auto mapxy=[&](float wx,float wy,int&mx,int&my){mx=x0+(int)((wx-vx0_)/vw_*size);my=y0+(int)((wy-vy0_)/vh_*size);};
    SDL_Rect dst=dstrect;
    bool terr_ok=territory_&&!logistics_&&!teams_;
    if(terr_ok){
        // Political view: every point of the map belongs to its nearest
        // settlement (Voronoi), coloured by the nation that owns it.  No
        // biomes, no terrain -- just who controls what.
        uint32_t sig=1469598103u;
        for(int i=0;i<settlements.count();i++){
            const Settlement*s=settlements.get(i);
            int v=territory_visited(i)?1:0;
            sig=(sig^(uint32_t)(((s?s->faction:0)+7)*3+v))*(uint32_t)16777619u;
        }
        const int TN=512;
        if(!terr_tex_)terr_tex_=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,TN,TN);
        if(terr_tex_&&sig!=terr_sig_){
            static std::vector<int> own;static std::vector<Uint8> tp;static std::vector<uint8_t> isSea,isVis;
            own.assign((size_t)TN*TN,-1);tp.assign((size_t)TN*TN*4,0);isSea.assign((size_t)TN*TN,0);isVis.assign((size_t)TN*TN,0);
            int n=settlements.count();
            static std::vector<float> sxs,sys;static std::vector<int> sf;
            sxs.resize(n);sys.resize(n);sf.resize(n);
            for(int i=0;i<n;i++){const Settlement*s=settlements.get(i);sxs[i]=s?s->x:0;sys[i]=s?s->y:0;sf[i]=s?s->faction:0;}
            for(int j=0;j<TN;j++){
                float wy=-BP_WORLD_HALF+(j+.5f)*(2.0f*BP_WORLD_HALF/TN);
                for(int i=0;i<TN;i++){
                    float wx=-BP_WORLD_HALF+(i+.5f)*(2.0f*BP_WORLD_HALF/TN);
                    int best=0;float bd=1e30f;
                    for(int k=0;k<n;k++){float dx=wx-sxs[k],dy=wy-sys[k];float d=dx*dx+dy*dy;if(d<bd){bd=d;best=k;}}
                    size_t idx=(size_t)j*TN+i;
                    own[idx]=best;
                    int bm=bp_tile_info((int)std::floor(wx/32.f),(int)std::floor(wy/32.f),(int)seed_).biome;
                    bool sea=(bm==-1);isSea[idx]=sea?1:0;
                    bool vis=territory_visited(best);isVis[idx]=vis?1:0;
                    unsigned char cr,cg,cb;
                    if(sea){cr=30;cg=92;cb=150;}
                    else if(!vis){cr=94;cg=94;cb=100;}
                    else if(sf[best]>0)faction_rgb(sf[best],cr,cg,cb);else{cr=150;cg=136;cb=108;}
                    size_t o=idx*4;tp[o]=cr;tp[o+1]=cg;tp[o+2]=cb;tp[o+3]=255;
                }
            }
            for(int j=0;j<TN;j++)for(int i=0;i<TN;i++){
                size_t idx=(size_t)j*TN+i;
                bool sea0=isSea[idx]!=0;
                if(!sea0){
                    bool coast=false;
                    for(int dy=-1;dy<=1&&!coast;dy++)for(int dx=-1;dx<=1;dx++){
                        if(!dx&&!dy)continue;
                        int ni=i+dx,nj=j+dy;if(ni<0||nj<0||ni>=TN||nj>=TN)continue;
                        if(isSea[(size_t)nj*TN+ni]){coast=true;break;}
                    }
                    if(coast){size_t o=idx*4;tp[o]=8;tp[o+1]=8;tp[o+2]=10;continue;}
                    int o0=own[idx];
                    if(i+1<TN&&!isSea[idx+1]&&own[idx+1]!=o0){size_t o=idx*4;tp[o]=24;tp[o+1]=22;tp[o+2]=20;}
                    if(j+1<TN&&!isSea[idx+TN]&&own[idx+TN]!=o0){size_t o=idx*4;tp[o]=24;tp[o+1]=22;tp[o+2]=20;}
                }
            }
            SDL_UpdateTexture(terr_tex_,nullptr,tp.data(),TN*4);
            terr_sig_=sig;
        }
        float sc=(float)TN/(2.0f*BP_WORLD_HALF);
        SDL_Rect ts{(int)std::lround((vx0_+BP_WORLD_HALF)*sc),(int)std::lround((vy0_+BP_WORLD_HALF)*sc),(int)std::lround(vw_*sc)+1,(int)std::lround(vh_*sc)+1};
        if(ts.x<0){ts.w+=ts.x;ts.x=0;}if(ts.y<0){ts.h+=ts.y;ts.y=0;}
        if(ts.x+ts.w>TN)ts.w=TN-ts.x;if(ts.y+ts.h>TN)ts.h=TN-ts.y;
        if(ts.w<1)ts.w=1;if(ts.h<1)ts.h=1;
        if(terr_tex_)SDL_RenderCopy(r,terr_tex_,&ts,&dst);
    } else if(teams_){
        // Empty Teams board with a fixed world-space grid; zooming simply
        // scales the same boxes instead of changing their world size.
        SDL_SetRenderDrawColor(r,30,32,36,255);SDL_RenderFillRect(r,&dst);
        SDL_SetRenderDrawColor(r,43,46,52,255);
        float stepW=TEAM_GRID_WORLD;
        float wx0=vx0_,wx1=vx0_+vw_,wy0=vy0_,wy1=vy0_+vh_;
        long long gsx=(long long)std::floor(wx0/stepW);
        for(long long gi=gsx;;gi++){
            float gx=(float)gi*stepW;if(gx>wx1)break;
            int px=x0+(int)std::lround((gx-vx0_)/vw_*size);
            if(px>=x0&&px<=x0+size)SDL_RenderDrawLine(r,px,y0,px,y0+size);
        }
        long long gsy=(long long)std::floor(wy0/stepW);
        for(long long gj=gsy;;gj++){
            float gy=(float)gj*stepW;if(gy>wy1)break;
            int py=y0+(int)std::lround((gy-vy0_)/vh_*size);
            if(py>=y0&&py<=y0+size)SDL_RenderDrawLine(r,x0,py,x0+size,py);
        }
        ensure_team_templates();
        int npan=(int)team_panels_.size();
        int pcols=1,prows=1,pbw=600,pbh=600;
        team_panel_grid(npan,pcols,prows,pbw,pbh);
        TeamLayout L=team_layout(team_mode_);
        TeamXf txf=team_xf(W,H,cx_,cy_,half_,team_anchor_x_,team_anchor_y_,(float)pbw,(float)pbh);
        float mbxBoard=(mouse_x_-txf.x0)/txf.sc-txf.offX,mbyBoard=(mouse_y_-txf.y0)/txf.sc-txf.offY;
        int dxoffBase=(int)std::lround(txf.offX),dyoffBase=(int)std::lround(txf.offY);
        SDL_Rect oldvp;SDL_RenderGetViewport(r,&oldvp);
        float oldsx=1.0f,oldsy=1.0f;SDL_RenderGetScale(r,&oldsx,&oldsy);
        SDL_Rect tclip{x0,y0,size,size};SDL_RenderSetViewport(r,&tclip);SDL_RenderSetScale(r,txf.sc,txf.sc);
        for(int pi=0;pi<npan;pi++){
            TeamPanelTemplate&P=team_panels_[pi];
            int pBX=(pi%pcols)*(600+80),pBY=(pi/pcols)*(600+80);
            int dxoff=dxoffBase+pBX,dyoff=dyoffBase+pBY;
            float mbx=mbxBoard-pBX,mby=mbyBoard-pBY;
            int nslots=team_mode_==0?15:10;
            int* arr=team_mode_==0?P.off:P.def;
            int* armor=team_mode_==0?P.off_armor:P.def_armor;
            int* wpn=team_mode_==0?P.off_weapon:P.def_weapon;
            int &team_sel_=P.sel;
            bool active_panel=(pi==team_active_panel_);
            SDL_Rect pbg{dxoff+4,dyoff+42,592,552};
            SDL_SetRenderDrawColor(r,16,18,22,225);SDL_RenderFillRect(r,&pbg);
            SDL_SetRenderDrawColor(r,active_panel?152:74,active_panel?128:72,active_panel?70:64,255);SDL_RenderDrawRect(r,&pbg);
            int filled=0;for(int i=0;i<nslots;i++)if(arr[i]>0)filled++;
            {
                char pname[40];std::snprintf(pname,sizeof(pname),"%s",P.name.empty()?"SETTLEMENT":P.name.c_str());
                for(char&c:pname)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');
                if(std::strlen(pname)>20)pname[20]=0;
                char hdr[128];std::snprintf(hdr,sizeof(hdr),"%s  -  %s TEAM   %d / %d SLOTS",pname,team_mode_==0?"OFFENSIVE":"DEFENSIVE",filled,nslots);
                int hw=(int)std::string(hdr).size()*6;
                draw5(r,hdr,dxoff+300-hw/2,dyoff+51,1,active_panel?224:188,active_panel?198:168,active_panel?132:112);
            }
        // Division slots: 3x5 for Offensive, 2x5 for Defensive.
        for(int i=0;i<nslots;i++){
            int rr=i/5,cc=i%5;
            int sx=L.gx+cc*(L.cw+L.gap),sy=L.gy+rr*(L.ch+L.gap);
            int rx=sx+dxoff,ry=sy+dyoff;
            int typ=arr[i];bool sel=(team_sel_==i);
            bool hov=mbx>=sx&&mbx<sx+L.cw&&mby>=sy&&mby<sy+L.ch;
            SDL_Rect sh{rx+3,ry+3,L.cw,L.ch};SDL_SetRenderDrawColor(r,8,7,7,200);SDL_RenderFillRect(r,&sh);
            SDL_SetRenderDrawColor(r,sel?62:(hov?46:38),sel?54:(hov?46:40),sel?34:(hov?44:38),245);
            SDL_Rect box{rx,ry,L.cw,L.ch};SDL_RenderFillRect(r,&box);
            if(typ>0){
                const Uint8*cl=TEAM_CLASS_RGB[typ-1];
                SDL_SetRenderDrawColor(r,cl[0]/5+18,cl[1]/5+18,cl[2]/5+18,255);SDL_RenderFillRect(r,&box);
                SDL_Rect bar{rx,ry,4,L.ch};SDL_SetRenderDrawColor(r,cl[0],cl[1],cl[2],255);SDL_RenderFillRect(r,&bar);
            }
            SDL_SetRenderDrawColor(r,sel?244:(hov?186:108),sel?212:(hov?172:102),sel?118:(hov?112:76),255);SDL_RenderDrawRect(r,&box);
            if(sel){
                SDL_Rect inner{rx+2,ry+2,L.cw-4,L.ch-4};SDL_SetRenderDrawColor(r,244,212,118,110);SDL_RenderDrawRect(r,&inner);
            }
            if(typ>0){
                const Uint8*cl=TEAM_CLASS_RGB[typ-1];
                SDL_Rect badge{rx+8,ry+(L.ch-30)/2,30,30};
                SDL_SetRenderDrawColor(r,24,24,28,255);SDL_RenderFillRect(r,&badge);
                SDL_SetRenderDrawColor(r,cl[0],cl[1],cl[2],255);SDL_RenderDrawRect(r,&badge);
                draw_soldier_icon(r,typ,badge.x+15,badge.y+15,8.5f,cl[0],cl[1],cl[2]);
                draw5(r,TEAM_CLASS_NAME[typ-1],rx+43,ry+23,1,238,232,214);
            }else{
                SDL_SetRenderDrawColor(r,sel?206:120,sel?176:112,sel?98:96,255);
                int cx=rx+L.cw/2,cy=ry+L.ch/2-6;
                SDL_RenderDrawLine(r,cx-7,cy,cx+7,cy);SDL_RenderDrawLine(r,cx,cy-7,cx,cy+7);
                draw5(r,"EMPTY",cx-14,cy+14,1,sel?198:126,sel?168:120,sel?100:106);
            }
            char num[8];std::snprintf(num,sizeof(num),"%02d",i+1);
            draw5(r,num,rx+L.cw-19,ry+4,1,typ>0?170:108,typ>0?160:106,typ>0?138:92);
        }
        // Working template actions between the slot grid and soldier palette.
        auto action_btn=[&](int bx,int byy,const char* label,bool red){
            bool hov=mbx>=bx&&mbx<bx+L.saveW&&mby>=byy&&mby<byy+L.saveH;
            int rx=bx+dxoff,ry=byy+dyoff;
            SDL_Rect sh{rx+3,ry+3,L.saveW,L.saveH};SDL_SetRenderDrawColor(r,8,7,7,190);SDL_RenderFillRect(r,&sh);
            SDL_SetRenderDrawColor(r,red?(hov?88:66):(hov?78:58),red?(hov?56:42):(hov?66:48),red?(hov?42:36):(hov?42:34),245);
            SDL_Rect bb{rx,ry,L.saveW,L.saveH};SDL_RenderFillRect(r,&bb);
            SDL_SetRenderDrawColor(r,red?(hov?230:176):(hov?238:194),red?(hov?130:102):(hov?204:154),red?(hov?108:88):(hov?116:88),255);
            SDL_RenderDrawRect(r,&bb);
            int tw=(int)std::string(label).size()*11;
            draw5(r,label,rx+(L.saveW-tw)/2,ry+8,2,238,228,204);
        };
        action_btn(L.saveX,L.saveY,"SAVE TEMPLATE",false);
        action_btn(L.clearX,L.clearY,"CLEAR TEMPLATE",true);
        // Soldier palette below the action bar.
        bool has_sel=team_sel_>=0&&team_sel_<nslots;
        for(int k=0;k<6;k++){
            int rr=k/3,cc=k%3;
            int px=L.gx+cc*(L.palCW+L.palGap),py=L.palY+rr*(L.palCH+L.palGap);
            int qx=px+dxoff,qy=py+dyoff;
            const Uint8*cl=TEAM_CLASS_RGB[k];
            bool hov=mbx>=px&&mbx<px+L.palCW&&mby>=py&&mby<py+L.palCH;
            bool brush=(team_paint_==k+1);
            bool assigned=has_sel&&arr[team_sel_]==k+1;
            SDL_Rect sh{qx+4,qy+4,L.palCW,L.palCH};SDL_SetRenderDrawColor(r,8,7,7,205);SDL_RenderFillRect(r,&sh);
            SDL_SetRenderDrawColor(r,brush?64:(hov?54:40),brush?56:(hov?52:40),brush?38:(hov?44:38),245);
            SDL_Rect card{qx,qy,L.palCW,L.palCH};SDL_RenderFillRect(r,&card);
            SDL_Rect stripe{qx,qy,L.palCW,4};SDL_SetRenderDrawColor(r,cl[0],cl[1],cl[2],255);SDL_RenderFillRect(r,&stripe);
            SDL_SetRenderDrawColor(r,brush?244:(hov?218:(assigned?218:136)),brush?212:(hov?180:(assigned?180:112)),brush?118:(hov?104:(assigned?104:76)),255);
            SDL_RenderDrawRect(r,&card);
            if(brush){SDL_Rect in{qx+2,qy+2,L.palCW-4,L.palCH-4};SDL_SetRenderDrawColor(r,244,212,118,120);SDL_RenderDrawRect(r,&in);}
            SDL_Rect badge{qx+11,qy+(L.palCH-30)/2,30,30};
            SDL_SetRenderDrawColor(r,24,24,28,255);SDL_RenderFillRect(r,&badge);
            SDL_SetRenderDrawColor(r,cl[0],cl[1],cl[2],255);SDL_RenderDrawRect(r,&badge);
            draw_soldier_icon(r,k+1,badge.x+15,badge.y+15,8.5f,cl[0],cl[1],cl[2]);
            int ns=L.palCW>=164?2:1;
            int tx=qx+(ns==2?48:44),ty=qy+(ns==2?12:20);
            draw5(r,TEAM_CLASS_NAME[k],tx,ty,ns,brush?250:(hov?242:232),brush?240:(hov?232:222),brush?214:(hov?204:194));
            if(L.palCW>=150)draw5(r,brush?"SELECTED":"SOLDIER",tx,qy+32,1,brush?244:142,brush?212:134,brush?118:118);
        }
        // Equipment loadout below the soldier palette.
        {
            int ex=L.eqX+dxoff,ey=L.eqY+dyoff,ew=L.eqW,eh=L.eqH;
            SDL_Rect sh{ex+4,ey+4,ew,eh};SDL_SetRenderDrawColor(r,8,7,7,205);SDL_RenderFillRect(r,&sh);
            SDL_Rect pan{ex,ey,ew,eh};SDL_SetRenderDrawColor(r,25,27,31,242);SDL_RenderFillRect(r,&pan);
            SDL_SetRenderDrawColor(r,114,104,82,255);SDL_RenderDrawRect(r,&pan);
            draw5(r,"EQUIPMENT",ex+12,ey+8,1,206,184,122);
            if(has_sel&&arr[team_sel_]>0)draw5(r,"SHARED BY SOLDIER TYPE",ex+74,ey+8,1,146,138,120);
            std::string ehdr;
            if(has_sel){
                char sb[64];std::snprintf(sb,sizeof(sb),"SLOT %02d - %s",team_sel_+1,arr[team_sel_]>0?TEAM_CLASS_NAME[arr[team_sel_]-1]:"EMPTY");
                ehdr=sb;
            }else ehdr="NO SLOT SELECTED";
            draw5(r,ehdr,ex+ew-12-(int)ehdr.size()*6,ey+8,1,has_sel?190:124,has_sel?182:120,has_sel?160:106);
            bool eq_active=has_sel&&arr[team_sel_]>0;
            int mask=eq_active?armor[team_sel_]:0;
            for(int ai=0;ai<4;ai++){
                int ux=L.armorX,uy=L.armorY+ai*(L.armorH+L.armorGap);
                int ax=ux+dxoff,ay=uy+dyoff;
                bool on=eq_active&&((mask>>ai)&1);
                bool hov=eq_active&&mbx>=ux&&mbx<ux+L.armorW&&mby>=uy&&mby<uy+L.armorH;
                SDL_Rect ash{ax+2,ay+2,L.armorW,L.armorH};SDL_SetRenderDrawColor(r,8,7,7,170);SDL_RenderFillRect(r,&ash);
                SDL_SetRenderDrawColor(r,on?(hov?58:48):(hov?46:38),on?(hov?62:52):(hov?44:38),on?(hov?44:36):(hov?40:36),245);
                SDL_Rect ab{ax,ay,L.armorW,L.armorH};SDL_RenderFillRect(r,&ab);
                SDL_SetRenderDrawColor(r,on?(hov?246:224):(hov?150:104),on?(hov?210:188):(hov?136:102),on?(hov?134:100):(hov?100:80),255);
                SDL_RenderDrawRect(r,&ab);
                SDL_Rect cbx{ax+6,ay+6,14,14};
                SDL_SetRenderDrawColor(r,20,22,26,255);SDL_RenderFillRect(r,&cbx);
                SDL_SetRenderDrawColor(r,on?236:112,on?210:106,on?126:86,255);SDL_RenderDrawRect(r,&cbx);
                if(on){
                    SDL_SetRenderDrawColor(r,244,212,118,255);
                    SDL_RenderDrawLine(r,cbx.x+3,cbx.y+7,cbx.x+6,cbx.y+11);
                    SDL_RenderDrawLine(r,cbx.x+6,cbx.y+11,cbx.x+12,cbx.y+3);
                }
                draw5(r,TEAM_ARMOR_NAME[ai],ax+28,ay+8,1,on?240:178,on?230:168,on?202:148);
                draw5(r,on?"YES":"NO",ax+L.armorW-34,ay+8,1,on?150:170,on?224:124,on?128:112);
            }
            // Weapon selector left of the torso.
            {
                int ux=L.weaponX,uy=L.weaponY;int ax=ux+dxoff,ay=uy+dyoff;
                int styp=eq_active?arr[team_sel_]:0;
                bool can=styp>0&&team_weapon_count(styp)>1;
                bool hov=eq_active&&mbx>=ux&&mbx<ux+L.weaponW&&mby>=uy&&mby<uy+L.weaponH;
                SDL_Rect wsh{ax+2,ay+2,L.weaponW,L.weaponH};SDL_SetRenderDrawColor(r,8,7,7,170);SDL_RenderFillRect(r,&wsh);
                SDL_Rect wb{ax,ay,L.weaponW,L.weaponH};
                SDL_SetRenderDrawColor(r,can?(hov?54:44):(hov?42:34),can?(hov?58:46):(hov?40:36),can?(hov?42:34):(hov?36:32),245);SDL_RenderFillRect(r,&wb);
                SDL_SetRenderDrawColor(r,can?(hov?244:198):124,can?(hov?210:162):116,can?(hov?124:94):92,255);SDL_RenderDrawRect(r,&wb);
                draw5(r,"WEAPON",ax+(L.weaponW-36)/2,ay+6,1,can?206:126,can?184:118,can?122:98);
                if(styp>0){
                    int wi=std::clamp(wpn[team_sel_],0,team_weapon_count(styp)-1);
                    const char*wn=team_weapon_name(styp,wi);
                    int ws=std::string(wn).size()>10?1:2;
                    int ww=(int)std::string(wn).size()*6*ws;
                    draw5(r,wn,ax+(L.weaponW-ww)/2,ay+(ws==2?20:24),ws,can?(hov?250:236):206,can?(hov?236:220):196,can?(hov?204:178):160);
                    if(can)draw5(r,"CLICK TO SWITCH",ax+(L.weaponW-90)/2,ay+40,1,142,134,118);
                    else draw5(r,"FIXED",ax+(L.weaponW-30)/2,ay+40,1,120,114,104);
                }else{
                    draw5(r,"NO SOLDIER",ax+(L.weaponW-60)/2,ay+26,1,118,114,104);
                }
            }
            // Boost placeholder right of the torso (nothing toggles it yet).
            {
                int ax=L.boostX+dxoff,ay=L.boostY+dyoff;
                SDL_Rect bsh{ax+2,ay+2,L.boostW,L.boostH};SDL_SetRenderDrawColor(r,8,7,7,170);SDL_RenderFillRect(r,&bsh);
                SDL_Rect bb{ax,ay,L.boostW,L.boostH};SDL_SetRenderDrawColor(r,34,34,38,235);SDL_RenderFillRect(r,&bb);
                SDL_SetRenderDrawColor(r,104,100,94,255);SDL_RenderDrawRect(r,&bb);
                draw5(r,"BOOST",ax+(L.boostW-30)/2,ay+6,1,134,128,116);
                draw5(r,"NONE",ax+(L.boostW-48)/2,ay+22,2,144,138,126);
                draw5(r,"NOTHING YET",ax+(L.boostW-66)/2,ay+40,1,112,108,100);
            }
        }
        {
            int hy=L.eqY+L.eqH+4+dyoff;
            uint32_t now=SDL_GetTicks();
            if(now<team_toast_until_&&active_panel){
                int tw=(int)team_toast_.size()*6;
                draw5(r,team_toast_,dxoff+300-tw/2,hy,1,244,212,118);
            }else{
                std::string hint;
                if(team_paint_>0){
                    hint=std::string(TEAM_CLASS_NAME[team_paint_-1])+" SELECTED - CLICK SLOTS TO PLACE";
                }else if(has_sel){
                    hint=std::string("SLOT ")+std::to_string(team_sel_+1)+" SELECTED - CHOOSE A SOLDIER TYPE";
                }else hint="SELECT A SOLDIER TYPE OR SLOT";
                int tw=(int)hint.size()*6;
                draw5(r,hint,dxoff+300-tw/2,hy,1,174,166,148);
            }
        }
        }
        SDL_RenderSetScale(r,oldsx,oldsy);
        SDL_RenderSetViewport(r,&oldvp);
        // Fixed screen-space team posture tabs at the top of the grid.
        int ox,oy,dx,dy,tw,th;team_mode_geom(W,H,ox,oy,dx,dy,tw,th);
        for(int k=0;k<2;k++){
            int bx=k==0?ox:dx,byy=k==0?oy:dy;
            bool on=(team_mode_==k);
            bool hov=mouse_x_>=bx&&mouse_x_<bx+tw&&mouse_y_>=byy&&mouse_y_<byy+th;
            SDL_Rect sh{bx+4,byy+4,tw,th};SDL_SetRenderDrawColor(r,8,7,7,215);SDL_RenderFillRect(r,&sh);
            SDL_SetRenderDrawColor(r,on?(hov?78:66):(hov?52:40),on?(hov?68:58):(hov?48:42),on?(hov?46:38):(hov?40:36),255);
            SDL_Rect bb{bx,byy,tw,th};SDL_RenderFillRect(r,&bb);
            SDL_SetRenderDrawColor(r,on?238:(hov?210:150),on?204:(hov?184:132),on?110:(hov?110:88),255);SDL_RenderDrawRect(r,&bb);
            draw5(r,k==0?"OFFENSIVE":"DEFENSIVE",bx+42,byy+11,2,on?245:205,on?230:198,on?178:164);
        }
    } else if(logistics_){
        // Logistics is a planning board, not a second terrain map.  A clean
        // charcoal field keeps flags, names and hover cards readable without
        // drawing the old biome chart underneath them.
        SDL_SetRenderDrawColor(r,30,32,36,255);SDL_RenderFillRect(r,&dst);
        SDL_SetRenderDrawColor(r,43,46,52,255);
        for(int gx=x0;gx<=x0+size;gx+=32)SDL_RenderDrawLine(r,gx,y0,gx,y0+size);
        for(int gy=y0;gy<=y0+size;gy+=32)SDL_RenderDrawLine(r,x0,gy,x0+size,gy);
    }else{
        SDL_RenderCopy(r,tex_,&src,&dst);
    }
    SDL_SetRenderDrawColor(r,(logistics_||teams_)?102:150,(logistics_||teams_)?106:116,(logistics_||teams_)?112:70,255);SDL_RenderDrawRect(r,&dst);
    if(!logistics_&&!teams_&&!terr_ok){
        static MapIcon i_snow=load_map_icon("snowtree"),i_forest=load_map_icon("forest"),i_black=load_map_icon("blacktree"),i_blast=load_map_icon("blasttree"),i_cactus=load_map_icon("cactus"),i_acacia=load_map_icon("acacia"),i_palm=load_map_icon("palm"),i_flower=load_map_icon("flower"),i_rock=load_map_icon("rock"),i_rgb=load_map_icon("rgbtree"),i_sc=load_map_icon("stoneclump"),i_cc=load_map_icon("clayclump");
        int isc=half_<90000.0f/BP_WORLD_SCALE?2:1;
        for(const auto&sp:icon_spots_){
            if(sp.si<0||!territory_visited(sp.si))continue;
            int ix,iy;mapxy(sp.x,sp.y,ix,iy);
            if(ix<x0+8||ix>x0+size-8||iy<y0+8||iy>y0+size-8)continue;
            const MapIcon*ic=&i_forest;int k=sp.kind;
            if(k==0||k==2)ic=&i_snow;else if(k==6)ic=&i_cactus;else if(k==7)ic=&i_acacia;else if(k==9)ic=&i_rock;else if(k==10)ic=&i_palm;else if(k==11)ic=&i_flower;else if(k==12)ic=&i_black;else if(k==13)ic=&i_blast;else if(k==14)ic=&i_rgb;else if(k==15)ic=&i_sc;else if(k==16)ic=&i_cc;
            screen_icon_cached(r,*ic,ix,iy,isc);
        }
    }
    int mx,my;mapxy(px,py,mx,my);
    if(false&&delivery_&&logistics_){
        for(int i=0;i<delivery_->count();i++){
            const DeliveryOrder*o=delivery_->get(i);if(!o||!o->active)continue;
            const Settlement*s=settlements.get(o->from);if(!s)continue;
            int ax,ay,bx,by;mapxy(s->x,s->y,ax,ay);
            mapxy(delivery_->target_x(*o),delivery_->target_y(*o),bx,by);
            ax=std::clamp(ax,x0+8,x0+size-8);ay=std::clamp(ay,y0+8,y0+size-8);
            bx=std::clamp(bx,x0+8,x0+size-8);by=std::clamp(by,y0+8,y0+size-8);
            SDL_SetRenderDrawColor(r,o->indefinite?104:224,o->indefinite?190:172,o->indefinite?228:82,230);
            SDL_RenderDrawLine(r,ax,ay,bx,by);
            int hx=(ax+bx)/2,hy=(ay+by)/2;
            draw5(r,"ORDER "+std::to_string(o->id),hx-14,hy-14,1,244,238,214);
        }
    }
    if(!teams_&&mx>=x0&&mx<=x0+size&&my>=y0&&my<=y0+size)player_marker(r,mx,my,yaw,10);
    static MapIcon camp=load_map_icon("campfire"),flag=load_map_icon("flag");
    int hover_si=-1;
    for(int i=0;i<settlements.count()&&!teams_;i++){const Settlement*s=settlements.get(i);if(!s)continue;
        if(!territory_visited(i))continue;
        if(logistics_&&!logistics_visible(*s))continue;
        mapxy(s->x,s->y,mx,my);
        if(mx<x0+12||mx>x0+size-12||my<y0+12||my>y0+size-12)continue;
        int isc=half_>250000.0f/BP_WORLD_SCALE?1:2;
        screen_icon_outlined(r,s->conquered?flag:camp,mx,my,isc);
        if(!logistics_&&!teams_&&settlement_selected(i)){
            const MapIcon&ic=s->conquered?flag:camp;
            float half=(float)std::max(ic.w,ic.h)*isc*0.5f+2.0f;
            int rad=(int)std::ceil(half*1.41421356f)+2;
            SDL_SetRenderDrawColor(r,246,214,86,235);
            for(int k=0;k<56;k++){
                float a0=k*6.2831853f/56.0f,a1=(k+1)*6.2831853f/56.0f;
                float c0=std::cos(a0),s0=std::sin(a0),c1=std::cos(a1),s1=std::sin(a1);
                SDL_RenderDrawLine(r,mx+(int)std::lround(c0*rad),my+(int)std::lround(s0*rad),mx+(int)std::lround(c1*rad),my+(int)std::lround(s1*rad));
                SDL_RenderDrawLine(r,mx+(int)std::lround(c0*(rad+1)),my+(int)std::lround(s0*(rad+1)),mx+(int)std::lround(c1*(rad+1)),my+(int)std::lround(s1*(rad+1)));
            }
        }
        int hitr=isc==1?11:18;
        if(logistics_&&s->conquered&&std::abs(mouse_x_-mx)<=hitr&&std::abs(mouse_y_-my)<=hitr)hover_si=i;
        if(s->conquered||s->faction>0){
            std::string nm=s->name;
            if(nm.empty())nm=(s->faction>0)?faction_name(s->faction):("SETTLEMENT "+std::to_string(i+1));
            for(char&c:nm)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');
            unsigned char tr=245,tg=241,tb=228;
            if(s->faction>0&&!s->conquered)faction_rgb(s->faction,tr,tg,tb);
            int tw=(int)nm.size()*6-1;int tx=mx-tw/2,ty=my+14;
            for(int oy=-1;oy<=1;oy++)for(int ox=-1;ox<=1;ox++)if(ox||oy)draw5(r,nm,tx+ox,ty+oy,1,8,7,7);
            draw5(r,nm,tx,ty,1,tr,tg,tb);
        }
    }
    // The ship is part of both the normal chart and the Logistics board.  It
    // is deliberately drawn even when the settlement filter hides every camp.
    if(!teams_){
        int sx,sy;mapxy(ship_x,ship_y,sx,sy);
        sx=std::clamp(sx,x0+14,x0+size-14);sy=std::clamp(sy,y0+14,y0+size-14);
        ship_icon(r,sx,sy);
    }
    if(dragging_&&drag_from_>=0&&logistics_){
        const Settlement*s=settlements.get(drag_from_);
        if(s){int ax,ay;mapxy(s->x,s->y,ax,ay);SDL_SetRenderDrawColor(r,244,206,92,220);SDL_RenderDrawLine(r,ax,ay,mouse_x_,mouse_y_);}
    }
    bool ui_hover=false;
    int ox,oy,ow,rowh;order_list_geom(ox,oy,ow,rowh);
    int ex,ey,ew,eh;order_editor_geom(W,H,ex,ey,ew,eh);
    if(false&&delivery_&&logistics_){
        // Order list. The drag path creates the first row; clicking a row opens
        // its editor without losing the visual route on the board.
        SDL_Rect lp{ox,oy,ow,rowh*8+22};SDL_SetRenderDrawColor(r,22,24,28,235);SDL_RenderFillRect(r,&lp);
        SDL_SetRenderDrawColor(r,102,106,112,255);SDL_RenderDrawRect(r,&lp);
        draw5(r,"DELIVERY ORDERS",ox+10,oy+5,1,206,184,122);
        int row=0;
        for(int i=0;i<delivery_->count()&&row<8;i++){
            const DeliveryOrder*o=delivery_->get(i);if(!o||!o->active)continue;
            std::string src=delivery_->settlement_label(o->from),dst=o->to<0?"SHIP":delivery_->settlement_label(o->to);
            for(char&c:src)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');for(char&c:dst)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');
            if(src.size()>12)src.resize(12);if(dst.size()>12)dst.resize(12);
            std::string goods=delivery_->item_label(o->item);std::string amt=o->amount<0?"MAX":std::to_string(o->amount);
            std::string line="ORDER "+std::to_string(o->id)+" "+src+" TO "+dst;
            if((int)line.size()>44)line.resize(44);
            int ry=oy+21+row*rowh;
            if(i==selected_order_){SDL_Rect sel{ox+4,ry-2,ow-8,rowh-2};SDL_SetRenderDrawColor(r,44,70,98,255);SDL_RenderFillRect(r,&sel);}
            draw5(r,line,ox+8,ry+2,1,232,226,208);
            draw5(r,goods+"  "+amt,ox+8,ry+14,1,174,194,176);
            row++;
        }
        if(row==0)draw5(r,"DRAG SETTLEMENT TO SETTLEMENT OR SHIP",ox+10,oy+34,1,170,164,148);
        if(mouse_x_>=ox&&mouse_x_<ox+ow&&mouse_y_>=oy&&mouse_y_<oy+rowh*8+22)ui_hover=true;
    }
    if(false&&delivery_&&logistics_&&selected_order_>=0){
        DeliveryOrder*o=delivery_->get_mut(selected_order_);
        if(o&&o->active){
            ui_hover=true;
            SDL_Rect ep{ex,ey,ew,eh};SDL_SetRenderDrawColor(r,28,30,35,248);SDL_RenderFillRect(r,&ep);
            SDL_SetRenderDrawColor(r,214,176,92,255);SDL_RenderDrawRect(r,&ep);
            char hb[32];std::snprintf(hb,sizeof(hb),"ORDER %d",o->id);draw5(r,hb,ex+14,ey+10,2,245,238,214);
            std::string src=delivery_->settlement_label(o->from),dst=o->to<0?"SHIP":delivery_->settlement_label(o->to);
            for(char&c:src)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');for(char&c:dst)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');
            if(src.size()>28)src.resize(28);if(dst.size()>28)dst.resize(28);
            draw5(r,"FROM: "+src,ex+14,ey+38,1,196,188,170);
            draw5(r,"TO:   "+dst,ex+14,ey+52,1,196,188,170);
            int ty=ey+66,gy=ey+108,ay=ey+150;
            auto button=[&](int x,int y,int w,int h,const std::string&t,bool on){
                SDL_SetRenderDrawColor(r,on?66:42,on?78:44,on?48:50,255);SDL_Rect b{x,y,w,h};SDL_RenderFillRect(r,&b);
                SDL_SetRenderDrawColor(r,on?232:120,on?190:108,on?100:68,255);SDL_RenderDrawRect(r,&b);
                draw5(r,t,x+8,y+8,1,238,230,210);
            };
            button(ex+16,ty,150,30,"ONCE",!o->indefinite);
            button(ex+174,ty,170,30,"INDEFINITE",o->indefinite);
            draw5(r,"GOODS:",ex+14,gy-18,1,206,184,122);
            button(ex+16,gy,34,30,"<",false);button(ex+310,gy,34,30,">",false);
            std::string gl=delivery_->item_label(o->item);if(o->item<=0)gl="NONE";
            if(gl.size()>31)gl.resize(31);draw5(r,gl,ex+58,gy+8,1,238,230,210);
            draw5(r,"AMOUNT:",ex+14,ay-18,1,206,184,122);
            button(ex+16,ay,34,30,"-",false);button(ex+58,ay,34,30,"+",false);button(ex+100,ay,62,30,"MAX",o->amount<0);
            std::string am=o->amount<0?"MAX":std::to_string(o->amount);
            draw5(r,am,ex+176,ay+8,1,238,230,210);
            button(ex+100,ey+224,160,36,"DONE",false);
            draw5(r,"ONCE = ONE TRIP   INDEFINITE = REPEAT",ex+14,ey+270,1,158,154,142);
        }else selected_order_=-1;
    }
    int bw=210,bh=40,by=H-58,bxL=W/2-321,bxM=bxL+216,bxR=bxM+216;
    bool button_hover=mouse_x_>=bxL&&mouse_x_<bxL+bw&&mouse_y_>=by&&mouse_y_<by+bh;
    bool territory_hover=mouse_x_>=bxM&&mouse_x_<bxM+bw&&mouse_y_>=by&&mouse_y_<by+bh;
    bool teams_hover=mouse_x_>=bxR&&mouse_x_<bxR+bw&&mouse_y_>=by&&mouse_y_<by+bh;
    if(hover_si>=0&&!button_hover&&!ui_hover){
        const Settlement*s=settlements.get(hover_si);
        std::vector<std::string> products;
        auto add_product=[&](int kind){
            const char*n=crop_product_name(kind);if(!n[0])return;
            std::string v=n;for(char&c:v)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');
            if(std::find(products.begin(),products.end(),v)==products.end())products.push_back(v);
        };
        if(s)for(const auto&f:s->fields){
            if(!f.active)continue;
            int k=f.target_kind>=0?f.target_kind:f.kind;add_product(k);
        }
        if(s){add_product(s->food_kind);add_product(s->leaf_kind);
            for(int id=67;id<=82;id++)if(s->known_styles&(1u<<(id-67))){
                const char*n=style_product_name(id);if(n[0]){std::string v=n;if(std::find(products.begin(),products.end(),v)==products.end())products.push_back(v);}
            }
        }
        int cols=products.size()>8?2:1;int rows=std::max(1,(int)((products.size()+cols-1)/cols));
        int tw=cols==2?390:300,th=98+rows*14;
        int tx=mouse_x_+24,ty=mouse_y_+22;
        if(tx+tw>W-12)tx=mouse_x_-tw-24;if(ty+th>H-76)ty=mouse_y_-th-22;
        tx=std::max(12,std::min(tx,W-tw-12));ty=std::max(12,std::min(ty,H-th-76));
        SDL_Rect shadow{tx+5,ty+5,tw,th};SDL_SetRenderDrawColor(r,8,7,7,225);SDL_RenderFillRect(r,&shadow);
        SDL_Rect tip{tx,ty,tw,th};SDL_SetRenderDrawColor(r,34,30,24,248);SDL_RenderFillRect(r,&tip);
        SDL_SetRenderDrawColor(r,214,176,92,255);SDL_RenderDrawRect(r,&tip);
        std::string nm=s?s->name:"SETTLEMENT";if(nm.empty())nm="SETTLEMENT "+std::to_string(hover_si+1);for(char&c:nm)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');
        draw5(r,nm,tx+12,ty+10,2,245,238,214);
        draw5(r,"PRODUCES:",tx+12,ty+34,1,206,184,122);
        if(products.empty())draw5(r,"NONE RECORDED",tx+20,ty+50,1,178,168,148);
        else{
            int colw=cols==2?190:0;int rowh=14;
            for(size_t j=0;j<products.size();j++){
                int c=(int)j/rows,rr=(int)j%rows;
                draw5(r,"- "+products[j],tx+20+c*colw,ty+50+rr*rowh,1,226,216,192);
            }
        }
        int dy=ty+50+rows*14+5;
        SDL_SetRenderDrawColor(r,120,100,62,255);SDL_RenderDrawLine(r,tx+12,dy,tx+tw-12,dy);
        char dm[64];std::snprintf(dm,sizeof(dm),"COURIERS: %d",s?s->jobs[7]:0);
        draw5(r,dm,tx+12,dy+8,2,238,224,190);
        char ex[64];std::snprintf(ex,sizeof(ex),"EXPLOSIVENESS +%d%%",s?(int)std::lround(s->explosiveness*100.0f):0);
        draw5(r,ex,tx+12,dy+24,1,(s&&s->explosiveness>0.0f)?248:150,(s&&s->explosiveness>0.0f)?152:148,(s&&s->explosiveness>0.0f)?56:132);
    }
    // Export resource popup: click an eligible owned settlement on the
    // Logistics board to list its sellable chest-category resources.
    if(logistics_&&export_si_>=0&&export_si_<settlements.count()){
        const Settlement*es=settlements.get(export_si_);
        if(!es||!logistics_visible(*es))export_si_=-1;
        else{
            std::vector<int> res=settlement_resources(*es);
            if(res.empty())export_si_=-1;
            else{
                int px,py,pw;export_popup_geom(W,H,px,py,pw);
                int rowH=34;int ph=66+(int)res.size()*rowH+16;
                SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
                SDL_Rect sh{px+5,py+5,pw,ph};SDL_SetRenderDrawColor(r,8,7,7,225);SDL_RenderFillRect(r,&sh);
                SDL_Rect pan{px,py,pw,ph};SDL_SetRenderDrawColor(r,28,30,35,248);SDL_RenderFillRect(r,&pan);
                SDL_SetRenderDrawColor(r,214,176,92,255);SDL_RenderDrawRect(r,&pan);
                std::string nm=es->name.empty()?("SETTLEMENT "+std::to_string(export_si_+1)):es->name;
                for(char&c:nm)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');
                if(nm.size()>26)nm.resize(26);
                draw5(r,"EXPORTS - "+nm,px+12,py+10,2,245,238,214);
                draw5(r,"TOGGLE RESOURCES TO AUTO-SELL",px+12,py+32,1,174,164,144);
                for(size_t i=0;i<res.size();i++){
                    int y=py+58+(int)i*rowH;
                    SDL_Rect row{px+8,y,pw-16,rowH-4};
                    bool on=es->export_enabled_item(res[i]);
                    bool hov=mouse_x_>=row.x&&mouse_x_<row.x+row.w&&mouse_y_>=row.y&&mouse_y_<row.y+row.h;
                    SDL_SetRenderDrawColor(r,hov?48:36,hov?58:46,hov?50:44,245);SDL_RenderFillRect(r,&row);
                    SDL_SetRenderDrawColor(r,on?126:104,on?190:96,on?110:74,255);SDL_RenderDrawRect(r,&row);
                    std::string lab=delivery_?delivery_->item_label(res[i]):std::to_string(res[i]);
                    for(char&c:lab)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');
                    if(lab.size()>20)lab.resize(20);
                    draw5(r,lab,row.x+10,y+10,2,238,230,210);
                    std::string st=on?"ON":"OFF";
                    draw5(r,st,row.x+row.w-54,y+10,2,on?126:190,on?218:112,on?112:92);
                }
                draw5(r,"CLICK OUTSIDE TO CLOSE",px+12,py+ph-20,1,158,154,142);
                ui_hover=true;
            }
        }
    }
    // Lower-screen Logistics toggle.  This is only a view filter for now;
    // delivery routes and their configuration will be added later.
    for(int bi=0;bi<3;bi++){
        int bx=bi==0?bxL:(bi==1?bxM:bxR);bool hov=bi==0?button_hover:(bi==1?territory_hover:teams_hover);bool on=bi==0?logistics_:(bi==1?territory_:teams_);
        SDL_Rect bshadow{bx+4,by+4,bw,bh};SDL_SetRenderDrawColor(r,8,7,7,220);SDL_RenderFillRect(r,&bshadow);
        SDL_SetRenderDrawColor(r,hov?54:40,hov?58:38,hov?40:30,255);SDL_Rect bb{bx,by,bw,bh};SDL_RenderFillRect(r,&bb);
        SDL_SetRenderDrawColor(r,hov?238:176,hov?204:144,hov?110:82,255);SDL_RenderDrawRect(r,&bb);
        draw5(r,bi==0?"LOGISTICS":(bi==1?"TERRITORY":"TEAMS"),bx+16,by+13,2,238,224,190);
        draw5(r,on?"ON":"OFF",bx+150,by+13,2,on?126:158,on?218:150,on?112:132);
    }
    // ---- pigeon flights: real-time icon + dotted route with arrowhead -----
    if(flight_n_>0){
        if(!ptex_init_){
            ptex_[0]=make_pigeon_icon(r,0);ptex_[1]=make_pigeon_icon(r,1);ptex_init_=true;
        }
        SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
        int x0f,y0f,szf;map_geom(W,H,x0f,y0f,szf);
        SDL_Rect clip{x0f,y0f,szf,szf};SDL_RenderSetClipRect(r,&clip);
        int frame=(int)((SDL_GetTicks()/120)%2);
        for(int i=0;i<flight_n_;i++){
            const MapFlight&fl=flights_[i];
            int mx=x0f+(int)((fl.x-vx0_)/vw_*szf),my=y0f+(int)((fl.y-vy0_)/vh_*szf);
            int tx=x0f+(int)((fl.tx-vx0_)/vw_*szf),ty=y0f+(int)((fl.ty-vy0_)/vh_*szf);
            float dx=(float)(tx-mx),dy=(float)(ty-my),len=std::sqrt(dx*dx+dy*dy);
            Uint8 cr=fl.returning?150:250,cg=fl.returning?200:234,cb=fl.returning?250:170;
            if(len>26.0f){
                float ux=dx/len,uy=dy/len;
                for(float t=18.0f;t<len-14.0f;t+=14.0f){
                    int px_=(int)std::lround(mx+ux*t),py_=(int)std::lround(my+uy*t);
                    SDL_SetRenderDrawColor(r,cr,cg,cb,235);
                    SDL_Rect d{px_-2,py_-1,4,3};SDL_RenderFillRect(r,&d);
                }
                // arrowhead pointing at the destination
                float ah=14.0f,hw=7.5f;
                float bx_=(float)tx-ux*ah,by_=(float)ty-uy*ah;
                SDL_Vertex v[3];
                SDL_Color col{cr,cg,cb,255};
                v[0].position={(float)tx,(float)ty};v[0].color=col;v[0].tex_coord={0,0};
                v[1].position={bx_-uy*hw,by_+ux*hw};v[1].color=col;v[1].tex_coord={0,0};
                v[2].position={bx_+uy*hw,by_-ux*hw};v[2].color=col;v[2].tex_coord={0,0};
                SDL_RenderGeometry(r,nullptr,v,3,nullptr,0);
            }
            SDL_Texture*pt=ptex_[frame];
            if(pt){
                int isz=26;SDL_Rect dst{mx-isz/2,my-isz/2-2,isz,isz};
                SDL_RenderCopyEx(r,pt,nullptr,&dst,0,nullptr,dx<0?SDL_FLIP_HORIZONTAL:SDL_FLIP_NONE);
            }
        }
        SDL_RenderSetClipRect(r,nullptr);
    }
    // ---- diplomacy popup -------------------------------------------------
    if(diplo_si_>=0&&diplo_si_<settlements.count()){
        const Settlement*ds=settlements.get(diplo_si_);
        if(!ds||ds->faction<=0||!territory_visited(diplo_si_)||!faction_known(ds->faction))diplo_si_=-1;
        else{
            int pw=600,ph=340,px=W/2-pw/2,py=H/2-ph/2;
            SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(r,8,8,12,180);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(r,&full);
            SDL_Rect pan{px,py,pw,ph};
            SDL_SetRenderDrawColor(r,24,22,26,252);SDL_RenderFillRect(r,&pan);
            SDL_SetRenderDrawColor(r,150,116,60,255);SDL_RenderDrawRect(r,&pan);
            SDL_Rect pan2{px+1,py+1,pw-2,ph-2};SDL_SetRenderDrawColor(r,150,116,60,255);SDL_RenderDrawRect(r,&pan2);
            // portrait: faction commander sprite (warrior row, front view) x4
            int PX=px+24,PY=py+24,PS=128;
            SDL_Rect pbox{PX-4,PY-4,PS+8,PS+8};
            SDL_SetRenderDrawColor(r,16,16,20,255);SDL_RenderFillRect(r,&pbox);
            SDL_SetRenderDrawColor(r,90,90,100,255);SDL_RenderDrawRect(r,&pbox);
            SDL_Texture* sheet=fsheet_[ds->faction];
            float tnow=SDL_GetTicks()/1000.0f;
            float since=tnow-diplo_open_t_;
            int op=diplomacy_?diplomacy_->opinionOf(ds->faction):0;
            bool angry=op<-50;
            if(!angry){
                int bob=(int)std::lround(std::sin(tnow*1.6f)*2.0f);
                if(sheet){
                    SDL_Rect src{6*32,3*32,32,32};
                    SDL_Rect dst{PX,PY+bob,PS,PS};
                    SDL_RenderCopy(r,sheet,&src,&dst);
                }
                // blink every ~3.4 s for a moment: closed eyes = skin bar
                if(std::fmod(std::max(0.0f,since),3.4f)<0.16f){
                    SDL_SetRenderDrawColor(r,216,172,132,255);
                    SDL_Rect lids{PX+14*4,PY+bob+13*4,12*4,3*4};
                    SDL_RenderFillRect(r,&lids);
                }
            } else {
                // Opinion under -50: the commander wears the angry face (hurt/
                // rage row 1) and boils over: trembling, pulsing red tint.
                if(sheet){
                    int jx=(int)std::lround(std::sin(tnow*43.0f)*2.0f+std::sin(tnow*67.0f)*1.0f);
                    int jy=(int)std::lround(std::cos(tnow*39.0f)*1.6f);
                    float pulse=0.5f+0.5f*std::sin(tnow*6.0f);
                    Uint8 gb=(Uint8)(110.0f+90.0f*(1.0f-pulse));
                    SDL_SetTextureColorMod(sheet,255,gb,gb);
                    SDL_Rect src{6*32,1*32,32,32};
                    SDL_Rect dst{PX+jx,PY+jy,PS,PS};
                    SDL_RenderCopy(r,sheet,&src,&dst);
                    SDL_SetTextureColorMod(sheet,255,255,255);
                }
                // red rage frame pulsing around the portrait box
                float pulse=0.5f+0.5f*std::sin(tnow*6.0f);
                SDL_SetRenderDrawColor(r,(Uint8)(150+80*pulse),40,34,255);
                SDL_Rect rb{PX-5,PY-5,PS+10,PS+10};SDL_RenderDrawRect(r,&rb);
            }
            // opinion value under the portrait
            {
                draw5(r,"OPINION",PX,PY+PS+10,1,170,164,150);
                char ob[16];std::snprintf(ob,sizeof(ob),"%+d",op);
                Uint8 orr,ogg,obb;
                if(op>=0){orr=136;ogg=210;obb=150;}
                else if(op>-50){orr=232;ogg=206;obb=120;}
                else{orr=234;ogg=92;obb=84;}
                draw5(r,ob,PX,PY+PS+24,2,orr,ogg,obb);
            }
            // faction name top-right + state (button column below it only)
            unsigned char fr,fg,fb;faction_rgb(ds->faction,fr,fg,fb);
            const char*nm=faction_name(ds->faction);
            draw5(r,nm,px+176,py+28,3,fr,fg,fb);
            bool atwar=diplomacy_&&diplomacy_->atWar(ds->faction);
            bool allied=diplomacy_&&diplomacy_->allied(ds->faction);
            if(atwar)draw5(r,"AT WAR",px+176,py+68,2,226,74,64);
            else if(allied)draw5(r,"ALLIED",px+176,py+68,2,120,200,232);
            else draw5(r,"AT PEACE",px+176,py+68,2,120,200,130);
            {std::string cn=ds->name;if(cn.empty())cn="SETTLEMENT";
             for(char&c:cn)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');
             draw5(r,cn,px+176,py+100,1,196,188,170);}
            // action buttons: right column only, under the faction name.
            // Only show a note when there is no pigeon; with one, send works.
            if(pigeon_count_<=0)draw5(r,"NO PIGEON - NEED ONE IN A COOP",px+176,py+122,1,220,110,100);
            {
                auto draw_button=[&](int bx,int byy,int bw,int bh,const char*label,bool can){
                    bool hov=(mouse_x_>=bx&&mouse_x_<bx+bw&&mouse_y_>=byy&&mouse_y_<byy+bh);
                    bool hot=hov&&can;
                    SDL_SetRenderDrawColor(r,hot?72:(can?44:32),hot?54:(can?40:32),hot?48:(can?34:34),255);
                    SDL_Rect bb{bx,byy,bw,bh};SDL_RenderFillRect(r,&bb);
                    SDL_SetRenderDrawColor(r,hot?236:(can?150:90),hot?196:(can?116:90),hot?110:(can?60:98),255);SDL_RenderDrawRect(r,&bb);
                    draw5(r,label,bx+(bw-(int)strlen(label)*12)/2,byy+15,2,can?(hot?255:238):130,can?(hot?232:224):126,can?(hot?200:190):122);
                };
                int bx=px+176,byy=py+150,bw=260,bh=44;
                bool can=pigeon_count_>0;
                if(atwar){
                    draw_button(bx,byy,bw,bh,"OFFER PEACE",can);
                } else if(allied){
                    draw5(r,"ALLIANCE - NO WAR POSSIBLE",px+176,byy+15,1,140,190,220);
                } else {
                    draw_button(bx,byy,bw,bh,"DECLARE WAR",can);
                    draw_button(bx,byy+52,bw,bh,"PROPOSE ALLIANCE",can);
                }
            }
            draw5(r,"CLICK OUTSIDE TO CLOSE",px+24,py+ph-24,1,150,146,134);
        }
    }
    // custom cursor
    SDL_SetRenderDrawColor(r,245,240,220,255);
    SDL_RenderDrawLine(r,mouse_x_,mouse_y_,mouse_x_+16,mouse_y_+5);
    SDL_RenderDrawLine(r,mouse_x_+16,mouse_y_+5,mouse_x_+7,mouse_y_+14);
    SDL_RenderDrawLine(r,mouse_x_+7,mouse_y_+14,mouse_x_,mouse_y_);
    SDL_SetRenderDrawColor(r,20,20,24,255);
    SDL_RenderDrawLine(r,mouse_x_+2,mouse_y_+2,mouse_x_+12,mouse_y_+6);
}

void MapSystem::debug_open(float px,float py){if(!open_)toggle(px,py);}
void MapSystem::debug_view(float cx,float cy,float half){
    if(std::getenv("BP_TERRITORY"))territory_=true;
    open_=true;
    if(half>0)half_=std::clamp(half,MIN_HALF,MAX_HALF);
    float lim=std::max(0.0f,BP_WORLD_HALF-half_);
    cx_=std::clamp(cx,-lim,lim);cy_=std::clamp(cy,-lim,lim);view_half_=-1;
}
void MapSystem::debug_report(FILE*f,int W,int H,const SettlementSystem&settlements) const{
    int x0,y0,size;map_geom(W,H,x0,y0,size);
    fprintf(f,"map open=%d cx=%.0f cy=%.0f half=%.0f chart_cx=%.0f chart_cy=%.0f chart_half=%.0f chart_step=%.1f panel=%d,%d,%d\n",
        (int)open_,cx_,cy_,half_,chart_cx_,chart_cy_,chart_half_,dbg_step_,x0,y0,size);
    int onSea=0,inPanel=0;
    for(int i=0;i<settlements.count();i++){
        const Settlement*s=settlements.get(i);if(!s)continue;
        int mx=x0+(int)((s->x-vx0_)/vw_*size);
        int my=y0+(int)((s->y-vy0_)/vh_*size);
        bool in=(mx>=x0&&mx<=x0+size&&my>=y0&&my<=y0+size);
        int cr=-1,cg=-1,cb=-1;
        if(!dbg_px_.empty()){
            float fx=(s->x-dbg_x0_)/dbg_step_,fy=(s->y-dbg_y0_)/dbg_step_;
            int ci=std::clamp((int)fx,0,N-1),cj=std::clamp((int)fy,0,N-1);
            size_t o=((size_t)cj*N+ci)*4;
            cr=dbg_px_[o];cg=dbg_px_[o+1];cb=dbg_px_[o+2];
        }
        bool sea=(cr==OCEAN[0]&&cg==OCEAN[1]&&cb==OCEAN[2]);
        if(in){inPanel++;if(sea)onSea++;}
        fprintf(f,"camp %d x=%.0f y=%.0f mx=%d my=%d in=%d chartrgb=%d,%d,%d sea=%d conquered=%d\n",i,s->x,s->y,mx,my,(int)in,cr,cg,cb,(int)sea,(int)s->conquered);
    }
    fprintf(f,"SUMMARY camps=%d in_panel=%d on_sea_chart=%d\n",settlements.count(),inPanel,onSea);
    {
        int icons_in=0;float fx=0,fy=0;
        for(const auto&sp:icon_spots_){int ix=x0+(int)((sp.x-vx0_)/vw_*size),iy=y0+(int)((sp.y-vy0_)/vh_*size);
            if(ix<x0+8||ix>x0+size-8||iy<y0+8||iy>y0+size-8)continue;
            if(!icons_in){fx=sp.x;fy=sp.y;}icons_in++;}
        fprintf(f,"ICONS in_view=%d first_world=%.0f,%.0f\n",icons_in,fx,fy);
    }
}
