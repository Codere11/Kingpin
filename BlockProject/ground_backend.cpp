#include "fov.hpp"
#include "ground_backend.hpp"
#include "biomes.hpp"
#include <cmath>
#include <algorithm>
#include <vector>
#include <cstdint>

// Ground rendering.
//   * The map is static, so every tile's sample (biome + tint) is cached
//     (biomes.cpp: bp_tile_info) and shared with plants and trees.
//   * Quads are batched per texture layer: one SDL_RenderGeometry call per
//     layer instead of one per tile.
//   * Three LOD rings: full-resolution 1-block tiles inside `range`, 16-block
//     chunks out to `far_range`, then 64-block chunks out to the horizon,
//     fogged into the sky colour so the ground reaches the horizon with no
//     hard cut-off (things standing past the ground edge used to look like
//     they were floating in the sky until you walked close enough for the
//     ground under them to be drawn).
namespace {
static inline uint32_t tile_sample(int tx, int ty, int seed){
    TileInfo t = bp_tile_info(tx, ty, seed);
    return ((uint32_t)(uint8_t)(t.biome + 2) << 24) |
           ((uint32_t)t.r << 16) | ((uint32_t)t.g << 8) | t.b;
}
static inline int layer_of(int biome){ return biome >= 0 ? biome : (biome == -1 ? 18 : 17); }
static const int HORIZON_TILES = 1400;      // 1.4 km: fogged into the sky
static const int HORIZON_CHUNK = 64;        // tiles per far-chunk
}

void bp_draw_ground(SDL_Renderer*r,const TerrainWorld&w,const BlockAtlas&a,
                    float px,float py,float yaw,float pitch,float eye_z,
                    int vw,int vh,int range,int far_range,
                    int skyR,int skyG,int skyB,float roll)
{
    const int seed = w.seed();
    float cyw=std::cos(yaw), syw=std::sin(yaw), cp=std::cos(pitch), sp=std::sin(pitch);
    float fx=cyw*cp, fy=syw*cp, fz=sp;
    float rx=-syw, ry=cyw;
    float ux=-sp*cyw, uy=-sp*syw, uz=cp;
    float rc=std::cos(roll), rs=std::sin(roll);
    float focal = vw * .5f / fov_tan();

    static std::vector<SDL_Vertex> verts[19];
    static std::vector<int> inds[19];
    for (int i = 0; i < 19; i++) { verts[i].clear(); inds[i].clear(); }

    auto proj=[&](float wx,float wy,float&sx,float&sy)->bool{
        float dx=wx-px, dy=wy-py, dz=-eye_z;
        float cz=fx*dx+fy*dy+fz*dz;
        if(cz<0.2f)return false;
        float xx=rx*dx+ry*dy, yy=ux*dx+uy*dy+uz*dz;
        if(roll!=0.0f){float nx=xx*rc+yy*rs;float ny=-xx*rs+yy*rc;xx=nx;yy=ny;}
        sx=vw*.5f+focal*xx/cz;
        sy=vh*.5f-focal*yy/cz;
        return true;
    };
    auto offscreen=[&](float x0,float y0,float x1,float y1,float x2,float y2,float x3,float y3)->bool{
        return (x0<0&&x1<0&&x2<0&&x3<0)||(x0>vw&&x1>vw&&x2>vw&&x3>vw)||
               (y0<0&&y1<0&&y2<0&&y3<0)||(y0>vh&&y1>vh&&y2>vh&&y3>vh);
    };
    auto push=[&](int layer,
                  float x0,float y0,float x1,float y1,float x2,float y2,float x3,float y3,
                  float u0,float v0,float u1,float v1,uint32_t val,float fog){
        if(!a.layer[layer])return;
        float cr=(float)((val>>16)&255), cg=(float)((val>>8)&255), cb=(float)(val&255);
        if(fog>0.0f){
            cr+=(skyR-cr)*fog; cg+=(skyG-cg)*fog; cb+=(skyB-cb)*fog;
        }
        SDL_Color col{(Uint8)std::clamp((int)cr,0,255),(Uint8)std::clamp((int)cg,0,255),(Uint8)std::clamp((int)cb,0,255),255};
        int b=(int)verts[layer].size();
        SDL_Vertex v; v.color=col;
        v.position={x0,y0}; v.tex_coord={u0,v0}; verts[layer].push_back(v);
        v.position={x1,y1}; v.tex_coord={u1,v0}; verts[layer].push_back(v);
        v.position={x2,y2}; v.tex_coord={u1,v1}; verts[layer].push_back(v);
        v.position={x3,y3}; v.tex_coord={u0,v1}; verts[layer].push_back(v);
        inds[layer].push_back(b); inds[layer].push_back(b+1); inds[layer].push_back(b+2);
        inds[layer].push_back(b); inds[layer].push_back(b+2); inds[layer].push_back(b+3);
    };

    int center_tx=(int)std::floor(px/32.f), center_ty=(int)std::floor(py/32.f);
    float near_lo_x=(float)(center_tx-range)*32.f, near_hi_x=(float)(center_tx+range+1)*32.f;
    float near_lo_y=(float)(center_ty-range)*32.f, near_hi_y=(float)(center_ty+range+1)*32.f;
    float farw=far_range*32.f;
    float far_lo_x=px-farw, far_hi_x=px+farw, far_lo_y=py-farw, far_hi_y=py+farw;
    float fogNear=800.f, fogFar=5000.f;   // 25 m .. 156 m (soft haze, horizon melts into the sky)

    // HORIZON RING: 64-block chunks from the far edge out to HORIZON_TILES,
    // fogged into the sky so ground and sky meet without a visible edge.
    {
        const int chunk=HORIZON_CHUNK;
        float cs=chunk*32.f;
        int c0x=(int)std::floor((px-fogFar)/cs), c1x=(int)std::floor((px+fogFar)/cs);
        int c0y=(int)std::floor((py-fogFar)/cs), c1y=(int)std::floor((py+fogFar)/cs);
        for(int cy=c0y;cy<=c1y;cy++)for(int cx=c0x;cx<=c1x;cx++){
            float wx0=cx*cs, wy0=cy*cs, wx1=wx0+cs, wy1=wy0+cs;
            if(wx1>far_lo_x&&wx0<far_hi_x&&wy1>far_lo_y&&wy0<far_hi_y)continue;
            float mcx=(wx0+wx1)*.5f, mcy=(wy0+wy1)*.5f;
            float dist=std::hypot(mcx-px,mcy-py);
            if(dist>fogFar)continue;
            float sx0,sy0,sx1,sy1,sx2,sy2,sx3,sy3;
            if(!proj(wx0,wy0,sx0,sy0)||!proj(wx1,wy0,sx1,sy1)||!proj(wx1,wy1,sx2,sy2)||!proj(wx0,wy1,sx3,sy3))continue;
            if(offscreen(sx0,sy0,sx1,sy1,sx2,sy2,sx3,sy3))continue;
            uint32_t val=tile_sample(cx*chunk+chunk/2, cy*chunk+chunk/2, seed);
            int layer=layer_of((int)(val>>24)-2);
            float fog=std::clamp((dist-fogNear)/(fogFar-fogNear),0.0f,1.0f);
            fog=fog*fog*(3.0f-2.0f*fog);
            push(layer,sx0,sy0,sx1,sy1,sx2,sy2,sx3,sy3,0,0,1,1,val,fog);
        }
    }
    // MID: 16-block chunks from `range` out to far_range.
    if(far_range>range){
        const int chunk=16;
        float cs=chunk*32.f;
        int c0x=(int)std::floor((px-farw)/cs), c1x=(int)std::floor((px+farw)/cs);
        int c0y=(int)std::floor((py-farw)/cs), c1y=(int)std::floor((py+farw)/cs);
        for(int cy=c0y;cy<=c1y;cy++)for(int cx=c0x;cx<=c1x;cx++){
            float wx0=cx*cs, wy0=cy*cs, wx1=wx0+cs, wy1=wy0+cs;
            // Skip a chunk only when the near tiles cover it COMPLETELY: the
            // near square is block-aligned, not 16-block aligned, so a partial
            // overlap used to leave a strip of missing ground between the two
            // rings (the "ground split from itself" hole).
            if(wx0>=near_lo_x&&wx1<=near_hi_x&&wy0>=near_lo_y&&wy1<=near_hi_y)continue;
            float sx0,sy0,sx1,sy1,sx2,sy2,sx3,sy3;
            if(!proj(wx0,wy0,sx0,sy0)||!proj(wx1,wy0,sx1,sy1)||!proj(wx1,wy1,sx2,sy2)||!proj(wx0,wy1,sx3,sy3))continue;
            if(offscreen(sx0,sy0,sx1,sy1,sx2,sy2,sx3,sy3))continue;
            uint32_t val=tile_sample(cx*chunk+chunk/2, cy*chunk+chunk/2, seed);
            int layer=layer_of((int)(val>>24)-2);
            float mcx=(wx0+wx1)*.5f, mcy=(wy0+wy1)*.5f;
            float dist=std::hypot(mcx-px,mcy-py);
            float fog=std::clamp((dist-fogNear)/(fogFar-fogNear),0.0f,1.0f);
            fog=fog*fog*(3.0f-2.0f*fog);
            push(layer,sx0,sy0,sx1,sy1,sx2,sy2,sx3,sy3,0,0,1,1,val,fog);
        }
    }
    // NEAR: full-resolution 1-block tiles.
    for(int ty=center_ty-range;ty<=center_ty+range;ty++)for(int tx=center_tx-range;tx<=center_tx+range;tx++){
        float x0=(float)tx*32.f, y0=(float)ty*32.f;
        float sx0,sy0,sx1,sy1,sx2,sy2,sx3,sy3;
        if(!proj(x0,y0,sx0,sy0)||!proj(x0+32.f,y0,sx1,sy1)||!proj(x0+32.f,y0+32.f,sx2,sy2)||!proj(x0,y0+32.f,sx3,sy3))continue;
        if(offscreen(sx0,sy0,sx1,sy1,sx2,sy2,sx3,sy3))continue;
        uint32_t val=tile_sample(tx,ty,seed);
        int layer=layer_of((int)(val>>24)-2);
        push(layer,sx0,sy0,sx1,sy1,sx2,sy2,sx3,sy3,
             (tx&15)/16.f,(ty&15)/16.f,((tx&15)+1)/16.f,((ty&15)+1)/16.f,val,0.0f);
    }
    for(int l=0;l<19;l++) if(!verts[l].empty())
        SDL_RenderGeometry(r,a.layer[l],verts[l].data(),(int)verts[l].size(),inds[l].data(),(int)inds[l].size());
}
