#pragma once
#include "plants_assets.hpp"
#include <cstdint>
#include <cmath>
#include <unordered_set>
#include <vector>
// Bits: +X,-X,+Y,-Y,+Z,-Z.  A voxel face between two cubes of the same plant
// is internal and never needs to be sent to the renderer.  Building this once
// roughly halves crop geometry without changing the model silhouette.
inline const uint8_t* plant_face_masks(){
    static std::vector<uint8_t> masks;
    if(!masks.empty())return masks.data();
    masks.assign(PLANT_VOXEL_COUNT,0x3F);
    std::unordered_set<uint64_t> have;
    auto key=[&](int kind,int x,int y,int z)->uint64_t{
        return ((uint64_t)(uint32_t)kind<<56)^((uint64_t)(uint32_t)(x+32768)<<40)
             ^((uint64_t)(uint32_t)(y+32768)<<24)^(uint64_t)(uint32_t)(z+32768);
    };
    for(int i=0;i<PLANT_VOXEL_COUNT;i++){
        const auto&v=PLANT_VOXELS[i];
        have.insert(key(v.kind,(int)std::llround(v.x),(int)std::llround(v.y),(int)std::llround(v.z)));
    }
    for(int i=0;i<PLANT_VOXEL_COUNT;i++){
        const auto&v=PLANT_VOXELS[i];int kind=v.kind,x=(int)std::llround(v.x),y=(int)std::llround(v.y),z=(int)std::llround(v.z);
        if(have.count(key(kind,x+1,y,z)))masks[i]&=~(1u<<0);
        if(have.count(key(kind,x-1,y,z)))masks[i]&=~(1u<<1);
        if(have.count(key(kind,x,y+1,z)))masks[i]&=~(1u<<2);
        if(have.count(key(kind,x,y-1,z)))masks[i]&=~(1u<<3);
        if(have.count(key(kind,x,y,z+1)))masks[i]&=~(1u<<4);
        if(have.count(key(kind,x,y,z-1)))masks[i]&=~(1u<<5);
    }
    return masks.data();
}
