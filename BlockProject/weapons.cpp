#include "fov.hpp"
#include "weapons.hpp"
#include "npc.hpp"
#include "trees.hpp"
#include "projectile_assets.hpp"
#include <cmath>
#include <algorithm>
#include <cstdlib>
static float randf(){return (std::rand()%100000)/100000.0f;}
static void aim_angles(float yaw,float pitch,float spread,float &ox,float &oy,float &oz){
    float a=(randf()*2.0f-1.0f)*spread,b=(randf()*2.0f-1.0f)*spread;
    float cp=std::cos(pitch+b),sp=std::sin(pitch+b);
    ox=std::cos(yaw+a)*cp;oy=std::sin(yaw+a)*cp;oz=sp;
}
void RangedSystem::spawn_shot(const WeaponCamera& cam,WeaponState& ws,int item,float damage,bool arrow,float spread){
    float dx,dy,dz;aim_angles(cam.yaw,cam.pitch,spread,dx,dy,dz);
    float ex=cam.x+dx*30.0f,ey=cam.y+dy*30.0f,ez=cam.z-5.0f+dz*30.0f;
    Shot s; s.x=s.px=ex;s.y=s.py=ey;s.z=s.pz=ez;s.dx=dx;s.dy=dy;s.dz=dz;
    s.speed=arrow?975.0f:18000.0f;s.maxd=arrow?2200.0f:2600.0f;s.travel=0.0f;s.damage=damage;s.arrow=arrow;
    shots_.push_back(s);
}
void RangedSystem::fire(int item,const WeaponCamera& cam,WeaponState& ws,float axe_skill,int &ammo,int &arrows,float cooldown_mult){
    if(ws.reloading()||ws.gun_cd>0.0f)return;
    if(item==50){ // bow
        if(arrows<=0)return;
        arrows--;ws.gun_cd=0.8f*cooldown_mult;
        float dmg=std::max(1.0f,35.0f*(0.75f+0.25f*std::clamp(axe_skill,0.0f,1.0f)));
        spawn_shot(cam,ws,item,dmg,true,0.0f);
        shots_.back().skill=std::clamp(axe_skill,0.0f,1.0f);
        return;
    }
    int slot=weapon_slot(item);if(slot<0)return;
    if(ws.mags[slot]<=0){
        if(ammo<=0)return;
        ws.reload_slot=slot;ws.reload_total=(item==49?1.0f:(item==161?3.0f:5.0f))*cooldown_mult;ws.reload=ws.reload_total;
        return;
    }
    ws.mags[slot]--;
    ws.gun_cd=(item==161?1.8f:(item==49?1.0f:0.4f))*cooldown_mult;
    int dmg=item==161?160:(item==49?80:(item==48?90:90));
    int pellets=1; // the player-facing weapons are single-projectile
    for(int i=0;i<pellets;i++){
        spawn_shot(cam,ws,item,(float)dmg,false,0.0f);
        shots_.back().skill=std::clamp(axe_skill,0.0f,1.0f);
        if(item==161){shots_.back().maxd=7000.0f;shots_.back().speed=28000.0f;}   // sniper: long range, fast bullet
    }
}
void RangedSystem::update(float dt,WeaponState& ws,const WeaponCamera& cam,NpcSystem& npcs,int &ammo){
    ws.aim_t+=( (ws.aim?1.0f:0.0f)-ws.aim_t )*std::min(1.0f,dt*6.0f);
    ws.gun_cd=std::max(0.0f,ws.gun_cd-dt);
    if(ws.reload>0.0f){
        ws.reload=std::max(0.0f,ws.reload-dt);
        if(ws.reload<=0.0f&&ws.reload_slot>=0){
            int need=ws.reload_slot==0?1:(ws.reload_slot==1?2:(ws.reload_slot==2?3:1));
            int take=std::min(need,ammo);
            ws.mags[ws.reload_slot]=take;ammo-=take;ws.reload_slot=-1;
        }
    }
    for(size_t i=0;i<shots_.size();){
        Shot&s=shots_[i];s.px=s.x;s.py=s.y;s.pz=s.z;
        // Bullets are very fast (10x), so advance in small sub-steps to make
        // sure they cannot skip past a target between two frames.
        float remain=s.speed*dt;
        bool hit=false;
        while(remain>0.0f&&!hit){
            float step=std::min(remain,18.0f);remain-=step;
            s.travel+=step;
            s.x+=s.dx*step;s.y+=s.dy*step;s.z+=s.dz*step;
            if(npcs.damage_at(s.x,s.y,s.z,s.damage,s.skill)){hit=true;break;}
            if(s.travel>=s.maxd){hit=true;break;}
        }
        if(hit)shots_.erase(shots_.begin()+i);else i++;
    }
    if(ws.bow_holding)ws.bow_charge=std::min(1.1f,ws.bow_charge+dt);
}
void RangedSystem::draw(SDL_Renderer* r,int W,int H,const WeaponCamera& cam) const{
    float f=W*.5f/fov_tan();
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
    auto proj=[&](float x,float y,float z,float&sx,float&sy,float&d){
        float dx=x-cam.x,dy=y-cam.y,dz=z-cam.z;d=fx*dx+fy*dy+fz*dz;if(d<1.0f)return false;
        sx=W*.5f+f*(rx*dx+ry*dy)/d;sy=H*.5f-f*(ux*dx+uy*dy+uz*dz)/d;return true;
    };
    for(auto&s:shots_){
        float x0,y0,d0,x1,y1,d1;
        if(!proj(s.px,s.py,s.pz,x0,y0,d0)||!proj(s.x,s.y,s.z,x1,y1,d1))continue;
        if(s.arrow){
            SDL_SetRenderDrawColor(r,218,206,178,255);SDL_RenderDrawLine(r,(int)x0,(int)y0,(int)x1,(int)y1);
            SDL_SetRenderDrawColor(r,236,236,226,255);SDL_RenderDrawLine(r,(int)x1-3,(int)y1,(int)x1+3,(int)y1);
        }else{
            SDL_SetRenderDrawColor(r,255,214,104,255);SDL_RenderDrawLine(r,(int)x0,(int)y0,(int)x1,(int)y1);
            SDL_SetRenderDrawColor(r,255,250,208,255);SDL_RenderDrawLine(r,(int)(x0+x1)/2,(int)(y0+y1)/2,(int)x1,(int)y1);
        }
    }
}

static void proj_camera(const WeaponCamera&cam,float W,float&f,float&fx,float&fy,float&fz,float&rx,float&ry,float&ux,float&uy,float&uz){
    f=W*.5f/fov_tan();
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    fx=cyw*cp;fy=syw*cp;fz=sp;rx=-syw;ry=cyw;ux=-sp*cyw;uy=-sp*syw;uz=cp;
}
static void proj_box(std::vector<SceneTri>&out,const WeaponCamera&cam,int W,int H,
                     const float c[3],const float ax[3],const float ay[3],const float az[3],
                     float sx,float sy,float sz,Uint8 r,Uint8 g,Uint8 b){
    float f,fx,fy,fz,rx,ry,ux,uy,uz;proj_camera(cam,W,f,fx,fy,fz,rx,ry,ux,uy,uz);
    float q[8][3];int k=0;
    for(int iz=0;iz<2;iz++)for(int iy=0;iy<2;iy++)for(int ix=0;ix<2;ix++){
        float lx=(ix?.5f:-.5f)*sx,ly=(iy?.5f:-.5f)*sy,lz=(iz?.5f:-.5f)*sz;
        q[k][0]=c[0]+ax[0]*lx+ay[0]*ly+az[0]*lz;
        q[k][1]=c[1]+ax[1]*lx+ay[1]*ly+az[1]*lz;
        q[k][2]=c[2]+ax[2]*lx+ay[2]*ly+az[2]*lz;k++;
    }
    static const int faces[6][4]={{0,1,3,2},{4,5,7,6},{0,1,5,4},{2,3,7,6},{0,2,6,4},{1,3,7,5}};
    for(int fi=0;fi<6;fi++){
        struct CV{float x,y,z;};CV p[4];
        for(int j=0;j<4;j++){int i=faces[fi][j];float dx=q[i][0]-cam.x,dy=q[i][1]-cam.y,dz=q[i][2]-cam.z;
            p[j]={rx*dx+ry*dy,ux*dx+uy*dy+uz*dz,fx*dx+fy*dy+fz*dz};}
        CV c2[5];int n=0;
        for(int j=0;j<4;j++){CV a=p[j],b=p[(j+1)%4];bool ai=a.z>=.15f,bi=b.z>=.15f;
            if(ai)c2[n++]=a;if(ai!=bi){float t=(.15f-a.z)/(b.z-a.z);c2[n++]={a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,.15f};}}
        if(n<3)continue;float sx2[5],sy2[5],sd[5];
        for(int j=0;j<n;j++){sx2[j]=W*.5f+f*c2[j].x/c2[j].z;sy2[j]=H*.5f-f*c2[j].y/c2[j].z;sd[j]=c2[j].z;}
        Uint8 cr=(fi<2)?r:r*3/4,cg=(fi<2)?g:g*3/4,cb=(fi<2)?b:b*3/4;
        for(int j=1;j<n-1;j++){SceneTri t;t.d=(sd[0]+sd[j]+sd[j+1])/3;t.r=cr;t.g=cg;t.b=cb;
            t.x[0]=sx2[0];t.y[0]=sy2[0];t.x[1]=sx2[j];t.y[1]=sy2[j];t.x[2]=sx2[j+1];t.y[2]=sy2[j+1];out.push_back(t);}
    }
}
void RangedSystem::collect(int W,int H,const WeaponCamera& cam,std::vector<SceneTri>&out) const{
    for(auto &s:shots_){
        float dl=std::sqrt(s.dx*s.dx+s.dy*s.dy+s.dz*s.dz);if(dl<1e-4f)continue;
        float az[3]={s.dx/dl,s.dy/dl,s.dz/dl};
        float ax[3]={az[1],-az[0],0};float al=std::sqrt(ax[0]*ax[0]+ax[1]*ax[1]);if(al<1e-4f){ax[0]=1;ax[1]=0;al=1;}ax[0]/=al;ax[1]/=al;
        float ay[3]={az[1]*ax[2]-az[2]*ax[1],az[2]*ax[0]-az[0]*ax[2],az[0]*ax[1]-az[1]*ax[0]};
        const float S=s.arrow?8.0f:6.0f;
        for(int i=0;i<PROJECTILE_BOX_COUNT;i++){
            const auto&b=PROJECTILE_BOXES[i];
            if((s.arrow&&b.kind!=1)||(!s.arrow&&b.kind!=0))continue;
            float c[3]={s.x+az[0]*b.z*S,s.y+az[1]*b.z*S,s.z+az[2]*b.z*S};
            // local X is screen-side, local Y is up, local Z is flight direction
            proj_box(out,cam,W,H,c,ax,ay,az,b.sx*S,b.sy*S,b.sz*S,b.r,b.g,b.b);
        }
    }
}
