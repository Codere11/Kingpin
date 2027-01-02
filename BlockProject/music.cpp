#include "music.hpp"
#include <dlfcn.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

void MusicPlayer::audio_cb(void*ud,Uint8*stream,int len){
    MusicPlayer*self=(MusicPlayer*)ud;
    if(!stream||len<=0)return;
    SDL_memset(stream,0,(size_t)len);
    if(self->pcm_.empty())return;
    size_t pos=self->pos_.load(std::memory_order_relaxed);
    size_t avail=self->pcm_.size()>pos?self->pcm_.size()-pos:0;
    size_t n=std::min((size_t)len,avail);
    n&=~(size_t)1u;
    if(n==0)return;
    const int16_t*src=(const int16_t*)(self->pcm_.data()+pos);
    int16_t*dst=(int16_t*)stream;
    float v=self->vol_.load(std::memory_order_relaxed);
    size_t samples=n/2;
    for(size_t i=0;i<samples;i++){
        int32_t val=(int32_t)((float)src[i]*v);
        if(val>32767)val=32767;
        else if(val<-32768)val=-32768;
        dst[i]=(int16_t)val;
    }
    self->pos_.store(pos+n,std::memory_order_relaxed);
}
void MusicPlayer::stop(){
    if(dev){
        SDL_CloseAudioDevice((SDL_AudioDeviceID)dev);
        dev=0;
    }
    rate_=0;channels_=0;
    pcm_.clear();
    pos_.store(0,std::memory_order_relaxed);
}
void MusicPlayer::set_volume(float v){
    vol_.store(std::clamp(v,0.0f,1.0f),std::memory_order_relaxed);
}
void MusicPlayer::set_paused(bool p){
    paused_.store(p);
    if(dev)SDL_PauseAudioDevice((SDL_AudioDeviceID)dev,p?1:0);
}
bool MusicPlayer::playing() const{
    return dev&&pos_.load(std::memory_order_relaxed)<pcm_.size();
}
bool MusicPlayer::finished() const{
    return !dev||pos_.load(std::memory_order_relaxed)>=pcm_.size();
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
    stop();
    pcm_.assign(audio.pcm.begin(),audio.pcm.end());
    pos_.store(0,std::memory_order_relaxed);
    if(SDL_InitSubSystem(SDL_INIT_AUDIO)!=0){pcm_.clear();return false;}
    SDL_AudioSpec want{};want.freq=audio.rate;want.format=AUDIO_S16SYS;want.channels=(Uint8)audio.channels;
    want.samples=1024;want.callback=MusicPlayer::audio_cb;want.userdata=this;
    SDL_AudioSpec have{};
    SDL_AudioDeviceID d=SDL_OpenAudioDevice(nullptr,0,&want,&have,0);
    if(!d){pcm_.clear();return false;}
    if(have.format!=want.format||have.channels!=want.channels||have.freq!=want.freq){
        SDL_CloseAudioDevice(d);pcm_.clear();return false;
    }
    dev=(unsigned int)d;rate_=audio.rate;channels_=audio.channels;
    SDL_PauseAudioDevice(d,paused_.load()?1:0);
    return true;
}
bool MusicPlayer::play_file(const char* path){
    Decoded d;
    if(!decode_file(path,d))return false;
    return play_decoded(d);
}
