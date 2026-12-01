#include "atlas.hpp"
#include <cstdio>
#include <vector>
#include <cmath>
#include <algorithm>
#include "biomes.hpp"
BlockAtlas::~BlockAtlas(){for(auto*t:layer)if(t)SDL_DestroyTexture(t);}
bool bp_load_atlas(SDL_Renderer*r,BlockAtlas&a){
    // Generate all 13 biome ground textures in C++ (plus beach and ocean).
    for(int b=0;b<14;b++){
        std::vector<uint8_t> px(512*512*4);
        uint8_t base[3];
        if(b==13){base[0]=30;base[1]=88;base[2]=146;}
        else if(b==12){base[0]=202;base[1]=178;base[2]=130;}
        else bp_biome_rgb(b,base);
        for(int y=0;y<512;y++)for(int x=0;x<512;x++){
            uint32_t h=(uint32_t)(x*374761393u + y*668265263u + (uint32_t)b*2654435761u);
            h=(h^(h>>13))*1274126177u; h^=h>>16;
            float grain=(h&255)/255.f; float n=((h>>8)&15)/15.f;
            int o=(y*512+x)*4;
            if(b==13){
                // real water: layered ripples, crests and foam glints
                float w1=std::sin(y*0.055f + std::sin(x*0.018f)*2.0f);
                float w2=std::sin(y*0.021f - x*0.031f + 1.7f);
                float crest=std::max(0.0f,w1*0.65f+w2*0.35f);
                int r=(int)(20 + crest*34 + grain*7);
                int g=(int)(66 + crest*58 + grain*8);
                int bb=(int)(118 + crest*72 + grain*10);
                if(crest>0.73f){
                    int foam=(int)((crest-0.73f)/0.27f*190);
                    r=std::min(235,r+foam); g=std::min(245,g+foam); bb=std::min(255,bb+foam);
                }
                if((h&255)<16){r=205;g=228;bb=242;}
                px[o]=r;px[o+1]=g;px[o+2]=bb;px[o+3]=255;
            } else {
                for(int k=0;k<3;k++){
                    float v=base[k]*(0.78f+grain*0.34f);
                    if(k<2) v += (n-0.5f)*8.0f;
                    px[o+k]=(uint8_t)std::clamp((int)v,0,255);
                }
                px[o+3]=255;
            }
        }
        SDL_Texture*t=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,512,512);
        if(t){SDL_UpdateTexture(t,nullptr,px.data(),512*4);SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND);a.layer[b]=t;}
    }
    return true;
}
