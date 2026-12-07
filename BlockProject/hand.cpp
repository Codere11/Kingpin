#include "hand.hpp"
#include <SDL2/SDL.h>
#include <vector>
#include <algorithm>
#include <cstdio>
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
static void pset(std::vector<uint8_t>&p,int x,int y,int r,int g,int b,int a=255){if(x<0||y<0||x>=64||y>=96)return;int o=(y*64+x)*4;p[o]=r;p[o+1]=g;p[o+2]=b;p[o+3]=a;}
static void pline(std::vector<uint8_t>&p,int x0,int y0,int x1,int y1,int th,int r,int g,int b){
    int dx=std::abs(x1-x0),dy=-std::abs(y1-y0),sx=x0<x1?1:-1,sy=y0<y1?1:-1,err=dx+dy;
    for(;;){for(int yy=-th/2;yy<=th/2;yy++)for(int xx=-th/2;xx<=th/2;xx++)
        if(xx*xx+yy*yy<=(th*th)/4)pset(p,x0+xx,y0+yy,r,g,b);
        if(x0==x1&&y0==y1)break;int e2=2*err;if(e2>=dy){err+=dy;x0+=sx;}if(e2<=dx){err+=dx;y0+=sy;}}
}
static void prect(std::vector<uint8_t>&p,int x0,int y0,int w,int h,int r,int g,int b){for(int y=y0;y<y0+h;y++)for(int x=x0;x<x0+w;x++)pset(p,x,y,r,g,b);}
static void ppoly(std::vector<uint8_t>&p,const int*xy,int n,int r,int g,int b){
    int minx=64,maxx=0,miny=96,maxy=0;for(int i=0;i<n;i++){minx=std::min(minx,xy[2*i]);maxx=std::max(maxx,xy[2*i]);miny=std::min(miny,xy[2*i+1]);maxy=std::max(maxy,xy[2*i+1]);}
    for(int y=miny;y<=maxy;y++)for(int x=minx;x<=maxx;x++){bool in=false;for(int i=0,j=n-1;i<n;j=i++){int xi=xy[2*i],yi=xy[2*i+1],xj=xy[2*j],yj=xy[2*j+1];if(((yi>y)!=(yj>y))&&(x<(xj-xi)*(y-yi)/(yj-yi)+xi))in=!in;}if(in)pset(p,x,y,r,g,b);}
}
SDL_Texture *bp_make_axe_texture(SDL_Renderer *ren){
    std::vector<uint8_t> p(64*96*4,0);
    // handle, wraps, eye/poll and curved steel blade copied from the Python axe
    pline(p,47,91,27,26,9,62,40,24);
    pline(p,47,91,27,26,6,122,82,44);
    pline(p,45,88,30,36,2,176,118,62);
    for(int k=0;k<3;k++)pline(p,42-k*2,68+k*7,50-k*2,69+k*7,2,70,44,26);
    prect(p,21,18,18,16,78,84,92); prect(p,23,20,14,12,168,176,186);
    int blade[]={23,10,13,13,5,22,7,33,17,35,27,31,30,24};
    ppoly(p,blade,7,78,84,92);
    int blade2[]={24,11,14,14,6,22,8,32,17,34,26,30,29,24};
    ppoly(p,blade2,7,168,176,186);
    int edge[]={17,14,8,22,10,31,17,32}; ppoly(p,edge,4,236,240,244);
    // Python's outline is one pixel wide.  Filling the whole blade dark here
    // erased the steel; draw the perimeter only.
    for(int i=0;i<7;i++){int j=(i+1)%7;pline(p,blade[2*i],blade[2*i+1],blade[2*j],blade[2*j+1],1,45,42,42);}
    for(int y=-3;y<=3;y++)for(int x=-3;x<=3;x++)if(x*x+y*y<=9)pset(p,29+x,25+y,36,34,32);
    SDL_Texture*t=SDL_CreateTexture(ren,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,64,96);
    if(t){SDL_UpdateTexture(t,nullptr,p.data(),64*4);SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND);}
    return t;
}
SDL_Texture *bp_make_player_topdown(SDL_Renderer *ren){
    const int S=64; std::vector<uint8_t> px(S*S*4,0);
    auto put=[&](int x,int y,int r,int g,int b,int a=255){if(x<0||y<0||x>=S||y>=S)return;int o=(y*S+x)*4;px[o]=r;px[o+1]=g;px[o+2]=b;px[o+3]=a;};
    auto disc=[&](float cx,float cy,float rad,int r,int g,int b,int outline=0){
        for(int y=0;y<S;y++)for(int x=0;x<S;x++){float dx=x+0.5f-cx,dy=y+0.5f-cy,d=std::sqrt(dx*dx+dy*dy);
            if(d<=rad){if(outline&&d>rad-2)put(x,y,outline,outline,outline);else put(x,y,r,g,b);}}
    };
    // top-down player: shadow, direction nub, blue torso, skin head, face
    for(int y=0;y<S;y++)for(int x=0;x<S;x++){float dx=(x-32)/20.0f,dy=(y-38)/8.0f;if(dx*dx+dy*dy<1)put(x,y,28,34,28,170);}
    int nub[][2]={{32,16},{27,28},{37,28}};
    for(int i=0;i<3;i++)for(int yy=nub[i][1];yy<32;yy++)for(int xx=nub[i][0]-(32-yy)/3;xx<=nub[i][0]+(32-yy)/3;xx++)put(xx,yy,34,30,26);
    // Exact Player.draw proportions/colors: torso radius 11, head radius 9.
    disc(32,34,11,54,74,122,30);
    disc(32,23,9,222,178,138,150);
    put(28,22,30,24,20);put(29,22,30,24,20);put(35,22,30,24,20);put(36,22,30,24,20);
    put(31,28,150,90,70);put(32,28,150,90,70);
    SDL_Texture*t=SDL_CreateTexture(ren,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,S,S);
    if(t){SDL_UpdateTexture(t,nullptr,px.data(),S*4);SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND);}
    return t;
}
SDL_Texture *bp_make_item_texture(SDL_Renderer *ren,int id){
    // Colorful Forest species use the authored plank textures.  This keeps
    // the placed block, held cube and inventory icon on the same wood grain.
    if((id>=99&&id<=118)||(id>=119&&id<=138)||(id>=140&&id<=159)){
        char path[64];std::snprintf(path,sizeof(path),"item_icons/%d.bmp",id);
        SDL_Surface*raw=SDL_LoadBMP(path);
        if(raw){SDL_Texture*t=SDL_CreateTextureFromSurface(ren,raw);SDL_FreeSurface(raw);
            if(t){SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND);
#if SDL_VERSION_ATLEAST(2,0,12)
                SDL_SetTextureScaleMode(t,SDL_ScaleModeNearest);
#endif
                return t;}}
    }
    const int S=64; std::vector<uint8_t> p(S*S*4);
    // Detailed, pixel-art plank texture.  Board seams run horizontally in
    // texture space, so the side faces of a placed block show the same grain
    // direction as the held cube.
    uint8_t base_r=122,base_g=82,base_b=44;
    uint8_t dark_r=78,dark_g=50,dark_b=28;
    uint8_t lite_r=154,lite_g=108,lite_b=62;
    uint8_t seam_r=48,seam_g=30,seam_b=18;
    if(id==3){base_r=92;base_g=94;base_b=98;dark_r=48;dark_g=50;dark_b=56;lite_r=132;lite_g=136;lite_b=142;seam_r=26;seam_g=28;seam_b=34;}
    else if(id==4){base_r=194;base_g=166;base_b=112;dark_r=128;dark_g=98;dark_b=54;lite_r=230;lite_g=206;lite_b=154;seam_r=84;seam_g=58;seam_b=28;}
    else if(id==86){base_r=72;base_g=58;base_b=50;dark_r=31;dark_g=27;dark_b=28;lite_r=111;lite_g=88;lite_b=68;seam_r=16;seam_g=14;seam_b=16;}
    else if(id==91){base_r=184;base_g=74;base_b=46;dark_r=102;dark_g=36;dark_b=28;lite_r=194;lite_g=86;lite_b=54;seam_r=52;seam_g=22;seam_b=20;}
    else if(id==99){base_r=222;base_g=148;base_b=174;dark_r=188;dark_g=104;dark_b=132;lite_r=244;lite_g=186;lite_b=202;seam_r=92;seam_g=58;seam_b=72;}
    else if(id==100){base_r=184;base_g=154;base_b=224;dark_r=142;dark_g=106;dark_b=188;lite_r=216;lite_g=190;lite_b=246;seam_r=70;seam_g=50;seam_b=84;}
    else if(id==101){base_r=230;base_g=190;base_b=94;dark_r=190;dark_g=138;dark_b=48;lite_r=250;lite_g=222;lite_b=132;seam_r=102;seam_g=70;seam_b=36;}
    else if(id==102){base_r=112;base_g=196;base_b=174;dark_r=58;dark_g=142;dark_b=122;lite_r=152;lite_g=224;lite_b=202;seam_r=44;seam_g=74;seam_b=70;}
    for(int y=0;y<S;y++)for(int x=0;x<S;x++){
        int o=(y*S+x)*4;
        int board=y/16, local=y%16, joint=(board*19+11)%48;
        int grain=((x*13+board*37)^(y*7+board*11))&7;
        int vr=base_r+(grain-3)*2, vg=base_g+(grain-3)*2, vb=base_b+(grain-3);
        // Keep the board seam inside the texture, never on a block edge.
        // A dark seam at v=0/1 made every adjacent plank look separated.
        if(local==8){vr=seam_r;vg=seam_g;vb=seam_b;}
        else if(local==9){vr=lite_r;vg=lite_g;vb=lite_b;}
        // staggered vertical joint, two pixels wide
        if(x==joint||x==joint+1){vr=dark_r;vg=dark_g;vb=dark_b;}
        // long grain flecks
        if((x+board*7)%23<7 && local>=3 && local<=11 && ((x+board*5)%9<4)){
            vr=std::min(255,vr+18);vg=std::min(255,vg+14);vb=std::min(255,vb+8);
        }
        // occasional knots
        if(((x*joint+board*17)%97)==0 && local>=4 && local<=12){
            vr=dark_r;vg=dark_g;vb=dark_b;
            if(x+1<S){int q=(y*S+x+1)*4;p[q]=base_r;p[q+1]=base_g;p[q+2]=base_b;p[q+3]=255;}
        }
        p[o]=std::clamp(vr,0,255);p[o+1]=std::clamp(vg,0,255);p[o+2]=std::clamp(vb,0,255);p[o+3]=255;
    }
    SDL_Texture*t=SDL_CreateTexture(ren,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,S,S);
    if(t){SDL_UpdateTexture(t,nullptr,p.data(),S*4);SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND);}
    return t;
}

