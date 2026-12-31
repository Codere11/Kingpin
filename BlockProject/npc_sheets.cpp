// Generates the European faction NPC sprite sheets (same layout as
// npc_sheet.bmp: 32x32 frames, 8 directions x 4 variants across, 4 rows:
// 0 idle/walk, 1 hurt, 2 sleeping, 3 warrior) and big preview images.
//   g++ -O2 npc_sheets.cpp -o npc_sheets && ./npc_sheets
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>
#include <string>
#include <algorithm>
#include <cmath>

struct C { uint8_t r,g,b,a; };
static C M(C c,float f){return {(uint8_t)std::min(255.0f,c.r*f),(uint8_t)std::min(255.0f,c.g*f),(uint8_t)std::min(255.0f,c.b*f),c.a};}
static C mix(C a,C b,float t){return {(uint8_t)(a.r+(b.r-a.r)*t),(uint8_t)(a.g+(b.g-a.g)*t),(uint8_t)(a.b+(b.b-a.b)*t),(uint8_t)(a.a+(b.a-a.a)*t)};}
static C rgba(int r,int g,int b,int a=255){return {(uint8_t)r,(uint8_t)g,(uint8_t)b,(uint8_t)a};}

struct Pal { C coat, accent, hat, skin, hair, boot, trouser; };

static const int FW=32,FH=32,DIRS=8,VAR=4,ROWS=4;
static const int SW=FW*DIRS*VAR, SH=FH*ROWS;

static void writeBMP(const std::string&path,int W,int H,const std::vector<C>&px){
    FILE*f=fopen(path.c_str(),"wb");if(!f){printf("cannot write %s\n",path.c_str());return;}
    int datasize=W*H*4,filesize=54+124+datasize;
    uint8_t hd[54+124]={0};
    auto put32=[&](int o,uint32_t v){hd[o]=(uint8_t)v;hd[o+1]=(uint8_t)(v>>8);hd[o+2]=(uint8_t)(v>>16);hd[o+3]=(uint8_t)(v>>24);};
    hd[0]='B';hd[1]='M';put32(2,filesize);put32(10,54+124);put32(14,124);put32(18,W);put32(22,H);
    hd[26]=1;hd[28]=32;put32(30,3);                     // BI_BITFIELDS
    put32(54,0x00ff0000u);put32(58,0x0000ff00u);put32(62,0x000000ffu);put32(66,0xff000000u);
    fwrite(hd,1,54+124,f);
    std::vector<uint8_t> row((size_t)W*4);
    for(int y=H-1;y>=0;y--){
        for(int x=0;x<W;x++){const C&c=px[(size_t)y*W+x];row[x*4]=c.b;row[x*4+1]=c.g;row[x*4+2]=c.r;row[x*4+3]=c.a;}
        fwrite(row.data(),1,row.size(),f);
    }
    fclose(f);
}

static void drawFront(std::vector<C>&b,const Pal&p,bool back,bool warrior){
    auto P=[&](int x,int y,C c){if(x>=0&&x<32&&y>=0&&y<32)b[y*32+x]=c;};
    for(int x=8;x<=23;x++){P(x,29,rgba(0,0,0,70));P(x,30,rgba(0,0,0,40));}
    for(int y=21;y<=27;y++){for(int x=12;x<=15;x++)P(x,y,p.trouser);for(int x=16;x<=19;x++)P(x,y,M(p.trouser,0.85f));}
    for(int y=27;y<=28;y++){for(int x=11;x<=15;x++)P(x,y,p.boot);for(int x=16;x<=20;x++)P(x,y,p.boot);}
    for(int y=12;y<=21;y++)for(int x=11;x<=20;x++)P(x,y,y>19?M(p.coat,0.8f):p.coat);
    for(int x=11;x<=20;x++)P(x,19,p.accent);
    if(!back){for(int y=13;y<=18;y+=2){P(15,y,p.accent);P(16,y,p.accent);}}
    else{for(int y=12;y<=19;y+=2)P(15,y,M(p.coat,0.75f));}
    for(int y=12;y<=19;y++){P(9,y,p.coat);P(10,y,p.coat);P(21,y,p.coat);P(22,y,p.coat);}
    P(9,20,p.accent);P(10,20,p.accent);P(21,20,p.accent);P(22,20,p.accent);
    P(9,21,p.skin);P(10,21,p.skin);P(21,21,p.skin);P(22,21,p.skin);
    for(int y=7;y<=12;y++)for(int x=13;x<=18;x++)P(x,y,p.skin);
    if(back){for(int y=7;y<=11;y++)for(int x=13;x<=18;x++)P(x,y,p.hair);}
    else{
        P(14,9,rgba(40,30,24));P(17,9,rgba(40,30,24));
        P(15,11,M(p.skin,0.78f));P(16,11,M(p.skin,0.78f));
        for(int y=7;y<=8;y++){P(13,y,p.hair);P(14,y,p.hair);P(17,y,p.hair);P(18,y,p.hair);}
    }
    for(int x=10;x<=21;x++)P(x,5,p.hat);
    for(int y=2;y<=4;y++)for(int x=12;x<=19;x++)P(x,y,p.hat);
    for(int x=12;x<=19;x++)P(x,4,p.accent);
    if(warrior){ // musket held at the right side
        for(int y=12;y<=27;y++){P(23,y,rgba(92,62,36));P(24,y,rgba(74,50,30));}
        for(int y=4;y<=12;y++)P(23,y,rgba(122,122,130));
        P(23,3,rgba(210,210,220));
    }
}
static void drawSide(std::vector<C>&b,const Pal&p,bool warrior){
    auto P=[&](int x,int y,C c){if(x>=0&&x<32&&y>=0&&y<32)b[y*32+x]=c;};
    for(int x=8;x<=23;x++){P(x,29,rgba(0,0,0,70));P(x,30,rgba(0,0,0,40));}
    for(int y=21;y<=27;y++){for(int x=14;x<=16;x++)P(x,y,p.trouser);for(int x=17;x<=18;x++)P(x,y,M(p.trouser,0.82f));}
    for(int y=27;y<=28;y++)for(int x=13;x<=18;x++)P(x,y,p.boot);
    for(int x=18;x<=19;x++)P(x,28,p.boot);
    for(int y=12;y<=21;y++)for(int x=12;x<=18;x++)P(x,y,y>19?M(p.coat,0.8f):p.coat);
    for(int x=12;x<=18;x++)P(x,19,p.accent);
    for(int y=13;y<=19;y++){P(15,y,p.coat);P(16,y,p.coat);}
    P(15,20,p.accent);P(16,20,p.accent);P(15,21,p.skin);P(16,21,p.skin);
    for(int y=6;y<=12;y++)for(int x=14;x<=19;x++)P(x,y,p.skin);
    for(int y=6;y<=10;y++)for(int x=13;x<=14;x++)P(x,y,p.hair);
    P(18,9,rgba(40,30,24));
    for(int x=11;x<=21;x++)P(x,5,p.hat);
    for(int y=2;y<=4;y++)for(int x=14;x<=19;x++)P(x,y,p.hat);
    for(int x=14;x<=19;x++)P(x,4,p.accent);
    if(warrior){
        for(int y=13;y<=27;y++){P(20,y,rgba(92,62,36));P(21,y,rgba(74,50,30));}
        for(int y=4;y<=13;y++)P(20,y,rgba(122,122,130));
        P(20,3,rgba(210,210,220));
    }
}
static void drawSleep(std::vector<C>&b,const Pal&p){
    auto P=[&](int x,int y,C c){if(x>=0&&x<32&&y>=0&&y<32)b[y*32+x]=c;};
    for(int x=6;x<=29;x++)P(x,29,rgba(0,0,0,60));
    for(int y=21;y<=26;y++)for(int x=4;x<=10;x++)P(x,y,p.skin);          // head
    for(int x=3;x<=10;x++)P(x,20,p.hair);for(int x=3;x<=9;x++)P(x,21,p.hair);
    for(int y=20;y<=26;y++)for(int x=11;x<=21;x++)P(x,y,p.coat);        // coat/body
    for(int x=11;x<=21;x++)P(x,20,p.accent);
    for(int y=21;y<=25;y++)for(int x=22;x<=28;x++)P(x,y,p.trouser);     // legs
    for(int y=21;y<=26;y++)for(int x=28;x<=30;x++)P(x,y,p.boot);
    P(6,23,rgba(60,44,34));P(7,23,rgba(60,44,34));                       // closed eye
}
static void mirrorBuf(std::vector<C>&b){
    for(int y=0;y<32;y++)for(int x=0;x<16;x++)std::swap(b[y*32+x],b[y*32+31-x]);
}

struct FactionDef { const char*id; Pal pal; };
static Pal makePal(C coat,C accent,C hat,C skin,C hair,C trouser){
    return Pal{coat,accent,hat,skin,hair,rgba(52,38,26),trouser};
}
int main(){
    std::vector<FactionDef> facs={
        {"mingland", makePal(rgba(170,34,30),rgba(236,228,208),rgba(36,30,28),rgba(226,180,142),rgba(70,48,30),rgba(226,218,198))},
        {"cance",    makePal(rgba(40,66,156),rgba(236,228,208),rgba(34,30,34),rgba(226,180,142),rgba(96,70,44),rgba(226,218,198))},
        {"krain",    makePal(rgba(206,158,34),rgba(176,44,36),rgba(40,32,26),rgba(214,166,128),rgba(54,38,28),rgba(206,196,172))},
        {"tortugal", makePal(rgba(40,120,62),rgba(236,228,208),rgba(34,30,28),rgba(220,172,132),rgba(64,44,30),rgba(226,218,198))},
    };
    for(auto&fd:facs){
        std::vector<C> sheet((size_t)SW*SH,{0,0,0,0});
        for(int v=0;v<VAR;v++){
            Pal p=fd.pal;
            if(v==1){p.hair=rgba(110,78,44);p.skin=rgba(232,190,154);}
            if(v==2){p.skin=rgba(176,126,92);p.hair=rgba(36,28,22);}
            if(v==3){p.trouser=rgba(58,54,60);p.hair=rgba(140,132,120);}
            for(int dir=0;dir<DIRS;dir++){
                for(int row=0;row<ROWS;row++){
                    std::vector<C> buf(32*32,{0,0,0,0});
                    bool hurt=(row==1);
                    if(row==2)drawSleep(buf,p);
                    else{
                        bool warrior=(row==3);
                        if(dir==6)drawFront(buf,p,false,warrior);
                        else if(dir==2)drawFront(buf,p,true,warrior);
                        else if(dir==0)drawSide(buf,p,warrior);
                        else if(dir==4){drawSide(buf,p,warrior);mirrorBuf(buf);}
                        else if(dir==7){drawFront(buf,p,false,warrior);
                            for(int y=2;y<=12;y++){ // head/hat sheared one pixel right
                                for(int x=31;x>=1;x--)buf[y*32+x]=buf[y*32+x-1];
                                buf[y*32]=buf[y*32+1];
                            }
                        }
                        else if(dir==5){drawFront(buf,p,false,warrior);
                            for(int y=2;y<=12;y++){for(int x=0;x<31;x++)buf[y*32+x]=buf[y*32+x+1];buf[y*32+31]=buf[y*32+30];}
                        }
                        else if(dir==1)drawFront(buf,p,true,warrior);
                        else {drawFront(buf,p,true,warrior);mirrorBuf(buf);}
                        if(hurt)for(auto&c:buf)if(c.a>0)c=mix(c,rgba(200,40,30,255),0.45f);
                    }
                    int ox=(v*DIRS+dir)*FW,oy=row*FH;
                    for(int y=0;y<32;y++)for(int x=0;x<32;x++)sheet[(size_t)(oy+y)*SW+ox+x]=buf[y*32+x];
                }
            }
        }
        writeBMP(std::string("npc_sheet_")+fd.id+".bmp",SW,SH,sheet);
        // preview: variant 0, all 8 directions, idle (row 0) and warrior (row 3), x5
        int PW=FW*DIRS,P1=FW*DIRS,P2=FH,PREV_H=P1?FH*2:FH;
        (void)P2;(void)PREV_H;
        int outW=FW*DIRS*5,outH=FH*2*5;
        std::vector<C> preview((size_t)outW*outH,{26,24,22,255});
        for(int r=0;r<2;r++)for(int d=0;d<DIRS;d++)for(int y=0;y<32;y++)for(int x=0;x<32;x++){
            const C&c=sheet[(size_t)((r==0?0:3)*FH+y)*SW+(d*FW+x)];
            for(int sy=0;sy<5;sy++)for(int sx=0;sx<5;sx++){
                int px=(d*32+x)*5+sx,py=(r*32+y)*5+sy;
                preview[(size_t)py*outW+px]=c.a>0?c:preview[(size_t)py*outW+px];
            }
        }
        writeBMP(std::string("npc_preview_")+fd.id+".bmp",outW,outH,preview);
        printf("wrote npc_sheet_%s.bmp and npc_preview_%s.bmp\n",fd.id,fd.id);
    }
    return 0;
}
