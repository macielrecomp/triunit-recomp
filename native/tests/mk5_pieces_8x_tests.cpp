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
        PlacePieces(f,W,H,[&](const mk5draw::Draw& d,auto&&...){return d.piece==7?a:d.piece==9?c:nullptr;},{},p);
        need(p.places.size()==2,"the two blocks with a picture are placed, the one without is not");
        const auto& pa=p.places[(p.writers[5*W+12]&0xffff)-1];
        need(pa.ox==(10-fighter_margin)*int(large_scale)&&pa.oy==(5-fighter_margin)*int(large_scale),"a block's picture stands at its art's box less KEEP pixels");
        need((p.writers[0]>>16)==0&&(p.writers[5*W+17]>>16)==3&&(p.writers[5*W+12]>>16)==2&&(p.writers[5*W+7]>>16)==1,"ranks follow the board's order, the clear first");
        const auto at=[&](int qx,int qy){std::array<float,3> rgb{.5f,.5f,.5f};
            const bool reached=PiecesOver(p,W,H,qx,qy,rgb,[](const PiecePlace& place,int tx,int ty){return place.art->pixels[size_t(ty+place.sy)*place.art->width+tx];});
            return std::make_pair(reached,rgb);};
        const int s=int(large_scale);
        need(at(12*s+3,6*s+3).first&&at(12*s+3,6*s+3).second[2]>.99f,"a block's own pixel shows its picture");
        need(at(12*s+3,4*s+7).first&&at(12*s+3,4*s+7).second[2]>.99f,"its soft edge spills over the page's clear");
        need(!at(17*s,6*s).first,"never over a later writer without a picture");
        const auto older=at(9*s+7,6*s+3);   // C's own pixel next to A: A (later) spills over it
        need(older.first&&older.second[2]>.99f,"a later block's edge covers an older block's pixel");
        std::vector<uint8_t> near(size_t(W)*H,0);near[6*W+12]=1;
        PlacePieces(f,W,H,[&](const mk5draw::Draw& d,auto&&...){return d.piece==7?a:d.piece==9?c:nullptr;},near,p);
        need(!at(12*s+3,6*s+3).first,"a pixel beside a 4x fighter keeps its 4x picture");
        // A shadow: the book keeps the writer it covers; the frame shows that block's picture there, the shadow over it.
        mk5draw::Book book;book.Enable(16,16);
        mk5draw::Draw floor;floor.cls=mk5draw::Class::scenery;mk5draw::Draw dark;dark.cls=mk5draw::Class::shadow;
        const uint32_t under=book.Add(floor),shade=book.Add(dark);
        book.Write(false,3,under);book.Write(false,3,shade);book.Write(false,3,shade);
        need(book.layer[3]==shade&&book.layer_under[3]==under,"a shadow keeps the writer it covers, over itself too");
        book.Write(false,3,under);need(book.layer_under[3]==mk5draw::kUnknown,"a later block clears it");
        auto g=frame();mk5draw::Draw shadow;shadow.cls=mk5draw::Class::shadow;shadow.order=40;g.draws.push_back(shadow);
        g.under.assign(g.writer.size(),mk5draw::kUnknown);
        for(int y=6;y<8;++y)for(int x=11;x<14;++x){g.writer[size_t(y)*W+x]=uint32_t(mk5draw::kFirst+3);g.under[size_t(y)*W+x]=mk5draw::kFirst;}
        const std::vector<uint32_t> shown(size_t(W)*H,0xff202020u);
        PlacePieces(g,W,H,[&](const mk5draw::Draw& d,auto&&...){return d.piece==7?a:d.piece==9?c:nullptr;},{},p,&shown);
        need((p.writers[6*W+12]&0xffff)!=0&&(p.writers[6*W+12]>>16)==2&&p.shadow[6*W+12]==0xff202020u,"a shadow's pixel is its floor block's, with the shadow's colour");
        std::array<float,3> rgb{0,0,1};
        need(ShadowOver(p,W,H,12*s+4,6*s+4,rgb)>.99f&&std::abs(rgb[2]-float(0x20)/255)<1e-4f,"inside, the shadow's colour");
        rgb={0,0,1};need(ShadowOver(p,W,H,12*s+4,9*s+4,rgb)==0&&rgb[2]==1,"away from it, the block's own");
        rgb={0,0,1};const float edge=ShadowOver(p,W,H,12*s+4,8*s,rgb);need(edge>0&&edge<1,"at its edge, soft");
        // The floor: a picture 600 columns wide and 2 rows tall, in two tiles; frame line 12 shows its row 0 from column 280,
        // line 13 its row 1 from column 270 (each line its own shift). A tile's picture pixel says its tile (red), its row
        // in the picture (blue) and its column (green, low byte); its KEEP border is empty, as the tool's.
        constexpr int keep=fighter_margin;
        const auto tile=[&](unsigned t){
            auto art=std::make_shared<LargeFighter>();art->width=(mk5draw::kFloorTile+2*keep)*large_scale;art->height=(2+2*keep)*large_scale;
            art->pixels.resize(size_t(art->width)*art->height);
            for(unsigned y=0;y<art->height;++y)for(unsigned x=0;x<art->width;++x){const unsigned c=x/large_scale,r=y/large_scale;
                art->pixels[size_t(y)*art->width+x]=c<unsigned(keep)||c>=mk5draw::kFloorTile+keep?0:0xff000000u|t<<16|(c&255)<<8|r;}
            return std::shared_ptr<const LargeFighter>(std::move(art));};
        const auto t0=tile(0),t1=tile(1);
        auto h=frame();
        for(int line=12;line<14;++line){
            mk5draw::Draw d;d.art.palette=0xff800000u;d.art.command=0xe002;d.layer=true;d.x=0;d.y=uint16_t(312+line-12);d.order=uint64_t(50+line);
            d.cls=mk5draw::Class::scenery;d.floor.base=1000;d.floor.row=int16_t(line-12);d.floor.column=int16_t(line==12?280:270);d.floor.width=600;d.floor.height=2;
            d.piece=mk5draw::FloorTileKey(d,0);h.draws.push_back(d);
            for(unsigned x=0;x<W;++x)h.writer[size_t(line)*W+x]=uint32_t(mk5draw::kFirst+h.draws.size()-1);
        }
        unsigned asked=0;
        PlacePieces(h,W,H,[&](const mk5draw::Draw& d,uint64_t key,unsigned w,unsigned hh)->std::shared_ptr<const LargeFighter>{
            if(d.floor.row<0)return d.piece==7?a:d.piece==9?c:nullptr;
            ++asked;need(w==mk5draw::kFloorTile&&hh==2,"a floor tile is asked for at its size");
            return key==mk5draw::FloorTileKey(d,0)?t0:key==mk5draw::FloorTileKey(d,1)?t1:nullptr;},{},p);
        need(p.places.size()==6&&asked==4,"each floor line has a place per tile it shows, beside the two blocks");
        const auto cell=[&](int x,int line){std::array<float,3> v{0,0,0};
            need(PiecesOver(p,W,H,x*s+3,line*s+3,v,[](const PiecePlace& place,int tx,int ty){return place.art->pixels[size_t(ty+place.sy)*place.art->width+tx];}),"a floor pixel shows its picture");
            return std::array<int,3>{int(std::lround(v[0]*255)),int(std::lround(v[2]*255)),int(std::lround(v[1]*255))};};   // tile, row, column
        const auto want=[&](int x,int line,int t,int row,int column){const auto got=cell(x,line);
            return got[0]==t&&got[1]==row+keep&&got[2]==((column-t*int(mk5draw::kFloorTile)+keep)&255);};
        need(want(10,12,0,0,290)&&want(25,12,1,0,305),"line 12: row 0 from column 280, across the tile boundary");
        need(want(25,13,0,1,295)&&want(35,13,1,1,305),"line 13: row 1 with its own shift (choice A: held per line)");
        // A shadow over the floor: the shadow's pixel is the floor line's, with its colour laid over.
        h.draws.push_back(shadow);h.draws.back().order=60;h.under.assign(h.writer.size(),mk5draw::kUnknown);
        for(int x=5;x<9;++x){h.writer[size_t(13)*W+x]=uint32_t(mk5draw::kFirst+h.draws.size()-1);h.under[size_t(13)*W+x]=uint32_t(mk5draw::kFirst+h.draws.size()-2);}
        PlacePieces(h,W,H,[&](const mk5draw::Draw& d,uint64_t key,unsigned,unsigned)->std::shared_ptr<const LargeFighter>{
            if(d.floor.row<0)return d.piece==7?a:d.piece==9?c:nullptr;
            return key==mk5draw::FloorTileKey(d,0)?t0:key==mk5draw::FloorTileKey(d,1)?t1:nullptr;},{},p,&shown);
        need((p.writers[13*W+6]&0xffff)!=0&&p.shadow[13*W+6]==0xff202020u&&want(6,13,0,1,276),"a shadow on the floor keeps the floor's place under it");
        // A smooth floor (choice Bc): line 12 from column 280, line 13 from 282, a step of 2: line 12's rows read from 3.5
        // steps before to 3.5 after its own shift (8x columns), centred on it. Its picture's border is the picture's.
        auto g2=frame();
        for(int line=12;line<14;++line){
            mk5draw::Draw d;d.art.palette=0xff800000u;d.art.command=0xe002;d.layer=true;d.x=0;d.y=uint16_t(312+line-12);d.order=uint64_t(50+line);
            d.cls=mk5draw::Class::scenery;d.floor.base=1000;d.floor.row=int16_t(line-12);d.floor.column=int16_t(line==12?280:282);d.floor.width=600;d.floor.height=2;d.floor.smooth=true;
            d.piece=mk5draw::FloorTileKey(d,0);g2.draws.push_back(d);
            for(unsigned x=0;x<W;++x)g2.writer[size_t(line)*W+x]=uint32_t(mk5draw::kFirst+g2.draws.size()-1);
        }
        PlacePieces(g2,W,H,[&](const mk5draw::Draw& d,uint64_t key,unsigned,unsigned)->std::shared_ptr<const LargeFighter>{
            if(d.floor.row<0)return d.piece==7?a:d.piece==9?c:nullptr;
            return key==mk5draw::FloorTileKey(d,0)?t0:key==mk5draw::FloorTileKey(d,1)?t1:nullptr;},{},p);
        const auto sub=[&](int x,int line,int j){std::array<float,3> v{0,0,0};
            need(PiecesOver(p,W,H,x*s+3,line*s+j,v,[](const PiecePlace& place,int tx,int ty){return place.art->pixels[size_t(ty+place.sy)*place.art->width+tx];}),"a smooth floor pixel shows its picture");
            return int(std::lround(v[1]*255));};   // the picture's column (low byte, with KEEP)
        need(Shear(2,0)==-7&&Shear(2,3)==-1&&Shear(2,4)==1&&Shear(2,7)==7&&Shear(0,5)==0,"Bc: (j - 3.5) steps, rounded");
        need(sub(10,12,0)==((289+keep)&255)&&sub(10,12,3)==((290+keep)&255)&&sub(10,12,7)==((291+keep)&255),"a smooth line's rows move from its shift towards the next line's");
    }catch(const std::exception& error){std::printf("FAIL: %s\n",error.what());return 1;}
    std::printf("pieces 8x: a block is placed by its art's box, shows on its own pixels, spills its edge over older writers "
                "and the clear, never over a later writer or beside a 4x fighter\n");
    return 0;
}
