#include "map.hpp"
#include "biomes.hpp"
#include <cmath>
#include <algorithm>
#include <vector>
#include <cstdint>
static const int N=140;
static const float MIN_HALF=1200.0f,MAX_HALF=1200000.0f,ZOOM=1.16f;
static const Uint8 PAPER[3]={47,45,41},OCEAN[3]={16,38,74},BORDER[3]={8,8,10};
static const Uint8 SNOW[3]={238,242,248},DESERT[3]={222,196,120},FOREST[3]={110,168,92},SAVANNA[3]={176,158,92};
static const Uint8 BARREN[3]={112,112,110},TROPICS[3]={58,132,70},FLOWER[3]={116,90,154},BLACK[3]={24,22,28};
static const Uint8 TREE[3]={58,118,66},CACTUS[3]={72,148,84},BANANA[3]={246,210,62},ACACIA[3]={146,142,64};
static void put(std::vector<Uint8>&p,int x,int y,const Uint8 c[3],int a=255){if(x<0||y<0||x>=N||y>=N)return;int o=(y*N+x)*4;p[o]=c[0];p[o+1]=c[1];p[o+2]=c[2];p[o+3]=a;}
static int cls(const GroundSample&g){
    if(g.biome==-1)return 4;if(g.biome==-2)return 1;
    if(g.biome==9)return 5;if(g.biome==10)return 6;if(g.biome==11)return 7;if(g.biome==12)return 8;
    if(g.biome==0)return 0;if(g.biome==6)return 1;if(g.biome==7)return 3;return 2;
}
static const Uint8* col(int c){
    switch(c){case 0:return SNOW;case 1:return DESERT;case 3:return SAVANNA;case 4:return OCEAN;
        case 5:return BARREN;case 6:return TROPICS;case 7:return FLOWER;case 8:return BLACK;default:return PAPER;}
}
void MapSystem::toggle(float px,float py){open_=!open_;if(open_){cx_=px;cy_=py;half_=120000.0f;}}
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
    float lim=std::max(0.0f,1200000.0f-half_);cx_=std::clamp(cx_,-lim,lim);cy_=std::clamp(cy_,-lim,lim);
}
void MapSystem::draw(SDL_Renderer*r,int W,int H,float px,float py,const SettlementSystem&settlements){
    if(!open_)return;
    if(!tex_||cache_cx_!=cx_||cache_cy_!=cy_||cache_half_!=half_){
        cache_cx_=cx_;cache_cy_=cy_;cache_half_=half_;
        std::vector<Uint8>p(N*N*4,0);std::vector<int>c(N*N);
        float step=2*half_/N,x0=cx_-half_,y0=cy_-half_;
        for(int j=0;j<N;j++)for(int i=0;i<N;i++){
            float wx=x0+(i+.5f)*step,wy=y0+(j+.5f)*step;GroundSample g;bp_ground_sample(wx,wy,20240501,0,0,0,&g);
            int cc=cls(g);c[j*N+i]=cc;put(p,i,j,col(cc));
        }
        for(int j=0;j<N;j++)for(int i=0;i<N;i++){
            int k=c[j*N+i];if(i+1<N&&c[j*N+i+1]!=k){put(p,i,j,BORDER);put(p,i+1,j,BORDER);}
            if(j+1<N&&c[(j+1)*N+i]!=k){put(p,i,j,BORDER);put(p,i,j+1,BORDER);}
        }
        // sparse map marks, matching Python's chart language
        for(int j=3;j<N;j+=9)for(int i=3;i<N;i+=9){
            int k=c[j*N+i];
            if(k==0){put(p,i,j,SNOW);put(p,i+1,j,TREE);}
            else if(k==1){put(p,i,j,CACTUS);put(p,i+1,j,CACTUS);}
            else if(k==2){put(p,i,j,TREE);put(p,i+1,j,TREE);}
            else if(k==3){put(p,i,j,ACACIA);put(p,i+1,j,ACACIA);}
            else if(k==5){put(p,i,j,BARREN);}
            else if(k==6){put(p,i,j,BANANA);put(p,i+1,j,BANANA);}
            else if(k==7){put(p,i,j,FLOWER);put(p,i+1,j,FLOWER);}
            else if(k==8){put(p,i,j,BLACK);put(p,i+1,j,BLACK);}
        }
        if(!tex_)tex_=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,N,N);
        SDL_UpdateTexture(tex_,nullptr,p.data(),N*4);SDL_SetTextureBlendMode(tex_,SDL_BLENDMODE_BLEND);
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"0");
    }
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r,8,7,6,225);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(r,&full);
    int size=std::min(W-120,H-120),x0=W/2-size/2,y0=H/2-size/2;
    SDL_Rect panel{x0-10,y0-10,size+20,size+20};SDL_SetRenderDrawColor(r,26,23,20,255);SDL_RenderFillRect(r,&panel);
    SDL_SetRenderDrawColor(r,150,116,70,255);SDL_RenderDrawRect(r,&panel);
    SDL_Rect src{0,0,N,N},dst{x0,y0,size,size};SDL_RenderCopy(r,tex_,&src,&dst);
    SDL_SetRenderDrawColor(r,150,116,70,255);SDL_RenderDrawRect(r,&dst);
    // player marker
    auto mapxy=[&](float wx,float wy,int&mx,int&my){mx=x0+(int)((wx-(cx_-half_))/(2*half_)*size);my=y0+(int)((wy-(cy_-half_))/(2*half_)*size);};
    int mx,my;mapxy(px,py,mx,my);SDL_SetRenderDrawColor(r,246,246,240,255);
    SDL_RenderDrawLine(r,mx-7,my,mx+7,my);SDL_RenderDrawLine(r,mx,my-7,mx,my+7);
    // settlement markers
    for(int i=0;i<settlements.count();i++){const Settlement*s=settlements.get(i);if(!s)continue;mapxy(s->x,s->y,mx,my);SDL_SetRenderDrawColor(r,250,150,50,255);SDL_Rect q{mx-3,my-3,7,7};SDL_RenderFillRect(r,&q);}
    // labels / controls
    SDL_SetRenderDrawColor(r,238,224,190,255);
    // draw5 is private to native_app; use simple title bars here
    SDL_SetRenderDrawColor(r,214,176,92,255);SDL_Rect bar{x0,y0-36,size,26};SDL_RenderDrawRect(r,&bar);
    SDL_SetRenderDrawColor(r,160,154,140,255);
    // scale guide
    SDL_Rect sc{x0+10,y0+size-20,80,6};SDL_RenderDrawRect(r,&sc);
}
