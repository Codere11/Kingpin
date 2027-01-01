#include "fov.hpp"
#include "settlements.hpp"
#include "factions.hpp"
#include "biomes.hpp"
#include "plants_assets.hpp"
#include "trees.hpp"
#include "stations_assets.hpp"
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <chrono>
#include <set>
#include "soil.hpp"
#include "plants_mask.hpp"
#include "camp_template.hpp"
#include "gl_scene.hpp"
static const float TS=32.0f, CLEAR=90.0f*TS;
static uint32_t h32(uint32_t x,uint32_t y,uint32_t s){uint32_t h=x*73856093u^y*19349663u^s*2654435761u;h=(h^(h>>13))*1274126177u;return h^(h>>16);}
static float rr(uint32_t h){return (h&0xFFFFFF)/16777216.0f;}
struct SettleBasis{float f,fx,fy,fz,rx,ry,ux,uy,uz;};
static SettleBasis settle_basis(const SettlementCamera&cam,int W,int H){
    static float l_yaw=1e9f,l_pitch=1e9f;static int lW=-1,lH=-1;static SettleBasis B{};
    if(lW!=W||lH!=H||l_yaw!=cam.yaw||l_pitch!=cam.pitch){
        lW=W;lH=H;l_yaw=cam.yaw;l_pitch=cam.pitch;
        float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
        B.f=W*.5f/fov_tan();
        B.fx=cyw*cp;B.fy=syw*cp;B.fz=sp;
        B.rx=-syw;B.ry=cyw;
        B.ux=-sp*cyw;B.uy=-sp*syw;B.uz=cp;
    }
    return B;
}
static void addBox(std::vector<SceneTri>&out,float x,float y,float z,float w,float h,float d,
                   Uint8 r,Uint8 g,Uint8 b,const SettlementCamera&cam,int W,int H,uint8_t faces=0x3F){
    float x0=x-w/2,x1=x+w/2,y0=y-d/2,y1=y+d/2,z0=z,z1=z+h;
    const SettleBasis B=settle_basis(cam,W,H);
    const float f=B.f,fx=B.fx,fy=B.fy,fz=B.fz,rx=B.rx,ry=B.ry,ux=B.ux,uy=B.uy,uz=B.uz;
    auto face=[&](float ax,float ay,float az,float bx,float by,float bz,float cx,float cy,float cz,float dx,float dy,float dz,Uint8 cr,Uint8 cg,Uint8 cb){
        struct CV{float x,y,z;};CV p[4];
        float wx[4]={ax,bx,cx,dx},wy[4]={ay,by,cy,dy},wz[4]={az,bz,cz,dz};
        for(int i=0;i<4;i++){float ddx=wx[i]-cam.x,ddy=wy[i]-cam.y,ddz=wz[i]-cam.z;p[i]={rx*ddx+ry*ddy,ux*ddx+uy*ddy+uz*ddz,fx*ddx+fy*ddy+fz*ddz};}
        CV q[5];int n=0;
        for(int i=0;i<4;i++){CV a=p[i],b=p[(i+1)%4];bool ai=a.z>=.15f,bi=b.z>=.15f;if(ai)q[n++]=a;
            if(ai!=bi){float t=(.15f-a.z)/(b.z-a.z);q[n++]={a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,.15f};}}
        if(n<3)return;float sx[5],sy[5],sd[5];
        for(int i=0;i<n;i++){sx[i]=W*.5f+f*q[i].x/q[i].z;sy[i]=H*.5f-f*q[i].y/q[i].z;sd[i]=q[i].z;}
        for(int i=1;i<n-1;i++){SceneTri t;t.d=(sd[0]+sd[i]+sd[i+1])/3;t.r=cr;t.g=cg;t.b=cb;
            t.x[0]=sx[0];t.y[0]=sy[0];t.x[1]=sx[i];t.y[1]=sy[i];t.x[2]=sx[i+1];t.y[2]=sy[i+1];out.push_back(t);}
    };
    if(faces&(1u<<4))face(x0,y0,z1,x1,y0,z1,x1,y1,z1,x0,y1,z1,r,g,b);
    if(faces&(1u<<5))face(x0,y0,z0,x0,y1,z0,x1,y1,z0,x1,y0,z0,r/2,g/2,b/2);
    if(faces&(1u<<3))face(x0,y0,z0,x1,y0,z0,x1,y0,z1,x0,y0,z1,r*7/10,g*7/10,b*7/10);
    if(faces&(1u<<2))face(x1,y1,z0,x0,y1,z0,x0,y1,z1,x1,y1,z1,r*7/10,g*7/10,b*7/10);
    if(faces&(1u<<1))face(x0,y1,z0,x0,y0,z0,x0,y0,z1,x0,y1,z1,r*6/10,g*6/10,b*6/10);
    if(faces&(1u<<0))face(x1,y0,z0,x1,y1,z0,x1,y1,z1,x1,y0,z1,r*8/10,g*8/10,b*8/10);
}

// ---- EUROPEAN FACTION CAMPS ------------------------------------------------
// Crops the settlement works, chosen from its biome: a food crop the brewer
// can mash and a leaf crop the artisan can roll.
static void faction_crops(Settlement&s,int seed){
    GroundSample gs;bp_ground_sample(s.x,s.y,seed,0,0,0,&gs);
    switch(gs.biome){
        case 0: case 2: s.food_kind=2; s.leaf_kind=3; break;                 // berries + red mushroom
        case 6: case 7: case 9: s.food_kind=8; s.leaf_kind=9; break;         // hardberries + pipeleaf
        case 8: case 10: case 14: s.food_kind=10; s.leaf_kind=11; break;     // bananas + cocoa
        case 11: s.food_kind=8; s.leaf_kind=16; break;                       // hardberries + highflower
        case 12: s.food_kind=2; s.leaf_kind=9; break;                        // berries + pipeleaf
        case 13: s.food_kind=8; s.leaf_kind=3; break;                        // hardberries + red mushroom
        default: s.food_kind=2; s.leaf_kind=1; break;                        // berries + tobacco
    }
}
// Farms 2x bigger than the native plots (food 7x7 = 49 tiles vs 25, leaf
// 5x4 = 20 vs 9) on a ring, checked tile by tile against the camp ring
// (beds/campfire), every other farm and every previously used tile.
static void faction_fields(Settlement&s){
    s.fields.clear();
    std::set<std::pair<int,int>> used;
    int bx=(int)std::floor(s.x/TS), by=(int)std::floor(s.y/TS);
    const int FW[5]={7,5,7,5,7}, FH[5]={7,4,7,4,7};
    const int kindv[5]={s.food_kind,s.leaf_kind,s.food_kind,s.leaf_kind,s.food_kind};
    // type 0 = ordinary crop field for farmers (type 1 is an orchard).
    const int span[5]={2,1,2,1,2}, group[5]={0,3,1,4,2}, type[5]={0,0,0,0,0};
    std::vector<SettlementField> best;
    for(float R=s.ring+6.0f;R<s.ring+40.0f;R+=0.5f){
        std::vector<SettlementField> cur;used.clear();bool ok=true;
        for(int i=0;i<5&&ok;i++){
            float a=i*6.2831853f/5.0f;
            int cx=bx+(int)std::lround(std::cos(a)*R),cy=by+(int)std::lround(std::sin(a)*R);
            int w=FW[i],h=FH[i],x0=cx-w/2,y0=cy-h/2;
            for(int dx=0;dx<w&&ok;dx++)for(int dy=0;dy<h;dy++){
                int tx=x0+dx,ty=y0+dy;
                if(used.count({tx,ty})){ok=false;break;}
                float wx=(tx+.5f)*TS,wy=(ty+.5f)*TS;
                if(std::hypot(wx-s.x,wy-s.y)<(s.ring+2.0f)*TS){ok=false;break;}
            }
            if(!ok)break;
            for(int dx=0;dx<w;dx++)for(int dy=0;dy<h;dy++){
                int tx=x0+dx,ty=y0+dy;used.insert({tx,ty});
                cur.push_back({tx,ty,kindv[i],span[i],181.0f,group[i],kindv[i],true,type[i]});
            }
        }
        if(ok){best=cur;break;}
    }
    if(!best.empty()){s.fields=best;s.field_owner.assign(s.fields.size(),-1);}
}
// Fictional funny city names in each power's language style.  The name is
// rolled from prefix + root and checked against every name used so far, so no
// two cities ever share a name.
std::string SettlementSystem::make_city_name(int faction,uint32_t seed){
    // 16 prefixes x 64 roots = 1024 names per power; duplicates get I/II/III...
    static const char* PRE[5][16]={
        {"","","","","","","","","","","","","","","",""},
        {"NEW","NEW","PORT","FORT","NORTH","SOUTH","EAST","WEST","OLD","GREAT","LITTLE","UPPER","LOWER","SAINT","MOUNT","KING'S"},
        {"VILLE DE","NOUVEAU","NOUVELLE","PORT","FORT","SAINT","SAINTE","VIEUX","VIEILLE","HAUT","HAUTE","PETIT","PETITE","MONT","VAL","CAMP"},
        {"CIUDAD DE","SAN","SANTA","PUERTO","NUEVA","VIEJA","VILLA","ALTA","BAJA","GRAN","GRANDE","MONTE","VALLE","FUERTE","CAMP","REAL"},
        {"NOVA","NOVO","PORTO","VILA","SAO","SA","ALTO","ALTA","BELO","BELA","MONTE","VALE","FORTE","CAMPO","REAL","GRANDE"}};
    static const char* ROOT[5][64]={
        {"","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","",""},
        {"PORK","BORK","SNIFFLE","WOBBLE","GRUMBLE","MUD","BISCUIT","SNOOZE","WAFFLE","CRUMBLE","NOODLE","MUFFIN","SPUD","BUBBLE","SOCK","GRAVY",
         "DUMPLING","PUDDING","FART","WIGGLE","BUMBLE","TINKLE","CRUMPET","SPLAT","BOG","HAM","CHOMP","BURP","SNOT","PICKLE","NOB","TOFFEE",
         "GRIT","SPLASH","BONK","CLONK","DRIBBLE","FLUFF","GIGGLE","HICCUP","JIGGLE","KIPPER","LOAF","MASH","NIBBLE","OOZE","PIPPIN","QUACK",
         "RIBBLE","SLURP","TROT","UPSET","VINEGAR","WHISK","YAP","ZIGZAG","BLABBER","CHUTNEY","DOODLE","FIDGET","GUBBINS","HUMBUG","JELLY","KNICKERS"},
        {"FROMAGE","BAGUETTE","ESCARGOT","WOBBLE","CROISSANT","GRENOUILLE","OIGNON","SAUCISSON","MOUTARDE","BONJOUR","CROTTE","BIBI","PAMPLEMOUSSE","ZIZI","BLOBLARD","RIGOLO",
         "BOUDIN","CAMEMBERT","CHOU","CLAFOUTIS","DOU-DOU","FLOLLO","GALETTE","HARICOT","JAMBON","LARDON","MACARON","NANANE","OEUF","PAIN","QUICHE","RATATOUILLE",
         "SABOT","TARTIFLETTE","VINAIGRE","WEEK-END","YAOURT","ZOUAVE","BEBETE","COUCOU","DODO","FANFAN","GAGO","JOJO","LOULOU","MIMI","NONO","PEPETTE",
         "RIRI","SOSO","TOTO","VIVI","ZAZA","BISOUS","CHOUCHOU","DOUDOU","FRIAND","GRIGNOT","MARMOT","PAPILLON","SOURIRE","TARTE","VOILA","WOHL"},
        {"KEKXICO","BURRITO","TACO","CERDITO","SIESTA","JAJAJA","PATATA","CACTUS","GUACAMOLE","CHORIZO","PIMIENTO","CABEZA","TORTA","FRIJOL","NACHO","MARIACHI",
         "TAMALE","QUESADILLA","SALSA","CHURRO","FLAN","PAELLA","GAZPACHO","PLATANO","BURRO","GATO","PERRO","PATO","RANA","VACA","OVEJA","CABRA",
         "SOMBRERO","PONCHO","GUITARRA","FIESTA","SIESTITA","TORTILLA","ENCILADA","MOLCAJETE","TEQUILA","HORCHATA","JAMAICA","LIMON","MANGO","PAPAYA","GUAYABA","CHAYOTE",
         "TIBURON","LAGARTO","CANGREJO","MOSQUITO","ZANCUDO","CUCARACHA","TELARANA","BOTELLA","ZAPATO","CALCETIN","BIGOTE","PELUCA","BARRIGA","PANZA","CHISMOSO","RISUENO"},
        {"BACALHAU","SARDINHA","PASTEL","FADO","SAUDADE","GALO","PORTO","SALSICHA","BATATA","CARAVELA","FUMACA","BOLINHO","TARTARUGA","PATUSCO","CHOURICO","POLVO",
         "AMÊIJOA","SARDINHA","BIFANA","FRANCESINHA","PASTEL","NATAS","QUEIJADA","MARMELADA","PUDIM","ARROZ","FEIJAO","COUVE","GRELOS","ALHO","CEBOLA","PIMENTAO",
         "SAUDADE","TROVAO","CORVO","GAIVOTA","SAPO","RAPOSA","LOBO","BODE","BURRO","PORCO","GALINHA","PATA","GATO","CACHORRO","MACACO","PAPAGAio",
         "CHINELO","BARREte","BIGODE","VENTAS","TAMANCO","CARROCA","VELA","LEME","CONCHA","AREIA","ONDAS","MAROLA","NEVOEIRO","GAROA","CHUVA","SOL"}};
    int f=(faction>=1&&faction<=4)?faction:1;
    uint32_t h=seed*2654435761u+0x9E3779B9u;
    for(int attempt=0;attempt<2000;attempt++){
        h=h*1664525u+1013904223u;
        int pi=(int)((h>>16)%16u),ri=(int)((h>>8)%64u);
        std::string nm=std::string(PRE[f][pi])+" "+ROOT[f][ri];
        if(attempt>200)nm+=(attempt>900?" III":(attempt>500?" II":" I"));
        if(used_city_names_.count(nm))continue;
        used_city_names_.insert(nm);
        return nm;
    }
    std::string fb="COLONY "+std::to_string((int)(seed%1000000));
    used_city_names_.insert(fb);return fb;
}
bool SettlementSystem::name_settlement(int si,int by_faction){
    if(si<0||si>=(int)list_.size())return false;
    Settlement&s=list_[si];
    if(s.scouted_by!=0)return false;
    s.scouted_by=by_faction;
    s.name=make_city_name(by_faction,h32((uint32_t)seed_,(uint32_t)si,777u));
    return true;
}
SettlementSystem::SettlementSystem(int seed):seed_(seed){
    auto gt0=std::chrono::steady_clock::now();
    auto gmark=[&](const char*nm){if(std::getenv("BP_GEN_TIMING")){auto t=std::chrono::steady_clock::now();fprintf(stderr,"GEN %-18s %.1f ms\n",nm,std::chrono::duration<double,std::milli>(t-gt0).count());gt0=t;}};
    std::vector<float> ct_x,ct_y;
    // CAMPS COVER THE WHOLE ISLAND EVENLY.  The map is divided into square
    // cells; every cell that has land tries up to 8 hashed points and keeps
    // the first one that is real land (same coast function the renderer uses),
    // at least SHORE_MIN inland (so the icon never touches the sea at full
    // map zoom), never in sea/beach/stone/clay, and at least MIN_SEP from any
    // other camp.  One camp per land cell -> equal density over the whole
    // island, no empty corners, no sea.
    const float CELL=110000.0f/BP_WORLD_SCALE;
    const float SHORE_MIN=45000.0f/BP_WORLD_SCALE;
    const float MIN_SEP=52000.0f/BP_WORLD_SCALE;
    int n=(int)std::ceil(2.0f*BP_WORLD_HALF/CELL);
    for(int j=0;j<n;j++)for(int i=0;i<n;i++){
        for(int t=0;t<8;t++){
            uint32_t hh=h32((uint32_t)(i*8+t),(uint32_t)j,(uint32_t)seed_);
            float x=-BP_WORLD_HALF+(i+rr(hh))*CELL;
            float y=-BP_WORLD_HALF+(j+rr(hh*1664525u+1013904223u))*CELL;
            if(std::fabs(x)>BP_WORLD_HALF-1000||std::fabs(y)>BP_WORLD_HALF-1000)continue;
            if(bp_shore_dist(x,y,seed_)<SHORE_MIN)continue;          // sea / coast strip
            GroundSample gs;bp_ground_sample(x,y,seed_,0,0,0,&gs);
            if(gs.biome<0||gs.biome==15||gs.biome==16)continue;      // sea/beach/stone/clay
            bool clear=true;
            for(auto &o:list_)if(std::hypot(x-o.x,y-o.y)<MIN_SEP){clear=false;break;}
            if(!clear)continue;
            list_.push_back(make_starter((int)list_.size(),x,y));
            break;
        }
    }
    gmark("camps");
    // FACTIONS: exactly one starting European colony per cardinal shore
    // (north / east / south / west), placed around the middle of that shore.
    // The player takes the west shore near the landing; the three AI powers
    // are randomly spread one each over the north, east and south shores.
    {
        uint32_t hf=h32((uint32_t)seed_,0xFA4710u,777u);
        player_faction=1+(int)(hf%4u);
        int others[3];int no=0;
        for(int f=1;f<=FACTION_KINDS;f++)if(f!=player_faction)others[no++]=f;
        uint32_t hr=h32((uint32_t)seed_,0xC0DEu,4242u);
        for(int i=no-1;i>0;i--){int j=(int)(h32(hr,(uint32_t)i,123u)%(uint32_t)(i+1));std::swap(others[i],others[j]);}
        rival_faction=no>0?others[0]:0;
        third_faction=no>1?others[1]:0;
        fourth_faction=no>2?others[2]:0;
        auto shore_grad_local=[&](float x,float y,float&gx,float&gy){
            const float e=24.0f;
            gx=bp_shore_dist(x+e,y,seed_)-bp_shore_dist(x-e,y,seed_);
            gy=bp_shore_dist(x,y+e,seed_)-bp_shore_dist(x,y-e,seed_);
        };
        auto site_ok=[&](float x,float y)->bool{
            if(std::fabs(x)>BP_WORLD_HALF-2000||std::fabs(y)>BP_WORLD_HALF-2000)return false;
            float sd=bp_shore_dist(x,y,seed_);
            if(sd<1400.0f||sd>4200.0f)return false;      // right by the coast
            GroundSample gs;bp_ground_sample(x,y,seed_,0,0,0,&gs);
            if(gs.biome<0)return false;
            for(auto&o:list_)if(std::hypot(x-o.x,y-o.y)<MIN_SEP*0.55f)return false;
            return true;
        };
        // dir: 0 = north, 1 = east, 2 = south, 3 = west.  March inward from
        // the border along the middle line of that side until land is hit,
        // then search right around the middle along the shore tangent for a
        // valid dry coastal site.
        auto find_shore_site=[&](int dir,float&ox,float&oy)->bool{
            float sx0=0,sy0=0,dx=0,dy=0;
            if(dir==0){sx0=0;sy0=BP_WORLD_HALF-1000;dx=0;dy=-1;}
            else if(dir==1){sx0=BP_WORLD_HALF-1000;sy0=0;dx=-1;dy=0;}
            else if(dir==2){sx0=0;sy0=-(BP_WORLD_HALF-1000);dx=0;dy=1;}
            else {sx0=-(BP_WORLD_HALF-1000);sy0=0;dx=1;dy=0;}
            float prevd=bp_shore_dist(sx0,sy0,seed_),prevx=sx0,prevy=sy0;
            float shorex=0,shorey=0;bool found=false;
            for(float t=2000.0f;t<BP_WORLD_HALF*2.0f;t+=2000.0f){
                float nx=sx0+dx*t,ny=sy0+dy*t;
                float d=bp_shore_dist(nx,ny,seed_);
                if(d>0.0f&&prevd<=0.0f){
                    float ax=prevx,ay=prevy,bx=nx,by=ny;
                    for(int it=0;it<20;it++){
                        float mx=(ax+bx)*0.5f,my=(ay+by)*0.5f;
                        if(bp_shore_dist(mx,my,seed_)>0.0f){bx=mx;by=my;}else{ax=mx;ay=my;}
                    }
                    shorex=bx;shorey=by;found=true;break;
                }
                prevd=d;prevx=nx;prevy=ny;
            }
            if(!found)return false;
            float gx,gy;shore_grad_local(shorex,shorey,gx,gy);
            float gl=std::sqrt(gx*gx+gy*gy);if(gl<1e-6f)return false;
            gx/=gl;gy/=gl;
            float tx=-gy,ty=gx;
            for(int ring=0;ring<=60;ring++){
                for(int sgn=-1;sgn<=1;sgn+=(ring==0?1:2)){
                    if(ring==0&&sgn==1)continue;
                    float off=(float)ring*3500.0f*(float)sgn;
                    float bx=shorex+tx*off,by=shorey+ty*off;
                    if(bp_shore_dist(bx,by,seed_)<=0.0f)continue;
                    float ngx,ngy;shore_grad_local(bx,by,ngx,ngy);
                    float nl=std::sqrt(ngx*ngx+ngy*ngy);if(nl<1e-6f)continue;
                    ngx/=nl;ngy/=nl;
                    for(float dist=4180.0f;dist>=1400.0f;dist-=260.0f){
                        float cx=bx+ngx*dist,cy=by+ngy*dist;
                        if(site_ok(cx,cy)){ox=cx;oy=cy;return true;}
                    }
                }
            }
            return false;
        };
        int dirsLeft[3]={0,1,2};   // north / east / south for the three AI powers
        uint32_t hd=h32((uint32_t)seed_,0x5F0E5u,4242u);
        for(int i=2;i>0;i--){int j=(int)(h32(hd,(uint32_t)i,77u)%(uint32_t)(i+1));std::swap(dirsLeft[i],dirsLeft[j]);}
        struct StartFaction{int fac,dir,slot;};
        StartFaction starts[4]={{player_faction,3,0},{rival_faction,dirsLeft[0],1},{third_faction,dirsLeft[1],2},{fourth_faction,dirsLeft[2],3}};
        static const char* DIRNAME[4]={"north","east","south","west"};
        CampTemplate tpl;
        bool has_tpl=tpl.load(camp_template_path());
        auto apply_tpl=[&](Settlement&ns,int dir){
            if(!has_tpl)return;
            int k=(dir==0?3:(dir==1?2:(dir==2?1:0)));
            int atx=(int)std::floor(ns.x/32.0f),aty=(int)std::floor(ns.y/32.0f);
            ns.fields.clear();ns.field_owner.clear();ns.beds.clear();
            float maxr=0.0f;
            for(auto&ft:tpl.fields){
                int rx,ry;camp_rotate_cell(ft.dx,ft.dy,k,rx,ry);
                SettlementField f;
                f.tx=atx+rx;f.ty=aty+ry;f.type=ft.type;f.target_kind=ft.target;f.group=ft.group;f.span=ft.span;
                f.active=true;f.tilled=true;f.age=181.0f;
                f.kind=(f.type==1)?(f.span?(ft.target>=0?ft.target:ns.leaf_kind):-1):(ft.target>=0?ft.target:ns.food_kind);
                ns.fields.push_back(f);
                maxr=std::max(maxr,std::hypot((rx+0.5f)*32.0f,(ry+0.5f)*32.0f));
            }
            for(auto&wb:tpl.wbs){
                int c[2][2],cnt=0;camp_wb_cells(wb.dx,wb.dy,wb.rot,wb.kind,c,cnt);
                int rminx=999999,rminy=999999;
                for(int i=0;i<cnt;i++){int rx,ry;camp_rotate_cell(c[i][0],c[i][1],k,rx,ry);rminx=std::min(rminx,rx);rminy=std::min(rminy,ry);}
                int bx=atx+rminx,by=aty+rminy;int rot=wb.rot^(k&1);
                if(wb.kind==9){
                    SettlementBed bed;
                    bed.x=(rot==0?(bx+1):(bx+0.5f))*32.0f;
                    bed.y=(rot==0?(by+0.5f):(by+1))*32.0f;
                    bed.has_mesh=true;bed.axis_x=(rot==0);bed.top_z=13.45f;bed.z=(float)wb.bz*32.0f;ns.beds.push_back(bed);
                }
                maxr=std::max(maxr,std::hypot((rminx+0.5f)*32.0f,(rminy+0.5f)*32.0f));
            }
            for(auto&ch:tpl.chests){int rx,ry;camp_rotate_cell(ch.dx,ch.dy,k,rx,ry);maxr=std::max(maxr,std::hypot((rx+0.5f)*32.0f,(ry+0.5f)*32.0f));}
            for(auto&bl:tpl.blocks){int rx,ry;camp_rotate_cell(bl.dx,bl.dy,k,rx,ry);maxr=std::max(maxr,std::hypot((rx+0.5f)*32.0f,(ry+0.5f)*32.0f));}
            ns.ring=std::max(8.0f,maxr/32.0f+2.0f);
            if(ns.tpl_used||has_tpl)ns.ring=std::min(ns.ring,26.0f);
            ns.clear_radius=std::max(ns.clear_radius,maxr*1.6f+600.0f);
            ns.field_owner.assign(ns.fields.size(),-1);
            ns.tpl_used=true;ns.tpl_rot=k;
        };
        for(auto&st:starts){
            if(st.fac<=0)continue;
            float cx=0,cy=0;
            bool ok=find_shore_site(st.dir,cx,cy);
            if(!ok){
                if(std::getenv("BP_TRACE"))fprintf(stderr,"START faction=%d %s shore FAILED\n",st.fac,DIRNAME[st.dir]);
                continue;
            }
            list_.push_back(make_starter((int)list_.size(),cx,cy));
            int si=(int)list_.size()-1;
            Settlement&ns=list_[si];
            ns.faction=st.fac;
            if(st.slot==0){
                ns.conquered=true;
                if(ns.name.empty())ns.name="Settlement 1";
                player_settlement=si;
                apply_tpl(ns,st.dir);
            } else {
                ns.scouted_by=st.fac;
                if(ns.name.empty())ns.name=make_city_name(st.fac,h32((uint32_t)seed_,(uint32_t)si,555u+(uint32_t)st.slot));
                faction_crops(ns,seed_);
                faction_fields(ns);
                apply_tpl(ns,st.dir);
                if(st.slot==1)rival_settlement=si;
                else if(st.slot==2)third_settlement=si;
                else fourth_settlement=si;
            }
            if(std::getenv("BP_TRACE"))fprintf(stderr,"START faction=%d shore=%s camp=%d at %.0f,%.0f\n",st.fac,DIRNAME[st.dir],si,cx,cy);
        }
        // The player starts with four additional settlements clustered near
        // their landing camp. They are real conquered player camps (template,
        // houses, fields, beds, workers and defenders).
        if(player_settlement>=0){
            float mx=list_[player_settlement].x,my=list_[player_settlement].y;
            int made=1;
            for(int pass=0;pass<2&&made<5;pass++){
                float minsep=pass==0?9000.0f:6500.0f;
                for(float R=13000.0f;R<=28000.0f&&made<5;R+=1000.0f){
                    for(int a=0;a<40&&made<5;a++){
                        float ang=a*6.2831853f/40.0f;
                        float x=mx+std::cos(ang)*R,y=my+std::sin(ang)*R;
                        if(std::fabs(x)>BP_WORLD_HALF-2000||std::fabs(y)>BP_WORLD_HALF-2000)continue;
                        if(bp_shore_dist(x,y,seed_)<1500.0f)continue;
                        GroundSample gs;bp_ground_sample(x,y,seed_,0,0,0,&gs);
                        if(gs.biome<0||gs.biome==15||gs.biome==16)continue;
                        bool clear=true;
                        for(auto&o:list_)if(std::hypot(x-o.x,y-o.y)<minsep){clear=false;break;}
                        if(!clear)continue;
                        list_.push_back(make_starter((int)list_.size(),x,y));
                        int si=(int)list_.size()-1;Settlement&ns=list_.back();
                        ns.faction=player_faction;ns.conquered=true;ns.scouted_by=player_faction;
                        ns.name="Settlement "+std::to_string(made+1);
                        faction_crops(ns,seed_);
                        apply_tpl(ns,0);
                        made++;
                        if(std::getenv("BP_TRACE"))fprintf(stderr,"START extra-player camp=%d at %.0f,%.0f dist=%.0f\n",si,x,y,std::hypot(x-mx,y-my));
                    }
                }
            }
            if(std::getenv("BP_TRACE"))fprintf(stderr,"START player settlements=%d\n",made);
        }
        (void)DIRNAME;
    }
#if 0
    // (old coastal-chain placement replaced by the four-shore placement above)
    {
        uint32_t hf=h32((uint32_t)seed_,0xFA4710u,777u);
        player_faction=1+(int)(hf%4u);
        uint32_t hr=h32((uint32_t)seed_,0xC0DEu,4242u);
        int rival=1+(int)(hr%4u);
        if(rival==player_faction)rival=(rival%4)+1;
        rival_faction=rival;
        int tf[4]={0,0,0,0};int nt=0;
        for(int f=1;f<=FACTION_KINDS;f++)if(f!=player_faction&&f!=rival)tf[nt++]=f;
        int third=(nt>0)?tf[(int)((hr>>4)%(uint32_t)nt)]:0;
        third_faction=third;

        // A valid coastline-adjacent site: shore distance 1400..6500 units from
        // the waterline, dry land, clear of other camps.
        auto site_ok=[&](float x,float y,float avoid_x,float avoid_y,float avoid_min)->bool{
            if(std::fabs(x)>BP_WORLD_HALF-2000||std::fabs(y)>BP_WORLD_HALF-2000)return false;
            float sd=bp_shore_dist(x,y,seed_);
            if(sd<1400.0f||sd>4200.0f)return false;      // right by the coast
            if(avoid_min>0.0f&&std::hypot(x-avoid_x,y-avoid_y)<avoid_min)return false;
            GroundSample gs;bp_ground_sample(x,y,seed_,0,0,0,&gs);
            if(gs.biome<0)return false;
            for(auto&o:list_)if(std::hypot(x-o.x,y-o.y)<MIN_SEP*0.45f)return false;
            return true;
        };
        // Nearest valid coastal site on rings around (ax,ay).
        auto find_coastal=[&](float ax,float ay,float r0,float r1,float avoid_x,float avoid_y,float avoid_min,float&ox,float&oy)->bool{
            float best=1e30f;bool found=false;
            for(int a=0;a<36;a++){
                float ang=a*6.2831853f/36.0f;
                float ca=std::cos(ang),sa=std::sin(ang);
                for(float r=r0;r<=r1;r+=400.0f){
                    if(r>=best)break;
                    float x=ax+ca*r,y=ay+sa*r;
                    if(!site_ok(x,y,avoid_x,avoid_y,avoid_min))continue;
                    best=r;ox=x;oy=y;found=true;
                    break;
                }
            }
            return found;
        };
        // Walk ALONG the coastline: step along the shore tangent, keep the
        // walk inside the coastal band, and stop once dist_target is covered
        // and the site is valid.
        auto walk_coast=[&](float sx0,float sy0,float dir_sign,float dist_target,float avoid_x,float avoid_y,float avoid_min,float&ox,float&oy)->bool{
            float x=sx0,y=sy0,travelled=0.0f,target=dist_target;
            for(int step=0;step<400;step++){
                const float e=200.0f;
                float gx=bp_shore_dist(x+e,y,seed_)-bp_shore_dist(x-e,y,seed_);
                float gy=bp_shore_dist(x,y+e,seed_)-bp_shore_dist(x,y-e,seed_);
                float gl=std::sqrt(gx*gx+gy*gy);
                if(gl<1e-6f)return false;
                gx/=gl;gy/=gl;
                const float stepLen=2500.0f;
                x+=(-gy*dir_sign)*stepLen;y+=(gx*dir_sign)*stepLen;travelled+=stepLen;
                float sd=bp_shore_dist(x,y,seed_);
                if(sd<-4000.0f)return false;               // wandered into open sea
                for(int it=0;it<3;it++){
                    sd=bp_shore_dist(x,y,seed_);
                    if(sd>=1400.0f&&sd<=4200.0f)break;
                    float ex=200.0f;
                    float nx=bp_shore_dist(x+ex,y,seed_)-bp_shore_dist(x-ex,y,seed_);
                    float ny=bp_shore_dist(x,y+ex,seed_)-bp_shore_dist(x,y-ex,seed_);
                    float nl=std::sqrt(nx*nx+ny*ny);if(nl<1e-6f)break;
                    nx/=nl;ny/=nl;
                    float mv=std::clamp(3000.0f-sd,-2500.0f,2500.0f);
                    x+=nx*mv;y+=ny*mv;
                }
                if(travelled<target)continue;
                if(site_ok(x,y,avoid_x,avoid_y,avoid_min)){ox=x;oy=y;return true;}
                target+=2500.0f;
                if(target>dist_target+60000.0f)return false;
            }
            return false;
        };
        float spx=0,spy=0;bp_spawn_point(seed_,spx,spy);
        // Player: the coastal site nearest the landing (project the landing
        // onto the coastal band, then walk along the shore if that spot is not
        // usable).
        int pi=-1;float px=0,py=0;
        {
            float x=spx,y=spy;
            for(int it=0;it<8;it++){
                float sd=bp_shore_dist(x,y,seed_);
                if(sd>=1400.0f&&sd<=4200.0f)break;
                const float e=200.0f;
                float gx=bp_shore_dist(x+e,y,seed_)-bp_shore_dist(x-e,y,seed_);
                float gy=bp_shore_dist(x,y+e,seed_)-bp_shore_dist(x,y-e,seed_);
                float gl=std::sqrt(gx*gx+gy*gy);if(gl<1e-6f)break;
                gx/=gl;gy/=gl;
                float mv=std::clamp(3000.0f-sd,-40000.0f,40000.0f);
                x+=gx*mv;y+=gy*mv;
            }
            bool ok=site_ok(x,y,0,0,0);
            float ax,ay;
            if(!ok){if(walk_coast(x,y,1.0f,0.0f,0,0,0,ax,ay)){x=ax;y=ay;ok=true;}}
            if(!ok){if(walk_coast(x,y,-1.0f,0.0f,0,0,0,ax,ay)){x=ax;y=ay;ok=true;}}
            if(!ok)ok=find_coastal(spx,spy,0.0f,220000.0f,0,0,0,x,y);
            if(ok){
                px=x;py=y;
                list_.push_back(make_starter((int)list_.size(),px,py));
                pi=(int)list_.size()-1;
                list_[pi].faction=player_faction;
                list_[pi].conquered=true;
                if(list_[pi].name.empty())list_[pi].name="Settlement 1";
                player_settlement=pi;
            }
        }
        gmark("player_site");
        // Rival: next coastal site ALONG THE SHORE, next door (~MIN_SEP away).
        int bi=-1;float rx=0,ry=0;float coast_dir=1.0f;
        if(pi>=0){
            bool ok=walk_coast(list_[pi].x,list_[pi].y,1.0f,MIN_SEP,0,0,0,rx,ry);
            coast_dir=1.0f;
            if(!ok){ok=walk_coast(list_[pi].x,list_[pi].y,-1.0f,MIN_SEP,0,0,0,rx,ry);coast_dir=-1.0f;}
            if(!ok)ok=find_coastal(list_[pi].x,list_[pi].y,MIN_SEP,MIN_SEP*2.0f,0,0,0,rx,ry);
            if(ok){
                list_.push_back(make_starter((int)list_.size(),rx,ry));
                bi=(int)list_.size()-1;
                list_[bi].faction=rival;
                rival_settlement=bi;
                list_[bi].scouted_by=rival;
                if(list_[bi].name.empty())list_[bi].name=make_city_name(rival,h32((uint32_t)seed_,(uint32_t)bi,555u));
                faction_crops(list_[bi],seed_);
                faction_fields(list_[bi]);
            }
        }
        // Third power: the coastal site after the rival, continuing along the
        // same shoreline and away from the player.
        gmark("rival_site");
        int ti=-1;float tx=0,ty=0;
        if(bi>=0){
            bool ok=walk_coast(list_[bi].x,list_[bi].y,coast_dir,MIN_SEP,list_[pi].x,list_[pi].y,MIN_SEP,tx,ty);
            if(!ok)ok=walk_coast(list_[bi].x,list_[bi].y,-coast_dir,MIN_SEP,list_[pi].x,list_[pi].y,MIN_SEP,tx,ty);
            if(!ok)ok=find_coastal(list_[bi].x,list_[bi].y,MIN_SEP,MIN_SEP*2.0f,list_[pi].x,list_[pi].y,MIN_SEP,tx,ty);
            if(ok){
                list_.push_back(make_starter((int)list_.size(),tx,ty));
                ti=(int)list_.size()-1;
                if(third>0){
                    list_[ti].faction=third;
                    third_settlement=ti;
                    list_[ti].scouted_by=third;
                    if(list_[ti].name.empty())list_[ti].name=make_city_name(third,h32((uint32_t)seed_,(uint32_t)ti,777u));
                    faction_crops(list_[ti],seed_);
                    faction_fields(list_[ti]);
                }
            }
        }
    }
#endif
    gmark("start_sites");
}

// EVERY CAMP IS BUILT BY THE SAME RECIPE: 12 people, 6 teepees around the fire,
// 3 wheat fields (5x5) and 2 tobacco fields (3x3), all fully grown.  Nothing
// depends on the biome or on the seed -- only the position differs.
Settlement SettlementSystem::make_starter(int index,float ax,float ay) const {
    (void)index;
    Settlement s;
    s.x=ax;s.y=ay;
    s.people=12;
    s.teepees=(s.people+1)/2;
    s.food_kind=0;                      // wheat
    s.leaf_kind=1;                      // tobacco
    float chord=7.0f*TS;
    s.ring=std::max(8.0f,chord/(2.0f*std::sin(3.14159265f/s.teepees))/TS);
    for(int i=0;i<s.teepees;i++){
        float a=i*6.2831853f/s.teepees;
        SettlementBed bed;bed.x=s.x+std::cos(a)*s.ring*TS;bed.y=s.y+std::sin(a)*s.ring*TS;
        bed.axis_x=false;bed.top_z=3.2f;bed.z=0.0f;
        s.beds.push_back(bed);
    }
    float field_ring=(s.ring+7.0f)*TS;
    static const float fa[3]={2.0943951f,3.14159265f,4.1887902f};
    for(int i=0;i<3;i++){
        int tx=(int)std::floor((s.x+std::cos(fa[i])*field_ring)/TS);
        int ty=(int)std::floor((s.y+std::sin(fa[i])*field_ring)/TS);
        for(int dx=-2;dx<=2;dx++)for(int dy=-2;dy<=2;dy++)
            s.fields.push_back({tx+dx,ty+dy,s.food_kind,2,181.0f,i,s.food_kind,true,0});
    }
    // Same clearing radius for every camp: the layout is identical, so the
    // ground cleared around it is identical too.
    s.clear_radius=3446.0f;
    // Orchard: ONE designated 40x12-tile plot (3 rows x 10 trees) on the global
    // 4-tile orchard grid, placed clear of the camp ring, the crop fields and
    // the clearing edge so nothing overlaps.
    {
        const int OW=40,OH=12;
        std::set<std::pair<int,int>> used;
        for(auto&f:s.fields)used.insert({f.tx,f.ty});
        int bx0=(int)std::floor(s.x/TS),by0=(int)std::floor(s.y/TS);
        auto tile_ok=[&](int tx,int ty)->bool{
            float wx=(tx+.5f)*TS,wy=(ty+.5f)*TS;
            float d=std::hypot(wx-s.x,wy-s.y);
            if(d<(s.ring+4.0f)*TS)return false;
            if(d>s.clear_radius-96.0f)return false;
            // keep a 2-tile halo clear of crop fields / the camp ring so tree
            // canopies never reach anything else
            for(int hx=-2;hx<=2;hx++)for(int hy=-2;hy<=2;hy++)if(used.count({tx+hx,ty+hy}))return false;
            return true;
        };
        bool placed=false;
        for(float R=s.ring+8.0f;R<=s.ring+70.0f&&!placed;R+=2.0f){
            for(int a=0;a<24&&!placed;a++){
                float ang=a*6.2831853f/24.0f;
                int cx=bx0+(int)std::lround(std::cos(ang)*R),cy=by0+(int)std::lround(std::sin(ang)*R);
                int x0=(cx-OW/2)&~3,y0=(cy-OH/2)&~3;   // align: slots at tx%4==2
                bool ok=true;
                for(int dx=0;dx<OW&&ok;dx++)for(int dy=0;dy<OH;dy++)if(!tile_ok(x0+dx,y0+dy)){ok=false;break;}
                if(!ok)continue;
                for(int dx=0;dx<OW;dx++)for(int dy=0;dy<OH;dy++){
                    int tx=x0+dx,ty=y0+dy;used.insert({tx,ty});
                    bool slot=orchard_slot(tx,ty);
                    s.fields.push_back({tx,ty,slot?s.leaf_kind:-1,slot?1:0,181.0f,3,slot?s.leaf_kind:-1,true,1});
                }
                placed=true;
            }
        }
    }
    s.field_owner.assign(s.fields.size(),-1);
    s.food=6;
    return s;
}
void SettlementSystem::update(float dt){for(auto &s:list_){for(auto &f:s.fields)if(f.kind>=0){f.age+=dt;if(f.type==1&&f.kind==0&&f.age>=180.0f)f.kind=1;}s.smoke=std::max(0.0f,s.smoke-dt);}}
bool SettlementSystem::in_conquered_area(float x,float y) const{return conquered_area_index(x,y)>=0;}
int SettlementSystem::conquered_area_index(float x,float y) const{
    for(size_t i=0;i<list_.size();i++){auto&s=list_[i];if(s.conquered&&std::hypot(x-s.x,y-s.y)<=s.clear_radius)return (int)i;}return -1;
}
void SettlementSystem::border_settlement_pairs(std::vector<std::pair<int,int>>&out) const{
    out.clear();
    int n=(int)list_.size();if(n<2)return;
    const int G=128;
    std::vector<int> own((size_t)G*G,-1);
    for(int j=0;j<G;j++){
        float wy=-BP_WORLD_HALF+(j+.5f)*(2.0f*BP_WORLD_HALF/G);
        for(int i=0;i<G;i++){
            float wx=-BP_WORLD_HALF+(i+.5f)*(2.0f*BP_WORLD_HALF/G);
            int best=-1;float bd=1e30f;
            for(int k=0;k<n;k++){
                float dx=wx-list_[k].x,dy=wy-list_[k].y;float d=dx*dx+dy*dy;
                if(d<bd){bd=d;best=k;}
            }
            own[(size_t)j*G+i]=best;
        }
    }
    std::vector<uint64_t> keys;
    for(int j=0;j<G;j++)for(int i=0;i<G;i++){
        int a=own[(size_t)j*G+i];if(a<0)continue;
        if(i+1<G){int b=own[(size_t)j*G+i+1];if(b>=0&&b!=a){int lo=a<b?a:b,hi=a<b?b:a;keys.push_back(((uint64_t)(uint32_t)lo<<32)|(uint32_t)hi);}}
        if(j+1<G){int b=own[(size_t)(j+1)*G+i];if(b>=0&&b!=a){int lo=a<b?a:b,hi=a<b?b:a;keys.push_back(((uint64_t)(uint32_t)lo<<32)|(uint32_t)hi);}}
    }
    std::sort(keys.begin(),keys.end());
    keys.erase(std::unique(keys.begin(),keys.end()),keys.end());
    out.reserve(keys.size());
    for(uint64_t k:keys)out.push_back({(int)(k>>32),(int)(k&0xFFFFFFFFu)});
}
bool SettlementSystem::share_border(int fa,int fb) const{
    if(fa<=0||fb<=0||fa==fb)return false;
    std::vector<std::pair<int,int>> pr;border_settlement_pairs(pr);
    for(auto&p:pr){
        int a=list_[p.first].faction,b=list_[p.second].faction;
        if((a==fa&&b==fb)||(a==fb&&b==fa))return true;
    }
    return false;
}
void SettlementSystem::trigger_conflict(int i){if(i>=0&&i<(int)list_.size()){list_[i].conflict=true;list_[i].smoke=14.0f;}}
static bool crop_is_quality(int kind){
    return kind==1||kind==3||kind==5||kind==7||kind==9||kind==11||kind==16||kind==19||kind==21;
}
static const float CROP_BONUS_CAP[9]={0.35f,0.50f,0.35f,2.0f,0.50f,0.50f,6.0f,7.0f,8.0f};
static uint32_t crop_hash(uint32_t a,uint32_t b,uint32_t c,uint32_t d){
    uint32_t h=a*374761393u+b*668265263u+c*1013904223u+d*2654435761u;
    h=(h^(h>>13))*1274126177u;return h^(h>>16);
}
void SettlementSystem::ensure_crop_strains(int index){
    if(index<0||index>=(int)list_.size())return;
    Settlement&s=list_[index];if(!s.conquered)return;
    for(int kind=0;kind<22;kind++){
        CropStrain&st=s.crop_strains[kind];
        if(st.count>0)continue;
        int pool=6+(crop_is_quality(kind)?3:0);
        int ids[9];for(int i=0;i<pool;i++)ids[i]=i;
        uint32_t h=crop_hash((uint32_t)(int)s.x,(uint32_t)(int)s.y,(uint32_t)kind,(uint32_t)seed_);
        int count=(h%3u==0u)?3:2; // 1/3 have three targets, 2/3 have two
        for(int i=pool-1;i>0;i--){h=crop_hash(h,(uint32_t)i,0x9E3779B9u,kind);int j=(int)(h%(uint32_t)(i+1));std::swap(ids[i],ids[j]);}
        st.count=(uint8_t)count;
        for(int i=0;i<count;i++){st.targets[i]=(uint8_t)ids[i];st.progress[i]=0.0f;}
    }
}
void SettlementSystem::advance_crop(int index,int kind){
    if(index<0||index>=(int)list_.size()||kind<0||kind>=22)return;
    Settlement&s=list_[index];if(!s.conquered)return;
    ensure_crop_strains(index);
    CropStrain&st=s.crop_strains[kind];
    for(int i=0;i<st.count;i++)st.progress[i]=std::min(1.0f,st.progress[i]+0.005f);
}
static float crop_bonus(const CropStrain&st,int target){
    for(int i=0;i<st.count;i++)if(st.targets[i]==target)return st.progress[i]*CROP_BONUS_CAP[target];
    return 0.0f;
}
float SettlementSystem::crop_yield_bonus(int index,int kind) const{
    if(index<0||index>=(int)list_.size()||kind<0||kind>=22)return 0.0f;
    const Settlement&s=list_[index];if(!s.conquered)return 0.0f;
    return crop_bonus(s.crop_strains[kind],0);
}
float SettlementSystem::crop_seed_bonus(int index,int kind) const{
    if(index<0||index>=(int)list_.size()||kind<0||kind>=22)return 0.0f;
    const Settlement&s=list_[index];if(!s.conquered)return 0.0f;
    return crop_bonus(s.crop_strains[kind],2);
}
int SettlementSystem::crop_quality_floor(int index,int kind,int grade) const{
    if(index<0||index>=(int)list_.size()||kind<0||kind>=22)return grade;
    const Settlement&s=list_[index];if(!s.conquered)return grade;
    const CropStrain&st=s.crop_strains[kind];int out=std::min(5,std::max(0,grade));
    for(int i=0;i<st.count;i++)if(st.targets[i]>=6){
        int target_grade=st.targets[i]; // 6=S, 7=SS, 8=SSS
        int unlocked=5+(int)std::floor(st.progress[i]*(target_grade-5)+0.5f);
        out=std::max(out,unlocked);
    }
    return std::min(8,out);
}
std::string SettlementSystem::crop_strain_name(int index,int kind) const{
    if(index<0||index>=(int)list_.size()||kind<0||kind>=22)return "";
    const Settlement&s=list_[index];if(!s.conquered||s.crop_strains[kind].count==0)return "";
    float avg=0;const CropStrain&st=s.crop_strains[kind];for(int i=0;i<st.count;i++)avg+=st.progress[i];avg/=st.count;
    if(avg<0.5f)return "";
    static const char*names[22]={"Wheat","Tobacco","Berries","Mushroom","Cactus","Agave","Cotton","Chili","Hardberry","Pipeleaf","Banana","Cocoa","","","","","Highflower","Honeyflower","Blackberry","Black resin","Boom berry","Pomegrenade"};
    return s.name+" "+names[kind];
}
bool SettlementSystem::style_known(int item_id) const{
    if(item_id<67||item_id>82)return false;int bit=item_id-67;
    for(auto&s:list_)if(s.known_styles&(1u<<bit))return true;
    return false;
}
void SettlementSystem::learn_style(int index,int item_id){
    if(index<0||index>=(int)list_.size()||item_id<67||item_id>82)return;
    list_[index].known_styles|=(1u<<(item_id-67));
}
void SettlementSystem::setup_creative_camp(int faction,float x,float y){
    list_.clear();loose_beds_.clear();
    Settlement s; s.x=x;s.y=y;s.people=0;s.teepees=0;s.food_kind=0;s.leaf_kind=1;
    s.campfire=true;s.conquered=true;s.faction=faction;s.name="CAMP TEMPLATE";
    s.clear_radius=12000.0f;s.ring=12.0f;
    list_.push_back(s);
    player_faction=faction;player_settlement=0;
    rival_settlement=third_settlement=fourth_settlement=-1;
    rival_faction=third_faction=fourth_faction=0;
}
void SettlementSystem::mark_conquered(int i){if(i>=0&&i<(int)list_.size()){list_[i].conquered=true;if(player_faction)list_[i].faction=player_faction;ensure_crop_strains(i);}}
void SettlementSystem::set_name(int i,const std::string&name){if(i>=0&&i<(int)list_.size())list_[i].name=name;}
bool SettlementSystem::blocked(float x,float y) const {
    for(auto &s:list_){
        float dx=x-s.x,dy=y-s.y;if(std::fabs(dx)>s.clear_radius||std::fabs(dy)>s.clear_radius)continue;
        if(dx*dx+dy*dy<s.clear_radius*s.clear_radius)return true;
    }
    return false;
}
bool SettlementSystem::tilled_tile(int tx,int ty) const{
    float wx=(tx+.5f)*32.0f,wy=(ty+.5f)*32.0f;
    for(auto &s:list_){
        float dx=wx-s.x,dy=wy-s.y;
        if(std::fabs(dx)>s.clear_radius||std::fabs(dy)>s.clear_radius)continue;
        if(dx*dx+dy*dy>s.clear_radius*s.clear_radius)continue;
        for(auto &f:s.fields)if(f.active&&f.tx==tx&&f.ty==ty)return f.tilled;
    }
    return false;
}
bool SettlementSystem::has_field(int tx,int ty) const{
    for(auto &s:list_)for(auto &f:s.fields)if(f.tx==tx&&f.ty==ty)return true;
    return false;
}
bool SettlementSystem::place_bedroll(float x,float y){
    for(auto &b:loose_beds_)if(std::hypot(b.x-x,b.y-y)<8.0f)return false;
    loose_beds_.push_back({x,y,false});return true;
}
TreeHitResult SettlementSystem::axe_hit_orchard(const SettlementCamera& cam,float reach,float now){
    (void)reach;
    TreeHitResult out;
    int bsi=-1,bfi=-1;float bestd=120.0f;
    float fx=std::cos(cam.yaw),fy=std::sin(cam.yaw);
    for(size_t si=0;si<list_.size();si++){
        auto&s=list_[si];
        for(size_t fi=0;fi<s.fields.size();fi++){
            auto&f=s.fields[fi];
            if(!f.active||f.type!=1||!f.span||f.kind<1||f.age<180.0f)continue;
            float wx=f.tx*32.0f+16.0f,wy=f.ty*32.0f+16.0f;
            float dx=wx-cam.x,dy=wy-cam.y,d=std::hypot(dx,dy);
            if(d>120.0f||d>=bestd)continue;
            if((dx*fx+dy*fy)/std::max(1.0f,d)<0.55f)continue;
            bestd=d;bsi=(int)si;bfi=(int)fi;
        }
    }
    if(bsi<0||bfi<0)return out;
    auto&f=list_[bsi].fields[bfi];
    f.chop_strikes++;f.chop_until=now+0.5f;out.hit=true;
    if(f.chop_strikes>=3){
        f.chop_strikes=0;f.kind=-1;f.age=0.0f;
        out.felled=true;out.drop_id=ITEM_WOOD;
        out.drop_amount=10+(int)(h32((uint32_t)f.tx,(uint32_t)f.ty,(uint32_t)seed_+77u)%11u);
        if(std::getenv("BP_TRACE"))fprintf(stderr,"ORCHARD player cut tree camp=%d tile=%d,%d\n",bsi,f.tx,f.ty);
    }
    return out;
}
void SettlementSystem::collide_player(float &x,float &y,float r) const{
    for(auto &s:list_){
        if(!s.campfire)continue;
        float dx=x-s.x,dy=y-s.y,d=std::hypot(dx,dy),need=r+26.0f;
        if(d>0.0001f&&d<need){float push=need-d;x+=dx/d*push;y+=dy/d*push;}
    }
}
BedrollStrike SettlementSystem::axe_hit_campfire(const SettlementCamera& cam,float reach){
    BedrollStrike out;
    float cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float dx=std::cos(cam.yaw)*cp,dy=std::sin(cam.yaw)*cp,dz=sp;
    float best=reach+1.0f;int hit=-1;
    for(size_t i=0;i<list_.size();i++){
        auto &s=list_[i];if(!s.campfire)continue;
        float x0=s.x-30,x1=s.x+30,y0=s.y-30,y1=s.y+30,z0=-1,z1=38,tmin=0,tmax=reach;
        auto slab=[&](float o,float d,float lo,float hi)->bool{
            if(std::fabs(d)<1e-6f)return o>=lo&&o<=hi;
            float a=(lo-o)/d,b=(hi-o)/d;if(a>b)std::swap(a,b);tmin=std::max(tmin,a);tmax=std::min(tmax,b);return tmin<=tmax;
        };
        if(!slab(cam.x,dx,x0,x1)||!slab(cam.y,dy,y0,y1)||!slab(cam.z,dz,z0,z1))continue;
        if(tmin<best){best=tmin;hit=(int)i;}
    }
    if(hit<0)return out;
    list_[hit].campfire=false;out.hit=true;out.broken=true;out.item=ITEM_CAMPFIRE;return out;
}
BedrollStrike SettlementSystem::axe_hit_bedroll(const SettlementCamera& cam,float reach){
    BedrollStrike out;
    float cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float dx=std::cos(cam.yaw)*cp,dy=std::sin(cam.yaw)*cp,dz=sp;
    float best=reach+1.0f;int bi=-1,bb=-1;
    for(size_t i=0;i<list_.size();i++)for(size_t j=0;j<list_[i].beds.size();j++){
        auto &b=list_[i].beds[j];
        float x0=b.x-15,x1=b.x+15,y0=b.y-28,y1=b.y+28,z0=-1,z1=7;
        float tmin=0.0f,tmax=reach;
        auto slab=[&](float o,float d,float lo,float hi)->bool{
            if(std::fabs(d)<1e-6f)return o>=lo&&o<=hi;
            float a=(lo-o)/d,bb2=(hi-o)/d;if(a>bb2)std::swap(a,bb2);
            tmin=std::max(tmin,a);tmax=std::min(tmax,bb2);return tmin<=tmax;
        };
        if(!slab(cam.x,dx,x0,x1)||!slab(cam.y,dy,y0,y1)||!slab(cam.z,dz,z0,z1))continue;
        if(tmin<best){best=tmin;bi=(int)i;bb=(int)j;}
    }
    int li=-1;
    for(size_t j=0;j<loose_beds_.size();j++){
        auto &b=loose_beds_[j];
        float x0=b.x-15,x1=b.x+15,y0=b.y-28,y1=b.y+28,z0=-1,z1=7,tmin=0,tmax=reach;
        auto slab=[&](float o,float d,float lo,float hi)->bool{
            if(std::fabs(d)<1e-6f)return o>=lo&&o<=hi;
            float a=(lo-o)/d,b2=(hi-o)/d;if(a>b2)std::swap(a,b2);tmin=std::max(tmin,a);tmax=std::min(tmax,b2);return tmin<=tmax;
        };
        if(!slab(cam.x,dx,x0,x1)||!slab(cam.y,dy,y0,y1)||!slab(cam.z,dz,z0,z1))continue;
        if(tmin<best){best=tmin;li=(int)j;bi=-1;}
    }
    if(li>=0){loose_beds_.erase(loose_beds_.begin()+li);out.hit=true;out.broken=true;out.item=ITEM_BEDROLL;return out;}
    if(bi<0)return out;
    out.hit=true;out.broken=true;out.item=ITEM_BEDROLL;
    auto &beds=list_[bi].beds;beds.erase(beds.begin()+bb);
    return out;
}
bool SettlementSystem::plant_at(int tx,int ty,int kind){
    for(auto &s:list_)for(auto &f:s.fields)if(f.tx==tx&&f.ty==ty){
        if(f.kind>=0)return false;f.kind=kind;f.age=0;return true;
    }
    return false;
}
bool SettlementSystem::harvest_at(int tx,int ty,int&kind){
    for(auto &s:list_)for(auto &f:s.fields)if(f.tx==tx&&f.ty==ty){
        if(f.kind<0||f.age<180.0f)return false;kind=f.kind;f.kind=-1;f.age=0;return true;
    }
    return false;
}
int SettlementSystem::nearest(float x,float y) const {
    int best=-1;float bd=1e30f;for(size_t i=0;i<list_.size();i++){float d=std::hypot(x-list_[i].x,y-list_[i].y);if(d<bd){bd=d;best=(int)i;}}return best;
}
const Settlement* SettlementSystem::get(int i) const {if(i<0||i>=(int)list_.size())return nullptr;return &list_[i];}
Settlement* SettlementSystem::get_mut(int i){if(i<0||i>=(int)list_.size())return nullptr;return &list_[i];}
static void crop(std::vector<SceneTri>&out,float x,float y,int kind,float growth,const SettlementCamera&cam,int W,int H,float dist){
    // Use the same Blender-authored wild-plant voxels as the wilderness up close.
    float s=0.42f+0.57f*std::clamp(growth,0.0f,1.0f);
    const float V=3.0f*s;
    struct CropLut{float w=16.0f,h=24.0f;float dr=120,dg=90,db=40;float lr=170,lg=140,lb=60;bool ok=false;};
    static CropLut lut[24];static bool init=false;
    if(!init){
        init=true;
        for(int i=0;i<PLANT_VOXEL_COUNT;i++){
            const PlantVoxelAsset&v=PLANT_VOXELS[i];int k=v.kind;if(k<0||k>=24)continue;
            auto&L=lut[k];if(!L.ok){L.w=1;L.h=1;L.ok=true;}
            L.w=std::max(L.w,std::max(v.x,0.0f)-std::min(v.x,0.0f)+1.0f);
            L.h=std::max(L.h,v.z+1.0f);
        }
        for(int k=0;k<24;k++){
            if(!lut[k].ok)continue;
            float sr=0,sg=0,sb=0,tr=0,tg=0,tb=0;int n=0,nt=0;
            for(int i=0;i<PLANT_VOXEL_COUNT;i++){
                const PlantVoxelAsset&v=PLANT_VOXELS[i];if(v.kind!=k)continue;
                sr+=v.r;sg+=v.g;sb+=v.b;n++;
                if(v.z>=lut[k].h*0.35f){tr+=v.r;tg+=v.g;tb+=v.b;nt++;}
            }
            if(n){lut[k].dr=sr/n*0.78f;lut[k].dg=sg/n*0.78f;lut[k].db=sb/n*0.78f;}
            if(nt){lut[k].lr=tr/nt;lut[k].lg=tg/nt;lut[k].lb=tb/nt;}
            else {lut[k].lr=lut[k].dr*1.2f;lut[k].lg=lut[k].dg*1.2f;lut[k].lb=lut[k].db*1.2f;}
        }
    }
    const CropLut&L=(kind>=0&&kind<24)?lut[kind]:lut[0];
    float fullW=std::max(7.0f,L.w*V);
    float fullH=std::max(10.0f,L.h*V);
    if(false&&dist>500.0f){
        // Distant fields: two simple camera-facing colour cards per tile instead
        // of hundreds of sub-pixel voxel faces.
        const SettleBasis B=settle_basis(cam,W,H);
        float rx=B.rx,ry=B.ry;
        auto emitCard=[&](float halfW,float y0,float y1,float cr,float cg,float cb){
            float wx0=x-rx*halfW,wy0=y-ry*halfW,wx1=x+rx*halfW,wy1=y+ry*halfW;
            auto proj=[&](float wx,float wy,float wz,float&sx,float&sy,float&d){
                float dx=wx-cam.x,dy=wy-cam.y,dz=wz-cam.z;d=B.fx*dx+B.fy*dy+B.fz*dz;if(d<0.2f)return false;
                float xx=B.rx*dx+B.ry*dy,yy=B.ux*dx+B.uy*dy+B.uz*dz;
                sx=W*.5f+B.f*xx/d;sy=H*.5f-B.f*yy/d;return true;
            };
            float ax,ay,ad,bx,by2,bd,cx,cy,cd,dx2,dy3,dd;
            if(!proj(wx0,wy0,y0,ax,ay,ad)||!proj(wx1,wy1,y0,bx,by2,bd)||
               !proj(wx1,wy1,y1,cx,cy,cd)||!proj(wx0,wy0,y1,dx2,dy3,dd))return;
            SceneTri t;t.d=(ad+bd+cd)/3.0f;t.r=(Uint8)cr;t.g=(Uint8)cg;t.b=(Uint8)cb;
            t.x[0]=ax;t.y[0]=ay;t.x[1]=bx;t.y[1]=by2;t.x[2]=cx;t.y[2]=cy;out.push_back(t);
            t.d=(ad+cd+dd)/3.0f;t.x[0]=ax;t.y[0]=ay;t.x[1]=cx;t.y[1]=cy;t.x[2]=dx2;t.y[2]=dy3;out.push_back(t);
        };
        emitCard(fullW*0.20f,0.0f,fullH*0.48f,L.dr,L.dg,L.db);
        emitCard(fullW*0.46f,fullH*0.42f,fullH,L.lr,L.lg,L.lb);
        return;
    }
    if(false&&dist>120.0f){
        // Mid-range fields: three compact boxes keep the crop silhouette/colour
        // without drawing every single voxel in a 7x7 field.
        float mr=(L.dr+L.lr)*0.5f,mg=(L.dg+L.lg)*0.5f,mb=(L.db+L.lb)*0.5f;
        float sw=std::max(4.0f,fullW*0.30f),mw=fullW*0.72f,tw=fullW*0.46f;
        float h1=fullH*0.40f,h2=fullH*0.38f,h3=fullH*0.36f;
        addBox(out,x,y,0.25f,sw,h1,sw,(Uint8)L.dr,(Uint8)L.dg,(Uint8)L.db,cam,W,H);
        addBox(out,x,y,0.25f+h1*0.70f,mw,h2,mw,(Uint8)mr,(Uint8)mg,(Uint8)mb,cam,W,H);
        addBox(out,x,y,0.25f+h1*0.70f+h2*0.55f,tw,h3,tw,(Uint8)L.lr,(Uint8)L.lg,(Uint8)L.lb,cam,W,H);
        return;
    }
    for(int i=0;i<PLANT_VOXEL_COUNT;i++){
        const PlantVoxelAsset &v=PLANT_VOXELS[i];
        if((int)v.kind!=kind)continue;
        uint8_t fm=plant_face_masks()[i];
        if(fm)addBox(out,x+v.x*V,y+v.y*V,0.25f+v.z*V,V,V,V,v.r,v.g,v.b,cam,W,H,fm);
    }
}

void SettlementSystem::collect(int W,int H,const SettlementCamera&cam,float px,float py,float now,SDL_Texture*soilTex,std::vector<SceneTri>&out) const {
    for(auto &s:list_){
        // Draw camps that are inside the visible range (the 3D view reaches
        // ~1.4 km; camps are 1.6 km+ apart, so a 400 m cull hid every camp
        // that the map shows).
        if(std::hypot(s.x-px,s.y-py)>5200.0f)continue;
        // Tilled field ground + crop stages.  Fields behind or far outside the
        // view do not contribute hundreds of tiny voxel triangles.
        const SettleBasis B=settle_basis(cam,W,H);
        float fx=B.fx,fy=B.fy,fz=B.fz,rx=B.rx,ry=B.ry;
        for(auto &f:s.fields){
            float x=f.tx*TS+16,y=f.ty*TS+16;
            float dx=x-cam.x,dy=y-cam.y,fdepth=fx*dx+fy*dy+fz*(0.0f-cam.z);
            float fside=rx*dx+ry*dy;
            if(fdepth<-48.0f)continue;
            if(fdepth>0.0f&&std::fabs(fside)>fdepth*1.05f+42.0f)continue;
            float dist=std::sqrt(dx*dx+dy*dy);
            if(dist>5200.0f)continue;
            if(f.type==1)continue;
            if(f.tilled){
                soil_top(out,x,y,0.25f,32.25f,32.25f,soilTex,cam,W,H);
                if(f.kind>=0&&dist<5200.0f){float age=std::min(180.0f,f.age),stage=age/60.0f;
                crop(out,x,y,f.kind,stage,cam,W,H,dist);}
            }
        }
        // The same Blender-authored campfire used by the placeable campfire.
        if(s.campfire)for(int i=0;i<STATION_VOXEL_COUNT;i++){
            const StationVoxel &v=STATION_VOXELS[i];
            if(v.kind!=3)continue;
            float zz=v.z*7.0f;Uint8 rr=v.r,gg=v.g,bb=v.b;
            if(v.r>200&&v.g>55&&v.b<180){
                float flick=.5f+.5f*std::sin(now*10.0f+s.x*.01f+v.x*.7f+v.y*.5f);
                zz+=(flick-.5f)*2.2f;gg=(Uint8)std::min(255,(int)(gg+flick*25));
            }
            addBox(out,s.x+v.x*4.0f,s.y+v.y*4.0f,zz,4,7,4,rr,gg,bb,cam,W,H);
        }
        if(s.smoke>0.0f){
            for(int i=0;i<8;i++){
                float t=std::fmod(now*10.0f+i*1.7f,8.0f);
                float zz=42.0f+t*13.0f;
                float off=std::sin(now*1.3f+i)*7.0f;
                addBox(out,s.x+off,s.y+4.0f+(i%3-1)*5.0f,zz,10.0f+i*1.4f,10.0f+i*1.4f,10.0f+i*1.4f,(Uint8)(110+i*7),(Uint8)(110+i*7),(Uint8)(116+i*7),cam,W,H);
            }
        }
        // bedrolls: white blanket, dark mat, pillow
        auto draw_bed=[&](const SettlementBed &bed){
            addBox(out,bed.x,bed.y,0,26,2.0f,52,206,202,190,cam,W,H);
            addBox(out,bed.x,bed.y,2,22,1.2f,46,160,154,142,cam,W,H);
            addBox(out,bed.x,bed.y+22,2.5f,20,3,10,224,220,206,cam,W,H);
            addBox(out,bed.x,bed.y-20,2.2f,24,2,5,116,86,58,cam,W,H);
        };
        for(auto &bed:s.beds)if(!bed.has_mesh)draw_bed(bed);
    }
    for(auto &bed:loose_beds_){
        float x=bed.x,y=bed.y;
        if(std::hypot(x-px,y-py)>5200.0f)continue;
        addBox(out,x,y,0,26,2.0f,52,206,202,190,cam,W,H);
        addBox(out,x,y,2,22,1.2f,46,160,154,142,cam,W,H);
        addBox(out,x,y+22,2.5f,20,3,10,224,220,206,cam,W,H);
        addBox(out,x,y-20,2.2f,24,2,5,116,86,58,cam,W,H);
    }
}

#include "saveio.hpp"
void SettlementSystem::collect_gl(GlScene&gl,const SettlementCamera&cam,float px,float py,float now) const{
    static std::vector<GlInstance> soil_tiles,boxes;
    static std::vector<GlInstance> crops[24];
    soil_tiles.clear();boxes.clear();for(int i=0;i<24;i++)crops[i].clear();
    float cyw=std::cos(cam.yaw),syw=std::sin(cam.yaw),cp=std::cos(cam.pitch),sp=std::sin(cam.pitch);
    float fx=cyw*cp,fy=syw*cp,fz=sp,rx=-syw,ry=cyw;
    auto addBox=[&](float x,float y,float z,float w,float h,float d,Uint8 r,Uint8 g,Uint8 bl){
        GlInstance bi{};bi.x=x;bi.y=y;bi.z=z+h*0.5f;
        bi.sx=w;bi.sy=d;bi.sz=h;
        bi.tr=r/255.0f;bi.tg=g/255.0f;bi.tb=bl/255.0f;bi.cr=bi.cg=bi.cb=1.0f;
        boxes.push_back(bi);
    };
    for(auto&s:list_){
        if(std::hypot(s.x-px,s.y-py)>5200.0f)continue;
        for(auto&f:s.fields){
            float x=f.tx*TS+16,y=f.ty*TS+16;
            float dx=x-cam.x,dy=y-cam.y,fdepth=fx*dx+fy*dy+fz*(0.0f-cam.z);
            float fside=rx*dx+ry*dy;
            if(fdepth<-48.0f)continue;
            if(fdepth>0.0f&&std::fabs(fside)>fdepth*1.05f+42.0f)continue;
            float dist=std::sqrt(dx*dx+dy*dy);
            if(dist>5200.0f)continue;
            if(f.type==1)continue;
            if(!f.tilled)continue;
            addBox(x,y,0.0f,32.25f,0.24f,32.25f,64,42,28);
            GlInstance st{};st.x=x;st.y=y;st.z=0.25f;
            st.sx=32.25f;st.sy=32.25f;st.sz=1.0f;
            st.tr=st.tg=st.tb=1.0f;st.cr=st.cg=st.cb=1.0f;
            soil_tiles.push_back(st);
            if(f.kind>=0&&f.kind<24){
                float age=std::min(180.0f,f.age),stage=age/60.0f;
                float ss=0.42f+0.57f*std::clamp(stage,0.0f,1.0f),V=3.0f*ss;
                GlInstance ci{};ci.x=x;ci.y=y;ci.z=0.25f;
                ci.sx=ci.sy=ci.sz=V;ci.tr=ci.tg=ci.tb=1.0f;ci.cr=ci.cg=ci.cb=1.0f;
                crops[f.kind].push_back(ci);
            }
        }
        if(s.campfire)for(int i=0;i<STATION_VOXEL_COUNT;i++){
            const StationVoxel&v=STATION_VOXELS[i];
            if(v.kind!=3)continue;
            float zz=v.z*7.0f;Uint8 rr=v.r,gg=v.g,bb=v.b;
            if(v.r>200&&v.g>55&&v.b<180){
                float flick=.5f+.5f*std::sin(now*10.0f+s.x*.01f+v.x*.7f+v.y*.5f);
                zz+=(flick-.5f)*2.2f;gg=(Uint8)std::min(255,(int)(gg+flick*25));
            }
            addBox(s.x+v.x*4.0f,s.y+v.y*4.0f,zz,4.0f,7.0f,4.0f,rr,gg,bb);
        }
        if(s.smoke>0.0f){
            for(int i=0;i<8;i++){
                float t=std::fmod(now*10.0f+i*1.7f,8.0f);
                float zz=42.0f+t*13.0f;
                float off=std::sin(now*1.3f+i)*7.0f;
                float sz=10.0f+i*1.4f;
                addBox(s.x+off,s.y+4.0f+(i%3-1)*5.0f,zz,sz,sz,sz,(Uint8)(110+i*7),(Uint8)(110+i*7),(Uint8)(116+i*7));
            }
        }
        auto draw_bed_gl=[&](const SettlementBed&bed){
            addBox(bed.x,bed.y,0.0f,26,2.0f,52,206,202,190);
            addBox(bed.x,bed.y,2.0f,22,1.2f,46,160,154,142);
            addBox(bed.x,bed.y+22.0f,2.5f,20,3.0f,10,224,220,206);
            addBox(bed.x,bed.y-20.0f,2.2f,24,2.0f,5,116,86,58);
        };
        for(auto&bed:s.beds)if(!bed.has_mesh)draw_bed_gl(bed);
    }
    for(auto&bed:loose_beds_){
        if(std::hypot(bed.x-px,bed.y-py)>5200.0f)continue;
        addBox(bed.x,bed.y,0.0f,26,2.0f,52,206,202,190);
        addBox(bed.x,bed.y,2.0f,22,1.2f,46,160,154,142);
        addBox(bed.x,bed.y+22.0f,2.5f,20,3.0f,10,224,220,206);
        addBox(bed.x,bed.y-20.0f,2.2f,24,2.0f,5,116,86,58);
    }
    gl.drawSoilTiles(soil_tiles);
    for(int k=0;k<24;k++)if(!crops[k].empty())gl.drawCropInstances(k,crops[k]);
    gl.drawBoxes(boxes);
}
void SettlementSystem::save(std::ostream&o) const{
    wpod(o,gunpowder_known_);
    wpod(o,(uint32_t)list_.size());
    for(auto&s:list_){
        wpod(o,s.x);wpod(o,s.y);wpod(o,s.clear_radius);wpod(o,s.ring);wpod(o,s.people);wpod(o,s.teepees);
        wpod(o,s.food_kind);wpod(o,s.leaf_kind);wpod(o,s.campfire);wpod(o,s.conflict);wpod(o,s.conquered);wpod(o,s.smoke);wstr(o,s.name);wpod(o,s.food);for(int j=0;j<8;j++)wpod(o,s.jobs[j]);
        wpod(o,(uint32_t)s.field_owner.size());for(int v:s.field_owner)wpod(o,v);
        wpod(o,(uint32_t)s.beds.size());for(auto&b:s.beds){wpod(o,b.x);wpod(o,b.y);wpod(o,b.occupied);wpod(o,b.has_mesh);wpod(o,b.axis_x);wpod(o,b.top_z);wpod(o,b.z);}
        wpod(o,(uint32_t)s.fields.size());for(auto&f:s.fields){wpod(o,f.tx);wpod(o,f.ty);wpod(o,f.kind);wpod(o,f.span);wpod(o,f.age);wpod(o,f.group);wpod(o,f.target_kind);wpod(o,f.active);wpod(o,f.type);wpod(o,f.tilled);}
        for(int j=0;j<22;j++){wpod(o,s.crop_strains[j].count);for(int k=0;k<3;k++){wpod(o,s.crop_strains[j].targets[k]);wpod(o,s.crop_strains[j].progress[k]);}}
        wpod(o,s.known_styles);wpod(o,s.explosiveness);wpod(o,s.faction);wpod(o,s.scouted_by);
        wpod(o,(uint32_t)s.wall_orders.size());
        for(auto&w:s.wall_orders){wpod(o,w.tx);wpod(o,w.ty);wpod(o,w.rot);wpod(o,w.group);}
        wpod(o,s.wall_group_seq);
        wpod(o,(uint32_t)s.wall_demolish.size());
        for(auto&d:s.wall_demolish){wpod(o,d.tx);wpod(o,d.ty);wpod(o,d.bz);}
        wpod(o,(uint32_t)s.house_orders.size());
        for(auto&h:s.house_orders){wpod(o,h.tx);wpod(o,h.ty);wpod(o,h.rot);}
        wpod(o,(uint32_t)s.houses.size());
        for(auto&h:s.houses){wpod(o,h.tx);wpod(o,h.ty);wpod(o,h.rot);wpod(o,(int)(h.demolish?1:0));}
        wpod(o,(uint32_t)s.export_enabled.size());
        for(int v:s.export_enabled)wpod(o,v);
    }
    wpod(o,(uint32_t)loose_beds_.size());for(auto&b:loose_beds_){wpod(o,b.x);wpod(o,b.y);wpod(o,b.occupied);}
}
void SettlementSystem::load(std::istream&i,uint32_t ver){
    list_.clear();loose_beds_.clear();rpod(i,gunpowder_known_);uint32_t n=0;rpod(i,n);
    for(uint32_t k=0;k<n;k++){
        Settlement s;rpod(i,s.x);rpod(i,s.y);rpod(i,s.clear_radius);rpod(i,s.ring);rpod(i,s.people);rpod(i,s.teepees);
        rpod(i,s.food_kind);rpod(i,s.leaf_kind);rpod(i,s.campfire);rpod(i,s.conflict);rpod(i,s.conquered);rpod(i,s.smoke);s.name=rstr(i);rpod(i,s.food);for(int j=0;j<8;j++)rpod(i,s.jobs[j]);s.jobs[8]=0;s.jobs[9]=0;
        uint32_t m=0;rpod(i,m);s.field_owner.resize(m);for(uint32_t j=0;j<m;j++)rpod(i,s.field_owner[j]);
        rpod(i,m);s.beds.resize(m);for(uint32_t j=0;j<m;j++){
            rpod(i,s.beds[j].x);rpod(i,s.beds[j].y);rpod(i,s.beds[j].occupied);rpod(i,s.beds[j].has_mesh);
            if(ver>=49){rpod(i,s.beds[j].axis_x);rpod(i,s.beds[j].top_z);rpod(i,s.beds[j].z);}
            else{s.beds[j].axis_x=s.beds[j].has_mesh&&(std::fabs(std::fmod(std::fabs(s.beds[j].x),32.0f)-16.0f)>8.0f);s.beds[j].top_z=s.beds[j].has_mesh?13.45f:3.2f;s.beds[j].z=0.0f;}
        }
        rpod(i,m);s.fields.resize(m);for(uint32_t j=0;j<m;j++){rpod(i,s.fields[j].tx);rpod(i,s.fields[j].ty);rpod(i,s.fields[j].kind);rpod(i,s.fields[j].span);rpod(i,s.fields[j].age);rpod(i,s.fields[j].group);rpod(i,s.fields[j].target_kind);rpod(i,s.fields[j].active);rpod(i,s.fields[j].type);rpod(i,s.fields[j].tilled);}
        for(int j=0;j<22;j++){rpod(i,s.crop_strains[j].count);for(int k=0;k<3;k++){rpod(i,s.crop_strains[j].targets[k]);rpod(i,s.crop_strains[j].progress[k]);}}
        rpod(i,s.known_styles);rpod(i,s.explosiveness);rpod(i,s.faction);rpod(i,s.scouted_by);
        s.wall_orders.clear();s.wall_group_seq=1;s.wall_demolish.clear();s.house_orders.clear();s.houses.clear();s.export_enabled.clear();
        if(ver>=41){
            uint32_t m=0;rpod(i,m);s.wall_orders.resize(m);
            for(uint32_t j=0;j<m;j++){rpod(i,s.wall_orders[j].tx);rpod(i,s.wall_orders[j].ty);rpod(i,s.wall_orders[j].rot);rpod(i,s.wall_orders[j].group);}
            rpod(i,s.wall_group_seq);
        }
        if(ver>=42){
            uint32_t m=0;rpod(i,m);s.wall_demolish.resize(m);
            for(uint32_t j=0;j<m;j++){rpod(i,s.wall_demolish[j].tx);rpod(i,s.wall_demolish[j].ty);rpod(i,s.wall_demolish[j].bz);}
        }
        if(ver>=43){
            uint32_t m=0;rpod(i,m);s.house_orders.resize(m);
            for(uint32_t j=0;j<m;j++){rpod(i,s.house_orders[j].tx);rpod(i,s.house_orders[j].ty);rpod(i,s.house_orders[j].rot);}
            rpod(i,m);s.houses.resize(m);
            for(uint32_t j=0;j<m;j++){int dm=0;rpod(i,s.houses[j].tx);rpod(i,s.houses[j].ty);rpod(i,s.houses[j].rot);rpod(i,dm);s.houses[j].demolish=dm!=0;}
        }
        if(ver>=44){
            uint32_t m=0;rpod(i,m);s.export_enabled.resize(m);
            for(uint32_t j=0;j<m;j++)rpod(i,s.export_enabled[j]);
        }
        used_city_names_.insert(s.name);
        list_.push_back(s);
    }
    rpod(i,n);loose_beds_.resize(n);for(uint32_t j=0;j<n;j++){rpod(i,loose_beds_[j].x);rpod(i,loose_beds_[j].y);rpod(i,loose_beds_[j].occupied);}
}
