#pragma once
#include <SDL2/SDL.h>
#include <vector>
#include <iosfwd>
#include "scene.hpp"
struct ChestCamera { float x,y,z,yaw,pitch; };
struct ChestStrike { bool hit=false, broken=false; int item=0; };
struct ChestEntity {
    int bx,by;
    bool want_open=false;
    float open=0.0f;
    int ids[64]{};
    int counts[64]{};
    int grades[64];
    int filter=0; // 0 = ANY; otherwise exact item id
    std::vector<int> filter_items;
};
class ChestSystem {
public:
    bool place(int bx,int by);
    bool occupied(int bx,int by) const;
    bool overlaps_player(int bx,int by,float x,float y,float z,float r,float h) const;
    void collide_player(float &x,float &y,float &z,float &vz,float r,float h) const;
    int nearest(float x,float y,float distance) const;
    void set_open(int index,bool open);
    void update(float dt);
    void collect(int W,int H,const ChestCamera&cam,float px,float py,
                 std::vector<SceneTri>&out) const;
    ChestStrike axe_hit(const ChestCamera&cam,float reach);
    void save(std::ostream&o) const;
    void load(std::istream&i);
    ChestEntity* get(int index);
    void cycle_filter(int index,int dir);
private:
    std::vector<ChestEntity> list_;
};
