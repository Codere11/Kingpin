// 32x32 banana pixel editor.  C++/SDL2, no Python.
// Build:
//   g++ -O2 -std=c++17 banana_editor.cpp -o banana_editor \
//       $(pkg-config --cflags --libs sdl2) -lpng
// Controls:
//   Left click / drag  paint
//   Right click        erase
//   1..8               choose palette colour
//   0                  eraser
//   S                  save banana32.png + banana32.bmp
//   C                  clear
//   U                  undo last stroke
//   G                  toggle grid
#include <SDL2/SDL.h>
#include <png.h>
#include <cstdio>
#include <cstring>
#include <vector>
#include <algorithm>

static const int N=32, ZOOM=16, CANVAS=N*ZOOM, TOP=CANVAS, SW=32;
static const Uint32 palette[8]={
    0x00000000, // transparent / eraser
    0xFF2A1C14, // dark outline
    0xFFA97C1C, // banana dark
    0xFFF4CE3A, // banana body
    0xFFFFEE80, // banana highlight
    0xFF5C421C, // brown tip
    0xFF567636, // green stem
    0xFFF5F2E6  // spare white
};
static const char* names[8]={"eraser","outline","banana shade","banana yellow",
                             "banana highlight","brown tip","green stem","white"};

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
static void plot(Uint32 px[N][N],int x,int y,Uint32 c){if(x>=0&&x<N&&y>=0&&y<N)px[y][x]=c;}
static void line(Uint32 px[N][N],int x0,int y0,int x1,int y1,Uint32 c){
    int dx=std::abs(x1-x0),sx=x0<x1?1:-1,dy=-std::abs(y1-y0),sy=y0<y1?1:-1,err=dx+dy;
    for(;;){plot(px,x0,y0,c);if(x0==x1&&y0==y1)break;int e2=2*err;
        if(e2>=dy){err+=dy;x0+=sx;}if(e2<=dx){err+=dx;y0+=sy;}}
}
int main(){
    if(SDL_Init(SDL_INIT_VIDEO)){fprintf(stderr,"SDL: %s\n",SDL_GetError());return 1;}
    SDL_Window*win=SDL_CreateWindow("Banana 32x32 - LMB paint / RMB erase / 1-8 colours / S save / C clear / U undo",
        SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,CANVAS,TOP+72,SDL_WINDOW_SHOWN);
    SDL_Renderer*r=SDL_CreateRenderer(win,-1,SDL_RENDERER_ACCELERATED);
    SDL_SetWindowMinimumSize(win,CANVAS,TOP+72);
    Uint32 px[N][N]; std::memset(px,0,sizeof(px));
    Uint32 undo[N][N]; std::memset(undo,0,sizeof(undo));
    int colour=3; bool grid=true,drawing=false,erasing=false,changed=false;
    int lastx=-1,lasty=-1;
    printf("Banana editor: LMB paint, RMB erase, 1-8 colours, 0 eraser, S save, C clear, U undo, G grid\n");
    bool run=true;
    while(run){
        SDL_Event e;
        while(SDL_PollEvent(&e)){
            if(e.type==SDL_QUIT)run=false;
            else if(e.type==SDL_KEYDOWN){
                SDL_Keycode k=e.key.keysym.sym;
                if(k==SDLK_s){save_png("banana32.png",px);save_bmp("banana32.bmp",px);changed=false;
                    printf("saved banana32.png and banana32.bmp\n");}
                else if(k==SDLK_c){std::memcpy(undo,px,sizeof(px));std::memset(px,0,sizeof(px));}
                else if(k==SDLK_u){std::memcpy(px,undo,sizeof(px));}
                else if(k==SDLK_g){grid=!grid;}
                else if(k>=SDLK_0&&k<=SDLK_8){int n=k-SDLK_0;colour=n==0?0:n-1;}
            } else if(e.type==SDL_MOUSEBUTTONDOWN){
                int mx,my;SDL_GetMouseState(&mx,&my);
                if(my>=TOP){ // palette
                    int start=(CANVAS-8*SW)/2;
                    if(mx>=start&&mx<start+8*SW)colour=(mx-start)/SW;
                } else {
                    int x=mx/ZOOM,y=my/ZOOM;
                    std::memcpy(undo,px,sizeof(px));
                    if(e.button.button==SDL_BUTTON_RIGHT){erasing=true;drawing=true;line(px,x,y,x,y,0);}
                    else if(e.button.button==SDL_BUTTON_LEFT){erasing=false;drawing=true;line(px,x,y,x,y,palette[colour]);}
                    lastx=x;lasty=y;
                }
            } else if(e.type==SDL_MOUSEBUTTONUP){drawing=false;}
            else if(e.type==SDL_MOUSEMOTION&&drawing){
                int mx,my;SDL_GetMouseState(&mx,&my);
                if(my<TOP){int x=mx/ZOOM,y=my/ZOOM;line(px,lastx,lasty,x,y,erasing?0:palette[colour]);lastx=x;lasty=y;}
            }
        }
        SDL_SetRenderDrawColor(r,28,30,34,255);SDL_RenderClear(r);
        // checkerboard
        for(int y=0;y<N;y++)for(int x=0;x<N;x++){
            SDL_Rect q{x*ZOOM,y*ZOOM,ZOOM,ZOOM};
            Uint32 c=px[y][x];
            Uint8 rr=(c>>16)&255,gg=(c>>8)&255,bb=c&255,aa=(c>>24)&255;
            if(aa==0){rr=((x+y)&1)?62:48;gg=rr;bb=rr;}
            SDL_SetRenderDrawColor(r,rr,gg,bb,255);SDL_RenderFillRect(r,&q);
        }
        if(grid){SDL_SetRenderDrawColor(r,24,26,30,90);
            for(int i=0;i<=N;i++){SDL_RenderDrawLine(r,i*ZOOM,0,i*ZOOM,CANVAS);SDL_RenderDrawLine(r,0,i*ZOOM,CANVAS,i*ZOOM);}}
        SDL_SetRenderDrawColor(r,70,72,78,255);
        SDL_Rect bar{0,TOP,CANVAS,72};SDL_RenderFillRect(r,&bar);
        int start=(CANVAS-8*SW)/2;
        for(int i=0;i<8;i++){
            SDL_Rect q{start+i*SW+4,TOP+20,SW-8,SW-8};
            Uint32 c=palette[i];Uint8 aa=(c>>24)&255;
            if(aa==0){SDL_SetRenderDrawColor(r,150,150,150,255);SDL_RenderDrawRect(r,&q);}
            else{SDL_SetRenderDrawColor(r,(c>>16)&255,(c>>8)&255,c&255,255);SDL_RenderFillRect(r,&q);}
            if(i==colour){SDL_SetRenderDrawColor(r,255,255,255,255);SDL_Rect sel{q.x-2,q.y-2,q.w+4,q.h+4};SDL_RenderDrawRect(r,&sel);}
        }
        SDL_RenderPresent(r);
        SDL_Delay(10);
    }
    save_png("banana32.png",px);save_bmp("banana32.bmp",px);
    SDL_DestroyRenderer(r);SDL_DestroyWindow(win);SDL_Quit();
    return 0;
}
