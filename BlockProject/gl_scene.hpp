#pragma once
#include <vector>
#include <cstdint>
#include "scene.hpp"
struct SDL_Window;struct SDL_Renderer;struct SDL_Texture;
// Simple world-space vertex used by the instanced OpenGL renderer.
struct GlVertex {
    float x=0,y=0,z=0;
    float r=1,g=1,b=1,a=1;
    float u=0,v=0;
    float aux0=0,aux1=1; // aux0: 0=use vertex color, 1=use instance color1; aux1: shade
};
struct GlInstance {
    float x=0,y=0,z=0;
    float sx=1,sy=1,sz=1;
    float rot=0;
    float tr=1,tg=1,tb=1;
    float cr=1,cg=1,cb=1;
};
struct GlMesh { unsigned int vao=0,vbo=0; int count=0; };
struct GlNpcVertex { float x,y,z,r,g,b,shade,group,slot; };
struct GlNpcInstance { float x,y,z,cf,sf,cArm,sArm,cLeg,sLeg,bob,sleeping,hurt,useFac,coatR,coatG,coatB,accR,accG,accB; float weapon,swing,block,pad; float headless; float cutMask; float regrow=1.0f; float sleepYaw=0.0f,sleepZ=4.8f; };
struct GlNpcMesh { unsigned int vao=0,vbo=0; int count=0; };
class GlScene {
public:
    static constexpr float NEAR_Z=0.5f;
    static constexpr float FAR_Z=7000.0f;
    bool init(SDL_Window*win,SDL_Renderer*ren);
    bool ready() const { return ready_; }
    void begin(int W,int H,SDL_Renderer*ren,
               float camx,float camy,float camz,float yaw,float pitch,float tanHalf,
               float lr,float lg,float lb,float fogR,float fogG,float fogB,
               float fogNear,float fogFar,float roll=0.0f);
    void end();
    GlMesh createMesh(const std::vector<GlVertex>&verts);
    void drawInstances(const GlMesh&mesh,const std::vector<GlInstance>&inst,
                       SDL_Texture*tex=nullptr,unsigned int gltex=0);
    void drawBoxes(const std::vector<GlInstance>&boxes);
    void drawSoilTiles(const std::vector<GlInstance>&tiles);
    void drawCropInstances(int kind,const std::vector<GlInstance>&inst);
    void drawWorldMesh(const std::vector<GlVertex>&verts,SDL_Texture*tex=nullptr,unsigned int gltex=0);
    void drawStaticMesh(const GlMesh&mesh,SDL_Texture*tex=nullptr,unsigned int gltex=0);
    GlNpcMesh createNpcMesh(const std::vector<GlNpcVertex>&verts);
    void drawNpcInstances(const GlNpcMesh&mesh,const std::vector<GlNpcInstance>&inst,
                          float hipx,float hipz,float armx,float armz,float shy);
    void drawScreenScene(const std::vector<SceneTri>&scene,int W,int H);
private:
    bool ready_=false;
    unsigned int inst_prog_=0,screen_prog_=0,npc_prog_=0;
    unsigned int inst_vbo_=0,npc_vbo_=0;
    unsigned int screen_vao_=0,screen_vbo_=0;
    unsigned int world_vao_=0,world_vbo_=0;
    unsigned int soil_tex_=0;
    GlMesh cube_mesh_,soil_mesh_;
    GlMesh crop_mesh_[24];
    int crop_state_[24]{};
    int vp_x_=0,vp_y_=0,vp_w_=0,vp_h_=0;
    float aspect_=1.0f;
    int W_=0,H_=0;
    // saved SDL/GL state
    struct Saved {
        int program=0,vao=0,arraybuf=0,elementbuf=0,activeTex=0,tex2d=0;
        int viewport[4]{0,0,0,0};
        int fboDraw=0,fboRead=0;
        int blendSrc=0,blendDst=0,depthFunc=0;
        unsigned char blend=0,depth=0,cull=0,scissor=0,colorMask[4]{1,1,1,1};
    } saved_;
    unsigned int loadTextureBMP(const char*path,bool forceOpaque);
    unsigned int makeProgram(const char*vs,const char*fs);
    void buildCube();
    void buildSoil();
    void buildCrop(int kind);
    void setInstanceUniforms(unsigned int prog);
    void drawScreenBatch(const std::vector<float>&verts,SDL_Texture*tex,int useTex);
};
