#pragma once
#include <SDL2/SDL.h>
#include <atomic>
#include <cstddef>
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
    void set_volume(float v);
    void set_paused(bool p);
    bool is_paused() const {return paused_.load();}
private:
    std::vector<unsigned char> pcm_;
    std::atomic<size_t> pos_{0};
    std::atomic<float> vol_{1.0f};
    std::atomic<bool> paused_{false};
    static void SDLCALL audio_cb(void*ud,Uint8*stream,int len);
};
