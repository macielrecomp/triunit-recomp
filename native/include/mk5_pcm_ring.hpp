#pragma once
// A lock-free queue of interleaved 16-bit PCM frames between one writer (the game thread) and one reader (the CoreAudio
// render thread, mk5_audio_output_coreaudio.cpp). The counters only grow: queued = written - consumed. The writer
// publishes frames with a release store of written, the reader frees them with a release store of consumed; each
// side acquires the other's counter. No lock and no allocation on the render thread.
#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace mk5audio {
class PcmRing {
public:
 PcmRing(size_t frames,unsigned channels):capacity_(round_up(frames)),channels_(channels),samples_(capacity_*channels){}
 size_t Capacity()const{return capacity_;}
 uint64_t Written()const{return written_.load(std::memory_order_acquire);}
 uint64_t Consumed()const{return consumed_.load(std::memory_order_acquire);}
 size_t Queued()const{return size_t(Written()-Consumed());}
 size_t Free()const{return capacity_-Queued();}
 // Writer: up to `frames` frames, as many as fit; returns how many.
 size_t Write(const int16_t* data,size_t frames){
  const uint64_t w=written_.load(std::memory_order_relaxed),c=consumed_.load(std::memory_order_acquire);
  const size_t n=std::min(frames,capacity_-size_t(w-c));
  copy_in(size_t(w&(capacity_-1)),data,n);
  written_.store(w+n,std::memory_order_release);
  return n;
 }
 // Reader: up to `frames` frames into out; the frames it lacks are silence. Returns how many were real.
 size_t Read(int16_t* out,size_t frames){
  const uint64_t c=consumed_.load(std::memory_order_relaxed),w=written_.load(std::memory_order_acquire);
  const size_t n=std::min(frames,size_t(w-c));
  copy_out(size_t(c&(capacity_-1)),out,n);
  std::memset(out+n*channels_,0,(frames-n)*channels_*sizeof(int16_t));
  consumed_.store(c+n,std::memory_order_release);
  return n;
 }
private:
 static size_t round_up(size_t frames){size_t p=1;while(p<frames)p<<=1;return p;}
 void copy_in(size_t at,const int16_t* data,size_t n){
  const size_t first=std::min(n,capacity_-at);
  std::memcpy(samples_.data()+at*channels_,data,first*channels_*sizeof(int16_t));
  std::memcpy(samples_.data(),data+first*channels_,(n-first)*channels_*sizeof(int16_t));
 }
 void copy_out(size_t at,int16_t* out,size_t n)const{
  const size_t first=std::min(n,capacity_-at);
  std::memcpy(out,samples_.data()+at*channels_,first*channels_*sizeof(int16_t));
  std::memcpy(out+first*channels_,samples_.data(),(n-first)*channels_*sizeof(int16_t));
 }
 const size_t capacity_;const unsigned channels_;std::vector<int16_t> samples_;
 std::atomic<uint64_t> written_{0},consumed_{0};
};
}
