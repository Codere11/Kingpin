#define GL_GLEXT_PROTOTYPES
#include <SDL2/SDL.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include "gl_scene.hpp"
#include "plants_assets.hpp"
#include "plants_mask.hpp"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstddef>
#include <unordered_map>
#include <algorithm>

static const char* INST_VS = R"GLSL(
#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec4 aColor;
layout(location=2) in vec2 aUV;
layout(location=3) in vec2 aAux;
layout(location=4) in vec3 iPos;
layout(location=5) in vec3 iScale;
layout(location=6) in float iRot;
layout(location=7) in vec3 iTint;
layout(location=8) in vec3 iColor1;
uniform vec3 uCamPos,uRight,uUp,uForward;
uniform float uTanHalf,uAspect,uNear,uFar;
out vec4 vColor;out vec2 vUV;out float vDepth;
void main(){
    float ca=cos(iRot),sa=sin(iRot);
    vec3 lp=aPos*iScale;
    lp=vec3(lp.x*ca-lp.y*sa,lp.x*sa+lp.y*ca,lp.z)+iPos;
    vec3 rel=lp-uCamPos;
    float depth=dot(uForward,rel);
    vec2 vxy=vec2(dot(uRight,rel),dot(uUp,rel));
    float cx=vxy.x/uTanHalf;
    float cy=vxy.y*uAspect/uTanHalf;
    float ndcz=(uFar+uNear)/(uFar-uNear)-(2.0*uFar*uNear)/((uFar-uNear)*depth);
    gl_Position=vec4(cx,cy,ndcz*depth,depth);
    vColor=vec4(aColor.rgb*mix(iTint,iColor1,aAux.x)*aAux.y,aColor.a);
    vUV=aUV;vDepth=depth;
}
)GLSL";
static const char* INST_FS = R"GLSL(
#version 330 core
in vec4 vColor;in vec2 vUV;in float vDepth;
uniform sampler2D uTex;uniform int uUseTex;
uniform vec3 uLight,uFogColor;uniform float uFogNear,uFogFar;
out vec4 oColor;
void main(){
    vec4 col=vColor;
    if(uUseTex!=0){vec4 t=texture(uTex,vUV);if(t.a<0.15)discard;col.rgb*=t.rgb;}
    vec3 c=col.rgb*uLight;
    float f=clamp((vDepth-uFogNear)/(uFogFar-uFogNear),0.0,1.0);
    f=f*f*(3.0-2.0*f);
    c=mix(c,uFogColor,f);
    oColor=vec4(clamp(c,0.0,1.0),1.0);
}
)GLSL";
static const char* SCR_VS = R"GLSL(
#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aColor;
layout(location=2) in vec2 aUV;
out vec3 vColor;out vec2 vUV;
void main(){gl_Position=vec4(aPos,1.0);vColor=aColor;vUV=aUV;}
)GLSL";
static const char* SCR_FS = R"GLSL(
#version 330 core
in vec3 vColor;in vec2 vUV;
uniform sampler2D uTex;uniform int uUseTex;
out vec4 oColor;
void main(){
    vec3 c=vColor;
    if(uUseTex!=0){vec4 t=texture(uTex,vUV);if(t.a<0.15)discard;c*=t.rgb;}
    oColor=vec4(clamp(c,0.0,1.0),1.0);
}
)GLSL";

static const char* NPC_VS = R"GLSL(
#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aColor;
layout(location=2) in vec3 aMeta;
layout(location=5) in vec3 iPos;
layout(location=6) in vec2 iDir;
layout(location=7) in vec2 iArm;
layout(location=8) in vec2 iLeg;
layout(location=9) in vec3 iAnim;
layout(location=10) in vec4 iFac;
layout(location=11) in vec3 iAcc;
layout(location=12) in vec4 iCombat;
layout(location=13) in float iHeadless;
layout(location=14) in float iCutMask;
layout(location=15) in float iRegrow;
layout(location=3) in vec2 iSleep;
uniform vec3 uCamPos,uRight,uUp,uForward;
uniform float uTanHalf,uAspect,uNear,uFar;
uniform float uHipX,uHipZ,uArmX,uArmZ,uShy;
out vec3 vColor;out float vDepth;
void main(){
    float shade=aMeta.x,group=aMeta.y,slot=aMeta.z;
    vec3 p=aPos;
    float bob=iAnim.x,sleeping=iAnim.y,hurt=iAnim.z;
    float wpn=iCombat.x,atk=iCombat.y,blk=iCombat.z,charge=iCombat.w;
    int cut=int(iCutMask+0.5);
    bool torsoCut=(cut&1)!=0;
    bool weaponOffhand=(cut&32)!=0;
    bool bothLegs=(cut&24)==24;
    bool isMusician=(wpn>6.5&&wpn<7.5);
    bool isDancer=(wpn>7.5&&wpn<8.5);
    if(torsoCut&&group<0.5){gl_Position=vec4(2.0,2.0,2.0,1.0);vColor=vec3(0.0);vDepth=0.0;return;}
    if((cut&2)!=0&&group>0.5&&group<1.5){gl_Position=vec4(2.0,2.0,2.0,1.0);vColor=vec3(0.0);vDepth=0.0;return;}
    if((cut&4)!=0&&group>1.5&&group<2.5){gl_Position=vec4(2.0,2.0,2.0,1.0);vColor=vec3(0.0);vDepth=0.0;return;}
    if((cut&8)!=0&&group>2.5&&group<3.5){gl_Position=vec4(2.0,2.0,2.0,1.0);vColor=vec3(0.0);vDepth=0.0;return;}
    if((cut&16)!=0&&group>3.5&&group<4.5){gl_Position=vec4(2.0,2.0,2.0,1.0);vColor=vec3(0.0);vDepth=0.0;return;}
    if(iHeadless>0.5&&group<0.5&&aPos.z>46.5){
        gl_Position=vec4(2.0,2.0,2.0,1.0);vColor=vec3(0.0);vDepth=0.0;return;
    }
    int rg=(cut>>6)&63;
    float rgs=clamp(iRegrow,0.0,1.0);
    if(rg!=0&&rgs<0.999){
        if((rg&1)!=0&&group<0.5&&aPos.z>46.5){p.x*=rgs;p.y*=rgs;p.z=46.5+(p.z-46.5)*rgs;}
        if((rg&32)!=0&&group<0.5&&(((rg&1)==0)||aPos.z<=46.5)){p.x*=rgs;p.y*=rgs;p.z=24.0+(p.z-24.0)*rgs;}
        if((rg&2)!=0&&group>0.5&&group<1.5){float py=uShy;p.x=uArmX+(p.x-uArmX)*rgs;p.y=py+(p.y-py)*rgs;p.z=uArmZ+(p.z-uArmZ)*rgs;}
        if((rg&4)!=0&&group>1.5&&group<2.5){float py=-uShy;p.x=uArmX+(p.x-uArmX)*rgs;p.y=py+(p.y-py)*rgs;p.z=uArmZ+(p.z-uArmZ)*rgs;}
        if((rg&8)!=0&&group>2.5&&group<3.5){p.x=uHipX+(p.x-uHipX)*rgs;p.y*=rgs;p.z=uHipZ+(p.z-uHipZ)*rgs;}
        if((rg&16)!=0&&group>3.5&&group<4.5){p.x=uHipX+(p.x-uHipX)*rgs;p.y*=rgs;p.z=uHipZ+(p.z-uHipZ)*rgs;}
        if(group>19.5){bool off=(cut&32)!=0;bool armReg=off?((rg&2)!=0):((rg&4)!=0);if(armReg){float py=off?uShy:-uShy;p.x=uArmX+(p.x-uArmX)*rgs;p.y=py+(p.y-py)*rgs;p.z=uArmZ+(p.z-uArmZ)*rgs;}}
    }
    if(isDancer&&group<0.5&&p.z>46.5){
        float dtm=charge;
        p.z+=1.9*sin(dtm*6.2);
        p.x+=1.4*sin(dtm*5.0+0.7);
        p.y+=2.2*sin(dtm*3.1);
    }
    if(group>19.5){
        bool axePart=group<21.5;
        bool isBow=(wpn>1.5&&wpn<2.5);
        bool isGun=(wpn>2.5&&wpn<4.5);
        bool isPome=(wpn>4.5&&wpn<5.5);
        bool isMed=(wpn>5.5&&wpn<6.5);
        bool want=(axePart&&wpn>0.5&&wpn<1.5)||(group>21.5&&group<23.5&&isBow)||(group>23.5&&group<25.5&&wpn>2.5&&wpn<3.5)||(group>25.5&&group<27.5&&wpn>3.5&&wpn<4.5)||(group>27.5&&group<28.5&&isPome)||(group>28.5&&group<29.5&&isMed);
        if(!want||sleeping>0.5){gl_Position=vec4(2.0,2.0,2.0,1.0);vColor=vec3(0.0);vDepth=0.0;return;}
        // Weapon verts are authored on the right (-Y) arm: mirror the Y
        // coordinate onto the left (+Y) arm when the attacking arm is gone.
        if(weaponOffhand)p.y=-p.y;
        float py=weaponOffhand?uShy:-uShy;
        float dx=p.x-uArmX,dy=p.y-py;
        p.x=uArmX+dx*iArm.x-dy*iArm.y;
        p.y=py+dx*iArm.y+dy*iArm.x;
        if(!isBow&&!isGun&&!isPome&&!isMed&&blk>0.001){
            float a=-1.05*blk;
            float c=cos(a),s=sin(a);
            float rz=p.z-uArmZ;
            float dxB=p.x-uArmX;
            p.x=uArmX+dxB*c+rz*s;
            p.z=uArmZ-dxB*s+rz*c;
        }
        if(isBow){
            float aim=charge;
            if(atk>0.0001)aim=max(aim,max(0.0,1.0-atk*1.6));
            if(aim>0.001){
                float a=-1.15*aim;
                float c=cos(a),s=sin(a);
                float dxC=p.x-uArmX,rz=p.z-uArmZ;
                p.x=uArmX+dxC*c+rz*s;
                p.z=uArmZ-dxC*s+rz*c;
            }
            if(atk>0.0001){
                float a=0.30*sin(min(1.0,atk*2.2)*3.14159265);
                float c=cos(a),s=sin(a);
                float dxR=p.x-uArmX,rz=p.z-uArmZ;
                p.x=uArmX+dxR*c+rz*s;
                p.z=uArmZ-dxR*s+rz*c;
            }
        }else if(isGun){
            float aim=charge;
            if(atk>0.0001)aim=max(aim,max(0.0,1.0-atk*1.5));
            if(aim>0.001){
                float a=-0.35*aim;
                float c=cos(a),s=sin(a);
                float dxG=p.x-uArmX,rz=p.z-uArmZ;
                p.x=uArmX+dxG*c+rz*s;
                p.z=uArmZ-dxG*s+rz*c;
            }
            if(atk>0.0001){
                float a=0.24*sin(min(1.0,atk*2.4)*3.14159265);
                float c=cos(a),s=sin(a);
                float dxK=p.x-uArmX,rz=p.z-uArmZ;
                p.x=uArmX+dxK*c+rz*s;
                p.z=uArmZ-dxK*s+rz*c;
            }
        }else if(isPome||isMed){
            // held pomegranade / medic kit follows the hand without melee/gun gestures
        }else{
            if(charge>0.001){
                float a=-1.45*charge;
                float c=cos(a),s=sin(a);
                float dxC=p.x-uArmX,rz=p.z-uArmZ;
                p.x=uArmX+dxC*c+rz*s;
                p.z=uArmZ-dxC*s+rz*c;
            }
            if(atk>0.0001){
                float a=(atk<0.45)?(-1.45+3.2*(atk/0.45)):(1.75*(1.0-(atk-0.45)/0.55));
                float c=cos(a),s=sin(a);
                float dx2=p.x-uArmX,rz=p.z-uArmZ;
                p.x=uArmX+dx2*c+rz*s;
                p.z=uArmZ-dx2*s+rz*c;
            }
        }
        if(torsoCut)p.z-=22.0;
        if(bothLegs)p.z-=23.0;
        p.z+=bob;
        vec3 wwp=vec3(iPos.x+p.x*iDir.x-p.y*iDir.y,iPos.y+p.x*iDir.y+p.y*iDir.x,iPos.z+p.z);
        wwp-=uForward*0.45;
        vec3 rel=wwp-uCamPos;
        float depth=dot(uForward,rel);
        vec2 vxy=vec2(dot(uRight,rel),dot(uUp,rel));
        float cx=vxy.x/uTanHalf;
        float cy=vxy.y*uAspect/uTanHalf;
        float ndcz=(uFar+uNear)/(uFar-uNear)-(2.0*uFar*uNear)/((uFar-uNear)*depth);
        gl_Position=vec4(cx,cy,ndcz*depth,depth);
        vec3 col=aColor;
        col=mix(col,vec3(1.0,0.42,0.12),0.55*charge);
        if(hurt>0.5)col=col*0.55+vec3(200.0/255.0,40.0/255.0,30.0/255.0)*0.45;
        vColor=col;vDepth=depth;
        return;
    }
    if(sleeping>0.5){
        if(group>0.5&&group<2.5){float sgn=(group<1.5?1.0:-1.0);float dx=p.x-uArmX,dz=p.z-uArmZ;p.x=uArmX+dz;p.z=uArmZ-dx;p.y=sgn*uShy+(p.y-sgn*uShy)*0.32;}
    }else{
        if(group>0.5&&group<2.5){
            float sgn=(group<1.5?1.0:-1.0);float py=sgn*uShy;
            float dx=p.x-uArmX,dy=p.y-py;
            p.x=uArmX+dx*iArm.x-dy*iArm.y;p.y=py+dx*iArm.y+dy*iArm.x;
            bool weaponArm=weaponOffhand?(group<1.5):(group>1.5);
            bool isBow=(wpn>1.5&&wpn<2.5);
            bool isGun=(wpn>2.5&&wpn<4.5);
            bool isPome=(wpn>4.5&&wpn<5.5);
            if(!isBow&&!isGun&&!isPome&&weaponArm&&blk>0.001){
                float a=-1.05*blk;
                float c=cos(a),s=sin(a);
                float dx2=p.x-uArmX,rz=p.z-uArmZ;
                p.x=uArmX+dx2*c+rz*s;
                p.z=uArmZ-dx2*s+rz*c;
            }
            if(isDancer){
                float dtm=charge;
                float sgn=(group<1.5?1.0f:-1.0f);
                float ang=-sgn*(0.72f+0.30f*sin(dtm*5.4f+sgn*1.1f));
                float c=cos(ang),s=sin(ang);
                float dxD=p.x-uArmX,dyD=p.y-py;
                p.x=uArmX+dxD*c-dyD*s;
                p.y=py+dxD*s+dyD*c;
                float fwd=max(0.0f,p.x-uArmX);
                p.z+=fwd*(0.52f+0.32f*sin(dtm*6.0f+sgn*0.9f));
            }else if(isMusician){
                float pose=clamp(atk,0.0f,1.0f);
                pose=pose*pose*(3.0f-2.0f*pose);
                float sgn=(group<1.5?1.0f:-1.0f);
                float ang=-sgn*1.08f*pose;
                float c=cos(ang),s=sin(ang);
                float dxM=p.x-uArmX,dyM=p.y-py;
                p.x=uArmX+dxM*c-dyM*s;
                p.y=py+dxM*s+dyM*c;
                float fwd=max(0.0f,p.x-uArmX);
                if(sgn>0.0f)p.z+=fwd*0.34f*pose;
                else{
                    p.z-=fwd*0.50f*pose;
                    p.z+=fwd*0.18f*sin(charge*10.5f)*pose;
                }
            }else if(isBow){
                float aim=charge;
                if(atk>0.0001)aim=max(aim,max(0.0,1.0-atk*1.6));
                if(weaponArm){
                    if(aim>0.001){
                        float a=-1.15*aim;
                        float c=cos(a),s=sin(a);
                        float dxC=p.x-uArmX,rz=p.z-uArmZ;
                        p.x=uArmX+dxC*c+rz*s;
                        p.z=uArmZ-dxC*s+rz*c;
                    }
                    if(atk>0.0001){
                        float a=0.30*sin(min(1.0,atk*2.2)*3.14159265);
                        float c=cos(a),s=sin(a);
                        float dxA=p.x-uArmX,rz=p.z-uArmZ;
                        p.x=uArmX+dxA*c+rz*s;
                        p.z=uArmZ-dxA*s+rz*c;
                    }
                }else{
                    if(charge>0.001){
                        float a=0.65*charge;
                        float c=cos(a),s=sin(a);
                        float dxD=p.x-uArmX,rz=p.z-uArmZ;
                        p.x=uArmX+dxD*c+rz*s;
                        p.z=uArmZ-dxD*s+rz*c;
                    }
                    if(atk>0.0001){
                        float a=-0.45*sin(min(1.0,atk*2.2)*3.14159265);
                        float c=cos(a),s=sin(a);
                        float dxR=p.x-uArmX,rz=p.z-uArmZ;
                        p.x=uArmX+dxR*c+rz*s;
                        p.z=uArmZ-dxR*s+rz*c;
                    }
                }
            }else if(isGun){
                float aim=charge;
                if(atk>0.0001)aim=max(aim,max(0.0,1.0-atk*1.5));
                if(weaponArm){
                    if(aim>0.001){
                        float a=-0.35*aim;
                        float c=cos(a),s=sin(a);
                        float dxG=p.x-uArmX,rz=p.z-uArmZ;
                        p.x=uArmX+dxG*c+rz*s;
                        p.z=uArmZ-dxG*s+rz*c;
                    }
                    if(atk>0.0001){
                        float a=0.24*sin(min(1.0,atk*2.4)*3.14159265);
                        float c=cos(a),s=sin(a);
                        float dxK=p.x-uArmX,rz=p.z-uArmZ;
                        p.x=uArmX+dxK*c+rz*s;
                        p.z=uArmZ-dxK*s+rz*c;
                    }
                }else{
                    if(aim>0.001){
                        float a=-0.42*aim;
                        float c=cos(a),s=sin(a);
                        float dxS=p.x-uArmX,rz=p.z-uArmZ;
                        p.x=uArmX+dxS*c+rz*s;
                        p.z=uArmZ-dxS*s+rz*c;
                    }
                    if(atk>0.0001){
                        float a=0.16*sin(min(1.0,atk*2.4)*3.14159265);
                        float c=cos(a),s=sin(a);
                        float dxT=p.x-uArmX,rz=p.z-uArmZ;
                        p.x=uArmX+dxT*c+rz*s;
                        p.z=uArmZ-dxT*s+rz*c;
                    }
                }
            }else if(isPome){
                // pomegranade resting in hand
            }else if(weaponArm){
                if(charge>0.001){
                    float a=-1.45*charge;
                    float c=cos(a),s=sin(a);
                    float dxC=p.x-uArmX,rz=p.z-uArmZ;
                    p.x=uArmX+dxC*c+rz*s;
                    p.z=uArmZ-dxC*s+rz*c;
                }
                if(atk>0.0001){
                    float a=(atk<0.45)?(-1.45+3.2*(atk/0.45)):(1.75*(1.0-(atk-0.45)/0.55));
                    float c=cos(a),s=sin(a);
                    float dxA=p.x-uArmX,rz=p.z-uArmZ;
                    p.x=uArmX+dxA*c+rz*s;
                    p.z=uArmZ-dxA*s+rz*c;
                }
            }
            if(torsoCut)p.z-=22.0;
            if(bothLegs)p.z-=23.0;
        }else if(group>2.5&&group<4.5){
            float sgn=(group<3.5?-1.0:1.0);
            float dx=p.x-uHipX,dz=p.z-uHipZ;
            p.x=uHipX+dx*iLeg.x+dz*(sgn*iLeg.y);
            p.z=uHipZ-dx*(sgn*iLeg.y)+dz*iLeg.x;
        }
        p.z+=bob;
        if(bothLegs&&group<0.5)p.z-=23.0;
    }
    vec3 wp;
    if(sleeping>0.5){
        float ss=0.80;
        float lx=p.y*ss,ly=(p.z-32.0)*ss;
        float scy=cos(iSleep.x),ssy=sin(iSleep.x);
        float pl=charge*clamp((ly-6.0)/10.0,0.0,1.0);
        wp=vec3(iPos.x+lx*scy-ly*ssy,iPos.y+lx*ssy+ly*scy,iPos.z+iSleep.y+p.x*ss+pl);
    }else wp=vec3(iPos.x+p.x*iDir.x-p.y*iDir.y,iPos.y+p.x*iDir.y+p.y*iDir.x,iPos.z+p.z);
    float bias=slot>2.5?(slot<3.5?1.4:0.9):0.0;
    // Face layers (hair/hat/eyes/brows/nose/mouth) must be pulled slightly
    // toward the camera, not pushed behind the head skin.
    wp-=uForward*bias;
    vec3 rel=wp-uCamPos;
    float depth=dot(uForward,rel);
    vec2 vxy=vec2(dot(uRight,rel),dot(uUp,rel));
    float cx=vxy.x/uTanHalf;
    float cy=vxy.y*uAspect/uTanHalf;
    float ndcz=(uFar+uNear)/(uFar-uNear)-(2.0*uFar*uNear)/((uFar-uNear)*depth);
    gl_Position=vec4(cx,cy,ndcz*depth,depth);
    vec3 col=aColor;
    if(iFac.x>0.5){
        if(slot>0.5&&slot<1.5)col=iFac.yzw*shade;
        else if(slot>1.5&&slot<2.5)col=iAcc*shade;
    }
    col=mix(col,vec3(1.0,0.42,0.12),(isMusician||isDancer)?0.0:0.30*charge);
    if(hurt>0.5)col=col*0.55+vec3(200.0/255.0,40.0/255.0,30.0/255.0)*0.45;
    vColor=col;vDepth=depth;
}
)GLSL";
static const char* NPC_FS = R"GLSL(
#version 330 core
in vec3 vColor;in float vDepth;
uniform vec3 uLight,uFogColor;uniform float uFogNear,uFogFar;
out vec4 oColor;
void main(){
    vec3 c=vColor*uLight;
    float f=clamp((vDepth-uFogNear)/(uFogFar-uFogNear),0.0,1.0);
    f=f*f*(3.0-2.0*f);
    c=mix(c,uFogColor,f);
    oColor=vec4(clamp(c,0.0,1.0),1.0);
}
)GLSL";

static GLuint compile_shader(GLenum type,const char* src){
    GLuint s=glCreateShader(type);
    glShaderSource(s,1,&src,nullptr);
    glCompileShader(s);
    GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
    if(!ok){
        char log[2048];GLsizei n=0;glGetShaderInfoLog(s,sizeof(log),&n,log);
        fprintf(stderr,"GL shader compile error: %.*s\n",(int)n,log);
        glDeleteShader(s);return 0;
    }
    return s;
}
unsigned int GlScene::makeProgram(const char*vs,const char*fs){
    GLuint v=compile_shader(GL_VERTEX_SHADER,vs);
    GLuint f=compile_shader(GL_FRAGMENT_SHADER,fs);
    if(!v||!f){if(v)glDeleteShader(v);if(f)glDeleteShader(f);return 0;}
    GLuint p=glCreateProgram();
    glAttachShader(p,v);glAttachShader(p,f);glLinkProgram(p);
    glDeleteShader(v);glDeleteShader(f);
    GLint ok=0;glGetProgramiv(p,GL_LINK_STATUS,&ok);
    if(!ok){
        char log[2048];GLsizei n=0;glGetProgramInfoLog(p,sizeof(log),&n,log);
        fprintf(stderr,"GL shader link error: %.*s\n",(int)n,log);
        glDeleteProgram(p);return 0;
    }
    return p;
}
bool GlScene::init(SDL_Window*win,SDL_Renderer*ren){
    (void)win;(void)ren;
    if(!SDL_GL_GetCurrentContext()){
        fprintf(stderr,"GL: no current OpenGL context (SDL renderer is not OpenGL)\n");
        return false;
    }
    const char*ver=(const char*)glGetString(GL_VERSION);
    const char*rend=(const char*)glGetString(GL_RENDERER);
    GLint maj=0,minv=0;glGetIntegerv(GL_MAJOR_VERSION,&maj);glGetIntegerv(GL_MINOR_VERSION,&minv);
    if(maj<3||(maj==3&&minv<3)){
        fprintf(stderr,"GL: need OpenGL 3.3, got %d.%d (%s)\n",maj,minv,ver?ver:"?");
        return false;
    }
    inst_prog_=makeProgram(INST_VS,INST_FS);
    screen_prog_=makeProgram(SCR_VS,SCR_FS);
    npc_prog_=makeProgram(NPC_VS,NPC_FS);
    if(!inst_prog_||!screen_prog_||!npc_prog_)return false;

    glGenBuffers(1,&inst_vbo_);
    glGenBuffers(1,&npc_vbo_);

    glGenVertexArrays(1,&screen_vao_);glGenBuffers(1,&screen_vbo_);
    glBindVertexArray(screen_vao_);
    glBindBuffer(GL_ARRAY_BUFFER,screen_vbo_);
    glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,8*sizeof(float),(void*)0);
    glEnableVertexAttribArray(1);glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,8*sizeof(float),(void*)(3*sizeof(float)));
    glEnableVertexAttribArray(2);glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,8*sizeof(float),(void*)(6*sizeof(float)));
    glBindVertexArray(0);

    glGenVertexArrays(1,&world_vao_);glGenBuffers(1,&world_vbo_);
    glBindVertexArray(world_vao_);
    glBindBuffer(GL_ARRAY_BUFFER,world_vbo_);
    glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(GlVertex),(void*)offsetof(GlVertex,x));
    glEnableVertexAttribArray(1);glVertexAttribPointer(1,4,GL_FLOAT,GL_FALSE,sizeof(GlVertex),(void*)offsetof(GlVertex,r));
    glEnableVertexAttribArray(2);glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,sizeof(GlVertex),(void*)offsetof(GlVertex,u));
    glEnableVertexAttribArray(3);glVertexAttribPointer(3,2,GL_FLOAT,GL_FALSE,sizeof(GlVertex),(void*)offsetof(GlVertex,aux0));
    glBindBuffer(GL_ARRAY_BUFFER,inst_vbo_);
    glEnableVertexAttribArray(4);glVertexAttribPointer(4,3,GL_FLOAT,GL_FALSE,sizeof(GlInstance),(void*)offsetof(GlInstance,x));glVertexAttribDivisor(4,1);
    glEnableVertexAttribArray(5);glVertexAttribPointer(5,3,GL_FLOAT,GL_FALSE,sizeof(GlInstance),(void*)offsetof(GlInstance,sx));glVertexAttribDivisor(5,1);
    glEnableVertexAttribArray(6);glVertexAttribPointer(6,1,GL_FLOAT,GL_FALSE,sizeof(GlInstance),(void*)offsetof(GlInstance,rot));glVertexAttribDivisor(6,1);
    glEnableVertexAttribArray(7);glVertexAttribPointer(7,3,GL_FLOAT,GL_FALSE,sizeof(GlInstance),(void*)offsetof(GlInstance,tr));glVertexAttribDivisor(7,1);
    glEnableVertexAttribArray(8);glVertexAttribPointer(8,3,GL_FLOAT,GL_FALSE,sizeof(GlInstance),(void*)offsetof(GlInstance,cr));glVertexAttribDivisor(8,1);
    glBindVertexArray(0);

    soil_tex_=loadTextureBMP("tilled_soil.bmp",true);
    buildCube();
    buildSoil();
    ready_=true;
    if(std::getenv("BP_TRACE"))fprintf(stderr,"GL INIT %s | %s | GL %d.%d\n",ver?ver:"?",rend?rend:"?",maj,minv);
    return true;
}
unsigned int GlScene::loadTextureBMP(const char*path,bool forceOpaque){
    SDL_Surface*s=SDL_LoadBMP(path);if(!s)return 0;
    SDL_Surface*c=SDL_ConvertSurfaceFormat(s,SDL_PIXELFORMAT_RGBA32,0);SDL_FreeSurface(s);
    if(!c)return 0;
    std::vector<uint8_t> px((size_t)c->w*c->h*4);
    for(int y=0;y<c->h;y++){
        const uint8_t*row=(const uint8_t*)c->pixels+y*c->pitch;
        memcpy(px.data()+(size_t)y*c->w*4,row,(size_t)c->w*4);
    }
    if(forceOpaque)for(size_t i=3;i<px.size();i+=4)px[i]=255;
    GLuint tex=0;glGenTextures(1,&tex);glBindTexture(GL_TEXTURE_2D,tex);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,c->w,c->h,0,GL_RGBA,GL_UNSIGNED_BYTE,px.data());
    glBindTexture(GL_TEXTURE_2D,0);
    SDL_FreeSurface(c);
    return tex;
}
GlMesh GlScene::createMesh(const std::vector<GlVertex>&verts){
    GlMesh m;m.count=(int)verts.size();
    if(verts.empty())return m;
    glGenVertexArrays(1,&m.vao);glGenBuffers(1,&m.vbo);
    glBindVertexArray(m.vao);
    glBindBuffer(GL_ARRAY_BUFFER,m.vbo);
    glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)(verts.size()*sizeof(GlVertex)),verts.data(),GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(GlVertex),(void*)offsetof(GlVertex,x));
    glEnableVertexAttribArray(1);glVertexAttribPointer(1,4,GL_FLOAT,GL_FALSE,sizeof(GlVertex),(void*)offsetof(GlVertex,r));
    glEnableVertexAttribArray(2);glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,sizeof(GlVertex),(void*)offsetof(GlVertex,u));
    glEnableVertexAttribArray(3);glVertexAttribPointer(3,2,GL_FLOAT,GL_FALSE,sizeof(GlVertex),(void*)offsetof(GlVertex,aux0));
    glBindBuffer(GL_ARRAY_BUFFER,inst_vbo_);
    glEnableVertexAttribArray(4);glVertexAttribPointer(4,3,GL_FLOAT,GL_FALSE,sizeof(GlInstance),(void*)offsetof(GlInstance,x));glVertexAttribDivisor(4,1);
    glEnableVertexAttribArray(5);glVertexAttribPointer(5,3,GL_FLOAT,GL_FALSE,sizeof(GlInstance),(void*)offsetof(GlInstance,sx));glVertexAttribDivisor(5,1);
    glEnableVertexAttribArray(6);glVertexAttribPointer(6,1,GL_FLOAT,GL_FALSE,sizeof(GlInstance),(void*)offsetof(GlInstance,rot));glVertexAttribDivisor(6,1);
    glEnableVertexAttribArray(7);glVertexAttribPointer(7,3,GL_FLOAT,GL_FALSE,sizeof(GlInstance),(void*)offsetof(GlInstance,tr));glVertexAttribDivisor(7,1);
    glEnableVertexAttribArray(8);glVertexAttribPointer(8,3,GL_FLOAT,GL_FALSE,sizeof(GlInstance),(void*)offsetof(GlInstance,cr));glVertexAttribDivisor(8,1);
    glBindVertexArray(0);glBindBuffer(GL_ARRAY_BUFFER,0);
    return m;
}
void GlScene::begin(int W,int H,SDL_Renderer*ren,
                    float camx,float camy,float camz,float yaw,float pitch,float tanHalf,
                    float lr,float lg,float lb,float fogR,float fogG,float fogB,
                    float fogNear,float fogFar,float roll){
    if(!ready_)return;
    SDL_RenderFlush(ren);
    GLint active=0;
    glGetIntegerv(GL_CURRENT_PROGRAM,&saved_.program);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&saved_.vao);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&saved_.arraybuf);
    glGetIntegerv(GL_ELEMENT_ARRAY_BUFFER_BINDING,&saved_.elementbuf);
    glGetIntegerv(GL_ACTIVE_TEXTURE,&saved_.activeTex);
    glActiveTexture(GL_TEXTURE0);glGetIntegerv(GL_TEXTURE_BINDING_2D,&saved_.tex2d);
    glGetIntegerv(GL_VIEWPORT,saved_.viewport);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&saved_.fboDraw);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&saved_.fboRead);
    glGetIntegerv(GL_BLEND_SRC_RGB,&saved_.blendSrc);glGetIntegerv(GL_BLEND_DST_RGB,&saved_.blendDst);
    glGetIntegerv(GL_DEPTH_FUNC,&saved_.depthFunc);
    saved_.blend=glIsEnabled(GL_BLEND);saved_.depth=glIsEnabled(GL_DEPTH_TEST);
    saved_.cull=glIsEnabled(GL_CULL_FACE);saved_.scissor=glIsEnabled(GL_SCISSOR_TEST);
    glGetBooleanv(GL_COLOR_WRITEMASK,saved_.colorMask);
    (void)active;
    int ow=0,oh=0;SDL_GetRendererOutputSize(ren,&ow,&oh);if(ow<=0)ow=W;if(oh<=0)oh=H;
    W_=W;H_=H;vp_x_=0;vp_y_=0;vp_w_=ow;vp_h_=oh;aspect_=(float)W/(float)std::max(1,H);
    glViewport(0,0,ow,oh);
    glDisable(GL_SCISSOR_TEST);glDisable(GL_CULL_FACE);glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_TRUE);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    glClearDepth(1.0);glClear(GL_DEPTH_BUFFER_BIT);
    float cyw=std::cos(yaw),syw=std::sin(yaw),cp=std::cos(pitch),sp=std::sin(pitch);
    float fx=cyw*cp,fy=syw*cp,fz=sp;
    float r0x=-syw,r0y=cyw,r0z=0.0f;
    float u0x=-sp*cyw,u0y=-sp*syw,u0z=cp;
    float rollc=std::cos(roll),rolls=std::sin(roll);
    float rx=r0x*rollc+u0x*rolls,ry=r0y*rollc+u0y*rolls,rz=r0z*rollc+u0z*rolls;
    float ux=-r0x*rolls+u0x*rollc,uy=-r0y*rolls+u0y*rollc,uz=-r0z*rolls+u0z*rollc;
    glUseProgram(inst_prog_);
    glUniform3f(glGetUniformLocation(inst_prog_,"uCamPos"),camx,camy,camz);
    glUniform3f(glGetUniformLocation(inst_prog_,"uRight"),rx,ry,rz);
    glUniform3f(glGetUniformLocation(inst_prog_,"uUp"),ux,uy,uz);
    glUniform3f(glGetUniformLocation(inst_prog_,"uForward"),fx,fy,fz);
    glUniform1f(glGetUniformLocation(inst_prog_,"uTanHalf"),tanHalf);
    glUniform1f(glGetUniformLocation(inst_prog_,"uAspect"),aspect_);
    glUniform1f(glGetUniformLocation(inst_prog_,"uNear"),NEAR_Z);
    glUniform1f(glGetUniformLocation(inst_prog_,"uFar"),FAR_Z);
    glUniform3f(glGetUniformLocation(inst_prog_,"uLight"),lr,lg,lb);
    glUniform3f(glGetUniformLocation(inst_prog_,"uFogColor"),fogR/255.0f,fogG/255.0f,fogB/255.0f);
    glUniform1f(glGetUniformLocation(inst_prog_,"uFogNear"),fogNear);
    glUniform1f(glGetUniformLocation(inst_prog_,"uFogFar"),fogFar);
    glUniform1i(glGetUniformLocation(inst_prog_,"uTex"),0);
    glUseProgram(screen_prog_);
    glUniform1i(glGetUniformLocation(screen_prog_,"uTex"),0);
    glUseProgram(npc_prog_);
    glUniform3f(glGetUniformLocation(npc_prog_,"uCamPos"),camx,camy,camz);
    glUniform3f(glGetUniformLocation(npc_prog_,"uRight"),rx,ry,rz);
    glUniform3f(glGetUniformLocation(npc_prog_,"uUp"),ux,uy,uz);
    glUniform3f(glGetUniformLocation(npc_prog_,"uForward"),fx,fy,fz);
    glUniform1f(glGetUniformLocation(npc_prog_,"uTanHalf"),tanHalf);
    glUniform1f(glGetUniformLocation(npc_prog_,"uAspect"),aspect_);
    glUniform1f(glGetUniformLocation(npc_prog_,"uNear"),NEAR_Z);
    glUniform1f(glGetUniformLocation(npc_prog_,"uFar"),FAR_Z);
    glUniform3f(glGetUniformLocation(npc_prog_,"uLight"),lr,lg,lb);
    glUniform3f(glGetUniformLocation(npc_prog_,"uFogColor"),fogR/255.0f,fogG/255.0f,fogB/255.0f);
    glUniform1f(glGetUniformLocation(npc_prog_,"uFogNear"),fogNear);
    glUniform1f(glGetUniformLocation(npc_prog_,"uFogFar"),fogFar);
    glUseProgram(0);
}
void GlScene::end(){
    if(!ready_)return;
    glUseProgram(saved_.program);
    glBindVertexArray(saved_.vao);
    glBindBuffer(GL_ARRAY_BUFFER,saved_.arraybuf);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,saved_.elementbuf);
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,saved_.tex2d);glActiveTexture(saved_.activeTex);
    glViewport(saved_.viewport[0],saved_.viewport[1],saved_.viewport[2],saved_.viewport[3]);
    if(saved_.blend)glEnable(GL_BLEND);else glDisable(GL_BLEND);
    glBlendFunc(saved_.blendSrc,saved_.blendDst);
    if(saved_.depth)glEnable(GL_DEPTH_TEST);else glDisable(GL_DEPTH_TEST);
    glDepthFunc(saved_.depthFunc);
    if(saved_.cull)glEnable(GL_CULL_FACE);else glDisable(GL_CULL_FACE);
    if(saved_.scissor)glEnable(GL_SCISSOR_TEST);else glDisable(GL_SCISSOR_TEST);
    glColorMask(saved_.colorMask[0],saved_.colorMask[1],saved_.colorMask[2],saved_.colorMask[3]);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER,saved_.fboDraw);
    glBindFramebuffer(GL_READ_FRAMEBUFFER,saved_.fboRead);
}
void GlScene::drawInstances(const GlMesh&mesh,const std::vector<GlInstance>&inst,SDL_Texture*tex,unsigned int gltex){
    if(!ready_||!mesh.vao||inst.empty())return;
    glUseProgram(inst_prog_);
    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER,inst_vbo_);
    glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)(inst.size()*sizeof(GlInstance)),inst.data(),GL_STREAM_DRAW);
    glActiveTexture(GL_TEXTURE0);
    int useTex=0;
    if(tex){if(SDL_GL_BindTexture(tex,nullptr,nullptr)==0)useTex=1;else glBindTexture(GL_TEXTURE_2D,0);}
    else if(gltex){glBindTexture(GL_TEXTURE_2D,gltex);useTex=1;}
    else glBindTexture(GL_TEXTURE_2D,0);
    glUniform1i(glGetUniformLocation(inst_prog_,"uUseTex"),useTex);
    glDrawArraysInstanced(GL_TRIANGLES,0,mesh.count,(GLsizei)inst.size());
    glBindVertexArray(0);
}
void GlScene::buildCube(){
    std::vector<GlVertex> v;
    auto face=[&](float ax,float ay,float az,float bx,float by,float bz,
                  float cx,float cy,float cz,float dx,float dy,float dz,float sh){
        GlVertex q[4];float X[4]={ax,bx,cx,dx},Y[4]={ay,by,cy,dy},Z[4]={az,bz,cz,dz};
        for(int i=0;i<4;i++){q[i].x=X[i];q[i].y=Y[i];q[i].z=Z[i];q[i].r=q[i].g=q[i].b=sh;q[i].a=1;q[i].aux0=0;q[i].aux1=1;}
        int ord[6]={0,1,2,0,2,3};for(int i:ord)v.push_back(q[i]);
    };
    float x0=-0.5f,x1=0.5f,y0=-0.5f,y1=0.5f,z0=-0.5f,z1=0.5f;
    face(x0,y0,z1,x1,y0,z1,x1,y1,z1,x0,y1,z1,1.0f);
    face(x0,y0,z0,x0,y1,z0,x1,y1,z0,x1,y0,z0,0.5f);
    face(x0,y0,z0,x1,y0,z0,x1,y0,z1,x0,y0,z1,0.7f);
    face(x1,y1,z0,x0,y1,z0,x0,y1,z1,x1,y1,z1,0.7f);
    face(x0,y1,z0,x0,y0,z0,x0,y0,z1,x0,y1,z1,0.6f);
    face(x1,y0,z0,x1,y1,z0,x1,y1,z1,x1,y0,z1,0.8f);
    cube_mesh_=createMesh(v);
}
void GlScene::buildSoil(){
    std::vector<GlVertex> v;
    float XY[4][2]={{-0.5f,-0.5f},{0.5f,-0.5f},{0.5f,0.5f},{-0.5f,0.5f}};
    float UV[4][2]={{0,0},{1,0},{1,1},{0,1}};
    GlVertex q[4];
    for(int i=0;i<4;i++){q[i].x=XY[i][0];q[i].y=XY[i][1];q[i].z=0;q[i].u=UV[i][0];q[i].v=UV[i][1];q[i].r=q[i].g=q[i].b=q[i].a=1;q[i].aux0=0;q[i].aux1=1;}
    int ord[6]={0,1,2,0,2,3};for(int i:ord)v.push_back(q[i]);
    soil_mesh_=createMesh(v);
}
void GlScene::buildCrop(int kind){
    std::vector<GlVertex> v;
    auto quad=[&](float ax,float ay,float az,float bx,float by,float bz,
                  float cx,float cy,float cz,float dx,float dy,float dz,
                  Uint8 r,Uint8 g,unsigned char b,float sh){
        GlVertex q[4];float X[4]={ax,bx,cx,dx},Y[4]={ay,by,cy,dy},Z[4]={az,bz,cz,dz};
        for(int i=0;i<4;i++){
            q[i].x=X[i];q[i].y=Y[i];q[i].z=Z[i];
            q[i].r=(float)r*sh/255.0f;q[i].g=(float)g*sh/255.0f;q[i].b=(float)b*sh/255.0f;
            q[i].a=1;q[i].aux0=0;q[i].aux1=1;
        }
        int ord[6]={0,1,2,0,2,3};for(int k:ord)v.push_back(q[k]);
    };
    for(int i=0;i<PLANT_VOXEL_COUNT;i++){
        const PlantVoxelAsset&p=PLANT_VOXELS[i];if((int)p.kind!=kind)continue;
        uint8_t fm=plant_face_masks()[i];if(!fm)continue;
        float x0=p.x-0.5f,x1=p.x+0.5f,y0=p.y-0.5f,y1=p.y+0.5f,z0=p.z,z1=p.z+1.0f;
        if(fm&(1u<<4))quad(x0,y0,z1,x1,y0,z1,x1,y1,z1,x0,y1,z1,p.r,p.g,p.b,1.0f);
        if(fm&(1u<<5))quad(x0,y0,z0,x0,y1,z0,x1,y1,z0,x1,y0,z0,p.r,p.g,p.b,0.5f);
        if(fm&(1u<<3))quad(x0,y0,z0,x1,y0,z0,x1,y0,z1,x0,y0,z1,p.r,p.g,p.b,0.7f);
        if(fm&(1u<<2))quad(x1,y1,z0,x0,y1,z0,x0,y1,z1,x1,y1,z1,p.r,p.g,p.b,0.7f);
        if(fm&(1u<<1))quad(x0,y1,z0,x0,y0,z0,x0,y0,z1,x0,y1,z1,p.r,p.g,p.b,0.6f);
        if(fm&(1u<<0))quad(x1,y0,z0,x1,y1,z0,x1,y1,z1,x1,y0,z1,p.r,p.g,p.b,0.8f);
    }
    if(v.empty()){crop_state_[kind]=2;return;}
    crop_mesh_[kind]=createMesh(v);crop_state_[kind]=1;
}
void GlScene::drawBoxes(const std::vector<GlInstance>&boxes){
    if(boxes.empty())return;
    drawInstances(cube_mesh_,boxes,nullptr,0);
}
void GlScene::drawSoilTiles(const std::vector<GlInstance>&tiles){
    if(tiles.empty())return;
    drawInstances(soil_mesh_,tiles,nullptr,soil_tex_);
}
void GlScene::drawCropInstances(int kind,const std::vector<GlInstance>&inst){
    if(kind<0||kind>=24||inst.empty())return;
    if(crop_state_[kind]==0)buildCrop(kind);
    if(crop_state_[kind]==1)drawInstances(crop_mesh_[kind],inst,nullptr,0);
}
GlNpcMesh GlScene::createNpcMesh(const std::vector<GlNpcVertex>&verts){
    GlNpcMesh m;m.count=(int)verts.size();
    if(verts.empty())return m;
    glGenVertexArrays(1,&m.vao);glGenBuffers(1,&m.vbo);
    glBindVertexArray(m.vao);
    glBindBuffer(GL_ARRAY_BUFFER,m.vbo);
    glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)(verts.size()*sizeof(GlNpcVertex)),verts.data(),GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(GlNpcVertex),(void*)offsetof(GlNpcVertex,x));
    glEnableVertexAttribArray(1);glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(GlNpcVertex),(void*)offsetof(GlNpcVertex,r));
    glEnableVertexAttribArray(2);glVertexAttribPointer(2,3,GL_FLOAT,GL_FALSE,sizeof(GlNpcVertex),(void*)offsetof(GlNpcVertex,shade));
    glBindBuffer(GL_ARRAY_BUFFER,npc_vbo_);
    glEnableVertexAttribArray(5);glVertexAttribPointer(5,3,GL_FLOAT,GL_FALSE,sizeof(GlNpcInstance),(void*)offsetof(GlNpcInstance,x));glVertexAttribDivisor(5,1);
    glEnableVertexAttribArray(6);glVertexAttribPointer(6,2,GL_FLOAT,GL_FALSE,sizeof(GlNpcInstance),(void*)offsetof(GlNpcInstance,cf));glVertexAttribDivisor(6,1);
    glEnableVertexAttribArray(7);glVertexAttribPointer(7,2,GL_FLOAT,GL_FALSE,sizeof(GlNpcInstance),(void*)offsetof(GlNpcInstance,cArm));glVertexAttribDivisor(7,1);
    glEnableVertexAttribArray(8);glVertexAttribPointer(8,2,GL_FLOAT,GL_FALSE,sizeof(GlNpcInstance),(void*)offsetof(GlNpcInstance,cLeg));glVertexAttribDivisor(8,1);
    glEnableVertexAttribArray(9);glVertexAttribPointer(9,3,GL_FLOAT,GL_FALSE,sizeof(GlNpcInstance),(void*)offsetof(GlNpcInstance,bob));glVertexAttribDivisor(9,1);
    glEnableVertexAttribArray(10);glVertexAttribPointer(10,4,GL_FLOAT,GL_FALSE,sizeof(GlNpcInstance),(void*)offsetof(GlNpcInstance,useFac));glVertexAttribDivisor(10,1);
    glEnableVertexAttribArray(11);glVertexAttribPointer(11,3,GL_FLOAT,GL_FALSE,sizeof(GlNpcInstance),(void*)offsetof(GlNpcInstance,accR));glVertexAttribDivisor(11,1);
    glEnableVertexAttribArray(12);glVertexAttribPointer(12,4,GL_FLOAT,GL_FALSE,sizeof(GlNpcInstance),(void*)offsetof(GlNpcInstance,weapon));glVertexAttribDivisor(12,1);
    glEnableVertexAttribArray(13);glVertexAttribPointer(13,1,GL_FLOAT,GL_FALSE,sizeof(GlNpcInstance),(void*)offsetof(GlNpcInstance,headless));glVertexAttribDivisor(13,1);
    glEnableVertexAttribArray(14);glVertexAttribPointer(14,1,GL_FLOAT,GL_FALSE,sizeof(GlNpcInstance),(void*)offsetof(GlNpcInstance,cutMask));glVertexAttribDivisor(14,1);
    glEnableVertexAttribArray(15);glVertexAttribPointer(15,1,GL_FLOAT,GL_FALSE,sizeof(GlNpcInstance),(void*)offsetof(GlNpcInstance,regrow));glVertexAttribDivisor(15,1);
    glEnableVertexAttribArray(3);glVertexAttribPointer(3,2,GL_FLOAT,GL_FALSE,sizeof(GlNpcInstance),(void*)offsetof(GlNpcInstance,sleepYaw));glVertexAttribDivisor(3,1);
    glBindVertexArray(0);glBindBuffer(GL_ARRAY_BUFFER,0);
    return m;
}
void GlScene::drawNpcInstances(const GlNpcMesh&mesh,const std::vector<GlNpcInstance>&inst,
                               float hipx,float hipz,float armx,float armz,float shy){
    if(!ready_||!mesh.vao||inst.empty())return;
    glUseProgram(npc_prog_);
    glUniform1f(glGetUniformLocation(npc_prog_,"uHipX"),hipx);
    glUniform1f(glGetUniformLocation(npc_prog_,"uHipZ"),hipz);
    glUniform1f(glGetUniformLocation(npc_prog_,"uArmX"),armx);
    glUniform1f(glGetUniformLocation(npc_prog_,"uArmZ"),armz);
    glUniform1f(glGetUniformLocation(npc_prog_,"uShy"),shy);
    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER,npc_vbo_);
    glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)(inst.size()*sizeof(GlNpcInstance)),inst.data(),GL_STREAM_DRAW);
    glDrawArraysInstanced(GL_TRIANGLES,0,mesh.count,(GLsizei)inst.size());
    glBindVertexArray(0);
}
void GlScene::drawStaticMesh(const GlMesh&mesh,SDL_Texture*tex,unsigned int gltex){
    if(!ready_||!mesh.vao||mesh.count<=0)return;
    glUseProgram(inst_prog_);
    glBindVertexArray(mesh.vao);
    GlInstance id{};id.sx=id.sy=id.sz=1;id.tr=id.tg=id.tb=1;id.cr=id.cg=id.cb=1;
    glBindBuffer(GL_ARRAY_BUFFER,inst_vbo_);
    glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)sizeof(GlInstance),&id,GL_STREAM_DRAW);
    glActiveTexture(GL_TEXTURE0);
    int useTex=0;
    if(tex){if(SDL_GL_BindTexture(tex,nullptr,nullptr)==0)useTex=1;else glBindTexture(GL_TEXTURE_2D,0);}
    else if(gltex){glBindTexture(GL_TEXTURE_2D,gltex);useTex=1;}
    else glBindTexture(GL_TEXTURE_2D,0);
    glUniform1i(glGetUniformLocation(inst_prog_,"uUseTex"),useTex);
    glDrawArrays(GL_TRIANGLES,0,mesh.count);
    glBindVertexArray(0);
}
void GlScene::drawWorldMesh(const std::vector<GlVertex>&verts,SDL_Texture*tex,unsigned int gltex){
    if(!ready_||verts.empty())return;
    glUseProgram(inst_prog_);
    glBindVertexArray(world_vao_);
    glBindBuffer(GL_ARRAY_BUFFER,world_vbo_);
    glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)(verts.size()*sizeof(GlVertex)),verts.data(),GL_STREAM_DRAW);
    GlInstance id{};id.sx=id.sy=id.sz=1;id.tr=id.tg=id.tb=1;id.cr=id.cg=id.cb=1;
    glBindBuffer(GL_ARRAY_BUFFER,inst_vbo_);
    glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)sizeof(GlInstance),&id,GL_STREAM_DRAW);
    glActiveTexture(GL_TEXTURE0);
    int useTex=0;
    if(tex){if(SDL_GL_BindTexture(tex,nullptr,nullptr)==0)useTex=1;else glBindTexture(GL_TEXTURE_2D,0);}
    else if(gltex){glBindTexture(GL_TEXTURE_2D,gltex);useTex=1;}
    else glBindTexture(GL_TEXTURE_2D,0);
    glUniform1i(glGetUniformLocation(inst_prog_,"uUseTex"),useTex);
    glDrawArrays(GL_TRIANGLES,0,(GLsizei)verts.size());
    glBindVertexArray(0);
}
void GlScene::drawScreenBatch(const std::vector<float>&verts,SDL_Texture*tex,int useTex){
    if(verts.empty())return;
    glUseProgram(screen_prog_);
    glBindVertexArray(screen_vao_);
    glBindBuffer(GL_ARRAY_BUFFER,screen_vbo_);
    glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)(verts.size()*sizeof(float)),verts.data(),GL_STREAM_DRAW);
    glActiveTexture(GL_TEXTURE0);
    if(useTex&&tex)SDL_GL_BindTexture(tex,nullptr,nullptr);
    else glBindTexture(GL_TEXTURE_2D,0);
    glUniform1i(glGetUniformLocation(screen_prog_,"uUseTex"),useTex);
    glDrawArrays(GL_TRIANGLES,0,(GLsizei)(verts.size()/8));
    glBindVertexArray(0);
}
void GlScene::drawScreenScene(const std::vector<SceneTri>&scene,int W,int H){
    if(!ready_||scene.empty())return;
    const float n=NEAR_Z,f=FAR_Z;
    const float A=(f+n)/(f-n),B=(2.0f*f*n)/(f-n);
    static std::vector<float> plain;
    static std::unordered_map<SDL_Texture*,std::vector<float>> texb;
    plain.clear();
    for(auto&kv:texb)kv.second.clear();
    auto pushTri=[&](std::vector<float>&dst,const SceneTri&t){
        float d=std::clamp(t.d,n,f-1.0f);
        float z=A-B/d;
        float cr=t.r/255.0f,cg=t.g/255.0f,cb=t.b/255.0f;
        for(int j=0;j<3;j++){
            float x=t.x[j]*(2.0f/(float)W)-1.0f;
            float y=1.0f-t.y[j]*(2.0f/(float)H);
            dst.push_back(x);dst.push_back(y);dst.push_back(z);
            dst.push_back(cr);dst.push_back(cg);dst.push_back(cb);
            dst.push_back(t.u[j]);dst.push_back(t.v[j]);
        }
    };
    for(auto&t:scene){
        if(t.tex)pushTri(texb[t.tex],t);
        else pushTri(plain,t);
    }
    drawScreenBatch(plain,nullptr,0);
    for(auto&kv:texb)drawScreenBatch(kv.second,kv.first,1);
    glUseProgram(0);
}
