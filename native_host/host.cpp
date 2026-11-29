// Step 1: native SDL host that presents a shared-memory RGBA frame and
// returns input state.  Rendering remains in Python for this step.
#include <SDL2/SDL.h>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include "frame_bridge.hpp"

int main() {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    int fd = shm_open("/settlewest_frame", O_RDWR, 0600);
    if (fd < 0) { std::fprintf(stderr, "shm_open: no Python producer\n"); return 1; }
    struct stat st{};
    fstat(fd, &st);
    if ((size_t)st.st_size < SW_HEADER + 4) {
        std::fprintf(stderr, "bridge too small\n"); return 1;
    }
    auto *hdr = static_cast<FrameHeader *>(mmap(nullptr, st.st_size,
                                                PROT_READ | PROT_WRITE,
                                                MAP_SHARED, fd, 0));
    if (hdr == MAP_FAILED) { std::fprintf(stderr, "mmap failed\n"); return 1; }
    auto *pixels = reinterpret_cast<uint8_t *>(hdr + 1);
    if ((size_t)st.st_size < SW_HEADER + (size_t)hdr->width * hdr->height * 4) {
        std::fprintf(stderr, "bridge too small for %ux%u\n", hdr->width, hdr->height);
        return 1;
    }
    SDL_Window *win = SDL_CreateWindow("SettleWest",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        1280, 720, SDL_WINDOW_RESIZABLE);
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32,
        SDL_TEXTUREACCESS_STREAMING, hdr->width ? hdr->width : 1280,
        hdr->height ? hdr->height : 720);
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
        uint32_t seq = hdr->sequence;
        if (seq != last && hdr->width && hdr->height) {
            last = seq;
            SDL_UpdateTexture(tex, nullptr, pixels,
                int(hdr->width) * 4);
        }
        SDL_RenderClear(ren);
        SDL_RenderCopy(ren, tex, nullptr, nullptr);
        SDL_RenderPresent(ren);
    }
    hdr->quit = 1;
    SDL_DestroyTexture(tex); SDL_DestroyRenderer(ren); SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
