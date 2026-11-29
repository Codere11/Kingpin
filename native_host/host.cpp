// Native SDL host: renders the C++ block ground, then composites the Python
// object/HUD frame over it.
#include <SDL2/SDL.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include "frame_bridge.hpp"

static void color_for(uint8_t id, Uint8 &r, Uint8 &g, Uint8 &b) {
    switch (id) {
        case 2: r=196; g=172; b=112; break; // sand
        case 3: r=225; g=232; b=242; break; // snow
        case 4: r=132; g=112; b=78;  break; // dry
        case 5: r=30;  g=88;  b=146; break; // ocean
        default:r=74;  g=118; b=60;  break; // grass
    }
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
    size_t need = SW_HEADER + (size_t)hdr->width * hdr->height * 4 +
                  (size_t)hdr->grid_w * hdr->grid_h;
    if ((size_t)st.st_size < need) {
        std::fprintf(stderr, "bridge too small\n"); return 1;
    }
    auto *ids = pixels + (size_t)hdr->width * hdr->height * 4;
    SDL_Window *win = SDL_CreateWindow("SettleWest",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 720,
        SDL_WINDOW_RESIZABLE);
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32,
        SDL_TEXTUREACCESS_STREAMING, hdr->width, hdr->height);
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    uint32_t last = 0;
    bool running = true;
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
        int vw = 1280, vh = 720;
        SDL_GetRendererOutputSize(ren, &vw, &vh);
        SDL_SetRenderDrawColor(ren, 92, 132, 172, 255);
        SDL_RenderClear(ren);

        // C++ ground: flat 32-unit tiles, camera supplied by Python.
        if (hdr->grid_w > 0 && hdr->grid_h > 0) {
            const float pi = 3.14159265358979f;
            float focal = vw / (2.0f * std::tan(78.0f * pi / 360.0f));
            SDL_Vertex verts[6];
            for (int gy = 0; gy < hdr->grid_h; ++gy) {
                for (int gx = 0; gx < hdr->grid_w; ++gx) {
                    float wx = (hdr->grid_x + gx) * 32.0f;
                    float wy = (hdr->grid_y + gy) * 32.0f;
                    float z = 0.0f;
                    float cx = wx + 16.0f - hdr->cam_x;
                    float cy = wy + 16.0f - hdr->cam_y;
                    float cz = hdr->fwd[0] * cx + hdr->fwd[1] * cy +
                               hdr->fwd[2] * (z - hdr->cam_z);
                    if (cz < 20.0f) continue;
                    float sx = hdr->right[0] * cx + hdr->right[1] * cy +
                               hdr->right[2] * (z - hdr->cam_z);
                    float sy = hdr->up[0] * cx + hdr->up[1] * cy +
                               hdr->up[2] * (z - hdr->cam_z);
                    float px = vw * 0.5f + focal * sx / cz;
                    float py = vh * 0.5f - focal * sy / cz;
                    if (px < -80 || px > vw + 80 || py < -80 || py > vh + 80) continue;
                    Uint8 r, g, b; color_for(ids[gy * hdr->grid_w + gx], r, g, b);
                    SDL_Color col{r, g, b, 255};
                    float corners[4][2] = {{wx,wy},{wx+32,wy},{wx+32,wy+32},{wx,wy+32}};
                    float sp[4][2];
                    for (int i=0;i<4;i++) {
                        float dx = corners[i][0]-hdr->cam_x;
                        float dy = corners[i][1]-hdr->cam_y;
                        float cz2 = hdr->fwd[0]*dx + hdr->fwd[1]*dy - hdr->fwd[2]*hdr->cam_z;
                        if (cz2 < 20) { sp[i][0] = -10000; sp[i][1] = -10000; continue; }
                        float sxx = hdr->right[0]*dx + hdr->right[1]*dy - hdr->right[2]*hdr->cam_z;
                        float syy = hdr->up[0]*dx + hdr->up[1]*dy - hdr->up[2]*hdr->cam_z;
                        sp[i][0] = vw*0.5f + focal*sxx/cz2;
                        sp[i][1] = vh*0.5f - focal*syy/cz2;
                    }
                    int tri[6] = {0,1,2,0,2,3};
                    for (int k=0;k<6;k++) {
                        verts[k].position.x = sp[tri[k]][0];
                        verts[k].position.y = sp[tri[k]][1];
                        verts[k].color = col;
                        verts[k].tex_coord.x = 0; verts[k].tex_coord.y = 0;
                    }
                    SDL_RenderGeometry(ren, nullptr, verts, 6, nullptr, 0);
                }
            }
        }
        uint32_t seq = hdr->sequence;
        if (seq != last && hdr->width && hdr->height) {
            last = seq;
            SDL_UpdateTexture(tex, nullptr, pixels, int(hdr->width) * 4);
        }
        SDL_RenderCopy(ren, tex, nullptr, nullptr);
        SDL_RenderPresent(ren);
    }
    hdr->quit = 1;
    SDL_DestroyTexture(tex); SDL_DestroyRenderer(ren); SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
