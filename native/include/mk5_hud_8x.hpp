#pragma once
// The HUD and text at 8x (plan 2026-11-30 "8x em tudo", F3; the user's choice D): in a fight frame each screen-fixed
// draw's pixels, as the frame shows them where that draw is the last writer, scaled by Scale2x three times. The scaler
// only moves the draw's own colours (an empty pixel is a colour of its own); a sub-pixel of the draw's own pixel that it
// leaves empty keeps that pixel's colour. A screen-fixed fill (an energy bar) is its pixels repeated 8x, above the others:
// nothing spills onto it. Only where the draw's slot holds its ROM palette (no fade, no cycle). Made on the window's
// thread, kept by content, placed and composed as the scenery blocks (mk5_pieces_8x.hpp: PiecesOver, the shader).
#include "mk5_pieces_8x.hpp"
#include <list>
#include <unordered_map>

namespace mk5presentation {
// One Scale2x step over w x h colours (0: empty): each pixel becomes 2x2; past the edge is the edge's pixel.
inline std::vector<uint32_t> Scale2x(const std::vector<uint32_t>& a,unsigned w,unsigned h){
    std::vector<uint32_t> out(size_t(w)*h*4);
    const auto at=[&](int x,int y){return a[size_t(std::clamp(y,0,int(h)-1))*w+size_t(std::clamp(x,0,int(w)-1))];};
    for(int y=0;y<int(h);++y)for(int x=0;x<int(w);++x){
        const uint32_t A=at(x,y-1),B=at(x+1,y),C=at(x-1,y),D=at(x,y+1),E=at(x,y);
        uint32_t* o=&out[size_t(2*y)*2*w+size_t(2*x)];
        o[0]=C==A&&C!=D&&A!=B?A:E;o[1]=A==B&&A!=C&&B!=D?B:E;
        o[2*w]=D==C&&D!=B&&C!=A?C:E;o[2*w+1]=B==D&&B!=A&&D!=C?D:E;
    }
    return out;
}
// A box's picture at 8x: source, w x h, 0xff000000 | RGB on the draw's own pixels, 0 elsewhere. Scale2x three times
// (fill: repeated), then the own pixels' empty sub-pixels take their pixel's colour.
inline std::shared_ptr<const LargeFighter> HudPicture(const std::vector<uint32_t>& source,unsigned w,unsigned h,bool fill){
    constexpr unsigned s=large_scale;
    auto art=std::make_shared<LargeFighter>();art->width=w*s;art->height=h*s;
    if(fill)art->pixels.assign(size_t(art->width)*art->height,0);
    else{art->pixels=source;for(unsigned k=1;k<s;k*=2)art->pixels=Scale2x(art->pixels,w*k,h*k);}
    for(unsigned y=0;y<art->height;++y)for(unsigned x=0;x<art->width;++x){
        auto& p=art->pixels[size_t(y)*art->width+x];
        if(!p)p=source[size_t(y/s)*w+x/s];
    }
    return art;
}
// The pictures made, by content (the box's colours, size, kind); the least recently used leave past the budget.
struct HudPictures {
    static constexpr size_t kBudget=size_t(64)<<20;
    struct Entry{std::vector<uint32_t> source;unsigned width=0,height=0;bool fill=false;std::shared_ptr<const LargeFighter> art;std::list<uint64_t>::iterator use;};
    std::unordered_map<uint64_t,Entry> known;std::list<uint64_t> uses;size_t bytes=0;uint64_t made=0;
    std::shared_ptr<const LargeFighter> Get(std::vector<uint32_t>&& source,unsigned w,unsigned h,bool fill){
        uint64_t key=14695981039346656037ull;
        const auto mix=[&](uint64_t v){for(unsigned b=0;b<64;b+=8)key=(key^((v>>b)&255))*1099511628211ull;};
        mix(uint64_t(w)<<32|uint64_t(h)<<1|uint64_t(fill));for(const uint32_t p:source)mix(p);
        for(;;++key){   // a different box under the same key takes the next one
            const auto at=known.find(key);
            if(at==known.end())break;
            auto& e=at->second;
            if(e.width==w&&e.height==h&&e.fill==fill&&e.source==source){uses.splice(uses.end(),uses,e.use);return e.art;}
        }
        auto art=HudPicture(source,w,h,fill);++made;
        bytes+=art->pixels.size()*4;
        auto& e=known[key];e={std::move(source),w,h,fill,art,uses.insert(uses.end(),key)};
        while(bytes>kBudget&&uses.size()>1){
            const auto old=known.find(uses.front());
            bytes-=old->second.art->pixels.size()*4;uses.pop_front();known.erase(old);
        }
        return art;
    }
};
// The fight frame's screen-fixed draws placed at 8x, after PlacePieces (out: its places and writers; shown: the frame's
// 1x colours). A pixel no block may cover (rank kPieceTop) is left out. Returns the pixels given a picture.
inline uint64_t PlaceHud(const mk5draw::Frame& f,unsigned width,unsigned height,const std::vector<uint32_t>& shown,HudPictures& store,PieceFrame& out){
    const size_t area=size_t(width)*height;
    if(!f.serial||!f.fight||f.writer.size()!=area||out.writers.size()!=area||shown.size()!=area)return 0;
    struct Box{int left=1<<30,top=1<<30,right=-1,bottom=-1;bool fill=false;};
    std::unordered_map<uint32_t,Box> boxes;   // by draw
    const auto taken=[&](size_t i)->const mk5draw::Draw*{
        const uint32_t w=f.writer[i];
        if(w<mk5draw::kFirst||(out.writers[i]>>16)==kPieceTop||(out.writers[i]&0xffff))return nullptr;
        const auto& d=f.draws[w-mk5draw::kFirst];
        const bool fill=d.cls==mk5draw::Class::fill;
        if(!(fill?d.fixed:d.fixed||d.cls==mk5draw::Class::fixed))return nullptr;
        if(!d.art.palette||f.exact[(d.pal>>8)&0x7f]!=d.art.palette)return nullptr;
        return &d;
    };
    for(size_t i=0;i<area;++i)if(const auto* d=taken(i)){
        auto& b=boxes[f.writer[i]];const int x=int(i%width),y=int(i/width);
        b.left=std::min(b.left,x);b.right=std::max(b.right,x);b.top=std::min(b.top,y);b.bottom=std::max(b.bottom,y);b.fill=d->cls==mk5draw::Class::fill;
    }
    constexpr int s=int(large_scale);uint64_t placed=0;
    for(auto& [writer,b]:boxes){
        if(!b.fill){b.left=std::max(b.left-1,0);b.top=std::max(b.top-1,0);b.right=std::min(b.right+1,int(width)-1);b.bottom=std::min(b.bottom+1,int(height)-1);}
        const unsigned w=unsigned(b.right-b.left+1),h=unsigned(b.bottom-b.top+1);
        std::vector<uint32_t> source(size_t(w)*h,0);std::vector<size_t> own;
        for(int y=b.top;y<=b.bottom;++y)for(int x=b.left;x<=b.right;++x){
            const size_t i=size_t(y)*width+size_t(x);
            if(f.writer[i]==writer&&taken(i)){source[size_t(y-b.top)*w+size_t(x-b.left)]=0xff000000u|(shown[i]&0xffffff);own.push_back(i);}
        }
        auto art=store.Get(std::move(source),w,h,b.fill);
        const uint32_t rank=b.fill?kPieceTop-1:out.writers[own.front()]>>16;
        out.places.push_back({b.left*s,b.top*s,art->width,art->height,rank,std::move(art)});out.places.back().hud=true;
        const uint32_t index=uint32_t(out.places.size());
        for(const size_t i:own)out.writers[i]=rank<<16|index;
        placed+=own.size();
    }
    return placed;
}
}
