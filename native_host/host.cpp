// Native SDL host.  C++ owns the ground (textured atlas + material grids);
// Python owns the object/HUD overlay and the simulation.
#include <SDL2/SDL.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include "frame_bridge.hpp"

static constexpr int ATLAS_LAYERS = 5;
static constexpr int ATLAS_SIZE = 512;

struct TreeDesc { float x, y, r, type, snow, felled; };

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
                  (size_t)ATLAS_LAYERS * ATLAS_SIZE * ATLAS_SIZE * 4;
    if ((size_t)st.st_size < need) {
        std::fprintf(stderr, "bridge too small: %zu < %zu\n", (size_t)st.st_size, need);
        return 1;
    }
    auto *ids = pixels + (size_t)hdr->width * hdr->height * 4;
    auto *far_ids = ids + near_bytes;
    auto *tree_count = reinterpret_cast<uint32_t *>(far_ids + far_bytes);
    auto *trees = reinterpret_cast<TreeDesc *>(tree_count + 1);
    auto *atlas = reinterpret_cast<uint8_t *>(trees + 256);

    SDL_Window *win = SDL_CreateWindow("SettleWest",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 720,
        SDL_WINDOW_RESIZABLE);
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32,
        SDL_TEXTUREACCESS_STREAMING, hdr->width, hdr->height);
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(tex, SDL_ScaleModeNearest);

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
        float focal = vw * 0.5f * focalConst * 2.0f;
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
            }
            if (ev.type == SDL_MOUSEBUTTONDOWN || ev.type == SDL_MOUSEBUTTONUP) {
                uint32_t bit = 1u << (ev.button.button & 7);
                if (ev.type == SDL_MOUSEBUTTONDOWN) hdr->mouse_buttons |= bit;
                else hdr->mouse_buttons &= ~bit;
            }
        }
        SDL_SetRenderDrawColor(ren, 92, 132, 172, 255);
        SDL_RenderClear(ren);
        if (hdr->far_w > 0 && hdr->far_h > 0)
            draw_grid(hdr->far_x, hdr->far_y, hdr->far_w, hdr->far_h, 256.0f, far_ids);
        if (hdr->grid_w > 0 && hdr->grid_h > 0)
            draw_grid(hdr->grid_x, hdr->grid_y, hdr->grid_w, hdr->grid_h, 32.0f, ids);
        uint32_t seq = hdr->sequence;
        if (seq != last && hdr->width && hdr->height) {
            last = seq;
            SDL_UpdateTexture(tex, nullptr, pixels, int(hdr->width) * 4);
        }
        SDL_RenderCopy(ren, tex, nullptr, nullptr);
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
    SDL_DestroyTexture(tex); SDL_DestroyRenderer(ren); SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
