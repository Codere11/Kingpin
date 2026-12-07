#include <cstdio>
#include "map.hpp"
#include "biomes.hpp"
#include "delivery.hpp"
#include <cmath>
#include <algorithm>
#include <vector>
#include <cstdint>
#include <string>
void draw5(SDL_Renderer*,const std::string&,int,int,int,Uint8,Uint8,Uint8);
static const int N=280;
static const float MIN_HALF=1200.0f,MAX_HALF=2400000.0f;
static const Uint8 PAPER[3]={72,66,54},OCEAN[3]={30,92,150},BORDER[3]={18,16,20};
static const Uint8 SNOW[3]={236,246,255},DESERT[3]={246,214,132},FOREST[3]={104,184,96},SAVANNA[3]={232,198,92};
static const Uint8 BARREN[3]={158,158,150},TROPICS[3]={42,178,96},FLOWER[3]={190,120,214},BLACK[3]={52,44,66},BLAST[3]={184,78,48},COLORFUL[3]={104,190,142},STONE[3]={150,144,132},CLAY[3]={186,132,100};
static const Uint8 TREE[3]={58,156,78},TRUNK[3]={126,88,50},CACTUS[3]={64,178,94},BANANA[3]={255,218,64},ACACIA[3]={190,174,78};
static const Uint8 FLOWER_P[3]={142,74,196},FLOWER_L[3]={204,142,240};
static void put(std::vector<Uint8>&p,int x,int y,const Uint8 c[3]){if(x<0||y<0||x>=N||y>=N)return;int o=(y*N+x)*4;p[o]=c[0];p[o+1]=c[1];p[o+2]=c[2];p[o+3]=255;}
static void line(std::vector<Uint8>&p,int x0,int y0,int x1,int y1,const Uint8 c[3]){int dx=std::abs(x1-x0),sx=x0<x1?1:-1,dy=-std::abs(y1-y0),sy=y0<y1?1:-1,err=dx+dy;for(;;){put(p,x0,y0,c);if(x0==x1&&y0==y1)break;int e2=2*err;if(e2>=dy){err+=dy;x0+=sx;}if(e2<=dx){err+=dx;y0+=sy;}}}
static int cls(const GroundSample&g){return g.biome;}
static void biome_col(int b,Uint8*c){
    if(b==-1){c[0]=30;c[1]=92;c[2]=150;return;}
    if(b==-2){c[0]=236;c[1]=210;c[2]=158;return;}
    static const Uint8 p[17][3]={
        {228,240,252},{150,174,104},{192,220,240},{128,198,82},{84,174,74},
        {66,144,84},{246,212,132},{232,198,92},{42,170,82},{158,158,150},
        {34,184,104},{196,128,222},{52,44,66},{184,78,48},{104,190,142},{150,144,132},{186,132,100}};
    c[0]=p[b][0];c[1]=p[b][1];c[2]=p[b][2];
}
static const Uint8* stroke(int b){if(b==0||b==2)return SNOW;if(b==6)return DESERT;if(b==7)return SAVANNA;if(b==9)return BARREN;if(b==10)return TROPICS;if(b==11)return FLOWER;if(b==12)return BLACK;if(b==13)return BLAST;if(b==14)return COLORFUL;if(b==15)return STONE;if(b==16)return CLAY;return FOREST;}
struct MapIcon { int w=0,h=0; std::vector<uint8_t> px; };
static MapIcon load_map_icon(const char*name){
    MapIcon o;char path[128];std::snprintf(path,sizeof(path),"map_icons/%s.bmp",name);
    SDL_Surface*raw=SDL_LoadBMP(path);if(!raw)return o;
    SDL_Surface*s=SDL_ConvertSurfaceFormat(raw,SDL_PIXELFORMAT_RGBA32,0);SDL_FreeSurface(raw);
    if(!s)return o;o.w=s->w;o.h=s->h;o.px.resize(o.w*o.h*4);
    for(int y=0;y<o.h;y++)for(int x=0;x<o.w;x++){
        Uint8 r,g,b,a;Uint32 c=((Uint32*)((Uint8*)s->pixels+y*s->pitch))[x];SDL_GetRGBA(c,s->format,&r,&g,&b,&a);
        int q=(y*o.w+x)*4;o.px[q]=r;o.px[q+1]=g;o.px[q+2]=b;o.px[q+3]=a;
    }
    SDL_FreeSurface(s);return o;
}
static void blit_icon(std::vector<Uint8>&p,const MapIcon&ic,int x,int y){
    for(int j=0;j<ic.h;j++)for(int i=0;i<ic.w;i++){
        const Uint8*c=&ic.px[(j*ic.w+i)*4];if(c[3]<16)continue;
        int xx=x+i-ic.w/2,yy=y+j-ic.h/2;if(xx<0||yy<0||xx>=N||yy>=N)continue;
        int o=(yy*N+xx)*4;p[o]=c[0];p[o+1]=c[1];p[o+2]=c[2];p[o+3]=255;
    }
}
static void screen_icon(SDL_Renderer*r,const MapIcon&ic,int x,int y,int sc){
    for(int j=0;j<ic.h;j++)for(int i=0;i<ic.w;i++){
        const Uint8*q=&ic.px[(j*ic.w+i)*4];if(q[3]<24)continue;
        SDL_Rect p{x+(i-ic.w/2)*sc,y+(j-ic.h/2)*sc,sc,sc};
        SDL_SetRenderDrawColor(r,q[0],q[1],q[2],255);SDL_RenderFillRect(r,&p);
    }
}
static void screen_icon_outlined(SDL_Renderer*r,const MapIcon&ic,int x,int y,int sc){
    // Black silhouette first, then the exact icon pixels on top.
    SDL_SetRenderDrawColor(r,8,7,7,255);
    for(int j=0;j<ic.h;j++)for(int i=0;i<ic.w;i++){
        if(ic.px[(j*ic.w+i)*4+3]<24)continue;
        SDL_Rect p{x+(i-ic.w/2)*sc-2,y+(j-ic.h/2)*sc-2,sc+4,sc+4};
        SDL_RenderFillRect(r,&p);
    }
    for(int j=0;j<ic.h;j++)for(int i=0;i<ic.w;i++){
        const Uint8*q=&ic.px[(j*ic.w+i)*4];if(q[3]<24)continue;
        SDL_Rect p{x+(i-ic.w/2)*sc,y+(j-ic.h/2)*sc,sc,sc};
        SDL_SetRenderDrawColor(r,q[0],q[1],q[2],255);SDL_RenderFillRect(r,&p);
    }
}
static void tree_icon(std::vector<Uint8>&p,int x,int y,bool snow){put(p,x,y+1,TRUNK);put(p,x+1,y+1,TRUNK);line(p,x-3,y+1,x+4,y+1,snow?SNOW:TREE);line(p,x-2,y,x+3,y,snow?SNOW:TREE);put(p,x,y-1,snow?SNOW:TREE);put(p,x+1,y-1,snow?SNOW:TREE);}
static void black_tree(std::vector<Uint8>&p,int x,int y){const Uint8 t[3]={42,38,44},c[3]={34,30,38};put(p,x,y+1,t);put(p,x+1,y+1,t);line(p,x-3,y+1,x+4,y+1,c);line(p,x-2,y,x+3,y,c);put(p,x,y-1,c);}
static void cactus(std::vector<Uint8>&p,int x,int y){put(p,x,y-3,CACTUS);put(p,x+1,y-3,CACTUS);put(p,x,y-2,CACTUS);put(p,x+1,y-2,CACTUS);put(p,x,y-1,CACTUS);put(p,x+1,y-1,CACTUS);put(p,x,y,CACTUS);put(p,x+1,y,CACTUS);put(p,x-2,y-1,CACTUS);put(p,x+2,y-1,CACTUS);}
static void acacia(std::vector<Uint8>&p,int x,int y){put(p,x,y+1,TRUNK);put(p,x+1,y+1,TRUNK);line(p,x-4,y+1,x+5,y+1,ACACIA);line(p,x-2,y-2,x+3,y-2,ACACIA);line(p,x-3,y,x+4,y,const_cast<Uint8*>(SNOW));}
static void banana_icon(std::vector<Uint8>&p,int x,int y){put(p,x-3,y,BANANA);put(p,x-2,y-1,BANANA);put(p,x-1,y-2,BANANA);put(p,x,y-2,BANANA);put(p,x+1,y-1,BANANA);put(p,x+2,y,BANANA);}
static void flower_icon(std::vector<Uint8>&p,int x,int y){put(p,x,y,FLOWER_P);put(p,x-2,y-1,FLOWER_P);put(p,x+2,y-1,FLOWER_P);put(p,x-1,y+1,FLOWER_P);put(p,x+1,y+1,FLOWER_P);put(p,x,y-2,FLOWER_L);}
static const char* crop_product_name(int k){
    static const char*names[22]={"WHEAT","TOBACCO","BERRIES","MUSHROOM","CACTUS","AGAVE","COTTON","CHILI","HARDBERRY","PIPELEAF","BANANA","COCOA","","","","","HIGHFLOWER","HONEYFLOWER","BLACKBERRY","BLACK RESIN","BOOM BERRY","POMEGRENADE"};
    return (k>=0&&k<22)?names[k]:"";
}
static const char* style_product_name(int id){
    static const char*names[16]={
        "CHILI BEER","CHILI MEZCAL","STEEL ALE","STEELWORM","BANANALE","BRAGGOT","CHOCOLATE STOUT","BANANA BREAD",
        "HONEY TOAST","BERRY TART","MEAT PIE","CHILI CHOCOLATE","HONEY CIGAR","HIGHFLOWER TEA","MELOMEL","CACTUS MEAD"};
    return (id>=67&&id<=82)?names[id-67]:"";
}
static void ship_icon(SDL_Renderer*r,int px,int py){
    // Exact Python map._ship_icon: brown hull, mast, cream sail, grey edging.
    auto tri=[&](float ax,float ay,float bx,float by,float cx,float cy,Uint8 cr,Uint8 cg,Uint8 cb){
        SDL_Vertex v[3];
        v[0].position={ax,ay};v[1].position={bx,by};v[2].position={cx,cy};
        for(int i=0;i<3;i++){v[i].color={cr,cg,cb,255};v[i].tex_coord={0,0};}
        SDL_RenderGeometry(r,nullptr,v,3,nullptr,0);
    };
    auto line2=[&](int x0,int y0,int x1,int y1,Uint8 cr,Uint8 cg,Uint8 cb){
        SDL_SetRenderDrawColor(r,cr,cg,cb,255);
        SDL_RenderDrawLine(r,x0,y0,x1,y1);SDL_RenderDrawLine(r,x0+1,y0,x1+1,y1);
    };
    // hull: (px-13,py+3) -> (px+13,py+3) -> (px+8,py+9) -> (px-8,py+9)
    tri(px-13,py+3,px+13,py+3,px+8,py+9,116,86,56);
    tri(px-13,py+3,px+8,py+9,px-8,py+9,116,86,56);
    line2(px,py-12,px,py+4,70,54,38);
    tri(px+2,py-12,px+13,py-2,px+2,py+3,238,234,218);
    // thin edging on the sail
    SDL_SetRenderDrawColor(r,170,160,140,255);
    SDL_RenderDrawLine(r,px+2,py-12,px+13,py-2);
    SDL_RenderDrawLine(r,px+13,py-2,px+2,py+3);
    SDL_RenderDrawLine(r,px+2,py+3,px+2,py-12);
}
static void rock_icon(std::vector<Uint8>&p,int x,int y){const Uint8 d[3]={66,66,64},m[3]={116,116,112},l[3]={174,174,168};line(p,x-4,y+2,x-2,y-1,m);line(p,x-2,y-1,x+2,y-3,m);line(p,x+2,y-3,x+4,y,m);line(p,x+4,y,x+4,y+2,m);line(p,x-4,y+2,x+4,y+2,d);line(p,x-3,y-1,x-1,y-3,l);}
static void player_marker(SDL_Renderer*r,int x,int y,float yaw,int scale){
    float fx=std::cos(yaw),fy=std::sin(yaw),px=-fy,py=fx;
    int tx=x+(int)(fx*scale*1.5f),ty=y+(int)(fy*scale*1.5f);
    int ax=x-(int)(fx*scale*.7f)+(int)(px*scale*.8f),ay=y-(int)(fy*scale*.7f)+(int)(py*scale*.8f);
    int bx=x-(int)(fx*scale*.7f)-(int)(px*scale*.8f),by=y-(int)(fy*scale*.7f)-(int)(py*scale*.8f);
    SDL_Vertex v[3];v[0].position={(float)tx,(float)ty};v[1].position={(float)ax,(float)ay};v[2].position={(float)bx,(float)by};
    for(int i=0;i<3;i++){v[i].color={250,248,238,255};v[i].tex_coord={0,0};}
    SDL_RenderGeometry(r,nullptr,v,3,nullptr,0);
    SDL_SetRenderDrawColor(r,16,14,12,255);
    SDL_RenderDrawLine(r,tx,ty,ax,ay);SDL_RenderDrawLine(r,ax,ay,bx,by);SDL_RenderDrawLine(r,bx,by,tx,ty);
}
static void map_geom(int W,int H,int&x0,int&y0,int&size){
    size=std::min(W-120,H-120);x0=W/2-size/2;y0=H/2-size/2;
}
static void order_list_geom(int&ox,int&oy,int&ow,int&rowh){ox=18;oy=78;ow=300;rowh=28;}
static void order_editor_geom(int W,int H,int&ex,int&ey,int&ew,int&eh){
    ew=360;eh=294;ex=W-ew-18;ey=H-eh-78;
}
int MapSystem::hit_settlement(int x,int y,int W,int H,const SettlementSystem&settlements) const{
    int x0,y0,size;map_geom(W,H,x0,y0,size);
    if(x<x0||y<y0||x>x0+size||y>y0+size)return -1;
    for(int i=0;i<settlements.count();i++){
        const Settlement*s=settlements.get(i);if(!s)continue;
        if(logistics_&&!s->conquered)continue;
        int mx=x0+(int)((s->x-(cx_-half_))/(2*half_)*size);
        int my=y0+(int)((s->y-(cy_-half_))/(2*half_)*size);
        if(std::abs(x-mx)<=22&&std::abs(y-my)<=22)return i;
    }
    return -1;
}
bool MapSystem::hit_ship(int x,int y,int W,int H,float ship_x,float ship_y) const{
    int x0,y0,size;map_geom(W,H,x0,y0,size);
    int sx=x0+(int)((ship_x-(cx_-half_))/(2*half_)*size);
    int sy=y0+(int)((ship_y-(cy_-half_))/(2*half_)*size);
    sx=std::clamp(sx,x0+14,x0+size-14);sy=std::clamp(sy,y0+14,y0+size-14);
    return std::abs(x-sx)<=22&&std::abs(y-sy)<=22;
}
void MapSystem::mouse_down(int x,int y,int W,int H,const SettlementSystem&settlements,float ship_x,float ship_y){
    if(!open_)return;mouse_x_=x;mouse_y_=y;
    int bw=210,bh=40,bx=W/2-bw/2,by=H-58;
    if(x>=bx&&x<bx+bw&&y>=by&&y<by+bh){logistics_=!logistics_;selected_order_=-1;dragging_=false;drag_from_=-1;return;}
    if(!logistics_)return;
    if(selected_order_>=0&&delivery_&&delivery_->get(selected_order_)){
        int ex,ey,ew,eh;order_editor_geom(W,H,ex,ey,ew,eh);
        int ty=ey+66,gy=ey+108,ay=ey+150;
        if(x>=ex+16&&x<ex+166&&y>=ty&&y<ty+30){DeliveryOrder*oo=delivery_->get_mut(selected_order_);if(oo)oo->indefinite=false;return;}
        if(x>=ex+174&&x<ex+344&&y>=ty&&y<ty+30){DeliveryOrder*oo=delivery_->get_mut(selected_order_);if(oo)oo->indefinite=true;return;}
        if(x>=ex+16&&x<ex+50&&y>=gy&&y<gy+30){delivery_->cycle_item(selected_order_,-1);return;}
        if(x>=ex+310&&x<ex+344&&y>=gy&&y<gy+30){delivery_->cycle_item(selected_order_,1);return;}
        if(x>=ex+16&&x<ex+50&&y>=ay&&y<ay+30){delivery_->adjust_amount(selected_order_,-1);return;}
        if(x>=ex+58&&x<ex+92&&y>=ay&&y<ay+30){delivery_->adjust_amount(selected_order_,1);return;}
        if(x>=ex+100&&x<ex+162&&y>=ay&&y<ay+30){delivery_->set_max(selected_order_);return;}
        if(x>=ex+100&&x<ex+260&&y>=ey+224&&y<ey+224+36){selected_order_=-1;return;}
    }
    int ox,oy,ow,rowh;order_list_geom(ox,oy,ow,rowh);
    if(delivery_&&x>=ox&&x<ox+ow&&y>=oy+21&&y<oy+21+rowh*8){
        int row=(y-(oy+21))/rowh;int shown=0;
        for(int i=0;i<delivery_->count();i++){
            const DeliveryOrder*o=delivery_->get(i);if(!o||!o->active)continue;
            if(shown++==row){selected_order_=i;return;}
        }
        return;
    }
    int si=hit_settlement(x,y,W,H,settlements);
    if(si>=0){drag_from_=si;dragging_=true;selected_order_=-1;}
}
void MapSystem::mouse_up(int x,int y,int W,int H,const SettlementSystem&settlements,float ship_x,float ship_y){
    if(!open_||!dragging_)return;mouse_x_=x;mouse_y_=y;
    int from=drag_from_;dragging_=false;drag_from_=-1;
    if(!delivery_||from<0)return;
    int si=hit_settlement(x,y,W,H,settlements);int to=-1;
    if(si>=0){if(si==from)return;to=si;}
    else if(!hit_ship(x,y,W,H,ship_x,ship_y))return;
    int id=delivery_->create_order(from,to);
    if(id<=0)return;
    selected_order_=delivery_->count()-1;
}
void MapSystem::toggle(float px,float py){open_=!open_;if(!open_){dragging_=false;drag_from_=-1;}if(open_){cx_=px;cy_=py;half_=120000.0f;}}
void MapSystem::click(int x,int y,int W,int H){
    if(!open_)return;mouse_x_=x;mouse_y_=y;
    int bw=210,bh=40,bx=W/2-bw/2,by=H-58;
    if(x>=bx&&x<bx+bw&&y>=by&&y<by+bh)logistics_=!logistics_;
}
void MapSystem::zoom(float factor){
    if(!open_)return;
    half_=std::clamp(half_/factor,MIN_HALF,MAX_HALF);
}
void MapSystem::update(float px,float py,float dt){
    if(!open_)return;
    const Uint8*k=SDL_GetKeyboardState(nullptr);float sp=half_*0.9f*dt;
    if(k[SDL_SCANCODE_A]||k[SDL_SCANCODE_LEFT])cx_-=sp;
    if(k[SDL_SCANCODE_D]||k[SDL_SCANCODE_RIGHT])cx_+=sp;
    if(k[SDL_SCANCODE_W]||k[SDL_SCANCODE_UP])cy_-=sp;
    if(k[SDL_SCANCODE_S]||k[SDL_SCANCODE_DOWN])cy_+=sp;
    if(k[SDL_SCANCODE_Q])half_=std::min(MAX_HALF,half_*1.03f);
    if(k[SDL_SCANCODE_E])half_=std::max(MIN_HALF,half_/1.03f);
    if(k[SDL_SCANCODE_C]){cx_=px;cy_=py;}
    half_=std::clamp(half_,MIN_HALF,MAX_HALF);
    float lim=std::max(0.0f,2400000.0f-half_);cx_=std::clamp(cx_,-lim,lim);cy_=std::clamp(cy_,-lim,lim);
}
void MapSystem::draw_minimap(SDL_Renderer*r,int W,int H,float px,float py,float yaw,const SettlementSystem&settlements){
    const int MN=64;const float half=10000.0f;
    if(!mini_tex_||std::hypot(px-mini_px_,py-mini_py_)>600.0f){
        mini_px_=px;mini_py_=py;
        std::vector<Uint8> p(MN*MN*4,0);std::vector<int> c(MN*MN);
        for(int j=0;j<MN;j++)for(int i=0;i<MN;i++){
            float wx=px-half+(i+.5f)*2*half/MN,wy=py-half+(j+.5f)*2*half/MN;
            GroundSample g;bp_ground_sample(wx,wy,(int)seed_,0,0,0,&g);Uint8 rgb[3];biome_col(g.biome,rgb);
            c[j*MN+i]=g.biome;int o=(j*MN+i)*4;p[o]=rgb[0];p[o+1]=rgb[1];p[o+2]=rgb[2];p[o+3]=255;
        }
        static MapIcon sn=load_map_icon("snowtree"),fr=load_map_icon("forest"),bt=load_map_icon("blacktree"),bl=load_map_icon("blasttree"),ca=load_map_icon("cactus"),ac=load_map_icon("acacia"),pa=load_map_icon("palm"),fl=load_map_icon("flower"),ro=load_map_icon("rock"),rgb=load_map_icon("rgbtree"),sc=load_map_icon("stoneclump"),cc=load_map_icon("clayclump");
        auto blitMini=[&](const MapIcon&ic,int x,int y){
            for(int j=0;j<ic.h;j++)for(int i=0;i<ic.w;i++){
                const Uint8*q=&ic.px[(j*ic.w+i)*4];if(q[3]<24)continue;
                int xx=x+i-ic.w/2,yy=y+j-ic.h/2;if(xx<0||yy<0||xx>=MN||yy>=MN)continue;
                int o=(yy*MN+xx)*4;p[o]=q[0];p[o+1]=q[1];p[o+2]=q[2];p[o+3]=255;
            }
        };
        for(int j=8;j<MN;j+=14)for(int i=8;i<MN;i+=14){
            int b=c[j*MN+i];if(b<0)continue;const MapIcon*ic=&fr;
            if(b==0||b==2)ic=&sn;else if(b==6)ic=&ca;else if(b==7)ic=&ac;else if(b==9)ic=&ro;else if(b==10)ic=&pa;else if(b==11)ic=&fl;else if(b==12)ic=&bt;else if(b==13)ic=&bl;else if(b==14)ic=&rgb;else if(b==15)ic=&sc;else if(b==16)ic=&cc;
            blitMini(*ic,i,j);
        }
        // round alpha mask
        for(int j=0;j<MN;j++)for(int i=0;i<MN;i++){
            float dx=(i+.5f)-MN*.5f,dy=(j+.5f)-MN*.5f;
            if(dx*dx+dy*dy>MN*.5f*MN*.5f)p[(j*MN+i)*4+3]=0;
        }
        if(!mini_tex_)mini_tex_=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,MN,MN);
        SDL_UpdateTexture(mini_tex_,nullptr,p.data(),MN*4);SDL_SetTextureBlendMode(mini_tex_,SDL_BLENDMODE_BLEND);
    }
    int size=176,x0=18,y0=18,cx=x0+size/2,cy=y0+size/2;
    // circular dark backing
    for(int y=0;y<size;y++){
        float dy=(y-size/2.0f)/(size/2.0f);float span=std::sqrt(std::max(0.0f,1.0f-dy*dy))*size/2.0f;
        SDL_RenderDrawLine(r,cx-(int)span,cy-size/2+y,cx+(int)span,cy-size/2+y);
    }
    SDL_SetRenderDrawColor(r,214,176,92,255);
    SDL_Rect dst{x0,y0,size,size};SDL_RenderCopy(r,mini_tex_,nullptr,&dst);
    // gold circular border
    for(int i=0;i<72;i++){float a0=i*6.2831853f/72,a1=(i+1)*6.2831853f/72;SDL_RenderDrawLine(r,cx+(int)(std::cos(a0)*size/2),cy+(int)(std::sin(a0)*size/2),cx+(int)(std::cos(a1)*size/2),cy+(int)(std::sin(a1)*size/2));}
    player_marker(r,cx,cy,yaw,9);
    static MapIcon minicamp=load_map_icon("campfire"),miniflag=load_map_icon("flag");
    for(int i=0;i<settlements.count();i++){const Settlement*s=settlements.get(i);if(!s)continue;
        float dx=s->x-px,dy=s->y-py;if(std::fabs(dx)>half||std::fabs(dy)>half)continue;
        int sx=cx+(int)(dx/(2*half)*size),sy=cy+(int)(dy/(2*half)*size);
        float ddx=sx-cx,ddy=sy-cy;if(ddx*ddx+ddy*ddy>(size*.5f-12)*(size*.5f-12))continue;
        screen_icon_outlined(r,s->conquered?miniflag:minicamp,sx,sy,1);
    }
}

void MapSystem::draw(SDL_Renderer*r,int W,int H,float px,float py,float yaw,const SettlementSystem&settlements,float ship_x,float ship_y){
    if(!open_)return;
    if(!tex_||cache_cx_!=cx_||cache_cy_!=cy_||cache_half_!=half_){
        cache_cx_=cx_;cache_cy_=cy_;cache_half_=half_;
        std::vector<Uint8>p(N*N*4,0);std::vector<int>c(N*N);
        // Sample a coarser biome lattice, then fill its blocks.  This keeps
        // biomes clumped on the chart instead of showing per-cell noise.
        const int CH=1; const int CN=N/CH;
        std::vector<int> coarse(CN*CN);
        float step=2*half_/N,x0=cx_-half_,y0=cy_-half_;
        for(int cj=0;cj<CN;cj++)for(int ci=0;ci<CN;ci++){
            float wx=x0+(ci*CH+CH*.5f)*step,wy=y0+(cj*CH+CH*.5f)*step;
            GroundSample g;bp_ground_sample(wx,wy,(int)seed_,0,0,0,&g);coarse[cj*CN+ci]=cls(g);
        }
        for(int j=0;j<N;j++)for(int i=0;i<N;i++){
            int ci=(i/CH),cj=(j/CH);int cc=coarse[cj*CN+ci];c[j*N+i]=cc;Uint8 rgb[3];biome_col(cc,rgb);put(p,i,j,rgb);
        }
        for(int j=0;j<N;j++)for(int i=0;i<N;i++){
            int k=c[j*N+i];if(i+1<N&&c[j*N+i+1]!=k){put(p,i,j,BORDER);put(p,i+1,j,BORDER);}
            if(j+1<N&&c[(j+1)*N+i]!=k){put(p,i,j,BORDER);put(p,i,j+1,BORDER);}
        }
        // sparse grass/sand/snow strokes, exact map.py language
        for(int j=1;j<N;j+=4)for(int i=1;i<N;i+=4){
            int k=c[j*N+i];const Uint8*cc=stroke(k);
            if(k>=0)line(p,i,j,i+2,j,cc);
        }
        // exact Python map icons
        static MapIcon isnow=load_map_icon("snowtree"),iforest=load_map_icon("forest"),iblack=load_map_icon("blacktree"),iblast=load_map_icon("blasttree"),icactus=load_map_icon("cactus"),iacacia=load_map_icon("acacia"),ipalm=load_map_icon("palm"),iflower=load_map_icon("flower"),irock=load_map_icon("rock"),irgb=load_map_icon("rgbtree"),isc=load_map_icon("stoneclump"),icc=load_map_icon("clayclump");
        for(int j=8;j<N;j+=24)for(int i=8;i<N;i+=24){
            int k=c[j*N+i];if(k<0)continue;const MapIcon*ic=nullptr;
            if(k==0||k==2)ic=&isnow;else if(k==6)ic=&icactus;else if(k==7)ic=&iacacia;else if(k==9)ic=&irock;else if(k==10)ic=&ipalm;else if(k==11)ic=&iflower;else if(k==12)ic=&iblack;else if(k==13)ic=&iblast;else if(k==14)ic=&irgb;else if(k==15)ic=&isc;else if(k==16)ic=&icc;else ic=&iforest;
            if(ic)blit_icon(p,*ic,i,j);
        }
        if(!tex_)tex_=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,N,N);
        SDL_UpdateTexture(tex_,nullptr,p.data(),N*4);SDL_SetTextureBlendMode(tex_,SDL_BLENDMODE_BLEND);
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"0");
    }
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r,20,19,18,235);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(r,&full);
    int size=std::min(W-120,H-120),x0=W/2-size/2,y0=H/2-size/2;
    SDL_Rect panel{x0-10,y0-10,size+20,size+20};
    SDL_SetRenderDrawColor(r,logistics_?36:58,logistics_?38:50,logistics_?43:38,255);SDL_RenderFillRect(r,&panel);
    SDL_SetRenderDrawColor(r,logistics_?102:150,logistics_?106:116,logistics_?112:70,255);SDL_RenderDrawRect(r,&panel);
    SDL_Rect src{0,0,N,N},dst{x0,y0,size,size};
    if(logistics_){
        // Logistics is a planning board, not a second terrain map.  A clean
        // charcoal field keeps flags, names and hover cards readable without
        // drawing the old biome chart underneath them.
        SDL_SetRenderDrawColor(r,30,32,36,255);SDL_RenderFillRect(r,&dst);
        SDL_SetRenderDrawColor(r,43,46,52,255);
        for(int gx=x0;gx<=x0+size;gx+=32)SDL_RenderDrawLine(r,gx,y0,gx,y0+size);
        for(int gy=y0;gy<=y0+size;gy+=32)SDL_RenderDrawLine(r,x0,gy,x0+size,gy);
    }else{
        SDL_RenderCopy(r,tex_,&src,&dst);
    }
    SDL_SetRenderDrawColor(r,logistics_?102:150,logistics_?106:116,logistics_?112:70,255);SDL_RenderDrawRect(r,&dst);
    auto mapxy=[&](float wx,float wy,int&mx,int&my){mx=x0+(int)((wx-(cx_-half_))/(2*half_)*size);my=y0+(int)((wy-(cy_-half_))/(2*half_)*size);};
    int mx,my;mapxy(px,py,mx,my);
    if(delivery_&&logistics_){
        for(int i=0;i<delivery_->count();i++){
            const DeliveryOrder*o=delivery_->get(i);if(!o||!o->active)continue;
            const Settlement*s=settlements.get(o->from);if(!s)continue;
            int ax,ay,bx,by;mapxy(s->x,s->y,ax,ay);
            mapxy(delivery_->target_x(*o),delivery_->target_y(*o),bx,by);
            ax=std::clamp(ax,x0+8,x0+size-8);ay=std::clamp(ay,y0+8,y0+size-8);
            bx=std::clamp(bx,x0+8,x0+size-8);by=std::clamp(by,y0+8,y0+size-8);
            SDL_SetRenderDrawColor(r,o->indefinite?104:224,o->indefinite?190:172,o->indefinite?228:82,230);
            SDL_RenderDrawLine(r,ax,ay,bx,by);
            int hx=(ax+bx)/2,hy=(ay+by)/2;
            draw5(r,"ORDER "+std::to_string(o->id),hx-14,hy-14,1,244,238,214);
        }
    }
    if(mx>=x0&&mx<=x0+size&&my>=y0&&my<=y0+size)player_marker(r,mx,my,yaw,10);
    static MapIcon camp=load_map_icon("campfire"),flag=load_map_icon("flag");
    int hover_si=-1;
    for(int i=0;i<settlements.count();i++){const Settlement*s=settlements.get(i);if(!s)continue;
        if(logistics_&&!s->conquered)continue;
        mapxy(s->x,s->y,mx,my);
        if(mx<x0+12||mx>x0+size-12||my<y0+12||my>y0+size-12)continue;
        screen_icon_outlined(r,s->conquered?flag:camp,mx,my,2);
        if(logistics_&&s->conquered&&std::abs(mouse_x_-mx)<=18&&std::abs(mouse_y_-my)<=18)hover_si=i;
        if(s->conquered){
            std::string nm=s->name;if(nm.empty())nm="SETTLEMENT "+std::to_string(i+1);
            for(char&c:nm)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');
            int tw=(int)nm.size()*6-1;int tx=mx-tw/2,ty=my+14;
            for(int oy=-1;oy<=1;oy++)for(int ox=-1;ox<=1;ox++)if(ox||oy)draw5(r,nm,tx+ox,ty+oy,1,8,7,7);
            draw5(r,nm,tx,ty,1,245,241,228);
        }
    }
    // The ship is part of both the normal chart and the Logistics board.  It
    // is deliberately drawn even when the settlement filter hides every camp.
    {
        int sx,sy;mapxy(ship_x,ship_y,sx,sy);
        sx=std::clamp(sx,x0+14,x0+size-14);sy=std::clamp(sy,y0+14,y0+size-14);
        ship_icon(r,sx,sy);
    }
    if(dragging_&&drag_from_>=0&&logistics_){
        const Settlement*s=settlements.get(drag_from_);
        if(s){int ax,ay;mapxy(s->x,s->y,ax,ay);SDL_SetRenderDrawColor(r,244,206,92,220);SDL_RenderDrawLine(r,ax,ay,mouse_x_,mouse_y_);}
    }
    bool ui_hover=false;
    int ox,oy,ow,rowh;order_list_geom(ox,oy,ow,rowh);
    int ex,ey,ew,eh;order_editor_geom(W,H,ex,ey,ew,eh);
    if(delivery_&&logistics_){
        // Order list. The drag path creates the first row; clicking a row opens
        // its editor without losing the visual route on the board.
        SDL_Rect lp{ox,oy,ow,rowh*8+22};SDL_SetRenderDrawColor(r,22,24,28,235);SDL_RenderFillRect(r,&lp);
        SDL_SetRenderDrawColor(r,102,106,112,255);SDL_RenderDrawRect(r,&lp);
        draw5(r,"DELIVERY ORDERS",ox+10,oy+5,1,206,184,122);
        int row=0;
        for(int i=0;i<delivery_->count()&&row<8;i++){
            const DeliveryOrder*o=delivery_->get(i);if(!o||!o->active)continue;
            std::string src=delivery_->settlement_label(o->from),dst=o->to<0?"SHIP":delivery_->settlement_label(o->to);
            for(char&c:src)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');for(char&c:dst)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');
            if(src.size()>12)src.resize(12);if(dst.size()>12)dst.resize(12);
            std::string goods=delivery_->item_label(o->item);std::string amt=o->amount<0?"MAX":std::to_string(o->amount);
            std::string line="ORDER "+std::to_string(o->id)+" "+src+" TO "+dst;
            if((int)line.size()>44)line.resize(44);
            int ry=oy+21+row*rowh;
            if(i==selected_order_){SDL_Rect sel{ox+4,ry-2,ow-8,rowh-2};SDL_SetRenderDrawColor(r,44,70,98,255);SDL_RenderFillRect(r,&sel);}
            draw5(r,line,ox+8,ry+2,1,232,226,208);
            draw5(r,goods+"  "+amt,ox+8,ry+14,1,174,194,176);
            row++;
        }
        if(row==0)draw5(r,"DRAG SETTLEMENT TO SETTLEMENT OR SHIP",ox+10,oy+34,1,170,164,148);
        if(mouse_x_>=ox&&mouse_x_<ox+ow&&mouse_y_>=oy&&mouse_y_<oy+rowh*8+22)ui_hover=true;
    }
    if(delivery_&&logistics_&&selected_order_>=0){
        DeliveryOrder*o=delivery_->get_mut(selected_order_);
        if(o&&o->active){
            ui_hover=true;
            SDL_Rect ep{ex,ey,ew,eh};SDL_SetRenderDrawColor(r,28,30,35,248);SDL_RenderFillRect(r,&ep);
            SDL_SetRenderDrawColor(r,214,176,92,255);SDL_RenderDrawRect(r,&ep);
            char hb[32];std::snprintf(hb,sizeof(hb),"ORDER %d",o->id);draw5(r,hb,ex+14,ey+10,2,245,238,214);
            std::string src=delivery_->settlement_label(o->from),dst=o->to<0?"SHIP":delivery_->settlement_label(o->to);
            for(char&c:src)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');for(char&c:dst)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');
            if(src.size()>28)src.resize(28);if(dst.size()>28)dst.resize(28);
            draw5(r,"FROM: "+src,ex+14,ey+38,1,196,188,170);
            draw5(r,"TO:   "+dst,ex+14,ey+52,1,196,188,170);
            int ty=ey+66,gy=ey+108,ay=ey+150;
            auto button=[&](int x,int y,int w,int h,const std::string&t,bool on){
                SDL_SetRenderDrawColor(r,on?66:42,on?78:44,on?48:50,255);SDL_Rect b{x,y,w,h};SDL_RenderFillRect(r,&b);
                SDL_SetRenderDrawColor(r,on?232:120,on?190:108,on?100:68,255);SDL_RenderDrawRect(r,&b);
                draw5(r,t,x+8,y+8,1,238,230,210);
            };
            button(ex+16,ty,150,30,"ONCE",!o->indefinite);
            button(ex+174,ty,170,30,"INDEFINITE",o->indefinite);
            draw5(r,"GOODS:",ex+14,gy-18,1,206,184,122);
            button(ex+16,gy,34,30,"<",false);button(ex+310,gy,34,30,">",false);
            std::string gl=delivery_->item_label(o->item);if(o->item<=0)gl="NONE";
            if(gl.size()>31)gl.resize(31);draw5(r,gl,ex+58,gy+8,1,238,230,210);
            draw5(r,"AMOUNT:",ex+14,ay-18,1,206,184,122);
            button(ex+16,ay,34,30,"-",false);button(ex+58,ay,34,30,"+",false);button(ex+100,ay,62,30,"MAX",o->amount<0);
            std::string am=o->amount<0?"MAX":std::to_string(o->amount);
            draw5(r,am,ex+176,ay+8,1,238,230,210);
            button(ex+100,ey+224,160,36,"DONE",false);
            draw5(r,"ONCE = ONE TRIP   INDEFINITE = REPEAT",ex+14,ey+270,1,158,154,142);
        }else selected_order_=-1;
    }
    int bw=210,bh=40,bx=W/2-bw/2,by=H-58;
    bool button_hover=mouse_x_>=bx&&mouse_x_<bx+bw&&mouse_y_>=by&&mouse_y_<by+bh;
    if(hover_si>=0&&!button_hover&&!ui_hover){
        const Settlement*s=settlements.get(hover_si);
        std::vector<std::string> products;
        auto add_product=[&](int kind){
            const char*n=crop_product_name(kind);if(!n[0])return;
            std::string v=n;for(char&c:v)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');
            if(std::find(products.begin(),products.end(),v)==products.end())products.push_back(v);
        };
        if(s)for(const auto&f:s->fields){
            if(!f.active)continue;
            int k=f.target_kind>=0?f.target_kind:f.kind;add_product(k);
        }
        if(s){add_product(s->food_kind);add_product(s->leaf_kind);
            for(int id=67;id<=82;id++)if(s->known_styles&(1u<<(id-67))){
                const char*n=style_product_name(id);if(n[0]){std::string v=n;if(std::find(products.begin(),products.end(),v)==products.end())products.push_back(v);}
            }
        }
        int cols=products.size()>8?2:1;int rows=std::max(1,(int)((products.size()+cols-1)/cols));
        int tw=cols==2?390:300,th=98+rows*14;
        int tx=mouse_x_+24,ty=mouse_y_+22;
        if(tx+tw>W-12)tx=mouse_x_-tw-24;if(ty+th>H-76)ty=mouse_y_-th-22;
        tx=std::max(12,std::min(tx,W-tw-12));ty=std::max(12,std::min(ty,H-th-76));
        SDL_Rect shadow{tx+5,ty+5,tw,th};SDL_SetRenderDrawColor(r,8,7,7,225);SDL_RenderFillRect(r,&shadow);
        SDL_Rect tip{tx,ty,tw,th};SDL_SetRenderDrawColor(r,34,30,24,248);SDL_RenderFillRect(r,&tip);
        SDL_SetRenderDrawColor(r,214,176,92,255);SDL_RenderDrawRect(r,&tip);
        std::string nm=s?s->name:"SETTLEMENT";if(nm.empty())nm="SETTLEMENT "+std::to_string(hover_si+1);for(char&c:nm)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');
        draw5(r,nm,tx+12,ty+10,2,245,238,214);
        draw5(r,"PRODUCES:",tx+12,ty+34,1,206,184,122);
        if(products.empty())draw5(r,"NONE RECORDED",tx+20,ty+50,1,178,168,148);
        else{
            int colw=cols==2?190:0;int rowh=14;
            for(size_t j=0;j<products.size();j++){
                int c=(int)j/rows,rr=(int)j%rows;
                draw5(r,"- "+products[j],tx+20+c*colw,ty+50+rr*rowh,1,226,216,192);
            }
        }
        int dy=ty+50+rows*14+5;
        SDL_SetRenderDrawColor(r,120,100,62,255);SDL_RenderDrawLine(r,tx+12,dy,tx+tw-12,dy);
        char dm[64];std::snprintf(dm,sizeof(dm),"DELIVERYMEN: %d",s?s->jobs[5]:0);
        draw5(r,dm,tx+12,dy+8,2,238,224,190);
        char ex[64];std::snprintf(ex,sizeof(ex),"EXPLOSIVENESS +%d%%",s?(int)std::lround(s->explosiveness*100.0f):0);
        draw5(r,ex,tx+12,dy+24,1,(s&&s->explosiveness>0.0f)?248:150,(s&&s->explosiveness>0.0f)?152:148,(s&&s->explosiveness>0.0f)?56:132);
    }
    // Lower-screen Logistics toggle.  This is only a view filter for now;
    // delivery routes and their configuration will be added later.
    SDL_Rect bshadow{bx+4,by+4,bw,bh};SDL_SetRenderDrawColor(r,8,7,7,220);SDL_RenderFillRect(r,&bshadow);
    SDL_SetRenderDrawColor(r,button_hover?54:40,button_hover?58:38,button_hover?40:30,255);SDL_Rect bb{bx,by,bw,bh};SDL_RenderFillRect(r,&bb);
    SDL_SetRenderDrawColor(r,button_hover?238:176,button_hover?204:144,button_hover?110:82,255);SDL_RenderDrawRect(r,&bb);
    draw5(r,"LOGISTICS",bx+16,by+13,2,238,224,190);
    draw5(r,logistics_?"ON":"OFF",bx+150,by+13,2,logistics_?126:158,logistics_?218:150,logistics_?112:132);
    // custom cursor
    SDL_SetRenderDrawColor(r,245,240,220,255);
    SDL_RenderDrawLine(r,mouse_x_,mouse_y_,mouse_x_+16,mouse_y_+5);
    SDL_RenderDrawLine(r,mouse_x_+16,mouse_y_+5,mouse_x_+7,mouse_y_+14);
    SDL_RenderDrawLine(r,mouse_x_+7,mouse_y_+14,mouse_x_,mouse_y_);
    SDL_SetRenderDrawColor(r,20,20,24,255);
    SDL_RenderDrawLine(r,mouse_x_+2,mouse_y_+2,mouse_x_+12,mouse_y_+6);
}
