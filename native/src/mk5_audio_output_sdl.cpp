// WaveOutSink on Linux/macOS: the same queue policy as mk5_audio_output.cpp (Windows, waveOut), over an SDL3 audio stream.
// The stream's queued bytes stand for the waveOut packets in flight: completed = submitted - queued.
#include "mk5_audio_output.hpp"
#include "mk5_audio_volume.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
namespace mk5audio {
namespace {
uint64_t now_ms(){return uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());}
}
struct WaveOutSink::Impl {
 static constexpr size_t kSamplesPerMs=48;
 static constexpr uint64_t kSettledFrames=5*48000;
 const unsigned packet_ms;const size_t packet_samples;unsigned channels=1,volume=100;
 size_t active_slots=0,startup_target=0,policy_target=0,short_target=0;
 SDL_AudioStream* stream=nullptr;std::vector<int16_t> scaled;
 bool started=false;uint64_t since_pause=0,submitted=0,completed=0,underruns=0,last_push=0,max_producer_gap=0;
 explicit Impl(unsigned channel_count,WaveOutPacket packet):packet_ms(unsigned(packet)),packet_samples(packet_ms*kSamplesPerMs),channels(channel_count){
  if(channels!=1&&channels!=2)throw std::invalid_argument("PCM channels must be 1 or 2");
  if(packet_ms!=10&&packet_ms!=20)throw std::invalid_argument("PCM packet must be 10 or 20 ms");
  const auto* configured_volume=std::getenv("MK1_GAME_VOLUME");volume=ParseGameVolume(configured_volume?configured_volume:"");
  // The latency policy of mk5_audio_output.cpp, unchanged (see the comments there).
  const char* policy=std::getenv("MK1_AUDIO_LATENCY");
  unsigned reserve_ms=140;
  if(policy&&std::strcmp(policy,"low")==0)reserve_ms=40;
  else if(policy&&std::strcmp(policy,"balanced")==0){
   const char* music=std::getenv("MK1_MUSIC_MODE");
   if(channels!=2||!music||std::strcmp(music,"remastered")!=0)reserve_ms=80;
   short_target=60/packet_ms;
  }
  else if(policy&&std::strcmp(policy,"safe")!=0)throw std::runtime_error("MK1_AUDIO_LATENCY must be low, balanced or safe");
  startup_target=policy_target=reserve_ms/packet_ms;
  active_slots=(reserve_ms+20)/packet_ms;
  if(!SDL_InitSubSystem(SDL_INIT_AUDIO))throw std::runtime_error(std::string("SDL audio init failed: ")+SDL_GetError());
  const SDL_AudioSpec spec{SDL_AUDIO_S16,int(channels),48000};
  stream=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&spec,nullptr,nullptr);   // opens paused
  if(!stream){SDL_QuitSubSystem(SDL_INIT_AUDIO);throw std::runtime_error(std::string("SDL PCM output failed: ")+SDL_GetError());}
 }
 uint64_t queued_frames()const{const int bytes=SDL_GetAudioStreamQueued(stream);return bytes>0?uint64_t(bytes)/2/channels:0;}
 void poll(){completed=submitted-std::min(submitted,queued_frames());}
 void start(){if(!started&&submitted){if(!SDL_ResumeAudioStreamDevice(stream))throw std::runtime_error("SDL PCM resume failed");started=true;}}
 void pause(){if(!SDL_PauseAudioStreamDevice(stream))throw std::runtime_error("SDL PCM pause failed");started=false;since_pause=0;}
 // The queue holds active_slots packets, like the waveOut slots: a full queue waits for the device (2 s, then fails).
 void wait_for_room(size_t frames){
  const uint64_t capacity=uint64_t(active_slots)*packet_samples,due=now_ms()+2000;
  while(queued_frames()+frames>capacity){if(!started)start();if(now_ms()>=due)throw std::runtime_error("SDL PCM queue did not complete");SDL_Delay(1);}
 }
 void push(const int16_t* data,size_t count){
  if(count&&!data)throw std::invalid_argument("null PCM buffer");
  if(count%channels)throw std::invalid_argument("partial stereo PCM frame");
  if(!count)return;
  const auto now=now_ms();if(last_push)max_producer_gap=std::max<uint64_t>(max_producer_gap,now-last_push);poll();
  if(started&&completed==submitted){pause();++underruns;startup_target=policy_target;short_target=0;
   if(underruns<=8)std::clog<<"{\"audio_underrun_sample\":"<<submitted<<",\"producer_gap_ms\":"<<(last_push?now-last_push:0)<<"}\n";}
  last_push=now;
  if(short_target&&submitted>=kSettledFrames){startup_target=short_target;short_target=0;}
  output_reserve_percent=started?int((submitted-completed)*100/(startup_target*packet_samples)):0;
  const int16_t* out=data;
  if(volume!=100){scaled.resize(count);std::transform(data,data+count,scaled.begin(),[this](int16_t s){return ScaleVolume(s,volume);});out=scaled.data();}
  // Packet by packet, as waveOut fills its slots: a push longer than the queue waits for room one packet at a time.
  for(size_t at=0;at<count;){
   const size_t n=std::min(count-at,packet_samples*channels);
   wait_for_room(n/channels);
   if(!SDL_PutAudioStreamData(stream,out+at,int(n*2)))throw std::runtime_error(std::string("SDL PCM write failed: ")+SDL_GetError());
   submitted+=n/channels;since_pause+=n/channels;at+=n;
   // waveOut starts after startup_target whole packets since the last pause; the same reserve here.
   if(!started&&since_pause>=uint64_t(startup_target)*packet_samples)start();
  }
 }
 void drain(){
  start();const uint64_t due=now_ms()+2000;
  for(poll();completed<submitted;poll()){if(now_ms()>=due)throw std::runtime_error("SDL PCM queue did not complete");SDL_Delay(1);}
 }
 ~Impl(){SDL_DestroyAudioStream(stream);SDL_QuitSubSystem(SDL_INIT_AUDIO);}
};
WaveOutSink::WaveOutSink(unsigned channels,WaveOutPacket packet):impl(std::make_unique<Impl>(channels,packet)){}WaveOutSink::~WaveOutSink()=default;
void WaveOutSink::Push(const int16_t* data,size_t count){
 // push_ticks counts steady_clock ns here, the window's clock (mk5_window_sdl.cpp's clock_ns).
 const auto from=std::chrono::steady_clock::now();impl->push(data,count);
 push_ticks+=int64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-from).count());}
void WaveOutSink::Drain(){impl->drain();}
uint64_t WaveOutSink::Submitted()const{return impl->submitted;}uint64_t WaveOutSink::Completed()const{impl->poll();return impl->completed;}
uint64_t WaveOutSink::Underruns()const{return impl->underruns;}
unsigned WaveOutSink::QueueCapacityMs()const{return unsigned(impl->active_slots*impl->packet_ms);}
unsigned WaveOutSink::StartupReserveMs()const{return unsigned(impl->startup_target*impl->packet_ms);}
uint64_t WaveOutSink::MaxProducerGapMs()const{return impl->max_producer_gap;}
}
