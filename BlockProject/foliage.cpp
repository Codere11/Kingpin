#include "fov.hpp"
#include "foliage.hpp"
#include "gl_scene.hpp"
#include "biomes.hpp"
#include <cmath>
#include <vector>
#include <algorithm>
#include <cstdint>

static inline uint32_t fh(uint32_t x,uint32_t y,uint32_t s){
    uint32_t h=x*374761393u+y*668265263u+s*2654435761u;
    h=(h^(h>>13))*1274126177u;h^=h>>16;return h;
}
static inline uint8_t c8(float v){return (uint8_t)std::clamp((int)v,0,255);}

namespace {
struct Ctx {
    const FoliageCamera*cam; int W,H;
    float f,fx,fy,fz,rx,ry,ux,uy,uz;
    // voxel box with near-plane clipping (same scheme as the crop/voxel boxes)
    void box(std::vector<SceneTri>&out,float x,float y,float z,float w,float h,float d,
             uint8_t r,uint8_t g,uint8_t b,float topdx,float topdy) const {
        float x0=x-w/2,x1=x+w/2,y0=y-d/2,y1=y+d/2,z0=z,z1=z+h;
        float tx0=x0+topdx,tx1=x1+topdx,ty0=y0+topdy,ty1=y1+topdy;
        auto face=[&](float ax,float ay,float az,float bx,float by,float bz,
                      float cx,float cy,float cz,float dx,float dy,float dz,
                      uint8_t cr,uint8_t cg,uint8_t cb){
            float wx[4]={ax,bx,cx,dx},wy[4]={ay,by,cy,dy},wz[4]={az,bz,cz,dz};
            struct CV{float x,y,z;};CV p[4];
            for(int i=0;i<4;i++){
                float ddx=wx[i]-cam->x,ddy=wy[i]-cam->y,ddz=wz[i]-cam->z;
                p[i]={rx*ddx+ry*ddy,ux*ddx+uy*ddy+uz*ddz,fx*ddx+fy*ddy+fz*ddz};
            }
            CV q[6];int n=0;
            for(int i=0;i<4;i++){
                CV a=p[i],bb=p[(i+1)%4];bool ai=a.z>=0.15f,bi=bb.z>=0.15f;
                if(ai)q[n++]=a;
                if(ai!=bi){float t=(0.15f-a.z)/(bb.z-a.z);q[n++]={a.x+(bb.x-a.x)*t,a.y+(bb.y-a.y)*t,0.15f};}
            }
            if(n<3)return;
            float sx[6],sy[6],sd[6];
            for(int i=0;i<n;i++){sx[i]=W*0.5f+f*q[i].x/q[i].z;sy[i]=H*0.5f-f*q[i].y/q[i].z;sd[i]=q[i].z;}
            for(int i=1;i<n-1;i++){
                SceneTri t;t.d=(sd[0]+sd[i]+sd[i+1])/3.0f;t.r=cr;t.g=cg;t.b=cb;
                t.x[0]=sx[0];t.y[0]=sy[0];t.x[1]=sx[i];t.y[1]=sy[i];t.x[2]=sx[i+1];t.y[2]=sy[i+1];
                out.push_back(t);
            }
        };
        // top (bright), four sides (shaded by facing), no bottom
        face(tx0,ty0,z1,tx1,ty0,z1,tx1,ty1,z1,tx0,ty1,z1,r,g,b);
        face(x0,y0,z0,x1,y0,z0,tx1,ty0,z1,tx0,ty0,z1,r*7/10,g*7/10,b*7/10);
        face(x1,y1,z0,x0,y1,z0,tx0,ty1,z1,tx1,ty1,z1,r*6/10,g*6/10,b*6/10);
        face(x0,y1,z0,x0,y0,z0,tx0,ty0,z1,tx0,ty1,z1,r*6/10,g*6/10,b*6/10);
        face(x1,y0,z0,x1,y1,z0,tx1,ty1,z1,tx1,ty0,z1,r*8/10,g*8/10,b*8/10);
    }
};
}

void collect_foliage(std::vector<SceneTri>&out,const FoliageCamera&cam,int W,int H,float px,float py,
                     float now,float radius,int seed,std::function<bool(float,float)> tilled){
    Ctx cx;
    cx.cam=&cam;cx.W=W;cx.H=H;
    cx.f=(float)W*0.5f/fov_tan();
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    cx.fx=cyw*cp;cx.fy=syw*cp;cx.fz=sp;
    cx.rx=-syw;cx.ry=cyw;
    cx.ux=-sp*cyw;cx.uy=-sp*syw;cx.uz=cp;
    // dense small voxel cover: instances per 44-unit cell, by biome
    static const float DENS[17]={0.16f,0.50f,0.20f,0.46f,0.58f,0.56f,0.18f,0.58f,0.56f,
                                 0.18f,0.52f,0.66f,0.46f,0.36f,0.58f,0.03f,0.03f};
    const float CELL=44.0f;
    int gx0=(int)std::floor((px-radius)/CELL),gx1=(int)std::floor((px+radius)/CELL);
    int gy0=(int)std::floor((py-radius)/CELL),gy1=(int)std::floor((py+radius)/CELL);
    static const float PI=3.14159265f;
    for(int gy=gy0;gy<=gy1;gy++)for(int gx=gx0;gx<=gx1;gx++){
        float wx=(gx+0.5f)*CELL,wy=(gy+0.5f)*CELL;
        float ddx=wx-px,ddy=wy-py;
        if(ddx*ddx+ddy*ddy>(radius+CELL)*(radius+CELL))continue;
        float dep=cx.fx*ddx+cx.fy*ddy;
        if(dep<-CELL)continue;
        float sd=cx.rx*ddx+cx.ry*ddy;
        if(dep>0.0f&&std::fabs(sd)>dep*0.95f+CELL*1.5f)continue;
        int tx=(int)std::floor(wx/32.f),ty=(int)std::floor(wy/32.f);
        TileInfo ti=bp_tile_info(tx,ty,seed);int b=ti.biome;
        if(b<0||b>16)continue;
        uint32_t h=fh((uint32_t)gx,(uint32_t)gy,(uint32_t)seed*7919u+17u);
        float roll=(h&0xFFFF)/65535.0f;
        if(roll>DENS[b])continue;
        float u1=((h>>16)&255)/255.f,u2=((h>>24)&255)/255.f,u3=((h>>8)&255)/255.f;
        float ix=wx+(u1-0.5f)*CELL,iy=wy+(u2-0.5f)*CELL;
        if(std::hypot(ix-px,iy-py)>radius)continue;
        // No wild grass/flowers/pebbles on tilled soil: they vanish the moment
        // the block is tilled.
        if(tilled&&tilled(ix,iy))continue;
        uint8_t base[3];bp_biome_rgb(b,base);
        float gr0=base[0]*base[0]/255.0f*0.92f;
        float gg0=base[1]*base[1]/255.0f*0.92f;
        float gb0=base[2]*base[2]/255.0f*0.92f;
        float yaw=u1*6.2831853f;
        float ca=std::cos(yaw),sa=std::sin(yaw);
        auto loc=[&](float lx,float ly,float&ox,float&oy){ox=ix+lx*ca-ly*sa;oy=iy+lx*sa+ly*ca;};
        float sway=std::sin(now*1.8f+ix*0.02f+iy*0.015f);
        bool snow=(b==0||b==2);
        bool dry=(b==6||b==9);
        bool rock=(b==15||b==16);
        bool bush=(b==4||b==5||b==8||b==10||b==12||b==14);
        bool flower=(b==11||b==14||b==4||b==7||b==1);
        uint8_t grow=c8(gr0),ggrow=c8(gg0),gbrow=c8(gb0);
        if(snow){
            if(u3<0.5f){
                // stepped snow lump: two shrinking blocks
                cx.box(out,ix,iy,0,6.2f,2.6f,5.0f,c8(gr0*1.20f),c8(gg0*1.18f),c8(gb0*1.12f),0,0);
                cx.box(out,ix+0.6f,iy-0.4f,2.6f,3.6f,1.8f,3.2f,c8(gr0*1.28f),c8(gg0*1.26f),c8(gb0*1.20f),0,0);
            } else {
                // pale dry stub
                float hgt=7.0f+u3*6.0f;
                cx.box(out,ix,iy,0,1.5f,hgt*0.6f,1.5f,c8(gr0*0.95f),c8(gg0*0.97f),c8(gb0*0.92f),sway*0.6f,0);
                cx.box(out,ix+sway*0.6f,iy,hgt*0.6f,1.0f,hgt*0.4f,1.0f,c8(gr0*1.06f),c8(gg0*1.08f),c8(gb0*1.02f),sway*1.2f,0);
            }
            continue;
        }
        if(dry||rock){
            if(u3<0.5f){
                // pebble cluster
                cx.box(out,ix,iy,0,4.2f,2.2f,3.4f,c8(gr0*1.0f),c8(gg0*1.0f),c8(gb0*1.0f),0,0);
                float ox,oy;loc(2.6f,1.2f,ox,oy);
                cx.box(out,ox,oy,0,2.4f,1.6f,2.2f,c8(gr0*1.1f),c8(gg0*1.1f),c8(gb0*1.1f),0,0);
            } else {
                // dry scrub: 2-stage tufts
                float hgt=8.0f+u3*8.0f;
                for(int k=0;k<3;k++){
                    float a=k*2.0944f+u1*1.2f;
                    float ox,oy;loc(std::cos(a)*2.0f,std::sin(a)*2.0f,ox,oy);
                    cx.box(out,ox,oy,0,1.6f,hgt*0.6f,1.6f,c8(gr0*1.04f),c8(gg0*0.98f),c8(gb0*0.82f),sway*0.5f,0);
                    cx.box(out,ox+sway*0.5f,oy,hgt*0.6f,1.1f,hgt*0.4f,1.1f,c8(gr0*1.14f),c8(gg0*1.06f),c8(gb0*0.88f),sway*1.1f,0);
                }
            }
            continue;
        }
        if(bush&&u3<0.32f){
            // voxel fern: core stem + fronds stepping outward and up
            cx.box(out,ix,iy,0,2.6f,6.5f,2.6f,c8(gr0*0.72f),c8(gg0*0.76f),c8(gb0*0.70f),0,0);
            uint8_t lr=c8(gr0*0.98f),lg=c8(gg0*1.12f),lb=c8(gb0*0.88f);
            int nf=4+((h>>6)&1);
            for(int k=0;k<nf;k++){
                float a=k*(6.2831853f/nf)+0.5f*u1;
                float c1=std::cos(a),s1=std::sin(a);
                float z0=4.5f+((k&1)?1.5f:0.0f);
                cx.box(out,ix+c1*3.0f,iy+s1*3.0f,z0,3.0f,2.0f,3.0f,lr,lg,lb,sway*0.5f,0);
                cx.box(out,ix+c1*5.4f,iy+s1*5.4f,z0+2.0f,2.2f,1.7f,2.2f,c8(lr*1.10f),c8(lg*1.10f),c8(lb*1.06f),sway*0.9f,0);
            }
            cx.box(out,ix,iy,6.5f,2.0f,4.5f,2.0f,c8(lr*1.06f),c8(lg*1.08f),c8(lb*1.02f),sway*1.2f,0);
            continue;
        }
        if(flower&&u3<0.55f){
            // voxel flower: stem + 4 petals + centre
            float hgt=9.0f+u3*6.0f;
            cx.box(out,ix,iy,0,1.3f,hgt,1.3f,c8(gr0*0.80f),c8(gg0*0.92f),c8(gb0*0.74f),sway*0.7f,0);
            uint8_t pr,pg,pb;
            int col=(int)((h>>4)%5);
            if(col==0){pr=206;pg=200;pb=186;}
            else if(col==1){pr=205;pg=176;pb=62;}
            else if(col==2){pr=190;pg=80;pb=98;}
            else if(col==3){pr=142;pg=88;pb=186;}
            else {pr=205;pg=116;pb=52;}
            float px0=ix+sway*0.7f,py0=iy;
            for(int k=0;k<4;k++){
                float a=k*1.5708f+yaw;
                cx.box(out,px0+std::cos(a)*1.9f,py0+std::sin(a)*1.9f,hgt-1.4f,1.9f,1.5f,1.9f,pr,pg,pb,0,0);
            }
            cx.box(out,px0,py0,hgt-1.0f,1.6f,1.8f,1.6f,c8(pr*1.08f+10),c8(pg*1.06f+10),c8(pb*0.7f),0,0);
            continue;
        }
        // voxel grass tuft: small 2-stage tapered blades around the base
        int nb=3+((h>>6)&1);
        for(int k=0;k<nb;k++){
            float hk=((h>>(k*3))&7)/7.0f;
            float a=k*(6.2831853f/nb)+0.4f*u1;
            float ox,oy;loc(std::cos(a)*2.2f,std::sin(a)*2.2f,ox,oy);
            float bh=(b==7?12.0f:7.0f)+4.0f*u3+3.0f*hk;
            uint8_t r0=c8(gr0*(0.88f+0.10f*hk)),g0=c8(gg0*(0.92f+0.12f*hk)),b0=c8(gb0*(0.86f+0.10f*hk));
            float sw=sway*(0.5f+0.3f*hk);
            cx.box(out,ox,oy,0,2.0f,bh*0.58f,2.0f,r0,g0,b0,sw,0);
            cx.box(out,ox+sw,oy,bh*0.58f,1.3f,bh*0.42f,1.3f,c8(r0*1.10f),c8(g0*1.10f),c8(b0*1.06f),sw*1.8f,0);
        }
    }
}
void collect_foliage_gl(GlScene&gl,const FoliageCamera&cam,float px,float py,
                        float now,float radius,int seed,std::function<bool(float,float)> tilled){
    static std::vector<GlInstance> boxes;
    static float cache_x=1e18f,cache_y=1e18f,cache_t=-1e9f;
    if(std::fabs(px-cache_x)<220.0f&&std::fabs(py-cache_y)<220.0f&&now-cache_t<1.0f){
        gl.drawBoxes(boxes);return;
    }
    cache_x=px;cache_y=py;cache_t=now;
    boxes.clear();if(boxes.capacity()<8192)boxes.reserve(8192);
    auto box=[&](float x,float y,float z,float w,float h,float d,uint8_t r,uint8_t g,uint8_t b,float topdx,float topdy){
        (void)topdx;(void)topdy;
        GlInstance in{};in.x=x;in.y=y;in.z=z+h*0.5f;
        in.sx=w;in.sy=d;in.sz=h;
        in.tr=r/255.0f;in.tg=g/255.0f;in.tb=b/255.0f;in.cr=in.cg=in.cb=1.0f;
        boxes.push_back(in);
    };
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw;
    (void)fz;
    static const float DENS[17]={0.16f,0.50f,0.20f,0.46f,0.58f,0.56f,0.18f,0.58f,0.56f,
                                 0.18f,0.52f,0.66f,0.46f,0.36f,0.58f,0.03f,0.03f};
    const float CELL=44.0f;
    int gx0=(int)std::floor((px-radius)/CELL),gx1=(int)std::floor((px+radius)/CELL);
    int gy0=(int)std::floor((py-radius)/CELL),gy1=(int)std::floor((py+radius)/CELL);
    for(int gy=gy0;gy<=gy1;gy++)for(int gx=gx0;gx<=gx1;gx++){
        float wx=(gx+0.5f)*CELL,wy=(gy+0.5f)*CELL;
        float ddx=wx-px,ddy=wy-py;
        if(ddx*ddx+ddy*ddy>(radius+CELL)*(radius+CELL))continue;
        float dep=fx*ddx+fy*ddy;
        if(dep<-CELL)continue;
        float sd=rx*ddx+ry*ddy;
        if(dep>0.0f&&std::fabs(sd)>dep*0.95f+CELL*1.5f)continue;
        int tx=(int)std::floor(wx/32.f),ty=(int)std::floor(wy/32.f);
        TileInfo ti=bp_tile_info(tx,ty,seed);int b=ti.biome;
        if(b<0||b>16)continue;
        uint32_t h=fh((uint32_t)gx,(uint32_t)gy,(uint32_t)seed*7919u+17u);
        float roll=(h&0xFFFF)/65535.0f;
        if(roll>DENS[b])continue;
        float u1=((h>>16)&255)/255.f,u2=((h>>24)&255)/255.f,u3=((h>>8)&255)/255.f;
        float ix=wx+(u1-0.5f)*CELL,iy=wy+(u2-0.5f)*CELL;
        if(std::hypot(ix-px,iy-py)>radius)continue;
        if(tilled&&tilled(ix,iy))continue;
        uint8_t base[3];bp_biome_rgb(b,base);
        float gr0=base[0]*base[0]/255.0f*0.92f,gg0=base[1]*base[1]/255.0f*0.92f,gb0=base[2]*base[2]/255.0f*0.92f;
        float yaw=u1*6.2831853f;
        float ca=std::cos(yaw),sa=std::sin(yaw);
        auto loc=[&](float lx,float ly,float&ox,float&oy){ox=ix+lx*ca-ly*sa;oy=iy+lx*sa+ly*ca;};
        float sway=std::sin(now*1.8f+ix*0.02f+iy*0.015f);
        bool snow=(b==0||b==2),dry=(b==6||b==9),rock=(b==15||b==16);
        bool bush=(b==4||b==5||b==8||b==10||b==12||b==14);
        bool flower=(b==11||b==14||b==4||b==7||b==1);
        if(snow){
            if(u3<0.5f){
                box(ix,iy,0,6.2f,2.6f,5.0f,c8(gr0*1.20f),c8(gg0*1.18f),c8(gb0*1.12f),0,0);
                box(ix+0.6f,iy-0.4f,2.6f,3.6f,1.8f,3.2f,c8(gr0*1.28f),c8(gg0*1.26f),c8(gb0*1.20f),0,0);
            } else {
                float hgt=7.0f+u3*6.0f;
                box(ix,iy,0,1.5f,hgt*0.6f,1.5f,c8(gr0*0.95f),c8(gg0*0.97f),c8(gb0*0.92f),0,0);
                box(ix,iy,hgt*0.6f,1.0f,hgt*0.4f,1.0f,c8(gr0*1.06f),c8(gg0*1.08f),c8(gb0*1.02f),0,0);
            }
            continue;
        }
        if(dry||rock){
            if(u3<0.5f){
                box(ix,iy,0,4.2f,2.2f,3.4f,c8(gr0),c8(gg0),c8(gb0),0,0);
                float ox,oy;loc(2.6f,1.2f,ox,oy);
                box(ox,oy,0,2.4f,1.6f,2.2f,c8(gr0*1.1f),c8(gg0*1.1f),c8(gb0*1.1f),0,0);
            } else {
                float hgt=8.0f+u3*8.0f;
                for(int k=0;k<3;k++){
                    float a=k*2.0944f+u1*1.2f,ox,oy;loc(std::cos(a)*2.0f,std::sin(a)*2.0f,ox,oy);
                    box(ox,oy,0,1.6f,hgt*0.6f,1.6f,c8(gr0*1.04f),c8(gg0*0.98f),c8(gb0*0.82f),0,0);
                    box(ox,oy,hgt*0.6f,1.1f,hgt*0.4f,1.1f,c8(gr0*1.14f),c8(gg0*1.06f),c8(gb0*0.88f),0,0);
                }
            }
            continue;
        }
        if(bush&&u3<0.32f){
            box(ix,iy,0,2.6f,6.5f,2.6f,c8(gr0*0.72f),c8(gg0*0.76f),c8(gb0*0.70f),0,0);
            uint8_t lr=c8(gr0*0.98f),lg=c8(gg0*1.12f),lb=c8(gb0*0.88f);
            int nf=4+((h>>6)&1);
            for(int k=0;k<nf;k++){
                float a=k*(6.2831853f/nf)+0.5f*u1,c1=std::cos(a),s1=std::sin(a);
                float z0=4.5f+((k&1)?1.5f:0.0f);
                box(ix+c1*3.0f,iy+s1*3.0f,z0,3.0f,2.0f,3.0f,lr,lg,lb,0,0);
                box(ix+c1*5.4f,iy+s1*5.4f,z0+2.0f,2.2f,1.7f,2.2f,c8(lr*1.10f),c8(lg*1.10f),c8(lb*1.06f),0,0);
            }
            box(ix,iy,6.5f,2.0f,4.5f,2.0f,c8(lr*1.06f),c8(lg*1.08f),c8(lb*1.02f),0,0);
            continue;
        }
        if(flower&&u3<0.55f){
            float hgt=9.0f+u3*6.0f;
            box(ix,iy,0,1.3f,hgt,1.3f,c8(gr0*0.80f),c8(gg0*0.92f),c8(gb0*0.74f),0,0);
            uint8_t pr,pg,pb;int col=(int)((h>>4)%5);
            if(col==0){pr=206;pg=200;pb=186;}else if(col==1){pr=205;pg=176;pb=62;}else if(col==2){pr=190;pg=80;pb=98;}else if(col==3){pr=142;pg=88;pb=186;}else{pr=205;pg=116;pb=52;}
            for(int k=0;k<4;k++){float a=k*1.5708f+yaw;box(ix+std::cos(a)*1.9f,iy+std::sin(a)*1.9f,hgt-1.4f,1.9f,1.5f,1.9f,pr,pg,pb,0,0);}
            box(ix,iy,hgt-1.0f,1.6f,1.8f,1.6f,c8(pr*1.08f+10),c8(pg*1.06f+10),c8(pb*0.7f),0,0);
            continue;
        }
        int nb=3+((h>>6)&1);
        for(int k=0;k<nb;k++){
            float hk=((h>>(k*3))&7)/7.0f;
            float a=k*(6.2831853f/nb)+0.4f*u1,ox,oy;loc(std::cos(a)*2.2f,std::sin(a)*2.2f,ox,oy);
            float bh=(b==7?12.0f:7.0f)+4.0f*u3+3.0f*hk;
            uint8_t r0=c8(gr0*(0.88f+0.10f*hk)),g0=c8(gg0*(0.92f+0.12f*hk)),b0=c8(gb0*(0.86f+0.10f*hk));
            box(ox,oy,0,2.0f,bh*0.58f,2.0f,r0,g0,b0,0,0);
            box(ox,oy,bh*0.58f,1.3f,bh*0.42f,1.3f,c8(r0*1.10f),c8(g0*1.10f),c8(b0*1.06f),0,0);
        }
    }
    gl.drawBoxes(boxes);
}
