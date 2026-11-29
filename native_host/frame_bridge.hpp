#pragma once
#include <cstdint>
#include <cstddef>

constexpr uint32_t SW_MAGIC = 0x53574652u;
constexpr int SW_MAX_W = 1920;
constexpr int SW_MAX_H = 1080;
constexpr int SW_GRID = 64;
constexpr int SW_MAX_OBJ_TRIS = 30000;
struct ObjTri { float depth; float x0,y0,x1,y1,x2,y2; uint8_t r,g,b,a; };
constexpr int SW_SPRITE_ATLAS = 512;
constexpr int SW_MAX_SPRITES = 512;
struct SpriteCmd { float depth; float x,y,w,h,u0,v0,u1,v1; };
constexpr int SW_HUD_ATLAS = 1024;
constexpr int SW_MAX_HUD_CMDS = 4096;
struct HudCmd { int32_t type; float x,y,w,h,u0,v0,u1,v1; uint8_t r,g,b,a; };

struct FrameHeader {
    uint32_t magic, version, width, height, sequence, quit;
    uint8_t keys[512];
    int32_t mouse_x, mouse_y;
    uint32_t mouse_buttons;
    uint64_t reserved;
    float cam_x, cam_y, cam_z;
    float fwd[3], right[3], up[3];
    int32_t grid_x, grid_y, grid_w, grid_h;
    int32_t far_x, far_y, far_w, far_h;
    int32_t wheel_x, wheel_y;
    int32_t capture, mouse_dx, mouse_dy;
};
constexpr size_t SW_HEADER = sizeof(FrameHeader);
