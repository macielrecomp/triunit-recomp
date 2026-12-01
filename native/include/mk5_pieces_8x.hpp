#pragma once
// The Remastered scenery at 8x (plan 2026-11-30 "8x em tudo", F2): a frame's scenery blocks drawn from their 8x pictures,
// placed by the draw record (mk5_draw_record.hpp), over the 4x picture and under the 8x fighters. The GPU does the
// composing (mk5_crt_shader.hpp, piecesOver); this is what it reads, built per frame on the processor, and the same rule
// in C++ for the window's validation and the tests.
// A block's picture is used only where the frame's last writer of a pixel is that draw, or where a block drawn later
// spills its soft edge (KEEP pixels) over a pixel whose writer is older; nowhere over a later 4x writer.
#include "mk5_draw_record.hpp"
#include "mk5_fighter_8x.hpp"
#include <algorithm>
#include <numeric>

namespace mk5presentation {
// One block of the frame drawn at 8x: its picture's top left in the 8x frame (the art's box less KEEP pixels), its size,
// its draw's rank, the picture and where the atlas holds it (ax, ay: the window's).
struct PiecePlace {int ox=0,oy=0;unsigned width=0,height=0;uint32_t rank=0;std::shared_ptr<const LargeFighter> art;int ax=0,ay=0;};
// writers: per frame pixel, the placement + 1 of its writer's picture (low 16 bits, 0: none) and the writer's rank (high
// 16 bits: 0 the page's clear, draws 1.. in the board's order, kTop a writer no block may cover: the CPU's, a generated
// margin, a pixel beside a fighter drawn at 4x).
struct PieceFrame {std::vector<uint32_t> writers;std::vector<PiecePlace> places;};
inline constexpr uint32_t kPieceTop=0xffff;

// The frame's blocks with a picture (find(draw) gives it, or null) and the writers' map. near_4x: per frame pixel, not zero
// beside a fighter layer drawn at 4x (its soft edge is in the 4x picture: no block goes over it).
template<class Find>
void PlacePieces(const mk5draw::Frame& f,unsigned width,unsigned height,Find&& find,const std::vector<uint8_t>& near_4x,PieceFrame& out){
    out.places.clear();out.writers.assign(size_t(width)*height,0);
    if(!f.serial||f.writer.size()!=out.writers.size()||f.row.size()!=height)return;
    std::vector<uint32_t> by(f.draws.size());std::iota(by.begin(),by.end(),0u);
    std::sort(by.begin(),by.end(),[&](uint32_t a,uint32_t b){return f.draws[a].order<f.draws[b].order;});
    std::vector<uint32_t> rank(f.draws.size()),place(f.draws.size(),0);std::vector<uint8_t> tried(f.draws.size(),0);
    for(size_t k=0;k<by.size();++k)rank[by[k]]=uint32_t(std::min<size_t>(k+1,kPieceTop-1));
    constexpr int keep=fighter_margin,scale=int(large_scale);
    for(size_t i=0;i<f.writer.size();++i){
        const uint32_t w=f.writer[i];
        if(w==mk5draw::kClear)continue;
        if(w<mk5draw::kFirst||(!near_4x.empty()&&near_4x[i])){out.writers[i]=kPieceTop<<16;continue;}
        const uint32_t k=w-mk5draw::kFirst;
        if(!tried[k]){
            tried[k]=1;const auto& d=f.draws[k];
            if(auto art=d.piece?find(d):nullptr){
                const auto [column,top]=mk5draw::ArtCorner(d.command,d.x,d.y,d.art,d.lrskip);
                const unsigned line=unsigned(i/width);   // this pixel's frame line holds layer row f.row[line]
                const int y=int(line)-int((f.row[line]-unsigned(top))&511),x=column+(d.layer?0:d.dx);
                out.places.push_back({(x-keep)*scale,(y-keep)*scale,art->width,art->height,rank[k],std::move(art)});
                place[k]=uint32_t(out.places.size());
            }
        }
        out.writers[i]=rank[k]<<16|place[k];
    }
}

// The blocks' colour over `under` (colour, 0..1, as the 4x picture holds it) at a pixel of the 8x frame: those among the
// writers of the pixel's 3x3 neighbourhood at 1x whose rank is not below the pixel's own writer's, in their ranks' order.
// sample(place, x, y): the place's picture at that point, premultiplied BGRA. True when a block reached the pixel.
template<class Sample>
bool PiecesOver(const PieceFrame& p,unsigned width,unsigned height,int qx,int qy,std::array<float,3>& under,Sample&& sample){
    const int x=qx/int(large_scale),y=qy/int(large_scale);
    if(x<0||y<0||x>=int(width)||y>=int(height))return false;
    const uint32_t own=p.writers[size_t(y)*width+x]>>16;
    uint32_t chosen[9],ranks[9];int n=0;
    for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
        const int cx=x+dx,cy=y+dy;
        if(cx<0||cy<0||cx>=int(width)||cy>=int(height))continue;
        const uint32_t w=p.writers[size_t(cy)*width+cx],index=w&0xffff,rank=w>>16;
        if(!index||rank<own||std::find(chosen,chosen+n,index)!=chosen+n)continue;
        int j=n++;
        for(;j>0&&ranks[j-1]>rank;--j){chosen[j]=chosen[j-1];ranks[j]=ranks[j-1];}
        chosen[j]=index;ranks[j]=rank;
    }
    bool reached=false;
    for(int k=0;k<n;++k){
        const auto& place=p.places[chosen[k]-1];
        const int tx=qx-place.ox,ty=qy-place.oy;
        if(tx<0||ty<0||tx>=int(place.width)||ty>=int(place.height))continue;
        const uint32_t c=sample(place,tx,ty);const float a=float(c>>24)/255;
        if(!(c>>24))continue;
        for(unsigned ch=0;ch<3;++ch)under[ch]=float((c>>(16-8*ch))&255)/255+under[ch]*(1-a);
        reached=true;
    }
    return reached;
}
}
