#include "atlas.hpp"
#include <cstdio>
BlockAtlas::~BlockAtlas(){for(auto*t:layer)if(t)SDL_DestroyTexture(t);}
bool bp_load_atlas(SDL_Renderer*r,BlockAtlas&a){const char*p[5]={"atlas_0.bmp","atlas_1.bmp","atlas_2.bmp","atlas_3.bmp","atlas_4.bmp"};bool ok=true;for(int i=0;i<5;i++){SDL_Surface*s=SDL_LoadBMP(p[i]);if(!s){ok=false;continue;}a.layer[i]=SDL_CreateTextureFromSurface(r,s);SDL_SetTextureBlendMode(a.layer[i],SDL_BLENDMODE_BLEND);SDL_FreeSurface(s);}return ok;}
