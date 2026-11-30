#include "hand.hpp"
#include <SDL2/SDL.h>
#include <vector>
#include <algorithm>
static void rect(std::vector<uint8_t>&p,int w,int x0,int y0,int ww,int hh,uint8_t r,uint8_t g,uint8_t b,uint8_t a=255){for(int y=y0;y<y0+hh;y++)for(int x=x0;x<x0+ww;x++){if(x<0||y<0||x>=w||y>=w)continue;int o=(y*w+x)*4;p[o]=r;p[o+1]=g;p[o+2]=b;p[o+3]=a;}}
SDL_Texture *bp_make_hand_texture(SDL_Renderer *ren){
    const int S=256; std::vector<uint8_t> px(S*S*4,0);
    // palm, wrist, four fingers and a thumb; pixel-art bevels and nails.
    rect(px,S,54,92,142,128,196,142,104);
    rect(px,S,54,92,142,18,224,172,132);
    rect(px,S,54,202,142,18,156,104,72);
    rect(px,S,42,178,24,44,176,124,90);
    rect(px,S,54,150,18,70,220,170,128);
    for(int i=0;i<4;i++){
        int x=78+i*32;
        rect(px,S,x,48,25,86,198,144,108);
        rect(px,S,x,48,25,12,230,178,136);
        rect(px,S,x+4,28,17,28,198,144,108);
        rect(px,S,x+7,18,10,14,226,176,132);
        rect(px,S,x+7,18,8,5,245,224,196);
        rect(px,S,x+4,92,17,5,162,112,78);
        rect(px,S,x+4,120,17,5,150,100,68);
    }
    // thumb angled out to the left
    for(int i=0;i<5;i++) rect(px,S,30-i*3,96+i*12,28,14,194,140,104);
    rect(px,S,16,100,22,18,226,174,132);
    rect(px,S,16,100,12,7,245,224,196);
    // knuckle shadows and wrist cuff
    for(int i=0;i<4;i++) rect(px,S,78+i*32,132,25,4,164,112,80);
    rect(px,S,54,214,142,12,112,72,52);
    rect(px,S,54,226,142,10,76,48,36);
    SDL_Texture*t=SDL_CreateTexture(ren,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,S,S);
    if(t){SDL_UpdateTexture(t,nullptr,px.data(),S*4);SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND);}
    return t;
}
SDL_Texture *bp_make_minecraft_skin(SDL_Renderer *ren){
    const int S=64; std::vector<uint8_t> px(S*S*4);
    for(int y=0;y<S;y++)for(int x=0;x<S;x++){
        int o=(y*S+x)*4;
        int n=(x*13+y*7+(x*y)%11)%9;
        int r=196+n*2, g=142+n*2, b=104+n;
        if(y>52){r=176;g=124;b=88;} // wrist/cuff band
        if(y>4&&y<9){r=214;g=160;b=120;} // knuckle highlight
        if((x>27&&x<36)&&(y>18&&y<46)){r=184;g=132;b=92;} // center crease
        px[o]=r;px[o+1]=g;px[o+2]=b;px[o+3]=255;
    }
    SDL_Texture*t=SDL_CreateTexture(ren,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,S,S);
    if(t){SDL_UpdateTexture(t,nullptr,px.data(),S*4);SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND);}
    return t;
}
