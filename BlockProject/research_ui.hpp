#pragma once
#include <SDL2/SDL.h>
#include "research.hpp"

struct ResearchUi {
    float cam_x=0.0f, cam_y=0.0f, zoom=1.0f;
    int selected=-1;
};

// World-space card rectangles (440x124), same tree layout as the original
// full-screen research tree (pannable / zoomable).
void research_card_rects(SDL_Rect out[ResearchSystem::N]);
void research_world_to_screen(const ResearchUi&ui,int W,int H,float wx,float wy,float&sx,float&sy);
bool research_screen_to_world(const ResearchUi&ui,int W,int H,int sx,int sy,float&wx,float&wy);
SDL_Rect research_button_rect(int W,int H);
SDL_Rect research_fund_rect(int W,int H);
void research_fit_view(ResearchUi&ui,int W,int H);
void draw_research_ui(SDL_Renderer*ren,int W,int H,const ResearchSystem&rs,const ResearchUi&ui,
                      int coins,int researchers,float skillSum,int mx,int my,int hover_btn);
