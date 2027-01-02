// mk5_large_store.hpp: the SDL game window's 8x fighter pictures, with a stand-in reader (no PNG, no GPU).
#include "mk5_large_store.hpp"
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace {
void verify(bool value,const char* why){if(!value)throw std::runtime_error(why);}
namespace fs=std::filesystem;
using mk5presentation::FighterLayer;using mk5presentation::LargeFighter;using mk5presentation::LargeStore;
FighterLayer layer(unsigned w,unsigned h,uint32_t seed){
    FighterLayer l;l.width=w;l.height=h;l.smooth=true;l.pixels.resize(size_t(w)*h);
    for(size_t i=0;i<l.pixels.size();++i)l.pixels[i]=0xff000000u|(seed*2654435761u+uint32_t(i));
    return l;
}
std::string name(uint64_t key){char n[17];std::snprintf(n,sizeof n,"%016llx",static_cast<unsigned long long>(key));return n;}
// The stand-in reader: a file whose text is "<width> <height> <argb>" is a picture of that size, every pixel argb.
std::shared_ptr<LargeFighter> read(const fs::path& path){
    std::ifstream file(path);unsigned w=0,h=0;uint32_t argb=0;if(!(file>>w>>h>>std::hex>>argb))return nullptr;
    auto art=std::make_shared<LargeFighter>();art->width=w;art->height=h;art->pixels.assign(size_t(w)*h,argb);return art;
}
void picture(const fs::path& folder,const FighterLayer& l,uint32_t argb,int grow=0){
    const unsigned w=(l.width+4)*8+unsigned(grow),h=(l.height+4)*8;
    std::ofstream(folder/(name(mk5presentation::LayerKey(l))+".png"))<<w<<' '<<h<<' '<<std::hex<<argb;
}
}

int main(){
    const fs::path folder=fs::temp_directory_path()/("mk5-large-store-"+std::to_string(std::random_device{}()));
    try{
        fs::create_directories(folder);
        const auto a=layer(10,20,1),b=layer(6,6,2),c=layer(5,7,3),wrong=layer(9,9,4);
        picture(folder,a,0x80ff4010u);picture(folder,c,0xff102030u);picture(folder,wrong,0xffffffffu,8);   // wrong: 8 columns too wide
        std::atomic<bool> looked{false};   // a file is read only once the first look was taken: the worker may be faster than it
        const auto after=[&](const fs::path& path){while(!looked)std::this_thread::yield();return read(path);};
        {
            LargeStore store(folder,after);
            const bool none=!store.Find(a);looked=true;verify(none,"the first frame of a layer draws it at 4x: its picture is asked for, not waited on");
            store.Find(b);store.Find(wrong);store.Settle();
            const auto art=store.Find(a);
            verify(art&&art->width==(10+4)*8&&art->height==(20+4)*8,"a picture of the layer's 8x size is drawn once read");
            verify(art->pixels.front()==0x80804010u,"colour is cut to the coverage (0x80): colour times coverage, as on Windows");
            verify(!store.Find(wrong),"a picture of another size is not drawn");
            verify(!store.Find(b),"a layer without a picture stays at 4x");
            verify(store.Evicted()==0,"nothing dropped under the budget");
        }
        const auto pending=folder/"pending"/(name(mk5presentation::LayerKey(b))+".layer");
        verify(fs::exists(pending),"a layer without a picture is left for the tool in pending/");
        {
            std::ifstream file(pending,std::ios::binary);uint32_t head[3]{};file.read(reinterpret_cast<char*>(head),sizeof head);
            std::vector<uint32_t> argb(36);file.read(reinterpret_cast<char*>(argb.data()),36*4);
            verify(head[0]==0x3158384cu&&head[1]==6&&head[2]==6&&argb==b.pixels&&file.peek()==EOF,"pending/<key>.layer: L8X1, width, height, the ARGB pixels");
        }
        std::map<std::string,uint64_t> seen;
        {std::ifstream file(folder/"seen.txt");std::string key;uint64_t frames=0;while(file>>key>>frames)seen[key]=frames;}
        verify(seen[name(mk5presentation::LayerKey(a))]==2&&seen[name(mk5presentation::LayerKey(b))]==2,"seen.txt: the frames each layer was drawn in");
        {
            LargeStore store(folder,read);store.Find(a);store.Settle();
        }
        {std::ifstream file(folder/"seen.txt");std::string key;uint64_t frames=0;while(file>>key>>frames)seen[key]=frames;}
        verify(seen[name(mk5presentation::LayerKey(a))]==3,"a later session adds its frames to seen.txt");
        for(const char* const game:{"mk1","mk2"}){   // MK1's and MK2's own folders: the picture of before stands in and the layer is asked for refined, until <key>-2.png is there
            const auto own=folder/game;fs::create_directories(own);const auto key=name(mk5presentation::LayerKey(a)),asked=(own/"pending"/(name(std::min(mk5presentation::LayerKey(a),mk5presentation::TurnedKey(a.width,a.height,a.pixels)))+".layer")).string();
            picture(own,a,0xff102030u);
            {LargeStore store(own,read);store.Find(a);store.Settle();const auto old=store.Find(a);verify(old&&old->pixels.front()==0xff102030u,"refined: the picture of before is drawn meanwhile");}
            {std::ifstream file(asked,std::ios::binary);uint32_t magic=0;file.read(reinterpret_cast<char*>(&magic),4);verify(magic==0x3258384cu,"refined: the layer is left as L8X2");}
            fs::remove(asked);picture(own,a,0xff405060u);fs::rename(own/(key+".png"),own/(key+"-2.png"));picture(own,a,0xff102030u);
            {LargeStore store(own,read);store.Find(a);store.Settle();const auto now=store.Find(a);verify(now&&now->pixels.front()==0xff405060u&&!fs::exists(asked),"refined: the refined picture is drawn and nothing is asked");}
        }
        {
            // A fighter who faces the other way: one refined picture for both, one request under the smaller key with the frames of
            // both; a pose cut by the frame's edge is asked for only once it stayed there.
            using namespace mk5presentation;
            const auto own=folder/"turn"/"mk1",wait=own/"pending";fs::create_directories(own);
            const auto left=layer(10,20,31);auto right=left;Turn(right.pixels,right.width);
            verify(TurnedKey(10,20,left.pixels)==LayerKey(right)&&LayerKey(right)!=LayerKey(left),"a turned pose has a key of its own");
            const bool first=LayerKey(left)<LayerKey(right);const auto small=name(first?LayerKey(left):LayerKey(right)),large=name(first?LayerKey(right):LayerKey(left));
            {LargeStore store(own,read);store.Find(left);store.Find(right);store.Find(right);store.Settle();}
            verify(fs::exists(wait/(small+".layer"))&&!fs::exists(wait/(large+".layer")),"both sides are asked for once");
            {std::ifstream file(wait/(small+".layer"),std::ios::binary);uint32_t head[3]{};file.read(reinterpret_cast<char*>(head),sizeof head);std::vector<uint32_t> argb(200);file.read(reinterpret_cast<char*>(argb.data()),800);
             verify(argb==(first?left:right).pixels,"with the pixels its key names");}
            {std::ifstream file(own/"seen.txt");std::string key;uint64_t frames=0;file>>key>>frames;verify(key==small&&frames==3&&!(file>>key),"and the frames of both");}
            fs::remove(wait/(small+".layer"));
            const auto marked=[](const fs::path& path)->std::shared_ptr<LargeFighter>{   // its first column marked
                auto art=std::make_shared<LargeFighter>();art->width=14*8;art->height=24*8;art->pixels.assign(size_t(14*8)*(24*8),0xff202020u);if(!fs::exists(path))return nullptr;
                for(size_t at=0;at<art->pixels.size();at+=art->width)art->pixels[at]=0xff0000ffu;
                return art;};
            for(const auto& made:{small,large}){   // whichever side has the picture
                std::ofstream(own/(made+"-2.png"))<<"x";
                LargeStore store(own,marked);store.Find(left);store.Find(right);store.Settle();const auto l=store.Find(left),r=store.Find(right);
                const bool is_left=(made==small)==first;const auto& same=is_left?l:r;const auto& other=is_left?r:l;
                verify(same&&other&&same->pixels.front()==0xff0000ffu&&other->pixels.front()==0xff202020u&&other->pixels[14*8-1]==0xff0000ffu,"the other side is drawn from the picture turned");
                verify(fs::is_empty(wait),"and nothing is asked");fs::remove(own/(made+"-2.png"));
            }
            LargeStore store(own,read);for(uint64_t k=1;k<kCutFrames;++k)store.Find(left,false);
            store.Settle();verify(fs::is_empty(wait),"a pose cut by the edge is not asked for as it passes");
            store.Find(left,false);store.Settle();verify(fs::exists(wait/(small+".layer")),"one that stays there is");
            auto passed=layer(10,20,32);store.Find(passed,false);store.Settle();store.Find(passed);store.Settle();verify(std::distance(fs::directory_iterator(wait),fs::directory_iterator())==2,"nor is one whole later forgotten");
        }
        {
            // A budget of one picture of a: reading c drops the least recently drawn (a), which is asked for again when drawn.
            LargeStore store(folder,after,size_t(14*8)*(24*8)*4);
            store.Find(a);store.Settle();verify(bool(store.Find(a)),"a is in memory");
            store.Find(c);store.Settle();verify(bool(store.Find(c)),"c is read");
            looked=false;const bool left=store.Evicted()==1&&!store.Find(a);looked=true;verify(left,"over the budget the least recently drawn picture leaves");
            store.Settle();verify(bool(store.Find(a)),"and is read again when drawn again");
        }
        {
            // A body (it has an empty pixel) is never at 4x: a picture made here stands in until the file's is read, and for good without one.
            auto body=layer(12,16,5),lone=layer(12,16,6);for(auto* l:{&body,&lone})for(unsigned k=0;k<12;++k)l->pixels[k]=0;
            picture(folder,body,0xff0a0b0cu);
            std::atomic<bool> looked{false};   // the file is read only once the first picture was looked at: on a busy machine it came before
            LargeStore store(folder,[&](const fs::path& path){while(!looked)std::this_thread::yield();return read(path);},size_t(16*8)*(20*8)*4*2);
            const auto made=store.Find(body);looked=true;verify(made&&made->width==16*8&&made->height==20*8,"a body is drawn at 8x from its first frame");
            const auto at=[&](int x,int y){return made->pixels[size_t(y)*made->width+unsigned(x)];};
            verify(at(8*8,12*8)>>24==255&&!(at(8*8,8)>>24)&&!(at(2,12*8)>>24),"whole inside its cut-out, nothing past it");
            store.Settle();const auto real=store.Find(body);verify(real&&real->pixels.front()==0xff0a0b0cu,"the file's picture takes its place");
            store.Find(lone);store.Settle();verify(bool(store.Find(lone)),"without a file it stays");
            for(int k=7;k<12;++k){auto more=layer(12,16,k);more.pixels[0]=0;store.Find(more);store.Settle();}
            verify(store.Evicted()==5,"and it counts in the budget");
        }
        {
            // A frame's layers at once: each its own picture, the same as one at a time, the pose shown twice included.
            std::vector<FighterLayer> all;for(int k=20;k<26;++k){auto l=layer(12,16,k);for(unsigned j=0;j<12;++j)l.pixels[j]=0;all.push_back(std::move(l));}
            all.push_back(all[0]);all.push_back(all[1]);all[1].smooth=false;
            LargeStore store(folder,read);const auto large=FindAll(store,all);verify(large.size()==8&&!large[1],"a layer that is no fighter has none");
            for(size_t k=0;k<8;++k)if(k!=1){const auto one=StandIn(all[k]);verify(large[k]&&one&&large[k]->pixels==one->pixels,"every new layer has its own picture");}
            std::vector<FighterLayer> parts(3,all[3]);for(auto& l:parts)l.mask.assign(1,1);
            struct Count{unsigned n=0;std::shared_ptr<const LargeFighter> Find(const FighterLayer&,bool){++n;return std::make_shared<LargeFighter>();}bool New(const FighterLayer&){return true;}}count;
            const auto shared=FindAll(count,parts);verify(count.n==1&&shared[0]&&shared[0]==shared[1]&&shared[0]==shared[2],"a pose's pieces ask for its picture once");
        }
        {
            // A folder half full loses the layers the tool never draws (seen in fewer than kRareFrames frames), not the others.
            const auto wait=folder/"wait";fs::create_directories(wait/"pending");
            {std::ofstream seen(wait/"seen.txt");for(int k=0;k<4;++k){std::ofstream(wait/"pending"/(name(uint64_t(k))+".layer"))<<k;if(k<3)seen<<name(uint64_t(k))<<' '<<k+1<<'\n';}}
            verify(mk5presentation::PendingLayers(wait,10)==4&&fs::exists(wait/"pending"/(name(0)+".layer")),"a folder with room keeps every layer");
            verify(mk5presentation::PendingLayers(wait,8)==2&&!fs::exists(wait/"pending"/(name(0)+".layer"))&&!fs::exists(wait/"pending"/(name(1)+".layer")),"a half full one loses the rare ones");
            verify(fs::exists(wait/"pending"/(name(2)+".layer"))&&fs::exists(wait/"pending"/(name(3)+".layer")),"three frames, or no line, and a layer waits");
        }
        fs::remove_all(folder);
    }catch(const std::exception& error){
        std::error_code ignored;fs::remove_all(folder,ignored);
        std::cerr<<"large-store: "<<error.what()<<"\n";return 1;
    }
    std::cout<<"large-store: ok\n";return 0;
}
