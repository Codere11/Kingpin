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


struct TreeDesc { float x, y, r, type, snow, felled; };

static void tree_tri(SDL_Renderer *ren, const FrameHeader *h, int vw, int vh,
                     float ax,float ay,float az,float bx,float by,float bz,
                     float cx,float cy,float cz, Uint8 r,Uint8 g,Uint8 b) {
    float focal = vw / (2.0f * std::tan(78.0f * 3.14159265f / 360.0f));
    auto pr = [&](float x,float y,float z,float &sx,float &sy)->bool {
        float dx=x-h->cam_x, dy=y-h->cam_y, dz=z-h->cam_z;
        float cz2=h->fwd[0]*dx+h->fwd[1]*dy+h->fwd[2]*dz;
        if (cz2 < 20.0f) return false;
        float xx=h->right[0]*dx+h->right[1]*dy+h->right[2]*dz;
        float yy=h->up[0]*dx+h->up[1]*dy+h->up[2]*dz;
        sx=vw*0.5f+focal*xx/cz2; sy=vh*0.5f-focal*yy/cz2; return true;
    };
    float x0,y0,x1,y1,x2,y2;
    if (!pr(ax,ay,az,x0,y0)||!pr(bx,by,bz,x1,y1)||!pr(cx,cy,cz,x2,y2)) return;
    SDL_Vertex v[3];
    v[0].position={x0,y0}; v[1].position={x1,y1}; v[2].position={x2,y2};
    for (int i=0;i<3;i++){v[i].color={r,g,b,255};v[i].tex_coord={0,0};}
    SDL_RenderGeometry(ren,nullptr,v,3,nullptr,0);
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
                  (size_t)hdr->grid_w * hdr->grid_h * 3 +
                  (size_t)hdr->far_w * hdr->far_h * 3;
    if ((size_t)st.st_size < need) {
        std::fprintf(stderr, "bridge too small\n"); return 1;
    }
    auto *ids = pixels + (size_t)hdr->width * hdr->height * 4;
    auto *far_ids = ids + (size_t)hdr->grid_w * hdr->grid_h * 3;
    auto *tree_count = reinterpret_cast<uint32_t *>(far_ids + (size_t)hdr->far_w * hdr->far_h * 3);
    auto *trees = reinterpret_cast<TreeDesc *>(tree_count + 1);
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

        // Coarse far ground first: 256-unit cells covering the horizon.
        if (hdr->far_w > 0 && hdr->far_h > 0) {
            const float pi = 3.14159265358979f;
            float focal = vw / (2.0f * std::tan(78.0f * pi / 360.0f));
            SDL_Vertex verts[6];
            for (int gy = 0; gy < hdr->far_h; ++gy) {
                for (int gx = 0; gx < hdr->far_w; ++gx) {
                    float wx = (hdr->far_x + gx) * 256.0f;
                    float wy = (hdr->far_y + gy) * 256.0f;
                    size_t co = (size_t)(gy * hdr->far_w + gx) * 3;
                    SDL_Color col{far_ids[co], far_ids[co+1], far_ids[co+2], 255};
                    float corners[4][2] = {{wx,wy},{wx+256,wy},{wx+256,wy+256},{wx,wy+256}};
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
                    size_t co = (size_t)(gy * hdr->grid_w + gx) * 3;
                    SDL_Color col{ids[co], ids[co+1], ids[co+2], 255};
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
        uint32_t ntree = *tree_count;
        if (ntree > 256) ntree = 256;
        for (uint32_t ti=0; ti<ntree; ++ti) {
            const TreeDesc &t = trees[ti];
            if (t.felled) continue;
            float hgt = t.r * 2.15f;
            Uint8 r=74,g=118,b=60;
            if (t.type > 1.5f) { r=70; g=105; b=55; }
            if (t.snow > 0.5f) { r=225; g=232; b=242; }
            // trunk: a tapered box
            float tw=t.r*0.10f+1.0f;
            tree_tri(ren,hdr,vw,vh,t.x-tw,t.y,0,t.x+tw,t.y,hgt*0.72f,t.x,t.y,hgt*0.72f,105,76,48);
            tree_tri(ren,hdr,vw,vh,t.x,t.y,hgt*0.72f,t.x+tw,t.y,0,t.x-tw,t.y,0,105,76,48);
            // simple canopy octahedron
            float cz=hgt*0.72f;
            tree_tri(ren,hdr,vw,vh,t.x,t.y,cz+t.r,t.x+t.r,t.y,cz,t.x,t.y+t.r,cz,r,g,b);
            tree_tri(ren,hdr,vw,vh,t.x,t.y,cz+t.r,t.x,t.y+t.r,cz,t.x-t.r,t.y,cz,r,g,b);
            tree_tri(ren,hdr,vw,vh,t.x,t.y,cz+t.r,t.x-t.r,t.y,cz,t.x,t.y-t.r,cz,r,g,b);
            tree_tri(ren,hdr,vw,vh,t.x,t.y,cz+t.r,t.x,t.y-t.r,cz,t.x+t.r,t.y,cz,r,g,b);
            tree_tri(ren,hdr,vw,vh,t.x,t.y,cz-t.r,t.x+t.r,t.y,cz,t.x,t.y+t.r,cz,(Uint8)(r*0.7),(Uint8)(g*0.7),(Uint8)(b*0.7));
            tree_tri(ren,hdr,vw,vh,t.x,t.y,cz-t.r,t.x,t.y+t.r,cz,t.x-t.r,t.y,cz,(Uint8)(r*0.7),(Uint8)(g*0.7),(Uint8)(b*0.7));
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
