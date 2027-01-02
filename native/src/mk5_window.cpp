#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include "mk5_window.hpp"
#include "mk5_crt.hpp"
#include "mk5_crt_shader.hpp"
#include "mk5_stage_bicubic.hpp"
#include "mk5_look.hpp"
#include "mk5_look23.hpp"
#include "mk5_shader_cache.hpp"
#include "mk5_scalefx.hpp"
#include "mk5_smaa.hpp"
#include "mk5_stage_gpu.hpp"
#include "mk5_video.hpp"
#include "mk5_gamepad.hpp"
#include "mk5_hid.hpp"
#include "mk5_timing.hpp"
#include "mk5_color.hpp"
#include "mk5_bezel.hpp"
#include "mk5_hdr.hpp"
#include "mk5_audio_link.hpp"
#include "mk5_audio_output.hpp"
#include "mk5_training.hpp"
#include "mk5_pause.hpp"
#include "mk5_arena_notice.hpp"
#include "mk5_fighter_8x.hpp"
#include "mk5_pieces_8x.hpp"
#include "mk5_hud_8x.hpp"
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d12.h>
#include <d3dcompiler.h>
#include <dxgi1_6.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <unordered_map>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <utility>

using Microsoft::WRL::ComPtr;
namespace {
void checked(HRESULT hr,const char* operation){
    if(FAILED(hr))throw std::runtime_error(std::string(operation)+" HRESULT="+std::to_string(uint32_t(hr)));
}
HANDLE make_pace_timer(){
    const auto timer=CreateWaitableTimerExW(nullptr,nullptr,0x00000002,TIMER_ALL_ACCESS);
    return timer?timer:CreateWaitableTimerW(nullptr,FALSE,nullptr);
}
void arm_pace_timer(HANDLE timer,LONGLONG ticks,LONGLONG frequency){
    LARGE_INTEGER relative{};
    relative.QuadPart=-(std::max<LONGLONG>(1,ticks)*10000000+frequency-1)/frequency;
    if(!SetWaitableTimer(timer,&relative,0,nullptr,nullptr,FALSE))
        throw std::runtime_error("MK5 presentation timer failed");
}
constexpr UINT kFrontier=WM_APP+2;
constexpr DWORD kOccludedRetryMs=100;
constexpr UINT kSourceSrv=0,kBezelSrv=1,kChainSrv=2,kPrefilterSrv=3,kStageSrv=5,kSceneSrv=6,kOverlaySrv=7,kLargeSrv=8,kPieceSrv=9,kStageGpuSrv=13,kStageLightSrv=14,kEmitSrv=15;   // kPieceSrv..+3: writers, placements, atlas, shadow (t3..t6); then the painted stage and its light (t7, t8); kEmitSrv: the HDR pass's emissive mask (t2)
constexpr auto kHdrSpace=DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020;
constexpr UINT kShaderConstants=32;
// The game's area in the TV frame: the 4:3 glass, or the Phosphor raster that fits inside it.
mk5crt::Viewport bezel_area(const mk5bezel::Tv& tv,unsigned source_height,const mk5crt::Settings& crt){
    const float w=float(tv.right-tv.left),h=float(tv.bottom-tv.top);
    if(!crt.phosphor())return {float(tv.left),float(tv.top),w,h};
    auto area=mk5crt::phosphor_viewport(unsigned(w),unsigned(h),source_height);
    area.x+=float(tv.left);area.y+=float(tv.top);return area;
}
constexpr char bezel_shader[]=R"HLSL(
Texture2D artwork : register(t0);
// The frame is drawn at the output size; alpha 0 marks the glass, where the game shows.
float4 ps(float4 position:SV_Position):SV_Target {
    float4 c=artwork.Load(int3(position.xy,0));
    if(c.a==0)discard;
    return float4(c.rgb,1);
}
)HLSL";
// Training overlay (mk5_training.hpp): source pixels over the game area, point sampled, blended by alpha.
// Or the pause: the picture dimmed and mk5pause::Word (a texture of its own size) a little above its middle, its letters 11 of
// the arcade's lines high in every game, whatever their own size. 16 samples a pixel: the word is always made smaller.
// shortcut: flat over the CRT curvature (the boxes drift a few pixels near the edges), until a curved preset needs it.
constexpr char overlay_shader[]=R"HLSL(
Texture2D overlay : register(t0);
cbuffer Settings : register(b0) {float4 s[6];};   // s[0].x source height, s[0].z source width, s[5] game viewport
float4 ps(float4 position:SV_Position):SV_Target {
    const int2 size=int2(s[0].z,s[0].x);
    uint2 have;overlay.GetDimensions(have.x,have.y);
    if(int(have.x)!=size.x||int(have.y)!=size.y){
        const float2 texels=(float(have.y)-(have.y>64?32.:4.))/11*float2(size)/s[5].zw;   // a screen pixel's; the word's border: 2 lines a side, at 8x or not
        const float2 t=(position.xy-s[5].xy-s[5].zw*float2(.5,.42))*texels+float2(have)*.5;
        float4 word=0;
        for(int i=0;i<16;++i){
            const int2 q=int2(floor(t+(float2(i&3,i>>2)-1.5)*.25*texels));if(any(q<0)||any(q>=int2(have)))continue;
            const float4 c=overlay.Load(int3(q,0));
            word+=float4(c.rgb*c.a,c.a)/16;
        }
        const float a=word.a+(1-word.a)*.5;
        return float4(word.rgb/a,a);
    }
    const int2 p=clamp(int2((position.xy-s[5].xy)/s[5].zw*float2(size)),int2(0,0),size-1);
    float4 c=overlay.Load(int3(p,0));
    if(c.a==0)discard;
    return c;
}
)HLSL";
// The TV frame at the output size, drawn in code (mk5_bezel.hpp) on every core; no image file is read.
std::vector<uint32_t> load_bezel(const mk5bezel::Tv& tv){
    std::vector<uint32_t> pixels(size_t(tv.width)*size_t(tv.height));
    const int workers=int(std::max(1u,std::thread::hardware_concurrency()));std::vector<std::thread> threads;
    for(int k=0;k<workers;++k)threads.emplace_back([&,k]{
        for(int y=k;y<tv.height;y+=workers)for(int x=0;x<tv.width;++x)pixels[size_t(y)*size_t(tv.width)+size_t(x)]=mk5bezel::tv_pixel(tv,x,y);});
    for(auto& thread:threads)thread.join();
    return pixels;
}
// The game's thread has a physical core for itself: with another thread on the core's other half the same frame takes 1.65
// times as long (measured 20/12: 15 ms became 25 and the audio ran out), and Windows puts one there with 13 of 16 processors
// idle. The process's other threads are kept off that core; where another program's lands on it, the game moves to an idle one.
// Not on a PC of under four cores or without paired halves, nor where the user gave the process an affinity.
class OwnCore {
    std::vector<mk5timing::LogicalCpu> cpus;std::vector<ULONG> ids;std::vector<unsigned> at;   // in step: the set's id, the processor's number
    std::array<ULONG64,64> idle{};ULONG64 clock=0,cycles=0;int own=-1;bool usable=false,asked=false;
    void Ask(){
        asked=true;DWORD_PTR ours=0,all=0;ULONG size=0;std::vector<unsigned char> raw;unsigned paired=0;
        if(!GetProcessAffinityMask(GetCurrentProcess(),&ours,&all)||ours!=all||GetActiveProcessorGroupCount()!=1)return;
        GetSystemCpuSetInformation(nullptr,0,&size,GetCurrentProcess(),0);raw.resize(size);
        if(!size||!GetSystemCpuSetInformation(reinterpret_cast<SYSTEM_CPU_SET_INFORMATION*>(raw.data()),size,&size,GetCurrentProcess(),0))return;
        for(ULONG k=0;k<size;){
            const auto& s=*reinterpret_cast<const SYSTEM_CPU_SET_INFORMATION*>(raw.data()+k);k+=s.Size;
            if(s.Type!=CpuSetInformation||s.CpuSet.LogicalProcessorIndex>=64)continue;
            paired+=s.CpuSet.CoreIndex!=s.CpuSet.LogicalProcessorIndex;
            cpus.push_back({s.CpuSet.CoreIndex,s.CpuSet.EfficiencyClass,s.CpuSet.LastLevelCacheIndex,0});ids.push_back(s.CpuSet.Id);at.push_back(s.CpuSet.LogicalProcessorIndex);
        }
        usable=paired&&cpus.size()-paired>=4;
    }
public:
    unsigned moves=0;double beside=0;   // how busy the rest of the core was over the last frame
    void Frame(){   // once a frame, on the game's thread
        if(!asked)Ask();
        if(!usable)return;
        std::array<ULONG64,64> now{};ULONG size=sizeof now;ULONG64 ran=0;
        if(!QueryIdleProcessorCycleTime(&size,now.data())||!QueryThreadCycleTime(GetCurrentThread(),&ran))return;
        const ULONG64 tick=__rdtsc();const double span=double(tick-clock),mine=double(ran-cycles)/span;const bool first=!clock;
        for(size_t k=0;k<cpus.size();++k)cpus[k].busy=std::clamp(1-double(now[at[k]]-idle[at[k]])/span,0.,1.);
        idle=now;clock=tick;cycles=ran;
        if(first)return;
        const int core=mk5timing::QuietCore(cpus,own,mine,&beside);
        if(core==own||core<0)return;
        std::vector<ULONG> here,rest;
        for(size_t k=0;k<cpus.size();++k)(int(cpus[k].core)==core?here:rest).push_back(ids[k]);
        usable=SetThreadSelectedCpuSets(GetCurrentThread(),here.data(),ULONG(here.size()))&&SetProcessDefaultCpuSets(GetCurrentProcess(),rest.data(),ULONG(rest.size()));
        moves+=own>=0;own=core;
    }
};
// MK1_FIGHTERS_8X: the fighters' 8x versions (mk5_fighter_8x.hpp) and the scenery blocks' (mk5_draw_record.hpp, F2), read
// on a thread of its own so that no frame waits for the disk: a layer or block is drawn at 4x until its picture is in
// memory. <folder>/<key>.png is the picture, made outside the game (tools/remaster/sprites.py); one without it is left in
// <folder>/pending for that tool (a block only with the context the game hands once a session, Offer, and once a frame
// has shown it: Hold).
// shortcut: a picture made while the game runs is seen on the next start, until the folder is watched.
class LargeStore {
    using Art=std::shared_ptr<const mk5presentation::LargeFighter>;
    struct Entry{Art art;uint64_t used=0;bool block=false,made=false,left=false;};   // made: StandIn's, until the worker brings the file's; left: asked for with leave
    // Bytes of pictures kept, the least recently drawn leaving first: the fighters' and, apart, the scenery blocks' (as
    // much as the GPU atlas holds), so that blocks never push a fighter out.
    static constexpr size_t kBudget=size_t(512)<<20,kBlockBudget=size_t(256)<<20;
    static constexpr unsigned kPending=4096;           // layers left for the tool at most (about 150 MB), and blocks apart
    static constexpr uint32_t kLayerMagic=0x3158384c,kPieceMagic=0x31583850;   // "L8X1", "P8X1" (tools/remaster/sprites.py)
    const std::filesystem::path folder;const bool refined=mk5presentation::Refined(folder);
    std::mutex mutex;std::condition_variable wake;
    std::map<uint64_t,Entry> known;   // every layer asked for; without art: not read yet, or it has no picture
    // What the worker reads and, without a picture, leaves: the 32-bit words magic, width, height, then the ARGB pixels
    // (none: nothing to leave), as <key><ext>; the picture must be large_w x large_h.
    struct Ask{uint64_t key;uint32_t magic;const wchar_t* ext;unsigned width,height,large_w,large_h;std::vector<uint32_t> argb;bool leave=true;};   // leave: for the tool, when it has no picture (refined, a fighter's)
    std::deque<Ask> asked,asked_blocks;   // the fighters' first: a block never makes a fighter wait
    std::unordered_map<uint64_t,uint64_t> shown;   // frames each layer was drawn in this session, for <folder>/seen.txt
    std::unordered_map<uint64_t,uint64_t> named;   // the turned key of the layers left under it (mk5presentation::TurnedKey)
    size_t bytes=0,block_bytes=0;uint64_t clock=0;unsigned pending=0,pending_blocks=0;bool stop=false;
    std::unordered_set<uint64_t> offered;   // blocks whose context was handed (left at most once a session)
    // The contexts of blocks without a picture that no frame has shown yet: kept here, out of <folder>/pending, until a
    // frame shows the block (FindPiece). kHeld bytes at most, the one handed first leaving first: that block is left by
    // a later session that shows it. MK1's attract mode keeps 21 MB in 9,000 frames and 63 MB in 27,000, and showed a
    // block up to 71 MB of contexts after its own (plan 2026-12-04, F2 item 4).
    static constexpr size_t kHeld=size_t(128)<<20;
    std::unordered_map<uint64_t,Ask> held;std::deque<uint64_t> held_order;size_t held_bytes=0;
    // Diagnostics (the log): pictures dropped for the budget; draws of a fighter layer whose picture was still being read.
    std::unordered_set<uint64_t> reading;std::atomic<uint64_t> evicted{0},fighter_waits{0};   // read under stats_mutex: never wait on `mutex` there
    std::thread worker;
    static Art Read(IWICImagingFactory* factory,const std::filesystem::path& path,const Ask& ask,bool turn=false){
        if(!std::filesystem::exists(path))return nullptr;
        ComPtr<IWICBitmapDecoder> decoder;checked(factory->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&decoder),"8x fighter image");
        ComPtr<IWICBitmapFrameDecode> frame;checked(decoder->GetFrame(0,&frame),"8x fighter image frame");
        UINT w=0,h=0;checked(frame->GetSize(&w,&h),"8x fighter image size");
        if(w!=ask.large_w||h!=ask.large_h)return nullptr;
        ComPtr<IWICFormatConverter> convert;checked(factory->CreateFormatConverter(&convert),"WIC converter");
        checked(convert->Initialize(frame.Get(),GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom),"8x fighter BGRA");
        auto art=std::make_shared<mk5presentation::LargeFighter>();art->width=w;art->height=h;art->pixels.resize(size_t(w)*h);
        checked(convert->CopyPixels(nullptr,w*4,UINT(art->pixels.size()*4),reinterpret_cast<BYTE*>(art->pixels.data())),"8x fighter pixels");
        for(auto& pixel:art->pixels){   // colour times coverage: a file with more colour than coverage is cut to it
            const uint32_t alpha=pixel>>24;uint32_t cut=alpha<<24;
            for(unsigned shift=0;shift<24;shift+=8)cut|=std::min((pixel>>shift)&255,alpha)<<shift;
            pixel=cut;
        }
        if(turn)mk5presentation::Turn(art->pixels,w);
        if(ask.magic==mk5presentation::kRefinedMagic)mk5presentation::KeepArcade(*art,ask.argb,ask.width,ask.height);
        return art;
    }
    // The layer or block as the tool reads it (Ask). Whole or absent.
    void Leave(const std::wstring& name,const Ask& ask){
        if(ask.argb.empty())return;
        const auto directory=folder/L"pending",path=directory/(name+ask.ext),partial=directory/(name+L".tmp");
        auto& count=ask.magic==kPieceMagic?pending_blocks:pending;   // blocks never take a fighter layer's place
        if(count>=kPending||std::filesystem::exists(path))return;
        std::filesystem::create_directories(directory);
        {std::ofstream file(partial,std::ios::binary);
         const uint32_t head[3]={ask.magic,ask.width,ask.height};
         file.write(reinterpret_cast<const char*>(head),sizeof head);
         file.write(reinterpret_cast<const char*>(ask.argb.data()),std::streamsize(ask.argb.size()*4));
         file.close();
         if(!file){std::error_code ignored;std::filesystem::remove(partial,ignored);return;}}
        std::filesystem::rename(partial,path);++count;
    }
    // A block's context no frame has shown yet is kept (held) instead of left: true if it was.
    bool Hold(Ask& ask){
        if(ask.magic!=kPieceMagic||ask.argb.empty())return false;
        std::lock_guard<std::mutex> lock(mutex);
        if(shown.count(ask.key))return false;
        const uint64_t key=ask.key;
        held_bytes+=ask.argb.size()*4;held_order.push_back(key);held.emplace(key,std::move(ask));
        while(held_bytes>kHeld){   // a key FindPiece already took is no longer in `held`
            const auto oldest=held.find(held_order.front());held_order.pop_front();
            if(oldest!=held.end()){held_bytes-=oldest->second.argb.size()*4;held.erase(oldest);}
        }
        return true;
    }
    // Back under the budget, `key` kept (`mutex` held).
    void Fit(bool block,uint64_t key){
        for(auto& kept=block?block_bytes:bytes;kept>(block?kBlockBudget:kBudget);){
            auto oldest=known.end();
            for(auto entry=known.begin();entry!=known.end();++entry)
                if(entry->second.art&&entry->second.block==block&&entry->first!=key&&(oldest==known.end()||entry->second.used<oldest->second.used))oldest=entry;
            if(oldest==known.end())break;
            kept-=oldest->second.art->pixels.size()*4;known.erase(oldest);++evicted;   // asked for again when drawn again
        }
    }
    void Work(){
        const HRESULT com=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        ComPtr<IWICImagingFactory> factory;CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory));
        std::error_code failed;
        for(std::filesystem::directory_iterator file(folder/L"pending",failed),end;!failed&&file!=end;file.increment(failed))
            pending_blocks+=file->path().extension()==L".piece";
        pending=mk5presentation::PendingLayers(folder,kPending);
        std::unique_lock<std::mutex> lock(mutex);
        while(wake.wait(lock,[&]{return stop||!asked.empty()||!asked_blocks.empty();}),!stop){
            auto& queue=asked.empty()?asked_blocks:asked;
            Ask ask=std::move(queue.front());queue.pop_front();const uint64_t key=ask.key;
            lock.unlock();
            const auto named_as=[](uint64_t k){wchar_t text[17];swprintf(text,17,L"%016llx",static_cast<unsigned long long>(k));return std::wstring(text);};
            const auto name=named_as(key);
            Art art;
            // An unreadable picture or a full disk leaves the layer at 4x.
            const bool fine=ask.magic==mk5presentation::kRefinedMagic;const uint64_t turned=fine?mk5presentation::TurnedKey(ask.width,ask.height,ask.argb):key;
            const auto better=folder/(name+L"-2.png"),other=folder/(named_as(turned)+L"-2.png");std::error_code none;
            try{if(factory&&fine)art=Read(factory.Get(),better,ask);if(factory&&fine&&!art)art=Read(factory.Get(),other,ask,true);if(factory&&!art)art=Read(factory.Get(),folder/(name+L".png"),ask);
                if(ask.leave&&(fine?!std::filesystem::exists(better,none)&&!std::filesystem::exists(other,none):!art)&&!Hold(ask)){
                    if(turned<key)mk5presentation::Turn(ask.argb,ask.width);
                    Leave(named_as(std::min(key,turned)),ask);}}catch(...){}
            lock.lock();reading.erase(key);if(turned<key)named[key]=turned;
            if(!art)continue;
            const bool block=ask.magic==kPieceMagic;auto& kept=block?block_bytes:bytes;
            auto& mine=known[key];if(mine.art)kept-=mine.art->pixels.size()*4;
            mine.art=art;mine.block=block;mine.made=false;kept+=art->pixels.size()*4;
            Fit(block,key);
        }
        lock.unlock();factory.Reset();
        if(SUCCEEDED(com))CoUninitialize();
    }
    // <folder>/seen.txt, lines "<key> <frames>": every session's frames per layer added up. The tool draws the most seen
    // pending layers first and the launcher shows the share of those frames that already have a picture.
    void Count()const{
        const auto path=folder/L"seen.txt",partial=folder/L"seen.tmp";
        std::unordered_map<uint64_t,uint64_t> total;
        for(const auto& [key,frames]:shown){const auto other=named.find(key);total[other==named.end()?key:other->second]+=frames;}
        {std::ifstream old(path);std::string key;uint64_t frames=0;
         while(old>>key>>frames)total[std::strtoull(key.c_str(),nullptr,16)]+=frames;}
        {std::ofstream file(partial,std::ios::binary);char line[48];
         for(const auto& [key,frames]:total){
             const int size=std::snprintf(line,sizeof line,"%016llx %llu\n",static_cast<unsigned long long>(key),static_cast<unsigned long long>(frames));
             file.write(line,size);
         }
         file.close();if(!file){std::error_code ignored;std::filesystem::remove(partial,ignored);return;}}
        std::error_code failed;std::filesystem::rename(partial,path,failed);
    }
public:
    explicit LargeStore(std::filesystem::path where):folder(std::move(where)),worker([this]{Work();}){}
    bool Fine()const{return refined;}   // The fighters' refined pictures, of whole poses (JoinPieces)
    std::pair<uint64_t,uint64_t> Counters()const{return {evicted.load(),fighter_waits.load()};}
    ~LargeStore(){
        {std::lock_guard<std::mutex> lock(mutex);stop=true;}wake.notify_one();worker.join();
        if(!shown.empty())try{Count();}catch(...){}   // a full disk loses this session's counts, nothing else
    }
    bool New(const mk5presentation::FighterLayer& layer){const auto key=mk5presentation::LayerKey(layer);std::lock_guard<std::mutex> lock(mutex);return !known.count(key);}   // no call of Find for it yet (FindAll)
    // The layer's picture if it is in memory, else one made here (StandIn). The first call for a layer asks the worker for it.
    // whole: not cut by the frame's edge (mk5presentation::kCutFrames).
    Art Find(const mk5presentation::FighterLayer& layer,bool whole=true){
        constexpr unsigned border=2*mk5presentation::fighter_margin,scale=mk5presentation::large_scale;
        const auto key=mk5presentation::LayerKey(layer);
        std::unique_lock<std::mutex> lock(mutex);
        const auto [entry,fresh]=known.try_emplace(key);
        const bool leave=++shown[key]>=mk5presentation::kCutFrames||whole||!refined;
        if(fresh||(leave&&!entry->second.left)){asked.push_back({key,refined?mk5presentation::kRefinedMagic:kLayerMagic,L".layer",layer.width,layer.height,(layer.width+border)*scale,(layer.height+border)*scale,layer.pixels,leave});reading.insert(key);wake.notify_one();}
        else if(entry->second.made&&reading.count(key))++fighter_waits;
        entry->second.used=++clock;entry->second.left=leave||entry->second.left;
        if(!fresh)return entry->second.art;
        lock.unlock();auto made=mk5presentation::StandIn(layer);lock.lock();
        auto& mine=known[key];if(!mine.art&&made){mine.art=made;mine.made=true;bytes+=made->pixels.size()*4;Fit(false,key);}   // the worker may have been faster
        return mine.art;
    }
    // A scenery block's picture (width, height: its art's) if it is in memory; the first call asks the worker for it.
    Art FindPiece(uint64_t key,unsigned width,unsigned height){
        constexpr unsigned border=2*mk5presentation::fighter_margin,scale=mk5presentation::large_scale;
        std::lock_guard<std::mutex> lock(mutex);
        const auto [entry,fresh]=known.try_emplace(key);
        if(fresh){asked_blocks.push_back({key,kPieceMagic,L".piece",0,0,(width+border)*scale,(height+border)*scale,{}});wake.notify_one();}
        if(auto kept=held.extract(key)){   // the first frame that shows a block whose context was kept: the worker leaves it now
            held_bytes-=kept.mapped().argb.size()*4;asked_blocks.push_back(std::move(kept.mapped()));wake.notify_one();
        }
        entry->second.used=++clock;++shown[key];
        return entry->second.art;
    }
    // A block's context, handed by the game once a session (on the producer's thread, before a frame asks for the block):
    // its picture is read, or the context left for the tool once a frame shows the block (Hold).
    void Offer(mk5draw::Context&& context){
        constexpr unsigned border=2*mk5presentation::fighter_margin,scale=mk5presentation::large_scale,around=2*mk5draw::kBorder;
        if(context.width<=around||context.height<=around)return;
        std::lock_guard<std::mutex> lock(mutex);
        const auto entry=known.try_emplace(context.key).first;   // asked before its context came: left now
        if(entry->second.art||!offered.insert(context.key).second)return;
        asked_blocks.push_back({context.key,kPieceMagic,L".piece",context.width,context.height,(context.width-around+border)*scale,
                         (context.height-around+border)*scale,std::move(context.argb)});
        wake.notify_one();
    }
};
// The user's own frame (custom_bezel/<game>/bezel.png, never shipped): scaled to fit the output, transparent where the
// screen is. The game takes the largest centred 4:3 rectangle inside the transparent area; `tv` receives that rectangle.
std::vector<uint32_t> load_user_bezel(const std::wstring& path,mk5bezel::Tv& tv){
    const HRESULT com=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    struct Uninit{bool on;~Uninit(){if(on)CoUninitialize();}} uninit{SUCCEEDED(com)};
    ComPtr<IWICImagingFactory> factory;checked(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)),"WIC factory");
    ComPtr<IWICBitmapDecoder> decoder;checked(factory->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&decoder),"custom frame image");
    ComPtr<IWICBitmapFrameDecode> frame;checked(decoder->GetFrame(0,&frame),"custom frame image frame");
    UINT iw=0,ih=0;checked(frame->GetSize(&iw,&ih),"custom frame size");
    if(!iw||!ih||iw>16384||ih>16384)throw std::runtime_error("custom frame image must be 1 to 16384 pixels per side");
    const double s=std::min(double(tv.width)/iw,double(tv.height)/ih);
    const UINT sw=std::max(1u,UINT(std::lround(iw*s))),sh=std::max(1u,UINT(std::lround(ih*s)));
    ComPtr<IWICFormatConverter> convert;checked(factory->CreateFormatConverter(&convert),"WIC converter");
    checked(convert->Initialize(frame.Get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom),"custom frame BGRA");
    ComPtr<IWICBitmapScaler> scaler;checked(factory->CreateBitmapScaler(&scaler),"WIC scaler");
    checked(scaler->Initialize(convert.Get(),sw,sh,WICBitmapInterpolationModeFant),"custom frame scale");
    std::vector<uint32_t> art(size_t(sw)*sh);checked(scaler->CopyPixels(nullptr,sw*4,UINT(art.size()*4),reinterpret_cast<BYTE*>(art.data())),"custom frame pixels");
    std::vector<uint32_t> pixels(size_t(tv.width)*size_t(tv.height),0xff000000u);
    const int ox=(tv.width-int(sw))/2,oy=(tv.height-int(sh))/2;int l=tv.width,t=tv.height,r=0,b=0;
    for(UINT y=0;y<sh;++y)for(UINT x=0;x<sw;++x){
        const uint32_t p=art[size_t(y)*sw+x];auto& out=pixels[size_t(oy+int(y))*size_t(tv.width)+size_t(ox+int(x))];
        if((p>>24)<128){out=0;l=std::min(l,ox+int(x));t=std::min(t,oy+int(y));r=std::max(r,ox+int(x)+1);b=std::max(b,oy+int(y)+1);}
        else out=0xff000000u|(p&0xffffff); // premultiplied: the frame over black
    }
    if(r<=l||b<=t)throw std::runtime_error("custom frame image has no transparent screen area");
    const int h=std::min(b-t,(r-l)*3/4),w=h*4/3;
    tv.left=l+(r-l-w)/2;tv.right=tv.left+w;tv.top=t+(b-t-h)/2;tv.bottom=tv.top+h;tv.radius=0;
    return pixels;
}
// The loading picture (docs/assets/brand/triunit-loading.png in a folder above the game's executable), opaque on black.
// Never an error: without it the window opens black.
struct Loading{
    std::vector<uint32_t> pixels;int width=0,height=0;
    struct Place{RECT art,bar;};
    Place place(const RECT& client)const{
        const int w=std::max(1,int(client.right)*42/100),h=std::max(1,w*height/std::max(1,width)),bar=w/4,thick=std::max(2,w/300);
        const int x=(int(client.right)-w)/2,y=(int(client.bottom)-h)/2,below=y+h+w/60,left=(int(client.right)-bar)/2;
        return {{x,y,x+w,y+h},{left,below,left+bar,below+thick}};
    }
    void load(){
        const HRESULT com=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        struct Uninit{bool on;~Uninit(){if(on)CoUninitialize();}} uninit{SUCCEEDED(com)};
        std::wstring exe(32768,L'\0');exe.resize(GetModuleFileNameW(nullptr,exe.data(),DWORD(exe.size())));
        std::filesystem::path file;std::error_code failed;
        for(auto at=std::filesystem::path(exe).parent_path();;at=at.parent_path()){
            file=at/L"docs/assets/brand/triunit-loading.png";
            if(std::filesystem::is_regular_file(file,failed))break;
            if(at==at.parent_path())return;
        }
        ComPtr<IWICImagingFactory> factory;ComPtr<IWICBitmapDecoder> decoder;ComPtr<IWICBitmapFrameDecode> frame;ComPtr<IWICFormatConverter> convert;UINT w=0,h=0;
        if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)))||
           FAILED(factory->CreateDecoderFromFilename(file.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&decoder))||
           FAILED(decoder->GetFrame(0,&frame))||FAILED(frame->GetSize(&w,&h))||!w||!h||w>8192||h>8192||
           FAILED(factory->CreateFormatConverter(&convert))||
           FAILED(convert->Initialize(frame.Get(),GUID_WICPixelFormat32bppBGR,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))return;
        std::vector<uint32_t> read(size_t(w)*h);
        if(SUCCEEDED(convert->CopyPixels(nullptr,w*4,UINT(read.size()*4),reinterpret_cast<BYTE*>(read.data())))){pixels=std::move(read);width=int(w);height=int(h);}
    }
    // The picture and, under it, a bar whose light part travels. No pixel is painted twice, so the bar does not flicker.
    void paint(HDC dc,const RECT& client)const{
        const auto fill=[&](const RECT& r,COLORREF color){SetDCBrushColor(dc,color);FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));};
        if(!pixels.empty()){
            const auto [art,bar]=place(client);
            if(RectVisible(dc,&art)){
                BITMAPINFO info{};info.bmiHeader.biSize=sizeof(info.bmiHeader);info.bmiHeader.biWidth=width;info.bmiHeader.biHeight=-height;
                info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
                SetStretchBltMode(dc,HALFTONE);SetBrushOrgEx(dc,0,0,nullptr);
                StretchDIBits(dc,art.left,art.top,art.right-art.left,art.bottom-art.top,0,0,width,height,pixels.data(),&info,DIB_RGB_COLORS,SRCCOPY);
            }
            const LONG size=bar.right-bar.left,lit=size/3,at=bar.left-lit+LONG((size+lit)*LONGLONG(GetTickCount64()%1500)/1500);
            const LONG from=std::max(bar.left,at),to=std::min(bar.right,at+lit);
            fill({bar.left,bar.top,from,bar.bottom},RGB(58,14,12));fill({from,bar.top,to,bar.bottom},RGB(255,60,48));fill({to,bar.top,bar.right,bar.bottom},RGB(58,14,12));
            ExcludeClipRect(dc,art.left,art.top,art.right,art.bottom);ExcludeClipRect(dc,bar.left,bar.top,bar.right,bar.bottom);
        }
        fill(client,RGB(0,0,0));
    }
};
}
BootDiInputs Mk5KeyboardInputs(const std::array<bool,256>& keys,BootDiInputs base){
    struct Mapping{unsigned key,bit;};
    constexpr Mapping map[]={{VK_UP,0},{VK_DOWN,1},{VK_LEFT,2},{VK_RIGHT,3},{'A',4},{'S',5},{'D',6},
        {'I',8},{'K',9},{'J',10},{'L',11},{'F',12},{'G',13},{'H',14},
        {'5',16},{'6',17},{'1',18},{'2',21},{'V',25},{'B',26},{'Z',28},{'X',29}};
    for(auto m:map)if(keys[m.key])base.in01&=~(1u<<m.bit);
    return base;
}
struct Mk5Window::Impl {
    // The PCM/game producer never services modal loops or waits on GPU Present.
    std::thread ui,compositor;
    std::atomic<HWND> hwnd{nullptr};
    std::atomic<bool> running{true},exclusive{false};
    std::atomic<bool> focused{false};
    mutable mk5pad::Devices pads;
    mk5controls::Config controls;std::array<mk5controls::Socd,2> socd{};
    mutable std::atomic<unsigned> controller_count{0};
    std::mutex stats_mutex;mk5timing::Stats producer_timing,display_timing,prepare_timing;
    // The producer's own work per frame (from one Present's end to the next one's start: the game, its audio, its inputs)
    // and the frames that reached Present after their deadline. A frame's work over the native 18.28 ms is a late frame
    // whatever the display does.
    mk5timing::Stats work_timing;LONGLONG work_from=0;uint64_t late_frames=0;bool producer_raised=false;OwnCore own_core;
    // The frame's work by section (Mark), each section's worst and total; a frame over 25 ms is written to stderr.
    LONGLONG mark_at=0;bool marked=false;unsigned hitch_lines=0;ULONG64 cycles_from=0,cycles_sum=0;LONGLONG cycles_ticks=0;   // the thread's own CPU cycles: low MHz in a long frame = blocked, not computing
    std::array<LONGLONG,Mk5Window::kSections> section_ticks{},section_max{},section_sum{};
    bool bezel=true,fullscreen=true,fill=false,legacy_pacing=false,high_refresh=false,tearing=false,immediate_headroom=false;
    unsigned across=4,down=3;   // the frame's physical aspect (Mk5Window)
    int sync_mode=1,color_mode=0,brightness=100;
    unsigned scalefx_amount=0,scale_mode=0,cas_amount=0,bilateral_amount=0;
    bool smaa_enabled=false;
    // HDR: 0 off, 1 when Windows has HDR on for this monitor, 2 always (validation). The frame is drawn to `scene` exactly as
    // in SDR, then one pass encodes it to HDR10 in the back buffer.
    // shortcut: decided when the window opens; turning Windows HDR on or off mid-game takes effect on the next start.
    unsigned hdr_mode=0,paper_setting=0,peak_setting=0,highlight_setting=0;
    bool hdr=false;mk5hdr::Settings hdr_settings;std::array<int,4> hdr_picture{};
    // ARCADE in HDR: the frame's emissive mask (mk5_hdr.hpp), its size (0: none this frame) and, when validating, a copy.
    ComPtr<ID3D12Resource> emissive_texture,emissive_upload;D3D12_PLACED_SUBRESOURCE_FOOTPRINT emissive_layout{};bool emissive_ready=false,emissive_pending=false;
    unsigned emissive_width=0,emissive_height=0;std::vector<uint8_t> emissive_shown;
    std::atomic<int> hdr_state{0}; // 0 off, 1 HDR10, 2 Windows SDR, 3 unsupported
    ComPtr<ID3D12Resource> scene,hdr_readback;ComPtr<ID3D12PipelineState> hdr_pipeline;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT hdr_readback_layout{};
    std::atomic<uint64_t> hdr_validation_frames{0},hdr_validation_mismatches{0};
    mk5video::Sampling filter=mk5video::Sampling::nearest;
    std::shared_ptr<mk5sfx::Pipeline> scalefx;
    std::shared_ptr<mk5smaa::Pipeline> smaa;
    mk5sfx::Capture source_capture;
    UINT swap_flags=DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
    HANDLE frame_ready=nullptr,refresh_timer=nullptr;bool present_slot=false;mk5timing::Cadence repeat_clock;
    std::atomic<unsigned> frame_queue_limit{0};
    std::atomic<uint64_t> repeats{0},occluded_presents{0};
    std::array<std::atomic<bool>,256> keys{};
    std::mutex request_mutex;std::vector<Mk5Window::StateRequest> state_requests;
    std::atomic<uint64_t> frames{0},events{0},displayed{0},coalesced{0},toggles{0},mode_errors{0};
    std::atomic<uint32_t> last_mode_error{0};
    std::atomic<uint32_t> last_present_result{0};
    std::atomic<uint64_t> move_enter{0},move_exit{0},max_present_ms{0};
    std::mutex state_mutex,frame_mutex;
    std::condition_variable ready_cv;
    bool ready=false;std::string failure;
    struct Frame {
        std::vector<uint32_t> pixels,backdrop,scaled,overlay;
        std::vector<uint8_t> emissive;   // per frame pixel, 1 over an emissive pen (mk5look23::kEmit*; empty: none)
        mk5presentation::FighterFrame fighters;
        std::vector<mk5presentation::LargeTile> tiles;   // the fighters drawn at 8x (prepare_frame)
        std::vector<mk5presentation::LargeTile> over;   // what lies over a stage painted on the GPU: one tile, the 4x frame (mostly empty); else scaled
        mk5draw::Frame draws;mk5presentation::PieceFrame pieces;   // the scenery drawn at 8x (MK1_SCENERY_8X)
        unsigned width=0,height=0;
        bool ready=false,scenery=false,actors=false,painted=false,lights=false;   // painted: its stage is the GPU's; lights: a layer of it is one (prepare_frame)
    } pending,prepared,staged;
    HANDLE wake=nullptr,pace_timer=nullptr,compose_wake=nullptr;
    LONGLONG frequency=0,interval=0,next_due=0;
    mk5timing::AheadGuard ahead_guard;
    // 8x guard (Present, issue #34): the frames of the last 8 late frames; while testing or stopped the fighters are drawn
    // at 4x. guard: 0 armed, 1 testing, 2 stopped (4x kept), 3 restored (8x, no further test).
    std::array<uint64_t,8> late_at{};size_t late_next=0;std::atomic<bool> large_stopped{false};unsigned guard=0,guard_late=0;uint64_t guard_at=0;
    // One UI-owned submission at a time. The producer never waits on a GPU fence.
    ComPtr<ID3D12Device> device;ComPtr<ID3D12CommandQueue> queue;
    // At the display's rate (ahead) the picture is painted off the screen, on a queue of its own (paint_queue), and the window's
    // queue, which goes before it, only copies the newest finished picture: a new frame no longer holds the display's next refresh.
    // Otherwise paint_queue is the window's own and draw() paints its image.
    bool ahead=false;ComPtr<ID3D12CommandQueue> paint_queue;std::array<ComPtr<ID3D12Resource>,2> pictures;std::array<UINT64,2> picture_shown{};
    int picture=-1,painting=-1;bool picture_new=false;LONGLONG paint_cost=0;   // the newest finished one, the one being painted (-1: none), whether it is still to be shown; the window thread's time for one
    ComPtr<ID3D12CommandAllocator> show_allocator;ComPtr<ID3D12GraphicsCommandList> show_commands;ComPtr<ID3D12Fence> show_fence;UINT64 show_value=0;
    ComPtr<IDXGISwapChain3> swap;
    ComPtr<ID3D12DescriptorHeap> rtv_heap,srv_heap;
    std::array<ComPtr<ID3D12Resource>,2> targets;
    ComPtr<ID3D12Resource> texture,upload_buffer,readback;
    ComPtr<ID3D12Resource> stage_texture,stage_upload;
    // The stages painted on the GPU (mk5_stage_gpu.hpp): MK1's Remastered frames, not while the picture is validated against the CPU's (MK1_STAGE_GPU=1 there: the tests').
    std::unique_ptr<mk5stagegpu::Pipeline> stage_gpu;bool stage_gpu_wanted=false,stage_gpu_shown=false,stage_gpu_guarded=true;mk5stagegpu::Ladder stage_ladder;std::wstring stage_shot;std::atomic<unsigned> stage_gpu_us{0},stage_painted{0};std::atomic<float> stage_gpu_rung{1};   // MK1_STAGE_SHOT=<file>: each frame as shown: width, height, 32-bit rows (diagnostics)
    std::array<ComPtr<ID3D12Resource>,2> prefiltered;
    ComPtr<ID3D12Resource> bezel_texture,bezel_upload;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT bezel_upload_layout{};
    std::vector<uint32_t> bezel_pixels;mk5bezel::Tv tv;bool bezel_dirty=false;std::wstring bezel_image;
    ComPtr<ID3D12Resource> overlay_texture,overlay_upload;D3D12_PLACED_SUBRESOURCE_FOOTPRINT overlay_layout{};
    // The pause (Pump): asked by the key's presses and the button's; the word is made by the game's thread before `paused` is set.
    std::atomic<unsigned> pause_presses{0};std::atomic<bool> paused{false};bool pause_button=false,pause_drawn=false;mk5pause::Picture pause_word;
    bool overlay_ready=false,overlay_pending=false,overlay_shown=false;mk5training::History history;
    mk5stage::ArenaNotice arena_notice{mk5pause::source.remastered&&mk5stage::ArenaMask(mk5pause::source.game)};
    // The 8x fighters: a texture of the whole frame at 8x that receives only the fighters' drawn parts. large_boxes: those in
    // the upload buffer; large_copies: the boxes the texture has not received yet (emptied parts and new ones). over_*: the same of
    // the 4x picture while the GPU paints the stage under it.
    std::unique_ptr<LargeStore> large_store;
    mk5presentation::HudPictures hud_pictures,screen_text;   // F3: the HUD's 8x pictures by content (the composing thread's)
    mk5select::Maker select_maker;   // the select screen's sheet (the composing thread's)
    mk5presentation::ScreenPictures screen_pictures;   // F5: pictures on screens outside a fight (the composing thread's)
    ComPtr<ID3D12Resource> large_texture,large_upload;D3D12_PLACED_SUBRESOURCE_FOOTPRINT large_layout{};
    std::vector<mk5presentation::LargeBox> large_boxes,large_copies,over_boxes,over_copies;bool large_ready=false,large_shown=false;
    std::vector<mk5presentation::LargeTile> validation_large;
    // The scenery at 8x (mk5_pieces_8x.hpp; MK1_SCENERY_8X=1 with MK1_FIGHTERS_8X): the blocks' pictures in an atlas kept on
    // the GPU, filled as blocks show and started over when full; per frame the writers' map and the placements.
    bool scenery_8x=false,pieces_shown=false,atlas_ready=false,writer_ready=false,place_ready=false,shadow_ready=false;
    ComPtr<ID3D12Resource> atlas,atlas_upload,writer_texture,writer_upload,place_texture,place_upload,shadow_texture,shadow_upload;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT writer_layout{},place_layout{},shadow_layout{};
    // Per side of the atlas (mk5presentation::Shelve): 0 the blocks', 1 the HUD's.
    std::array<std::map<const mk5presentation::LargeFighter*,std::pair<int,int>>,2> atlas_at;      // a picture's place in the atlas
    std::array<std::vector<std::shared_ptr<const mk5presentation::LargeFighter>>,2> atlas_held;    // the pictures it holds (kept alive)
    struct AtlasCopy{UINT64 offset;UINT pitch,width,height;int x,y;};std::vector<AtlasCopy> atlas_copies;
    std::array<mk5presentation::AtlasShelf,2> shelf;
    static constexpr UINT kAtlas=8192;static constexpr UINT64 kAtlasUpload=UINT64(96)<<20;
    mk5presentation::PieceFrame validation_pieces;
    std::atomic<uint64_t> stain_pixels{0},stain_shown{0};   // F4: floor stain pixels given an 8x picture, of those shown
    std::atomic<uint64_t> screen_pixels{0},screen_offered{0},screen_blocks{0};   // F5: pixels outside a fight given a screen picture; contexts left by it, by the screens' blocks
    // F6, the fades (prepare_frame): frames, pixels, lawful, at_8x, fighter_4x, fighter_8x, slots, slots_lawful, pixels and
    // at_8x by class; fade_validation_frames: frames validated with a faded picture drawn.
    std::array<std::atomic<uint64_t>,20> fade_count{};std::atomic<uint64_t> fade_validation_frames{0},cycle_validation_frames{0};bool faded_shown=false,cycled_shown=false,fade_8x=true;   // cycle: frames validated with a palette cycle's picture drawn
    // What stays at 4x (prepare_frame, with the validation): [fight 0/1][class 0..5][kLeft*] pixels whose last writer is a
    // draw, and the frames counted.
    enum Left : unsigned { kLeftAll, kLeft8x, kLeftScaled, kLeftScaledPacked, kLeftScaledUp, kLeftUnlawful, kLeftOther, kLeftNoKey, kLeftWaiting, kLeftCycle, kLefts };   // cycle: in a palette cycle, another phase or a moved entry shown
    std::array<std::atomic<uint64_t>,2*6*kLefts+1> left_count{};
    std::atomic<uint64_t> hud_pixels{0},hud_made{0};
    // The HUD mask against the record (validation): frames, the record's HUD pixels in a fight, marked not HUD there (of
    // them: a fixed draw or fill of the band whose slot holds no ROM palette the record sees), HUD not marked, marked
    // outside the record's fight (of them: the HUD's draws); per frame with a mismatch its count and first pixel.
    std::array<std::atomic<uint64_t>,7> hud_check{};std::array<std::atomic<uint64_t>,8*16> hud_fade{};   // validation: the HUD's pixels by kind and fade (the mask's bits 1..3, 4..7)
    std::string hud_samples;   // F3: of piece_pixels, the HUD's (mk5_hud_8x.hpp); HUD pictures made
    std::atomic<uint64_t> piece_frames{0},piece_validation_frames{0},piece_pixels{0},piece_shown_pixels{0},shadow_pixels{0},shadow_seen{0},pieces_unscaled{0};   // unscaled: pieces in a frame the shader shows at 4x (no stage texture)
    // MK1_SHOT_8X=<record serial>|<file>: with MK1_GRAPHICS_VALIDATE=1, that frame's picture at 8x (the stage, the scenery
    // and the fighters as the shader lays them, by the validation's reference) saved as a binary PPM. Diagnostics only.
    // Several serials (a,b,...|<file>): <file>.<serial> each. A frame with no record: its number among the frames prepared.
    std::vector<uint64_t> shot_serials;std::wstring shot_path,shot_name;bool shot_pending=false;uint64_t prepared_count=0;
    uint64_t hud_hash=14695981039346656037ull,hud_hash_frames=0;   // validation: the HUD's output, all frames (prepare_frame)
    mk5presentation::HudPictures hud_reference,screen_reference;uint64_t hud_reference_diffs=0;   // validation: each frame's HUD made whole (no memo, no base) against the product's
    std::string hud_frames;   // validation: the fight frames whose HUD fades or lies over a fighter (number:least fade:HUD pixels over a fighter's)
    std::vector<uint32_t> shot_pixels;std::vector<uint8_t> shot_cut;   // the shot's frame at 1x, and its pixels within 2 of another writer's
    std::atomic<uint64_t> large_frames{0},large_validation_frames{0};
    // The draw record (mk5_draw_record.hpp): frames presented with one, and their pixels per last writer.
    std::atomic<uint64_t> draw_frames{0};std::array<std::atomic<uint64_t>,6> draw_pixels{};
    std::vector<uint32_t> validation_overlay;   // the training overlay of the validated frame, blended by the reference
    ComPtr<ID3D12CommandAllocator> allocator;ComPtr<ID3D12GraphicsCommandList> commands;
    ComPtr<ID3D12RootSignature> root;ComPtr<ID3D12PipelineState> pipeline;
    ComPtr<ID3D12PipelineState> bezel_pipeline,prefilter_pipeline,overlay_pipeline;
    ComPtr<ID3D12Fence> fence;HANDLE fence_event=nullptr;
    UINT rtv_stride=0;UINT64 fence_value=0;bool in_flight=false,texture_ready=false,upload_pending=false,scaled_ready=false;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT upload_layout{},readback_layout{};
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT stage_layout{};
    bool validate_graphics=false;
    bool stage_scaled=false,scenery_scaled=false,fighters_scaled=false,stage_texture_ready=false;
    bool plain_validated=false;
    std::atomic<uint64_t> stage_frames{0},stage_validation_frames{0},fighter_frames{0},fighter_validation_frames{0};
    mk5crt::Settings crt;
    std::atomic<unsigned> reported_source_width{0},reported_source_height{0};
    std::atomic<unsigned> viewport_width{0},viewport_height{0};
    // What the window was given (resize_buffers): the swap chain, the monitor as the window sees it, its display mode and DPI.
    std::atomic<int> viewport_x{0},viewport_y{0};
    std::atomic<unsigned> surface_width{0},surface_height{0},monitor_width{0},monitor_height{0},mode_width{0},mode_height{0},mode_hz{0},dpi{0};
    // The display's own refresh count over the session (DXGI frame statistics): raw, for the final report. No verdict on
    // VRR: a fixed screen counts at its mode's rate; one following the game counts slower (not provable on every setup).
    UINT refresh_first=0,refresh_last=0;LONGLONG refresh_from=0,refresh_to=0;
    std::atomic<bool> dpi_aware{false};
    std::atomic<bool> source_aspect{false};
    std::atomic<bool> crt_integer_vertical{false};
    std::atomic<uint64_t> draw_fence_us{0},draw_fence_max_us{0};
    std::atomic<uint64_t> gpu_reuse_wait_max_us{0};
    std::vector<uint32_t> validation_source,validation_stage;
    std::atomic<uint64_t> validation_frames{0},validation_mismatches{0};
    std::atomic<uint64_t> validation_bezel_pixels{0},validation_image_hash{0},validation_subtexel_pixels{0};
    std::atomic<unsigned> validation_max_error{0};
    void settings(){
        auto read=[](const char* name){char value[64]{};SetLastError(ERROR_SUCCESS);DWORD n=GetEnvironmentVariableA(name,value,sizeof(value));
            if(!n){if(GetLastError()==ERROR_ENVVAR_NOT_FOUND)return std::string();throw std::runtime_error(std::string(name)+" must not be empty");}
            if(n>=sizeof(value))throw std::runtime_error(std::string(name)+" is too long");
            return std::string(value,n);};
        const auto sampling=read("MK1_FILTER");
        const auto& names=mk5video::sampling_names;
        const auto found=std::find(names.begin(),names.end(),sampling);
        if(!sampling.empty()&&found==names.end())throw std::runtime_error("MK1_FILTER must be nearest, linear, sharp-bilinear or bicubic");
        if(!sampling.empty())filter=mk5video::Sampling(found-names.begin());
        const auto percent=[&](const char* key){
            const auto value=read(key);
            if(value.empty())return 0u;
            if(value.size()>3||value.find_first_not_of("0123456789")!=std::string::npos||std::stoul(value)>100)
                throw std::runtime_error(std::string(key)+" must be an integer from 0 to 100");
            return unsigned(std::stoul(value));
        };
        scalefx_amount=percent("MK1_SCALEFX");cas_amount=percent("MK1_CAS");bilateral_amount=percent("MK1_BILATERAL");
        const auto scale=read("MK1_SCALE_MODE");
        if(!scale.empty()){
            if(scale.size()!=1||scale.front()<'0'||scale.front()>'5')throw std::runtime_error("MK1_SCALE_MODE must be an integer from 0 to 5");
            scale_mode=unsigned(scale.front()-'0');
        }
        crt.load(read);
        auto option=[&](const char* name,const std::string& fallback){auto v=read(name);return v.empty()?fallback:v;};
        const auto sync=option("MK1_SYNC","vrr");
        if(sync!="vrr"&&sync!="vsync"&&sync!="immediate")throw std::runtime_error("MK1_SYNC must be vrr, vsync or immediate");
        sync_mode=sync=="vsync"?0:(sync=="vrr"?1:2);
        auto boolean=[&](const char* name,bool fallback){const auto v=option(name,fallback?"1":"0");if(v!="0"&&v!="1")throw std::runtime_error(std::string(name)+" must be 0 or 1");return v=="1";};
        smaa_enabled=boolean("MK1_SMAA",false);
        bezel=boolean("MK1_BEZEL",true);fullscreen=boolean("MK1_FULLSCREEN",true);fill=boolean("MK1_FILL",false);high_refresh=boolean("MK1_HIGH_REFRESH",false);
        legacy_pacing=boolean("MK1_DIAGNOSTIC_LEGACY_PACING",false);
        const auto palette=option("MK1_COLOR","original");if(palette!="original"&&palette!="arcade"&&palette!="warm")throw std::runtime_error("MK1_COLOR must be original, arcade or warm");color_mode=palette=="arcade"?1:(palette=="warm"?2:0);
        const auto light=option("MK1_BRIGHTNESS","100");if(light!="80"&&light!="90"&&light!="100"&&light!="110"&&light!="120")throw std::runtime_error("MK1_BRIGHTNESS must be 80, 90, 100, 110 or 120");brightness=std::stoi(light);
        const auto validation=read("MK1_GRAPHICS_VALIDATE");
        {const auto asked=read("MK1_STAGE_GPU");stage_gpu_wanted=mk5stage::gpu_width&&asked!="0"&&(validation!="1"||asked=="1");stage_gpu_guarded=asked!="1";const auto shot=read("MK1_STAGE_SHOT");stage_shot.assign(shot.begin(),shot.end());}
        if(!validation.empty() && validation!="0" && validation!="1")throw std::runtime_error("MK1_GRAPHICS_VALIDATE must be 0 or 1");
        validate_graphics=validation=="1";
        std::wstring image(32768,L'\0');image.resize(GetEnvironmentVariableW(L"MK1_BEZEL_IMAGE",image.data(),DWORD(image.size())));
        bezel_image=image.size()<32768?image:std::wstring();
        // MK1_FIGHTERS_8X: the folder of the fighters' 8x versions (LargeStore); absent: every fighter is drawn at 4x.
        image.assign(32768,L'\0');image.resize(GetEnvironmentVariableW(L"MK1_FIGHTERS_8X",image.data(),DWORD(image.size())));
        if(!image.empty()&&image.size()<32768)large_store=std::make_unique<LargeStore>(image);
        // F2 of plan 2026-11-30: off unless asked. TRIUNIT_SCENERY_8X: the same switch under a name the launcher lets through
        // (it drops every inherited MK1_*): the play test of 06/12, until the launcher has the option.
        scenery_8x=large_store&&(read("MK1_SCENERY_8X")=="1"||read("TRIUNIT_SCENERY_8X")=="1");
        fade_8x=read("MK1_FADE_8X")!="0";   // F6, the fades at 8x: on; "0" as before F6 (diagnostics, the comparison)
        image.assign(32768,L'\0');image.resize(GetEnvironmentVariableW(L"MK1_SHOT_8X",image.data(),DWORD(image.size())));
        if(const auto bar=image.find(L'|');bar!=std::wstring::npos&&image.size()<32768){for(const wchar_t* c=image.c_str();*c&&*c!=L'|';){wchar_t* e=nullptr;shot_serials.push_back(std::wcstoull(c,&e,10));c=*e==L','?e+1:e;if(e==c&&*c!=L'|')break;}shot_path=image.substr(bar+1);}
        // MK1_CONTROLS: the launcher's player controls (mk5controls::format); absent: the original layout.
        std::string text(4096,'\0');text.resize(GetEnvironmentVariableA("MK1_CONTROLS",text.data(),DWORD(text.size())));
        if(!text.empty()&&(text.size()>=4096||!mk5controls::parse(text,controls)))throw std::runtime_error("MK1_CONTROLS is invalid");
        const auto mode=option("MK1_HDR","off");
        if(mode!="off"&&mode!="auto"&&mode!="force")throw std::runtime_error("MK1_HDR must be off, auto or force");
        hdr_mode=mode=="off"?0:(mode=="auto"?1:2);
        const auto nits=[&](const char* key,unsigned low,unsigned high){
            const auto v=option(key,"auto");if(v=="auto")return 0u;
            if(v.size()>5||v.find_first_not_of("0123456789")!=std::string::npos||std::stoul(v)<low||std::stoul(v)>high)
                throw std::runtime_error(std::string(key)+" must be auto or "+std::to_string(low)+" to "+std::to_string(high));
            return unsigned(std::stoul(v));
        };
        paper_setting=nits("MK1_HDR_PAPER_WHITE",80,480);peak_setting=nits("MK1_HDR_PEAK",400,10000);
        highlight_setting=percent("MK1_HDR_HIGHLIGHTS");
    }
    Loading loading;std::thread loading_bar;std::atomic<bool> loaded{false};   // painted by GDI until the first Present, which replaces it
    void end_loading(){loaded=true;if(loading_bar.joinable())loading_bar.join();}
    unsigned image_width=0,image_height=0;UINT target_width=0,target_height=0;
    bool resize=true,repaint=false,toggle=false,leave_exclusive=false,switching_mode=false,placement_saved=false,close_requested=false;
    WINDOWPLACEMENT placement{};
    LONG_PTR window_style=WS_OVERLAPPEDWINDOW;
    ULONGLONG exit_deadline=0,occluded_retry=0;
    ~Impl(){if(wake)CloseHandle(wake);if(pace_timer)CloseHandle(pace_timer);if(compose_wake)CloseHandle(compose_wake);if(refresh_timer)CloseHandle(refresh_timer);if(fence_event)CloseHandle(fence_event);if(frame_ready)CloseHandle(frame_ready);}
    void clear_keys(){for(auto& key:keys)key=false;++events;}
    static LRESULT CALLBACK proc(HWND window,UINT message,WPARAM key,LPARAM value){
        auto* self=reinterpret_cast<Impl*>(GetWindowLongPtrW(window,GWLP_USERDATA));
        if(message==WM_NCCREATE){self=static_cast<Impl*>(reinterpret_cast<CREATESTRUCTW*>(value)->lpCreateParams);SetWindowLongPtrW(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));}
        if(!self)return DefWindowProcW(window,message,key,value);
        if(message==WM_CLOSE){self->close_requested=true;PostMessageW(window,WM_CANCELMODE,0,0);return 0;}
        if(message==WM_DESTROY){self->hwnd=nullptr;self->running=false;return 0;}
        if(message==WM_INPUT){mk5hid::shared().input(value);return DefWindowProcW(window,message,key,value);}
        if(message==WM_INPUT_DEVICE_CHANGE){if(key==GIDC_REMOVAL)mk5hid::shared().removed(reinterpret_cast<HANDLE>(value));return 0;}
        if(message==WM_ACTIVATEAPP)self->focused=key!=0;
        if(message==WM_SETFOCUS)self->focused=true;
        if(message==WM_KILLFOCUS || (message==WM_ACTIVATEAPP && !key)){self->focused=false;self->clear_keys();if(!self->switching_mode)self->leave_exclusive=true;return 0;}
        if(message==WM_SYSKEYDOWN && key==VK_RETURN && (value&(1LL<<29))){if(!(value&(1LL<<30)))self->toggle=true;return 0;}
        if(message==WM_SYSCOMMAND && (key&0xfff0)==SC_KEYMENU)return 0;
        if(message==WM_KEYDOWN || message==WM_KEYUP || message==WM_SYSKEYUP){
            if(key==VK_ESCAPE && message==WM_KEYDOWN){
                ++self->pause_presses;   // pause the fight behind the question
                if(MessageBoxW(window,L"Quit game?",L"TriUnit Recomp",MB_YESNO|MB_ICONQUESTION)==IDYES){
                    const char* save_on_exit=std::getenv("MK_SAVE_ON_EXIT");
                    if(save_on_exit && std::strcmp(save_on_exit,"1")==0){
                        ++self->pause_presses;   // resume: the save is taken at a frame boundary
                        {std::lock_guard<std::mutex> lock(self->request_mutex);
                         self->state_requests.push_back(Mk5Window::StateRequest::Save);}
                        for(int waited=0;waited<3000;waited+=50){   // until the game thread takes the save
                            {std::lock_guard<std::mutex> lock(self->request_mutex);
                             if(self->state_requests.empty())break;}
                            Sleep(50);
                        }
                        Sleep(200);   // and writes it
                    }
                    self->close_requested=true;
                    SendMessageW(window,WM_CLOSE,0,0);
                }else ++self->pause_presses;   // resume
                return 0;
            }
            if((key==VK_F5 || key==VK_F7) && message==WM_KEYDOWN){
                std::lock_guard<std::mutex> lock(self->request_mutex);
                if(!(value&(1LL<<30)) && self->state_requests.size()<16)
                    self->state_requests.push_back(key==VK_F5?Mk5Window::StateRequest::Save:Mk5Window::StateRequest::Load);
                return 0;
            }
            if(message==WM_KEYDOWN&&!(value&(1LL<<30))&&(key==VK_PAUSE||(key&&key==mk5controls::pause_key(self->controls))))++self->pause_presses;
            if(key<256){bool down=message==WM_KEYDOWN;if(self->keys[key].exchange(down)!=down)++self->events;}
            return message==WM_SYSKEYUP?DefWindowProcW(window,message,key,value):0;
        }
        // Retain a complete front buffer; no visible black GDI erase/copy gap.
        if(message==WM_ERASEBKGND)return 1;
        if(message==WM_PAINT){
            PAINTSTRUCT paint{};BeginPaint(window,&paint);
            if(!self->displayed){RECT client{};GetClientRect(window,&client);self->loading.paint(paint.hdc,client);}
            EndPaint(window,&paint);self->repaint=true;return 0;
        }
        if(message==WM_SIZE){if(!self->displayed)InvalidateRect(window,nullptr,FALSE);self->resize=true;self->repaint=true;if(key==SIZE_MINIMIZED && !self->switching_mode)self->leave_exclusive=true;return 0;}
        if(message==WM_DISPLAYCHANGE){self->resize=true;self->repaint=true;return 0;}
        if(message==WM_ENTERSIZEMOVE){++self->move_enter;return 0;}
        if(message==WM_EXITSIZEMOVE){++self->move_exit;self->repaint=true;return 0;}
        if(message==kFrontier){wchar_t title[128];swprintf(title,128,L"TriUnit Recomp | fronteira 0x%08x | Esc para fechar",unsigned(key));SetWindowTextW(window,title);return 0;}
        return DefWindowProcW(window,message,key,value);
    }
    static D3D12_RESOURCE_DESC buffer_desc(UINT64 bytes){
        D3D12_RESOURCE_DESC d{};d.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;d.Width=bytes;d.Height=1;
        d.DepthOrArraySize=1;d.MipLevels=1;d.SampleDesc.Count=1;d.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;return d;
    }
    ComPtr<ID3D12Resource> make_resource(D3D12_HEAP_TYPE heap,const D3D12_RESOURCE_DESC& desc,D3D12_RESOURCE_STATES state){
        D3D12_HEAP_PROPERTIES properties{};properties.Type=heap;properties.CreationNodeMask=properties.VisibleNodeMask=1;
        ComPtr<ID3D12Resource> resource;
        checked(device->CreateCommittedResource(&properties,D3D12_HEAP_FLAG_NONE,&desc,state,nullptr,IID_PPV_ARGS(&resource)),"D3D12 resource");return resource;
    }
    void barrier(ID3D12Resource* resource,D3D12_RESOURCE_STATES before,D3D12_RESOURCE_STATES after){
        D3D12_RESOURCE_BARRIER b{};b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;b.Transition.pResource=resource;
        b.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;b.Transition.StateBefore=before;b.Transition.StateAfter=after;commands->ResourceBarrier(1,&b);
    }
    bool await_gpu(DWORD timeout){
        if(!in_flight)return true;
        if(fence->GetCompletedValue()>=fence_value){in_flight=false;return true;}
        if(FAILED(fence->SetEventOnCompletion(fence_value,fence_event)))return false;
        if(WaitForSingleObject(fence_event,timeout)!=WAIT_OBJECT_0)return false;
        if(fence->GetCompletedValue()<fence_value)return false;
        in_flight=false;return true;
    }
    void wait_gpu(){
        const bool measure=in_flight&&!validate_graphics;
        LARGE_INTEGER before{},after{};
        if(measure)QueryPerformanceCounter(&before);
        if(!await_gpu(5000)){checked(device->GetDeviceRemovedReason(),"D3D12 device removed");throw std::runtime_error("D3D12 GPU fence timed out after 5 seconds");}
        checked(device->GetDeviceRemovedReason(),"D3D12 device removed");
        if(measure){
            QueryPerformanceCounter(&after);
            const auto us=uint64_t((after.QuadPart-before.QuadPart)*1000000/frequency);
            gpu_reuse_wait_max_us=std::max(gpu_reuse_wait_max_us.load(),us);
        }
    }
    bool shown_done(DWORD timeout){
        if(!show_value||show_fence->GetCompletedValue()>=show_value)return true;
        return SUCCEEDED(show_fence->SetEventOnCompletion(show_value,fence_event))&&WaitForSingleObject(fence_event,timeout)==WAIT_OBJECT_0&&show_fence->GetCompletedValue()>=show_value;
    }
    void retire_gpu() noexcept {
        if(!shown_done(5000)&&SUCCEEDED(device->GetDeviceRemovedReason()))in_flight=true;   // its list goes the way of a stalled painting's
        if(!in_flight)return;
        // Signal once more after any failed original signal. Never release memory
        // still used by a live GPU. A stalled device is retired off the UI thread.
        const UINT64 completion=++fence_value;const HRESULT signal=paint_queue->Signal(fence.Get(),completion);
        if(SUCCEEDED(signal) && await_gpu(5000) && shown_done(0))return;
        if(FAILED(device->GetDeviceRemovedReason()))return;
        try{
            std::vector<ComPtr<IUnknown>> keep;
            auto hold=[&keep](IUnknown* object){if(object)keep.emplace_back(object);};
            hold(queue.Get());hold(swap.Get());hold(rtv_heap.Get());hold(srv_heap.Get());
            for(auto& target:targets)hold(target.Get());
            for(auto& target:prefiltered)hold(target.Get());
            for(auto& target:pictures)hold(target.Get());
            hold(paint_queue.Get());hold(show_allocator.Get());hold(show_commands.Get());
            hold(texture.Get());hold(upload_buffer.Get());hold(readback.Get());hold(allocator.Get());hold(commands.Get());hold(root.Get());hold(pipeline.Get());
            hold(stage_texture.Get());hold(stage_upload.Get());hold(large_texture.Get());hold(large_upload.Get());
            hold(bezel_texture.Get());hold(bezel_upload.Get());hold(bezel_pipeline.Get());hold(overlay_texture.Get());hold(overlay_upload.Get());hold(overlay_pipeline.Get());hold(prefilter_pipeline.Get());hold(source_capture.memory.Get());
            auto retained_device=device;auto retained_queue=paint_queue;auto retained_fence=fence;auto retained_show=show_fence;const UINT64 last_shown=show_value;
            auto retained_scalefx=scalefx;auto retained_smaa=smaa;
            std::thread([keep=std::move(keep),retained_device,retained_queue,retained_fence,retained_show,last_shown,retained_scalefx,retained_smaa,completion,signal]() mutable {
                HRESULT result=signal;while(SUCCEEDED(retained_device->GetDeviceRemovedReason())){
                    if(FAILED(result))result=retained_queue->Signal(retained_fence.Get(),completion);
                    if(SUCCEEDED(result) && retained_fence->GetCompletedValue()>=completion && (!retained_show||retained_show->GetCompletedValue()>=last_shown))break;
                    Sleep(100);
                }
                keep.clear();retained_scalefx.reset();retained_smaa.reset();
            }).detach();
        }catch(...){
            // If even retirement allocation fails, retain references until process
            // teardown rather than free command memory while the GPU may use it.
            if(scalefx){auto* retained=new(std::nothrow) std::shared_ptr<mk5sfx::Pipeline>(std::move(scalefx));if(!retained)std::terminate();}
            if(smaa){auto* retained=new(std::nothrow) std::shared_ptr<mk5smaa::Pipeline>(std::move(smaa));if(!retained)std::terminate();}
            source_capture.memory.Detach();
            queue.Detach();swap.Detach();rtv_heap.Detach();srv_heap.Detach();
            for(auto& target:targets)target.Detach();
            for(auto& target:prefiltered)target.Detach();
            for(auto& target:pictures)target.Detach();
            paint_queue.Detach();show_allocator.Detach();show_commands.Detach();show_fence.Detach();
            texture.Detach();upload_buffer.Detach();readback.Detach();bezel_texture.Detach();bezel_upload.Detach();overlay_texture.Detach();overlay_upload.Detach();overlay_pipeline.Detach();
            stage_texture.Detach();stage_upload.Detach();large_texture.Detach();large_upload.Detach();
            allocator.Detach();commands.Detach();root.Detach();pipeline.Detach();bezel_pipeline.Detach();prefilter_pipeline.Detach();fence.Detach();device.Detach();
        }
    }
    void configure_frame_queue(){
        const UINT limit=immediate_headroom&&sync_mode==2&&tearing&&!exclusive&&!high_refresh&&!validate_graphics?2:1;
        if(frame_queue_limit==limit)return;
        checked(swap->SetMaximumFrameLatency(limit),"DXGI maximum frame latency");
        frame_queue_limit=limit;
    }
    void graphics(){
        ComPtr<IDXGIFactory4> factory;checked(CreateDXGIFactory1(IID_PPV_ARGS(&factory)),"DXGI factory");
        ComPtr<IDXGIFactory5> capable;BOOL supported=FALSE;
        if(SUCCEEDED(factory.As(&capable))&&SUCCEEDED(capable->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING,&supported,sizeof(supported))))tearing=supported!=FALSE;
        if(tearing)swap_flags|=DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING;
        checked(D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&device)),"D3D12 hardware device");
        D3D12_COMMAND_QUEUE_DESC q{};q.Type=D3D12_COMMAND_LIST_TYPE_DIRECT;
        ahead=high_refresh&&!validate_graphics;if(ahead)q.Priority=D3D12_COMMAND_QUEUE_PRIORITY_HIGH;
        checked(device->CreateCommandQueue(&q,IID_PPV_ARGS(&queue)),"D3D12 direct queue");paint_queue=queue;
        if(ahead){
            q.Priority=D3D12_COMMAND_QUEUE_PRIORITY_NORMAL;checked(device->CreateCommandQueue(&q,IID_PPV_ARGS(&paint_queue)),"D3D12 paint queue");
            checked(device->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&show_fence)),"D3D12 show fence");
            checked(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&show_allocator)),"D3D12 show allocator");
            checked(device->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,show_allocator.Get(),nullptr,IID_PPV_ARGS(&show_commands)),"D3D12 show list");checked(show_commands->Close(),"D3D12 show close");
        }
        checked(device->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)),"D3D12 fence");
        fence_event=CreateEventW(nullptr,FALSE,FALSE,nullptr);if(!fence_event)throw std::runtime_error("D3D12 fence event failed");
        checked(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&allocator)),"D3D12 command allocator");
        checked(device->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,allocator.Get(),nullptr,IID_PPV_ARGS(&commands)),"D3D12 command list");checked(commands->Close(),"D3D12 initial close");
        DXGI_SWAP_CHAIN_DESC1 desc{};desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;desc.SampleDesc.Count=1;
        desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;desc.BufferCount=2;desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
        desc.Scaling=physical_pixels()?DXGI_SCALING_NONE:DXGI_SCALING_STRETCH;desc.AlphaMode=DXGI_ALPHA_MODE_IGNORE;desc.Flags=swap_flags;
        ComPtr<IDXGISwapChain1> created;
        checked(factory->CreateSwapChainForHwnd(queue.Get(),hwnd.load(),&desc,nullptr,nullptr,&created),"D3D12 DXGI flip swap chain");
        checked(created.As(&swap),"DXGI swap chain 3");
        enable_hdr();mk5look23::emissive_wanted=hdr&&color_mode==1;   // the masks cost CPU only where shown
        configure_frame_queue();
        frame_ready=swap->GetFrameLatencyWaitableObject();if(!frame_ready)throw std::runtime_error("DXGI frame latency handle missing");
        DEVMODEW desktop{};desktop.dmSize=sizeof(desktop);MONITORINFOEXW monitor{};monitor.cbSize=sizeof(monitor);GetMonitorInfoW(MonitorFromWindow(hwnd.load(),MONITOR_DEFAULTTONEAREST),&monitor);
        const unsigned hz=EnumDisplaySettingsW(monitor.szDevice,ENUM_CURRENT_SETTINGS,&desktop)&&desktop.dmDisplayFrequency>1?desktop.dmDisplayFrequency:60;
        repeat_clock.interval=frequency/std::min(360u,hz); // presentation only; never guest rate
        checked(factory->MakeWindowAssociation(hwnd.load(),DXGI_MWA_NO_ALT_ENTER|DXGI_MWA_NO_WINDOW_CHANGES),"DXGI window association");
        D3D12_DESCRIPTOR_HEAP_DESC heap{};heap.Type=D3D12_DESCRIPTOR_HEAP_TYPE_RTV;heap.NumDescriptors=picture_rtv()+UINT(pictures.size());
        checked(device->CreateDescriptorHeap(&heap,IID_PPV_ARGS(&rtv_heap)),"D3D12 RTV heap");rtv_stride=device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
        heap.Type=D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;heap.NumDescriptors=kEmitSrv+1;heap.Flags=D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        checked(device->CreateDescriptorHeap(&heap,IID_PPV_ARGS(&srv_heap)),"D3D12 SRV heap");
        set_srv(kPieceSrv,nullptr,DXGI_FORMAT_R32_UINT);set_srv(kPieceSrv+1,nullptr,DXGI_FORMAT_R32G32B32A32_SINT);set_srv(kPieceSrv+2,nullptr,DXGI_FORMAT_B8G8R8A8_UNORM);set_srv(kPieceSrv+3,nullptr,DXGI_FORMAT_B8G8R8A8_UNORM);set_srv(kStageGpuSrv,nullptr,DXGI_FORMAT_R8G8B8A8_UNORM);set_srv(kStageLightSrv,nullptr,DXGI_FORMAT_R16G16B16A16_FLOAT);set_srv(kEmitSrv,nullptr,DXGI_FORMAT_R8_UNORM);
        D3D12_DESCRIPTOR_RANGE ranges[4]{};ranges[0].RangeType=D3D12_DESCRIPTOR_RANGE_TYPE_SRV;ranges[0].NumDescriptors=1;
        ranges[1]=ranges[0];ranges[1].BaseShaderRegister=1;ranges[2]=ranges[0];ranges[2].BaseShaderRegister=2;
        ranges[3]=ranges[0];ranges[3].BaseShaderRegister=3;ranges[3].NumDescriptors=6;   // t3..t6 the 8x scenery, t7 the stage painted on the GPU, t8 its light
        D3D12_ROOT_PARAMETER params[5]{};params[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;params[0].DescriptorTable.NumDescriptorRanges=1;params[0].DescriptorTable.pDescriptorRanges=&ranges[0];params[0].ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;
        params[1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;params[1].Constants.Num32BitValues=kShaderConstants;params[1].ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;
        params[2]=params[0];params[2].DescriptorTable.pDescriptorRanges=&ranges[1];
        params[3]=params[0];params[3].DescriptorTable.pDescriptorRanges=&ranges[2];   // the 8x fighters
        params[4]=params[0];params[4].DescriptorTable.pDescriptorRanges=&ranges[3];   // the 8x scenery
        D3D12_STATIC_SAMPLER_DESC sampler{};sampler.Filter=D3D12_FILTER_MIN_MAG_MIP_LINEAR;
        sampler.AddressU=sampler.AddressV=sampler.AddressW=D3D12_TEXTURE_ADDRESS_MODE_CLAMP;sampler.ComparisonFunc=D3D12_COMPARISON_FUNC_ALWAYS;sampler.MaxLOD=D3D12_FLOAT32_MAX;sampler.ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;
        D3D12_ROOT_SIGNATURE_DESC signature{};signature.NumParameters=5;signature.pParameters=params;signature.NumStaticSamplers=1;signature.pStaticSamplers=&sampler;
        ComPtr<ID3DBlob> serialized,errors;checked(D3D12SerializeRootSignature(&signature,D3D_ROOT_SIGNATURE_VERSION_1,&serialized,&errors),"D3D12 root signature serialization");
        checked(device->CreateRootSignature(0,serialized->GetBufferPointer(),serialized->GetBufferSize(),IID_PPV_ARGS(&root)),"D3D12 root signature");
        ComPtr<ID3DBlob> vs,ps;
        const auto crt_define=std::to_string(int(crt.mode)),sample_define=std::to_string(int(filter));
        // ARCADE: 1 in color() (SDR), 2 in the HDR pass, in float, where the scene's 8 bits would cut P3.
        const auto arcade_define=std::to_string(color_mode==1?(hdr?2:1):0);
        const D3D_SHADER_MACRO shader_defines[]={{"MK5_CRT_MODE",crt_define.c_str()},{"MK5_SAMPLE_MODE",sample_define.c_str()},{"MK5_ARCADE",arcade_define.c_str()},{stage_gpu_wanted?"MK5_STAGE":nullptr,"1"},{nullptr,nullptr}};
        auto compile_pixel=[&](const char* source,size_t size,const char* entry){
            const HRESULT hr=mk5shader::compile(source,size,nullptr,shader_defines,entry,"ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,&ps,&errors);
            if(FAILED(hr)&&errors)throw std::runtime_error(std::string(static_cast<const char*>(errors->GetBufferPointer()),errors->GetBufferSize()));
            checked(hr,"D3D12 pixel shader compilation");
        };
        checked(mk5shader::compile(mk5crt::shader,sizeof(mk5crt::shader),nullptr,shader_defines,"vs","vs_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,&vs,&errors),"D3D12 vertex shader compilation");
        compile_pixel(mk5crt::shader,sizeof(mk5crt::shader),"ps");
        D3D12_GRAPHICS_PIPELINE_STATE_DESC state{};state.pRootSignature=root.Get();state.VS={vs->GetBufferPointer(),vs->GetBufferSize()};state.PS={ps->GetBufferPointer(),ps->GetBufferSize()};
        state.BlendState.RenderTarget[0].SrcBlend=D3D12_BLEND_ONE;state.BlendState.RenderTarget[0].DestBlend=D3D12_BLEND_ZERO;state.BlendState.RenderTarget[0].BlendOp=D3D12_BLEND_OP_ADD;
        state.BlendState.RenderTarget[0].SrcBlendAlpha=D3D12_BLEND_ONE;state.BlendState.RenderTarget[0].DestBlendAlpha=D3D12_BLEND_ZERO;state.BlendState.RenderTarget[0].BlendOpAlpha=D3D12_BLEND_OP_ADD;state.BlendState.RenderTarget[0].LogicOp=D3D12_LOGIC_OP_NOOP;state.BlendState.RenderTarget[0].RenderTargetWriteMask=D3D12_COLOR_WRITE_ENABLE_ALL;
        state.SampleMask=UINT_MAX;state.RasterizerState.FillMode=D3D12_FILL_MODE_SOLID;state.RasterizerState.CullMode=D3D12_CULL_MODE_NONE;state.RasterizerState.DepthClipEnable=TRUE;
        state.DepthStencilState.DepthFunc=D3D12_COMPARISON_FUNC_ALWAYS;state.PrimitiveTopologyType=D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;state.NumRenderTargets=1;state.RTVFormats[0]=desc.Format;state.SampleDesc.Count=1;
        checked(device->CreateGraphicsPipelineState(&state,IID_PPV_ARGS(&pipeline)),"D3D12 presentation pipeline");
        if(bezel){
            compile_pixel(bezel_shader,sizeof(bezel_shader),"ps");
            state.PS={ps->GetBufferPointer(),ps->GetBufferSize()};
            checked(device->CreateGraphicsPipelineState(&state,IID_PPV_ARGS(&bezel_pipeline)),"D3D12 bezel pipeline");
        }
        if(controls.training||mk5pause::source.game){
            compile_pixel(overlay_shader,sizeof(overlay_shader),"ps");
            auto blend=state.BlendState.RenderTarget[0];
            auto& b=state.BlendState.RenderTarget[0];b.BlendEnable=TRUE;b.SrcBlend=D3D12_BLEND_SRC_ALPHA;b.DestBlend=D3D12_BLEND_INV_SRC_ALPHA;
            b.SrcBlendAlpha=D3D12_BLEND_ZERO;b.DestBlendAlpha=D3D12_BLEND_ONE;
            state.PS={ps->GetBufferPointer(),ps->GetBufferSize()};
            checked(device->CreateGraphicsPipelineState(&state,IID_PPV_ARGS(&overlay_pipeline)),"D3D12 overlay pipeline");
            b=blend;
        }
        if(prefilter_passes()){
            compile_pixel(mk5crt::shader,sizeof(mk5crt::shader),"psPrefilter");
            state.PS={ps->GetBufferPointer(),ps->GetBufferSize()};
            checked(device->CreateGraphicsPipelineState(&state,IID_PPV_ARGS(&prefilter_pipeline)),"D3D12 video prefilter pipeline");
        }
        if(hdr){
            compile_pixel(mk5hdr::shader,sizeof(mk5hdr::shader),"ps");
            state.PS={ps->GetBufferPointer(),ps->GetBufferSize()};state.RTVFormats[0]=DXGI_FORMAT_R10G10B10A2_UNORM;
            checked(device->CreateGraphicsPipelineState(&state,IID_PPV_ARGS(&hdr_pipeline)),"D3D12 HDR10 pipeline");
        }
        if(stage_gpu_wanted)stage_gpu=std::make_unique<mk5stagegpu::Pipeline>(device.Get(),paint_queue.Get(),[](uint64_t bit){mk5stage::gpu_stages.fetch_or(bit);});
        if(scalefx_amount)scalefx=std::make_shared<mk5sfx::Pipeline>(device.Get());
        if(smaa_enabled)smaa=std::make_shared<mk5smaa::Pipeline>(device.Get());
    }
    // The active display path of a monitor.
    static bool display_path(HMONITOR monitor,DISPLAYCONFIG_PATH_INFO& found){
        MONITORINFOEXW info{};info.cbSize=sizeof(info);UINT32 paths=0,modes=0;
        if(!GetMonitorInfoW(monitor,&info)||GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS,&paths,&modes)!=ERROR_SUCCESS)return false;
        std::vector<DISPLAYCONFIG_PATH_INFO> path(paths);std::vector<DISPLAYCONFIG_MODE_INFO> mode(modes);
        if(QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS,&paths,path.data(),&modes,mode.data(),nullptr)!=ERROR_SUCCESS)return false;
        for(UINT32 i=0;i<paths;++i){
            DISPLAYCONFIG_SOURCE_DEVICE_NAME source{};
            source.header={DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME,sizeof(source),path[i].sourceInfo.adapterId,path[i].sourceInfo.id};
            if(DisplayConfigGetDeviceInfo(&source.header)==ERROR_SUCCESS&&!std::wcscmp(source.viewGdiDeviceName,info.szDevice)){found=path[i];return true;}
        }
        return false;
    }
    // Windows "SDR content brightness" of the monitor, in nits (1000 = 80 nits).
    static float sdr_white(HMONITOR monitor){
        DISPLAYCONFIG_PATH_INFO path{};if(!display_path(monitor,path))return 203;
        DISPLAYCONFIG_SDR_WHITE_LEVEL white{};
        white.header={DISPLAYCONFIG_DEVICE_INFO_GET_SDR_WHITE_LEVEL,sizeof(white),path.targetInfo.adapterId,path.targetInfo.id};
        return DisplayConfigGetDeviceInfo(&white.header)==ERROR_SUCCESS&&white.SDRWhiteLevel?float(white.SDRWhiteLevel)*80/1000:203;
    }
    // What the monitor's EDID says of HDR (mk5hdr::Display), from the copy Windows keeps.
    static mk5hdr::Display hdr_display(HMONITOR monitor){
        DISPLAYCONFIG_PATH_INFO path{};if(!display_path(monitor,path))return {};
        DISPLAYCONFIG_TARGET_DEVICE_NAME name{};
        name.header={DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME,sizeof(name),path.targetInfo.adapterId,path.targetInfo.id};
        if(DisplayConfigGetDeviceInfo(&name.header)!=ERROR_SUCCESS)return {};
        // \\?\DISPLAY#<model>#<instance>#{class} -> Enum\DISPLAY\<model>\<instance>
        std::wstring key=name.monitorDevicePath;const auto last=key.rfind(L'#');
        if(key.size()<4||last==std::wstring::npos||last<4)return {};
        key=key.substr(4,last-4);std::replace(key.begin(),key.end(),L'#',L'\\');
        key=L"SYSTEM\\CurrentControlSet\\Enum\\"+key+L"\\Device Parameters";
        BYTE edid[1024];DWORD size=sizeof(edid);
        if(RegGetValueW(HKEY_LOCAL_MACHINE,key.c_str(),L"EDID",RRF_RT_REG_BINARY,nullptr,edid,&size)!=ERROR_SUCCESS)return {};
        return mk5hdr::display(edid,size);
    }
    void enable_hdr(){
        if(!hdr_mode)return;
        ComPtr<IDXGIOutput> output;ComPtr<IDXGIOutput6> output6;DXGI_OUTPUT_DESC1 desc{};
        const bool display=SUCCEEDED(swap->GetContainingOutput(&output))&&SUCCEEDED(output.As(&output6))&&
            SUCCEEDED(output6->GetDesc1(&desc))&&desc.ColorSpace==kHdrSpace;
        if(!display&&hdr_mode==1){hdr_state=2;return;}
        checked(swap->ResizeBuffers(0,0,0,DXGI_FORMAT_R10G10B10A2_UNORM,swap_flags),"DXGI HDR10 buffers");
        UINT support=0;
        if(FAILED(swap->CheckColorSpaceSupport(kHdrSpace,&support))||!(support&DXGI_SWAP_CHAIN_COLOR_SPACE_SUPPORT_FLAG_PRESENT)||
           FAILED(swap->SetColorSpace1(kHdrSpace))){
            checked(swap->ResizeBuffers(0,0,0,DXGI_FORMAT_B8G8R8A8_UNORM,swap_flags),"DXGI SDR buffers");hdr_state=3;return;
        }
        hdr=true;hdr_state=1;
        hdr_settings.paper=paper_setting?float(paper_setting):sdr_white(display?desc.Monitor:MonitorFromWindow(hwnd.load(),MONITOR_DEFAULTTONEAREST));
        hdr_settings.peak=peak_setting?float(peak_setting):(display&&desc.MaxLuminance>0?mk5hdr::auto_peak(desc.MaxLuminance,hdr_settings.paper,hdr_display(desc.Monitor)):1000.f);
        hdr_settings.highlights=float(highlight_setting)/100;
        hdr_settings.decode=color_mode==1?mk5color::arcade_decode(crt.mode):0;
    }
    UINT scene_rtv()const{return UINT(targets.size())+prefilter_passes();}
    UINT picture_rtv()const{return scene_rtv()+1;}
    bool physical_pixels()const{return crt.phosphor()||scale_mode!=0;}
    unsigned prefilter_passes()const{return unsigned(bilateral_amount!=0)+unsigned(cas_amount!=0);}
    unsigned source_scale()const{return scalefx_amount?3:1;}
    bool decode_phosphor()const{
        return crt.phosphor()&&(scalefx_amount||smaa_enabled||prefilter_passes()||filter!=mk5video::Sampling::nearest);
    }
    D3D12_GPU_DESCRIPTOR_HANDLE srv_at(UINT slot)const{
        auto handle=srv_heap->GetGPUDescriptorHandleForHeapStart();
        handle.ptr+=size_t(slot)*device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        return handle;
    }
    void set_srv(UINT slot,ID3D12Resource* image,DXGI_FORMAT format){
        D3D12_SHADER_RESOURCE_VIEW_DESC view{};view.Format=format;view.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;
        view.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;view.Texture2D.MipLevels=1;
        auto handle=srv_heap->GetCPUDescriptorHandleForHeapStart();
        handle.ptr+=size_t(slot)*device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        device->CreateShaderResourceView(image,&view,handle);
    }
    D3D12_CPU_DESCRIPTOR_HANDLE rtv_at(UINT slot)const{
        auto handle=rtv_heap->GetCPUDescriptorHandleForHeapStart();
        handle.ptr+=size_t(slot)*rtv_stride;
        return handle;
    }
    // Called for each back-buffer size: the frame is drawn 1:1 with the output.
    void prepare_bezel(){
        tv=mk5bezel::tv_layout(int(target_width),int(target_height));
        auto pixels=bezel_image.empty()?load_bezel(tv):load_user_bezel(bezel_image,tv);
        const UINT w=target_width,h=target_height;
        D3D12_RESOURCE_DESC desc{};desc.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;desc.Width=w;desc.Height=h;
        desc.DepthOrArraySize=1;desc.MipLevels=1;desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;desc.SampleDesc.Count=1;
        bezel_texture=make_resource(D3D12_HEAP_TYPE_DEFAULT,desc,D3D12_RESOURCE_STATE_COPY_DEST);
        UINT64 bytes=0;
        device->GetCopyableFootprints(&desc,0,1,0,&bezel_upload_layout,nullptr,nullptr,&bytes);
        bezel_upload=make_resource(D3D12_HEAP_TYPE_UPLOAD,buffer_desc(bytes),D3D12_RESOURCE_STATE_GENERIC_READ);
        void* mapped=nullptr;D3D12_RANGE none{0,0};
        checked(bezel_upload->Map(0,&none,&mapped),"D3D12 bezel upload map");
        for(UINT y=0;y<h;++y)std::memcpy(static_cast<BYTE*>(mapped)+bezel_upload_layout.Offset+size_t(y)*bezel_upload_layout.Footprint.RowPitch,pixels.data()+size_t(y)*w,size_t(w)*4);
        bezel_upload->Unmap(0,nullptr);
        set_srv(kBezelSrv,bezel_texture.Get(),desc.Format);bezel_dirty=true;
        if(validate_graphics)bezel_pixels=std::move(pixels);
    }
    void draw_bezel(){
        if(bezel_dirty){
            D3D12_TEXTURE_COPY_LOCATION dest{};dest.pResource=bezel_texture.Get();dest.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
            D3D12_TEXTURE_COPY_LOCATION source{};source.pResource=bezel_upload.Get();source.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;source.PlacedFootprint=bezel_upload_layout;
            commands->CopyTextureRegion(&dest,0,0,0,&source,nullptr);
            barrier(bezel_texture.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);bezel_dirty=false;
        }
        const D3D12_VIEWPORT viewport{0,0,float(target_width),float(target_height),0,1};
        commands->RSSetViewports(1,&viewport);
        commands->SetPipelineState(bezel_pipeline.Get());
        auto* heap=srv_heap.Get();commands->SetDescriptorHeaps(1,&heap);
        commands->SetGraphicsRootDescriptorTable(0,srv_at(kBezelSrv));
        // The built-in frame is opaque only around the glass and in its rounded corners: four bands, the glass (about 70% of
        // the screen) never read. The user's own frame may cover any part of its 4:3 rectangle: the whole screen.
        const LONG W=LONG(target_width),H=LONG(target_height),r=LONG(std::ceil(tv.radius))+1;
        const LONG l=std::max(0L,tv.left+r),t=std::max(0L,tv.top+r),right=std::max(l,tv.right-r),b=std::max(t,tv.bottom-r);
        const D3D12_RECT bands[4]={{0,0,l,H},{right,0,W,H},{l,0,right,t},{l,b,right,H}},whole{0,0,W,H};
        const bool built_in=bezel_image.empty();
        for(const D3D12_RECT* clip=built_in?bands:&whole;clip!=(built_in?bands+4:&whole+1);++clip){commands->RSSetScissorRects(1,clip);commands->DrawInstanced(3,1,0,0);}
        commands->RSSetScissorRects(1,&whole);   // the passes after it (HDR) set only their viewport
        commands->SetPipelineState(pipeline.Get());
    }
    void fit_borderless(){
        if(!fullscreen || exclusive || switching_mode)return;
        const auto window=hwnd.load();
        if(!(GetWindowLongPtrW(window,GWL_STYLE)&WS_POPUP))return;
        MONITORINFO monitor{};monitor.cbSize=sizeof(monitor);RECT current{};
        if(!GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&monitor) || !GetWindowRect(window,&current))
            throw std::runtime_error("MK5 borderless monitor geometry failed");
        const auto& r=monitor.rcMonitor;
        if(!EqualRect(&current,&r) && !SetWindowPos(window,nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_NOACTIVATE))
            throw std::runtime_error("MK5 borderless monitor resize failed");
    }
    void resize_buffers(){
        // The desktop mode can change while the initially visible window opens.
        // Fit again before publishing readiness or reallocating the swap chain.
        fit_borderless();
        RECT client{};GetClientRect(hwnd.load(),&client);
        if(client.right<=0 || client.bottom<=0 || IsIconic(hwnd.load()))return;
        wait_gpu();if(!shown_done(5000)){checked(device->GetDeviceRemovedReason(),"D3D12 device removed");throw std::runtime_error("D3D12 show fence timed out after 5 seconds");}
        for(auto& target:targets)target.Reset();
        checked(swap->ResizeBuffers(0,UINT(client.right),UINT(client.bottom),DXGI_FORMAT_UNKNOWN,swap_flags),"DXGI ResizeBuffers");
        configure_frame_queue();
        auto handle=rtv_heap->GetCPUDescriptorHandleForHeapStart();
        for(UINT i=0;i<targets.size();++i){checked(swap->GetBuffer(i,IID_PPV_ARGS(&targets[i])),"D3D12 DXGI back buffer");device->CreateRenderTargetView(targets[i].Get(),nullptr,handle);handle.ptr+=rtv_stride;}
        auto d=targets[0]->GetDesc();target_width=UINT(d.Width);target_height=d.Height;resize=false;repaint=true;occluded_retry=0;
        surface_width=target_width;surface_height=target_height;
        MONITORINFOEXW monitor{};monitor.cbSize=sizeof(monitor);DEVMODEW mode{};mode.dmSize=sizeof(mode);
        if(GetMonitorInfoW(MonitorFromWindow(hwnd.load(),MONITOR_DEFAULTTONEAREST),&monitor)){
            monitor_width=unsigned(monitor.rcMonitor.right-monitor.rcMonitor.left);monitor_height=unsigned(monitor.rcMonitor.bottom-monitor.rcMonitor.top);
            if(EnumDisplaySettingsW(monitor.szDevice,ENUM_CURRENT_SETTINGS,&mode)){mode_width=mode.dmPelsWidth;mode_height=mode.dmPelsHeight;mode_hz=mode.dmDisplayFrequency;}
        }
        dpi=GetDpiForWindow(hwnd.load());
        dpi_aware=GetAwarenessFromDpiAwarenessContext(GetWindowDpiAwarenessContext(hwnd.load()))==DPI_AWARENESS_PER_MONITOR_AWARE;
        if(ahead){
            auto p=d;p.Flags=D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;picture=painting=-1;picture_new=false;
            for(UINT i=0;i<pictures.size();++i){pictures[i]=make_resource(D3D12_HEAP_TYPE_DEFAULT,p,D3D12_RESOURCE_STATE_PRESENT);device->CreateRenderTargetView(pictures[i].Get(),nullptr,rtv_at(picture_rtv()+i));}
        }
        if(hdr){
            checked(swap->SetColorSpace1(kHdrSpace),"DXGI HDR10 color space");
            d.Format=DXGI_FORMAT_B8G8R8A8_UNORM;d.Flags=D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
            scene=make_resource(D3D12_HEAP_TYPE_DEFAULT,d,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            device->CreateRenderTargetView(scene.Get(),nullptr,rtv_at(scene_rtv()));set_srv(kSceneSrv,scene.Get(),d.Format);
        }
        if(bezel)prepare_bezel();
        if(compose_wake)SetEvent(compose_wake);
    }
    void change_mode(bool want){
        struct Guard {bool& flag;Guard(bool& f):flag(f){flag=true;}~Guard(){flag=false;}} guard(switching_mode);
        BOOL current=FALSE;checked(swap->GetFullscreenState(&current,nullptr),"DXGI fullscreen query");
        if(bool(current)==want && (want || !placement_saved)){exclusive=want;return;}
        auto window=hwnd.load();
        if(want){
            placement.length=sizeof(placement);GetWindowPlacement(window,&placement);window_style=GetWindowLongPtrW(window,GWL_STYLE);placement_saved=true;
            ComPtr<IDXGIOutput> output;checked(swap->GetContainingOutput(&output),"DXGI containing output");
            DXGI_OUTPUT_DESC desc{};checked(output->GetDesc(&desc),"DXGI output description");
            SetWindowLongPtrW(window,GWL_STYLE,WS_POPUP|WS_VISIBLE);
            const auto& r=desc.DesktopCoordinates;
            SetWindowPos(window,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED|SWP_NOACTIVATE);
            HRESULT hr=swap->SetFullscreenState(TRUE,output.Get());
            checked(swap->GetFullscreenState(&current,nullptr),"DXGI fullscreen confirmation");
            if(hr!=S_OK || !current){
                last_mode_error=uint32_t(hr==S_OK?E_FAIL:hr);++mode_errors;
                exclusive=current!=FALSE;leave_exclusive=true;return;
            }
        }else{
            HRESULT hr=swap->SetFullscreenState(FALSE,nullptr);checked(hr,"DXGI exclusive exit");
            checked(swap->GetFullscreenState(&current,nullptr),"DXGI exclusive exit confirmation");
            if(current){
                // DXGI may return a positive transition-in-progress status.
                // Keep the saved window until it really relinquishes exclusive.
                if(!exit_deadline)exit_deadline=GetTickCount64()+3000;
                if(GetTickCount64()>=exit_deadline)throw std::runtime_error("DXGI exclusive exit was not confirmed within 3 seconds");
                last_mode_error=uint32_t(hr==S_OK?DXGI_STATUS_MODE_CHANGE_IN_PROGRESS:hr);
                exclusive=true;leave_exclusive=true;return;
            }
            exit_deadline=0;
            SetWindowLongPtrW(window,GWL_STYLE,window_style);SetWindowPlacement(window,&placement);
            SetWindowPos(window,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_FRAMECHANGED);
            placement_saved=false;
        }
        checked(swap->GetFullscreenState(&current,nullptr),"DXGI fullscreen confirmation");exclusive=current!=FALSE;
        if(exclusive==want)++toggles;
        resize=true;repaint=true;resize_buffers();
    }
    bool take_frame(Frame& source,Frame& target){
        std::lock_guard<std::mutex> lock(frame_mutex);
        if(!source.ready)return false;
        std::swap(source,target);
        source.ready=false;
        return true;
    }
    bool painted(const Frame& f)const{const auto& s=f.fighters.dressing.stage;return stage_gpu&&stage_gpu->Ready(s.arena)&&f.width==mk5stage::gpu_width&&s.kinds.size()==size_t(f.width)*f.height;}
    void prepare_frame(Frame& frame){
        LARGE_INTEGER before{};QueryPerformanceCounter(&before);
        ++prepared_count;
        frame.draws.Resolve();   // the record's draws named here, off the game's thread (plan 2026-12-04, F5); a frame the game outran is not counted
        if(frame.draws.serial){++draw_frames;for(size_t k=0;k<frame.draws.count.size();++k)draw_pixels[k]+=frame.draws.count[k];}
        frame.lights=mk5stagegpu::Matched(frame.fighters.dressing.stage.arena)&&mk5presentation::MarkLights(frame.fighters,frame.fighters.dressing.stage.arena>mk5stage::kStages2);
        frame.actors=!frame.fighters.layers.empty();
        if(frame.fighters.dressing.stage.arena==mk5select::kArena){
            const auto& select=frame.fighters.dressing.stage.select;
            mk5select::Pose(frame.fighters,frame.width,select);
            if(!painted(frame)){
                mk5select::Fallback(select,frame.width,frame.actors?frame.fighters.underlay:frame.pixels);
                (frame.actors?frame.fighters.backdrop:frame.backdrop).clear();
            }
        }
        frame.scenery=frame.actors?!frame.fighters.backdrop.empty():!frame.backdrop.empty();
        // A layer whose 8x version is in memory leaves the 4x picture and is drawn from that version.
        mk5presentation::LargeFighters large;std::vector<uint8_t> chosen;
        if(frame.actors&&large_store&&!large_stopped){
            if(large_store->Fine())mk5presentation::JoinPieces(frame.fighters,frame.width,frame.height);
            large=mk5presentation::FindAll(*large_store,frame.fighters.layers);
            chosen=mk5presentation::LargeLayers(frame.fighters.layers,large);
        }
        // The scenery blocks with a picture, where the palette their key names is the one shown, or it faded (F6: the
        // picture takes the fade as it is composed; not a cycle), and not beside a fighter drawn at 4x (its soft edge is in the 4x picture). The shadow is part of its fighter's layer (MK1
        // draws both under one order): at a pixel whose writer is a shadow over a floor block drawn at 8x, the layer gives
        // the shadow's colour and is left out of both fighter pictures (as behind a later writer), the 4x picture holding
        // the floor there; the shadow is laid over the 8x floor with a soft edge (ShadowOver).
        frame.pieces.places.clear();frame.pieces.writers.clear();frame.pieces.shadow.clear();   // no writer may name a place of an earlier frame
        if(!fade_8x){frame.draws.faded={};if(frame.draws.stain_shade<256)frame.draws.stain.clear();}
        if(scenery_8x&&frame.draws.serial&&frame.draws.writer.size()==size_t(frame.width)*frame.height){
            const size_t area=frame.draws.writer.size();const auto& f=frame.draws;
            std::vector<uint8_t> beside;std::vector<uint32_t> shade;constexpr int m=mk5presentation::fighter_margin;
            const auto each=[&](const mk5presentation::FighterLayer& l,auto&& at){   // a layer's opaque pixels in the frame
                for(unsigned y=0;y<l.height;++y)for(unsigned x=0;x<l.width;++x){
                    const int fx=l.x+int(x),fy=l.y+int(y);const uint32_t p=l.pixels[size_t(y)*l.width+x];
                    if(p>>24&&fx>=0&&fy>=0&&fx<int(frame.width)&&fy<int(frame.height))at(size_t(fy)*frame.width+size_t(fx),p);
                }
            };
            // The shadow's colour: the frame's where no fighter's pixel covers it, else that pixel's (the shadow drawn as
            // part of its fighter's layer).
            const auto& shown=frame.actors?frame.fighters.underlay:frame.pixels;
            if(shown.size()==area){
                shade.assign(area,0);
                for(size_t at=0;at<area;++at)
                    if(f.writer[at]>=mk5draw::kFirst&&f.draws[f.writer[at]-mk5draw::kFirst].cls==mk5draw::Class::shadow&&!(frame.actors&&frame.fighters.covered[at]))
                        shade[at]=0xff000000u|(shown[at]&0xffffff);
            }
            if(frame.actors&&shade.size()==area){
                beside.assign(area,0);
                for(size_t i=0;i<frame.fighters.layers.size();++i){
                    const auto& l=frame.fighters.layers[i];
                    each(l,[&](size_t at,uint32_t p){if(f.writer[at]>=mk5draw::kFirst&&f.draws[f.writer[at]-mk5draw::kFirst].cls==mk5draw::Class::shadow){shade[at]=0xff000000u|(p&0xffffff);++shadow_seen;}});
                    if(i<chosen.size()&&chosen[i])continue;
                    // Its soft edge reaches m pixels from its own pixels, not its whole box (the sky and the HUD around a jump fell to 4x).
                    for(unsigned ly=0;ly<l.height;++ly)for(unsigned lx=0;lx<l.width;++lx){
                        if(!(l.pixels[size_t(ly)*l.width+lx]>>24))continue;
                        const int cx=l.x+int(lx),cy=l.y+int(ly);
                        for(int y=std::max(0,cy-m);y<=std::min(int(frame.height)-1,cy+m);++y)
                            for(int x=std::max(0,cx-m);x<=std::min(int(frame.width)-1,cx+m);++x)beside[size_t(y)*frame.width+x]=1;
                    }
                }
            }
            mk5presentation::PlacePieces(f,frame.width,frame.height,[&](const mk5draw::Draw& d,uint64_t key,unsigned w,unsigned h)->std::shared_ptr<const mk5presentation::LargeFighter>{
                if(painted(frame)||d.cls!=mk5draw::Class::scenery||d.fixed||f.Shade(d)==mk5draw::kNoFade)return nullptr;
                return large_store->FindPiece(key,w,h);},beside,frame.pieces,shade.empty()?nullptr:&shade);
            if(f.fight)mk5presentation::PlaceHudMask(frame.emissive,frame.width,frame.height,shown,frame.fighters,mk5look23::hud_game.load(std::memory_order_relaxed),hud_pictures,frame.pieces,false);   // the HUD "A refinado"
            mk5presentation::PlaceHud(f,frame.width,frame.height,shown,hud_pictures,frame.pieces);   // F3: the HUD's other draws and text (Scale2x x3)
            hud_made=hud_pictures.made;
            screen_pixels+=mk5presentation::PlaceScreen(f,frame.width,frame.height,shown,screen_pictures,   // F5: the pictures on screens outside a fight
                [&](uint64_t key,unsigned w,unsigned h){return large_store->FindPiece(key,w,h);},[&](mk5draw::Context&& c){large_store->Offer(std::move(c));},frame.pieces);
            screen_offered=screen_pictures.offered;
            if(!painted(frame)||!frame.fighters.dressing.stage.gore)stain_pixels+=mk5presentation::PlaceStains(f,frame.width,frame.height,[&](uint64_t key,unsigned w,unsigned h){return large_store->FindPiece(key,w,h);},beside,frame.pieces);   // F4: the floor stains
            if(!f.stain.empty())for(const uint32_t tag:f.stain)stain_shown+=tag!=0;
            if(frame.actors&&frame.fighters.opaque_order.size()==area)
                for(size_t at=0;at<area;++at)if(frame.pieces.shadow[at])frame.fighters.opaque_order[at]=UINT64_MAX;
        }else if(!scenery_8x){   // the HUD "A refinado" and a chosen screen's text (mk5_hud_8x.hpp: by the scanout's mask, no record)
            const bool select=mk5select::Is(frame.fighters.dressing.stage.arena)&&painted(frame);
            const auto place=[&](mk5presentation::HudPictures& hud,mk5presentation::HudPictures& text,mk5presentation::PieceFrame& out){
                const auto& colours=frame.actors?frame.fighters.underlay:frame.pixels;   // with fighters' layers Present keeps no pixels: the colours are the underlay (a stale buffer flickered MK2's HUD)
                const uint8_t game=mk5look23::hud_game.load(std::memory_order_relaxed);
                mk5presentation::PlaceHudMask(frame.emissive,frame.width,frame.height,colours,frame.fighters,game,hud,out,true);
                if(!select)mk5presentation::PlaceScreenText(frame.emissive,frame.width,frame.height,colours,game,text,out);};   // the select screen's letters are its own
            place(hud_pictures,screen_text,frame.pieces);
            hud_made=hud_pictures.made+screen_text.made;
            if(validate_graphics){   // what the HUD hands the GPU (mask, writers, places, pictures), per frame into one hash
                uint64_t h=hud_hash;const auto mix=[&](uint64_t v){h=(h^v)*1099511628211ull;};
                for(const uint8_t e:frame.emissive)mix(e);
                for(const uint32_t w:frame.pieces.writers)mix(w);
                for(const auto& p:frame.pieces.places){mix(uint64_t(uint32_t(p.ox))<<32|uint32_t(p.oy));mix(uint64_t(p.width)<<32|p.height);mix(uint64_t(p.rank)<<32|p.dim<<1|p.hud);
                    for(const uint32_t c:p.art->pixels)mix(c);}
                hud_hash=h;++hud_hash_frames;
                hud_reference.recent.clear();mk5presentation::PieceFrame whole;
                for(auto& l:hud_reference.last)l.game=0;
                for(auto& l:screen_reference.last)l.game=0;
                place(hud_reference,screen_reference,whole);
                hud_reference_diffs+=whole.writers!=frame.pieces.writers||!std::equal(whole.places.begin(),whole.places.end(),frame.pieces.places.begin(),frame.pieces.places.end(),[](const auto& a,const auto& b){
                    return a.ox==b.ox&&a.oy==b.oy&&a.width==b.width&&a.height==b.height&&a.rank==b.rank&&a.dim==b.dim&&a.hud==b.hud&&a.art->width==b.art->width&&a.art->height==b.art->height&&a.art->pixels==b.art->pixels;});
            }
            if(validate_graphics&&frame.emissive.size()==size_t(frame.width)*frame.height){unsigned least=16;uint64_t over=0;   // a frame with no HUD nor emissive pen has no mask
                for(const uint8_t e:frame.emissive)if(e&0xfe){++hud_fade[(e>>1&7)*16+(e>>4)];if(e&0x0e)least=std::min(least,unsigned(e>>4));}   // kind 0: a screen's text (its fade) and kept (1)
                for(const auto& l:frame.fighters.layers)for(unsigned y=0;y<l.height;++y)for(unsigned x=0;x<l.width;++x){   // the HUD over a fighter's opaque pixel
                    const int fx=l.x+int(x),fy=l.y+int(y);
                    over+=(l.pixels[size_t(y)*l.width+x]>>24)&&fx>=0&&fy>=0&&fx<int(frame.width)&&fy<int(frame.height)&&(frame.emissive[size_t(fy)*frame.width+unsigned(fx)]&0x0e);}
                if(least<16&&(least<15||over)&&hud_frames.size()<60000)hud_frames+=(hud_frames.empty()?"":" ")+std::to_string(prepared_count)+":"+std::to_string(least)+":"+std::to_string(over);}
        }
        if(const uint8_t g=mk5look23::hud_game.load(std::memory_order_relaxed);validate_graphics&&g&&frame.draws.serial
           &&frame.draws.writer.size()==size_t(frame.width)*frame.height&&frame.emissive.size()==frame.draws.writer.size()&&frame.draws.row.size()>=frame.height){
            const auto& f=frame.draws;using namespace mk5look23;
            const HudRule* rules=g==1?kHud1:g==2?kHud2:kHud3;const size_t count=g==1?std::size(kHud1):g==2?std::size(kHud2):std::size(kHud3);
            const unsigned band=g==1?kHudBand1:g==2?kHudBand2:kHudBand3;
            const uint64_t n=++hud_check[0];uint64_t odd=0;char t[220]={};
            for(size_t i=0;i<f.writer.size();++i){
                const bool marked=(frame.emissive[i]>>1&7)!=0;bool hud=false,unheld=false;
                const unsigned y=unsigned(i/frame.width),s=f.pen[i]>>8&0x7f,x=f.pen[i]&0xff;
                if((f.row[y]&255)<band&&f.writer[i]>=mk5draw::kFirst){
                    const auto& d=f.draws[f.writer[i]-mk5draw::kFirst];
                    if(d.cls==mk5draw::Class::fill?d.fixed:d.fixed||d.cls==mk5draw::Class::fixed){
                        const uint32_t p=f.exact[s]|f.faded[s]|f.cycled[s];unheld=!p;
                        for(size_t r=0;r<count;++r)hud|=rules[r].palette==p&&x<64&&(rules[r].indices>>x&1);
                    }
                }
                if(!f.fight){hud_check[5]+=marked;hud_check[6]+=marked&&(hud||unheld);continue;}
                hud_check[1]+=hud;hud_check[2]+=marked&&!hud;hud_check[3]+=marked&&!hud&&unheld;hud_check[4]+=hud&&!marked;
                if(hud!=marked&&!unheld&&!odd++){
                    const uint32_t w=f.writer[i];const auto* d=w>=mk5draw::kFirst?&f.draws[w-mk5draw::kFirst]:nullptr;
                    std::snprintf(t,sizeof t,"%u,%u row %u pen %04x held %08x writer %u cls %d fixed %d box %ux%u@%u,%u mask %02x",
                        unsigned(i%frame.width),y,unsigned(f.row[y]),unsigned(f.pen[i]),unsigned(f.exact[s]|f.faded[s]|f.cycled[s]),
                        unsigned(d?5:w),d?int(d->cls):-1,d?int(d->fixed):-1,d?unsigned(d->art.width):0u,d?unsigned(d->art.height):0u,d?unsigned(d->x):0u,d?unsigned(d->y):0u,unsigned(frame.emissive[i]));
                }
            }
            if(odd&&hud_samples.size()<12000)hud_samples+=(hud_samples.empty()?"":";")+std::to_string(n)+"x"+std::to_string(odd)+" "+t;
        }
        // F6: in a frame where a slot shown fades (Frame::fade below 256), the pixels whose draw's slot does not hold its ROM
        // palette exactly, those whose slot is within the fade law (Frame::shade below 256), those given an 8x picture, by class; the
        // fighters' pixels at 4x and at 8x; the slots shown inexact while fading and those within the law. With the
        // validation only (MK1_GRAPHICS_VALIDATE=1: the acceptance and the measurements).
        if(validate_graphics&&scenery_8x&&frame.draws.serial&&frame.draws.writer.size()==size_t(frame.width)*frame.height&&frame.pieces.writers.size()==frame.draws.writer.size()){
            const auto& f=frame.draws;std::array<uint8_t,128> used{};bool fading=false;
            for(const uint32_t w:f.writer)if(w>=mk5draw::kFirst){const unsigned s=(f.draws[w-mk5draw::kFirst].pal>>8)&0x7f;used[s]=1;fading|=f.fade[s]<256;}
            if(fading){
                ++fade_count[0];
                for(unsigned s=0;s<128;++s)if(used[s]&&f.shade[s]!=256&&f.fade[s]<256){++fade_count[6];fade_count[7]+=f.shade[s]<256;}
                for(size_t i=0;i<f.writer.size();++i){
                    if(f.writer[i]<mk5draw::kFirst)continue;
                    const auto& d=f.draws[f.writer[i]-mk5draw::kFirst];const unsigned slot=(d.pal>>8)&0x7f;
                    if(!d.art.palette||f.exact[slot]==d.art.palette)continue;
                    const unsigned c=std::min(unsigned(d.cls),5u);const bool at8=(frame.pieces.writers[i]&0xffff)!=0;
                    ++fade_count[1];fade_count[2]+=f.shade[slot]<256;fade_count[3]+=at8;++fade_count[8+c];fade_count[14+c]+=at8;
                }
                for(size_t k=0;k<frame.fighters.layers.size();++k){
                    uint64_t n=0;for(const uint32_t p:frame.fighters.layers[k].pixels)n+=(p>>24)!=0;
                    fade_count[k<chosen.size()&&chosen[k]?5:4]+=n;
                }
            }
            // Every draw pixel: at 8x (a piece, the soft shadow, a fighter layer drawn from its 8x picture), else why not, in
            // this order: a scaled draw (of it: compressed art, enlarged on an axis), its slot neither its ROM palette nor
            // that faded (a cycle, colours the game put there), the slot holding another palette, no ROM palette, none of
            // these (no picture yet).
            std::vector<uint8_t> big(f.writer.size(),0);
            for(size_t k=0;k<frame.fighters.layers.size()&&k<chosen.size();++k)if(chosen[k]){
                const auto& l=frame.fighters.layers[k];
                for(unsigned y=0;y<l.height;++y)for(unsigned x=0;x<l.width;++x){
                    const int fx=l.x+int(x),fy=l.y+int(y);
                    if(l.pixels[size_t(y)*l.width+x]>>24&&fx>=0&&fy>=0&&fx<int(frame.width)&&fy<int(frame.height))big[size_t(fy)*frame.width+size_t(fx)]=1;
                }
            }
            ++left_count[2*6*kLefts];
            for(size_t i=0;i<f.writer.size();++i){
                if(f.writer[i]<mk5draw::kFirst)continue;
                const auto& d=f.draws[f.writer[i]-mk5draw::kFirst];const unsigned slot=(d.pal>>8)&0x7f;
                auto* at=&left_count[(size_t(f.fight)*6+std::min(unsigned(d.cls),5u))*kLefts];
                ++at[kLeftAll];
                if((frame.pieces.writers[i]&0xffff)||(frame.pieces.shadow.size()==f.writer.size()&&frame.pieces.shadow[i])||big[i]){++at[kLeft8x];continue;}
                if(d.xstep!=0x100||d.ystep!=0x100){++at[kLeftScaled];at[kLeftScaledPacked]+=(d.command&0x80)!=0;at[kLeftScaledUp]+=d.xstep<0x100||d.ystep<0x100;}
                else if(!d.art.palette)++at[kLeftNoKey];
                else if(f.cycle[slot]&&f.cycled[slot]==d.art.palette)++at[f.Shade(d)==mk5draw::kNoFade?kLeftCycle:kLeftWaiting];
                else if(f.shade[slot]==mk5draw::kNoFade)++at[kLeftUnlawful];
                else if(f.Shade(d)==mk5draw::kNoFade)++at[kLeftOther];
                else ++at[kLeftWaiting];
            }
        }
        frame.painted=painted(frame);
        if(frame.painted){
            auto& stage=frame.fighters.dressing.stage;mk5stagegpu::TakeShadows(stage,frame.fighters.opaque_order,frame.draws);
            if(mk5stagegpu::Matched(stage.arena))mk5presentation::FreeOutline(frame.fighters,frame.width,frame.height);
            if(stage.arena==mk5select::kArena)mk5select::Lift(frame.fighters,frame.width);
            if(mk5select::Is(stage.arena))select_maker.Make(stage.select,frame.emissive,frame.width,frame.height,stage.colours,[&](const mk5presentation::FighterLayer& l){return large_store?large_store->Find(l):nullptr;});
            frame.scaled.clear();frame.over.resize(1);
            mk5presentation::HideBeside(stage,frame.actors?frame.fighters.underlay:frame.pixels,frame.width);
            mk5presentation::SceneOver4x(stage,frame.actors?frame.fighters.underlay:frame.pixels,frame.width,frame.height,frame.actors?&frame.fighters:nullptr,chosen,frame.over[0]);
        }
        else if(frame.actors)mk5presentation::ComposeFighterFrame4x(frame.fighters,frame.width,frame.height,frame.scaled,chosen);
        else if(frame.scenery){mk5stage::Bicubic4x(frame.pixels,frame.backdrop,frame.width,frame.height,frame.scaled);mk5stage::DrawDressing4x(frame.scaled,frame.width,frame.height,frame.fighters.dressing);}
        else if(!frame.pieces.places.empty()&&frame.pixels.size()==size_t(frame.width)*frame.height){
            // F5: a screen without scenery (the CPU's title) whose pictures are drawn at 8x: the stage is its pixels repeated,
            // none marked as scenery (the filters draw what no picture reaches, as before).
            constexpr unsigned k=mk5stage::scale;const unsigned w=frame.width*k;frame.scaled.resize(size_t(w)*frame.height*k);
            for(unsigned y=0;y<frame.height*k;++y)for(unsigned x=0;x<w;++x)frame.scaled[size_t(y)*w+x]=frame.pixels[size_t(y/k)*frame.width+x/k]&0xffffff;
        }
        else frame.scaled.clear();
        if(std::find(chosen.begin(),chosen.end(),1)!=chosen.end())
            mk5presentation::ComposeFighters8x(frame.fighters,frame.width,frame.height,large,chosen,frame.tiles);
        else frame.tiles.clear();
        for(auto& tile:frame.tiles)mk5presentation::DrawnBoxes(tile);
        LARGE_INTEGER after{};QueryPerformanceCounter(&after);
        std::lock_guard<std::mutex> lock(stats_mutex);
        if(frames>=60)prepare_timing.duration(after.QuadPart-before.QuadPart,frequency);
    }
    void compose_frames(){
        try{
            Frame work;
            while(running){
                if(WaitForSingleObject(compose_wake,INFINITE)!=WAIT_OBJECT_0)
                    throw std::runtime_error("MK5 compositor event wait failed");
                if(!running)break;
                if(IsIconic(hwnd.load())||!take_frame(pending,work))continue;
                prepare_frame(work);
                if(!running)break;
                {
                    std::lock_guard<std::mutex> lock(frame_mutex);
                    if(prepared.ready)++coalesced;
                    std::swap(prepared,work);
                }
                SetEvent(wake);
            }
        }catch(const std::exception& e){
            {std::lock_guard<std::mutex> lock(state_mutex);if(!running)return;failure=e.what();running=false;}
            SetEvent(wake);
        }
    }
    void upload_overlay(const std::vector<uint32_t>& image,UINT w,UINT h){
        if(!overlay_texture || overlay_layout.Footprint.Width!=w || overlay_layout.Footprint.Height!=h){
            D3D12_RESOURCE_DESC d{};d.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;d.Width=w;d.Height=h;d.DepthOrArraySize=1;d.MipLevels=1;d.Format=DXGI_FORMAT_B8G8R8A8_UNORM;d.SampleDesc.Count=1;
            overlay_texture=make_resource(D3D12_HEAP_TYPE_DEFAULT,d,D3D12_RESOURCE_STATE_COPY_DEST);overlay_ready=false;
            UINT64 bytes=0;device->GetCopyableFootprints(&d,0,1,0,&overlay_layout,nullptr,nullptr,&bytes);
            overlay_upload=make_resource(D3D12_HEAP_TYPE_UPLOAD,buffer_desc(bytes),D3D12_RESOURCE_STATE_GENERIC_READ);
            set_srv(kOverlaySrv,overlay_texture.Get(),d.Format);
        }
        write_upload(overlay_upload.Get(),overlay_layout,image,w,h);overlay_pending=true;
    }
    // Whether draw() has something new: a frame, or the pause over the last one (then gone).
    bool upload(){
        const bool frame=upload_frame(),hold=paused&&texture;
        if(hold==pause_drawn&&!(frame&&hold))return frame;
        pause_drawn=hold;wait_gpu();overlay_shown=hold;
        if(hold){stage_ladder.guard={};upload_overlay(pause_word.pixels,pause_word.width,pause_word.height);}
        return true;
    }
    bool upload_frame(){
        if(!take_frame(high_refresh?prepared:pending,staged))return false;
        if(!high_refresh)prepare_frame(staged);
        const unsigned w=staged.width,h=staged.height;
        fighters_scaled=staged.actors;
        scenery_scaled=staged.scenery;
        stage_gpu_shown=staged.painted;stage_painted=stage_gpu_shown?staged.fighters.dressing.stage.arena:0;
        stage_scaled=stage_gpu_shown || scenery_scaled || fighters_scaled || !staged.scaled.empty();   // F5: a screen's pictures over its pixels repeated
        // The native filter chain uses the reconstructed base to avoid drawing a second actor edge.
        const auto& image=fighters_scaled?staged.fighters.underlay:staged.pixels;
        wait_gpu();
        if(stage_gpu_shown)stage_gpu->Upload(staged.fighters.dressing.stage);
        const bool hardware_srgb=crt.phosphor()&&!decode_phosphor();
        if(w!=image_width || h!=image_height){
            texture.Reset();upload_buffer.Reset();texture_ready=false;scaled_ready=false;
            stage_texture.Reset();stage_upload.Reset();stage_texture_ready=false;over_copies.clear();
            large_texture.Reset();large_upload.Reset();large_boxes.clear();large_copies.clear();
            D3D12_RESOURCE_DESC d{};d.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;d.Width=w;d.Height=h;d.DepthOrArraySize=1;d.MipLevels=1;d.Format=DXGI_FORMAT_B8G8R8A8_UNORM;d.SampleDesc.Count=1;
            if(hardware_srgb)d.Format=DXGI_FORMAT_B8G8R8A8_TYPELESS;
            texture=make_resource(D3D12_HEAP_TYPE_DEFAULT,d,D3D12_RESOURCE_STATE_COPY_DEST);
            UINT64 bytes=0;device->GetCopyableFootprints(&d,0,1,0,&upload_layout,nullptr,nullptr,&bytes);
            upload_buffer=make_resource(D3D12_HEAP_TYPE_UPLOAD,buffer_desc(bytes),D3D12_RESOURCE_STATE_GENERIC_READ);
            set_srv(kSourceSrv,texture.Get(),hardware_srgb?DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:d.Format);
            image_width=w;image_height=h;reported_source_width=w;reported_source_height=h;
            auto* input=texture.Get();
            if(scalefx){scalefx->prepare(input,w,h);input=scalefx->resource_output();}
            if(smaa){smaa->prepare(input,w*source_scale(),h*source_scale());input=smaa->resource_output();}
            if(input!=texture.Get())set_srv(kChainSrv,input,DXGI_FORMAT_B8G8R8A8_UNORM);
            d.Format=DXGI_FORMAT_B8G8R8A8_UNORM;d.Flags=D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
            d.Width=w*source_scale();d.Height=h*source_scale();
            for(unsigned i=0;i<prefilter_passes();++i){
                prefiltered[i]=make_resource(D3D12_HEAP_TYPE_DEFAULT,d,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
                device->CreateRenderTargetView(prefiltered[i].Get(),nullptr,rtv_at(UINT(targets.size())+i));
                set_srv(kPrefilterSrv+i,prefiltered[i].Get(),d.Format);
            }
        }
        write_upload(upload_buffer.Get(),upload_layout,image,w,h);
        emissive_width=emissive_height=0;
        if(hdr&&color_mode==1&&staged.emissive.size()==size_t(w)*h){
            for(auto& e:staged.emissive)e&=1;   // the emissive bit (bits 1..7: the HUD's, read in prepare_frame)
            if(!emissive_texture||emissive_texture->GetDesc().Width!=w||emissive_texture->GetDesc().Height!=h){
                D3D12_RESOURCE_DESC d{};d.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;d.Width=w;d.Height=h;d.DepthOrArraySize=1;d.MipLevels=1;d.Format=DXGI_FORMAT_R8_UNORM;d.SampleDesc.Count=1;
                emissive_texture=make_resource(D3D12_HEAP_TYPE_DEFAULT,d,D3D12_RESOURCE_STATE_COPY_DEST);emissive_ready=false;
                UINT64 bytes=0;device->GetCopyableFootprints(&d,0,1,0,&emissive_layout,nullptr,nullptr,&bytes);
                emissive_upload=make_resource(D3D12_HEAP_TYPE_UPLOAD,buffer_desc(bytes),D3D12_RESOURCE_STATE_GENERIC_READ);
                set_srv(kEmitSrv,emissive_texture.Get(),d.Format);
            }
            write_upload(emissive_upload.Get(),emissive_layout,staged.emissive,w,h);emissive_pending=true;
            emissive_width=w;emissive_height=h;if(validate_graphics)emissive_shown=staged.emissive;
        }
        if(stage_scaled){
            const unsigned stage_w=w*mk5stage::scale,stage_h=h*mk5stage::scale;
            if(!stage_texture){
                auto d=texture->GetDesc();
                d.Width=stage_w;d.Height=stage_h;
                stage_texture=make_resource(D3D12_HEAP_TYPE_DEFAULT,d,D3D12_RESOURCE_STATE_COPY_DEST);
                UINT64 bytes=0;device->GetCopyableFootprints(&d,0,1,0,&stage_layout,nullptr,nullptr,&bytes);
                stage_upload=make_resource(D3D12_HEAP_TYPE_UPLOAD,buffer_desc(bytes),D3D12_RESOURCE_STATE_GENERIC_READ);
                set_srv(kStageSrv,stage_texture.Get(),hardware_srgb?DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:d.Format);
            }
            // A painted stage: only what lies over it goes, box by box (8.7 MB a frame else, nearly all of it empty).
            if(!stage_gpu_shown||!stage_texture_ready)over_boxes.assign(1,{0,0,int(stage_w),int(stage_h)});   // all of it to be written over
            if(stage_gpu_shown)write_boxes(stage_upload.Get(),stage_layout,staged.over,over_boxes,over_copies);
            else{write_upload(stage_upload.Get(),stage_layout,staged.scaled,stage_w,stage_h);over_copies.clear();}
        }
        // The 8x fighters: this frame's drawn parts are written in the upload buffer and what last frame's leave is emptied; draw() copies both.
        large_shown=!staged.tiles.empty();
        if(large_shown||!large_boxes.empty()){
            const UINT large_w=w*mk5presentation::large_scale,large_h=h*mk5presentation::large_scale;
            const bool created=!large_texture;
            if(created){
                D3D12_RESOURCE_DESC d{};d.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;d.Width=large_w;d.Height=large_h;d.DepthOrArraySize=1;d.MipLevels=1;d.Format=DXGI_FORMAT_B8G8R8A8_UNORM;d.SampleDesc.Count=1;
                large_texture=make_resource(D3D12_HEAP_TYPE_DEFAULT,d,D3D12_RESOURCE_STATE_COPY_DEST);large_ready=false;
                UINT64 bytes=0;device->GetCopyableFootprints(&d,0,1,0,&large_layout,nullptr,nullptr,&bytes);
                large_upload=make_resource(D3D12_HEAP_TYPE_UPLOAD,buffer_desc(bytes),D3D12_RESOURCE_STATE_GENERIC_READ);
                set_srv(kLargeSrv,large_texture.Get(),d.Format);
            }
            if(created)large_boxes.assign(1,{0,0,int(large_w),int(large_h)});   // the whole texture, once
            write_boxes(large_upload.Get(),large_layout,staged.tiles,large_boxes,large_copies);
        }
        pieces_shown=!staged.pieces.places.empty();pieces_unscaled+=pieces_shown&&!stage_scaled;
        faded_shown=std::any_of(staged.pieces.places.begin(),staged.pieces.places.end(),[](const auto& p){return p.dim<256;});
        cycled_shown=std::any_of(staged.pieces.places.begin(),staged.pieces.places.end(),[](const auto& p){return p.cycle;});
        if(scenery_8x&&staged.draws.serial)   // the share's whole: every shown pixel of every frame with a record
            for(size_t k=0;k<staged.draws.count.size();++k)if(k!=mk5draw::kHidden)piece_shown_pixels+=staged.draws.count[k];
        if(pieces_shown)upload_pieces(staged.pieces,w,h);
        overlay_shown=!staged.overlay.empty();
        if(overlay_shown)upload_overlay(staged.overlay,w,h);
        upload_pending=true;
        const uint64_t serial=staged.draws.serial?staged.draws.serial:prepared_count;   // shortcut: the count is this frame's only when prepare_frame runs here (no high refresh)
        const bool shot=!shot_path.empty()&&serial&&std::find(shot_serials.begin(),shot_serials.end(),serial)!=shot_serials.end();shot_pending|=shot;
        if(shot)shot_name=shot_serials.size()>1?shot_path+L"."+std::to_wstring(serial):shot_path;
        if(shot&&staged.draws.writer.size()==size_t(w)*h){   // the rules are measured against these (tools/remaster/faithful.py)
            shot_pixels=staged.actors?staged.fighters.underlay:staged.pixels;   // with the fighters' layers over it, as the arcade showed it
            if(staged.actors){auto layers=staged.fighters.layers;std::stable_sort(layers.begin(),layers.end(),[](const auto& a,const auto& b){return a.order<b.order;});
                for(const auto& l:layers)for(unsigned y=0;y<l.height;++y)for(unsigned x=0;x<l.width;++x){
                    const int u=l.x+int(x),v=l.y+int(y);const uint32_t p=l.pixels[size_t(y)*l.width+x];
                    if(u>=0&&v>=0&&u<int(w)&&v<int(h)&&p>>24)shot_pixels[size_t(v)*w+unsigned(u)]=p;}}
            shot_cut.assign(size_t(w)*h,0);const auto& who=staged.draws.writer;
            for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x)
                for(int dy=-2;dy<=2&&!shot_cut[size_t(y)*w+x];++dy)for(int dx=-2;dx<=2;++dx){
                    const int u=int(x)+dx,v=int(y)+dy;
                    if(u>=0&&v>=0&&u<int(w)&&v<int(h)&&who[size_t(v)*w+unsigned(u)]!=who[size_t(y)*w+x]){shot_cut[size_t(y)*w+x]=255;break;}
                }
        }
        // A frame with pictures is validated once, and again if it is the first with 8x fighters (F5: the first with pictures
        // may be a screen outside a fight) or the first with a faded picture (F6).
        if(validate_graphics && !stage_gpu_shown && (shot||pieces_shown?shot||!piece_validation_frames||(large_shown&&!large_validation_frames)||(faded_shown&&!fade_validation_frames)||(cycled_shown&&!cycle_validation_frames):large_shown?!large_validation_frames:fighters_scaled?!fighter_validation_frames:
                                 scenery_scaled?!stage_validation_frames:!plain_validated)){
            validation_source=image;validation_overlay=overlay_shown?staged.overlay:std::vector<uint32_t>{};
            validation_large=staged.tiles;validation_pieces=staged.pieces;
            validation_stage.swap(staged.scaled);
        }
        return true;
    }
    // The frame's blocks into the atlas (the new ones copied to its upload buffer), their places and the writers' map.
    // A full atlas drops the HUD's pictures, then the blocks', before the frame is placed; a picture past this frame's
    // upload buffer is left at 4x (size 0) until the next.
    void upload_pieces(mk5presentation::PieceFrame& p,UINT w,UINT h){
        const auto texture=[&](UINT tw,UINT th,DXGI_FORMAT format,ComPtr<ID3D12Resource>& image,ComPtr<ID3D12Resource>& upload,D3D12_PLACED_SUBRESOURCE_FOOTPRINT& layout,UINT slot,bool& ready){
            D3D12_RESOURCE_DESC d{};d.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;d.Width=tw;d.Height=th;d.DepthOrArraySize=1;d.MipLevels=1;d.Format=format;d.SampleDesc.Count=1;
            image=make_resource(D3D12_HEAP_TYPE_DEFAULT,d,D3D12_RESOURCE_STATE_COPY_DEST);ready=false;
            UINT64 bytes=0;device->GetCopyableFootprints(&d,0,1,0,&layout,nullptr,nullptr,&bytes);
            upload=make_resource(D3D12_HEAP_TYPE_UPLOAD,buffer_desc(bytes),D3D12_RESOURCE_STATE_GENERIC_READ);set_srv(slot,image.Get(),format);
        };
        if(!atlas){
            D3D12_RESOURCE_DESC d{};d.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;d.Width=kAtlas;d.Height=kAtlas;d.DepthOrArraySize=1;d.MipLevels=1;d.Format=DXGI_FORMAT_B8G8R8A8_UNORM;d.SampleDesc.Count=1;
            atlas=make_resource(D3D12_HEAP_TYPE_DEFAULT,d,D3D12_RESOURCE_STATE_COPY_DEST);atlas_ready=false;set_srv(kPieceSrv+2,atlas.Get(),d.Format);
            atlas_upload=make_resource(D3D12_HEAP_TYPE_UPLOAD,buffer_desc(kAtlasUpload),D3D12_RESOURCE_STATE_GENERIC_READ);
        }
        if(!writer_texture||writer_layout.Footprint.Width!=w||writer_layout.Footprint.Height!=h){
            texture(w,h,DXGI_FORMAT_R32_UINT,writer_texture,writer_upload,writer_layout,kPieceSrv,writer_ready);
            texture(w,h,DXGI_FORMAT_B8G8R8A8_UNORM,shadow_texture,shadow_upload,shadow_layout,kPieceSrv+3,shadow_ready);
        }
        const UINT texels=UINT(2*p.places.size());
        if(!place_texture||place_layout.Footprint.Width<texels)texture(std::max(512u,texels),1,DXGI_FORMAT_R32G32B32A32_SINT,place_texture,place_upload,place_layout,kPieceSrv+1,place_ready);
        const auto fits=[&]{   // this frame's new pictures, on a copy of the shelves
            auto trial=shelf;std::unordered_set<const mk5presentation::LargeFighter*> fresh;int ax=0,ay=0;
            for(const auto& place:p.places){
                const unsigned s=place.hud;
                if(atlas_at[s].count(place.art.get())||!fresh.insert(place.art.get()).second)continue;
                if(!mk5presentation::Shelve(trial[s],trial[!s],int(kAtlas),int(place.art->width),int(place.art->height),ax,ay))return false;
            }
            return true;
        };
        for(const unsigned s:{1u,0u}){if(fits())break;atlas_at[s].clear();atlas_held[s].clear();shelf[s]={};}
        atlas_copies.clear();UINT64 used=0;
        void* mapped=nullptr;D3D12_RANGE none{0,0};checked(atlas_upload->Map(0,&none,&mapped),"D3D12 atlas upload map");
        for(auto& place:p.places){
            const unsigned s=place.hud;auto at=atlas_at[s].find(place.art.get());
            const int pw=int(place.art->width),ph=int(place.art->height);   // the whole picture (a place may show some of its rows)
            if(at==atlas_at[s].end()){
                const UINT pitch=(UINT(pw)*4+D3D12_TEXTURE_DATA_PITCH_ALIGNMENT-1)&~(D3D12_TEXTURE_DATA_PITCH_ALIGNMENT-1);
                const UINT64 offset=(used+D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT-1)&~UINT64(D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT-1);
                int ax=0,ay=0;   // past the upload buffer: the next frame; no place: more pictures than an empty atlas holds
                if(offset+UINT64(pitch)*UINT(ph)>kAtlasUpload||!mk5presentation::Shelve(shelf[s],shelf[!s],int(kAtlas),pw,ph,ax,ay)){place.width=place.height=0;continue;}
                if(s)ay=int(kAtlas)-ay-ph;
                for(int y=0;y<ph;++y)std::memcpy(static_cast<unsigned char*>(mapped)+offset+UINT64(pitch)*UINT(y),place.art->pixels.data()+size_t(y)*UINT(pw),size_t(pw)*4);
                used=offset+UINT64(pitch)*UINT(ph);
                atlas_copies.push_back({offset,pitch,UINT(pw),UINT(ph),ax,ay});
                at=atlas_at[s].emplace(place.art.get(),std::make_pair(ax,ay)).first;atlas_held[s].push_back(place.art);
            }
            place.ax=at->second.first;place.ay=at->second.second;
        }
        atlas_upload->Unmap(0,nullptr);
        write_upload(writer_upload.Get(),writer_layout,p.writers,w,h);if(p.shadow.size()==size_t(w)*h)write_upload(shadow_upload.Get(),shadow_layout,p.shadow,w,h);   // none: the HUD alone (the buffer stays as made, empty)
        checked(place_upload->Map(0,&none,&mapped),"D3D12 placement upload map");
        auto* texel=static_cast<unsigned char*>(mapped)+place_layout.Offset;
        for(const auto& place:p.places){const int32_t a[8]={place.ox,place.oy,place.ax,place.ay+place.sy,int32_t(place.width),int32_t(place.height),place.shear,int32_t(place.dim)};std::memcpy(texel,a,sizeof a);texel+=sizeof a;}
        place_upload->Unmap(0,nullptr);
        uint64_t drawn=0,shaded=0,hud=0;
        for(const uint32_t writer:p.writers)if(const uint32_t at=writer&0xffff){const auto& place=p.places[at-1];drawn+=place.width!=0;hud+=place.width!=0&&place.hud;}
        for(const uint32_t s:p.shadow)shaded+=s!=0;
        shadow_pixels+=shaded;
        ++piece_frames;piece_pixels+=drawn;hud_pixels+=hud;
    }
    template<class T> static void write_upload(ID3D12Resource* buffer,const D3D12_PLACED_SUBRESOURCE_FOOTPRINT& layout,
                                               const std::vector<T>& image,unsigned w,unsigned h){
        void* mapped=nullptr;D3D12_RANGE none{0,0};checked(buffer->Map(0,&none,&mapped),"D3D12 upload map");
        for(unsigned y=0;y<h;++y)std::memcpy(static_cast<unsigned char*>(mapped)+layout.Offset+size_t(y)*layout.Footprint.RowPitch,image.data()+size_t(y)*w,size_t(w)*sizeof(T));
        buffer->Unmap(0,nullptr);
    }
    // The tiles into an upload buffer that holds the whole picture (WriteLarge); copies: the boxes copy_boxes sends.
    static void write_boxes(ID3D12Resource* buffer,const D3D12_PLACED_SUBRESOURCE_FOOTPRINT& layout,const std::vector<mk5presentation::LargeTile>& tiles,
                            std::vector<mk5presentation::LargeBox>& shown,std::vector<mk5presentation::LargeBox>& copies){
        if(copies.size()>1024)copies.assign(1,{0,0,int(layout.Footprint.Width),int(layout.Footprint.Height)});   // frames never drawn: the whole texture
        void* mapped=nullptr;D3D12_RANGE none{0,0};checked(buffer->Map(0,&none,&mapped),"D3D12 upload map");
        mk5presentation::WriteLarge(tiles,shown,copies,[&](int x,int y){return static_cast<unsigned char*>(mapped)+layout.Offset+size_t(y)*layout.Footprint.RowPitch+size_t(x)*4;});
        buffer->Unmap(0,nullptr);
    }
    void copy_boxes(ID3D12Resource* image,ID3D12Resource* buffer,const D3D12_PLACED_SUBRESOURCE_FOOTPRINT& layout,std::vector<mk5presentation::LargeBox>& copies,bool& ready){
        if(copies.empty())return;
        if(ready)barrier(image,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST);
        D3D12_TEXTURE_COPY_LOCATION dest{};dest.pResource=image;dest.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        D3D12_TEXTURE_COPY_LOCATION source{};source.pResource=buffer;source.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;source.PlacedFootprint=layout;
        for(const auto& b:copies){const D3D12_BOX box{UINT(b.left),UINT(b.top),0,UINT(b.right),UINT(b.bottom),1};commands->CopyTextureRegion(&dest,box.left,box.top,0,&source,&box);}
        barrier(image,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);ready=true;copies.clear();
    }
    void copy_upload(ID3D12Resource* image,ID3D12Resource* buffer,
                     const D3D12_PLACED_SUBRESOURCE_FOOTPRINT& layout,bool& ready){
        if(ready)barrier(image,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST);
        D3D12_TEXTURE_COPY_LOCATION dest{};dest.pResource=image;dest.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        D3D12_TEXTURE_COPY_LOCATION source{};source.pResource=buffer;source.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;source.PlacedFootprint=layout;
        commands->CopyTextureRegion(&dest,0,0,0,&source,nullptr);
        barrier(image,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);ready=true;
    }
    void draw_prefilters(UINT input){
        const unsigned w=image_width*source_scale(),h=image_height*source_scale();
        const D3D12_VIEWPORT viewport{0,0,float(w),float(h),0,1};
        const D3D12_RECT clip{0,0,LONG(w),LONG(h)};
        auto* heap=srv_heap.Get();commands->SetDescriptorHeaps(1,&heap);
        commands->SetGraphicsRootSignature(root.Get());
        commands->SetPipelineState(prefilter_pipeline.Get());
        commands->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        commands->RSSetViewports(1,&viewport);commands->RSSetScissorRects(1,&clip);
        float settings[kShaderConstants]{};
        settings[0]=float(h);settings[2]=float(w);
        for(unsigned i=0;i<prefilter_passes();++i){
            const bool bilateral=bilateral_amount&&i==0;
            settings[25]=bilateral?0:cas_amount/100.f;
            settings[26]=bilateral?bilateral_amount/100.f:0;
            auto* target=prefiltered[i].Get();
            barrier(target,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_RENDER_TARGET);
            const auto rtv=rtv_at(UINT(targets.size())+i);
            commands->OMSetRenderTargets(1,&rtv,FALSE,nullptr);
            commands->SetGraphicsRootDescriptorTable(0,srv_at(input));
            commands->SetGraphicsRoot32BitConstants(1,kShaderConstants,settings,0);
            commands->DrawInstanced(3,1,0,0);
            barrier(target,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            input=kPrefilterSrv+i;
        }
    }
    unsigned validation_tolerance()const{
        if(prefilter_passes())return crt.enabled()?5:3;
        if(crt.enabled() || filter==mk5video::Sampling::bicubic)return 3;
        if(filter!=mk5video::Sampling::nearest)return 2;
        return 0;
    }
    bool color_adjusted()const{return color_mode!=0||brightness!=100;}
    // color() of the scene pass: with HDR, ARCADE is done in the HDR pass.
    int scene_color()const{return hdr&&color_mode==1?0:color_mode;}
    // The main pass's curvature (its CRT presets 1..3 alone) and the viewport the HDR pass maps to the frame (x, y, w, h, curvature).
    float hdr_curvature()const{return crt.mode>=1&&crt.mode<=3?crt.curvature:0.f;}
    std::array<float,5> hdr_view{};
    // shader's emissive mask at an output pixel (mk5_hdr.hpp): {least, most} over the frame pixels a float rounding could pick.
    std::array<bool,2> emissive_at(UINT x,UINT y)const{
        if(!emissive_width||emissive_shown.size()!=size_t(emissive_width)*emissive_height)return {false,false};
        float u=(float(x)+.5f-hdr_view[0])/hdr_view[2],v=(float(y)+.5f-hdr_view[1])/hdr_view[3];
        if(hdr_view[4]>0){const float a=u*2-1,b=v*2-1;u=(a*(1+hdr_view[4]*b*b)+1)*.5f;v=(b*(1+hdr_view[4]*a*a)+1)*.5f;}
        bool least=true,most=false;
        for(const float du:{-1e-4f,0.f,1e-4f})for(const float dv:{-1e-4f,0.f,1e-4f}){
            const float uu=u+du,vv=v+dv;bool on=false;
            if(uu>=0&&vv>=0&&uu<1&&vv<1)on=emissive_shown[size_t(vv*emissive_height)*emissive_width+size_t(uu*emissive_width)]!=0;
            least&=on;most|=on;
        }
        return {least,most};
    }
    // Copies a render target to a new readback buffer and leaves the target in `after`.
    ComPtr<ID3D12Resource> copy_back(ID3D12Resource* image,D3D12_RESOURCE_STATES after,D3D12_PLACED_SUBRESOURCE_FOOTPRINT& layout){
        auto desc=image->GetDesc();UINT64 bytes=0;device->GetCopyableFootprints(&desc,0,1,0,&layout,nullptr,nullptr,&bytes);
        auto buffer=make_resource(D3D12_HEAP_TYPE_READBACK,buffer_desc(bytes),D3D12_RESOURCE_STATE_COPY_DEST);
        barrier(image,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_COPY_SOURCE);
        D3D12_TEXTURE_COPY_LOCATION source{};source.pResource=image;source.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        D3D12_TEXTURE_COPY_LOCATION dest{};dest.pResource=buffer.Get();dest.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;dest.PlacedFootprint=layout;
        commands->CopyTextureRegion(&dest,0,0,0,&source,nullptr);barrier(image,D3D12_RESOURCE_STATE_COPY_SOURCE,after);
        return buffer;
    }
    // Every HDR10 pixel against the CPU encoding of the SDR scene pixel (1 code of 1023 for GPU pow rounding).
    void validate_hdr(){
        void* sdr=nullptr;void* wide=nullptr;D3D12_RANGE none{0,0};
        D3D12_RANGE all{0,size_t(readback->GetDesc().Width)},all_wide{0,size_t(hdr_readback->GetDesc().Width)};
        checked(readback->Map(0,&all,&sdr),"D3D12 scene readback map");checked(hdr_readback->Map(0,&all_wide,&wide),"D3D12 HDR10 readback map");
        uint64_t mismatches=0;std::ostringstream details;std::unordered_map<uint32_t,std::array<uint32_t,2>> encoded; // a frame repeats colors
        for(UINT y=0;y<target_height;++y){
            const auto* in=reinterpret_cast<const uint32_t*>(static_cast<const BYTE*>(sdr)+readback_layout.Offset+size_t(y)*readback_layout.Footprint.RowPitch);
            const auto* out=reinterpret_cast<const uint32_t*>(static_cast<const BYTE*>(wide)+hdr_readback_layout.Offset+size_t(y)*hdr_readback_layout.Footprint.RowPitch);
            for(UINT x=0;x<target_width;++x){
                const bool picture=int(x)>=hdr_picture[0]&&int(y)>=hdr_picture[1]&&int(x)<hdr_picture[2]&&int(y)<hdr_picture[3]&&
                    !(bezel&&bezel_pixels.size()==size_t(target_width)*target_height&&bezel_pixels[size_t(y)*target_width+x]>>24);
                const auto lit=picture?emissive_at(x,y):std::array<bool,2>{false,false};
                const auto found=encoded.try_emplace((in[x]&0xffffff)|uint32_t(picture)<<24|uint32_t(lit[0])<<25|uint32_t(lit[1])<<26);
                if(found.second){   // ARCADE: the codes of the reference +- mk5color::search_slack, in nits; an emissive mask
                    // a rounding could read either way spans both
                    auto low=mk5hdr::nits(in[x]&0xffffff,hdr_settings,picture,lit[0]),high=mk5hdr::nits(in[x]&0xffffff,hdr_settings,picture,lit[1]);
                    for(int c=0;c<3;++c)if(low[c]>high[c])std::swap(low[c],high[c]);
                    if(picture&&hdr_settings.decode>0)for(int c=0;c<3;++c){const float e=mk5color::search_slack*hdr_settings.paper*mk5hdr::expansion(1,hdr_settings)*mk5hdr::emissive_gain(lit[1]?1.f:0.f,hdr_settings);low[c]-=e;high[c]+=e;}
                    found.first->second={mk5hdr::pack(low),mk5hdr::pack(high)};
                }
                const auto [low,high]=found.first->second;const uint32_t want=low;bool wrong=false;
                for(int c=0;c<3;++c){const int got=int((out[x]>>(10*c))&1023);wrong|=got<int((low>>(10*c))&1023)-1||got>int((high>>(10*c))&1023)+1;}
                if(wrong&&mismatches++<8)details<<" ["<<x<<","<<y<<" got="<<std::hex<<out[x]<<" expected="<<want<<std::dec<<"]";
            }
        }
        readback->Unmap(0,&none);hdr_readback->Unmap(0,&none);hdr_readback.Reset();
        hdr_validation_mismatches=mismatches;++hdr_validation_frames;
        if(mismatches)throw std::runtime_error("D3D12 HDR10 validation mismatches="+std::to_string(mismatches)+details.str());
    }
    void validate_pixels(const D3D12_VIEWPORT& viewport){
        void* mapped=nullptr;D3D12_RANGE range{0,size_t(readback->GetDesc().Width)};
        checked(readback->Map(0,&range,&mapped),"D3D12 readback map");
        uint64_t mismatches=0,visible_bezel=0,subtexel_pixels=0,hash=14695981039346656037ull;unsigned max_error=0;std::ostringstream details;
        const unsigned scale=source_scale(),sample_width=image_width*scale,sample_height=image_height*scale;
        const bool reconstruction=filter!=mk5video::Sampling::nearest;
        if(source_capture.memory){validation_source=source_capture.pixels();source_capture.memory.Reset();}
        if(bilateral_amount)mk5video::reference_prefilter(validation_source,sample_width,sample_height,0,bilateral_amount);
        if(cas_amount)mk5video::reference_prefilter(validation_source,sample_width,sample_height,cas_amount,0);
        std::vector<float> linear_source;
        if(crt.enabled()&&!reconstruction){
            std::array<float,256> decode{};
            for(unsigned i=0;i<decode.size();++i)decode[i]=crt.phosphor()?mk5crt::srgb_decode(float(i)/255):std::pow(float(i)/255,crt.gamma_in);
            linear_source.resize(validation_source.size()*3);
            for(size_t i=0;i<validation_source.size();++i)for(unsigned c=0;c<3;++c)linear_source[i*3+c]=decode[(validation_source[i]>>(c*8))&255];
        }
        const auto pixel_index=[&](int x,int y){
            return size_t(std::clamp(y,0,int(sample_height)-1))*sample_width+std::clamp(x,0,int(sample_width)-1);
        };
        const auto linear_channel=[&](int x,int y,unsigned shift){return linear_source[pixel_index(x,y)*3+shift/8];};
        const auto encoded_pixel=[&](int x,int y){
            const uint32_t pixel=validation_source[pixel_index(x,y)];
            return std::array<float,3>{float((pixel>>16)&255)/255,float((pixel>>8)&255)/255,float(pixel&255)/255};
        };
        const auto sample=[&](float u,float v){
            return mk5video::reconstruct(filter,u,v,sample_width,sample_height,viewport.Width,viewport.Height,encoded_pixel);
        };
        // The 8x fighters' pixel at a place of the frame (the shader's point sample of their texture).
        const auto large_texel=[&](float u,float v)->uint32_t{
            if(validation_large.empty())return 0;
            const int w=int(image_width*mk5presentation::large_scale),h=int(image_height*mk5presentation::large_scale);
            return mk5presentation::LargePixel(validation_large,std::clamp(mk5crt::sample_index(u*w),0,w-1),std::clamp(mk5crt::sample_index(v*h),0,h-1));
        };
        // The shader's stagePixel: the 4x picture, under the 8x fighters where they have a pixel.
        struct StageTexel{std::array<float,3> rgb{};unsigned alpha=0;};
        const auto stage_texel=[&](float u,float v)->StageTexel{
            if(validation_stage.empty())return {};
            const int w=int(image_width*mk5stage::scale),h=int(image_height*mk5stage::scale);
            const int x=std::clamp(mk5crt::sample_index(u*w),0,w-1);
            const int y=std::clamp(mk5crt::sample_index(v*h),0,h-1);
            const uint32_t pixel=validation_stage[size_t(y)*w+x];
            StageTexel texel{{float((pixel>>16)&255)/255,float((pixel>>8)&255)/255,float(pixel&255)/255},pixel>>24};
            if(!validation_pieces.places.empty()){   // the scenery at 8x under the fighters (the shader's piecesOver)
                const int w8=int(image_width*mk5presentation::large_scale),h8=int(image_height*mk5presentation::large_scale);
                const int qx=std::clamp(mk5crt::sample_index(u*w8),0,w8-1),qy=std::clamp(mk5crt::sample_index(v*h8),0,h8-1);
                if(mk5presentation::PiecesOver(validation_pieces,image_width,image_height,qx,qy,
                    texel.rgb,[](const mk5presentation::PiecePlace& place,int tx,int ty){return place.art->pixels[size_t(ty+place.sy)*place.art->width+unsigned(tx)];})){
                    texel.alpha=255;mk5presentation::ShadowOver(validation_pieces,image_width,image_height,qx,qy,texel.rgb);
                }
            }
            if(const uint32_t over=large_texel(u,v);over>>24){
                for(unsigned c=0;c<3;++c)texel.rgb[c]=float((over>>(16-8*c))&255)/255+texel.rgb[c]*(1-float(over>>24)/255);
                texel.alpha=255;
            }
            return texel;
        };
        if(shot_pending){   // MK1_SHOT_8X: the 8x frame, every pixel at its centre
            shot_pending=false;const unsigned w8=image_width*mk5presentation::large_scale,h8=image_height*mk5presentation::large_scale;
            const std::string head="P6\n"+std::to_string(w8)+" "+std::to_string(h8)+"\n255\n";
            for(const bool scenery:{true,false}){   // and <file>.4x.ppm: the same frame without the 8x scenery (as before F2)
                const auto pieces=std::move(validation_pieces);if(scenery)validation_pieces=pieces;
                std::vector<unsigned char> ppm(head.begin(),head.end());ppm.reserve(ppm.size()+size_t(w8)*h8*3);
                for(unsigned y=0;y<h8;++y)for(unsigned x=0;x<w8;++x){
                    const auto texel=stage_texel((float(x)+.5f)/float(w8),(float(y)+.5f)/float(h8));
                    for(const float c:texel.rgb)ppm.push_back((unsigned char)std::lround(std::clamp(c,0.f,1.f)*255));
                }
                validation_pieces=pieces;
                std::ofstream(std::filesystem::path(scenery?shot_name:shot_name+L".4x.ppm"),std::ios::binary).write(reinterpret_cast<const char*>(ppm.data()),std::streamsize(ppm.size()));
            }
            if(shot_pixels.size()==size_t(image_width)*image_height&&shot_cut.size()==shot_pixels.size()){   // <file>.1x.ppm and <file>.cut.pgm
                std::string one="P6\n"+std::to_string(image_width)+" "+std::to_string(image_height)+"\n255\n",cut="P5\n"+std::to_string(image_width)+" "+std::to_string(image_height)+"\n255\n";
                for(const uint32_t p:shot_pixels){one.push_back(char(p>>16));one.push_back(char(p>>8));one.push_back(char(p));}
                cut.append(shot_cut.begin(),shot_cut.end());
                std::ofstream(std::filesystem::path(shot_name+L".1x.ppm"),std::ios::binary)<<one;std::ofstream(std::filesystem::path(shot_name+L".cut.pgm"),std::ios::binary)<<cut;
            }
        }
        const auto stage_rgb=[](const StageTexel& texel,std::array<float,3>& rgb){
            if(!(texel.alpha&0x80))return false;   // mk5stage::scenery
            rgb=texel.rgb;
            return true;
        };
        const auto stage_sample=[&](float u,float v,std::array<float,3>& rgb){
            return stage_rgb(stage_texel(u,v),rgb);
        };
        const auto linear_stage=[&](float u,float v,float fine_v,std::array<float,3>& rgb){
            auto pixel=stage_texel(u,v);
            if(fighters_scaled){
                const auto fine=stage_texel(u,fine_v);
                if(pixel.alpha>191 || fine.alpha>191)pixel=fine;
            }
            if(!stage_rgb(pixel,rgb))return false;
            for(float& value:rgb)value=crt.phosphor()?mk5crt::srgb_decode(value):std::pow(value,crt.gamma_in);
            return true;
        };
        // Without curvature, the CRT beam samples share each column's cubic taps.
        const int left=std::max(0,int(std::ceil(viewport.TopLeftX-.5f)));
        const int right=std::min(int(target_width),int(std::floor(viewport.TopLeftX+viewport.Width)));
        const int columns=std::max(0,right-left);
        std::vector<std::array<float,3>> horizontal;
        if(crt.enabled()&&crt.curvature==0&&filter==mk5video::Sampling::bicubic&&columns){
            std::vector<mk5video::CubicAxis> axes;
            axes.reserve(columns);
            for(int x=left;x<right;++x)axes.push_back(mk5video::cubic_axis((float(x)+.5f-viewport.TopLeftX)/viewport.Width,sample_width));
            horizontal.resize(size_t(columns)*sample_height);
            for(unsigned y=0;y<sample_height;++y)for(int x=0;x<columns;++x)
                horizontal[size_t(y)*columns+x]=mk5video::cubic_axis_sample(axes[x],[&](int sx){return encoded_pixel(sx,y);});
        }
        const auto linear_sample=[&](float u,float v){
            std::array<float,3> rgb;
            if(horizontal.empty())rgb=sample(u,v);
            else{
                const int x=std::clamp(int(std::lround(viewport.TopLeftX+u*viewport.Width-.5f))-left,0,columns-1);
                rgb=mk5video::cubic_axis_sample(mk5video::cubic_axis(v,sample_height),[&](int sy){
                    return horizontal[size_t(std::clamp(sy,0,int(sample_height)-1))*columns+x];
                });
                for(float& value:rgb)value=std::clamp(value,0.f,1.f);
            }
            for(float& value:rgb)value=crt.phosphor()?mk5crt::srgb_decode(value):std::pow(value,crt.gamma_in);
            return rgb;
        };
        const unsigned tolerance=validation_tolerance();
        // A fractional reference (a colour mode, a shadow's bilinear colours over a block) may round either way within the
        // conversion's 0.6 ULP; a whole one may not.
        const bool color_rounding=tolerance==0;
        // ARCADE: within the gamut search's last step (mk5color::search_slack, linear) of the reference.
        const bool arcade=scene_color()==1;
        const auto arcade_bound=[](float encoded,float step){
            return std::pow(std::clamp(std::pow(std::clamp(encoded,0.f,1.f),2.2f)+step,0.f,1.f),1/2.2f);
        };
        const auto arcade_near=[&](int actual,float expected,unsigned limit){
            return arcade&&actual>=std::lround(255*arcade_bound(expected,-mk5color::search_slack))-long(limit)&&
                actual<=std::lround(255*arcade_bound(expected,mk5color::search_slack))+long(limit);
        };
        std::vector<std::array<float,3>> phosphor_row;
        for(UINT y=0;y<target_height;++y){auto* row=reinterpret_cast<const uint32_t*>(static_cast<const unsigned char*>(mapped)+readback_layout.Offset+size_t(y)*readback_layout.Footprint.RowPitch);
            if(crt.phosphor()&&y>=viewport.TopLeftY&&y<viewport.TopLeftY+viewport.Height){
                const int left=int(viewport.TopLeftX),relative_y=int(y)-int(viewport.TopLeftY),w=int(viewport.Width),h=int(viewport.Height);
                if(reconstruction||scale>1)mk5crt::phosphor_reference_row(crt,left,relative_y,w,h,image_width,image_height,linear_channel,phosphor_row,linear_sample,linear_stage);
                else mk5crt::phosphor_reference_row(crt,left,relative_y,w,h,image_width,image_height,linear_channel,phosphor_row,nullptr,linear_stage);
            }
            for(UINT x=0;x<target_width;++x){
                const float u=(float(x)+0.5f-viewport.TopLeftX)/viewport.Width,v=(float(y)+0.5f-viewport.TopLeftY)/viewport.Height;
                // Direct3D implicit viewport scissor floors each fractional extent.
                const bool inside=u>=0 && v>=0 && float(x)<std::floor(viewport.TopLeftX+viewport.Width) && float(y)<std::floor(viewport.TopLeftY+viewport.Height);bool wrong=(row[x]>>24)!=255;
                // The frame covers everything but the glass, the game's corners included.
                const uint32_t framed=bezel&&bezel_pixels.size()==size_t(target_width)*target_height?bezel_pixels[size_t(y)*target_width+x]:0;
                if(!inside||framed>>24){
                    const uint32_t expected=framed>>24?framed:0xff000000;
                    if((framed>>24)&&row[x]==expected)++visible_bezel;
                    if(row[x]!=expected){
                        if(mismatches<16)details<<" ["<<x<<","<<y<<" frame="<<std::hex<<row[x]<<" expected="<<expected<<std::dec<<"]";
                        ++mismatches;
                    }
                    continue;
                }
                hash=(hash^(row[x]&0xffffff))*1099511628211ull;
                // Blending is within one code on the GPU (D3D12 output merger precision): only where the overlay is translucent.
                const auto overlay_alpha=[&]{
                    if(validation_overlay.empty())return 0u;
                    const unsigned ox=std::min(unsigned(std::max(u,0.f)*float(image_width)),image_width-1),oy=std::min(unsigned(std::max(v,0.f)*float(image_height)),image_height-1);
                    return unsigned(validation_overlay[size_t(oy)*image_width+ox]>>24);
                }();
                const unsigned large_alpha=large_texel(u,v)>>24;   // a fighter's edge at 8x is blended too
                bool piece_edge=false;   // and a block's at 8x (a partial coverage among the pictures that reach the pixel)
                if(!validation_pieces.places.empty()){
                    const int w8=int(image_width*mk5presentation::large_scale),h8=int(image_height*mk5presentation::large_scale);
                    std::array<float,3> rgb{};const int qx=std::clamp(mk5crt::sample_index(u*w8),0,w8-1),qy=std::clamp(mk5crt::sample_index(v*h8),0,h8-1);
                    if(mk5presentation::PiecesOver(validation_pieces,image_width,image_height,qx,qy,rgb,
                        [&](const mk5presentation::PiecePlace& place,int tx,int ty){const uint32_t c=place.art->pixels[size_t(ty+place.sy)*place.art->width+unsigned(tx)];piece_edge|=(c>>24)>0&&(c>>24)<255;return c;})){
                        const float cover=mk5presentation::ShadowOver(validation_pieces,image_width,image_height,qx,qy,rgb);piece_edge|=cover>0&&cover<1;
                    }
                }
                const bool blended=(overlay_alpha>0&&overlay_alpha<255)||(large_alpha>0&&large_alpha<255)||piece_edge;
                const auto expected_at=[&](float su,float sv){
                    std::array<float,3> rgb{};
                    if(crt.phosphor())rgb=phosphor_row[x-unsigned(viewport.TopLeftX)];
                    else if(crt.enabled()){
                        if(reconstruction)rgb=mk5crt::reference_rgb(crt,su,sv,float(x)+.5f,viewport.Height/image_height,image_width,image_height,linear_channel,scale,linear_sample,linear_stage);
                        else rgb=mk5crt::reference_rgb(crt,su,sv,float(x)+.5f,viewport.Height/image_height,image_width,image_height,linear_channel,scale,nullptr,linear_stage);
                    }else{
                        if(!stage_sample(su,sv,rgb))rgb=sample(su,sv);
                    }
                    rgb=mk5color::apply(rgb,scene_color(),float(brightness)/100,mk5color::arcade_decode(crt.mode));
                    if(!validation_overlay.empty()){   // the overlay pass: its point-sampled texel over the stored 8-bit colour
                        const unsigned ox=std::min(unsigned(std::max(u,0.f)*float(image_width)),image_width-1),oy=std::min(unsigned(std::max(v,0.f)*float(image_height)),image_height-1);
                        const uint32_t o=validation_overlay[size_t(oy)*image_width+ox];const float a=float(o>>24)/255;
                        if(a>0)for(unsigned c=0;c<3;++c)rgb[c]=float(o>>(16-8*c)&255)/255*a+std::round(std::clamp(rgb[c],0.f,1.f)*255)/255*(1-a);
                    }
                    return rgb;
                };
                // Returns the largest channel error and whether every channel is within its limit.
                const auto compare=[&](const std::array<float,3>& expected_rgb,unsigned& worst){
                    bool ok=true;worst=0;
                    for(unsigned shift=0;shift<24;shift+=8){const float expected=expected_rgb[2-shift/8]*255;
                        const int actual=int((row[x]>>shift)&255);
                        const unsigned error=unsigned(std::abs(actual-int(std::lround(expected))));
                        worst=std::max(worst,error);
                        const unsigned limit=(crt.enabled()&&expected==0&&!prefilter_passes()&&!reconstruction?0u:tolerance)+(blended?1u:0u);
                        // Compare against the unrounded color so a whole-code error still fails.
                        if(error>limit&&!(color_rounding&&std::abs(actual-expected)<=D3D12_FLOAT32_TO_INTEGER_TOLERANCE_IN_ULP)&&!arcade_near(actual,expected/255,limit))ok=false;
                    }
                    return ok;
                };
                const auto primary=expected_at(u,v);unsigned error=0;bool ok=compare(primary,error);
                if(!ok&&!crt.phosphor()){
                    // Direct3D converts texture coordinates to fixed point with at least 8 fractional bits, so within 1/256 of
                    // a texel edge either neighbour is a conforming point sample. There only, try the reference with the
                    // position moved 1/256 texel to each side of that edge, on the textures the GPU samples (the source at the
                    // sample scale and the stage); shader arithmetic such as the scanline row is exact and is not moved.
                    const auto nudges=[&](float t,std::initializer_list<unsigned> grids){
                        std::vector<float> out{t};
                        for(unsigned n:grids){const float at=t*float(n),edge=std::round(at);
                            if(n&&std::abs(at-edge)<1.f/256){out.push_back((edge-1.f/256)/float(n));out.push_back((edge+1.f/256)/float(n));}}
                        return out;
                    };
                    const unsigned large_grid=validation_large.empty()?0:mk5presentation::large_scale;
                    const auto us=nudges(u,{sample_width,image_width*mk5stage::scale,image_width*large_grid});
                    const auto vs=nudges(v,{sample_height,image_height*mk5stage::scale,image_height*large_grid});
                    for(size_t i=0;i<us.size()&&!ok;++i)for(size_t j=0;j<vs.size()&&!ok;++j){
                        if(!i&&!j)continue;
                        unsigned e=0;if(compare(expected_at(us[i],vs[j]),e)){ok=true;error=e;++subtexel_pixels;}
                    }
                }else if(!ok&&(reconstruction||scale>1)&&int(viewport.Height)/int(image_height)>=2){
                    // Phosphor: each beam of the triad is a filtered source sample, which the hardware takes at 1/256 texel
                    // precision; the energy one saturated lane spills into a dark one, sRGB encoded near black, turns that
                    // sub-code difference into several codes. Accept only a value between the references with every beam
                    // moved independently by -1/256, 0 and +1/256 texel (27 triads), within the usual tolerance.
                    const int left=int(viewport.TopLeftX),w=int(viewport.Width),h=int(viewport.Height),ry=int(y)-int(viewport.TopLeftY);
                    const int px=int(x)-left,lane=int(x)%3;const float step=1.f/(256.f*float(sample_width));
                    std::array<std::array<std::array<float,3>,3>,3> beams{};
                    for(int i=0;i<3;++i){const int bx=std::clamp(px-lane+i,0,w-1);
                        for(int k=0;k<3;++k)beams[i][k]=mk5crt::phosphor_beam(crt,bx,ry,w,h,image_width,image_height,linear_channel,linear_sample,linear_stage,float(k-1)*step);}
                    std::array<float,3> low{1.f,1.f,1.f},high{0.f,0.f,0.f};
                    for(int a=0;a<3;++a)for(int b=0;b<3;++b)for(int c=0;c<3;++c){
                        const auto rgb=mk5color::apply(mk5crt::phosphor_mask(crt,{beams[0][a],beams[1][b],beams[2][c]},lane),scene_color(),float(brightness)/100,mk5color::arcade_decode(crt.mode));
                        for(unsigned ch=0;ch<3;++ch){low[ch]=std::min(low[ch],rgb[ch]);high[ch]=std::max(high[ch],rgb[ch]);}
                    }
                    if(arcade)for(unsigned ch=0;ch<3;++ch){low[ch]=arcade_bound(low[ch],-mk5color::search_slack);high[ch]=arcade_bound(high[ch],mk5color::search_slack);}
                    bool inside=(row[x]>>24)==255;unsigned outside=0;
                    for(unsigned shift=0;shift<24;shift+=8){const unsigned ch=2-shift/8;const long actual=long((row[x]>>shift)&255);
                        const long lo=std::lround(low[ch]*255),hi=std::lround(high[ch]*255);
                        const unsigned beyond=unsigned(std::max({0l,lo-actual,actual-hi}));
                        outside=std::max(outside,beyond);if(beyond>tolerance)inside=false;
                    }
                    if(inside){ok=true;error=outside;++subtexel_pixels;}
                }
                max_error=std::max(max_error,error);
                if(!ok)wrong=true;
                if(wrong){if(mismatches<16){
                    unsigned want=0;for(unsigned c=0;c<3;++c)want=want<<8|unsigned(std::clamp(std::lround(primary[c]*255),0l,255l));
                    details<<" ["<<x<<","<<y<<" rgb="<<std::hex<<row[x]<<" expected="<<want<<std::dec<<" uv="<<u<<","<<v<<"]";}++mismatches;}
            }
        }
        D3D12_RANGE none{0,0};readback->Unmap(0,&none);readback.Reset();validation_source.clear();validation_stage.clear();validation_overlay.clear();validation_large.clear();validation_pieces={};
        validation_mismatches=mismatches;validation_max_error=max_error;validation_bezel_pixels=visible_bezel;validation_subtexel_pixels=subtexel_pixels;validation_image_hash=hash;++validation_frames;
        if(mismatches)throw std::runtime_error("D3D12 GPU pixel validation mismatches="+std::to_string(mismatches)+" max_error="+std::to_string(max_error)+details.str());
    }
    void draw(bool repeat){
        if(!targets[0] || !texture)return;
        end_loading();
        wait_gpu();
        if(!bezel_dirty)bezel_upload.Reset();
        checked(allocator->Reset(),"D3D12 allocator reset");checked(commands->Reset(allocator.Get(),pipeline.Get()),"D3D12 command reset");
        const bool source_changed=upload_pending;
        if(overlay_pending){copy_upload(overlay_texture.Get(),overlay_upload.Get(),overlay_layout,overlay_ready);overlay_pending=false;}
        if(upload_pending){
            copy_upload(texture.Get(),upload_buffer.Get(),upload_layout,texture_ready);
            if(stage_gpu_shown)copy_boxes(stage_texture.Get(),stage_upload.Get(),stage_layout,over_copies,stage_texture_ready);
            else if(stage_scaled)copy_upload(stage_texture.Get(),stage_upload.Get(),stage_layout,stage_texture_ready);
            if(emissive_pending){copy_upload(emissive_texture.Get(),emissive_upload.Get(),emissive_layout,emissive_ready);emissive_pending=false;}
            copy_boxes(large_texture.Get(),large_upload.Get(),large_layout,large_copies,large_ready);
            if(pieces_shown){
                if(!atlas_copies.empty()){
                    if(atlas_ready)barrier(atlas.Get(),D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST);
                    D3D12_TEXTURE_COPY_LOCATION dest{};dest.pResource=atlas.Get();dest.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
                    for(const auto& c:atlas_copies){
                        D3D12_TEXTURE_COPY_LOCATION source{};source.pResource=atlas_upload.Get();source.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
                        source.PlacedFootprint.Offset=c.offset;source.PlacedFootprint.Footprint={DXGI_FORMAT_B8G8R8A8_UNORM,c.width,c.height,1,c.pitch};
                        commands->CopyTextureRegion(&dest,UINT(c.x),UINT(c.y),0,&source,nullptr);
                    }
                    barrier(atlas.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);atlas_ready=true;atlas_copies.clear();
                }
                if(!atlas_ready){barrier(atlas.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);atlas_ready=true;}
                copy_upload(writer_texture.Get(),writer_upload.Get(),writer_layout,writer_ready);
                copy_upload(shadow_texture.Get(),shadow_upload.Get(),shadow_layout,shadow_ready);
                copy_upload(place_texture.Get(),place_upload.Get(),place_layout,place_ready);
            }
            upload_pending=false;
        }
        const bool validation=validate_graphics && !validation_source.empty() && !pause_drawn;
        const UINT input=scalefx||smaa?kChainSrv:kSourceSrv;
        if(source_changed||!scaled_ready){
            if(scalefx)scalefx->draw(commands.Get(),scalefx_amount);
            if(smaa)smaa->draw(commands.Get());
            if(prefilter_passes())draw_prefilters(input);
            scaled_ready=true;
        }
        if(validation){
            if(smaa)source_capture=smaa->capture(commands.Get());
            else if(scalefx)source_capture=scalefx->capture(commands.Get());
        }
        commands->SetPipelineState(pipeline.Get());
        const UINT back=ahead?UINT(picture==0):swap->GetCurrentBackBufferIndex(),index=ahead?picture_rtv()+back:back;auto* target=ahead?pictures[back].Get():targets[back].Get();   // index: its view
        if(ahead)checked(paint_queue->Wait(show_fence.Get(),picture_shown[back]),"D3D12 picture wait");   // its last copy to the screen
        auto* drawn=hdr?scene.Get():target;const auto rest=hdr?D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE:D3D12_RESOURCE_STATE_PRESENT;
        barrier(drawn,rest,D3D12_RESOURCE_STATE_RENDER_TARGET);
        const auto rtv=rtv_at(hdr?scene_rtv():index);
        const float black[4]={0,0,0,1};commands->OMSetRenderTargets(1,&rtv,FALSE,nullptr);commands->ClearRenderTargetView(rtv,black,0,nullptr);
        // A widescreen frame (16:9) fills the screen: no whole-line CRT height and no integer scale, which would leave a border.
        // Phosphor keeps whole lines (its raster draws each source line on height/lines rows: a height between whole lines
        // read past the last line, issue #6).
        const bool wide=across*3!=down*4;
        auto area=crt.phosphor()?mk5crt::phosphor_viewport(target_width,target_height,image_height,across,down):mk5crt::viewport(target_width,target_height,image_height,crt.enabled()&&!wide,across,down);
        mk5crt::Viewport bounds{0,0,float(target_width),float(target_height)};
        commands->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        commands->SetGraphicsRootSignature(root.Get());
        if(bezel){
            area=bezel_area(tv,image_height,crt);bounds=area;
        }
        area=mk5video::scaled_viewport(bounds,area,image_width,image_height,wide?0:scale_mode,across,down);
        // MK1_FILL: the wide frame stretched over a surface that is not 16:9 (a 4096x2160 display mode leaves 128 columns a side).
        // shortcut: Phosphor keeps its whole-line raster and its border, until that raster takes a free width and height.
        if(wide&&fill&&!crt.phosphor())area=bounds;
        viewport_width=unsigned(area.width);viewport_height=unsigned(area.height);viewport_x=int(area.x);viewport_y=int(area.y);
        source_aspect=scale_mode>=1&&scale_mode<=4&&area.width>=image_width&&area.width*image_height==area.height*image_width;
        crt_integer_vertical=crt.enabled()&&std::fmod(area.height,float(image_height))==0;
        bool stage_painted=false;
        if(stage_gpu_shown){
            if(source_changed&&!pause_drawn){stage_gpu_us=stage_gpu->Microseconds();if(stage_gpu_guarded&&stage_gpu_us)stage_ladder.Judge(stage_gpu_us);stage_gpu_rung=mk5stagegpu::kRungs[stage_ladder.rung];}
            const bool made=stage_gpu->Resize(std::max(1u,unsigned(area.width+.5f)),std::max(1u,unsigned(area.height+.5f)),stage_gpu_rung);
            if(made){set_srv(kStageGpuSrv,stage_gpu->Output(),DXGI_FORMAT_R8G8B8A8_UNORM);set_srv(kStageLightSrv,stage_gpu->Light(),DXGI_FORMAT_R16G16B16A16_FLOAT);}
            if(source_changed||made){
                stage_painted=true;stage_gpu->Draw(commands.Get(),staged.fighters.dressing.stage,stage_texture.Get(),large_shown?large_texture.Get():nullptr);
                commands->SetPipelineState(pipeline.Get());commands->SetGraphicsRootSignature(root.Get());commands->OMSetRenderTargets(1,&rtv,FALSE,nullptr);
            }
        }
        D3D12_VIEWPORT viewport{area.x,area.y,area.width,area.height,0,1};D3D12_RECT clip{0,0,LONG(target_width),LONG(target_height)};
        commands->RSSetViewports(1,&viewport);commands->RSSetScissorRects(1,&clip);
        auto* heap=srv_heap.Get();commands->SetDescriptorHeaps(1,&heap);
        commands->SetGraphicsRootDescriptorTable(0,srv_at(prefilter_passes()?kPrefilterSrv+prefilter_passes()-1:input));
        commands->SetGraphicsRootDescriptorTable(2,srv_at(stage_scaled?kStageSrv:kSourceSrv));
        commands->SetGraphicsRootDescriptorTable(3,srv_at(large_shown?kLargeSrv:kSourceSrv));
        commands->SetGraphicsRootDescriptorTable(4,srv_at(kPieceSrv));
        const auto& pass=staged.fighters.dressing.stage;const bool matched=stage_gpu_shown&&mk5stagegpu::Matched(pass.arena);
        const float settings[kShaderConstants]={float(image_height),mk5stagegpu::MatchedAs(matched,pass.arena,staged.lights),float(image_width),matched?mk5stagegpu::Ground(pass):0,
            crt.scanline_strength,crt.beam_min,crt.beam_max,crt.mask_strength,crt.mask_scale,crt.horizontal_blend,crt.halation,crt.gamma_in,
             crt.gamma_out,crt.gain,crt.curvature,viewport.Height/image_height,crt.horizontal_sharpness,float(color_mode),float(brightness)/100,scalefx?3.f:0.f,
             viewport.TopLeftX,viewport.TopLeftY,viewport.Width,viewport.Height,float(decode_phosphor()),0,0,float(stage_scaled),float(fighters_scaled),float(large_shown),float(pieces_shown&&stage_scaled),stage_gpu_shown?1.f+float(pass.screen):0.f};
        commands->SetGraphicsRoot32BitConstants(1,kShaderConstants,settings,0);commands->DrawInstanced(3,1,0,0);
        if(overlay_shown && overlay_pipeline){
            commands->SetPipelineState(overlay_pipeline.Get());commands->SetGraphicsRootDescriptorTable(0,srv_at(kOverlaySrv));
            commands->DrawInstanced(3,1,0,0);commands->SetPipelineState(pipeline.Get());
        }
        if(bezel)draw_bezel(); // after the game: the rounded glass corners cover the image corners
        const bool shoot=source_changed&&!stage_shot.empty()&&!(hdr&&validation);   // in HDR the back buffer, HDR10
        if(validation||(shoot&&!hdr))readback=copy_back(drawn,rest,readback_layout);
        else barrier(drawn,D3D12_RESOURCE_STATE_RENDER_TARGET,rest);
        if(hdr){
            barrier(target,D3D12_RESOURCE_STATE_PRESENT,D3D12_RESOURCE_STATE_RENDER_TARGET);
            const auto output=rtv_at(index);commands->OMSetRenderTargets(1,&output,FALSE,nullptr);
            const D3D12_VIEWPORT full{0,0,float(target_width),float(target_height),0,1};commands->RSSetViewports(1,&full);
            commands->SetPipelineState(hdr_pipeline.Get());commands->SetGraphicsRootDescriptorTable(0,srv_at(kSceneSrv));
            // The game picture's pixels, by the scissor rule validate_pixels uses, less the frame over its corners: ARCADE
            // grades them, as color() does in SDR, and not the frame.
            hdr_picture={int(std::ceil(viewport.TopLeftX-.5f)),int(std::ceil(viewport.TopLeftY-.5f)),int(std::floor(viewport.TopLeftX+viewport.Width)),int(std::floor(viewport.TopLeftY+viewport.Height))};
            hdr_view={viewport.TopLeftX,viewport.TopLeftY,viewport.Width,viewport.Height,hdr_curvature()};
            const float levels[16]={hdr_settings.paper,hdr_settings.peak,hdr_settings.highlights,hdr_settings.decode,float(hdr_picture[0]),float(hdr_picture[1]),float(hdr_picture[2]),float(hdr_picture[3]),float(bezel),
                                    hdr_view[4],float(emissive_width),float(emissive_height),hdr_view[0],hdr_view[1],hdr_view[2],hdr_view[3]};
            if(bezel)commands->SetGraphicsRootDescriptorTable(2,srv_at(kBezelSrv));
            commands->SetGraphicsRootDescriptorTable(3,srv_at(kEmitSrv));
            commands->SetGraphicsRoot32BitConstants(1,16,levels,0);commands->DrawInstanced(3,1,0,0);
            if(shoot)readback=copy_back(target,D3D12_RESOURCE_STATE_PRESENT,readback_layout);
            else if(validation)hdr_readback=copy_back(target,D3D12_RESOURCE_STATE_PRESENT,hdr_readback_layout);
            else barrier(target,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_PRESENT);
        }
        if(stage_painted)stage_gpu->Finish(commands.Get());
        LARGE_INTEGER draw_before{},draw_after{};
        if(validate_graphics)QueryPerformanceCounter(&draw_before);
        checked(commands->Close(),"D3D12 command close");ID3D12CommandList* list=commands.Get();in_flight=true;++fence_value;paint_queue->ExecuteCommandLists(1,&list);checked(paint_queue->Signal(fence.Get(),fence_value),"D3D12 queue fence signal");
        // Queue Present as soon as the GPU has work. Wait before reusing the allocator or upload buffers.
        if(validate_graphics){
            wait_gpu();QueryPerformanceCounter(&draw_after);
            draw_fence_us=uint64_t((draw_after.QuadPart-draw_before.QuadPart)*1000000/frequency);
            draw_fence_max_us=std::max(draw_fence_max_us.load(),draw_fence_us.load());
        }
        if(shoot){
            wait_gpu();void* p=nullptr;checked(readback->Map(0,nullptr,&p),"D3D12 stage shot map");
            if(std::FILE* f=_wfopen(stage_shot.c_str(),L"wb")){const UINT size[2]={target_width,target_height};std::fwrite(size,4,2,f);for(UINT y=0;y<target_height;++y)std::fwrite(static_cast<char*>(p)+readback_layout.Offset+size_t(y)*readback_layout.Footprint.RowPitch,4,target_width,f);std::fclose(f);}
            const D3D12_RANGE none{};readback->Unmap(0,&none);readback.Reset();
        }
        if(validation){
            if(hdr)validate_hdr();
            validate_pixels(viewport);
            if(scenery_scaled)++stage_validation_frames;
            if(large_shown)++large_validation_frames;
            if(pieces_shown)++piece_validation_frames;
            else if(fighters_scaled)++fighter_validation_frames;
            if(pieces_shown&&faded_shown)++fade_validation_frames;
            if(pieces_shown&&cycled_shown)++cycle_validation_frames;
            if(!stage_scaled)plain_validated=true;
        }
        if(scenery_scaled&&source_changed)++stage_frames;
        if(fighters_scaled&&source_changed)++fighter_frames;
        if(large_shown&&source_changed)++large_frames;
        if(ahead){painting=int(back);checked(fence->SetEventOnCompletion(fence_value,wake),"D3D12 painted event");}
        else present(repeat);
    }
    // The newest finished picture on the screen (ahead): a copy, which goes before what is being painted.
    void show(){
        end_loading();
        if(!shown_done(5000)){checked(device->GetDeviceRemovedReason(),"D3D12 device removed");throw std::runtime_error("D3D12 show fence timed out after 5 seconds");}
        checked(show_allocator->Reset(),"D3D12 show allocator reset");checked(show_commands->Reset(show_allocator.Get(),nullptr),"D3D12 show list reset");
        auto* from=pictures[size_t(picture)].Get();auto* to=targets[swap->GetCurrentBackBufferIndex()].Get();
        const auto turn=[&](ID3D12Resource* r,D3D12_RESOURCE_STATES a,D3D12_RESOURCE_STATES b){mk5sfx::barrier(show_commands.Get(),r,a,b);};
        turn(from,D3D12_RESOURCE_STATE_PRESENT,D3D12_RESOURCE_STATE_COPY_SOURCE);turn(to,D3D12_RESOURCE_STATE_PRESENT,D3D12_RESOURCE_STATE_COPY_DEST);
        show_commands->CopyResource(to,from);
        turn(from,D3D12_RESOURCE_STATE_COPY_SOURCE,D3D12_RESOURCE_STATE_PRESENT);turn(to,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_PRESENT);
        checked(show_commands->Close(),"D3D12 show list close");ID3D12CommandList* list=show_commands.Get();queue->ExecuteCommandLists(1,&list);
        picture_shown[size_t(picture)]=++show_value;checked(queue->Signal(show_fence.Get(),show_value),"D3D12 show fence signal");
        present(!picture_new);if(!repaint)picture_new=false;
    }
    void present(bool repeat){
        const bool adaptive=mk5timing::MayTear(sync_mode,tearing,exclusive,ahead);
        const auto before=GetTickCount64();HRESULT hr=swap->Present(adaptive?0:1,adaptive?DXGI_PRESENT_ALLOW_TEARING:0);last_present_result=uint32_t(hr);
        max_present_ms=std::max<uint64_t>(max_present_ms.load(),GetTickCount64()-before);
        if(hr==DXGI_STATUS_OCCLUDED){++occluded_presents;occluded_retry=GetTickCount64()+kOccludedRetryMs;repaint=true;return;}
        checked(hr,"DXGI Present");++displayed;if(repeat)++repeats;
        repaint=false;occluded_retry=0;
        DXGI_FRAME_STATISTICS refresh{};const bool counted=displayed>=60&&SUCCEEDED(swap->GetFrameStatistics(&refresh))&&refresh.SyncRefreshCount;
        LARGE_INTEGER stamp{};QueryPerformanceCounter(&stamp);{std::lock_guard<std::mutex> lock(stats_mutex);if(displayed>=60)display_timing.observe(stamp.QuadPart,frequency);
            if(counted){if(!refresh_from){refresh_first=refresh.SyncRefreshCount;refresh_from=refresh.SyncQPCTime.QuadPart;}refresh_last=refresh.SyncRefreshCount;refresh_to=refresh.SyncQPCTime.QuadPart;}}
        repeat_clock.presented(stamp.QuadPart);
    }
    void run(){
        try{
            // Always the monitor's own pixels: under Windows display scaling an unaware window is drawn smaller and stretched.
            if(!SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)&&physical_pixels())
                throw std::runtime_error("D3D12 pixel-aligned presentation requires per-monitor DPI awareness");
            WNDCLASSW c{};c.lpfnWndProc=proc;c.hInstance=GetModuleHandleW(nullptr);c.lpszClassName=L"Mk5TemporalScanout";c.hCursor=LoadCursorW(nullptr,IDC_ARROW);
            if(!RegisterClassW(&c) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)throw std::runtime_error("MK5 window registration failed");
            RECT rect{0,0,LONG(800*across*3/(down*4)),508};AdjustWindowRect(&rect,WS_OVERLAPPEDWINDOW,FALSE);
            hwnd=CreateWindowExW(0,c.lpszClassName,L"TriUnit Recomp | Alt+Enter fullscreen exclusivo | Esc",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,rect.right-rect.left,rect.bottom-rect.top,nullptr,nullptr,c.hInstance,this);
            if(!hwnd)throw std::runtime_error("MK5 window creation failed");
            if(fullscreen){MONITORINFO monitor{};monitor.cbSize=sizeof(monitor);GetMonitorInfoW(MonitorFromWindow(hwnd.load(),MONITOR_DEFAULTTONEAREST),&monitor);const auto& r=monitor.rcMonitor;SetWindowLongPtrW(hwnd.load(),GWL_STYLE,WS_POPUP);SetWindowPos(hwnd.load(),HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED);}
            // Shown at its final size with the loading picture, before the shaders compile and the game loads (6 to 10 s).
            loading.load();mk5hid::shared().listen(hwnd.load());ShowWindow(hwnd.load(),SW_SHOW);
            if(!IsWindowVisible(hwnd.load()))ShowWindow(hwnd.load(),SW_SHOW);   // the first call obeys a parent's STARTUPINFO SW_HIDE
            UpdateWindow(hwnd.load());
            // The bar has its own thread: the shaders hold this one. draw() ends it before the first Present.
            if(!loading.pixels.empty())loading_bar=std::thread([this,window=hwnd.load()]{
                SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);   // the client in the window's own pixels
                for(;!loaded;Sleep(16)){
                    RECT client{};HDC dc=GetClientRect(window,&client)?GetDC(window):nullptr;if(!dc)return;
                    const auto bar=loading.place(client).bar;IntersectClipRect(dc,bar.left,bar.top,bar.right,bar.bottom);
                    loading.paint(dc,client);ReleaseDC(window,dc);
                }
            });
            graphics();resize_buffers();
            {std::lock_guard<std::mutex> lock(state_mutex);ready=true;}ready_cv.notify_one();
            while(running){
                MSG msg{};while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
                if(!running)break;
                if(close_requested){
                    if(in_flight)wait_gpu();
                    running=false;break;
                }
                if(leave_exclusive){leave_exclusive=false;if(exclusive || placement_saved)change_mode(false);}
                if(toggle){toggle=false;if(!leave_exclusive)change_mode(!exclusive.load());}
                if(!leave_exclusive){
                    if(resize)resize_buffers();
                    if(!IsIconic(hwnd.load())&&(!occluded_retry||GetTickCount64()>=occluded_retry)){
                        LARGE_INTEGER now{};QueryPerformanceCounter(&now);
                        const bool due=high_refresh&&texture&&repeat_clock.due(now.QuadPart);
                        // Never block the producer on DXGI. Acquire a present slot
                        // before taking the newest mailbox frame, not after it.
                        if(!present_slot)present_slot=WaitForSingleObject(frame_ready,0)==WAIT_OBJECT_0;
                        if(ahead){
                            if(painting>=0&&fence->GetCompletedValue()>=fence_value){picture=painting;painting=-1;picture_new=true;}
                            const bool shown=present_slot&&picture>=0&&(due||repaint);
                            if(shown){show();present_slot=false;QueryPerformanceCounter(&now);}
                            // The next frame is taken when it does not hold a refresh that is about to come; after one, always.
                            if(painting<0&&(shown||!texture||picture<0||LONGLONG(repeat_clock.next)-now.QuadPart>paint_cost)){
                                const bool fresh=upload();
                                if(texture&&(fresh||picture<0)){draw(false);LARGE_INTEGER end{};QueryPerformanceCounter(&end);paint_cost=end.QuadPart-now.QuadPart;}
                            }
                        }
                        else if(present_slot&&(!high_refresh||due||!texture||repaint)){bool fresh=upload();if(texture&&(fresh||repaint||due)){draw(!fresh&&due);present_slot=false;}}
                    }
                }
                const auto now=GetTickCount64();
                const DWORD cooldown=occluded_retry>now?DWORD(occluded_retry-now):0;
                const bool visible=!leave_exclusive&&!IsIconic(hwnd.load())&&!cooldown;
                const bool wait_slot=visible&&!present_slot;
                const bool wait_refresh=visible&&present_slot&&high_refresh&&texture&&(!ahead||picture>=0);
                if(wait_refresh){
                    LARGE_INTEGER stamp{};QueryPerformanceCounter(&stamp);
                    arm_pace_timer(refresh_timer,LONGLONG(repeat_clock.next)-stamp.QuadPart,frequency);
                }
                // An occluded swap chain can signal immediately even when it cannot display.
                HANDLE waits[2]={wake,wait_slot?frame_ready:refresh_timer};
                const DWORD count=wait_slot||wait_refresh?2:1;
                const DWORD timeout=cooldown?cooldown:leave_exclusive?4:INFINITE;
                const DWORD waited=MsgWaitForMultipleObjectsEx(count,waits,timeout,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
                if(waited==WAIT_FAILED)throw std::runtime_error("MK5 presentation event wait failed");
                if(wait_slot&&waited==WAIT_OBJECT_0+1)present_slot=true;
            }
        }catch(const std::exception& e){
            {std::lock_guard<std::mutex> lock(state_mutex);failure=e.what();ready=true;}running=false;ready_cv.notify_one();
        }
        end_loading();if(compose_wake)SetEvent(compose_wake);
        retire_gpu();
        if(swap){swap->SetFullscreenState(FALSE,nullptr);exclusive=false;}
        if(hwnd)DestroyWindow(hwnd.load());
    }
    void check_failure(){std::lock_guard<std::mutex> lock(state_mutex);if(!failure.empty())throw std::runtime_error(failure);}
    void mark(unsigned section,LONGLONG now){if(mark_at)section_ticks[section]+=now-mark_at;mark_at=now;}
};
Mk5Window::Mk5Window(bool immediate_headroom,unsigned across,unsigned down):impl(std::make_unique<Impl>()){
    // MinGW sets up its float printing (gdtoa) on first use and registers an atexit cleanup then, under the runtime's exit
    // lock: a window thread printing its first float while the process exits deadlocks. Printed once here, first.
    {std::ostringstream first;first<<0.5;}
    impl->immediate_headroom=immediate_headroom;impl->across=across;impl->down=down;
    impl->settings();
    if(across*3!=down*4)impl->bezel=false;   // the TV frame's glass is 4:3
    LARGE_INTEGER frequency{};if(!QueryPerformanceFrequency(&frequency)||frequency.QuadPart<=0)throw std::runtime_error("MK5 presentation clock failed");
    impl->frequency=frequency.QuadPart;impl->interval=(impl->frequency*146234+4000000)/8000000;
    impl->pace_timer=make_pace_timer();
    if(impl->high_refresh){
        impl->refresh_timer=make_pace_timer();
        impl->compose_wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    }
    impl->wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    if(!impl->pace_timer || !impl->wake || (impl->high_refresh&&(!impl->refresh_timer||!impl->compose_wake)))throw std::runtime_error("MK5 presentation events failed");
    impl->ui=std::thread([this]{impl->run();});
    {std::unique_lock<std::mutex> lock(impl->state_mutex);impl->ready_cv.wait(lock,[this]{return impl->ready;});}
    try{
        impl->check_failure();
        if(impl->high_refresh)impl->compositor=std::thread([this]{impl->compose_frames();});
    }catch(...){impl->running=false;SetEvent(impl->wake);impl->ui.join();throw;}
}
Mk5Window::~Mk5Window(){
    impl->running=false;SetEvent(impl->wake);if(impl->hwnd)PostMessageW(impl->hwnd.load(),WM_CANCELMODE,0,0);
    if(impl->ui.joinable())impl->ui.join();
    if(impl->compositor.joinable())impl->compositor.join();
}
bool Mk5Window::Pump(bool match){
    impl->check_failure();
    if(!impl->pause_presses.exchange(0)||!match||!mk5pause::source.game)return impl->running;
    const auto& from=mk5pause::source;
    if(impl->pause_word.pixels.empty())impl->pause_word=mk5pause::Word(from.game,*from.program,*from.graphics,from.remastered);
    const auto show=[&](bool on){if(mk5audio::hold_output)mk5audio::hold_output(on);impl->paused=on;SetEvent(impl->wake);};
    LARGE_INTEGER from_here{},now{};QueryPerformanceCounter(&from_here);show(true);
    // A load asked for ends it (it is done between two frames); a save waits for its end, as the picture it keeps.
    const auto load=[&]{std::lock_guard<std::mutex> lock(impl->request_mutex);
        return std::find(impl->state_requests.begin(),impl->state_requests.end(),StateRequest::Load)!=impl->state_requests.end();};
    while(impl->running&&!impl->pause_presses.exchange(0)&&!load()){Sleep(8);Inputs({});impl->check_failure();}
    show(false);
    // The time held is no frame's: the raster clock and the measures move on by it.
    QueryPerformanceCounter(&now);const LONGLONG held=now.QuadPart-from_here.QuadPart;
    if(impl->next_due)impl->next_due+=held;
    if(impl->work_from)impl->work_from+=held;
    impl->mark_at+=held;if(auto& last=impl->producer_timing.previous)last+=uint64_t(held);
    return impl->running;
}
void Mk5Window::Mark(Section section){LARGE_INTEGER now{};QueryPerformanceCounter(&now);impl->marked=true;impl->mark(section,now.QuadPart);}
std::vector<Mk5Window::StateRequest> Mk5Window::TakeStateRequests(){
    std::lock_guard<std::mutex> lock(impl->request_mutex);return std::exchange(impl->state_requests,{});
}
BootDiInputs Mk5Window::Inputs(BootDiInputs base)const{
    std::array<bool,256> keys{};for(size_t i=0;i<keys.size();++i)keys[i]=impl->keys[i].load();
    const auto& c=impl->controls;std::array<uint32_t,2> held{{mk5controls::from_keys(c,0,keys),mk5controls::from_keys(c,1,keys)}};
    uint32_t buttons=0;
    if(impl->focused){
        // Players without an XInput pad take the HID controllers in arrival order.
        impl->pads.poll();const auto hid=mk5hid::shared().pads();size_t next=0;
        for(unsigned p=0;p<2;++p){
            if(const auto* g=impl->pads.player(p))buttons|=mk5pad::buttons(*g),held[p]|=mk5controls::from_pad(c,p,mk5pad::buttons(*g),mk5pad::directions(*g));
            else if(next<hid.size()){buttons|=hid[next].buttons;held[p]|=mk5controls::from_pad(c,p,hid[next].buttons,hid[next].directions);++next;}
        }
        impl->controller_count=impl->pads.count()+unsigned(hid.size());
    }else impl->controller_count=0;
    if(const bool down=buttons&mk5controls::pause_pad(c);down!=impl->pause_button){impl->pause_button=down;impl->pause_presses+=down;}
    for(unsigned p=0;p<2;++p){held[p]=mk5controls::clean(held[p],c.socd,impl->socd[p]);mk5training::held[p]=held[p];}
    base.in01=mk5controls::shared(held[0],held[1],base.in01,true);
    return base;
}
// Present's and PresentSwap's body: fill puts the frame in `pending` under the frame lock (record: the draw record too).
template<class Impl,class Fill> static void present_frame(Impl* impl,const std::vector<uint32_t>& pixels,unsigned width,unsigned height,
                                                          const std::vector<uint32_t>& backdrop,const std::vector<mk5training::Box>& boxes,
                                                          const mk5draw::Frame& draws,Fill&& fill,bool keep=false){
    impl->check_failure();if(!impl->running)return;
    {LARGE_INTEGER now{};QueryPerformanceCounter(&now);impl->mark(Mk5Window::kCompose,now.QuadPart);}
    if(impl->scenery_8x)for(const auto& context:draws.contexts){impl->screen_blocks+=context.world==-4;auto copy=context;impl->large_store->Offer(std::move(copy));}   // read, or left for the tool (F5: world -4, a screen's block)
    if(!keep&&(!width || !height || pixels.size()!=size_t(width)*height))throw std::runtime_error("MK5 window requires complete RGB frame");
    if(!backdrop.empty()&&backdrop.size()!=pixels.size())throw std::runtime_error("MK5 window requires complete backdrop frame");
    // The game's thread runs a step above normal: the picture's workers and the rest of the desktop do not hold a frame.
    if(!impl->producer_raised){impl->producer_raised=true;SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_ABOVE_NORMAL);}
    impl->own_core.Frame();
    {LARGE_INTEGER entry{};QueryPerformanceCounter(&entry);ULONG64 cycles=0;QueryThreadCycleTime(GetCurrentThread(),&cycles);cycles-=impl->cycles_from;char hitch[320]="";
        {std::lock_guard<std::mutex> lock(impl->stats_mutex);impl->mark(Mk5Window::kOffer,entry.QuadPart);
        {const auto audio=std::min(mk5audio::push_ticks.exchange(0),impl->section_ticks[Mk5Window::kGame]);impl->section_ticks[Mk5Window::kGame]-=audio;impl->section_ticks[Mk5Window::kAudio]=audio;}
        if(impl->work_from&&impl->frames>=60){impl->work_timing.duration(uint64_t(entry.QuadPart-impl->work_from),uint64_t(impl->frequency));
            const bool late=impl->next_due&&entry.QuadPart>impl->next_due;impl->late_frames+=late;
            // 8 late frames within 1200 (22 s) after the first 600: the 8x fighters may not fit this PC (2 cores: 55 late in
            // 2 min against 5 at 4x). The next 1200 frames are drawn at 4x; at most 2 late frames there keep 4x for the
            // session, more mean the PC is late for another reason (the reporter's wide frames) and 8x comes back for good.
            // Only on up to 4 logical cores: on 16 the test always ended in 8x, and cost the first fight 20 s of low resolution.
            if(static const bool few=std::thread::hardware_concurrency()<=4;few&&impl->large_store&&impl->frames>=600){
                if(impl->guard==0&&late){auto& at=impl->late_at;at[impl->late_next++%at.size()]=impl->frames;
                    if(impl->late_next>=at.size()&&impl->frames-at[impl->late_next%at.size()]<1200){impl->guard=1;impl->guard_late=0;impl->guard_at=impl->frames;impl->large_stopped=true;}}
                else if(impl->guard==1&&(impl->guard_late+=late,impl->frames-impl->guard_at>=1200)){
                    impl->guard=impl->guard_late<=2?2:3;impl->guard_at=impl->frames;impl->large_stopped=impl->guard==2;}
            }
            impl->cycles_sum+=cycles;impl->cycles_ticks+=entry.QuadPart-impl->work_from;
            for(unsigned k=0;k<Mk5Window::kSections;++k){impl->section_max[k]=std::max(impl->section_max[k],impl->section_ticks[k]);impl->section_sum[k]+=impl->section_ticks[k];}
            const auto ms=[&](LONGLONG ticks){return 1000.0*double(ticks)/double(impl->frequency);};
            if(impl->marked&&impl->hitch_lines<200&&ms(entry.QuadPart-impl->work_from)>25.0){++impl->hitch_lines;const auto& t=impl->section_ticks;
                std::snprintf(hitch,sizeof hitch,"{\"hitch_frame\":%llu,\"work_ms\":%.2f,\"input\":%.2f,\"game\":%.2f,\"status\":%.2f,\"other\":%.2f,\"compose\":%.2f,\"offer\":%.2f,\"audio\":%.2f,\"mhz\":%.0f,\"beside\":%.2f}\n",
                    static_cast<unsigned long long>(impl->frames),ms(entry.QuadPart-impl->work_from),ms(t[0]),ms(t[1]),ms(t[2]),ms(t[3]),ms(t[4]),ms(t[5]),ms(t[6]),double(cycles)/1000.0/ms(entry.QuadPart-impl->work_from),impl->own_core.beside);}}
        impl->section_ticks={};}
        if(*hitch)std::fputs(hitch,stderr);}
    if(!(impl->legacy_pacing&&mk5audio::GameAudioUsesOutputClock())){
    // Native raster clock, independent of audio packet boundaries. Never skip guest work.
    LARGE_INTEGER now{};QueryPerformanceCounter(&now);
    if(impl->controls.runAhead && impl->frames>=60)
        impl->ahead_guard.Frame(uint64_t(impl->next_due),uint64_t(now.QuadPart),uint64_t(impl->interval),mk5audio::output_guard_percent);
    if(impl->next_due>now.QuadPart){
        arm_pace_timer(impl->pace_timer,impl->next_due-now.QuadPart,impl->frequency);
        if(WaitForSingleObject(impl->pace_timer,INFINITE)!=WAIT_OBJECT_0)throw std::runtime_error("MK5 presentation wait failed");
        QueryPerformanceCounter(&now);
    }
    const bool output_clock=mk5audio::GameAudioUsesOutputClock();const int reserve=mk5audio::output_reserve_percent;
    impl->next_due=LONGLONG(mk5timing::ProducerDeadline(uint64_t(impl->next_due),uint64_t(now.QuadPart),
                                                        mk5timing::ProducerInterval(uint64_t(impl->interval),output_clock,reserve),output_clock,reserve>=100));
    }
    if(!keep){std::lock_guard<std::mutex> lock(impl->frame_mutex);
        auto& pending=impl->pending;
        if(pending.ready)++impl->coalesced;
        fill(pending,impl->scenery_8x||draws.serial||pending.draws.serial);
        pending.width=width;pending.height=height;pending.ready=true;
        if(impl->controls.training){
            for(unsigned p=0;p<2;++p)impl->history.Push(p,mk5training::held[p]);
            mk5training::Draw(pending.overlay,width,height,impl->history,boxes);
        }else pending.overlay.clear();
        impl->arena_notice.Draw(pending.overlay,width,height);
    }
    LARGE_INTEGER stamp{};QueryPerformanceCounter(&stamp);{std::lock_guard<std::mutex> lock(impl->stats_mutex);if(impl->frames>=60)impl->producer_timing.observe(stamp.QuadPart,impl->frequency);}
    impl->work_from=impl->mark_at=stamp.QuadPart;QueryThreadCycleTime(GetCurrentThread(),&impl->cycles_from);
    ++impl->frames;if(!keep)SetEvent(impl->compose_wake?impl->compose_wake:impl->wake);
}
void Mk5Window::Present(const std::vector<uint32_t>& pixels,unsigned width,unsigned height,
                        const std::vector<uint32_t>& backdrop,
                        const mk5presentation::FighterFrame& fighters,const std::vector<mk5training::Box>& boxes,
                        const mk5draw::Frame& draws,const std::vector<uint8_t>& emissive){
    if(!emissive.empty()&&emissive.size()!=pixels.size())throw std::runtime_error("MK5 window requires a complete emissive mask");
    present_frame(impl.get(),pixels,width,height,backdrop,boxes,draws,[&](auto& pending,bool record){
        pending.emissive=emissive;
        if(fighters.layers.empty()){
            pending.pixels=pixels;pending.backdrop=backdrop;
            pending.fighters.layers.clear();pending.fighters.dressing=fighters.dressing;
        }
        else pending.fighters=fighters;
        if(record){pending.draws=draws;pending.draws.contexts.clear();}   // as sampled: prepare_frame resolves it
    });
}
void Mk5Window::PresentSwap(std::vector<uint32_t>& pixels,unsigned width,unsigned height,std::vector<uint32_t>& backdrop,
                            mk5presentation::FighterFrame& fighters,const std::vector<mk5training::Box>& boxes,mk5draw::Frame& draws,
                            std::vector<uint8_t>* emissive){
    if(emissive&&!emissive->empty()&&emissive->size()!=pixels.size())throw std::runtime_error("MK5 window requires a complete emissive mask");
    present_frame(impl.get(),pixels,width,height,backdrop,boxes,draws,[&](auto& pending,bool record){   // Present's, by swaps
        if(emissive)pending.emissive.swap(*emissive);else pending.emissive.clear();
        if(fighters.layers.empty()){
            pending.pixels.swap(pixels);pending.backdrop.swap(backdrop);
            pending.fighters.layers.clear();pending.fighters.dressing=fighters.dressing;
        }
        else std::swap(pending.fighters,fighters);
        if(record){std::swap(pending.draws,draws);draws.contexts.swap(pending.draws.contexts);pending.draws.contexts.clear();}   // the caller keeps its contexts, as Present leaves them
    });
}
void Mk5Window::Keep(const mk5draw::Frame& draws){present_frame(impl.get(),{},0,0,{},{},draws,[](auto&,bool){},true);}
void Mk5Window::Frontier(uint32_t pc){if(impl->hwnd)PostMessageW(impl->hwnd.load(),kFrontier,pc,0);}
uint64_t Mk5Window::frames()const{return impl->frames;}
bool Mk5Window::RunAhead()const{return impl->controls.runAhead && impl->ahead_guard.Ask();}
bool Mk5Window::Behind()const{return impl->ahead_guard.Behind();}
bool Mk5Window::Training()const{return impl->controls.training;}
uint64_t Mk5Window::input_events()const{return impl->events;}
bool Mk5Window::GraphicsValidationEnabled()const{return impl->validate_graphics;}
std::string Mk5Window::presentation_json(bool live)const{
    std::lock_guard<std::mutex> lock(impl->stats_mutex);
    std::ostringstream s;s<<"{\"renderer\":\"D3D12-DXGI-flip\",\"vsync\":"<<((impl->sync_mode==0||!impl->tearing||impl->exclusive)?"true":"false")<<",\"sync_requested\":"<<impl->sync_mode<<",\"tearing_supported\":"<<(impl->tearing?"true":"false")<<",\"vrr_driver_monitor_verified\":false,\"fullscreen_start\":"<<(impl->fullscreen?"true":"false")<<",\"bezel\":"<<(impl->bezel?"true":"false")<<",\"color_mode\":"<<impl->color_mode<<",\"brightness\":"<<impl->brightness<<",\"gamepads_connected\":"<<impl->controller_count<<",\"gamepad_poll_ms\":4,\"native_frame_ms\":18.27925,\"high_refresh\":"<<(impl->high_refresh?"true":"false")<<",\"run_ahead\":\""<<(!impl->controls.runAhead?"off":impl->ahead_guard.stopped?"stopped":"on")<<"\""<<",\"fighters_8x_guard\":\""<<(!impl->large_store?std::string("off"):std::array<const char*,4>{"on","testing@","stopped@","restored@"}[impl->guard]+(impl->guard?std::to_string(impl->guard_at):std::string()))<<"\""<<",\"audio_reserve_percent\":"<<mk5audio::output_reserve_percent.load()<<",\"repeated_frames\":"<<impl->repeats<<",\"producer_intervals\":"<<impl->producer_timing.json()<<",\"producer_work_ms\":"<<impl->work_timing.json()<<",\"late_frames\":"<<impl->late_frames<<",\"present_call_intervals\":"<<impl->display_timing.json()<<",\"ui_thread_isolated\":true,\"exclusive\":"<<(impl->exclusive?"true":"false")
      <<",\"submitted_frames\":"<<impl->frames<<",\"displayed_frames\":"<<impl->displayed<<",\"coalesced_host_frames\":"<<impl->coalesced
      <<",\"stage_gpu_us\":"<<impl->stage_gpu_us<<",\"stage_gpu_scale\":"<<impl->stage_gpu_rung<<",\"stages_ready\":"<<mk5stage::gpu_stages<<",\"stage_painted\":"<<impl->stage_painted<<",\"stage_gpu_slow\":"<<int(mk5stage::gpu_slow)<<",\"frame_queue_limit\":"<<impl->frame_queue_limit
      <<",\"frame_preparation_ms\":"<<impl->prepare_timing.json()
      <<",\"mode_transitions\":"<<impl->toggles<<",\"mode_errors\":"<<impl->mode_errors<<",\"last_mode_hresult\":"<<impl->last_mode_error
      <<",\"occluded_present_attempts\":"<<impl->occluded_presents<<",\"last_present_hresult\":"<<impl->last_present_result<<",\"max_present_ms\":"<<impl->max_present_ms
      <<",\"filter\":\""<<mk5video::sampling_names[size_t(impl->filter)]<<"\""
      <<",\"scale_mode\":"<<impl->scale_mode<<",\"viewport_width\":"<<impl->viewport_width<<",\"viewport_height\":"<<impl->viewport_height
      <<",\"viewport_x\":"<<impl->viewport_x<<",\"viewport_y\":"<<impl->viewport_y
      <<",\"surface_width\":"<<impl->surface_width<<",\"surface_height\":"<<impl->surface_height
      <<",\"monitor_width\":"<<impl->monitor_width<<",\"monitor_height\":"<<impl->monitor_height
      <<",\"display_mode\":\""<<impl->mode_width<<"x"<<impl->mode_height<<"@"<<impl->mode_hz<<"\""
      <<(live||impl->refresh_to<=impl->refresh_from?std::string():",\"refresh_measured_hz\":"+std::to_string(double(impl->refresh_last-impl->refresh_first)*double(impl->frequency)/double(impl->refresh_to-impl->refresh_from)))
      <<",\"dpi\":"<<impl->dpi<<",\"dpi_aware\":"<<(impl->dpi_aware?"true":"false")
      <<",\"cas_amount\":"<<impl->cas_amount<<",\"bilateral_amount\":"<<impl->bilateral_amount<<",\"smaa\":"<<(impl->smaa_enabled?"true":"false")
      <<","<<impl->crt.json(impl->crt_integer_vertical)<<",\"source_width\":"<<impl->reported_source_width<<",\"source_height\":"<<impl->reported_source_height
      <<",\"draw_submit_fence_us\":"<<impl->draw_fence_us<<",\"draw_submit_fence_max_us\":"<<impl->draw_fence_max_us
      <<",\"gpu_reuse_wait_max_us\":"<<impl->gpu_reuse_wait_max_us
      <<",\"scalefx_amount\":"<<impl->scalefx_amount<<",\"scalefx_passes\":"<<(impl->scalefx_amount?5:0)
      // The summary is in whole codes. Color rounding is checked at fractional precision.
      <<",\"gpu_validation_tolerance\":"<<std::max(impl->validation_tolerance(),unsigned(impl->color_adjusted()))
      <<",\"gpu_validation_frames\":"<<impl->validation_frames<<",\"gpu_validation_mismatches\":"<<impl->validation_mismatches<<",\"gpu_validation_max_error\":"<<impl->validation_max_error<<",\"gpu_validation_bezel_pixels\":"<<impl->validation_bezel_pixels<<",\"gpu_validation_subtexel_pixels\":"<<impl->validation_subtexel_pixels
      <<",\"bicubic_stage_frames\":"<<impl->stage_frames<<",\"bicubic_stage_validation_frames\":"<<impl->stage_validation_frames
      <<",\"bicubic_fighter_frames\":"<<impl->fighter_frames
      <<",\"bicubic_fighter_validation_frames\":"<<impl->fighter_validation_frames
      <<",\"scenery_8x_frames\":"<<impl->piece_frames<<",\"scenery_8x_validation_frames\":"<<impl->piece_validation_frames<<",\"scenery_8x_pixels\":"<<impl->piece_pixels
      <<",\"stain_8x_pixels\":"<<impl->stain_pixels<<",\"stain_shown_pixels\":"<<impl->stain_shown<<",\"hud_8x_pixels\":"<<impl->hud_pixels<<",\"hud_8x_pictures\":"<<impl->hud_made;
    if(impl->validate_graphics)s   // validation only: MK1's live status (session.py) holds at most 4096 bytes
      <<",\"hud_hash\":["<<impl->hud_hash_frames<<","<<impl->hud_hash<<"]"<<",\"hud_reference_diffs\":"<<impl->hud_reference_diffs<<",\"pieces_unscaled_frames\":"<<impl->pieces_unscaled;
    if(impl->validate_graphics&&!live)s   // the lists and counters: the final report only
      <<",\"hud_mask_check\":["<<[&]{std::string s;for(const auto& n:impl->hud_check)s+=(s.empty()?"":",")+std::to_string(n.load());return s;}()<<"]"<<",\"hud_frames\":\""<<impl->hud_frames<<"\""<<",\"hud_fade\":["<<[&]{std::string s;for(const auto& n:impl->hud_fade)s+=(s.empty()?"":",")+std::to_string(n.load());return s;}()<<"]"<<",\"hud_mask_samples\":\""<<impl->hud_samples<<"\"";
    s<<",\"screen_8x_pixels\":"<<impl->screen_pixels<<",\"screen_8x_offered\":"<<impl->screen_offered<<",\"screen_8x_blocks\":"<<impl->screen_blocks<<",\"scenery_8x_shadow_pixels\":"<<impl->shadow_pixels<<",\"scenery_8x_shadow_seen\":"<<impl->shadow_seen<<",\"scenery_8x_share\":"<<(impl->piece_shown_pixels?double(impl->piece_pixels)/double(impl->piece_shown_pixels):0.0)
      <<",\"fade_8x\":["<<[&]{std::string s;for(const auto& n:impl->fade_count)s+=(s.empty()?"":",")+std::to_string(n.load());return s;}()<<"],\"fade_8x_validation_frames\":"<<impl->fade_validation_frames<<",\"cycle_8x_validation_frames\":"<<impl->cycle_validation_frames
      <<",\"left_8x\":["<<[&]{std::string s;for(const auto& n:impl->left_count)s+=(s.empty()?"":",")+std::to_string(n.load());return s;}()<<"]"
      <<",\"store_evicted\":"<<(impl->large_store?impl->large_store->Counters().first:0)<<",\"store_fighter_waits\":"<<(impl->large_store?impl->large_store->Counters().second:0)
      <<",\"large_fighter_frames\":"<<impl->large_frames<<",\"large_fighter_validation_frames\":"<<impl->large_validation_frames
      <<",\"draw_record_frames\":"<<impl->draw_frames<<",\"draw_record_pixels\":{"<<[&]{std::string s;
          for(size_t k=0;k<impl->draw_pixels.size();++k)s+=std::string(k?",":"")+"\""+mk5draw::kWriterNames[k]+"\":"+std::to_string(impl->draw_pixels[k].load());
          return s;}()<<"}"
      <<",\"draw_record_share\":"<<[&]{const uint64_t shown=impl->draw_pixels[0]+impl->draw_pixels[1]+impl->draw_pixels[2]+impl->draw_pixels[3]+impl->draw_pixels[5];
          return shown?double(impl->draw_pixels[5])/double(shown):0.0;}()
      <<",\"gpu_validation_image_hash\":"<<impl->validation_image_hash
      <<",\"hdr\":\""<<std::array<const char*,4>{"off","hdr10","windows-sdr","unsupported"}[size_t(impl->hdr_state.load())]<<"\""
      <<",\"hdr_paper_nits\":"<<impl->hdr_settings.paper<<",\"hdr_peak_nits\":"<<impl->hdr_settings.peak<<",\"hdr_highlights\":"<<impl->hdr_settings.highlights
      <<",\"hdr_validation_frames\":"<<impl->hdr_validation_frames<<",\"hdr_validation_mismatches\":"<<impl->hdr_validation_mismatches
      <<[&]{std::string s;if(live||!impl->marked)return s;   // the final report only: the live status holds 4096 bytes
          static constexpr const char* names[]={"input","game","status","other","compose","offer","audio"};const double n=double(std::max<uint64_t>(impl->work_timing.n,1));
          for(unsigned k=0;k<Mk5Window::kSections;++k){char item[96];std::snprintf(item,sizeof item,"%s\"%s\":[%.3f,%.2f]",k?",":"",names[k],
              1000.0*double(impl->section_sum[k])/double(impl->frequency)/n,1000.0*double(impl->section_max[k])/double(impl->frequency));s+=item;}
          return ",\"work_sections_mean_max_ms\":{"+s+"},\"core_moves\":"+std::to_string(impl->own_core.moves)+",\"hitch_lines\":"+std::to_string(impl->hitch_lines)+",\"game_thread_mhz\":"+std::to_string(impl->cycles_ticks?int(double(impl->cycles_sum)*double(impl->frequency)/double(impl->cycles_ticks)/1e6):0);}()
      <<",\"move_size_enter\":"<<impl->move_enter<<",\"move_size_exit\":"<<impl->move_exit<<",\"physical_aspect\":\""<<(impl->source_aspect?"source":impl->across*3==impl->down*4?"4:3":"wide")<<"\"}";return s.str();
}
