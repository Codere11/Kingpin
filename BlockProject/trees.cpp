#include "fov.hpp"
#include "trees.hpp"
#include "biomes.hpp"
#include "tree_regular_assets.hpp"
#include "gl_scene.hpp"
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
    if(bp_shore_dist(x,y,seed_)<70.0f)return false;
    TileInfo gs = bp_tile_info((int)std::floor(x/32.0f), (int)std::floor(y/32.0f), seed_);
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
    // Per-biome tree density: the land is not a uniform 48% hedge.  Woodland,
    // jungle and the dark forests are thick; steppe, desert, tundra and
    // flower flats are nearly open.
    static const float DENS[17]={0.14f,0.18f,0.62f,0.26f,0.55f,0.36f,0.14f,0.28f,0.70f,
                                 0.24f,0.55f,0.20f,0.62f,0.28f,0.48f,0.0f,0.0f};
    if(fr(hs*23u) > 0.48f*DENS[b]) return false;
    o={x,y,38.0f+fr(hs*7u)*30.0f,sp,var,gs.snow,(uint8_t)(b<0?0:b)};
    return true;
}
float TreeSystem::canopy_top(const TreeSpec&t) const{
    if(t.species==8)return t.r*1.62f; // palm crown
    return t.r*4.1f;                  // the Blender tree crown (all other trees)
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
// Per-biome foliage/wood palette for the Blender regular tree: every biome
// keeps its own leaf colour and trunk tone.
struct LeafPalette { uint8_t lr,lg,lb, tr,tg,tb; };
static const LeafPalette BIOME_TREE[17]={
    {146,164,150,  86,72,60},   // 0  snow tundra: grey-green, pale wood
    {140,152,86,  104,84,52},   // 1  steppe: dry olive
    {58,104,84,    78,62,46},   // 2  taiga: dark blue-green
    {132,140,70,   96,80,44},   // 3  cold woodland: olive yellow
    {62,132,56,    80,52,28},   // 4  temperate forest
    {44,98,52,     70,46,26},   // 5  deep forest
    {150,128,72,  128,100,62},  // 6  desert: barren (no leaves), dry wood
    {158,150,58,  112,88,46},   // 7  savanna: yellow-green
    {40,120,56,    78,56,32},   // 8  jungle
    {110,110,106, 110,110,106}, // 9  barren (ironwood uses its own mesh)
    {54,126,58,   140,120,86},  // 10 tropics
    {108,172,88,   92,62,36},   // 11 flower forest: fresh bright green
    {24,26,30,     24,26,30},   // 12 black forest
    {180,70,40,   120,48,32},   // 13 blastwood
    {70,130,80,    70,60,44},   // 14 colorful forest
    {108,150,84,   96,84,66},   // 15 stone (no trees)
    {120,150,90,  104,82,60},   // 16 clay (no trees)
};
// The regular tree is the Blender model (~/Documents/tree_regular.blend,
// exported by blender/export_tree_regular.py): trunk, three branches with
// leaf clusters and an icosphere crown.  Every face is one flat quad with a
// normal shade; colour comes from the biome palette.  Each tree is scaled to
// h = r*4.2 and rotated by a hash of its world position.
static void addRegularTree(std::vector<float>&v,std::vector<uint8_t>&c,float x,float y,float r,bool snowy,uint8_t biome,bool noLeaves){
    float h=r*4.2f,s=h/TREE_MODEL_HEIGHT;
    uint32_t hh=(uint32_t)((int)(x*0.37f)*2654435761u)^(uint32_t)((int)(y*0.41f)*1597334677u)^0x9E3779B9u;
    hh^=hh>>15;hh*=2246822519u;hh^=hh>>13;
    float ang=(hh&0xFFFFFF)/16777216.0f*6.2831853f,ca=std::cos(ang),sa=std::sin(ang);
    const LeafPalette&pal=BIOME_TREE[biome>16?4:biome];
    for(int i=0;i<TREE_REGULAR_FACE_COUNT;i++){
        const TreeFace&f=TREE_REGULAR_FACES[i];
        if(f.leaf&&noLeaves)continue;
        uint8_t rr,gg,bb;
        if(f.leaf){
            rr=pal.lr;gg=pal.lg;bb=pal.lb;
            if(snowy){rr=(uint8_t)(rr+(242-rr)*3/4);gg=(uint8_t)(gg+(246-gg)*3/4);bb=(uint8_t)(bb+(252-bb)*3/4);}
        }else{rr=pal.tr;gg=pal.tg;bb=pal.tb;}
        int sh=f.shade;rr=(uint8_t)(rr*sh/255);gg=(uint8_t)(gg*sh/255);bb=(uint8_t)(bb*sh/255);
        float p[12];
        for(int k=0;k<4;k++){
            p[k*3]  = x+(f.x[k]*ca-f.y[k]*sa)*s;
            p[k*3+1]= y+(f.x[k]*sa+f.y[k]*ca)*s;
            p[k*3+2]= f.z[k]*s;
        }
        v.insert(v.end(),p,p+12);c.push_back(rr);c.push_back(gg);c.push_back(bb);
    }
}
// Low-poly LOD of the same Blender tree (crown bipyramid + 3 leaf-cluster
// octahedra + trunk), same height, rotation hash and biome palette, so the
// tree keeps its silhouette when the full mesh gives way to it.
static void addRegularTreeLOD(std::vector<float>&v,std::vector<uint8_t>&c,float x,float y,float r,bool snowy,uint8_t biome,bool noLeaves){
    float h=r*4.2f,s=h/TREE_MODEL_HEIGHT;
    uint32_t hh=(uint32_t)((int)(x*0.37f)*2654435761u)^(uint32_t)((int)(y*0.41f)*1597334677u)^0x9E3779B9u;
    hh^=hh>>15;hh*=2246822519u;hh^=hh>>13;
    float ang=(hh&0xFFFFFF)/16777216.0f*6.2831853f,ca=std::cos(ang),sa=std::sin(ang);
    const LeafPalette&pal=BIOME_TREE[biome>16?4:biome];
    for(int i=0;i<TREE_LOD_FACE_COUNT;i++){
        const TreeFace&f=TREE_LOD_FACES[i];
        if(f.leaf&&noLeaves)continue;
        uint8_t rr,gg,bb;
        if(f.leaf){
            rr=pal.lr;gg=pal.lg;bb=pal.lb;
            if(snowy){rr=(uint8_t)(rr+(242-rr)*3/4);gg=(uint8_t)(gg+(246-gg)*3/4);bb=(uint8_t)(bb+(252-bb)*3/4);}
        }else{rr=pal.tr;gg=pal.tg;bb=pal.tb;}
        int sh=f.shade;rr=(uint8_t)(rr*sh/255);gg=(uint8_t)(gg*sh/255);bb=(uint8_t)(bb*sh/255);
        float p[12];
        for(int k=0;k<4;k++){
            p[k*3]  = x+(f.x[k]*ca-f.y[k]*sa)*s;
            p[k*3+1]= y+(f.x[k]*sa+f.y[k]*ca)*s;
            p[k*3+2]= f.z[k]*s;
        }
        v.insert(v.end(),p,p+12);c.push_back(rr);c.push_back(gg);c.push_back(bb);
    }
}
void TreeSystem::addTree(std::vector<float>&v,std::vector<uint8_t>&c,float x,float y,uint8_t sp,uint8_t var,float r,bool snowy,bool felled,float shake,uint8_t biome) const {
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
    // EVERY tree is the Blender tree mesh with trunk/leaf colours taken from
    // its biome palette (BIOME_TREE); only palms (species 8) keep their palm
    // shape and colours.
    if(sp!=8){addRegularTree(v,c,x+shake,y,r,snowy,biome,false);return;}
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
                             uint8_t species,uint8_t variant,bool snowy,std::vector<SceneTri>&out,uint8_t biome) const{
    std::vector<float> verts;std::vector<uint8_t> cols;
    addTree(verts,cols,x,y,species,variant,r,snowy,false,0.0f,biome);
    float f=W*.5f/fov_tan();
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
        float p0x,p0y,p1x,p1y,p2x,p2y,p3x,p3y,d0,d1,d2,d3;
        if(!proj(ax,ay,az,p0x,p0y,d0)||!proj(bx,by,bz,p1x,p1y,d1)||!proj(cx,cyv,cz,p2x,p2y,d2)||!proj(dx,dy,dz,p3x,p3y,d3))continue;
        size_t ci=(i/12)*3;
        SceneTri t;t.d=(d0+d1+d2)/3.0f;t.r=cols[ci];t.g=cols[ci+1];t.b=cols[ci+2];
        t.x[0]=p0x;t.y[0]=p0y;t.x[1]=p1x;t.y[1]=p1y;t.x[2]=p2x;t.y[2]=p2y;out.push_back(t);
        SceneTri u=t;u.d=(d0+d2+d3)/3.0f;u.x[0]=p0x;u.y[0]=p0y;u.x[1]=p2x;u.y[1]=p2y;u.x[2]=p3x;u.y[2]=p3y;out.push_back(u);
    }
}
void TreeSystem::draw(SDL_Renderer*r,int W,int H,const TreeCamera&cam,float px,float py,float now,float radius){
    const int cell=128;
    int x0=(int)std::floor((px-radius)/cell),x1=(int)std::ceil((px+radius)/cell);
    int y0=(int)std::floor((py-radius)/cell),y1=(int)std::ceil((py+radius)/cell);
    struct Tri{float x[3],y[3],d;Uint8 r,g,b;};
    std::vector<Tri> tris;
    static int dbg=0; std::map<int,int> scount;
    float f=W*.5f/fov_tan();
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
        addTree(verts,cols,t.x,t.y,t.species,t.variant,t.r,t.snowy,st.felled,shake,t.biome);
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
    float f=W*.5f/fov_tan();
    float cy=std::cos(cam.yaw),sy=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cy*cp,fy=sy*cp,fz=sp,rx=-sy,ry=cy,ux=-sp*cy,uy=-sp*sy,uz=cp;
    auto proj=[&](float wx,float wy,float wz,float&sx,float&syout,float&d){
        float dx=wx-cam.x,dy=wy-cam.y,dz=wz-cam.z;d=fx*dx+fy*dy+fz*dz;
        if(d<8)return false;float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;
        sx=W*.5f+f*xx/d;syout=H*.5f-f*yy/d;return true;
    };
    static State st0;
    std::vector<float> verts;std::vector<uint8_t> cols;verts.reserve(1024);cols.reserve(256);
    for(int gy=y0;gy<=y1;gy++)for(int gx=x0;gx<=x1;gx++){
        TreeSpec t;if(!makeTree(gx,gy,t))continue;
        if(std::hypot(t.x-px,t.y-py)>radius)continue;
        auto sit=state_.find(key(gx,gy));
        const State& st = (sit!=state_.end()) ? sit->second : st0;
        if(st.stump_removed)continue;
        if(st.species_override>=0){t.species=(uint8_t)st.species_override;t.variant=st.variant_override;}
        float shake=0.0f;
        if(st.hit_until>now)shake=std::sin(now*72.0f+gx*.7f)*t.r*.12f*(st.hit_until-now)/0.5f;
        verts.clear();cols.clear();
        addTree(verts,cols,t.x,t.y,t.species,t.variant,t.r,t.snowy,st.felled,shake,t.biome);
        for(size_t i=0;i+11<verts.size();i+=12){
            float ax=verts[i],ay=verts[i+1],az=verts[i+2],bx=verts[i+3],by=verts[i+4],bz=verts[i+5];
            float cx=verts[i+6],cyv=verts[i+7],cz=verts[i+8],dx=verts[i+9],dy=verts[i+10],dz=verts[i+11];
            float p0x,p0y,p1x,p1y,p2x,p2y,p3x,p3y,d0,d1,d2,d3;
            if(!proj(ax,ay,az,p0x,p0y,d0)||!proj(bx,by,bz,p1x,p1y,d1)||
               !proj(cx,cyv,cz,p2x,p2y,d2)||!proj(dx,dy,dz,p3x,p3y,d3))continue;
            size_t ci=(i/12)*3;Uint8 rr=cols[ci],gg=cols[ci+1],bb=cols[ci+2];
            SceneTri a; a.x[0]=p0x;a.y[0]=p0y;a.x[1]=p1x;a.y[1]=p1y;a.x[2]=p2x;a.y[2]=p2y;a.d=(d0+d1+d2)/3.0f;a.r=rr;a.g=gg;a.b=bb;out.push_back(a);
            SceneTri b; b.x[0]=p0x;b.y[0]=p0y;b.x[1]=p2x;b.y[1]=p2y;b.x[2]=p3x;b.y[2]=p3y;b.d=(d0+d2+d3)/3.0f;b.r=rr;b.g=gg;b.b=bb;out.push_back(b);
        }
    }
}
const std::vector<TreeSystem::TreeCell>& TreeSystem::chunk_specs(int ccx,int ccy) const{
    uint64_t k=((uint64_t)(uint32_t)ccx<<32)|(uint32_t)ccy;
    auto it=chunk_cache_.find(k);
    if(it!=chunk_cache_.end())return it->second;
    std::vector<TreeCell> v;
    for(int gy=ccy*8;gy<ccy*8+8;gy++)for(int gx=ccx*8;gx<ccx*8+8;gx++){
        TreeSpec t;if(makeTree(gx,gy,t))v.push_back({t,gx,gy});
    }
    return chunk_cache_.emplace(k,std::move(v)).first->second;
}
static void tree_far_colours(uint8_t sp,uint8_t biome,bool snowy,uint8_t&tr,uint8_t&tg,uint8_t&tb,uint8_t&cr,uint8_t&cg,uint8_t&cb){
    const LeafPalette&pal=BIOME_TREE[biome>16?4:biome];
    tr=pal.tr;tg=pal.tg;tb=pal.tb;
    cr=pal.lr;cg=pal.lg;cb=pal.lb;
    if(snowy){cr=(uint8_t)(cr+(242-cr)*3/4);cg=(uint8_t)(cg+(246-cg)*3/4);cb=(uint8_t)(cb+(252-cb)*3/4);}
    if(sp==8){tr=222;tg=216;tb=198;cr=54;cg=126;cb=58;}
}
void TreeSystem::collect_far(int W,int H,const TreeCamera&cam,float px,float py,float now,
                             float near_radius,float far_radius,std::vector<SceneTri>&out){
    // Every tree past the full-mesh radius is drawn (no grid stride: no more
    // 8/9 of the forest popping in when you walk into it).  Far trees are a
    // camera-facing billboard: a trunk quad and a crown quad, 4 triangles.
    const float CHUNK=1024.0f;
    float f=W*.5f/fov_tan();
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw,ux=-sp*cyw,uy=-sp*syw,uz=cp;
    auto proj=[&](float wx,float wy,float wz,float&sx,float&syout,float&d){
        float dx=wx-cam.x,dy=wy-cam.y,dz=wz-cam.z;d=fx*dx+fy*dy+fz*dz;
        if(d<8)return false;float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;
        sx=W*.5f+f*xx/d;syout=H*.5f-f*yy/d;return true;
    };
    static State st0;
    static std::vector<float> lverts;static std::vector<uint8_t> lcols;lverts.reserve(1024);lcols.reserve(256);
    auto projm=[&](float wx,float wy,float wz,float&sx,float&syout,float&d){
        float dx=wx-cam.x,dy=wy-cam.y,dz=wz-cam.z;d=fx*dx+fy*dy+fz*dz;
        if(d<8)return false;float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;
        sx=W*.5f+f*xx/d;syout=H*.5f-f*yy/d;return true;
    };
    int cx0=(int)std::floor((px-far_radius)/CHUNK),cx1=(int)std::floor((px+far_radius)/CHUNK);
    int cy0=(int)std::floor((py-far_radius)/CHUNK),cy1=(int)std::floor((py+far_radius)/CHUNK);
    for(int ccy=cy0;ccy<=cy1;ccy++)for(int ccx=cx0;ccx<=cx1;ccx++){
        const std::vector<TreeCell>&specs=chunk_specs(ccx,ccy);
        for(const TreeCell&tc:specs){
            TreeSpec t=tc.spec;
            float dx=t.x-px,dy=t.y-py,dist=std::sqrt(dx*dx+dy*dy);
            if(dist<=near_radius||dist>far_radius)continue;
            float fdepth=fx*(t.x-cam.x)+fy*(t.y-cam.y)+fz*(0.0f-cam.z);
            float fside=rx*(t.x-cam.x)+ry*(t.y-cam.y);
            if(fdepth<-120.0f)continue;
            if(fdepth>0.0f&&std::fabs(fside)>fdepth*1.1f+120.0f)continue;
            auto sit=state_.find(key(tc.gx,tc.gy));
            const State& st=(sit!=state_.end())?sit->second:st0;
            if(st.stump_removed||st.felled)continue;
            if(st.species_override>=0){t.species=(uint8_t)st.species_override;t.variant=st.variant_override;}
            float bx=0,by=0,db=0;
            // every tree except palms uses the low-poly LOD of the real mesh
            // out to 6500 units: same silhouette as up close.
            bool regularSp=(t.species!=8);
            if(regularSp&&dist<=6500.0f){
                lverts.clear();lcols.clear();
                addRegularTreeLOD(lverts,lcols,t.x,t.y,t.r,t.snowy,t.biome,false);
                // Whole tree = ONE depth (its centre): triangles of different
                // trees never interleave in the painter sort (that made crowns
                // and trunks look see-through where trees overlap).  Inside the
                // tree the faces are sorted back-to-front first.
                float hgt=t.r*4.2f;
                float tdepth=fx*(t.x-cam.x)+fy*(t.y-cam.y)+fz*(hgt*0.5f-cam.z);
                struct TmpF{float x[4],y[4];float fd;uint8_t r,g,b;};
                static std::vector<TmpF> tf;tf.clear();
                for(size_t i=0;i+11<lverts.size();i+=12){
                    float ax=lverts[i],ay=lverts[i+1],az=lverts[i+2],bx2=lverts[i+3],by2=lverts[i+4],bz2=lverts[i+5];
                    float cx2=lverts[i+6],cy2=lverts[i+7],cz2=lverts[i+8],dx2=lverts[i+9],dy2=lverts[i+10],dz2=lverts[i+11];
                    float p0x,p0y,p1x,p1y,p2x,p2y,p3x,p3y,d0,d1,d2,d3;
                    if(!projm(ax,ay,az,p0x,p0y,d0)||!projm(bx2,by2,bz2,p1x,p1y,d1)||
                       !projm(cx2,cy2,cz2,p2x,p2y,d2)||!projm(dx2,dy2,dz2,p3x,p3y,d3))continue;
                    size_t ci=(i/12)*3;
                    TmpF f;f.x[0]=p0x;f.y[0]=p0y;f.x[1]=p1x;f.y[1]=p1y;f.x[2]=p2x;f.y[2]=p2y;f.x[3]=p3x;f.y[3]=p3y;
                    f.fd=(d0+d1+d2+d3)*0.25f;f.r=lcols[ci];f.g=lcols[ci+1];f.b=lcols[ci+2];
                    tf.push_back(f);
                }
                std::sort(tf.begin(),tf.end(),[](const TmpF&a,const TmpF&b){return a.fd>b.fd;});
                for(auto &f:tf){
                    SceneTri a;a.d=tdepth;a.r=f.r;a.g=f.g;a.b=f.b;
                    a.x[0]=f.x[0];a.y[0]=f.y[0];a.x[1]=f.x[1];a.y[1]=f.y[1];a.x[2]=f.x[2];a.y[2]=f.y[2];out.push_back(a);
                    SceneTri b2=a;
                    b2.x[0]=f.x[0];b2.y[0]=f.y[0];b2.x[1]=f.x[2];b2.y[1]=f.y[2];b2.x[2]=f.x[3];b2.y[2]=f.y[3];out.push_back(b2);
                }
                continue;
            }
            if(!proj(t.x,t.y,0.0f,bx,by,db))continue;
            float hpx=(t.species==8)?t.r*2.1f:t.r*4.2f;
            float tpx,tpy,dtp;if(!proj(t.x,t.y,hpx,tpx,tpy,dtp))tpy=by-hpx*f/db;
            float hgt=by-tpy;if(hgt<2.0f)continue;            // sub-pixel
            if(bx<-hgt||bx>W+hgt)continue;
            uint8_t tr,tg,tb,cr,cg,cb;tree_far_colours(t.species,t.biome,t.snowy,tr,tg,tb,cr,cg,cb);
            auto emit=[&](float x0,float x1,float ytop,float ybot,float d,Uint8 rr,Uint8 gg,Uint8 bb){
                SceneTri a;a.d=d;a.r=rr;a.g=gg;a.b=bb;
                a.x[0]=x0;a.y[0]=ybot;a.x[1]=x1;a.y[1]=ybot;a.x[2]=x1;a.y[2]=ytop;out.push_back(a);
                SceneTri b=a;b.x[0]=x0;b.y[0]=ybot;b.x[1]=x1;b.y[1]=ytop;b.x[2]=x0;b.y[2]=ytop;out.push_back(b);
            };
            float cw=hgt*0.28f;
            if(dist>7000.0f){emit(bx-cw,bx+cw,tpy,by,db,cr,cg,cb);continue;}   // tiny & fogged: flat silhouette
            // near-ish: silhouette matches the Blender tree -- trunk plus a
            // faceted crown (hexagon fan, brighter top half, darker bottom)
            float tw=std::max(1.0f,hgt*0.062f);
            float trunkTop=tpy+hgt*0.62f;
            auto tri3=[&](float x0,float y0,float x1,float y1,float x2,float y2,Uint8 rr,Uint8 gg,Uint8 bb){
                SceneTri a;a.d=db;a.r=rr;a.g=gg;a.b=bb;
                a.x[0]=x0;a.y[0]=y0;a.x[1]=x1;a.y[1]=y1;a.x[2]=x2;a.y[2]=y2;out.push_back(a);
            };
            tri3(bx-tw,by,bx+tw,by,bx+tw,trunkTop,tr,tg,tb);
            tri3(bx-tw,by,bx+tw,trunkTop,bx-tw,trunkTop,tr,tg,tb);
            float ctop=tpy,cbot=tpy+hgt*0.80f,cy=tpy+hgt*0.44f;
            float px8[6]={bx,bx+cw,bx+cw*0.62f,bx,bx-cw*0.62f,bx-cw};
            float py8[6]={ctop,cy,cbot,cbot,cy,ctop};
            Uint8 lr=(Uint8)std::min(255,(int)(cr*1.16f+8)),lg=(Uint8)std::min(255,(int)(cg*1.16f+8)),lb=(Uint8)std::min(255,(int)(cb*1.16f+8));
            Uint8 dr=(Uint8)(cr*0.80f),dg=(Uint8)(cg*0.80f),dbb=(Uint8)(cb*0.80f);
            for(int k=0;k<6;k++){
                int k2=(k+1)%6;
                float my=(py8[k]+py8[k2])*0.5f;
                bool upper=my<cy+0.5f;
                tri3(px8[k],py8[k],px8[k2],py8[k2],bx,cy,upper?lr:dr,upper?lg:dg,upper?lb:dbb);
            }
        }
    }
}
static GlMesh g_tree_gl_mesh;static bool g_tree_gl_ready=false;
static GlMesh g_palm_gl_mesh[3];static int g_palm_gl_ready[3]={0,0,0};
static void trees_ensure_regular_mesh(GlScene&gl){
    if(g_tree_gl_ready)return;
    std::vector<GlVertex> v;v.reserve(TREE_REGULAR_FACE_COUNT*6);
    for(int i=0;i<TREE_REGULAR_FACE_COUNT;i++){
        const TreeFace&f=TREE_REGULAR_FACES[i];
        GlVertex q[4];
        for(int k=0;k<4;k++){
            q[k].x=f.x[k];q[k].y=f.y[k];q[k].z=f.z[k];
            q[k].r=q[k].g=q[k].b=q[k].a=1.0f;
            q[k].u=q[k].v=0;
            q[k].aux0=f.leaf?1.0f:0.0f;q[k].aux1=f.shade/255.0f;
        }
        int ord[6]={0,1,2,0,2,3};for(int k:ord)v.push_back(q[k]);
    }
    g_tree_gl_mesh=gl.createMesh(v);g_tree_gl_ready=true;
}
static void trees_ensure_palm_mesh(GlScene&gl,const TreeSystem&ts,int var){
    var=std::clamp(var,0,2);if(g_palm_gl_ready[var])return;
    std::vector<float> verts;std::vector<uint8_t> cols;verts.reserve(2048);cols.reserve(256);
    ts.addTree(verts,cols,0,0,8,(uint8_t)var,1.0f,false,false,0.0f,4);
    std::vector<GlVertex> v;v.reserve((verts.size()/12)*6);
    for(size_t i=0;i+11<verts.size();i+=12){
        size_t ci=(i/12)*3;
        GlVertex q[4];float X[4]={verts[i],verts[i+3],verts[i+6],verts[i+9]};
        float Y[4]={verts[i+1],verts[i+4],verts[i+7],verts[i+10]};
        float Z[4]={verts[i+2],verts[i+5],verts[i+8],verts[i+11]};
        for(int k=0;k<4;k++){
            q[k].x=X[k];q[k].y=Y[k];q[k].z=Z[k];
            q[k].r=cols[ci]/255.0f;q[k].g=cols[ci+1]/255.0f;q[k].b=cols[ci+2]/255.0f;q[k].a=1;
            q[k].u=q[k].v=0;q[k].aux0=0;q[k].aux1=1;
        }
        int ord[6]={0,1,2,0,2,3};for(int k:ord)v.push_back(q[k]);
    }
    g_palm_gl_mesh[var]=gl.createMesh(v);g_palm_gl_ready[var]=g_palm_gl_mesh[var].count>0?1:2;
}
static GlInstance trees_make_instance(float x,float y,float r,uint8_t sp,uint8_t var,bool snowy,uint8_t biome){
    GlInstance in{};
    in.x=x;in.y=y;in.z=0.0f;
    if(sp==8){
        in.sx=in.sy=in.sz=r;in.rot=0;in.tr=in.tg=in.tb=1;in.cr=in.cg=in.cb=1;
        return in;
    }
    uint32_t hh=(uint32_t)((int)(x*0.37f)*2654435761u)^(uint32_t)((int)(y*0.41f)*1597334677u)^0x9E3779B9u;
    hh^=hh>>15;hh*=2246822519u;hh^=hh>>13;
    float ang=(hh&0xFFFFFF)/16777216.0f*6.2831853f;
    float h=r*4.2f,s=h/TREE_MODEL_HEIGHT;
    const LeafPalette&pal=BIOME_TREE[biome>16?4:biome];
    float tr=pal.tr/255.0f,tg=pal.tg/255.0f,tb=pal.tb/255.0f;
    float lr=pal.lr/255.0f,lg=pal.lg/255.0f,lb=pal.lb/255.0f;
    if(snowy){
        lr+=(242.0f/255.0f-lr)*0.75f;lg+=(246.0f/255.0f-lg)*0.75f;lb+=(252.0f/255.0f-lb)*0.75f;
    }
    in.sx=in.sy=in.sz=s;in.rot=ang;
    in.tr=tr;in.tg=tg;in.tb=tb;in.cr=lr;in.cg=lg;in.cb=lb;
    return in;
}
void TreeSystem::collect_gl(GlScene&gl,const TreeCamera&cam,float px,float py,float now,float radius){
    trees_ensure_regular_mesh(gl);
    const float CHUNK=1024.0f;
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw;
    static State st0;
    static std::vector<GlInstance> reg,palms[3],boxes;
    reg.clear();for(int i=0;i<3;i++)palms[i].clear();boxes.clear();
    reg.reserve(1024);for(int i=0;i<3;i++)palms[i].reserve(128);boxes.reserve(32);
    int cx0=(int)std::floor((px-radius)/CHUNK),cx1=(int)std::floor((px+radius)/CHUNK);
    int cy0=(int)std::floor((py-radius)/CHUNK),cy1=(int)std::floor((py+radius)/CHUNK);
    for(int ccy=cy0;ccy<=cy1;ccy++)for(int ccx=cx0;ccx<=cx1;ccx++){
        const std::vector<TreeCell>&specs=chunk_specs(ccx,ccy);
        for(const TreeCell&tc:specs){
            TreeSpec t=tc.spec;
            float dx=t.x-px,dy=t.y-py,dist=std::sqrt(dx*dx+dy*dy);
            if(dist>radius)continue;
            float fdepth=fx*(t.x-cam.x)+fy*(t.y-cam.y)+fz*(0.0f-cam.z);
            float fside=rx*(t.x-cam.x)+ry*(t.y-cam.y);
            if(fdepth<-120.0f)continue;
            if(fdepth>0.0f&&std::fabs(fside)>fdepth*1.1f+120.0f)continue;
            auto sit=state_.find(key(tc.gx,tc.gy));
            const State&st=(sit!=state_.end())?sit->second:st0;
            if(st.stump_removed)continue;
            if(st.species_override>=0){t.species=(uint8_t)st.species_override;t.variant=st.variant_override;}
            float shake=0.0f;
            if(st.hit_until>now)shake=std::sin(now*72.0f+tc.gx*.7f)*t.r*.12f*(st.hit_until-now)/0.5f;
            if(st.felled){
                uint8_t sr=102,sg=76,sb=48;
                if(t.species==8){sr=222;sg=216;sb=198;}
                else if(t.species==9){sr=154;sg=154;sb=150;}
                else if(t.species==10){sr=30;sg=30;sb=34;}
                else if(const ColorTreePalette*ct=color_tree(t.species)){sr=ct->trunk[0];sg=ct->trunk[1];sb=ct->trunk[2];}
                else if(t.species==5){sr=52;sg=62;sb=62;}
                GlInstance b{};b.x=t.x+shake;b.y=t.y;b.z=t.r*0.08f;
                b.sx=t.r*0.30f;b.sy=t.r*0.30f;b.sz=t.r*0.16f;
                b.tr=sr/255.0f;b.tg=sg/255.0f;b.tb=sb/255.0f;b.cr=b.cg=b.cb=1.0f;
                boxes.push_back(b);
                continue;
            }
            GlInstance in=trees_make_instance(t.x+shake,t.y,t.r,t.species,t.variant,t.snowy,t.biome);
            if(t.species==8){
                int var=std::clamp((int)t.variant,0,2);
                trees_ensure_palm_mesh(gl,*this,var);
                in.rot=0;
                palms[var].push_back(in);
            } else reg.push_back(in);
        }
    }
    if(!reg.empty())gl.drawInstances(g_tree_gl_mesh,reg,nullptr,0);
    for(int i=0;i<3;i++)if(!palms[i].empty()&&g_palm_gl_ready[i]==1)gl.drawInstances(g_palm_gl_mesh[i],palms[i],nullptr,0);
    gl.drawBoxes(boxes);
}
void TreeSystem::append_orchard_gl(GlScene&gl,float x,float y,float r,uint8_t species,uint8_t variant,bool snowy) const{
    if(species!=8)trees_ensure_regular_mesh(gl);else trees_ensure_palm_mesh(gl,*this,variant);
    GlInstance in=trees_make_instance(x,y,r,species,variant,snowy,4);
    std::vector<GlInstance> one;
    if(species==8){int var=std::clamp((int)variant,0,2);in.rot=0;one.push_back(in);if(g_palm_gl_ready[var]==1)gl.drawInstances(g_palm_gl_mesh[var],one,nullptr,0);}
    else {one.push_back(in);gl.drawInstances(g_tree_gl_mesh,one,nullptr,0);}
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
