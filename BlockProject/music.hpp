#pragma once
#include <SDL2/SDL.h>
#include <vector>
class MusicPlayer {
public:
    struct Decoded {
        std::vector<unsigned char> pcm;
        int rate=0;
        int channels=0;
    };
    unsigned int dev=0;
    int rate_=0,channels_=0;
    ~MusicPlayer(){stop();}
    void stop();
    static bool decode_file(const char* path,Decoded& out);
    bool play_decoded(const Decoded& audio);
    bool play_file(const char* path);
    bool playing() const;
    bool finished() const;
};
