// mk5_large_store.hpp: the SDL game window's 8x fighter pictures, with a stand-in reader (no PNG, no GPU).
#include "mk5_large_store.hpp"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <stdexcept>
#include <string>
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
        {
            LargeStore store(folder,read);
            verify(!store.Find(a),"the first frame of a layer draws it at 4x: its picture is asked for, not waited on");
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
        {
            // A budget of one picture of a: reading c drops the least recently drawn (a), which is asked for again when drawn.
            LargeStore store(folder,read,size_t(14*8)*(24*8)*4);
            store.Find(a);store.Settle();verify(bool(store.Find(a)),"a is in memory");
            store.Find(c);store.Settle();verify(bool(store.Find(c)),"c is read");
            verify(store.Evicted()==1&&!store.Find(a),"over the budget the least recently drawn picture leaves");
            store.Settle();verify(bool(store.Find(a)),"and is read again when drawn again");
        }
        fs::remove_all(folder);
    }catch(const std::exception& error){
        std::error_code ignored;fs::remove_all(folder,ignored);
        std::cerr<<"large-store: "<<error.what()<<"\n";return 1;
    }
    std::cout<<"large-store: ok\n";return 0;
}
