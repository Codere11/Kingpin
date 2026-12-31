#include "fov.hpp"
#include "stone_clumps.hpp"
#include "stones.hpp"
#include "gl_scene.hpp"
#include "biomes.hpp"
#include <algorithm>
#include <cmath>
#include <random>
#include <unordered_set>
#include <cstdint>
#include <fstream>
#include "saveio.hpp"

static uint32_t shash(uint32_t x,uint32_t y,uint32_t s){
    uint32_t h=x*374761393u+y*668265263u+s*1013904223u;
    h=(h^(h>>13))*1274126177u;return h^(h>>16);
}
static float shr(uint32_t h){return (h&0xFFFFFF)/16777216.0f;}
static const float TILE=32.0f;

uint64_t StoneSystem::block_key(int bx,int by,int bz){
    const uint64_t m=0x1FFFFFULL;
    return (((uint64_t)((uint32_t)bx)&m)<<42)|
           (((uint64_t)((uint32_t)by)&m)<<21)|
           ((uint64_t)((uint32_t)bz)&m);
}

void StoneSystem::ensure_around(float px,float py,float radius){
    if(blocked_){
        for(auto it=clumps_.begin();it!=clumps_.end();){
            if(blocked_(it->second.x,it->second.y)){it=clumps_.erase(it);rev_++;}
            else ++it;
        }
    }
    // Dense, seed-driven clump lattice.  The 500-unit spacing and high keep
    // chance make the stone field feel like a field of rock piles rather than
    // a rare decoration.
    const float CELL=500.0f;
    int x0=(int)std::floor((px-radius)/CELL),x1=(int)std::ceil((px+radius)/CELL);
    int y0=(int)std::floor((py-radius)/CELL),y1=(int)std::ceil((py+radius)/CELL);
    for(int gy=y0;gy<=y1;gy++)for(int gx=x0;gx<=x1;gx++){
        uint32_t h=shash((uint32_t)gx,(uint32_t)gy,seed_^salt_);
        if((h%100u)>=82u)continue;
        float cx=gx*CELL+(0.18f+0.64f*shr(h*1664525u+1013904223u))*CELL;
        float cy=gy*CELL+(0.18f+0.64f*shr(h*22695477u+1u))*CELL;
        if(std::hypot(cx-px,cy-py)>radius+180.0f)continue;
        if(std::hypot(cx-px,cy-py)<240.0f)continue;
        GroundSample gs;bp_ground_sample(cx,cy,(int)seed_,0,0,0,&gs);
        if(gs.biome!=biome_)continue;
        if(blocked_&&(blocked_(cx,cy)||blocked_(cx+96.0f,cy)||blocked_(cx-96.0f,cy)||blocked_(cx,cy+96.0f)||blocked_(cx,cy-96.0f)))continue;
        uint64_t ck=clump_key(gx,gy);
        if(clumps_.find(ck)!=clumps_.end())continue;
        int kinds=last_item_-first_item_+1;if(kinds<1)kinds=1;
        Clump c;c.x=cx;c.y=cy;c.kind=(uint8_t)(h%(uint32_t)kinds);
        int target=14+(int)((h>>9)%22u); // 14..35 blocks
        int rad=2;                        // 13 columns, always taller than flat
        struct Column { int dx,dy,h; };
        std::vector<Column> cols;
        for(int dy=-rad;dy<=rad;dy++)for(int dx=-rad;dx<=rad;dx++){
            if(dx*dx+dy*dy>rad*rad)continue;
            float edge=std::sqrt((float)(dx*dx+dy*dy))/(float)(rad+0.6f);
            int ch=1;
            if(edge<0.88f)ch=2;
            if(edge<0.58f)ch=3;
            if(edge<0.26f)ch=4;
            cols.push_back({dx,dy,ch});
        }
        if(cols.empty())continue;
        int total=0;for(auto &q:cols)total+=q.h;
        // Grow/shrink the heap to the required 14..35 block count while
        // keeping the centre columns tall and the outer edge low.
        while(total<target){
            int best=-1;for(int i=0;i<(int)cols.size();i++)if(cols[i].h<4&&(best<0||cols[i].h>cols[best].h))best=i;
            if(best<0)break;cols[best].h++;total++;
        }
        while(total>target){
            int best=-1;for(int i=0;i<(int)cols.size();i++)if(cols[i].h>1&&(best<0||cols[i].h<cols[best].h))best=i;
            if(best<0)break;cols[best].h--;total--;
        }
        std::mt19937 rng(h^0xA57E1u);
        std::shuffle(cols.begin(),cols.end(),rng);
        std::unordered_set<uint64_t> used;
        for(auto &q:cols){
            int bx=(int)std::floor((cx+q.dx*TILE)/TILE);
            int by=(int)std::floor((cy+q.dy*TILE)/TILE);
            for(int bz=0;bz<q.h;bz++){
                uint64_t bk=block_key(bx,by,bz);
                if(used.count(bk)||mined_.count(bk))continue;
                used.insert(bk);c.blocks.push_back({bx,by,bz,c.kind});
            }
        }
        if(!c.blocks.empty()){clumps_[ck]=std::move(c);rev_++;}
    }
}

static void project(const StoneCamera&cam,int W,int H,float x,float y,float z,
                    float &sx,float &sy,float &d){
    float cy=std::cos(cam.yaw),syaw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cy*cp,fy=syaw*cp,fz=sp,rx=-syaw,ry=cy,ux=-sp*cy,uy=-sp*syaw,uz=cp;
    float dx=x-cam.x,dy=y-cam.y,dz=z-cam.z;d=fx*dx+fy*dy+fz*dz;
    float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;
    float f=W*.5f/fov_tan();
    sx=W*.5f+f*xx/std::max(0.1f,d);sy=H*.5f-f*yy/std::max(0.1f,d);
}

void StoneSystem::collect(int W,int H,const StoneCamera&cam,float px,float py,
                          const std::map<int,SDL_Texture*>&textures,std::vector<SceneTri>&out) const {
    for(auto &kv:clumps_){
        const Clump &c=kv.second;
        if(std::hypot(c.x-px,c.y-py)>5200.0f)continue;
        std::unordered_set<uint64_t> occ;
        for(auto &b:c.blocks)occ.insert(block_key(b.bx,b.by,b.bz));
        for(auto &b:c.blocks){
            uint64_t bk=block_key(b.bx,b.by,b.bz);
            if(mined_.count(bk))continue;
            auto ti=textures.find(item_for_kind(b.stone));
            if(ti==textures.end()||!ti->second)continue;
            SDL_Texture *tex=ti->second;
            float x0=b.bx*TILE,x1=x0+TILE,y0=b.by*TILE,y1=y0+TILE,z0=b.bz*TILE,z1=z0+TILE;
            static const float fn[6][3]={{0,0,1},{0,0,-1},{0,-1,0},{0,1,0},{-1,0,0},{1,0,0}};
            float q[6][4][3]={
                {{x0,y0,z1},{x1,y0,z1},{x1,y1,z1},{x0,y1,z1}},
                {{x0,y0,z0},{x0,y1,z0},{x1,y1,z0},{x1,y0,z0}},
                {{x0,y0,z0},{x1,y0,z0},{x1,y0,z1},{x0,y0,z1}},
                {{x1,y1,z0},{x0,y1,z0},{x0,y1,z1},{x1,y1,z1}},
                {{x0,y1,z0},{x0,y0,z0},{x0,y0,z1},{x0,y1,z1}},
                {{x1,y0,z0},{x1,y1,z0},{x1,y1,z1},{x1,y0,z1}}
            };
            for(int fi=0;fi<6;fi++){
                int ox=b.bx+(int)fn[fi][0],oy=b.by+(int)fn[fi][1],oz=b.bz+(int)fn[fi][2];
                if(occ.count(block_key(ox,oy,oz)))continue;
                float X[4],Y[4],D[4];bool ok=true;
                for(int j=0;j<4;j++){
                    project(cam,W,H,q[fi][j][0],q[fi][j][1],q[fi][j][2],X[j],Y[j],D[j]);
                    if(D[j]<6.0f)ok=false;
                }
                if(!ok)continue;
                Uint8 shade=fi==0?255:(fi==1?150:(fi==2||fi==4?205:225));
                float d=(D[0]+D[1]+D[2]+D[3])*.25f;
                SceneTri a;a.tex=tex;a.d=d;a.r=shade;a.g=shade;a.b=shade;
                a.x[0]=X[0];a.y[0]=Y[0];a.u[0]=0;a.v[0]=0;
                a.x[1]=X[1];a.y[1]=Y[1];a.u[1]=1;a.v[1]=0;
                a.x[2]=X[2];a.y[2]=Y[2];a.u[2]=1;a.v[2]=1;
                out.push_back(a);
                SceneTri b2=a;
                b2.x[0]=X[0];b2.y[0]=Y[0];b2.u[0]=0;b2.v[0]=0;
                b2.x[1]=X[2];b2.y[1]=Y[2];b2.u[1]=1;b2.v[1]=1;
                b2.x[2]=X[3];b2.y[2]=Y[3];b2.u[2]=0;b2.v[2]=1;
                out.push_back(b2);
            }
        }
    }
}

StoneHit StoneSystem::pickaxe_hit(const StoneCamera&cam,float reach){
    StoneHit out;
    float cy=std::cos(cam.yaw),sy=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float dx=cy*cp,dy=sy*cp,dz=sp;
    float best=reach+1.0f;
    for(auto &kv:clumps_){
        Clump &c=kv.second;
        if(std::fabs(c.x-cam.x)>640.0f||std::fabs(c.y-cam.y)>640.0f)continue;
        for(auto &b:c.blocks){
            uint64_t bk=block_key(b.bx,b.by,b.bz);
            if(mined_.count(bk))continue;
            float x0=b.bx*TILE,x1=x0+TILE,y0=b.by*TILE,y1=y0+TILE,z0=b.bz*TILE,z1=z0+TILE;
            float tmin=0,tmax=reach;
            auto slab=[&](float o,float d,float lo,float hi)->bool{
                if(std::fabs(d)<1e-6f)return o>=lo&&o<=hi;
                float a=(lo-o)/d,bb=(hi-o)/d;if(a>bb)std::swap(a,bb);
                tmin=std::max(tmin,a);tmax=std::min(tmax,bb);return tmin<=tmax;
            };
            if(!slab(cam.x,dx,x0,x1)||!slab(cam.y,dy,y0,y1)||!slab(cam.z,dz,z0,z1))continue;
            if(tmin<best){best=tmin;out.hit=true;out.item=item_for_kind(b.stone);out.bx=b.bx;out.by=b.by;out.bz=b.bz;}
        }
    }
    if(out.hit){mined_.insert(block_key(out.bx,out.by,out.bz));rev_++;}
    return out;
}

bool StoneSystem::collide(float &px,float &py,float radius) const {
    bool hit=false;
    for(auto &kv:clumps_){
        const Clump &c=kv.second;
        if(std::fabs(c.x-px)>500||std::fabs(c.y-py)>500)continue;
        for(auto &b:c.blocks){
            if(mined_.count(block_key(b.bx,b.by,b.bz)))continue;
            float x0=b.bx*TILE,x1=x0+TILE,y0=b.by*TILE,y1=y0+TILE;
            if(px+radius<=x0||px-radius>=x1||py+radius<=y0||py-radius>=y1)continue;
            float oL=(px+radius)-x0,oR=x1-(px-radius),oT=(py+radius)-y0,oB=y1-(py-radius);
            float mx=std::min(oL,oR),my=std::min(oT,oB);
            if(mx<my){if(oL<oR)px=x0-radius;else px=x1+radius;}
            else{if(oT<oB)py=y0-radius;else py=y1+radius;}
            hit=true;
        }
    }
    return hit;
}

void StoneSystem::save(std::ostream&o) const{
    wpod(o,(uint32_t)mined_.size());
    for(uint64_t k:mined_)wpod(o,k);
}
void StoneSystem::load(std::istream&i){
    mined_.clear();uint32_t n=0;rpod(i,n);
    for(uint32_t k=0;k<n;k++){uint64_t key;rpod(i,key);mined_.insert(key);}
    rev_++;
}
void StoneSystem::collect_gl(GlScene&gl,const StoneCamera&cam,float px,float py,
                             const std::map<int,SDL_Texture*>&textures) const{
    (void)cam;(void)px;(void)py;
    static uint64_t built_rev=0;
    static std::map<int,GlMesh> meshes;
    if(built_rev!=rev_){
        built_rev=rev_;
        std::map<int,std::vector<GlVertex>> groups;
        for(auto&kv:clumps_){
            const Clump&c=kv.second;
            std::unordered_set<uint64_t> occ;occ.reserve(c.blocks.size()*2);
            for(auto&b:c.blocks)occ.insert(block_key(b.bx,b.by,b.bz));
            for(auto&b:c.blocks){
                uint64_t bk=block_key(b.bx,b.by,b.bz);
                if(mined_.count(bk))continue;
                int item=item_for_kind(b.stone);
                auto ti=textures.find(item);if(ti==textures.end()||!ti->second)continue;
                float x0=b.bx*TILE,x1=x0+TILE,y0=b.by*TILE,y1=y0+TILE,z0=b.bz*TILE,z1=z0+TILE;
                static const float fn[6][3]={{0,0,1},{0,0,-1},{0,-1,0},{0,1,0},{-1,0,0},{1,0,0}};
                float q[6][4][3]={
                    {{x0,y0,z1},{x1,y0,z1},{x1,y1,z1},{x0,y1,z1}},
                    {{x0,y0,z0},{x0,y1,z0},{x1,y1,z0},{x1,y0,z0}},
                    {{x0,y0,z0},{x1,y0,z0},{x1,y0,z1},{x0,y0,z1}},
                    {{x1,y1,z0},{x0,y1,z0},{x0,y1,z1},{x1,y1,z1}},
                    {{x0,y1,z0},{x0,y0,z0},{x0,y0,z1},{x0,y1,z1}},
                    {{x1,y0,z0},{x1,y1,z0},{x1,y1,z1},{x1,y0,z1}}
                };
                auto&dst=groups[item];
                float uv[4][2]={{0,0},{1,0},{1,1},{0,1}};
                for(int fi=0;fi<6;fi++){
                    int ox=b.bx+(int)fn[fi][0],oy=b.by+(int)fn[fi][1],oz=b.bz+(int)fn[fi][2];
                    if(occ.count(block_key(ox,oy,oz)))continue;
                    Uint8 shade=fi==0?255:(fi==1?150:(fi==2||fi==4?205:225));
                    GlVertex v[4];
                    for(int j=0;j<4;j++){
                        v[j].x=q[fi][j][0];v[j].y=q[fi][j][1];v[j].z=q[fi][j][2];
                        float sh=shade/255.0f;v[j].r=v[j].g=v[j].b=sh;v[j].a=1;
                        v[j].u=uv[j][0];v[j].v=uv[j][1];v[j].aux0=0;v[j].aux1=1;
                    }
                    int ord[6]={0,1,2,0,2,3};for(int j:ord)dst.push_back(v[j]);
                }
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
