#include "atlas.hpp"
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include "biomes.hpp"

// ---------------------------------------------------------------------------
// Tileable procedural ground textures.  One 512x512 detail texture per biome
// layer, tiled over the world in 16-block sheets (each block samples a 32x32
// patch).  The structure is smooth multi-octave value noise (seamless across
// the tile edges) shared by every biome and shifted per layer, then styled:
//   snow    - soft drifts, blue shadow in the dips, sparkles, rare rock
//   sand    - wind ripples on dunes, warm grain, pebbles
//   soil    - patchy clumps, darker tufts, grit
//   rock    - cracks and strong grain
//   ocean   - slow wave bands
// ---------------------------------------------------------------------------
static float hash2(int i,int j,uint32_t s){
    uint32_t h=(uint32_t)i*374761393u+(uint32_t)j*668265263u+s*2654435761u;
    h=(h^(h>>13))*1274126177u;h^=h>>16;
    return (h&65535)/65535.0f;
}
static float pval(float u,float v,int period,uint32_t seed){
    float fu=u*period,fv=v*period;
    int i0=(int)std::floor(fu),j0=(int)std::floor(fv);
    float tu=fu-i0,tv=fv-j0;
    int ix0=((i0%period)+period)%period, ix1=((i0+1)%period+period)%period;
    int iy0=((j0%period)+period)%period, iy1=((j0+1)%period+period)%period;
    float su=tu*tu*(3-2*tu),sv=tv*tv*(3-2*tv);
    float a=hash2(ix0,iy0,seed),b=hash2(ix1,iy0,seed),c=hash2(ix0,iy1,seed),d=hash2(ix1,iy1,seed);
    float top=a+(b-a)*su,bot=c+(d-c)*su;
    return top+(bot-top)*sv;
}
static float fbm2(float u,float v,uint32_t seed,int oct){
    float t=0,amp=1,norm=0;int per=4;
    for(int o=0;o<oct;o++){t+=amp*pval(u,v,per,seed+o*97u);norm+=amp;amp*=0.5f;per*=2;}
    return t/norm;
}
static void writeBMP32(const char*path,int W,int H,const std::vector<uint8_t>&rgba){
    FILE*f=fopen(path,"wb");if(!f)return;
    uint8_t hd[54]={0};
    auto p32=[&](int o,uint32_t v){hd[o]=(uint8_t)v;hd[o+1]=(uint8_t)(v>>8);hd[o+2]=(uint8_t)(v>>16);hd[o+3]=(uint8_t)(v>>24);};
    hd[0]='B';hd[1]='M';p32(2,54+(uint32_t)(W*H*4));p32(10,54);p32(14,40);p32(18,(uint32_t)W);p32(22,(uint32_t)H);
    hd[26]=1;hd[28]=32;p32(34,(uint32_t)(W*H*4));
    fwrite(hd,1,54,f);
    for(int y=H-1;y>=0;y--)for(int x=0;x<W;x++){
        const uint8_t*q=&rgba[((size_t)y*W+x)*4];
        uint8_t b[4]={q[2],q[1],q[0],q[3]};fwrite(b,1,4,f);
    }
    fclose(f);
}

BlockAtlas::~BlockAtlas(){for(auto*t:layer)if(t)SDL_DestroyTexture(t);}
bool bp_load_atlas(SDL_Renderer*r,BlockAtlas&a){
    static std::vector<float> N1,N2,N3;
    if(N1.empty()){
        N1.resize(512*512);N2.resize(512*512);N3.resize(512*512);
        for(int y=0;y<512;y++)for(int x=0;x<512;x++){
            float u=(x+.5f)/512.f,v=(y+.5f)/512.f;
            N1[y*512+x]=fbm2(u,v,1234u,3);   // big soft blobs
            N2[y*512+x]=fbm2(u,v,4321u,3);   // medium lumps
            N3[y*512+x]=fbm2(u,v,777u,2);    // fine grain
        }
    }
    const bool dump=std::getenv("BP_ATLAS_DUMP")!=nullptr;
    for(int b=0;b<19;b++){
        std::vector<uint8_t> px(512*512*4);
        uint8_t base[3];
        if(b==18){base[0]=30;base[1]=88;base[2]=146;}
        else if(b==17){base[0]=202;base[1]=178;base[2]=130;}
        else bp_biome_rgb(b,base);
        bool isSnow=(b==0||b==2);
        bool isSand=(b==6||b==17);
        bool isRock=(b==9||b==15||b==16);
        bool isOcean=(b==18);
        int ox=(b*73)&511, oy=(b*151)&511;
        for(int y=0;y<512;y++)for(int x=0;x<512;x++){
            uint32_t h=(uint32_t)(x*374761393u + y*668265263u + (uint32_t)b*2654435761u);
            h=(h^(h>>13))*1274126177u; h^=h>>16;
            float grain=(h&255)/255.f;
            float n1=N1[((y+oy)&511)*512+((x+ox)&511)];
            float n2=N2[((y+oy*2)&511)*512+((x+ox*2)&511)];
            float n3=N3[((y+oy*3)&511)*512+((x+ox*3)&511)];
            int o=(y*512+x)*4;
            float fr=1.0f,fg=1.0f,fb=1.0f;   // channel multipliers on top of base
            float det=1.0f;
            if(isOcean){
                float wave=0.5f+0.5f*std::sin((y*0.055f + n1*5.0f)*6.2831853f);
                det=0.90f+wave*0.16f+(n3-0.5f)*0.06f+(grain-0.5f)*0.05f;
            } else if(isSnow){
                float drift=n1*0.65f+n2*0.35f;
                float sparkle=grain>0.986f?0.30f:0.0f;
                det=0.84f+drift*0.24f+(n3-0.5f)*0.07f+(grain-0.5f)*0.05f+sparkle;
                fr=0.95f+drift*0.09f;fg=0.98f+drift*0.05f;fb=1.02f-drift*0.02f;
                if(grain<0.0035f){fr*=0.72f;fg*=0.74f;fb*=0.80f;}   // grey rock in the snow
            } else if(isSand){
                // wind ripples: warped sine bands + dune patches
                float ph=(x*0.020f+y*0.008f)*6.2831853f + n2*5.2f + n1*2.4f;
                float ripple=0.5f+0.5f*std::sin(ph);
                float dune=n1*0.6f+n2*0.4f;
                det=0.85f+ripple*0.13f+(dune-0.5f)*0.12f+(grain-0.5f)*0.08f;
                fr=1.01f+dune*0.02f;fg=1.00f;fb=0.95f-dune*0.03f;
                if(grain<0.0028f){det*=0.70f;}                       // dark pebble
                else if(grain>0.9975f)det*=1.14f;                    // bright grain
            } else if(isRock){
                float crack=std::fabs(n2-0.5f);
                det=0.80f+n3*0.20f+(n1-0.5f)*0.10f+(grain-0.5f)*0.10f;
                if(crack<0.028f)det*=0.74f;                          // crack line
                else if(crack<0.05f)det*=0.90f;
            } else {
                float clump=n2*0.62f+n3*0.38f;
                det=0.82f+clump*0.22f+(n1-0.5f)*0.10f+(grain-0.5f)*0.09f;
                if(n3<0.34f)det*=0.92f;                              // dark tufts
                else if(grain>0.9955f)det*=1.18f;                    // bright seeds/flower dots
            }
            float v3[3]={base[0]*det*fr,base[1]*det*fg,base[2]*det*fb};
            for(int k=0;k<3;k++)px[o+k]=(uint8_t)std::clamp((int)v3[k],0,255);
            px[o+3]=255;
        }
        if(dump&&(b==0||b==6||b==4||b==17)){
            char nm[64];std::snprintf(nm,sizeof(nm),"atlas_dump_%d.bmp",b);
            writeBMP32(nm,512,512,px);
        }
        SDL_Texture*t=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,512,512);
        if(t){SDL_UpdateTexture(t,nullptr,px.data(),512*4);SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND);a.layer[b]=t;}
    }
    return true;
}
