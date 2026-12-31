#include "fov.hpp"
#pragma once
#include <SDL2/SDL.h>
#include <cmath>
#include "scene.hpp"
// Textured soil top with real near-plane clipping.  Keeping the clipped
// polygon (instead of dropping a whole face) prevents half a crop or a
// tilled tile from disappearing when the camera gets close to it.
template<class Cam>
inline void soil_top(std::vector<SceneTri>&out,float x,float y,float z,float w,float d,
                     SDL_Texture*tex,const Cam&cam,int W,int H){
    float x0=x-w*.5f,x1=x+w*.5f,y0=y-d*.5f,y1=y+d*.5f;
    float f,cyw,syw,cp,sp,fx,fy,fz,rx,ry,ux,uy,uz;
    {
        static float l_yaw=1e9f,l_pitch=1e9f;static int lW=-1,lH=-1;
        static float lf=0,lcy=0,lsy=0,lcp=0,lsp=0;
        if(lW!=W||lH!=H||l_yaw!=cam.yaw||l_pitch!=cam.pitch){
            lW=W;lH=H;l_yaw=cam.yaw;l_pitch=cam.pitch;
            lf=W*.5f/fov_tan();lcy=std::cos(cam.yaw);lsy=std::sin(cam.yaw);
            lcp=std::cos(cam.pitch);lsp=std::sin(cam.pitch);
        }
        f=lf;cyw=lcy;syw=lsy;cp=lcp;sp=lsp;
    }
    fx=cyw*cp;fy=syw*cp;fz=sp;rx=-syw;ry=cyw;ux=-sp*cyw;uy=-sp*syw;uz=cp;
    struct CV{float x,y,z,u,v;};
    CV p[4]={
        {0,0,0,0,0},{0,0,0,1,0},{0,0,0,1,1},{0,0,0,0,1}
    };
    float wx[4]={x0,x1,x1,x0},wy[4]={y0,y0,y1,y1},uu[4]={0,1,1,0},vv[4]={0,0,1,1};
    for(int i=0;i<4;i++){
        float dx=wx[i]-cam.x,dy=wy[i]-cam.y,dz=z-cam.z;
        p[i].x=rx*dx+ry*dy; p[i].y=ux*dx+uy*dy+uz*dz;
        p[i].z=fx*dx+fy*dy+fz*dz; p[i].u=uu[i]; p[i].v=vv[i];
    }
    CV q[5];int n=0;
    for(int i=0;i<4;i++){
        CV a=p[i],b=p[(i+1)%4];
        bool ai=a.z>=.15f,bi=b.z>=.15f;
        if(ai)q[n++]=a;
        if(ai!=bi){
            float t=(.15f-a.z)/(b.z-a.z);
            q[n++]={a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,.15f,a.u+(b.u-a.u)*t,a.v+(b.v-a.v)*t};
        }
    }
    if(n<3)return;
    float sx[5],sy[5],sd[5];
    for(int i=0;i<n;i++){sx[i]=W*.5f+f*q[i].x/q[i].z;sy[i]=H*.5f-f*q[i].y/q[i].z;sd[i]=q[i].z;}
    for(int i=1;i<n-1;i++){
        SceneTri t;t.tex=tex;t.d=(sd[0]+sd[i]+sd[i+1])/3.0f;
        t.r=t.g=t.b=255;
        t.x[0]=sx[0];t.y[0]=sy[0];t.u[0]=q[0].u;t.v[0]=q[0].v;
        t.x[1]=sx[i];t.y[1]=sy[i];t.u[1]=q[i].u;t.v[1]=q[i].v;
        t.x[2]=sx[i+1];t.y[2]=sy[i+1];t.u[2]=q[i+1].u;t.v[2]=q[i+1].v;
        out.push_back(t);
    }
}
