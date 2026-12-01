// Generic 32x32 pixel-art editor.  C++/SDL2, no Python.
// Build:
//   g++ -O2 -std=c++17 pixel_editor.cpp -o pixel_editor \
//       $(pkg-config --cflags --libs sdl2) -lpng
// Controls:
//   Left click / drag  paint          Right click  erase
//   1..9,0             choose palette colour
//   T                  banana <-> cocoa target
//   S                  save <target>32.png and .bmp
//   C                  clear current sprite
//   U                  undo last stroke
//   G                  toggle grid
#include <SDL2/SDL.h>
#include <png.h>
#include <cstdio>
#include <cstring>
#include <vector>
#include <string>
#include <algorithm>

static const int N=32, ZOOM=16, CANVAS=N*ZOOM, TOP=CANVAS, SW=32;
static const char* TARGET[2]={"banana","cocoa"};
// 16-colour shared palette.  The first group is for bananas, the second for
// cocoa beans, but every colour is available in both sprites.
static const Uint32 palette[16]={
    0x00000000, // 1 eraser
    0xFF2A1C14, // 2 dark outline
    0xFFA97C1C, // 3 banana shade
    0xFFF4CE3A, // 4 banana yellow
    0xFFFFEE80, // 5 banana highlight
    0xFF5C421C, // 6 brown tip
    0xFF567636, // 7 green stem
    0xFF3A2418, // 8 cocoa outline
    0xFF6A3A20, // 9 cocoa dark
    0xFF8E522C, // 10 cocoa pod
    0xFFB06A3C, // 11 cocoa light
    0xFFF5F2E6, // 12 white bean
    0xFFCFC8B4, // 13 bean shade
    0xFF8A7A62, // 14 bean hilum
    0xFFFFFFFF, // 15 white highlight
    0xFF9A9A9A  // 16 grey
};
static void save_png(const char* path,const Uint32 px[N][N]){
    FILE*f=fopen(path,"wb"); if(!f){perror(path);return;}
    png_structp p=png_create_write_struct(PNG_LIBPNG_VER_STRING,nullptr,nullptr,nullptr);
    png_infop info=png_create_info_struct(p);
    if(setjmp(png_jmpbuf(p))){fclose(f);png_destroy_write_struct(&p,&info);return;}
    png_init_io(p,f);
    png_set_IHDR(p,info,N,N,8,PNG_COLOR_TYPE_RGBA,PNG_INTERLACE_NONE,
                 PNG_COMPRESSION_TYPE_DEFAULT,PNG_FILTER_TYPE_DEFAULT);
    png_write_info(p,info);
    std::vector<unsigned char> row(N*4);
    for(int y=0;y<N;y++){
        for(int x=0;x<N;x++){
            Uint32 c=px[y][x];
            row[x*4+0]=(c>>16)&255; row[x*4+1]=(c>>8)&255;
            row[x*4+2]=c&255; row[x*4+3]=(c>>24)&255;
        }
        png_write_row(p,row.data());
    }
    png_write_end(p,nullptr); fclose(f);
    png_destroy_write_struct(&p,&info);
}
static void save_bmp(const char* path,const Uint32 px[N][N]){
    SDL_Surface*s=SDL_CreateRGBSurfaceWithFormat(0,N,N,32,SDL_PIXELFORMAT_RGBA32);
    if(!s)return;
    for(int y=0;y<N;y++)for(int x=0;x<N;x++){
        Uint32 c=px[y][x];
        Uint8 rr=(c>>16)&255,gg=(c>>8)&255,bb=c&255,aa=(c>>24)&255;
        ((Uint32*)((Uint8*)s->pixels+y*s->pitch))[x]=SDL_MapRGBA(s->format,rr,gg,bb,aa);
    }
    SDL_SaveBMP(s,path); SDL_FreeSurface(s);
}
static void load_bmp(const char* path,Uint32 px[N][N]){
    SDL_Surface*raw=SDL_LoadBMP(path); if(!raw)return;
    SDL_Surface*s=SDL_ConvertSurfaceFormat(raw,SDL_PIXELFORMAT_RGBA32,0);
    SDL_FreeSurface(raw); if(!s)return;
    for(int y=0;y<N;y++)for(int x=0;x<N;x++){
        Uint32 c=((Uint32*)((Uint8*)s->pixels+y*s->pitch))[x];
        Uint8 rr,gg,bb,aa; SDL_GetRGBA(c,s->format,&rr,&gg,&bb,&aa);
        px[y][x]=((Uint32)aa<<24)|((Uint32)rr<<16)|((Uint32)gg<<8)|bb;
    }
    SDL_FreeSurface(s);
}
static void save_target(int sprite,const Uint32 px[N][N]){
    std::string png=std::string(TARGET[sprite])+"32.png";
    std::string bmp=std::string(TARGET[sprite])+"32.bmp";
    save_png(png.c_str(),px); save_bmp(bmp.c_str(),px);
    printf("saved %s and %s\n",png.c_str(),bmp.c_str());
}
static void plot(Uint32 px[N][N],int x,int y,Uint32 c){if(x>=0&&x<N&&y>=0&&y<N)px[y][x]=c;}
static void line(Uint32 px[N][N],int x0,int y0,int x1,int y1,Uint32 c){
    int dx=std::abs(x1-x0),sx=x0<x1?1:-1,dy=-std::abs(y1-y0),sy=y0<y1?1:-1,err=dx+dy;
    for(;;){plot(px,x0,y0,c);if(x0==x1&&y0==y1)break;int e2=2*err;
        if(e2>=dy){err+=dy;x0+=sx;}if(e2<=dx){err+=dx;y0+=sy;}}
}
static void set_title(SDL_Window*w,int sprite){
    std::string t=std::string("Pixel Editor 32x32 [")+TARGET[sprite]+"] - T target / S save / C clear / U undo / G grid";
    SDL_SetWindowTitle(w,t.c_str());
}
int main(){
    if(SDL_Init(SDL_INIT_VIDEO)){fprintf(stderr,"SDL: %s\n",SDL_GetError());return 1;}
    SDL_Window*win=SDL_CreateWindow("Pixel Editor 32x32",SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,CANVAS,TOP+72,SDL_WINDOW_SHOWN);
    SDL_Renderer*r=SDL_CreateRenderer(win,-1,SDL_RENDERER_ACCELERATED);
    Uint32 px[2][N][N]; std::memset(px,0,sizeof(px));
    Uint32 undo[2][N][N]; std::memset(undo,0,sizeof(undo));
    load_bmp("banana32.bmp",px[0]);
    load_bmp("cocoa32.bmp",px[1]);
    int sprite=0,colour=3; bool grid=true,drawing=false,erasing=false;
    int lastx=-1,lasty=-1;
    set_title(win,sprite);
    printf("Pixel editor: LMB paint, RMB erase, 1-8 palette, 0 eraser, T banana/cocoa, S save, C clear, U undo, G grid\n");
    bool run=true;
    while(run){
        SDL_Event e;
        while(SDL_PollEvent(&e)){
            if(e.type==SDL_QUIT)run=false;
            else if(e.type==SDL_KEYDOWN){
                SDL_Keycode k=e.key.keysym.sym;
                if(k==SDLK_s){save_target(sprite,px[sprite]);}
                else if(k==SDLK_c){std::memcpy(undo[sprite],px[sprite],sizeof(px[0]));std::memset(px[sprite],0,sizeof(px[0]));}
                else if(k==SDLK_u){std::memcpy(px[sprite],undo[sprite],sizeof(px[0]));}
                else if(k==SDLK_t){sprite=1-sprite;set_title(win,sprite);printf("target: %s\n",TARGET[sprite]);}
                else if(k==SDLK_g){grid=!grid;}
                else if(k>=SDLK_0&&k<=SDLK_9){int n=k-SDLK_0;colour=n==0?0:n-1;}
            } else if(e.type==SDL_MOUSEBUTTONDOWN){
                int mx,my;SDL_GetMouseState(&mx,&my);
                if(my>=TOP){
                    int start=(CANVAS-16*SW)/2;
                    if(mx>=start&&mx<start+16*SW)colour=(mx-start)/SW;
                } else {
                    int x=mx/ZOOM,y=my/ZOOM;
                    std::memcpy(undo[sprite],px[sprite],sizeof(px[0]));
                    if(e.button.button==SDL_BUTTON_RIGHT){erasing=true;drawing=true;line(px[sprite],x,y,x,y,0);}
                    else if(e.button.button==SDL_BUTTON_LEFT){erasing=false;drawing=true;line(px[sprite],x,y,x,y,palette[colour]);}
                    lastx=x;lasty=y;
                }
            } else if(e.type==SDL_MOUSEBUTTONUP){drawing=false;}
            else if(e.type==SDL_MOUSEMOTION&&drawing){
                int mx,my;SDL_GetMouseState(&mx,&my);
                if(my<TOP){int x=mx/ZOOM,y=my/ZOOM;line(px[sprite],lastx,lasty,x,y,erasing?0:palette[colour]);lastx=x;lasty=y;}
            }
        }
        SDL_SetRenderDrawColor(r,28,30,34,255);SDL_RenderClear(r);
        for(int y=0;y<N;y++)for(int x=0;x<N;x++){
            SDL_Rect q{x*ZOOM,y*ZOOM,ZOOM,ZOOM};
            Uint32 c=px[sprite][y][x];
            Uint8 rr=(c>>16)&255,gg=(c>>8)&255,bb=c&255,aa=(c>>24)&255;
            if(aa==0){rr=((x+y)&1)?62:48;gg=rr;bb=rr;}
            SDL_SetRenderDrawColor(r,rr,gg,bb,255);SDL_RenderFillRect(r,&q);
        }
        if(grid){SDL_SetRenderDrawColor(r,24,26,30,90);
            for(int i=0;i<=N;i++){SDL_RenderDrawLine(r,i*ZOOM,0,i*ZOOM,CANVAS);SDL_RenderDrawLine(r,0,i*ZOOM,CANVAS,i*ZOOM);}}
        SDL_SetRenderDrawColor(r,70,72,78,255);
        SDL_Rect bar{0,TOP,CANVAS,72};SDL_RenderFillRect(r,&bar);
        int start=(CANVAS-16*SW)/2;
        for(int i=0;i<16;i++){
            SDL_Rect q{start+i*SW+3,TOP+20,SW-6,SW-6};
            Uint32 c=palette[i];Uint8 aa=(c>>24)&255;
            if(aa==0){SDL_SetRenderDrawColor(r,150,150,150,255);SDL_RenderDrawRect(r,&q);}
            else{SDL_SetRenderDrawColor(r,(c>>16)&255,(c>>8)&255,c&255,255);SDL_RenderFillRect(r,&q);}
            if(i==colour){SDL_SetRenderDrawColor(r,255,255,255,255);SDL_Rect sel{q.x-2,q.y-2,q.w+4,q.h+4};SDL_RenderDrawRect(r,&sel);}
        }
        SDL_RenderPresent(r);
        SDL_Delay(10);
    }
    save_target(sprite,px[sprite]);
    SDL_DestroyRenderer(r);SDL_DestroyWindow(win);SDL_Quit();
    return 0;
}
