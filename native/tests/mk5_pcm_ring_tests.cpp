// mk5_pcm_ring.hpp: the macOS sink's queue between the game thread and the CoreAudio render thread.
#include "mk5_pcm_ring.hpp"
#include <array>
#include <atomic>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <vector>

namespace {
void verify(bool value,const char* why){if(!value)throw std::runtime_error(why);}
}

int main(){
 using mk5audio::PcmRing;
 try{
  verify(PcmRing(1000,1).Capacity()==1024&&PcmRing(1024,2).Capacity()==1024,"capacity is a power of two at least the frames asked");
  {
   PcmRing ring(8,2);   // 8 stereo frames
   const std::vector<int16_t> a{1,-1,2,-2,3,-3,4,-4,5,-5,6,-6};   // 6 frames
   verify(ring.Write(a.data(),6)==6&&ring.Queued()==6&&ring.Free()==2,"6 frames queued, 2 free");
   std::array<int16_t,8> out{};
   verify(ring.Read(out.data(),4)==4&&ring.Queued()==2,"4 of them read");
   verify(out==std::array<int16_t,8>{1,-1,2,-2,3,-3,4,-4},"stereo frames come out interleaved, in order");
   const std::vector<int16_t> b{7,-7,8,-8,9,-9,10,-10,11,-11,12,-12};
   verify(ring.Write(b.data(),6)==6&&ring.Queued()==8&&ring.Free()==0,"the write wraps around the end");
   verify(ring.Write(b.data(),1)==0,"a full ring takes nothing more");
   std::array<int16_t,16> all{};
   verify(ring.Read(all.data(),8)==8,"all 8 read across the wrap");
   verify(all==std::array<int16_t,16>{5,-5,6,-6,7,-7,8,-8,9,-9,10,-10,11,-11,12,-12},"wrapped frames stay in order");
   verify(ring.Written()==12&&ring.Consumed()==12&&ring.Queued()==0,"counters count every frame through the wrap");
  }
  {
   PcmRing ring(4,1);
   const int16_t one[]{42,43};ring.Write(one,2);
   std::array<int16_t,4> out{9,9,9,9};
   verify(ring.Read(out.data(),4)==2,"a short read returns what there was");
   verify(out==std::array<int16_t,4>{42,43,0,0},"the frames a short read lacks are silence");
   verify(ring.Consumed()==2,"silence is not counted as consumed");
  }
  {
   // One writer, one reader thread: every sample arrives once, in order.
   PcmRing ring(256,1);std::atomic<bool> done{false};std::vector<int16_t> got;got.reserve(100000);
   std::thread reader([&]{std::array<int16_t,37> chunk{};
    while(!done.load()||ring.Queued()){const size_t n=ring.Read(chunk.data(),chunk.size());got.insert(got.end(),chunk.begin(),chunk.begin()+long(n));}});
   int16_t next=0;
   for(int sent=0;sent<100000;){std::array<int16_t,61> chunk{};size_t n=0;
    for(;n<chunk.size()&&sent+int(n)<100000;++n)chunk[n]=int16_t(next+int16_t(n));
    const size_t w=ring.Write(chunk.data(),n);sent+=int(w);next=int16_t(next+int16_t(w));if(!w)std::this_thread::yield();}
   done=true;reader.join();
   bool ordered=got.size()==100000;for(size_t i=0;ordered&&i<got.size();++i)ordered=got[i]==int16_t(i);
   verify(ordered,"a concurrent writer and reader see every sample once, in order");
  }
 }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
 std::cout<<"PASS: PCM ring (power-of-two capacity, interleaved frames, wrap, silence on a short read, SPSC order)\n";
 return 0;
}
