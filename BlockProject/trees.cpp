#include "trees.hpp"
#include "biomes.hpp"
#include <cmath>
#include <vector>
#include <algorithm>
#include <fstream>
#include <map>

static uint32_t th(uint32_t x,uint32_t y,uint32_t s){uint32_t h=x*374761393u+y*668265263u+s*1013904223u;h=(h^(h>>13))*1274126177u;return h^(h>>16);}
static float fr(uint32_t h){return (h&0xFFFFFF)/16777216.0f;}

// Ring 4 Colorful Forest wood/canopy palette.  Species 12..31 map to item
// IDs 99..118 and use five canopy silhouettes, so colour is not the only
// difference between the trees.
struct ColorTreePalette { uint8_t trunk[3], canopy[3], dark[3], light[3], shape; };
static const ColorTreePalette COLOR_TREES[20]={
    {{92,58,72},  {232,142,174},{214,112,150},{246,174,198},0},
    {{70,50,84},  {176,136,218},{142,96,190}, {202,164,238},1},
    {{102,70,36}, {230,182,82}, {204,146,48},{246,206,112},0},
    {{44,74,70},  {102,194,168},{78,170,150},{134,214,186},2},
    {{78,86,48},  {158,210,112},{116,174,82},{196,230,146},0},
    {{52,54,38},  {54,124,74},  {34,92,58},  {86,158,96}, 2},
    {{88,62,32},  {196,148,44}, {154,106,28},{230,184,80}, 3},
    {{120,94,48}, {244,224,124},{210,182,78},{255,242,172},0},
    {{70,82,96},  {132,188,230},{92,146,198},{178,218,246},1},
    {{44,44,62},  {58,82,146},  {38,56,108}, {88,116,178},4},
    {{48,36,28},  {78,94,54},   {52,64,38},  {108,124,72},0},
    {{68,28,24},  {128,46,38},  {94,30,30},  {164,68,48}, 2},
    {{222,214,190},{204,224,146},{166,190,110},{230,240,180},3},
    {{104,70,46}, {246,182,112},{216,144,72},{255,210,156},0},
    {{76,44,28},  {190,100,42}, {146,64,26}, {222,134,58},3},
    {{74,58,82},  {196,166,228},{156,124,194},{224,198,246},4},
    {{70,34,42},  {170,62,108}, {128,40,80}, {206,94,136},1},
    {{108,94,68}, {238,228,194},{204,190,150},{252,244,220},0},
    {{66,44,30},  {112,86,54},  {80,58,38},  {146,114,72},3},
    {{88,52,48},  {242,130,108},{202,92,74}, {255,168,142},4},
};
static const ColorTreePalette* color_tree(int sp){return (sp>=12&&sp<=31)?&COLOR_TREES[sp-12]:nullptr;}

TreeSystem::TreeSystem(int seed):seed_(seed){}
bool TreeSystem::makeTree(int gx,int gy,TreeSpec&o) const {
    uint32_t hs=th((uint32_t)gx,(uint32_t)gy,(uint32_t)seed_);
    if(fr(hs)>0.48f)return false;
    float x=(gx+0.15f+0.7f*fr(hs*1664525u+1013904223u))*128.0f;
    float y=(gy+0.15f+0.7f*fr(hs*22695477u+1u))*128.0f;
    if(blocked_&&blocked_(x,y))return false;
    // Keep trunks off the shoreline; overhanging canopy is still fine.
    if(x>bp_coast_at(y,seed_,0,0)-70.0f)return false;
    GroundSample gs; bp_ground_sample(x,y,seed_,0,0,0,&gs);
    if(gs.biome<0)return false; // ocean and beach are not tree ground
    int b=gs.biome; uint8_t sp=4,var=0;
    // Biome -> species. Barren and Blackwood are mandatory, never random
    // substitutes.
    if(b==0)sp=0;
    else if(b==1)sp=(fr(hs*3u)>.5f?0:4);
    else if(b==2)sp=3;
    else if(b==3||b==4||b==5||b==11)sp=4;
    else if(b==6)sp=5;
    else if(b==7)sp=7;
    else if(b==8)sp=1;
    else if(b==9){sp=9;var=0;}
    else if(b==12){sp=10;var=(fr(hs*11u)<0.38f?1:0);}
    else if(b==13){sp=11;var=(fr(hs*13u)<0.06f?1:0);}
    else if(b==14){sp=(uint8_t)(12+(int)(fr(hs*17u)*20.0f));var=0;}
    else if(b==15||b==16)return false;
    else if(b==10){float q=fr(hs*5u);sp=8;var=(q<.06f?2:(q<.12f?1:0));}
    o={x,y,38.0f+fr(hs*7u)*30.0f,sp,var,gs.weights[2]>.5f};
    return true;
}
float TreeSystem::canopy_top(const TreeSpec&t) const{
    if(t.species==5)return -1.0f; // cactus has no bird perch
    if(t.species==8)return t.r*1.62f; // palm crown
    if(t.species==9||t.species==10)return t.r*1.92f;
    return t.r*1.94f;
}
std::vector<TreeSpec> TreeSystem::perch_trees(float x,float y,float radius,int max_count) const{
    std::vector<TreeSpec> out;
    const int cell=128;
    int x0=(int)std::floor((x-radius)/cell),x1=(int)std::ceil((x+radius)/cell);
    int y0=(int)std::floor((y-radius)/cell),y1=(int)std::ceil((y+radius)/cell);
    for(int gy=y0;gy<=y1;gy++)for(int gx=x0;gx<=x1;gx++){
        TreeSpec t;if(!makeTree(gx,gy,t))continue;
        if(std::hypot(t.x-x,t.y-y)>radius)continue;
        if(canopy_top(t)<0.0f)continue;
        auto it=state_.find(key(gx,gy));
        if(it!=state_.end()&&(it->second.stump_removed||it->second.felled))continue;
        out.push_back(t);
    }
    std::sort(out.begin(),out.end(),[&](const TreeSpec&a,const TreeSpec&b){
        float da=(a.x-x)*(a.x-x)+(a.y-y)*(a.y-y);
        float db=(b.x-x)*(b.x-x)+(b.y-y)*(b.y-y);
        return da<db;
    });
    if(max_count>0&&(int)out.size()>max_count)out.resize(max_count);
    return out;
}
void TreeSystem::addQuad(std::vector<float>&v,std::vector<uint8_t>&c,float ax,float ay,float az,float bx,float by,float bz,float cx,float cy,float cz,float dx,float dy,float dz,uint8_t r,uint8_t g,uint8_t b) const{
    float p[12]={ax,ay,az,bx,by,bz,cx,cy,cz,dx,dy,dz};v.insert(v.end(),p,p+12);c.push_back(r);c.push_back(g);c.push_back(b);
}
void TreeSystem::addBox(std::vector<float>&v,std::vector<uint8_t>&c,float x,float y,float z,float w,float h,float d,uint8_t r,uint8_t g,uint8_t b) const {
    float x0=x-w/2,x1=x+w/2,y0=y-d/2,y1=y+d/2,z0=z,z1=z+h;
    auto face=[&](float ax,float ay,float az,float bx,float by,float bz,float cx,float cy,float cz,float dx,float dy,float dz,Uint8 rr,Uint8 gg,Uint8 bb){
        float p[12]={ax,ay,az,bx,by,bz,cx,cy,cz,dx,dy,dz};v.insert(v.end(),p,p+12);c.push_back(rr);c.push_back(gg);c.push_back(bb);
    };
    face(x0,y0,z1,x1,y0,z1,x1,y1,z1,x0,y1,z1,r,g,b);
    face(x0,y0,z0,x0,y1,z0,x1,y1,z0,x1,y0,z0,r/2,g/2,b/2);
    face(x0,y0,z0,x1,y0,z0,x1,y0,z1,x0,y0,z1,r*7/10,g*7/10,b*7/10);
    face(x1,y1,z0,x0,y1,z0,x0,y1,z1,x1,y1,z1,r*7/10,g*7/10,b*7/10);
    face(x0,y1,z0,x0,y0,z0,x0,y0,z1,x0,y1,z1,r*6/10,g*6/10,b*6/10);
    face(x1,y0,z0,x1,y1,z0,x1,y1,z1,x1,y0,z1,r*8/10,g*8/10,b*8/10);
}
void TreeSystem::addTree(std::vector<float>&v,std::vector<uint8_t>&c,float x,float y,uint8_t sp,uint8_t var,float r,bool snowy,bool felled,float shake) const {
    float h=r*2.1f, tr=r*0.12f;
    if(felled){
        uint8_t sr=102,sg=76,sb=48;
        if(sp==8){sr=222;sg=216;sb=198;}
        else if(sp==9){sr=154;sg=154;sb=150;}
        else if(sp==10){sr=30;sg=30;sb=34;}
        else if(const ColorTreePalette*ct=color_tree(sp)){sr=ct->trunk[0];sg=ct->trunk[1];sb=ct->trunk[2];}
        else if(sp==5){sr=52;sg=120;sb=62;}
        addBox(v,c,x+shake,y,0,r*.30f,r*.16f,r*.30f,sr,sg,sb);
        return;
    }
    uint8_t wr=102,wg=76,wb=48;
    if(sp==9){wr=154;wg=154;wb=150;}
    else if(sp==10){wr=30;wg=30;wb=34;}
    else if(const ColorTreePalette*ct=color_tree(sp)){wr=ct->trunk[0];wg=ct->trunk[1];wb=ct->trunk[2];}
    if(sp!=8&&sp!=5) addBox(v,c,x+shake,y,0,tr*2,h*.72f,tr*2,wr,wg,wb);
    if(sp==8){
        // one continuous tapered palm trunk, then a crown that the fronds
        // physically intersect.
        addBox(v,c,x+shake,y,0,r*.22f,h*.72f,r*.22f,222,216,198);
        addBox(v,c,x+shake+r*.03f,y,0,r*.10f,h*.72f,r*.10f,246,242,226);
        float top=h*.72f;
        addBox(v,c,x+shake,y,top-r*.16f,r*.78f,r*.34f,r*.78f,54,126,58);
        for(int k=0;k<8;k++){
            float a=k*2*3.14159265f/8.0f,dx=std::cos(a),dy=std::sin(a),px=-dy,py=dx;
            for(int j=0;j<4;j++){
                float t0=j/4.0f,t1=(j+1)/4.0f;
                float w0=r*(.38f-.075f*j),w1=r*(.30f-.070f*j);
                float x0=x+shake+dx*r*1.30f*t0,y0=y+dy*r*1.30f*t0;
                float x1=x+shake+dx*r*1.30f*t1,y1=y+dy*r*1.30f*t1;
                float z0=top-r*.04f-r*.18f*t0,z1=top-r*.04f-r*.20f*t1;
                addQuad(v,c,x0+px*w0,y0+py*w0,z0,x0-px*w0,y0-py*w0,z0,
                         x1-px*w1,y1-py*w1,z1,x1+px*w1,y1+py*w1,z1,62,146,66);
                addQuad(v,c,x0,y0-py*w0*.22f,z0+2,x0,y0+py*w0*.22f,z0+2,
                         x1,y1+py*w1*.22f,z1+2,x1,y1-py*w1*.22f,z1+2,78,166,80);
            }
        }
        if(var==1){
            // Three banana bunches, each connected to the crown by a stem,
            // then made from a curved chain of small yellow voxels.
            for(int b=0;b<3;b++){
                float a=b*2.0943951f+0.4f;
                float bx=x+shake+std::cos(a)*r*.34f, by=y+std::sin(a)*r*.34f;
                float px=-std::sin(a),py=std::cos(a);
                addBox(v,c,bx,by,top-r*.25f,r*.07f,r*.24f,r*.07f,76,112,64);
                for(int j=0;j<3;j++){
                    float z0=top-r*.34f-j*r*.10f;
                    float off=(j-1)*r*.025f;
                    addBox(v,c,bx+px*off,by+py*off,z0,r*.075f,r*.11f,r*.075f,
                           j==2?252:240,j==2?220:202,j==2?72:54);
                }
            }
        } else if(var==2){
            // Cocoa pods: connected by short stems and built as chunky pods.
            for(int b=0;b<3;b++){
                float a=b*2.0943951f+0.7f;
                float bx=x+shake+std::cos(a)*r*.32f, by=y+std::sin(a)*r*.32f;
                addBox(v,c,bx,by,top-r*.25f,r*.07f,r*.22f,r*.07f,84,102,58);
                addBox(v,c,bx,by,top-r*.38f,r*.13f,r*.30f,r*.13f,142,82,44);
                addBox(v,c,bx,by,top-r*.44f,r*.16f,r*.18f,r*.16f,166,102,54);
            }
        }
        return;
    }
    if(sp==5){
        // Desert saguaro: a tall ribbed column with two chunky arms.
        uint8_t gr=54,gc=142,gb=70, dr=38,dc=108,db=54;
        addBox(v,c,x+shake,y,0,r*.30f,h*.78f,r*.30f,gr,gc,gb);
        addBox(v,c,x+shake-r*.24f,y,0,r*.16f,h*.74f,r*.16f,dr,dc,db);
        addBox(v,c,x+shake+r*.24f,y,0,r*.16f,h*.74f,r*.16f,dr,dc,db);
        float armz=h*.38f;
        addBox(v,c,x+shake-r*.44f,y,armz,r*.42f,h*.12f,r*.16f,gr,gc,gb);
        addBox(v,c,x+shake-r*.64f,y,armz,r*.18f,h*.30f,r*.18f,gr,gc,gb);
        addBox(v,c,x+shake+r*.44f,y,h*.52f,r*.42f,h*.12f,r*.16f,gr,gc,gb);
        addBox(v,c,x+shake+r*.64f,y,h*.52f,r*.18f,h*.28f,r*.18f,gr,gc,gb);
        addBox(v,c,x+shake,y,h*.76f,r*.40f,h*.12f,r*.40f,gc,174,92);
        for(int k=0;k<5;k++){
            float z=h*(.14f+k*.14f);
            addBox(v,c,x+shake,y,z,r*.34f,1.5f,r*.34f,220,204,122);
        }
        return;
    }
    if(sp==9||sp==10){
        uint8_t cr=sp==9?88:22,cg=sp==9?88:20,cb=sp==9?84:24;
        if(sp==9){
            // Ironwood: thick grey trunk, gnarled branches, dense grey canopy.
            addBox(v,c,x+shake-r*.24f,y,h*.45f,r*.18f,h*.28f,r*.18f,154,154,150);
            addBox(v,c,x+shake+r*.24f,y,h*.48f,r*.18f,h*.26f,r*.18f,154,154,150);
            addBox(v,c,x+shake,y,h*.64f,r*1.05f,r*.55f,r*.95f,cr,cg,cb);
            addBox(v,c,x+shake-r*.38f,y,h*.55f,r*.55f,r*.40f,r*.55f,78,80,78);
            addBox(v,c,x+shake+r*.38f,y,h*.57f,r*.55f,r*.40f,r*.55f,78,80,78);
            addBox(v,c,x+shake,y,h*.82f,r*.60f,r*.24f,r*.60f,96,98,94);
        } else {
            // Blackwood: near-black trunk and sparse, dark canopy.
            addBox(v,c,x+shake-r*.22f,y,h*.48f,r*.14f,h*.24f,r*.14f,30,30,34);
            addBox(v,c,x+shake+r*.22f,y,h*.50f,r*.14f,h*.22f,r*.14f,30,30,34);
            addBox(v,c,x+shake,y,h*.68f,r*.85f,r*.40f,r*.80f,cr,cg,cb);
            addBox(v,c,x+shake-r*.32f,y,h*.58f,r*.42f,r*.30f,r*.42f,20,20,24);
            addBox(v,c,x+shake+r*.32f,y,h*.60f,r*.42f,r*.30f,r*.42f,20,20,24);
            if(var==1){
                // Bright resin cuts on some blackwoods.  The orange is
                // deliberately much brighter than the charcoal bark.
                addBox(v,c,x+shake-r*.18f,y,h*.38f,r*.20f,r*.08f,r*.24f,242,108,24);
                addBox(v,c,x+shake-r*.16f,y,h*.44f,r*.26f,r*.10f,r*.30f,255,150,42);
                addBox(v,c,x+shake-r*.14f,y,h*.46f,r*.12f,r*.06f,r*.14f,255,198,82);
                addBox(v,c,x+shake+r*.19f,y,h*.31f,r*.16f,r*.07f,r*.20f,226,92,20);
                addBox(v,c,x+shake+r*.17f,y,h*.35f,r*.12f,r*.06f,r*.14f,255,164,48);
            }
        }
        return;
    }
    if(sp==11){
        // Blastwood: red-ochre trunk, hot orange canopy; selected trees carry pomegranate fruit.
        addBox(v,c,x+shake-r*.22f,y,h*.47f,r*.16f,h*.25f,r*.16f,124,48,34);
        addBox(v,c,x+shake+r*.22f,y,h*.49f,r*.16f,h*.23f,r*.16f,104,40,30);
        addBox(v,c,x+shake,y,h*.68f,r*.92f,r*.42f,r*.86f,158,65,40);
        addBox(v,c,x+shake-r*.35f,y,h*.58f,r*.46f,r*.32f,r*.46f,192,82,38);
        addBox(v,c,x+shake+r*.35f,y,h*.60f,r*.46f,r*.32f,r*.46f,142,52,34);
        addBox(v,c,x+shake,y,h*.84f,r*.50f,r*.20f,r*.50f,228,116,38);
        if(var==1){
            for(int k=0;k<3;k++){
                float a=k*2.0943951f+0.4f;float bx=x+shake+std::cos(a)*r*.34f,by=y+std::sin(a)*r*.34f;
                addBox(v,c,bx,by,h*.61f,r*.12f,r*.16f,r*.12f,86,132,54);
                addBox(v,c,bx,by,h*.65f,r*.18f,r*.26f,r*.18f,220,132,44);
                addBox(v,c,bx,by,h*.73f,r*.14f,r*.18f,r*.14f,252,178,80);
            }
        }
        return;
    }
    if(const ColorTreePalette*ct=color_tree(sp)){
        uint8_t cr=ct->canopy[0],cg=ct->canopy[1],cb=ct->canopy[2];
        uint8_t dr=ct->dark[0],dg=ct->dark[1],db=ct->dark[2];
        uint8_t lr=ct->light[0],lg=ct->light[1],lb=ct->light[2];
        if(ct->shape==0){
            // Broad blossom crown.
            addBox(v,c,x+shake,y,h*.70f,r*.96f,r*.48f,r*.96f,cr,cg,cb);
            addBox(v,c,x+shake-r*.45f,y,h*.60f,r*.54f,r*.38f,r*.54f,dr,dg,db);
            addBox(v,c,x+shake+r*.45f,y,h*.60f,r*.54f,r*.38f,r*.54f,lr,lg,lb);
            addBox(v,c,x+shake,y,h*.87f,r*.34f,r*.15f,r*.34f,lr,lg,lb);
        } else if(ct->shape==1){
            // Tall, narrow crown.
            addBox(v,c,x+shake,y,h*.69f,r*.72f,r*.72f,r*.72f,cr,cg,cb);
            addBox(v,c,x+shake,y,h*.88f,r*.58f,r*.28f,r*.58f,lr,lg,lb);
            addBox(v,c,x+shake-r*.43f,y,h*.59f,r*.30f,r*.36f,r*.30f,dr,dg,db);
            addBox(v,c,x+shake+r*.38f,y,h*.74f,r*.26f,r*.28f,r*.26f,dr,dg,db);
        } else if(ct->shape==2){
            // Conical, layered crown.
            addBox(v,c,x+shake,y,h*.52f,r*1.08f,r*.27f,r*1.08f,dr,dg,db);
            addBox(v,c,x+shake,y,h*.68f,r*.84f,r*.26f,r*.84f,cr,cg,cb);
            addBox(v,c,x+shake,y,h*.83f,r*.58f,r*.23f,r*.58f,lr,lg,lb);
            addBox(v,c,x+shake,y,h*.95f,r*.28f,r*.13f,r*.28f,lr,lg,lb);
        } else if(ct->shape==3){
            // Round, heavy crown.
            addBox(v,c,x+shake,y,h*.69f,r*1.04f,r*.52f,r*1.04f,cr,cg,cb);
            addBox(v,c,x+shake-r*.48f,y,h*.58f,r*.50f,r*.36f,r*.50f,dr,dg,db);
            addBox(v,c,x+shake+r*.48f,y,h*.58f,r*.50f,r*.36f,r*.50f,dr,dg,db);
            addBox(v,c,x+shake,y,h*.88f,r*.44f,r*.19f,r*.44f,lr,lg,lb);
        } else {
            // Weeping crown: a high top with hanging side curtains.
            addBox(v,c,x+shake,y,h*.82f,r*.72f,r*.34f,r*.72f,cr,cg,cb);
            addBox(v,c,x+shake,y,h*.94f,r*.44f,r*.17f,r*.44f,lr,lg,lb);
            addBox(v,c,x+shake-r*.52f,y,h*.66f,r*.31f,r*.52f,r*.31f,dr,dg,db);
            addBox(v,c,x+shake+r*.52f,y,h*.69f,r*.31f,r*.46f,r*.31f,dr,dg,db);
            addBox(v,c,x+shake-r*.35f,y,h*.52f,r*.24f,r*.38f,r*.24f,cr,cg,cb);
            addBox(v,c,x+shake+r*.35f,y,h*.55f,r*.24f,r*.34f,r*.24f,cr,cg,cb);
        }
        return;
    }
    if(sp==1){addBox(v,c,x+shake,y,h*.65f,r*1.2f,r*.7f,r*1.2f,42,108,48);addBox(v,c,x+shake-r*.35f,y,h*.55f,r*.6f,r*.55f,r*.6f,54,126,56);addBox(v,c,x+shake+r*.35f,y,h*.55f,r*.6f,r*.55f,r*.6f,54,126,56);return;}
    uint8_t cr=snowy?226:64,cg=snowy?234:124,cb=snowy?244:58;
    if(snowy)cr=226,cg=234,cb=244;
    addBox(v,c,x+shake,y,h*.72f,r*.95f,r*.52f,r*.95f,cr,cg,cb);
    addBox(v,c,x+shake-r*.38f,y,h*.62f,r*.52f,r*.42f,r*.52f,snowy?214:58,snowy?224:116,snowy?236:54);
    addBox(v,c,x+shake+r*.38f,y,h*.62f,r*.52f,r*.42f,r*.52f,snowy?214:58,snowy?224:116,snowy?236:54);
    if(snowy)addBox(v,c,x+shake,y,h*.86f,r*.7f,r*.10f,r*.7f,245,248,254);
}
void TreeSystem::append_tree(int W,int H,const TreeCamera&cam,float x,float y,float r,
                             uint8_t species,uint8_t variant,bool snowy,std::vector<SceneTri>&out) const{
    std::vector<float> verts;std::vector<uint8_t> cols;
    addTree(verts,cols,x,y,species,variant,r,snowy,false,0.0f);
    float f=W*.5f/std::tan(39.f*3.14159265f/180.f);
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
    auto proj=[&](float wx,float wy,float wz,float&sx,float&syout,float&d){
        float dx=wx-cam.x,dy=wy-cam.y,dz=wz-cam.z;d=fx*dx+fy*dy+fz*dz;
        if(d<4)return false;float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;
        sx=W*.5f+f*xx/d;syout=H*.5f-f*yy/d;return true;
    };
    for(size_t i=0;i+11<verts.size();i+=12){
        float ax=verts[i],ay=verts[i+1],az=verts[i+2],bx=verts[i+3],by=verts[i+4],bz=verts[i+5];
        float cx=verts[i+6],cyv=verts[i+7],cz=verts[i+8],dx=verts[i+9],dy=verts[i+10],dz=verts[i+11];
        float p0x,p0y,p1x,p1y,p2x,p2y,p3x,p3y,d;
        if(!proj(ax,ay,az,p0x,p0y,d)||!proj(bx,by,bz,p1x,p1y,d)||!proj(cx,cyv,cz,p2x,p2y,d)||!proj(dx,dy,dz,p3x,p3y,d))continue;
        size_t ci=(i/12)*3;
        SceneTri t;t.d=d;t.r=cols[ci];t.g=cols[ci+1];t.b=cols[ci+2];
        t.x[0]=p0x;t.y[0]=p0y;t.x[1]=p1x;t.y[1]=p1y;t.x[2]=p2x;t.y[2]=p2y;out.push_back(t);
        SceneTri u=t;u.x[0]=p0x;u.y[0]=p0y;u.x[1]=p2x;u.y[1]=p2y;u.x[2]=p3x;u.y[2]=p3y;out.push_back(u);
    }
}
void TreeSystem::draw(SDL_Renderer*r,int W,int H,const TreeCamera&cam,float px,float py,float now,float radius){
    const int cell=128;
    int x0=(int)std::floor((px-radius)/cell),x1=(int)std::ceil((px+radius)/cell);
    int y0=(int)std::floor((py-radius)/cell),y1=(int)std::ceil((py+radius)/cell);
    struct Tri{float x[3],y[3],d;Uint8 r,g,b;};
    std::vector<Tri> tris;
    static int dbg=0; std::map<int,int> scount;
    float f=W*.5f/std::tan(39.f*3.14159265f/180.f);
    float cy=std::cos(cam.yaw),sy=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cy*cp,fy=sy*cp,fz=sp,rx=-sy,ry=cy,ux=-sp*cy,uy=-sp*sy,uz=cp;
    auto proj=[&](float wx,float wy,float wz,float&sx,float&syout,float&d){float dx=wx-cam.x,dy=wy-cam.y,dz=wz-cam.z;d=fx*dx+fy*dy+fz*dz;if(d<8)return false;float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;sx=W*.5f+f*xx/d;syout=H*.5f-f*yy/d;return true;};
    for(int gy=y0;gy<=y1;gy++)for(int gx=x0;gx<=x1;gx++){
        TreeSpec t; if(!makeTree(gx,gy,t))continue;
        if(std::hypot(t.x-px,t.y-py)>radius)continue;
        State st=state_[key(gx,gy)];
        if(st.stump_removed)continue;
        if(st.species_override>=0){t.species=(uint8_t)st.species_override;t.variant=st.variant_override;}
        scount[t.species]++;
        float shake=0.0f;
        if(st.hit_until>now) shake=std::sin(now*72.0f+gx*.7f)*t.r*.12f*(st.hit_until-now)/0.5f;
        std::vector<float> verts;std::vector<uint8_t> cols;
        addTree(verts,cols,t.x,t.y,t.species,t.variant,t.r,t.snowy,st.felled,shake);
        for(size_t i=0;i+11<verts.size();i+=12){float ax=verts[i],ay=verts[i+1],az=verts[i+2],bx=verts[i+3],by=verts[i+4],bz=verts[i+5],cx=verts[i+6],cyv=verts[i+7],cz=verts[i+8],dx=verts[i+9],dy=verts[i+10],dz=verts[i+11];
            float p0x,p0y,p1x,p1y,p2x,p2y,p3x,p3y,d;if(!proj(ax,ay,az,p0x,p0y,d)||!proj(bx,by,bz,p1x,p1y,d)||!proj(cx,cyv,cz,p2x,p2y,d)||!proj(dx,dy,dz,p3x,p3y,d))continue;
            size_t ci=(i/12)*3;tris.push_back({{p0x,p1x,p2x},{p0y,p1y,p2y},d,cols[ci],cols[ci+1],cols[ci+2]});tris.push_back({{p0x,p2x,p3x},{p0y,p2y,p3y},d,cols[ci],cols[ci+1],cols[ci+2]});}
    }
    std::sort(tris.begin(),tris.end(),[](const Tri&a,const Tri&b){return a.d>b.d;});
    std::vector<SDL_Vertex> vv;vv.reserve(tris.size()*3);
    for(auto&t:tris)for(int k=0;k<3;k++){SDL_Vertex v;v.position={t.x[k],t.y[k]};v.color={t.r,t.g,t.b,255};v.tex_coord={0,0};vv.push_back(v);}
    if(!vv.empty())SDL_RenderGeometry(r,nullptr,vv.data(),(int)vv.size(),nullptr,0);
    if(++dbg%60==0){
        GroundSample c;bp_ground_sample(px,py,seed_,0,0,0,&c);
        std::ofstream f("/tmp/tree_debug.log");
        f<<"px="<<px<<" py="<<py<<" biome="<<c.biome<<" trees=";
        for(auto &kv:scount)f<<kv.first<<":"<<kv.second<<" ";
        f<<"\n";
    }
}
void TreeSystem::collect(int W,int H,const TreeCamera&cam,float px,float py,float now,
                         float radius,std::vector<SceneTri>&out){
    const int cell=128;
    int x0=(int)std::floor((px-radius)/cell),x1=(int)std::ceil((px+radius)/cell);
    int y0=(int)std::floor((py-radius)/cell),y1=(int)std::ceil((py+radius)/cell);
    float f=W*.5f/std::tan(39.f*3.14159265f/180.f);
    float cy=std::cos(cam.yaw),sy=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cy*cp,fy=sy*cp,fz=sp,rx=-sy,ry=cy,ux=-sp*cy,uy=-sp*sy,uz=cp;
    auto proj=[&](float wx,float wy,float wz,float&sx,float&syout,float&d){
        float dx=wx-cam.x,dy=wy-cam.y,dz=wz-cam.z;d=fx*dx+fy*dy+fz*dz;
        if(d<8)return false;float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;
        sx=W*.5f+f*xx/d;syout=H*.5f-f*yy/d;return true;
    };
    for(int gy=y0;gy<=y1;gy++)for(int gx=x0;gx<=x1;gx++){
        TreeSpec t;if(!makeTree(gx,gy,t))continue;
        if(std::hypot(t.x-px,t.y-py)>radius)continue;
        State st=state_[key(gx,gy)];
        if(st.stump_removed)continue;
        if(st.species_override>=0){t.species=(uint8_t)st.species_override;t.variant=st.variant_override;}
        float shake=0.0f;
        if(st.hit_until>now)shake=std::sin(now*72.0f+gx*.7f)*t.r*.12f*(st.hit_until-now)/0.5f;
        std::vector<float> verts;std::vector<uint8_t> cols;
        addTree(verts,cols,t.x,t.y,t.species,t.variant,t.r,t.snowy,st.felled,shake);
        for(size_t i=0;i+11<verts.size();i+=12){
            float ax=verts[i],ay=verts[i+1],az=verts[i+2],bx=verts[i+3],by=verts[i+4],bz=verts[i+5];
            float cx=verts[i+6],cyv=verts[i+7],cz=verts[i+8],dx=verts[i+9],dy=verts[i+10],dz=verts[i+11];
            float p0x,p0y,p1x,p1y,p2x,p2y,p3x,p3y,d;
            if(!proj(ax,ay,az,p0x,p0y,d)||!proj(bx,by,bz,p1x,p1y,d)||
               !proj(cx,cyv,cz,p2x,p2y,d)||!proj(dx,dy,dz,p3x,p3y,d))continue;
            size_t ci=(i/12)*3;Uint8 rr=cols[ci],gg=cols[ci+1],bb=cols[ci+2];
            SceneTri a; a.x[0]=p0x;a.y[0]=p0y;a.x[1]=p1x;a.y[1]=p1y;a.x[2]=p2x;a.y[2]=p2y;a.d=d;a.r=rr;a.g=gg;a.b=bb;out.push_back(a);
            SceneTri b; b.x[0]=p0x;b.y[0]=p0y;b.x[1]=p2x;b.y[1]=p2y;b.x[2]=p3x;b.y[2]=p3y;b.d=d;b.r=rr;b.g=gg;b.b=bb;out.push_back(b);
        }
    }
}
void TreeSystem::collect_far(int W,int H,const TreeCamera&cam,float px,float py,float now,
                             float near_radius,float far_radius,std::vector<SceneTri>&out){
    // Far trees use the SAME full voxel meshes as near trees.  Only the
    // scan stride changes, so there are no billboard substitutes or redrawn
    // silhouettes.  A coarse stride keeps the full-detail count manageable.
    const int cell=128;
    int x0=(int)std::floor((px-far_radius)/cell),x1=(int)std::ceil((px+far_radius)/cell);
    int y0=(int)std::floor((py-far_radius)/cell),y1=(int)std::ceil((py+far_radius)/cell);
    float f=W*.5f/std::tan(39.f*3.14159265f/180.f);
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
    auto proj=[&](float wx,float wy,float wz,float&sx,float&syout,float&d){
        float dx=wx-cam.x,dy=wy-cam.y,dz=wz-cam.z;d=fx*dx+fy*dy+fz*dz;
        if(d<8)return false;float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;
        sx=W*.5f+f*xx/d;syout=H*.5f-f*yy/d;return true;
    };
    for(int gy=y0;gy<=y1;gy+=2)for(int gx=x0;gx<=x1;gx+=2){
        TreeSpec t;if(!makeTree(gx,gy,t))continue;
        float dx=t.x-px,dy=t.y-py,dist=std::sqrt(dx*dx+dy*dy);
        if(dist<=near_radius||dist>far_radius)continue;
        float fdepth=fx*(t.x-cam.x)+fy*(t.y-cam.y)+fz*(0.0f-cam.z);
        float fside=rx*(t.x-cam.x)+ry*(t.y-cam.y);
        if(fdepth<-80.0f)continue;
        if(fdepth>0.0f&&std::fabs(fside)>fdepth*1.05f+80.0f)continue;
        State st=state_[key(gx,gy)];
        if(st.stump_removed||st.felled)continue;
        if(st.species_override>=0){t.species=(uint8_t)st.species_override;t.variant=st.variant_override;}
        std::vector<float> verts;std::vector<uint8_t> cols;
        addTree(verts,cols,t.x,t.y,t.species,t.variant,t.r,t.snowy,false,0.0f);
        for(size_t i=0;i+11<verts.size();i+=12){
            float ax=verts[i],ay=verts[i+1],az=verts[i+2],bx=verts[i+3],by=verts[i+4],bz=verts[i+5];
            float cx=verts[i+6],cyv=verts[i+7],cz=verts[i+8],dxv=verts[i+9],dyv=verts[i+10],dzv=verts[i+11];
            float p0x,p0y,p1x,p1y,p2x,p2y,p3x,p3y,d;
            if(!proj(ax,ay,az,p0x,p0y,d)||!proj(bx,by,bz,p1x,p1y,d)||
               !proj(cx,cyv,cz,p2x,p2y,d)||!proj(dxv,dyv,dzv,p3x,p3y,d))continue;
            size_t ci=(i/12)*3;Uint8 rr=cols[ci],gg=cols[ci+1],bb=cols[ci+2];
            SceneTri a;a.d=d;a.r=rr;a.g=gg;a.b=bb;
            a.x[0]=p0x;a.y[0]=p0y;a.x[1]=p1x;a.y[1]=p1y;a.x[2]=p2x;a.y[2]=p2y;out.push_back(a);
            SceneTri b=a;b.x[0]=p0x;b.y[0]=p0y;b.x[1]=p2x;b.y[1]=p2y;b.x[2]=p3x;b.y[2]=p3y;out.push_back(b);
        }
    }
}
TreeHitResult TreeSystem::hit(const TreeCamera&cam,float px,float py,float now){
    TreeHitResult out;int best=-1;int bgx=0,bgy=0;float bestd=120.0f;
    int gx0=(int)std::floor((px-160)/128),gx1=(int)std::ceil((px+160)/128);
    int gy0=(int)std::floor((py-160)/128),gy1=(int)std::ceil((py+160)/128);
    for(int gy=gy0;gy<=gy1;gy++)for(int gx=gx0;gx<=gx1;gx++){
        TreeSpec t;if(!makeTree(gx,gy,t)||state_[key(gx,gy)].felled)continue;
        State &tst=state_[key(gx,gy)];if(tst.species_override>=0){t.species=(uint8_t)tst.species_override;t.variant=tst.variant_override;}
        float dx=t.x-px,dy=t.y-py,d=std::hypot(dx,dy);if(d>bestd)continue;
        float fx=std::cos(cam.yaw),fy=std::sin(cam.yaw);
        if((dx*fx+dy*fy)/std::max(1.0f,d)<0.55f)continue;
        bestd=d;best=(int)t.species;bgx=gx;bgy=gy;
    }
    if(best<0)return out;
    State &st=state_[key(bgx,bgy)];st.strikes++;st.hit_until=now+0.5f;out.hit=true;
    int need=(best==9?6:3);
    if(st.strikes>=need){
        st.felled=true;st.felled_at=now;out.felled=true;
        TreeSpec t;makeTree(bgx,bgy,t);
        if(best==8)out.drop_id=ITEM_TROPICAL_WOOD; else if(best==9)out.drop_id=ITEM_IRONWOOD; else if(best==10)out.drop_id=ITEM_BLACKWOOD; else if(best==11)out.drop_id=ITEM_REDWOOD;
        else if(best>=12&&best<=31)out.drop_id=wood_item_for_species(best); else out.drop_id=ITEM_WOOD;
        out.drop_amount=10+(int)(t.r*0.25f);
        uint8_t fv=t.variant;
        if(st.species_override==8) fv=st.variant_override;
        if(best==8&&fv==1){out.extra_id=ITEM_BANANAS;out.extra_amount=3+(int)(th((uint32_t)bgx,(uint32_t)bgy,(uint32_t)seed_+9)%6);}
        if(best==8&&fv==2){out.extra_id=ITEM_COCOA;out.extra_amount=3+(int)(th((uint32_t)bgx,(uint32_t)bgy,(uint32_t)seed_+19)%6);}
        if(best==10&&fv==1){out.extra_id=ITEM_BLACK_RESIN;out.extra_amount=3+(int)(th((uint32_t)bgx,(uint32_t)bgy,(uint32_t)seed_+31)%5);out.extra_grade=3+(int)(th((uint32_t)bgx,(uint32_t)bgy,(uint32_t)seed_+41)%3);}
        if(best==11&&fv==1){out.extra_id=ITEM_POMEGRENADE;out.extra_amount=3+(int)(th((uint32_t)bgx,(uint32_t)bgy,(uint32_t)seed_+51)%5);out.extra_grade=3+(int)(th((uint32_t)bgx,(uint32_t)bgy,(uint32_t)seed_+61)%3);}
    }
    return out;
}
void TreeSystem::cycleNearest(float px,float py){
    struct N{float d;int gx,gy;}near[3];int n=0;
    int gx0=(int)std::floor((px-900)/128),gx1=(int)std::ceil((px+900)/128);
    int gy0=(int)std::floor((py-900)/128),gy1=(int)std::ceil((py+900)/128);
    for(int gy=gy0;gy<=gy1;gy++)for(int gx=gx0;gx<=gx1;gx++){
        TreeSpec t;if(!makeTree(gx,gy,t))continue;float d=std::hypot(t.x-px,t.y-py);if(d>900)continue;
        if(n<3){near[n++]={d,gx,gy};}else{int worst=0;for(int i=1;i<3;i++)if(near[i].d>near[worst].d)worst=i;if(d<near[worst].d)near[worst]={d,gx,gy};}
    }
    static const char* names[]={"BARE","BROADLEAF","CONIFER","ACACIA","BROADLEAF","CACTUS","JUNGLE","PALM","IRONWOOD","BLACKWOOD","BLASTWOOD","","BLOSSOMWOOD","LILACWOOD","GOLDENWOOD","TEALWOOD","MEADOWWOOD","EVERGREENWOOD","AMBERWOOD","SUNWOOD","SKYWOOD","NIGHTWOOD","DARK OAK","DARK REDWOOD","LIGHT BIRCH","APRICOTWOOD","COPPERWOOD","WISTERIAWOOD","ROSEWOOD","IVORYWOOD","WALNUT","CORALWOOD"};
    (void)names;
    for(int i=0;i<n;i++){
        State &st=state_[key(near[i].gx,near[i].gy)];
        if(st.species_override<0){
            TreeSpec t;makeTree(near[i].gx,near[i].gy,t);st.species_override=t.species;
        }
        st.species_override=(st.species_override+1)%32;
        st.variant_override=0;
        // palms cycle through plain/banana/cocoa on subsequent F3 presses
        if(st.species_override==8)st.variant_override=(st.variant_override+1)%3;
    }
}

void TreeSystem::update(float now){
    // Python TreeSystem.update(): a stump sprouts again after REGROW_SECONDS.
    // A stump removed by a placed block is permanent (stump_removed).
    for(auto &kv:state_){
        State &st=kv.second;
        if(st.felled&&!st.stump_removed&&now-st.felled_at>=180.0f){
            st.felled=false;
            st.strikes=0;
        }
    }
}

bool TreeSystem::remove_stump_at(float wx,float wy){
    // A placed block on the stump footprint removes the stump permanently.
    // The state also suppresses any future regrowth from that lattice cell.
    int gx0=(int)std::floor((wx-160.0f)/128.0f),gx1=(int)std::ceil((wx+160.0f)/128.0f);
    int gy0=(int)std::floor((wy-160.0f)/128.0f),gy1=(int)std::ceil((wy+160.0f)/128.0f);
    for(int gy=gy0;gy<=gy1;gy++)for(int gx=gx0;gx<=gx1;gx++){
        TreeSpec t; if(!makeTree(gx,gy,t))continue;
        auto it=state_.find(key(gx,gy)); if(it==state_.end()||!it->second.felled)continue;
        if(std::fabs(wx-t.x)<=32.0f&&std::fabs(wy-t.y)<=32.0f){
            it->second.stump_removed=true;
            return true;
        }
    }
    return false;
}

bool TreeSystem::collide(float&px,float&py,float radius) const {
    bool hit=false;int gx0=(int)std::floor((px-120)/128),gx1=(int)std::ceil((px+120)/128);
    int gy0=(int)std::floor((py-120)/128),gy1=(int)std::ceil((py+120)/128);
    for(int gy=gy0;gy<=gy1;gy++)for(int gx=gx0;gx<=gx1;gx++){
        TreeSpec t;if(!makeTree(gx,gy,t))continue;
        auto it=state_.find(key(gx,gy));if(it!=state_.end()&&it->second.felled)continue;
        float dx=px-t.x,dy=py-t.y,d=std::hypot(dx,dy),lim=t.r*.18f+radius;
        if(d<lim&&d>0.001f){px=t.x+dx/d*lim;py=t.y+dy/d*lim;hit=true;}
    }
    return hit;
}
