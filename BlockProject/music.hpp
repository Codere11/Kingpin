#pragma once
#include <SDL2/SDL.h>
class MusicPlayer {
public:
    unsigned int dev=0;
    ~MusicPlayer(){stop();}
    void stop();
    bool play_file(const char* path);
};
