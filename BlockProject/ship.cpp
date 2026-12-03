#include "ship.hpp"
#include "ship_assets.hpp"
#include <cmath>
#include <algorithm>

static const float SHIP_SCALE=6.0f;
static const float SHIP_X=120.0f;
static const float SHIP_Y=90.0f;

static void addBox(std::vector<SceneTri>&out,float x,float y,float z,float w,float h,float d,
                   unsigned char r,unsigned char g,unsigned char b,const ShipCamera&cam,int W,int H){
    float x0=x-w/2,x1=x+w/2,y0=y-d/2,y1=y+d/2,z0=z,z1=z+h;
    auto face=[&](float ax,float ay,float az,float bx,float by,float bz,
                  float cx,float cy,float cz,float dx,float dy,float dz,
                  unsigned char rr,unsigned char gg,unsigned char bb){
        float f=W*.5f/std::tan(39.f*3.14159265f/180.f);
        float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
        float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
        float wx[4]={ax,bx,cx,dx},wy[4]={ay,by,cy,dy},wz[4]={az,bz,cz,dz};
        float sx[4],sy[4],dd[4];
        for(int i=0;i<4;i++){
            float dxw=wx[i]-cam.x,dyw=wy[i]-cam.y,dzw=wz[i]-cam.z;
            dd[i]=fx*dxw+fy*dyw+fz*dzw;
            if(dd[i]<4.0f)return;
            float xx=rx*dxw+ry*dyw,yy=ux*dxw+uy*dyw+uz*dzw;
            sx[i]=W*.5f+f*xx/dd[i];sy[i]=H*.5f-f*yy/dd[i];
        }
        auto tri=[&](int a,int b,int c){
            SceneTri t;t.d=dd[a];t.r=rr;t.g=gg;t.b=bb;
            t.x[0]=sx[a];t.y[0]=sy[a];t.x[1]=sx[b];t.y[1]=sy[b];t.x[2]=sx[c];t.y[2]=sy[c];out.push_back(t);
        };
        tri(0,1,2);tri(0,2,3);
    };
    face(x0,y0,z1,x1,y0,z1,x1,y1,z1,x0,y1,z1,r,g,b);
    face(x0,y0,z0,x0,y1,z0,x1,y1,z0,x1,y0,z0,r/2,g/2,b/2);
    face(x0,y0,z0,x1,y0,z0,x1,y0,z1,x0,y0,z1,r*7/10,g*7/10,b*7/10);
    face(x1,y1,z0,x0,y1,z0,x0,y1,z1,x1,y1,z1,r*7/10,g*7/10,b*7/10);
    face(x0,y1,z0,x0,y0,z0,x0,y0,z1,x0,y1,z1,r*6/10,g*6/10,b*6/10);
    face(x1,y0,z0,x1,y1,z0,x1,y1,z1,x1,y0,z1,r*8/10,g*8/10,b*8/10);
}

void ShipSystem::collide_player(float&x,float&y,float r) const{
    // Hull + the bow pier are solid.  Keep the player outside the footprint.
    // Solid hull footprint.
    float x0=SHIP_X-228.0f-r,x1=SHIP_X+198.0f+r;
    float y0=SHIP_Y-70.0f-r,y1=SHIP_Y+70.0f+r;
    if(x<=x0||x>=x1||y<=y0||y>=y1)return;
    float dl=x-x0,dr=x1-x,db=y-y0,dt=y1-y;
    float m=std::min(std::min(dl,dr),std::min(db,dt));
    if(m==dl)x=x0;else if(m==dr)x=x1;else if(m==db)y=y0;else y=y1;
}
void ShipSystem::collect(int W,int H,const ShipCamera&cam,float px,float py,std::vector<SceneTri>&out) const{
    if(std::hypot(SHIP_X-px,SHIP_Y-py)>5200.0f)return;
    for(int i=0;i<SHIP_BOX_COUNT;i++){
        const ShipBox&b=SHIP_BOXES[i];
        // Rotate the long axis slightly so it reads as anchored at an angle.
        float lx=b.x*SHIP_SCALE,ly=b.y*SHIP_SCALE,lz=b.z*SHIP_SCALE;
        // Bow faces west, toward the beach and the spawn point.
        float ca=-1.0f,sa=0.0f;
        float wx=SHIP_X+lx*ca-ly*sa;
        float wy=SHIP_Y+lx*sa+ly*ca;
        addBox(out,wx,wy,lz,b.w*SHIP_SCALE,b.h*SHIP_SCALE,b.d*SHIP_SCALE,b.r,b.g,b.b,cam,W,H);
    }
}
