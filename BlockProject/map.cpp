#include <cstdio>
#include "map.hpp"
#include "biomes.hpp"
#include <cmath>
#include <algorithm>
#include <vector>
#include <cstdint>
#include <string>
void draw5(SDL_Renderer*,const std::string&,int,int,int,Uint8,Uint8,Uint8);
static const int N=280;
static const float MIN_HALF=1200.0f,MAX_HALF=2400000.0f;
static const Uint8 PAPER[3]={72,66,54},OCEAN[3]={30,92,150},BORDER[3]={18,16,20};
static const Uint8 SNOW[3]={236,246,255},DESERT[3]={246,214,132},FOREST[3]={104,184,96},SAVANNA[3]={232,198,92};
static const Uint8 BARREN[3]={158,158,150},TROPICS[3]={42,178,96},FLOWER[3]={190,120,214},BLACK[3]={52,44,66};
static const Uint8 TREE[3]={58,156,78},TRUNK[3]={126,88,50},CACTUS[3]={64,178,94},BANANA[3]={255,218,64},ACACIA[3]={190,174,78};
static const Uint8 FLOWER_P[3]={142,74,196},FLOWER_L[3]={204,142,240};
static void put(std::vector<Uint8>&p,int x,int y,const Uint8 c[3]){if(x<0||y<0||x>=N||y>=N)return;int o=(y*N+x)*4;p[o]=c[0];p[o+1]=c[1];p[o+2]=c[2];p[o+3]=255;}
static void line(std::vector<Uint8>&p,int x0,int y0,int x1,int y1,const Uint8 c[3]){int dx=std::abs(x1-x0),sx=x0<x1?1:-1,dy=-std::abs(y1-y0),sy=y0<y1?1:-1,err=dx+dy;for(;;){put(p,x0,y0,c);if(x0==x1&&y0==y1)break;int e2=2*err;if(e2>=dy){err+=dy;x0+=sx;}if(e2<=dx){err+=dx;y0+=sy;}}}
static int cls(const GroundSample&g){return g.biome;}
static void biome_col(int b,Uint8*c){
    if(b==-1){c[0]=30;c[1]=92;c[2]=150;return;}
    if(b==-2){c[0]=236;c[1]=210;c[2]=158;return;}
    static const Uint8 p[13][3]={
        {228,240,252},{150,174,104},{192,220,240},{128,198,82},{84,174,74},
        {66,144,84},{246,212,132},{232,198,92},{42,170,82},{158,158,150},
        {34,184,104},{196,128,222},{52,44,66}};
    c[0]=p[b][0];c[1]=p[b][1];c[2]=p[b][2];
}
static const Uint8* stroke(int b){if(b==0||b==2)return SNOW;if(b==6)return DESERT;if(b==7)return SAVANNA;if(b==9)return BARREN;if(b==10)return TROPICS;if(b==11)return FLOWER;if(b==12)return BLACK;return FOREST;}
struct MapIcon { int w=0,h=0; std::vector<uint8_t> px; };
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
static void screen_icon(SDL_Renderer*r,const MapIcon&ic,int x,int y,int sc){
    for(int j=0;j<ic.h;j++)for(int i=0;i<ic.w;i++){
        const Uint8*q=&ic.px[(j*ic.w+i)*4];if(q[3]<24)continue;
        SDL_Rect p{x+(i-ic.w/2)*sc,y+(j-ic.h/2)*sc,sc,sc};
        SDL_SetRenderDrawColor(r,q[0],q[1],q[2],255);SDL_RenderFillRect(r,&p);
    }
}
static void screen_icon_outlined(SDL_Renderer*r,const MapIcon&ic,int x,int y,int sc){
    // Black silhouette first, then the exact icon pixels on top.
    SDL_SetRenderDrawColor(r,8,7,7,255);
    for(int j=0;j<ic.h;j++)for(int i=0;i<ic.w;i++){
        if(ic.px[(j*ic.w+i)*4+3]<24)continue;
        SDL_Rect p{x+(i-ic.w/2)*sc-2,y+(j-ic.h/2)*sc-2,sc+4,sc+4};
        SDL_RenderFillRect(r,&p);
    }
    for(int j=0;j<ic.h;j++)for(int i=0;i<ic.w;i++){
        const Uint8*q=&ic.px[(j*ic.w+i)*4];if(q[3]<24)continue;
        SDL_Rect p{x+(i-ic.w/2)*sc,y+(j-ic.h/2)*sc,sc,sc};
        SDL_SetRenderDrawColor(r,q[0],q[1],q[2],255);SDL_RenderFillRect(r,&p);
    }
}
static void tree_icon(std::vector<Uint8>&p,int x,int y,bool snow){put(p,x,y+1,TRUNK);put(p,x+1,y+1,TRUNK);line(p,x-3,y+1,x+4,y+1,snow?SNOW:TREE);line(p,x-2,y,x+3,y,snow?SNOW:TREE);put(p,x,y-1,snow?SNOW:TREE);put(p,x+1,y-1,snow?SNOW:TREE);}
static void black_tree(std::vector<Uint8>&p,int x,int y){const Uint8 t[3]={42,38,44},c[3]={34,30,38};put(p,x,y+1,t);put(p,x+1,y+1,t);line(p,x-3,y+1,x+4,y+1,c);line(p,x-2,y,x+3,y,c);put(p,x,y-1,c);}
static void cactus(std::vector<Uint8>&p,int x,int y){put(p,x,y-3,CACTUS);put(p,x+1,y-3,CACTUS);put(p,x,y-2,CACTUS);put(p,x+1,y-2,CACTUS);put(p,x,y-1,CACTUS);put(p,x+1,y-1,CACTUS);put(p,x,y,CACTUS);put(p,x+1,y,CACTUS);put(p,x-2,y-1,CACTUS);put(p,x+2,y-1,CACTUS);}
static void acacia(std::vector<Uint8>&p,int x,int y){put(p,x,y+1,TRUNK);put(p,x+1,y+1,TRUNK);line(p,x-4,y+1,x+5,y+1,ACACIA);line(p,x-2,y-2,x+3,y-2,ACACIA);line(p,x-3,y,x+4,y,const_cast<Uint8*>(SNOW));}
static void banana_icon(std::vector<Uint8>&p,int x,int y){put(p,x-3,y,BANANA);put(p,x-2,y-1,BANANA);put(p,x-1,y-2,BANANA);put(p,x,y-2,BANANA);put(p,x+1,y-1,BANANA);put(p,x+2,y,BANANA);}
static void flower_icon(std::vector<Uint8>&p,int x,int y){put(p,x,y,FLOWER_P);put(p,x-2,y-1,FLOWER_P);put(p,x+2,y-1,FLOWER_P);put(p,x-1,y+1,FLOWER_P);put(p,x+1,y+1,FLOWER_P);put(p,x,y-2,FLOWER_L);}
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
void MapSystem::toggle(float px,float py){open_=!open_;if(open_){cx_=px;cy_=py;half_=120000.0f;}}
void MapSystem::zoom(float factor){
    if(!open_)return;
    half_=std::clamp(half_/factor,MIN_HALF,MAX_HALF);
}
void MapSystem::update(float px,float py,float dt){
    if(!open_)return;
    const Uint8*k=SDL_GetKeyboardState(nullptr);float sp=half_*0.9f*dt;
    if(k[SDL_SCANCODE_A]||k[SDL_SCANCODE_LEFT])cx_-=sp;
    if(k[SDL_SCANCODE_D]||k[SDL_SCANCODE_RIGHT])cx_+=sp;
    if(k[SDL_SCANCODE_W]||k[SDL_SCANCODE_UP])cy_-=sp;
    if(k[SDL_SCANCODE_S]||k[SDL_SCANCODE_DOWN])cy_+=sp;
    if(k[SDL_SCANCODE_Q])half_=std::min(MAX_HALF,half_*1.03f);
    if(k[SDL_SCANCODE_E])half_=std::max(MIN_HALF,half_/1.03f);
    if(k[SDL_SCANCODE_C]){cx_=px;cy_=py;}
    half_=std::clamp(half_,MIN_HALF,MAX_HALF);
    float lim=std::max(0.0f,2400000.0f-half_);cx_=std::clamp(cx_,-lim,lim);cy_=std::clamp(cy_,-lim,lim);
}
void MapSystem::draw_minimap(SDL_Renderer*r,int W,int H,float px,float py,float yaw,const SettlementSystem&settlements){
    const int MN=64;const float half=10000.0f;
    if(!mini_tex_||std::hypot(px-mini_px_,py-mini_py_)>600.0f){
        mini_px_=px;mini_py_=py;
        std::vector<Uint8> p(MN*MN*4,0);std::vector<int> c(MN*MN);
        for(int j=0;j<MN;j++)for(int i=0;i<MN;i++){
            float wx=px-half+(i+.5f)*2*half/MN,wy=py-half+(j+.5f)*2*half/MN;
            GroundSample g;bp_ground_sample(wx,wy,(int)seed_,0,0,0,&g);Uint8 rgb[3];biome_col(g.biome,rgb);
            c[j*MN+i]=g.biome;int o=(j*MN+i)*4;p[o]=rgb[0];p[o+1]=rgb[1];p[o+2]=rgb[2];p[o+3]=255;
        }
        static MapIcon sn=load_map_icon("snowtree"),fr=load_map_icon("forest"),bt=load_map_icon("blacktree"),ca=load_map_icon("cactus"),ac=load_map_icon("acacia"),pa=load_map_icon("palm"),fl=load_map_icon("flower"),ro=load_map_icon("rock");
        auto blitMini=[&](const MapIcon&ic,int x,int y){
            for(int j=0;j<ic.h;j++)for(int i=0;i<ic.w;i++){
                const Uint8*q=&ic.px[(j*ic.w+i)*4];if(q[3]<24)continue;
                int xx=x+i-ic.w/2,yy=y+j-ic.h/2;if(xx<0||yy<0||xx>=MN||yy>=MN)continue;
                int o=(yy*MN+xx)*4;p[o]=q[0];p[o+1]=q[1];p[o+2]=q[2];p[o+3]=255;
            }
        };
        for(int j=8;j<MN;j+=14)for(int i=8;i<MN;i+=14){
            int b=c[j*MN+i];if(b<0)continue;const MapIcon*ic=&fr;
            if(b==0||b==2)ic=&sn;else if(b==6)ic=&ca;else if(b==7)ic=&ac;else if(b==9)ic=&ro;else if(b==10)ic=&pa;else if(b==11)ic=&fl;else if(b==12)ic=&bt;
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
        float dx=s->x-px,dy=s->y-py;if(std::fabs(dx)>half||std::fabs(dy)>half)continue;
        int sx=cx+(int)(dx/(2*half)*size),sy=cy+(int)(dy/(2*half)*size);
        float ddx=sx-cx,ddy=sy-cy;if(ddx*ddx+ddy*ddy>(size*.5f-12)*(size*.5f-12))continue;
        screen_icon_outlined(r,s->conquered?miniflag:minicamp,sx,sy,1);
    }
}

void MapSystem::draw(SDL_Renderer*r,int W,int H,float px,float py,float yaw,const SettlementSystem&settlements){
    if(!open_)return;
    if(!tex_||cache_cx_!=cx_||cache_cy_!=cy_||cache_half_!=half_){
        cache_cx_=cx_;cache_cy_=cy_;cache_half_=half_;
        std::vector<Uint8>p(N*N*4,0);std::vector<int>c(N*N);
        // Sample a coarser biome lattice, then fill its blocks.  This keeps
        // biomes clumped on the chart instead of showing per-cell noise.
        const int CH=1; const int CN=N/CH;
        std::vector<int> coarse(CN*CN);
        float step=2*half_/N,x0=cx_-half_,y0=cy_-half_;
        for(int cj=0;cj<CN;cj++)for(int ci=0;ci<CN;ci++){
            float wx=x0+(ci*CH+CH*.5f)*step,wy=y0+(cj*CH+CH*.5f)*step;
            GroundSample g;bp_ground_sample(wx,wy,(int)seed_,0,0,0,&g);coarse[cj*CN+ci]=cls(g);
        }
        for(int j=0;j<N;j++)for(int i=0;i<N;i++){
            int ci=(i/CH),cj=(j/CH);int cc=coarse[cj*CN+ci];c[j*N+i]=cc;Uint8 rgb[3];biome_col(cc,rgb);put(p,i,j,rgb);
        }
        for(int j=0;j<N;j++)for(int i=0;i<N;i++){
            int k=c[j*N+i];if(i+1<N&&c[j*N+i+1]!=k){put(p,i,j,BORDER);put(p,i+1,j,BORDER);}
            if(j+1<N&&c[(j+1)*N+i]!=k){put(p,i,j,BORDER);put(p,i,j+1,BORDER);}
        }
        // sparse grass/sand/snow strokes, exact map.py language
        for(int j=1;j<N;j+=4)for(int i=1;i<N;i+=4){
            int k=c[j*N+i];const Uint8*cc=stroke(k);
            if(k>=0)line(p,i,j,i+2,j,cc);
        }
        // exact Python map icons
        static MapIcon isnow=load_map_icon("snowtree"),iforest=load_map_icon("forest"),iblack=load_map_icon("blacktree"),icactus=load_map_icon("cactus"),iacacia=load_map_icon("acacia"),ipalm=load_map_icon("palm"),iflower=load_map_icon("flower"),irock=load_map_icon("rock");
        for(int j=8;j<N;j+=24)for(int i=8;i<N;i+=24){
            int k=c[j*N+i];if(k<0)continue;const MapIcon*ic=nullptr;
            if(k==0||k==2)ic=&isnow;else if(k==6)ic=&icactus;else if(k==7)ic=&iacacia;else if(k==9)ic=&irock;else if(k==10)ic=&ipalm;else if(k==11)ic=&iflower;else if(k==12)ic=&iblack;else ic=&iforest;
            if(ic)blit_icon(p,*ic,i,j);
        }
        if(!tex_)tex_=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,N,N);
        SDL_UpdateTexture(tex_,nullptr,p.data(),N*4);SDL_SetTextureBlendMode(tex_,SDL_BLENDMODE_BLEND);
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"0");
    }
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r,20,19,18,235);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(r,&full);
    int size=std::min(W-120,H-120),x0=W/2-size/2,y0=H/2-size/2;
    SDL_Rect panel{x0-10,y0-10,size+20,size+20};SDL_SetRenderDrawColor(r,58,50,38,255);SDL_RenderFillRect(r,&panel);
    SDL_SetRenderDrawColor(r,150,116,70,255);SDL_RenderDrawRect(r,&panel);
    SDL_Rect src{0,0,N,N},dst{x0,y0,size,size};SDL_RenderCopy(r,tex_,&src,&dst);
    SDL_SetRenderDrawColor(r,150,116,70,255);SDL_RenderDrawRect(r,&dst);
    auto mapxy=[&](float wx,float wy,int&mx,int&my){mx=x0+(int)((wx-(cx_-half_))/(2*half_)*size);my=y0+(int)((wy-(cy_-half_))/(2*half_)*size);};
    int mx,my;mapxy(px,py,mx,my);
    if(mx>=x0&&mx<=x0+size&&my>=y0&&my<=y0+size)player_marker(r,mx,my,yaw,10);
    static MapIcon camp=load_map_icon("campfire"),flag=load_map_icon("flag");
    for(int i=0;i<settlements.count();i++){const Settlement*s=settlements.get(i);if(!s)continue;mapxy(s->x,s->y,mx,my);
        if(mx<x0+12||mx>x0+size-12||my<y0+12||my>y0+size-12)continue;
        screen_icon_outlined(r,s->conquered?flag:camp,mx,my,2);
        if(s->conquered&&!s->name.empty()){
            std::string nm=s->name;for(char&c:nm)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');
            int tw=(int)nm.size()*6-1;int tx=mx-tw/2,ty=my+14;
            for(int oy=-1;oy<=1;oy++)for(int ox=-1;ox<=1;ox++)if(ox||oy)draw5(r,nm,tx+ox,ty+oy,1,8,7,7);
            draw5(r,nm,tx,ty,1,245,241,228);
        }
    }
}
