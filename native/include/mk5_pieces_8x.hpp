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
#include <cmath>
#include <map>
#include <numeric>
#include <tuple>

namespace mk5presentation {
// One block of the frame drawn at 8x: its picture's top left in the 8x frame (the art's box less KEEP pixels), its size,
// its draw's rank, the picture and where the atlas holds it (ax, ay: the window's).
// sy: the first row of the picture the place shows (a floor line shows 8 rows of its tile's picture); shear: a smooth
// floor line's step (8x columns per row): its row j reads the picture Shear(shear, j) columns further (choice Bc).
// hud: a screen-fixed draw's (mk5_hud_8x.hpp; counted apart). dim (F6, the user's choice A): the game's fade of the draw's
// slot, of 256, laid on the picture's colours (made from the ROM palette) as it is composed.
struct PiecePlace {int ox=0,oy=0;unsigned width=0,height=0;uint32_t rank=0;std::shared_ptr<const LargeFighter> art;int ax=0,ay=0,sy=0,shear=0;bool hud=false;uint16_t dim=256;bool cycle=false;};   // cycle: its slot is in a palette cycle (validation)
// A draw's dim: its slot's fade where it holds the draw's ROM palette faded (mk5draw::Frame::Shade), else 256.
inline uint16_t Dim(const mk5draw::Frame& f,const mk5draw::Draw& d){const uint16_t s=f.Shade(d);return s<256?s:256;}
inline bool InCycle(const mk5draw::Frame& f,const mk5draw::Draw& d){return f.cycle[(d.pal>>8)&0x7f]!=0;}
// Bc: row j (0..7) of a smooth floor line is shifted by (j - 3.5) steps, rounded, centred on the line (the shader the same).
inline int Shear(int shear,int j){const int v=(2*j-7)*shear+1;return v>=0?v/2:-((1-v)/2);}
// writers: per frame pixel, the placement + 1 of its writer's picture (low 16 bits, 0: none) and the writer's rank (high
// 16 bits: 0 the page's clear, draws 1.. in the board's order, kTop a writer no block may cover: the CPU's, a generated
// margin, a pixel beside a fighter drawn at 4x).
// shadow: per frame pixel, the shadow's colour over a block drawn at 8x (0xff000000 | RGB), 0 elsewhere (ShadowOver).
struct PieceFrame {std::vector<uint32_t> writers,shadow;std::vector<PiecePlace> places;};
inline constexpr uint32_t kPieceTop=0xffff;
// The window's atlas of pictures (a square of `side`): the blocks' stand on shelves from its top and the HUD's from its
// bottom. A HUD picture is made anew whenever what the frame shows of its draw changes (The Pit's screen-fixed sky, every
// frame), so a full atlas drops the HUD's alone, before the frame is placed: no frame loses a picture to it.
struct AtlasShelf {int x=0,y=0,h=0;};   // the open shelf: its next column, its first row from the side's edge, its height
// The place of a width x height picture on `own` (ax; ay: rows from the side's edge), or false: the two sides would meet.
inline bool Shelve(AtlasShelf& own,const AtlasShelf& other,int side,int width,int height,int& ax,int& ay){
    AtlasShelf s=own;
    if(s.x+width>side){s.x=0;s.y+=s.h;s.h=0;}
    if(width>side||s.y+std::max(s.h,height)+other.y+other.h>side)return false;
    ax=s.x;ay=s.y;s.x+=width;s.h=std::max(s.h,height);own=s;
    return true;
}

// The frame's blocks with a picture (find(draw, key, width, height) gives the picture of that key, made for an art of
// that size, or null) and the writers' map. A floor line (Draw::floor) has a place per picture row and tile it shows:
// its 8 rows of the tile's picture, at the line. near_4x: per frame pixel, not zero
// beside a fighter layer drawn at 4x (its soft edge is in the 4x picture: no block goes over it). A shadow's pixel over a
// block with a picture is that block's, with the shadow's colour laid over it (rgb: per frame pixel, 0xff000000 | RGB
// where the shadow's colour is known, 0 elsewhere).
template<class Find>
void PlacePieces(const mk5draw::Frame& f,unsigned width,unsigned height,Find&& find,const std::vector<uint8_t>& near_4x,PieceFrame& out,
                 const std::vector<uint32_t>* rgb=nullptr){
    out.places.clear();out.writers.assign(size_t(width)*height,0);out.shadow.assign(out.writers.size(),0);
    if(!f.serial||f.writer.size()!=out.writers.size()||f.row.size()!=height)return;
    std::vector<uint32_t> by(f.draws.size());std::iota(by.begin(),by.end(),0u);
    std::sort(by.begin(),by.end(),[&](uint32_t a,uint32_t b){return f.draws[a].order<f.draws[b].order;});
    std::vector<uint32_t> rank(f.draws.size()),place(f.draws.size(),0);std::vector<uint8_t> tried(f.draws.size(),0);
    for(size_t k=0;k<by.size();++k)rank[by[k]]=uint32_t(std::min<size_t>(2*(k+1),kPieceTop-2));   // even: a stain takes the odd one between
    constexpr int keep=fighter_margin,scale=int(large_scale);
    std::map<std::tuple<uint32_t,int,int>,uint32_t> floor;   // (draw, picture row, tile): its place + 1 (0: no picture)
    // A smooth floor line's step: the next floor line's column less its own (columns within the picture's row); the last
    // line keeps the step of the one before it.
    std::vector<int> step(f.draws.size(),0);
    {std::vector<uint32_t> lines;for(uint32_t k=0;k<f.draws.size();++k)if(f.draws[k].floor.row>=0&&f.draws[k].floor.smooth)lines.push_back(k);
     std::sort(lines.begin(),lines.end(),[&](uint32_t a,uint32_t b){return f.draws[a].order<f.draws[b].order;});
     const auto column=[&](uint32_t k){const auto& d=f.draws[k];return mk5draw::FloorCell(d,int(d.x&0x3ff)).second;};
     for(size_t n=0;n<lines.size();++n)step[lines[n]]=n+1<lines.size()?column(lines[n+1])-column(lines[n]):n?step[lines[n-1]]:0;}
    const auto floored=[&](uint32_t k,size_t i)->uint32_t{
        const auto& d=f.draws[k];const int x=int(i%width);const auto [row,column]=mk5draw::FloorCell(d,x);
        if(row<0||row>=int(d.floor.height))return 0;
        const int tile=column/int(mk5draw::kFloorTile);
        const auto [at,fresh]=floor.try_emplace({k,row,tile},0);
        if(fresh)if(auto art=find(d,mk5draw::FloorTileKey(d,unsigned(tile)),std::min(mk5draw::kFloorTile,d.floor.width-unsigned(tile)*mk5draw::kFloorTile),d.floor.height)){
            const int ox=x-(column-tile*int(mk5draw::kFloorTile))-keep,oy=int(i/width);
            out.places.push_back({ox*scale,oy*scale,art->width,unsigned(scale),rank[k],std::move(art),0,0,(row+keep)*scale,step[k],false,Dim(f,d)});
            at->second=uint32_t(out.places.size());
        }
        return at->second;
    };
    for(size_t i=0;i<f.writer.size();++i){
        const uint32_t w=f.writer[i];
        if(w==mk5draw::kClear)continue;
        if(w<mk5draw::kFirst||(!near_4x.empty()&&near_4x[i])){out.writers[i]=kPieceTop<<16;continue;}
        const auto placed=[&](uint32_t k){   // draw k's place + 1 (0: no picture), found from this pixel's line
            if(!tried[k]){
                tried[k]=1;const auto& d=f.draws[k];
                if(auto art=d.piece?find(d,f.Piece(d),d.art.width,d.art.height):nullptr){
                    const auto [column,top]=mk5draw::ArtCorner(d.command,d.x,d.y,d.art,d.lrskip);
                    const unsigned line=unsigned(i/width);   // this pixel's frame line holds layer row f.row[line]
                    const int y=int(line)-int((f.row[line]-unsigned(top))&511),x=column+(d.layer?0:d.dx);
                    out.places.push_back({(x-keep)*scale,(y-keep)*scale,art->width,art->height,rank[k],std::move(art),0,0,0,0,false,Dim(f,d),InCycle(f,d)});
                    place[k]=uint32_t(out.places.size());
                }
            }
            return place[k];
        };
        const auto at=[&](uint32_t k){return f.draws[k].floor.row>=0?floored(k,i):placed(k);};   // a floor line's place is per pixel
        uint32_t k=w-mk5draw::kFirst;
        // A screen-fixed draw of the shadows' class is text (the winner's name, drawn in one colour as they are): it stays its own.
        if(rgb&&((*rgb)[i]>>24)&&f.draws[k].cls==mk5draw::Class::shadow&&!f.draws[k].fixed&&i<f.under.size()&&f.under[i]>=mk5draw::kFirst&&at(f.under[i]-mk5draw::kFirst)){
            k=f.under[i]-mk5draw::kFirst;out.shadow[i]=(*rgb)[i];
        }
        out.writers[i]=rank[k]<<16|at(k);
    }
}

// F4: the floor stains with a picture (find(key, width, height): that stain picture's 8x one, or null) over the frame's
// pixels that show them (Frame::stain), ranked just after the last draw made before them (Frame::stain_order), so a draw
// laid later is not reached by their soft edge; dimmed as a fade dims them (Frame::stain_shade); none beside a fighter
// drawn at 4x (near_4x).
// Returns the stain pixels given a picture.
template<class Find>
uint64_t PlaceStains(const mk5draw::Frame& f,unsigned width,unsigned height,Find&& find,const std::vector<uint8_t>& near_4x,PieceFrame& out){
    const size_t area=size_t(width)*height;
    if(!f.serial||f.stain.size()!=area||f.stains.empty()||out.writers.size()!=area)return 0;
    uint32_t before=0;for(const auto& d:f.draws)before+=d.order<=f.stain_order;
    const uint32_t rank=std::min<uint32_t>(2*before+1,kPieceTop-1);
    constexpr int keep=fighter_margin,scale=int(large_scale);
    std::map<std::tuple<uint32_t,int,int>,uint32_t> placed;   // (picture, box column, box line): its place + 1 (0: no picture)
    uint64_t given=0;
    for(size_t i=0;i<area;++i){
        const uint32_t tag=f.stain[i];
        if(!tag||(!near_4x.empty()&&near_4x[i]))continue;
        const uint32_t kind=(tag>>16)-1;
        if(kind>=f.stains.size()||!f.stains[kind].width)continue;
        const auto& s=f.stains[kind];const unsigned k=tag&0xffff;
        const int x=int(i%width)-int(k%s.width),y=int(i/width)-int(k/s.width);
        const auto [at,fresh]=placed.try_emplace({kind,x,y},0);
        if(fresh)if(auto art=find(s.key,unsigned(s.width),unsigned(s.height))){
            out.places.push_back({(x-keep)*scale,(y-keep)*scale,art->width,art->height,rank,std::move(art),0,0,0,0,false,f.stain_shade});
            at->second=uint32_t(out.places.size());
        }
        if(at->second){out.writers[i]=rank<<16|at->second;++given;}
    }
    return given;
}
// The shadow over the blocks at a pixel of the 8x frame (rgb: the blocks' colour there): the shadow's 1x pixels taken
// bilinearly, their coverage made a soft edge (smoothstep from 1/4 to 3/4), their colour laid over by it. Returns the
// coverage (0: no shadow). The shader's shadowOver does the same.
inline float ShadowOver(const PieceFrame& p,unsigned width,unsigned height,int qx,int qy,std::array<float,3>& rgb){
    if(p.shadow.empty())return 0;
    const float sx=(float(qx)+.5f)/float(large_scale)-.5f,sy=(float(qy)+.5f)/float(large_scale)-.5f;
    const float bx=std::floor(sx),by=std::floor(sy),fx=sx-bx,fy=sy-by;
    float acc[4]={0,0,0,0};
    for(int oy=0;oy<2;++oy)for(int ox=0;ox<2;++ox){
        const int tx=std::clamp(int(bx)+ox,0,int(width)-1),ty=std::clamp(int(by)+oy,0,int(height)-1);
        const uint32_t s=p.shadow[size_t(ty)*width+tx];const float a=float(s>>24)/255,w=(ox?fx:1-fx)*(oy?fy:1-fy)*a;
        for(unsigned c=0;c<3;++c)acc[c]+=w*float((s>>(16-8*c))&255)/255;
        acc[3]+=w;
    }
    if(acc[3]<=0)return 0;
    const float t=std::clamp((acc[3]-.25f)/.5f,0.f,1.f),cover=t*t*(3-2*t);
    for(unsigned c=0;c<3;++c)rgb[c]+=(acc[c]/acc[3]-rgb[c])*cover;
    return cover;
}
// The blocks' colour over `under` (colour, 0..1, as the 4x picture holds it) at a pixel of the 8x frame: those among the
// writers of the pixel's 3x3 neighbourhood at 1x whose rank is not below the pixel's own writer's, in their writer words'
// order (rank, then place: the shader's; two HUD letters of one rank with different fades overlap in their outlines),
// each picture's colour times its place's dim / 256. sample(place, x, y): the place's picture at that point, premultiplied
// BGRA. True when a block reached the pixel.
template<class Sample>
bool PiecesOver(const PieceFrame& p,unsigned width,unsigned height,int qx,int qy,std::array<float,3>& under,Sample&& sample){
    const int x=qx/int(large_scale),y=qy/int(large_scale);
    if(x<0||y<0||x>=int(width)||y>=int(height))return false;
    const uint32_t own=p.writers[size_t(y)*width+x]>>16;
    uint32_t chosen[9],words[9];int n=0;
    for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
        const int cx=x+dx,cy=y+dy;
        if(cx<0||cy<0||cx>=int(width)||cy>=int(height))continue;
        const uint32_t w=p.writers[size_t(cy)*width+cx],index=w&0xffff,rank=w>>16;
        if(!index||rank<own||std::find(chosen,chosen+n,index)!=chosen+n)continue;
        int j=n++;
        for(;j>0&&words[j-1]>w;--j){chosen[j]=chosen[j-1];words[j]=words[j-1];}
        chosen[j]=index;words[j]=w;
    }
    bool reached=false;
    for(int k=0;k<n;++k){
        const auto& place=p.places[chosen[k]-1];
        const int ty=qy-place.oy,tx=qx-place.ox+(place.shear?Shear(place.shear,ty):0);
        if(tx<0||ty<0||tx>=int(place.width)||ty>=int(place.height))continue;
        const uint32_t c=sample(place,tx,ty);const float a=float(c>>24)/255;
        if(!(c>>24))continue;
        for(unsigned ch=0;ch<3;++ch){const float v=float((c>>(16-8*ch))&255)/255;under[ch]=(place.dim<256?v*(float(place.dim)/256):v)+under[ch]*(1-a);}
        reached=true;
    }
    return reached;
}
}
