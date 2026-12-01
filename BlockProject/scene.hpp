#pragma once
#include <SDL2/SDL.h>
struct SceneTri {
    float x[3]{}, y[3]{}, u[3]{}, v[3]{};
    float d=0.0f;
    SDL_Texture *tex=nullptr;
    Uint8 r=255,g=255,b=255;
};
