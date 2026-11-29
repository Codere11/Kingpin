#pragma once
#include <cstdint>
#include <cstddef>

constexpr uint32_t SW_MAGIC = 0x53574652u;
constexpr int SW_MAX_W = 1920;
constexpr int SW_MAX_H = 1080;
constexpr int SW_GRID = 64;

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
};
constexpr size_t SW_HEADER = sizeof(FrameHeader);
