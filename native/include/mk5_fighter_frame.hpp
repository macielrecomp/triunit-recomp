#pragma once
#include "mk5_stage_bicubic.hpp"

namespace mk5presentation {
struct FighterLayer {
    int x=0,y=0;
    unsigned width=0,height=0;
    bool smooth=false;
    std::vector<uint32_t> pixels;
    uint64_t order=0;
    bool light=false;   // the presenter's (mk5_fighter_8x.hpp MarkLights)
    bool thrown=false;   // what a fighter throws, no part of him
    bool cut=false;   // a side of the picture cut it (FighterCapture): another pose at every step
    uint8_t owner=0;   // whose it is, as four bits (FighterSurface::Tag); 0: not told
    std::vector<uint8_t> mask={};   // a piece of a pose whose pixels are the whole pose's (JoinPieces): per pixel, fighter_margin of border, not zero where this piece shows it; empty: everywhere
    template<class A> friend void Fields(A& a,FighterLayer& l){a(l.x,l.y,l.width,l.height,l.smooth,l.pixels,l.order);}
};

struct FighterFrame {
    uint64_t serial=0;
    std::vector<uint32_t> underlay,backdrop;
    std::vector<uint64_t> opaque_order;
    std::vector<uint8_t> covered;
    std::vector<FighterLayer> layers;
    mk5stage::Dressing dressing;   // the stage's, over the scenery alone (with no layers too)
    template<class A> friend void Fields(A& a,FighterFrame& f){a(f.serial,f.underlay,f.backdrop,f.opaque_order,f.covered,f.layers);}
};

inline constexpr int fighter_margin=2;
// Columns past each side of the picture that a layer keeps for the wide frame: half of the 512 - 400 the arcade shows nobody. With the
// margin alone a body over the side was another pose at every step, and what the wide frame showed of the rest stayed at 1x.
inline constexpr int fighter_reach=56;

// In the wide frame, past the arcade's columns (move: the first one's place; source: under 0 there): a layer is shown where the
// frame's own pixel (shown) is its own, so what the game drew over it stays over it, with its smooth outline.
inline void ShowBeyond(FighterFrame& frame,const int16_t* source,const uint32_t* shown,int move,int arcade,int width,int height){
    for(const auto& l:frame.layers){
        const int right=l.x+int(l.width);if(l.x>=move&&right<=move+arcade)continue;
        const auto solid=[&](int x,int y){x-=l.x;y-=l.y;return x>=0&&y>=0&&x<int(l.width)&&y<int(l.height)&&l.pixels[size_t(y)*l.width+unsigned(x)]>>24;};
        for(int y=std::max(0,l.y);y<std::min(height,l.y+int(l.height));++y)for(int x=std::max(0,l.x);x<std::min(width,right);++x){
            const size_t i=size_t(y)*unsigned(width)+unsigned(x);const uint32_t p=l.pixels[size_t(y-l.y)*l.width+unsigned(x-l.x)];
            if(source[i]>=0||!(p>>24)||((p^shown[i])&0xffffff))continue;
            frame.covered[i]=1;frame.opaque_order[i]=0;
            for(int v=std::max(0,y-fighter_margin);v<=std::min(height-1,y+fighter_margin);++v)for(int u=std::max(0,x-fighter_margin);u<=std::min(width-1,x+fighter_margin);++u)
                if(const size_t j=size_t(v)*unsigned(width)+unsigned(u);source[j]<0&&frame.opaque_order[j]==UINT64_MAX&&!solid(u,v))frame.opaque_order[j]=0;
        }
    }
}
} // namespace mk5presentation
