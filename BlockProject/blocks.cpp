#include "fov.hpp"
#include "blocks.hpp"
#include "gl_scene.hpp"
#include <cmath>
#include <algorithm>
#include <array>

static const float BS=32.0f;
static int chunkCoord(int v){return v>=0?v/16:-((-v+15)/16);}
bool BlockWorld::occupied(int x,int y,int z) const {
    auto it=cells_.find(key(x,y,z)); return it!=cells_.end()&&it->second.type;
}
uint32_t BlockWorld::column_mask(int x,int y) const {
    auto it=colmask_.find(colkey(x,y)); return it==colmask_.end()?0u:it->second;
}
bool BlockWorld::has_blocks_near(int bx,int by) const {
    int cx=chunkCoord(bx),cy=chunkCoord(by);
    for(int dy=-2;dy<=2;dy++)for(int dx=-2;dx<=2;dx++){
        auto it=chunk_count_.find(colkey(cx+dx,cy+dy));
        if(it!=chunk_count_.end()&&it->second>0)return true;
    }
    return false;
}
void BlockWorld::remove_cell(int x,int y,int z,uint64_t k){
    cells_.erase(k);strikes_.erase(k);
    if(z<32){uint64_t ck=colkey(x,y);auto ci=colmask_.find(ck);if(ci!=colmask_.end()){ci->second&=~(1u<<z);if(!ci->second)colmask_.erase(ci);}}
    uint64_t ck=colkey(chunkCoord(x),chunkCoord(y));auto ci=chunk_count_.find(ck);
    if(ci!=chunk_count_.end()){if(--ci->second<=0)chunk_count_.erase(ci);}
    rev_++;
}
bool BlockWorld::place(int x,int y,int z,int type){
    if(!blockType(type)||z<0||z>64)return false;
    uint64_t k=key(x,y,z); if(cells_.find(k)!=cells_.end())return false;
    cells_[k]={ (uint8_t)type }; strikes_.erase(k);
    if(z<32)colmask_[colkey(x,y)]|=(1u<<z);
    chunk_count_[colkey(chunkCoord(x),chunkCoord(y))]++;
    rev_++;
    return true;
}
bool BlockWorld::remove_block(int bx,int by,int bz,int*out_type){
    uint64_t k=key(bx,by,bz);auto it=cells_.find(k);
    if(it==cells_.end()||!it->second.type)return false;
    if(out_type)*out_type=it->second.type;
    remove_cell(bx,by,bz,k);
    return true;
}
bool BlockWorld::raycast(const BlockCamera &cam,float reach,BlockHit &out) const {
    float cy=std::cos(cam.yaw), sy=std::sin(cam.yaw);
    float cp=std::cos(cam.pitch), sp=std::sin(cam.pitch);
    float dx=cy*cp,dy=sy*cp,dz=sp;
    float ox=cam.x,oy=cam.y,oz=cam.z;
    // Ground-plane intersection.  This is the placement surface when no block
    // is hit.
    float groundT=-1.0f;
    if(dz<-0.0001f)groundT=-oz/dz;
    if(groundT>=0.0f&&groundT<=reach&&!out.hit){
        float gx=ox+dx*groundT,gy=oy+dy*groundT;
        int bx=(int)std::floor(gx/BS),by=(int)std::floor(gy/BS),bz=0;
        {
            out.hit=true;out.block=false;out.bx=bx;out.by=by;out.bz=bz;
            out.nx=0;out.ny=0;out.nz=1;out.type=0;out.dist=groundT;
        }
    }
    // DDA through the block grid.
    int bx=(int)std::floor(ox/BS),by=(int)std::floor(oy/BS),bz=(int)std::floor(oz/BS);
    int stepX=dx>0?1:-1,stepY=dy>0?1:-1,stepZ=dz>0?1:-1;
    float tDeltaX=dx==0?1e30f:std::abs(BS/dx);
    float tDeltaY=dy==0?1e30f:std::abs(BS/dy);
    float tDeltaZ=dz==0?1e30f:std::abs(BS/dz);
    auto frac=[&](float v){float f=v-std::floor(v);return f;};
    float tMaxX=dx==0?1e30f:((dx>0?(bx+1)*BS-ox:ox-bx*BS)/std::abs(dx));
    float tMaxY=dy==0?1e30f:((dy>0?(by+1)*BS-oy:oy-by*BS)/std::abs(dy));
    float tMaxZ=dz==0?1e30f:((dz>0?(bz+1)*BS-oz:oz-bz*BS)/std::abs(dz));
    (void)frac;
    float t=0.0f; int nx=0,ny=0,nz=0;
    for(int step=0;step<256&&t<=reach;step++){
        if(occupied(bx,by,bz)){
            if(!out.hit||t<out.dist){
                out.hit=true;out.block=true;out.bx=bx;out.by=by;out.bz=bz;
                out.nx=nx;out.ny=ny;out.nz=nz;out.dist=t;
                out.type=cells_.find(key(bx,by,bz))->second.type;
            }
            return true;
        }
        if(tMaxX<tMaxY&&tMaxX<tMaxZ){
            bx+=stepX;t=tMaxX;tMaxX+=tDeltaX;nx=-stepX;ny=0;nz=0;
        }else if(tMaxY<tMaxZ){
            by+=stepY;t=tMaxY;tMaxY+=tDeltaY;nx=0;ny=-stepY;nz=0;
        }else{
            bz+=stepZ;t=tMaxZ;tMaxZ+=tDeltaZ;nx=0;ny=0;nz=-stepZ;
        }
    }
    return out.hit;
}
BlockStrike BlockWorld::axe_hit(const BlockCamera &cam,float now){
    BlockStrike out; BlockHit h;
    if(!raycast(cam,6.0f*BS,h)||!h.block)return out;
    uint64_t k=key(h.bx,h.by,h.bz); auto it=cells_.find(k);
    if(it==cells_.end())return out;
    if(it->second.type>=119)return out; // stone needs a pickaxe
    StrikeState &st=strikes_[k]; st.strikes++; st.hit_until=now+0.35f;
    out.hit=true;out.type=it->second.type;out.bx=h.bx;out.by=h.by;out.bz=h.bz;
    int need=1; // placed blocks are deliberately one axe strike
    if(st.strikes>=need){out.broken=true;remove_cell(h.bx,h.by,h.bz,k);}
    return out;
}
BlockStrike BlockWorld::pickaxe_hit(const BlockCamera &cam,float now){
    BlockStrike out; BlockHit h;
    if(!raycast(cam,6.0f*BS,h)||!h.block)return out;
    uint64_t k=key(h.bx,h.by,h.bz); auto it=cells_.find(k);
    if(it==cells_.end())return out;
    if(it->second.type<119)return out; // pickaxe only mines stone
    StrikeState &st=strikes_[k]; st.strikes++; st.hit_until=now+0.35f;
    out.hit=true;out.type=it->second.type;out.bx=h.bx;out.by=h.by;out.bz=h.bz;
    if(st.strikes>=1){out.broken=true;remove_cell(h.bx,h.by,h.bz,k);}
    return out;
}
void BlockWorld::collect_gl(GlScene&gl,const BlockCamera&cam,
                            const std::map<int,SDL_Texture*>&textures,
                            float px,float py,float now) const{
    (void)cam;(void)px;(void)py;(void)now;
    static uint64_t built_rev=0;
    static std::map<int,GlMesh> meshes;
    if(built_rev!=rev_){
        built_rev=rev_;
        std::map<int,std::vector<GlVertex>> groups;
        auto addFace=[&](int type,const float q[4][3],int shade){
            auto&dst=groups[type];
            GlVertex v[4];
            float uv[4][2]={{0,0},{1,0},{1,1},{0,1}};
            for(int i=0;i<4;i++){
                v[i].x=q[i][0];v[i].y=q[i][1];v[i].z=q[i][2];
                float sh=shade/255.0f;v[i].r=v[i].g=v[i].b=sh;v[i].a=1;
                v[i].u=uv[i][0];v[i].v=uv[i][1];v[i].aux0=0;v[i].aux1=1;
            }
            int ord[6]={0,1,2,0,2,3};for(int i:ord)dst.push_back(v[i]);
        };
        for(auto&kv:cells_){
            int bx=(int)((kv.first>>42)&0x1FFFFF);
            int by=(int)((kv.first>>21)&0x1FFFFF);
            int bz=(int)(kv.first&0x1FFFFF);
            if(bx&0x100000)bx|=~0x1FFFFF;if(by&0x100000)by|=~0x1FFFFF;if(bz&0x100000)bz|=~0x1FFFFF;
            int type=kv.second.type;
            float x0=bx*BS,x1=x0+BS,y0=by*BS,y1=y0+BS,z0=bz*BS,z1=z0+BS;
            float q[6][4][3]={
                {{x0,y0,z1},{x1,y0,z1},{x1,y1,z1},{x0,y1,z1}},
                {{x0,y0,z0},{x0,y1,z0},{x1,y1,z0},{x1,y0,z0}},
                {{x0,y0,z0},{x1,y0,z0},{x1,y0,z1},{x0,y0,z1}},
                {{x1,y1,z0},{x0,y1,z0},{x0,y1,z1},{x1,y1,z1}},
                {{x0,y1,z0},{x0,y0,z0},{x0,y0,z1},{x0,y1,z1}},
                {{x1,y0,z0},{x1,y1,z0},{x1,y1,z1},{x1,y0,z1}}
            };
            static const float fn[6][3]={{0,0,1},{0,0,-1},{0,-1,0},{0,1,0},{-1,0,0},{1,0,0}};
            for(int fi=0;fi<6;fi++){
                if(occupied(bx+(int)fn[fi][0],by+(int)fn[fi][1],bz+(int)fn[fi][2]))continue;
                int shade=fi==0?255:(fi==1?145:(fi==2||fi==4?205:225));
                addFace(type,q[fi],shade);
            }
        }
        meshes.clear();
        for(auto&kv:groups)if(!kv.second.empty())meshes[kv.first]=gl.createMesh(kv.second);
    }
    for(auto&kv:meshes){
        auto it=textures.find(kv.first);if(it==textures.end())continue;
        gl.drawStaticMesh(kv.second,it->second);
    }
}
bool BlockWorld::overlaps_player(int bx,int by,int bz,float x,float y,float z,
                                 float radius,float height) const {
    float x0=bx*BS,x1=x0+BS,y0=by*BS,y1=y0+BS,z0=bz*BS,z1=z0+BS;
    return x+radius>x0&&x-radius<x1&&y+radius>y0&&y-radius<y1&&
           z+height>z0&&z<z1;
}
bool BlockWorld::grounded(float x,float y,float z,float radius) const {
    if(z<=0.01f)return true;
    int bx0=(int)std::floor((x-radius)/BS),bx1=(int)std::floor((x+radius)/BS);
    int by0=(int)std::floor((y-radius)/BS),by1=(int)std::floor((y+radius)/BS);
    int bz=(int)std::floor((z-1.5f)/BS);
    for(int by=by0;by<=by1;by++)for(int bx=bx0;bx<=bx1;bx++){
        if(!occupied(bx,by,bz))continue;
        float x0=bx*BS,x1=x0+BS,y0=by*BS,y1=y0+BS,z1=(bz+1)*BS;
        if(x+radius>x0&&x-radius<x1&&y+radius>y0&&y-radius<y1&&std::fabs(z-z1)<=1.5f)return true;
    }
    return false;
}
void BlockWorld::collide_player(float &x,float &y,float &z,float &vz,
                                float radius,float height) const {
    int bx0=(int)std::floor((x-radius)/BS),bx1=(int)std::floor((x+radius)/BS);
    int by0=(int)std::floor((y-radius)/BS),by1=(int)std::floor((y+radius)/BS);
    int bz0=(int)std::floor(z/BS),bz1=(int)std::floor((z+height)/BS);
    for(int bz=bz0;bz<=bz1;bz++)for(int by=by0;by<=by1;by++)for(int bx=bx0;bx<=bx1;bx++){
        if(!occupied(bx,by,bz))continue;
        float x0=bx*BS,x1=x0+BS,y0=by*BS,y1=y0+BS,z0=bz*BS,z1=z0+BS;
        if(!(x+radius>x0&&x-radius<x1&&y+radius>y0&&y-radius<y1&&z+height>z0&&z<z1))continue;
        // Land on top when the feet are near the top of the block.
        if(vz<=0.0f&&z>=z1-10.0f){z=z1;vz=0.0f;continue;}
        float overL=(x+radius)-x0,overR=x1-(x-radius);
        float overT=(y+radius)-y0,overB=y1-(y-radius);
        float mx=std::min(overL,overR),my=std::min(overT,overB);
        if(mx<my){if(overL<overR)x=x0-radius;else x=x1+radius;}
        else{if(overT<overB)y=y0-radius;else y=y1+radius;}
    }
}
void BlockWorld::draw(SDL_Renderer *r,int W,int H,const BlockCamera &cam,
                      const std::map<int,SDL_Texture*> &textures,
                      float px,float py,float now) const {
    struct Face{float x[4],y[4],u[4],v[4],d[4];int type;int shade;};
    std::vector<Face> faces;
    float f=W*.5f/fov_tan();
    float cy=std::cos(cam.yaw),sy=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cy*cp,fy=sy*cp,fz=sp,rx=-sy,ry=cy,ux=-sp*cy,uy=-sp*sy,uz=cp;
    auto proj=[&](float wx,float wy,float wz,float&sx,float&syout,float&d){
        float dx=wx-cam.x,dy=wy-cam.y,dz=wz-cam.z;d=fx*dx+fy*dy+fz*dz;
        if(d<4)return false;
        float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;
        sx=W*.5f+f*xx/d;syout=H*.5f-f*yy/d;return true;
    };
    for(auto &kv:cells_){
        int bx=(int)((kv.first>>42)&0x1FFFFF);
        int by=(int)((kv.first>>21)&0x1FFFFF);
        int bz=(int)(kv.first&0x1FFFFF);
        // Sign extension for negative coordinates.
        if(bx&0x100000)bx|=~0x1FFFFF; if(by&0x100000)by|=~0x1FFFFF; if(bz&0x100000)bz|=~0x1FFFFF;
        float wx=(bx+.5f)*BS,wy=(by+.5f)*BS;
        if(std::hypot(wx-px,wy-py)>5200.0f)continue;
        int type=kv.second.type;
        float x0=bx*BS,x1=x0+BS,y0=by*BS,y1=y0+BS,z0=bz*BS,z1=z0+BS;
        float q[6][4][3]={
            {{x0,y0,z1},{x1,y0,z1},{x1,y1,z1},{x0,y1,z1}}, // top
            {{x0,y0,z0},{x0,y1,z0},{x1,y1,z0},{x1,y0,z0}}, // bottom
            {{x0,y0,z0},{x1,y0,z0},{x1,y0,z1},{x0,y0,z1}}, // -y
            {{x1,y1,z0},{x0,y1,z0},{x0,y1,z1},{x1,y1,z1}}, // +y
            {{x0,y1,z0},{x0,y0,z0},{x0,y0,z1},{x0,y1,z1}}, // -x
            {{x1,y0,z0},{x1,y1,z0},{x1,y1,z1},{x1,y0,z1}}  // +x
        };
        for(int fi=0;fi<6;fi++){
            // Only rasterize the outward-facing side of the cube.  Without
            // this the hidden back faces can cover the visible face after
            // the per-cell depth sort.
            static const float fn[6][3]={{0,0,1},{0,0,-1},{0,-1,0},{0,1,0},{-1,0,0},{1,0,0}};
            float ccx=0,ccy=0,ccz=0;
            for(int j=0;j<4;j++){ccx+=q[fi][j][0];ccy+=q[fi][j][1];ccz+=q[fi][j][2];}
            ccx/=4;ccy/=4;ccz/=4;
            if(fn[fi][0]*(cam.x-ccx)+fn[fi][1]*(cam.y-ccy)+fn[fi][2]*(cam.z-ccz)<=0)continue;
            // Never rasterise the face between two solid neighbouring blocks.
            // These coplanar internal faces caused flickering seams when
            // planks were placed next to each other.
            if(occupied(bx+(int)fn[fi][0],by+(int)fn[fi][1],bz+(int)fn[fi][2]))continue;
            const int SUB=1;
            for(int sy=0;sy<SUB;sy++)for(int sx=0;sx<SUB;sx++){
                float a0=(float)sx/SUB,a1=(float)(sx+1)/SUB;
                float b0=(float)sy/SUB,b1=(float)(sy+1)/SUB;
                auto at=[&](float a,float b,float &X,float &Y,float &Z){
                    float l[3],r[3];
                    for(int k=0;k<3;k++){
                        l[k]=q[fi][0][k]+(q[fi][1][k]-q[fi][0][k])*a;
                        r[k]=q[fi][3][k]+(q[fi][2][k]-q[fi][3][k])*a;
                    }
                    X=l[0]+(r[0]-l[0])*b;Y=l[1]+(r[1]-l[1])*b;Z=l[2]+(r[2]-l[2])*b;
                };
                float X[4],Y[4],Z[4];
                at(a0,b0,X[0],Y[0],Z[0]);at(a1,b0,X[1],Y[1],Z[1]);
                at(a1,b1,X[2],Y[2],Z[2]);at(a0,b1,X[3],Y[3],Z[3]);
                Face fc;fc.type=type;fc.shade=fi==0?255:(fi==1?145:(fi==2||fi==4?205:225));
                bool ok=true;float sum=0;
                for(int j=0;j<4;j++){
                    if(!proj(X[j],Y[j],Z[j],fc.x[j],fc.y[j],fc.d[j])){ok=false;break;}
                    sum+=fc.d[j];
                }
                if(!ok)continue;
                fc.u[0]=a0;fc.u[1]=a1;fc.u[2]=a1;fc.u[3]=a0;
                fc.v[0]=b0;fc.v[1]=b0;fc.v[2]=b1;fc.v[3]=b1;
                (void)sum;faces.push_back(fc);
            }
        }
    }
    std::sort(faces.begin(),faces.end(),[](const Face&a,const Face&b){return a.d[0]+a.d[1]+a.d[2]+a.d[3] > b.d[0]+b.d[1]+b.d[2]+b.d[3];});
    for(auto &fc:faces){
        auto ti=textures.find(fc.type);
        SDL_Texture*t=ti==textures.end()?nullptr:ti->second;
        if(!t)continue;
        SDL_SetTextureColorMod(t,fc.shade,fc.shade,fc.shade);
        SDL_Vertex v[6];int tri[6]={0,1,2,0,2,3};
        for(int i=0;i<6;i++){int j=tri[i];v[i].position={fc.x[j],fc.y[j]};v[i].color={255,255,255,255};v[i].tex_coord={fc.u[j],fc.v[j]};}
        SDL_RenderGeometry(r,t,v,6,nullptr,0);
        SDL_SetTextureColorMod(t,255,255,255);
    }
}

void BlockWorld::collect(int W,int H,const BlockCamera &cam,
                         const std::map<int,SDL_Texture*> &textures,
                         float px,float py,float now,std::vector<SceneTri>&out) const {
    struct Face{float x[4],y[4],u[4],v[4],d[4];int type;int shade;};
    std::vector<Face> faces;
    float f=W*.5f/fov_tan();
    float cy=std::cos(cam.yaw),sy=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cy*cp,fy=sy*cp,fz=sp,rx=-sy,ry=cy,ux=-sp*cy,uy=-sp*sy,uz=cp;
    auto proj=[&](float wx,float wy,float wz,float&sx,float&syout,float&d){
        float dx=wx-cam.x,dy=wy-cam.y,dz=wz-cam.z;d=fx*dx+fy*dy+fz*dz;
        if(d<4)return false;
        float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;
        sx=W*.5f+f*xx/d;syout=H*.5f-f*yy/d;return true;
    };
    for(auto &kv:cells_){
        int bx=(int)((kv.first>>42)&0x1FFFFF);
        int by=(int)((kv.first>>21)&0x1FFFFF);
        int bz=(int)(kv.first&0x1FFFFF);
        if(bx&0x100000)bx|=~0x1FFFFF; if(by&0x100000)by|=~0x1FFFFF; if(bz&0x100000)bz|=~0x1FFFFF;
        float wx=(bx+.5f)*BS,wy=(by+.5f)*BS;
        if(std::hypot(wx-px,wy-py)>5200.0f)continue;
        int type=kv.second.type;
        float x0=bx*BS,x1=x0+BS,y0=by*BS,y1=y0+BS,z0=bz*BS,z1=z0+BS;
        float q[6][4][3]={
            {{x0,y0,z1},{x1,y0,z1},{x1,y1,z1},{x0,y1,z1}},
            {{x0,y0,z0},{x0,y1,z0},{x1,y1,z0},{x1,y0,z0}},
            {{x0,y0,z0},{x1,y0,z0},{x1,y0,z1},{x0,y0,z1}},
            {{x1,y1,z0},{x0,y1,z0},{x0,y1,z1},{x1,y1,z1}},
            {{x0,y1,z0},{x0,y0,z0},{x0,y0,z1},{x0,y1,z1}},
            {{x1,y0,z0},{x1,y1,z0},{x1,y1,z1},{x1,y0,z1}}
        };
        for(int fi=0;fi<6;fi++){
            static const float fn[6][3]={{0,0,1},{0,0,-1},{0,-1,0},{0,1,0},{-1,0,0},{1,0,0}};
            float ccx=0,ccy=0,ccz=0;
            for(int j=0;j<4;j++){ccx+=q[fi][j][0];ccy+=q[fi][j][1];ccz+=q[fi][j][2];}
            ccx/=4;ccy/=4;ccz/=4;
            if(fn[fi][0]*(cam.x-ccx)+fn[fi][1]*(cam.y-ccy)+fn[fi][2]*(cam.z-ccz)<=0)continue;
            // Never rasterise the face between two solid neighbouring blocks.
            // These coplanar internal faces caused flickering seams when
            // planks were placed next to each other.
            if(occupied(bx+(int)fn[fi][0],by+(int)fn[fi][1],bz+(int)fn[fi][2]))continue;
            const int SUB=1;
            for(int syi=0;syi<SUB;syi++)for(int sxi=0;sxi<SUB;sxi++){
                float a0=(float)sxi/SUB,a1=(float)(sxi+1)/SUB;
                float b0=(float)syi/SUB,b1=(float)(syi+1)/SUB;
                auto at=[&](float a,float b,float &X,float &Y,float &Z){
                    float l[3],r[3];
                    for(int k=0;k<3;k++){
                        l[k]=q[fi][0][k]+(q[fi][1][k]-q[fi][0][k])*a;
                        r[k]=q[fi][3][k]+(q[fi][2][k]-q[fi][3][k])*a;
                    }
                    X=l[0]+(r[0]-l[0])*b;Y=l[1]+(r[1]-l[1])*b;Z=l[2]+(r[2]-l[2])*b;
                };
                float X[4],Y[4],Z[4];
                at(a0,b0,X[0],Y[0],Z[0]);at(a1,b0,X[1],Y[1],Z[1]);
                at(a1,b1,X[2],Y[2],Z[2]);at(a0,b1,X[3],Y[3],Z[3]);
                Face fc;fc.type=type;fc.shade=fi==0?255:(fi==1?145:(fi==2||fi==4?205:225));
                bool ok=true;float sum=0;
                for(int j=0;j<4;j++){
                    if(!proj(X[j],Y[j],Z[j],fc.x[j],fc.y[j],fc.d[j])){ok=false;break;}
                    sum+=fc.d[j];
                }
                if(!ok)continue;
                fc.u[0]=a0;fc.u[1]=a1;fc.u[2]=a1;fc.u[3]=a0;
                fc.v[0]=b0;fc.v[1]=b0;fc.v[2]=b1;fc.v[3]=b1;
                (void)sum;faces.push_back(fc);
            }
        }
    }
    for(auto &fc:faces){
        auto ti=textures.find(fc.type);
        SDL_Texture*t=ti==textures.end()?nullptr:ti->second;
        if(!t)continue;
        Uint8 sh=fc.shade;
        SceneTri a; a.tex=t;a.d=(fc.d[0]+fc.d[1]+fc.d[2])/3.0f;a.r=sh;a.g=sh;a.b=sh;
        a.x[0]=fc.x[0];a.y[0]=fc.y[0];a.u[0]=fc.u[0];a.v[0]=fc.v[0];
        a.x[1]=fc.x[1];a.y[1]=fc.y[1];a.u[1]=fc.u[1];a.v[1]=fc.v[1];
        a.x[2]=fc.x[2];a.y[2]=fc.y[2];a.u[2]=fc.u[2];a.v[2]=fc.v[2];
        out.push_back(a);
        SceneTri b; b.tex=t;b.d=(fc.d[0]+fc.d[2]+fc.d[3])/3.0f;b.r=sh;b.g=sh;b.b=sh;
        b.x[0]=fc.x[0];b.y[0]=fc.y[0];b.u[0]=fc.u[0];b.v[0]=fc.v[0];
        b.x[1]=fc.x[2];b.y[1]=fc.y[2];b.u[1]=fc.u[2];b.v[1]=fc.v[2];
        b.x[2]=fc.x[3];b.y[2]=fc.y[3];b.u[2]=fc.u[3];b.v[2]=fc.v[3];
        out.push_back(b);
    }
}

#include "saveio.hpp"
void BlockWorld::save(std::ostream&o) const{
    wpod(o,(uint32_t)cells_.size());
    for(auto &kv:cells_){wpod(o,kv.first);wpod(o,kv.second.type);}
}
void BlockWorld::load(std::istream&i){
    cells_.clear();colmask_.clear();chunk_count_.clear();strikes_.clear();uint32_t n=0;rpod(i,n);
    for(uint32_t k=0;k<n;k++){
        uint64_t key;uint8_t type;rpod(i,key);rpod(i,type);cells_[key].type=type;
        int bx=(int)((key>>42)&0x1FFFFF);
        int by=(int)((key>>21)&0x1FFFFF);
        int bz=(int)(key&0x1FFFFF);
        if(bx&0x100000)bx|=~0x1FFFFF;if(by&0x100000)by|=~0x1FFFFF;
        if(type&&bz>=0&&bz<32)colmask_[colkey(bx,by)]|=(1u<<bz);
        if(type)chunk_count_[colkey(chunkCoord(bx),chunkCoord(by))]++;
    }
    rev_++;
}
std::vector<BlockEntry> BlockWorld::entries() const{
    std::vector<BlockEntry> out;out.reserve(cells_.size());
    for(auto &kv:cells_){
        int bx=(int)((kv.first>>42)&0x1FFFFF);
        int by=(int)((kv.first>>21)&0x1FFFFF);
        int bz=(int)(kv.first&0x1FFFFF);
        if(bx&0x100000)bx|=~0x1FFFFF; if(by&0x100000)by|=~0x1FFFFF; if(bz&0x100000)bz|=~0x1FFFFF;
        out.push_back({bx,by,bz,(int)kv.second.type});
    }
    return out;
}
void BlockWorld::clear_all(){cells_.clear();colmask_.clear();chunk_count_.clear();strikes_.clear();rev_++;}
