// BlockProject native terrain authority: coastline, biomes and materials.
#include "terrain.hpp"
#include <cmath>
#include <algorithm>
#include <cstdint>

static uint32_t thash(int64_t ix, int64_t iy, int64_t seed) {
    uint64_t h = (uint64_t)ix * 374761393ULL;
    h += (uint64_t)iy * 668265263ULL;
    h += (uint64_t)seed * 1013904223ULL;
    h = (h ^ (h >> 13)) * 1274126177ULL;
    h ^= h >> 16;
    return (uint32_t)(h & 0xFFFFFFULL);
}
static float tnoise(float x, float y, int64_t seed) {
    int64_t x0=(int64_t)std::floor(x), y0=(int64_t)std::floor(y);
    float xf=x-x0, yf=y-y0, u=xf*xf*(3-2*xf), v=yf*yf*(3-2*yf);
    float a=thash(x0,y0,seed)/16777216.0f, b=thash(x0+1,y0,seed)/16777216.0f;
    float c=thash(x0,y0+1,seed)/16777216.0f, d=thash(x0+1,y0+1,seed)/16777216.0f;
    float t=a+(b-a)*u, bo=c+(d-c)*u;
    return t+(bo-t)*v;
}
static float tfbm(float x,float y,int64_t seed,int oct) {
    float total=0, amp=1, freq=1, norm=0;
    for(int i=0;i<oct;i++){total+=amp*tnoise(x*freq,y*freq,seed+i*131);norm+=amp;amp*=0.5f;freq*=2;}
    return total/norm;
}
static float coast_shape(float y,int seed) {
    return (tfbm(0.0f,y*0.008f,seed+77,3)-0.5f)*300.0f;
}
float bp_coast_at(float y,int seed,float edge,float anchor_y,float anchor_shape) {
    return edge + (coast_shape(y,seed)-coast_shape(anchor_y,seed));
}
uint8_t bp_material(float wx,float wy,int seed,float edge,float anchor_y,float anchor_shape) {
    float c=bp_coast_at(wy,seed,edge,anchor_y,anchor_shape);
    if (wx > c) return BP_OCEAN;
    if (wx > c - 110.0f) return BP_SAND;
    float t=tfbm(wx*0.0000031f,wy*0.0000031f,seed+71,3);
    t=std::clamp((t-0.5f)*2.15f+0.5f,0.0f,1.0f);
    float h=tfbm(wx*0.0000037f+1731.0f,wy*0.0000037f-921.0f,seed+29,2);
    h=std::clamp((h-0.5f)*1.9f+0.5f,0.0f,1.0f);
    if (t < 0.32f) return BP_SNOW;
    if (t > 0.62f && h < 0.34f) return BP_SAND;
    if (h < 0.24f) return BP_DRY;
    return BP_GRASS;
}
void bp_fill_materials(uint8_t *out,int tx0,int ty0,int w,int h,float cell,
                       int seed,float edge,float anchor_y,float anchor_shape) {
    for(int y=0;y<h;y++) for(int x=0;x<w;x++) {
        float wx=(tx0+x+0.5f)*cell, wy=(ty0+y+0.5f)*cell;
        out[y*w+x]=bp_material(wx,wy,seed,edge,anchor_y,anchor_shape);
    }
}

// 3x3 climate grid from SettleWest biomes.py (post-palette rich values).
static const int BIOME_DARK[3][3][3] = {
 {{198,208,218},{132,138,128},{186,198,210}},
 {{126,134,68},{74,112,56},{64,90,58}},
 {{206,184,128},{150,138,72},{44,90,52}},
};
static const int BIOME_LITE[3][3][3] = {
 {{236,242,249},{184,186,174},{224,232,242}},
 {{188,184,104},{136,166,86},{112,138,82}},
 {{240,224,168},{198,184,108},{96,152,72}},
};
void bp_biome_color(float wx,float wy,int seed,uint8_t *rgb) {
    float t=tfbm(wx*0.0000031f,wy*0.0000031f,seed+71,3);
    t=std::clamp((t-0.5f)*2.15f+0.5f,0.0f,1.0f);
    float h=tfbm(wx*0.0000037f+1731.0f,wy*0.0000037f-921.0f,seed+29,2);
    h=std::clamp((h-0.5f)*1.9f+0.5f,0.0f,1.0f);
    float ti=std::clamp(t*2.0f,0.0f,2.0f), hi=std::clamp(h*2.0f,0.0f,2.0f);
    int r0=std::min(1,(int)ti), c0=std::min(1,(int)hi);
    float ft=ti-r0, fh=hi-c0;
    float out[3]={0,0,0};
    for(int dr=0;dr<2;dr++)for(int dc=0;dc<2;dc++){
        float w=(dr?ft:1-ft)*(dc?fh:1-fh);
        for(int k=0;k<3;k++) out[k]+=w*BIOME_DARK[r0+dr][c0+dc][k];
    }
    // highlight blend adds the same climate's lite tone slightly
    for(int k=0;k<3;k++){
        float lit=0;
        for(int dr=0;dr<2;dr++)for(int dc=0;dc<2;dc++){
            float w=(dr?ft:1-ft)*(dc?fh:1-fh);
            lit+=w*BIOME_LITE[r0+dr][c0+dc][k];
        }
        out[k]=out[k]*0.72f+lit*0.28f;
        rgb[k]=(uint8_t)std::clamp((int)out[k],0,255);
    }
}

static float smoothstepf(float a,float b,float x){float t=std::clamp((x-a)/(b-a),0.0f,1.0f);return t*t*(3-2*t);}
void bp_biome_weights(float wx,float wy,int seed,float *w){
    // order: grass, sand, snow, dry, ocean
    for(int i=0;i<5;i++) w[i]=0.0f;
    float c=bp_coast_at(wy,seed,0,0,0);
    if(wx>c){w[4]=1.0f;return;}
    if(wx>c-110.0f){w[1]=1.0f;return;}
    float t=tfbm(wx*0.0000031f,wy*0.0000031f,seed+71,3);
    t=std::clamp((t-0.5f)*2.15f+0.5f,0.0f,1.0f);
    float h=tfbm(wx*0.0000037f+1731.0f,wy*0.0000037f-921.0f,seed+29,2);
    h=std::clamp((h-0.5f)*1.9f+0.5f,0.0f,1.0f);
    float snow=smoothstepf(0.34f,0.22f,t);
    float sand=smoothstepf(0.60f,0.72f,t)*smoothstepf(0.36f,0.22f,h);
    float dry=smoothstepf(0.24f,0.12f,h);
    float grass=std::max(0.0f,1.0f-snow-sand-dry);
    w[0]=grass; w[1]=sand; w[2]=snow; w[3]=dry;
    float sum=w[0]+w[1]+w[2]+w[3]; if(sum>0.0001f) for(int i=0;i<4;i++) w[i]/=sum;
}
