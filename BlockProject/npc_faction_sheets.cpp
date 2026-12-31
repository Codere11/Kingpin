// Recolours the NATIVE npc_sheet.bmp into the four European faction sheets:
// same faces, same bodies, but the feather is replaced by a hat and the
// clothes take the faction colour.  Also writes big preview images.
//   g++ -O2 npc_faction_sheets.cpp -o npc_faction_sheets && ./npc_faction_sheets
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>
#include <string>
#include <algorithm>
#include <map>
struct C { uint8_t r,g,b,a; };
static bool isRed(const C&c){return c.a>24&&c.r>140&&c.g<110&&c.b<110;}
static bool isFeatherWhite(const C&c){return c.a>24&&c.r>=236&&c.r<=243&&c.g>=236&&c.g<=243&&c.b>=240&&c.b<=247;}
static bool isSkin(const C&c){return c.a>24&&c.r==216&&c.g==172&&c.b==132;}
static bool isSkinShade(const C&c){return c.a>24&&c.r==150&&c.g==112&&c.b==82;}
static bool isMouth(const C&c){return c.a>24&&c.r==182&&c.g==144&&c.b==110;}
static bool isBelt(const C&c){return c.a>24&&c.r==128&&c.g==82&&c.b==66;}
static C mixc(C a,C b,float t){return {(uint8_t)(a.r+(b.r-a.r)*t),(uint8_t)(a.g+(b.g-a.g)*t),(uint8_t)(a.b+(b.b-a.b)*t),(uint8_t)(a.a+(b.a-a.a)*t)};}
static C mul(C c,float f){return {(uint8_t)std::min(255.0f,c.r*f),(uint8_t)std::min(255.0f,c.g*f),(uint8_t)std::min(255.0f,c.b*f),c.a};}

static std::vector<unsigned char> sheet; static int W=1024,H=128;

static void writeBMP(const std::string&path,int w,int h,const std::vector<uint8_t>&rgba){
    FILE*f=fopen(path.c_str(),"wb");if(!f)return;
    int datasize=w*h*4,filesize=54+124+datasize;
    uint8_t hd[54+124]={0};
    auto put32=[&](int o,uint32_t v){hd[o]=(uint8_t)v;hd[o+1]=(uint8_t)(v>>8);hd[o+2]=(uint8_t)(v>>16);hd[o+3]=(uint8_t)(v>>24);};
    hd[0]='B';hd[1]='M';put32(2,filesize);put32(10,54+124);put32(14,124);put32(18,w);put32(22,h);
    hd[26]=1;hd[28]=32;put32(30,3);
    put32(54,0x00ff0000u);put32(58,0x0000ff00u);put32(62,0x000000ffu);put32(66,0xff000000u);
    fwrite(hd,1,54+124,f);
    std::vector<uint8_t> row((size_t)w*4);
    for(int y=h-1;y>=0;y--){
        for(int x=0;x<w;x++){const uint8_t*p=&rgba[((size_t)y*w+x)*4];row[x*4]=p[2];row[x*4+1]=p[1];row[x*4+2]=p[0];row[x*4+3]=p[3];}
        fwrite(row.data(),1,row.size(),f);
    }
    fclose(f);
}
int main(){
    FILE*f=fopen("npc_sheet.bmp","rb"); if(!f){printf("missing npc_sheet.bmp\n");return 1;}
    uint8_t hd[54]; if(fread(hd,1,54,f)!=54)return 1;
    W=hd[18]|hd[19]<<8|hd[20]<<16; H=hd[22]|hd[23]<<8|hd[24]<<16;
    int off=hd[10]|hd[11]<<8|hd[12]<<16; fseek(f,off,SEEK_SET);
    sheet.assign((size_t)W*H*4,0);
    for(int y=H-1;y>=0;y--){ if(fread(&sheet[(size_t)y*W*4],1,(size_t)W*4,f)!=(size_t)W*4){} }
    fclose(f);
    // The BMP stores B,G,R,A; keep the working buffer in R,G,B,A.
    for(size_t i=0;i+3<sheet.size();i+=4)std::swap(sheet[i],sheet[i+2]);
    printf("loaded npc_sheet %dx%d\n",W,H);
    struct Fac{const char*id; C coat, accent, hat; };
    std::vector<Fac> facs={
        {"mingland", {170,34,30,255}, {236,228,208,255}, {36,30,28,255}},
        {"cance",    {40,66,156,255}, {236,228,208,255}, {34,30,34,255}},
        {"krain",    {206,158,34,255},{176,44,36,255},   {40,32,26,255}},
        {"tortugal", {40,120,62,255}, {236,228,208,255}, {34,30,28,255}},
    };
    auto px=[&](std::vector<uint8_t>&img,int x,int y)->C{
        const uint8_t*p=&img[((size_t)y*W+x)*4]; return {p[0],p[1],p[2],p[3]};
    };
    auto setpx=[&](std::vector<uint8_t>&img,int x,int y,C c){
        if(x<0||y<0||x>=W||y>=H)return; uint8_t*p=&img[((size_t)y*W+x)*4];p[0]=c.r;p[1]=c.g;p[2]=c.b;p[3]=c.a;
    };
    for(auto&fc:facs){
        std::vector<uint8_t> img=sheet;
        for(int row=0;row<4;row++)for(int k=0;k<32;k++){
            int ox=k*32, oy=row*32;
            if(row==2)continue;   // sleeping frame: no hat/feather to swap
            // 1) head box from the skin pixels + mouth row
            int by0=99,faceTop=99,hx0=99,hx1=-1,my=-1;
            for(int y=0;y<32;y++)for(int x=0;x<32;x++){
                C c=px(img,ox+x,oy+y); if(c.a<24)continue;
                by0=std::min(by0,y);
                if(isSkin(c)){
                    faceTop=std::min(faceTop,y);
                    if(y<=faceTop+4){hx0=std::min(hx0,x);hx1=std::max(hx1,x);}
                }
                if(isMouth(c))my=std::max(my,y);
            }
            if(by0>90||hx1<0)continue;
            // bottom of the face/neck skin: everything below it is the coat.
            // The chin and neck stay skin, so there is NO beard (the old
            // conversion painted the chin in the coat colour, which looked
            // like a big red/blue/yellow/green beard).
            int faceBot=-1;
            for(int y=31;y>=0&&faceBot<0;y--)for(int x=0;x<32;x++){
                C c=px(img,ox+x,oy+y);
                if(c.a>24&&(isSkin(c)||isSkinShade(c))){faceBot=y;break;}
            }
            if(faceBot<0)faceBot=my;
            // 1b) warriors: copy the plain settler face over the war-painted
            //     one (aligned by the face top) so no paint is left
            if(row==3){
                int k0=(k%8);  // same direction in row 0 (variant 0)
                int f0=99,h0=99,h1=-1,m0=-1;
                for(int y=0;y<32;y++)for(int x=0;x<32;x++){
                    const unsigned char*q=&sheet[((size_t)(0*32+y)*W+(k0*32+x))*4];
                    C c{q[0],q[1],q[2],q[3]};
                    if(c.a<24)continue;
                    if(isSkin(c)){f0=std::min(f0,y);if(y<=f0+4){h0=std::min(h0,x);h1=std::max(h1,x);}}
                    if(isMouth(c))m0=std::max(m0,y);
                }
                if(f0<90&&m0>0&&h1>=0&&faceTop<90&&my>0){
                    int dy=faceTop-f0;
                    for(int y=f0;y<=m0;y++)for(int x=h0;x<=h1;x++){
                        const unsigned char*q=&sheet[((size_t)(0*32+y)*W+(k0*32+x))*4];
                        setpx(img,ox+x,oy+y+dy,C{q[0],q[1],q[2],q[3]});
                    }
                }
            }
            // 2) feather -> hair colour above the face (no transparent holes)
            C hair={30,20,14,255};
            for(int y=0;y<32;y++)for(int x=0;x<32;x++){
                C c=px(img,ox+x,oy+y);
                if(isRed(c)||isFeatherWhite(c)) setpx(img,ox+x,oy+y,hair);
            }
            // 3) hat on top of the head: tricorn for settlers, steel soldier's
            //    morion (crest + plume band) for the warrior row
            if(row==3){
                C steel{124,128,138,255}, steelD{84,88,96,255}, steelL{182,186,196,255};
                for(int y=by0;y<faceTop;y++)for(int x=hx0-3;x<=hx1+3;x++){
                    C col=steel;
                    if(y==faceTop-1)col=steelD;                        // brim
                    if(y==faceTop-2)col=fc.coat;                       // band
                    if(y<faceTop-2&&(x<hx0-2||x>hx1+2))continue;
                    int mid=(hx0+hx1)/2;
                    if(y<faceTop-2&&(x==mid||x==mid+1))col=steelL;     // crest ridge
                    setpx(img,ox+x,oy+y,col);
                }
            }else{
                for(int y=by0;y<faceTop;y++)for(int x=hx0-3;x<=hx1+3;x++){
                    C col=fc.hat;
                    if(y==faceTop-2)col=fc.accent;                 // hat band
                    if(y<faceTop-1&&(x<hx0||x>hx1))continue;       // crown narrower than brim
                    setpx(img,ox+x,oy+y,col);
                }
            }
            // 4) clothes in faction colour below the face (the coat + the
            //    native brown garment rows); the chin/neck above stays skin.
            if(faceBot>0){
                for(int y=faceBot+1;y<32;y++)for(int x=0;x<32;x++){
                    C c=px(img,ox+x,oy+y);
                    if(isSkin(c))setpx(img,ox+x,oy+y,fc.coat);
                    else if(isSkinShade(c))setpx(img,ox+x,oy+y,mul(fc.coat,0.72f));
                    else if(isBelt(c))setpx(img,ox+x,oy+y,fc.accent);
                    else if(c.a>24&&c.r==20&&c.g==36&&c.b==20)setpx(img,ox+x,oy+y,mul(fc.coat,0.62f));   // warrior tunic
                    else if(c.a>24&&c.r==38&&c.g==30&&c.b==26)setpx(img,ox+x,oy+y,mul(fc.coat,0.82f));   // warrior cloth dark
                    else if(c.a>24&&c.r==188&&c.g==40&&c.b==30)setpx(img,ox+x,oy+y,fc.coat);              // old warpaint -> coat
                    else if(c.a>24&&c.r==30&&c.g==20&&c.b==14)setpx(img,ox+x,oy+y,mul(fc.coat,0.60f));    // garment dark
                    else if(c.a>24&&c.r==52&&c.g==36&&c.b==24)setpx(img,ox+x,oy+y,fc.coat);               // garment main
                    else if(c.a>24&&c.r==120&&c.g==82&&c.b==46)setpx(img,ox+x,oy+y,fc.accent);            // garment trim
                }
            }
        }
        // 4 variants -> all identical for now (settlers look the same)
        for(int row=0;row<4;row++)for(int v=1;v<4;v++)for(int dir=0;dir<8;dir++)for(int y=0;y<32;y++)for(int x=0;x<32;x++){
            C c=px(img,dir*32+x,row*32+y);
            setpx(img,(v*8+dir)*32+x,row*32+y,c);
        }
        writeBMP(std::string("npc_sheet_")+fc.id+".bmp",W,H,img);
        // preview: variant 0, 8 dirs, idle + warrior rows, x5
        int outW=32*8*5,outH=32*2*5;
        std::vector<uint8_t> prev((size_t)outW*outH*4);
        for(size_t i=0;i<prev.size();i+=4){prev[i]=26;prev[i+1]=24;prev[i+2]=22;prev[i+3]=255;}
        for(int r=0;r<2;r++)for(int d=0;d<8;d++)for(int y=0;y<32;y++)for(int x=0;x<32;x++){
            C c=px(img,(d)*32+x,(r==0?0:3)*32+y);
            if(c.a<24)continue;
            for(int sy=0;sy<5;sy++)for(int sx=0;sx<5;sx++){
                int pxx=(d*32+x)*5+sx,pyy=(r*32+y)*5+sy;
                uint8_t*q=&prev[((size_t)pyy*outW+pxx)*4];q[0]=c.r;q[1]=c.g;q[2]=c.b;q[3]=255;
            }
        }
        writeBMP(std::string("npc_preview_")+fc.id+".bmp",outW,outH,prev);
        printf("wrote npc_sheet_%s.bmp npc_preview_%s.bmp\n",fc.id,fc.id);
    }
    return 0;
}
