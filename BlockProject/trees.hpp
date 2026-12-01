#pragma once
#include <SDL2/SDL.h>
#include <cstdint>
#include <vector>

struct TreeCamera { float x,y,z,yaw,pitch; };

class TreeSystem {
public:
    explicit TreeSystem(int seed=20240501);
    void draw(SDL_Renderer *r, int W, int H, const TreeCamera &cam,
              float px, float py, float radius=1800.0f);
private:
    int seed_;
    void addTree(std::vector<float> &verts, std::vector<uint8_t> &cols,
                 float x, float y, uint8_t species, uint8_t variant,
                 float r, bool snowy) const;
    void addBox(std::vector<float> &verts, std::vector<uint8_t> &cols,
                float x,float y,float z,float w,float h,float d,
                uint8_t cr,uint8_t cg,uint8_t cb) const;
};
