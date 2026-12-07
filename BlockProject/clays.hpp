#pragma once
#include <cstdint>

// Ring 4 clay biome.  The IDs are contiguous; each clump stores a 0..19
// kind index and resolves it through clay_item_for_index().
enum ClayItem {
    ITEM_TERRACOTTA=140, ITEM_RED_CLAY=141, ITEM_RUST_CLAY=142,
    ITEM_OCHRE_CLAY=143, ITEM_PEACH_CLAY=144, ITEM_CHOCOLATE_CLAY=145,
    ITEM_UMBER_CLAY=146, ITEM_BUFF_CLAY=147, ITEM_CREAM_CLAY=148,
    ITEM_KAOLIN_CLAY=149, ITEM_SAND_CLAY=150, ITEM_GREY_CLAY=151,
    ITEM_SLATE_CLAY=152, ITEM_BLUE_CLAY=153, ITEM_SAGE_CLAY=154,
    ITEM_OLIVE_CLAY=155, ITEM_LAVENDER_CLAY=156, ITEM_ROSE_CLAY=157,
    ITEM_GRAPHITE_CLAY=158, ITEM_BLACK_CLAY=159
};

inline bool is_clay_item(int id){return id>=ITEM_TERRACOTTA&&id<=ITEM_BLACK_CLAY;}
inline int clay_index_for_item(int id){return is_clay_item(id)?id-ITEM_TERRACOTTA:-1;}
inline int clay_item_for_index(int i){return (i>=0&&i<20)?ITEM_TERRACOTTA+i:0;}

struct ClayDef { uint8_t base[3], dark[3], light[3]; };
// Matte earth tones; the Blender texture generator uses these exact colours.
static const ClayDef CLAY_DEFS[20]={
    {{190,92,54},  {132,56,32},  {222,136,86}},  // terracotta
    {{166,60,44},  {108,34,28},  {204,96,70}},   // red
    {{164,84,50},  {108,48,30},  {210,126,76}},  // rust
    {{196,154,58}, {138,102,30}, {230,192,94}},  // ochre
    {{224,154,118},{166,100,72}, {244,190,154}}, // peach
    {{112,72,50},  {66,40,28},   {154,106,72}},  // chocolate
    {{92,62,44},   {52,34,24},   {130,92,64}},   // umber
    {{216,194,142},{154,132,88},{242,226,180}},  // buff
    {{230,216,186},{168,154,124},{250,242,220}}, // cream
    {{236,234,224},{174,170,158},{252,252,246}}, // kaolin
    {{208,186,142},{146,126,88},{236,218,178}},  // sand
    {{154,152,144},{96,94,88},   {194,192,182}}, // grey
    {{104,112,126},{60,66,78},   {146,154,166}}, // slate
    {{102,126,152},{58,76,100},  {146,172,196}}, // blue
    {{144,158,132},{88,104,80},  {184,198,168}}, // sage
    {{126,132,84}, {76,82,48},   {166,174,116}}, // olive
    {{176,158,194},{120,102,142},{210,194,224}}, // lavender
    {{198,150,154},{138,96,102},{230,188,190}},  // rose
    {{86,84,84},   {44,42,42},   {126,122,122}}, // graphite
    {{48,44,42},   {20,18,18},   {82,76,72}},    // black
};

inline const char* clay_item_name(int id){
    static const char* names[20]={
        "TERRACOTTA","RED CLAY","RUST CLAY","OCHRE CLAY","PEACH CLAY",
        "CHOCOLATE CLAY","UMBER CLAY","BUFF CLAY","CREAM CLAY","KAOLIN CLAY",
        "SAND CLAY","GREY CLAY","SLATE CLAY","BLUE CLAY","SAGE CLAY",
        "OLIVE CLAY","LAVENDER CLAY","ROSE CLAY","GRAPHITE CLAY","BLACK CLAY"};
    return is_clay_item(id)?names[id-ITEM_TERRACOTTA]:nullptr;
}
