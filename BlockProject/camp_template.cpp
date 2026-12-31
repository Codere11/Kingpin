#include "camp_template.hpp"
#include <fstream>
#include <cstring>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <queue>
#include <tuple>
#include <vector>
#include <algorithm>
#include <cmath>
#include <set>

std::string camp_template_path(){ return "camp_template.dat"; }

void camp_rotate_cell(int x,int y,int k,int&rx,int&ry){
    for(int i=0;i<(k&3);i++){
        int nx=-(y+1);int ny=x;x=nx;y=ny;
    }
    rx=x;ry=y;
}
void camp_wb_cells(int bx,int by,int rot,int kind,int cells[2][2],int&n){
    if(kind==3||kind==4||kind==5||kind==8){
        n=1;cells[0][0]=bx;cells[0][1]=by;
    } else {
        n=2;cells[0][0]=bx;cells[0][1]=by;
        if(rot&1){cells[1][0]=bx;cells[1][1]=by+1;}
        else{cells[1][0]=bx+1;cells[1][1]=by;}
    }
}
template<class T> static void w(std::ostream&o,const T&v){o.write((const char*)&v,sizeof(T));}
template<class T> static void r(std::istream&i,T&v){i.read((char*)&v,sizeof(T));}

bool CampTemplate::save(const std::string& path) const{
    std::ofstream o(path,std::ios::binary);if(!o)return false;
    o.write("SWCAMP2",7);
    auto wi=[&](int v){w(o,v);};
    wi((int)wbs.size());for(auto&e:wbs){wi(e.dx);wi(e.dy);wi(e.bz);wi(e.rot);wi(e.kind);}
    wi((int)chests.size());for(auto&e:chests){wi(e.dx);wi(e.dy);wi(e.bz);wi(e.filter);}
    wi((int)fields.size());for(auto&e:fields){wi(e.dx);wi(e.dy);wi(e.type);wi(e.target);wi(e.group);wi(e.span);}
    wi((int)blocks.size());for(auto&e:blocks){wi(e.dx);wi(e.dy);wi(e.bz);wi(e.type);}
    return o.good();
}
static void camp_expand_house(CampTemplate&t);
static void camp_widen_gate_openings(CampTemplate&t);
bool CampTemplate::load(const std::string& path){
    valid=false;wbs.clear();chests.clear();fields.clear();blocks.clear();
    std::ifstream in(path,std::ios::binary);if(!in)return false;
    char magic[7]={0};in.read(magic,7);
    bool v2=std::strncmp(magic,"SWCAMP2",7)==0;
    if(!v2&&std::strncmp(magic,"SWCAMP1",7)!=0)return false;
    int n=0;
    r(in,n);if(n<0||n>100000)return false;wbs.resize(n);
    for(auto&e:wbs){r(in,e.dx);r(in,e.dy);r(in,e.bz);r(in,e.rot);r(in,e.kind);}
    r(in,n);if(n<0||n>100000)return false;chests.resize(n);
    for(auto&e:chests){r(in,e.dx);r(in,e.dy);if(v2)r(in,e.bz);r(in,e.filter);}
    r(in,n);if(n<0||n>500000)return false;fields.resize(n);
    for(auto&e:fields){r(in,e.dx);r(in,e.dy);r(in,e.type);r(in,e.target);r(in,e.group);r(in,e.span);}
    r(in,n);if(n<0||n>1000000)return false;blocks.resize(n);
    for(auto&e:blocks){r(in,e.dx);r(in,e.dy);r(in,e.bz);r(in,e.type);}
    if(!in.good())return false;
    camp_expand_house(*this);
    camp_widen_gate_openings(*this);
    valid=true;
    return valid;
}

// Expand the saved "basic house" camp: if the template contains exactly one
// 2-bed house with a workbench, clone it into one house per two starting
// colonists (12 colonists -> 6 houses / 12 beds) placed next to the perimeter
// wall with doors facing the camp centre. One house gets an artisan table and
// one a brewer table instead of the workbench; the rest have just the 2 beds.
// Widen every perimeter gate opening by removing the closest wall cell on
// each side of the opening (2 walls total -> a 2-cell gap becomes 4 cells).
static void camp_widen_gate_openings(CampTemplate&t){
    std::set<std::pair<int,int>> wall;
    for(auto&w:t.wbs)if(w.kind==8){
        int c[2][2],n=0;camp_wb_cells(w.dx,w.dy,w.rot,w.kind,c,n);
        for(int i=0;i<n;i++)wall.insert({c[i][0],c[i][1]});
    }
    if(wall.empty())return;
    int minx=999999,maxx=-999999,miny=999999,maxy=-999999;
    for(auto&p:wall){minx=std::min(minx,p.first);maxx=std::max(maxx,p.first);miny=std::min(miny,p.second);maxy=std::max(maxy,p.second);}
    std::set<std::pair<int,int>> rem;
    auto scan=[&](bool horizontal,int fixed,int lo,int hi){
        int i=lo+1;
        while(i<hi){
            if(wall.count(horizontal?std::make_pair(i,fixed):std::make_pair(fixed,i))){i++;continue;}
            int start=i;
            while(i<hi&&!wall.count(horizontal?std::make_pair(i,fixed):std::make_pair(fixed,i)))i++;
            int end=i-1;
            std::pair<int,int> a=horizontal?std::make_pair(start-1,fixed):std::make_pair(fixed,start-1);
            std::pair<int,int> b=horizontal?std::make_pair(end+1,fixed):std::make_pair(fixed,end+1);
            if(wall.count(a))rem.insert(a);
            if(wall.count(b))rem.insert(b);
        }
    };
    scan(true,miny,minx,maxx);scan(true,maxy,minx,maxx);
    scan(false,minx,miny,maxy);scan(false,maxx,miny,maxy);
    if(rem.empty())return;
    t.wbs.erase(std::remove_if(t.wbs.begin(),t.wbs.end(),[&](const CampTemplate::Wb&w){
        if(w.kind!=8)return false;
        int c[2][2],n=0;camp_wb_cells(w.dx,w.dy,w.rot,w.kind,c,n);
        for(int i=0;i<n;i++)if(rem.count({c[i][0],c[i][1]}))return true;
        return false;
    }),t.wbs.end());
}
#include <set>
#include <cmath>
#include <algorithm>
static void camp_expand_house(CampTemplate&t){
    int nbed=0,nwb0=0;
    for(auto&w:t.wbs){
        if(w.kind==9)nbed++;
        else if(w.kind==0)nwb0++;
    }
    if(nbed!=2||nwb0!=1||t.blocks.empty())return;

    // The floor (lowest bz blocks) is the 8x8 square that fixes the house pivot.
    int minz=999999;
    for(auto&b:t.blocks)minz=std::min(minz,b.bz);
    int fx0=999999,fx1=-999999,fy0=999999,fy1=-999999;
    for(auto&b:t.blocks)if(b.bz==minz){
        fx0=std::min(fx0,b.dx);fx1=std::max(fx1,b.dx);
        fy0=std::min(fy0,b.dy);fy1=std::max(fy1,b.dy);
    }
    if(fx0>fx1||fy0>fy1)return;
    int hcx=(fx0+fx1+1)/2, hcy=(fy0+fy1+1)/2;

    std::vector<CampTemplate::Wb> houseWbs;
    std::vector<CampTemplate::Wb> wallWbs;
    for(auto&w:t.wbs){
        if(w.kind==8)wallWbs.push_back(w);
        else houseWbs.push_back(w);
    }
    std::vector<CampTemplate::Bl> houseBlocks=t.blocks;

    std::set<std::pair<int,int>> wallCells;
    for(auto&w:wallWbs)wallCells.insert({w.dx,w.dy});

    auto rotatedBlocks=[&](int cx,int cy,int k,std::vector<CampTemplate::Bl>&out){
        out.clear();
        for(auto&b:houseBlocks){
            int rx,ry;camp_rotate_cell(b.dx-hcx,b.dy-hcy,k,rx,ry);
            out.push_back({cx+rx,cy+ry,b.bz,b.type});
        }
    };
    auto rotatedWork=[&](const CampTemplate::Wb&w,int cx,int cy,int k,int replaceKind,CampTemplate::Wb&out)->bool{
        int c[2][2],cnt=0;
        camp_wb_cells(w.dx-hcx,w.dy-hcy,w.rot,w.kind,c,cnt);
        int mx=999999,my=999999;
        for(int i=0;i<cnt;i++){
            int rx,ry;camp_rotate_cell(c[i][0],c[i][1],k,rx,ry);
            mx=std::min(mx,rx);my=std::min(my,ry);
        }
        int kind=w.kind;
        if(kind==0){if(replaceKind==-1)return false;if(replaceKind>0)kind=replaceKind;}
        out={cx+mx,cy+my,w.bz,w.rot^(k&1),kind};
        return true;
    };
    auto workCells=[&](const CampTemplate::Wb&w,std::vector<std::pair<int,int>>&out){
        int c[2][2],cnt=0;camp_wb_cells(w.dx,w.dy,w.rot,w.kind,c,cnt);
        for(int i=0;i<cnt;i++)out.push_back({c[i][0],c[i][1]});
    };

    std::vector<CampTemplate::Bl> newBlocks;
    std::vector<CampTemplate::Wb> newWbs=wallWbs;
    std::set<std::pair<int,int>> occupied=wallCells;

    struct Side{int k,count;const char*name;};
    Side sides[4]={{2,2,"N"},{0,2,"S"},{1,1,"E"},{3,1,"W"}};
    int houseIndex=0;
    auto tryPlace=[&](int k,int cx,int cy,int replaceKind)->bool{
        std::vector<CampTemplate::Bl> rb;
        rotatedBlocks(cx,cy,k,rb);
        // footprint extents & interior/wall check
        for(auto&b:rb){
            if(b.dx<-43||b.dx>43||b.dy<-43||b.dy>43)return false;
            if(wallCells.count({b.dx,b.dy}))return false;
        }
        std::vector<CampTemplate::Wb> rw;
        for(auto&w:houseWbs){
            CampTemplate::Wb o;
            if(!rotatedWork(w,cx,cy,k,replaceKind,o))continue;
            std::vector<std::pair<int,int>> wc;workCells(o,wc);
            for(auto&p:wc){
                if(p.first<-43||p.first>43||p.second<-43||p.second>43)return false;
                if(wallCells.count(p))return false;
            }
            rw.push_back(o);
        }
        // The floor (z=0) and the beds/workbench (z=1) share cells inside the
        // same house, so only reject overlap against PREVIOUS houses / walls.
        for(auto&b:rb)if(occupied.count({b.dx,b.dy}))return false;
        for(auto&o:rw){std::vector<std::pair<int,int>> wc;workCells(o,wc);for(auto&p:wc)if(occupied.count(p))return false;}
        // commit
        for(auto&b:rb){newBlocks.push_back(b);occupied.insert({b.dx,b.dy});}
        for(auto&o:rw){newWbs.push_back(o);std::vector<std::pair<int,int>> wc;workCells(o,wc);for(auto&p:wc)occupied.insert(p);}
        return true;
    };

    for(auto&sd:sides){
        // rotated block extents for this orientation
        int mnx=999999,mxx=-999999,mny=999999,mxy=-999999;
        std::vector<CampTemplate::Bl> tmp;
        rotatedBlocks(0,0,sd.k,tmp);
        for(auto&b:tmp){mnx=std::min(mnx,b.dx);mxx=std::max(mxx,b.dx);mny=std::min(mny,b.dy);mxy=std::max(mxy,b.dy);}
        std::vector<int> cands;
        if(sd.k==2||sd.k==0)cands={-26,26,-14,14,0};// north/south: along x
        else cands={-24,24,0,12,-12};             // east/west: along y (avoid gates)
        int placed=0;
        for(int pos:cands){
            if(placed>=sd.count)break;
            int cx,cy;
            if(sd.k==2){cx=pos;cy=43-mxy;}          // north wall
            else if(sd.k==0){cx=pos;cy=-43-mny;}    // south wall
            else if(sd.k==1){cx=43-mxx;cy=pos;}     // east wall
            else {cx=-43-mnx;cy=pos;}               // west wall
            int replaceKind=0;
            if(houseIndex==0)replaceKind=1;         // artisan table
            else if(houseIndex==1)replaceKind=2;    // brewer table
            else replaceKind=-1;                    // no workbench, just beds
            if(tryPlace(sd.k,cx,cy,replaceKind)){
                (void)sd.name;placed++;houseIndex++;
            }
        }
    }
    // Only replace the raw single house if we managed to place all 6 houses.
    if(std::getenv("BP_TRACE"))fprintf(stderr,"CAMP EXPAND beds=%d wb0=%d blocks=%zu placed=%d\n",nbed,nwb0,t.blocks.size(),houseIndex);
    if(houseIndex>=6){
        t.blocks.swap(newBlocks);
        t.wbs.swap(newWbs);
    }
}

void house_rotate_cell(int x,int y,int rot,int&rx,int&ry){
    switch(rot&3){
        case 0: rx=x; ry=y; break;
        case 1: rx=7-y; ry=x; break;
        case 2: rx=7-x; ry=7-y; break;
        default: rx=y; ry=7-x; break;
    }
}
void house_door_dir(int rot,int&nx,int&ny){
    switch(rot&3){
        case 0: nx=0; ny=1; break;
        case 1: nx=-1; ny=0; break;
        case 2: nx=0; ny=-1; break;
        default: nx=1; ny=0; break;
    }
}
static bool extract_house_prefab(const CampTemplate&t,HousePrefab&out){
    out=HousePrefab();
    std::map<std::tuple<int,int,int>,int> idx;
    for(int i=0;i<(int)t.blocks.size();i++)idx[{t.blocks[i].dx,t.blocks[i].dy,t.blocks[i].bz}]=i;
    std::vector<int> vis(t.blocks.size(),0);
    for(int i=0;i<(int)t.blocks.size();i++){
        if(vis[i])continue;
        std::vector<int> comp;std::queue<int> q;q.push(i);vis[i]=1;
        while(!q.empty()){
            int u=q.front();q.pop();comp.push_back(u);auto&b=t.blocks[u];
            for(int dx=-1;dx<=1;dx++)for(int dy=-1;dy<=1;dy++)for(int dz=-1;dz<=1;dz++){
                if(std::abs(dx)+std::abs(dy)+std::abs(dz)!=1)continue;
                auto it=idx.find({b.dx+dx,b.dy+dy,b.bz+dz});
                if(it!=idx.end()&&!vis[it->second]){vis[it->second]=1;q.push(it->second);}
            }
        }
        if(comp.size()<100)continue;
        int x0=999999,x1=-999999,y0=999999,y1=-999999;
        for(int u:comp){auto&b=t.blocks[u];if(b.bz==0){x0=std::min(x0,b.dx);x1=std::max(x1,b.dx);y0=std::min(y0,b.dy);y1=std::max(y1,b.dy);}}
        if(x1-x0!=7||y1-y0!=7)continue;
        int beds=0;
        std::vector<HousePrefab::Bed> pfbeds;
        for(auto&w:t.wbs)if(w.kind==9&&w.dx>=x0&&w.dx<=x1&&w.dy>=y0&&w.dy<=y1){
            beds++;pfbeds.push_back({w.dx-x0,w.dy-y0,w.bz,w.rot});
        }
        if(beds!=2)continue;
        bool furniture=false;
        for(auto&w:t.wbs){
            if(w.kind!=0&&w.kind!=1&&w.kind!=2)continue;
            int c[2][2],cnt=0;camp_wb_cells(w.dx,w.dy,w.rot,w.kind,c,cnt);
            for(int ci=0;ci<cnt;ci++)if(c[ci][0]>=x0&&c[ci][0]<=x1&&c[ci][1]>=y0&&c[ci][1]<=y1)furniture=true;
        }
        if(furniture)continue;
        // Canonical orientation: door gap on the +Y edge at local x=4.
        if(idx.count({x0+4,y1,1}))continue;
        for(int u:comp){auto&b=t.blocks[u];out.blocks.push_back({b.dx-x0,b.dy-y0,b.bz,b.type});}
        std::sort(out.blocks.begin(),out.blocks.end(),[](const HousePrefab::Block&a,const HousePrefab::Block&b){
            if(a.bz!=b.bz)return a.bz<b.bz;
            if(a.dy!=b.dy)return a.dy<b.dy;
            return a.dx<b.dx;
        });
        out.beds=pfbeds;
        std::sort(out.beds.begin(),out.beds.end(),[](const HousePrefab::Bed&a,const HousePrefab::Bed&b){
            if(a.dy!=b.dy)return a.dy<b.dy;return a.dx<b.dx;
        });
        out.door_dx=4;out.door_dy=7;out.valid=true;
        return true;
    }
    return false;
}
const HousePrefab& camp_house_prefab(){
    static HousePrefab pf;static bool tried=false;
    if(!tried){tried=true;CampTemplate t;if(t.load(camp_template_path()))extract_house_prefab(t,pf);}
    return pf;
}
