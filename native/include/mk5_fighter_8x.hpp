#pragma once
// The Remastered fighters at 8x. A fighter layer whose upscaled version exists is drawn from it, over the 4x picture; the
// others stay 4x bicubic. The versions are made outside the game (tools/remaster/sprites.py), never by the game.
#include "mk5_fighter_bicubic.hpp"
#include <memory>

namespace mk5presentation {
inline constexpr unsigned large_scale=8;
// A layer's 8x version: colour times coverage and coverage (BGRA), fighter_margin pixels of border on every side.
struct LargeFighter {unsigned width=0,height=0;std::vector<uint32_t> pixels;};
using LargeFighters=std::vector<std::shared_ptr<const LargeFighter>>;   // one per layer of a frame; empty: none
struct LargeTile {int x=0,y=0;unsigned width=0,height=0;std::vector<uint32_t> pixels;};   // a rectangle of the 8x frame

// What names a layer's 8x version: its size and pixels (FNV-1a), wherever it is on the screen.
// shortcut: 64 bits and the pixels are not compared; a clash would draw another pose's picture, take a longer key if one is ever seen.
inline uint64_t LayerKey(const FighterLayer& layer){
    uint64_t hash=14695981039346656037ull;
    const auto mix=[&hash](uint32_t value){hash=(hash^value)*1099511628211ull;};
    mix(layer.width);mix(layer.height);
    for(const auto pixel:layer.pixels)mix(pixel);
    return hash;
}

// The layers drawn at 8x: the smooth ones with a version of their size, but for one that a later layer left at 4x
// overlaps (the 8x picture lies over the whole 4x one, so it would come out on top of that layer).
inline std::vector<uint8_t> LargeLayers(const std::vector<FighterLayer>& layers,const LargeFighters& large){
    std::vector<uint8_t> chosen(layers.size());
    if(large.size()!=layers.size())return chosen;
    constexpr int border=2*fighter_margin;
    for(size_t i=layers.size();i--;){
        const auto& a=layers[i];const auto* art=large[i].get();
        const unsigned w=(a.width+border)*large_scale,h=(a.height+border)*large_scale;
        chosen[i]=a.smooth&&art&&art->width==w&&art->height==h&&art->pixels.size()==size_t(w)*h;
        for(size_t j=i+1;chosen[i]&&j<layers.size();++j){
            const auto& b=layers[j];
            if(!chosen[j]&&a.x<b.x+int(b.width)+border&&b.x<a.x+int(a.width)+border&&
               a.y<b.y+int(b.height)+border&&b.y<a.y+int(a.height)+border)chosen[i]=0;
        }
    }
    return chosen;
}

// The chosen layers' 8x picture: one tile per group of layers whose rectangles of the frame meet (merged until no two
// tiles meet), every layer of the group composed once in the layers' order, behind the scenery the game drew in front of
// each (opaque_order, per original pixel as at 4x); 0 where none reaches. A tile per layer with every layer that reached it
// composed again made a trail of shadows (MK1's Shadow Kick, 9 layers) cost 19 ms a frame: the user's report of 11/12.
inline void ComposeFighters8x(const FighterFrame& frame,unsigned width,unsigned height,const LargeFighters& large,
                              const std::vector<uint8_t>& chosen,std::vector<LargeTile>& tiles){
    constexpr int scale=large_scale,margin=fighter_margin;
    if(chosen.size()!=frame.layers.size()||large.size()!=frame.layers.size()||frame.opaque_order.size()!=size_t(width)*height)
        throw std::logic_error("MK5 8x fighter frame geometry");
    struct Box{int left,top,right,bottom;std::vector<size_t> layers;};
    std::vector<Box> boxes;
    for(size_t i=0;i<frame.layers.size();++i){
        if(!chosen[i])continue;
        const auto& own=frame.layers[i];
        Box b{std::max(0,(own.x-margin)*scale),std::max(0,(own.y-margin)*scale),std::min(int(width)*scale,(own.x+int(own.width)+margin)*scale),
              std::min(int(height)*scale,(own.y+int(own.height)+margin)*scale),{i}};
        if(b.left<b.right&&b.top<b.bottom)boxes.push_back(std::move(b));
    }
    for(bool merged=true;merged;){
        merged=false;
        for(size_t a=0;a<boxes.size();++a)for(size_t b=a+1;b<boxes.size();){
            auto& p=boxes[a];const auto& q=boxes[b];
            if(!(p.left<q.right&&q.left<p.right&&p.top<q.bottom&&q.top<p.bottom)){++b;continue;}
            p.left=std::min(p.left,q.left);p.top=std::min(p.top,q.top);p.right=std::max(p.right,q.right);p.bottom=std::max(p.bottom,q.bottom);
            p.layers.insert(p.layers.end(),q.layers.begin(),q.layers.end());boxes.erase(boxes.begin()+ptrdiff_t(b));merged=true;
        }
    }
    tiles.resize(boxes.size());
    for(size_t count=0;count<boxes.size();++count){
        auto& box=boxes[count];std::sort(box.layers.begin(),box.layers.end());
        const int left=box.left,top=box.top,right=box.right,bottom=box.bottom;
        auto& tile=tiles[count];
        tile.x=left;tile.y=top;tile.width=unsigned(right-left);tile.height=unsigned(bottom-top);
        tile.pixels.assign(size_t(tile.width)*tile.height,0);
        for(const size_t j:box.layers){
            const auto& layer=frame.layers[j];const auto& art=*large[j];
            const int x0=(layer.x-margin)*scale,y0=(layer.y-margin)*scale;
            const int from=std::max(left,x0),to=std::min(right,x0+int(art.width));
            const int first=std::max(top,y0),last=std::min(bottom,y0+int(art.height));
            if(from>=to||first>=last)continue;
            mk5stage::ForRows(unsigned(last-first),[&](unsigned row){
                const int y=first+int(row);
                const auto* source=art.pixels.data()+size_t(y-y0)*art.width;
                const auto* order=frame.opaque_order.data()+size_t(y/scale)*width;
                auto* dest=tile.pixels.data()+size_t(y-top)*tile.width;
                for(int x=from;x<to;++x){
                    const auto pixel=source[x-x0];const auto alpha=pixel>>24;
                    if(!alpha||order[x/scale]>=layer.order)continue;
                    auto& under=dest[x-left];
                    if(alpha==255||!under){under=pixel;continue;}
                    uint32_t result=0;
                    for(unsigned shift=0;shift<32;shift+=8)
                        result|=std::min(255u,((pixel>>shift)&255)+(((under>>shift)&255)*(255-alpha)+127)/255)<<shift;
                    under=result;
                }
            });
        }
    }
}

// The tiles' pixel at a place of the 8x frame, 0 where no tile reaches (the window's reference and the tests).
inline uint32_t LargePixel(const std::vector<LargeTile>& tiles,int x,int y){
    for(const auto& tile:tiles)
        if(x>=tile.x&&y>=tile.y&&x<tile.x+int(tile.width)&&y<tile.y+int(tile.height))
            return tile.pixels[size_t(y-tile.y)*tile.width+unsigned(x-tile.x)];
    return 0;
}
}
