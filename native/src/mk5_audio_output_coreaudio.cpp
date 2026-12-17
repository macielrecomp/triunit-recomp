// WaveOutSink on macOS: the queue policy of mk5_audio_output.cpp (Windows, waveOut) over the system's default output
// AudioUnit. The render callback takes the frames from a lock-free ring (mk5_pcm_ring.hpp), so what is in flight is
// exactly the ring, as waveOut's packets are on Windows: completed = the frames the device has taken. An underrun is a
// render the ring could not fill (it played silence), as waveOut's is every packet done.
// SDL's CoreAudio backend (mk5_audio_output_sdl.cpp, still the Linux sink) fills an AudioQueue of 3 or more buffers
// ahead at each pull: 30-64 ms the producer can no longer reach, so the same reserve left 15-30 ms against a late frame
// instead of waveOut's 45-60, and the session underran in play. The AudioUnit pulls one I/O buffer (10.7 ms) at a time.
#ifdef __APPLE__
#include "mk5_audio_output.hpp"
#include "mk5_audio_volume.hpp"
#include "mk5_pcm_ring.hpp"
#include <AudioToolbox/AudioToolbox.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
namespace mk5audio {
namespace {
uint64_t now_ms(){return uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());}
void checked(OSStatus status,const char* what){if(status!=noErr)throw std::runtime_error(std::string("CoreAudio ")+what+" failed: "+std::to_string(int(status)));}
}
struct WaveOutSink::Impl {
 static constexpr size_t kSamplesPerMs=48;
 static constexpr uint64_t kSettledFrames=5*48000;
 const unsigned packet_ms;const size_t packet_samples;unsigned channels=1,volume=100;
 size_t active_slots=0,startup_target=0,policy_target=0,short_target=0;
 AudioComponentInstance unit=nullptr;std::unique_ptr<PcmRing> ring;std::vector<int16_t> scaled;
 bool started=false,drained=false;uint64_t since_pause=0,submitted=0,underruns=0,last_push=0,max_producer_gap=0,seen_short=0;
 std::atomic<uint64_t> short_renders{0};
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
  ring=std::make_unique<PcmRing>(active_slots*packet_samples,channels);
  AudioComponentDescription description{kAudioUnitType_Output,kAudioUnitSubType_DefaultOutput,kAudioUnitManufacturer_Apple,0,0};
  AudioComponent component=AudioComponentFindNext(nullptr,&description);
  if(!component)throw std::runtime_error("CoreAudio default output unit not found");
  checked(AudioComponentInstanceNew(component,&unit),"output unit");
  try{
   // 48 kHz signed 16-bit interleaved; the unit converts to the device's own format and rate.
   AudioStreamBasicDescription format{};format.mSampleRate=48000;format.mFormatID=kAudioFormatLinearPCM;
   format.mFormatFlags=kAudioFormatFlagIsSignedInteger|kAudioFormatFlagIsPacked;format.mChannelsPerFrame=channels;
   format.mBitsPerChannel=16;format.mFramesPerPacket=1;format.mBytesPerFrame=format.mBytesPerPacket=2*channels;
   checked(AudioUnitSetProperty(unit,kAudioUnitProperty_StreamFormat,kAudioUnitScope_Input,0,&format,sizeof(format)),"stream format");
   AURenderCallbackStruct callback{render,this};
   checked(AudioUnitSetProperty(unit,kAudioUnitProperty_SetRenderCallback,kAudioUnitScope_Input,0,&callback,sizeof(callback)),"render callback");
   checked(AudioUnitInitialize(unit),"initialize");
  }catch(...){AudioComponentInstanceDispose(unit);throw;}
  std::clog<<"{\"audio_device\":\""<<device_name()<<"\"}\n";   // where the sound goes: the system's default output now
 }
 // The default output unit's device (it follows the system's default output), for the log; "" when it cannot be read.
 std::string device_name()const{
  AudioDeviceID device=0;UInt32 size=sizeof(device);
  if(AudioUnitGetProperty(unit,kAudioOutputUnitProperty_CurrentDevice,kAudioUnitScope_Global,0,&device,&size)!=noErr)return "";
  CFStringRef name=nullptr;size=sizeof(name);const AudioObjectPropertyAddress address{kAudioObjectPropertyName,kAudioObjectPropertyScopeGlobal,kAudioObjectPropertyElementMain};
  if(AudioObjectGetPropertyData(device,&address,0,nullptr,&size,&name)!=noErr||!name)return "";
  char text[256]{};const bool ok=CFStringGetCString(name,text,sizeof text,kCFStringEncodingUTF8);CFRelease(name);
  std::string out=ok?text:"";for(char& ch:out){if(ch=='"'||ch=='\\'||static_cast<unsigned char>(ch)<0x20)ch='\'';}
  return out;
 }
 // The render thread: no lock, no allocation. A render the ring cannot fill plays silence for the rest.
 static OSStatus render(void* self,AudioUnitRenderActionFlags*,const AudioTimeStamp*,UInt32,UInt32 frames,AudioBufferList* io){
  auto& sink=*static_cast<Impl*>(self);
  auto* out=static_cast<int16_t*>(io->mBuffers[0].mData);
  if(sink.ring->Read(out,frames)<frames)sink.short_renders.fetch_add(1,std::memory_order_relaxed);
  return noErr;
 }
 uint64_t completed()const{return drained?submitted:ring->Consumed();}
 void start(){if(!started&&submitted){checked(AudioOutputUnitStart(unit),"start");started=true;}}
 void pause(){checked(AudioOutputUnitStop(unit),"stop");started=false;since_pause=0;}
 // The queue holds active_slots packets, like the waveOut slots: a full queue waits for the device (2 s, then fails).
 void wait_for_room(size_t frames){
  const uint64_t capacity=uint64_t(active_slots)*packet_samples,due=now_ms()+2000;
  while(ring->Queued()+frames>capacity){if(!started)start();if(now_ms()>=due)throw std::runtime_error("CoreAudio PCM queue did not complete");std::this_thread::sleep_for(std::chrono::milliseconds(1));}
 }
 void push(const int16_t* data,size_t count){
  if(count&&!data)throw std::invalid_argument("null PCM buffer");
  if(count%channels)throw std::invalid_argument("partial stereo PCM frame");
  if(!count)return;
  drained=false;
  const auto now=now_ms();if(last_push)max_producer_gap=std::max<uint64_t>(max_producer_gap,now-last_push);
  if(started&&short_renders.load(std::memory_order_relaxed)>seen_short){
   seen_short=short_renders.load(std::memory_order_relaxed);pause();++underruns;startup_target=policy_target;short_target=0;
   if(underruns<=8)std::clog<<"{\"audio_underrun_sample\":"<<submitted<<",\"producer_gap_ms\":"<<(last_push?now-last_push:0)<<"}\n";}
  last_push=now;
  if(short_target&&submitted>=kSettledFrames){startup_target=short_target;short_target=0;}
  output_reserve_percent=started?int(ring->Queued()*100/(startup_target*packet_samples)):0;
  const int16_t* out=data;
  if(volume!=100){scaled.resize(count);std::transform(data,data+count,scaled.begin(),[this](int16_t s){return ScaleVolume(s,volume);});out=scaled.data();}
  // Packet by packet, as waveOut fills its slots: a push longer than the queue waits for room one packet at a time.
  for(size_t at=0;at<count;){
   const size_t n=std::min(count-at,packet_samples*channels),frames=n/channels;
   wait_for_room(frames);
   if(ring->Write(out+at,frames)!=frames)throw std::runtime_error("CoreAudio PCM ring overflow");
   submitted+=frames;since_pause+=frames;at+=n;
   // waveOut starts after startup_target whole packets since the last pause; the same reserve here.
   if(!started&&since_pause>=uint64_t(startup_target)*packet_samples)start();
  }
 }
 void drain(){
  start();const uint64_t due=now_ms()+2000;
  while(ring->Queued()){if(now_ms()>=due)throw std::runtime_error("CoreAudio PCM queue did not complete");std::this_thread::sleep_for(std::chrono::milliseconds(1));}
  std::this_thread::sleep_for(std::chrono::milliseconds(30));   // the device's own buffer and latency (~17 ms) play out
  seen_short=short_renders.load(std::memory_order_relaxed);drained=true;
 }
 ~Impl(){AudioOutputUnitStop(unit);AudioUnitUninitialize(unit);AudioComponentInstanceDispose(unit);}
};
WaveOutSink::WaveOutSink(unsigned channels,WaveOutPacket packet):impl(std::make_unique<Impl>(channels,packet)){}WaveOutSink::~WaveOutSink()=default;
void WaveOutSink::Push(const int16_t* data,size_t count){
 // push_ticks counts steady_clock ns here, the window's clock (mk5_window_sdl.cpp's clock_ns).
 const auto from=std::chrono::steady_clock::now();impl->push(data,count);
 push_ticks+=int64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-from).count());}
void WaveOutSink::Drain(){impl->drain();}
uint64_t WaveOutSink::Submitted()const{return impl->submitted;}uint64_t WaveOutSink::Completed()const{return impl->completed();}
uint64_t WaveOutSink::Underruns()const{return impl->underruns;}
unsigned WaveOutSink::QueueCapacityMs()const{return unsigned(impl->active_slots*impl->packet_ms);}
unsigned WaveOutSink::StartupReserveMs()const{return unsigned(impl->startup_target*impl->packet_ms);}
uint64_t WaveOutSink::MaxProducerGapMs()const{return impl->max_producer_gap;}
}
#endif
