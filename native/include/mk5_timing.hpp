#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <sstream>
#include <vector>
namespace mk5timing {
// Audio consumes every guest sample at a fixed rate. Rebasing a late producer
// permanently loses elapsed guest time and gradually drains its output queue.
// Keep each deadline: overdue guest frames still execute, while the existing
// presentation mailbox may coalesce host images. Silent standalone runs retain
// their previous rebase policy. audio_full: the output queue holds its whole
// reserve, so a late deadline lost no guest time (the producer waited on audio):
// it is rebased, or every later frame would skip the wait and follow the audio
// packets' bursts instead of the frame cadence.
// The output queue's fill (percent of its startup reserve, -1 unknown) trims the
// producer's interval by 1/64: a queue at its whole reserve fills the ring, whose
// full slots then hold the producer in packet steps (frames of uneven length and
// presented without a wait); one under 75% risks an underrun. Either way the
// cadence stays the deadline's, and the guest's frames and samples are unchanged.
inline uint64_t ProducerInterval(uint64_t interval,bool output_clock,int reserve){
 if(!output_clock || reserve<0)return interval;
 return reserve>=100?interval+interval/64:reserve<75?interval-interval/64:interval;
}
inline uint64_t ProducerDeadline(uint64_t next,uint64_t now,uint64_t interval,bool output_clock,bool audio_full=false){
 if(!next || ((!output_clock || audio_full) && now>next+interval))next=now;
 return next+interval;
}
struct Cadence {
 uint64_t next=0,interval=1;
 bool due(uint64_t now)const{return now>=next;}
 void presented(uint64_t now){if(!next)next=now+interval;else if(due(now))next+=((now-next)/interval+1)*interval;}
};
// Whether a present may replace the picture while the monitor draws it (sync: 0 V-SYNC, 1 VRR, 2 IMMEDIATE). In VRR the monitor waits
// for a frame only below its top rate; a window repeating at that rate (ahead) put each new frame in the middle of the drawing, a cut
// across the screen 55 times a second. There the change waits for the end of the drawing, one refresh at most.
constexpr bool MayTear(int sync,bool supported,bool exclusive,bool ahead){return sync!=0&&supported&&!exclusive&&!(sync==1&&ahead);}
// One logical processor: its physical core, its kind (the higher, the faster), its cache, and how busy it was over a frame (0 to 1).
struct LogicalCpu {unsigned core=0,kind=0,cache=0;double busy=0;};
// The physical core the game's thread is to have for itself: the one it has (own; -1 none yet) unless something else was busy there
// for over a third of the frame and another core is idle. mine: the thread's own share of a processor over that frame.
inline int QuietCore(const std::vector<LogicalCpu>& cpus,int own,double mine,double* beside=nullptr){
 unsigned kind=0,cache=0;double here=-mine;
 for(const auto& c:cpus){kind=std::max(kind,c.kind);if(int(c.core)==own){here+=c.busy;cache=c.cache;}}
 if(beside)*beside=own<0?0:std::clamp(here,0.,1.);
 if(own>=0&&here<=.33)return own;
 int best=-1;double least=0;
 for(const auto& a:cpus){
  if(a.kind!=kind||int(a.core)==own)continue;
  double load=own>=0&&a.cache!=cache?.05:0;   // the same cache first
  for(const auto& c:cpus)if(c.core==a.core)load+=c.busy;
  if(best<0||load<least){best=int(a.core);least=load;}
 }
 return own>=0&&(best<0||least>.15)?own:best;
}
// Bounded histogram: 0.25ms buckets up to 128ms. Never retain frame dumps.
struct Stats {
 std::array<uint64_t,513> bins{};uint64_t n=0,previous=0;double sum=0,squares=0,maximum=0;
 void duration(uint64_t ticks,uint64_t frequency){const double ms=double(ticks)*1000/double(frequency);++n;sum+=ms;squares+=ms*ms;maximum=std::max(maximum,ms);++bins[std::min<size_t>(512,size_t(ms*4))];}
 void observe(uint64_t ticks,uint64_t frequency){if(previous&&ticks>=previous)duration(ticks-previous,frequency);previous=ticks;}
 double percentile(double f)const{uint64_t total=0;for(size_t i=0;i<bins.size();++i){total+=bins[i];if(total>=uint64_t(std::ceil(n*f)))return double(i+1)/4;}return 128.25;}
 std::string json()const{std::ostringstream s;const double mean=n?sum/n:0;s<<"{\"samples\":"<<n<<",\"mean_ms\":"<<mean<<",\"stddev_ms\":"<<(n?std::sqrt(std::max(0.,squares/n-mean*mean)):0)<<",\"p95_ms_upper\":"<<(n?percentile(.95):0)<<",\"p99_ms_upper\":"<<(n?percentile(.99):0)<<",\"max_ms\":"<<maximum<<"}";return s.str();}
};
}
