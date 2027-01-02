#include "fov.hpp"
#include "gl_scene.hpp"
// BlockProject standalone C++ first-person app: terrain, controls, jump,
// crouch, C++ HUD and a textured block hand.  No Python in the frame.
#include <SDL2/SDL.h>
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <vector>
#include <fstream>
#include <string>
#include <map>
#include <array>
#include <cstdlib>
#include <random>
#include <ctime>
#include <cstdint>
#include <unistd.h>
#include <filesystem>
#include <functional>
#include "saveio.hpp"
#include "quality.hpp"
#include "world.hpp"
#include "atlas.hpp"
#include "ground_backend.hpp"
#include "biomes.hpp"
#include "foliage.hpp"
#include "research.hpp"
#include "research_ui.hpp"
#include "hand.hpp"
#include "pickaxe_assets.hpp"
#include "trees.hpp"
#include "stones.hpp"
#include "clays.hpp"
#include "stone_clumps.hpp"
#include "blocks.hpp"
#include "plants.hpp"
#include "workbench.hpp"
#include "chest.hpp"
#include "settlements.hpp"
#include "factions.hpp"
#include "npc.hpp"
#include "weapons.hpp"
#include "ship.hpp"
#include "ship_mesh_assets.hpp"
#include "music.hpp"
#include "market.hpp"
#include "horse.hpp"
#include "pigeon.hpp"
#include "delivery.hpp"
#include "farming.hpp"
#include "map.hpp"
#include "held_items_assets.hpp"
#include "camp_template.hpp"

static const int W=1280,H=720,BLOCK=32;
static uint32_t g_world_seed=741852963u;
static const float PITCH_LIMIT=1.5707963f; // +/- 90 degrees: full vertical look
static const float AXE_CD_LO=2.00f, AXE_CD_HI=0.10f, SWING_ANIM=0.32f;
static const float SKILL_BAND=0.125f;
static const float LEVEL_RATES[5]={0.30f,0.25f,0.20f,0.15f,0.10f};
static float axe_cooldown(float axe){
    axe=std::clamp(axe,0.0f,1.0f);
    return AXE_CD_LO+(AXE_CD_HI-AXE_CD_LO)*axe; // Python Skills.axe_cooldown()
}
static int skill_level(float value,float lo,float hi,int bands){
    return std::clamp((int)((value-lo)/(hi-lo)*(float)bands),0,bands);
}

struct Player { float x=0,y=0,z=0,vz=0; float yaw=0,pitch=-0.12f; bool crouch=false;
    float health=100.0f, max_health=100.0f, hunger=100.0f, max_hunger=100.0f;
    float hurt_flash=0.0f, stamina=30.0f, max_stamina=30.0f;
    float swing_cd=0.0f, swing_anim=0.0f;
    float axe_skill=0.0f, farming_skill=0.0f;
    float movement_skill=0.0f, research_skill=1.0f, smithing_skill=0.0f;
    // Transient decapitation state: POV stays with the detached head.
    bool headless=false, head_landed=false, head_impact=false;
    bool arm_cut[2]={false,false}; // 0=+Y arm, 1=-Y weapon arm
    bool leg_cut[2]={false,false}; // 0=+Y leg, 1=-Y leg
    bool torso_cut=false;
    float regrow_t=0.0f;unsigned regrow_mask=0;
    float grenade_charge=0.0f,grenade_cd=0.0f;bool grenade_charging=false;
    float head_x=0,head_y=0,head_z=0,head_vx=0,head_vy=0,head_vz=0;
    float head_yaw=0,head_pitch=0,head_land_z=8.0f;
    float head_roll=0,head_spin=0;
    bool body_walking=false;
    float body_walk_phase=0.0f;
};
static void gain_axe(Player &p){
    // Python Skills.gain_axe(): the level under the player's feet sets the
    // learning rate.  Levels 0..4 are fast; level 5 and above use TAIL_RATE.
    int lvl=(int)(p.axe_skill/SKILL_BAND);
    float rate=(lvl<5)?LEVEL_RATES[lvl]:0.01f;
    // Python's per-level curve, slowed deliberately: the native shell has
    // far fewer actions than a full Python day, so 0.30 per swing reached the
    // top of the axe tree almost immediately.
    p.axe_skill=std::min(1.0f,p.axe_skill+rate*0.20f);
}
static const char* item_name(int id){
    if(const char*wn=wood_item_name(id))return wn;    if(const char*sn=stone_item_name(id))return sn;
    if(const char*cn=clay_item_name(id))return cn;
    if(id==ITEM_PICKAXE)return "PICKAXE";
    switch(id){
        case ITEM_AXE:return "AXE"; case ITEM_WOOD:return "WOOD"; case ITEM_IRONWOOD:return "IRON";
        case ITEM_TROPICAL_WOOD:return "TROPICAL"; case ITEM_BANANAS:return "BANANAS"; case ITEM_COCOA:return "COCOA";
        case ITEM_TOBACCO:return "TOBACCO"; case ITEM_BREAD:return "BREAD"; case ITEM_SEED_BAG:return "TOBACCO SEEDS";
        case ITEM_BERRY_SEED:return "BERRY SEEDS"; case ITEM_MUSHROOM_SPORE:return "MUSHROOM SPORES";
        case ITEM_CACTUS_SEED:return "CACTUS SEEDS"; case ITEM_AGAVE_SEED:return "AGAVE SEEDS";
        case ITEM_COTTON:return "COTTON"; case ITEM_COTTON_SEED:return "COTTON SEEDS";
        case ITEM_CHILI:return "CHILI"; case ITEM_CHILI_SEED:return "CHILI SEEDS";
        case ITEM_HARDBERRIES:return "HARDBERRIES"; case ITEM_HARDBERRY_SEED:return "HARDBERRY SEEDS";
        case ITEM_PIPELEAF:return "PIPELEAF"; case ITEM_PIPELEAF_SEED:return "PIPELEAF SEEDS";
        case ITEM_BANANA_SEED:return "BANANA SEEDS"; case ITEM_COCOA_SEED:return "COCOA SEEDS";
        case ITEM_HONEYFLOWER_SEED:return "HONEYFLOWER SEEDS"; case ITEM_HIGHFLOWER:return "HIGHFLOWER";
        case ITEM_HIGHFLOWER_SEED:return "HIGHFLOWER SEEDS"; case ITEM_HONEYCOMB:return "HONEYCOMB";
        case ITEM_RAW_HONEY:return "RAW HONEY"; case ITEM_BERRIES:return "BERRIES";
        case ITEM_CACTUS_FRUIT:return "CACTUS FRUIT"; case ITEM_RED_MUSHROOM:return "RED MUSHROOM";
        case ITEM_AGAVE:return "AGAVE"; case ITEM_WHEAT_SEED:return "WHEAT SEEDS";
        case ITEM_ROSE:return "ROSE"; case ITEM_TULIP:return "TULIP"; case ITEM_VIOLET:return "VIOLET";
        case ITEM_DAISY:return "DAISY"; case ITEM_POPPY:return "POPPY";
        case ITEM_WORKBENCH:return "WORKBENCH"; case ITEM_WHEAT:return "WHEAT";
        case ITEM_WALL:return "WALL";
        case ITEM_BED:return "BED";
        case ITEM_HELMET:return "HELMET"; case ITEM_CHESTPLATE:return "CHESTPLATE"; case ITEM_GAUNTLETS:return "GAUNTLETS"; case ITEM_LEGGINGS:return "LEGGINGS";
        case ITEM_CAMPFIRE:return "CAMPFIRE"; case ITEM_ARTISAN_TABLE:return "ARTISAN TABLE";
        case ITEM_BREWER_TABLE:return "BREWER TABLE"; case ITEM_CHEST:return "CHEST"; case ITEM_SHOVEL:return "SHOVEL"; case ITEM_BEDROLL:return "BEDROLL"; case ITEM_MUSKET:return "MUSKET"; case ITEM_DOUBLE_SHOT:return "DOUBLE-SHOT"; case ITEM_RIFLE:return "RIFLE"; case ITEM_SNIPER_RIFLE:return "SNIPER RIFLE"; case ITEM_MEDICINE:return "MEDICINE"; case ITEM_BOW:return "BOW"; case ITEM_ARROW:return "ARROWS"; case ITEM_AMMO:return "AMMO"; case ITEM_JOBS_POST:return "JOBS POST"; case ITEM_CIGAR:return "CIGAR"; case ITEM_DRIED_MUSHROOM:return "DRIED MUSHROOM"; case ITEM_CRUSHED_PIPELEAF:return "CRUSHED PIPELEAF"; case ITEM_CHOCOLATE:return "CHOCOLATE"; case ITEM_HIGHFLOWER_JOINT:return "HIGHFLOWER JOINT"; case ITEM_BEER:return "BEER"; case ITEM_LIQUEUR:return "LIQUEUR"; case ITEM_MEZCAL:return "MEZCAL"; case ITEM_STEELKA:return "STEELKA"; case ITEM_BANANA_LIQUEUR:return "BANANA LIQUEUR"; case ITEM_MEAD:return "MEAD"; case ITEM_COIN:return "COIN"; case ITEM_SCOUT_REPORT:return "SCOUT REPORT"; case ITEM_HITCHING_POST:return "HORSE POST"; case ITEM_PIGEON_COOP:return "PIGEON COOP"; case ITEM_BLACKBERRY:return "BLACKBERRY"; case ITEM_BLACK_RESIN:return "BLACK RESIN"; case ITEM_BLACKWOOD:return "BLACKWOOD"; case ITEM_BOOM_BERRY:return "BOOM BERRY"; case ITEM_POMEGRENADE:return "POMEGRENADE"; case ITEM_REDWOOD:return "REDWOOD"; case ITEM_BOOM_BERRY_SEED:return "BOOM BERRY SEEDS"; case ITEM_POMEGRENADE_SEED:return "POMEGRENADE SEEDS"; case ITEM_BLACK_DUST:return "BLACK DUST"; case ITEM_BOOM_DUST:return "BOOM DUST"; case ITEM_GUNPOWDER:return "GUNPOWDER"; case ITEM_BLACKBERRY_LIQUEUR:return "BLACKBERRY LIQUEUR"; case ITEM_BOOM_LIQUEUR:return "BOOM LIQUEUR"; case ITEM_BLACKBERRY_SEED:return "BLACKBERRY SEEDS"; case ITEM_BLACK_RESIN_SEED:return "BLACK RESIN SEEDS"; case ITEM_CHILI_BEER:return "CHILI BEER"; case ITEM_CHILI_MEZCAL:return "CHILI MEZCAL"; case ITEM_STEEL_ALE:return "STEEL ALE"; case ITEM_STEELWORM:return "STEELWORM"; case ITEM_BANANALE:return "BANANALE"; case ITEM_BRAGGOT:return "BRAGGOT"; case ITEM_CHOCOLATE_STOUT:return "CHOCOLATE STOUT"; case ITEM_BANANA_BREAD:return "BANANA BREAD"; case ITEM_HONEY_TOAST:return "HONEY TOAST"; case ITEM_BERRY_TART:return "BERRY TART"; case ITEM_MEAT_PIE:return "MEAT PIE"; case ITEM_CHILI_CHOCOLATE:return "CHILI CHOCOLATE"; case ITEM_HONEY_CIGAR:return "HONEY CIGAR"; case ITEM_HIGHFLOWER_TEA:return "HIGHFLOWER TEA"; case ITEM_MELOMEL:return "MELOMEL"; case ITEM_CACTUS_MEAD:return "CACTUS MEAD"; case ITEM_BLOSSOMWOOD:return "BLOSSOMWOOD"; case ITEM_LILACWOOD:return "LILACWOOD"; case ITEM_GOLDENWOOD:return "GOLDENWOOD"; case ITEM_TEALWOOD:return "TEALWOOD";
        default:return "HAND";
    }
}

static int armor_item_for_slot(int s){
    static const int ids[4]={ITEM_HELMET,ITEM_CHESTPLATE,ITEM_GAUNTLETS,ITEM_LEGGINGS};
    return (s>=0&&s<4)?ids[s]:0;
}
static bool is_armor_item(int id){return id==ITEM_HELMET||id==ITEM_CHESTPLATE||id==ITEM_GAUNTLETS||id==ITEM_LEGGINGS;}
static int armor_slot_for_item(int id){
    if(id==ITEM_HELMET)return 0;if(id==ITEM_CHESTPLATE)return 1;if(id==ITEM_GAUNTLETS)return 2;if(id==ITEM_LEGGINGS)return 3;return -1;
}
static const char* armor_slot_label(int s){
    static const char*n[4]={"HEAD","CHEST","ARMS","LEGS"};
    return (s>=0&&s<4)?n[s]:"";
}
static int field_crop_item(int k){static const int a[22]={8,7,29,31,30,32,14,16,18,20,5,6,0,0,0,0,25,28,84,85,89,90};return k>=0&&k<22?a[k]:0;}
static const char* field_crop_name(int k){static const char*n[22]={"WHEAT","TOBACCO","BERRIES","MUSHROOM","CACTUS","AGAVE","COTTON","CHILI","HARDBERRY","PIPELEAF","BANANA","COCOA","","","","","HIGHFLOWER","HONEYFLOWER","BLACKBERRY","BLACK RESIN","BOOM BERRY","POMEGRENADE"};return k>=0&&k<22?n[k]:"?";}
static int camp_crop_food_item(int k){switch(k){case 0:return ITEM_BREAD;case 2:return ITEM_BERRIES;case 4:return ITEM_CACTUS_FRUIT;case 8:return ITEM_HARDBERRIES;case 10:return ITEM_BANANAS;case 7:return ITEM_CHILI;case 17:return ITEM_RAW_HONEY;case 18:return ITEM_BLACKBERRY;case 20:return ITEM_BOOM_BERRY;default:return 0;}}
static int camp_crop_leaf_item(int k){switch(k){case 1:return ITEM_TOBACCO;case 3:return ITEM_RED_MUSHROOM;case 5:return ITEM_AGAVE;case 7:return ITEM_CHILI;case 9:return ITEM_PIPELEAF;case 11:return ITEM_COCOA;case 16:return ITEM_HIGHFLOWER;case 19:return ITEM_BLACK_RESIN;case 21:return ITEM_POMEGRENADE;default:return 0;}}
static int camp_artisan_out(int leaf){switch(leaf){case ITEM_TOBACCO:return ITEM_CIGAR;case ITEM_RED_MUSHROOM:return ITEM_DRIED_MUSHROOM;case ITEM_PIPELEAF:return ITEM_CRUSHED_PIPELEAF;case ITEM_COCOA:return ITEM_CHOCOLATE;case ITEM_HIGHFLOWER:return ITEM_HIGHFLOWER_JOINT;case ITEM_BLACK_RESIN:return ITEM_BLACK_DUST;case ITEM_POMEGRENADE:return ITEM_BOOM_DUST;default:return 0;}}
static int camp_brew_out(int foodKind){switch(foodKind){case 0:return ITEM_BEER;case 2:return ITEM_LIQUEUR;case 8:return ITEM_STEELKA;case 10:return ITEM_BANANA_LIQUEUR;case 17:return ITEM_MEAD;case 18:return ITEM_BLACKBERRY_LIQUEUR;case 20:return ITEM_BOOM_LIQUEUR;default:return 0;}}
static int seed_kind(int id){
    switch(id){
        case ITEM_SEED_BAG:return 1; case ITEM_WHEAT_SEED:return 0; case ITEM_BERRY_SEED:return 2;
        case ITEM_MUSHROOM_SPORE:return 3; case ITEM_CACTUS_SEED:return 4; case ITEM_AGAVE_SEED:return 5;
        case ITEM_COTTON_SEED:return 6; case ITEM_CHILI_SEED:return 7; case ITEM_HARDBERRY_SEED:return 8;
        case ITEM_PIPELEAF_SEED:return 9; case ITEM_BANANA_SEED:return 10; case ITEM_COCOA_SEED:return 11;
        case ITEM_HONEYFLOWER_SEED:return 17; case ITEM_HIGHFLOWER_SEED:return 16;
        case ITEM_BLACKBERRY_SEED:return 18; case ITEM_BLACK_RESIN_SEED:return 19;
        case ITEM_BOOM_BERRY_SEED:return 20; case ITEM_POMEGRENADE_SEED:return 21;
        default:return -1;
    }
}
static bool biome_allows_crop(int kind,int tx,int ty){
    GroundSample gs;bp_ground_sample(tx*32+16,ty*32+16,(int)g_world_seed,0,0,0,&gs);int b=gs.biome;
    if(kind==8||kind==9)return b==9;
    if(kind==10||kind==11)return b==10;
    if(kind==4||kind==5)return b==6;
    if(kind==2||kind==3)return b==0;
    if(kind==17||kind==16)return b==11;
    if(kind==18||kind==19)return b==12;
    if(kind==20||kind==21)return b==13;
    if(b==14||b==15||b==16)return false;
    if(kind==6)return b==7;
    if(kind==7)return b==7||b==4||b==3;
    return kind==0||kind==1;
}
static const int FIELD_PRODUCTION_CROPS[18]={0,1,2,3,4,5,6,7,8,9,10,11,16,17,18,19,20,21};
static int field_production_options(int tx,int ty,int food_kind,int leaf_kind,int out[18]){
    int n=0;for(int q=0;q<18;q++){int k=FIELD_PRODUCTION_CROPS[q];if(biome_allows_crop(k,tx,ty))out[n++]=k;}
    if(n==0){
        // Biomes with no restricted crop list (Colorful Forest / Masonry / Clay)
        // still grow the settlement's own food + leaf crop (wheat/tobacco for a
        // starter camp).
        if(food_kind>=0&&food_kind<22)out[n++]=food_kind;
        if(leaf_kind>=0&&leaf_kind<22&&leaf_kind!=food_kind)out[n++]=leaf_kind;
        if(n==0){out[n++]=0;out[n++]=1;}
    }
    return n;
}
static void wall_line_cells(int x0,int y0,int x1,int y1,std::vector<std::pair<int,int>>&out){
    int dx=std::abs(x1-x0),dy=std::abs(y1-y0);
    int sx=x0<x1?1:-1,sy=y0<y1?1:-1,err=dx-dy;
    int x=x0,y=y0;
    for(int guard=0;guard<10000;guard++){
        out.push_back({x,y});
        if(x==x1&&y==y1)break;
        int e2=2*err;
        if(e2>-dy){err-=dy;x+=sx;}
        if(e2<dx){err+=dx;y+=sy;}
    }
}
static int wall_line_rot(int x0,int y0,int x1,int y1){
    return std::abs(x1-x0)>=std::abs(y1-y0)?0:1;
}
// Cancel removes only the clicked order tile; a right-drag selection removes
// only the orders inside that rectangle.  Other tiles of the same drawn wall
// line stay pending.
static int wall_order_cancel_at(Settlement&s,int tx,int ty){
    size_t before=s.wall_orders.size();
    s.wall_orders.erase(std::remove_if(s.wall_orders.begin(),s.wall_orders.end(),
        [&](const WallOrder&o){return o.tx==tx&&o.ty==ty;}),s.wall_orders.end());
    return (int)(before-s.wall_orders.size());
}
static int wall_order_erase_rect(Settlement&s,int x0,int y0,int x1,int y1){
    size_t before=s.wall_orders.size();
    s.wall_orders.erase(std::remove_if(s.wall_orders.begin(),s.wall_orders.end(),
        [&](const WallOrder&o){return o.tx>=x0&&o.tx<=x1&&o.ty>=y0&&o.ty<=y1;}),s.wall_orders.end());
    return (int)(before-s.wall_orders.size());
}
static bool wall_marked_for_demolish(const Settlement&s,int tx,int ty,int bz){
    for(auto&d:s.wall_demolish)if(d.tx==tx&&d.ty==ty&&d.bz==bz)return true;
    return false;
}
static int wall_mark_demolish_rect(Settlement&s,const WorkbenchSystem&wb,int x0,int y0,int x1,int y1){
    int added=0;
    for(auto&w:wb.all()){
        if(w.kind!=8||w.bx<x0||w.bx>x1||w.by<y0||w.by>y1)continue;
        if(wall_marked_for_demolish(s,w.bx,w.by,w.bz))continue;
        s.wall_demolish.push_back({w.bx,w.by,w.bz});added++;
    }
    return added;
}
static int house_recommended_rot(const Settlement&s,int tx,int ty){
    float cx=(tx+4.0f)*32.0f,cy=(ty+4.0f)*32.0f;
    float vx=s.x-cx,vy=s.y-cy;
    static const int nx[4]={0,-1,0,1},ny[4]={1,0,-1,0};
    int best=0;float bd=-1e30f;
    for(int k=0;k<4;k++){float d=vx*nx[k]+vy*ny[k];if(d>bd){bd=d;best=k;}}
    return best;
}
static bool house_place_valid(const Settlement&sm,int tx,int ty,int rot,
                              const BlockWorld&blocks,const ChestSystem&chests,
                              const WorkbenchSystem&wbs,const SettlementSystem&settlements,int seed){
    const HousePrefab&pf=camp_house_prefab();
    if(!pf.valid||pf.blocks.empty())return false;
    for(auto&ho:sm.house_orders){
        if(!(tx+7<ho.tx||tx>ho.tx+7||ty+7<ho.ty||ty>ho.ty+7))return false;
    }
    for(auto&wo:sm.wall_orders){
        if(wo.tx>=tx&&wo.tx<=tx+7&&wo.ty>=ty&&wo.ty<=ty+7)return false;
    }
    for(auto&b:pf.blocks){
        int rx,ry;house_rotate_cell(b.dx,b.dy,rot,rx,ry);
        int wx=tx+rx,wy=ty+ry,wz=b.bz;
        if(blocks.occupied(wx,wy,wz))return false;
        if(chests.occupied(wx,wy))return false;
        if(wbs.occupied(wx,wy,wz))return false;
        if(wbs.wall_blocks(wx,wy,wz*32.0f))return false;
        if(wz==0){
            float fwx=(wx+0.5f)*32.0f,fwy=(wy+0.5f)*32.0f;
            if(std::hypot(fwx-sm.x,fwy-sm.y)>sm.clear_radius)return false;
            if(bp_shore_dist(fwx,fwy,seed)<4.0f)return false;
            if(settlements.has_field(wx,wy))return false;
        }
    }
    for(auto&bed:pf.beds){
        int rx,ry;house_rotate_cell(bed.dx,bed.dy,rot,rx,ry);
        int wx=tx+rx,wy=ty+ry;
        if(chests.occupied(wx,wy)||wbs.occupied(wx,wy,bed.bz))return false;
    }
    return true;
}
static bool house_contains_cell(const HouseInstance&h,int tx,int ty){
    const HousePrefab&pf=camp_house_prefab();
    if(!pf.valid)return false;
    for(auto&b:pf.blocks){
        int rx,ry;house_rotate_cell(b.dx,b.dy,h.rot,rx,ry);
        if(h.tx+rx==tx&&h.ty+ry==ty)return true;
    }
    for(auto&bed:pf.beds){
        int rx,ry;house_rotate_cell(bed.dx,bed.dy,h.rot,rx,ry);
        if(h.tx+rx==tx&&h.ty+ry==ty)return true;
    }
    return false;
}
static int house_mark_demolish_at(Settlement&s,int tx,int ty){
    int marked=0;
    for(auto&h:s.houses){
        if(h.demolish)continue;
        if(house_contains_cell(h,tx,ty)){h.demolish=true;marked++;}
    }
    return marked;
}
static int house_mark_demolish_rect(Settlement&s,int x0,int y0,int x1,int y1){
    const HousePrefab&pf=camp_house_prefab();
    if(!pf.valid)return 0;
    int marked=0;
    for(auto&h:s.houses){
        if(h.demolish)continue;
        bool hit=false;
        for(auto&b:pf.blocks){
            int rx,ry;house_rotate_cell(b.dx,b.dy,h.rot,rx,ry);
            int wx=h.tx+rx,wy=h.ty+ry;
            if(wx>=x0&&wx<=x1&&wy>=y0&&wy<=y1){hit=true;break;}
        }
        if(!hit)for(auto&bed:pf.beds){
            int rx,ry;house_rotate_cell(bed.dx,bed.dy,h.rot,rx,ry);
            int wx=h.tx+rx,wy=h.ty+ry;
            if(wx>=x0&&wx<=x1&&wy>=y0&&wy<=y1){hit=true;break;}
        }
        if(hit){h.demolish=true;marked++;}
    }
    return marked;
}
static bool is_food_item(int id){
    // Python economy.FOOD items that exist in this native inventory.
    return id==ITEM_BREAD||id==ITEM_BERRIES||id==ITEM_CACTUS_FRUIT||id==ITEM_BLACKBERRY||id==ITEM_BOOM_BERRY||
           id==ITEM_HARDBERRIES||id==ITEM_BANANAS||id==ITEM_RAW_HONEY;
}



static void project(const Player&p,int vw,int vh,float wx,float wy,float wz,float &sx,float &sy,float &cz){
    float cy=std::cos(p.yaw), syaw=std::sin(p.yaw), cp=std::cos(p.pitch), sp=std::sin(p.pitch);
    float fx=cy*cp, fy=syaw*cp, fz=sp;
    float rx=-syaw, ry=cy;
    float ux=-sp*cy, uy=-sp*syaw, uz=cp;
    float dz=wx-p.x, dy=wy-p.y, dh=wz-(p.z + (p.crouch?38.0f:56.0f));
    cz=fx*dz+fy*dy+fz*dh;
    if(cz<8.0f) return;
    float xx=rx*dz+ry*dy;
    float yy=ux*dz+uy*dy+uz*dh;
    float focal=vw*0.5f/fov_tan();
    sx=vw*0.5f+focal*xx/cz; sy=vh*0.5f-focal*yy/cz; cz=cz;
}
static SDL_Texture* load(SDL_Renderer*r,const char*path){
    SDL_Surface*s=SDL_LoadBMP(path); if(!s) return nullptr;
    SDL_Texture*t=SDL_CreateTextureFromSurface(r,s); SDL_FreeSurface(s);
    if(t){SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND);
#if SDL_VERSION_ATLEAST(2,0,12)
        SDL_SetTextureScaleMode(t,SDL_ScaleModeNearest);
#endif
    }
    return t;
}
static IconMask load_icon_mask(const char*path){
    IconMask m;
    SDL_Surface*raw=SDL_LoadBMP(path);if(!raw)return m;
    SDL_Surface*s=SDL_ConvertSurfaceFormat(raw,SDL_PIXELFORMAT_RGBA32,0);SDL_FreeSurface(raw);
    if(!s)return m;m.w=s->w;m.h=s->h;m.alpha.assign(m.w*m.h,0);
    for(int y=0;y<m.h;y++)for(int x=0;x<m.w;x++){
        Uint8 r,g,b,a;Uint32 c=((Uint32*)((Uint8*)s->pixels+y*s->pitch))[x];SDL_GetRGBA(c,s->format,&r,&g,&b,&a);
        m.alpha[y*m.w+x]=a;
    }
    SDL_FreeSurface(s);return m;
}
// ---- sky, sun/moon, ambient light ------------------------------------------
// One time-of-day model feeds the sky gradient, the sun/moon disc, the stars,
// the light applied to every collected triangle and the distance fog colour.
struct SkyLight {
    float sunx,suny,sunz;        // unit vector towards the sun
    float sunR,sunG,sunB,sunI;   // sun/moon light colour (0..1) and strength
    float ambR,ambG,ambB;        // ambient (0..1)
    float zenR,zenG,zenB;        // zenith sky (0..255)
    float horR,horG,horB;        // horizon sky = fog colour (0..255)
};
static SkyLight compute_sky(float world_clock,float daylight){
    SkyLight s{};
    float warm=1.0f-std::fabs(daylight*2.0f-1.0f);warm=warm*warm;   // 0 midday/night, 1 half light
    auto mixf=[](float a,float b,float t){return a+(b-a)*t;};
    const float zd[3]={60,120,190}, zn[3]={6,10,26}, wz[3]={110,64,120};
    const float hd[3]={150,196,230}, hn[3]={12,18,40}, wh[3]={252,138,72};
    float z[3],h[3];
    for(int i=0;i<3;i++){
        float zz=mixf(zn[i],zd[i],daylight),hh=mixf(hn[i],hd[i],daylight);
        z[i]=mixf(zz,wz[i],warm*0.75f);h[i]=mixf(hh,wh[i],warm*0.85f);
    }
    s.zenR=z[0];s.zenG=z[1];s.zenB=z[2];
    s.horR=h[0];s.horG=h[1];s.horB=h[2];
    // sunrise at clock 840, sunset at 540 (600-unit day), dusk+night 300 units
    float ph=std::fmod(world_clock-840.0f+900.0f,900.0f);
    float prog=ph<600.0f?ph/600.0f:1.0f+(ph-600.0f)/300.0f;
    float elev=std::sin(3.14159265f*prog)*1.05f,az=3.14159265f*prog;
    float dx=std::cos(az),dy=std::sin(az)*0.45f,dz=elev;
    float len=std::sqrt(dx*dx+dy*dy+dz*dz);if(len<1e-4f)len=1.0f;
    s.sunx=dx/len;s.suny=dy/len;s.sunz=dz/len;
    float up=std::max(0.0f,std::min(1.0f,elev*1.6f));
    s.sunR=1.0f;s.sunG=mixf(0.58f,0.94f,daylight);s.sunB=mixf(0.30f,0.82f,daylight);
    s.sunI=up*0.45f;
    if(daylight<0.05f){ // moonlight takes over at night
        s.sunR=0.55f;s.sunG=0.68f;s.sunB=1.0f;s.sunI=0.14f;
    }
    s.ambR=mixf(0.10f,0.62f,daylight)+warm*0.08f;
    s.ambG=mixf(0.12f,0.63f,daylight)+warm*0.02f;
    s.ambB=mixf(0.20f,0.65f,daylight);
    return s;
}
static void draw_sky_gradient(SDL_Renderer*ren,int W,int H,float horizonY,const SkyLight&s,float roll){
    SDL_SetRenderDrawColor(ren,(Uint8)s.horR,(Uint8)s.horG,(Uint8)s.horB,255);
    SDL_RenderClear(ren);
    float hy=std::clamp(horizonY,0.0f,(float)H);
    if(hy<=1.0f)return;
    SDL_Color zc={(Uint8)s.zenR,(Uint8)s.zenG,(Uint8)s.zenB,255};
    SDL_Color hc={(Uint8)s.horR,(Uint8)s.horG,(Uint8)s.horB,255};
    float c=std::cos(roll),sn=std::sin(roll);
    auto rotp=[&](float x,float y){float dx=x-W*0.5f,dy=y-H*0.5f;return SDL_FPoint{W*0.5f+dx*c-dy*sn,H*0.5f+dx*sn+dy*c};};
    float L=(float)(W+H)*3.0f;
    SDL_FPoint p0=rotp(-L,-L),p1=rotp(W+L,-L),p2=rotp(W+L,hy),p3=rotp(-L,hy);
    SDL_Vertex v[4];
    v[0].position=p0;v[0].color=zc;v[0].tex_coord={0,0};
    v[1].position=p1;v[1].color=zc;v[1].tex_coord={0,0};
    v[2].position=p2;v[2].color=hc;v[2].tex_coord={0,0};
    v[3].position=p3;v[3].color=hc;v[3].tex_coord={0,0};
    int idx[6]={0,1,2,0,2,3};
    SDL_Vertex tri[6];for(int i=0;i<6;i++)tri[i]=v[idx[i]];
    SDL_RenderGeometry(ren,nullptr,tri,6,nullptr,0);
}
static void draw_sun_moon_stars(SDL_Renderer*ren,int W,int H,float f,float yaw,float pitch,const SkyLight&s,float daylight,float roll){
    float cy=std::cos(yaw),sy=std::sin(yaw),cp=std::cos(pitch),sp=std::sin(pitch);
    float fx=cy*cp,fy=sy*cp,fz=sp,rx=-sy,ry=cy,ux=-sp*cy,uy=-sp*sy,uz=cp;
    float rc=std::cos(roll),rs=std::sin(roll);
    auto projdir=[&](float dx,float dy,float dz,float&sx,float&syy,float&d){
        d=fx*dx+fy*dy+fz*dz; if(d<=0.05f)return false;
        float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;
        float ox=f*xx/d,oy=-f*yy/d;
        sx=W*0.5f+ox*rc-oy*rs; syy=H*0.5f+ox*rs+oy*rc; return true;
    };
    auto disc=[&](float cx,float cy2,float r,SDL_Color c){
        SDL_Vertex t[3];
        for(int k=0;k<3;k++){t[k].color=c;t[k].tex_coord={0,0};}
        for(int i=0;i<16;i++){
            float a0=i*6.2831853f/16,a1=(i+1)*6.2831853f/16;
            t[0].position={cx,cy2};
            t[1].position={cx+std::cos(a0)*r,cy2+std::sin(a0)*r};
            t[2].position={cx+std::cos(a1)*r,cy2+std::sin(a1)*r};
            SDL_RenderGeometry(ren,nullptr,t,3,nullptr,0);
        }
    };
    SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
    float night=1.0f-daylight;
    if(night>0.02f){
        uint32_t h=12345u;
        for(int i=0;i<140;i++){
            h=h*1664525u+1013904223u;float a=(float)(h&0xFFFF)/65536.0f*6.2831853f;
            h=h*1664525u+1013904223u;float zz=0.06f+(float)(h&0xFFFF)/65536.0f*0.94f;
            float r2=std::sqrt(std::max(0.0f,1.0f-zz*zz));
            float sx,syy,d;
            if(!projdir(r2*std::cos(a),r2*std::sin(a),zz,sx,syy,d))continue;
            if(sx<0||sx>=W||syy<0||syy>=H)continue;
            Uint8 br=(Uint8)((110+(int)((h>>8)&127))*night);
            SDL_SetRenderDrawColor(ren,br,br,(Uint8)std::min(255,(int)br+30),(Uint8)(255*night));
            SDL_Rect r{(int)sx,(int)syy,2,2};SDL_RenderFillRect(ren,&r);
        }
    }
    float sx,syy,d;
    if(s.sunz>-0.04f&&projdir(s.sunx,s.suny,s.sunz,sx,syy,d)){
        float r=f*0.045f;
        Uint8 cr=255,cg=(Uint8)std::clamp(255.0f*(0.82f+0.18f*daylight),0.0f,255.0f),cb=(Uint8)std::clamp(255.0f*(0.55f+0.36f*daylight),0.0f,255.0f);
        disc(sx,syy,r,SDL_Color{cr,cg,cb,255});
    }
    if(s.sunz<-0.02f&&projdir(-s.sunx,-s.suny,-s.sunz,sx,syy,d)){
        disc(sx,syy,f*0.032f,SDL_Color{214,224,246,255});
    }
}
static void sort_scene_depth(const std::vector<SceneTri>&v,std::vector<int>&order){
    size_t n=v.size();order.resize(n);
    if(n<256){for(size_t i=0;i<n;i++)order[i]=(int)i;std::sort(order.begin(),order.end(),[&](int a,int b){return v[a].d>v[b].d;});return;}
    float mn=v[0].d,mx=v[0].d;for(auto&t:v){if(t.d<mn)mn=t.d;if(t.d>mx)mx=t.d;}
    const int B=8192;
    static std::vector<int> count,keys;
    count.assign(B+1,0);keys.resize(n);
    float range=std::max(1e-5f,mx-mn),scale=(float)B/range;
    for(size_t i=0;i<n;i++){
        int k=(int)((mx-v[i].d)*scale);if(k<0)k=0;if(k>=B)k=B-1;
        keys[i]=k;count[k+1]++;
    }
    for(int i=0;i<B;i++)count[i+1]+=count[i];
    for(size_t i=0;i<n;i++)order[count[keys[i]]++]=(int)i;
}
static SDL_Texture* item_icon_tex(SDL_Renderer*r,int id){
    static std::map<int,SDL_Texture*> cache;
    auto it=cache.find(id);
    if(it!=cache.end())return it->second;
    char path[96];std::snprintf(path,sizeof(path),"item_icons/%d.bmp",id);
    SDL_Texture*t=load(r,path);cache[id]=t;return t;
}
static void quad(SDL_Renderer*r,SDL_Texture*tx,float ax,float ay,float bx,float by,
                 float cx,float cy,float dx,float dy,float u0,float v0,float u1,float v1,
                 Uint8 alpha=255){
    SDL_Vertex v[6]; int tri[6]={0,1,2,0,2,3};
    float X[4]={ax,bx,cx,dx},Y[4]={ay,by,cy,dy};
    float U[4]={u0,u1,u1,u0},V[4]={v0,v0,v1,v1};
    for(int i=0;i<6;i++){v[i].position={X[tri[i]],Y[tri[i]]};v[i].color={255,255,255,alpha};v[i].tex_coord={U[tri[i]],V[tri[i]]};}
    SDL_RenderGeometry(r,tx,v,6,nullptr,0);
}

static void hquad(SDL_Renderer*r, float ax,float ay,float bx,float by,float cx,float cy,float dx,float dy, Uint8 cr,Uint8 cg,Uint8 cb){
    SDL_Vertex v[6]; int t[6]={0,1,2,0,2,3}; float X[4]={ax,bx,cx,dx},Y[4]={ay,by,cy,dy};
    for(int i=0;i<6;i++){v[i].position={X[t[i]],Y[t[i]]};v[i].color={cr,cg,cb,255};v[i].tex_coord={0,0};}
    SDL_RenderGeometry(r,nullptr,v,6,nullptr,0);
}

static void hquadtex(SDL_Renderer*r, SDL_Texture*tx, float ax,float ay,float bx,float by,float cx,float cy,float dx,float dy){
    SDL_Vertex v[6]; int t[6]={0,1,2,0,2,3}; float X[4]={ax,bx,cx,dx},Y[4]={ay,by,cy,dy};
    float U[4]={0,1,1,0},V[4]={0,0,1,1};
    for(int i=0;i<6;i++){v[i].position={X[t[i]],Y[t[i]]};v[i].color={255,255,255,255};v[i].tex_coord={U[t[i]],V[t[i]]};}
    SDL_RenderGeometry(r,tx,v,6,nullptr,0);
}

static bool is_tilted_held(int id){
    return id==ITEM_TOBACCO||id==ITEM_BREAD||id==ITEM_SEED_BAG||
           id==ITEM_WHEAT_SEED||id==ITEM_WHEAT||id==ITEM_AGAVE||id==ITEM_CACTUS_FRUIT||
           id==ITEM_BERRY_SEED||id==ITEM_MUSHROOM_SPORE||id==ITEM_CACTUS_SEED||
           id==ITEM_AGAVE_SEED||id==ITEM_COTTON_SEED||id==ITEM_CHILI_SEED||
           id==ITEM_HARDBERRY_SEED||id==ITEM_PIPELEAF_SEED||id==ITEM_BANANA_SEED||
           id==ITEM_COCOA_SEED||id==ITEM_HONEYFLOWER_SEED||id==ITEM_HIGHFLOWER_SEED||
           id==ITEM_AMMO||id==ITEM_ARROW||id==ITEM_COIN||id>=ITEM_CIGAR;
}
static void draw_tilted_icon(SDL_Renderer*r,int W,int H,int id){
    SDL_Texture*t=item_icon_tex(r,id);
    if(!t)return;
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    float cx=W*0.66f,cy=H*0.69f;
    // A deliberately skewed hand-space card: the exact 2D icon, not a redraw.
    float x0=cx-86, y0=cy-92;
    float x1=cx+78, y1=cy-112;
    float x2=cx+104,y2=cy+84;
    float x3=cx-60, y3=cy+104;
    // Exact image only: the tilt supplies the 3D feel.  No backing card,
    // rectangle, border or hand-drawn outline.
    hquadtex(r,t,x0,y0,x1,y1,x2,y2,x3,y3);
}
// First-person hand in true camera-space perspective.  The fingers extend
// FORWARD along +z, so they foreshorten into the screen instead of standing
// up like a flat screen-space card.
struct HandCfg { float x, y, z, yaw, pitch, roll, sw, len, sd; float palm_len, palm_w, palm_d; int finger_side; float finger_out; };
static HandCfg HC{89.0f, 109.0f, 0.0f, 63.0f, -5.0f, -13.0f,
                 36.0f, 227.5f, 94.0f, 75.833f, 78.0f, 134.0f, 3, 0.0f};
static bool FACE_DEBUG=false;
static bool FREEZE=false;
static void log_hand(){
    std::ofstream f("/tmp/hand_calibration.log");
    f << "x=" << HC.x << " y=" << HC.y << " z=" << HC.z
      << " yaw=" << HC.yaw << " pitch=" << HC.pitch << " roll=" << HC.roll
      << " width=" << HC.sw << " length=" << HC.len << " depth=" << HC.sd
      << " palm_len=" << HC.palm_len << " palm_w=" << HC.palm_w
      << " palm_d=" << HC.palm_d << " finger_side=" << HC.finger_side
      << " finger_out=" << HC.finger_out << "\n";
}
static void adjust_hand(SDL_Keycode k){
    const float d=2.0f, r=1.0f;
    if(k==SDLK_LEFT) HC.x-=d; else if(k==SDLK_RIGHT) HC.x+=d;
    else if(k==SDLK_UP) HC.y-=d; else if(k==SDLK_DOWN) HC.y+=d;
    else if(k==SDLK_PAGEUP) HC.z+=d; else if(k==SDLK_PAGEDOWN) HC.z-=d;
    else if(k==SDLK_LEFTBRACKET) HC.yaw-=r; else if(k==SDLK_RIGHTBRACKET) HC.yaw+=r;
    else if(k==SDLK_COMMA) HC.pitch-=r; else if(k==SDLK_PERIOD) HC.pitch+=r;
    else if(k==SDLK_SEMICOLON) HC.roll-=r; else if(k==SDLK_QUOTE) HC.roll+=r;
    else if(k==SDLK_MINUS) HC.sw=std::max(1.0f,HC.sw-2); else if(k==SDLK_EQUALS) HC.sw+=2;
    else if(k==SDLK_9) HC.len=std::max(1.0f,HC.len-2); else if(k==SDLK_0) HC.len+=2;
    else if(k==SDLK_k) HC.sd=std::max(1.0f,HC.sd-2); else if(k==SDLK_m) HC.sd+=2;
    else if(k==SDLK_g) HC.palm_len=std::max(1.0f,HC.palm_len-2);
    else if(k==SDLK_h) HC.palm_len+=2;
    else if(k==SDLK_b) HC.palm_w=std::max(1.0f,HC.palm_w-2);
    else if(k==SDLK_n) HC.palm_w+=2;
    else if(k==SDLK_v) HC.palm_d=std::max(1.0f,HC.palm_d-2);
    else if(k==SDLK_c) HC.palm_d+=2;
    else if(k==SDLK_t) HC.finger_side=(HC.finger_side+1)%6;
    else if(k>=SDLK_1 && k<=SDLK_6) HC.finger_side=int(k-SDLK_1);
    else if(k==SDLK_r) HC.finger_out+=2.0f;
    else if(k==SDLK_f) HC.finger_out-=2.0f;
    else return;
    log_hand();
}
static void draw_axe_view(SDL_Renderer*r,int W,int H,SDL_Texture*hand,SDL_Texture*axe,float swing,float block=0.0f){
    (void)hand;(void)axe;
    // One-stick handle and one connected steel axe head, extruded into 3D.
    float w=W,h=H;
    float focal=std::min(w,h)/(2.0f*std::tan(78.0f*3.14159265f/360.0f));
    float basex=0.90f, basey=-0.35f, basez=0.85f, yaw=0.50f;
    if(block>0.001f){basex-=0.24f*block;basey+=0.10f*block;basez-=0.05f*block;yaw+=0.85f*block;}
    float ca=std::cos(yaw), sa=std::sin(yaw);
    auto P3=[&](float px,float py,float pz,float &ox,float &oy,float &d){
        float lx=px/64.0f-0.5f, ly=1.0f-py/48.0f, lz=pz/64.0f;
        float x=basex+lx*ca+lz*sa, z=basez-lx*sa+lz*ca, y=basey+ly;
        d=z; ox=w*0.5f+focal*x/z; oy=h*0.5f-focal*y/z;
        if(block>0.001f){
            float pivx=w*0.63f,pivy=h*0.80f;
            float ang=-0.50f*block;
            float cb=std::cos(ang),sb=std::sin(ang);
            float dx2=ox-pivx,dy2=oy-pivy;
            ox=pivx+dx2*cb-dy2*sb;oy=pivy+dx2*sb+dy2*cb;
        }
        if(swing>0.001f){
            // swing pivots around the lower-right grip
            float pivx=w*0.72f,pivy=h*0.86f;
            float ang=-1.45f*std::sin(swing*3.14159265f);
            float ca2=std::cos(ang),sa2=std::sin(ang);
            float dx2=ox-pivx,dy2=oy-pivy;
            ox=pivx+dx2*ca2-dy2*sa2;oy=pivy+dx2*sa2+dy2*ca2;
        }
    };
    auto prism=[&](const float*xy,int n,float depth,Uint8 fr,Uint8 fg,Uint8 fb,
                   Uint8 sr,Uint8 sg,Uint8 sb){
        // front/back faces
        for(int side=0;side<2;side++){
            float z=side?depth:-depth; Uint8 cr=side?fr:fr*75/100,cg=side?fg:fg*75/100,cb=side?fb:fb*75/100;
            for(int i=1;i<n-1;i++){
                float p0[2],p1[2],p2[2],d;
                P3(xy[0],xy[1],z,p0[0],p0[1],d);P3(xy[2*i],xy[2*i+1],z,p1[0],p1[1],d);P3(xy[2*i+2],xy[2*i+3],z,p2[0],p2[1],d);
                hquad(r,p0[0],p0[1],p1[0],p1[1],p2[0],p2[1],p2[0],p2[1],cr,cg,cb);
            }
        }
        // sides
        for(int i=0;i<n;i++){
            int j=(i+1)%n;
            float a[2],b[2],c[2],d[2],dd;
            P3(xy[2*i],xy[2*i+1],-depth,a[0],a[1],dd);P3(xy[2*j],xy[2*j+1],-depth,b[0],b[1],dd);
            P3(xy[2*j],xy[2*j+1],depth,c[0],c[1],dd);P3(xy[2*i],xy[2*i+1],depth,d[0],d[1],dd);
            hquad(r,a[0],a[1],b[0],b[1],c[0],c[1],d[0],d[1],sr,sg,sb);
        }
    };
    // Handle: one extruded stick from texture (47,91) to (27,26).
    float ax=47,ay=91,bx=27,by=26,dx=bx-ax,dy=by-ay,len=std::sqrt(dx*dx+dy*dy);
    float nx=-dy/len*5.0f, ny=dx/len*5.0f;
    float stick[]={ax+nx,ay+ny,bx+nx,by+ny,bx-nx,by-ny,ax-nx,ay-ny};
    prism(stick,4,5.0f,122,82,44,62,40,24);
    // Steel head: one connected silhouette with eye, blade and cutting edge.
    float steel[]={
        23,10, 13,13, 5,22, 7,33, 17,35, 27,31,
        35,27, 35,18, 29,16, 25,20, 20,18
    };
    prism(steel,11,7.0f,236,240,244,120,128,138);
    // Bright cutting edge, still part of the same head silhouette.
    float edge[]={17,14, 8,22, 10,31, 17,32};
    prism(edge,4,7.5f,255,255,255,190,198,208);
}



static void draw_weapon_view(SDL_Renderer*r,int W,int H,SDL_Texture*tex,int id,const WeaponState&ws){
    if(!tex)return;
    int frame=0;
    if(id==ITEM_BOW){
        frame=(int)std::floor(std::clamp(ws.bow_charge/1.1f,0.0f,0.999f)*6.0f);
        if(frame>5)frame=5;
    } else {
        bool recoil=ws.gun_cd>0.05f;
        if(ws.aim_t>0.66f)frame=recoil?3:2;
        else if(ws.aim_t>0.33f)frame=1;
        else frame=recoil?4:0;
    }
    SDL_Rect src{frame*400,0,400,225},dst{0,0,W,H};
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    SDL_RenderCopy(r,tex,&src,&dst);
}
// Sniper rifle scope: black surround with a round aperture, scope ring,
// crosshair with mil ticks and a red centre dot.
static void draw_scope_overlay(SDL_Renderer*r,int W,int H){
    static SDL_Texture* tex=nullptr;
    if(!tex){
        const int S=512;std::vector<uint8_t> p((size_t)S*S*4,0);
        for(int y=0;y<S;y++)for(int x=0;x<S;x++){
            float dx=((x+0.5f)/S)*2.0f-1.0f,dy=((y+0.5f)/S)*2.0f-1.0f;
            float d=std::sqrt(dx*dx+dy*dy);
            uint8_t*q=&p[((size_t)y*S+x)*4];
            if(d<0.86f){
                q[0]=0;q[1]=0;q[2]=0;q[3]=0;
                if(d>0.76f)q[3]=(uint8_t)((d-0.76f)/0.10f*130.0f);   // lens vignette
            } else if(d<0.90f){
                q[0]=34;q[1]=34;q[2]=40;q[3]=255;                // scope ring
            } else {
                q[0]=5;q[1]=5;q[2]=7;q[3]=255;                   // black surround
            }
        }
        tex=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,S,S);
        if(tex){SDL_UpdateTexture(tex,nullptr,p.data(),S*4);SDL_SetTextureBlendMode(tex,SDL_BLENDMODE_BLEND);}
    }
    int size=(int)(H*1.06f);
    SDL_Rect dst{W/2-size/2,H/2-size/2,size,size};
    // black around the scope texture so the whole screen outside the lens
    // aperture is covered (the texture square is narrower than the screen)
    SDL_SetRenderDrawColor(r,5,5,7,255);
    if(dst.x>0){SDL_Rect l{0,0,dst.x,H};SDL_RenderFillRect(r,&l);}
    if(dst.x+dst.w<W){SDL_Rect rr{dst.x+dst.w,0,W-(dst.x+dst.w),H};SDL_RenderFillRect(r,&rr);}
    if(dst.y>0){SDL_Rect t{0,0,W,dst.y};SDL_RenderFillRect(r,&t);}
    if(dst.y+dst.h<H){SDL_Rect b{0,dst.y+dst.h,W,H-(dst.y+dst.h)};SDL_RenderFillRect(r,&b);}
    if(tex){SDL_RenderCopy(r,tex,nullptr,&dst);}
    float R=size*0.5f*0.85f;
    SDL_SetRenderDrawColor(r,8,8,10,255);
    // crosshair with a centre gap
    SDL_Rect hl0{W/2-(int)R,H/2-1,(int)(R-9),3};SDL_RenderFillRect(r,&hl0);
    SDL_Rect hl1{W/2+9,H/2-1,(int)(R-9),3};SDL_RenderFillRect(r,&hl1);
    SDL_Rect vt0{W/2-1,H/2-(int)R,3,(int)(R-9)};SDL_RenderFillRect(r,&vt0);
    SDL_Rect vt1{W/2-1,H/2+9,3,(int)(R-9)};SDL_RenderFillRect(r,&vt1);
    // mil ticks
    for(int k=1;k<=3;k++){
        int d=(int)(k*R/4.0f);
        SDL_Rect a{W/2+d,H/2-7,2,14};SDL_RenderFillRect(r,&a);
        SDL_Rect b{W/2-d-2,H/2-7,2,14};SDL_RenderFillRect(r,&b);
        SDL_Rect c{W/2-7,H/2+d,14,2};SDL_RenderFillRect(r,&c);
        SDL_Rect e{W/2-7,H/2-d-2,14,2};SDL_RenderFillRect(r,&e);
    }
    SDL_SetRenderDrawColor(r,190,32,28,255);
    SDL_Rect dot{W/2-2,H/2-2,5,5};SDL_RenderFillRect(r,&dot);
}
static void draw_shovel_view(SDL_Renderer*r,int W,int H,float swing){
    // Same 3D hand-space footprint and swing pivot as the axe, with a long
    // wooden handle and a broad steel spade blade.
    float w=W,h=H;
    float focal=std::min(w,h)/(2.0f*std::tan(78.0f*3.14159265f/360.0f));
    float basex=0.90f,basey=-0.35f,basez=0.85f,yaw=0.50f;
    float ca=std::cos(yaw),sa=std::sin(yaw);
    auto P3=[&](float px,float py,float pz,float &ox,float &oy,float &d){
        float lx=px/64.0f-0.5f, ly=1.0f-py/48.0f, lz=pz/64.0f;
        float x=basex+lx*ca+lz*sa,z=basez-lx*sa+lz*ca,y=basey+ly;d=z;
        ox=w*.5f+focal*x/z;oy=h*.5f-focal*y/z;
        if(swing>0.001f){
            float pivx=w*.72f,pivy=h*.86f;
            float ang=-1.45f*std::sin(swing*3.14159265f);
            float c2=std::cos(ang),s2=std::sin(ang);
            float dx=ox-pivx,dy=oy-pivy;
            ox=pivx+dx*c2-dy*s2;oy=pivy+dx*s2+dy*c2;
        }
    };
    auto prism=[&](const float*xy,int n,float depth,Uint8 fr,Uint8 fg,Uint8 fb,Uint8 sr,Uint8 sg,Uint8 sb){
        for(int side=0;side<2;side++){
            float z=side?depth:-depth;Uint8 cr=side?fr:fr*75/100,cg=side?fg:fg*75/100,cb=side?fb:fb*75/100;
            for(int i=1;i<n-1;i++){
                float a[2],b[2],c[2],d;P3(xy[0],xy[1],z,a[0],a[1],d);P3(xy[2*i],xy[2*i+1],z,b[0],b[1],d);P3(xy[2*i+2],xy[2*i+3],z,c[0],c[1],d);
                hquad(r,a[0],a[1],b[0],b[1],c[0],c[1],c[0],c[1],cr,cg,cb);
            }
        }
        for(int i=0;i<n;i++){int j=(i+1)%n;float a[2],b[2],c[2],d[2],dd;
            P3(xy[2*i],xy[2*i+1],-depth,a[0],a[1],dd);P3(xy[2*j],xy[2*j+1],-depth,b[0],b[1],dd);
            P3(xy[2*j],xy[2*j+1],depth,c[0],c[1],dd);P3(xy[2*i],xy[2*i+1],depth,d[0],d[1],dd);
            hquad(r,a[0],a[1],b[0],b[1],c[0],c[1],d[0],d[1],sr,sg,sb);}
    };
    float ax=48,ay=96,bx=27,by=17,dx=bx-ax,dy=by-ay,len=std::sqrt(dx*dx+dy*dy);
    float nx=-dy/len*5.5f,ny=dx/len*5.5f;
    float stick[]={ax+nx,ay+ny,bx+nx,by+ny,bx-nx,by-ny,ax-nx,ay-ny};
    prism(stick,4,5.5f,128,86,46,64,42,24);
    // Broad spade head with a socket and a bright cutting edge.
    float blade[]={ 24,7, 13,10, 5,18, 4,29, 9,36, 19,37, 29,32, 34,23, 34,15, 29,11 };
    prism(blade,10,7.0f,182,192,202,104,114,126);
    float edge[]={ 8,27, 9,34, 18,35, 27,31, 31,25 };
    prism(edge,5,7.4f,236,244,250,154,168,182);
    float socket[]={ 23,9, 19,13, 22,18, 27,17, 28,12 };
    prism(socket,5,7.8f,120,82,42,68,46,26);
}
static void draw_pickaxe_view(SDL_Renderer*r,int W,int H,float swing){
    // Your new pickaxe.blend in true 3D first-person view.  The shaft slants
    // from the bottom-right grip up toward the centre; the long pick head
    // crosses left-right with both tips visible, seen from its broad side.
    float w=W,h=H;
    float focal=std::min(w,h)/(2.0f*std::tan(78.0f*3.14159265f/360.0f));
    auto norm3=[](float x,float y,float z,float&ox,float&oy,float&oz){
        float l=std::sqrt(x*x+y*y+z*z);ox=x/l;oy=y/l;oz=z/l;
    };
    float aux,auy,auz; norm3(-0.336f,0.904f,-0.263f,aux,auy,auz);  // shaft up (model +Z), slightly toward camera
    // Pick head (model +Y, both sharp points): points AWAY from the player,
    // straight into the view (toward what he is looking at), slightly up.
    // That is the world forward axis (0,0,1) projected onto the plane
    // perpendicular to the shaft.
    float bvx=-aux*auz,bvy=-auy*auz,bvz=1.0f-auz*auz;
    norm3(bvx,bvy,bvz,bvx,bvy,bvz);
    float xvx=auy*bvz-auz*bvy,xvy=auz*bvx-aux*bvz,xvz=aux*bvy-auy*bvx; // model X (blade width)
    const float S=0.30f;
    const float grip_z=0.78f;
    const float basex=0.44f,basey=-0.46f,basez=1.35f;
    float pivx=w*0.70f,pivy=h*0.88f;
    float cang=1.0f,sang=0.0f;
    if(swing>0.001f){float ang=-1.35f*std::sin(swing*3.14159265f);cang=std::cos(ang);sang=std::sin(ang);}
    struct PV{float x,y,d;};
    static std::vector<PV> pv;
    static std::vector<int> ord;
    pv.resize((size_t)PICKAXE_TRI_COUNT*3);
    ord.resize(PICKAXE_TRI_COUNT);
    for(int i=0;i<PICKAXE_TRI_COUNT;i++){
        const PickaxeTri&t=PICKAXE_TRIS[i];
        float mx[3]={t.ax,t.bx,t.cx},my[3]={t.ay,t.by,t.cy},mz[3]={t.az,t.bz,t.cz};
        for(int k=0;k<3;k++){
            float lx=mx[k],ly=my[k],lz=mz[k]-grip_z;
            float vx=basex+(aux*lz+bvx*ly+xvx*lx)*S;
            float vy=basey+(auy*lz+bvy*ly+xvy*lx)*S;
            float vz=basez+(auz*lz+bvz*ly+xvz*lx)*S;
            if(vz<0.05f)vz=0.05f;
            float ox=w*0.5f+focal*vx/vz,oy=h*0.5f-focal*vy/vz;
            if(swing>0.001f){float dx=ox-pivx,dy=oy-pivy;ox=pivx+dx*cang-dy*sang;oy=pivy+dx*sang+dy*cang;}
            pv[(size_t)i*3+k]={ox,oy,vz};
        }
        ord[i]=i;
    }
    std::sort(ord.begin(),ord.end(),[&](int a,int b){
        float da=pv[(size_t)a*3].d+pv[(size_t)a*3+1].d+pv[(size_t)a*3+2].d;
        float db=pv[(size_t)b*3].d+pv[(size_t)b*3+1].d+pv[(size_t)b*3+2].d;
        return da>db;
    });
    for(int i:ord){
        const PickaxeTri&t=PICKAXE_TRIS[i];
        const PV&a=pv[(size_t)i*3];const PV&b=pv[(size_t)i*3+1];const PV&c=pv[(size_t)i*3+2];
        hquad(r,a.x,a.y,b.x,b.y,c.x,c.y,c.x,c.y,t.r,t.g,t.b);
    }
}
static void draw_shovel_sprite(SDL_Renderer*r,int W,int H,SDL_Texture*tex,float swing){
    if(!tex)return;
    float sz=std::min(W,H)*0.58f;
    SDL_Rect dst{(int)(W*0.56f),(int)(H*0.34f),(int)sz,(int)sz};
    double angle=-16.0 - swing*34.0;
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    SDL_RenderCopyEx(r,tex,nullptr,&dst,angle,nullptr,SDL_FLIP_VERTICAL);
}
static void held_fruit_box(SDL_Renderer*r,int W,int H,float bx,float by,float bz,
                           float sx,float sy,float sz,Uint8 cr,Uint8 cg,Uint8 cb){
    float focal=620.0f,cx=W*0.64f,cy=H*0.70f;
    float yaw=-0.52f,pitch=-0.26f,roll=0.08f;
    float cyw=std::cos(yaw),syw=std::sin(yaw),cpt=std::cos(pitch),spt=std::sin(pitch),crl=std::cos(roll),srl=std::sin(roll);
    auto P=[&](float x,float y,float z,float&ox,float&oy,float&d){
        float x1=x*cyw+z*syw,z1=-x*syw+z*cyw;
        float y1=y*cpt-z1*spt,z2=y*spt+z1*cpt;
        float xr=x1*crl-y1*srl,yr=x1*srl+y1*crl;
        float zp=z2+480.0f;d=z2;ox=cx+focal*xr/zp;oy=cy+focal*yr/zp;
    };
    float p[8][2],pd[8];int k=0;
    for(int dz=0;dz<2;dz++)for(int dy=0;dy<2;dy++)for(int dx=0;dx<2;dx++)
        P(bx+(dx?sx/2:-sx/2),by+(dy?sy/2:-sy/2),bz+(dz?sz/2:-sz/2),p[k][0],p[k][1],pd[k]),k++;
    int faces[6][4]={{0,1,3,2},{4,5,7,6},{0,1,5,4},{2,3,7,6},{0,2,6,4},{1,3,7,5}};
    for(int i=0;i<5;i++)for(int j=i+1;j<6;j++){
        float di=(pd[faces[i][0]]+pd[faces[i][1]]+pd[faces[i][2]]+pd[faces[i][3]])*.25f;
        float dj=(pd[faces[j][0]]+pd[faces[j][1]]+pd[faces[j][2]]+pd[faces[j][3]])*.25f;
        if(dj>di)for(int q=0;q<4;q++)std::swap(faces[i][q],faces[j][q]);
    }
    for(int i=0;i<6;i++){int*q=faces[i];Uint8 rr=(i<2)?cr:cr*75/100,gg=(i<2)?cg:cg*75/100,bb=(i<2)?cb:cb*75/100;
        hquad(r,p[q[0]][0],p[q[0]][1],p[q[1]][0],p[q[1]][1],p[q[2]][0],p[q[2]][1],p[q[3]][0],p[q[3]][1],rr,gg,bb);}
}
static void draw_banana_item(SDL_Renderer*r,int W,int H){
    for(int b=0;b<3;b++){
        float bx=(b-1)*34.0f,by=34.0f;
        held_fruit_box(r,W,H,bx,by-14,0,8,44,8,88,126,58);
        for(int j=0;j<3;j++)
            held_fruit_box(r,W,H,bx+(j-1)*7.0f,by+j*24.0f,0,24,32,22,
                           j==2?252:240,j==2?220:202,j==2?72:54);
    }
}
static void draw_cocoa_item(SDL_Renderer*r,int W,int H){
    for(int b=0;b<3;b++){
        float bx=(b-1)*34.0f,by=(b%2)*8.0f;
        held_fruit_box(r,W,H,bx,by-10,0,8,30,8,84,102,58);
        held_fruit_box(r,W,H,bx,by+16,0,24,44,22,142,82,44);
        held_fruit_box(r,W,H,bx,by+16,0,13,28,24,166,102,54);
    }
}
static void draw_held_asset_item(SDL_Renderer*r,int W,int H,int id){
    const float S=4.0f;
    for(int i=0;i<HELD_ITEM_VOXEL_COUNT;i++){
        const HeldItemVoxel &v=HELD_ITEM_VOXELS[i];
        if(v.id!=id)continue;
        held_fruit_box(r,W,H,v.x*S,v.z*S,v.y*S,S,S,S,v.r,v.g,v.b);
    }
}
static bool has_held_asset(int id){
    return id==ITEM_TOBACCO||id==ITEM_BREAD||id==ITEM_SEED_BAG||
           id==ITEM_WHEAT_SEED||id==ITEM_WHEAT;
}
static void draw_held_crop_item(SDL_Renderer*r,int W,int H,int id){
    if(is_tilted_held(id)){draw_tilted_icon(r,W,H,id);return;}
    if(has_held_asset(id)){draw_held_asset_item(r,W,H,id);return;}
    auto B=[&](float x,float y,float z,float sx,float sy,float sz,Uint8 cr,Uint8 cg,Uint8 cb){
        held_fruit_box(r,W,H,x,y,z,sx,sy,sz,cr,cg,cb);
    };
    // Small, deliberately three-dimensional hand models for harvested items.
    switch(id){
        case ITEM_TOBACCO:
            // Cured tobacco bundle: brown leaves tied with a dark cord.
            B(0,-14,0,34,12,24,112,68,34);
            B(-15,6,0,20,58,18,148,94,46);
            B(15,5,0,20,58,18,172,112,58);
            B(0,12,0,30,8,22,84,50,28);
            B(0,24,0,12,6,12,224,166,92);
            B(0,-26,0,34,5,20,64,38,22);
            break;
        case ITEM_PIPELEAF:
            B(0,0,0,34,6,22,56,140,58);
            B(-14,10,0,20,85,16,92,184,76);
            B(14,10,0,20,85,16,44,120,52);
            B(0,14,0,16,6,20,176,238,132);
            break;
        case ITEM_HIGHFLOWER:
            B(0,-12,0,8,42,8,62,112,48);
            B(0,12,0,30,12,24,150,72,192);
            B(0,20,0,12,8,12,214,148,236);
            break;
        case ITEM_SHOVEL:
            B(0,-20,0,6,78,6,122,82,44);
            B(0,10,0,30,10,8,120,128,138);
            B(0,20,0,36,8,10,190,198,206);
            break;
        case ITEM_BEDROLL:
            B(0,0,0,46,6,58,118,78,44);
            B(0,6,0,40,4,50,244,242,236);
            B(0,9,0,26,3,34,228,226,220);
            B(-15,9,0,9,4,14,252,250,246);
            break;
        case ITEM_CHEST:
            B(0,0,0,44,26,28,126,84,46);
            B(0,18,0,44,5,28,190,132,72);
            B(0,0,0,6,30,30,92,58,32);
            B(-12,10,0,8,8,6,176,176,168);B(12,10,0,8,8,6,176,176,168);
            B(0,10,0,10,8,8,210,160,86);
            break;
        case ITEM_CAMPFIRE:
            B(0,-14,0,38,7,8,86,54,28);B(0,8,0,38,7,8,120,78,38);
            B(0,20,0,12,12,12,238,112,38);B(0,28,0,8,12,8,255,198,64);
            break;
        case ITEM_ARTISAN_TABLE:
            B(0,8,0,58,10,30,150,100,52);B(0,18,0,58,5,30,204,146,78);
            B(-24,-8,0,6,34,26,92,58,32);B(24,-8,0,6,34,26,92,58,32);
            B(-9,23,0,18,5,16,118,70,32);B(10,23,0,18,5,16,156,94,42);
            break;
        case ITEM_BREWER_TABLE:
            B(0,8,0,58,10,30,150,100,52);B(0,18,0,58,5,30,204,146,78);
            B(-24,-8,0,6,34,26,92,58,32);B(24,-8,0,6,34,26,92,58,32);
            B(0,24,0,30,18,22,126,82,44);B(0,36,0,34,4,24,190,198,206);
            break;
        case ITEM_WORKBENCH:
            B(0,8,0,58,10,30,150,100,52);
            B(0,18,0,58,5,30,204,146,78);
            B(-24,-8,0,6,34,26,92,58,32);B(24,-8,0,6,34,26,92,58,32);
            B(-24,-8,0,6,10,26,150,100,52);B(24,-8,0,6,10,26,150,100,52);
            B(0,-8,0,46,5,24,120,78,38);
            B(-12,22,0,10,10,10,120,128,138);B(10,22,0,10,10,10,190,198,206);
            break;
        case ITEM_BREAD:
            B(0,0,0,44,24,26,176,116,62);
            B(0,14,0,34,6,22,224,172,82);
            B(-10,18,0,5,4,22,84,48,22);B(10,18,0,5,4,22,84,48,22);
            break;
        case ITEM_SEED_BAG:
            B(0,0,0,30,36,24,224,208,172);
            B(0,20,0,18,8,18,112,68,34);
            B(0,28,0,8,12,8,64,112,48);
            break;
        case ITEM_COTTON:
            B(0,-14,0,14,34,14,64,112,52);
            B(-14,8,0,24,24,22,242,238,220);
            B(14,8,0,24,24,22,236,232,214);
            B(0,18,0,22,22,22,250,248,232);
            break;
        case ITEM_CHILI:
            B(0,-8,0,12,46,12,58,112,48);
            B(-14,10,0,18,30,16,204,42,34);
            B(14,10,0,18,30,16,228,64,44);
            break;
        case ITEM_HARDBERRIES: case ITEM_BERRIES:
            B(0,-14,0,10,38,10,64,116,52);
            B(-15,8,0,24,22,22,176,42,54);
            B(15,4,0,24,22,22,214,62,74);
            B(0,22,0,20,20,20,240,96,106);
            break;
        case ITEM_CACTUS_FRUIT:
            B(0,0,0,30,34,24,58,138,70);
            B(0,20,0,18,16,16,228,106,138);
            B(-10,10,0,4,4,4,242,238,220);B(10,6,0,4,4,4,242,238,220);
            break;
        case ITEM_RED_MUSHROOM:
            B(0,-10,0,14,30,14,224,208,172);
            B(0,14,0,38,14,28,174,42,42);
            B(-12,20,0,5,5,5,242,238,220);B(12,18,0,5,5,5,242,238,220);
            break;
        case ITEM_AGAVE:
            B(-16,0,0,34,8,20,66,138,72);
            B(16,0,0,34,8,20,92,168,86);
            B(0,10,0,24,8,18,132,204,96);
            break;
        case ITEM_HONEYCOMB:
            for(int i=0;i<3;i++)B((i-1)*14,(i%2)*10,0,18,18,20,238,184,48);
            break;
        case ITEM_RAW_HONEY:
            B(0,-2,0,34,34,26,232,170,42);
            B(0,18,0,38,7,28,255,222,112);
            B(0,-18,0,36,6,28,112,68,34);
            break;
        case ITEM_WHEAT_SEED:
            B(-14,0,0,12,12,12,224,176,54);B(14,0,0,12,12,12,204,152,42);B(0,10,0,12,12,12,248,212,92);
            break;
        case ITEM_BERRY_SEED: case ITEM_MUSHROOM_SPORE: case ITEM_CACTUS_SEED:
        case ITEM_AGAVE_SEED: case ITEM_COTTON_SEED: case ITEM_CHILI_SEED:
        case ITEM_HARDBERRY_SEED: case ITEM_PIPELEAF_SEED: case ITEM_BANANA_SEED:
        case ITEM_COCOA_SEED: case ITEM_HONEYFLOWER_SEED: case ITEM_HIGHFLOWER_SEED:
            for(int i=0;i<5;i++)B((i%3-1)*13,((i/3)*12-6),0,11,11,11,
                (i%2)?176:132,(i%2)?112:154,(i%2)?54:58);
            break;
        default: { // flowers
            B(0,-14,0,8,46,8,70,128,56);
            Uint8 cr=210,cg=70,cb=98;
            if(id==ITEM_TULIP){cr=228;cg=104;cb=140;} else if(id==ITEM_VIOLET){cr=142;cg=82;cb=190;}
            else if(id==ITEM_DAISY){cr=246;cg=238;cb=206;} else if(id==ITEM_POPPY){cr=218;cg=42;cb=38;}
            for(int i=0;i<4;i++)B((i-1.5f)*10,18,0,14,14,14,cr,cg,cb);
            B(0,18,0,10,10,10,250,238,160);
        }
    }
}
static void draw_held_item(SDL_Renderer*r,int W,int H,int id){
    if(id<=0||id==ITEM_AXE)return;
    if(id==ITEM_BANANAS){draw_banana_item(r,W,H);return;}
    if(id==ITEM_COCOA){draw_cocoa_item(r,W,H);return;}
    if(id==ITEM_BANANAS){
        float cx=W*0.64f,cy=H*0.70f;
        for(int b=0;b<3;b++){
            float bx=cx+(b-1)*28.0f, by=cy+
                18.0f;
            for(int j=0;j<3;j++){
                float x0=bx+j*22.0f,y0=by-j*15.0f,x1=bx+(j+1)*22.0f,y1=by-(j+1)*15.0f;
                float w=10.0f-j*2.0f;
                hquad(r,x0-w,y0,x0+w,y0,x1+w*0.7f,y1,x1-w*0.7f,y1,240,202,54);
                hquad(r,x0-w*0.4f,y0-3,x0+w*0.4f,y0-3,x1+w*0.3f,y1-3,x1-w*0.3f,y1-3,252,224,96);
            }
        }
        SDL_SetRenderDrawColor(r,88,126,58,255);
        SDL_RenderDrawLine(r,(int)cx-30,(int)cy+58,(int)cx+30,(int)cy+22);
        return;
    }
    if(id>=ITEM_TOBACCO && !is_wood_item(id) && !is_stone_item(id) && !is_clay_item(id)){
        draw_held_crop_item(r,W,H,id);
        return;
    }
    if(id==ITEM_COCOA){
        float cx=W*0.64f,cy=H*0.71f;
        for(int b=0;b<3;b++){
            float x=cx+(b-1)*34.0f,y=cy+(b%2)*12.0f;
            float w=18.0f,h=34.0f;
            hquad(r,x-w,y-h,x+w,y-h,x+w*0.7f,y+h,x-w*0.7f,y+h,142,82,44);
            hquad(r,x-w*0.7f,y-h+4,x+w*0.7f,y-h+4,x+w*0.4f,y+h-4,x-w*0.4f,y+h-4,166,102,54);
        }
        SDL_SetRenderDrawColor(r,82,52,30,255);
        SDL_RenderDrawLine(r,(int)cx-40,(int)cy-36,(int)cx+40,(int)cy-36);
        return;
    }
    static std::map<int,SDL_Texture*> cache;
    SDL_Texture *tx=nullptr;
    auto it=cache.find(id);
    if(it==cache.end()){tx=bp_make_item_texture(r,id);cache[id]=tx;}
    else tx=it->second;
    if(!tx)return;
    // Equal-sided textured cube, held around the axe's lower-right position.
    float cx=W*0.68f, cy=H*0.73f, focal=620.0f;
    float yaw=-0.52f, pitch=-0.26f, roll=0.08f;
    float cyw=std::cos(yaw),syw=std::sin(yaw),cpt=std::cos(pitch),spt=std::sin(pitch),crl=std::cos(roll),srl=std::sin(roll);
    auto P=[&](float x,float y,float z,float&ox,float&oy,float&d,float*cam){
        float x1=x*cyw+z*syw, z1=-x*syw+z*cyw;
        float y1=y*cpt-z1*spt, z2=y*spt+z1*cpt;
        float xr=x1*crl-y1*srl, yr=x1*srl+y1*crl;
        float zp=z2+480.0f; d=z2;
        cam[0]=xr;cam[1]=yr;cam[2]=z2;
        ox=cx+focal*xr/zp; oy=cy+focal*yr/zp;
    };
    float S=96.0f;
    float p[8][2],pd[8],C[8][3]; int k=0;
    for(int dz=0;dz<2;dz++)for(int dy=0;dy<2;dy++)for(int dx=0;dx<2;dx++)
        P(dx?S/2:-S/2,dy?S/2:-S/2,dz?S/2:-S/2,p[k][0],p[k][1],pd[k],C[k]),k++;
    int faces[6][4]={{0,1,3,2},{4,5,7,6},{0,1,5,4},{2,3,7,6},{0,2,6,4},{1,3,7,5}};
    for(int i=0;i<5;i++)for(int j=i+1;j<6;j++){
        float di=(pd[faces[i][0]]+pd[faces[i][1]]+pd[faces[i][2]]+pd[faces[i][3]])*.25f;
        float dj=(pd[faces[j][0]]+pd[faces[j][1]]+pd[faces[j][2]]+pd[faces[j][3]])*.25f;
        if(dj>di)for(int q=0;q<4;q++)std::swap(faces[i][q],faces[j][q]);
    }
    for(int i=0;i<6;i++){int*q=faces[i];hquadtex(r,tx,p[q[0]][0],p[q[0]][1],p[q[1]][0],p[q[1]][1],p[q[2]][0],p[q[2]][1],p[q[3]][0],p[q[3]][1]);}
    // Outline only edges belonging to a camera-facing face; back-facing
    // edges are hidden by the cube and must not show through.
    int base[6][4]={{0,1,3,2},{4,5,7,6},{0,1,5,4},{2,3,7,6},{0,2,6,4},{1,3,7,5}};
    bool vis[6]={};
    for(int i=0;i<6;i++){
        float* a=C[base[i][0]],*b=C[base[i][1]],*c=C[base[i][2]];
        float ux=b[0]-a[0],uy=b[1]-a[1],uz=b[2]-a[2];
        float vx=c[0]-a[0],vy=c[1]-a[1],vz=c[2]-a[2];
        float nx=uy*vz-uz*vy, ny=uz*vx-ux*vz, nz=ux*vy-uy*vx;
        float mx=(a[0]+b[0]+c[0])/3,my=(a[1]+b[1]+c[1])/3,mz=(a[2]+b[2]+c[2])/3;
        vis[i]=(nx*mx+ny*my+nz*mz)<0.0f;
    }
    int edges[12][2]={{0,1},{1,3},{3,2},{2,0},{4,5},{5,7},{7,6},{6,4},{0,4},{1,5},{2,6},{3,7}};
    SDL_SetRenderDrawColor(r,18,14,10,255);
    for(int e=0;e<12;e++){
        bool draw=false;
        for(int f=0;f<6&&!draw;f++)if(vis[f])
            for(int q=0;q<4;q++)if((base[f][q]==edges[e][0]&&base[f][(q+1)%4]==edges[e][1])||(base[f][q]==edges[e][1]&&base[f][(q+1)%4]==edges[e][0]))draw=true;
        if(draw)SDL_RenderDrawLine(r,(int)p[edges[e][0]][0],(int)p[edges[e][0]][1],(int)p[edges[e][1]][0],(int)p[edges[e][1]][1]);
    }
}
struct GhostCam { float x,y,z,yaw,pitch; };
static bool project_cam(const GhostCam&c,float wx,float wy,float wz,int W,int H,float&sx,float&sy){
    float cy=std::cos(c.yaw),syaw=std::sin(c.yaw),cp=std::cos(c.pitch),sp=std::sin(c.pitch);
    float fx=cy*cp,fy=syaw*cp,fz=sp,rx=-syaw,ry=cy,ux=-sp*cy,uy=-sp*syaw,uz=cp;
    float dx=wx-c.x,dy=wy-c.y,dz=wz-c.z;float cz=fx*dx+fy*dy+fz*dz;if(cz<1)return false;
    float xx=rx*dx+ry*dy,yy=ux*dx+uy*dy+uz*dz;float f=W*.5f/fov_tan();
    sx=W*.5f+f*xx/cz;sy=H*.5f-f*yy/cz;return true;
}
static void debug_hand_cube(SDL_Renderer*r,const GhostCam&c,int W,int H,float hx,float hy,float hz){
    float S=80;float p[8][2];int k=0;
    for(int dz=0;dz<2;dz++)for(int dy=0;dy<2;dy++)for(int dx=0;dx<2;dx++)
        project_cam(c,hx+(dx?S:-S),hy+(dy?S:-S),hz+(dz?S:-S),W,H,p[k][0],p[k][1]),k++;
    int faces[6][4]={{0,1,3,2},{4,5,7,6},{0,1,5,4},{2,3,7,6},{0,2,6,4},{1,3,7,5}};
    Uint8 cols[6][3]={{230,60,60},{60,90,230},{60,200,90},{230,210,60},{220,60,220},{60,210,220}};
    for(int i=0;i<6;i++){int*q=faces[i];hquad(r,p[q[0]][0],p[q[0]][1],p[q[1]][0],p[q[1]][1],p[q[2]][0],p[q[2]][1],p[q[3]][0],p[q[3]][1],cols[i][0],cols[i][1],cols[i][2]);}
}


static void draw_hand_view(SDL_Renderer*r,int W,int H,SDL_Texture*skin){
    float cx=W*HC.x/100.0f, cy=H*HC.y/100.0f;
    float ry=HC.yaw*3.14159265f/180.0f, rx=HC.pitch*3.14159265f/180.0f, rr=HC.roll*3.14159265f/180.0f;
    float cyaw=std::cos(ry),syaw=std::sin(ry),cxr=std::cos(rx),sxr=std::sin(rx),cr=std::cos(rr),sr=std::sin(rr);
    auto P=[&](float x,float y,float z,float&ox,float&oy,float&d){
        float x1=x*cyaw+z*syaw,z1=-x*syaw+z*cyaw,yy=y*cxr-z1*sxr,zz=y*sxr+z1*cxr;
        float xr=x1*cr-yy*sr,yr=x1*sr+yy*cr,zp=zz+420.0f+HC.z;d=zz;
        ox=cx+620.0f*xr/zp;oy=cy+620.0f*yr/zp;
    };
    auto segment=[&](float y0,float y1,float w,float d){
        float p[8][2],pd[8];int k=0;
        for(int dz=0;dz<2;dz++)for(int dy=0;dy<2;dy++)for(int dx=0;dx<2;dx++)
            P(dx?w/2:-w/2,dy?y1:y0,dz?d/2:-d/2,p[k][0],p[k][1],pd[k]),k++;
        int faces[6][4]={{0,1,3,2},{4,5,7,6},{0,1,5,4},{2,3,7,6},{0,2,6,4},{1,3,7,5}};
        for(int i=0;i<5;i++)for(int j=i+1;j<6;j++){
            float di=(pd[faces[i][0]]+pd[faces[i][1]]+pd[faces[i][2]]+pd[faces[i][3]])*.25f;
            float dj=(pd[faces[j][0]]+pd[faces[j][1]]+pd[faces[j][2]]+pd[faces[j][3]])*.25f;
            if(dj>di)for(int q=0;q<4;q++)std::swap(faces[i][q],faces[j][q]);
        }
        for(int i=0;i<6;i++){int*q=faces[i];hquadtex(r,skin,p[q[0]][0],p[q[0]][1],p[q[1]][0],p[q[1]][1],p[q[2]][0],p[q[2]][1],p[q[3]][0],p[q[3]][1]);}
    };
    segment(-HC.len,-HC.len+HC.palm_len,HC.palm_w,HC.palm_d);
    segment(-HC.len+HC.palm_len,0.0f,HC.sw,HC.sd);
}


static const std::map<char,std::array<const char*,7>>& font5(){
    static const std::map<char,std::array<const char*,7>> F={
        {'P',{"11110","10001","10001","11110","10000","10000","10000"}},
        {'L',{"10000","10000","10000","10000","10000","10000","11111"}},
        {'A',{"01110","10001","10001","11111","10001","10001","10001"}},
        {'Y',{"10001","10001","01010","00100","00100","00100","00100"}},
        {'E',{"11111","10000","10000","11110","10000","10000","11111"}},
        {'R',{"11110","10001","10001","11110","10100","10010","10001"}},
        {'M',{"10001","11011","10101","10101","10001","10001","10001"}},
        {'B',{"11110","10001","10001","11110","10001","10001","11110"}},
        {'T',{"11111","00100","00100","00100","00100","00100","00100"}},
        {'I',{"11111","00100","00100","00100","00100","00100","11111"}},
        {'N',{"10001","11001","10101","10011","10001","10001","10001"}},
        {'V',{"10001","10001","10001","10001","10001","01010","00100"}},
        {'S',{"01111","10000","10000","01110","00001","00001","11110"}},
        {'D',{"11110","10001","10001","10001","10001","10001","11110"}},
        {'X',{"10001","10001","01010","00100","01010","10001","10001"}},
        {'0',{"01110","10001","10011","10101","11001","10001","01110"}},
        {'1',{"00100","01100","00100","00100","00100","00100","11111"}},
        {'2',{"01110","10001","00001","00010","00100","01000","11111"}},
        {'3',{"11110","00001","00001","01110","00001","00001","11110"}},
        {'6',{"00110","01000","10000","11110","10001","10001","01110"}},
        {'8',{"01110","10001","10001","01110","10001","10001","01110"}},
        {'9',{"01110","10001","10001","01111","00001","00010","01100"}},
        {'4',{"00010","00110","01010","10010","11111","00010","00010"}},
        {'5',{"11111","10000","11110","00001","00001","10001","01110"}},
        {'7',{"11111","00001","00010","00100","01000","01000","01000"}},
        {'G',{"01110","10001","10000","10111","10001","10001","01110"}},
        {'H',{"10001","10001","10001","11111","10001","10001","10001"}},
        {'C',{"01111","10000","10000","10000","10000","10000","01111"}},
        {'K',{"10001","10010","10100","11000","10100","10010","10001"}},
        {'F',{"11111","10000","10000","11110","10000","10000","10000"}},
        {'O',{"01110","10001","10001","10001","10001","10001","01110"}},
        {'U',{"10001","10001","10001","10001","10001","10001","01110"}},
        {'W',{"10001","10001","10001","10101","10101","11011","10001"}},
        {'X',{"10001","10001","01010","00100","01010","10001","10001"}},
        {'Q',{"01110","10001","10001","10001","10101","10010","01101"}},
        {'J',{"00111","00010","00010","00010","10010","10010","01100"}},
        {'Z',{"11111","00001","00010","00100","01000","10000","11111"}},
        {'+',{"00000","00100","00100","11111","00100","00100","00000"}},
        {'-',{"00000","00000","00000","11111","00000","00000","00000"}},
        {':',{"00000","00100","00100","00000","00100","00100","00000"}},
        {'>',{"10000","01000","00100","00010","00100","01000","10000"}},
        {'<',{"00001","00010","00100","01000","00100","00010","00001"}},
        {'%',{"11001","11010","00100","00100","01000","01011","10011"}},
    };
    return F;
}
void draw5(SDL_Renderer*r,const std::string&txt,int x,int y,int sc,Uint8 cr,Uint8 cg,Uint8 cb){
    auto &F=font5(); int cx=x;
    static std::vector<SDL_Vertex> vb;vb.clear();if(vb.capacity()<4096)vb.reserve(4096);
    auto quad=[&](float px,float py){
        SDL_Vertex v;v.color={cr,cg,cb,255};v.tex_coord={0,0};
        float x0=px,x1=px+sc,y0=py,y1=py+sc;
        v.position={x0,y0};vb.push_back(v);v.position={x1,y0};vb.push_back(v);v.position={x1,y1};vb.push_back(v);
        v.position={x0,y0};vb.push_back(v);v.position={x1,y1};vb.push_back(v);v.position={x0,y1};vb.push_back(v);
    };
    for(char ch:txt){
        auto it=F.find(ch);
        if(it==F.end()){cx+=4*sc;continue;}
        for(int row=0;row<7;row++)for(int col=0;col<5;col++)
            if(it->second[row][col]=='1')quad((float)(cx+col*sc),(float)(y+row*sc));
        cx+=6*sc;
    }
    if(!vb.empty())SDL_RenderGeometry(r,nullptr,vb.data(),(int)vb.size(),nullptr,0);
}

static void grade_tooltip(SDL_Renderer*r,int id,int grade,int x,int y){
    if(id<=0||grade<0)return;
    std::string t=item_name(id);for(char&c:t)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');
    t+=std::string("  GRADE ")+quality_letter(grade);
    int w=(int)t.size()*6;
    SDL_Rect bg{x-4,y-4,w+10,20};SDL_SetRenderDrawColor(r,8,7,7,235);SDL_RenderFillRect(r,&bg);
    SDL_SetRenderDrawColor(r,150,126,76,255);SDL_RenderDrawRect(r,&bg);
    draw5(r,t,x,y,1,245,238,214);
}
static void alpha_quad(SDL_Renderer*r,float ax,float ay,float bx,float by,
                       float cx,float cy,float dx,float dy,
                       Uint8 cr,Uint8 cg,Uint8 cb,Uint8 a){
    SDL_Vertex v[6]; int t[6]={0,1,2,0,2,3};
    float X[4]={ax,bx,cx,dx},Y[4]={ay,by,cy,dy};
    for(int i=0;i<6;i++){v[i].position={X[t[i]],Y[t[i]]};v[i].color={cr,cg,cb,a};v[i].tex_coord={0,0};}
    SDL_RenderGeometry(r,nullptr,v,6,nullptr,0);
}
static void alpha_line(SDL_Renderer*r,float x0,float y0,float x1,float y1,
                       float width,Uint8 cr,Uint8 cg,Uint8 cb,Uint8 a){
    float dx=x1-x0,dy=y1-y0,len=std::sqrt(dx*dx+dy*dy);
    if(len<0.01f)return;
    float nx=-dy/len*width*0.5f,ny=dx/len*width*0.5f;
    alpha_quad(r,x0+nx,y0+ny,x1+nx,y1+ny,x1-nx,y1-ny,x0-nx,y0-ny,cr,cg,cb,a);
}
struct Vein { std::vector<SDL_FPoint> pts; std::vector<float> cum; float start; };
static std::vector<Vein> make_veins(int W,int H){
    std::vector<Vein> out; uint32_t h=9173u;
    auto rnd=[&](){h^=h<<13;h^=h>>17;h^=h<<5;return (h&0xFFFFFF)/16777216.0f;};
    float cx=W*0.5f,cy=H*0.5f,diag=std::sqrt((float)W*W+(float)H*H);
    for(int k=0;k<13;k++){
        int edge=(int)(rnd()*4); float x,y;
        if(edge==0){x=rnd()*W;y=-12;}else if(edge==1){x=W+12;y=rnd()*H;}
        else if(edge==2){x=rnd()*W;y=H+12;}else{x=-12;y=rnd()*H;}
        float ang=std::atan2(cy-y,cx-x)+(rnd()-.5f)*1.1f;
        Vein v; v.start=rnd()*.74f; v.pts.push_back({x,y});
        float target=(.34f+.28f*rnd())*diag,trav=0;
        while(trav<target){
            ang+=(rnd()-.5f); float nx=x+std::cos(ang)*18,ny=y+std::sin(ang)*18;
            v.pts.push_back({nx,ny}); trav+=std::hypot(nx-x,ny-y); x=nx;y=ny;
        }
        v.cum.push_back(0); for(size_t i=1;i<v.pts.size();i++)
            v.cum.push_back(v.cum.back()+std::hypot(v.pts[i].x-v.pts[i-1].x,v.pts[i].y-v.pts[i-1].y));
        out.push_back(std::move(v));
    }
    return out;
}
static void draw_damage_veins(SDL_Renderer*r,int W,int H,float damage,float hit_flash,float now){
    static std::vector<Vein> veins; static int vw=0,vh=0;
    if(vw!=W||vh!=H){veins=make_veins(W,H);vw=W;vh=H;}
    damage=std::clamp(damage,0.0f,1.0f);
    float low=std::max(0.0f,damage-.08f);
    float strength=std::min(1.0f,std::max(damage,low*1.8f)+0.5f*hit_flash);
    if(strength<=0.002f)return;
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    // Layered edge stain, stronger at the corners.
    for(int i=0;i<7;i++){
        float t=i/7.0f; int inset=(int)(std::min(W,H)*0.20f*(1.0f-t));
        Uint8 a=(Uint8)(strength*(25.0f-3.0f*i));
        if(inset<=0)continue;
        SDL_SetRenderDrawColor(r,110,0,0,a);
        SDL_Rect top{0,0,W,inset/2},bot{0,H-inset/2,W,inset/2};
        SDL_Rect left{0,0,inset/2,H},right{W-inset/2,0,inset/2,H};
        SDL_RenderFillRect(r,&top);SDL_RenderFillRect(r,&bot);
        SDL_RenderFillRect(r,&left);SDL_RenderFillRect(r,&right);
    }
    float pulse=0.5f+0.5f*std::sin(now*(3.0f+11.0f*damage));
    float intensity=std::min(1.0f,std::max(damage,low*1.8f)+0.5f*hit_flash);
    if(intensity<=.02f)return;
    float phase=now*(4.0f+13.0f*intensity);
    for(auto &v:veins){
        if(intensity<=v.start)continue;
        float span=1.0f-v.start,reach=(intensity-v.start)/span;
        reach=std::min(1.0f,reach+0.05f*std::sin(phase*.7f+v.start*9.0f));
        if(reach<=0)continue;
        float total=v.cum.back(),maxd=reach*total;
        for(size_t j=0;j+1<v.pts.size();j++){
            if(v.cum[j]>=maxd)break;
            float x0=v.pts[j].x,y0=v.pts[j].y,x1=v.pts[j+1].x,y1=v.pts[j+1].y;
            if(v.cum[j+1]>maxd){float t=(maxd-v.cum[j])/(v.cum[j+1]-v.cum[j]);x1=x0+(x1-x0)*t;y1=y0+(y1-y0)*t;}
            float s=v.cum[j]/total,wave=std::max(0.0f,std::sin(phase-s*7.0f));wave*=wave;
            float thick=1.0f+3.0f*intensity+(1.5f+4.0f*intensity)*wave;
            float hot=.3f+.7f*wave;
            alpha_line(r,x0,y0,x1,y1,thick*1.8f,(Uint8)(20+70*hot),(Uint8)(4*hot),(Uint8)(2+8*hot),(Uint8)(60*strength));
            alpha_line(r,x0,y0,x1,y1,std::max(1.0f,thick*.55f),(Uint8)(40*intensity+150*hot),(Uint8)(14*hot),(Uint8)(18*hot),(Uint8)(120*strength));
        }
    }
    (void)pulse;
}
static void draw_level_fx(SDL_Renderer*r,int W,int H,float timer,float life,int level){
    if(timer<=0.0f)return;
    float t=std::clamp(1.0f-timer/life,0.0f,1.0f),fade=1.0f-t;
    float cx=W*.5f,cy=H*.5f;
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    // soft gold body glow
    for(int i=8;i>=1;i--){
        int rad=(int)((18+i*11)*(0.7f+0.5f*t));
        Uint8 a=(Uint8)(14*fade);
        SDL_SetRenderDrawColor(r,250,216,128,a);
        SDL_Rect q{(int)(cx-rad),(int)(cy-rad),rad*2,rad*2};
        SDL_RenderDrawRect(r,&q);
    }
    // three expanding rings
    for(int k=0;k<3;k++){
        float p=t-k*.10f; if(p<0||p>1)continue;
        float rad=18+p*(100+k*45);
        int seg=64; Uint8 a=(Uint8)(210*(1-p)*fade);
        for(int i=0;i<seg;i++){
            float a0=i*2*3.14159265f/seg,a1=(i+1)*2*3.14159265f/seg;
            alpha_line(r,cx+std::cos(a0)*rad,cy+std::sin(a0)*rad,
                       cx+std::cos(a1)*rad,cy+std::sin(a1)*rad,2.2f,255,220,112,a);
        }
    }
    // rising sparks
    for(int i=0;i<14;i++){
        float ang=i*2*3.14159265f/14+.3f;
        float out=25+t*(85+(i%4)*18);
        float rise=t*(55+(i%3)*20);
        float sx=cx+std::cos(ang)*out,sy=cy+std::sin(ang)*out-rise;
        float sz=2.5f+(i%3);
        Uint8 a=(Uint8)(230*fade);
        alpha_quad(r,sx-sz,sy-sz,sx+sz,sy-sz,sx+sz,sy+sz,sx-sz,sy+sz,255,238,150,a);
        alpha_line(r,sx,sy+sz*1.6f,sx,sy-sz*1.6f,1.0f,255,246,204,(Uint8)(120*fade));
    }
    // golden rays across the centre
    for(int i=0;i<10;i++){
        float ang=i*2*3.14159265f/10;
        float rad=40+t*90;
        alpha_line(r,cx+std::cos(ang)*18,cy+std::sin(ang)*18,
                   cx+std::cos(ang)*rad,cy+std::sin(ang)*rad,1.5f,255,226,128,(Uint8)(90*fade));
    }
    std::string txt="AXE LVL "+std::to_string(level);
    int tw=(int)txt.size()*6*3-3;
    draw5(r,txt,(int)cx-tw/2,(int)(cy+72),3,255,234,154);
}

// Team Commander sprite sheet: the faction sheet with a funny handlebar
// moustache painted on the face of every walking/warrior frame.  Only skin
// pixels (216,172,132) are overwritten, so eyes, nose, hat and hair stay
// exactly as they are.
static SDL_Texture* make_moustache_sheet(SDL_Renderer*r,const char*path){
    SDL_Surface*raw=SDL_LoadBMP(path);if(!raw)return nullptr;
    SDL_Surface*s=SDL_ConvertSurfaceFormat(raw,SDL_PIXELFORMAT_RGBA32,0);SDL_FreeSurface(raw);
    if(!s)return nullptr;
    const int FW=32,FH=32;
    int rows[2]={0,3};
    for(int ri=0;ri<2;ri++){
        int y0=rows[ri]*FH;
        for(int col=0;col*FW<s->w;col++){
            int x0=col*FW;
            int ex0=999,ex1=-1,ey0=999,ey1=-1;
            for(int y=0;y<FH&&y+y0<s->h;y++)for(int x=0;x<FW&&x+x0<s->w;x++){
                Uint8*q=(Uint8*)s->pixels+(y+y0)*s->pitch+(x+x0)*4;
                if(q[0]>=240&&q[1]>=240&&q[2]>=244&&q[3]>128){if(x<ex0)ex0=x;if(x>ex1)ex1=x;if(y<ey0)ey0=y;if(y>ey1)ey1=y;}
            }
            if(ex1<0)continue;
            auto paint=[&](int x,int y){
                if(x<0||x>=FW||y<0||y>=FH||y+y0>=s->h||x+x0>=s->w)return;
                Uint8*q=(Uint8*)s->pixels+(y+y0)*s->pitch+(x+x0)*4;
                if(!(q[0]==216&&q[1]==172&&q[2]==132))return;   // skin only
                q[0]=74;q[1]=48;q[2]=30;
            };
            int cy=ey1+2;
            for(int x=ex0;x<=ex1;x++)paint(x,cy);              // bar under the nose
            for(int x=ex0-2;x<=ex1+2;x++)paint(x,cy+1);        // flare
            for(int x=ex0-5;x<=ex0-2;x++)paint(x,cy-1);        // curled tips
            for(int x=ex1+2;x<=ex1+5;x++)paint(x,cy-1);
            for(int x=ex0-6;x<=ex0-5;x++)paint(x,cy-2);
            for(int x=ex1+5;x<=ex1+6;x++)paint(x,cy-2);
        }
    }
    SDL_Texture*t=SDL_CreateTextureFromSurface(r,s);SDL_FreeSurface(s);return t;
}
static void draw_naming_overlay(SDL_Renderer*r,int W,int H,const std::string&text,const std::string&placeholder){
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r,8,8,12,225);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(r,&full);
    int px=W/2-330,py=H/2-150;
    SDL_Rect panel{px,py,660,300};SDL_SetRenderDrawColor(r,30,28,34,250);SDL_RenderFillRect(r,&panel);
    SDL_SetRenderDrawColor(r,214,176,92,255);SDL_RenderDrawRect(r,&panel);
    draw5(r,"SETTLEMENT TAKEN",px+118,py+32,3,238,224,190);
    draw5(r,"NAME THIS SETTLEMENT",px+180,py+82,2,190,182,164);
    SDL_Rect box{px+80,py+120,500,52};SDL_SetRenderDrawColor(r,18,18,22,255);SDL_RenderFillRect(r,&box);
    SDL_SetRenderDrawColor(r,140,120,76,255);SDL_RenderDrawRect(r,&box);
    std::string shown=text.empty()?placeholder:text;
    for(char&c:shown)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');
    draw5(r,shown.c_str(),box.x+18,box.y+17,2,text.empty()?150:238,text.empty()?144:224,text.empty()?128:190);
    draw5(r,"ENTER CONFIRM    ESC USE DEFAULT",px+118,py+220,2,178,170,154);
}
static void draw_war_popup(SDL_Renderer*r,int W,int H,int faction,int mx,int my,int kind){
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r,8,8,12,210);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(r,&full);
    int pw=720,ph=260,px=W/2-pw/2,py=H/2-ph/2;
    bool war=(kind==0);
    SDL_Rect panel{px,py,pw,ph};SDL_SetRenderDrawColor(r,30,28,34,252);SDL_RenderFillRect(r,&panel);
    SDL_SetRenderDrawColor(r,war?190:80,war?84:150,war?70:190,255);SDL_RenderDrawRect(r,&panel);
    SDL_Rect panel2{px+1,py+1,pw-2,ph-2};SDL_SetRenderDrawColor(r,war?110:46,war?52:84,war?46:110,255);SDL_RenderDrawRect(r,&panel2);
    draw5(r,"DIPLOMATIC MESSAGE",px+250,py+26,2,190,182,164);
    unsigned char fr,fg,fb;faction_rgb(faction,fr,fg,fb);
    std::string msg=std::string(faction_name(faction))+(war?" DECLARED WAR ON YOU":" PROPOSES AN ALLIANCE");
    draw5(r,msg,px+(pw-(int)msg.size()*12)/2,py+86,2,fr,fg,fb);
    auto button=[&](int bx,int by,int bw,int bh,const char*lab){
        bool hov=(mx>=bx&&mx<bx+bw&&my>=by&&my<by+bh);
        SDL_SetRenderDrawColor(r,hov?88:54,hov?66:46,hov?58:40,255);
        SDL_Rect bb{bx,by,bw,bh};SDL_RenderFillRect(r,&bb);
        SDL_SetRenderDrawColor(r,hov?240:170,hov?206:132,hov?120:70,255);SDL_RenderDrawRect(r,&bb);
        draw5(r,lab,bx+(bw-(int)strlen(lab)*12)/2,by+18,2,240,230,204);
    };
    if(war){
        int bw=340,bh=52,bx=px+(pw-bw)/2,by=py+ph-86;
        button(bx,by,bw,bh,"ACKNOWLEDGE");
    } else {
        int bw=260,bh=52,gap=40,bx=px+(pw-(bw*2+gap))/2,by=py+ph-86;
        button(bx,by,bw,bh,"ACCEPT");
        button(bx+bw+gap,by,bw,bh,"DECLINE");
    }
}
static void draw_game_over(SDL_Renderer*r,int W,int H,int mx,int my){
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    // Keep the live first-person scene behind a thick drifting fog instead
    // of covering it with an opaque black screen.
    {
        auto V=[](float x,float y,Uint8 rr,Uint8 gg,Uint8 bb,Uint8 aa){
            SDL_Vertex q{};q.position={x,y};q.color={rr,gg,bb,aa};q.tex_coord={0.0f,0.0f};return q;
        };
        SDL_Vertex q[6]={V(0,0,206,214,222,128),V((float)W,0,206,214,222,128),V((float)W,(float)H,134,144,156,176),
                         V(0,0,206,214,222,128),V((float)W,(float)H,134,144,156,176),V(0,(float)H,134,144,156,176)};
        SDL_RenderGeometry(r,nullptr,q,6,nullptr,0);
    }
    float t=SDL_GetTicks()/1000.0f;
    for(int i=0;i<7;i++){
        float bandY=std::fmod((float)H*(0.15f*(float)i)+t*(9.0f+3.0f*(float)i),(float)H);
        float bandX=std::fmod(t*(11.0f+4.0f*(float)i)+(float)i*210.0f,(float)W+420.0f)-210.0f;
        SDL_SetRenderDrawColor(r,232,238,244,(Uint8)(14+5*(i%3)));
        SDL_Rect band{(int)bandX,(int)bandY,360+(i%3)*90,44+(i%2)*26};
        SDL_RenderFillRect(r,&band);
    }
    // Subtle dark haze at the top and bottom so the red title and buttons stay readable.
    SDL_SetRenderDrawColor(r,30,34,40,62);SDL_Rect top{0,0,W,H/2-90};SDL_RenderFillRect(r,&top);
    SDL_SetRenderDrawColor(r,24,28,34,82);SDL_Rect bot{0,H/2+40,W,H/2-40};SDL_RenderFillRect(r,&bot);
    draw5(r,"GAME OVER",W/2-150+4,H/2-130+4,6,18,14,16);
    draw5(r,"GAME OVER",W/2-150,H/2-130,6,226,66,54);
    int rx=W/2-170,ry=H/2+20,rw=340,rh=54;
    bool rhot=mx>=rx&&mx<=rx+rw&&my>=ry&&my<=ry+rh;
    SDL_Rect rb{rx,ry,rw,rh};
    SDL_SetRenderDrawColor(r,rhot?84:52,rhot?70:44,rhot?48:34,245);SDL_RenderFillRect(r,&rb);
    SDL_SetRenderDrawColor(r,214,176,92,255);SDL_RenderDrawRect(r,&rb);
    draw5(r,"RESTART",rx+118,ry+14,2,255,232,160);
    int qy=ry+84;
    bool qhot=mx>=rx&&mx<=rx+rw&&my>=qy&&my<=qy+rh;
    SDL_Rect qb{rx,qy,rw,rh};
    SDL_SetRenderDrawColor(r,qhot?78:52,qhot?46:40,qhot?40:34,245);SDL_RenderFillRect(r,&qb);
    SDL_SetRenderDrawColor(r,190,110,92,255);SDL_RenderDrawRect(r,&qb);
    draw5(r,"QUIT GAME",rx+118,qy+14,2,248,198,168);
}
static std::string save_dir(){
    // The Python menu passes its save directory so both halves of the game
    // see the same slots.
    if(const char*e=std::getenv("SETTLEWEST_SAVE_DIR");e&&*e){std::string d=e;std::filesystem::create_directories(d);return d;}
    const char*home=std::getenv("HOME");std::string d=home?home:".";
    d+="/.local/share/SettleWest/saves";std::filesystem::create_directories(d);return d;
}
static std::string save_path(int slot){return save_dir()+"/slot"+std::to_string(slot+1)+".sav";}
static bool save_exists(int slot){return std::filesystem::exists(save_path(slot));}
struct MenuChoice { bool quit=false,load=false; int slot=-1; };
static bool read_save_seed(const std::string&path,uint32_t&seed){
    std::ifstream in(path,std::ios::binary);if(!in)return false;char magic[6];sread(in,magic,6);
    if(std::string(magic,6)!="SWCP21")return false;uint32_t ver=0;rpod(in,ver);if(ver<46)return false;rpod(in,seed);return true;
}
static uint32_t fresh_world_seed(){
    // always a NEW world: random device + performance counter + wall clock
    std::random_device rd;
    uint64_t t=(uint64_t)SDL_GetPerformanceCounter();
    uint32_t s=(uint32_t)(rd()^(uint32_t)(t>>7)^((uint32_t)SDL_GetTicks()<<13)^((uint32_t)std::time(nullptr)<<1));
    if(s==0)s=1;return s;
}
static uint32_t g_loaded_save_ver=0;
static bool save_game(const std::string&path,const Player&p,const int hotbar[8],const int hc[8],
                      const int inv[32],const int ic[32],const int hg[8],const int ig[32],int selected,const WeaponState&ws,int captured,float world_clock,uint32_t world_seed,
                      const BlockWorld&blocks,const WorkbenchSystem&wb,const ChestSystem&chests,
                      const FarmingSystem&farms,const SettlementSystem&settlements,const NpcSystem&npcs,const ShipSystem&ship,const HorseSystem&horses,const DeliverySystem&deliveries,const StoneSystem&stones,const StoneSystem&clays,const MarketSystem&markets,const MapSystem&worldmap,const int armor_dur[4],const int hotbar_adur[8],const int inv_adur[32]){
    std::ofstream o(path,std::ios::binary);if(!o)return false;
    const char magic[6]={'S','W','C','P','2','1'};swrite(o,magic,6);uint32_t ver=50;wpod(o,ver);wpod(o,world_seed);
    wpod(o,p.x);wpod(o,p.y);wpod(o,p.z);wpod(o,p.vz);wpod(o,p.yaw);wpod(o,p.pitch);wpod(o,p.crouch);
    wpod(o,p.health);wpod(o,p.max_health);wpod(o,p.hunger);wpod(o,p.max_hunger);wpod(o,p.hurt_flash);
    wpod(o,p.stamina);wpod(o,p.max_stamina);wpod(o,p.swing_cd);wpod(o,p.swing_anim);
    wpod(o,p.axe_skill);wpod(o,p.farming_skill);wpod(o,p.movement_skill);wpod(o,p.research_skill);wpod(o,p.smithing_skill);
    for(int i=0;i<8;i++){wpod(o,hotbar[i]);wpod(o,hc[i]);}
    for(int i=0;i<32;i++){wpod(o,inv[i]);wpod(o,ic[i]);}
    for(int i=0;i<8;i++)wpod(o,hg[i]);for(int i=0;i<32;i++)wpod(o,ig[i]);
    wpod(o,selected);wpod(o,captured);wpod(o,world_clock);
    for(int i=0;i<3;i++)wpod(o,ws.mags[i]);wpod(o,ws.reload);wpod(o,ws.reload_total);wpod(o,ws.reload_slot);wpod(o,ws.gun_cd);wpod(o,ws.bow_charge);wpod(o,ws.bow_holding);wpod(o,ws.aim);wpod(o,ws.aim_t);
    blocks.save(o);wb.save(o);chests.save(o);farms.save(o);settlements.save(o);npcs.save(o);ship.save(o);horses.save(o);deliveries.save(o);stones.save(o);clays.save(o);markets.save(o);worldmap.save(o);
    for(int i=0;i<4;i++)wpod(o,armor_dur[i]);
    for(int i=0;i<8;i++)wpod(o,hotbar_adur[i]);
    for(int i=0;i<32;i++)wpod(o,inv_adur[i]);
    return o.good();
}
static bool load_game(const std::string&path,Player&p,int hotbar[8],int hc[8],int inv[32],int ic[32],int&selected,
                      WeaponState&ws,int&captured,float&world_clock,uint32_t& world_seed,BlockWorld&blocks,WorkbenchSystem&wb,ChestSystem&chests,
                      FarmingSystem&farms,SettlementSystem&settlements,NpcSystem&npcs,ShipSystem&ship,HorseSystem&horses,DeliverySystem&deliveries,StoneSystem&stones,StoneSystem&clays,int hg[8],int ig[32],MarketSystem&markets,MapSystem&worldmap,int armor_dur[4],int hotbar_adur[8],int inv_adur[32]){
    std::ifstream in(path,std::ios::binary);if(!in)return false;
    char magic[6];sread(in,magic,6);if(std::string(magic,6)!="SWCP21")return false;uint32_t ver;rpod(in,ver);if(ver<46)return false;g_loaded_save_ver=ver;rpod(in,world_seed);
    rpod(in,p.x);rpod(in,p.y);rpod(in,p.z);rpod(in,p.vz);rpod(in,p.yaw);rpod(in,p.pitch);rpod(in,p.crouch);
    rpod(in,p.health);rpod(in,p.max_health);rpod(in,p.hunger);rpod(in,p.max_hunger);rpod(in,p.hurt_flash);
    rpod(in,p.stamina);rpod(in,p.max_stamina);rpod(in,p.swing_cd);rpod(in,p.swing_anim);
    rpod(in,p.axe_skill);rpod(in,p.farming_skill);rpod(in,p.movement_skill);rpod(in,p.research_skill);rpod(in,p.smithing_skill);
    for(int i=0;i<8;i++){rpod(in,hotbar[i]);rpod(in,hc[i]);}
    for(int i=0;i<32;i++){rpod(in,inv[i]);rpod(in,ic[i]);}
    for(int i=0;i<8;i++)rpod(in,hg[i]);for(int i=0;i<32;i++)rpod(in,ig[i]);
    rpod(in,selected);rpod(in,captured);rpod(in,world_clock);
    for(int i=0;i<3;i++)rpod(in,ws.mags[i]);rpod(in,ws.reload);rpod(in,ws.reload_total);rpod(in,ws.reload_slot);rpod(in,ws.gun_cd);rpod(in,ws.bow_charge);rpod(in,ws.bow_holding);rpod(in,ws.aim);rpod(in,ws.aim_t);
    blocks.load(in);wb.load(in);chests.load(in);farms.load(in);settlements.load(in,ver);npcs.load(in,ver);ship.load(in);horses.load(in);deliveries.load(in);stones.load(in);clays.load(in);markets.load(in);
    if(ver>=40)worldmap.load(in);
    if(ver>=47){for(int i=0;i<4;i++)rpod(in,armor_dur[i]);}
    else{for(int i=0;i<4;i++)armor_dur[i]=0;}
    if(ver>=48){
        for(int i=0;i<8;i++)rpod(in,hotbar_adur[i]);
        for(int i=0;i<32;i++)rpod(in,inv_adur[i]);
    }else{
        for(int i=0;i<8;i++)hotbar_adur[i]=is_armor_item(hotbar[i])?5:0;
        for(int i=0;i<32;i++)inv_adur[i]=is_armor_item(inv[i])?5:0;
    }
    return in.good();
}
static MenuChoice show_cpp_menu(SDL_Window*win,SDL_Renderer*ren){
    MenuChoice out;bool run=true;int hover=-1;int mx=0,my=0;std::string toast="";
    while(run){
        SDL_Event e;while(SDL_PollEvent(&e)){
            if(e.type==SDL_QUIT){out.quit=true;return out;}
            if(e.type==SDL_MOUSEMOTION){mx=e.motion.x;my=e.motion.y;}
            if(e.type==SDL_KEYDOWN){if(e.key.keysym.sym==SDLK_ESCAPE){out.quit=true;return out;}
                if(e.key.keysym.sym==SDLK_RETURN){for(int i=0;i<3;i++)if(!save_exists(i)){out.slot=i;return out;}}}
            if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT){mx=e.button.x;my=e.button.y;
                int cx=W/2-220,ny=210;if(mx>=cx&&mx<=cx+440&&my>=150&&my<=202){
                    for(int i=0;i<3;i++)if(!save_exists(i)){out.slot=i;return out;}
                    toast="ALL SAVE SLOTS FULL";}
                for(int i=0;i<3;i++){int y=ny+i*70;int sx=cx+330;
                    if(mx>=sx&&mx<=sx+40&&my>=y&&my<=y+50){std::filesystem::remove(save_path(i));toast="SAVE DELETED";}
                    else if(mx>=cx&&mx<=cx+310&&my>=y&&my<=y+50){if(save_exists(i)){out.slot=i;out.load=true;return out;}else toast="EMPTY SLOT";}
                }
                if(mx>=cx&&mx<=cx+440&&my>=H-110&&my<=H-58){out.quit=true;return out;}
            }
        }
        SDL_SetRenderDrawColor(ren,14,12,16,255);SDL_RenderClear(ren);
        SDL_Rect panel{W/2-360,70,720,600};SDL_SetRenderDrawColor(ren,24,22,28,255);SDL_RenderFillRect(ren,&panel);
        SDL_SetRenderDrawColor(ren,120,98,56,255);SDL_RenderDrawRect(ren,&panel);
        draw5(ren,"SETTLEWEST",W/2-160,96,5,226,188,98);
        draw5(ren,"TAKE  -  MANAGE  -  SELL",W/2-150,142,2,168,156,138);
        int cx=W/2-220;
        SDL_Rect nb{cx,150,440,52};bool nh=mx>=cx&&mx<=cx+440&&my>=150&&my<=202;
        SDL_SetRenderDrawColor(ren,nh?92:48,nh?76:40,nh?40:24,255);SDL_RenderFillRect(ren,&nb);
        SDL_SetRenderDrawColor(ren,nh?236:110,nh?196:90,nh?110:54,255);SDL_RenderDrawRect(ren,&nb);
        draw5(ren,"NEW GAME",W/2-62,166,2,226,188,98);
        for(int i=0;i<3;i++){
            int y=210+i*70;bool has=save_exists(i);bool hh=mx>=cx&&mx<=cx+310&&my>=y&&my<=y+50;
            SDL_Rect r{cx,y,310,50};SDL_SetRenderDrawColor(ren,hh?54:28,hh?70:32,hh?48:28,255);SDL_RenderFillRect(ren,&r);
            SDL_SetRenderDrawColor(ren,hh?236:110,hh?196:90,hh?110:54,255);SDL_RenderDrawRect(ren,&r);
            std::string label="SLOT "+std::to_string(i+1)+(has?"   SAVED":"   EMPTY");
            draw5(ren,label.c_str(),cx+22,y+14,2,has?238:160,has?230:150,has?214:134);
            SDL_Rect x{cx+330,y,40,50};SDL_SetRenderDrawColor(ren,66,26,24,255);SDL_RenderFillRect(ren,&x);
            SDL_SetRenderDrawColor(ren,180,74,64,255);SDL_RenderDrawRect(ren,&x);draw5(ren,"X",cx+345,y+14,2,238,210,190);
        }
        SDL_Rect qb{cx,H-110,440,52};bool qh=mx>=cx&&mx<=cx+440&&my>=H-110&&my<=H-58;
        SDL_SetRenderDrawColor(ren,qh?78:52,qh?46:40,qh?40:34,255);SDL_RenderFillRect(ren,&qb);
        SDL_SetRenderDrawColor(ren,190,110,92,255);SDL_RenderDrawRect(ren,&qb);
        draw5(ren,"QUIT",W/2-28,H-96,2,248,198,168);
        if(!toast.empty())draw5(ren,toast.c_str(),W/2-110,H-150,2,220,170,120);
        draw5(ren,"ENTER NEW GAME    ESC QUIT",cx+54,H-36,2,150,142,126);
        SDL_RenderPresent(ren);SDL_Delay(16);
    }
    return out;
}
int main(int argc,char**argv){
    // Assets (map_icons/, item_icons/, atlas, sounds) live next to the game
    // data.  When launched as ./SettleWest from the project root, hop into
    // BlockProject/ so every relative asset path resolves.
    {
        char exe[1024];ssize_t n=readlink("/proc/self/exe",exe,sizeof(exe)-1);
        if(n>0){exe[n]=0;std::string dir=exe;size_t sl=dir.find_last_of('/');
            if(sl!=std::string::npos){dir=dir.substr(0,sl);
                if(!std::filesystem::exists(dir+"/map_icons")&&std::filesystem::exists(dir+"/BlockProject/map_icons"))dir+="/BlockProject";
                if(std::filesystem::exists(dir+"/map_icons")){if(chdir(dir.c_str())!=0){}}
            }
        }
    }
    int cli_slot=-1;bool cli_load=false,cli_new=false;
    // No Python in the C++ game: with no arguments the native C++ menu
    // (show_cpp_menu) is the title screen.
    // --seed N           deterministic world
    // --shot screen|map  render real frames, save <out>.bmp + <out>.txt, exit
    // --out PATH         output base path for --shot (default /tmp/bp_shot)
    // --zoom HALF        map view half-size for --shot map (200000 = whole world)
    // --at X,Y           map centre for --shot map
    std::string cli_shot,cli_out="/tmp/bp_shot";float cli_zoom=0,cli_atx=0,cli_aty=0;bool cli_atset=false,cli_seedset=false;uint32_t cli_seed=0;
    for(int i=1;i<argc;i++){
        if(std::string(argv[i])=="--slot"&&i+1<argc)cli_slot=std::atoi(argv[++i]);
        else if(std::string(argv[i])=="--load")cli_load=true;
        else if(std::string(argv[i])=="--new")cli_new=true;
        else if(std::string(argv[i])=="--seed"&&i+1<argc){cli_seed=(uint32_t)std::strtoul(argv[++i],nullptr,10);cli_seedset=true;}
        else if(std::string(argv[i])=="--shot"&&i+1<argc)cli_shot=argv[++i];
        else if(std::string(argv[i])=="--out"&&i+1<argc)cli_out=argv[++i];
        else if(std::string(argv[i])=="--zoom"&&i+1<argc)cli_zoom=(float)std::atof(argv[++i]);
        else if(std::string(argv[i])=="--at"&&i+1<argc){if(sscanf(argv[++i],"%f,%f",&cli_atx,&cli_aty)==2)cli_atset=true;}
    }
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS)) return 1;
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);
    SDL_SetHint(SDL_HINT_RENDER_DRIVER,"opengl");
    SDL_Window*win=SDL_CreateWindow("SettleWest",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,W,H,SDL_WINDOW_RESIZABLE);
    if(win)SDL_RaiseWindow(win);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"0");
    SDL_Renderer*ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_ACCELERATED);
    SDL_RenderSetLogicalSize(ren,W,H);
    GlScene gl;
    bool gl_ok=gl.init(win,ren);
    if(!gl_ok&&std::getenv("BP_TRACE"))fprintf(stderr,"GL init failed; using SDL fallback\n");
    bool fullscreen=false;
    auto set_fullscreen=[&](bool fs){
        if(fs==fullscreen)return;
        fullscreen=fs;
        // Desktop fullscreen: covers the whole screen instantly, no video mode
        // switch, window size is restored automatically when leaving it.
        SDL_SetWindowFullscreen(win,fs?SDL_WINDOW_FULLSCREEN_DESKTOP:0);
        SDL_RenderSetLogicalSize(ren,W,H);
        if(std::getenv("BP_TRACE")){
            int ww=0,wh=0,ow=0,oh=0;SDL_GetWindowSize(win,&ww,&wh);SDL_GetRendererOutputSize(ren,&ow,&oh);
            fprintf(stderr,"FULLSCREEN %s window=%dx%d output=%dx%d\n",fs?"ON":"OFF",ww,wh,ow,oh);
        }
    };
    auto logical_point=[&](int wx,int wy,int&lx,int&ly){
        float fx=(float)wx,fy=(float)wy;
        SDL_RenderWindowToLogical(ren,wx,wy,&fx,&fy);
        lx=std::clamp((int)std::lround(fx),0,W-1);ly=std::clamp((int)std::lround(fy),0,H-1);
    };
    MenuChoice choice;
    if(cli_slot>=0){choice.slot=cli_slot;choice.load=cli_load;choice.quit=false;}
    else choice=show_cpp_menu(win,ren);
    if(choice.quit){SDL_DestroyRenderer(ren);SDL_DestroyWindow(win);SDL_Quit();return 0;}
    int game_slot=choice.slot;
    uint32_t world_seed=fresh_world_seed();
    if(choice.load)read_save_seed(save_path(game_slot),world_seed);
    if(cli_seedset)world_seed=cli_seed;
    g_world_seed=world_seed;
    TerrainWorld world((int)world_seed);
    TreeSystem trees((int)world_seed);
    StoneSystem stones(world_seed,ITEM_SANDSTONE,ITEM_BRECCIA,15,0x5704E);
    StoneSystem clays(world_seed,ITEM_TERRACOTTA,ITEM_BLACK_CLAY,16,0xC1A7);
    PigeonSystem pigeons(trees,world_seed);
    PlantSystem plants((int)world_seed);
    SettlementSystem settlements((int)world_seed);
    ShipSystem ship;
    ship.set_seed((int)world_seed);
    HorseSystem horses(world_seed);
    NpcSystem npcs(settlements,(int)world_seed);
    ShipSystem rivalShip;   // the rival power's supply ship, anchored off its camp
    MarketSystem markets;   // per-empire ship markets (supply & demand)
    if(settlements.rival_settlement>=0&&settlements.rival_settlement<settlements.count()){
        float rax=npcs.ship_ax(settlements.rival_settlement);
        float ray=npcs.ship_ay(settlements.rival_settlement);
        rivalShip.set_anchor(rax,ray,bp_shore_tangent_angle(rax,ray,(int)world_seed));
    }
    npcs.set_faction_ship(&rivalShip);
    npcs.set_player_ship(&ship);
    MapSystem worldmap(world_seed);
    trees.set_blocked([&](float x,float y){return settlements.blocked(x,y);});
    plants.set_blocked([&](float x,float y){return settlements.blocked(x,y);});
    stones.set_blocked([&](float x,float y){return settlements.blocked(x,y);});
    clays.set_blocked([&](float x,float y){return settlements.blocked(x,y);});
    float spawn_x=0.0f,spawn_y=0.0f;
    auto place_home_shore=[&](){
        if(settlements.player_settlement<0||settlements.player_settlement>=settlements.count())return false;
        const Settlement*hs=settlements.get(settlements.player_settlement);
        if(!hs)return false;
        float shx=0,shy=0,sha=0;
        bp_settlement_shore_placement(hs->x,hs->y,(int)world_seed,spawn_x,spawn_y,shx,shy,sha);
        ship.set_anchor(shx,shy,sha);
        bp_set_spawn(spawn_x,spawn_y);
        return true;
    };
    if(!place_home_shore())bp_spawn_point((int)world_seed,spawn_x,spawn_y);
    bp_set_spawn(spawn_x,spawn_y);
    auto landing_face_yaw=[&]()->float{
        if(settlements.player_settlement>=0&&settlements.player_settlement<settlements.count()){
            const Settlement*hs=settlements.get(settlements.player_settlement);
            if(hs)return std::atan2(hs->y-spawn_y,hs->x-spawn_x);
        }
        const float e=40.0f;
        float gx=bp_shore_dist(spawn_x+e,spawn_y,(int)world_seed)-bp_shore_dist(spawn_x-e,spawn_y,(int)world_seed);
        float gy=bp_shore_dist(spawn_x,spawn_y+e,(int)world_seed)-bp_shore_dist(spawn_x,spawn_y-e,(int)world_seed);
        if(std::hypot(gx,gy)<1e-4f)return std::atan2(-spawn_y,-spawn_x);
        return std::atan2(gy,gx);
    };
    BlockAtlas atlas;
    bp_load_atlas(ren, atlas);
    SDL_Texture *hand = bp_make_minecraft_skin(ren);
    SDL_Texture *axe = bp_make_axe_texture(ren);
    SDL_Texture *shovelHeld = load(ren,"shovel_held.bmp");
    SDL_Texture *soilTex = load(ren,"tilled_soil.bmp");
    SDL_Texture *npcSheet = load(ren,"npc_sheet.bmp");
    SDL_Texture *npcSilhouette = load(ren,"npc_silhouette.bmp");
    SDL_Texture *npcSheetMingland = load(ren,"npc_sheet_mingland.bmp");
    SDL_Texture *npcSheetCance = load(ren,"npc_sheet_cance.bmp");
    SDL_Texture *npcSheetKrain = load(ren,"npc_sheet_krain.bmp");
    SDL_Texture *npcSheetTortugal = load(ren,"npc_sheet_tortugal.bmp");
    npcs.set_faction_sheets(npcSheetMingland,npcSheetCance,npcSheetKrain,npcSheetTortugal);
    npcs.set_moustache_sheets(make_moustache_sheet(ren,"npc_sheet_mingland.bmp"),
                              make_moustache_sheet(ren,"npc_sheet_cance.bmp"),
                              make_moustache_sheet(ren,"npc_sheet_krain.bmp"),
                              make_moustache_sheet(ren,"npc_sheet_tortugal.bmp"));
    PlayerDiplomacy diplomacy;
    diplomacy.setPlayer(settlements.player_faction);
    worldmap.set_player_faction(settlements.player_faction);
    worldmap.set_settlements(&settlements);
    worldmap.set_diplomacy(&diplomacy);
    worldmap.set_faction_sheets(npcSheetMingland,npcSheetCance,npcSheetKrain,npcSheetTortugal);
    npcs.set_diplomacy(&diplomacy,settlements.player_faction);
    // A diplomatic message sent by another European power (war declaration or
    // alliance proposal): its pigeon flies to the player's settlement, the
    // popup shows, and then the pigeon flies back to where it came from.
    // (Never drawn on the map: the map only shows the player's own pigeons.)
    struct IncomingWar { int faction=0; float from_x=0,from_y=0,to_x=0,to_y=0,t=0,dur=1; int phase=0; int kind=0; };
    IncomingWar incoming;
    // NPC<->NPC diplomatic pigeons (war declarations, alliance proposals and
    // allies joining a war): same travel time, invisible on the map like the
    // NPC's pigeon to the player.
    struct NpcPigeon { int from=0,to=0; float from_x=0,from_y=0,to_x=0,to_y=0,t=0,dur=1; int kind=0; };
    std::vector<NpcPigeon> npc_pigeons;
    bool war_popup=false;int war_popup_faction=0;int war_popup_kind=0;
    uint32_t diplo_rng=(uint32_t)world_seed*2654435761u+1013904223u;
    auto diplo_rand=[&]()->float{diplo_rng=diplo_rng*1664525u+1013904223u;return (float)(diplo_rng>>8)*(1.0f/16777216.0f);};
    // border troops of A : B summed over the settlements whose territories touch
    auto border_warriors=[&](int A,int B,const std::vector<std::pair<int,int>>&bp,int&wa,int&wb){
        wa=0;wb=0;
        for(auto&pr:bp){
            const Settlement*s1=settlements.get(pr.first),*s2=settlements.get(pr.second);
            if(!s1||!s2)continue;
            if(s1->faction==A&&s2->faction==B){wa+=npcs.warriors_at(pr.first);wb+=npcs.warriors_at(pr.second);}
            else if(s2->faction==A&&s1->faction==B){wa+=npcs.warriors_at(pr.second);wb+=npcs.warriors_at(pr.first);}
        }
    };
    // 2:1 +50%, >=3:1 +80%, 1:2 -50%, <=1:3 -80%
    auto ratio_mod=[&](int wa,int wb)->float{
        float ratio=(wb>0)?((float)wa/(float)wb):(wa>0?99.0f:1.0f);
        if(ratio>=3.0f)return 0.80f; if(ratio>=2.0f)return 0.50f;
        if(ratio<=1.0f/3.0f)return -0.80f; if(ratio<=0.50f)return -0.50f;
        return 0.0f;
    };
    auto diplo_roll=[&]()->float{
        if(const char*wr=std::getenv("BP_WAR_ROLL"))return (float)std::atof(wr);
        return diplo_rand();
    };
    if(const char*o0=std::getenv("BP_OPINION")){
        int v=std::atoi(o0);
        bool has[5]={false,false,false,false,false};
        for(int i=0;i<settlements.count();i++){const Settlement*s=settlements.get(i);if(s&&s->faction>=1&&s->faction<=FACTION_KINDS)has[s->faction]=true;}
        for(int a=1;a<=FACTION_KINDS;a++)for(int b=a+1;b<=FACTION_KINDS;b++)
            if(has[a]&&has[b])diplomacy.setOpinionBetween(a,b,v);
    }
    if(std::getenv("BP_ALLIANCE")&&settlements.rival_settlement>=0){
        const Settlement*rs=settlements.get(settlements.rival_settlement);
        if(rs)diplomacy.makeAllianceBetween(settlements.player_faction,rs->faction);
    }
    SDL_Texture *weaponTex[5]={load(ren,"weapon_47.bmp"),load(ren,"weapon_48.bmp"),load(ren,"weapon_49.bmp"),load(ren,"weapon_50.bmp"),load(ren,"weapon_161.bmp")};
    SDL_Texture *bananaIcon = load(ren,"banana32.bmp");
    SDL_Texture *orchardIcon = load(ren,"map_icons/orchard.bmp");
    SDL_Texture *cocoaIcon = load(ren,"cocoa32.bmp");
    std::map<int,SDL_Texture*> blockTex;
    for(int id:{ITEM_WOOD,ITEM_IRONWOOD,ITEM_TROPICAL_WOOD,ITEM_BLACKWOOD,ITEM_REDWOOD,
                ITEM_BLOSSOMWOOD,ITEM_LILACWOOD,ITEM_GOLDENWOOD,ITEM_TEALWOOD,
                ITEM_MEADOWWOOD,ITEM_EVERGREENWOOD,ITEM_AMBERWOOD,ITEM_SUNWOOD,
                ITEM_SKYWOOD,ITEM_NIGHTWOOD,ITEM_DARK_OAK,ITEM_DARK_REDWOOD,
                ITEM_LIGHT_BIRCH,ITEM_APRICOTWOOD,ITEM_COPPERWOOD,ITEM_WISTERIAWOOD,
                ITEM_ROSEWOOD,ITEM_IVORYWOOD,ITEM_WALNUT,ITEM_CORALWOOD})
        blockTex[id]=bp_make_item_texture(ren,id);
    for(int id=ITEM_SANDSTONE;id<=ITEM_BRECCIA;id++)
        blockTex[id]=bp_make_item_texture(ren,id);
    for(int id=ITEM_TERRACOTTA;id<=ITEM_BLACK_CLAY;id++)
        blockTex[id]=bp_make_item_texture(ren,id);
    IconMask tobaccoMask=load_icon_mask("item_icons/7.bmp");
    {IconMask medMask=load_icon_mask("item_icons/162.bmp");
     npcs.set_medicine_visual(item_icon_tex(ren,ITEM_MEDICINE),medMask.alpha,medMask.w,medMask.h);}
    {IconMask pomeMask=load_icon_mask("item_icons/90.bmp");
     npcs.set_pomegranade_visual(item_icon_tex(ren,ITEM_POMEGRENADE),pomeMask.alpha,pomeMask.w,pomeMask.h);}
    SDL_Texture *portrait = nullptr;
    SDL_Surface *psurf = SDL_LoadBMP("settlewest_player_portrait.bmp");
    if(psurf){portrait=SDL_CreateTextureFromSurface(ren,psurf);SDL_FreeSurface(psurf);}
    if(!portrait) portrait = bp_make_player_topdown(ren);
    auto item_icon=[&](int id,const SDL_Rect&rr){
        if(id==0)return;
        SDL_Rect r=rr;
        if(id==ITEM_AXE && axe){SDL_RenderCopy(ren,axe,nullptr,&r);return;}
        if(id>=ITEM_HELMET&&id<=ITEM_LEGGINGS){
            float u=r.w/16.0f;
            auto box=[&](int x,int y,int w,int h,Uint8 cr,Uint8 cg,Uint8 cb){
                SDL_Rect q{(int)(r.x+x*u),(int)(r.y+y*u),(int)(w*u+0.8f),(int)(h*u+0.8f)};
                SDL_SetRenderDrawColor(ren,cr,cg,cb,255);SDL_RenderFillRect(ren,&q);
            };
            const Uint8 L[3]={198,202,210},M[3]={142,146,154},D[3]={76,80,88};
            if(id==ITEM_HELMET){
                box(4,2,8,2,L[0],L[1],L[2]); box(2,4,12,4,M[0],M[1],M[2]);
                box(1,8,3,5,D[0],D[1],D[2]); box(12,8,3,5,D[0],D[1],D[2]);
                box(4,8,8,5,D[0],D[1],D[2]); box(5,4,6,1,L[0],L[1],L[2]);
            }else if(id==ITEM_CHESTPLATE){
                box(2,3,4,3,M[0],M[1],M[2]); box(10,3,4,3,M[0],M[1],M[2]);
                box(4,3,8,10,M[0],M[1],M[2]); box(4,4,8,2,L[0],L[1],L[2]);
                box(6,2,4,2,D[0],D[1],D[2]); box(4,11,8,2,D[0],D[1],D[2]);
                box(8,5,1,6,L[0],L[1],L[2]);
            }else if(id==ITEM_GAUNTLETS){
                box(1,4,5,3,L[0],L[1],L[2]); box(1,7,5,6,M[0],M[1],M[2]); box(1,11,5,2,D[0],D[1],D[2]);
                box(10,4,5,3,L[0],L[1],L[2]); box(10,7,5,6,M[0],M[1],M[2]); box(10,11,5,2,D[0],D[1],D[2]);
            }else{
                box(3,2,10,3,M[0],M[1],M[2]); box(4,3,8,2,L[0],L[1],L[2]);
                box(3,5,4,9,M[0],M[1],M[2]); box(9,5,4,9,M[0],M[1],M[2]);
                box(3,12,4,2,D[0],D[1],D[2]); box(9,12,4,2,D[0],D[1],D[2]); box(7,5,2,5,D[0],D[1],D[2]);
            }
            return;
        }
        if(id>=ITEM_TOBACCO){
            SDL_Texture*t=item_icon_tex(ren,id);
            if(t){SDL_RenderCopy(ren,t,nullptr,&r);return;}
        }
        if(is_wood_item(id)){
            static std::map<int,SDL_Texture*> woodIcons;
            auto it=woodIcons.find(id);
            if(it==woodIcons.end()){SDL_Texture*t=bp_make_item_texture(ren,id);woodIcons[id]=t;it=woodIcons.find(id);}
            if(it!=woodIcons.end()){SDL_RenderCopy(ren,it->second,nullptr,&r);return;}
        } else if(id==ITEM_BANANAS && bananaIcon){
            SDL_RenderCopy(ren,bananaIcon,nullptr,&r);
        } else if(id==ITEM_BANANAS){
            static const char* art[16]={
                "................",
                "................",
                "..........Y.....",
                ".........YYY....",
                "........YYYYY...",
                ".......YYYYY....",
                "......YYYYY.....",
                ".....YYYYY......",
                "....YYYYY.......",
                "...YYYYY........",
                "...YYYY.........",
                "...YYY..........",
                "...YYY..........",
                "....YYY.........",
                ".....DD.........",
                "................"};
            float u=r.w/16.0f;
            for(int y=0;y<16;y++)for(int x=0;x<16;x++){
                char c=art[y][x];if(c=='.')continue;
                Uint8 cr=242,cg=202,cb=54;
                if(c=='D'){cr=104;cg=70;cb=20;}
                if(c=='H'){cr=255;cg=236;cb=112;}
                SDL_Rect q{(int)(r.x+x*u),(int)(r.y+y*u),(int)(u+0.9f),(int)(u+0.9f)};
                SDL_SetRenderDrawColor(ren,cr,cg,cb,255);SDL_RenderFillRect(ren,&q);
            }
            // A single bright edge along the inside of the curve.
            SDL_SetRenderDrawColor(ren,255,238,128,255);
            for(int i=0;i<6;i++){SDL_Rect q{(int)(r.x+(7+i*0.45f)*u),(int)(r.y+(5+i)*u),(int)(1.6f*u),(int)(u)};SDL_RenderFillRect(ren,&q);}
        } else if(id==ITEM_COCOA && cocoaIcon){
            SDL_RenderCopy(ren,cocoaIcon,nullptr,&r);
        } else if(id==ITEM_COCOA){
            static const char* art[16]={
                "................",
                "................",
                "...WW...WW...WW.",
                "..WWWW.WWWW.WWWW",
                "..WWWW.WWWW.WWWW",
                "..WWWW.WWWW.WWWW",
                "..WWWW.WWWW.WWWW",
                "...WW...WW...WW.",
                "................",
                "................",
                "................",
                "................",
                "................",
                "................",
                "................",
                "................"};
            float u=r.w/16.0f;
            for(int y=0;y<16;y++)for(int x=0;x<16;x++){
                char c=art[y][x];if(c=='.')continue;
                Uint8 cr=246,cg=242,cb=226;
                if(c=='G'){cr=190;cg=184;cb=166;}
                SDL_Rect q{(int)(r.x+x*u),(int)(r.y+y*u),(int)(u+0.9f),(int)(u+0.9f)};
                SDL_SetRenderDrawColor(ren,cr,cg,cb,255);SDL_RenderFillRect(ren,&q);
            }
            // Soft grey shading on the lower half of each bean.
            SDL_SetRenderDrawColor(ren,206,200,184,255);
            for(int b=0;b<3;b++){
                SDL_Rect q{(int)(r.x+(2+b*4)*u),(int)(r.y+6*u),(int)(4*u),(int)(u)};SDL_RenderFillRect(ren,&q);
            }
        }
    };
    log_hand();
    int selected = 0;
    int last_axe_level=0;
    float level_fx=0.0f, level_fx_life=1.4f;
    int level_fx_level=0;
    bool inventory = false;
    bool research_open = std::getenv("BP_RESEARCH")!=nullptr;
    int research_open_state_cache_rn=0;float research_open_state_cache_rs=0.0f;
    ResearchSystem research;
    if(std::getenv("BP_UNLOCK_SNIPER"))research.debugComplete("sniper_soldiers");
    if(std::getenv("BP_UNLOCK_MEDIC"))research.debugComplete("combat_medics");
    if(std::getenv("BP_UNLOCK_GRENADIER"))research.debugComplete("grenadier");
    ResearchUi rui;
    if(const char*z=std::getenv("BP_RESEARCH_ZOOM"))rui.zoom=std::clamp((float)std::atof(z),0.3f,3.0f);
    if(research_open)research_fit_view(rui,W,H);
    bool rui_panning=false;int rui_px=0,rui_py=0;float rui_camx0=0,rui_camy0=0;
    bool crafting = false;
    bool workbench_menu = false;
    int wb_scroll=0;
    bool chest_menu=false;
    int open_chest=-1;
    bool npc_menu=false;
    int open_npc=-1;
    bool jobs_menu=false;int jobs_si=-1;
    bool field_menu=false;int field_si=-1;int field_crop=0;
    int build_page=0;   // 0 = root (Construction / Production), 1 = production, 2 = construction
    int wall_tool=-1;bool house_tool=false;int house_rot=0;bool house_rot_manual=false;bool wall_drag=false,wall_erase=false,wall_drag_moved=false;int wall_start_tx=0,wall_start_ty=0;
    bool market_menu=false;int market_selected=0,market_scroll=0;int market_tab=0;int recruit_counter=0;
    int market_drag_zone=-1,market_drag_slot=-1,market_drag_id=0,market_drag_count=0,market_drag_grade=-1;
    float field_cam_x=0,field_cam_y=0,field_zoom=1.0f;int field_tool=-1;bool field_drag=false,field_erase=false,field_drag_moved=false;int field_start_tx=0,field_start_ty=0;
    int field_sel_group=-1,field_sel_tx=0,field_sel_ty=0;
    int npc_drag_zone=-1,npc_drag_idx=-1,npc_drag_id=0,npc_drag_count=0,npc_drag_grade=-1;
    int chest_held_id=0,chest_held_count=0,chest_held_grade=-1,chest_from_zone=-1,chest_from_idx=-1;
    int inv[32]={ITEM_HELMET,ITEM_CHESTPLATE,ITEM_GAUNTLETS,ITEM_LEGGINGS};
    int inv_count[32]={1,1,1,1};
    int inv_grade[32];for(int i=0;i<32;i++)inv_grade[i]=-1;
    int inv_adur[32]={5,5,5,5,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
    int armor_dur[4]={0,0,0,0}; // 0 helmet,1 chestplate,2 gauntlets,3 leggings (0=empty)
    int hotbar[8]={ITEM_AXE,0,0,0,0,0,0,0};
    bool creative=std::getenv("BP_CREATIVE")!=nullptr;
    int hotbar_count[8]={1,0,0,0,0,0,0,0};
    int hotbar_adur[8]={0,0,0,0,0,0,0,0};
    int hotbar_grade[8];for(int i=0;i<8;i++)hotbar_grade[i]=-1;
    RangedSystem ranged;WeaponState wstate;
    BlockWorld blocks;
    WorkbenchSystem workbenches;
    pigeons.set_workbenches(&workbenches);
    npcs.set_workbenches(&workbenches);
    npcs.set_blocks(&blocks);
    ChestSystem chests(world_seed);
    worldmap.set_chests(&chests);
    worldmap.set_npcs(&npcs);
    DeliverySystem deliveries;
    deliveries.set_systems(&settlements,&chests,&ship,&horses);
    worldmap.set_delivery(&deliveries);
    npcs.set_chests(&chests);
    npcs.set_delivery(&deliveries);
    npcs.set_ship(&ship);
    npcs.set_horses(&horses);
    horses.set_settlements(&settlements);
    horses.set_workbenches(&workbenches);
    horses.set_blocks(&blocks);
    horses.set_chests(&chests);
    ship.set_market(&markets,settlements.player_faction);
    npcs.set_market(&markets);
    npcs.set_player_armor(armor_dur);
    FarmingSystem farms;
    auto add_drop=[&](int id,int amount,int grade=-1){
        int left=amount;
        if(is_armor_item(id)){
            while(left>0){
                bool placed=false;
                for(int i=0;i<8;i++)if(hotbar[i]==0){hotbar[i]=id;hotbar_count[i]=1;hotbar_grade[i]=-1;hotbar_adur[i]=5;left--;placed=true;break;}
                if(!placed)for(int i=0;i<32;i++)if(inv[i]==0){inv[i]=id;inv_count[i]=1;inv_grade[i]=-1;inv_adur[i]=5;left--;placed=true;break;}
                if(!placed)break;
            }
            return;
        }
        auto mergeg=[&](int &g,int oldc,int n){if(grade>=0){if(g<0)g=grade;else g=quality_merge(g,oldc,grade,n);}};
        // Fill existing stacks up to 100, hotbar first.
        for(int i=0;i<8&&left>0;i++)if(hotbar[i]==id&&hotbar_count[i]<100){int n=std::min(left,100-hotbar_count[i]);mergeg(hotbar_grade[i],hotbar_count[i],n);hotbar_count[i]+=n;left-=n;}
        for(int i=0;i<32&&left>0;i++)if(inv[i]==id&&inv_count[i]<100){int n=std::min(left,100-inv_count[i]);mergeg(inv_grade[i],inv_count[i],n);inv_count[i]+=n;left-=n;}
        // Then empty hotbar slots, then inventory slots, one 100-cap stack each.
        for(int i=0;i<8&&left>0;i++)if(hotbar[i]==0){int n=std::min(left,100);hotbar[i]=id;hotbar_count[i]=n;hotbar_grade[i]=grade;left-=n;}
        for(int i=0;i<32&&left>0;i++)if(inv[i]==0){int n=std::min(left,100);inv[i]=id;inv_count[i]=n;inv_grade[i]=grade;left-=n;}
    };
    auto add_armor_dur=[&](int id,int dur)->bool{
        if(!is_armor_item(id))return false;
        if(dur<=0)dur=5;
        for(int i=0;i<8;i++)if(hotbar[i]==0){hotbar[i]=id;hotbar_count[i]=1;hotbar_grade[i]=-1;hotbar_adur[i]=dur;return true;}
        for(int i=0;i<32;i++)if(inv[i]==0){inv[i]=id;inv_count[i]=1;inv_grade[i]=-1;inv_adur[i]=dur;return true;}
        return false;
    };
    auto count_item=[&](int id){
        int n=0;for(int i=0;i<8;i++)if(hotbar[i]==id)n+=hotbar_count[i];
        for(int i=0;i<32;i++)if(inv[i]==id)n+=inv_count[i];return n;
    };
    auto consume_item=[&](int id,int amount){
        int left=amount;
        for(int i=0;i<8&&left>0;i++)if(hotbar[i]==id){int n=std::min(left,hotbar_count[i]);hotbar_count[i]-=n;left-=n;if(hotbar_count[i]<=0){hotbar[i]=0;hotbar_count[i]=0;}}
        for(int i=0;i<32&&left>0;i++)if(inv[i]==id){int n=std::min(left,inv_count[i]);inv_count[i]-=n;left-=n;if(inv_count[i]<=0){inv[i]=0;inv_count[i]=0;}}
    };
    auto consume_selected=[&](){
        if(creative)return;
        hotbar_count[selected]--;if(hotbar_count[selected]<=0){hotbar[selected]=0;hotbar_count[selected]=0;}
    };
    // Ship recruitment: pay coins from the player's inventory, the new soldier
    // spawns next to the ship (on the shore) and marches home to the colony.
    // kind: 0 = infantryman (100), 1 = team commander (300), 2 = sniper (150,
    // only hireable once SNIPER SOLDIERS is researched).
    auto sniper_unlocked=[&]()->bool{
        int i=research.indexOf("sniper_soldiers");
        return i>=0&&research.state(i)==3;
    };
    auto medic_unlocked=[&]()->bool{
        int i=research.indexOf("combat_medics");
        return i>=0&&research.state(i)==3;
    };
    auto grenadier_unlocked=[&]()->bool{
        int i=research.indexOf("grenadier");
        return i>=0&&research.state(i)==3;
    };
    // Which recruitment cards are shown, in order (top to bottom).
    auto recruit_cards=[&]()->std::vector<int>{
        std::vector<int> v={0,1};
        if(sniper_unlocked())v.push_back(2);
        if(medic_unlocked())v.push_back(3);
        if(grenadier_unlocked())v.push_back(4);
        return v;
    };
    // Card layout: 5 cards need a tighter pitch to fit above the hint line.
    auto recruit_pitch=[&](size_t n)->int{return n>=5?106:124;};
    auto recruit_height=[&](size_t n)->int{return n>=5?98:110;};
    auto do_recruit=[&](int kind)->bool{
        if(kind==2&&!sniper_unlocked())return false;
        if(kind==3&&!medic_unlocked())return false;
        if(kind==4&&!grenadier_unlocked())return false;
        int cost=kind==1?300:(kind==2?150:(kind==4?150:(kind==3?125:100)));
        if(count_item(ITEM_COIN)<cost)return false;
        if(settlements.player_settlement<0)return false;
        consume_item(ITEM_COIN,cost);
        float sx=ship.anchor_x(),sy=ship.anchor_y();
        bp_clamp_inland(sx,sy,(int)world_seed,320.0f);
        float ang=recruit_counter*1.31f;recruit_counter++;
        float ox=sx+std::cos(ang)*90.0f,oy=sy+std::sin(ang)*90.0f;
        bp_clamp_inland(ox,oy,(int)world_seed,260.0f);
        std::string nm=(kind==1?std::string("TEAM COMMANDER"):(kind==2?("SNIPER "+std::to_string(recruit_counter)):(kind==3?("MEDIC "+std::to_string(recruit_counter)):(kind==4?("GRENADIER "+std::to_string(recruit_counter)):("INFANTRYMAN "+std::to_string(recruit_counter))))));
        npcs.spawn_player_unit(ox,oy,settlements.player_settlement,settlements.player_faction,kind,nm);
        if(std::getenv("BP_TRACE"))fprintf(stderr,"RECRUIT %s at %.0f %.0f (cost %d coins)\n",nm.c_str(),ox,oy,cost);
        return true;
    };
    auto add_harvest=[&](const PlantHarvest&ph){
        auto A=[&](int id,int n){if(id&&n>0)add_drop(id,n);};
        int k=ph.kind,s=ph.stage;
        if(k>=12&&k<=17){ // flowers; honeyflower gives honeycomb + raw honey
            if(k==17){
                A(ITEM_HONEYCOMB,1+(s>=2?1:0));
                A(ITEM_RAW_HONEY,2+s+(std::rand()%2));
            } else {
                static const int fl[5]={ITEM_ROSE,ITEM_TULIP,ITEM_VIOLET,ITEM_DAISY,ITEM_POPPY};
                A(fl[k-12],1+s);
            }
        } else if(k==6){A(ITEM_COTTON,5+(std::rand()%6));A(ITEM_COTTON_SEED,1+(std::rand()%3));}
        else if(k==0){A(ITEM_BREAD,1+(std::rand()%3));A(ITEM_WHEAT,1+(std::rand()%3));A(ITEM_WHEAT_SEED,1+(s>=2?1:0));}
        else if(k==2){A(ITEM_BERRIES,2+(std::rand()%4));A(ITEM_BERRY_SEED,1+(s>=2?1:0));}
        else if(k==4){A(ITEM_CACTUS_FRUIT,1+(std::rand()%2));A(ITEM_CACTUS_SEED,1+(s>=2?1:0));}
        else if(k==8){A(ITEM_HARDBERRIES,1+(std::rand()%2));A(ITEM_HARDBERRY_SEED,1+(s>=2?1:0));}
        else if(k==10){A(ITEM_BANANAS,1+(std::rand()%2));A(ITEM_BANANA_SEED,1+(s>=2?1:0));}
        else if(k==1){A(ITEM_TOBACCO,1+s+(std::rand()%2));A(ITEM_SEED_BAG,1);}
        else if(k==3){A(ITEM_RED_MUSHROOM,1+s+(std::rand()%2));A(ITEM_MUSHROOM_SPORE,1);}
        else if(k==5){A(ITEM_AGAVE,1+s+(std::rand()%2));A(ITEM_AGAVE_SEED,1);}
        else if(k==7){A(ITEM_CHILI,1+s+(std::rand()%2));A(ITEM_CHILI_SEED,1);}
        else if(k==9){A(ITEM_PIPELEAF,1+s+(std::rand()%2));A(ITEM_PIPELEAF_SEED,1);}
        else if(k==11){A(ITEM_COCOA,1+s+(std::rand()%2));A(ITEM_COCOA_SEED,1);}
    };
    auto add_farm_yield=[&](int kind,float farming_skill){
        auto A=[&](int id,int n){if(id&&n>0)add_drop(id,n,is_leaf_item(id)?leaf_grade(farming_skill):-1);};
        int seed=0;static const int seeds[22]={33,9,10,11,12,13,15,17,19,21,22,23,0,0,0,0,26,24,87,88,92,93};
        if(kind>=0&&kind<22)seed=seeds[kind];
        if(kind==6){A(ITEM_COTTON,5+(std::rand()%6));A(ITEM_COTTON_SEED,1+(std::rand()%3));return;}
        if(kind==1){A(ITEM_TOBACCO,3+(std::rand()%4));A(seed,2+(std::rand()%4));return;}
        if(kind==3){A(ITEM_RED_MUSHROOM,3+(std::rand()%4));A(seed,2+(std::rand()%4));return;}
        if(kind==5){A(ITEM_AGAVE,3+(std::rand()%4));A(seed,2+(std::rand()%4));return;}
        if(kind==7){A(ITEM_CHILI,3+(std::rand()%4));A(seed,2+(std::rand()%4));return;}
        if(kind==8){A(ITEM_HARDBERRIES,2+(std::rand()%3));A(seed,2+(std::rand()%4));return;}
        if(kind==9){A(ITEM_PIPELEAF,3+(std::rand()%4));A(seed,2+(std::rand()%4));return;}
        if(kind==10){A(ITEM_BANANAS,1+(std::rand()%2));A(seed,1+(std::rand()%3));return;}
        if(kind==11){A(ITEM_COCOA,1+(std::rand()%2));A(seed,1+(std::rand()%3));return;}
        if(kind==0){A(ITEM_BREAD,1+(std::rand()%3));A(ITEM_WHEAT,1+(std::rand()%3));A(seed,1+(std::rand()%3));return;}
        if(kind==2){A(ITEM_BERRIES,2+(std::rand()%4));A(seed,1+(std::rand()%3));return;}
        if(kind==4){A(ITEM_CACTUS_FRUIT,1+(std::rand()%2));A(seed,1+(std::rand()%3));return;}
        if(kind==18){A(ITEM_BLACKBERRY,2+(std::rand()%4));A(seed,1+(std::rand()%3));return;}
        if(kind==19){A(ITEM_BLACK_RESIN,2+(std::rand()%3));A(seed,1+(std::rand()%3));return;}
        if(kind==20){A(ITEM_BOOM_BERRY,2+(std::rand()%4));A(seed,1+(std::rand()%3));return;}
        if(kind==21){A(ITEM_POMEGRENADE,2+(std::rand()%3));A(seed,1+(std::rand()%3));return;}
        if(kind==16||kind==17){if(seed)A(seed,1+(std::rand()%3));}
    };
    auto wood_total=[&](){
        int total=0;
        for(int i=0;i<8;i++)if(is_wood_item(hotbar[i]))total+=hotbar_count[i];
        for(int i=0;i<32;i++)if(is_wood_item(inv[i]))total+=inv_count[i];
        return total;
    };
    auto take_wood=[&](int need){
        if(wood_total()<need)return false;
        int left=need;
        for(int i=0;i<8&&left>0;i++)if(is_wood_item(hotbar[i])){int n=std::min(left,hotbar_count[i]);hotbar_count[i]-=n;left-=n;if(hotbar_count[i]<=0){hotbar[i]=0;hotbar_count[i]=0;}}
        for(int i=0;i<32&&left>0;i++)if(is_wood_item(inv[i])){int n=std::min(left,inv_count[i]);inv_count[i]-=n;left-=n;if(inv_count[i]<=0){inv[i]=0;inv_count[i]=0;}}
        return true;
    };
    int drag_zone=-1, drag_idx=-1, mouse_x=W/2, mouse_y=H/2;
    float world_clock=0.0f;
    if(const char*c0=std::getenv("BP_CLOCK0"))world_clock=std::fmod((float)std::atof(c0),900.0f);
    Player p; bool run=true; bool capture=true; bool jumpLatch=false; bool paused=false;
    auto both_arms=[&](){return p.arm_cut[0]&&p.arm_cut[1];};
    auto one_arm=[&](){return p.arm_cut[0]!=p.arm_cut[1];};
    // Grenade throw: the projectile flies exactly where the crosshair points on
    // the ground (looking straight down drops it right under the player).
    // Works for MEDICINE (healing) and POMEGRANADE (explosive).
    auto throw_grenade=[&](bool pome,float charge=1.0f){
        float ez=p.z+(p.crouch?38.0f:56.0f);
        float cp=std::cos(p.pitch),sp=std::sin(p.pitch);
        float dx=std::cos(p.yaw)*cp, dy=std::sin(p.yaw)*cp, dz=sp;
        float tx,ty;
        if(dz<-0.001f){
            float t=-ez/dz;
            if(t>4000.0f)t=4000.0f;
            tx=p.x+dx*t;ty=p.y+dy*t;
        } else {
            // looking level or up: land at max range straight ahead
            tx=p.x+std::cos(p.yaw)*1200.0f;ty=p.y+std::sin(p.yaw)*1200.0f;
        }
        // Full charge keeps the old long throw; partial charge scales distance
        // down toward the player's feet.
        float gdx=tx-p.x,gdy=ty-p.y,gd=std::hypot(gdx,gdy);
        float ch=std::clamp(charge,0.0f,1.0f);
        float scaled=gd*(0.10f+0.90f*ch);
        if(gd>1e-4f){tx=p.x+gdx/gd*scaled;ty=p.y+gdy/gd*scaled;}
        if(pome)npcs.player_throw_pome(p.x,p.y,ez-10.0f,tx,ty,settlements.player_faction);
        else npcs.player_throw_heal(p.x,p.y,ez-10.0f,tx,ty,settlements.player_faction);
        if(std::getenv("BP_TRACE"))fprintf(stderr,"PLAYER throws %s charge=%.2f -> %.0f %.0f (dz %.2f)\n",pome?"pomegranade":"medicine",ch,tx,ty,dz);
    };
    auto throw_medicine=[&](){throw_grenade(false);};
    auto teleport_to_biome=[&](int wanted){
        // Debug teleport: find the matching land tile nearest the player and
        // jump there.  Scans the whole bounded map on a regular lattice.
        float bx=0,by=0,bd=1e30f;bool found=false;
        for(float y=-BP_WORLD_HALF;y<=BP_WORLD_HALF;y+=24000.0f/BP_WORLD_SCALE)
            for(float x=-BP_WORLD_HALF;x<=BP_WORLD_HALF;x+=24000.0f/BP_WORLD_SCALE){
                if(bp_shore_dist(x,y,(int)world_seed)<600.0f)continue;
                GroundSample g;bp_ground_sample(x,y,(int)world_seed,0,0,0,&g);
                if(g.biome!=wanted)continue;
                float d=std::hypot(x-p.x,y-p.y);
                if(d<bd){bd=d;bx=x;by=y;found=true;}
            }
        if(!found)return false;
        p.x=bx;p.y=by;p.z=0.0f;p.vz=0.0f;p.pitch=-0.18f;
        stones.ensure_around(p.x,p.y,3200.0f);
        clays.ensure_around(p.x,p.y,3200.0f);
        return true;
    };
    int pause_page=0,pause_hover=-1;bool volume_drag=false;float master_volume=1.0f;
    bool riding=false;
    bool player_blocking=false,player_block_exhausted=false;
    float player_stagger=0.0f,player_knock_left=0.0f,player_knock_dx=0.0f,player_knock_dy=0.0f;
    bool game_over=false,restart_game=false;
    bool naming_open=false;int naming_si=-1;std::string naming_text,naming_placeholder;int captured_count=0;

    bool loaded=false;
    if(choice.load){
        loaded=load_game(save_path(game_slot),p,hotbar,hotbar_count,inv,inv_count,selected,wstate,captured_count,world_clock,world_seed,blocks,workbenches,chests,farms,settlements,npcs,ship,horses,deliveries,stones,clays,hotbar_grade,inv_grade,markets,worldmap,armor_dur,hotbar_adur,inv_adur);
        if(loaded){
            npcs.recount_jobs();
            place_home_shore();   // ship always floats parallel in front of the home settlement
        }
        /* a corrupt or pre-v22 (old-world) slot falls back to a fresh world */
    }
    // A new game starts on the shore right in front of the home settlement,
    // facing the camp, with the ship anchored parallel just offshore.
    if(!loaded){
        p.x=spawn_x;p.y=spawn_y;p.z=0.0f;p.vz=0.0f;
        if(settlements.player_settlement>=0&&settlements.player_settlement<settlements.count()){
            const Settlement*hs=settlements.get(settlements.player_settlement);
            if(hs){p.yaw=std::atan2(hs->y-spawn_y,hs->x-spawn_x);p.pitch=-0.05f;}
        }else{p.yaw=landing_face_yaw();p.pitch=-0.05f;}
        if(creative){
            int pf=settlements.player_faction;
            const Settlement*oldp=settlements.player_settlement>=0?settlements.get(settlements.player_settlement):nullptr;
            float cx=oldp?oldp->x:spawn_x, cy=oldp?oldp->y:spawn_y;
            settlements.setup_creative_camp(pf,cx,cy);
            workbenches=WorkbenchSystem();
            chests=ChestSystem(world_seed);
            farms=FarmingSystem();
            blocks=BlockWorld();
            npcs.clear_all();
            p.x=cx+240.0f;p.y=cy;p.z=0.0f;p.vz=0.0f;p.yaw=3.14159265f;p.pitch=-0.05f;
            world_clock=300.0f;
            // Big square enclosure / saved camp template, in creative mode.
            {
                int acx=(int)std::floor(cx/32.0f),acy=(int)std::floor(cy/32.0f);
                CampTemplate ct;
                if(ct.load(camp_template_path())){
                    for(auto&w:ct.wbs)workbenches.place(acx+w.dx,acy+w.dy,w.bz,w.rot,w.kind);
                    for(auto&ch:ct.chests){
                        if(chests.place(acx+ch.dx,acy+ch.dy,ch.bz)){int ci=chests.count()-1;if(ChestEntity*ce=chests.get(ci))ce->filter=ch.filter;}
                    }
                    for(auto&bl:ct.blocks)blocks.place(acx+bl.dx,acy+bl.dy,bl.bz,bl.type);
                    if(!ct.fields.empty()){
                        if(Settlement*cs=settlements.get_mut(0)){
                            cs->fields.clear();cs->field_owner.clear();
                            for(auto&ft:ct.fields){
                                SettlementField f;f.tx=acx+ft.dx;f.ty=acy+ft.dy;f.type=ft.type;f.target_kind=ft.target;f.group=ft.group;f.span=ft.span;
                                f.active=true;f.tilled=true;f.age=181.0f;
                                f.kind=(f.type==1)?(f.span?(ft.target>=0?ft.target:cs->leaf_kind):-1):(ft.target>=0?ft.target:cs->food_kind);
                                cs->fields.push_back(f);cs->field_owner.push_back(-1);
                            }
                        }
                    }
                } else {
                    const int R=44;
                    for(int dx=-R;dx<=R;dx++){
                        workbenches.place(acx+dx,acy+R,0,0,8);
                        workbenches.place(acx+dx,acy-R,0,0,8);
                    }
                    for(int dy=-R+1;dy<=R-1;dy++){
                        workbenches.place(acx+R,acy+dy,0,1,8);
                        workbenches.place(acx-R,acy+dy,0,1,8);
                    }
                }
            }
            for(int i=0;i<8;i++){hotbar[i]=0;hotbar_count[i]=0;hotbar_grade[i]=-1;hotbar_adur[i]=0;}
            for(int i=0;i<32;i++){inv[i]=0;inv_count[i]=0;inv_grade[i]=-1;inv_adur[i]=0;}
            auto H=[&](int i,int id){hotbar[i]=id;hotbar_count[i]=100;hotbar_grade[i]=-1;};
            H(0,ITEM_AXE);H(1,ITEM_WALL);H(2,ITEM_BED);H(3,ITEM_WORKBENCH);
            H(4,ITEM_ARTISAN_TABLE);H(5,ITEM_BREWER_TABLE);H(6,ITEM_CHEST);H(7,ITEM_PIGEON_COOP);
            int ii=0;
            auto I=[&](int id){if(ii<32){inv[ii]=id;inv_count[ii]=100;inv_grade[ii]=-1;ii++;}};
            I(ITEM_WOOD);I(ITEM_IRONWOOD);I(ITEM_TROPICAL_WOOD);I(ITEM_BLACKWOOD);I(ITEM_REDWOOD);
            for(int id=ITEM_BLOSSOMWOOD;id<=ITEM_CORALWOOD;id++)I(id);
            I(ITEM_JOBS_POST);I(ITEM_HITCHING_POST);I(ITEM_CAMPFIRE);
            selected=1;
        } else {
        // ---- normal game setup ----
        // Starting supplies: axe, one campfire item, and ten loaves of bread.
        hotbar[0]=ITEM_AXE;hotbar_count[0]=1;hotbar_grade[0]=-1;
        hotbar[1]=ITEM_CAMPFIRE;hotbar_count[1]=1;hotbar_grade[1]=-1;
        hotbar[2]=ITEM_BREAD;hotbar_count[2]=10;hotbar_grade[2]=-1;
        CampTemplate tpl; bool has_tpl=tpl.load(camp_template_path());
        // ---- EUROPEAN FACTION CAMP: artisan + brewer tables, chests ---------
        // Ammo chest right next to the campfire, two work tables and two
        // storage chests, every tile checked free (no farm, no bed ring, no
        // existing chest/workbench).
        if(!has_tpl)
        for(int si=0;si<settlements.count();si++){
            const Settlement*rs=settlements.get(si);
            if(!rs||rs->faction<=0)continue;
            {
                int bx0=(int)std::floor(rs->x/32.0f),by0=(int)std::floor(rs->y/32.0f);
                float ring_tiles=(rs->ring+2.0f)*32.0f;
                auto near_object=[&](int tx,int ty)->bool{
                    // Keep at least one empty tile between chests/tables and
                    // away from fields, bedrolls and the campfire.
                    for(auto&f:rs->fields)if(std::abs(f.tx-tx)<=1&&std::abs(f.ty-ty)<=1)return true;
                    for(auto&b:rs->beds)if(std::hypot((tx+.5f)*32.0f-b.x,(ty+.5f)*32.0f-b.y)<80.0f)return true;
                    for(int ox=-1;ox<=1;ox++)for(int oy=-1;oy<=1;oy++){
                        if(chests.occupied(tx+ox,ty+oy))return true;
                        if(workbenches.occupied(tx+ox,ty+oy,0))return true;
                    }
                    return false;
                };
                auto tile_ok=[&](int tx,int ty,float min_r)->bool{
                    float wx=(tx+.5f)*32.0f,wy=(ty+.5f)*32.0f;
                    if(std::hypot(wx-rs->x,wy-rs->y)<min_r)return false;
                    if(near_object(tx,ty))return false;
                    return true;
                };
                auto find_tile=[&](float r0,float r1,float minr,int&ox,int&oy,bool two=false)->bool{
                    for(float r=r0;r<=r1;r+=0.5f)for(int a=0;a<24;a++){
                        float ang=a*6.2831853f/24.0f;
                        int tx=bx0+(int)std::lround(std::cos(ang)*r),ty=by0+(int)std::lround(std::sin(ang)*r);
                        if(!tile_ok(tx,ty,minr))continue;
                        if(two&&!tile_ok(tx+1,ty,minr))continue;
                        ox=tx;oy=ty;return true;
                    }
                    return false;
                };
                int tx,ty;
                // Ammo chest right next to the campfire.
                if(find_tile(2.0f,3.5f,70.0f,tx,ty)&&chests.place(tx,ty)){
                    if(ChestEntity*ce=chests.get(chests.count()-1))ce->filter=ITEM_AMMO;
                }
                if(find_tile(rs->ring+3.0f,rs->ring+18.0f,ring_tiles+40.0f,tx,ty,true))workbenches.place(tx,ty,0,0,1);
                if(find_tile(rs->ring+3.0f,rs->ring+18.0f,ring_tiles+40.0f,tx,ty,true))workbenches.place(tx,ty,0,0,2);
                // Storage chests: one per category (a chest holds one category
                // only), each primed with one unit so the category is fixed:
                // leaves, food/mash, seeds, finished goods, gold.
                auto cropFood=[](int k)->int{switch(k){case 0:return 8;case 2:return 29;case 4:return 30;case 8:return 18;case 10:return 5;case 7:return 16;case 17:return 28;case 18:return 84;case 20:return 89;default:return 0;}};
                auto cropLeaf=[](int k)->int{switch(k){case 1:return 7;case 3:return 31;case 5:return 32;case 7:return 16;case 9:return 20;case 11:return 6;case 16:return 25;case 19:return 85;case 21:return 90;default:return 0;}};
                auto cropSeed=[](int k)->int{switch(k){case 0:return 33;case 1:return 9;case 2:return 10;case 3:return 11;case 4:return 12;case 5:return 13;case 6:return 15;case 7:return 17;case 8:return 19;case 9:return 21;case 10:return 22;case 11:return 23;case 17:return 24;case 16:return 26;case 18:return 87;case 19:return 88;case 20:return 92;case 21:return 93;default:return 0;}};
                auto artisanOut=[](int leaf)->int{switch(leaf){case 7:return 54;case 31:return 55;case 20:return 56;case 6:return 57;case 25:return 58;case 85:return 94;case 89:return 95;default:return 54;}};
                int leafId=cropLeaf(rs->leaf_kind),foodId=cropFood(rs->food_kind),seedId=cropSeed(rs->food_kind);
                int primer[6]={leafId,foodId,seedId,artisanOut(leafId),ITEM_WOOD,ITEM_COIN};
                for(int k=0;k<6;k++){
                    if(!find_tile(rs->ring+2.0f,rs->ring+24.0f,ring_tiles+30.0f,tx,ty,false))continue;
                    if(!chests.place(tx,ty))continue;
                    int ci=chests.count()-1;
                    if(primer[k]>0&&chests.get(ci))chests.add(ci,primer[k],1,-1);
                    // Start the faction with 100 gold in its coin chest so the
                    // recruitment (5 coins per soldier) runs from the start.
                    if(k==5&&chests.get(ci))chests.add(ci,ITEM_COIN,100,-1);
                }
            }
        }
        if(has_tpl){
            // Stamp the saved creative camp template onto every European
            // starting camp, rotated so its seaward side faces that shore.
            auto seed_camp_chests=[&](const Settlement*rs){
                if(!rs)return;
                int ammo_ci=-1,first_empty=-1;
                std::vector<int> camp;
                for(int k=0;k<chests.count();k++){
                    const ChestEntity*c=chests.get(k);if(!c)continue;
                    float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;
                    if(std::hypot(cx-rs->x,cy-rs->y)>3000.0f)continue;
                    camp.push_back(k);
                    bool empty=true;for(int j=0;j<64;j++)if(c->ids[j]>0&&c->counts[j]>0){empty=false;break;}
                    if(c->filter==ITEM_AMMO)ammo_ci=k;
                    if(empty&&c->filter==0&&first_empty<0)first_empty=k;
                }
                if(camp.empty())return;
                if(ammo_ci<0&&first_empty>=0){first_empty=first_empty;if(ChestEntity*c=chests.get(first_empty))c->filter=ITEM_AMMO;}
                auto cropFood=[](int k)->int{switch(k){case 0:return 8;case 2:return 29;case 4:return 30;case 8:return 18;case 10:return 5;case 7:return 16;case 17:return 28;case 18:return 84;case 20:return 89;default:return 8;}};
                auto cropLeaf=[](int k)->int{switch(k){case 1:return 7;case 3:return 31;case 5:return 32;case 7:return 16;case 9:return 20;case 11:return 6;case 16:return 25;case 19:return 85;case 21:return 90;default:return 7;}};
                auto cropSeed=[](int k)->int{switch(k){case 0:return 33;case 1:return 9;case 2:return 10;case 3:return 11;case 4:return 12;case 5:return 13;case 6:return 15;case 7:return 17;case 8:return 19;case 9:return 21;case 10:return 22;case 11:return 23;case 17:return 24;case 16:return 26;case 18:return 87;case 19:return 88;case 20:return 92;case 21:return 93;default:return 33;}};
                auto artisanOut=[](int leaf)->int{switch(leaf){case 7:return 54;case 31:return 55;case 20:return 56;case 6:return 57;case 25:return 58;case 85:return 94;case 89:return 95;default:return 54;}};
                int leafId=cropLeaf(rs->leaf_kind),foodId=cropFood(rs->food_kind),seedId=cropSeed(rs->food_kind);
                int primer[6]={leafId,foodId,seedId,artisanOut(leafId),ITEM_WOOD,ITEM_COIN};
                auto camp_has=[&](int item){
                    for(int k:camp){const ChestEntity*c=chests.get(k);if(c&&chests.count_of(k,item)>0)return true;}
                    return false;
                };
                for(int q=0;q<6;q++){
                    int item=primer[q];if(item<=0||camp_has(item))continue;
                    int ci=-1;
                    for(int k:camp){const ChestEntity*c=chests.get(k);if(!c)continue;if(!chests.accepts(k,item))continue;
                        float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;if(std::hypot(cx-rs->x,cy-rs->y)<3000.0f){ci=k;break;}}
                    if(ci<0)for(int k:camp){if(chests.accepts(k,item)){ci=k;break;}}
                    if(ci>=0){
                        int cnt=(q==1?60:(q==5?100:1));
                        if(q==5&&camp_has(ITEM_COIN))continue;
                        chests.add(ci,item,cnt,-1);
                    }
                }
            };
            for(int si=0;si<settlements.count();si++){
                const Settlement*rs=settlements.get(si);
                if(!rs||rs->faction<=0||!rs->tpl_used)continue;
                int atx=(int)std::floor(rs->x/32.0f),aty=(int)std::floor(rs->y/32.0f);
                int k=rs->tpl_rot;
                for(auto&wb:tpl.wbs){
                    int c[2][2],cnt=0;camp_wb_cells(wb.dx,wb.dy,wb.rot,wb.kind,c,cnt);
                    int rminx=999999,rminy=999999;
                    for(int i=0;i<cnt;i++){int rx,ry;camp_rotate_cell(c[i][0],c[i][1],k,rx,ry);rminx=std::min(rminx,rx);rminy=std::min(rminy,ry);}
                    workbenches.place(atx+rminx,aty+rminy,wb.bz,wb.rot^(k&1),wb.kind);
                }
                std::vector<int> campChests;
                for(auto&ch:tpl.chests){
                    int rx,ry;camp_rotate_cell(ch.dx,ch.dy,k,rx,ry);
                    if(chests.place(atx+rx,aty+ry,ch.bz)){
                        int ci=chests.count()-1;
                        if(ChestEntity*ce=chests.get(ci)){ce->filter=ch.filter;ce->cat_filter=0;}
                        campChests.push_back(ci);
                    }
                }
                // Designate the placed storeroom chests from the crops that
                // are actually grown here: raw food, its brew, raw leaf crop,
                // its artisan product, and wood.  Specific categories are
                // encoded as -item_id so TOBACCO/CIGAR (not generic LEAF/PRODUCTS)
                // shows correctly and persists in the existing save fields.
                int foodK=-1,leafK=-1;
                {int fcnt[22]={},lcnt[22]={};
                 for(auto&f:rs->fields){
                     if(!f.active||f.type==1)continue;
                     int k=f.target_kind>=0?f.target_kind:f.kind;if(k<0||k>=22)continue;
                     if(camp_crop_food_item(k))fcnt[k]++;
                     if(camp_crop_leaf_item(k))lcnt[k]++;
                 }
                 int best=0;for(int k=0;k<22;k++)if(fcnt[k]>best){best=fcnt[k];foodK=k;}
                 best=0;for(int k=0;k<22;k++)if(lcnt[k]>best){best=lcnt[k];leafK=k;}
                 if(foodK<0)foodK=rs->food_kind;if(leafK<0)leafK=rs->leaf_kind;}
                int foodItem=camp_crop_food_item(foodK);
                int brewItem=camp_brew_out(foodK);
                int leafItem=camp_crop_leaf_item(leafK);
                int artItem=camp_artisan_out(leafItem);
                int rawMashItem=(foodK==0?ITEM_WHEAT:0);
                int CHEST_ROLES[7]={foodItem>0?-foodItem:1,
                                     brewItem>0?-brewItem:(foodItem>0?-foodItem:1),
                                     leafItem>0?-leafItem:2,
                                     artItem>0?-artItem:6,
                                     4,
                                     rawMashItem>0?-rawMashItem:0,
                                     3};
                for(size_t q=0;q<campChests.size()&&q<7;q++){
                    if(ChestEntity*ce=chests.get(campChests[q])){ce->cat_filter=CHEST_ROLES[q];ce->filter=0;}
                }
                if(std::getenv("BP_TRACE")){
                    fprintf(stderr,"CHESTS camp=%d f=%d l=%d crops=%d/%d chests=%zu:",si,rs->food_kind,rs->leaf_kind,foodK,leafK,campChests.size());
                    for(int ci:campChests){ChestEntity*ce=chests.get(ci);if(!ce)continue;int cf=ce->cat_filter;
                        if(cf<0)fprintf(stderr," [%d,%d@%d %s]",ce->bx,ce->by,ce->bz,item_name(-cf));
                        else fprintf(stderr," [%d,%d@%d %s]",ce->bx,ce->by,ce->bz,cf==4?"WOOD":(cf==3?"SEEDS":(cf==0?"ANY":"?")));}
                    fprintf(stderr,"\n");
                }
                for(auto&bl:tpl.blocks){
                    int rx,ry;camp_rotate_cell(bl.dx,bl.dy,k,rx,ry);
                    blocks.place(atx+rx,aty+ry,bl.bz,bl.type);
                }
                // (no automatic chests/coop/crops are added to the saved camp)
            }
            if(std::getenv("BP_TRACE"))fprintf(stderr,"CAMP TEMPLATE stamped: %zu workbenches %zu chests %zu fields %zu blocks\n",tpl.wbs.size(),tpl.chests.size(),tpl.fields.size(),tpl.blocks.size());
            if(settlements.player_settlement>=0){
                const Settlement*ps=settlements.get(settlements.player_settlement);
                if(ps){
                    auto coops=workbenches.pigeon_coops();
                    for(auto&w:coops){
                        float cx=(w.rot==0?(w.bx+1):(w.bx+0.5f))*32.0f;
                        float cy=(w.rot==0?(w.by+0.5f):(w.by+1))*32.0f;
                        if(std::hypot(cx-ps->x,cy-ps->y)<=3000.0f){pigeons.give_starter_pigeon(ps->x,ps->y,cx,cy);break;}
                    }
                }
            }
        }
        // ---- NATIVE CAMPS: every native camp gets one food chest near its
        // fire so its people and warriors eat locally (farmers shed surplus
        // into it every evening) instead of starving or raiding other camps.
        {int native_chests=0;
        for(int si=0;si<settlements.count();si++){
            const Settlement*rs=settlements.get(si);
            if(!rs||rs->faction!=0)continue;
            int bx0=(int)std::floor(rs->x/32.0f),by0=(int)std::floor(rs->y/32.0f);
            float ring_tiles=(rs->ring+2.0f)*32.0f;
            bool placed=false;
            for(float r=rs->ring+2.0f;r<=rs->ring+16.0f&&!placed;r+=0.5f){
                for(int a=0;a<24&&!placed;a++){
                    float ang=a*6.2831853f/24.0f;
                    int tx=bx0+(int)std::lround(std::cos(ang)*r),ty=by0+(int)std::lround(std::sin(ang)*r);
                    float wx=(tx+.5f)*32.0f,wy=(ty+.5f)*32.0f;
                    if(std::hypot(wx-rs->x,wy-rs->y)<ring_tiles+30.0f)continue;
                    if(chests.occupied(tx,ty))continue;
                    bool near_obj=false;
                    for(int ox=-1;ox<=1&&!near_obj;ox++)for(int oy=-1;oy<=1;oy++){
                        if(chests.occupied(tx+ox,ty+oy)||workbenches.occupied(tx+ox,ty+oy,0)){near_obj=true;break;}
                    }
                    if(near_obj)continue;
                    bool on_field=false;
                    for(auto&f:rs->fields)if(std::abs(f.tx-tx)<=1&&std::abs(f.ty-ty)<=1){on_field=true;break;}
                    if(on_field)continue;
                    for(auto&b:rs->beds)if(std::hypot(wx-b.x,wy-b.y)<80.0f){on_field=true;break;}
                    if(on_field)continue;
                    if(!chests.place(tx,ty))continue;
                    int ci=chests.count()-1;
                    if(ChestEntity*ce=chests.get(ci))ce->filter=0;
                    int foodId=0;
                    switch(rs->food_kind){case 0:foodId=8;break;case 2:foodId=29;break;case 4:foodId=30;break;case 8:foodId=18;break;case 10:foodId=5;break;case 7:foodId=16;break;case 17:foodId=28;break;case 18:foodId=84;break;case 20:foodId=89;break;default:foodId=8;break;}
                    if(chests.get(ci))chests.add(ci,foodId,60,-1);
                    placed=true;native_chests++;
                }
            }
        }
        if(std::getenv("BP_TRACE")){
            int fc=0;for(int k=0;k<chests.count();k++)if(chests.has_food(k))fc++;
            fprintf(stderr,"NATIVE CHESTS placed=%d total_chests=%d food_chests=%d\n",native_chests,chests.count(),fc);
        }}
        // ---- PLAYER START: the camp nearest the landing is yours, with a
        // pigeon coop with one tamed pigeon so diplomacy messages can fly.
        // The player starts with only an axe in the inventory. ----
        if(!has_tpl&&settlements.player_settlement>=0){
            const Settlement*ps=settlements.get(settlements.player_settlement);
            if(ps){
                int bx0=(int)std::floor(ps->x/32.0f),by0=(int)std::floor(ps->y/32.0f);
                float ring_tiles=(ps->ring+2.0f)*32.0f;
                int ctx=0,cty=0;bool placed=false;
                for(float r=ps->ring+2.0f;r<=ps->ring+18.0f&&!placed;r+=0.5f)for(int a=0;a<24;a++){
                    float ang=a*6.2831853f/24.0f;
                    int tx=bx0+(int)std::lround(std::cos(ang)*r),ty=by0+(int)std::lround(std::sin(ang)*r);
                    float wx=(tx+.5f)*32.0f,wy=(ty+.5f)*32.0f;
                    if(std::hypot(wx-ps->x,wy-ps->y)<ring_tiles)continue;
                    bool bad=false;
                    for(auto&f:ps->fields)if(std::abs(f.tx-tx)<=1&&std::abs(f.ty-ty)<=1)bad=true;
                    for(auto&b:ps->beds)if(std::hypot(wx-b.x,wy-b.y)<80.0f)bad=true;
                    // Coop footprint is two tiles: keep both cells and their
                    // 3x3 neighbourhood clear of chests/tables/other builds.
                    for(int ci=0;ci<2&&!bad;ci++){
                        int cx2=tx+ci,cy2=ty;
                        if(blocks.occupied(cx2,cy2,0))bad=true;
                        for(int ox=-1;ox<=1&&!bad;ox++)for(int oy=-1;oy<=1;oy++){
                            if(chests.occupied(cx2+ox,cy2+oy)||workbenches.occupied(cx2+ox,cy2+oy,0)){bad=true;break;}
                        }
                    }
                    if(bad)continue;
                    if(workbenches.place(tx,ty,0,0,6)){ctx=tx;cty=ty;placed=true;break;}
                }
                if(placed){
                    float cox=(ctx+1.0f)*32.0f,coy=(cty+0.5f)*32.0f;
                    pigeons.give_starter_pigeon(ps->x,ps->y,cox,coy);
                }
            }
        }
        }
    }
    if(loaded&&g_loaded_save_ver<45){
        // Old saves: widen template perimeter gates from 2 cells to 4 cells by
        // removing the closest wall on each side of every opening.
        for(int si=0;si<settlements.count();si++){
            const Settlement*rs=settlements.get(si);
            if(!rs||!rs->tpl_used)continue;
            int atx=(int)std::floor(rs->x/32.0f),aty=(int)std::floor(rs->y/32.0f);
            bool grid[101][101]={};
            int minx=999,maxx=-999,miny=999,maxy=-999;
            for(auto&w:workbenches.all()){
                if(w.kind!=8)continue;
                int lx=w.bx-atx,ly=w.by-aty;
                if(lx<-50||lx>50||ly<-50||ly>50)continue;
                grid[ly+50][lx+50]=true;
                minx=std::min(minx,lx);maxx=std::max(maxx,lx);
                miny=std::min(miny,ly);maxy=std::max(maxy,ly);
            }
            if(minx>maxx||miny>maxy)continue;
            std::vector<std::pair<int,int>> rem;
            auto has=[&](int x,int y)->bool{int ix=x+50,iy=y+50;return ix>=0&&ix<101&&iy>=0&&iy<101&&grid[iy][ix];};
            auto addw=[&](int x,int y){if(has(x,y))rem.push_back({x,y});};
            auto scan=[&](bool horizontal,int fixed,int lo,int hi){
                int i=lo+1;
                while(i<hi){
                    if(has(horizontal?i:fixed,horizontal?fixed:i)){i++;continue;}
                    int start=i;
                    while(i<hi&&!has(horizontal?i:fixed,horizontal?fixed:i))i++;
                    int end=i-1;
                    if(horizontal){addw(start-1,fixed);addw(end+1,fixed);}
                    else{addw(fixed,start-1);addw(fixed,end+1);}
                }
            };
            scan(true,miny,minx,maxx);scan(true,maxy,minx,maxx);
            scan(false,minx,miny,maxy);scan(false,maxx,miny,maxy);
            std::sort(rem.begin(),rem.end());rem.erase(std::unique(rem.begin(),rem.end()),rem.end());
            for(auto&p:rem)workbenches.remove_wall(atx+p.first,aty+p.second,0);
            if(std::getenv("BP_TRACE"))fprintf(stderr,"WIDEN GATE camp=%d removed=%zu\n",si,rem.size());
        }
    }
    {
        // Every European settlement gets three horse posts on the side
        // opposite the pigeon coops, inside the wall and near it.  New camps
        // already receive them from the template; this also upgrades older
        // saves that were stamped before the posts existed.
        CampTemplate hpt; bool has_hpt=hpt.load(camp_template_path());
        static const int HP[3][2]={{-13,-39},{-7,-39},{-1,-39}};
        for(int si=0;si<settlements.count();si++){
            Settlement*rs=settlements.get_mut(si);
            if(!rs||rs->faction<1||rs->faction>4)continue;
            int near=0;
            for(auto&w:workbenches.all())if(w.kind==5){
                float cx=(w.bx+0.5f)*32.0f,cy=(w.by+0.5f)*32.0f;
                if(std::hypot(cx-rs->x,cy-rs->y)<=rs->clear_radius+300.0f)near++;
            }
            if(near>=3)continue;
            int atx=(int)std::floor(rs->x/32.0f),aty=(int)std::floor(rs->y/32.0f);
            if(rs->tpl_used&&has_hpt){
                for(auto&p:HP){
                    if(near>=3)break;
                    int rx,ry;camp_rotate_cell(p[0],p[1],rs->tpl_rot,rx,ry);
                    int tx=atx+rx,ty=aty+ry;
                    if(blocks.occupied(tx,ty,0)||chests.occupied(tx,ty)||workbenches.occupied(tx,ty,0)||settlements.has_field(tx,ty))continue;
                    if(workbenches.place(tx,ty,0,0,5))near++;
                }
            }
            if(near<3){
                float rr=std::max(90.0f,rs->clear_radius*0.45f);
                for(int a=0;a<3&&near<3;a++){
                    for(int tryi=0;tryi<16;tryi++){
                        float ang=-2.35f+a*0.55f+tryi*0.18f;
                        int tx=atx+(int)std::lround(std::cos(ang)*rr/32.0f);
                        int ty=aty+(int)std::lround(std::sin(ang)*rr/32.0f);
                        if(blocks.occupied(tx,ty,0)||chests.occupied(tx,ty)||workbenches.occupied(tx,ty,0)||settlements.has_field(tx,ty))continue;
                        if(workbenches.place(tx,ty,0,0,5)){near++;break;}
                    }
                }
            }
            if(std::getenv("BP_TRACE"))fprintf(stderr,"HORSE POSTS camp=%d count=%d near=(%.0f,%.0f)\n",si,near,rs->x,rs->y);
        }
    }
    {
        // One JOBS POST next to the settlement campfire (never on a field),
        // on the free strip beside it.  Covers new template camps and upgrades
        // older saves that predate the template entry.
        CampTemplate jpt; bool has_jpt=jpt.load(camp_template_path());
        for(int si=0;si<settlements.count();si++){
            Settlement*rs=settlements.get_mut(si);
            if(!rs||rs->faction<1||rs->faction>4)continue;
            bool near=false;
            for(auto&w:workbenches.all())if(w.kind==4){
                float cx=(w.bx+0.5f)*32.0f,cy=(w.by+0.5f)*32.0f;
                if(std::hypot(cx-rs->x,cy-rs->y)<=rs->clear_radius+300.0f){near=true;break;}
            }
            if(near)continue;
            int atx=(int)std::floor(rs->x/32.0f),aty=(int)std::floor(rs->y/32.0f);
            bool placed=false;
            if(rs->tpl_used&&has_jpt){
                int rx,ry;camp_rotate_cell(1,0,rs->tpl_rot,rx,ry);
                int tx=atx+rx,ty=aty+ry;
                if(!blocks.occupied(tx,ty,0)&&!chests.occupied(tx,ty)&&!workbenches.occupied(tx,ty,0)&&!settlements.has_field(tx,ty))
                    placed=workbenches.place(tx,ty,0,1^(rs->tpl_rot&1),4);
            }
            if(!placed){
                for(int r=1;r<=6&&!placed;r++){
                    for(int dx=-r;dx<=r&&!placed;dx++)for(int dy=-r;dy<=r&&!placed;dy++){
                        if(std::max(std::abs(dx),std::abs(dy))!=r)continue;
                        int tx=atx+dx,ty=aty+dy;
                        if(blocks.occupied(tx,ty,0)||chests.occupied(tx,ty)||workbenches.occupied(tx,ty,0)||settlements.has_field(tx,ty))continue;
                        if(workbenches.place(tx,ty,0,1,4))placed=true;
                    }
                }
            }
            if(std::getenv("BP_TRACE"))fprintf(stderr,"JOBS POST camp=%d placed=%d\n",si,placed?1:0);
        }
    }
    npcs.auto_assign_jobs();
    npcs.recount_jobs();
    if(!loaded){
        const Settlement*hs=(settlements.player_settlement>=0&&settlements.player_settlement<settlements.count())?settlements.get(settlements.player_settlement):nullptr;
        float hdx=hs?hs->x-p.x:1.0f,hdy=hs?hs->y-p.y:0.0f;
        int nh=horses.spawn_starter_horses(p.x,p.y,hdx,hdy);
        int hh=hs?horses.spawn_hitched_starter_horses(hs->x,hs->y):0;
        int na=(!creative)?npcs.spawn_native_attackers(p.x,p.y,hdx,hdy):0;
        if(!creative){
            auto face_local=[&](float lx,float ly){return std::atan2(SHIP_DECK_Y-ly,SHIP_DECK_X-lx);};
            int mus=npcs.spawn_test_musician(0,0,SHIP_DECK_X,0,-1);
            npcs.set_musician_playing(true,0);
            npcs.set_deck_position(mus,256.0f,0.0f,face_local(256.0f,0.0f));
            int d0=npcs.spawn_test_dancer(0,0,SHIP_DECK_X,0,-1,0);
            npcs.set_deck_position(d0,200.0f,-22.0f,face_local(200.0f,-22.0f));
            int d1=npcs.spawn_test_dancer(0,0,SHIP_DECK_X,0,-1,1);
            npcs.set_deck_position(d1,216.0f,24.0f,face_local(216.0f,24.0f));
            npcs.update_intro_party(0.0f,ship.anchor_x(),ship.anchor_y(),ship.ship_angle());
        }
        if(std::getenv("BP_TRACE"))fprintf(stderr,"STARTER HORSES spawned=%d hitch=%d test_archer=%d camp=%d at %.0f,%.0f\n",nh,hh,na,settlements.player_settlement,p.x,p.y);
    }
    worldmap.deploy_saved_templates();
    if(settlements.player_settlement>=0){
        for(int si=0;si<settlements.count();si++){
            const Settlement*ps=settlements.get(si);
            if(ps&&ps->conquered&&ps->faction==settlements.player_faction)worldmap.discover_home(si,settlements.player_faction);
        }
    }
    bool intro_active=false;
    float intro_t=0.0f,intro_duration=60.0f,intro_distance=3200.0f;
    float intro_final_x=0.0f,intro_final_y=0.0f,intro_final_angle=0.0f;
    float intro_travel_angle=0.0f;
    float intro_dir_x=1.0f,intro_dir_y=0.0f;
    float intro_local_x=SHIP_DECK_X,intro_local_y=SHIP_DECK_Y;
    MusicPlayer intro_music;
    MusicPlayer musician_music;
    bool musician_armed=false,musician_audio_started=false,musician_audio_ok=false;
    int musician_track=-1;
    float musician_arm_t=0.0f;
    bool musician_skip_requested=false;
    MusicPlayer::Decoded musician_tracks[2];
    bool musician_track_ready[2]={false,false};
    {
        static const char*TRACKS[2]={"Juana Bussy.mp3","Guzice na mizi.mp3"};
        for(int ti=0;ti<2;ti++){
            std::string name=TRACKS[ti];
            bool ok=false;
            if(const char*hm=std::getenv("HOME")){
                std::string pth=std::string(hm)+"/Downloads/"+name;
                FILE*mf=std::fopen(pth.c_str(),"rb");
                if(mf){std::fclose(mf);ok=MusicPlayer::decode_file(pth.c_str(),musician_tracks[ti]);}
            }
            if(!ok){
                std::string bundled=std::string("music/")+name;
                ok=MusicPlayer::decode_file(bundled.c_str(),musician_tracks[ti]);
            }
            musician_track_ready[ti]=ok;
        }
    }
    auto play_musician_track=[&](int idx)->bool{
        idx%=2;
        if(musician_track_ready[idx])return musician_music.play_decoded(musician_tracks[idx]);
        static const char*TRACKS[2]={"Juana Bussy.mp3","Guzice na mizi.mp3"};
        std::string name=TRACKS[idx];
        if(const char*hm=std::getenv("HOME")){
            std::string pth=std::string(hm)+"/Downloads/"+name;
            FILE*mf=std::fopen(pth.c_str(),"rb");
            if(mf){std::fclose(mf);if(musician_music.play_file(pth.c_str()))return true;}
        }
        std::string bundled=std::string("music/")+name;
        return musician_music.play_file(bundled.c_str());
    };
    auto update_player_on_ship_deck=[&](){
        ship.collide_deck(intro_local_x,intro_local_y,10.0f);
        float ca=std::cos(ship.ship_angle()),sa=std::sin(ship.ship_angle());
        p.x=ship.anchor_x()+intro_local_x*ca-intro_local_y*sa;
        p.y=ship.anchor_y()+intro_local_x*sa+intro_local_y*ca;
        p.z=SHIP_DECK_Z;p.vz=0.0f;p.crouch=false;p.body_walking=false;
    };
    if(!loaded&&!creative){
        intro_final_x=ship.anchor_x();intro_final_y=ship.anchor_y();intro_final_angle=ship.ship_angle();
        float ox=intro_final_x-spawn_x,oy=intro_final_y-spawn_y,ol=std::hypot(ox,oy);
        if(ol<1.0f){ox=1.0f;oy=0.0f;ol=1.0f;}
        intro_dir_x=ox/ol;intro_dir_y=oy/ol;
        // Bow (+X) faces the land during the voyage; only the final docking
        // stretch swings the ship parallel to the shoreline.
        intro_travel_angle=std::atan2(-intro_dir_y,-intro_dir_x);
        ship.set_anchor(intro_final_x+intro_dir_x*intro_distance,intro_final_y+intro_dir_y*intro_distance,intro_travel_angle);
        intro_t=0.0f;intro_active=true;
        update_player_on_ship_deck();
        if(settlements.player_settlement>=0&&settlements.player_settlement<settlements.count()){
            const Settlement*hs=settlements.get(settlements.player_settlement);
            if(hs){p.yaw=std::atan2(hs->y-p.y,hs->x-p.x);p.pitch=-0.05f;}
        }else{p.yaw=intro_travel_angle;p.pitch=-0.05f;}
        std::string music_path;
        if(const char*hm=std::getenv("HOME"))music_path=std::string(hm)+"/Downloads/Captain, Take Us to the Sea(1).mp3";
        bool started=false;
        if(!music_path.empty()){
            FILE*mf=std::fopen(music_path.c_str(),"rb");
            if(mf){std::fclose(mf);started=intro_music.play_file(music_path.c_str());}
        }
        if(!started)started=intro_music.play_file("music/Captain, Take Us to the Sea(1).mp3");
        if(std::getenv("BP_TRACE"))fprintf(stderr,"INTRO START ship=%.0f,%.0f -> %.0f,%.0f deck=%.2f,%.2f,%.2f music=%d\n",
            ship.anchor_x(),ship.anchor_y(),intro_final_x,intro_final_y,SHIP_DECK_X,SHIP_DECK_Y,SHIP_DECK_Z,started?1:0);
    }
    SDL_SetRelativeMouseMode(SDL_TRUE);
    SDL_CaptureMouse(SDL_TRUE);
    SDL_SetWindowMouseGrab(win, SDL_TRUE);
    SDL_ShowCursor(SDL_DISABLE);
    bool creative_fly=false;
    float creative_toast=0.0f;
    auto save_creative_camp=[&](){
        const Settlement*cs=settlements.get(settlements.player_settlement);
        if(!cs)return;
        CampTemplate t;
        int atx=(int)std::floor(cs->x/32.0f),aty=(int)std::floor(cs->y/32.0f);
        for(auto&w:workbenches.all())t.wbs.push_back({w.bx-atx,w.by-aty,w.bz,w.rot,w.kind});
        for(int ci=0;ci<chests.count();ci++){const ChestEntity*c=chests.get(ci);if(c)t.chests.push_back({c->bx-atx,c->by-aty,c->bz,c->filter});}
        for(auto&f:cs->fields)if(f.active)t.fields.push_back({f.tx-atx,f.ty-aty,f.type,f.target_kind,f.group,f.span});
        for(auto&b:blocks.entries())t.blocks.push_back({b.bx-atx,b.by-aty,b.bz,b.type});
        bool ok=t.save(camp_template_path());
        creative_toast=4.0f;
        if(std::getenv("BP_TRACE"))fprintf(stderr,"CAMP TEMPLATE saved=%d wbs=%zu chests=%zu fields=%zu blocks=%zu\n",ok?1:0,t.wbs.size(),t.chests.size(),t.fields.size(),t.blocks.size());
    };
    float pigeon_last_x=p.x,pigeon_last_y=p.y;
    GhostCam gc{p.x,p.y,56.0f,0.0f,-0.18f};
    bool ghost=false;
    int speed_idx=0;
    if(const char*sp=std::getenv("BP_SPEED"))speed_idx=std::clamp(std::atoi(sp)-1,0,4);
    static const float SPEED_MULT[5]={1.0f,2.0f,4.0f,8.0f,16.0f};
    SDL_SetRelativeMouseMode(SDL_FALSE);
    float last=SDL_GetTicks()/1000.0f;
    const bool PROF=std::getenv("BP_PROFILE")!=nullptr;
    const bool TRACE=std::getenv("BP_TRACE")!=nullptr;
    int DIPLO_AUTO=0;if(const char*dav=std::getenv("BP_DIPLO_AUTO")){DIPLO_AUTO=std::atoi(dav);if(DIPLO_AUTO<=0)DIPLO_AUTO=1;}
    bool diplo_auto_done=false;
    int sim_atk_faction=0;
    // Diplomatic pigeon dispatch: messages to the player use the popup pigeon
    // (incoming), NPC<->NPC messages get their own invisible flight in
    // npc_pigeons.  kind: 0 = war declaration, 1 = alliance proposal.
    std::function<bool(int,int,int)> launch_diplo_pigeon=[&](int Afac,int Bfac,int kind)->bool{
        if(Afac==Bfac||Afac<=0||Bfac<=0)return false;
        if(Bfac==settlements.player_faction&&!worldmap.faction_known(Afac))return false;
        std::vector<std::pair<int,int>> bp;settlements.border_settlement_pairs(bp);
        int oi=-1,ti=-1,bestw=-1;
        for(auto&pr:bp){
            const Settlement*s1=settlements.get(pr.first),*s2=settlements.get(pr.second);
            if(!s1||!s2)continue;
            if(s1->faction==Afac&&s2->faction==Bfac){int ww=npcs.warriors_at(pr.first);if(ww>bestw){bestw=ww;oi=pr.first;ti=pr.second;}}
            else if(s2->faction==Afac&&s1->faction==Bfac){int ww=npcs.warriors_at(pr.second);if(ww>bestw){bestw=ww;oi=pr.second;ti=pr.first;}}
        }
        if(oi<0)for(int i=0;i<settlements.count();i++){const Settlement*s=settlements.get(i);if(s&&s->faction==Afac){oi=i;break;}}
        if(ti<0)for(int i=0;i<settlements.count();i++){const Settlement*s=settlements.get(i);if(s&&s->faction==Bfac){ti=i;break;}}
        if(oi<0||ti<0)return false;
        const Settlement*so=settlements.get(oi),*st=settlements.get(ti);
        float dist=std::hypot(st->x-so->x,st->y-so->y);
        float dur=std::clamp(dist/45000.0f,3.0f,40.0f);
        if(Bfac==settlements.player_faction){
            if(incoming.phase!=0)return false;
            incoming.faction=Afac;incoming.kind=kind;
            incoming.from_x=so->x;incoming.from_y=so->y;incoming.to_x=st->x;incoming.to_y=st->y;
            incoming.dur=dur;incoming.t=0.0f;incoming.phase=1;
            if(TRACE)fprintf(stderr,"%s pigeon sent by %s -> player (dur=%.1f)\n",kind==0?"WAR":"ALLY",faction_name(Afac),dur);
            return true;
        }
        NpcPigeon p;p.from=Afac;p.to=Bfac;p.kind=kind;
        p.from_x=so->x;p.from_y=so->y;p.to_x=st->x;p.to_y=st->y;p.t=0.0f;p.dur=dur;
        npc_pigeons.push_back(p);
        if(TRACE)fprintf(stderr,"%s pigeon sent by %s -> %s (dur=%.1f)\n",kind==0?"WAR":"ALLY",faction_name(Afac),faction_name(Bfac),dur);
        return true;
    };
    // War declaration cascade: A declares war on B; every ally of B must join
    // the war against A (the player at once, NPCs by their own pigeon), unless
    // it is also allied with A -- then that alliance breaks with a permanent
    // -30 opinion hit.
    std::function<void(int,int)> declareWarFull=[&](int A,int B){
        if(A==B||A<=0||B<=0)return;
        if(diplomacy.allyBetween(A,B))diplomacy.breakAllianceBetween(A,B);
        if(diplomacy.atWarBetween(A,B))return;
        diplomacy.declareWarBetween(A,B);
        if(TRACE)fprintf(stderr,"WAR %s declared war on %s (opinion=%d)\n",faction_name(A),faction_name(B),diplomacy.opinionBetween(A,B));
        for(int C=1;C<=FACTION_KINDS;C++){
            if(C==A||C==B)continue;
            if(!diplomacy.allyBetween(C,B))continue;
            if(diplomacy.atWarBetween(C,A))continue;
            if(diplomacy.allyBetween(C,A)){
                diplomacy.breakAllianceBetween(C,B);
                diplomacy.addOpinionBetween(C,B,-30);
                if(TRACE)fprintf(stderr,"ALLIANCE %s-%s broken (attacked ally) opinion=%d\n",faction_name(C),faction_name(B),diplomacy.opinionBetween(C,B));
            } else if(C==settlements.player_faction){
                if(TRACE)fprintf(stderr,"JOIN WAR player (%s) joins %s against %s\n",faction_name(C),faction_name(B),faction_name(A));
                declareWarFull(C,A);
            } else {
                if(TRACE)fprintf(stderr,"JOIN WAR %s joins %s against %s (by pigeon)\n",faction_name(C),faction_name(B),faction_name(A));
                if(!launch_diplo_pigeon(C,A,0))declareWarFull(C,A);
            }
        }
    };
    const Uint64 PFREQ=SDL_GetPerformanceFrequency();
    double pacc[14]={},pmax[14]={};int pframe=0;size_t pscene=0;
    double simacc[16]={},simmax[16]={};auto simmark=[&](int i,Uint64 st){Uint64 n=SDL_GetPerformanceCounter();double ms=(n-st)*1000.0/(double)PFREQ;simacc[i]+=ms;if(ms>simmax[i])simmax[i]=ms;};
    double racc[10]={};auto rmark=[&](int i,Uint64 st){Uint64 n=SDL_GetPerformanceCounter();racc[i]+=(n-st)*1000.0/(double)PFREQ;};
    size_t dbg_trees=0,dbg_blocks=0,dbg_wb=0,dbg_chest=0,dbg_settle=0,dbg_npc=0,dbg_after=0;
    auto pmark=[&](int i,Uint64 &start){
        if(!PROF)return;Uint64 n=SDL_GetPerformanceCounter();double ms=(n-start)*1000.0/(double)PFREQ;pacc[i]+=ms;if(ms>pmax[i])pmax[i]=ms;start=n;
    };
    auto pscene_mark=[&](size_t n){if(PROF)pscene=std::max(pscene,n);};
    bool want_shot=false;bool shot_mode=!cli_shot.empty();int shot_frame=0;int shot_target=14;
    if(const char*sf=std::getenv("BP_SHOT_FRAMES"))shot_target=std::max(1,std::atoi(sf));
    auto bp_capture=[&](const std::string&out){
        int ow=0,oh=0;SDL_GetRendererOutputSize(ren,&ow,&oh);
        if(ow<=0||oh<=0){fprintf(stderr,"shot: no output size\n");return;}
        std::vector<Uint8> px((size_t)ow*oh*4);
        if(SDL_RenderReadPixels(ren,NULL,SDL_PIXELFORMAT_ABGR8888,px.data(),ow*4)!=0){fprintf(stderr,"shot: readpixels: %s\n",SDL_GetError());return;}
        int pad=(4-((ow*3)%4))%4,datasize=(ow*3+pad)*oh,filesize=54+datasize;
        FILE*f=fopen((out+".bmp").c_str(),"wb");
        if(f){
            Uint8 hd[54]={0};hd[0]='B';hd[1]='M';
            auto put32=[&](int o,uint32_t v){hd[o]=(Uint8)v;hd[o+1]=(Uint8)(v>>8);hd[o+2]=(Uint8)(v>>16);hd[o+3]=(Uint8)(v>>24);};
            put32(2,(uint32_t)filesize);put32(10,54);put32(14,40);put32(18,(uint32_t)ow);put32(22,(uint32_t)oh);hd[26]=1;hd[28]=24;put32(34,(uint32_t)datasize);
            fwrite(hd,1,54,f);
            std::vector<Uint8> row((size_t)(ow*3+pad),0);
            for(int y=oh-1;y>=0;y--){
                for(int x=0;x<ow;x++){const Uint8*q=&px[((size_t)y*ow+x)*4];row[x*3]=q[2];row[x*3+1]=q[1];row[x*3+2]=q[0];}
                fwrite(row.data(),1,row.size(),f);
            }
            fclose(f);
        }
        FILE*t=fopen((out+".txt").c_str(),"w");
        if(t){
            fprintf(t,"seed %u player %.0f %.0f %.0f map_open %d\n",world_seed,p.x,p.y,p.z,(int)worldmap.is_open());
            worldmap.debug_report(t,W,H,settlements);
            fclose(t);
        }
        fprintf(stderr,"shot -> %s.bmp/.txt\n",out.c_str());
    };
    auto handle_paused_ui=[&](const SDL_Event&e){
        int lx,ly;logical_point(e.type==SDL_MOUSEMOTION?e.motion.x:(e.type==SDL_MOUSEBUTTONDOWN||e.type==SDL_MOUSEBUTTONUP?e.button.x:mouse_x),
                                e.type==SDL_MOUSEMOTION?e.motion.y:(e.type==SDL_MOUSEBUTTONDOWN||e.type==SDL_MOUSEBUTTONUP?e.button.y:mouse_y),lx,ly);
        if(e.type==SDL_MOUSEMOTION||e.type==SDL_MOUSEBUTTONDOWN||e.type==SDL_MOUSEBUTTONUP){mouse_x=lx;mouse_y=ly;}
        int mpx=W/2-160,mpy=H/2-146,opx=W/2-180,opy=H/2-123;
        SDL_Rect main_rects[4]={{mpx+40,mpy+62,240,40},{mpx+40,mpy+110,240,40},{mpx+40,mpy+158,240,40},{mpx+40,mpy+206,240,40}};
        SDL_Rect volume{opx+36,opy+68,288,40},full_btn{opx+36,opy+116,288,40},back_btn{opx+36,opy+174,288,40};
        pause_hover=-1;
        if(pause_page==0){for(int i=0;i<4;i++)if(mouse_x>=main_rects[i].x&&mouse_x<main_rects[i].x+main_rects[i].w&&mouse_y>=main_rects[i].y&&mouse_y<main_rects[i].y+main_rects[i].h)pause_hover=i;}
        else{if(mouse_x>=volume.x&&mouse_x<volume.x+volume.w&&mouse_y>=volume.y&&mouse_y<volume.y+volume.h)pause_hover=0;else if(mouse_x>=full_btn.x&&mouse_x<full_btn.x+full_btn.w&&mouse_y>=full_btn.y&&mouse_y<full_btn.y+full_btn.h)pause_hover=1;else if(mouse_x>=back_btn.x&&mouse_x<back_btn.x+back_btn.w&&mouse_y>=back_btn.y&&mouse_y<back_btn.y+back_btn.h)pause_hover=2;}
        if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT){
            if(pause_page==0){
                if(pause_hover==0){paused=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);}
                else if(pause_hover==1)pause_page=1;
                else if(pause_hover==2){p.max_health=100.0f;p.health=p.max_health;p.hunger=std::max(p.hunger,60.0f);p.hurt_flash=0.0f;p.x=0.0f;p.y=0.0f;p.z=0.0f;p.vz=0.0f;p.headless=false;p.head_landed=false;p.head_impact=false;p.head_roll=0.0f;p.head_spin=0.0f;p.arm_cut[0]=p.arm_cut[1]=false;p.leg_cut[0]=p.leg_cut[1]=false;p.torso_cut=false;p.regrow_t=0.0f;p.regrow_mask=0;npcs.reset_player_parts();game_over=false;paused=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);}
                else if(pause_hover==3)run=false;
            }else{
                if(pause_hover==0){volume_drag=true;master_volume=std::clamp((mouse_x-volume.x)/(float)volume.w,0.0f,1.0f);}
                else if(pause_hover==1)set_fullscreen(!fullscreen);
                else if(pause_hover==2)pause_page=0;
            }
        }
        if(e.type==SDL_MOUSEBUTTONUP&&e.button.button==SDL_BUTTON_LEFT)volume_drag=false;
        if(e.type==SDL_MOUSEMOTION&&volume_drag&&pause_page==1)master_volume=std::clamp((mouse_x-volume.x)/(float)volume.w,0.0f,1.0f);
        if(e.type==SDL_KEYDOWN){
            if(e.key.keysym.sym==SDLK_ESCAPE){if(pause_page==1)pause_page=0;else{paused=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);}}
            else if(pause_page==0&&e.key.keysym.sym==SDLK_o)pause_page=1;
            else if(pause_page==0&&e.key.keysym.sym==SDLK_r){p.max_health=100.0f;p.health=p.max_health;p.hunger=std::max(p.hunger,60.0f);p.hurt_flash=0.0f;p.x=0.0f;p.y=0.0f;p.z=0.0f;p.vz=0.0f;p.headless=false;p.head_landed=false;p.head_impact=false;p.head_roll=0.0f;p.head_spin=0.0f;p.arm_cut[0]=p.arm_cut[1]=false;p.leg_cut[0]=p.leg_cut[1]=false;p.torso_cut=false;p.regrow_t=0.0f;p.regrow_mask=0;npcs.reset_player_parts();game_over=false;paused=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);}
            else if(pause_page==0&&e.key.keysym.sym==SDLK_q)run=false;
        }
    };
    bool music_paused_synced=false;
    float music_volume_synced=1.0f;
    while(run){
        Uint64 pframe_start=SDL_GetPerformanceCounter();
        Uint64 pframe_all=pframe_start;
        Uint64 pui_start=0;
        SDL_Event e;
        while(SDL_PollEvent(&e)){
            if(e.type==SDL_QUIT) run=false;
            if(intro_active){
                if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_ESCAPE){
                    if(paused){
                        if(pause_page==1)pause_page=0;
                        else{paused=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);}
                    }else{
                        paused=true;
                        pause_page=0;pause_hover=-1;volume_drag=false;
                        SDL_SetRelativeMouseMode(SDL_FALSE);SDL_ShowCursor(SDL_DISABLE);
                        int gmx=0,gmy=0;SDL_GetMouseState(&gmx,&gmy);logical_point(gmx,gmy,mouse_x,mouse_y);
                        capture=true;
                    }
                    continue;
                }
                if(paused){handle_paused_ui(e);continue;}
                if(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_F12)want_shot=true;
                if(e.type==SDL_KEYDOWN && (e.key.keysym.sym>=SDLK_1&&e.key.keysym.sym<=SDLK_5 ||
                   e.key.keysym.sym>=SDLK_KP_1&&e.key.keysym.sym<=SDLK_KP_5)){
                    int idx=(e.key.keysym.sym>=SDLK_KP_1&&e.key.keysym.sym<=SDLK_KP_5)?
                            (int)(e.key.keysym.sym-SDLK_KP_1):(int)(e.key.keysym.sym-SDLK_1);
                    idx=std::clamp(idx,0,4);
                    if(idx!=speed_idx){speed_idx=idx;if(TRACE)fprintf(stderr,"WORLD SPEED %.0fx\n",SPEED_MULT[speed_idx]);}
                    continue;
                }
                if(e.type==SDL_MOUSEMOTION){
                    p.yaw+=e.motion.xrel*0.0032f;
                    p.pitch=std::max(-PITCH_LIMIT,std::min(PITCH_LIMIT,p.pitch-e.motion.yrel*0.0028f));
                }
                continue;
            }
            if(game_over){
                if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT){
                    int gx,gy;logical_point(e.button.x,e.button.y,gx,gy);
                    int rx=W/2-170,ry=H/2+20,rw=340,rh=54;
                    if(gx>=rx&&gx<=rx+rw&&gy>=ry&&gy<=ry+rh){restart_game=true;run=false;}
                    else if(gx>=rx&&gx<=rx+rw&&gy>=ry+84&&gy<=ry+84+rh)run=false;
                }
                if(e.type==SDL_KEYDOWN&&(e.key.keysym.sym==SDLK_r||e.key.keysym.sym==SDLK_RETURN)){restart_game=true;run=false;}
                if(e.type==SDL_KEYDOWN&&(e.key.keysym.sym==SDLK_q||e.key.keysym.sym==SDLK_ESCAPE))run=false;
                continue;
            }
            if(creative&&e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_y&&!e.key.repeat&&!naming_open&&!paused&&!inventory&&!crafting&&!workbench_menu&&!chest_menu&&!npc_menu&&!jobs_menu&&!field_menu&&!market_menu&&!worldmap.is_open()&&!research_open){
                save_creative_camp();
            }
            if(naming_open){
                if(e.type==SDL_KEYDOWN){
                    SDL_Keycode k=e.key.keysym.sym;
                    if(k==SDLK_BACKSPACE&&!naming_text.empty())naming_text.pop_back();
                    else if(k==SDLK_SPACE&&naming_text.size()<24)naming_text+=' ';
                    else if(k>=SDLK_a&&k<=SDLK_z&&naming_text.size()<24){
                        bool sh=(SDL_GetModState()&KMOD_SHIFT)!=0;
                        char c=(char)('a'+(k-SDLK_a));if(sh)c=(char)(c-'a'+'A');naming_text+=c;
                    } else if(k>=SDLK_0&&k<=SDLK_9&&naming_text.size()<24){
                        naming_text+=(char)('0'+(k-SDLK_0));
                    }
                    if(k==SDLK_RETURN||k==SDLK_KP_ENTER){
                        std::string nm=naming_text.empty()?naming_placeholder:naming_text;
                        settlements.set_name(naming_si,nm);npcs.mark_settlement_conquered(naming_si,nm);ship.unlock_settlement(settlements,naming_si);worldmap.discover_home(naming_si,settlements.player_faction);
                        naming_open=false;SDL_StopTextInput();
                    }
                    if(k==SDLK_ESCAPE){
                        settlements.set_name(naming_si,naming_placeholder);
                        npcs.mark_settlement_conquered(naming_si,naming_placeholder);ship.unlock_settlement(settlements,naming_si);worldmap.discover_home(naming_si,settlements.player_faction);
                        naming_open=false;SDL_StopTextInput();
                    }
                }
                continue;
            }
            if(war_popup){
                if(e.type==SDL_MOUSEMOTION){int gx,gy;logical_point(e.motion.x,e.motion.y,gx,gy);mouse_x=gx;mouse_y=gy;}
                if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT){
                    int gx,gy;logical_point(e.button.x,e.button.y,gx,gy);
                    int pw=720,ph=260,px=W/2-pw/2,py=H/2-ph/2;
                    bool closed=false;
                    if(war_popup_kind==0){
                        int bw=340,bh=52,bx=px+(pw-bw)/2,by=py+ph-86;
                        if(gx>=bx&&gx<bx+bw&&gy>=by&&gy<by+bh)closed=true;
                    } else {
                        int bw=260,bh=52,gap=40,bx=px+(pw-(bw*2+gap))/2,by=py+ph-86;
                        if(gx>=bx&&gx<bx+bw&&gy>=by&&gy<by+bh){
                            diplomacy.makeAllianceBetween(settlements.player_faction,war_popup_faction);
                            if(TRACE)fprintf(stderr,"ALLIANCE accepted with %s\n",faction_name(war_popup_faction));
                            closed=true;
                        } else if(gx>=bx+bw+gap&&gx<bx+bw*2+gap&&gy>=by&&gy<by+bh){
                            if(TRACE)fprintf(stderr,"ALLIANCE declined with %s\n",faction_name(war_popup_faction));
                            closed=true;
                        }
                    }
                    if(closed){
                        war_popup=false;
                        incoming.phase=3;incoming.t=0.0f;
                        float dist=std::hypot(incoming.from_x-incoming.to_x,incoming.from_y-incoming.to_y);
                        incoming.dur=std::clamp(dist/45000.0f,3.0f,40.0f);
                        if(TRACE)fprintf(stderr,"DIPLO popup closed, pigeon returning to %s\n",faction_name(incoming.faction));
                        SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);capture=true;
                    }
                }
                continue;
            }
            if(npc_menu){
                if(e.type==SDL_MOUSEMOTION){int gx,gy;logical_point(e.motion.x,e.motion.y,gx,gy);mouse_x=gx;mouse_y=gy;}
                if(e.type==SDL_KEYDOWN&&(e.key.keysym.sym==SDLK_e||e.key.keysym.sym==SDLK_ESCAPE)){
                    if(npc_drag_count>0){
                        if(npc_drag_zone==0)npcs.inv_add(open_npc,npc_drag_id,npc_drag_count,npc_drag_grade);
                        else add_drop(npc_drag_id,npc_drag_count,npc_drag_grade);
                    }
                    npc_drag_count=0;npc_drag_zone=-1;
                    npc_menu=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);continue;
                }
                int px=std::max(16,W/2-600),py=std::max(16,H/2-340),step=56,slotpx=50;
                int ix0=px+350,iy0=py+116,hoty=py+48,npcy=py+404;
                auto slot_at=[&](int &zone,int &idx)->bool{
                    for(int i=0;i<32;i++){int sx=ix0+(i%8)*step,sy=iy0+(i/8)*step;if(mouse_x>=sx&&mouse_x<sx+slotpx&&mouse_y>=sy&&mouse_y<sy+slotpx){zone=1;idx=i;return true;}}
                    for(int i=0;i<8;i++){int sx=ix0+i*step,sy=hoty;if(mouse_x>=sx&&mouse_x<sx+slotpx&&mouse_y>=sy&&mouse_y<sy+slotpx){zone=0;idx=i;return true;}}
                    for(int i=0;i<16;i++){int sx=ix0+(i%8)*step,sy=npcy+(i/8)*step;if(mouse_x>=sx&&mouse_x<sx+slotpx&&mouse_y>=sy&&mouse_y<sy+slotpx){zone=2;idx=i;return true;}}
                    return false;
                };
                if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT&&npc_drag_count==0){
                    int zone=-1,idx=-1;if(slot_at(zone,idx)){
                        if(zone==2){int id,ct,g=-1;if(npcs.inv_take(open_npc,idx,id,ct,&g)){npc_drag_id=id;npc_drag_count=ct;npc_drag_grade=g;npc_drag_zone=2;npc_drag_idx=idx;}}
                        else{int*id=(zone==0?&hotbar[idx]:&inv[idx]);int*ct=(zone==0?&hotbar_count[idx]:&inv_count[idx]);int*g=(zone==0?&hotbar_grade[idx]:&inv_grade[idx]);if(*id>0&&*ct>0){npc_drag_id=*id;npc_drag_count=*ct;npc_drag_grade=*g;npc_drag_zone=zone;npc_drag_idx=idx;*id=0;*ct=0;*g=-1;}}
                    }
                }
                if(e.type==SDL_MOUSEBUTTONUP&&e.button.button==SDL_BUTTON_LEFT&&npc_drag_count>0){
                    int zone=-1,idx=-1;bool over=slot_at(zone,idx);
                    bool done=false;
                    if(over){
                        if(zone==2&&npc_drag_zone!=2){done=npcs.inv_add(open_npc,npc_drag_id,npc_drag_count,npc_drag_grade);}
                        else if(zone!=2&&npc_drag_zone==2){add_drop(npc_drag_id,npc_drag_count,npc_drag_grade);done=true;}
                        else if(zone==npc_drag_zone&&idx==npc_drag_idx){
                            if(npc_drag_zone==2)npcs.inv_add(open_npc,npc_drag_id,npc_drag_count,npc_drag_grade);
                            else add_drop(npc_drag_id,npc_drag_count,npc_drag_grade);
                            done=true;
                        }
                    }
                    if(!done){
                        if(npc_drag_zone==2)npcs.inv_add(open_npc,npc_drag_id,npc_drag_count,npc_drag_grade);
                        else add_drop(npc_drag_id,npc_drag_count,npc_drag_grade);
                    }
                    npc_drag_count=0;npc_drag_zone=-1;npc_drag_idx=-1;npc_drag_grade=-1;
                }
                continue;
            }
            if(market_menu){
                if(e.type==SDL_MOUSEMOTION){int gx,gy;logical_point(e.motion.x,e.motion.y,gx,gy);mouse_x=gx;mouse_y=gy;continue;}
                if(e.type==SDL_MOUSEBUTTONDOWN||e.type==SDL_MOUSEBUTTONUP){int gx,gy;logical_point(e.button.x,e.button.y,gx,gy);mouse_x=gx;mouse_y=gy;}
                if(e.type==SDL_KEYDOWN&&(e.key.keysym.sym==SDLK_e||e.key.keysym.sym==SDLK_ESCAPE)){if(market_drag_count>0){add_drop(market_drag_id,market_drag_count,market_drag_grade);market_drag_count=0;}market_menu=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);continue;}
                if(e.type==SDL_MOUSEWHEEL){market_scroll=std::clamp(market_scroll-e.wheel.y,0,std::max(0,ship.sellables()-10));continue;}
                if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT){
                    {
                        int tpx=20,tpy=20,tpw=1240,tph=680;
                        int bxR=tpx+tpw-16-462;
                        if(mouse_y>=tpy+12&&mouse_y<tpy+12+34){
                            for(int ti=0;ti<3;ti++){int tx0=bxR+ti*156;if(mouse_x>=tx0&&mouse_x<tx0+150){market_tab=ti;break;}}
                            continue;
                        }
                        if(market_tab==2){
                            int ax0=tpx+40,ay0=tpy+84,aw=560,ah=154,ag=20;
                            for(int ai=0;ai<4;ai++){
                                int cx=ax0+(ai%2)*(aw+ag),cy=ay0+(ai/2)*(ah+ag);
                                if(mouse_x>=cx&&mouse_x<cx+aw&&mouse_y>=cy&&mouse_y<cy+ah){
                                    int item=armor_item_for_slot(ai);
                                    if(count_item(ITEM_COIN)>=3000){consume_item(ITEM_COIN,3000);add_drop(item,1);if(TRACE)fprintf(stderr,"SHIP ARMOR BOUGHT %s (3000 coins)\n",item_name(item));}
                                    break;
                                }
                            }
                            continue;
                        }
                        if(market_tab==1){
                            int trx=tpx+470,trw=tpw-490,tgy=tpy+52;
                            int which=-1;
                            if(mouse_x>=trx&&mouse_x<trx+trw){
                                std::vector<int> cards=recruit_cards();
                                int pitch=recruit_pitch(cards.size()),ch=recruit_height(cards.size());
                                for(size_t ci=0;ci<cards.size();ci++){
                                    int cy=tgy+20+(int)ci*pitch;
                                    if(mouse_y>=cy&&mouse_y<cy+ch){which=cards[ci];break;}
                                }
                            }
                            if(which>=0){
                                do_recruit(which);
                            }
                            continue;
                        }
                    }
                    int px=20,py=20,pw=1240,ph=680;int lx=px+20,slot=38,pad=4;
                    int hoty=py+50,invy=py+96,holdy=py+330;
                    int rx=px+470,rw=pw-490,gy=py+52,rowh=44,rows=10;
                    // Sell button first.
                    SDL_Rect sell{rx+rw/2-100,py+610,200,42};
                    if(mouse_x>=sell.x&&mouse_x<sell.x+sell.w&&mouse_y>=sell.y&&mouse_y<sell.y+sell.h){
                        int id=ship.sellable_id(market_selected);int coins=ship.sell_all(id);
                        if(coins>0)add_drop(ITEM_COIN,coins);
                        continue;
                    }
                    // Goods row.
                    if(mouse_x>=rx&&mouse_x<rx+rw&&mouse_y>=gy&&mouse_y<gy+rows*rowh){
                        int idx=market_scroll+(mouse_y-gy)/rowh;
                        if(idx>=0&&idx<ship.sellables()){market_selected=idx;continue;}
                    }
                    int zone=-1,idx=-1;
                    auto hit=[&](int z,int i,int x,int y){
                        if(mouse_x>=x&&mouse_x<x+slot&&mouse_y>=y&&mouse_y<y+slot){zone=z;idx=i;return true;}return false;
                    };
                    for(int i=0;i<8&&zone<0;i++)hit(0,i,lx+pad+i*(slot+pad),hoty);
                    for(int i=0;i<32&&zone<0;i++)hit(1,i,lx+pad+(i%8)*(slot+pad),invy+(i/8)*(slot+pad));
                    for(int i=0;i<32&&zone<0;i++)hit(2,i,lx+pad+(i%8)*(slot+pad),holdy+(i/8)*(slot+pad));
                    if(zone<0||market_drag_count>0)continue;
                    if(zone==2){int id,ct,gg;if(ship.hold_take(idx,id,ct,gg)){market_drag_id=id;market_drag_count=ct;market_drag_grade=gg;market_drag_zone=zone;market_drag_slot=idx;}}
                    else{int*id=(zone==0?&hotbar[idx]:&inv[idx]);int*ct=(zone==0?&hotbar_count[idx]:&inv_count[idx]);int*gg=(zone==0?&hotbar_grade[idx]:&inv_grade[idx]);if(*id>0&&*ct>0){market_drag_id=*id;market_drag_count=*ct;market_drag_grade=*gg;market_drag_zone=zone;market_drag_slot=idx;*id=0;*ct=0;*gg=-1;}}
                    continue;
                }
                if(e.type==SDL_MOUSEBUTTONUP&&e.button.button==SDL_BUTTON_LEFT&&market_drag_count>0){
                    int px=20,py=20,pw=1240,ph=680;int lx=px+20,slot=38,pad=4;
                    int hoty=py+50,invy=py+96,holdy=py+330;
                    int zone=-1,idx=-1;auto hit=[&](int z,int i,int x,int y){if(mouse_x>=x&&mouse_x<x+slot&&mouse_y>=y&&mouse_y<y+slot){zone=z;idx=i;return true;}return false;};
                    for(int i=0;i<8&&zone<0;i++)hit(0,i,lx+pad+i*(slot+pad),hoty);
                    for(int i=0;i<32&&zone<0;i++)hit(1,i,lx+pad+(i%8)*(slot+pad),invy+(i/8)*(slot+pad));
                    for(int i=0;i<32&&zone<0;i++)hit(2,i,lx+pad+(i%8)*(slot+pad),holdy+(i/8)*(slot+pad));
                    if(zone==2){if(ship.hold_add(market_drag_id,market_drag_count,market_drag_grade)){market_drag_count=0;market_drag_id=0;market_drag_grade=-1;market_drag_zone=-1;market_drag_slot=-1;}}
                    else if(zone==0||zone==1){
                        int*id=(zone==0?&hotbar[idx]:&inv[idx]);int*ct=(zone==0?&hotbar_count[idx]:&inv_count[idx]);int*gg=(zone==0?&hotbar_grade[idx]:&inv_grade[idx]);
                        if(*id==0){*id=market_drag_id;*ct=market_drag_count;*gg=market_drag_grade;market_drag_count=0;market_drag_id=0;market_drag_grade=-1;market_drag_zone=-1;market_drag_slot=-1;}
                        else if(*id==market_drag_id){int n=std::min(100-*ct,market_drag_count);if(*gg>=0&&market_drag_grade>=0)*gg=quality_merge(*gg,*ct,market_drag_grade,n);*ct+=n;market_drag_count-=n;if(market_drag_count<=0){market_drag_id=0;market_drag_grade=-1;market_drag_zone=-1;market_drag_slot=-1;}}
                    }
                    continue;
                }
                continue;
            }
            if(field_menu){
                if(e.type==SDL_MOUSEMOTION){int gx,gy;logical_point(e.motion.x,e.motion.y,gx,gy);mouse_x=gx;mouse_y=gy;}
                if(e.type==SDL_KEYDOWN&&(e.key.keysym.sym==SDLK_b||e.key.keysym.sym==SDLK_ESCAPE)){field_menu=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);continue;}
                if(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_r){
                    if(build_page==2&&house_tool){
                        if(Settlement*rsm=settlements.get_mut(field_si)){
                            int rtx=(int)std::floor((field_cam_x+(mouse_x-W/2)/field_zoom)/32);
                            int rty=(int)std::floor((field_cam_y+(mouse_y-H/2)/field_zoom)/32);
                            int cur=house_rot_manual?house_rot:house_recommended_rot(*rsm,rtx-3,rty-3);
                            house_rot=(cur+1)&3;house_rot_manual=true;
                            if(TRACE)fprintf(stderr,"HOUSE ROTATE camp=%d rot=%d\n",field_si,house_rot);
                        }
                    }
                    continue;
                }
                if(e.type==SDL_MOUSEWHEEL){field_zoom=std::clamp(field_zoom*(e.wheel.y>0?1.15f:1.0f/1.15f),0.45f,2.8f);continue;}
                if(build_page==0){
                    if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==1){
                        int bw=260,bh=70,by=H/2-35;
                        int cx=W/2-280,px=W/2+20;
                        if(mouse_x>=cx&&mouse_x<cx+bw&&mouse_y>=by&&mouse_y<by+bh){build_page=2;wall_tool=-1;house_tool=false;house_rot=0;house_rot_manual=false;wall_drag=false;continue;}
                        if(mouse_x>=px&&mouse_x<px+bw&&mouse_y>=by&&mouse_y<by+bh){build_page=1;field_tool=-1;field_sel_group=-1;field_drag=false;continue;}
                    }
                    continue;
                }
                if(build_page==2){
                    Settlement* sm=settlements.get_mut(field_si);
                    if(sm){
                        int tx=(int)std::floor((field_cam_x+(mouse_x-W/2)/field_zoom)/32);
                        int ty=(int)std::floor((field_cam_y+(mouse_y-H/2)/field_zoom)/32);
                        if(mouse_y>H-100){
                            if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==1){
                                int wallbx=W/2-270,housebx=W/2+10;
                                if(mouse_x>=wallbx&&mouse_x<wallbx+260){wall_tool=(wall_tool==0?-1:0);if(wall_tool==0)house_tool=false;wall_drag=false;}
                                else if(mouse_x>=housebx&&mouse_x<housebx+260){house_tool=!house_tool;if(house_tool)wall_tool=-1;wall_drag=false;}
                            }
                            continue;
                        }
                        auto tile_ok_wall=[&](int x,int y)->bool{
                            float wx=x*32.0f+16.0f,wy=y*32.0f+16.0f;
                            if(std::hypot(wx-sm->x,wy-sm->y)>sm->clear_radius)return false;
                            if(blocks.occupied(x,y,0)||chests.occupied(x,y)||workbenches.occupied(x,y,0))return false;
                            if(bp_shore_dist(wx,wy,(int)world_seed)<4.0f)return false;
                            return true;
                        };
                        if(e.type==SDL_MOUSEBUTTONDOWN&&(e.button.button==1||e.button.button==3)){
                            if(e.button.button==1&&house_tool){
                                int htx=tx-3,hty=ty-3;
                                int drot=house_rot_manual?house_rot:house_recommended_rot(*sm,htx,hty);
                                if(house_place_valid(*sm,htx,hty,drot,blocks,chests,workbenches,settlements,(int)world_seed)){
                                    sm->house_orders.push_back({htx,hty,drot});
                                    if(TRACE)fprintf(stderr,"HOUSE ORDER camp=%d tile=%d,%d rot=%d\n",field_si,htx,hty,drot);
                                }
                            } else if(e.button.button==1&&wall_tool==0){
                                wall_drag=true;wall_erase=false;wall_drag_moved=false;wall_start_tx=tx;wall_start_ty=ty;
                            } else if(e.button.button==3&&!house_tool){
                                wall_drag=true;wall_erase=true;wall_drag_moved=false;wall_start_tx=tx;wall_start_ty=ty;
                            } else if(e.button.button==1&&wall_tool==-1&&!house_tool){
                                int removed=wall_order_cancel_at(*sm,tx,ty);
                                if(removed>0){if(TRACE)fprintf(stderr,"WALL ORDER CANCEL camp=%d tile=%d,%d removed=%d\n",field_si,tx,ty,removed);}
                                else{
                                    int marked=wall_mark_demolish_rect(*sm,workbenches,tx,ty,tx,ty);
                                    if(marked>0){if(TRACE)fprintf(stderr,"WALL DEMOLISH MARK camp=%d tile=%d,%d\n",field_si,tx,ty);}
                                    else{
                                        int hm=house_mark_demolish_at(*sm,tx,ty);
                                        if(hm>0&&TRACE)fprintf(stderr,"HOUSE DEMOLISH MARK camp=%d tile=%d,%d\n",field_si,tx,ty);
                                    }
                                }
                            }
                            continue;
                        }
                        if(e.type==SDL_MOUSEMOTION&&wall_drag){
                            if(tx!=wall_start_tx||ty!=wall_start_ty)wall_drag_moved=true;
                            continue;
                        }
                        if(e.type==SDL_MOUSEBUTTONUP&&wall_drag&&(e.button.button==1||e.button.button==3)){
                            if(wall_erase){
                                int x0=std::min(tx,wall_start_tx),x1=std::max(tx,wall_start_tx);
                                int y0=std::min(ty,wall_start_ty),y1=std::max(ty,wall_start_ty);
                                int removed=wall_order_erase_rect(*sm,x0,y0,x1,y1);
                                int marked=wall_mark_demolish_rect(*sm,workbenches,x0,y0,x1,y1);
                                int hmarked=house_mark_demolish_rect(*sm,x0,y0,x1,y1);
                                if((removed>0||marked>0||hmarked>0)&&TRACE)fprintf(stderr,"WALL ORDER ERASE camp=%d removed=%d demolition_marked=%d houses_marked=%d\n",field_si,removed,marked,hmarked);
                            } else {
                                std::vector<std::pair<int,int>> cells;wall_line_cells(wall_start_tx,wall_start_ty,tx,ty,cells);
                                int rot=wall_line_rot(wall_start_tx,wall_start_ty,tx,ty);
                                int group=sm->wall_group_seq++;
                                int added=0;
                                for(auto&p:cells){
                                    bool dup=false;for(auto&o:sm->wall_orders)if(o.tx==p.first&&o.ty==p.second){dup=true;break;}
                                    if(dup||!tile_ok_wall(p.first,p.second))continue;
                                    sm->wall_orders.push_back({p.first,p.second,rot,group});added++;
                                }
                                if(added==0)sm->wall_group_seq--;
                                else if(TRACE)fprintf(stderr,"WALL ORDER camp=%d group=%d count=%d rot=%d\n",field_si,group,added,rot);
                            }
                            wall_drag=false;wall_drag_moved=false;
                            continue;
                        }
                    }
                    continue;
                }
                if(build_page!=1)continue;
                Settlement* sm=settlements.get_mut(field_si);
                if(sm){
                    int tx=(int)std::floor((field_cam_x+(mouse_x-W/2)/field_zoom)/32);
                    int ty=(int)std::floor((field_cam_y+(mouse_y-H/2)/field_zoom)/32);
                    // Toolbar at the bottom: FIELD / ORCHARD are toggle buttons,
                    // both untoggled (-1) when the menu opens.
                    if(mouse_y>H-100){
                        if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==1){
                            for(int i=0;i<2;i++){int bx=W/2-225+i*230;if(mouse_x>=bx&&mouse_x<bx+220){field_tool=(field_tool==i?-1:i);field_sel_group=-1;field_drag=false;break;}}
                        }
                        continue;
                    }
                    // Tools off: left click cycles the field's production among
                    // the crops available in its biome. Right drag clears.
                    if(field_tool==-1&&e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==1){
                        field_sel_group=-1;
                        for(auto&f:sm->fields)if(f.tx==tx&&f.ty==ty&&f.active){
                            field_sel_group=f.group;field_sel_tx=tx;field_sel_ty=ty;
                            if(f.type==0){
                                int opts[18];int n=field_production_options(f.tx,f.ty,sm->food_kind,sm->leaf_kind,opts);
                                if(n>0){
                                    int cur=(f.target_kind>=0?f.target_kind:f.kind);int pos=-1;
                                    for(int q=0;q<n;q++)if(opts[q]==cur)pos=q;
                                    int target=opts[(pos+1)%n];field_crop=target;
                                    int gg=f.group;
                                    int oldcrop=-1;
                                    // Designation ONLY sets what the NPC working this
                                    // field plants next.  It must not touch the crop
                                    // already physically in the ground (kind/age/
                                    // tilled), nor farmer tasks: the NPC harvests
                                    // what is there normally, then plants the new
                                    // target from real seeds.
                                    for(auto&f2:sm->fields)if(f2.group==gg){
                                        if(f2.kind>=0)oldcrop=f2.kind;
                                        f2.target_kind=target;
                                    }
                                    if(std::getenv("BP_TRACE"))fprintf(stderr,"FIELD designate camp=%d group=%d old=%d -> target=%d\n",field_si,gg,oldcrop,target);
                                }
                            }
                            break;
                        }
                        continue;
                    }
                    if(e.type==SDL_MOUSEBUTTONDOWN&&(e.button.button==1||e.button.button==3)){
                        if(field_tool==-1&&e.button.button!=3)continue;
                        field_drag=true;field_erase=(e.button.button==3);field_drag_moved=false;field_start_tx=tx;field_start_ty=ty;continue;
                    }
                    if(e.type==SDL_MOUSEMOTION&&field_drag){if(std::abs(tx-field_start_tx)>0||std::abs(ty-field_start_ty)>0)field_drag_moved=true;continue;}
                    if(e.type==SDL_MOUSEBUTTONUP&&field_drag&&(e.button.button==1||e.button.button==3)){
                        int x0=std::min(tx,field_start_tx),x1=std::max(tx,field_start_tx);
                        int y0=std::min(ty,field_start_ty),y1=std::max(ty,field_start_ty);
                        if(!field_drag_moved){x1=x0;y1=y0;}
                        int maxgroup=0;for(auto&f:sm->fields)maxgroup=std::max(maxgroup,f.group);int newgroup=maxgroup+1;
                        bool multi=(field_drag_moved||x0!=x1||y0!=y1);int merge_group=multi?newgroup:-1;
                        int assign_group_id=-1;
                        for(int yy=y0;yy<=y1;yy++)for(int xx=x0;xx<=x1;xx++){
                            float wx=xx*32.0f+16.0f,wy=yy*32.0f+16.0f;
                            if(std::hypot(wx-sm->x,wy-sm->y)>sm->clear_radius)continue;
                            SettlementField* found=nullptr;
                            for(auto&f:sm->fields)if(f.tx==xx&&f.ty==yy){found=&f;break;}
                            if(field_erase){if(found){int gg=found->group;if(field_sel_group==gg)field_sel_group=-1;for(auto&f2:sm->fields)if(f2.group==gg)f2.active=false;}continue;}
                            if(!found){
                                // Never paint a field on top of a chest, table,
                                // coop, placed block or bedroll.
                                bool occupied=chests.occupied(xx,yy)||workbenches.occupied(xx,yy,0)||blocks.occupied(xx,yy,0);
                                if(!occupied)for(auto&b:sm->beds)if(std::hypot(wx-b.x,wy-b.y)<80.0f){occupied=true;break;}
                                if(occupied)continue;
                                SettlementField nf{xx,yy,-1,(field_tool==1&&orchard_slot(xx,yy))?1:0,0.0f,merge_group>=0?merge_group:newgroup,field_tool==1?-1:field_crop,true,field_tool,false};
                                nf.kind=-1;sm->fields.push_back(nf);sm->field_owner.push_back(-1);
                                assign_group_id=nf.group;
                            } else {
                                // A plain click on an orchard must never cycle
                                // it into a crop field. Its tree icon is fixed.
                                if(!multi&&found->type==1){field_drag=false;continue;}
                                int gg=found->group;int target=field_tool==1?-1:(found->target_kind>=0?found->target_kind:field_crop);
                                for(auto&f2:sm->fields)if(f2.group==gg){
                                    f2.active=true;f2.type=field_tool;f2.target_kind=target;if(merge_group>=0)f2.group=merge_group;
                                    if(field_tool==1){f2.kind=-1;f2.span=orchard_slot(f2.tx,f2.ty)?1:0;}
                                }
                                assign_group_id=(merge_group>=0?merge_group:gg);
                            }
                        }
                        if(!field_erase&&assign_group_id>=0){
                            if(field_tool==1)npcs.assign_orchard_group(field_si,assign_group_id);
                            else npcs.assign_group(field_si,assign_group_id);
                        }
                        field_drag=false;continue;
                    }
                }
                continue;
            }
            if(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_b&&!inventory&&!crafting&&!workbench_menu&&!chest_menu&&!npc_menu&&!jobs_menu&&!field_menu&&!paused&&!game_over&&!naming_open){
                int si=settlements.conquered_area_index(p.x,p.y);
                if(si>=0){field_menu=true;field_si=si;field_cam_x=p.x;field_cam_y=p.y;field_zoom=1.0f;field_tool=-1;field_sel_group=-1;field_crop=settlements.get(si)->food_kind;build_page=0;wall_tool=-1;house_tool=false;house_rot=0;house_rot_manual=false;wall_drag=false;SDL_SetRelativeMouseMode(SDL_FALSE);SDL_ShowCursor(SDL_DISABLE);}
                continue;
            }
            if(jobs_menu){
                if(e.type==SDL_MOUSEMOTION){int gx,gy;logical_point(e.motion.x,e.motion.y,gx,gy);mouse_x=gx;mouse_y=gy;}
                if(e.type==SDL_KEYDOWN&&(e.key.keysym.sym==SDLK_e||e.key.keysym.sym==SDLK_ESCAPE)){jobs_menu=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);continue;}
                if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT){
                    Settlement* sm=settlements.get_mut(jobs_si);
                    if(sm){
                        static const int JOB_IDS[9]={0,1,2,3,7,5,6,9,8};
                        int total=npcs.conquered_workers(jobs_si);
                        int used=0;for(int j=0;j<10;j++)used+=sm->jobs[j];
                        int px=W/2-450,py=H/2-190;
                        for(int i=0;i<9;i++){
                            int jid=JOB_IDS[i];
                            int col=i%3,row=i/3;int lx=px+24+col*292,ry=py+72+row*76;
                            int minus=lx+174,plus=lx+214;
                            if(mouse_x>=minus&&mouse_x<minus+34&&mouse_y>=ry&&mouse_y<ry+38&&sm->jobs[jid]>0){sm->jobs[jid]--;npcs.sync_jobs(jobs_si,sm->jobs);}
                            if(mouse_x>=plus&&mouse_x<plus+34&&mouse_y>=ry&&mouse_y<ry+38&&used<total){sm->jobs[jid]++;npcs.sync_jobs(jobs_si,sm->jobs);}
                        }
                    }
                }
                continue;
            }
            if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_F11){set_fullscreen(!fullscreen);continue;}
            if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_F12){want_shot=true;continue;}
            if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_t && !e.key.repeat && !p.headless && !creative && !game_over && !paused && !inventory && !crafting && !workbench_menu && !chest_menu && !npc_menu && !jobs_menu && !field_menu && !market_menu && !naming_open && !war_popup && !worldmap.is_open() && !research_open){
                float drop=(p.torso_cut?22.0f:0.0f)+((p.leg_cut[0]&&p.leg_cut[1])?23.0f:0.0f);
                p.headless=true;p.head_landed=false;p.head_impact=false;p.head_roll=0.0f;
                p.head_x=p.x;p.head_y=p.y;p.head_z=p.z+(p.crouch?38.0f:56.0f)-drop;
                float fx=std::cos(p.yaw),fy=std::sin(p.yaw);
                float side=(((int)std::floor((p.x+p.y)*0.013f)&1)?1.0f:-1.0f);
                p.head_vx=-fx*170.0f-fy*side*60.0f;p.head_vy=-fy*170.0f+fx*side*60.0f;
                p.head_vz=285.0f;p.head_land_z=8.0f;p.head_yaw=p.yaw;p.head_pitch=p.pitch;
                p.head_spin=side*6.5f;
                if(TRACE)fprintf(stderr,"PLAYER HEAD CUT (T key)\n");
                continue;
            }
            if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_ESCAPE && !research_open){
                if(npc_menu){npc_menu=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);continue;}
                if(jobs_menu){jobs_menu=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);continue;}
                if(paused){
                    if(pause_page==1){pause_page=0;continue;}
                    paused=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);continue;
                }
                paused=!paused;
                if(paused){
                    worldmap.close();inventory=false;crafting=false;workbench_menu=false;
                    if(chest_menu){chests.set_open(open_chest,false);chest_menu=false;open_chest=-1;if(chest_held_count>0){add_drop(chest_held_id,chest_held_count,chest_held_grade);chest_held_count=0;chest_held_id=0;chest_held_grade=-1;}}
                    pause_page=0;pause_hover=-1;volume_drag=false;
                    SDL_SetRelativeMouseMode(SDL_FALSE);SDL_ShowCursor(SDL_DISABLE);
                    int gmx=0,gmy=0;SDL_GetMouseState(&gmx,&gmy);logical_point(gmx,gmy,mouse_x,mouse_y);
                }else{
                    SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);
                }
                capture=true;
                continue;
            }
            if(paused){
                handle_paused_ui(e);
                continue;
            }            // The player charges and releases MEDICINE/POMEGRANADE.
            if(!inventory&&!crafting&&!workbench_menu&&!chest_menu&&!market_menu&&!paused&&!worldmap.is_open()&&!research_open&&!both_arms()&&(hotbar[selected]==ITEM_MEDICINE||hotbar[selected]==ITEM_POMEGRENADE)){
                if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT&&hotbar_count[selected]>0&&p.grenade_cd<=0.0f){
                    p.grenade_charging=true;p.grenade_charge=0.0f;
                    continue;
                }
                if(e.type==SDL_MOUSEBUTTONUP&&e.button.button==SDL_BUTTON_LEFT&&p.grenade_charging){
                    float ch=p.grenade_charge;p.grenade_charging=false;p.grenade_charge=0.0f;
                    if(hotbar_count[selected]>0&&p.grenade_cd<=0.0f&&!both_arms()){
                        bool pome=(hotbar[selected]==ITEM_POMEGRENADE);
                        hotbar_count[selected]--;
                        if(hotbar_count[selected]<=0){hotbar[selected]=0;hotbar_count[selected]=0;}
                        throw_grenade(pome,ch);
                        p.swing_cd=0.35f;p.grenade_cd=0.0f;
                        if(TRACE)fprintf(stderr,"PLAYER throws %s charge=%.2f (left %d)\n",pome?"pomegranade":"medicine",ch,hotbar_count[selected]);
                    }
                    continue;
                }
            }
            // Ranged weapons use the raw mouse directly: right button holds
            // the sight line, left fires (bow charges and fires on release).
            if(!inventory&&!crafting&&!workbench_menu&&!chest_menu&&!market_menu&&!paused&&!both_arms()&&is_ranged_weapon(hotbar[selected])){
                if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_RIGHT){wstate.aim=true;continue;}
                if(e.type==SDL_MOUSEBUTTONUP&&e.button.button==SDL_BUTTON_RIGHT){wstate.aim=false;continue;}
                if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT){
                    if(hotbar[selected]==ITEM_BOW){wstate.bow_holding=true;wstate.bow_charge=0.0f;}
                    else{
                        {
                            int ammo_tmp=count_item(ITEM_AMMO),arrow_tmp=count_item(ITEM_ARROW);
                            ranged.fire(hotbar[selected],WeaponCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},wstate,p.axe_skill,ammo_tmp,arrow_tmp,one_arm()?2.0f:1.0f);
                            int used=count_item(ITEM_AMMO)-ammo_tmp;if(used>0)consume_item(ITEM_AMMO,used);
                            int ua=count_item(ITEM_ARROW)-arrow_tmp;if(ua>0)consume_item(ITEM_ARROW,ua);
                        }
                    }
                    continue;
                }
                if(e.type==SDL_MOUSEBUTTONUP&&e.button.button==SDL_BUTTON_LEFT&&wstate.bow_holding){
                    {
                        int ammo_tmp=count_item(ITEM_AMMO),arrow_tmp=count_item(ITEM_ARROW);
                        ranged.fire(ITEM_BOW,WeaponCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},wstate,p.axe_skill,ammo_tmp,arrow_tmp,one_arm()?2.0f:1.0f);
                        int used=count_item(ITEM_AMMO)-ammo_tmp;if(used>0)consume_item(ITEM_AMMO,used);
                        int ua=count_item(ITEM_ARROW)-arrow_tmp;if(ua>0)consume_item(ITEM_ARROW,ua);
                    }
                    wstate.bow_holding=false;wstate.bow_charge=0.0f;
                    continue;
                }
            }
            if(e.type==SDL_KEYDOWN && (e.key.keysym.sym>=SDLK_1&&e.key.keysym.sym<=SDLK_5 ||
               e.key.keysym.sym>=SDLK_KP_1&&e.key.keysym.sym<=SDLK_KP_5) &&
               !paused && !game_over && !naming_open && !war_popup){
                int idx=(e.key.keysym.sym>=SDLK_KP_1&&e.key.keysym.sym<=SDLK_KP_5)?
                        (int)(e.key.keysym.sym-SDLK_KP_1):(int)(e.key.keysym.sym-SDLK_1);
                idx=std::clamp(idx,0,4);
                if(idx!=speed_idx){speed_idx=idx;if(TRACE)fprintf(stderr,"WORLD SPEED %.0fx\n",SPEED_MULT[speed_idx]);}
                continue;
            }
            if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_m && !paused){
                worldmap.toggle(p.x,p.y);
                if(worldmap.is_open()){
                    inventory=false;crafting=false;workbench_menu=false;
                    if(chest_menu){chests.set_open(open_chest,false);chest_menu=false;open_chest=-1;}
                    SDL_SetRelativeMouseMode(SDL_FALSE);SDL_ShowCursor(SDL_DISABLE);
                    SDL_WarpMouseInWindow(win,W/2,H/2);worldmap.mouse_move(W/2,H/2);
                }else{
                    SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);
                }
                capture=true;
            }
            if(worldmap.is_open()){
                if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_ESCAPE){
                    if(!worldmap.close_diplomacy()){
                        worldmap.close();SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);
                    }
                }
                if(e.type==SDL_MOUSEMOTION){int gx,gy;logical_point(e.motion.x,e.motion.y,gx,gy);worldmap.mouse_move(gx,gy);}
                if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT){int gx,gy;logical_point(e.button.x,e.button.y,gx,gy);worldmap.mouse_down(gx,gy,W,H,settlements,ship.anchor_x(),ship.anchor_y());}
                if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_RIGHT){int gx,gy;logical_point(e.button.x,e.button.y,gx,gy);worldmap.mouse_right_down(gx,gy,W,H);}
                if(e.type==SDL_MOUSEBUTTONUP&&e.button.button==SDL_BUTTON_LEFT){int gx,gy;logical_point(e.button.x,e.button.y,gx,gy);worldmap.mouse_up(gx,gy,W,H,settlements,ship.anchor_x(),ship.anchor_y());}
                if(e.type==SDL_MOUSEWHEEL){ worldmap.zoom(e.wheel.y>0?1.16f:1.0f/1.16f); }
                continue;
            }
            if(research_open){
                if(e.type==SDL_KEYDOWN&&(e.key.keysym.sym==SDLK_ESCAPE||e.key.keysym.sym==SDLK_r||e.key.keysym.sym==SDLK_e)){
                    research_open=false;rui_panning=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);capture=true;continue;
                }
                if(e.type==SDL_MOUSEMOTION){
                    mouse_x=std::clamp(mouse_x+e.motion.xrel,0,W-1);mouse_y=std::clamp(mouse_y+e.motion.yrel,0,H-1);
                    if(rui_panning){
                        rui.cam_x=rui_camx0-(mouse_x-rui_px)/rui.zoom;
                        rui.cam_y=rui_camy0-(mouse_y-rui_py)/rui.zoom;
                    }
                }
                if(e.type==SDL_MOUSEBUTTONDOWN&&(e.button.button==SDL_BUTTON_RIGHT||e.button.button==SDL_BUTTON_MIDDLE)){
                    rui_panning=true;rui_px=mouse_x;rui_py=mouse_y;rui_camx0=rui.cam_x;rui_camy0=rui.cam_y;continue;
                }
                if(e.type==SDL_MOUSEBUTTONUP&&(e.button.button==SDL_BUTTON_RIGHT||e.button.button==SDL_BUTTON_MIDDLE)){rui_panning=false;continue;}
                if(e.type==SDL_MOUSEWHEEL){
                    float wx,wy;research_screen_to_world(rui,W,H,mouse_x,mouse_y,wx,wy);
                    rui.zoom=std::clamp(rui.zoom*(e.wheel.y>0?1.15f:1.0f/1.15f),0.3f,3.0f);
                    rui.cam_x=wx-(mouse_x-W*0.5f)/rui.zoom;
                    rui.cam_y=wy-(mouse_y-H*0.5f)/rui.zoom;
                    continue;
                }
                if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT){
                    SDL_Rect cards[ResearchSystem::N];research_card_rects(cards);
                    float wx,wy;research_screen_to_world(rui,W,H,mouse_x,mouse_y,wx,wy);
                    if(rui.selected>=0&&research.state(rui.selected)==1){
                        SDL_Rect br=research_button_rect(W,H),fr=research_fund_rect(W,H);
                        if(mouse_x>=fr.x&&mouse_x<fr.x+fr.w&&mouse_y>=fr.y&&mouse_y<fr.y+fr.h){
                            int cost=research.card(rui.selected).cost;
                            int need=cost-(int)research.wallet;if(need<0)need=0;
                            int have=count_item(ITEM_COIN);int mv=std::min(need,have);
                            if(mv>0){consume_item(ITEM_COIN,mv);research.wallet+=mv;}
                            continue;
                        }
                        if(mouse_x>=br.x&&mouse_x<br.x+br.w&&mouse_y>=br.y&&mouse_y<br.y+br.h){
                            int cost=research.card(rui.selected).cost;
                            if(research_open_state_cache_rn>0&&(int)research.wallet>=cost){research.wallet-=cost;research.start(rui.selected);}
                            continue;
                        }
                    }
                    for(int i=0;i<ResearchSystem::N;i++){
                        if(wx>=cards[i].x&&wx<cards[i].x+cards[i].w&&wy>=cards[i].y&&wy<cards[i].y+cards[i].h){
                            rui.selected=i;
                            if(research.state(i)==1&&research_open_state_cache_rn>0){
                                int cost=research.card(i).cost;
                                if((int)research.wallet>=cost){research.wallet-=cost;research.start(i);}
                            }
                            break;
                        }
                    }
                }
                continue;
            }
            if(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_r&&!paused&&!game_over&&!naming_open&&!worldmap.is_open()){
                research_open=true;rui_panning=false;research_fit_view(rui,W,H);inventory=false;crafting=false;workbench_menu=false;
                if(chest_menu){chests.set_open(open_chest,false);chest_menu=false;open_chest=-1;}
                SDL_SetRelativeMouseMode(SDL_FALSE);SDL_ShowCursor(SDL_DISABLE);
                SDL_WarpMouseInWindow(win,W/2,H/2);mouse_x=W/2;mouse_y=H/2;
                capture=true;continue;
            }
            if(e.type==SDL_KEYDOWN){
                if(e.key.keysym.sym>=SDLK_1&&e.key.keysym.sym<=SDLK_8)selected=(int)(e.key.keysym.sym-SDLK_1);
                if(e.key.keysym.sym==SDLK_F1){capture=!capture;SDL_SetRelativeMouseMode(capture?SDL_TRUE:SDL_FALSE);SDL_ShowCursor(capture?SDL_DISABLE:SDL_ENABLE);}
            }
            if(!FREEZE && e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_p){FACE_DEBUG=!FACE_DEBUG;}
            if(!FREEZE && e.type==SDL_KEYDOWN && !inventory && !crafting &&
               !(e.key.keysym.sym>=SDLK_1&&e.key.keysym.sym<=SDLK_8) && e.key.keysym.sym!=SDLK_c && e.key.keysym.sym!=SDLK_m) adjust_hand(e.key.keysym.sym);
            if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_F5){
                teleport_to_biome(14); // Colorful Forest
            }
            if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_F9){
                save_game(save_path(game_slot),p,hotbar,hotbar_count,inv,inv_count,hotbar_grade,inv_grade,selected,wstate,captured_count,world_clock,world_seed,blocks,workbenches,chests,farms,settlements,npcs,ship,horses,deliveries,stones,clays,markets,worldmap,armor_dur,hotbar_adur,inv_adur);
            }
            if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_F3){
                teleport_to_biome(15); // Masonry stone biome
            }
            if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_F4){teleport_to_biome(9);} // Barren Rocks
            if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_F6){teleport_to_biome(12);} // Black Forest
            if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_F7){int si=settlements.nearest(p.x,p.y);const Settlement*st=settlements.get(si);if(st){p.x=st->x;p.y=st->y;p.z=0.0f;}}
            if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_e){
                if(market_menu){if(market_drag_count>0){add_drop(market_drag_id,market_drag_count,market_drag_grade);market_drag_count=0;}market_menu=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);continue;}
                if(riding){float hx,hy;if(horses.mounted_position(hx,hy)){p.x=hx-28.0f;p.y=hy;}horses.dismount();riding=false;p.z=0.0f;p.vz=0.0f;continue;}
                {int hi=horses.nearest(p.x,p.y,190.0f);if(hi>=0){horses.mount(hi);riding=true;float hx,hy;horses.mounted_position(hx,hy);p.x=hx;p.y=hy;p.z=62.0f;p.vz=0.0f;continue;}}
                if(npc_menu){npc_menu=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);continue;}
                if(jobs_menu){jobs_menu=false;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);continue;}
                if(ship.near(p.x,p.y,260.0f)){market_menu=true;market_selected=0;market_scroll=0;inventory=false;crafting=false;workbench_menu=false;SDL_SetRelativeMouseMode(SDL_FALSE);SDL_ShowCursor(SDL_DISABLE);continue;}
                int jp=workbenches.jobs_post_near(p.x,p.y,160.0f);
                if(jp>=0){
                    float jx=p.x,jy=p.y;
                    const auto& allwb=workbenches.all();
                    if(jp<(int)allwb.size()){jx=(allwb[jp].bx+0.5f)*32.0f;jy=(allwb[jp].by+0.5f)*32.0f;}
                    int si=settlements.conquered_area_index(jx,jy);
                    if(si<0){int ns=settlements.nearest(jx,jy);const Settlement*ss=settlements.get(ns);if(ss&&ss->conquered&&std::hypot(jx-ss->x,jy-ss->y)<=ss->clear_radius+300.0f)si=ns;}
                    if(si>=0){npcs.recount_jobs();jobs_menu=true;jobs_si=si;inventory=false;crafting=false;workbench_menu=false;SDL_SetRelativeMouseMode(SDL_FALSE);SDL_ShowCursor(SDL_DISABLE);}
                    continue;
                }
                if(chest_menu){
                    chests.set_open(open_chest,false);chest_menu=false;open_chest=-1;
                    if(chest_held_count>0){add_drop(chest_held_id,chest_held_count,chest_held_grade);chest_held_count=0;chest_held_id=0;chest_held_grade=-1;}
                } else {
                    int ci=chests.nearest(p.x,p.y,110.0f);
                    if(ci>=0){chest_menu=true;open_chest=ci;chests.set_open(ci,true);inventory=false;crafting=false;workbench_menu=false;}
                    else if(workbench_menu){workbench_menu=false;}
                    else if(workbenches.near(p.x,p.y,140.0f)){workbench_menu=true;inventory=false;crafting=false;wb_scroll=0;}
                    else {inventory=!inventory;if(inventory)crafting=false;if(!inventory)capture=true;}
                }
            }
            if(e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_c){workbench_menu=false;if(chest_menu){chests.set_open(open_chest,false);chest_menu=false;open_chest=-1;if(chest_held_count>0){add_drop(chest_held_id,chest_held_count,chest_held_grade);chest_held_count=0;chest_held_id=0;chest_held_grade=-1;}}crafting=!crafting;if(crafting){inventory=false;}capture=true;}
            if(e.type==SDL_MOUSEWHEEL){
                if(workbench_menu)wb_scroll=std::clamp(wb_scroll-e.wheel.y,0,6);
                else selected=(selected-e.wheel.y+8)%8;
            }
            if((inventory||crafting||workbench_menu||chest_menu||npc_menu||jobs_menu||market_menu) && e.type==SDL_MOUSEMOTION){mouse_x=std::clamp(mouse_x+e.motion.xrel,0,W-1);mouse_y=std::clamp(mouse_y+e.motion.yrel,0,H-1);}
            if(crafting && e.type==SDL_MOUSEBUTTONDOWN && e.button.button==1){
                int px=W/2-330,py=H/2-190;
                if(mouse_x>=px+40&&mouse_x<=px+430&&mouse_y>=py+210&&mouse_y<=py+270){
                    int total=0;
                    for(int i=0;i<8;i++)if(is_wood_item(hotbar[i]))total+=hotbar_count[i];
                    for(int i=0;i<32;i++)if(is_wood_item(inv[i]))total+=inv_count[i];
                    if(total>=100){
                        int left=100;
                        for(int i=0;i<8&&left>0;i++)if(is_wood_item(hotbar[i])){int n=std::min(left,hotbar_count[i]);hotbar_count[i]-=n;left-=n;if(hotbar_count[i]<=0){hotbar[i]=0;hotbar_count[i]=0;}}
                        for(int i=0;i<32&&left>0;i++)if(is_wood_item(inv[i])){int n=std::min(left,inv_count[i]);inv_count[i]-=n;left-=n;if(inv_count[i]<=0){inv[i]=0;inv_count[i]=0;}}
                        add_drop(ITEM_WORKBENCH,1);
                    }
                }
            }
            if(chest_menu && e.type==SDL_MOUSEBUTTONDOWN && (e.button.button==1||e.button.button==3)){
                ChestEntity* ch=chests.get(open_chest);if(!ch){chest_menu=false;open_chest=-1;}
                else{
                    const int slot=40,pad=5,filterH=28;
                    int pw=8*slot+9*pad;
                    int chestH=8*slot+9*pad, playerH=5*slot+6*pad;
                    int totalH=22+filterH+chestH+12+22+playerH+14;
                    int x0=W/2-pw/2,y0=H/2-totalH/2;
                    int ax=x0+pw/2-70,ay=y0+26;
                    if(mouse_y>=ay-10&&mouse_y<=ay+18&&mouse_x>=ax&&mouse_x<=ax+140){
                        if(mouse_x<ax+28)chests.cycle_filter(open_chest,-1);
                        else if(mouse_x>ax+112)chests.cycle_filter(open_chest,1);
                        continue;
                    }
                    int zone=-1,idx=-1;
                    int cy0=y0+22+filterH+pad, py0=y0+22+filterH+chestH+12+22+pad;
                    if(mouse_x>=x0+pad&&mouse_x<x0+pad+8*slot&&mouse_y>=cy0&&mouse_y<cy0+8*slot){
                        int ix=(mouse_x-(x0+pad))/(slot+pad),iy=(mouse_y-cy0)/(slot+pad);
                        if(ix>=0&&ix<8&&iy>=0&&iy<8){zone=0;idx=iy*8+ix;}
                    } else if(mouse_x>=x0+pad&&mouse_x<x0+pad+8*slot&&mouse_y>=py0&&mouse_y<py0+5*slot){
                        int ix=(mouse_x-(x0+pad))/(slot+pad),iy=(mouse_y-py0)/(slot+pad);
                        if(ix>=0&&ix<8&&iy>=0&&iy<5){zone=1;idx=iy*8+ix;}
                    }
                    if(zone<0)continue;
                    int* id;int* ct;int* gr;
                    if(zone==0){id=&ch->ids[idx];ct=&ch->counts[idx];gr=&ch->grades[idx];}
                    else if(idx<8){id=&hotbar[idx];ct=&hotbar_count[idx];gr=&hotbar_grade[idx];}
                    else{id=&inv[idx-8];ct=&inv_count[idx-8];gr=&inv_grade[idx-8];}
                    if(zone==0&&chest_held_count>0&&!chests.accepts(open_chest,chest_held_id))continue;
                    bool stolen=false;
                    if(e.button.button==3){
                        if(chest_held_count<=0&&*ct>0){int n=(*ct+1)/2;chest_held_id=*id;chest_held_count=n;chest_held_grade=*gr;*ct-=n;if(*ct<=0){*id=0;*ct=0;*gr=-1;}if(zone==0)stolen=true;}
                        else if(chest_held_count>0&&*ct==0){*id=chest_held_id;*ct=1;*gr=chest_held_grade;chest_held_count--;if(chest_held_count<=0){chest_held_id=0;chest_held_grade=-1;}}
                    } else if(chest_held_count<=0){
                        if(*ct>0){chest_held_id=*id;chest_held_count=*ct;chest_held_grade=*gr;*id=0;*ct=0;*gr=-1;if(zone==0)stolen=true;}
                    } else {
                        if(*ct==0){*id=chest_held_id;*ct=chest_held_count;*gr=chest_held_grade;chest_held_id=0;chest_held_count=0;chest_held_grade=-1;}
                        else if(*id==chest_held_id){int old=*ct;int n=std::min(100-*ct,chest_held_count);if(*gr>=0&&chest_held_grade>=0)*gr=quality_merge(*gr,old,chest_held_grade,n);*ct+=n;chest_held_count-=n;if(chest_held_count<=0){chest_held_id=0;chest_held_grade=-1;}}
                        else {std::swap(*id,chest_held_id);std::swap(*ct,chest_held_count);std::swap(*gr,chest_held_grade);if(zone==0)stolen=true;}
                    }
                    // Stealing anything from another power's chest aggroes that
                    // power: alliance breaks, and it declares war on the player.
                    if(stolen){
                        int owner=0;float bd=2500.0f;
                        float cwx=(ch->bx+.5f)*32.0f,cwy=(ch->by+.5f)*32.0f;
                        for(int k=0;k<settlements.count();k++){
                            const Settlement*ks=settlements.get(k);
                            if(!ks||ks->faction<1||ks->faction>4)continue;
                            if(ks->faction==settlements.player_faction)continue;
                            float d=std::hypot(ks->x-cwx,ks->y-cwy);
                            if(d<bd){bd=d;owner=ks->faction;}
                        }
                        if(owner>0){
                            if(diplomacy.allyBetween(settlements.player_faction,owner)){
                                diplomacy.breakAllianceBetween(settlements.player_faction,owner);
                                if(TRACE)fprintf(stderr,"ALLIANCE player broke alliance with %s (stole from their chest)\n",faction_name(owner));
                            }
                            if(!diplomacy.atWarBetween(settlements.player_faction,owner)){
                                if(TRACE)fprintf(stderr,"CHEST THEFT -> declares war on %s\n",faction_name(owner));
                                declareWarFull(settlements.player_faction,owner);
                            }
                        }
                    }
                }
            }
            if(workbench_menu && e.type==SDL_MOUSEBUTTONDOWN && e.button.button==1){
                int px=W/2-360,py=H/2-210;
                int costs[10]={50,100,100,50,25,50,30,75,75,5};int items[10]={ITEM_CAMPFIRE,ITEM_ARTISAN_TABLE,ITEM_BREWER_TABLE,ITEM_CHEST,ITEM_SHOVEL,ITEM_JOBS_POST,ITEM_HITCHING_POST,ITEM_PIGEON_COOP,ITEM_PICKAXE,ITEM_WALL};
                for(int r=0;r<4;r++){
                    int i=wb_scroll+r;if(i>=10)break;
                    int by=py+108+r*70;
                    if(mouse_x>=px+500&&mouse_x<=px+660&&mouse_y>=by&&mouse_y<=by+48){
                        if(take_wood(costs[i])||creative)add_drop(items[i],1);
                    }
                }
            }
            if(inventory && e.type==SDL_MOUSEBUTTONDOWN && e.button.button==1){
                int px=W/2-460,py=H/2-270,tx=px+340,ty=py+16;int gx=tx,gy=py+100;int hit=-1,zone=-1;
                int armor_x=gx+123,armor_y=py+380;
                if(mouse_x>=armor_x&&mouse_x<armor_x+4*60&&mouse_y>=armor_y&&mouse_y<armor_y+54){
                    int i=(mouse_x-armor_x)/60;if(i>=0&&i<4&&(mouse_x-armor_x)%60<54){hit=i;zone=2;}
                }
                if(zone<0&&mouse_y>=ty+22&&mouse_y<ty+22+54){int i=(mouse_x-tx)/(54+6);if(i>=0&&i<8){hit=i;zone=0;}}
                else if(zone<0&&mouse_x>=gx&&mouse_y>=gy){int ix=(mouse_x-gx)/60,iy=(mouse_y-gy)/60;if(ix>=0&&ix<8&&iy>=0&&iy<4){hit=iy*8+ix;zone=1;}}
                if(zone>=0&&!(zone==2&&armor_dur[hit]<=0)){drag_zone=zone;drag_idx=hit;}
            }
            if(inventory && e.type==SDL_MOUSEBUTTONUP && e.button.button==1 && drag_zone>=0){
                int px=W/2-460,py=H/2-270,tx=px+340,ty=py+16;int gx=tx,gy=py+100;int hit=-1,zone=-1;
                int armor_x=gx+123,armor_y=py+380;
                if(mouse_x>=armor_x&&mouse_x<armor_x+4*60&&mouse_y>=armor_y&&mouse_y<armor_y+54){
                    int i=(mouse_x-armor_x)/60;if(i>=0&&i<4&&(mouse_x-armor_x)%60<54){hit=i;zone=2;}
                }
                if(zone<0&&mouse_y>=ty+22&&mouse_y<ty+22+54){int i=(mouse_x-tx)/(54+6);if(i>=0&&i<8){hit=i;zone=0;}}
                else if(zone<0&&mouse_x>=gx&&mouse_y>=gy){int ix=(mouse_x-gx)/60,iy=(mouse_y-gy)/60;if(ix>=0&&ix<8&&iy>=0&&iy<4){hit=iy*8+ix;zone=1;}}
                if(zone>=0){
                    if(zone==2){
                        int srcId=0,srcCt=0,srcDur=0;int*si_id=nullptr;int*si_ct=nullptr;int*si_gr=nullptr;int*si_ad=nullptr;
                        if(drag_zone==2){srcId=armor_item_for_slot(drag_idx);srcCt=1;srcDur=armor_dur[drag_idx];}
                        else if(drag_zone==0){si_id=&hotbar[drag_idx];si_ct=&hotbar_count[drag_idx];si_gr=&hotbar_grade[drag_idx];si_ad=&hotbar_adur[drag_idx];srcId=*si_id;srcCt=*si_ct;srcDur=*si_ad;}
                        else{si_id=&inv[drag_idx];si_ct=&inv_count[drag_idx];si_gr=&inv_grade[drag_idx];si_ad=&inv_adur[drag_idx];srcId=*si_id;srcCt=*si_ct;srcDur=*si_ad;}
                        if(srcId>0&&srcCt>0&&armor_slot_for_item(srcId)==hit&&drag_zone!=2){
                            int oldItem=(armor_dur[hit]>0)?armor_item_for_slot(hit):0;
                            int oldDur=armor_dur[hit];
                            int newDur=srcDur>0?srcDur:5;
                            (*si_ct)--;if(*si_ct<=0){*si_id=0;*si_ct=0;*si_gr=-1;*si_ad=0;}
                            armor_dur[hit]=newDur;
                            if(oldItem){
                                if(*si_id==0&&*si_ct<=0){*si_id=oldItem;*si_ct=1;*si_gr=-1;*si_ad=oldDur;}
                                else add_armor_dur(oldItem,oldDur);
                            }
                            if(TRACE)fprintf(stderr,"ARMOR EQUIP slot=%d item=%s dur=%d\n",hit,item_name(armor_item_for_slot(hit)),newDur);
                        }
                    } else if(drag_zone==2){
                        if(armor_dur[drag_idx]>0){
                            int*did=(zone==0?&hotbar[hit]:&inv[hit]);int*dct=(zone==0?&hotbar_count[hit]:&inv_count[hit]);int*dgr=(zone==0?&hotbar_grade[hit]:&inv_grade[hit]);int*dad=(zone==0?&hotbar_adur[hit]:&inv_adur[hit]);
                            int id=armor_item_for_slot(drag_idx);
                            if(*did==0||*dct<=0){*did=id;*dct=1;*dgr=-1;*dad=armor_dur[drag_idx];armor_dur[drag_idx]=0;}
                        }
                    } else {
                        int*si_id;int*si_ct;int*si_gr;int*si_ad;int*ds_id;int*ds_ct;int*ds_gr;int*ds_ad;
                        if(drag_zone==0){si_id=&hotbar[drag_idx];si_ct=&hotbar_count[drag_idx];si_gr=&hotbar_grade[drag_idx];si_ad=&hotbar_adur[drag_idx];}
                        else{si_id=&inv[drag_idx];si_ct=&inv_count[drag_idx];si_gr=&inv_grade[drag_idx];si_ad=&inv_adur[drag_idx];}
                        if(zone==0){ds_id=&hotbar[hit];ds_ct=&hotbar_count[hit];ds_gr=&hotbar_grade[hit];ds_ad=&hotbar_adur[hit];}
                        else{ds_id=&inv[hit];ds_ct=&inv_count[hit];ds_gr=&inv_grade[hit];ds_ad=&inv_adur[hit];}
                        if(si_id!=ds_id&&*si_id>0&&*si_ct>0){
                            if(*ds_id==0||*ds_ct<=0){
                                *ds_id=*si_id;*ds_ct=*si_ct;*ds_gr=*si_gr;*ds_ad=*si_ad;
                                *si_id=0;*si_ct=0;*si_gr=-1;*si_ad=0;
                            } else if(*ds_id==*si_id&&!is_armor_item(*si_id)){
                                int room=100-*ds_ct;
                                if(room>0){
                                    int n=std::min(room,*si_ct);
                                    if(*ds_gr>=0&&*si_gr>=0)*ds_gr=quality_merge(*ds_gr,*ds_ct,*si_gr,n);
                                    *ds_ct+=n;*si_ct-=n;
                                    if(*si_ct<=0){*si_id=0;*si_ct=0;*si_gr=-1;*si_ad=0;}
                                }
                            } else {
                                std::swap(*si_id,*ds_id);std::swap(*si_ct,*ds_ct);std::swap(*si_gr,*ds_gr);std::swap(*si_ad,*ds_ad);
                            }
                        }
                    }
                }
                drag_zone=-1;drag_idx=-1;
            }
            if(!FREEZE && e.type==SDL_MOUSEMOTION && capture && !crafting && !inventory && !workbench_menu && !chest_menu && !paused){
                if(ghost){gc.yaw+=e.motion.xrel*0.0032f;gc.pitch=std::max(-PITCH_LIMIT,std::min(PITCH_LIMIT,gc.pitch-e.motion.yrel*0.0028f));}
                else {p.yaw+=e.motion.xrel*0.0032f;p.pitch=std::max(-PITCH_LIMIT,std::min(PITCH_LIMIT,p.pitch-e.motion.yrel*0.0028f));}
            }
            // Left-click a CONQUERED person to open their card/inventory.
            if(!npc_menu && !workbench_menu && !chest_menu && !market_menu && !inventory && !crafting && !paused &&
               e.type==SDL_MOUSEBUTTONDOWN && e.button.button==SDL_BUTTON_LEFT && capture){
                int ni=npcs.pick_conquered(NpcCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},6.0f*BLOCK);
                if(ni>=0){npc_menu=true;open_npc=ni;if(npcs.npc_is_musician(ni))musician_skip_requested=true;SDL_SetRelativeMouseMode(SDL_FALSE);SDL_ShowCursor(SDL_DISABLE);continue;}
            }
            bool farmAction=false;
            if(!workbench_menu && !chest_menu && !inventory && !crafting && !paused &&
               e.type==SDL_MOUSEBUTTONDOWN && (e.button.button==1||e.button.button==3) && capture){
                BlockCamera bc{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch};BlockHit bh;
                if(blocks.raycast(bc,6.0f*BLOCK,bh)){
                    int tx=bh.bx,ty=bh.by;
                    int sel=hotbar[selected];
                    if(sel==ITEM_SHOVEL){
                        if(farms.till(tx,ty)){plants.clear_at(tx,ty,SDL_GetTicks()/1000.0f);p.swing_anim=SWING_ANIM;farmAction=true;}
                    } else {
                        // Harvest mature crops first, even when a seed is held.
                        int cropKind=-1;
                        if(farms.harvest(tx,ty,cropKind)||settlements.harvest_at(tx,ty,cropKind)){
                            add_farm_yield(cropKind,p.farming_skill);p.farming_skill=std::min(8.0f,p.farming_skill+0.01f);farmAction=true;
                        } else {
                            int kind=seed_kind(sel);
                            if(kind>=0&&hotbar_count[selected]>0&&biome_allows_crop(kind,tx,ty)){
                                bool ok=farms.plant(tx,ty,kind)||settlements.plant_at(tx,ty,kind);
                                if(ok){consume_selected();p.farming_skill=std::min(8.0f,p.farming_skill+0.01f);farmAction=true;}
                            }
                        }
                    }
                }
            }
            // Breeding: three wheat in the selected hand.  First click picks
            // the first horse, second click a nearby second horse.  A valid pair
            // starts the heart animation and consumes the three wheat.
            if(!workbench_menu && !chest_menu && !inventory && !crafting && !riding && !paused && !both_arms() &&
               e.type==SDL_MOUSEBUTTONDOWN && e.button.button==SDL_BUTTON_LEFT && capture &&
               hotbar[selected]==ITEM_WHEAT && hotbar_count[selected]>=3){
                int hi=horses.pick(p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch,6.0f*BLOCK);
                if(hi>=0){
                    int br=horses.breed_click(hi,p.x,p.y,hotbar_count[selected]);
                    if(br==1){
                        hotbar_count[selected]-=3;
                        if(hotbar_count[selected]<=0){hotbar[selected]=0;hotbar_count[selected]=0;}
                    }
                    continue;
                }
            }
            bool plantPicked=false;
            if(!workbench_menu && !chest_menu && !farmAction && !both_arms() && e.type==SDL_MOUSEBUTTONDOWN && capture && !inventory &&
               (e.button.button==SDL_BUTTON_LEFT||e.button.button==SDL_BUTTON_RIGHT)){
                PlantHarvest ph; float nowp=SDL_GetTicks()/1000.0f;
                if(plants.harvest(PlantCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},nowp,220.0f,ph)){
                    add_harvest(ph);
                    p.farming_skill=std::min(8.0f,p.farming_skill+0.01f); // Python gain_farming(0.02) * FARM_SLOW 0.5
                    plantPicked=true;
                }
            }
            bool foodEaten=false;
            if(!workbench_menu && !chest_menu && !farmAction && !plantPicked && !both_arms() && e.type==SDL_MOUSEBUTTONDOWN && capture && !inventory &&
               e.button.button==SDL_BUTTON_LEFT && is_food_item(hotbar[selected]) && hotbar_count[selected]>0){
                // Python: player.eat(g.eat_restore), where eat_restore is 35.
                p.hunger=std::min(p.max_hunger,p.hunger+35.0f);
                hotbar_count[selected]--;
                if(hotbar_count[selected]<=0){hotbar[selected]=0;hotbar_count[selected]=0;}
                foodEaten=true;
            }
            if(!plantPicked && !foodEaten && !farmAction && !workbench_menu && !chest_menu && !both_arms() && e.type==SDL_MOUSEBUTTONDOWN && capture && !inventory && !crafting &&
               e.button.button==SDL_BUTTON_RIGHT && hotbar[selected]==ITEM_CHEST && hotbar_count[selected]>0){
                BlockCamera bc{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch};BlockHit bh;
                if(blocks.raycast(bc,6.0f*BLOCK,bh)){
                    int tx=bh.bx,ty=bh.by,tz=bh.bz;if(bh.block){tx+=bh.nx;ty+=bh.ny;tz+=bh.nz;}else tz=0;
                    bool spot=true;
                    for(int ox=-1;ox<=1&&spot;ox++)for(int oy=-1;oy<=1;oy++){
                        if(chests.occupied(tx+ox,ty+oy)||workbenches.occupied(tx+ox,ty+oy,tz)){spot=false;break;}
                    }
                    if(tz>=0&&spot&&!blocks.occupied(tx,ty,tz)&&(tz>0||!settlements.has_field(tx,ty))&&
                       !chests.overlaps_player(tx,ty,p.x,p.y,p.z,12.0f,58.0f,tz)){
                        if(chests.place(tx,ty,tz)){consume_selected();}
                    }
                }
            }
            if(!plantPicked && !foodEaten && !farmAction && !workbench_menu && !chest_menu && !both_arms() && e.type==SDL_MOUSEBUTTONDOWN && capture && !inventory && !crafting &&
               e.button.button==SDL_BUTTON_RIGHT &&
               (hotbar[selected]==ITEM_WORKBENCH||hotbar[selected]==ITEM_ARTISAN_TABLE||
                hotbar[selected]==ITEM_BREWER_TABLE||hotbar[selected]==ITEM_JOBS_POST||hotbar[selected]==ITEM_HITCHING_POST||hotbar[selected]==ITEM_PIGEON_COOP) && hotbar_count[selected]>0){
                int item=hotbar[selected];
                int kind=item==ITEM_WORKBENCH?0:(item==ITEM_ARTISAN_TABLE?1:(item==ITEM_BREWER_TABLE?2:(item==ITEM_JOBS_POST?4:(item==ITEM_HITCHING_POST?5:(item==ITEM_PIGEON_COOP?6:3)))));
                BlockCamera bc{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch};
                BlockHit bh;
                if(blocks.raycast(bc,6.0f*BLOCK,bh)){
                    int tx=bh.bx,ty=bh.by,tz=bh.bz;
                    if(bh.block){tx+=bh.nx;ty+=bh.ny;tz+=bh.nz;}
                    else tz=0;
                    int rot=(std::abs(std::cos(p.yaw))>=std::abs(std::sin(p.yaw)))?0:1;
                    bool free=true;
                    int c[2][2];c[0][0]=tx;c[0][1]=ty;c[1][0]=((kind==3||kind==4||kind==5)?tx:(rot?tx:tx+1));c[1][1]=((kind==3||kind==4||kind==5)?ty:(rot?ty+1:ty));
                    for(int i=0;i<2;i++)if(blocks.occupied(c[i][0],c[i][1],tz)||workbenches.occupied(c[i][0],c[i][1],tz)||chests.occupied(c[i][0],c[i][1])||settlements.has_field(c[i][0],c[i][1]))free=false;
                    // Never hug or collide with a chest or another building: keep
                    // the 3x3 neighbourhood of both footprint cells clear.
                    for(int i=0;i<2&&free;i++)for(int ox=-1;ox<=1&&free;ox++)for(int oy=-1;oy<=1;oy++){
                        if(chests.occupied(c[i][0]+ox,c[i][1]+oy)||workbenches.occupied(c[i][0]+ox,c[i][1]+oy,tz)){free=false;break;}
                    }
                    if(tz>=0&&free&&!workbenches.overlaps_player(tx,ty,tz,rot,p.x,p.y,p.z,12.0f,58.0f,kind)){
                        if(workbenches.place(tx,ty,tz,rot,kind)){
                            consume_selected();
                            if(kind==1||kind==2)npcs.auto_assign_jobs();
                        }
                    }
                }
            }
            if(!plantPicked && !foodEaten && !farmAction && !workbench_menu && !chest_menu && !both_arms() && e.type==SDL_MOUSEBUTTONDOWN && capture && !inventory && !crafting &&
               e.button.button==SDL_BUTTON_RIGHT && hotbar[selected]==ITEM_CAMPFIRE && hotbar_count[selected]>0){
                BlockCamera bc{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch};BlockHit bh;
                if(blocks.raycast(bc,6.0f*BLOCK,bh)){
                    int tx=bh.bx,ty=bh.by,tz=bh.bz;
                    if(bh.block){tx+=bh.nx;ty+=bh.ny;tz+=bh.nz;}else tz=0;
                    float wx=(tx+0.5f)*BLOCK,wy=(ty+0.5f)*BLOCK;
                    int rot=(std::abs(std::cos(p.yaw))>=std::abs(std::sin(p.yaw)))?0:1;
                    bool free=(tz==0);
                    if(blocks.occupied(tx,ty,tz)||workbenches.occupied(tx,ty,tz)||chests.occupied(tx,ty)||settlements.has_field(tx,ty))free=false;
                    if(free&&!workbenches.overlaps_player(tx,ty,tz,rot,p.x,p.y,p.z,12.0f,58.0f,3)){
                        int nsi=settlements.found_settlement(wx,wy);
                        if(nsi>=0){
                            consume_selected();
                            ship.unlock_settlement(settlements,nsi);
                            worldmap.discover_home(nsi,settlements.player_faction);
                            if(TRACE)fprintf(stderr,"CAMPFIRE FOUNDED settlement=%d at %.0f,%.0f\n",nsi,wx,wy);
                        }
                    }
                }
            }
            if(!plantPicked && !foodEaten && !farmAction && !workbench_menu && !chest_menu && !both_arms() && e.type==SDL_MOUSEBUTTONDOWN && capture && !inventory && !crafting &&
               e.button.button==SDL_BUTTON_RIGHT && hotbar[selected]==ITEM_WALL && hotbar_count[selected]>0){
                BlockCamera bc{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch};BlockHit bh;
                if(blocks.raycast(bc,6.0f*BLOCK,bh)){
                    int tx=bh.bx,ty=bh.by,tz=bh.bz;
                    if(bh.block){tx+=bh.nx;ty+=bh.ny;tz+=bh.nz;}else tz=0;
                    float cf=std::cos(p.yaw),sf=std::sin(p.yaw);
                    int rot=(std::abs(cf)>=std::abs(sf))?1:0;
                    if(tz>=0&&!blocks.occupied(tx,ty,tz)&&!workbenches.occupied(tx,ty,tz)&&!chests.occupied(tx,ty)&&
                       !workbenches.overlaps_player(tx,ty,tz,rot,p.x,p.y,p.z,12.0f,58.0f,8)){
                        if(workbenches.place(tx,ty,tz,rot,8)){
                            consume_selected();
                        }
                    }
                }
            }
            if(!plantPicked && !foodEaten && !farmAction && !workbench_menu && !chest_menu && !both_arms() && e.type==SDL_MOUSEBUTTONDOWN && capture && !inventory && !crafting &&
               e.button.button==SDL_BUTTON_RIGHT && hotbar[selected]==ITEM_BED && hotbar_count[selected]>0){
                BlockCamera bc{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch};BlockHit bh;
                if(blocks.raycast(bc,6.0f*BLOCK,bh)){
                    int tx=bh.bx,ty=bh.by,tz=bh.bz;
                    if(bh.block){tx+=bh.nx;ty+=bh.ny;tz+=bh.nz;}else tz=0;
                    int rot=(std::abs(std::cos(p.yaw))>=std::abs(std::sin(p.yaw)))?0:1;
                    int c[2][2],cnt=0;camp_wb_cells(tx,ty,rot,9,c,cnt);
                    bool free=tz>=0;
                    for(int i=0;i<cnt&&free;i++)if(blocks.occupied(c[i][0],c[i][1],tz)||workbenches.occupied(c[i][0],c[i][1],tz)||chests.occupied(c[i][0],c[i][1])||settlements.has_field(c[i][0],c[i][1]))free=false;
                    if(free&&!workbenches.overlaps_player(tx,ty,tz,rot,p.x,p.y,p.z,12.0f,58.0f,9)){
                        if(workbenches.place(tx,ty,tz,rot,9))consume_selected();
                    }
                }
            }
            if(!plantPicked && !foodEaten && !farmAction && !workbench_menu && !chest_menu && !both_arms() && e.type==SDL_MOUSEBUTTONDOWN && capture && !inventory &&
               e.button.button==SDL_BUTTON_RIGHT && hotbar[selected]==ITEM_BEDROLL && hotbar_count[selected]>0){
                BlockCamera bc{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch};BlockHit bh;
                if(blocks.raycast(bc,6.0f*BLOCK,bh)&&!bh.block){
                    float wx=(bh.bx+.5f)*BLOCK,wy=(bh.by+.5f)*BLOCK;
                    if(settlements.place_bedroll(wx,wy)){consume_selected();}
                }
            }
            if(!plantPicked && !foodEaten && !farmAction && !workbench_menu && !chest_menu && !both_arms() && e.type==SDL_MOUSEBUTTONDOWN && capture && !inventory &&
               (e.button.button==SDL_BUTTON_RIGHT ||
                (e.button.button==SDL_BUTTON_LEFT &&
                 (is_wood_item(hotbar[selected])||is_stone_item(hotbar[selected])||is_clay_item(hotbar[selected]))))){
                BlockCamera bc{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch};
                BlockHit bh; int id=hotbar[selected];
                bool wood=is_wood_item(id);
                bool buildable=wood||is_stone_item(id)||is_clay_item(id);
                if(buildable&&hotbar_count[selected]>0&&blocks.raycast(bc,6.0f*BLOCK,bh)){
                    int tx=bh.bx,ty=bh.by,tz=bh.bz;
                    if(bh.block){tx+=bh.nx;ty+=bh.ny;tz+=bh.nz;}
                    else tz=0;
                    if(tz>=0){
                        if(blocks.place(tx,ty,tz,id)){
                            if(wood)trees.remove_stump_at((tx+0.5f)*BLOCK,(ty+0.5f)*BLOCK);
                            // Allow placing the block wherever the crosshair points;
                            // if it intersects the player, stand on top of it.
                            if(blocks.overlaps_player(tx,ty,tz,p.x,p.y,p.z,12.0f,58.0f)){
                                p.z=(float)(tz+1)*BLOCK; p.vz=0.0f;
                            }
                            consume_selected();
                        }
                    }
                }
            }
            if(!workbench_menu && !chest_menu && !farmAction && !plantPicked && !foodEaten && !both_arms() && e.type==SDL_MOUSEBUTTONDOWN && e.button.button==1 && capture && !inventory && hotbar[selected]==ITEM_AXE && p.swing_cd<=0.0f && player_stagger<=0.0f){
                // Python: Player.start_swing() sets swing_cd from the current
                // axe skill; resolve_swing() then grants the axe gain.
                p.swing_cd=axe_cooldown(p.axe_skill)*(one_arm()?2.0f:1.0f);
                p.swing_anim=SWING_ANIM;
                float now=SDL_GetTicks()/1000.0f;
                gain_axe(p); // exactly one gain per committed swing
                int axeLvlNow=skill_level(p.axe_skill,0.0f,1.0f,8);
                if(axeLvlNow>last_axe_level){last_axe_level=axeLvlNow;level_fx=level_fx_life;level_fx_level=axeLvlNow;}
                BlockStrike bs=blocks.axe_hit(BlockCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},now);
                if(bs.hit){
                    if(bs.broken)add_drop(bs.type,1);
                } else {
                    WorkbenchStrike ws=workbenches.axe_hit(WorkbenchCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},6.0f*BLOCK);
                    if(ws.hit){if(ws.broken)add_drop(ws.item?ws.item:ITEM_WORKBENCH,1);}
                    else {
                    ChestStrike cs=chests.axe_hit(ChestCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},6.0f*BLOCK);
                    if(cs.hit){if(cs.broken)add_drop(cs.item?cs.item:ITEM_CHEST,1);}
                    else {
                    BedrollStrike br=settlements.axe_hit_bedroll(SettlementCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},6.0f*BLOCK);
                    if(br.hit){if(br.broken)add_drop(br.item?br.item:ITEM_BEDROLL,1);}
                    else {
                    BedrollStrike cf=settlements.axe_hit_campfire(SettlementCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},6.0f*BLOCK);
                    if(cf.hit){if(cf.broken)add_drop(cf.item?cf.item:ITEM_CAMPFIRE,1);}
                    else {
                    bool npcHit=creative?false:npcs.axe_hit(NpcCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},6.0f*BLOCK,p.axe_skill);
                    if(!npcHit){
                    TreeHitResult hr;int maxHits=creative?8:1;
                    for(int ht=0;ht<maxHits;ht++){
                        TreeHitResult r=trees.hit(TreeCamera{p.x,p.y,p.z+56.0f,p.yaw,p.pitch},p.x,p.y,now);
                        if(!r.hit)break;hr=r;if(hr.felled)break;
                    }
                    if(!hr.hit){
                        for(int ht=0;ht<maxHits;ht++){
                            TreeHitResult r=settlements.axe_hit_orchard(SettlementCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},6.0f*BLOCK,now);
                            if(!r.hit)break;hr=r;if(hr.felled)break;
                        }
                    }
                    if(hr.hit && hr.felled && hr.drop_id){
                        add_drop(hr.drop_id,hr.drop_amount);
                        if(hr.extra_id)add_drop(hr.extra_id,hr.extra_amount,hr.extra_grade);
                        log_hand();
                    }
                    }
                    }
                    }
                    }
                    }
                }
            }
            if(!workbench_menu && !chest_menu && !farmAction && !plantPicked && !foodEaten && !both_arms() && e.type==SDL_MOUSEBUTTONDOWN && e.button.button==1 && capture && !inventory && hotbar[selected]==ITEM_PICKAXE && p.swing_cd<=0.0f){
                p.swing_cd=axe_cooldown(p.axe_skill)*(one_arm()?2.0f:1.0f);
                p.swing_anim=SWING_ANIM;
                float now=SDL_GetTicks()/1000.0f;
                StoneHit sh=stones.pickaxe_hit(StoneCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},6.0f*BLOCK);
                if(!sh.hit)sh=clays.pickaxe_hit(StoneCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},6.0f*BLOCK);
                if(sh.hit){add_drop(sh.item,1);}
                else{
                    BlockStrike bs=blocks.pickaxe_hit(BlockCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},now);
                    if(bs.hit&&bs.broken)add_drop(bs.type,1);
                }
                gain_axe(p);
            }
            if(e.type==SDL_MOUSEBUTTONDOWN && e.button.button==1 && !capture){capture=true;SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);}
        }
        if(naming_open){
            draw_naming_overlay(ren,W,H,naming_text,naming_placeholder);SDL_RenderPresent(ren);SDL_Delay(16);continue;
        }
        if(war_popup){
            int wmx,wmy,mx,my;SDL_GetMouseState(&wmx,&wmy);logical_point(wmx,wmy,mx,my);
            draw_war_popup(ren,W,H,war_popup_faction,mx,my,war_popup_kind);SDL_RenderPresent(ren);SDL_Delay(16);
            if(const char*ws=std::getenv("BP_WAR_SHOT")){
                static bool done=false;
                if(!done){done=true;bp_capture(ws);
                    if(war_popup_kind==1){
                        diplomacy.makeAllianceBetween(settlements.player_faction,war_popup_faction);
                        if(TRACE)fprintf(stderr,"ALLIANCE accepted with %s\n",faction_name(war_popup_faction));
                    }
                    war_popup=false;incoming.phase=3;incoming.t=0.0f;
                    float dist=std::hypot(incoming.from_x-incoming.to_x,incoming.from_y-incoming.to_y);
                    incoming.dur=std::clamp(dist/45000.0f,3.0f,40.0f);
                    SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);capture=true;
                }
            }
            if(std::getenv("BP_AUTO_ACK")){
                // Unattended runs: the diplomatic popup acknowledges itself after
                // a moment instead of freezing the simulation forever.
                static Uint32 shown=0;static bool armed=false;
                if(!armed){armed=true;shown=SDL_GetTicks();}
                if(SDL_GetTicks()-shown>600){
                    armed=false;
                    if(war_popup_kind==1){
                        if(std::getenv("BP_AUTO_ALLY")){diplomacy.makeAllianceBetween(settlements.player_faction,war_popup_faction);if(TRACE)fprintf(stderr,"AUTO-ACK alliance accepted with %s\n",faction_name(war_popup_faction));}
                        else if(TRACE)fprintf(stderr,"AUTO-ACK alliance declined with %s\n",faction_name(war_popup_faction));
                    } else if(TRACE)fprintf(stderr,"AUTO-ACK war acknowledged (%s)\n",faction_name(war_popup_faction));
                    war_popup=false;incoming.phase=3;incoming.t=0.0f;
                    float dist=std::hypot(incoming.from_x-incoming.to_x,incoming.from_y-incoming.to_y);
                    incoming.dur=std::clamp(dist/45000.0f,3.0f,40.0f);
                    SDL_SetRelativeMouseMode(SDL_TRUE);SDL_ShowCursor(SDL_DISABLE);capture=true;
                }
            }
            continue;
        }
        if(music_paused_synced!=paused){music_paused_synced=paused;intro_music.set_paused(paused);musician_music.set_paused(paused);}
        if(music_volume_synced!=master_volume){music_volume_synced=master_volume;intro_music.set_volume(master_volume);musician_music.set_volume(master_volume);}
        if(!inventory&&!crafting&&!workbench_menu&&!chest_menu&&!npc_menu&&!jobs_menu&&!field_menu&&!market_menu&&!paused&&!game_over&&!naming_open&&!war_popup&&!worldmap.is_open()&&!research_open){
            SDL_SetRelativeMouseMode(SDL_TRUE);
            SDL_CaptureMouse(SDL_TRUE);
            SDL_SetWindowMouseGrab(win, SDL_TRUE);
            SDL_ShowCursor(SDL_DISABLE);
        }
        const Uint8*rawk=SDL_GetKeyboardState(nullptr);
        static Uint8 zerok[SDL_NUM_SCANCODES]={0};
        // While a full-screen UI (map / pause / trade) is open the same keys
        // (WASD, Q/E, Shift, Space) belong to that UI, never to the player:
        // panning the map must not walk or ride the player around the world.
        const Uint8*k=(worldmap.is_open()||paused||market_menu||research_open)?zerok:rawk;
        if(field_menu){
            float spd=520.0f/field_zoom*std::min(0.05f,(SDL_GetTicks()/1000.0f)-last);
            if(k[SDL_SCANCODE_W])field_cam_y-=spd;if(k[SDL_SCANCODE_S])field_cam_y+=spd;
            if(k[SDL_SCANCODE_A])field_cam_x-=spd;if(k[SDL_SCANCODE_D])field_cam_x+=spd;
        }
        float dt=std::min(0.05f,(SDL_GetTicks()/1000.0f)-last);last=SDL_GetTicks()/1000.0f;
        // Fast-forward for tests: BP_FAST_DT=<sim seconds per frame>.
        if(const char*fd=std::getenv("BP_FAST_DT"))dt=(float)std::atof(fd);
        float real_dt=dt;
        if(std::getenv("BP_OPEN_MAP")){
            static bool map_auto=false;
            if(!map_auto&&SDL_GetTicks()>400){map_auto=true;if(!worldmap.is_open())worldmap.toggle(p.x,p.y);}
        }
        if(paused||market_menu)dt=0.0f;
        else dt*=SPEED_MULT[speed_idx];
        if(intro_active){
            float step=paused?0.0f:std::clamp(real_dt,0.0f,0.05f)*SPEED_MULT[speed_idx];
            intro_t+=step;
            float u=std::clamp(intro_t/intro_duration,0.0f,1.0f);
            float e=u*u*(3.0f-2.0f*u);
            float dist=(1.0f-e)*intro_distance;
            float ship_ang=intro_travel_angle;
            const float turnStart=0.82f;
            if(u>turnStart){
                float v=(u-turnStart)/(1.0f-turnStart);
                float te=v*v*(3.0f-2.0f*v);
                const float PI=3.14159265358979323846f;
                float diff=std::fmod(intro_final_angle-intro_travel_angle+PI,2.0f*PI);
                if(diff<0.0f)diff+=2.0f*PI;
                diff-=PI;
                ship_ang=intro_travel_angle+diff*te;
            }
            ship.set_anchor(intro_final_x+intro_dir_x*dist,intro_final_y+intro_dir_y*dist,ship_ang);
            {
                int psub=std::max(1,(int)std::ceil(step/0.05f));
                float pdt=step/(float)psub;
                for(int psi=0;psi<psub;psi++)npcs.update_intro_party(pdt,ship.anchor_x(),ship.anchor_y(),ship.ship_angle());
            }
            // Intro-only deck walking: stay on the ship surface, independent
            // of all normal ground physics; masts/sail are solid obstacles.
            const Uint8*ik=SDL_GetKeyboardState(nullptr);
            float fwd=((ik[SDL_SCANCODE_W]||ik[SDL_SCANCODE_UP])?1.0f:0.0f)-((ik[SDL_SCANCODE_S]||ik[SDL_SCANCODE_DOWN])?1.0f:0.0f);
            float str=((ik[SDL_SCANCODE_D]||ik[SDL_SCANCODE_RIGHT])?1.0f:0.0f)-((ik[SDL_SCANCODE_A]||ik[SDL_SCANCODE_LEFT])?1.0f:0.0f);
            if(fwd!=0.0f||str!=0.0f){
                float fy=std::cos(p.yaw),fx2=std::sin(p.yaw);
                float dx=fy*fwd+(-fx2)*str,dy=fx2*fwd+fy*str;
                float ca=std::cos(ship.ship_angle()),sa=std::sin(ship.ship_angle());
                float lx=dx*ca+dy*sa,ly=-dx*sa+dy*ca;
                float ll=std::hypot(lx,ly);
                if(ll>1e-4f){
                    float move=95.0f*step;
                    int sub=std::max(1,(int)std::ceil(move/8.0f));
                    float ms=move/(float)sub;
                    float ux2=lx/ll,uy2=ly/ll;
                    for(int si2=0;si2<sub;si2++){
                        intro_local_x+=ux2*ms;intro_local_y+=uy2*ms;
                        ship.collide_deck(intro_local_x,intro_local_y,10.0f);
                    }
                }
            }
            update_player_on_ship_deck();
            if(u>=1.0f){
                ship.set_anchor(intro_final_x,intro_final_y,intro_final_angle);
                p.x=spawn_x;p.y=spawn_y;p.z=0.0f;p.vz=0.0f;
                if(settlements.player_settlement>=0&&settlements.player_settlement<settlements.count()){
                    const Settlement*hs=settlements.get(settlements.player_settlement);
                    if(hs)p.yaw=std::atan2(hs->y-p.y,hs->x-p.x);
                }else p.yaw=intro_travel_angle;
                p.pitch=-0.05f;
                npcs.land_intro_party(p.x,p.y,std::cos(p.yaw),std::sin(p.yaw));
                intro_music.stop();
                intro_active=false;
                if(TRACE)fprintf(stderr,"INTRO ARRIVED player teleported from deck to shore %.0f,%.0f\n",p.x,p.y);
            }
            dt=0.0f;
        }
        if(!intro_active && !paused && npcs.has_musician()){
            if(!musician_armed){
                musician_armed=true;musician_arm_t=0.0f;
                npcs.set_musician_playing(true,0);
                if(TRACE)fprintf(stderr,"MUSICIAN PULLOUT\n");
            }else if(!musician_audio_started){
                musician_arm_t+=std::clamp(real_dt,0.0f,0.1f);
                if(musician_arm_t>=0.95f || npcs.musician_guitar_out()>=0.82f){
                    musician_audio_started=true;
                    musician_track=musician_skip_requested?1:0;
                    musician_skip_requested=false;
                    musician_audio_ok=play_musician_track(musician_track);
                    npcs.set_musician_song(musician_track);
                    if(TRACE)fprintf(stderr,"MUSICIAN PLAY %s ok=%d\n",musician_track==0?"Juana Bussy.mp3":"Guzice na mizi.mp3",musician_audio_ok?1:0);
                }
            }else if(musician_skip_requested || (musician_audio_ok && musician_music.finished())){
                bool skipped=musician_skip_requested;
                musician_skip_requested=false;
                musician_track=(musician_track+1)%2;
                musician_audio_ok=play_musician_track(musician_track);
                npcs.set_musician_song(musician_track);
                if(TRACE)fprintf(stderr,"MUSICIAN %s %s ok=%d\n",skipped?"OPEN":"PLAY",musician_track==0?"Juana Bussy.mp3":"Guzice na mizi.mp3",musician_audio_ok?1:0);
            }
        }
        {float old_clock=world_clock;
        world_clock=creative?300.0f:std::fmod(world_clock+dt,900.0f);npcs.set_clock(world_clock);
        if(world_clock<old_clock&&dt>0.0f){
            // New in-game day: sharing a border with another power costs -10
            // opinion with them (every pair of powers; -3 instead while allied).
            std::vector<std::pair<int,int>> bp;settlements.border_settlement_pairs(bp);
            bool done[5][5]{};
            for(auto&pr:bp){
                const Settlement*s1=settlements.get(pr.first),*s2=settlements.get(pr.second);
                if(!s1||!s2)continue;
                int a=s1->faction,b=s2->faction;
                if(a<=0||b<=0||a==b||a>FACTION_KINDS||b>FACTION_KINDS)continue;
                int lo=a<b?a:b,hi=a<b?b:a;
                if(done[lo][hi])continue;
                done[lo][hi]=true;
                int pen=diplomacy.allyBetween(lo,hi)?-3:-10;
                diplomacy.addOpinionBetween(lo,hi,pen);
                if(TRACE)fprintf(stderr,"OPINION day border %s-%s %+d = %d%s\n",faction_name(lo),faction_name(hi),pen,diplomacy.opinionBetween(lo,hi),pen==-3?" (allied)":"");
            }
        }
        // Middle of every day: every European power weighs declaring war on
        // every other European power it is not allied/at war with.  War chance
        // = -opinion% + border-troops modifier (aggressor:defender: 2:1 +50%,
        // >=3:1 +80%, 1:2 -50%, <=1:3 -80%).  The alliance proposal chance is
        // the reverse: +opinion% + the same border-troops modifier.
        bool midday=false;
        {const float MARK=450.0f;
         if(world_clock<old_clock)midday=(old_clock<MARK)||(world_clock>=MARK);
         else midday=(old_clock<MARK&&world_clock>=MARK);}
        if(midday&&dt>0.0f){
            std::vector<std::pair<int,int>> bp;settlements.border_settlement_pairs(bp);
            bool has[5]={false,false,false,false,false};
            for(int i=0;i<settlements.count();i++){const Settlement*s=settlements.get(i);if(s&&s->faction>=1&&s->faction<=FACTION_KINDS)has[s->faction]=true;}
            for(int A=1;A<=FACTION_KINDS;A++){
                if(A==settlements.player_faction)continue;   // the player decides their own diplomacy
                if(!has[A])continue;
                for(int B=1;B<=FACTION_KINDS;B++){
                    if(B==A||!has[B])continue;
                    if(diplomacy.allyBetween(A,B))continue;          // allies never fight
                    if(diplomacy.atWarBetween(A,B))continue;
                    int wa=0,wb=0;border_warriors(A,B,bp,wa,wb);
                    int op=diplomacy.opinionBetween(A,B);
                    float mod=ratio_mod(wa,wb);
                    // --- war? ---
                    {
                        float chance=std::clamp(-(float)op/100.0f+mod,0.0f,1.0f);
                        float roll=diplo_roll();
                        bool declares=roll<chance;
                        if(TRACE)fprintf(stderr,"WARCHECK %s vs %s opinion=%d warriors=%d:%d mod=%+.2f chance=%.2f roll=%.2f -> %s\n",
                            faction_name(A),faction_name(B),op,wa,wb,mod,chance,roll,declares?"DECLARES WAR":"no");
                        if(declares){
                            launch_diplo_pigeon(A,B,0);
                            continue;
                        }
                    }
                    // --- alliance proposal (reverse of the war logic) ---
                    {
                        float chance=std::clamp((float)op/100.0f+mod,0.0f,1.0f);
                        if(chance<=0.0f)continue;
                        float roll=diplo_roll();
                        bool proposes=roll<chance;
                        if(TRACE)fprintf(stderr,"ALLYCHECK %s -> %s opinion=%d warriors=%d:%d mod=%+.2f chance=%.2f roll=%.2f -> %s\n",
                            faction_name(A),faction_name(B),op,wa,wb,mod,chance,roll,proposes?"PROPOSES":"no");
                        if(!proposes)continue;
                        launch_diplo_pigeon(A,B,1);
                    }
                }
            }
        }
        // NPC<->NPC diplomatic pigeons: arrive -> war declared / alliance
        // formed (same travel time, invisible to the map like all NPC pigeons).
        if(dt>0.0f){
            for(size_t i=0;i<npc_pigeons.size();){
                npc_pigeons[i].t+=dt;
                if(npc_pigeons[i].t>=npc_pigeons[i].dur){
                    int A=npc_pigeons[i].from,B=npc_pigeons[i].to,k=npc_pigeons[i].kind;
                    npc_pigeons.erase(npc_pigeons.begin()+i);
                    if(k==0){
                        if(TRACE)fprintf(stderr,"WAR pigeon from %s arrived at %s\n",faction_name(A),faction_name(B));
                        declareWarFull(A,B);
                    } else if(!diplomacy.atWarBetween(A,B)&&!diplomacy.allyBetween(A,B)){
                        diplomacy.makeAllianceBetween(A,B);
                        if(TRACE)fprintf(stderr,"ALLIANCE pigeon arrived: %s and %s allied\n",faction_name(A),faction_name(B));
                    }
                    continue;
                }
                i++;
            }
        }
        // NPC pigeon: arrives -> war declared / alliance proposal popup opens;
        // after the popup the pigeon flies back to its origin.
        if(incoming.phase==1&&dt>0.0f){
            incoming.t+=dt;
            if(incoming.t>=incoming.dur){
                if(!worldmap.faction_known(incoming.faction)){incoming.phase=0;incoming.t=0.0f;}
                else{
                    incoming.phase=2;war_popup=true;war_popup_faction=incoming.faction;war_popup_kind=incoming.kind;
                    if(incoming.kind==0){
                        declareWarFull(incoming.faction,settlements.player_faction);
                        if(TRACE)fprintf(stderr,"WAR declared by %s (pigeon arrived) opinion=%d\n",faction_name(incoming.faction),diplomacy.opinionOf(incoming.faction));
                    } else {
                        if(TRACE)fprintf(stderr,"ALLY proposal by %s arrived\n",faction_name(incoming.faction));
                    }
                    SDL_SetRelativeMouseMode(SDL_FALSE);SDL_ShowCursor(SDL_ENABLE);capture=false;
                }
            }
        } else if(incoming.phase==3&&dt>0.0f){
            incoming.t+=dt;
            if(incoming.t>=incoming.dur){incoming.phase=0;if(TRACE)fprintf(stderr,"DIPLO pigeon home in %s\n",faction_name(incoming.faction));}
        }}
        for(int style_id=67;style_id<=82;style_id++)ship.set_local_known(style_id,settlements.style_known(style_id));
        {Uint64 st=SDL_GetPerformanceCounter();worldmap.update(p.x,p.y,dt);simmark(14,st);}
        deliveries.update(dt);
        if(worldmap.is_open()&&dt<=0.0f&&real_dt>0.0f)
            pigeons.update(p.x,p.y,p.z,p.yaw,false,false,0,std::min(0.1f,real_dt),SDL_GetTicks()/1000.0f);
        float move_dx=0.0f,move_dy=0.0f;
        Uint64 st_player=SDL_GetPerformanceCounter();
        if(ghost){
            float sp=420.0f;
            float fx=std::cos(gc.yaw),fy=std::sin(gc.yaw),rx=-fy,ry=fx;
            if(k[SDL_SCANCODE_W]){gc.x+=fx*sp*dt;gc.y+=fy*sp*dt;}
            if(k[SDL_SCANCODE_S]){gc.x-=fx*sp*dt;gc.y-=fy*sp*dt;}
            if(k[SDL_SCANCODE_D]){gc.x+=rx*sp*dt;gc.y+=ry*sp*dt;}
            if(k[SDL_SCANCODE_A]){gc.x-=rx*sp*dt;gc.y-=ry*sp*dt;}
            if(k[SDL_SCANCODE_SPACE])gc.z+=sp*dt;
            if(k[SDL_SCANCODE_LCTRL])gc.z-=sp*dt;
        } else if(!intro_active) {
        p.swing_cd=std::max(0.0f,p.swing_cd-dt);
        p.swing_anim=std::max(0.0f,p.swing_anim-dt);
        if(p.regrow_t>0.0f){p.regrow_t=std::max(0.0f,p.regrow_t-dt);if(p.regrow_t<=0.0f)p.regrow_mask=0;}
        if(p.grenade_cd>0.0f)p.grenade_cd=std::max(0.0f,p.grenade_cd-dt);
        if(p.grenade_charging){
            p.grenade_charge=std::min(1.0f,p.grenade_charge+dt/1.2f);
            bool valid=(hotbar[selected]==ITEM_MEDICINE||hotbar[selected]==ITEM_POMEGRENADE)&&hotbar_count[selected]>0&&!both_arms()&&!paused&&!inventory&&!crafting&&!workbench_menu&&!chest_menu&&!npc_menu&&!jobs_menu&&!field_menu&&!market_menu&&!naming_open&&!war_popup&&!worldmap.is_open()&&!research_open;
            if(!valid){p.grenade_charging=false;p.grenade_charge=0.0f;}
        }
        level_fx=std::max(0.0f,level_fx-dt);
        p.hurt_flash=std::max(0.0f,p.hurt_flash-dt);
        p.hunger=std::max(0.0f,p.hunger-dt*(100.0f/600.0f));
        int lost_parts=(p.headless?1:0)+(p.arm_cut[0]?1:0)+(p.arm_cut[1]?1:0)+(p.leg_cut[0]?1:0)+(p.leg_cut[1]?1:0)+(p.torso_cut?1:0);
        if(p.hunger<=0.0f)p.health=std::max(0.0f,p.health-dt*2.0f);
        else if(!game_over&&p.hunger>=80.0f&&lost_parts==0)p.health=std::min(p.max_health,p.health+dt*1.5f);
        if(p.headless){
            if(!p.head_landed){
                p.head_vz-=520.0f*dt;
                p.head_x+=p.head_vx*dt;p.head_y+=p.head_vy*dt;p.head_z+=p.head_vz*dt;
                if(!p.head_impact)p.head_roll+=p.head_spin*dt;
                bp_clamp_inland(p.head_x,p.head_y,(int)world_seed,20.0f);
                if(p.head_z<=p.head_land_z){
                    p.head_z=p.head_land_z;
                    if(!p.head_impact){
                        // Lock the eyes toward the torso at the moment the head
                        // first hits the ground; afterwards the POV stays put.
                        float thx=p.x-p.head_x,thy=p.y-p.head_y;
                        float body_drop=(p.torso_cut?22.0f:0.0f)+((p.leg_cut[0]&&p.leg_cut[1])?23.0f:0.0f);
                        float thz=(p.z+32.0f-body_drop)-p.head_z;
                        p.head_yaw=std::atan2(thy,thx);
                        p.head_pitch=std::atan2(thz,std::hypot(thx,thy));
                        p.head_impact=true;p.head_roll=0.0f;p.head_spin=0.0f;
                    }
                    if(p.head_vz<-90.0f){p.head_vz=-p.head_vz*0.42f;p.head_vx*=0.55f;p.head_vy*=0.55f;}
                    else{p.head_vx=p.head_vy=p.head_vz=0.0f;p.head_landed=true;}
                }
            }
        }
        if(lost_parts>0)p.health=std::max(0.0f,p.health-0.05f*p.max_health*(float)lost_parts*dt);
        if(std::getenv("BP_IMMORTAL")){p.health=p.max_health;p.hunger=std::max(p.hunger,80.0f);}
        if(creative){p.health=p.max_health;p.hunger=p.max_hunger;}
        if(player_stagger>0.0f)player_stagger=std::max(0.0f,player_stagger-dt);
        if(player_knock_left>0.0f){
            float step=std::min(player_knock_left,190.0f*dt);
            int parts=std::max(1,(int)std::ceil(step/8.0f));
            float sub=step/(float)parts;
            for(int ki=0;ki<parts;ki++){
                float ox=p.x,oy=p.y;
                p.x+=player_knock_dx*sub;p.y+=player_knock_dy*sub;
                bp_clamp_inland(p.x,p.y,(int)world_seed,16.0f);
                trees.collide(p.x,p.y,12.0f);
                blocks.collide_player(p.x,p.y,p.z,p.vz,12.0f,58.0f);
                workbenches.collide_player(p.x,p.y,p.z,p.vz,12.0f,58.0f);
                chests.collide_player(p.x,p.y,p.z,p.vz,12.0f,58.0f);
                settlements.collide_player(p.x,p.y,12.0f);
                ship.collide_player(p.x,p.y,12.0f);
                if(std::hypot(p.x-ox,p.y-oy)<sub*0.25f){player_knock_left=0.0f;break;}
            }
            player_knock_left=std::max(0.0f,player_knock_left-step);
        }
        bool player_staggered=player_stagger>0.0f;
        p.crouch=(k[SDL_SCANCODE_LCTRL]||k[SDL_SCANCODE_RCTRL])&&!game_over;
        bool want_block=false;
        if(!creative&&!riding&&!game_over&&!paused&&!player_staggered&&!both_arms()&&!inventory&&!crafting&&!workbench_menu&&!chest_menu&&!npc_menu&&!jobs_menu&&!field_menu&&!market_menu&&!naming_open&&!war_popup&&!worldmap.is_open()&&!research_open&&hotbar[selected]==ITEM_AXE&&hotbar_count[selected]>0){
            Uint32 mb=SDL_GetMouseState(nullptr,nullptr);
            want_block=(mb&SDL_BUTTON_RMASK)!=0;
        }
        if(!want_block)player_block_exhausted=false;
        if(p.stamina<=0.05f)player_block_exhausted=true;
        player_blocking=want_block&&!player_block_exhausted&&p.stamina>0.05f;
        bool sprint=(k[SDL_SCANCODE_LSHIFT]||k[SDL_SCANCODE_RSHIFT])&&!player_blocking&&!player_staggered&&p.stamina>0.1f;
        float sf=0.55f+0.45f*(p.stamina/p.max_stamina);
        float sp=220.0f*(p.crouch?0.45f:1.0f)*sf*(sprint?1.65f:1.0f)*(0.75f+0.75f*p.movement_skill);
        if(game_over)sp=0.0f;
        if(wstate.aim&&is_ranged_weapon(hotbar[selected]))sp*=0.65f;
        if(player_blocking)sp*=0.55f;
        if(player_staggered)sp=0.0f;
        if(p.leg_cut[0]&&p.leg_cut[1])sp=0.0f;
        else if(p.leg_cut[0]!=p.leg_cut[1])sp*=0.5f;
        if(player_blocking){
            p.stamina=std::max(0.0f,p.stamina-3.0f*dt);
            if(p.stamina<=0.05f){p.stamina=0.0f;player_blocking=false;player_block_exhausted=true;}
        }else if(sprint)p.stamina=std::max(0.0f,p.stamina-14.0f*dt);
        else p.stamina=std::min(p.max_stamina,p.stamina+8.0f*dt);
        float fyaw=p.headless?p.head_yaw:p.yaw;
        float fx=std::cos(fyaw),fy=std::sin(fyaw),rx=-fy,ry=fx;
        bool walking=false;
        if(riding){
            float forward=(k[SDL_SCANCODE_W]?1.0f:0.0f)-(k[SDL_SCANCODE_S]?1.0f:0.0f);
            float strafe=(k[SDL_SCANCODE_D]?1.0f:0.0f)-(k[SDL_SCANCODE_A]?1.0f:0.0f);
            if(p.leg_cut[0]&&p.leg_cut[1]){forward=0.0f;strafe=0.0f;}
            bool horse_sprint=(k[SDL_SCANCODE_LSHIFT]||k[SDL_SCANCODE_RSHIFT]);
            horses.ride_move(forward,strafe,p.yaw,dt,horse_sprint);
            float hx,hy;if(horses.mounted_position(hx,hy)){p.x=hx;p.y=hy;p.z=62.0f;p.vz=0.0f;}
            walking=(forward!=0.0f||strafe!=0.0f);
        } else {
            if(!field_menu&&k[SDL_SCANCODE_W]){move_dx+=fx*sp*dt;move_dy+=fy*sp*dt;}
            if(!field_menu&&k[SDL_SCANCODE_S]){move_dx-=fx*sp*dt;move_dy-=fy*sp*dt;}
            if(!field_menu&&k[SDL_SCANCODE_D]){move_dx+=rx*sp*dt;move_dy+=ry*sp*dt;}
            if(!field_menu&&k[SDL_SCANCODE_A]){move_dx-=rx*sp*dt;move_dy-=ry*sp*dt;}
            walking=(k[SDL_SCANCODE_W]||k[SDL_SCANCODE_S]||k[SDL_SCANCODE_D]||k[SDL_SCANCODE_A]);
        }
        if(walking)p.movement_skill=std::min(1.0f,p.movement_skill+(sp*dt/200000.0f));
        if(p.leg_cut[0]&&p.leg_cut[1])walking=false;
        if(game_over)walking=false;
        p.body_walking=walking&&!riding;
        if(p.body_walking)p.body_walk_phase=std::fmod(p.body_walk_phase+std::max(60.0f,sp)*dt*0.22f,6.2831853f);
        }
        // The sea is impassable and the world is bounded: keep the player on
        // land, away from all four shorelines.  The intro has its own rules
        // (deck-local movement) and must never run this ground clamp.
        if(!intro_active){
        if(riding){
            bp_clamp_inland(p.x,p.y,(int)world_seed,16.0f);
            trees.collide(p.x,p.y,12.0f);
        } else {
            if(creative){
                static bool prev_sp=false;static double last_sp_t=0.0;
                bool spNow=k[SDL_SCANCODE_SPACE];double nowt=SDL_GetTicks()/1000.0;
                if(spNow&&!prev_sp){
                    if(nowt-last_sp_t<0.35){creative_fly=!creative_fly;p.vz=0.0f;}
                    last_sp_t=nowt;
                }
                prev_sp=spNow;
            }
            bool onGround=(p.z<=0.01f)||blocks.grounded(p.x,p.y,p.z,12.0f);
            if(!(creative&&creative_fly)&&!game_over&&k[SDL_SCANCODE_SPACE]&&!jumpLatch&&onGround&&!(p.leg_cut[0]&&p.leg_cut[1])){p.vz=190.0f;jumpLatch=true;}
            if(!k[SDL_SCANCODE_SPACE])jumpLatch=false;
            float vertical_fly=(creative&&creative_fly)?((k[SDL_SCANCODE_SPACE]?320.0f:0.0f)-((k[SDL_SCANCODE_LSHIFT]||k[SDL_SCANCODE_RSHIFT])?320.0f:0.0f)):0.0f;
            bool flying=creative&&creative_fly;
            float hdist=std::hypot(move_dx,move_dy);
            bool supported=(p.z<=0.01f)||blocks.grounded(p.x,p.y,p.z,12.0f);
            if(supported&&p.vz<=0.0f)p.vz=0.0f;
            bool vertical_active=flying?(std::fabs(vertical_fly)>0.01f):(!supported||p.vz!=0.0f);
            float vdist=0.0f;
            if(flying)vdist=std::fabs(vertical_fly)*dt;
            else if(vertical_active)vdist=std::fabs(p.vz)*dt+0.5f*520.0f*dt*dt;
            int hsteps=(int)std::ceil(hdist/16.0f);
            int vsteps=(int)std::ceil(vdist/8.0f);
            int steps=std::max(hsteps,vsteps);
            if(steps<1&&(hdist>0.0001f||vertical_active))steps=1;
            if(steps>512)steps=512;
            if(steps<=0){
                // Idle: just resolve any newly placed geometry once.
                if(!flying){
                    blocks.collide_player(p.x,p.y,p.z,p.vz,12.0f,58.0f);
                    workbenches.collide_player(p.x,p.y,p.z,p.vz,12.0f,58.0f);
                    chests.collide_player(p.x,p.y,p.z,p.vz,12.0f,58.0f);
                }
            } else {
                float sdt=dt/(float)steps,frac=1.0f/(float)steps;
                bool vertical=vertical_active;
                for(int si=0;si<steps;si++){
                    p.x+=move_dx*frac;p.y+=move_dy*frac;
                    bp_clamp_inland(p.x,p.y,(int)world_seed,16.0f);
                    trees.collide(p.x,p.y,12.0f);
                    if(flying){
                        p.z=std::max(0.0f,p.z+vertical_fly*sdt);p.vz=0.0f;
                    } else {
                        if(vertical){p.vz-=520.0f*sdt;p.z+=p.vz*sdt;if(p.z<0){p.z=0;p.vz=0;}}
                        blocks.collide_player(p.x,p.y,p.z,p.vz,12.0f,58.0f);
                        workbenches.collide_player(p.x,p.y,p.z,p.vz,12.0f,58.0f);
                        chests.collide_player(p.x,p.y,p.z,p.vz,12.0f,58.0f);
                        if(vertical&&p.vz==0.0f&&((p.z<=0.01f)||blocks.grounded(p.x,p.y,p.z,12.0f))){
                            vertical=false;
                            if(hdist<=0.0001f)break;
                        } else if(!vertical&&p.z>0.01f&&!blocks.grounded(p.x,p.y,p.z,12.0f)){
                            vertical=true; // stepped off a block edge
                        }
                    }
                }
            }
        }
        }
        simmark(7,st_player);
        {Uint64 st=SDL_GetPerformanceCounter();trees.update(SDL_GetTicks()/1000.0f);simmark(10,st);}
        bool player_moving=std::hypot(p.x-pigeon_last_x,p.y-pigeon_last_y)>0.8f;
        pigeon_last_x=p.x;pigeon_last_y=p.y;
        bool bread_held=hotbar[selected]==ITEM_BREAD&&hotbar_count[selected]>0;
        {Uint64 st=SDL_GetPerformanceCounter();pigeons.update(p.x,p.y,p.z,p.yaw,player_moving,bread_held,hotbar_count[selected],dt,SDL_GetTicks()/1000.0f);simmark(0,st);}
        {
            worldmap.set_pigeons(pigeons.availableCount());
            { PigeonSystem::FlightView fv[8];int fn=pigeons.flight_views(fv,8);
              MapFlight mf[8];for(int i=0;i<fn;i++)mf[i]={fv[i].x,fv[i].y,fv[i].tx,fv[i].ty,fv[i].returning};
              worldmap.set_flights(mf,fn);
              if(TRACE){static int pfs=0;int fs=0;for(int i=0;i<fn;i++)fs=fv[i].returning?2:1;
                  if(fs!=pfs){fprintf(stderr,"DIPLOMACY pigeon %s\n",fs==0?"home in coop":(fs==1?"outbound":"returning to coop"));pfs=fs;}} }
            int df,da;
            if(worldmap.take_diplo_action(df,da)){
                int best=-1;float bd=1e30f;
                for(int i=0;i<settlements.count();i++){
                    const Settlement*ss=settlements.get(i);if(!ss||ss->faction!=df)continue;
                    float d=std::hypot(ss->x-p.x,ss->y-p.y);if(d<bd){bd=d;best=i;}
                }
                if(best>=0&&pigeons.sendMessenger(p.x,p.y,settlements.get(best)->x,settlements.get(best)->y,(df<<2)|da)){
                    if(TRACE)fprintf(stderr,"DIPLOMACY pigeon sent fac=%d action=%d\n",df,da);
                }
            }
            if(DIPLO_AUTO&&!diplo_auto_done&&SDL_GetTicks()>2000&&settlements.rival_settlement>=0){
                const Settlement*rsv=settlements.get(settlements.rival_settlement);
                if(rsv){diplo_auto_done=true;int f=rsv->faction;
                    if(pigeons.tamedCount()>0&&pigeons.sendMessenger(p.x,p.y,rsv->x,rsv->y,(f<<2)|DIPLO_AUTO))
                        if(TRACE)fprintf(stderr,"DIPLOMACY auto pigeon sent fac=%d action=%d\n",f,DIPLO_AUTO);}
            }
            // The player attacked an NPC of a European faction: break any
            // alliance with them and declare war if not already at war.
            if(sim_atk_faction==0&&SDL_GetTicks()>6000){
                static bool sim_done=false;
                if(!sim_done){
                    if(std::getenv("BP_SIM_ATTACK_ALLY")&&settlements.rival_settlement>=0){sim_done=true;const Settlement*rs=settlements.get(settlements.rival_settlement);if(rs)sim_atk_faction=rs->faction;}
                    else if(const char*saf=std::getenv("BP_SIM_ATTACK_FACTION")){sim_done=true;sim_atk_faction=std::atoi(saf);}
                }
            }
            {int pf_atk=npcs.take_player_attack_faction();
             if(pf_atk<=0&&sim_atk_faction>0){pf_atk=sim_atk_faction;sim_atk_faction=0;}
             if(pf_atk>0&&pf_atk!=settlements.player_faction){
                 if(diplomacy.allyBetween(settlements.player_faction,pf_atk)){
                     diplomacy.breakAllianceBetween(settlements.player_faction,pf_atk);
                     if(TRACE)fprintf(stderr,"ALLIANCE player broke alliance with %s (attacked them)\n",faction_name(pf_atk));
                 }
                 if(!diplomacy.atWarBetween(settlements.player_faction,pf_atk)){
                     if(TRACE)fprintf(stderr,"PLAYER ATTACK -> declares war on %s\n",faction_name(pf_atk));
                     declareWarFull(settlements.player_faction,pf_atk);
                 }
             }}
            int arr=pigeons.take_messenger_arrival();
            if(arr>0){
                int f=arr>>2,a=arr&3;
                if(a==1){declareWarFull(settlements.player_faction,f);}
                else if(a==2){diplomacy.makePeace(f);if(TRACE)fprintf(stderr,"DIPLOMACY delivered fac=%d PEACE opinion=%d\n",f,diplomacy.opinionOf(f));}
                else if(a==3){
                    // Alliance proposal: acceptance likelihood is the reverse of
                    // the war logic: opinion/100 + border strength player:them.
                    int op=diplomacy.opinionOf(f);
                    std::vector<std::pair<int,int>> bp;settlements.border_settlement_pairs(bp);
                    int wa=0,wb=0;border_warriors(settlements.player_faction,f,bp,wa,wb);
                    float mod=ratio_mod(wa,wb);
                    float chance=std::clamp((float)op/100.0f+mod,0.0f,1.0f);
                    float roll=diplo_roll();
                    bool accept=roll<chance;
                    if(accept)diplomacy.makeAlliance(f);
                    if(TRACE)fprintf(stderr,"ALLIANCE proposal %s opinion=%d warriors=%d:%d mod=%+.2f chance=%.2f roll=%.2f -> %s\n",
                        faction_name(f),op,wa,wb,mod,chance,roll,accept?"ACCEPTED":"REFUSED");
                }
            }
        }
        int fed=pigeons.take_fed_count();
        if(fed>0&&hotbar[selected]==ITEM_BREAD){
            int n=std::min(fed,hotbar_count[selected]);hotbar_count[selected]-=n;
            if(hotbar_count[selected]<=0){hotbar[selected]=0;hotbar_count[selected]=0;}
        }
        {Uint64 st=SDL_GetPerformanceCounter();chests.update(dt);simmark(1,st);}
        {Uint64 st=SDL_GetPerformanceCounter();settlements.update(dt);simmark(8,st);}
        {Uint64 st=SDL_GetPerformanceCounter();int nsc[5]={0,0,0,0,0};for(int i=0;i<settlements.count();i++){const Settlement*s=settlements.get(i);if(s&&s->faction>=1&&s->faction<=4)nsc[s->faction]++;}markets.update(dt,nsc);simmark(9,st);}
        {Uint64 st=SDL_GetPerformanceCounter();horses.update(dt);
        horses.update_look(HorseCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},dt);simmark(2,st);}
        if(!intro_active)settlements.collide_player(p.x,p.y,12.0f);
        if(!intro_active)ship.collide_player(p.x,p.y,12.0f);
        npcs.set_player_status(p.health,p.max_health);
        if(!creative){
            {Uint64 st=SDL_GetPerformanceCounter();npcs.update(dt,p.x,p.y,p.yaw,p.pitch);simmark(3,st);}
            {float hmed=npcs.take_player_heal();if(hmed>0.0f){p.health=std::min(p.max_health,p.health+hmed);if(TRACE)fprintf(stderr,"MEDIC player healed +%.1f -> %.1f\n",hmed,p.health);}}
            {if(npcs.take_player_regrow()){
                unsigned mask=0;
                if(p.headless){mask|=1;p.headless=false;p.head_landed=false;p.head_impact=false;p.head_roll=0.0f;p.head_spin=0.0f;}
                if(p.arm_cut[0]){mask|=2;p.arm_cut[0]=false;}
                if(p.arm_cut[1]){mask|=4;p.arm_cut[1]=false;}
                if(p.leg_cut[0]){mask|=8;p.leg_cut[0]=false;}
                if(p.leg_cut[1]){mask|=16;p.leg_cut[1]=false;}
                if(p.torso_cut){mask|=32;p.torso_cut=false;}
                if(mask){p.regrow_mask=mask;p.regrow_t=0.6f;}
                npcs.reset_player_parts();
                if(TRACE)fprintf(stderr,"PLAYER REGROW mask=%u hp=%.1f\n",mask,p.health);
            }}
            {float pdmg=npcs.take_player_damage();if(pdmg>0.0f){p.health=std::max(0.0f,p.health-pdmg);p.hurt_flash=0.16f;if(TRACE)fprintf(stderr,"BLAST player hurt -%.1f -> %.1f\n",pdmg,p.health);}}
        }
        {Uint64 st=SDL_GetPerformanceCounter();if(!riding)npcs.collide_player(p.x,p.y,12.0f);simmark(5,st);}
        {Uint64 st=SDL_GetPerformanceCounter();stones.collide(p.x,p.y,12.0f);clays.collide(p.x,p.y,12.0f);simmark(11,st);}
        {
            int ammo_tmp=count_item(ITEM_AMMO);int before=ammo_tmp;
            Uint64 st=SDL_GetPerformanceCounter();
            ranged.update(dt,wstate,WeaponCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},npcs,ammo_tmp);
            simmark(6,st);
            if(before>ammo_tmp)consume_item(ITEM_AMMO,before-ammo_tmp);
        }
        // Sniper scope: aiming zooms the whole world in (FOV 39 -> 14 deg).
        if(shot_mode&&shot_frame<shot_target){
            if(std::getenv("BP_SCOPE")){selected=2;wstate.aim=true;wstate.aim_t=1.0f;}
            if(const char*hb=std::getenv("BP_HOTBAR"))selected=std::clamp(std::atoi(hb),0,7);
            if(std::getenv("BP_HIP")){selected=2;wstate.aim=false;wstate.aim_t=0.0f;}
            if(std::getenv("BP_FS")&&shot_frame==10)set_fullscreen(true);
        }
        {
            float zt=(hotbar[selected]==ITEM_SNIPER_RIFLE)?wstate.aim_t:0.0f;
            fov_set_half_angle_deg(39.0f-(39.0f-14.0f)*zt);
        }
        {
            Uint64 stc=SDL_GetPerformanceCounter();
            float hit=creative?0.0f:npcs.combat(p.x,p.y,p.z,dt,settlements,player_blocking,p.yaw,p.axe_skill);
            simmark(4,stc);
            if(hit>0.0f){
                p.health=std::max(0.0f,p.health-hit);p.hurt_flash=0.16f;
                float kdx=0.0f,kdy=0.0f;
                if(npcs.take_player_hit_knockback(kdx,kdy)){
                    float kl=std::hypot(kdx,kdy);
                    if(kl>1e-4f){
                        player_knock_dx=kdx/kl;player_knock_dy=kdy/kl;
                        player_knock_left=120.0f;
                        player_stagger=std::max(player_stagger,0.95f);
                    }
                }
            }
            {float csx=0,csy=0;unsigned cm=npcs.take_player_cuts(csx,csy);
            if(cm){
                if((cm&2u)&&!p.arm_cut[0]){
                    p.arm_cut[0]=true;
                    npcs.spawn_player_part(1,p.x,p.y,p.z,p.yaw,csx,csy,settlements.player_faction);
                    if(TRACE)fprintf(stderr,"PLAYER ARM CUT arm=0 hp=%.1f\n",p.health);
                }
                if((cm&4u)&&!p.arm_cut[1]){
                    p.arm_cut[1]=true;
                    npcs.spawn_player_part(2,p.x,p.y,p.z,p.yaw,csx,csy,settlements.player_faction);
                    if(TRACE)fprintf(stderr,"PLAYER ARM CUT arm=1 hp=%.1f\n",p.health);
                }
                if((cm&8u)&&!p.leg_cut[0]){
                    p.leg_cut[0]=true;
                    npcs.spawn_player_part(3,p.x,p.y,p.z,p.yaw,csx,csy,settlements.player_faction);
                    if(TRACE)fprintf(stderr,"PLAYER LEG CUT leg=0 hp=%.1f\n",p.health);
                }
                if((cm&16u)&&!p.leg_cut[1]){
                    p.leg_cut[1]=true;
                    npcs.spawn_player_part(4,p.x,p.y,p.z,p.yaw,csx,csy,settlements.player_faction);
                    if(TRACE)fprintf(stderr,"PLAYER LEG CUT leg=1 hp=%.1f\n",p.health);
                }
                if((cm&32u)&&!p.torso_cut){
                    p.torso_cut=true;p.health*=0.5f;
                    npcs.spawn_player_part(5,p.x,p.y,p.z,p.yaw,csx,csy,settlements.player_faction);
                    if(TRACE)fprintf(stderr,"PLAYER TORSO CUT hp=%.1f\n",p.health);
                }
                if((cm&1u)&&!p.headless){
                    p.headless=true;p.head_landed=false;p.head_impact=false;
                    float drop=(p.torso_cut?22.0f:0.0f)+((p.leg_cut[0]&&p.leg_cut[1])?23.0f:0.0f);
                    p.head_x=p.x;p.head_y=p.y;p.head_z=p.z+(p.crouch?38.0f:56.0f)-drop;
                    float ux=std::cos(p.yaw),uy=std::sin(p.yaw);
                    float dl=std::hypot(p.x-csx,p.y-csy);
                    if(dl>1e-4f){ux=(p.x-csx)/dl;uy=(p.y-csy)/dl;}
                    float side=(((int)std::floor((p.x+p.y)*0.013f)&1)?1.0f:-1.0f);
                    p.head_vx=ux*300.0f-uy*side*140.0f;p.head_vy=uy*300.0f+ux*side*140.0f;
                    p.head_vz=230.0f+std::fabs(std::sin(p.y*0.02f))*60.0f;
                    p.head_land_z=8.0f;
                    p.head_yaw=p.yaw;p.head_pitch=p.pitch;
                    p.head_roll=0.0f;p.head_spin=side*(5.0f+std::fabs(std::sin(p.y*0.02f))*2.0f);
                    if(TRACE)fprintf(stderr,"PLAYER HEAD CUT at %.0f %.0f hp=%.1f\n",p.x,p.y,p.health);
                }
                if(both_arms()){wstate.aim=false;wstate.bow_holding=false;wstate.bow_charge=0.0f;}
            }}
            if(!creative&&p.health<=0.0f&&!game_over){
                game_over=true;SDL_SetRelativeMouseMode(SDL_FALSE);SDL_ShowCursor(SDL_ENABLE);SDL_SetWindowMouseGrab(win,SDL_FALSE);
            }
            if(!game_over&&!naming_open&&!creative){
                int cap=npcs.poll_capture(p.x,p.y,settlements);
                if(cap>=0){naming_si=cap;captured_count++;naming_placeholder="Settlement "+std::to_string(captured_count);naming_text.clear();
                    npcs.mark_settlement_conquered(cap,naming_placeholder);ship.unlock_settlement(settlements,cap);worldmap.discover_home(cap,settlements.player_faction);
                    naming_open=true;}
            }
        }
        {Uint64 st=SDL_GetPerformanceCounter();farms.update(dt);simmark(12,st);}
        {
            int rn=0;float rs=0.0f;
            for(int i=0;i<npcs.count();i++){const NpcSystem::Npc*nn=npcs.npc_at(i);if(nn&&nn->health>0&&nn->conquered&&nn->role==0&&nn->job==3){rn++;rs+=std::max(0.25f,nn->research_skill);}}
            {Uint64 st=SDL_GetPerformanceCounter();research.update(dt,rn,rs);simmark(13,st);}
            research_open_state_cache_rn=rn;research_open_state_cache_rs=rs;
        }
        if(research_open){
            const Uint8*kk=SDL_GetKeyboardState(nullptr);float sp=420.0f*dt/std::max(0.3f,rui.zoom);
            if(kk[SDL_SCANCODE_W])rui.cam_y-=sp;
            if(kk[SDL_SCANCODE_S])rui.cam_y+=sp;
            if(kk[SDL_SCANCODE_A])rui.cam_x-=sp;
            if(kk[SDL_SCANCODE_D])rui.cam_x+=sp;
        }
        bool render_headless=p.headless;
        float render_roll=render_headless?p.head_roll:0.0f;
        float body_x=p.x,body_y=p.y,body_z=p.z,body_yaw=p.yaw;bool body_crouch=p.crouch;
        float save_px=p.x,save_py=p.y,save_pz=p.z,save_pyaw=p.yaw,save_ppitch=p.pitch;bool save_pcrouch=p.crouch;
        if(render_headless){
            p.x=p.head_x;p.y=p.head_y;p.z=p.head_z-56.0f;p.crouch=false;
            p.yaw=p.head_yaw;p.pitch=p.head_pitch;
        }else{
            float body_drop=(p.torso_cut?22.0f:0.0f)+((p.leg_cut[0]&&p.leg_cut[1])?23.0f:0.0f);
            if(body_drop!=0.0f)p.z-=body_drop;
            if(p.leg_cut[0]!=p.leg_cut[1]&&p.body_walking)p.z+=std::fabs(std::sin(p.body_walk_phase*1.7f))*6.0f;
        }
        float daylight=1.0f;
        if(world_clock>=540.0f&&world_clock<660.0f)daylight=1.0f-(world_clock-540.0f)/120.0f;
        else if(world_clock>=660.0f&&world_clock<840.0f)daylight=0.0f;
        else if(world_clock>=840.0f)daylight=(world_clock-840.0f)/60.0f;
        SkyLight sky=compute_sky(world_clock,daylight);
        {   // per-biome ambient palette: snow cool and bright, desert warm,
            // dark forest dim, jungle/tropics lush, blastwood red-hot...
            GroundSample bgs;bp_ground_sample(p.x,p.y,(int)world_seed,0,0,0,&bgs);
            static const float BT[17][3]={
                {0.94f,1.00f,1.12f},{1.05f,1.02f,0.94f},{0.90f,0.97f,1.10f},{1.00f,1.00f,0.96f},
                {0.97f,1.03f,0.95f},{0.90f,0.97f,0.94f},{1.12f,1.03f,0.88f},{1.09f,1.03f,0.86f},
                {0.94f,1.04f,0.94f},{1.02f,1.00f,0.96f},{0.94f,1.05f,0.96f},{1.03f,1.04f,0.96f},
                {0.82f,0.87f,0.92f},{1.12f,0.97f,0.88f},{1.00f,1.05f,0.98f},{1.02f,1.00f,0.96f},
                {1.06f,1.00f,0.94f}};
            int b=bgs.biome;
            if(b>=0&&b<17){sky.ambR*=BT[b][0];sky.ambG*=BT[b][1];sky.ambB*=BT[b][2];}
        }
        Uint8 skyR=(Uint8)sky.horR,skyG=(Uint8)sky.horG,skyB=(Uint8)sky.horB;
        pmark(12,pframe_all);
        {
            float fh=(float)W*0.5f/fov_tan();
            float s_yaw=ghost?gc.yaw:p.yaw,s_pitch=ghost?gc.pitch:p.pitch;
            draw_sky_gradient(ren,W,H,H*0.5f+fh*std::tan(s_pitch),sky,render_roll);
            draw_sun_moon_stars(ren,W,H,fh,s_yaw,s_pitch,sky,daylight,render_roll);
        }
        if(ghost){
            bp_draw_ground(ren, world, atlas, gc.x, gc.y, gc.yaw, gc.pitch,
                           gc.z, W, H, 48, 640, skyR, skyG, skyB,0.0f);
            debug_hand_cube(ren, gc, W, H, p.x + 240.0f, p.y, 80.0f);
        } else {
            Uint64 ps=SDL_GetPerformanceCounter();
            bp_draw_ground(ren, world, atlas, p.x, p.y, p.yaw, p.pitch,
                           p.z + (p.crouch ? 38.0f : 56.0f), W, H, 48, 640, skyR, skyG, skyB,render_roll);
            pmark(0,ps);
            float nowr=SDL_GetTicks()/1000.0f;
            if(gl_ok){
                float camz=p.z+(p.crouch?38.0f:56.0f);
                float lr=sky.ambR+sky.sunR*sky.sunI,lg=sky.ambG+sky.sunG*sky.sunI,lb=sky.ambB+sky.sunB*sky.sunI;
                const float fogNear=800.0f,fogFar=5000.0f;
                gl.begin(W,H,ren,p.x,p.y,camz,p.yaw,p.pitch,fov_tan(),lr,lg,lb,sky.horR,sky.horG,sky.horB,fogNear,fogFar,render_roll);
                plants.draw_gl(gl,PlantCamera{p.x,p.y,camz,p.yaw,p.pitch},p.x,p.y,nowr,1000.0f);
                pmark(1,ps);
                stones.ensure_around(p.x,p.y,3200.0f);
                clays.ensure_around(p.x,p.y,3200.0f);
                TreeCamera tc{p.x,p.y,camz,p.yaw,p.pitch};
                {Uint64 rt=SDL_GetPerformanceCounter();
                trees.collect_gl(gl,tc,p.x,p.y,nowr,5100.0f);
                for(int si=0;si<settlements.count();si++){
                    const Settlement*os=settlements.get(si);if(!os)continue;
                    for(auto &f:os->fields){
                        if(!f.active||f.type!=1||f.kind<0||!f.span)continue;
                        float wx=f.tx*32.0f+16.0f,wy=f.ty*32.0f+16.0f;
                        if(std::hypot(wx-p.x,wy-p.y)>3200.0f)continue;
                        float fr=std::min(1.0f,f.age/180.0f),rr=14.0f+(ORCHARD_TREE_FULL_R-14.0f)*fr;
                        GroundSample gs;bp_ground_sample(wx,wy,(int)world_seed,0,0,0,&gs);
                        bool snowy=gs.weights[2]>0.5f;
                        uint8_t sp=snowy?0:4;
                        trees.append_orchard_gl(gl,wx,wy,rr,sp,0,snowy);
                    }
                }
                rmark(0,rt);}
                pmark(2,ps);
                {Uint64 rt=SDL_GetPerformanceCounter();settlements.collect_gl(gl,SettlementCamera{p.x,p.y,camz,p.yaw,p.pitch},p.x,p.y,nowr);rmark(1,rt);}
                pmark(6,ps);
                {Uint64 rt=SDL_GetPerformanceCounter();farms.collect_gl(gl,FarmCamera{p.x,p.y,camz,p.yaw,p.pitch},p.x,p.y);rmark(2,rt);}
                pmark(7,ps);
                {Uint64 rt=SDL_GetPerformanceCounter();collect_foliage_gl(gl,FoliageCamera{p.x,p.y,camz,p.yaw,p.pitch},p.x,p.y,nowr,950.0f,(int)world_seed,
                    [&](float x,float y)->bool{
                        int tx=(int)std::floor(x/32.0f),ty=(int)std::floor(y/32.0f);
                        if(farms.has(tx,ty))return true;
                        return settlements.tilled_tile(tx,ty);
                    });rmark(3,rt);}
                static std::vector<SceneTri> scene2;scene2.clear();if(scene2.capacity()<40000)scene2.reserve(40000);
                {Uint64 rt=SDL_GetPerformanceCounter();
                blocks.collect_gl(gl,BlockCamera{p.x,p.y,camz,p.yaw,p.pitch},blockTex,p.x,p.y,nowr);
                stones.collect_gl(gl,StoneCamera{p.x,p.y,camz,p.yaw,p.pitch},p.x,p.y,blockTex);
                clays.collect_gl(gl,StoneCamera{p.x,p.y,camz,p.yaw,p.pitch},p.x,p.y,blockTex);
                rmark(4,rt);}
                pmark(3,ps);
                {Uint64 rt=SDL_GetPerformanceCounter();workbenches.collect_gl(gl,WorkbenchCamera{p.x,p.y,camz,p.yaw,p.pitch},p.x,p.y,item_icon_tex(ren,ITEM_TOBACCO),tobaccoMask,nowr);rmark(5,rt);}
                pmark(4,ps);
                {Uint64 rt=SDL_GetPerformanceCounter();chests.collect_gl(gl,ChestCamera{p.x,p.y,camz,p.yaw,p.pitch},p.x,p.y);rmark(6,rt);}
                pmark(5,ps);
                {Uint64 rt=SDL_GetPerformanceCounter();
                ship.collect_gl(gl,p.x,p.y);
                if(settlements.rival_settlement>=0)rivalShip.collect_gl(gl,p.x,p.y);
                horses.collect(W,H,HorseCamera{p.x,p.y,camz,p.yaw,p.pitch},p.x,p.y,scene2);
                pigeons.collect(W,H,PigeonCamera{p.x,p.y,camz,p.yaw,p.pitch},p.x,p.y,scene2);
                ranged.collect(W,H,WeaponCamera{p.x,p.y,camz,p.yaw,p.pitch},scene2);
                rmark(9,rt);}
                {Uint64 rt=SDL_GetPerformanceCounter();if(!creative)npcs.collect_gl(gl,NpcCamera{p.x,p.y,camz,p.yaw,p.pitch},p.x,p.y);rmark(8,rt);}
                if(render_headless){
                    // Player body uses the authored European NPC model (head hidden),
                    // with current axe/bow and walk/attack/block animations.
                    int body_cut=0;
                    if(p.torso_cut)body_cut|=1;
                    if(p.arm_cut[0])body_cut|=2;
                    if(p.arm_cut[1])body_cut|=4;
                    if(p.leg_cut[0])body_cut|=8;
                    if(p.leg_cut[1])body_cut|=16;
                    if(p.arm_cut[1]&&!p.arm_cut[0])body_cut|=32;
                    int body_wk=0;
                    if(!both_arms()&&hotbar_count[selected]>0){
                        if(hotbar[selected]==ITEM_AXE)body_wk=1;
                        else if(hotbar[selected]==ITEM_BOW)body_wk=2;
                        else if(hotbar[selected]==ITEM_RIFLE||hotbar[selected]==ITEM_SNIPER_RIFLE)body_wk=4;
                        else if(hotbar[selected]==ITEM_MUSKET||hotbar[selected]==ITEM_DOUBLE_SHOT)body_wk=3;
                    }
                    float bswing=p.swing_anim>0.0f?std::clamp(1.0f-p.swing_anim/0.32f,0.0f,1.0f):0.0f;
                    float bprog=p.regrow_t>0.0f?std::clamp(1.0f-p.regrow_t/0.6f,0.0f,1.0f):1.0f;
                    npcs.collect_player_body_gl(gl,body_x,body_y,body_z,body_yaw,true,settlements.player_faction,
                        body_wk,bswing,player_blocking?1.0f:0.0f,p.body_walking,p.body_walk_phase,body_cut,(int)p.regrow_mask,bprog);
                    std::vector<GlInstance> pbody;
                    float bcf=std::cos(body_yaw),bsf=std::sin(body_yaw);
                    auto addb=[&](float lx,float ly,float lz,float sx,float sy,float sz,float r,float g,float b){
                        GlInstance bi{};bi.x=body_x+lx*bcf-ly*bsf;bi.y=body_y+lx*bsf+ly*bcf;bi.z=body_z+lz;
                        bi.sx=sx;bi.sy=sy;bi.sz=sz;bi.rot=body_yaw;bi.tr=r;bi.tg=g;bi.tb=b;bi.cr=bi.cg=bi.cb=1.0f;
                        pbody.push_back(bi);
                    };
                    addb(0,0,47.0f,7,7,4,0.52f,0.05f,0.06f);
                    for(int k=0;k<6;k++){
                        float ph=std::fmod(nowr*1.35f+(float)k*0.173f,1.0f);
                        float zr=205.0f*ph-250.0f*ph*ph;if(zr<2.0f)continue;
                        float ang=(float)k*2.39996f+nowr*1.8f;
                        float rad=5.0f+ph*60.0f;
                        float sz=3.0f+3.5f*(1.0f-ph);
                        addb(std::cos(ang)*rad,std::sin(ang)*rad,47.0f+zr,sz,sz,sz,0.62f,0.035f,0.045f);
                    }
                    gl.drawBoxes(pbody);
                }
                pmark(7,ps);pscene_mark(scene2.size());
                // cull offscreen / subpixel legacy screen-space triangles
                {
                    size_t w=0;
                    for(size_t i=0;i<scene2.size();i++){
                        const SceneTri&t=scene2[i];
                        float minx=std::min(t.x[0],std::min(t.x[1],t.x[2]));
                        float maxx=std::max(t.x[0],std::max(t.x[1],t.x[2]));
                        float miny=std::min(t.y[0],std::min(t.y[1],t.y[2]));
                        float maxy=std::max(t.y[0],std::max(t.y[1],t.y[2]));
                        if(maxx<-4.0f||minx>W+4.0f||maxy<-4.0f||miny>H+4.0f)continue;
                        float area=(t.x[1]-t.x[0])*(t.y[2]-t.y[0])-(t.x[2]-t.x[0])*(t.y[1]-t.y[0]);
                        if(std::fabs(area)<0.35f)continue;
                        scene2[w++]=t;
                    }
                    scene2.resize(w);
                }
                for(auto &t:scene2){
                    float r=t.r*lr,g=t.g*lg,bl=t.b*lb;
                    float f=(t.d-fogNear)/(fogFar-fogNear);
                    if(f>0.0f){if(f>1.0f)f=1.0f;f=f*f*(3.0f-2.0f*f);r+=(sky.horR-r)*f;g+=(sky.horG-g)*f;bl+=(sky.horB-bl)*f;}
                    t.r=(Uint8)(r<0.0f?0:(r>255.0f?255:r));
                    t.g=(Uint8)(g<0.0f?0:(g>255.0f?255:g));
                    t.b=(Uint8)(bl<0.0f?0:(bl>255.0f?255:bl));
                }
                pmark(8,ps);
                gl.drawScreenScene(scene2,W,H);
                gl.end();
            } else {
            plants.draw(ren,W,H,PlantCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,nowr,1000.0f);
            pmark(1,ps);
            static std::vector<SceneTri> scene;scene.clear();if(scene.capacity()<40000)scene.reserve(40000);
            pscene_mark(scene.size());
            stones.ensure_around(p.x,p.y,3200.0f);
            clays.ensure_around(p.x,p.y,3200.0f);
            trees.collect(W,H,TreeCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,nowr,600.0f,scene);
            trees.collect_far(W,H,TreeCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,nowr,600.0f,6000.0f,scene);
            collect_foliage(scene,FoliageCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},W,H,p.x,p.y,nowr,950.0f,(int)world_seed,
                [&](float x,float y)->bool{
                    int tx=(int)std::floor(x/32.0f),ty=(int)std::floor(y/32.0f);
                    if(farms.has(tx,ty))return true;          // player-tilled plot
                    return settlements.tilled_tile(tx,ty);    // NPC tilled field
                });
            pmark(2,ps);
            dbg_trees=scene.size();
            blocks.collect(W,H,BlockCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},
                           blockTex,p.x,p.y,nowr,scene);
            stones.collect(W,H,StoneCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,blockTex,scene);
            clays.collect(W,H,StoneCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,blockTex,scene);
            pmark(3,ps);
            dbg_blocks=scene.size();
            workbenches.collect(W,H,WorkbenchCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,item_icon_tex(ren,ITEM_TOBACCO),tobaccoMask,nowr,scene);
            pmark(4,ps);
            dbg_wb=scene.size();
            chests.collect(W,H,ChestCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,scene);
            pmark(5,ps);
            dbg_chest=scene.size();
            settlements.collect(W,H,SettlementCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,nowr,soilTex,scene);
            ship.collect(W,H,ShipCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,scene);
            if(settlements.rival_settlement>=0)rivalShip.collect(W,H,ShipCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,scene);
            horses.collect(W,H,HorseCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,scene);
            pigeons.collect(W,H,PigeonCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,scene);
            // Orchard trees are the SAME world-tree meshes as wild trees,
            // just scaled from sapling to full size over three minutes.
            for(int si=0;si<settlements.count();si++){
                const Settlement* os=settlements.get(si);if(!os)continue;
                for(auto &f:os->fields){
                    if(!f.active||f.type!=1||f.kind<0)continue;
                    if(!f.span)continue;   // only orchard-grid slots carry a tree
                    float wx=f.tx*32.0f+16.0f,wy=f.ty*32.0f+16.0f;
                    if(std::hypot(wx-p.x,wy-p.y)>3200.0f)continue;
                    float fr=std::min(1.0f,f.age/180.0f),rr=14.0f+(ORCHARD_TREE_FULL_R-14.0f)*fr;
                    GroundSample gs;bp_ground_sample(wx,wy,(int)world_seed,0,0,0,&gs);
                    bool snowy=gs.weights[2]>0.5f;
                    uint8_t sp=snowy?0:4;
                    trees.append_tree(W,H,TreeCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},wx,wy,rr,sp,0,snowy,scene);
                }
            }
            pmark(6,ps);
            dbg_settle=scene.size();
            if(!creative)npcs.collect(W,H,NpcCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,npcSheet,npcSilhouette,scene);
            ranged.collect(W,H,WeaponCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},scene);
            farms.collect(W,H,FarmCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},p.x,p.y,soilTex,scene);
            pmark(7,ps);dbg_npc=scene.size();pscene_mark(scene.size());
            // Drop triangles completely outside the viewport and sub-pixel
            // specks before sorting/lighting/drawing.
            {
                size_t w=0;
                for(size_t i=0;i<scene.size();i++){
                    const SceneTri&t=scene[i];
                    float minx=std::min(t.x[0],std::min(t.x[1],t.x[2]));
                    float maxx=std::max(t.x[0],std::max(t.x[1],t.x[2]));
                    float miny=std::min(t.y[0],std::min(t.y[1],t.y[2]));
                    float maxy=std::max(t.y[0],std::max(t.y[1],t.y[2]));
                    if(maxx<-4.0f||minx>W+4.0f||maxy<-4.0f||miny>H+4.0f)continue;
                    float area=(t.x[1]-t.x[0])*(t.y[2]-t.y[0])-(t.x[2]-t.x[0])*(t.y[1]-t.y[0]);
                    if(std::fabs(area)<0.35f)continue;
                    scene[w++]=t;
                }
                scene.resize(w);dbg_after=w;
            }
            static std::vector<int> scene_order;
            sort_scene_depth(scene,scene_order);
            // Unified light + distance fog for every collected triangle, so the
            // forest, camps, people and the ground share the same sun and haze.
            {
                float lr=sky.ambR+sky.sunR*sky.sunI,lg=sky.ambG+sky.sunG*sky.sunI,lb=sky.ambB+sky.sunB*sky.sunI;
                const float fogNear=800.0f,fogFar=5000.0f;   // same haze as the ground
                for(auto &t:scene){
                    float r=t.r*lr,g=t.g*lg,bl=t.b*lb;
                    float f=(t.d-fogNear)/(fogFar-fogNear);
                    if(f>0.0f){if(f>1.0f)f=1.0f;f=f*f*(3.0f-2.0f*f);r+=(sky.horR-r)*f;g+=(sky.horG-g)*f;bl+=(sky.horB-bl)*f;}
                    t.r=(Uint8)(r<0.0f?0:(r>255.0f?255:r));
                    t.g=(Uint8)(g<0.0f?0:(g>255.0f?255:g));
                    t.b=(Uint8)(bl<0.0f?0:(bl>255.0f?255:bl));
                }
            }
            pmark(8,ps);
            // Batch triangles by texture.  A draw call per triangle brought the
            // renderer to its knees near settlements, even though the triangle
            // count itself was modest.
            SDL_Texture *batch_tex=nullptr;
            static std::vector<SDL_Vertex> batch;batch.clear();batch.reserve(scene.size()*3);
            auto flush_batch=[&](){
                if(batch.empty())return;
                SDL_RenderGeometry(ren,batch_tex,batch.data(),(int)batch.size(),nullptr,0);
                batch.clear();
            };
            for(int oi:scene_order){
                const auto &t=scene[oi];
                if(t.tex!=batch_tex){flush_batch();batch_tex=t.tex;}
                for(int j=0;j<3;j++){
                    SDL_Vertex v;v.position={t.x[j],t.y[j]};v.color={t.r,t.g,t.b,255};v.tex_coord={t.u[j],t.v[j]};batch.push_back(v);
                }
            }
            flush_batch();
            }
            int nightAlpha=(int)((1.0f-daylight)*40.0f);
            if(nightAlpha>0){
                SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
                SDL_SetRenderDrawColor(ren,6,10,30,(Uint8)nightAlpha);
                SDL_Rect nr{0,0,W,H};SDL_RenderFillRect(ren,&nr);
            }
            npcs.draw_zzz(ren,W,H,NpcCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},world_clock);
            npcs.draw_grenades(ren,W,H,NpcCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch});
            npcs.draw_heal_effects(ren,W,H,NpcCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch});
            npcs.draw_music_effects(ren,W,H,NpcCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch});
            npcs.draw_arrows(ren,W,H,NpcCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch});
            horses.draw_hearts(ren,W,H,HorseCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},SDL_GetTicks()/1000.0f);
            pigeons.draw_hearts(ren,W,H,PigeonCamera{p.x,p.y,p.z+(p.crouch?38.0f:56.0f),p.yaw,p.pitch},SDL_GetTicks()/1000.0f);
            pmark(9,ps);
            p.x=save_px;p.y=save_py;p.z=save_pz;p.yaw=save_pyaw;p.pitch=save_ppitch;p.crouch=save_pcrouch;
            pui_start=SDL_GetPerformanceCounter();
            if(!inventory && !crafting && !workbench_menu && !chest_menu && !npc_menu && !market_menu && !paused && !game_over && !research_open){
            if(!render_headless && !both_arms()){
            auto draw_held=[&](){
            if(hotbar[selected]==ITEM_AXE) draw_axe_view(ren,W,H,hand,axe,p.swing_anim>0.0f?1.0f-p.swing_anim/0.32f:0.0f,player_blocking?1.0f:0.0f);
            else if(is_ranged_weapon(hotbar[selected])){
                int wsidx=hotbar[selected]==ITEM_MUSKET?0:(hotbar[selected]==ITEM_DOUBLE_SHOT?1:(hotbar[selected]==ITEM_RIFLE?2:(hotbar[selected]==ITEM_SNIPER_RIFLE?4:3)));
                if(!(hotbar[selected]==ITEM_SNIPER_RIFLE&&wstate.aim_t>0.5f))
                    draw_weapon_view(ren,W,H,weaponTex[wsidx],hotbar[selected],wstate);
            }
            else if(hotbar[selected]==ITEM_SHOVEL) draw_shovel_sprite(ren,W,H,shovelHeld,p.swing_anim>0.0f?1.0f-p.swing_anim/0.32f:0.0f);
            else if(hotbar[selected]==ITEM_PICKAXE) draw_pickaxe_view(ren,W,H,p.swing_anim>0.0f?1.0f-p.swing_anim/0.32f:0.0f);
            else if(hotbar[selected]>0) draw_held_item(ren,W,H,hotbar[selected]);
            else draw_hand_view(ren,W,H,hand);
            };
            bool offhand=(p.arm_cut[1]&&!p.arm_cut[0]);
            if(offhand){
                static SDL_Texture* layer=nullptr;static int lw=0,lh=0;
                if(!layer||lw!=W||lh!=H){
                    if(layer)SDL_DestroyTexture(layer);
                    layer=SDL_CreateTexture(ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_TARGET,W,H);
                    SDL_SetTextureBlendMode(layer,SDL_BLENDMODE_BLEND);lw=W;lh=H;
                }
                bool flipped=false;
                if(layer){
                    SDL_Texture* prev=SDL_GetRenderTarget(ren);
                    if(SDL_SetRenderTarget(ren,layer)==0){
                        SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_NONE);
                        SDL_SetRenderDrawColor(ren,0,0,0,0);SDL_RenderClear(ren);
                        SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
                        draw_held();
                        SDL_SetRenderTarget(ren,prev);
                        SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
                        SDL_RenderCopyEx(ren,layer,nullptr,nullptr,0,nullptr,SDL_FLIP_HORIZONTAL);
                        flipped=true;
                    }
                }
                if(!flipped)draw_held();
            }else draw_held();
            }
        }
        }
        if(!intro_active&&!game_over)draw_damage_veins(ren,W,H,1.0f-p.health/p.max_health,p.hurt_flash,SDL_GetTicks()/1000.0f);
        // C++ HUD: crosshair, bars, scrollable hotbar.
        if(!intro_active && !inventory && !crafting && !workbench_menu && !chest_menu && !market_menu && !paused && !game_over && !research_open){
            bool scoped=(hotbar[selected]==ITEM_SNIPER_RIFLE&&wstate.aim_t>0.5f);
            if(!scoped){
            SDL_SetRenderDrawColor(ren,238,238,238,255);
            SDL_RenderDrawLine(ren,W/2-10,H/2,W/2-4,H/2);SDL_RenderDrawLine(ren,W/2+4,H/2,W/2+10,H/2);
            SDL_RenderDrawLine(ren,W/2,H/2-10,W/2,H/2-4);SDL_RenderDrawLine(ren,W/2,H/2+4,W/2,H/2+10);
            }
            if(is_ranged_weapon(hotbar[selected])){
                char line[64];
                if(wstate.reloading()||wstate.reload_slot>=0)std::snprintf(line,sizeof(line),"RELOADING");
                else if(hotbar[selected]==ITEM_BOW)std::snprintf(line,sizeof(line),"ARROWS %d",count_item(ITEM_ARROW));
                else std::snprintf(line,sizeof(line),"MAG %d",wstate.mags[weapon_slot(hotbar[selected])]);
                draw5(ren,line,W/2-70,H-100,2,238,224,190);
                if(wstate.aim&&!scoped)draw5(ren,"AIM",W/2-24,H/2+30,2,238,224,190);
            }
            // Python HUD: hunger, stamina, and swing, stacked above hotbar.
            int bw=210,bh=8,bx=W/2-bw/2,by=H-58-16;
            auto pybar=[&](int y,float ratio,Uint8 rr,Uint8 gg,Uint8 bb,bool highlight=false){
                SDL_Rect back{bx-1,y-1,bw+2,bh+2};SDL_SetRenderDrawColor(ren,22,22,26,255);SDL_RenderFillRect(ren,&back);
                SDL_Rect b{bx,y,(int)(bw*std::clamp(ratio,0.0f,1.0f)),bh};SDL_SetRenderDrawColor(ren,rr,gg,bb,255);SDL_RenderFillRect(ren,&b);
                if(highlight&&b.w>0){SDL_Rect hi{bx,y,b.w,2};SDL_SetRenderDrawColor(ren,250,214,138,255);SDL_RenderFillRect(ren,&hi);}
                SDL_Rect border{bx,y,bw,bh};SDL_SetRenderDrawColor(ren,70,70,78,255);SDL_RenderDrawRect(ren,&border);
            };
            float hungerRatio=p.hunger/p.max_hunger;
            pybar(by-52,hungerRatio,hungerRatio>0.25f?214:196,hungerRatio>0.25f?138:64,hungerRatio>0.25f?60:52);
            pybar(by-64,p.stamina/p.max_stamina,p.stamina<=0.1f?196:86,p.stamina<=0.1f?64:156,p.stamina<=0.1f?52:214);
            if(is_ranged_weapon(hotbar[selected])&&hotbar[selected]!=ITEM_BOW){
                float rr=1.0f;
                if(wstate.reload>0.0f&&wstate.reload_total>0.0f)rr=1.0f-wstate.reload/wstate.reload_total;
                pybar(by-76,rr,rr>=0.999f?112:198,rr>=0.999f?190:112,rr>=0.999f?100:54,true);
            } else if((hotbar[selected]==ITEM_MEDICINE||hotbar[selected]==ITEM_POMEGRENADE)&&!both_arms()){
                float rr=1.0f;
                if(p.grenade_charging)rr=p.grenade_charge;
                else if(p.grenade_cd>0.0f)rr=1.0f-p.grenade_cd/3.0f;
                pybar(by-76,rr,rr>=0.999f?112:198,rr>=0.999f?190:112,rr>=0.999f?100:54,true);
                char line[48];
                if(p.grenade_cd>0.0f)std::snprintf(line,sizeof(line),"COOLDOWN %.1f",p.grenade_cd);
                else if(p.grenade_charging)std::snprintf(line,sizeof(line),"CHARGE %d%%",(int)(p.grenade_charge*100.0f));
                else std::snprintf(line,sizeof(line),"HOLD TO CHARGE");
                draw5(ren,line,W/2-70,H-100,2,238,224,190);
            } else {
                float cdmax=axe_cooldown(p.axe_skill);
                pybar(by-76,1.0f-std::min(1.0f,p.swing_cd/cdmax),p.swing_cd<=0.001f?112:198,p.swing_cd<=0.001f?190:112,p.swing_cd<=0.001f?100:54,true);
            }
            if(scoped)draw_scope_overlay(ren,W,H);
        } else if(inventory) {
            SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(ren,10,10,16,145);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(ren,&full);
            SDL_Rect panel{W/2-460,H/2-270,920,540};SDL_SetRenderDrawColor(ren,28,28,36,232);SDL_RenderFillRect(ren,&panel);
            SDL_SetRenderDrawColor(ren,170,140,84,255);SDL_RenderDrawRect(ren,&panel);
            SDL_Rect card{panel.x+18,panel.y+18,260,472};SDL_SetRenderDrawColor(ren,40,38,46,220);SDL_RenderFillRect(ren,&card);
            SDL_SetRenderDrawColor(ren,214,176,92,255);SDL_RenderDrawRect(ren,&card);
            if(level_fx>0.0f){Uint8 a=(Uint8)(180*(level_fx/level_fx_life));SDL_SetRenderDrawColor(ren,255,226,128,a);SDL_Rect glow{card.x-3,card.y-3,card.w+6,card.h+6};SDL_RenderDrawRect(ren,&glow);}
            if(portrait){
                // Same visual footprint as the original 120x120 portrait, but
                // zoomed 3x by cropping the center of the source texture.
                // Keep the whole top-down player and face visible: crop just
                // the transparent margins, then scale into the original box.
                SDL_Rect src{25,15,130,130}, pr{card.x+70,card.y+30,120,120};
                SDL_RenderCopy(ren,portrait,&src,&pr);
            }
            draw5(ren,"PLAYER",card.x+24,card.y+166,3,238,224,190);
            draw5(ren,"MBTI INTP",card.x+24,card.y+206,2,186,176,158);
            int total_levels=(int)(p.movement_skill/.125f)+(int)(p.axe_skill/.125f)
                            +(int)p.farming_skill
                            +(int)p.research_skill+(int)p.smithing_skill;
            {char l[32];std::snprintf(l,sizeof(l),"LEVEL %d",total_levels);draw5(ren,l,card.x+24,card.y+240,2,186,176,158);}
            const char*skills[]={"AXE","FARMING","MOVEMENT","RESEARCH","SMITHING"};
            int sklv[5]={skill_level(p.axe_skill,0,1,8),
                         skill_level(p.farming_skill,0,8,8),skill_level(p.movement_skill,0,1,8),
                         skill_level(p.research_skill,1,10,9),skill_level(p.smithing_skill,0,8,8)};
            for(int i=0;i<5;i++){char line[32];std::snprintf(line,sizeof(line),"%s LVL %d",skills[i],sklv[i]);draw5(ren,line,card.x+24,card.y+278+i*27,2,206,198,178);}
            // Top hotbar inside the inventory.
            int hov_id=0,hov_grade=-1;
            int slot=54,pad=6,tx=panel.x+340,ty=panel.y+16;
            for(int i=0;i<8;i++){SDL_Rect r{tx+i*(slot+pad),ty+22,slot,slot};
                SDL_SetRenderDrawColor(ren,i==selected?74:38,i==selected?66:38,i==selected?52:42,230);SDL_RenderFillRect(ren,&r);
                SDL_SetRenderDrawColor(ren,i==selected?214:74,i==selected?176:70,i==selected?92:62,255);SDL_RenderDrawRect(ren,&r);
                if(mouse_x>=r.x&&mouse_x<r.x+r.w&&mouse_y>=r.y&&mouse_y<r.y+r.h){hov_id=hotbar[i];hov_grade=hotbar_grade[i];}
                if(hotbar[i]>0){SDL_Rect ic{r.x+7,r.y+3,r.w-14,r.h-6};item_icon(hotbar[i],ic);
                    if(hotbar_count[i]>1){char b[12];std::snprintf(b,sizeof(b),"%d",hotbar_count[i]);draw5(ren,b,r.x+r.w-18,r.y+r.h-18,1,245,238,214);}
                    else if(is_armor_item(hotbar[i])){char b[12];std::snprintf(b,sizeof(b),"%d/5",hotbar_adur[i]);draw5(ren,b,r.x+2,r.y+r.h-12,1,245,238,214);}
                    if(hotbar_grade[i]>=0)draw5(ren,quality_letter(hotbar_grade[i]),r.x+2,r.y+2,1,250,220,120);}
            }
            // Main inventory grid.
            int gx=tx,gy=panel.y+100;
            for(int i=0;i<32;i++){SDL_Rect r{gx+(i%8)*60,gy+(i/8)*60,54,54};
                SDL_SetRenderDrawColor(ren,36,36,44,220);SDL_RenderFillRect(ren,&r);
                SDL_SetRenderDrawColor(ren,110,98,76,255);SDL_RenderDrawRect(ren,&r);
                if(mouse_x>=r.x&&mouse_x<r.x+r.w&&mouse_y>=r.y&&mouse_y<r.y+r.h){hov_id=inv[i];hov_grade=inv_grade[i];}
                if(inv[i]>0){SDL_Rect ic{r.x+7,r.y+3,r.w-14,r.h-6};item_icon(inv[i],ic);
                    if(inv_count[i]>1){char b[12];std::snprintf(b,sizeof(b),"%d",inv_count[i]);draw5(ren,b,r.x+r.w-18,r.y+r.h-18,1,245,238,214);}
                    else if(is_armor_item(inv[i])){char b[12];std::snprintf(b,sizeof(b),"%d/5",inv_adur[i]);draw5(ren,b,r.x+2,r.y+r.h-12,1,245,238,214);}
                    if(inv_grade[i]>=0)draw5(ren,quality_letter(inv_grade[i]),r.x+2,r.y+2,1,250,220,120);}
            }
            // Armor slots below the inventory grid (helmet, chest, arms, legs).
            int armor_x=gx+123,armor_y=panel.y+380;
            draw5(ren,"ARMOR",armor_x,panel.y+360,2,214,176,92);
            for(int ai=0;ai<4;ai++){
                SDL_Rect r{armor_x+ai*60,armor_y,54,54};
                SDL_SetRenderDrawColor(ren,armor_dur[ai]>0?46:30,armor_dur[ai]>0?42:28,armor_dur[ai]>0?34:36,235);SDL_RenderFillRect(ren,&r);
                SDL_SetRenderDrawColor(ren,armor_dur[ai]>0?170:90,armor_dur[ai]>0?140:80,armor_dur[ai]>0?76:54,255);SDL_RenderDrawRect(ren,&r);
                if(mouse_x>=r.x&&mouse_x<r.x+r.w&&mouse_y>=r.y&&mouse_y<r.y+r.h&&armor_dur[ai]>0){hov_id=armor_item_for_slot(ai);hov_grade=-1;}
                if(armor_dur[ai]>0){
                    SDL_Rect ic{r.x+7,r.y+3,r.w-14,r.h-8};item_icon(armor_item_for_slot(ai),ic);
                    char db[12];std::snprintf(db,sizeof(db),"%d/5",armor_dur[ai]);draw5(ren,db,r.x+2,r.y+r.h-12,1,245,238,214);
                }else draw5(ren,armor_slot_label(ai),r.x+5,r.y+20,1,92,88,78);
            }
            if(drag_zone>=0){
                int id=drag_zone==2?armor_item_for_slot(drag_idx):(drag_zone==0?hotbar[drag_idx]:inv[drag_idx]);
                int ct=drag_zone==2?1:(drag_zone==0?hotbar_count[drag_idx]:inv_count[drag_idx]);
                int gr=drag_zone==2?-1:(drag_zone==0?hotbar_grade[drag_idx]:inv_grade[drag_idx]);
                int dur=drag_zone==2?armor_dur[drag_idx]:(drag_zone==0?hotbar_adur[drag_idx]:inv_adur[drag_idx]);
                SDL_Rect ic{mouse_x-22,mouse_y-22,44,44};item_icon(id,ic);
                if(ct>1)draw5(ren,std::to_string(ct),mouse_x+4,mouse_y+4,1,245,238,214);
                else if(is_armor_item(id)){char b[12];std::snprintf(b,sizeof(b),"%d/5",dur);draw5(ren,b,mouse_x-20,mouse_y+8,1,245,238,214);}
                if(gr>=0)draw5(ren,quality_letter(gr),mouse_x-22,mouse_y-22,1,250,220,120);
            }
            if(hov_id>0)grade_tooltip(ren,hov_id,hov_grade,mouse_x+20,mouse_y+20);
            draw5(ren,"E TO CLOSE",tx,panel.y+500,2,160,154,140);
        }
        if(crafting){
            SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(ren,10,10,16,155);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(ren,&full);
            int px=W/2-330,py=H/2-190;
            SDL_SetRenderDrawColor(ren,30,28,34,245);SDL_Rect panel{px,py,660,380};SDL_RenderFillRect(ren,&panel);
            SDL_SetRenderDrawColor(ren,214,176,92,255);SDL_RenderDrawRect(ren,&panel);
            draw5(ren,"CRAFTING",px+24,py+22,3,238,224,190);
            draw5(ren,"WORKBENCH",px+24,py+72,2,214,176,92);
            SDL_Rect icon{px+42,py+108,104,104};
            SDL_SetRenderDrawColor(ren,20,18,16,255);SDL_RenderFillRect(ren,&icon);
            SDL_SetRenderDrawColor(ren,120,100,70,255);SDL_RenderDrawRect(ren,&icon);
            item_icon(ITEM_WORKBENCH,icon);
            draw5(ren,"100 ANY WOOD",px+170,py+128,2,206,198,178);
            draw5(ren,"PLACES AS 2X1",px+170,py+158,1,160,154,140);
            // CRAFT button
            SDL_Rect btn{px+40,py+210,390,60};
            SDL_SetRenderDrawColor(ren,72,58,38,255);SDL_RenderFillRect(ren,&btn);
            SDL_SetRenderDrawColor(ren,224,184,92,255);SDL_RenderDrawRect(ren,&btn);
            draw5(ren,"CRAFT",btn.x+116,btn.y+14,3,255,232,160);
            int total=0;for(int i=0;i<8;i++)if(is_wood_item(hotbar[i]))total+=hotbar_count[i];
            for(int i=0;i<32;i++)if(is_wood_item(inv[i]))total+=inv_count[i];
            draw5(ren,total>=100?"READY":"NEED 100 WOOD",px+40,py+300,2,total>=100?112:196,total>=100?190:64,total>=100?100:52);
            draw5(ren,"C TO CLOSE",px+270,py+340,2,160,154,140);
        }
        if(workbench_menu){
            SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(ren,10,10,16,155);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(ren,&full);
            int px=W/2-360,py=H/2-210;
            SDL_SetRenderDrawColor(ren,30,28,34,248);SDL_Rect panel{px,py,720,430};SDL_RenderFillRect(ren,&panel);
            SDL_SetRenderDrawColor(ren,214,176,92,255);SDL_RenderDrawRect(ren,&panel);
            draw5(ren,"WORKBENCH",px+24,py+22,3,238,224,190);
            draw5(ren,"ONLY WORKBENCH RECIPES",px+24,py+70,1,160,154,140);
            int items[10]={ITEM_CAMPFIRE,ITEM_ARTISAN_TABLE,ITEM_BREWER_TABLE,ITEM_CHEST,ITEM_SHOVEL,ITEM_JOBS_POST,ITEM_HITCHING_POST,ITEM_PIGEON_COOP,ITEM_PICKAXE,ITEM_WALL};
            const char*names[10]={"CAMPFIRE","ARTISAN TABLE","BREWER TABLE","CHEST","SHOVEL","JOBS POST","HORSE POST","PIGEON COOP","PICKAXE","WALL"};
            const int costs[10]={50,100,100,50,25,50,30,75,75,5};
            for(int r=0;r<4;r++){
                int i=wb_scroll+r;if(i>=10)break;
                int ry=py+108+r*70;
                SDL_Rect row{px+24,ry,672,70};SDL_SetRenderDrawColor(ren,40,38,46,255);SDL_RenderFillRect(ren,&row);
                SDL_SetRenderDrawColor(ren,110,98,76,255);SDL_RenderDrawRect(ren,&row);
                SDL_Rect ic{row.x+10,row.y+8,54,54};
                SDL_SetRenderDrawColor(ren,20,18,16,255);SDL_RenderFillRect(ren,&ic);item_icon(items[i],ic);
                draw5(ren,names[i],row.x+78,row.y+12,2,226,214,186);
                char cost[24];std::snprintf(cost,sizeof(cost),"%d WOOD",costs[i]);draw5(ren,cost,row.x+78,row.y+42,1,170,162,142);
                SDL_Rect btn{px+500,ry,150,48};SDL_SetRenderDrawColor(ren,72,58,38,255);SDL_RenderFillRect(ren,&btn);
                SDL_SetRenderDrawColor(ren,224,184,92,255);SDL_RenderDrawRect(ren,&btn);
                draw5(ren,"CRAFT",btn.x+25,btn.y+12,2,255,232,160);
            }
            draw5(ren,"E TO CLOSE",px+280,py+535,2,160,154,140);
            if(wb_scroll>0)draw5(ren,"^",px+680,py+90,2,238,224,190);
            if(wb_scroll<6)draw5(ren,"V",px+680,py+485,2,238,224,190);
        }
        if(chest_menu){
            ChestEntity* ch=chests.get(open_chest);
            if(ch){
                SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
                SDL_SetRenderDrawColor(ren,8,8,12,175);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(ren,&full);
                const int slot=40,pad=5,filterH=28;
                int pw=8*slot+9*pad;
                int chestH=8*slot+9*pad,playerH=5*slot+6*pad;
                int totalH=22+filterH+chestH+12+22+playerH+14;
                int x0=W/2-pw/2,y0=H/2-totalH/2;
                SDL_Rect panel{x0,y0,pw,totalH};SDL_SetRenderDrawColor(ren,30,28,34,248);SDL_RenderFillRect(ren,&panel);
                SDL_SetRenderDrawColor(ren,214,176,92,255);SDL_RenderDrawRect(ren,&panel);
                draw5(ren,"CHEST",x0+12,y0+4,2,238,224,190);
                int hov_id=0,hov_grade=-1;
                int ax=x0+pw/2-70,ay=y0+26;
                SDL_Rect left{ax,ay-10,28,28},right{ax+112,ay-10,28,28},mid{ax+32,ay-10,76,28};
                SDL_SetRenderDrawColor(ren,70,60,44,255);SDL_RenderFillRect(ren,&left);SDL_RenderFillRect(ren,&right);
                SDL_SetRenderDrawColor(ren,214,176,92,255);SDL_RenderDrawRect(ren,&left);SDL_RenderDrawRect(ren,&right);SDL_RenderDrawRect(ren,&mid);
                draw5(ren,"<",left.x+8,left.y+4,2,238,224,190);draw5(ren,">",right.x+8,right.y+4,2,238,224,190);
                const char*flabel=ch->filter==CHEST_FILTER_COIN?"COIN":(ch->cat_filter==1?"FOOD":(ch->cat_filter==2?"LEAF":(ch->cat_filter==3?"SEEDS":(ch->cat_filter==4?"WOOD":(ch->cat_filter==6?"PRODUCTS":(ch->filter?item_name(ch->filter):"ANY"))))));
                std::string flabel_s;
                if(ch->filter!=CHEST_FILTER_COIN&&ch->cat_filter<0){flabel_s=item_name(-ch->cat_filter);flabel=flabel_s.c_str();}
                draw5(ren,flabel,mid.x+8,mid.y+4,1,238,224,190);
                int cy0=y0+22+filterH+pad;
                for(int i=0;i<64;i++){
                    SDL_Rect r{x0+pad+(i%8)*(slot+pad),cy0+(i/8)*(slot+pad),slot,slot};
                    SDL_SetRenderDrawColor(ren,38,36,42,245);SDL_RenderFillRect(ren,&r);
                    SDL_SetRenderDrawColor(ren,104,92,70,255);SDL_RenderDrawRect(ren,&r);
                    if(mouse_x>=r.x&&mouse_x<r.x+r.w&&mouse_y>=r.y&&mouse_y<r.y+r.h){hov_id=ch->ids[i];hov_grade=ch->grades[i];}
                    if(ch->ids[i]>0){SDL_Rect ic{r.x+4,r.y+3,r.w-8,r.h-6};item_icon(ch->ids[i],ic);
                        if(ch->counts[i]>1){char b[12];std::snprintf(b,sizeof(b),"%d",ch->counts[i]);draw5(ren,b,r.x+r.w-16,r.y+r.h-16,1,245,238,214);}
                        if(ch->grades[i]>=0)draw5(ren,quality_letter(ch->grades[i]),r.x+2,r.y+2,1,250,220,120);}
                }
                int py=y0+22+filterH+chestH+12+22;
                draw5(ren,"INVENTORY",x0+12,py-20,2,238,224,190);
                int py0=py+pad;
                for(int i=0;i<40;i++){
                    SDL_Rect r{x0+pad+(i%8)*(slot+pad),py0+(i/8)*(slot+pad),slot,slot};
                    SDL_SetRenderDrawColor(ren,36,36,44,245);SDL_RenderFillRect(ren,&r);
                    SDL_SetRenderDrawColor(ren,104,92,70,255);SDL_RenderDrawRect(ren,&r);
                    int id=(i<8?hotbar[i]:inv[i-8]),cnt=(i<8?hotbar_count[i]:inv_count[i-8]);
                    if(mouse_x>=r.x&&mouse_x<r.x+r.w&&mouse_y>=r.y&&mouse_y<r.y+r.h){hov_id=id;hov_grade=(i<8?hotbar_grade[i]:inv_grade[i-8]);}
                    if(id>0){SDL_Rect ic{r.x+4,r.y+3,r.w-8,r.h-6};item_icon(id,ic);
                        if(cnt>1){char b[12];std::snprintf(b,sizeof(b),"%d",cnt);draw5(ren,b,r.x+r.w-16,r.y+r.h-16,1,245,238,214);}
                        int gg=(i<8?hotbar_grade[i]:inv_grade[i-8]);if(gg>=0)draw5(ren,quality_letter(gg),r.x+2,r.y+2,1,250,220,120);}
                }
                if(chest_held_count>0){SDL_Rect ic{mouse_x-18,mouse_y-18,36,36};item_icon(chest_held_id,ic);draw5(ren,std::to_string(chest_held_count),mouse_x+4,mouse_y+4,1,245,238,214);if(chest_held_grade>=0)draw5(ren,quality_letter(chest_held_grade),mouse_x-22,mouse_y-22,1,250,220,120);}
                if(hov_id>0)grade_tooltip(ren,hov_id,hov_grade,mouse_x+20,mouse_y+20);
                draw5(ren,"E TO CLOSE",x0+100,y0+totalH-18,2,160,154,140);
            }
        }
        // Bottom hotbar is hidden while the inventory is open (it is at the top then).
        if(!inventory && !crafting && !workbench_menu && !chest_menu && !market_menu && !paused && !research_open) {
            int n=8,slot=58,pad=8,panelW=n*slot+(n+1)*pad;int x0=(W-panelW)/2,y0=H-slot-16;
            SDL_Rect panel{x0,y0,panelW,slot+2*pad};SDL_SetRenderDrawColor(ren,28,28,34,235);SDL_RenderFillRect(ren,&panel);
            for(int i=0;i<n;i++){SDL_Rect s{x0+pad+i*(slot+pad),y0+pad,slot,slot};
                SDL_SetRenderDrawColor(ren,i==selected?74:38,i==selected?66:38,i==selected?52:42,230);SDL_RenderFillRect(ren,&s);
                SDL_SetRenderDrawColor(ren,i==selected?214:74,i==selected?176:70,i==selected?92:62,255);SDL_RenderDrawRect(ren,&s);
                if(hotbar[i]>0){SDL_Rect ic{s.x+8,s.y+4,s.w-16,s.h-8};item_icon(hotbar[i],ic);
                    if(hotbar_count[i]>1){char b[12];std::snprintf(b,sizeof(b),"%d",hotbar_count[i]);draw5(ren,b,s.x+s.w-18,s.y+s.h-18,1,245,238,214);}
                    if(hotbar_grade[i]>=0)draw5(ren,quality_letter(hotbar_grade[i]),s.x+2,s.y+2,1,250,220,120);}
            }
            draw5(ren,item_name(hotbar[selected]),x0,y0-16,2,238,224,190);
        }
        if(paused){
            SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(ren,0,0,0,175);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(ren,&full);
            int mpx=W/2-160,mpy=H/2-146;
            if(pause_page==0){
                SDL_Rect panel{mpx,mpy,320,292};SDL_SetRenderDrawColor(ren,20,20,24,246);SDL_RenderFillRect(ren,&panel);
                SDL_SetRenderDrawColor(ren,72,72,80,255);SDL_RenderDrawRect(ren,&panel);SDL_Rect inner{mpx+1,mpy+1,318,290};SDL_RenderDrawRect(ren,&inner);
                auto ctext=[&](const std::string&txt,int y,int sc,Uint8 cr,Uint8 cg,Uint8 cb){int tw=(int)txt.size()*6*sc;draw5(ren,txt,W/2-tw/2,y,sc,cr,cg,cb);};
                ctext("PAUSED",mpy+14,3,216,216,222);
                const char*names[4]={"RESUME","OPTIONS","RESPAWN","EXIT GAME"};
                Uint8 cols[4][3]={{58,104,62},{58,74,104},{96,76,48},{124,58,58}};
                for(int i=0;i<4;i++){
                    SDL_Rect r{mpx+40,mpy+62+i*48,240,40};
                    bool hov=pause_hover==i;Uint8 cr=cols[i][0],cg=cols[i][1],cb=cols[i][2];
                    if(hov){cr=(Uint8)std::min(255,cr+26);cg=(Uint8)std::min(255,cg+26);cb=(Uint8)std::min(255,cb+26);}
                    SDL_SetRenderDrawColor(ren,cr,cg,cb,255);SDL_RenderFillRect(ren,&r);
                    SDL_SetRenderDrawColor(ren,hov?222:72,hov?176:72,hov?88:80,255);SDL_RenderDrawRect(ren,&r);
                    int tw=(int)std::string(names[i]).size()*6*2;draw5(ren,names[i],r.x+(r.w-tw)/2,r.y+13,2,216,216,222);
                }
                ctext("ESC TO RESUME",mpy+270,1,138,138,148);
            }else{
                int opx=W/2-180,opy=H/2-123;
                SDL_Rect panel{opx,opy,360,246};SDL_SetRenderDrawColor(ren,20,20,24,246);SDL_RenderFillRect(ren,&panel);
                SDL_SetRenderDrawColor(ren,72,72,80,255);SDL_RenderDrawRect(ren,&panel);SDL_Rect inner{opx+1,opy+1,358,244};SDL_RenderDrawRect(ren,&inner);
                auto ctext=[&](const std::string&txt,int y,int sc,Uint8 cr,Uint8 cg,Uint8 cb){int tw=(int)txt.size()*6*sc;draw5(ren,txt,W/2-tw/2,y,sc,cr,cg,cb);};
                ctext("OPTIONS",opy+14,3,216,216,222);
                SDL_Rect volume{opx+36,opy+68,288,40};
                SDL_SetRenderDrawColor(ren,46,46,52,255);SDL_RenderFillRect(ren,&volume);
                SDL_Rect fill{volume.x,volume.y,(int)(volume.w*std::clamp(master_volume,0.0f,1.0f)),volume.h};
                SDL_SetRenderDrawColor(ren,86,138,74,255);SDL_RenderFillRect(ren,&fill);
                SDL_SetRenderDrawColor(ren,pause_hover==0?222:72,pause_hover==0?176:72,pause_hover==0?88:80,255);SDL_RenderDrawRect(ren,&volume);
                std::string vt="MASTER SOUND: "+std::to_string((int)std::lround(master_volume*100.0f))+"%";
                int vtw=(int)vt.size()*6*2;draw5(ren,vt,volume.x+(volume.w-vtw)/2,volume.y+13,2,216,216,222);
                SDL_Rect fullbtn{opx+36,opy+116,288,40};
                SDL_SetRenderDrawColor(ren,46,46,52,255);SDL_RenderFillRect(ren,&fullbtn);
                SDL_SetRenderDrawColor(ren,pause_hover==1?222:72,pause_hover==1?176:72,pause_hover==1?88:80,255);SDL_RenderDrawRect(ren,&fullbtn);
                std::string ft="FULLSCREEN: "+(fullscreen?std::string("YES"):std::string("NO"));
                int ftw=(int)ft.size()*6*2;draw5(ren,ft,fullbtn.x+(fullbtn.w-ftw)/2,fullbtn.y+13,2,216,216,222);
                SDL_Rect back{opx+36,opy+174,288,40};
                SDL_SetRenderDrawColor(ren,58,54,48,255);SDL_RenderFillRect(ren,&back);
                SDL_SetRenderDrawColor(ren,pause_hover==2?222:72,pause_hover==2?176:72,pause_hover==2?88:80,255);SDL_RenderDrawRect(ren,&back);
                draw5(ren,"BACK",back.x+120,back.y+13,2,216,216,222);
                ctext("CHANGES APPLY IMMEDIATELY",opy+224,1,138,138,148);
            }
        }
        if(research_open){
            int hover_btn=0;
            if(rui.selected>=0&&research.state(rui.selected)==1){
                SDL_Rect br=research_button_rect(W,H),fr=research_fund_rect(W,H);
                if(mouse_x>=fr.x&&mouse_x<fr.x+fr.w&&mouse_y>=fr.y&&mouse_y<fr.y+fr.h)hover_btn=2;
                else if(mouse_x>=br.x&&mouse_x<br.x+br.w&&mouse_y>=br.y&&mouse_y<br.y+br.h)hover_btn=1;
            }
            draw_research_ui(ren,W,H,research,rui,count_item(ITEM_COIN),research_open_state_cache_rn,research_open_state_cache_rs,mouse_x,mouse_y,hover_btn);
        }
        if(inventory||crafting||workbench_menu||chest_menu||npc_menu||jobs_menu||field_menu||paused||research_open){
            // In-game mouse cursor.  Drawn by the game, while the real mouse
            // remains in relative mode so the camera can still move.
            SDL_SetRenderDrawColor(ren,245,240,220,255);
            SDL_RenderDrawLine(ren,mouse_x,mouse_y,mouse_x+16,mouse_y+5);
            SDL_RenderDrawLine(ren,mouse_x+16,mouse_y+5,mouse_x+7,mouse_y+14);
            SDL_RenderDrawLine(ren,mouse_x+7,mouse_y+14,mouse_x,mouse_y);
            SDL_SetRenderDrawColor(ren,20,20,24,255);
            SDL_RenderDrawLine(ren,mouse_x+2,mouse_y+2,mouse_x+12,mouse_y+6);
        }
        if(shot_mode&&shot_frame==0){
            if(const char*at=std::getenv("BP_AT")){float ax=0,ay=0;if(sscanf(at,"%f,%f",&ax,&ay)==2){p.x=ax;p.y=ay;p.z=0.0f;}}
            if(const char*yw=std::getenv("BP_YAW"))p.yaw=(float)std::atof(yw)*3.14159265f/180.0f;
            if(const char*mn=std::getenv("BP_MENU")){
                market_menu=true;market_tab=(std::string(mn)=="mkrecruit")?1:0;
                SDL_SetRelativeMouseMode(SDL_FALSE);SDL_ShowCursor(SDL_ENABLE);
            }
            if(std::getenv("BP_RECRUIT_DEMO")){
                add_drop(ITEM_COIN,1000);
                do_recruit(0);do_recruit(1);do_recruit(2);do_recruit(3);do_recruit(4);
            }
            if(std::getenv("BP_WOUND_PLAYER"))p.health=40.0f;
            if(std::getenv("BP_MEDIC_FX")){
                npcs.debug_heal_grenade(p.x+480,p.y-110,p.x+1500,p.y-110,30.0f,settlements.player_faction);
                npcs.debug_heal_burst(p.x+900,p.y+40,settlements.player_faction);
            }
            if(std::getenv("BP_THROW_DEMO")){
                if(std::getenv("BP_LOOK_DOWN"))p.pitch=-1.45f;
                throw_medicine();
            }
            if(std::getenv("BP_THROW_POME")){
                if(std::getenv("BP_LOOK_DOWN"))p.pitch=-1.45f;
                throw_grenade(true);
            }
            if(const char*wk=std::getenv("BP_WB_SHOT")){
                int kind=std::atoi(wk);
                int tx=(int)std::floor((p.x+190.0f)/32.0f),ty=(int)std::floor(p.y/32.0f);
                workbenches.place(tx,ty,0,0,kind);
                p.pitch=-0.12f;
            }
            if(const char*gd=std::getenv("BP_GREN_DEMO")){
                float ed=(float)std::atof(gd);
                diplomacy.declareWarBetween(settlements.player_faction,settlements.rival_faction);
                npcs.spawn_player_unit(p.x+40,p.y+40,settlements.player_settlement,settlements.player_faction,4,"TEST GRENADIER");
                if(settlements.rival_settlement>=0)
                    npcs.spawn_player_unit(p.x+ed,p.y,settlements.rival_settlement,settlements.rival_faction,0,"TEST ENEMY");
            }
        }
        if(shot_mode&&cli_shot=="map"){
            if(shot_frame==0)worldmap.debug_open(p.x,p.y);
            if(std::getenv("BP_DIPLO")&&settlements.rival_settlement>=0)worldmap.debug_open_diplomacy(settlements.rival_settlement);
            if(std::getenv("BP_DIPLO_FLIGHT")&&shot_frame==0&&settlements.rival_settlement>=0){
                const Settlement*rsv=settlements.get(settlements.rival_settlement);
                if(rsv){pigeons.sendMessenger(p.x,p.y,rsv->x,rsv->y,(rsv->faction<<1)|1);pigeons.debug_jump_flight(0.55f);}
            }
            if(std::getenv("BP_DIPLO_RETURN")&&shot_frame==1){
                pigeons.debug_jump_flight(0.99f);
                pigeons.update(p.x,p.y,p.z,p.yaw,false,false,0,3.0f,SDL_GetTicks()/1000.0f);
                pigeons.debug_jump_flight(0.5f);
            }
            if(cli_zoom>0||cli_atset)worldmap.debug_view(cli_atset?cli_atx:p.x,cli_atset?cli_aty:p.y,cli_zoom);
        }
        if(std::getenv("BP_CAP_TEST")){
            static bool captest=false;
            if(!captest&&SDL_GetTicks()>3000&&settlements.rival_settlement>=0){
                captest=true;
                npcs.mark_settlement_conquered(settlements.rival_settlement,"CAPTURED TEST");
                if(TRACE)fprintf(stderr,"CAPTEST captured rival camp %d\n",settlements.rival_settlement);
            }
        }
        if(const char*econp=std::getenv("BP_ECON_LOG")){
            static double next_ec=0,sim_t=0;static FILE*ef=nullptr;
            sim_t+=dt;
            if(!ef)ef=fopen(econp,"a");
            double every=60.0;if(const char*ev=std::getenv("BP_ECON_EVERY"))every=std::atof(ev);
            if(ef&&sim_t>=next_ec){
                next_ec=sim_t+every;
                int camps[5]={0},warr[5]={0},work[5]={0},coins[5]={0},trips[5]={0};
                for(int i=0;i<settlements.count();i++){const Settlement*s=settlements.get(i);if(s&&s->faction>=1&&s->faction<=4)camps[s->faction]++;}
                for(int i=0;i<npcs.count();i++){const NpcSystem::Npc*n=npcs.npc_at(i);if(!n)continue;
                    const Settlement*s=settlements.get(n->home_settlement);int f=s?s->faction:0;if(f<1||f>4)continue;
                    if(n->role>0)warr[f]++;else work[f]++;trips[f]+=n->rider_trips;}
                for(int ci=0;ci<chests.count();ci++){
                    ChestEntity*c=chests.get(ci);if(!c)continue;
                    int has=chests.count_of(ci,ITEM_COIN);if(has<=0)continue;
                    float cx=(c->bx+.5f)*32.0f,cy=(c->by+.5f)*32.0f;
                    for(int k=0;k<settlements.count();k++){const Settlement*ks=settlements.get(k);if(!ks||ks->faction<1||ks->faction>4)continue;
                        if(std::hypot(cx-ks->x,cy-ks->y)<=2500.0f){coins[ks->faction]+=has;break;}}
                }
                int ship_goods=0,ship_slots=0,ship_coin=rivalShip.hold_count(ITEM_COIN),ship_ammo=rivalShip.hold_count(ITEM_AMMO);
                for(int sl=0;sl<32;sl++){int ct=0,gg=-1;int id=rivalShip.hold_item(sl,ct,gg);if(id>0&&ct>0){ship_goods+=ct;ship_slots++;}}
                fprintf(ef,"ECON t=%.0f clock=%.0f day=%.2f |",sim_t,world_clock,sim_t/900.0);
                for(int f=1;f<=4;f++)fprintf(ef," %s[camps=%d warriors=%d workers=%d coins=%d trips=%d res=%d/%d r=%d b=%d pts=%.0f spent=%d]",faction_name(f),camps[f],warr[f],work[f],coins[f],trips[f],npcs.ai_research_done(f),npcs.ai_research_active(f),npcs.ai_research_researchers(f),npcs.ai_research_benches(f),npcs.ai_research_pts(f),npcs.ai_research_spent(f));
                fprintf(ef," ship[goods=%d slots=%d coin=%d ammo=%d] wars:",ship_goods,ship_slots,ship_coin,ship_ammo);
                for(int a=1;a<=4;a++)for(int b=a+1;b<=4;b++)if(diplomacy.atWarBetween(a,b))fprintf(ef," %s-%s",faction_name(a),faction_name(b));
                fprintf(ef," allies:");
                for(int a=1;a<=4;a++)for(int b=a+1;b<=4;b++)if(diplomacy.allyBetween(a,b))fprintf(ef," %s-%s",faction_name(a),faction_name(b));
                fprintf(ef,"\n");
                for(int i=0;i<npcs.count();i++){
                    const NpcSystem::Npc*n=npcs.npc_at(i);if(!n||n->job!=7||n->role!=0)continue;
                    const Settlement*s=settlements.get(n->home_settlement);
                    fprintf(ef,"  COURIER home=%d fac=%d name=%s phase=%d trips=%d x=%.0f y=%.0f inv:",n->home_settlement,s?s->faction:0,n->name.c_str(),n->rider_phase,n->rider_trips,n->x,n->y);
                    for(int q=0;q<16;q++)if(n->inv_count[q]>0)fprintf(ef," %d=%d",n->inv[q],n->inv_count[q]);
                    fprintf(ef,"\n");
                }
                fflush(ef);
            }
        }
        if(TRACE){
            static double next_t=0;
            double now_s=SDL_GetTicks()/1000.0;
            if(now_s>=next_t){
                next_t=now_s+5.0;
                int si=settlements.rival_settlement;
                if(si>=0&&si<settlements.count()){
                    const Settlement*rs=settlements.get(si);
                    int farmers=0;
                    for(int i=0;i<npcs.count();i++){const NpcSystem::Npc*n=npcs.npc_at(i);if(n&&n->home_settlement==si&&n->role==0&&n->job==0)farmers++;}
                    fprintf(stderr,"TRACE t=%.0f camp=%d fac=%d crops food=%d leaf=%d fields=%zu farmers=%d clock=%.0f\n",
                        now_s,si,rs?rs->faction:0,rs?rs->food_kind:0,rs?rs->leaf_kind:0,rs?rs->fields.size():0,farmers,world_clock);
                    for(int i=0;i<chests.count();i++){
                        const ChestEntity*ce=chests.get(i);if(!ce)continue;
                        float wx=(ce->bx+.5f)*32.0f,wy=(ce->by+.5f)*32.0f;
                        if(!rs||std::hypot(wx-rs->x,wy-rs->y)>1500.0f)continue;
                        fprintf(stderr,"TRACE   chest%d(%d,%d) filter=%d:",i,ce->bx,ce->by,ce->filter);
                        for(int j=0;j<64;j++)if(ce->ids[j]>0&&ce->counts[j]>0)fprintf(stderr," %d=%d",ce->ids[j],ce->counts[j]);
                        fprintf(stderr,"\n");
                    }
                    for(int i=0;i<npcs.count();i++){
                        const NpcSystem::Npc*n=npcs.npc_at(i);
                        if(!n||n->home_settlement!=si)continue;
                        if(n->role==0&&n->job==0)continue;
                        {const Settlement*ns=settlements.get(n->home_settlement);int nfac=ns?ns->faction:0;
                        fprintf(stderr,"TRACE   npc %s home=%d fac=%d role=%d job=%d musket=%d ammo=%d bench=%d phase=%d trips=%d scout=%d/%d/%.0f atk=%d reps=%zu inv:",n->name.c_str(),n->home_settlement,nfac,n->role,n->job,n->musket?1:0,n->ammo,n->bench_idx,n->rider_phase,n->rider_trips,n->scout_phase,n->scout_target,n->scout_timer,n->attack_target,n->reports.size());}
                        for(int j=0;j<16;j++)if(n->inv[j]>0&&n->inv_count[j]>0)fprintf(stderr," %d=%d",n->inv[j],n->inv_count[j]);
                        fprintf(stderr,"\n");
                    }
                    for(int i=0;i<npcs.count();i++){const NpcSystem::Npc*n=npcs.npc_at(i);
                        if(!n||n->home_settlement!=si||n->reports.empty())continue;
                        for(auto&r:n->reports)fprintf(stderr,"TRACE   REPORT %s: t=%.0f city=%s camp=%d people=%d warriors=%d\n",n->name.c_str(),r.clock,r.city.c_str(),r.settlement,r.people,r.warriors);}
                    fprintf(stderr,"TRACE   ship hold ammo=%d coin=%d goods:",rivalShip.hold_count(ITEM_AMMO),rivalShip.hold_count(ITEM_COIN));
                    for(int id=54;id<=98;id++){int hc=rivalShip.hold_count(id);if(hc>0)fprintf(stderr," %d=%d",id,hc);}
                    fprintf(stderr,"\n");
                }
            }
        }
        if(worldmap.is_open()){
            worldmap.draw(ren,W,H,p.x,p.y,p.yaw,settlements,ship.anchor_x(),ship.anchor_y());

            draw5(ren,"MAP",W/2-30,H/2-320,3,238,224,190);
            draw5(ren,"M CLOSE",30,H-40,2,238,224,190);
            draw5(ren,"WASD PAN  Q/E ZOOM  C CENTER",30,H-70,1,190,182,164);
        }
        if(npc_menu){
            SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(ren,8,8,12,225);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(ren,&full);
            int px=std::max(16,W/2-600),py=std::max(16,H/2-340);
            int pw=std::min(1200,W-32),ph=std::min(680,H-32);
            SDL_Rect panel{px,py,pw,ph};SDL_SetRenderDrawColor(ren,28,28,36,248);SDL_RenderFillRect(ren,&panel);
            SDL_SetRenderDrawColor(ren,170,140,84,255);SDL_RenderDrawRect(ren,&panel);
            std::string nm=npcs.npc_name(open_npc);for(char&c:nm)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');
            draw5(ren,nm.c_str(),px+30,py+28,3,238,224,190);
            std::string role=npcs.npc_role(open_npc)==1?"WARRIOR":(npcs.npc_role(open_npc)==2?"ARCHER":"FARMER");
            draw5(ren,role.c_str(),px+30,py+66,2,196,182,150);
            char hb[64];std::snprintf(hb,sizeof(hb),"HUNGER %d",(int)npcs.npc_hunger(open_npc));draw5(ren,hb,px+30,py+94,2,206,198,178);
            std::string sn=npcs.npc_settlement_name(open_npc);if(sn.empty())sn="SETTLEMENT "+std::to_string(npcs.npc_settlement_id(open_npc)+1);for(char&c:sn)if(c>='a'&&c<='z')c=(char)(c-'a'+'A');draw5(ren,sn.c_str(),px+30,py+122,2,150,142,126);
            draw5(ren,"CONQUERED NPC",px+30,py+150,2,226,150,112);
            const char*skilln[]={"AXE","FARMING","SHOOTING","MOVEMENT","RESEARCH","SMITHING"};
            for(int i=0;i<6;i++){
                char line[64];int lv=(int)(npcs.npc_skill(open_npc,i)*8.0f);if(i==4)lv=(int)npcs.npc_skill(open_npc,i);
                std::snprintf(line,sizeof(line),"%s LVL %d",skilln[i],lv);
                draw5(ren,line,px+30,py+202+i*26,2,206,198,178);
            }
            int step=56,slotpx=50;
            int rx=px+350,hoty=py+48,invy=py+116,npcy=py+404;
            int hov_id=0,hov_grade=-1;
            draw5(ren,"YOUR INVENTORY",rx,py+20,2,238,224,190);
            auto slot=[&](int x,int y,int id,int ct,bool npc,int grade=-1){
                SDL_Rect r{x,y,slotpx,slotpx};SDL_SetRenderDrawColor(ren,npc?42:36,npc?40:34,npc?34:30,245);SDL_RenderFillRect(ren,&r);
                SDL_SetRenderDrawColor(ren,120,100,62,255);SDL_RenderDrawRect(ren,&r);
                if(mouse_x>=x&&mouse_x<x+slotpx&&mouse_y>=y&&mouse_y<y+slotpx){hov_id=id;hov_grade=grade;}
                if(id>0){SDL_Rect ic{x+5,y+3,slotpx-9,slotpx-8};item_icon(id,ic);if(ct>1)draw5(ren,std::to_string(ct),x+slotpx-17,y+slotpx-17,1,245,238,214);if(grade>=0)draw5(ren,quality_letter(grade),x+2,y+2,1,250,220,120);}
            };
            // Hotbar and player inventory sit together on the right, fully visible.
            for(int i=0;i<8;i++)slot(rx+i*step,hoty,hotbar[i],hotbar_count[i],false,hotbar_grade[i]);
            for(int i=0;i<32;i++)slot(rx+(i%8)*step,invy+(i/8)*step,inv[i],inv_count[i],false,inv_grade[i]);
            draw5(ren,"THEIR INVENTORY",rx,py+368,2,238,224,190);
            for(int i=0;i<16;i++){int ct=0,gg=-1;int id=npcs.inv_item(open_npc,i,ct,&gg);slot(rx+(i%8)*step,npcy+(i/8)*step,id,ct,true,gg);}
            if(hov_id>0)grade_tooltip(ren,hov_id,hov_grade,mouse_x+20,mouse_y+20);
            if(npc_drag_count>0){SDL_Rect ic{mouse_x-18,mouse_y-18,36,36};item_icon(npc_drag_id,ic);draw5(ren,std::to_string(npc_drag_count),mouse_x+4,mouse_y+4,1,245,238,214);if(npc_drag_grade>=0)draw5(ren,quality_letter(npc_drag_grade),mouse_x-22,mouse_y-22,1,250,220,120);}
            draw5(ren,"CLICK AND DRAG ITEMS TO TRANSFER   E/ESC CLOSE",px+30,py+ph-28,2,170,160,140);
        }
        if(market_menu){
            SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(ren,8,8,12,220);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(ren,&full);
            int px=20,py=20,pw=1240,ph=680;SDL_Rect panel{px,py,pw,ph};
            SDL_SetRenderDrawColor(ren,26,24,28,248);SDL_RenderFillRect(ren,&panel);
            SDL_SetRenderDrawColor(ren,170,140,84,255);SDL_RenderDrawRect(ren,&panel);
                // navbar: TRADE | RECRUITMENT | ARMOR
            {
                int bxR=px+pw-16-462;
                const char*tabs[3]={"TRADE","RECRUITMENT","ARMOR"};
                for(int i=0;i<3;i++){
                    SDL_Rect t{bxR+i*156,py+12,150,34};
                    bool act=(market_tab==i);bool hov=mouse_x>=t.x&&mouse_x<t.x+t.w&&mouse_y>=t.y&&mouse_y<t.y+t.h;
                    SDL_SetRenderDrawColor(ren,act?86:(hov?58:38),act?68:(hov?48:34),act?44:(hov?40:32),255);SDL_RenderFillRect(ren,&t);
                    SDL_SetRenderDrawColor(ren,act?226:150,act?188:116,act?104:62,255);SDL_RenderDrawRect(ren,&t);
                    int tw=(int)strlen(tabs[i])*10;
                    draw5(ren,tabs[i],t.x+(150-tw)/2,t.y+10,2,act?250:220,act?236:208,act?204:176);
                }
            }
            if(market_tab==0){
            int lx=px+20,slotpx=38,pad=4;
            int hoty=py+50,invy=py+96,holdy=py+330;
            int rx=px+470,rw=pw-490,gy=py+52,rowh=44,rows=10;
            draw5(ren,"YOUR PACK",lx,py+18,2,226,200,150);
            draw5(ren,"SHIP HOLD",lx,py+300,2,226,200,150);
            draw5(ren,"THE MARKET",rx,py+18,3,238,224,190);
            {char cb[64];std::snprintf(cb,sizeof(cb),"COINS %d",count_item(ITEM_COIN));draw5(ren,cb,rx+rw-190,py+618,2,232,200,118);}
            int hov_id=0,hov_grade=-1;
            auto drawslot=[&](int x,int y,int id,int ct,int grade){
                SDL_Rect r{x,y,slotpx,slotpx};SDL_SetRenderDrawColor(ren,38,36,40,245);SDL_RenderFillRect(ren,&r);
                SDL_SetRenderDrawColor(ren,120,100,62,255);SDL_RenderDrawRect(ren,&r);
                if(mouse_x>=x&&mouse_x<x+slotpx&&mouse_y>=y&&mouse_y<y+slotpx){hov_id=id;hov_grade=grade;}
                if(id>0){SDL_Rect ic{x+4,y+3,slotpx-8,slotpx-6};item_icon(id,ic);if(ct>1){char b[12];std::snprintf(b,sizeof(b),"%d",ct);draw5(ren,b,x+slotpx-16,y+slotpx-16,1,245,238,214);}if(grade>=0)draw5(ren,quality_letter(grade),x+2,y+2,1,250,220,120);}
            };
            for(int i=0;i<8;i++)drawslot(lx+pad+i*(slotpx+pad),hoty,hotbar[i],hotbar_count[i],hotbar_grade[i]);
            for(int i=0;i<32;i++)drawslot(lx+pad+(i%8)*(slotpx+pad),invy+(i/8)*(slotpx+pad),inv[i],inv_count[i],inv_grade[i]);
            for(int i=0;i<32;i++){int ct=0,gg=-1;int id=ship.hold_item(i,ct,gg);drawslot(lx+pad+(i%8)*(slotpx+pad),holdy+(i/8)*(slotpx+pad),id,ct,gg);}
            int goods=ship.sellables();
            for(int i=0;i<rows;i++){
                int gi=market_scroll+i;if(gi>=goods)break;
                int id=ship.sellable_id(gi);
                SDL_Rect r{rx,gy+i*rowh,rw,rowh-5};
                bool sel=(gi==market_selected);bool hov=mouse_x>=r.x&&mouse_x<r.x+r.w&&mouse_y>=r.y&&mouse_y<r.y+r.h;
                SDL_SetRenderDrawColor(ren,(sel||hov)?54:34,(sel||hov)?46:32,(sel||hov)?38:36,245);SDL_RenderFillRect(ren,&r);
                SDL_SetRenderDrawColor(ren,sel?214:105,sel?176:90,sel?92:62,255);SDL_RenderDrawRect(ren,&r);
                SDL_Rect ic{r.x+8,r.y+5,30,30};item_icon(id,ic);
                draw5(ren,item_name(id),r.x+46,r.y+6,2,226,214,190);
                char pr[64];std::snprintf(pr,sizeof(pr),"B: %d C / 10",ship.per_ten(id));
                draw5(ren,pr,r.x+r.w-150,r.y+6,2,232,200,118);
                char hv[64];std::snprintf(hv,sizeof(hv),"IN HOLD: %d",ship.hold_count(id));
                draw5(ren,hv,r.x+46,r.y+24,1,160,152,138);
            }
            if(goods>rows){
                SDL_Rect bar{rx+rw-5,gy,4,rows*rowh-5};SDL_SetRenderDrawColor(ren,44,42,38,255);SDL_RenderFillRect(ren,&bar);
                int maxs=std::max(1,goods-rows);int kh=std::max(18,bar.h*rows/std::max(1,goods));int ky=bar.y+(bar.h-kh)*market_scroll/maxs;
                SDL_SetRenderDrawColor(ren,214,176,92,255);SDL_Rect knob{bar.x,ky,bar.w,kh};SDL_RenderFillRect(ren,&knob);
            }
            int sel=std::clamp(market_selected,0,std::max(0,goods-1));int sid=ship.sellable_id(sel);
            SDL_Rect info{rx,gy+rows*rowh+8,rw,80};SDL_SetRenderDrawColor(ren,30,28,32,240);SDL_RenderFillRect(ren,&info);
            SDL_SetRenderDrawColor(ren,120,100,62,255);SDL_RenderDrawRect(ren,&info);
            draw5(ren,item_name(sid),info.x+12,info.y+10,2,238,224,190);
            char ip[96];std::snprintf(ip,sizeof(ip),"B PRICE: %d COIN PER 10   |   QUALITY: EACH GRADE +/-5%%",ship.per_ten(sid));
            draw5(ren,ip,info.x+12,info.y+38,1,206,184,122);
            draw5(ren,"DRAG GOODS FROM YOUR PACK INTO SHIP HOLD",lx,py+560,1,178,168,148);
            SDL_Rect sell{rx+rw/2-100,py+610,200,42};
            bool shov=mouse_x>=sell.x&&mouse_x<sell.x+sell.w&&mouse_y>=sell.y&&mouse_y<sell.y+sell.h;
            SDL_SetRenderDrawColor(ren,shov?58:44,shov?104:46,shov?62:52,255);SDL_RenderFillRect(ren,&sell);
            SDL_SetRenderDrawColor(ren,214,176,92,255);SDL_RenderDrawRect(ren,&sell);
            char sl[64];std::snprintf(sl,sizeof(sl),"SELL ALL (%d)",sid?ship.hold_count(sid):0);draw5(ren,sl,sell.x+42,sell.y+13,2,238,224,190);
            draw5(ren,"E/ESC CLOSE   WHEEL SCROLL",px+30,py+ph-28,2,170,160,140);
            if(hov_id>0)grade_tooltip(ren,hov_id,hov_grade,mouse_x+20,mouse_y+20);
            if(market_drag_count>0){SDL_Rect ic{mouse_x-18,mouse_y-18,36,36};item_icon(market_drag_id,ic);draw5(ren,std::to_string(market_drag_count),mouse_x+4,mouse_y+4,1,245,238,214);if(market_drag_grade>=0)draw5(ren,quality_letter(market_drag_grade),mouse_x-22,mouse_y-22,1,250,220,120);}
            } else if(market_tab==1) {
                // ---- RECRUITMENT screen ----
                int rx=px+470,rw=pw-490,gy=py+52;
                draw5(ren,"RECRUITMENT",px+20,py+18,3,238,224,190);
                {char cb[64];std::snprintf(cb,sizeof(cb),"COINS %d",count_item(ITEM_COIN));draw5(ren,cb,px+250,py+26,2,232,200,118);}
                auto card=[&](int cy,const char*title,const char*desc,const char*sub,int cost,bool commander){
                    SDL_Rect r{rx,cy,rw,110};
                    bool hov=mouse_x>=r.x&&mouse_x<r.x+r.w&&mouse_y>=r.y&&mouse_y<r.y+r.h;
                    bool afford=count_item(ITEM_COIN)>=cost;
                    SDL_SetRenderDrawColor(ren,hov?54:34,hov?46:32,hov?38:36,245);SDL_RenderFillRect(ren,&r);
                    SDL_SetRenderDrawColor(ren,hov?214:105,hov?176:90,hov?92:62,255);SDL_RenderDrawRect(ren,&r);
                    draw5(ren,title,r.x+18,r.y+16,3,238,224,190);
                    draw5(ren,desc,r.x+18,r.y+56,2,180,172,156);
                    draw5(ren,sub,r.x+18,r.y+84,1,150,144,132);
                    char pc[48];std::snprintf(pc,sizeof(pc),"%d COIN",cost);
                    draw5(ren,pc,r.x+r.w-150,r.y+30,2,afford?232:150,afford?200:120,afford?118:100);
                    draw5(ren,"CLICK TO RECRUIT",r.x+r.w-200,r.y+64,1,afford?200:140,afford?190:128,afford?160:110);
                };
                {
                    std::vector<int> cards=recruit_cards();
                    int pitch=recruit_pitch(cards.size());
                    for(size_t ci=0;ci<cards.size();ci++){
                        int cy=gy+20+(int)ci*pitch;
                        if(cards[ci]==0)card(cy,"INFANTRYMAN","MUSKET + 100 ROUNDS","STANDARD SOLDIER",100,false);
                        else if(cards[ci]==1)card(cy,"TEAM COMMANDER","TOUGH LEADER + 100 ROUNDS","FUNNY MOUSTACHE",300,true);
                        else if(cards[ci]==2)card(cy,"SNIPER","SNIPER RIFLE + 50 ROUNDS","KILLS FROM VERY FAR AWAY",150,false);
                        else if(cards[ci]==3)card(cy,"MEDIC","MEDICINE X30 - HEALS +30%","THROWS HEALING GRENADES",125,false);
                        else if(cards[ci]==4)card(cy,"GRENADIER","POMEGRENADES X10 - BLAST 380","THROWS EXPLOSIVE GRENADES",150,false);
                    }
                }
                draw5(ren,"RECRUITED SOLDIERS APPEAR NEXT TO THE SHIP",px+30,py+ph-28,2,178,168,148);
                draw5(ren,"E/ESC CLOSE",px+pw-250,py+ph-28,2,170,160,140);
            } else {
                // ---- ARMOR shop (ship only) ----
                int ax0=px+40,ay0=py+84,aw=560,ah=154,ag=20;
                draw5(ren,"ARMOR",px+20,py+18,3,238,224,190);
                {char cb[64];std::snprintf(cb,sizeof(cb),"COINS %d",count_item(ITEM_COIN));draw5(ren,cb,px+220,py+26,2,232,200,118);}
                draw5(ren,"PROTECTS ITS PART: HALVES DAMAGE + STOPS DISMEMBERMENT   DURABILITY 5",px+40,py+56,1,178,168,148);
                for(int ai=0;ai<4;ai++){
                    int cx=ax0+(ai%2)*(aw+ag),cy=ay0+(ai/2)*(ah+ag);
                    SDL_Rect r{cx,cy,aw,ah};
                    bool hov=mouse_x>=r.x&&mouse_x<r.x+r.w&&mouse_y>=r.y&&mouse_y<r.y+r.h;
                    bool afford=count_item(ITEM_COIN)>=3000;
                    SDL_SetRenderDrawColor(ren,hov?54:34,hov?46:32,hov?38:36,245);SDL_RenderFillRect(ren,&r);
                    SDL_SetRenderDrawColor(ren,hov?214:105,hov?176:90,hov?92:62,255);SDL_RenderDrawRect(ren,&r);
                    SDL_Rect ic{cx+16,cy+22,96,96};SDL_SetRenderDrawColor(ren,22,22,26,255);SDL_RenderFillRect(ren,&ic);item_icon(armor_item_for_slot(ai),ic);
                    draw5(ren,item_name(armor_item_for_slot(ai)),cx+130,cy+22,3,238,224,190);
                    const char*desc=ai==0?"PROTECTS HEAD":(ai==1?"PROTECTS TORSO":(ai==2?"PROTECTS ARMS":"PROTECTS LEGS"));
                    draw5(ren,desc,cx+130,cy+66,2,190,182,164);
                    draw5(ren,"DURABILITY 5",cx+130,cy+94,1,170,162,144);
                    draw5(ren,"PREVENTS THAT PART BEING CUT OFF",cx+130,cy+114,1,154,148,134);
                    char pc[32];std::snprintf(pc,sizeof(pc),"3000 COIN");
                    draw5(ren,pc,cx+aw-150,cy+22,2,afford?232:150,afford?200:120,afford?118:100);
                    draw5(ren,afford?"CLICK TO BUY":"NEED COINS",cx+aw-170,cy+52,1,afford?200:150,afford?190:120,afford?160:100);
                }
                draw5(ren,"ARMOR IS ONLY AVAILABLE AT THE SHIP",px+40,py+ph-28,2,178,168,148);
                draw5(ren,"E/ESC CLOSE",px+pw-250,py+ph-28,2,170,160,140);
            }
        }
        if(market_menu){
            SDL_SetRenderDrawColor(ren,245,240,220,255);
            SDL_RenderDrawLine(ren,mouse_x,mouse_y,mouse_x+16,mouse_y+5);
            SDL_RenderDrawLine(ren,mouse_x+16,mouse_y+5,mouse_x+7,mouse_y+14);
            SDL_RenderDrawLine(ren,mouse_x+7,mouse_y+14,mouse_x,mouse_y);
            SDL_SetRenderDrawColor(ren,20,20,24,255);
            SDL_RenderDrawLine(ren,mouse_x+2,mouse_y+2,mouse_x+12,mouse_y+6);
        }
        if(npc_menu){
            SDL_SetRenderDrawColor(ren,245,240,220,255);
            SDL_RenderDrawLine(ren,mouse_x,mouse_y,mouse_x+16,mouse_y+5);
            SDL_RenderDrawLine(ren,mouse_x+16,mouse_y+5,mouse_x+7,mouse_y+14);
            SDL_RenderDrawLine(ren,mouse_x+7,mouse_y+14,mouse_x,mouse_y);
            SDL_SetRenderDrawColor(ren,20,20,24,255);
            SDL_RenderDrawLine(ren,mouse_x+2,mouse_y+2,mouse_x+12,mouse_y+6);
        }
        if(jobs_menu){
            Settlement* sm=settlements.get_mut(jobs_si);
            if(sm){
                SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
                SDL_SetRenderDrawColor(ren,8,8,12,200);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(ren,&full);
                int px=W/2-450,py=H/2-190;SDL_Rect panel{px,py,900,380};
                SDL_SetRenderDrawColor(ren,26,25,31,248);SDL_RenderFillRect(ren,&panel);
                SDL_SetRenderDrawColor(ren,170,140,84,255);SDL_RenderDrawRect(ren,&panel);
                draw5(ren,"JOBS",px+420,py+18,3,238,224,190);
                static const int JOB_IDS[9]={0,1,2,3,7,5,6,9,8};
                static const char*labels[9]={"FARMERS","LOGGERS","ARTISANS","RESEARCHERS","COURIERS","DELIVERYMEN","BREWERS","SCOUTS","COMMANDERS"};
                int total=npcs.conquered_workers(jobs_si),used=0;for(int j=0;j<10;j++)used+=sm->jobs[j];
                for(int i=0;i<9;i++){
                    int jid=JOB_IDS[i];
                    int col=i%3,row=i/3;int lx=px+24+col*292,ry=py+72+row*76;
                    draw5(ren,labels[i],lx,ry+9,2,206,184,122);
                    SDL_Rect minus{lx+174,ry,34,38},plus{lx+214,ry,34,38};
                    SDL_SetRenderDrawColor(ren,44,46,52,255);SDL_RenderFillRect(ren,&minus);SDL_RenderFillRect(ren,&plus);
                    SDL_SetRenderDrawColor(ren,140,120,76,255);SDL_RenderDrawRect(ren,&minus);SDL_RenderDrawRect(ren,&plus);
                    draw5(ren,"-",minus.x+12,minus.y+9,2,238,230,214);draw5(ren,"+",plus.x+12,plus.y+9,2,238,230,214);
                    char vb[16];std::snprintf(vb,sizeof(vb),"%d",sm->jobs[jid]);draw5(ren,vb,lx+140,ry+9,2,238,230,214);
                }
                char ub[64];std::snprintf(ub,sizeof(ub),"UNEMPLOYED: %d",std::max(0,total-used));draw5(ren,ub,px+26,py+338,2,176,168,152);
                draw5(ren,"E/ESC CLOSE",px+720,py+338,2,160,154,140);
            }
        }
        if(jobs_menu){
            SDL_SetRenderDrawColor(ren,245,240,220,255);
            SDL_RenderDrawLine(ren,mouse_x,mouse_y,mouse_x+16,mouse_y+5);
            SDL_RenderDrawLine(ren,mouse_x+16,mouse_y+5,mouse_x+7,mouse_y+14);
            SDL_RenderDrawLine(ren,mouse_x+7,mouse_y+14,mouse_x,mouse_y);
            SDL_SetRenderDrawColor(ren,20,20,24,255);
            SDL_RenderDrawLine(ren,mouse_x+2,mouse_y+2,mouse_x+12,mouse_y+6);
        }
        if(npcs.chat_active()){
            std::string msg=npcs.chat_text();
            int tw=(int)msg.size()*6*2;int bx=W/2-tw/2-16,by=H/2+150;
            SDL_Rect shadow{bx+5,by+5,tw+32,48};SDL_SetRenderDrawColor(ren,8,7,7,220);SDL_RenderFillRect(ren,&shadow);
            SDL_Rect box{bx,by,tw+32,48};SDL_SetRenderDrawColor(ren,34,30,24,245);SDL_RenderFillRect(ren,&box);
            SDL_SetRenderDrawColor(ren,210,176,98,255);SDL_RenderDrawRect(ren,&box);
            draw5(ren,msg,bx+16,by+16,2,245,238,214);
        }
        if(field_menu&&build_page==0){
            SDL_SetRenderDrawColor(ren,18,20,24,255);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(ren,&full);
            int px=W/2-380,py=H/2-170;SDL_Rect panel{px,py,760,340};
            SDL_SetRenderDrawColor(ren,28,27,34,248);SDL_RenderFillRect(ren,&panel);
            SDL_SetRenderDrawColor(ren,170,140,84,255);SDL_RenderDrawRect(ren,&panel);
            draw5(ren,"BUILD",W/2-54,py+26,4,238,224,190);
            int bw=260,bh=70,by=H/2-35;int bx1=W/2-280,bx2=W/2+20;
            for(int i=0;i<2;i++){
                int bx=i==0?bx1:bx2;const char*lab=i==0?"CONSTRUCTION":"PRODUCTION";
                bool hov=mouse_x>=bx&&mouse_x<bx+bw&&mouse_y>=by&&mouse_y<by+bh;
                SDL_Rect b{bx,by,bw,bh};SDL_SetRenderDrawColor(ren,hov?82:52,hov?74:48,hov?48:42,255);SDL_RenderFillRect(ren,&b);
                SDL_SetRenderDrawColor(ren,hov?245:176,hov?208:144,hov?120:82,255);SDL_RenderDrawRect(ren,&b);
                int tw=(int)std::string(lab).size()*6*3;draw5(ren,lab,bx+(bw-tw)/2,by+23,3,244,232,204);
            }
            draw5(ren,"B/ESC CLOSE",W/2-66,py+306,2,170,160,140);
        }
        if(field_menu&&build_page==2){
            Settlement* sm=settlements.get_mut(field_si);
            if(sm){
                SDL_SetRenderDrawColor(ren,18,20,24,255);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(ren,&full);
                float sc=field_zoom;int tile=32;
                SDL_SetRenderDrawColor(ren,58,88,58,255);SDL_Rect bg{0,0,W,H};SDL_RenderFillRect(ren,&bg);
                int tx0=(int)std::floor((field_cam_x-W/(2*sc))/tile)-1,tx1=(int)std::ceil((field_cam_x+W/(2*sc))/tile)+1;
                int ty0=(int)std::floor((field_cam_y-H/(2*sc))/tile)-1,ty1=(int)std::ceil((field_cam_y+H/(2*sc))/tile)+1;
                static const Uint8 pal[13][3]={{228,240,252},{150,174,104},{192,220,240},{128,198,82},{84,174,74},{66,144,84},{246,212,132},{232,198,92},{42,170,82},{158,158,150},{34,184,104},{196,128,222},{52,44,66}};
                for(int ty=ty0;ty<=ty1;ty++)for(int tx=tx0;tx<=tx1;tx++){
                    GroundSample gs;bp_ground_sample(tx*32+16,ty*32+16,(int)world_seed,0,0,0,&gs);
                    int sx=(int)(W*.5f+(tx*32-field_cam_x)*sc),sy=(int)(H*.5f+(ty*32-field_cam_y)*sc);
                    int sz=(int)(32*sc)+1;Uint8 rr=60,gg=70,bb=50;if(gs.biome>=0&&gs.biome<13){rr=pal[gs.biome][0];gg=pal[gs.biome][1];bb=pal[gs.biome][2];}
                    SDL_Rect r{sx,sy,sz,sz};SDL_SetRenderDrawColor(ren,rr,gg,bb,255);SDL_RenderFillRect(ren,&r);
                    SDL_SetRenderDrawColor(ren,245,245,238,90);SDL_RenderDrawRect(ren,&r);
                }
                auto draw_wall_bar=[&](float wx,float wy,int rot,Uint8 cr,Uint8 cg,Uint8 cb,bool solid){
                    int sx=(int)(W*.5f+(wx-field_cam_x)*sc),sy=(int)(H*.5f+(wy-field_cam_y)*sc);
                    int len=(int)(16*sc),th=std::max(4,(int)(6*sc));
                    SDL_Rect r=(rot==0)?SDL_Rect{sx-len,sy-th/2,len*2,th}:SDL_Rect{sx-th/2,sy-len,th,len*2};
                    if(solid){SDL_SetRenderDrawColor(ren,cr,cg,cb,255);SDL_RenderFillRect(ren,&r);}
                    else{SDL_SetRenderDrawColor(ren,cr,cg,cb,150);SDL_RenderFillRect(ren,&r);SDL_SetRenderDrawColor(ren,255,238,160,255);SDL_RenderDrawRect(ren,&r);}
                };
                SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
                // Placed blocks (settlement houses etc.) as top-down silhouettes.
                {
                    std::map<std::pair<int,int>,BlockEntry> top;
                    for(auto&b:blocks.entries()){
                        if(b.bx<tx0-3||b.bx>tx1+3||b.by<ty0-3||b.by>ty1+3)continue;
                        auto key=std::make_pair(b.bx,b.by);
                        auto it=top.find(key);
                        if(it==top.end()||b.bz>it->second.bz)top[key]=b;
                    }
                    for(auto&kv:top){
                        const BlockEntry&b=kv.second;
                        int sx=(int)(W*.5f+(b.bx*32-field_cam_x)*sc),sy=(int)(H*.5f+(b.by*32-field_cam_y)*sc);
                        int sz=std::max(2,(int)(32*sc)-2);
                        SDL_Rect r{sx+1,sy+1,sz,sz};
                        SDL_SetRenderDrawColor(ren,128,88,52,185);SDL_RenderFillRect(ren,&r);
                        SDL_SetRenderDrawColor(ren,72,48,28,220);SDL_RenderDrawRect(ren,&r);
                    }
                }
                const HousePrefab&hpf=camp_house_prefab();
                auto draw_house_ghost=[&](int atx,int aty,int rot,Uint8 cr,Uint8 cg,Uint8 cb,bool strong,bool red){
                    if(!hpf.valid)return;
                    for(int dy=0;dy<8;dy++)for(int dx=0;dx<8;dx++){
                        int rx,ry;house_rotate_cell(dx,dy,rot,rx,ry);
                        int gx=atx+rx,gy=aty+ry;
                        int sx=(int)(W*.5f+(gx*32-field_cam_x)*sc),sy=(int)(H*.5f+(gy*32-field_cam_y)*sc);
                        int sz=(int)(32*sc)+1;SDL_Rect r{sx,sy,sz,sz};
                        SDL_SetRenderDrawColor(ren,cr,cg,cb,red?95:45);SDL_RenderFillRect(ren,&r);
                        SDL_SetRenderDrawColor(ren,red?255:cr,red?100:cg,red?80:cb,strong?230:120);SDL_RenderDrawRect(ren,&r);
                    }
                    int top[12][12];for(int y=0;y<12;y++)for(int x=0;x<12;x++)top[y][x]=-1;
                    for(auto&b:hpf.blocks){
                        int ix=b.dx+2,iy=b.dy+2;
                        if(ix>=0&&ix<12&&iy>=0&&iy<12)top[iy][ix]=std::max(top[iy][ix],b.bz);
                    }
                    for(int iy=0;iy<12;iy++)for(int ix=0;ix<12;ix++)if(top[iy][ix]>=0){
                        int rx,ry;house_rotate_cell(ix-2,iy-2,rot,rx,ry);
                        int gx=atx+rx,gy=aty+ry;
                        int sx=(int)(W*.5f+(gx*32-field_cam_x)*sc),sy=(int)(H*.5f+(gy*32-field_cam_y)*sc);
                        int sz=(int)(32*sc)+1;SDL_Rect r{sx+3,sy+3,std::max(2,sz-6),std::max(2,sz-6)};
                        SDL_SetRenderDrawColor(ren,cr,cg,cb,strong?165:100);SDL_RenderFillRect(ren,&r);
                        SDL_SetRenderDrawColor(ren,cr,cg,cb,strong?235:160);SDL_RenderDrawRect(ren,&r);
                    }
                    for(auto&bed:hpf.beds){
                        int rx,ry;house_rotate_cell(bed.dx,bed.dy,rot,rx,ry);
                        int gx=atx+rx,gy=aty+ry;
                        int sx=(int)(W*.5f+(gx*32-field_cam_x)*sc),sy=(int)(H*.5f+(gy*32-field_cam_y)*sc);
                        int sz=(int)(32*sc)+1;SDL_Rect r{sx+3,sy+3,std::max(2,sz-6),std::max(2,sz-6)};
                        SDL_SetRenderDrawColor(ren,236,232,218,red?150:220);SDL_RenderFillRect(ren,&r);
                    }
                    int drx,dry;house_rotate_cell(hpf.door_dx,hpf.door_dy,rot,drx,dry);
                    int dgx=atx+drx,dgy=aty+dry;
                    int dsx=(int)(W*.5f+((dgx+.5f)*32-field_cam_x)*sc),dsy=(int)(H*.5f+((dgy+.5f)*32-field_cam_y)*sc);
                    int dsz=std::max(4,(int)(22*sc));
                    SDL_SetRenderDrawColor(ren,255,232,90,235);SDL_Rect dr{dsx-dsz/2,dsy-dsz/2,dsz,dsz};SDL_RenderFillRect(ren,&dr);
                    SDL_SetRenderDrawColor(ren,40,30,12,255);SDL_RenderDrawRect(ren,&dr);
                    int ndx,ndy;house_door_dir(rot,ndx,ndy);
                    int ex=dsx+ndx*(int)(36*sc),ey=dsy+ndy*(int)(36*sc);
                    SDL_SetRenderDrawColor(ren,255,245,130,255);
                    SDL_RenderDrawLine(ren,dsx,dsy,ex,ey);
                    if(std::abs(ndx)>0){SDL_RenderDrawLine(ren,ex,ey,ex-ndx*(int)(10*sc),ey-(int)(8*sc));SDL_RenderDrawLine(ren,ex,ey,ex-ndx*(int)(10*sc),ey+(int)(8*sc));}
                    else{SDL_RenderDrawLine(ren,ex,ey,ex-(int)(8*sc),ey-ndy*(int)(10*sc));SDL_RenderDrawLine(ren,ex,ey,ex+(int)(8*sc),ey-ndy*(int)(10*sc));}
                    draw5(ren,"DOOR",ex-12,ey-6,1,255,245,160);
                };
                for(auto&h:sm->houses){
                    if(std::hypot((h.tx+4.0f)*32.0f-sm->x,(h.ty+4.0f)*32.0f-sm->y)>sm->clear_radius+600.0f)continue;
                    draw_house_ghost(h.tx,h.ty,h.rot,h.demolish?246:170,h.demolish?72:128,h.demolish?54:78,h.demolish||false,h.demolish);
                }
                for(auto&ho:sm->house_orders){
                    draw_house_ghost(ho.tx,ho.ty,ho.rot,92,172,244,true,false);
                }
                if(house_tool){
                    int stx=(int)std::floor((field_cam_x+(mouse_x-W/2)/sc)/32),sty=(int)std::floor((field_cam_y+(mouse_y-H/2)/sc)/32);
                    int htx=stx-3,hty=sty-3;
                    int drot=house_rot_manual?house_rot:house_recommended_rot(*sm,htx,hty);
                    bool ok=house_place_valid(*sm,htx,hty,drot,blocks,chests,workbenches,settlements,(int)world_seed);
                    draw_house_ghost(htx,hty,drot,ok?104:236,ok?226:70,ok?142:58,true,!ok);
                }
                for(auto&w:workbenches.all()){
                    if(w.kind!=8)continue;
                    float wx=(w.bx+.5f)*32.0f,wy=(w.by+.5f)*32.0f;
                    if(std::hypot(wx-sm->x,wy-sm->y)>sm->clear_radius+400.0f)continue;
                    draw_wall_bar(wx,wy,w.rot,116,78,42,true);
                    if(wall_marked_for_demolish(*sm,w.bx,w.by,w.bz))
                        draw_wall_bar(wx,wy,w.rot,246,72,54,false);
                }
                for(auto&o:sm->wall_orders){
                    float wx=o.tx*32.0f+16.0f,wy=o.ty*32.0f+16.0f;
                    draw_wall_bar(wx,wy,o.rot,236,156,58,false);
                }
                for(auto &b:sm->beds){
                    int sx=(int)(W*.5f+(b.x-field_cam_x)*sc),sy=(int)(H*.5f+(b.y-field_cam_y)*sc);
                    SDL_Rect mat{sx-12,sy-7,24,14};SDL_SetRenderDrawColor(ren,116,78,46,230);SDL_RenderFillRect(ren,&mat);
                    SDL_Rect sheet{sx-9,sy-4,18,8};SDL_SetRenderDrawColor(ren,236,232,218,240);SDL_RenderFillRect(ren,&sheet);
                }
                if(wall_drag){
                    int stx=(int)std::floor((field_cam_x+(mouse_x-W/2)/sc)/32),sty=(int)std::floor((field_cam_y+(mouse_y-H/2)/sc)/32);
                    if(wall_erase){
                        int x0=std::min(stx,wall_start_tx),x1=std::max(stx,wall_start_tx);
                        int y0=std::min(sty,wall_start_ty),y1=std::max(sty,wall_start_ty);
                        SDL_Rect r{(int)(W*.5f+(x0*32-field_cam_x)*sc),(int)(H*.5f+(y0*32-field_cam_y)*sc),(int)((x1-x0+1)*32*sc),(int)((y1-y0+1)*32*sc)};
                        SDL_SetRenderDrawColor(ren,240,70,56,95);SDL_RenderFillRect(ren,&r);SDL_SetRenderDrawColor(ren,255,120,100,255);SDL_RenderDrawRect(ren,&r);
                    } else {
                        std::vector<std::pair<int,int>> cells;wall_line_cells(wall_start_tx,wall_start_ty,stx,sty,cells);
                        int rot=wall_line_rot(wall_start_tx,wall_start_ty,stx,sty);
                        for(auto&p:cells)draw_wall_bar(p.first*32.0f+16.0f,p.second*32.0f+16.0f,rot,250,226,120,false);
                    }
                }
                {int sx=(int)(W*.5f+(sm->x-field_cam_x)*sc),sy=(int)(H*.5f+(sm->y-field_cam_y)*sc);SDL_SetRenderDrawColor(ren,72,46,26,255);SDL_RenderDrawLine(ren,sx-12,sy-7,sx+12,sy+7);SDL_RenderDrawLine(ren,sx-12,sy+7,sx+12,sy-7);SDL_RenderDrawLine(ren,sx-12,sy-7,sx+12,sy-7);SDL_RenderDrawLine(ren,sx-12,sy+7,sx+12,sy+7);SDL_SetRenderDrawColor(ren,250,120,40,255);SDL_Rect flame{sx-5,sy-14,10,12};SDL_RenderFillRect(ren,&flame);}
                npcs.draw_topdown(ren,W,H,npcSheet,field_cam_x,field_cam_y,sc);
                SDL_Rect bar{0,H-104,W,104};SDL_SetRenderDrawColor(ren,20,19,17,245);SDL_RenderFillRect(ren,&bar);SDL_SetRenderDrawColor(ren,150,120,72,255);SDL_RenderDrawLine(ren,0,H-104,W,H-104);
                SDL_Rect wb{W/2-270,H-88,260,56};bool on=(wall_tool==0);
                SDL_SetRenderDrawColor(ren,on?84:44,on?74:42,on?46:36,255);SDL_RenderFillRect(ren,&wb);
                SDL_SetRenderDrawColor(ren,on?245:120,on?208:96,on?120:70,255);SDL_RenderDrawRect(ren,&wb);
                const char*lab=on?"WALL: ON":"WALL: OFF";int tw=(int)std::string(lab).size()*6*2;draw5(ren,lab,wb.x+(wb.w-tw)/2,wb.y+20,2,on?255:220,on?244:214,on?180:190);
                SDL_Rect hb{W/2+10,H-88,260,56};bool hon=house_tool;
                SDL_SetRenderDrawColor(ren,hon?84:44,hon?74:42,hon?46:36,255);SDL_RenderFillRect(ren,&hb);
                SDL_SetRenderDrawColor(ren,hon?245:120,hon?208:96,hon?120:70,255);SDL_RenderDrawRect(ren,&hb);
                const char*hlab=hon?"HOUSE: ON":"HOUSE: OFF";int htw=(int)std::string(hlab).size()*6*2;draw5(ren,hlab,hb.x+(hb.w-htw)/2,hb.y+20,2,hon?255:220,hon?244:214,hon?180:190);
                draw5(ren,"B/ESC EXIT   WASD PAN   WHEEL ZOOM   |   WALL: DRAG LINE   HOUSE: HOVER SHOWS DOOR, CLICK TO ORDER, R ROTATES   |   WALL OFF: CLICK TILE/WALL/HOUSE TO CANCEL OR MARK DEMOLITION, RIGHT DRAG SELECTS PART",28,H-116,1,210,198,174);
            }
        }
        if(field_menu&&build_page==1){
            Settlement* sm=settlements.get_mut(field_si);
            if(sm){
                SDL_SetRenderDrawColor(ren,18,20,24,255);SDL_Rect full{0,0,W,H};SDL_RenderFillRect(ren,&full);
                float sc=field_zoom;int tile=32;
                SDL_SetRenderDrawColor(ren,58,88,58,255);SDL_Rect bg{0,0,W,H};SDL_RenderFillRect(ren,&bg);
                int tx0=(int)std::floor((field_cam_x-W/(2*sc))/tile)-1,tx1=(int)std::ceil((field_cam_x+W/(2*sc))/tile)+1;
                int ty0=(int)std::floor((field_cam_y-H/(2*sc))/tile)-1,ty1=(int)std::ceil((field_cam_y+H/(2*sc))/tile)+1;
                static const Uint8 pal[13][3]={{228,240,252},{150,174,104},{192,220,240},{128,198,82},{84,174,74},{66,144,84},{246,212,132},{232,198,92},{42,170,82},{158,158,150},{34,184,104},{196,128,222},{52,44,66}};
                for(int ty=ty0;ty<=ty1;ty++)for(int tx=tx0;tx<=tx1;tx++){
                    GroundSample gs;bp_ground_sample(tx*32+16,ty*32+16,(int)world_seed,0,0,0,&gs);
                    int sx=(int)(W*.5f+(tx*32-field_cam_x)*sc),sy=(int)(H*.5f+(ty*32-field_cam_y)*sc);
                    int sz=(int)(32*sc)+1;Uint8 rr=60,gg=70,bb=50;if(gs.biome>=0&&gs.biome<13){rr=pal[gs.biome][0];gg=pal[gs.biome][1];bb=pal[gs.biome][2];}
                    SDL_Rect r{sx,sy,sz,sz};SDL_SetRenderDrawColor(ren,rr,gg,bb,255);SDL_RenderFillRect(ren,&r);
                    if(gs.biome>=0&&gs.biome<17&&atlas.layer[gs.biome]){
                        int sox=(int)((tx*37)%480),soy=(int)((ty*53)%480);SDL_Rect src{sox,soy,32,32};SDL_SetTextureAlphaMod(atlas.layer[gs.biome],80);SDL_RenderCopy(ren,atlas.layer[gs.biome],&src,&r);SDL_SetTextureAlphaMod(atlas.layer[gs.biome],255);
                    }
                    SDL_SetRenderDrawColor(ren,245,245,238,110);SDL_RenderDrawRect(ren,&r);
                }
                // fields/orchards: soil per block, one crop icon per logical field
                struct GroupBox{float x0=1e30f,y0=1e30f,x1=-1e30f,y1=-1e30f;int type=0,target=-1;};std::map<int,GroupBox> groups;
                for(auto &f:sm->fields){
                    if(!f.active)continue;
                    int sx=(int)(W*.5f+(f.tx*32-field_cam_x)*sc),sy=(int)(H*.5f+(f.ty*32-field_cam_y)*sc);int sz=(int)(32*sc)+1;SDL_Rect r{sx,sy,sz,sz};
                    if(!f.tilled)SDL_SetRenderDrawColor(ren,52,64,38,235);
                    else SDL_SetRenderDrawColor(ren,f.type==1?38:76,f.type==1?88:50,f.type==1?42:30,235);SDL_RenderFillRect(ren,&r);
                    SDL_SetRenderDrawColor(ren,180,150,90,150);SDL_RenderDrawRect(ren,&r);
                    if(field_tool==-1&&field_sel_group>=0&&f.group==field_sel_group){SDL_SetRenderDrawColor(ren,255,232,96,255);SDL_Rect hr{r.x+1,r.y+1,r.w-2,r.h-2};SDL_RenderDrawRect(ren,&hr);}
                    auto &g=groups[f.group];g.x0=std::min(g.x0,(float)f.tx);g.y0=std::min(g.y0,(float)f.ty);g.x1=std::max(g.x1,(float)f.tx);g.y1=std::max(g.y1,(float)f.ty);g.type=f.type;g.target=f.target_kind>=0?f.target_kind:f.kind;
                }
                for(auto &kv:groups){
                    auto &g=kv.second;int kind=g.target;int id=field_crop_item(kind);float gx=(g.x0+g.x1+1)*16.0f,gy=(g.y0+g.y1+1)*16.0f;int sx=(int)(W*.5f+(gx-field_cam_x)*sc),sy=(int)(H*.5f+(gy-field_cam_y)*sc);int sz=(int)(std::max(64.0f,std::min(150.0f,(g.x1-g.x0+1)*32*sc*.55f)));
                    if(g.type>=1){
                        if(orchardIcon){SDL_Rect ir{sx-sz/2,sy-sz/2,sz,sz};SDL_RenderCopy(ren,orchardIcon,nullptr,&ir);}
                        else {SDL_SetRenderDrawColor(ren,32,92,48,255);SDL_RenderDrawLine(ren,sx,sy+sz/2,sx,sy-sz/4);SDL_SetRenderDrawColor(ren,52,130,62,255);SDL_Rect c{sx-sz/4,sy-sz/2,sz/2,sz/2};SDL_RenderFillRect(ren,&c);}
                    }
                    else if(id){SDL_Texture*ic=item_icon_tex(ren,id);if(ic){SDL_Rect ir{sx-sz/2,sy-sz/2,sz,sz};SDL_RenderCopy(ren,ic,nullptr,&ir);}}
                }
                for(auto &b:sm->beds){int sx=(int)(W*.5f+(b.x-field_cam_x)*sc),sy=(int)(H*.5f+(b.y-field_cam_y)*sc);SDL_Rect mat{sx-14,sy-8,28,16};SDL_SetRenderDrawColor(ren,116,78,46,255);SDL_RenderFillRect(ren,&mat);SDL_Rect sheet{sx-11,sy-5,22,10};SDL_SetRenderDrawColor(ren,236,232,218,255);SDL_RenderFillRect(ren,&sheet);SDL_Rect pillow{sx-10,sy-4,5,8};SDL_SetRenderDrawColor(ren,252,250,246,255);SDL_RenderFillRect(ren,&pillow);SDL_SetRenderDrawColor(ren,170,88,64,255);SDL_Rect blanket{sx+1,sy-4,9,8};SDL_RenderFillRect(ren,&blanket);}
                {int sx=(int)(W*.5f+(sm->x-field_cam_x)*sc),sy=(int)(H*.5f+(sm->y-field_cam_y)*sc);SDL_SetRenderDrawColor(ren,72,46,26,255);SDL_RenderDrawLine(ren,sx-12,sy-7,sx+12,sy+7);SDL_RenderDrawLine(ren,sx-12,sy+7,sx+12,sy-7);SDL_RenderDrawLine(ren,sx-12,sy-7,sx+12,sy-7);SDL_RenderDrawLine(ren,sx-12,sy+7,sx+12,sy+7);SDL_SetRenderDrawColor(ren,250,120,40,255);SDL_Rect flame{sx-5,sy-14,10,12};SDL_RenderFillRect(ren,&flame);SDL_SetRenderDrawColor(ren,255,220,90,255);SDL_Rect inner{sx-2,sy-10,4,7};SDL_RenderFillRect(ren,&inner);}
                npcs.draw_topdown(ren,W,H,npcSheet,field_cam_x,field_cam_y,sc);
                // drag preview
                if(field_drag){int scale=(int)(32*sc);int stx=(int)std::floor((field_cam_x+(mouse_x-W/2)/sc)/32),sty=(int)std::floor((field_cam_y+(mouse_y-H/2)/sc)/32);int x0=std::min(stx,field_start_tx),x1=std::max(stx,field_start_tx);int y0=std::min(sty,field_start_ty),y1=std::max(sty,field_start_ty);SDL_Rect r{(int)(W*.5f+(x0*32-field_cam_x)*sc),(int)(H*.5f+(y0*32-field_cam_y)*sc),(int)((x1-x0+1)*32*sc),(int)((y1-y0+1)*32*sc)};SDL_SetRenderDrawColor(ren,field_erase?240:230,field_erase?90:240,field_erase?70:150,110);SDL_RenderFillRect(ren,&r);SDL_SetRenderDrawColor(ren,field_erase?255:245,field_erase?120:250,field_erase?100:180,255);SDL_RenderDrawRect(ren,&r);}
                // compact bottom-centre field/orchard toggle selector
                SDL_Rect bar{0,H-104,W,104};SDL_SetRenderDrawColor(ren,20,19,17,245);SDL_RenderFillRect(ren,&bar);SDL_SetRenderDrawColor(ren,150,120,72,255);SDL_RenderDrawLine(ren,0,H-104,W,H-104);
                for(int i=0;i<2;i++){
                    SDL_Rect b{W/2-225+i*230,H-88,220,56};
                    bool on=(field_tool==i);
                    SDL_SetRenderDrawColor(ren,on?84:44,on?74:42,on?46:36,255);SDL_RenderFillRect(ren,&b);
                    SDL_SetRenderDrawColor(ren,on?245:120,on?208:96,on?120:70,255);SDL_RenderDrawRect(ren,&b);
                    const char*lab=i==0?(on?"FIELD: ON":"FIELD: OFF"):(on?"ORCHARD: ON":"ORCHARD: OFF");
                    int tw=(int)std::string(lab).size()*6*2;draw5(ren,lab,b.x+(b.w-tw)/2,b.y+20,2,on?255:220,on?244:214,on?180:190);
                }
                draw5(ren,"B/ESC EXIT   WASD PAN   WHEEL ZOOM   RIGHT DRAG CLEAR   |   TOGGLE FIELD/ORCHARD TO BUILD   |   WITH BOTH OFF, CLICK A FIELD TO CYCLE ITS PRODUCTION",28,H-116,1,210,198,174);
            }
        }
        if(field_menu){
            SDL_SetRenderDrawColor(ren,245,240,220,255);
            SDL_RenderDrawLine(ren,mouse_x,mouse_y,mouse_x+16,mouse_y+5);
            SDL_RenderDrawLine(ren,mouse_x+16,mouse_y+5,mouse_x+7,mouse_y+14);
            SDL_RenderDrawLine(ren,mouse_x+7,mouse_y+14,mouse_x,mouse_y);
            SDL_SetRenderDrawColor(ren,20,20,24,255);
            SDL_RenderDrawLine(ren,mouse_x+2,mouse_y+2,mouse_x+12,mouse_y+6);
        }
        if(!intro_active && !game_over && !worldmap.is_open() && !inventory && !crafting && !workbench_menu && !chest_menu && !npc_menu && !jobs_menu && !field_menu && !market_menu && !paused && !research_open)
            {Uint64 mm=SDL_GetPerformanceCounter();worldmap.draw_minimap(ren,W,H,p.x,p.y,p.yaw,settlements);pmark(10,mm);}
        draw_level_fx(ren,W,H,level_fx,level_fx_life,level_fx_level);
        if((shot_mode&&shot_frame>=shot_target)||want_shot){
            want_shot=false;
            bp_capture(shot_mode?cli_out:std::string("/tmp/bp_live"));
            if(shot_mode)exit(0);
        }
        if(!game_over){char sb[40];std::snprintf(sb,sizeof(sb),"WORLD SPEED %dX  [1-5]",(int)SPEED_MULT[speed_idx]);
         draw5(ren,sb,16,16,2,speed_idx?250:228,speed_idx?224:222,speed_idx?140:208);}
        if(creative){
            draw5(ren,"CREATIVE MODE  DOUBLE-SPACE=FLY  SHIFT=DOWN  Y=SAVE CAMP  B=FIELDS",16,44,1,236,226,170);
            if(creative_fly)draw5(ren,"FLYING",16,62,2,160,232,255);
            if(creative_toast>0.0f){creative_toast-=0.016f;draw5(ren,"CAMP SAVED",W/2-90,110,4,160,255,160);}
        }
        if(game_over){
            int wmx,wmy,mx,my;SDL_GetMouseState(&wmx,&wmy);logical_point(wmx,wmy,mx,my);
            draw_game_over(ren,W,H,mx,my);
        }
        SDL_RenderPresent(ren);
        if(pui_start)pmark(13,pui_start);
        pmark(11,pframe_start);
        shot_frame++;
        if(PROF){
            pframe++;
            static double prof_last=-1.0,prof_t0=-1.0;
            double now=SDL_GetPerformanceCounter()/(double)PFREQ;
            if(prof_t0<0.0)prof_t0=now;
            if(prof_last<0.0)prof_last=now;
            if(now-prof_last>=1.0){
                double sec=now-prof_last;prof_last=now;
                int nf=pframe>0?pframe:1;
                NpcSystem::ProfileStats ns;npcs.profile_take(ns);
                HorseSystem::ProfileStats hs;horses.profile_take(hs);
                fprintf(stderr,"PROFSEC t=%.1f dt=%.2f frames=%d fps=%.1f frame_avg=%.2f frame_max=%.2f\n",now-prof_t0,sec,nf,(double)nf/sec,pacc[11]/nf,pmax[11]);
                fprintf(stderr,"  SIMSEC sum/max: player=%.2f/%.2f pig=%.2f/%.2f chest=%.2f/%.2f settle=%.2f/%.2f market=%.2f/%.2f horse=%.2f/%.2f npc=%.2f/%.2f combat=%.2f/%.2f coll=%.2f/%.2f ranged=%.2f/%.2f trees=%.2f/%.2f stones=%.2f/%.2f farms=%.2f/%.2f research=%.2f/%.2f map=%.2f/%.2f\n",
                    simacc[7],simmax[7],simacc[0],simmax[0],simacc[1],simmax[1],simacc[8],simmax[8],simacc[9],simmax[9],simacc[2],simmax[2],simacc[3],simmax[3],simacc[4],simmax[4],simacc[5],simmax[5],simacc[6],simmax[6],simacc[10],simmax[10],simacc[11],simmax[11],simacc[12],simmax[12],simacc[13],simmax[13],simacc[14],simmax[14]);
                fprintf(stderr,"  NPCSTATS updates=%d upd_sum=%.1f upd_max=%.1f loop=%.1f fb=%.1f rest=%.1f ai=%.1f move=%.1f move_calls=%d nav=%.1f paths=%d fail=%d unstick=%.1f unstick_calls=%d\n",
                    ns.updates,ns.upd_sum,ns.upd_max,ns.loop_sum,ns.fb_sum,ns.rest_sum,ns.ai_sum,ns.move_sum,ns.move_calls,ns.nav_sum,ns.paths,ns.fail,ns.unstick_sum,ns.unsticks);
                fprintf(stderr,"  HORSESTATS updates=%d upd_sum=%.1f upd_max=%.1f solid=%.1f unstick=%.1f unstick_calls=%d pair=%.1f move=%.1f move_calls=%d path=%.1f path_calls=%d\n",
                    hs.updates,hs.upd_sum,hs.upd_max,hs.solid_sum,hs.unstick_sum,hs.unsticks,hs.pair_sum,hs.move_sum,hs.move_calls,hs.path_sum,hs.path_calls);
                fprintf(stderr,"  RENDERSTATS avg/max: pre=%.2f/%.2f ground=%.2f/%.2f plants=%.2f/%.2f trees=%.2f/%.2f blocks=%.2f/%.2f wb=%.2f/%.2f chest=%.2f/%.2f settle=%.2f/%.2f farms=%.2f/%.2f sort=%.2f/%.2f draw=%.2f/%.2f mini=%.2f/%.2f ui=%.2f/%.2f scene=%zu\n",
                    pacc[12]/nf,pmax[12],pacc[0]/nf,pmax[0],pacc[1]/nf,pmax[1],pacc[2]/nf,pmax[2],pacc[3]/nf,pmax[3],pacc[4]/nf,pmax[4],pacc[5]/nf,pmax[5],pacc[6]/nf,pmax[6],pacc[7]/nf,pmax[7],pacc[8]/nf,pmax[8],pacc[9]/nf,pmax[9],pacc[10]/nf,pmax[10],pacc[13]/nf,pmax[13],pscene);
                for(int i=0;i<14;i++){pacc[i]=0;pmax[i]=0;}
                for(int i=0;i<16;i++){simacc[i]=0;simmax[i]=0;}
                for(int i=0;i<10;i++)racc[i]=0;
                pframe=0;pscene=0;
            }
        }
        if(false&&PROF){pframe++;if(pframe>=120){fprintf(stderr,"PROF frame=%.2fms [sim=%.2f ground=%.2f plants=%.2f trees=%.2f blocks=%.2f wb=%.2f chest=%.2f settle=%.2f farms=%.2f sort=%.2f draw=%.2f mini=%.2f ui=%.2f] maxframe=%.1f maxground=%.1f maxsettle=%.1f maxsort=%.1f maxdraw=%.1f maxmini=%.1f scene=%zu\n",pacc[11]/pframe,pacc[12]/pframe,pacc[0]/pframe,pacc[1]/pframe,pacc[2]/pframe,pacc[3]/pframe,pacc[4]/pframe,pacc[5]/pframe,pacc[6]/pframe,pacc[7]/pframe,pacc[8]/pframe,pacc[9]/pframe,pacc[10]/pframe,pacc[13]/pframe,pmax[11],pmax[0],pmax[6],pmax[8],pmax[9],pmax[10],pscene);for(int i=0;i<14;i++){pacc[i]=0;pmax[i]=0;}fprintf(stderr,"COUNTS trees=%zu blocks=%zu wb=%zu chest=%zu settle=%zu npc=%zu total=%zu after=%zu\n",dbg_trees,dbg_blocks-dbg_trees,dbg_wb-dbg_blocks,dbg_chest-dbg_wb,dbg_settle-dbg_chest,dbg_npc-dbg_settle,dbg_npc,dbg_after);fprintf(stderr,"SIMSTATS pigs=%.2f settle=%.2f horses=%.2f npcup=%.2f combat=%.2f coll=%.2f ranged=%.2f\n",simacc[0]/pframe,simacc[1]/pframe,simacc[2]/pframe,simacc[3]/pframe,simacc[4]/pframe,simacc[5]/pframe,simacc[6]/pframe);fprintf(stderr,"RSTATS tree=%.2f settle=%.2f farms=%.2f foliage=%.2f blocks=%.2f wb=%.2f chest=%.2f npc=%.2f legacy=%.2f\n",racc[0]/pframe,racc[1]/pframe,racc[2]/pframe,racc[3]/pframe,racc[4]/pframe,racc[5]/pframe,racc[6]/pframe,racc[8]/pframe,racc[9]/pframe);for(int i=0;i<8;i++)simacc[i]=0;for(int i=0;i<10;i++)racc[i]=0;pframe=0;pscene=0;}}
        SDL_Delay(1);
    }
    if(!restart_game){
        if(intro_active){
            ship.set_anchor(intro_final_x,intro_final_y,intro_final_angle);
            p.x=spawn_x;p.y=spawn_y;p.z=0.0f;p.vz=0.0f;
            if(settlements.player_settlement>=0&&settlements.player_settlement<settlements.count()){
                const Settlement*hs=settlements.get(settlements.player_settlement);
                if(hs)p.yaw=std::atan2(hs->y-p.y,hs->x-p.x);
            }else p.yaw=intro_travel_angle;
            npcs.land_intro_party(p.x,p.y,std::cos(p.yaw),std::sin(p.yaw));
            intro_music.stop();
            intro_active=false;
        }
        save_game(save_path(game_slot),p,hotbar,hotbar_count,inv,inv_count,hotbar_grade,inv_grade,selected,wstate,captured_count,world_clock,world_seed,blocks,workbenches,chests,farms,settlements,npcs,ship,horses,deliveries,stones,clays,markets,worldmap,armor_dur,hotbar_adur,inv_adur);
    }
    if(restart_game){
        char path[1024];ssize_t n=readlink("/proc/self/exe",path,sizeof(path)-1);
        if(n>0){
            path[n]=0;
            char seedbuf[32],slotbuf[16];
            std::snprintf(seedbuf,sizeof(seedbuf),"%u",world_seed);
            std::snprintf(slotbuf,sizeof(slotbuf),"%d",game_slot);
            SDL_DestroyRenderer(ren);SDL_DestroyWindow(win);SDL_Quit();
            // Restart straight into a fresh run of the same world/slot, no C++
            // title/respawn menu in between.
            execl(path,path,"--seed",seedbuf,"--new","--slot",slotbuf,(char*)nullptr);
        }
    }
    if(hand)SDL_DestroyTexture(hand);
    if(portrait)SDL_DestroyTexture(portrait);
    SDL_DestroyRenderer(ren);SDL_DestroyWindow(win);SDL_Quit();return 0;
}
