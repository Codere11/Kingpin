#pragma once
#include <SDL2/SDL.h>
#include <cstdint>
#include <unordered_map>
#include <vector>
#include <functional>
#include "scene.hpp"
#include "stones.hpp"

struct TreeCamera { float x,y,z,yaw,pitch; };
class GlScene;
struct TreeSpec { float x,y,r; uint8_t species, variant; bool snowy; uint8_t biome; };
struct TreeHitResult {
    bool hit=false, felled=false;
    int drop_id=0, drop_amount=0;
    int extra_id=0, extra_amount=0, extra_grade=-1;
};
// item ids used only by the native placeholder inventory
enum { ITEM_AXE=1, ITEM_WOOD=2, ITEM_IRONWOOD=3,
       ITEM_TROPICAL_WOOD=4, ITEM_BANANAS=5, ITEM_COCOA=6,
       ITEM_TOBACCO=7, ITEM_BREAD=8, ITEM_SEED_BAG=9,
       ITEM_BERRY_SEED=10, ITEM_MUSHROOM_SPORE=11, ITEM_CACTUS_SEED=12,
       ITEM_AGAVE_SEED=13, ITEM_COTTON=14, ITEM_COTTON_SEED=15,
       ITEM_CHILI=16, ITEM_CHILI_SEED=17, ITEM_HARDBERRIES=18,
       ITEM_HARDBERRY_SEED=19, ITEM_PIPELEAF=20, ITEM_PIPELEAF_SEED=21,
       ITEM_BANANA_SEED=22, ITEM_COCOA_SEED=23, ITEM_HONEYFLOWER_SEED=24,
       ITEM_HIGHFLOWER=25, ITEM_HIGHFLOWER_SEED=26, ITEM_HONEYCOMB=27,
       ITEM_RAW_HONEY=28, ITEM_BERRIES=29, ITEM_CACTUS_FRUIT=30,
       ITEM_RED_MUSHROOM=31, ITEM_AGAVE=32, ITEM_WHEAT_SEED=33,
       ITEM_ROSE=34, ITEM_TULIP=35, ITEM_VIOLET=36, ITEM_DAISY=37,
       ITEM_POPPY=38, ITEM_WORKBENCH=39, ITEM_WHEAT=40,
       ITEM_CAMPFIRE=41, ITEM_ARTISAN_TABLE=42, ITEM_BREWER_TABLE=43,
       ITEM_CHEST=44, ITEM_SHOVEL=45, ITEM_BEDROLL=46,
       ITEM_MUSKET=47, ITEM_DOUBLE_SHOT=48, ITEM_RIFLE=49, ITEM_BOW=50,
       ITEM_ARROW=51, ITEM_AMMO=52, ITEM_JOBS_POST=53,
       ITEM_CIGAR=54, ITEM_DRIED_MUSHROOM=55, ITEM_CRUSHED_PIPELEAF=56,
       ITEM_CHOCOLATE=57, ITEM_HIGHFLOWER_JOINT=58,
       ITEM_BEER=59, ITEM_LIQUEUR=60, ITEM_MEZCAL=61, ITEM_STEELKA=62,
       ITEM_BANANA_LIQUEUR=63, ITEM_MEAD=64, ITEM_COIN=65,
       ITEM_HITCHING_POST=66, ITEM_SCOUT_REPORT=160, ITEM_SNIPER_RIFLE=161, ITEM_MEDICINE=162,
       ITEM_WALL=163, ITEM_BED=164,
       ITEM_HELMET=165, ITEM_CHESTPLATE=166, ITEM_GAUNTLETS=167, ITEM_LEGGINGS=168,
       ITEM_PIGEON_COOP=83,
       ITEM_BLACKBERRY=84, ITEM_BLACK_RESIN=85, ITEM_BLACKWOOD=86,
       ITEM_BLACKBERRY_SEED=87, ITEM_BLACK_RESIN_SEED=88,
       ITEM_BOOM_BERRY=89, ITEM_POMEGRENADE=90, ITEM_REDWOOD=91,
       ITEM_BOOM_BERRY_SEED=92, ITEM_POMEGRENADE_SEED=93,
       ITEM_BLACK_DUST=94, ITEM_BOOM_DUST=95, ITEM_GUNPOWDER=96,
       ITEM_BLACKBERRY_LIQUEUR=97, ITEM_BOOM_LIQUEUR=98,
       ITEM_BLOSSOMWOOD=99, ITEM_LILACWOOD=100, ITEM_GOLDENWOOD=101, ITEM_TEALWOOD=102,
       ITEM_MEADOWWOOD=103, ITEM_EVERGREENWOOD=104, ITEM_AMBERWOOD=105, ITEM_SUNWOOD=106,
       ITEM_SKYWOOD=107, ITEM_NIGHTWOOD=108, ITEM_DARK_OAK=109, ITEM_DARK_REDWOOD=110,
       ITEM_LIGHT_BIRCH=111, ITEM_APRICOTWOOD=112, ITEM_COPPERWOOD=113, ITEM_WISTERIAWOOD=114,
       ITEM_ROSEWOOD=115, ITEM_IVORYWOOD=116, ITEM_WALNUT=117, ITEM_CORALWOOD=118,
       ITEM_CHILI_BEER=67, ITEM_CHILI_MEZCAL=68, ITEM_STEEL_ALE=69,
       ITEM_STEELWORM=70, ITEM_BANANALE=71, ITEM_BRAGGOT=72,
       ITEM_CHOCOLATE_STOUT=73, ITEM_BANANA_BREAD=74, ITEM_HONEY_TOAST=75,
       ITEM_BERRY_TART=76, ITEM_MEAT_PIE=77, ITEM_CHILI_CHOCOLATE=78,
       ITEM_HONEY_CIGAR=79, ITEM_HIGHFLOWER_TEA=80, ITEM_MELOMEL=81,
       ITEM_CACTUS_MEAD=82 };

inline bool is_wood_item(int id){
    return id==ITEM_WOOD||id==ITEM_IRONWOOD||id==ITEM_TROPICAL_WOOD||
           id==ITEM_BLACKWOOD||id==ITEM_REDWOOD||
           (id>=ITEM_BLOSSOMWOOD&&id<=ITEM_CORALWOOD);
}
inline int wood_item_for_species(int species){
    return (species>=12&&species<=31)?ITEM_BLOSSOMWOOD+(species-12):0;
}
inline const char* wood_item_name(int id){
    static const char* names[20]={
        "BLOSSOMWOOD","LILACWOOD","GOLDENWOOD","TEALWOOD",
        "MEADOWWOOD","EVERGREENWOOD","AMBERWOOD","SUNWOOD",
        "SKYWOOD","NIGHTWOOD","DARK OAK","DARK REDWOOD",
        "LIGHT BIRCH","APRICOTWOOD","COPPERWOOD","WISTERIAWOOD",
        "ROSEWOOD","IVORYWOOD","WALNUT","CORALWOOD"};
    return (id>=ITEM_BLOSSOMWOOD&&id<=ITEM_CORALWOOD)?names[id-ITEM_BLOSSOMWOOD]:nullptr;
}

class TreeSystem {
public:
    explicit TreeSystem(int seed=741852963);
    void draw(SDL_Renderer *r, int W, int H, const TreeCamera &cam,
              float px, float py, float now, float radius=760.0f);
    void collect(int W,int H,const TreeCamera &cam,float px,float py,float now,
                 float radius,std::vector<SceneTri>&out);
    void collect_far(int W,int H,const TreeCamera &cam,float px,float py,float now,
                     float near_radius,float far_radius,std::vector<SceneTri>&out);
    void collect_gl(GlScene&gl,const TreeCamera&cam,float px,float py,float now,float radius);
    void append_orchard_gl(GlScene&gl,float x,float y,float r,uint8_t species,uint8_t variant,bool snowy) const;
    void append_tree(int W,int H,const TreeCamera&cam,float x,float y,float r,
                     uint8_t species,uint8_t variant,bool snowy,std::vector<SceneTri>&out,uint8_t biome=4) const;
    TreeHitResult hit(const TreeCamera &cam, float px, float py, float now);
    void cycleNearest(float px, float py);
    bool collide(float &px, float &py, float radius) const;
    bool remove_stump_at(float wx, float wy);
    std::vector<TreeSpec> perch_trees(float x,float y,float radius,int max_count) const;
    float canopy_top(const TreeSpec&t) const;
    void update(float now);
    void set_blocked(std::function<bool(float,float)> f){ blocked_=std::move(f); }
private:
    struct State { int strikes=0; float hit_until=0.0f; float felled_at=0.0f; bool felled=false; bool stump_removed=false; int species_override=-1; uint8_t variant_override=0; };
    // Cached tree lists per 8x8-cell chunk (1024 units), so the far pass can
    // walk every tree in view instead of rescanning the grid cell by cell.
    struct TreeCell { TreeSpec spec; int gx,gy; };
    const std::vector<TreeCell>& chunk_specs(int ccx,int ccy) const;
    mutable std::unordered_map<uint64_t,std::vector<TreeCell>> chunk_cache_;
    int seed_;
    std::function<bool(float,float)> blocked_;
    std::unordered_map<uint64_t,State> state_;
    bool makeTree(int gx,int gy,TreeSpec&out) const;
    uint64_t key(int gx,int gy) const { return ((uint64_t)(uint32_t)gx<<32)|(uint32_t)gy; }
public:
    void addTree(std::vector<float> &verts, std::vector<uint8_t> &cols,
                 float x,float y,uint8_t species,uint8_t variant,
                 float r,bool snowy,bool felled,float shake,uint8_t biome=4) const;
    void addQuad(std::vector<float> &verts, std::vector<uint8_t> &cols,
                 float ax,float ay,float az,float bx,float by,float bz,
                 float cx,float cy,float cz,float dx,float dy,float dz,
                 uint8_t r,uint8_t g,uint8_t b) const;
    void addBox(std::vector<float> &verts, std::vector<uint8_t> &cols,
                float x,float y,float z,float w,float h,float d,
                uint8_t cr,uint8_t cg,uint8_t cb) const;
};
