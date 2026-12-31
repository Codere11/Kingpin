// Native SDL host.  C++ owns the ground (textured atlas + material grids);
// Python owns the object/HUD overlay and the simulation.
#include <SDL2/SDL.h>
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include "frame_bridge.hpp"
#include "scene_protocol.hpp"

static constexpr int ATLAS_LAYERS = 5;
static constexpr int ATLAS_SIZE = 512;

struct TreeDesc { float x, y, r, type, snow, felled, hit; };

// ---- native coastline / biome material generation -------------------------
struct TerrainParams { int32_t seed; float edge, anchor_y, anchor_shape; };
static TerrainParams terrain{20240501, 0.0f, 0.0f, 0.0f};

static uint32_t thash(int64_t ix, int64_t iy, int64_t seed) {
    uint64_t h = (uint64_t)ix * 374761393ULL;
    h += (uint64_t)iy * 668265263ULL;
    h += (uint64_t)seed * 1013904223ULL;
    h = (h ^ (h >> 13)) * 1274126177ULL;
    h ^= h >> 16;
    return (uint32_t)(h & 0xFFFFFFULL);
}
static float tnoise(float x, float y, int64_t seed) {
    int64_t x0 = (int64_t)std::floor(x), y0 = (int64_t)std::floor(y);
    float xf = x - x0, yf = y - y0;
    float u = xf*xf*(3-2*xf), v = yf*yf*(3-2*yf);
    float a=thash(x0,y0,seed)/16777216.0f, b=thash(x0+1,y0,seed)/16777216.0f;
    float c=thash(x0,y0+1,seed)/16777216.0f, d=thash(x0+1,y0+1,seed)/16777216.0f;
    float t=a+(b-a)*u, bo=c+(d-c)*u;
    return t+(bo-t)*v;
}
static float tfbm(float x,float y,int64_t seed,int oct) {
    float total=0, amp=1, freq=1, norm=0;
    for(int i=0;i<oct;i++){ total+=amp*tnoise(x*freq,y*freq,seed+i*131); norm+=amp; amp*=0.5f; freq*=2; }
    return total/norm;
}
static float coast_shape(float y) {
    return (tfbm(0.0f, y*0.008f, terrain.seed+77, 3) - 0.5f) * 300.0f;
}
static float coast_at(float y) {
    return terrain.edge + (coast_shape(y) - terrain.anchor_shape);
}
static uint8_t terrain_material(float wx, float wy) {
    if (wx > coast_at(wy)) return 5; // ocean
    if (wx > coast_at(wy) - 110.0f) return 2; // beach
    float t = tfbm(wx*0.0000031f, wy*0.0000031f, terrain.seed+71, 3);
    t = std::max(0.0f, std::min(1.0f, (t-0.5f)*2.15f+0.5f));
    float h = tfbm(wx*0.0000037f+1731.0f, wy*0.0000037f-921.0f,
                   terrain.seed+29, 2);
    h = std::max(0.0f, std::min(1.0f, (h-0.5f)*1.9f+0.5f));
    if (t < 0.32f) return 3; // snow
    if (t > 0.62f && h < 0.34f) return 2; // desert sand
    if (h < 0.24f) return 4; // dry
    return 1; // grass
}

int main() {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return 1;
    }
    int fd = shm_open("/settlewest_frame", O_RDWR, 0600);
    if (fd < 0) { std::fprintf(stderr, "no Python producer\n"); return 1; }
    struct stat st{}; fstat(fd, &st);
    if ((size_t)st.st_size < SW_HEADER + 4) return 1;
    auto *hdr = static_cast<FrameHeader *>(mmap(nullptr, st.st_size,
        PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0));
    if (hdr == MAP_FAILED) return 1;
    auto *pixels = reinterpret_cast<uint8_t *>(hdr + 1);
    size_t near_bytes = (size_t)hdr->grid_w * hdr->grid_h;
    size_t far_bytes = (size_t)hdr->far_w * hdr->far_h;
    size_t need = SW_HEADER + (size_t)hdr->width * hdr->height * 4 +
                  near_bytes + far_bytes + 4 + 256 * sizeof(TreeDesc) +
                  (size_t)ATLAS_LAYERS * ATLAS_SIZE * ATLAS_SIZE * 4 +
                  4 + (size_t)SW_MAX_OBJ_TRIS * sizeof(ObjTri) +
                  4 + (size_t)SW_MAX_SPRITES * sizeof(SpriteCmd) +
                  (size_t)SW_SPRITE_ATLAS * SW_SPRITE_ATLAS * 4 +
                  4 + (size_t)SW_MAX_HUD_CMDS * sizeof(HudCmd) +
                  4 + (size_t)SW_HUD_ATLAS * SW_HUD_ATLAS * 4 +
                  SW_SCENE_BYTES;
    if ((size_t)st.st_size < need) {
        std::fprintf(stderr, "bridge too small: %zu < %zu\n", (size_t)st.st_size, need);
        return 1;
    }
    auto *ids = pixels + (size_t)hdr->width * hdr->height * 4;
    auto *far_ids = ids + near_bytes;
    auto *tree_count = reinterpret_cast<uint32_t *>(far_ids + far_bytes);
    auto *trees = reinterpret_cast<TreeDesc *>(tree_count + 1);
    auto *atlas = reinterpret_cast<uint8_t *>(trees + 256);
    auto *obj_count = reinterpret_cast<uint32_t *>(
        atlas + (size_t)ATLAS_LAYERS * ATLAS_SIZE * ATLAS_SIZE * 4);
    auto *obj_tris = reinterpret_cast<ObjTri *>(obj_count + 1);
    auto *spr_count = reinterpret_cast<uint32_t *>(obj_tris + SW_MAX_OBJ_TRIS);
    auto *spr_cmds = reinterpret_cast<SpriteCmd *>(spr_count + 1);
    auto *spr_atlas = reinterpret_cast<uint8_t *>(spr_cmds + SW_MAX_SPRITES);
    auto *hud_count = reinterpret_cast<uint32_t *>(
        spr_atlas + (size_t)SW_SPRITE_ATLAS * SW_SPRITE_ATLAS * 4);
    auto *hud_cmds = reinterpret_cast<HudCmd *>(hud_count + 1);
    auto *hud_version = reinterpret_cast<uint32_t *>(hud_cmds + SW_MAX_HUD_CMDS);
    auto *hud_atlas = reinterpret_cast<uint8_t *>(hud_version + 1);
    auto *scene_hdr = reinterpret_cast<uint32_t *>(
        hud_atlas + (size_t)SW_HUD_ATLAS * SW_HUD_ATLAS * 4);
    auto *scene_descs = reinterpret_cast<SceneObjectDesc *>(scene_hdr + 2);

    if (scene_hdr[0] && scene_hdr[0] != SW_SCENE_VERSION) {
        std::fprintf(stderr, "scene protocol mismatch: %u != %u\n",
                     scene_hdr[0], SW_SCENE_VERSION);
        return 1;
    }

    int tfd = open("/dev/shm/settlewest_terrain", O_RDONLY);
    if (tfd >= 0) {
        TerrainParams tp{};
        if (read(tfd, &tp, sizeof(tp)) == (ssize_t)sizeof(tp)) terrain = tp;
        close(tfd);
    }
    // C++ owns the coast/biome material grid now.  The Python grid is only a
    // fallback while the terrain parameter file does not exist.
    if (terrain.seed != 0) {
        for (int gy=0; gy<hdr->grid_h; ++gy) for (int gx=0; gx<hdr->grid_w; ++gx) {
            float wx=(hdr->grid_x+gx+0.5f)*32.0f, wy=(hdr->grid_y+gy+0.5f)*32.0f;
            ids[(size_t)gy*hdr->grid_w+gx] = terrain_material(wx,wy);
        }
        for (int gy=0; gy<hdr->far_h; ++gy) for (int gx=0; gx<hdr->far_w; ++gx) {
            float wx=(hdr->far_x+gx+0.5f)*256.0f, wy=(hdr->far_y+gy+0.5f)*256.0f;
            far_ids[(size_t)gy*hdr->far_w+gx] = terrain_material(wx,wy);
        }
    }

    SDL_Window *win = SDL_CreateWindow("SettleWest",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 720,
        SDL_WINDOW_RESIZABLE);
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32,
        SDL_TEXTUREACCESS_STREAMING, hdr->width, hdr->height);
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(tex, SDL_ScaleModeNearest);

    SDL_Texture *obj_tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32,
        SDL_TEXTUREACCESS_STREAMING, 1280, 720);
    SDL_SetTextureBlendMode(obj_tex, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(obj_tex, SDL_ScaleModeNearest);

    SDL_Texture *hud_tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32,
        SDL_TEXTUREACCESS_STREAMING, SW_HUD_ATLAS, SW_HUD_ATLAS);
    SDL_SetTextureBlendMode(hud_tex, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(hud_tex, SDL_ScaleModeNearest);

    SDL_Texture *sprite_tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32,
        SDL_TEXTUREACCESS_STREAMING, SW_SPRITE_ATLAS, SW_SPRITE_ATLAS);
    SDL_SetTextureBlendMode(sprite_tex, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(sprite_tex, SDL_ScaleModeNearest);

    SDL_Texture *gtex[ATLAS_LAYERS]{};
    for (int i = 0; i < ATLAS_LAYERS; ++i) {
        gtex[i] = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32,
            SDL_TEXTUREACCESS_STATIC, ATLAS_SIZE, ATLAS_SIZE);
        SDL_UpdateTexture(gtex[i], nullptr,
            atlas + (size_t)i * ATLAS_SIZE * ATLAS_SIZE * 4, ATLAS_SIZE * 4);
        SDL_SetTextureScaleMode(gtex[i], SDL_ScaleModeNearest);
    }

    const float focalConst = 1.0f / std::tan(78.0f * 3.14159265358979f / 360.0f);
    auto draw_grid = [&](int gx0, int gy0, int gw, int gh, float cell,
                         const uint8_t *mats) {
        int vw = 1280, vh = 720;
        SDL_GetRendererOutputSize(ren, &vw, &vh);
        float focal = vw * 0.5f * focalConst;
        std::vector<SDL_Vertex> verts[ATLAS_LAYERS];
        for (int i = 0; i < ATLAS_LAYERS; ++i)
            verts[i].reserve((size_t)gw * gh * 6 / ATLAS_LAYERS + 64);
        for (int gy = 0; gy < gh; ++gy) {
            for (int gx = 0; gx < gw; ++gx) {
                int mi = int(mats[gy * gw + gx]) - 1;
                if (mi < 0 || mi >= ATLAS_LAYERS) mi = 0;
                float wx = (gx0 + gx) * cell;
                float wy = (gy0 + gy) * cell;
                float corners[4][2] = {{wx,wy},{wx+cell,wy},
                                       {wx+cell,wy+cell},{wx,wy+cell}};
                float sp[4][2];
                bool ok = true;
                for (int i=0;i<4;i++) {
                    float dx = corners[i][0]-hdr->cam_x;
                    float dy = corners[i][1]-hdr->cam_y;
                    float cz = hdr->fwd[0]*dx + hdr->fwd[1]*dy -
                               hdr->fwd[2]*hdr->cam_z;
                    if (cz < 20.0f) { ok = false; break; }
                    float sx = hdr->right[0]*dx + hdr->right[1]*dy -
                               hdr->right[2]*hdr->cam_z;
                    float sy = hdr->up[0]*dx + hdr->up[1]*dy -
                               hdr->up[2]*hdr->cam_z;
                    sp[i][0] = vw*0.5f + focal*sx/cz;
                    sp[i][1] = vh*0.5f - focal*sy/cz;
                }
                if (!ok) continue;
                int tile = (gx0 + gx) & 15;
                int tiley = (gy0 + gy) & 15;
                if (cell > 32.0f) { tile = 0; tiley = 0; }
                float u0 = tile / 16.0f, u1 = (tile + 1) / 16.0f;
                float v0 = tiley / 16.0f, v1 = (tiley + 1) / 16.0f;
                float uv[4][2] = {{u0,v0},{u1,v0},{u1,v1},{u0,v1}};
                int tri[6] = {0,1,2,0,2,3};
                for (int k=0;k<6;k++) {
                    SDL_Vertex v;
                    v.position.x = sp[tri[k]][0];
                    v.position.y = sp[tri[k]][1];
                    v.color = {255,255,255,255};
                    v.tex_coord.x = uv[tri[k]][0];
                    v.tex_coord.y = uv[tri[k]][1];
                    verts[mi].push_back(v);
                }
            }
        }
        for (int i=0;i<ATLAS_LAYERS;i++)
            if (!verts[i].empty())
                SDL_RenderGeometry(ren, gtex[i], verts[i].data(),
                                   (int)verts[i].size(), nullptr, 0);
    };

    uint32_t last = 0;
    bool running = true;
    bool captured = false;
    uint32_t fps_t = SDL_GetTicks(), fps_n = 0;
    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) running = false;
            if (ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_ESCAPE)
                running = false;
            if (ev.type == SDL_KEYDOWN || ev.type == SDL_KEYUP) {
                int k = ev.key.keysym.scancode;
                if (k >= 0 && k < 512) hdr->keys[k] = (ev.type == SDL_KEYDOWN);
            }
            if (ev.type == SDL_MOUSEMOTION) {
                hdr->mouse_x = ev.motion.x; hdr->mouse_y = ev.motion.y;
                if (captured) {
                    hdr->mouse_dx += ev.motion.xrel;
                    hdr->mouse_dy += ev.motion.yrel;
                }
            }
            if (ev.type == SDL_MOUSEWHEEL) {
                hdr->wheel_x = ev.wheel.x; hdr->wheel_y = ev.wheel.y;
                SDL_GetMouseState(&hdr->mouse_x, &hdr->mouse_y);
            }
            if (ev.type == SDL_MOUSEBUTTONDOWN || ev.type == SDL_MOUSEBUTTONUP) {
                uint32_t bit = 1u << ((ev.button.button - 1) & 7);
                if (ev.type == SDL_MOUSEBUTTONDOWN) hdr->mouse_buttons |= bit;
                else hdr->mouse_buttons &= ~bit;
            }
        }
        if (hdr->capture != (captured ? 1 : 0)) {
            captured = hdr->capture != 0;
            SDL_SetRelativeMouseMode(captured ? SDL_TRUE : SDL_FALSE);
            SDL_ShowCursor(captured ? SDL_DISABLE : SDL_ENABLE);
        }
        SDL_SetRenderDrawColor(ren, 92, 132, 172, 255);
        SDL_RenderClear(ren);
        if (hdr->far_w > 0 && hdr->far_h > 0)
            draw_grid(hdr->far_x, hdr->far_y, hdr->far_w, hdr->far_h, 256.0f, far_ids);
        if (hdr->grid_w > 0 && hdr->grid_h > 0)
            draw_grid(hdr->grid_x, hdr->grid_y, hdr->grid_w, hdr->grid_h, 32.0f, ids);
        uint32_t ntree = *tree_count;
        if (ntree > 256) ntree = 256;
        if (ntree) {
            int vw = 1280, vh = 720;
            SDL_GetRendererOutputSize(ren, &vw, &vh);
            float fc = 1.0f / std::tan(78.0f * 3.14159265358979f / 360.0f);
            float focal = vw * 0.5f * fc;
            std::vector<SDL_Vertex> tv;
            tv.reserve((size_t)ntree * 12);
            auto tri = [&](float ax,float ay,float az,float bx,float by,float bz,
                           float cx,float cy,float cz,Uint8 r,Uint8 g,Uint8 b) {
                float px[3], py[3];
                float xs[3]={ax,bx,cx}, ys[3]={ay,by,cy}, zs[3]={az,bz,cz};
                for (int i=0;i<3;i++) {
                    float dx=xs[i]-hdr->cam_x, dy=ys[i]-hdr->cam_y, dz=zs[i]-hdr->cam_z;
                    float cz2=hdr->fwd[0]*dx+hdr->fwd[1]*dy+hdr->fwd[2]*dz;
                    if (cz2 < 20) return;
                    float sx=hdr->right[0]*dx+hdr->right[1]*dy+hdr->right[2]*dz;
                    float sy=hdr->up[0]*dx+hdr->up[1]*dy+hdr->up[2]*dz;
                    px[i]=vw*0.5f+focal*sx/cz2;
                    py[i]=vh*0.5f-focal*sy/cz2;
                }
                for (int i=0;i<3;i++) {
                    SDL_Vertex v;
                    v.position={px[i],py[i]};
                    v.color={r,g,b,255};
                    v.tex_coord={0,0};
                    tv.push_back(v);
                }
            };
            float now_s = SDL_GetTicks() / 1000.0f;
            for (int ti=(int)ntree-1; ti>=0; --ti) {
                const TreeDesc &t = trees[ti];
                if (t.felled) continue;
                Uint8 r=74,g=118,b=60;
                if (t.snow > 0.5f) { r=225; g=232; b=242; }
                float h = t.r * 4.30f;
                float sway = 0.0f;
                if (t.hit > 0.0f) {
                    sway = std::sin(now_s * 72.0f + t.x * 0.11f) *
                           t.r * 0.14f * t.hit;
                }
                float tw = t.r * 0.12f + 0.8f;
                float ztop = h * 0.72f;
                float ax = t.x + sway, ay = t.y;
                Uint8 bark = 102, bark2 = 82, bark3 = 64;
                // eight-sided trunk with bark bands
                for (int k=0;k<8;k++) {
                    float a0 = k * 0.7853981634f, a1 = a0 + 0.7853981634f;
                    float x0=ax+std::cos(a0)*tw, y0=ay+std::sin(a0)*tw;
                    float x1=ax+std::cos(a1)*tw, y1=ay+std::sin(a1)*tw;
                    Uint8 bc = (k & 1) ? bark : bark2;
                    tri(x0,y0,0,x1,y1,0,x1,y1,ztop,bc,bc-18,bc-34);
                    tri(x0,y0,0,x1,y1,ztop,x0,y0,ztop,bc,bc-18,bc-34);
                    if (k == 0 || k == 4) {
                        tri(x0,y0,ztop*0.45f,x1,y1,ztop*0.45f,x1,y1,ztop*0.49f,bark3,bark3-12,bark3-24);
                    }
                }
                // root flares
                for (int k=0;k<4;k++) {
                    float a = k*1.5707963268f + 0.4f;
                    float rx=ax+std::cos(a)*tw*2.4f, ry=ay+std::sin(a)*tw*2.4f;
                    tri(ax,ay,0,rx,ry,0,rx,ry,tw*0.65f,bark3,bark3-14,bark3-28);
                }
                float cz=ztop;
                if (t.type > 0.5f && t.type < 1.5f) {
                    // conifer: stacked dark/light tiers
                    for (int tier=0;tier<3;tier++) {
                        float rr=t.r*(1.0f-tier*0.22f);
                        float zz=ztop+tier*t.r*0.62f;
                        Uint8 cr=(Uint8)(52+tier*8), cg=(Uint8)(92+tier*8), cb=(Uint8)(48+tier*6);
                        tri(ax,ay,zz+rr*1.4f,ax+rr,ay,zz,ax,ay+rr,zz,cr,cg,cb);
                        tri(ax,ay,zz+rr*1.4f,ax,ay+rr,zz,ax-rr,ay,zz,cr,cg,cb);
                        tri(ax,ay,zz+rr*1.4f,ax-rr,ay,zz,ax,ay-rr,zz,cr,cg,cb);
                        tri(ax,ay,zz+rr*1.4f,ax,ay-rr,zz,ax+rr,ay,zz,cr,cg,cb);
                        tri(ax,ay,zz-rr*0.2f,ax+rr,ay,zz,ax,ay+rr,zz,cr-12,cg-12,cb-10);
                        tri(ax,ay,zz-rr*0.2f,ax,ay+rr,zz,ax-rr,ay,zz,cr-12,cg-12,cb-10);
                    }
                } else {
                    float cr=t.r, ch=t.r*1.3f;
                    // four limbs
                    for (int k=0;k<4;k++) {
                        float a=k*1.5707963268f+0.35f;
                        float bx=ax+std::cos(a)*t.r*0.45f, by=ay+std::sin(a)*t.r*0.45f;
                        tri(ax,ay,ztop*0.55f,bx,by,ztop+ch*0.45f,bx,by,ztop+ch*0.60f,bark3,bark3-14,bark3-28);
                    }
                    // clustered canopy, 6 lumps
                    float offs[6][2] = {{0,0},{0.55f,0},{-0.55f,0},{0,0.55f},{0,-0.55f},{0.35f,0.35f}};
                    for (int k=0;k<6;k++) {
                        float ox=offs[k][0]*cr, oy=offs[k][1]*cr;
                        float rr=cr*(0.62f + (k%2)*0.12f);
                        float zz=ztop+ch*0.55f + (k%3)*cr*0.12f;
                        Uint8 gr=(Uint8)(58+(k%3)*10), gg=(Uint8)(104+(k%3)*9), gb=(Uint8)(48+(k%2)*8);
                        tri(ax+ox,ay+oy,zz+rr,ax+ox+rr,ay+oy,zz,ax+ox,ay+oy+rr,zz,gr,gg,gb);
                        tri(ax+ox,ay+oy,zz+rr,ax+ox,ay+oy+rr,zz,ax+ox-rr,ay+oy,zz,gr,gg,gb);
                        tri(ax+ox,ay+oy,zz+rr,ax+ox-rr,ay+oy,zz,ax+ox,ay+oy-rr,zz,gr,gg,gb);
                        tri(ax+ox,ay+oy,zz+rr,ax+ox,ay+oy-rr,zz,ax+ox+rr,ay+oy,zz,gr,gg,gb);
                        if (t.snow > 0.5f) {
                            tri(ax+ox,ay+oy,zz+rr,ax+ox+rr*0.7f,ay+oy,zz+rr*0.25f,ax+ox,ay+oy-rr*0.7f,zz+rr*0.2f,225,232,242);
                        }
                    }
                }
            }
            if (!tv.empty()) SDL_RenderGeometry(ren,nullptr,tv.data(),(int)tv.size(),nullptr,0);
        }
        int vw = 1280, vh = 720;
        SDL_GetRendererOutputSize(ren, &vw, &vh);
        uint32_t ntri = *obj_count;
        if (ntri > SW_MAX_OBJ_TRIS) ntri = SW_MAX_OBJ_TRIS;
        uint32_t nsp = *spr_count;
        if (nsp > SW_MAX_SPRITES) nsp = SW_MAX_SPRITES;
        // Depth-buffered object overlay.  Painter ordering alone let sprites
        // bleed through nearer tree faces when their depths tied or overlapped.
        static std::vector<uint8_t> objpx(1280 * 720 * 4);
        static std::vector<float> zbuf(1280 * 720);
        std::fill(objpx.begin(), objpx.end(), 0);
        std::fill(zbuf.begin(), zbuf.end(), 1.0e30f);
        if (nsp) SDL_UpdateTexture(sprite_tex, nullptr, spr_atlas, SW_SPRITE_ATLAS * 4);
        auto tri_raster = [&](float ax,float ay,float bx,float by,float cx,float cy,
                              float depth,Uint8 r,Uint8 g,Uint8 b,
                              const float *uvs=nullptr) {
            int minx=std::max(0,(int)std::floor(std::min(ax,std::min(bx,cx))));
            int maxx=std::min(vw-1,(int)std::ceil(std::max(ax,std::max(bx,cx))));
            int miny=std::max(0,(int)std::floor(std::min(ay,std::min(by,cy))));
            int maxy=std::min(vh-1,(int)std::ceil(std::max(ay,std::max(by,cy))));
            float area=(bx-ax)*(cy-ay)-(by-ay)*(cx-ax);
            if (std::fabs(area)<0.0001f) return;
            // Triangles arrive in both windings.  Flip the barycentric sign
            // for clockwise triangles; otherwise exactly half of every quad
            // (and many tree faces) is discarded as "outside".
            float sign = area < 0.0f ? -1.0f : 1.0f;
            for (int y=miny;y<=maxy;y++) for (int x=minx;x<=maxx;x++) {
                float px=x+0.5f, py=y+0.5f;
                float w0=sign*((bx-px)*(cy-py)-(by-py)*(cx-px))/area;
                float w1=sign*((cx-px)*(ay-py)-(cy-py)*(ax-px))/area;
                float w2=1.0f-w0-w1;
                if (w0 < -0.0001f || w1 < -0.0001f || w2 < -0.0001f) continue;
                size_t oi=(size_t)y*vw+x;
                if (depth >= zbuf[oi]) continue;
                if (uvs) {
                    float u=w0*uvs[0]+w1*uvs[2]+w2*uvs[4];
                    float v=w0*uvs[1]+w1*uvs[3]+w2*uvs[5];
                    int tx=std::max(0,std::min(SW_SPRITE_ATLAS-1,(int)(u*SW_SPRITE_ATLAS)));
                    int ty=std::max(0,std::min(SW_SPRITE_ATLAS-1,(int)(v*SW_SPRITE_ATLAS)));
                    const uint8_t *sp=spr_atlas+((size_t)ty*SW_SPRITE_ATLAS+tx)*4;
                    if (sp[3] < 8) continue;
                    uint8_t *dp=&objpx[oi*4];
                    float sa=sp[3]/255.0f;
                    dp[0]=(uint8_t)(sp[0]*sa + dp[0]*(1-sa));
                    dp[1]=(uint8_t)(sp[1]*sa + dp[1]*(1-sa));
                    dp[2]=(uint8_t)(sp[2]*sa + dp[2]*(1-sa));
                    dp[3]=255;
                } else {
                    uint8_t *dp=&objpx[oi*4];
                    dp[0]=r; dp[1]=g; dp[2]=b; dp[3]=255;
                }
                zbuf[oi]=depth;
            }
        };
        for (uint32_t i=0;i<ntri;i++) {
            const ObjTri &t=obj_tris[i];
            tri_raster(t.x0*vw/280.0f,t.y0*vh/158.0f,
                       t.x1*vw/280.0f,t.y1*vh/158.0f,
                       t.x2*vw/280.0f,t.y2*vh/158.0f,
                       t.depth,t.r,t.g,t.b);
        }
        for (uint32_t i=0;i<nsp;i++) {
            const SpriteCmd &c=spr_cmds[i];
            float x0=c.x*vw/280.0f, y0=c.y*vh/158.0f;
            float x1=(c.x+c.w)*vw/280.0f, y1=(c.y+c.h)*vh/158.0f;
            float uv0[6]={c.u0,c.v0,c.u1,c.v0,c.u1,c.v1};
            float uv1[6]={c.u0,c.v0,c.u1,c.v1,c.u0,c.v1};
            tri_raster(x0,y0,x1,y0,x1,y1,c.depth,0,0,0,uv0);
            tri_raster(x0,y0,x1,y1,x0,y1,c.depth,0,0,0,uv1);
        }
        SDL_UpdateTexture(obj_tex,nullptr,objpx.data(),vw*4);
        SDL_RenderCopy(ren,obj_tex,nullptr,nullptr);
        uint32_t seq = hdr->sequence;
        if (seq != last && hdr->width && hdr->height) {
            last = seq;
            SDL_UpdateTexture(tex, nullptr, pixels, int(hdr->width) * 4);
        }
        SDL_RenderCopy(ren, tex, nullptr, nullptr);
        static uint32_t hud_uploaded = 0xFFFFFFFFu;
        if (*hud_version != hud_uploaded) {
            SDL_UpdateTexture(hud_tex, nullptr, hud_atlas, SW_HUD_ATLAS * 4);
            hud_uploaded = *hud_version;
        }
        uint32_t nhud = *hud_count;
        if (nhud > SW_MAX_HUD_CMDS) nhud = SW_MAX_HUD_CMDS;
        SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
        for (uint32_t i=0;i<nhud;i++) {
            const HudCmd &c = hud_cmds[i];
            if (c.type == 0) {
                SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, c.a);
                SDL_Rect rr{int(c.x * vw / 1280.0f), int(c.y * vh / 720.0f),
                            int(c.w * vw / 1280.0f + 0.5f),
                            int(c.h * vh / 720.0f + 0.5f)};
                SDL_RenderFillRect(ren, &rr);
            } else if (c.type == 1) {
                float x0 = c.x * vw / 1280.0f, y0 = c.y * vh / 720.0f;
                float x1 = (c.x + c.w) * vw / 1280.0f;
                float y1 = (c.y + c.h) * vh / 720.0f;
                float xs[4] = {x0,x1,x1,x0}, ys[4] = {y0,y0,y1,y1};
                float us[4] = {c.u0,c.u1,c.u1,c.u0};
                float vs[4] = {c.v0,c.v0,c.v1,c.v1};
                SDL_Vertex vv[6];
                int tri[6] = {0,1,2,0,2,3};
                for (int k=0;k<6;k++) {
                    vv[k].position = {xs[tri[k]], ys[tri[k]]};
                    vv[k].color = {c.r,c.g,c.b,c.a};
                    vv[k].tex_coord = {us[tri[k]], vs[tri[k]]};
                }
                SDL_RenderGeometry(ren, hud_tex, vv, 6, nullptr, 0);
            }
        }
        SDL_RenderPresent(ren);
        ++fps_n;
        if (SDL_GetTicks() - fps_t >= 2000) {
            if (getenv("SW_DEBUG_FPS"))
                std::fprintf(stderr, "HOSTFPS %.1f\n",
                             fps_n * 1000.0 / (SDL_GetTicks() - fps_t));
            fps_t = SDL_GetTicks(); fps_n = 0;
        }
    }
    hdr->quit = 1;
    for (auto *t : gtex) SDL_DestroyTexture(t);
    SDL_DestroyTexture(sprite_tex);
    SDL_DestroyTexture(hud_tex);
    SDL_DestroyTexture(tex); SDL_DestroyRenderer(ren); SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
