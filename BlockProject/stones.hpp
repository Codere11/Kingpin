#pragma once
#include <cstdint>

// Ring 4 masonry stones.  IDs are contiguous so a clump can store a single
// uint8_t stone index and the item/block IDs stay in lockstep.
enum StoneItem {
    ITEM_SANDSTONE=119, ITEM_LIMESTONE=120, ITEM_TRAVERTINE=121,
    ITEM_DOLOMITE=122, ITEM_QUARTZITE=123, ITEM_LATERITE=124,
    ITEM_GRANITE=125, ITEM_BASALT=126, ITEM_SLATE=127,
    ITEM_SHALE=128, ITEM_FLINT=129, ITEM_OBSIDIAN=130,
    ITEM_SOAPSTONE=131, ITEM_SERPENTINE=132, ITEM_GNEISS=133,
    ITEM_TUFF=134, ITEM_PUMICE=135, ITEM_MARBLE=136,
    ITEM_CONGLOMERATE=137, ITEM_BRECCIA=138, ITEM_PICKAXE=139
};

inline bool is_stone_item(int id){return id>=ITEM_SANDSTONE&&id<=ITEM_BRECCIA;}
inline int stone_index_for_item(int id){return is_stone_item(id)?id-ITEM_SANDSTONE:-1;}
inline int stone_item_for_index(int i){return (i>=0&&i<20)?ITEM_SANDSTONE+i:0;}

struct StoneDef { uint8_t base[3], dark[3], light[3]; };
// Visual base colours.  The Blender texture generator uses the same values.
static const StoneDef STONE_DEFS[20]={
    {{214,190,138},{154,124,76},{242,224,178}}, // sandstone
    {{216,210,188},{158,150,124},{242,238,218}}, // limestone
    {{220,192,148},{154,124,84},{244,222,180}}, // travertine
    {{218,188,180},{158,124,120},{244,218,208}}, // dolomite
    {{204,206,200},{142,146,142},{240,242,236}}, // quartzite
    {{174,86,48},{108,44,26},{214,126,72}}, // laterite
    {{142,142,136},{82,82,78},{194,192,180}}, // granite
    {{60,62,64},{26,28,30},{92,96,98}}, // basalt
    {{92,104,116},{46,54,66},{132,146,158}}, // slate
    {{92,82,68},{44,38,30},{126,114,94}}, // shale
    {{58,66,74},{24,28,34},{92,102,110}}, // flint
    {{28,26,32},{8,7,10},{58,54,66}}, // obsidian
    {{126,138,128},{72,84,76},{166,176,164}}, // soapstone
    {{72,126,96},{30,70,50},{116,174,132}}, // serpentine
    {{186,158,152},{116,88,88},{226,206,198}}, // gneiss
    {{138,130,118},{78,72,66},{180,172,158}}, // tuff
    {{188,186,178},{126,124,118},{220,218,210}}, // pumice
    {{228,228,220},{158,162,160},{250,250,244}}, // marble
    {{146,126,108},{78,62,52},{194,174,148}}, // conglomerate
    {{164,112,92},{88,52,44},{206,152,122}}, // breccia
};

inline const char* stone_item_name(int id){
    static const char* names[20]={
        "SANDSTONE","LIMESTONE","TRAVERTINE","DOLOMITE","QUARTZITE",
        "LATERITE","GRANITE","BASALT","SLATE","SHALE","FLINT","OBSIDIAN",
        "SOAPSTONE","SERPENTINE","GNEISS","TUFF","PUMICE","MARBLE",
        "CONGLOMERATE","BRECCIA"};
    return is_stone_item(id)?names[id-ITEM_SANDSTONE]:nullptr;
}
