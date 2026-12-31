#include "biomes.hpp"
#include "fov.hpp"
float g_fov_tan = 0.80978403f;   // tan(39 deg): normal camera half-FOV
#include "stones.hpp"
#include "clays.hpp"
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <unordered_map>
static float SPAWN_X=0,SPAWN_Y=0;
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

// ============================================================================
// COAST: one organic continent in a 50 km square sea.
//   A plain distance-to-border would be a box.  Instead the land is the
//   positive side of a noise field and the field is turned into a real
//   distance by dividing by its gradient (only near the waterline, where the
//   exact distance matters for the beach band and clamping).
// ============================================================================
static const float WORLD_HALF=BP_WORLD_HALF;
static const float WORLD_SCALE=BP_WORLD_SCALE;
static const float OLD_WORLD_HALF=WORLD_HALF*WORLD_SCALE;
static float coast_field_old(float ox,float oy,int s){
    float dx=OLD_WORLD_HALF-std::fabs(ox), dy=OLD_WORLD_HALF-std::fabs(oy);
    float box=std::min(dx,dy);                       // 0 at the map border
    // Deep water at the border (wall), then a lobed continent shape, bays and
    // peninsulas, and a ragged shore, so every seed has its own outline.
    float wall=std::max(0.f,90000.f-box)*4.f;
    float big=(F(ox*.0000021f,oy*.0000021f,s+911,3)-.5f)*440000.f;      // lobes ~15 km
    float mid=(F(ox*.0000071f+31.f,oy*.0000071f-67.f,s+733,3)-.5f)*170000.f; // bays ~4.4 km
    float sm=(F(ox*.000031f-13.f,oy*.000031f+57.f,s+517,2)-.5f)*30000.f;     // crags ~1 km
    float xs=(F(ox*.00013f+7.f,oy*.00013f-3.f,s+313,2)-.5f)*6000.f;          // pebbles ~240 m
    return box-105000.f+big+mid+sm+xs-wall;
}
static float coast_field(float x,float y,int s){
    // Keep the exact same landmass shape/seed identity, linearly shrunk by
    // BP_WORLD_SCALE while returning distances in the new world's units.
    return coast_field_old(x*WORLD_SCALE,y*WORLD_SCALE,s)/WORLD_SCALE;
}
float bp_shore_dist(float x,float y,int seed){
    float f=coast_field(x,y,seed);
    if(std::fabs(f)<90000.f/WORLD_SCALE){
        const float e=16.0f/WORLD_SCALE;
        float gx=(coast_field(x+e,y,seed)-f)/e;
        float gy=(coast_field(x,y+e,seed)-f)/e;
        float g=std::sqrt(gx*gx+gy*gy);
        if(g>1e-3f)return f/g;
    }
    return f;
}
bool bp_is_water(float x,float y,int seed){return bp_shore_dist(x,y,seed)<=0.f;}
static void shore_grad(float x,float y,int seed,float&gx,float&gy){
    const float e=24.f;
    gx=bp_shore_dist(x+e,y,seed)-bp_shore_dist(x-e,y,seed);
    gy=bp_shore_dist(x,y+e,seed)-bp_shore_dist(x,y-e,seed);
}
void bp_clamp_inland(float &x,float &y,int seed,float margin){
    for(int it=0;it<6;it++){
        float d=bp_shore_dist(x,y,seed);
        if(d>=margin)return;
        float gx,gy;shore_grad(x,y,seed,gx,gy);
        float g=std::sqrt(gx*gx+gy*gy);
        if(g<1e-6f){gx=2.f*x;gy=2.f*y;g=std::sqrt(gx*gx+gy*gy);if(g<1e-6f){gx=1;gy=0;g=1;}}
        float scale=(margin-d+8.f)/g;
        float stepx=gx*scale, stepy=gy*scale;
        float step=std::sqrt(stepx*stepx+stepy*stepy);
        if(step>600.f){stepx*=600.f/step;stepy*=600.f/step;}
        x+=stepx;y+=stepy;
    }
}
// A landing on a real shore near mid-latitude (y ~ 0), with land behind it.
void bp_spawn_point(int seed,float &sx,float &sy){
    const float STEP=8000.0f/WORLD_SCALE;
    for(float dy=0.f;dy<=320000.f/WORLD_SCALE;dy+=STEP){
        for(int sgn=1;sgn>=-1;sgn-=2){
            float y=dy*sgn;
            float prev=bp_shore_dist(-WORLD_HALF+1.f,y,seed);
            for(float x=-WORLD_HALF+STEP;x<WORLD_HALF;x+=STEP){
                float d=bp_shore_dist(x,y,seed);
                if(d>0.f&&prev<=0.f){
                    float a=x-STEP,b=x;
                    for(int it=0;it<22;it++){float m=.5f*(a+b);if(bp_shore_dist(m,y,seed)>0.f)b=m;else a=m;}
                    float ix=b;
                    for(int it=0;it<60&&bp_shore_dist(ix,y,seed)<160.f;it++)ix+=40.f;
                    if(bp_shore_dist(ix,y,seed)<150.f){prev=d;continue;}
                    GroundSample g;bp_ground_sample(ix,y,seed,0,0,0,&g);
                    if(g.biome<0||g.biome==STONE||g.biome==CLAY){prev=d;continue;}
                    if(bp_shore_dist(ix,y-40000.f/WORLD_SCALE,seed)<0.f){prev=d;continue;}
                    if(bp_shore_dist(ix,y+40000.f/WORLD_SCALE,seed)<0.f){prev=d;continue;}
                    // Must be on the MAIN landmass, not an offshore islet: a
                    // straight walk from the landing towards the island centre
                    // has to stay on land for a long way.
                    {
                        float ddx=-ix,ddy=-y,dl=std::sqrt(ddx*ddx+ddy*ddy);
                        bool mainland=true;
                        if(dl>1.0f){
                            ddx/=dl;ddy/=dl;
                            for(float t=2000.0f/WORLD_SCALE;t<=300000.0f/WORLD_SCALE;t+=2000.0f/WORLD_SCALE){
                                if(bp_shore_dist(ix+ddx*t,y+ddy*t,seed)<=0.0f){mainland=false;break;}
                            }
                        }
                        if(!mainland){prev=d;continue;}
                    }
                    sx=ix;sy=y;return;
                }
                prev=d;
            }
        }
    }
    sx=0.f;sy=0.f;
}
void bp_ship_anchor(int seed,float &x,float &y){
    float sx,sy;bp_spawn_point(seed,sx,sy);
    float gx,gy;shore_grad(sx,sy,seed,gx,gy);
    float g=std::sqrt(gx*gx+gy*gy);
    if(g<1e-6f){x=sx;y=sy;return;}
    float ux=-gx/g,uy=-gy/g;                    // outward, toward the sea
    float t=120.f;
    for(int it=0;it<80&&bp_shore_dist(sx+ux*t,sy+uy*t,seed)>-120.f;it++)t+=40.f;
    x=sx+ux*t;y=sy+uy*t;
}
static void shore_outward(float x,float y,int seed,float&ox,float&oy){
    float gx,gy;shore_grad(x,y,seed,gx,gy);
    float g=std::sqrt(gx*gx+gy*gy);
    if(g<1e-6f){
        float dx=x,dy=y,l=std::sqrt(dx*dx+dy*dy);
        if(l<1e-3f){dx=1.0f;dy=0.0f;l=1.0f;}
        ox=dx/l;oy=dy/l;return;
    }
    ox=-gx/g;oy=-gy/g;
}
float bp_shore_tangent_angle(float x,float y,int seed){
    float ox,oy;shore_outward(x,y,seed,ox,oy);
    float tx=-oy,ty=ox;                 // parallel to shoreline
    return std::atan2(ty,tx);
}
void bp_settlement_shore_placement(float camp_x,float camp_y,int seed,
                                   float &spawn_x,float &spawn_y,
                                   float &ship_x,float &ship_y,float &ship_angle){
    float ox,oy;shore_outward(camp_x,camp_y,seed,ox,oy);
    float lx=camp_x,ly=camp_y,wx=camp_x,wy=camp_y;bool hit=false;
    for(float t=100.0f;t<=140000.0f/WORLD_SCALE;t+=100.0f){
        float x=camp_x+ox*t,y=camp_y+oy*t;
        if(bp_shore_dist(x,y,seed)<=0.0f){
            float ax=lx,ay=ly,bx=x,by=y;
            for(int it=0;it<18;it++){
                float mx=(ax+bx)*0.5f,my=(ay+by)*0.5f;
                if(bp_shore_dist(mx,my,seed)>0.0f){ax=mx;ay=my;}else{bx=mx;by=my;}
            }
            wx=ax;wy=ay;hit=true;break;
        }
        lx=x;ly=y;
    }
    if(!hit){
        float sx,sy;bp_ship_anchor(seed,sx,sy);
        wx=sx;wy=sy;
        shore_outward(wx,wy,seed,ox,oy);
    } else {
        // Slide along the shoreline to the shore point nearest the camp, so
        // the camp -> shore -> spawn -> ship line is exactly the shore normal.
        for(int it=0;it<24;it++){
            shore_outward(wx,wy,seed,ox,oy);
            float d=bp_shore_dist(wx,wy,seed);
            wx+=ox*d;wy+=oy*d;                 // back onto the waterline
            float tx=-oy,ty=ox;
            float along=(wx-camp_x)*tx+(wy-camp_y)*ty;
            if(std::fabs(along)<1.0f)break;
            float step=std::clamp(along,-6000.0f,6000.0f);
            wx-=tx*step;wy-=ty*step;
        }
        shore_outward(wx,wy,seed,ox,oy);
        float d=bp_shore_dist(wx,wy,seed);
        wx+=ox*d;wy+=oy*d;
        shore_outward(wx,wy,seed,ox,oy);
    }
    // Player spawn: dry beach in front of the camp, shore_dist ~90.
    float sx=wx,sy=wy;
    for(int it=0;it<80&&bp_shore_dist(sx,sy,seed)<90.0f;it++){sx-=ox*4.0f;sy-=oy*4.0f;}
    // Ship anchor: just offshore, far enough for the rotated hull to float.
    float ax=wx,ay=wy;
    for(int it=0;it<140&&bp_shore_dist(ax,ay,seed)>-180.0f;it++){ax+=ox*4.0f;ay+=oy*4.0f;}
    float tx=-oy,ty=ox;
    spawn_x=sx;spawn_y=sy;ship_x=ax;ship_y=ay;ship_angle=std::atan2(ty,tx);
}
void bp_set_spawn(float x,float y){SPAWN_X=x;SPAWN_Y=y;}

// ============================================================================
// BIOMES: 24 regions, roughly equally spaced over the whole map.
//   Every world seeds 24 regions on a jittered 6x4 lattice (each ~8 x 12 km);
//   the biome at any point is the biome of the nearest region centre (with a
//   small noise warp so the borders are organic, not straight Voronoi edges).
//   The 17 biome types are all used, plus 7 random repeats, shuffled.
// ============================================================================
struct RegionSeed{ float x,y; uint8_t biome; };
static RegionSeed g_reg[32];
static int g_reg_n=0;
static int g_reg_seed=-123456789;

static void build_regions(int seed){
    if(g_reg_seed==seed)return;
    g_reg_seed=seed;
    const int COLS=6, ROWS=4;
    const float SPAN=WORLD_HALF-190000.f/WORLD_SCALE;
    const float CW=2*SPAN/COLS, CH=2*SPAN/ROWS;
    uint32_t rng=(uint32_t)seed*2654435761u+0x9E3779B9u;
    auto rnd=[&]()->float{ rng=rng*1664525u+1013904223u; return (float)((rng>>8)&0xFFFFFF)/16777216.0f; };
    // 24 biome ids: all 17 once + 7 random repeats, shuffled.
    int pool[32];int np=0;
    for(int i=0;i<17;i++)pool[np++]=i;
    while(np<COLS*ROWS)pool[np++]=(int)(rnd()*16.999f);
    for(int i=np-1;i>0;i--){int j=(int)(rnd()*(float)(i+1));if(j>i)j=i;std::swap(pool[i],pool[j]);}
    int idx=0;
    for(int row=0;row<ROWS;row++){
        for(int col=0;col<COLS;col++){
            float cx=-SPAN+(col+0.5f+(row&1?0.5f:0.0f))*CW+(rnd()-0.5f)*CW*0.5f;
            float cy=-SPAN+(row+0.5f)*CH+(rnd()-0.5f)*CH*0.5f;
            // Keep the region centre ON LAND (a seed out at sea spends its
            // cell on water and leaves the land share lopsided): if the cell
            // centre is water, look around it for the nearest bit of land.
            if(bp_shore_dist(cx,cy,seed)<9000.f/WORLD_SCALE){
                float bx=cx,by=cy,bd=-1e9f;
                for(int a=0;a<24;a++){
                    float ang=a*0.2617994f;
                    for(int rr2=1;rr2<=4;rr2++){
                        float px2=cx+std::cos(ang)*rr2*CW*0.22f, py2=cy+std::sin(ang)*rr2*CH*0.22f;
                        if(std::fabs(px2)>WORLD_HALF-20000.f/WORLD_SCALE||std::fabs(py2)>WORLD_HALF-20000.f/WORLD_SCALE)continue;
                        float d=bp_shore_dist(px2,py2,seed);
                        if(d>bd){bd=d;bx=px2;by=py2;}
                        if(d>=9000.f/WORLD_SCALE)break;
                    }
                    if(bd>=9000.f/WORLD_SCALE)break;
                }
                if(bd>0.f){cx=bx;cy=by;}
            }
            g_reg[idx].x=cx; g_reg[idx].y=cy; g_reg[idx].biome=(uint8_t)pool[idx];
            idx++;
        }
    }
    g_reg_n=idx;
}
static int biome_id(float x,float y,int s){
    build_regions(s);
    // Small warp: region borders stay organic instead of ruler-straight.
    const float ws=WORLD_SCALE;
    float wx=x+(F(x*.000011f*ws+13.f,y*.000011f*ws-7.f,s+1234,2)-.5f)*(30000.f/ws);
    float wy=y+(F(x*.000013f*ws-31.f,y*.000013f*ws+17.f,s+4321,2)-.5f)*(30000.f/ws);
    int best=0;float bd=1e30f;
    for(int i=0;i<g_reg_n;i++){
        float dx=wx-g_reg[i].x, dy=wy-g_reg[i].y;
        float d=dx*dx+dy*dy;
        if(d<bd){bd=d;best=i;}
    }
    return g_reg[best].biome;
}
void bp_biome_rgb(int biome,uint8_t*rgb){if(biome<0||biome>16){rgb[0]=202;rgb[1]=178;rgb[2]=130;return;}for(int k=0;k<3;k++)rgb[k]=(P[biome][0][k]*.72f+P[biome][1][k]*.28f);}
void bp_ground_sample(float wx,float wy,int seed,float edge,float ay,float ash,GroundSample*o){
    (void)edge;(void)ay;(void)ash;
    for(int i=0;i<5;i++)o->weights[i]=0;
    float d=bp_shore_dist(wx,wy,seed);
    if(d<=0.f){o->weights[4]=1;o->biome=-1;o->rgb[0]=255;o->rgb[1]=255;o->rgb[2]=255;return;}
    if(d<BP_BEACH){o->weights[1]=1;o->biome=-2;o->rgb[0]=255;o->rgb[1]=255;o->rgb[2]=255;return;}
    int b=biome_id(wx,wy,seed); o->biome=b;
    uint8_t base[3];bp_biome_rgb(b,base);
    float n=0.92f+0.16f*F(wx*.00009f,wy*.00009f,seed+555,2);
    float col[3]={base[0]*n,base[1]*n,base[2]*n};
    if(b==STONE){
        int64_t gx=(int64_t)std::floor(wx/256.0f),gy=(int64_t)std::floor(wy/256.0f);
        uint32_t h=H(gx,gy,seed+0x5704E);int si=(int)(h%20u);
        const StoneDef &sd=STONE_DEFS[si];
        float tint=0.88f+((h>>8)&31)/31.0f*0.18f;
        for(int k=0;k<3;k++)col[k]=std::clamp(sd.base[k]*tint,0.0f,255.0f);
    }
    if(b==CLAY){
        int64_t gx=(int64_t)std::floor(wx/256.0f),gy=(int64_t)std::floor(wy/256.0f);
        uint32_t h=H(gx,gy,seed+0xC1A7);int si=(int)(h%20u);
        const ClayDef &cd=CLAY_DEFS[si];
        float tint=0.90f+((h>>8)&31)/31.0f*0.16f;
        for(int k=0;k<3;k++)col[k]=std::clamp(cd.base[k]*tint,0.0f,255.0f);
    }
    for(int k=0;k<3;k++)o->rgb[k]=(uint8_t)std::clamp((int)col[k],0,255);
    // Snow cover for the cold biomes (trees/plants ask weights[2]).
    bool snowy=(b==0||b==2||b==12);
    o->weights[2]=snowy?1.0f:0.0f;
    o->weights[0]=snowy?0.0f:1.0f;
}

// --- cached per-tile sample (the map is static) -----------------------------
static std::unordered_map<uint64_t,uint32_t> g_tiles;
TileInfo bp_tile_info(int tx,int ty,int seed){
    uint64_t k=((uint64_t)(uint32_t)tx<<32)|(uint32_t)ty;
    auto it=g_tiles.find(k);
    uint32_t v;
    if(it==g_tiles.end()){
        GroundSample gs;bp_ground_sample((float)tx*32.f+16.f,(float)ty*32.f+16.f,seed,0,0,0,&gs);
        v=((uint32_t)(uint8_t)(gs.biome+2)<<24)|((uint32_t)gs.rgb[0]<<16)|((uint32_t)gs.rgb[1]<<8)|gs.rgb[2];
        if(gs.weights[2]>0.5f)v|=0x20000000u;
        if(g_tiles.size()>1200000u)g_tiles.clear();
        g_tiles.emplace(k,v);
    } else v=it->second;
    TileInfo t;
    t.biome=(int8_t)((int)((v>>24)&0x1F)-2);
    t.r=(uint8_t)((v>>16)&255);t.g=(uint8_t)((v>>8)&255);t.b=(uint8_t)(v&255);
    t.snow=(uint8_t)((v>>29)&1);
    return t;
}
