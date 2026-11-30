#pragma once
#include <cstdint>
// Versioned world-space descriptor protocol.  Python sends simulation state;
// C++ builds geometry.  No screen-space data belongs in this protocol.
constexpr uint32_t SW_SCENE_VERSION = 1;
enum SceneKind : uint32_t {
    SW_TREE = 1, SW_ANIMAL = 2, SW_NPC = 3,
    SW_BUILDING = 4, SW_PLANT = 5, SW_EFFECT = 6,
};
struct SceneObjectDesc {
    uint32_t kind;
    uint32_t id;
    float x, y, z;
    float facing_x, facing_y;
    float scale;
    float phase;
    uint32_t species;   // kind-specific id / breed / building type
    uint32_t color;     // packed fallback tint
};
constexpr size_t SW_SCENE_DESC_SIZE = sizeof(SceneObjectDesc);
constexpr int SW_MAX_SCENE_DESCS = 512;
constexpr size_t SW_SCENE_BYTES = 8 + (size_t)SW_MAX_SCENE_DESCS * SW_SCENE_DESC_SIZE;
