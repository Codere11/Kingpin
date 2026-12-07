#include "biomes.hpp"
#include "stones.hpp"
#include "clays.hpp"
#include <cmath>
#include <algorithm>
#include <cstdint>
static float SPAWN_X=0,SPAWN_Y=0;
static const float R1=165000.f,R2=495000.f,R3=990000.f,OUT=180000.f;
enum {TUNDRA,STEPPE,TAIGA,PRAIRIE,WOODLAND,MARSH,DESERT,SAVANNA,JUNGLE,BARREN,TROPICS,FLOWER,BLACK,BLAST,COLORFUL,STONE,CLAY};
static const int P[17][2][3]={
{{198,208,218},{236,242,249}},{{112,132,76},{170,184,112}},{{186,198,210},{224,232,242}},
{{126,134,68},{188,184,104}},{{74,112,56},{136,166,86}},{{64,90,58},{112,138,82}},
{{206,184,128},{240,224,168}},{{150,138,72},{198,184,108}},{{44,90,52},{96,152,72}},
{{88,88,86},{142,142,138}},{{46,104,64},{98,156,82}},{{92,116,68},{164,176,98}},
{{18,18,20},{46,44,48}},{{132,54,34},{210,112,62}},
{{78,124,84},{166,198,126}},
{{120,114,104},{174,166,150}},
{{150,120,96},{198,168,142}}};
static uint32_t H(int64_t x,int64_t y,int64_t s){uint64_t h=(uint64_t)x*374761393ULL+(uint64_t)y*668265263ULL+(uint64_t)s*1013904223ULL;h=(h^(h>>13))*1274126177ULL;h^=h>>16;return (uint32_t)(h&0xFFFFFFULL);}
static float N(float x,float y,int64_t s){int64_t x0=(int64_t)std::floor(x),y0=(int64_t)std::floor(y);float xf=x-x0,yf=y-y0,u=xf*xf*(3-2*xf),v=yf*yf*(3-2*yf);float a=H(x0,y0,s)/16777216.f,b=H(x0+1,y0,s)/16777216.f,c=H(x0,y0+1,s)/16777216.f,d=H(x0+1,y0+1,s)/16777216.f;float t=a+(b-a)*u,bo=c+(d-c)*u;return t+(bo-t)*v;}
static float F(float x,float y,int64_t s,int o){float t=0,a=1,f=1,n=0;for(int i=0;i<o;i++){t+=a*N(x*f,y*f,s+i*131);n+=a;a*=.5f;f*=2;}return t/n;}
static float SS(float a,float b,float x){float t=std::clamp((x-a)/(b-a),0.f,1.f);return t*t*(3-2*t);}
static float coast_shape(float y,int seed){return (F(0,y*.008f,seed+77,3)-.5f)*300.f;}
static float coast_at(float y,int seed,float edge,float ay){return edge+(coast_shape(y,seed)-coast_shape(ay,seed));}
static float temp_raw(float x,float y,int s){float t=F(x*.0000031f,y*.0000031f,s+71,3);return std::clamp((t-.5f)*2.15f+.5f,0.f,1.f);}
static float hum_raw(float x,float y,int s){float h=F(x*.0000037f+1731.f,y*.0000037f-921.f,s+29,2);return std::clamp((h-.5f)*1.9f+.5f,0.f,1.f);}
static void first_ring(float x,float y,float &t,float &h);
// Biome regions are intentionally large: a biome persists for at least
// 300 x 100 world tiles before the climate is resampled.
static const float BX=600.0f*32.0f, BY=200.0f*32.0f;
static void biome_climate(float x,float y,int s,float&t,float&h,float&qx,float&qy){
    // Wavy, low-frequency cell edges.  The cells are still large, but their
    // borders are not ruler-straight.
    float wx=(F(x*.000007f,y*.000007f,s+717,2)-.5f)*BX*.72f
             +std::sin(y*.000025f+x*.000004f)*BX*.18f;
    float wy=(F(x*.000008f,y*.000008f,s+919,2)-.5f)*BY*.72f
             +std::sin(x*.000027f-y*.000005f)*BY*.18f;
    qx=std::floor((x-SPAWN_X+wx)/BX)*BX+SPAWN_X+BX*.5f;
    qy=std::floor((y-SPAWN_Y+wy)/BY)*BY+SPAWN_Y+BY*.5f;
    t=temp_raw(qx,qy,s);h=hum_raw(qx,qy,s);first_ring(qx,qy,t,h);
}

static void first_ring(float x,float y,float &t,float &h){float d=std::hypot(x-SPAWN_X,y-SPAWN_Y);if(d>=R1)return;
    // The first ring always contains all three opening biomes: snow, regular
    // forest and desert.  Wavy, shifted bands keep the pattern from looking
    // like a ruler while cycling 0,1,2,0... so all three are guaranteed.
    float warp=12000.f*std::sin(x*.000017f+y*.000011f)+4500.f*std::sin(y*.000031f-x*.000007f);
    int base=(int)std::floor((y-SPAWN_Y+warp)/(R1*.5f));
    int shift=(int)(F(x*.000019f,y*.000013f,93211,2)*3.0f)%3;
    int band=base+shift; band%=3; if(band<0)band+=3;
    static const float tt[3]={.20f,.55f,1.00f},hh[3]={.20f,.65f,.20f};
    float edge=std::clamp((d-R1*.88f)/(R1*.12f),0.f,1.f);float w=1.f-edge*edge*(3-2*edge);
    t=t*(1-w)+tt[band]*w;h=h*(1-w)+hh[band]*w;}
static uint32_t outer_hash(float x,float y,int64_t seed){float w=F(x*.000018f,y*.000018f,71113+seed,2);int64_t gx=(int64_t)std::floor((x+(w-.5f)*60000.f)/OUT),gy=(int64_t)std::floor((y+(w-.5f)*60000.f)/OUT);uint32_t h=(uint32_t)((gx*73856093)^(gy*19349663)^((uint32_t)seed*2654435761u)^(71113u*2654435761u));h=(h^(h>>13))*1274126177u;h^=h>>16;return h;}
static int outer_cat(float x,float y,int64_t seed){return (int)((outer_hash(x,y,seed)>>24)&3);}
static int outer_old(float x,float y,int64_t seed){return (int)((outer_hash(x,y,seed)>>16)&3);}
static bool barren_at(float x,float y,int s){float d=std::hypot(x-SPAWN_X,y-SPAWN_Y);if(d<R1||d>=R3)return false;int cat=outer_cat(x,y,s);if(d<R2)return cat==0;if(cat==3)return outer_old(x,y,s)==0;return false;}
static bool tropics_at(float x,float y,int s){float d=std::hypot(x-SPAWN_X,y-SPAWN_Y);if(d<R1||d>=R3)return false;int cat=outer_cat(x,y,s);if(d<R2)return cat==1;if(cat==3)return outer_old(x,y,s)==1;return false;}
static bool flower_at(float x,float y,int s){float d=std::hypot(x-SPAWN_X,y-SPAWN_Y);if(d<R1||d>=R3)return false;int cat=outer_cat(x,y,s);if(d<R2)return cat==2;if(cat==3)return outer_old(x,y,s)==2;return false;}
static bool blast_at(float x,float y,int s){float d=std::hypot(x-SPAWN_X,y-SPAWN_Y);if(d<R2||d>=R3)return false;float n=F(x*.000013f,y*.000013f,s+6199,3)+F(x*.000031f,y*.000031f,s+211,2)*.28f;return n>.56f;}
static bool colorful_at(float x,float y,int s){float d=std::hypot(x-SPAWN_X,y-SPAWN_Y);if(d<R3)return false;return true;}
static bool stone_at(float x,float y,int s){float d=std::hypot(x-SPAWN_X,y-SPAWN_Y);if(d<R3)return false;float n=F(x*.000009f,y*.000009f,s+4811,3);return n>.54f;}
static bool clay_at(float x,float y,int s){float d=std::hypot(x-SPAWN_X,y-SPAWN_Y);if(d<R3)return false;float n=F(x*.000012f,y*.000012f,s+9137,3);return n>.52f;}
static bool black_at(float x,float y,int s){float d=std::hypot(x-SPAWN_X,y-SPAWN_Y);if(d<R2||d>=R3)return false;return outer_cat(x,y,s)!=3;}
static int biome_id(float x,float y,int s){if(barren_at(x,y,s))return BARREN;if(tropics_at(x,y,s))return TROPICS;if(flower_at(x,y,s))return FLOWER;if(blast_at(x,y,s))return BLAST;if(stone_at(x,y,s))return STONE;if(clay_at(x,y,s))return CLAY;if(colorful_at(x,y,s))return COLORFUL;if(black_at(x,y,s))return BLACK;float t,h,qx,qy;biome_climate(x,y,s,t,h,qx,qy);int ti=(int)std::min(2.0f,t*2.f),hi=(int)std::min(2.0f,h*2.f);static const int G[3][3]={{TUNDRA,STEPPE,TAIGA},{PRAIRIE,WOODLAND,MARSH},{DESERT,SAVANNA,JUNGLE}};return G[ti][hi];}
void bp_biome_rgb(int biome,uint8_t*rgb){if(biome<0||biome>16){rgb[0]=202;rgb[1]=178;rgb[2]=130;return;}for(int k=0;k<3;k++)rgb[k]=(P[biome][0][k]*.72f+P[biome][1][k]*.28f);}
void bp_set_spawn(float x,float y){SPAWN_X=x;SPAWN_Y=y;}
float bp_coast_at(float y,int seed,float edge,float anchor_y){return coast_at(y,seed,edge,anchor_y);}
void bp_ground_sample(float wx,float wy,int seed,float edge,float ay,float ash,GroundSample*o){
    (void)ash; for(int i=0;i<5;i++)o->weights[i]=0;
    float c=coast_at(wy,seed,edge,ay);
    if(wx>c){o->weights[4]=1;o->biome=-1;o->rgb[0]=255;o->rgb[1]=255;o->rgb[2]=255;return;}
    if(wx>c-110.f){o->weights[1]=1;o->biome=-2;o->rgb[0]=255;o->rgb[1]=255;o->rgb[2]=255;return;}
    int b=biome_id(wx,wy,seed); o->biome=b;
    float t,h,qx,qy;biome_climate(wx,wy,seed,t,h,qx,qy);
    (void)qx;(void)qy;
    float snow=SS(.34f,.22f,t);
    float sand=SS(.60f,.72f,t)*SS(.36f,.22f,h);
    float dry=SS(.24f,.12f,h);
    float grass=std::max(0.f,1.f-snow-sand-dry);
    float sum=grass+snow+sand+dry; if(sum<.0001f) sum=1;
    o->weights[0]=grass/sum; o->weights[1]=sand/sum; o->weights[2]=snow/sum; o->weights[3]=dry/sum;
    // Continuous 3x3 palette blend for the normal climate.
    float ti=std::clamp(t*2.f,0.f,2.f), hi=std::clamp(h*2.f,0.f,2.f);
    int r0=std::min(1,(int)ti), c0=std::min(1,(int)hi); float ft=ti-r0, fh=hi-c0;
    static const int G[3][3]={ {TUNDRA,STEPPE,TAIGA},{PRAIRIE,WOODLAND,MARSH},{DESERT,SAVANNA,JUNGLE} };
    float col[3]={0,0,0};
    for(int dr=0;dr<2;dr++)for(int dc=0;dc<2;dc++){
        float w=(dr?ft:1-ft)*(dc?fh:1-fh); int id=G[r0+dr][c0+dc];
        for(int k=0;k<3;k++) col[k]+=w*(P[id][0][k]*.72f+P[id][1][k]*.28f);
    }
    // Outer regions use their own palette, still smoothly tinted.
    if(b==BARREN||b==TROPICS||b==FLOWER||b==BLACK||b==BLAST||b==COLORFUL||b==STONE||b==CLAY){
        for(int k=0;k<3;k++) col[k]=(P[b][0][k]*.72f+P[b][1][k]*.28f);
    }
    if(b==COLORFUL||b==STONE||b==CLAY){o->weights[0]=1.0f;o->weights[1]=o->weights[2]=o->weights[3]=0.0f;}
    if(b==STONE){
        // Non-mineable ground: broad mottled patches sampled from the same
        // twenty stone palettes as the clumps.
        int64_t gx=(int64_t)std::floor(wx/256.0f),gy=(int64_t)std::floor(wy/256.0f);
        uint32_t h=H(gx,gy,seed+0x5704E);int si=(int)(h%20u);
        const StoneDef &sd=STONE_DEFS[si];
        float tint=0.88f+((h>>8)&31)/31.0f*0.18f;
        for(int k=0;k<3;k++) col[k]=std::clamp(sd.base[k]*tint,0.0f,255.0f);
    }
    if(b==CLAY){
        int64_t gx=(int64_t)std::floor(wx/256.0f),gy=(int64_t)std::floor(wy/256.0f);
        uint32_t h=H(gx,gy,seed+0xC1A7);int si=(int)(h%20u);
        const ClayDef &cd=CLAY_DEFS[si];
        float tint=0.90f+((h>>8)&31)/31.0f*0.16f;
        for(int k=0;k<3;k++) col[k]=std::clamp(cd.base[k]*tint,0.0f,255.0f);
    }
    for(int k=0;k<3;k++) o->rgb[k]=(uint8_t)std::clamp((int)col[k],0,255);
}
