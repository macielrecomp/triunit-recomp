// The Remastered scenery at 8x (mk5_pieces_8x.hpp), on a made-up frame record (no ROM): a block with a picture is placed
// by its art's box at the frame line its layer row is on; its picture covers its own pixels, spills its soft edge over the
// page's clear and over older writers, never over a later writer or one beside a 4x fighter.
#include "../include/mk5_pieces_8x.hpp"
#include <cstdio>
#include <stdexcept>

namespace {
using namespace mk5presentation;
void need(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
constexpr unsigned W=40,H=20;
// Frame lines 0..H-1 show layer rows 300..; block A (a picture) at column 10, row 305, 6x4; B (no picture, later) to its
// right at columns 16..19; C (a picture, earlier than A) to its left at columns 6..9; the rest is the page's clear.
mk5draw::Frame frame(){
    mk5draw::Frame f;f.serial=1;f.row.resize(H);for(unsigned y=0;y<H;++y)f.row[y]=uint16_t(300+y);
    f.writer.assign(size_t(W)*H,mk5draw::kClear);f.pen.assign(f.writer.size(),0);
    const auto draw=[&](uint64_t order,uint16_t x,uint64_t piece,int from,int to){
        mk5draw::Draw d;d.art.width=6;d.art.height=4;d.x=x;d.y=305;d.layer=true;d.piece=piece;d.order=order;d.cls=mk5draw::Class::scenery;
        f.draws.push_back(d);
        for(int y=5;y<9;++y)for(int c=from;c<to;++c)f.writer[size_t(y)*W+c]=uint32_t(mk5draw::kFirst+f.draws.size()-1);
    };
    draw(20,10,7,10,16);draw(30,16,0,16,20);draw(10,4,9,6,10);
    return f;
}
std::shared_ptr<const LargeFighter> picture(uint32_t colour){
    auto art=std::make_shared<LargeFighter>();art->width=(6+2*fighter_margin)*large_scale;art->height=(4+2*fighter_margin)*large_scale;
    art->pixels.assign(size_t(art->width)*art->height,colour);return art;
}
}
int main(){
    try{
        const auto f=frame();const auto a=picture(0xff0000ffu),c=picture(0xff00ff00u);
        PieceFrame p;
        PlacePieces(f,W,H,[&](const mk5draw::Draw& d){return d.piece==7?a:d.piece==9?c:nullptr;},{},p);
        need(p.places.size()==2,"the two blocks with a picture are placed, the one without is not");
        const auto& pa=p.places[(p.writers[5*W+12]&0xffff)-1];
        need(pa.ox==(10-fighter_margin)*int(large_scale)&&pa.oy==(5-fighter_margin)*int(large_scale),"a block's picture stands at its art's box less KEEP pixels");
        need((p.writers[0]>>16)==0&&(p.writers[5*W+17]>>16)==3&&(p.writers[5*W+12]>>16)==2&&(p.writers[5*W+7]>>16)==1,"ranks follow the board's order, the clear first");
        const auto at=[&](int qx,int qy){std::array<float,3> rgb{.5f,.5f,.5f};
            const bool reached=PiecesOver(p,W,H,qx,qy,rgb,[](const PiecePlace& place,int tx,int ty){return place.art->pixels[size_t(ty)*place.width+tx];});
            return std::make_pair(reached,rgb);};
        const int s=int(large_scale);
        need(at(12*s+3,6*s+3).first&&at(12*s+3,6*s+3).second[2]>.99f,"a block's own pixel shows its picture");
        need(at(12*s+3,4*s+7).first&&at(12*s+3,4*s+7).second[2]>.99f,"its soft edge spills over the page's clear");
        need(!at(17*s,6*s).first,"never over a later writer without a picture");
        const auto older=at(9*s+7,6*s+3);   // C's own pixel next to A: A (later) spills over it
        need(older.first&&older.second[2]>.99f,"a later block's edge covers an older block's pixel");
        std::vector<uint8_t> near(size_t(W)*H,0);near[6*W+12]=1;
        PlacePieces(f,W,H,[&](const mk5draw::Draw& d){return d.piece==7?a:d.piece==9?c:nullptr;},near,p);
        need(!at(12*s+3,6*s+3).first,"a pixel beside a 4x fighter keeps its 4x picture");
    }catch(const std::exception& error){std::printf("FAIL: %s\n",error.what());return 1;}
    std::printf("pieces 8x: a block is placed by its art's box, shows on its own pixels, spills its edge over older writers "
                "and the clear, never over a later writer or beside a 4x fighter\n");
    return 0;
}
