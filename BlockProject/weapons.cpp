#include "weapons.hpp"
#include "npc.hpp"
#include "trees.hpp"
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
    s.speed=arrow?975.0f:1800.0f;s.maxd=arrow?2200.0f:2600.0f;s.travel=0.0f;s.damage=damage;s.arrow=arrow;
    shots_.push_back(s);
}
void RangedSystem::fire(int item,const WeaponCamera& cam,WeaponState& ws,float axe_skill,float shooting_skill,int &ammo,int &arrows){
    if(ws.reloading()||ws.gun_cd>0.0f)return;
    if(item==50){ // bow
        if(arrows<=0)return;
        arrows--;ws.gun_cd=0.8f;
        float dmg=std::max(1.0f,35.0f*(0.75f+0.25f*std::clamp(axe_skill,0.0f,1.0f)));
        spawn_shot(cam,ws,item,dmg,true,0.2618f*(1.0f-std::clamp(shooting_skill,0.0f,1.0f)));
        return;
    }
    int slot=weapon_slot(item);if(slot<0)return;
    if(ws.mags[slot]<=0){
        if(ammo<=0)return;
        ws.reload_slot=slot;ws.reload_total=(item==49?1.0f:5.0f);ws.reload=ws.reload_total;
        return;
    }
    ws.mags[slot]--;
    ws.gun_cd=(item==49?1.0f:0.4f);
    int dmg=item==49?80:(item==48?90:90);
    int pellets=1; // the four player-facing weapons are single-projectile
    float spread=0.2618f*(1.0f-std::clamp(shooting_skill,0.0f,1.0f));
    for(int i=0;i<pellets;i++)spawn_shot(cam,ws,item,(float)dmg,false,spread);
}
void RangedSystem::update(float dt,WeaponState& ws,const WeaponCamera& cam,NpcSystem& npcs,int &ammo){
    ws.aim_t+=( (ws.aim?1.0f:0.0f)-ws.aim_t )*std::min(1.0f,dt*6.0f);
    ws.gun_cd=std::max(0.0f,ws.gun_cd-dt);
    if(ws.reload>0.0f){
        ws.reload=std::max(0.0f,ws.reload-dt);
        if(ws.reload<=0.0f&&ws.reload_slot>=0){
            int need=ws.reload_slot==0?1:(ws.reload_slot==1?2:3);
            int take=std::min(need,ammo);
            ws.mags[ws.reload_slot]=take;ammo-=take;ws.reload_slot=-1;
        }
    }
    for(size_t i=0;i<shots_.size();){
        Shot&s=shots_[i];s.px=s.x;s.py=s.y;s.pz=s.z;
        float step=s.speed*dt;s.travel+=step;
        s.x+=s.dx*step;s.y+=s.dy*step;s.z+=s.dz*step;
        bool hit=false;
        if(npcs.damage_at(s.x,s.y,s.z,s.damage))hit=true;
        if(hit||s.travel>=s.maxd)shots_.erase(shots_.begin()+i);else i++;
    }
    if(ws.bow_holding)ws.bow_charge=std::min(1.1f,ws.bow_charge+dt);
}
void RangedSystem::draw(SDL_Renderer* r,int W,int H,const WeaponCamera& cam) const{
    float f=W*.5f/std::tan(39.f*3.14159265f/180.f);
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
