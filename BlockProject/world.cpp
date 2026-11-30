#include "world.hpp"
#include <cmath>
#include <algorithm>
#include <cstdint>
static uint32_t H(int64_t x,int64_t y,int64_t s){uint64_t h=(uint64_t)x*374761393ULL+(uint64_t)y*668265263ULL+(uint64_t)s*1013904223ULL;h=(h^(h>>13))*1274126177ULL;h^=h>>16;return (uint32_t)(h&0xFFFFFFULL);}
static float N(float x,float y,int64_t s){int64_t x0=(int64_t)std::floor(x),y0=(int64_t)std::floor(y);float xf=x-x0,yf=y-y0,u=xf*xf*(3-2*xf),v=yf*yf*(3-2*yf);float a=H(x0,y0,s)/16777216.f,b=H(x0+1,y0,s)/16777216.f,c=H(x0,y0+1,s)/16777216.f,d=H(x0+1,y0+1,s)/16777216.f;float t=a+(b-a)*u,bo=c+(d-c)*u;return t+(bo-t)*v;}
static float F(float x,float y,int64_t s,int o){float t=0,a=1,f=1,n=0;for(int i=0;i<o;i++){t+=a*N(x*f,y*f,s+i*131);n+=a;a*=.5f;f*=2;}return t/n;}
static float SS(float a,float b,float x){float t=std::clamp((x-a)/(b-a),0.f,1.f);return t*t*(3-2*t);}
static const int DARK[3][3][3]={{{198,208,218},{132,138,128},{186,198,210}},{{126,134,68},{74,112,56},{64,90,58}},{{206,184,128},{150,138,72},{44,90,52}}};
static const int LITE[3][3][3]={{{236,242,249},{184,186,174},{224,232,242}},{{188,184,104},{136,166,86},{112,138,82}},{{240,224,168},{198,184,108},{96,152,72}}};
TerrainWorld::TerrainWorld(int seed,float e,float ay,float ash):seed_(seed),edge_(e),anchor_y_(ay),anchor_shape_(ash){}
float TerrainWorld::coast_at(float y) const { return edge_ + ((F(0,y*.008f,seed_+77,3)-.5f)*300.f - anchor_shape_); }
float TerrainWorld::temperature(float x,float y) const {float t=F(x*.0000031f,y*.0000031f,seed_+71,3);return std::clamp((t-.5f)*2.15f+.5f,0.f,1.f);}
float TerrainWorld::humidity(float x,float y) const {float h=F(x*.0000037f+1731.f,y*.0000037f-921.f,seed_+29,2);return std::clamp((h-.5f)*1.9f+.5f,0.f,1.f);}
void TerrainWorld::biome_weights(float x,float y,float*w) const {for(int i=0;i<5;i++)w[i]=0;float c=coast_at(y);if(x>c){w[4]=1;return;}if(x>c-110.f){w[1]=1;return;}float t=temperature(x,y),h=humidity(x,y);float snow=SS(.34f,.22f,t),sand=SS(.60f,.72f,t)*SS(.36f,.22f,h),dry=SS(.24f,.12f,h);float g=std::max(0.f,1-snow-sand-dry);w[0]=g;w[1]=sand;w[2]=snow;w[3]=dry;float s=w[0]+w[1]+w[2]+w[3];if(s>.0001f)for(int i=0;i<4;i++)w[i]/=s;}
void TerrainWorld::biome_color(float x,float y,uint8_t*rgb) const {float t=temperature(x,y)*2.f,h=humidity(x,y)*2.f;int r0=std::min(1,(int)t),c0=std::min(1,(int)h);float ft=t-r0,fh=h-c0;float o[3]={0,0,0};for(int dr=0;dr<2;dr++)for(int dc=0;dc<2;dc++){float w=(dr?ft:1-ft)*(dc?fh:1-fh);for(int k=0;k<3;k++)o[k]+=w*(DARK[r0+dr][c0+dc][k]*.72f+LITE[r0+dr][c0+dc][k]*.28f);}for(int k=0;k<3;k++)rgb[k]=(uint8_t)std::clamp((int)o[k],0,255);}
uint8_t TerrainWorld::material_at(float x,float y) const {float w[5];biome_weights(x,y,w);if(w[4]>.5f)return 5;if(w[1]>.5f)return 2;if(w[2]>.5f)return 3;if(w[3]>.5f)return 4;return 1;}
void TerrainWorld::fill_materials(uint8_t*out,int tx0,int ty0,int w,int d,float cell) const {for(int y=0;y<d;y++)for(int x=0;x<w;x++)out[y*w+x]=material_at((tx0+x+.5f)*cell,(ty0+y+.5f)*cell);}
