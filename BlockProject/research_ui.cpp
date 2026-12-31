#include "research_ui.hpp"
#include <string>
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdio>

void draw5(SDL_Renderer*,const std::string&,int,int,int,Uint8,Uint8,Uint8);

// ---- layout ---------------------------------------------------------------
// One tidy tree: leaves spread left to right (pitch 500), each parent centred
// over its children; tier = depth from the root (row pitch 274).
static const int CW=440, CH=124, LEAF_PITCH=500, ROW_PITCH=274;
struct Layout { int cx[ResearchSystem::N]; int x[ResearchSystem::N]; int y[ResearchSystem::N]; int leafCount; };
static Layout compute_layout(const ResearchSystem&rs){
    Layout L{};
    int n=ResearchSystem::N;
    std::vector<int> kids[ResearchSystem::N];
    for(int i=0;i<n;i++){int p=rs.card(i).parent;if(p>=0&&p<n)kids[p].push_back(i);}
    int leaf=0;
    struct Rec{
        const std::vector<int>*kids; Layout*L; int*leaf;
        void go(int i)const{
            if(kids[i].empty()){L->cx[i]=*leaf*LEAF_PITCH+220;(*leaf)++;}
            else{
                for(int c:kids[i])go(c);
                L->cx[i]=(L->cx[kids[i].front()]+L->cx[kids[i].back()])/2;
            }
        }
    };
    Rec r{kids,&L,&leaf};
    r.go(0);
    for(int i=0;i<n;i++){
        L.x[i]=L.cx[i]-CW/2;
        L.y[i]=rs.card(i).tier*ROW_PITCH;
    }
    L.leafCount=leaf;
    return L;
}
void research_card_rects(SDL_Rect out[ResearchSystem::N]){
    static Layout L; static bool init=false;
    if(!init){
        ResearchSystem tmp; L=compute_layout(tmp); init=true;
    }
    for(int i=0;i<ResearchSystem::N;i++)out[i]=SDL_Rect{L.x[i],L.y[i],CW,CH};
}
static float clamp_zoom(float z){return std::clamp(z,0.45f,3.0f);}
void research_world_to_screen(const ResearchUi&ui,int W,int H,float wx,float wy,float&sx,float&sy){
    float z=clamp_zoom(ui.zoom);
    sx=(wx-ui.cam_x)*z+(float)W*0.5f;
    sy=(wy-ui.cam_y)*z+(float)H*0.5f;
}
bool research_screen_to_world(const ResearchUi&ui,int W,int H,int sx,int sy,float&wx,float&wy){
    float z=clamp_zoom(ui.zoom);
    wx=((float)sx-(float)W*0.5f)/z+ui.cam_x;
    wy=((float)sy-(float)H*0.5f)/z+ui.cam_y;
    return true;
}
SDL_Rect research_button_rect(int W,int H){return SDL_Rect{W/2-100,H-92,200,50};}
SDL_Rect research_fund_rect(int W,int H){return SDL_Rect{W/2-330,H-92,210,50};}

// ---- drawing helpers -------------------------------------------------------
static void circle(SDL_Renderer*r,int cx,int cy,int rad){
    for(int dy=-rad;dy<=rad;dy++){
        int dx=(int)std::sqrt((double)(rad*rad-dy*dy));
        SDL_RenderDrawLine(r,cx-dx,cy+dy,cx+dx,cy+dy);
    }
}
static int text_w(const std::string&s,int sc){return (int)s.size()*6*sc;}
static std::vector<std::string> wrap_text(const std::string&s,int maxc){
    std::vector<std::string> out;std::string cur;
    size_t i=0;
    while(i<s.size()){
        while(i<s.size()&&s[i]==' ')i++;
        size_t j=i;while(j<s.size()&&s[j]!=' ')j++;
        if(j==i)break;
        std::string w=s.substr(i,j-i);i=j;
        if(cur.empty())cur=w;
        else if((int)(cur.size()+1+w.size())<=maxc){cur+=' ';cur+=w;}
        else{out.push_back(cur);cur=w;}
        while((int)cur.size()>maxc){out.push_back(cur.substr(0,maxc));cur=cur.substr(maxc);}
    }
    if(!cur.empty())out.push_back(cur);
    return out;
}
static void thick_line(SDL_Renderer*r,float x0,float y0,float x1,float y1,int th){
    int ix0=(int)std::lroundf(x0),iy0=(int)std::lroundf(y0),ix1=(int)std::lroundf(x1),iy1=(int)std::lroundf(y1);
    if(std::abs(ix1-ix0)>=std::abs(iy1-iy0)){
        SDL_Rect q{std::min(ix0,ix1),iy0-th/2,std::abs(ix1-ix0)+1,th};
        SDL_RenderFillRect(r,&q);
    }else{
        SDL_Rect q{ix0-th/2,std::min(iy0,iy1),th,std::abs(iy1-iy0)+1};
        SDL_RenderFillRect(r,&q);
    }
}
static void border(SDL_Renderer*r,const SDL_Rect&q,int th,int cr,int cg,int cb){
    SDL_SetRenderDrawColor(r,cr,cg,cb,255);
    SDL_Rect t{q.x,q.y,q.w,th};SDL_RenderFillRect(r,&t);
    SDL_Rect b{q.x,q.y+q.h-th,q.w,th};SDL_RenderFillRect(r,&b);
    SDL_Rect l{q.x,q.y,th,q.h};SDL_RenderFillRect(r,&l);
    SDL_Rect rr{q.x+q.w-th,q.y,th,q.h};SDL_RenderFillRect(r,&rr);
}

void research_fit_view(ResearchUi&ui,int W,int H){
    static Layout L; static bool init=false;
    if(!init){ResearchSystem tmp;L=compute_layout(tmp);init=true;}
    int minx=L.x[0],maxx=L.x[0]+CW,miny=L.y[0],maxy=L.y[0]+CH;
    for(int i=1;i<ResearchSystem::N;i++){
        minx=std::min(minx,L.x[i]);maxx=std::max(maxx,L.x[i]+CW);
        miny=std::min(miny,L.y[i]);maxy=std::max(maxy,L.y[i]+CH);
    }
    float zx=(float)(W-60)/(float)(maxx-minx);
    float zy=(float)(H-110)/(float)(maxy-miny);
    ui.zoom=std::clamp(std::min(zx,zy),0.45f,3.0f);
    ui.cam_x=(minx+maxx)*0.5f;
    ui.cam_y=(miny+maxy)*0.5f - 30.0f/ui.zoom;
}
void draw_research_ui(SDL_Renderer*ren,int W,int H,const ResearchSystem&rs,const ResearchUi&ui,
                      int coins,int researchers,float skillSum,int mx,int my,int hover_btn){
    (void)skillSum;
    static Layout L; static bool init=false;
    if(!init){L=compute_layout(rs);init=true;}
    float z=clamp_zoom(ui.zoom);
    int s1=std::max(1,(int)std::lround(z));
    int s2=std::max(1,(int)std::lround(2.0f*z));

    SDL_SetRenderDrawColor(ren,16,16,20,255);
    SDL_Rect full{0,0,W,H};SDL_RenderFillRect(ren,&full);

    // title only -- already-researched techs are not shown at all
    {
        std::string t="RESEARCH";
        draw5(ren,t,W/2-text_w(t,4)/2,8,4,238,224,190);
    }

    // connectors
    std::vector<int> kids[ResearchSystem::N];
    for(int i=0;i<ResearchSystem::N;i++){int p=rs.card(i).parent;if(p>=0&&p<ResearchSystem::N)kids[p].push_back(i);}
    auto branch_colour=[&](int idx,int&cr,int&cg,int&cb){
        int cur=idx;
        while(rs.card(cur).parent>0)cur=rs.card(cur).parent; // stop at tier-1 ancestor
        int top=cur;
        if(top==1){cr=120;cg=190;cb=110;}       // BIGGER HOES  -> farming (green)
        else if(top==4){cr=220;cg=180;cb=90;}  // ARTISAN TRAINING -> artisans (gold)
        else if(top==13){cr=230;cg=150;cb=80;} // TAVERN -> brewers (amber)
        else if(top==17){cr=220;cg=110;cb=100;}// ARMY TRAINING -> warfare (red)
        else if(top==25){cr=110;cg=190;cb=170;}// MEDICINE -> health (teal)
        else {cr=180;cg=140;cb=220;}            // root links
    };
    int th=std::max(1,(int)std::lround(4.0f*z));
    for(int p=0;p<ResearchSystem::N;p++){
        if(kids[p].empty())continue;
        int cr,cg,cb;branch_colour(kids[p][0],cr,cg,cb);
        float pcx=L.cx[p],pb=L.y[p]+CH;
        float sx,sy;research_world_to_screen(ui,W,H,pcx,pb,sx,sy);
        float busY=(float)(L.y[p]+CH+75);
        SDL_SetRenderDrawColor(ren,cr,cg,cb,255);
        if(kids[p].size()==1&&L.cx[kids[p][0]]==(int)pcx){
            float ex,ey;research_world_to_screen(ui,W,H,(float)L.cx[kids[p][0]],(float)L.y[kids[p][0]],ex,ey);
            thick_line(ren,sx,sy,ex,ey,th);
            circle(ren,(int)std::lroundf(ex),(int)std::lroundf(ey),std::max(2,(int)std::lroundf(5*z)));
        }else{
            float bx,by;research_world_to_screen(ui,W,H,pcx,busY,bx,by);
            thick_line(ren,sx,sy,bx,by,th);
            int mn=L.cx[kids[p].front()],mxv=L.cx[kids[p].back()];
            float ax,ay,cx2,cy2;
            research_world_to_screen(ui,W,H,(float)mn,busY,ax,ay);
            research_world_to_screen(ui,W,H,(float)mxv,busY,cx2,cy2);
            thick_line(ren,ax,ay,cx2,cy2,th);
            for(int c:kids[p]){
                float cx3,cy3;research_world_to_screen(ui,W,H,(float)L.cx[c],busY,cx3,cy3);
                float ex,ey;research_world_to_screen(ui,W,H,(float)L.cx[c],(float)L.y[c],ex,ey);
                thick_line(ren,cx3,cy3,ex,ey,th);
                circle(ren,(int)std::lroundf(ex),(int)std::lroundf(ey),std::max(2,(int)std::lroundf(5*z)));
            }
        }
        circle(ren,(int)std::lroundf(sx),(int)std::lroundf(sy),std::max(1,(int)std::lroundf(4*z)));
    }

    // cards
    for(int i=0;i<ResearchSystem::N;i++){
        const ResearchCard&card=rs.card(i);
        float x0f,y0f,x1f,y1f;
        research_world_to_screen(ui,W,H,(float)L.x[i],(float)L.y[i],x0f,y0f);
        research_world_to_screen(ui,W,H,(float)(L.x[i]+CW),(float)(L.y[i]+CH),x1f,y1f);
        SDL_Rect rc{(int)std::lroundf(x0f),(int)std::lroundf(y0f),
                    std::max(4,(int)std::lroundf(x1f-x0f)),std::max(4,(int)std::lroundf(y1f-y0f))};
        if(rc.x>W||rc.y>H||rc.x+rc.w<0||rc.y+rc.h<0)continue;
        int x=rc.x,y=rc.y,w=rc.w,h=rc.h;
        int st=rs.state(i);
        Uint8 br=34,bg=34,bb=40;
        if(st==3){br=24;bg=62;bb=42;}
        else if(st==0){br=26;bg=26;bb=30;}
        if(i==ui.selected){br=30;bg=52;bb=96;}
        SDL_SetRenderDrawColor(ren,br,bg,bb,255);SDL_RenderFillRect(ren,&rc);
        if(i==ui.selected)border(ren,rc,std::max(1,(int)std::lroundf(2*z)),200,170,90);
        else border(ren,rc,std::max(1,(int)std::lroundf(2*z)),90,90,100);

        SDL_RenderSetClipRect(ren,&rc);
        // Sequential text flow: every element gets its own band; an element
        // that cannot fit the card width is shortened or skipped, never drawn
        // on top of another.
        int padx=std::max(2,(int)std::lroundf(w*0.045f));
        int pady=std::max(2,(int)std::lroundf(h*0.10f));
        int maxw=w-2*padx;
        int ty=y+pady;
        std::string nm=card.name?card.name:"";
        int nsc=s2;
        while(nsc>1&&text_w(nm,nsc)>maxw)nsc--;
        if(text_w(nm,nsc)<=maxw){draw5(ren,nm,x+padx,ty,nsc,226,214,190);ty+=7*nsc+4;}
        int coinS=std::max(4,(int)std::lroundf(12.0f*z));
        if(ty+7*s2<=y+h-pady){
            SDL_Rect coin{x+padx,ty+(7*s2-coinS)/2,coinS,coinS};
            SDL_SetRenderDrawColor(ren,232,200,118,255);SDL_RenderFillRect(ren,&coin);
            std::string cost=std::to_string(card.cost);
            draw5(ren,cost,x+padx+coinS+3,ty,s2,232,200,118);
            int cx2=x+padx+coinS+3+text_w(cost,s2);
            std::string pts=std::to_string((int)card.points)+" PTS";
            if(cx2+6+text_w(pts,s1)<=x+w-padx)draw5(ren,pts,cx2+6,ty+2,s1,150,150,160);
            ty+=7*s2+4;
        }
        {
            std::string status;Uint8 sr=150,sg=146,sb=134;
            if(st==3){status="DONE";sr=150;sg=224;sb=150;}
            else if(st==0){status=std::string("REQUIRES ")+(card.parent>=0?rs.card(card.parent).name:"");sr=120;sg=120;sb=128;}
            else if(st==2){int pp=(i==rs.active)?(int)rs.pts:0;status="RESEARCHING "+std::to_string(pp)+"/"+std::to_string((int)card.points);sr=232;sg=200;sb=118;}
            else {status="LOCKED";sr=150;sg=146;sb=134;}
            if(text_w(status,s1)<=maxw&&ty+7*s1<=y+h-pady){draw5(ren,status,x+padx,ty,s1,sr,sg,sb);ty+=7*s1+3;}
        }
        if(st==2&&card.points>0.0f){
            float f=std::clamp(rs.pts/card.points,0.0f,1.0f);
            int bh=std::max(2,(int)std::lroundf(5*z));
            SDL_Rect bar{x+padx,y+h-pady-bh,maxw,bh};
            if(bar.y>=ty){SDL_SetRenderDrawColor(ren,18,18,20,255);SDL_RenderFillRect(ren,&bar);
                SDL_Rect fill{bar.x,bar.y,(int)(bar.w*f),bar.h};
                SDL_SetRenderDrawColor(ren,150,196,96,255);SDL_RenderFillRect(ren,&fill);}
        }else{
            int maxc=std::max(4,maxw/(6*s1));
            auto lines=wrap_text(card.desc?card.desc:"",maxc);
            for(auto &ln:lines){
                if(ty+7*s1>y+h-pady)break;
                draw5(ren,ln,x+padx,ty,s1,196,188,172);
                ty+=7*s1+3;
            }
        }
        SDL_RenderSetClipRect(ren,nullptr);
    }

    // selected locked card: buttons + info line
    if(ui.selected>=0&&rs.state(ui.selected)==1){
        SDL_Rect btn=research_button_rect(W,H),fund=research_fund_rect(W,H);
        auto draw_btn=[&](const SDL_Rect&r,const std::string&label,bool hovered){
            SDL_SetRenderDrawColor(ren,hovered?58:44,hovered?104:46,hovered?62:52,255);
            SDL_RenderFillRect(ren,&r);
            border(ren,r,2,hovered?200:90,hovered?170:90,hovered?90:100);
            draw5(ren,label,r.x+(r.w-text_w(label,2))/2,r.y+(r.h-14)/2,2,238,224,190);
        };
        draw_btn(btn,"RESEARCH",hover_btn==1);
        draw_btn(fund,"FUND RESEARCHER",hover_btn==2);
        char buf[128];
        if(researchers>0)std::snprintf(buf,sizeof(buf),"RESEARCHER COINS %d / NEEDS %d",coins,rs.card(ui.selected).cost);
        else std::snprintf(buf,sizeof(buf),"NO RESEARCHER ASSIGNED TO A BENCH");
        std::string info=buf;
        draw5(ren,info,W/2-text_w(info,1)/2,H-126,1,researchers>0?196:210,researchers>0?226:120,researchers>0?168:100);
    }
    draw5(ren,"WASD PAN  WHEEL ZOOM  E / ESC CLOSE",20,H-26,1,150,146,134);
}
