#include "biomes.hpp"
#include <cmath>
#include <algorithm>
static uint32_t H(int64_t x,int64_t y,int64_t s){uint64_t h=(uint64_t)x*374761393ULL+(uint64_t)y*668265263ULL+(uint64_t)s*1013904223ULL;h=(h^(h>>13))*1274126177ULL;h^=h>>16;return (uint32_t)(h&0xFFFFFFULL);}
static float N(float x,float y,int64_t s){int64_t x0=(int64_t)std::floor(x),y0=(int64_t)std::floor(y);float xf=x-x0,yf=y-y0,u=xf*xf*(3-2*xf),v=yf*yf*(3-2*yf);float a=H(x0,y0,s)/16777216.f,b=H(x0+1,y0,s)/16777216.f,c=H(x0,y0+1,s)/16777216.f,d=H(x0+1,y0+1,s)/16777216.f;float t=a+(b-a)*u,bo=c+(d-c)*u;return t+(bo-t)*v;}
static float F(float x,float y,int64_t s,int o){float t=0,a=1,f=1,n=0;for(int i=0;i<o;i++){t+=a*N(x*f,y*f,s+i*131);n+=a;a*=.5f;f*=2;}return t/n;}
static float SS(float a,float b,float x){float t=std::clamp((x-a)/(b-a),0.f,1.f);return t*t*(3-2*t);}
static float coast_shape(float y,int seed){return (F(0,y*.008f,seed+77,3)-.5f)*300.f;}
static float coast_at(float y,int seed,float edge,float ay,float ash){return edge+(coast_shape(y,seed)-coast_shape(ay,seed));}
static float temp_at(float x,float y,int seed){float t=F(x*.0000031f,y*.0000031f,seed+71,3);return std::clamp((t-.5f)*2.15f+.5f,0.f,1.f);}
static float hum_at(float x,float y,int seed){float h=F(x*.0000037f+1731.f,y*.0000037f-921.f,seed+29,2);return std::clamp((h-.5f)*1.9f+.5f,0.f,1.f);}
static const int DARK[3][3][3]={{{198,208,218},{132,138,128},{186,198,210}},{{126,134,68},{74,112,56},{64,90,58}},{{206,184,128},{150,138,72},{44,90,52}}};
static const int LITE[3][3][3]={{{236,242,249},{184,186,174},{224,232,242}},{{188,184,104},{136,166,86},{112,138,82}},{{240,224,168},{198,184,108},{96,152,72}}};
void bp_ground_sample(float wx,float wy,int seed,float edge,float ay,float ash,GroundSample*o){
    for(int i=0;i<5;i++) o->weights[i]=0;
    float c=coast_at(wy,seed,edge,ay,ash);
    if(wx>c){o->weights[4]=1; o->rgb[0]=30;o->rgb[1]=88;o->rgb[2]=146;return;}
    if(wx>c-110.f){o->weights[1]=1; o->rgb[0]=202;o->rgb[1]=178;o->rgb[2]=130;return;}
    float t=temp_at(wx,wy,seed), h=hum_at(wx,wy,seed);
    float snow=SS(.34f,.22f,t), sand=SS(.60f,.72f,t)*SS(.36f,.22f,h), dry=SS(.24f,.12f,h);
    float grass=std::max(0.f,1-snow-sand-dry);
    o->weights[0]=grass; o->weights[1]=sand; o->weights[2]=snow; o->weights[3]=dry;
    float s=o->weights[0]+o->weights[1]+o->weights[2]+o->weights[3];
    if(s>.0001f) for(int i=0;i<4;i++) o->weights[i]/=s;
    float ti=std::clamp(t*2.f,0.f,2.f), hi=std::clamp(h*2.f,0.f,2.f);
    int r0=std::min(1,(int)ti), c0=std::min(1,(int)hi); float ft=ti-r0, fh=hi-c0;
    float col[3]={0,0,0};
    for(int dr=0;dr<2;dr++)for(int dc=0;dc<2;dc++){
        float w=(dr?ft:1-ft)*(dc?fh:1-fh);
        for(int k=0;k<3;k++) col[k]+=w*(DARK[r0+dr][c0+dc][k]*.72f+LITE[r0+dr][c0+dc][k]*.28f);
    }
    for(int k=0;k<3;k++) o->rgb[k]=(uint8_t)std::clamp((int)col[k],0,255);
}
