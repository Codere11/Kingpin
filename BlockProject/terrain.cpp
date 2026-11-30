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
