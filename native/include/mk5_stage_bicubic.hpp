#pragma once
#include "mk5_select.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
// Without SSE2 (arm64), or with MK5_BICUBIC_SCALAR (the x64 proof of the scalar path), the same integers lane by lane.
#if defined(__SSE2__) && !defined(MK5_BICUBIC_SCALAR)
#define MK5_BICUBIC_SSE2 1
#include <emmintrin.h>
#endif
#include <condition_variable>
#include <mutex>
#include <stdexcept>
#include <atomic>
#include <thread>
#include <vector>

namespace mk5stage {
inline constexpr uint32_t scenery=0x80000000;
inline constexpr unsigned scale=4;

// Rows [0, count) in contiguous bands on up to kBands threads (the caller's one included): each row is written by one band
// only, so the result is the single-threaded one, pixel for pixel. A small count stays on the caller's thread.
// The other bands run on workers that live as long as the process (started with the first call): a frame makes dozens of
// these calls, and a thread started and joined for each band of each call cost more than its rows and kept the scheduler
// busy beside the game's own thread. One call at a time uses them; a call made from inside a band runs on its thread.
inline constexpr unsigned kBands=4,kBandRows=64;
class RowWorkers{
    std::mutex call,state;std::condition_variable wake,done;
    void(*job)(void*,unsigned)=nullptr;void* context=nullptr;unsigned bands=0,generation=0,pending=0;
    void Work(unsigned band){
        std::unique_lock<std::mutex> lock(state);
        for(unsigned seen=0;;){
            wake.wait(lock,[&]{return generation!=seen;});seen=generation;
            if(band>=bands)continue;
            const auto run=job;const auto with=context;
            lock.unlock();inside()=true;run(with,band);inside()=false;lock.lock();
            if(!--pending)done.notify_one();
        }
    }
    RowWorkers(){for(unsigned band=1;band<kBands;++band)std::thread([this,band]{Work(band);}).detach();}
public:
    static bool& inside(){thread_local bool in_band=false;return in_band;}
    static RowWorkers& Get(){static RowWorkers* const workers=new RowWorkers;return *workers;}   // never destroyed: its threads end with the process
    void Run(unsigned count,void(*run)(void*,unsigned),void* with){
        std::lock_guard<std::mutex> one(call);
        {std::lock_guard<std::mutex> lock(state);job=run;context=with;bands=count;pending=count-1;++generation;}
        wake.notify_all();
        inside()=true;run(with,0);inside()=false;
        std::unique_lock<std::mutex> lock(state);done.wait(lock,[&]{return !pending;});bands=0;
    }
};
template<class Row> void ForRows(unsigned count,Row&& row,unsigned least=kBandRows){
    const unsigned bands=RowWorkers::inside()?1u:std::min({kBands,std::max(1u,std::thread::hardware_concurrency()),std::max(1u,count/least)});
    const auto run=[&](unsigned band){for(unsigned y=count*band/bands;y<count*(band+1)/bands;++y)row(y);};
    if(bands<2){run(0);return;}
    RowWorkers::Get().Run(bands,[](void* with,unsigned band){(*static_cast<decltype(run)*>(with))(band);},const_cast<void*>(static_cast<const void*>(&run)));
}

struct CubicTap {
    std::array<unsigned,4> index;
    std::array<int,4> weight;
    uint32_t first_pair=0,last_pair=0;
    bool interior=false;
};

inline std::vector<CubicTap> BicubicAxis(unsigned size){
    constexpr int precision=1<<22;
    std::vector<CubicTap> axis(size*scale);
    for(unsigned x=0;x<axis.size();++x){
        const int phase=int(x%scale);
        const int base=int(x/scale)-(phase<2?1:0);
        const int f=(2*phase+5)&7;
        // Catmull-Rom at the four quarter-pixel centres. Raw weights sum to 1024.
        std::array<int,4> weights{-f*(8-f)*(8-f),1024+f*f*(3*f-40),
                                  f*(64+f*(32-3*f)),-f*f*(8-f)};
        auto& tap=axis[x];
        int sum=0;
        for(unsigned i=0;i<4;++i){
            const int at=base+int(i)-1;
            tap.index[i]=unsigned(std::clamp(at,0,int(size)-1));
            if(at<0 || at>=int(size))weights[i]=0;
            sum+=weights[i];
        }
        for(unsigned i=0;i<4;++i){
            const auto weight=weights[i];
            tap.weight[i]=int((int64_t(weight)*precision+(weight<0?-sum/2:sum/2))/sum);
        }
        tap.interior=sum==1024;
        tap.first_pair=uint16_t(weights[0])|(uint32_t(uint16_t(weights[1]))<<16);
        tap.last_pair=uint16_t(weights[2])|(uint32_t(uint16_t(weights[3]))<<16);
    }
    return axis;
}

template<unsigned channels>
inline uint32_t BicubicPixel(uint32_t a,uint32_t b,uint32_t c,uint32_t d,const CubicTap& tap){
    static_assert(channels==3 || channels==4);
    constexpr uint32_t mask=channels==3?0x00ffffff:0xffffffff;
    if(tap.interior){
#ifdef MK5_BICUBIC_SSE2
        // Exact dyadic weights fit the x64 SSE2 paired 16-bit multiply-add.
        const auto pairs=[](uint32_t x,uint32_t y){
            return _mm_unpacklo_epi8(_mm_unpacklo_epi8(_mm_cvtsi32_si128(int(x)),_mm_cvtsi32_si128(int(y))),
                                     _mm_setzero_si128());
        };
        const auto ab=_mm_madd_epi16(pairs(a,b),_mm_set1_epi32(int(tap.first_pair)));
        const auto cd=_mm_madd_epi16(pairs(c,d),_mm_set1_epi32(int(tap.last_pair)));
        const auto result=_mm_srai_epi32(_mm_add_epi32(_mm_add_epi32(ab,cd),_mm_set1_epi32(512)),10);
        return uint32_t(_mm_cvtsi128_si32(_mm_packus_epi16(_mm_packs_epi32(result,result),result)))&mask;
#else
        // The SSE2 lanes: signed 16-bit weights, exact 32-bit sums, +512, arithmetic >>10, saturated to a byte.
        const int w[4]={int16_t(tap.first_pair),int16_t(tap.first_pair>>16),int16_t(tap.last_pair),int16_t(tap.last_pair>>16)};
        uint32_t lanes=0;
        for(unsigned shift=0;shift<32;shift+=8){
            const int value=(int((a>>shift)&255)*w[0]+int((b>>shift)&255)*w[1]+int((c>>shift)&255)*w[2]
                             +int((d>>shift)&255)*w[3]+512)>>10;
            lanes|=uint32_t(std::clamp(value,0,255))<<shift;
        }
        return lanes&mask;
#endif
    }
    const auto& weights=tap.weight;
    uint32_t rgb=0;
    for(unsigned shift=0;shift<channels*8;shift+=8){
        const int value=(1<<21)+int((a>>shift)&255)*weights[0]+int((b>>shift)&255)*weights[1]
                             +int((c>>shift)&255)*weights[2]+int((d>>shift)&255)*weights[3];
        rgb|=uint32_t(std::clamp(value,0,255<<22)>>22)<<shift;
    }
    return rgb;
}

inline uint32_t BicubicRgb(uint32_t a,uint32_t b,uint32_t c,uint32_t d,const CubicTap& tap){
    return BicubicPixel<3>(a,b,c,d,tap);
}

#ifdef MK5_BICUBIC_SSE2
template<unsigned channels>
inline __m128i BicubicTile(const uint32_t* a,const uint32_t* b,const uint32_t* c,const uint32_t* d,const CubicTap& tap){
    if(!tap.interior)
        return _mm_setr_epi32(int(BicubicPixel<channels>(a[0],b[0],c[0],d[0],tap)),
                             int(BicubicPixel<channels>(a[1],b[1],c[1],d[1],tap)),
                             int(BicubicPixel<channels>(a[2],b[2],c[2],d[2],tap)),
                             int(BicubicPixel<channels>(a[3],b[3],c[3],d[3],tap)));
    const auto zero=_mm_setzero_si128();
    const auto first=_mm_set1_epi32(int(tap.first_pair)),last=_mm_set1_epi32(int(tap.last_pair));
    const auto load=[](const uint32_t* row){return _mm_loadu_si128(reinterpret_cast<const __m128i*>(row));};
    const auto combine=[&](const __m128i ab,const __m128i cd){
        const auto a=_mm_madd_epi16(ab,first),b=_mm_madd_epi16(cd,last);
        return _mm_srai_epi32(_mm_add_epi32(_mm_add_epi32(a,b),_mm_set1_epi32(512)),10);
    };
    const auto row_a=load(a),row_b=load(b),row_c=load(c),row_d=load(d);
    const auto pack_pair=[&](const __m128i ab,const __m128i cd){
        return _mm_packs_epi32(combine(_mm_unpacklo_epi8(ab,zero),_mm_unpacklo_epi8(cd,zero)),
                              combine(_mm_unpackhi_epi8(ab,zero),_mm_unpackhi_epi8(cd,zero)));
    };
    const auto result=_mm_packus_epi16(pack_pair(_mm_unpacklo_epi8(row_a,row_b),_mm_unpacklo_epi8(row_c,row_d)),
                                       pack_pair(_mm_unpackhi_epi8(row_a,row_b),_mm_unpackhi_epi8(row_c,row_d)));
    if constexpr(channels==3)return _mm_and_si128(result,_mm_set1_epi32(0xffffff));
    else return result;
}
#else
// Four pixels written in place (the SSE2 callers store the vector the function above returns).
template<unsigned channels>
inline void BicubicTile(uint32_t* target,const uint32_t* a,const uint32_t* b,const uint32_t* c,const uint32_t* d,
                        const CubicTap& tap){
    for(unsigned i=0;i<4;++i)target[i]=BicubicPixel<channels>(a[i],b[i],c[i],d[i],tap);
}
#endif

// Into result (every pixel written; a result of the same size keeps its memory: a frame's buffers are reused, not faulted in
// again each frame).
inline void Bicubic4x(const std::vector<uint32_t>& original,const std::vector<uint32_t>& backdrop,unsigned width,unsigned height,
                      std::vector<uint32_t>& result){
    if(!width || !height || original.size()!=size_t(width)*height || backdrop.size()!=original.size())
        throw std::logic_error("MK5 bicubic backdrop geometry");
    const unsigned output_width=width*scale;
    const auto horizontal_taps=BicubicAxis(width);
    const auto vertical_taps=BicubicAxis(height);
    thread_local std::vector<uint32_t> scratch;   // the caller's: the bands reach it through this reference
    auto& horizontal=scratch;horizontal.resize(size_t(output_width)*height);
    ForRows(height,[&](unsigned y){
        const auto* row=backdrop.data()+size_t(y)*width;
        auto* target=horizontal.data()+size_t(y)*output_width;
        for(unsigned x=0;x<output_width;++x){
            const auto& tap=horizontal_taps[x];
            target[x]=BicubicRgb(row[tap.index[0]],row[tap.index[1]],row[tap.index[2]],row[tap.index[3]],tap);
        }
    });
    result.resize(size_t(output_width)*height*scale);
    ForRows(height*scale,[&](unsigned y){
        const auto& tap=vertical_taps[y];
        const auto* a=horizontal.data()+size_t(tap.index[0])*output_width;
        const auto* b=horizontal.data()+size_t(tap.index[1])*output_width;
        const auto* c=horizontal.data()+size_t(tap.index[2])*output_width;
        const auto* d=horizontal.data()+size_t(tap.index[3])*output_width;
        const auto base=size_t(y/scale)*width;
        auto* target=result.data()+size_t(y)*output_width;
        for(unsigned x=0;x<width;++x){
            const unsigned left=x*scale;
            if(backdrop[base+x]&scenery){
#ifdef MK5_BICUBIC_SSE2
                const auto rgb=BicubicTile<3>(a+left,b+left,c+left,d+left,tap);
                _mm_storeu_si128(reinterpret_cast<__m128i*>(target+left),_mm_or_si128(rgb,_mm_set1_epi32(int(scenery))));
#else
                BicubicTile<3>(target+left,a+left,b+left,c+left,d+left,tap);
                for(unsigned i=0;i<scale;++i)target[left+i]|=scenery;
#endif
            }else{
                std::fill_n(target+left,scale,original[base+x]&0xffffff);
            }
        }
    });
}
inline std::vector<uint32_t> Bicubic4x(const std::vector<uint32_t>& original,
        const std::vector<uint32_t>& backdrop,unsigned width,unsigned height){
    std::vector<uint32_t> result;Bicubic4x(original,backdrop,width,height,result);return result;
}
// A stage's rain (MK1's looks of 20/12), drawn over the 4x scenery and under the fighters: a frame pixel is ~6 screen
// pixels wide, a streak here about one. count 0: none. Lengths and paces are in frame pixels.
struct RainFall { unsigned count=0; uint32_t tick=0; int world=0; float length=0,lean=0,pace=0; std::array<float,3> tint{}; };   // tint: what the nearest streak adds
inline void DrawRain4x(std::vector<uint32_t>& image,unsigned width,unsigned height,const RainFall& rain){
    const int w=int(width*scale),h=int(height*scale);if(!rain.count||image.size()!=size_t(w)*h)return;
    const auto hash=[](uint32_t a,uint32_t b){uint32_t v=a*0x85ebca6bu^(b+0x9e3779b9u)*0xc2b2ae35u;v^=v>>16;v*=0x7feb352du;return v^v>>15;};
    const float range=float(w)+float(h)*rain.lean+16;
    for(unsigned j=0;j<rain.count;++j){
        const uint32_t own=hash(j,6);const float vary=float(own&255)/255,depth=(j&7)==0?1.f:(j&7)<4?.68f:.45f;   // near, middle, far: longer, faster, wider and brighter as it nears
        const float length=float(scale)*rain.length*depth*(1.5f+vary),speed=float(scale)*rain.pace*(.7f+1.1f*depth+.25f*vary),wide=.45f+.65f*depth*depth;
        const double span=double(h)+length*(1.2+double(own>>8&255)/255),fallen=double(own>>16)/65536*span+double(rain.tick)*speed,turn=std::floor(fallen/span);
        const float top=float(fallen-turn*span)-length;   // its place anew on each fall
        float x0=std::fmod(float(hash(j,uint32_t(int64_t(turn))+77)&0xffff)/65536*range-float(rain.world)*float(scale)*(.1f+.3f*depth),range);if(x0<0)x0+=range;
        for(int y=std::max(0,int(std::ceil(top)));y<std::min(h,int(top+length));++y){
            const float u=(float(y)-top)/length,strong=depth*std::min(1.f,u*1.5f)*std::min(1.f,(1-u)*9),left=x0-float(y)*rain.lean-wide/2;
            for(int x=std::max(0,int(std::floor(left)));x<w&&float(x)<left+wide;++x){
                uint32_t& to=image[size_t(y)*w+x];if(!(to&scenery))continue;
                const float a=strong*(std::min(float(x+1),left+wide)-std::max(float(x),left));uint32_t rgb=to&0xff000000u;
                for(unsigned c=0;c<3;++c)rgb|=uint32_t(std::min(255.f,float(to>>(16-8*c)&255)+rain.tint[c]*a))<<(16-8*c);
                to=rgb;
            }
        }
    }
}
// A stage the window paints on the GPU (mk5_stage_gpu.hpp), arena 0: none. Per frame pixel the scenery's own arcade colour
// and its kind (mk5art::Kind), under a fighter too; kStageFront: something that is neither scenery nor a fighter's layer
// shows there (the HUD, blood); kStageShadow: a fighter's shadow lies on it.
inline constexpr uint8_t kStageFront=0x10,kStageShadow=0x20;
struct StagePass { unsigned arena=0;int world=0,wall=0,seat=0;uint32_t tick=0;float fade=1,light=1;int fall=0,bolt=0;uint32_t shape=0;float strike=0,crowd=0;int head=0;bool gore=false;std::vector<uint32_t> colours;std::vector<uint8_t> kinds;mk5select::Screen select;
                   explicit operator bool()const{return arena!=0;} };   // world: the world column of the wide frame's column 0 (in 4:3 too); wall: the back wall's scroll there; fall: how far
                   // the view is moved down; gore: the colours' high byte holds the floor's blood (mk5_gore.hpp); strike: the Pit's lightning now, its column and shape; crowd: the Courtyard's monks, 0..6 round their six poses, then 6..8 as they clap; the Throne Room's host, 6..12 his head's turns, 13..15 his claps
// gpu_width: the columns of the frames the game's window may paint so (MK1 Remastered's: 534, or 400 in 4:3; set before the window opens; 0: none). gpu_stages: those it
// is ready for (bit arena - 1); the others, and all before that, stay the arcade's own.
// gpu_slow: this machine's GPU does not keep up with them (mk5stagegpu::Guard): the arcade's own scenery from then on.
// gpu_wanted: the arenas the game shows, the only ones made ready (MK1's: its six and its select screen).
inline uint32_t gpu_wanted=0x17f;inline constexpr unsigned kStages2=9;   // MK2's arenas follow this one
inline bool Wanted(unsigned arena){return gpu_wanted>>(arena-1)&1;}
// gpu_program, gpu_graphics: the player's ROM, which MK1's figures are cut from (mk5_stage_art.hpp): set before the window opens, alive until it is gone.
inline const std::vector<uint8_t> *gpu_program=nullptr,*gpu_graphics=nullptr;
inline unsigned gpu_width=0;inline std::atomic<uint32_t> gpu_stages{0};inline std::atomic<bool> gpu_slow{false};
// What a stage draws over its 4x scenery, under the fighters.
struct Dressing { RainFall rain;StagePass stage; };
inline void DrawDressing4x(std::vector<uint32_t>& image,unsigned width,unsigned height,const Dressing& dressing){
    DrawRain4x(image,width,height,dressing.rain);
}
}
