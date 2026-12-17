#pragma once
// The fighters' 8x pictures for the SDL game window (Linux, macOS): mk5_window.cpp's LargeStore without the scenery blocks
// (the 8x scenery is off unless asked, and the SDL window does not draw it yet), with the picture reader handed in (SDL's
// PNG loader there; a stand-in in the tests). The files are the same: <folder>/<key>.png is a layer's picture, made outside
// the game (tools/remaster/sprites.py); a layer without one is left as <folder>/pending/<key>.layer for that tool (the words
// "L8X1", width, height, then its ARGB pixels), and <folder>/seen.txt adds up every session's frames per layer.
// Pictures are read on a thread of their own, so that no frame waits for the disk: a layer is drawn at 4x until its
// picture is in memory. shortcut: a picture made while the game runs is seen on the next start, as on Windows.
#include "mk5_fighter_8x.hpp"
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>

namespace mk5presentation {
class LargeStore {
public:
    using Art=std::shared_ptr<const LargeFighter>;
    // The picture at path as BGRA words (0xAARRGGBB), or null when the file is missing or unreadable.
    using Reader=std::function<std::shared_ptr<LargeFighter>(const std::filesystem::path&)>;
    static constexpr size_t kBudget=size_t(512)<<20;   // bytes of pictures kept, the least recently drawn leaving first
    static constexpr unsigned kPending=4096;           // layers left for the tool at most (about 150 MB)
    static constexpr uint32_t kLayerMagic=0x3158384c;  // "L8X1" (tools/remaster/sprites.py)
    LargeStore(std::filesystem::path where,Reader reader,size_t budget=kBudget)
        :folder(std::move(where)),read(std::move(reader)),budget(budget),worker([this]{Work();}){}
    LargeStore(const LargeStore&)=delete;LargeStore& operator=(const LargeStore&)=delete;
    ~LargeStore(){
        {std::lock_guard<std::mutex> lock(mutex);stop=true;}wake.notify_one();worker.join();
        if(!shown.empty())try{Count();}catch(...){}   // a full disk loses this session's counts, nothing else
    }
    // The layer's picture if it is in memory. The first call for a layer asks the worker for it.
    Art Find(const FighterLayer& layer){
        constexpr unsigned border=2*fighter_margin,scale=large_scale;
        const auto key=LayerKey(layer);
        std::lock_guard<std::mutex> lock(mutex);
        const auto [entry,fresh]=known.try_emplace(key);
        if(fresh){asked.push_back({key,layer.width,layer.height,(layer.width+border)*scale,(layer.height+border)*scale,layer.pixels});reading.insert(key);wake.notify_one();}
        else if(!entry->second.art&&reading.count(key))++fighter_waits;
        entry->second.used=++clock;++shown[key];
        return entry->second.art;
    }
    // Diagnostics (the log): pictures dropped for the budget; draws of a layer whose picture was still being read.
    uint64_t Evicted()const{return evicted.load();}
    uint64_t FighterWaits()const{return fighter_waits.load();}
    // Until the worker has taken every request made so far (the tests).
    void Settle(){std::unique_lock<std::mutex> lock(mutex);idle.wait(lock,[&]{return asked.empty()&&reading.empty();});}
private:
    struct Entry{Art art;uint64_t used=0;};
    struct Ask{uint64_t key;unsigned width,height,large_w,large_h;std::vector<uint32_t> argb;};
    const std::filesystem::path folder;const Reader read;const size_t budget;
    std::mutex mutex;std::condition_variable wake,idle;
    std::map<uint64_t,Entry> known;   // every layer asked for; without art: not read yet, or it has no picture
    std::deque<Ask> asked;std::unordered_set<uint64_t> reading;
    std::unordered_map<uint64_t,uint64_t> shown;   // frames each layer was drawn in this session, for seen.txt
    size_t bytes=0;uint64_t clock=0;unsigned pending=0;bool stop=false;
    std::atomic<uint64_t> evicted{0},fighter_waits{0};
    std::thread worker;   // last: it starts once the members above exist

    static std::string Name(uint64_t key){char name[17];std::snprintf(name,sizeof name,"%016llx",static_cast<unsigned long long>(key));return name;}
    // The picture, colour times coverage: a file with more colour than coverage is cut to it. Its size must be the layer's.
    Art Picture(const Ask& ask)const{
        const auto path=folder/(Name(ask.key)+".png");
        std::error_code missing;if(!std::filesystem::exists(path,missing))return nullptr;
        auto art=read(path);
        if(!art||art->width!=ask.large_w||art->height!=ask.large_h||art->pixels.size()!=size_t(art->width)*art->height)return nullptr;
        for(auto& pixel:art->pixels){
            const uint32_t alpha=pixel>>24;uint32_t cut=alpha<<24;
            for(unsigned shift=0;shift<24;shift+=8)cut|=std::min((pixel>>shift)&255,alpha)<<shift;
            pixel=cut;
        }
        return art;
    }
    // The layer as the tool reads it. Whole or absent.
    void Leave(const Ask& ask){
        if(ask.argb.empty())return;
        const auto directory=folder/"pending",path=directory/(Name(ask.key)+".layer"),partial=directory/(Name(ask.key)+".tmp");
        if(pending>=kPending||std::filesystem::exists(path))return;
        std::filesystem::create_directories(directory);
        {std::ofstream file(partial,std::ios::binary);
         const uint32_t head[3]={kLayerMagic,ask.width,ask.height};
         file.write(reinterpret_cast<const char*>(head),sizeof head);
         file.write(reinterpret_cast<const char*>(ask.argb.data()),std::streamsize(ask.argb.size()*4));
         file.close();
         if(!file){std::error_code ignored;std::filesystem::remove(partial,ignored);return;}}
        std::filesystem::rename(partial,path);++pending;
    }
    void Work(){
        std::error_code failed;
        for(std::filesystem::directory_iterator file(folder/"pending",failed),end;!failed&&file!=end;file.increment(failed))
            pending+=file->path().extension()==".layer";
        std::unique_lock<std::mutex> lock(mutex);
        while(wake.wait(lock,[&]{return stop||!asked.empty();}),!stop){
            Ask ask=std::move(asked.front());asked.pop_front();const uint64_t key=ask.key;
            lock.unlock();
            Art art;
            try{art=Picture(ask);if(!art)Leave(ask);}catch(...){}   // an unreadable picture or a full disk leaves the layer at 4x
            lock.lock();reading.erase(key);
            if(art){
                known[key].art=art;bytes+=art->pixels.size()*4;
                while(bytes>budget){
                    auto oldest=known.end();
                    for(auto entry=known.begin();entry!=known.end();++entry)
                        if(entry->second.art&&entry->first!=key&&(oldest==known.end()||entry->second.used<oldest->second.used))oldest=entry;
                    if(oldest==known.end())break;
                    bytes-=oldest->second.art->pixels.size()*4;known.erase(oldest);++evicted;   // asked for again when drawn again
                }
            }
            if(asked.empty()&&reading.empty())idle.notify_all();
        }
        idle.notify_all();
    }
    // seen.txt, lines "<key> <frames>": every session's frames per layer added up. The tool draws the most seen pending
    // layers first and the launcher shows the share of those frames that already have a picture.
    void Count()const{
        const auto path=folder/"seen.txt",partial=folder/"seen.tmp";
        std::unordered_map<uint64_t,uint64_t> total=shown;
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
};
}
