#pragma once
#include <cstdint>
#include <cstddef>

// Fixed shared-memory contract for the native presentation bridge.
// Python writes pixels; C++ presents them and writes input state back.
constexpr uint32_t SW_MAGIC = 0x53574652u; // SWFR
constexpr int SW_MAX_W = 1920;
constexpr int SW_MAX_H = 1080;
constexpr size_t SW_PIXELS = (size_t)SW_MAX_W * SW_MAX_H * 4;

struct FrameHeader {
    uint32_t magic;
    uint32_t version;
    uint32_t width;
    uint32_t height;
    uint32_t sequence;
    uint32_t quit;
    uint8_t  keys[512];
    int32_t  mouse_x;
    int32_t  mouse_y;
    uint32_t mouse_buttons;
    uint64_t reserved;
    // followed immediately by RGBA pixels, width*height*4
};
constexpr size_t SW_HEADER = sizeof(FrameHeader);
