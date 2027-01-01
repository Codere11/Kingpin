#include "music.hpp"
#include <dlfcn.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

void MusicPlayer::stop(){
    if(dev){
        SDL_ClearQueuedAudio((SDL_AudioDeviceID)dev);
        SDL_CloseAudioDevice((SDL_AudioDeviceID)dev);
        dev=0;
    }
    rate_=0;channels_=0;
}
bool MusicPlayer::playing() const{
    return dev && SDL_GetQueuedAudioSize((SDL_AudioDeviceID)dev)>0;
}
bool MusicPlayer::finished() const{
    return !dev || SDL_GetQueuedAudioSize((SDL_AudioDeviceID)dev)==0;
}
bool MusicPlayer::decode_file(const char* path,Decoded& out){
    out.pcm.clear();out.rate=0;out.channels=0;
    if(!path||!*path)return false;
    void* lib=dlopen("libmpg123.so.0",RTLD_NOW|RTLD_LOCAL);
    if(!lib)return false;
    typedef int (*fn_init)();
    typedef void* (*fn_new)(int*,void*);
    typedef int (*fn_open)(void*,const char*);
    typedef int (*fn_getformat)(void*,long*,int*,int*);
    typedef int (*fn_read)(void*,void*,size_t,size_t*);
    typedef int (*fn_close)(void*);
    typedef void (*fn_delete)(void*);
    typedef int (*fn_exit)();
    fn_init m_init=(fn_init)dlsym(lib,"mpg123_init");
    fn_new m_new=(fn_new)dlsym(lib,"mpg123_new");
    fn_open m_open=(fn_open)dlsym(lib,"mpg123_open");
    fn_getformat m_getformat=(fn_getformat)dlsym(lib,"mpg123_getformat");
    fn_read m_read=(fn_read)dlsym(lib,"mpg123_read");
    fn_close m_close=(fn_close)dlsym(lib,"mpg123_close");
    fn_delete m_delete=(fn_delete)dlsym(lib,"mpg123_delete");
    fn_exit m_exit=(fn_exit)dlsym(lib,"mpg123_exit");
    if(!m_init||!m_new||!m_open||!m_getformat||!m_read||!m_close||!m_delete){dlclose(lib);return false;}
    m_init();
    int err=0;void*mh=m_new(&err,nullptr);
    if(!mh||err!=0){if(m_exit)m_exit();dlclose(lib);return false;}
    if(m_open(mh,path)!=0){m_delete(mh);if(m_exit)m_exit();dlclose(lib);return false;}
    long rate=44100;int channels=2,enc=0;
    if(m_getformat(mh,&rate,&channels,&enc)!=0||rate<=0||channels<1||channels>2){
        m_close(mh);m_delete(mh);if(m_exit)m_exit();dlclose(lib);return false;
    }
    // Default mpg123 output is signed 16-bit native-endian PCM.
    out.pcm.reserve((size_t)(100.0*rate*channels*2));
    unsigned char buf[65536];
    for(;;){
        size_t done=0;
        int r=m_read(mh,buf,sizeof(buf),&done);
        if(done>0)out.pcm.insert(out.pcm.end(),buf,buf+done);
        if(r==-11)continue; // MPG123_NEW_FORMAT
        if(r!=0)break;      // MPG123_DONE / error
        if(done==0)break;
    }
    m_close(mh);m_delete(mh);if(m_exit)m_exit();dlclose(lib);
    if(out.pcm.empty())return false;
    out.rate=(int)rate;out.channels=channels;
    return true;
}
bool MusicPlayer::play_decoded(const Decoded& audio){
    if(audio.pcm.empty()||audio.rate<=0||audio.channels<1)return false;
    if(SDL_InitSubSystem(SDL_INIT_AUDIO)!=0)return false;
    if(dev && rate_==audio.rate && channels_==audio.channels){
        SDL_ClearQueuedAudio((SDL_AudioDeviceID)dev);
        if(SDL_QueueAudio((SDL_AudioDeviceID)dev,audio.pcm.data(),(Uint32)audio.pcm.size())!=0)return false;
        SDL_PauseAudioDevice((SDL_AudioDeviceID)dev,0);
        return true;
    }
    stop();
    SDL_AudioSpec want{};want.freq=audio.rate;want.format=AUDIO_S16SYS;want.channels=(Uint8)audio.channels;want.samples=4096;want.callback=nullptr;
    SDL_AudioSpec have{};
    SDL_AudioDeviceID d=SDL_OpenAudioDevice(nullptr,0,&want,&have,0);
    if(!d)return false;
    if(have.format!=want.format||have.channels!=want.channels||have.freq!=want.freq){
        SDL_CloseAudioDevice(d);return false;
    }
    if(SDL_QueueAudio(d,audio.pcm.data(),(Uint32)audio.pcm.size())!=0){
        SDL_CloseAudioDevice(d);return false;
    }
    SDL_PauseAudioDevice(d,0);
    dev=(unsigned int)d;rate_=audio.rate;channels_=audio.channels;
    return true;
}
bool MusicPlayer::play_file(const char* path){
    stop();
    Decoded d;
    if(!decode_file(path,d))return false;
    return play_decoded(d);
}
