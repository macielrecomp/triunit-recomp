// The Remastered scenery at 8x (mk5_pieces_8x.hpp), on a made-up frame record (no ROM): a block with a picture is placed
// by its art's box at the frame line its layer row is on; its picture covers its own pixels, spills its soft edge over the
// page's clear and over older writers, never over a later writer or one beside a 4x fighter.
// The HUD (mk5_hud_8x.hpp): Scale2x three times over its own colours, the bar above it, outside a fight nothing.
#include "../include/mk5_hud_8x.hpp"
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
        need((p.writers[0]>>16)==0&&(p.writers[5*W+17]>>16)==6&&(p.writers[5*W+12]>>16)==4&&(p.writers[5*W+7]>>16)==2,"ranks follow the board's order (even ones), the clear first");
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
        // F6, the fades: a slot's RAM as its ROM palette times d / 256 (the game truncating each 5-bit channel) gives d back
        // within the law; exactly the ROM gives 256; a cycled colour, or light where the ROM has none, gives none.
        {const std::vector<unsigned> rom{0x7fff,0x1234,0x0421,0x5ad6,0};std::vector<unsigned> ram;
         const auto shade=[&](const std::vector<unsigned>& r){return mk5draw::SlotShade(unsigned(rom.size()),[&](unsigned k){return rom[k];},[&](unsigned k){return r[k];});};
         for(const unsigned d:{0u,37u,128u,200u,255u}){
             ram.clear();for(const unsigned c:rom)ram.push_back(((c>>10&31)*d>>8)<<10|((c>>5&31)*d>>8)<<5|((c&31)*d>>8));
             const uint16_t got=shade(ram);
             need(got<256&&std::abs(int(got)-int(d))<=16,"a truncated fade gives its factor back");
             for(size_t k=0;k<rom.size();++k)for(const unsigned sh:{10u,5u,0u})
                 need(std::abs(int(ram[k]>>sh&31)*256-int(rom[k]>>sh&31)*int(got))<=256,"within one 5-bit step on every channel");}
         need(shade(rom)==256,"the ROM palette itself is exact");
         ram=rom;std::swap(ram[1],ram[3]);need(shade(ram)==mk5draw::kNoFade,"a cycle is no fade");
         ram=rom;ram[4]=0x0003;need(shade(ram)==mk5draw::kNoFade,"light where the ROM has none is no fade");}
        // A block whose slot holds its art's ROM palette faded is placed with the slot's shade, its colour times it.
        {auto g=frame();g.draws[0].art.palette=0x100;g.draws[0].pal=0x100;g.faded[1]=0x100;g.shade[1]=100;
         PlacePieces(g,W,H,[&](const mk5draw::Draw& d,auto&&...){return d.piece==7?a:d.piece==9?c:nullptr;},{},p);
         need(p.places[(p.writers[5*W+12]&0xffff)-1].dim==100&&p.places[(p.writers[5*W+7]&0xffff)-1].dim==256,"a faded block takes its slot's shade, the others 256");
         const auto faded=at(12*s+3,6*s+3);
         need(faded.first&&std::abs(faded.second[2]-100.f/256)<1e-6f&&faded.second[0]<1e-6f,"its picture's colour times the shade, over nothing of the 4x");
         g.faded[1]=0;PlacePieces(g,W,H,[&](const mk5draw::Draw& d,auto&&...){return d.piece==7?a:d.piece==9?c:nullptr;},{},p);
         need(p.places[(p.writers[5*W+12]&0xffff)-1].dim==256,"PlacePieces leaves the gate to find: without a shade the place is plain");}
        // A palette cycle (one picture per phase): the ROM's colours moved between entries give a phase and the entries moved;
        // the ROM itself, a colour the ROM palette lacks, give none; two phases differ.
        {const std::vector<unsigned> rom{0x7fff,0x1234,0x0421,0x5ad6,0};std::array<uint64_t,4> moved{};
         const auto cycle=[&](const std::vector<unsigned>& r){return mk5draw::SlotCycle(unsigned(rom.size()),[&](unsigned k){return rom[k];},[&](unsigned k){return r[k];},moved);};
         auto ram=rom;std::rotate(ram.begin()+1,ram.begin()+2,ram.begin()+4);
         const uint64_t one=cycle(ram);need(one>1&&moved[0]==0b1110,"the ROM's colours moved are a cycle, its moved entries told");
         std::rotate(ram.begin()+1,ram.begin()+2,ram.begin()+4);need(cycle(ram)>1&&cycle(ram)!=one,"another phase, another hash");
         need(cycle(rom)==0&&moved[0]==0,"the ROM palette itself is no cycle");
         ram=rom;ram[1]=0x1235;need(cycle(ram)==0,"a colour the ROM palette lacks is no cycle");
         // The gate (Frame::Shade): a draw keyed in a phase is placed in that phase only; one keyed by the ROM palette only
         // where it shows no entry the cycle moved (Mark, from the shown pens).
         auto g=frame();g.draws[0].art.palette=0x100;g.draws[0].pal=0x100;g.cycled[1]=0x100;g.cycle[1]=one;g.differs[1][0]=0b1110;
         for(int y=5;y<9;++y)for(int c=10;c<16;++c)g.pen[size_t(y)*W+c]=0x100;   // entry 0: not moved
         g.Mark();need(!g.draws[0].cycled&&g.Shade(g.draws[0])==256,"keyed by the ROM, showing no moved entry: its picture");
         g.pen[6*W+12]=0x102;g.Mark();need(g.draws[0].cycled&&g.Shade(g.draws[0])==mk5draw::kNoFade,"showing a moved entry: 4x");
         need(mk5draw::PhaseBase(mk5draw::PhaseKey(1234,one),one)==1234,"a phase's key gives its base back");
         g.draws[0].piece=mk5draw::PhaseKey(7,one);g.draws[0].phase=one;
         need(g.Shade(g.draws[0])==256&&g.Piece(g.draws[0])==g.draws[0].piece,"keyed in the phase shown: its own picture");
         g.draws[0].piece=mk5draw::PhaseKey(7,one+5);g.draws[0].phase=one+5;
         need(g.Shade(g.draws[0])==256&&g.Piece(g.draws[0])==mk5draw::PhaseKey(7,one),"keyed in the build's phase: the picture of the phase shown");
         PlacePieces(g,W,H,[&](const mk5draw::Draw& d,uint64_t key,auto&&...){return key==mk5draw::PhaseKey(7,one)?a:d.piece==9?c:nullptr;},{},p);
         need(p.places[(p.writers[5*W+12]&0xffff)-1].cycle&&p.places[(p.writers[5*W+12]&0xffff)-1].dim==256,"placed whole, told as a cycle's");
         // The book hands a draw the phase its key was minted for.
         mk5draw::Book b;b.Enable(4,4);b.phases[77]=one;mk5draw::Draw k;k.piece=77;
         need(b.At(b.Add(k)).phase==one,"the book gives the key's phase");k.piece=78;need(b.At(b.Add(k)).phase==0,"other keys none");}
        // F5: the scanout's frame as sampled (the book's ids), named afterwards (Frame::Resolve): a slot reused inside the
        // frame names the draw it held when its line was sampled; a stain over a shadow keeps the draw named and the writer
        // under it; a line never sampled is hidden.
        {mk5draw::Book r;r.Enable(4,4);mk5draw::Draw one;one.pal=0x100;mk5draw::Draw two;two.pal=0x200;two.cls=mk5draw::Class::shadow;
         const uint32_t a1=r.Add(one);mk5draw::Sampler s;s.Begin(r,6,3);
         r.Write(false,0,a1);r.Write(false,1,a1);r.layer[2]=mk5draw::kClear;r.layer[3]=mk5draw::kCpu;
         s.Row(r,0,7);s.Pixel(r,0,0,1,true);s.Pixel(r,1,1,2,false);
         r.free.push_back(a1);const uint32_t a2=r.Add(two);r.Write(false,2,a2);r.Write(false,3,a2);   // the game draws between two lines: the slot is another draw's, a shadow
         s.Row(r,1,8);s.Pixel(r,2,2,3,true);s.Pixel(r,3,3,4,true);s.Generated(3);
         mk5draw::Frame f;s.Complete(r,9,f);need(f.raw&&f.serial==9&&a1==a2&&!r.logging,"as sampled: the book's ids");f.Resolve();
         using mk5draw::kFirst;using mk5draw::kHidden;using mk5draw::kUnknown;
         need(!f.raw&&f.draws.size()==2&&f.draws[0].pal==0x100&&f.draws[1].pal==0x200,"each line names the draw its slot held then");
         need(f.writer==std::vector<uint32_t>{kFirst,kHidden,kFirst+1,mk5draw::kGenerated,kHidden,kHidden}&&
              f.under==std::vector<uint32_t>{kUnknown,kUnknown,mk5draw::kClear,mk5draw::kCpu,kUnknown,kUnknown},"hidden, a shadow's under, a stain over it");
         need(f.count[kHidden]==3&&f.count[mk5draw::kGenerated]==1&&f.count[kFirst]==2&&f.row==std::vector<uint16_t>{7,8,0},"counted when named");
         // The frame's buffers come back to the sampler as Resolve left them (the window swaps them): a later block over
         // the shadow has nothing under it, whatever the buffer held.
         s.Begin(r,6,3);s.Complete(r,10,f);r.Write(false,2,r.Add(one));
         s.Begin(r,6,3);s.Row(r,1,8);s.Pixel(r,2,2,3,true);s.Pixel(r,3,3,4,true);s.Complete(r,11,f);f.Resolve();
         need(f.writer[2]>=kFirst&&f.under[2]==kUnknown&&f.under[3]==mk5draw::kCpu,"under a later block nothing, under the shadow its writer");
         s.Begin(r,2,1);s.Row(r,0,7);s.Pixel(r,0,0,1,true);r.Forget();r.logging=false;   // a load (mk5wide::Layer::LayerFields)
         s.Complete(r,10,f);need(!f.serial&&!s.valid,"a book replaced while its frame is sampled leaves no record");}
        // A shadow: the book keeps the writer it covers; the frame shows that block's picture there, the shadow over it.
        mk5draw::Book book;book.Enable(16,16);
        mk5draw::Draw floor;floor.cls=mk5draw::Class::scenery;mk5draw::Draw dark;dark.cls=mk5draw::Class::shadow;
        const uint32_t under=book.Add(floor),shade=book.Add(dark);
        book.Write(false,3,under);book.Write(false,3,shade);book.Write(false,3,shade);
        need(book.layer[3]==shade&&book.layer_under[3]==under,"a shadow keeps the writer it covers, over itself too");
        auto g=frame();mk5draw::Draw shadow;shadow.cls=mk5draw::Class::shadow;shadow.order=40;g.draws.push_back(shadow);
        g.under.assign(g.writer.size(),mk5draw::kUnknown);
        for(int y=6;y<8;++y)for(int x=11;x<14;++x){g.writer[size_t(y)*W+x]=uint32_t(mk5draw::kFirst+3);g.under[size_t(y)*W+x]=mk5draw::kFirst;}
        const std::vector<uint32_t> shown(size_t(W)*H,0xff202020u);
        PlacePieces(g,W,H,[&](const mk5draw::Draw& d,auto&&...){return d.piece==7?a:d.piece==9?c:nullptr;},{},p,&shown);
        need((p.writers[6*W+12]&0xffff)!=0&&(p.writers[6*W+12]>>16)==4&&p.shadow[6*W+12]==0xff202020u,"a shadow's pixel is its floor block's, with the shadow's colour");
        std::array<float,3> rgb{0,0,1};
        need(ShadowOver(p,W,H,12*s+4,6*s+4,rgb)>.99f&&std::abs(rgb[2]-float(0x20)/255)<1e-4f,"inside, the shadow's colour");
        rgb={0,0,1};need(ShadowOver(p,W,H,12*s+4,9*s+4,rgb)==0&&rgb[2]==1,"away from it, the block's own");
        rgb={0,0,1};const float edge=ShadowOver(p,W,H,12*s+4,8*s,rgb);need(edge>0&&edge<1,"at its edge, soft");
        // Text drawn in one colour (the shadows' class, screen-fixed) over a block with a picture stays above it.
        g.draws[3].fixed=true;PlacePieces(g,W,H,[&](const mk5draw::Draw& d,auto&&...){return d.piece==7?a:d.piece==9?c:nullptr;},{},p,&shown);
        need(!(p.writers[6*W+12]&0xffff)&&(p.writers[6*W+12]>>16)==8&&!p.shadow[6*W+12],"a screen-fixed draw of the shadows' class keeps its pixel");
        g.draws[3].fixed=false;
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
        // F3, the HUD (mk5_hud_8x.hpp): an L of three own pixels in a 4x4 box. Scale2x three times rounds the empty pixel
        // inside the L towards it; the L's outer corner, which the scaler empties, keeps its own colour.
        {constexpr uint32_t X=0xff102030u;std::vector<uint32_t> l(16,0);l[5]=l[6]=l[9]=X;
         const auto art=HudPicture(l,4,4,false);const auto px=[&](int x,int y){return art->pixels[size_t(y)*art->width+x];};
         need(art->width==32&&art->height==32,"a HUD picture is its box at 8x");
         need(px(8,8)==X&&px(15,15)==X&&px(16,16)==X&&px(23,23)==0&&px(0,0)==0,"Scale2x x3: the L's inside corner rounds, its own pixels keep their colour");
         const auto fill=HudPicture(l,4,4,true);
         need(fill->pixels[size_t(8)*32+8]==X&&fill->pixels[size_t(16)*32+16]==0,"a fill is its pixels repeated");}
        // A fight frame: a fixed fill (the bar) at columns 4..15 of lines 3 and 4, a fixed draw over it (later) in an L at
        // columns 6..8 of line 3 and 6 of line 4, and a fixed draw at line 10 whose slot does not hold its ROM palette.
        {mk5draw::Frame h;h.serial=1;h.fight=true;h.exact[1]=0x100;h.exact[2]=0;h.writer.assign(size_t(W)*H,mk5draw::kClear);
         std::vector<uint32_t> shown(h.writer.size(),0x000000u);
         const auto add=[&](mk5draw::Class cls,uint16_t pal,uint32_t palette,uint64_t order){mk5draw::Draw d;d.fixed=true;d.cls=cls;d.pal=pal;d.art.palette=palette;d.order=order;
             h.draws.push_back(d);return uint32_t(mk5draw::kFirst+h.draws.size()-1);};
         const uint32_t bar=add(mk5draw::Class::fill,0x100,0x100,1),name=add(mk5draw::Class::none,0x100,0x100,2),faded=add(mk5draw::Class::none,0x200,0x200,3);
         for(unsigned y=3;y<5;++y)for(unsigned x=4;x<16;++x){h.writer[y*W+x]=bar;shown[y*W+x]=0x00ff00;}
         for(const unsigned i:{3*W+6,3*W+7,3*W+8,4*W+6}){h.writer[i]=name;shown[i]=0xffffff;}
         h.writer[10*W+5]=faded;
         PieceFrame q;q.writers.assign(h.writer.size(),0);q.shadow.assign(h.writer.size(),0);
         for(size_t i=0;i<h.writer.size();++i)if(h.writer[i]>=mk5draw::kFirst)q.writers[i]=(h.writer[i]-mk5draw::kFirst+1)<<16;
         // F5: outside a fight the text (kGlyph rows or fewer) and the fills are placed as in a fight; a taller screen-fixed draw
         // is a picture (PlaceScreen): after kSteady frames showing the same its context is offered once, then its picture is
         // placed on its own pixels at its draw's rank.
         {auto o=h;o.fight=false;PieceFrame t=q;need(PlaceHud(o,W,H,shown,*std::make_unique<HudPictures>(),t)==24,"outside a fight the text is placed as in one");
          o.draws[1].art.height=kGlyph+1;t=q;need(PlaceHud(o,W,H,shown,*std::make_unique<HudPictures>(),t)==20&&t.places.size()==1,"a tall screen-fixed draw is no text");
          ScreenPictures screen;std::vector<mk5draw::Context> offered;uint64_t asked=0;std::shared_ptr<const LargeFighter> art;
          const auto find=[&](uint64_t,unsigned w,unsigned hh){++asked;return w==3&&hh==2?art:nullptr;};
          const auto offer=[&](mk5draw::Context&& c){offered.push_back(std::move(c));};
          for(unsigned n=1;n<=ScreenPictures::kSteady;++n){PieceFrame u=t;need(!PlaceScreen(o,W,H,shown,screen,find,offer,u),"no picture yet");}
          need(asked==ScreenPictures::kSteady-1&&offered.size()==1&&offered[0].width==3+16&&offered[0].height==2+16,"asked from its second frame, offered at the kSteady-th");
          const auto& c=offered[0];need(c.argb[size_t(8)*c.width+8]==0xffffffffu&&c.argb[size_t(9)*c.width+9]==0x8000ff00u&&c.argb[size_t(9)*c.width+10]==0x8000ff00u,
                                     "its own pixels at 255, the bar shown around them at 128");
          {PieceFrame u=t;need(!PlaceScreen(o,W,H,shown,screen,find,offer,u)&&offered.size()==1,"offered once");}
          auto pic=std::make_shared<LargeFighter>();pic->width=(3+2*fighter_margin)*large_scale;pic->height=(2+2*fighter_margin)*large_scale;pic->pixels.assign(size_t(pic->width)*pic->height,0xffffffffu);art=pic;
          PieceFrame u=t;need(PlaceScreen(o,W,H,shown,screen,find,offer,u)==4&&u.places.back().ox==(6-fighter_margin)*s&&(u.writers[3*W+6]>>16)==(t.writers[3*W+6]>>16),
                              "its picture on its 4 pixels, at its box less KEEP, at its draw's rank");
          o.fight=true;PieceFrame v=t;need(!PlaceScreen(o,W,H,shown,screen,find,offer,v),"in a fight no screen picture");
          // The CPU's writing: a patch of kPatch pixels or more takes a picture; a smaller one stays.
          auto cpu=o;cpu.fight=false;for(unsigned y=11;y<19;++y)for(unsigned x=30;x<38;++x)cpu.writer[y*W+x]=mk5draw::kCpu;cpu.writer[18*W+2]=mk5draw::kCpu;
          PieceFrame z;PlacePieces(cpu,W,H,[](auto&&...){return std::shared_ptr<const LargeFighter>();},{},z);ScreenPictures patches;std::vector<std::pair<unsigned,unsigned>> sizes;
          for(unsigned n=0;n<ScreenPictures::kSteady;++n){PieceFrame zz=z;PlaceScreen(cpu,W,H,shown,patches,[&](uint64_t,unsigned w,unsigned hh){sizes.emplace_back(w,hh);return std::shared_ptr<const LargeFighter>();},offer,zz);}
          need(std::count_if(offered.begin(),offered.end(),[](const auto& c){return c.width==8+16&&c.height==8+16;})==1&&std::all_of(sizes.begin(),sizes.end(),[](auto p){return p.first==8||p.first==3;}),"the 8x8 patch is offered, the lone CPU pixel is not");}
         {auto g=h;g.faded[2]=0x200;g.shade[2]=128;PieceFrame t=q;HudPictures st;
          need(PlaceHud(g,W,H,shown,st,t)==25&&t.places.size()==3&&t.places.back().dim==256,"F6: a draw whose slot holds its palette faded is placed, from its shown colours");}
         HudPictures store;
         need(PlaceHud(h,W,H,shown,store,q)==24&&q.places.size()==2&&store.made==2,"the bar and the name are placed, the faded draw is not");
         need((q.writers[3*W+4]>>16)==kPieceTop-1&&(q.writers[10*W+5]&0xffff)==0,"the bar is above the others; the faded draw has no picture");
         const auto colour=[&](int qx,int qy){std::array<float,3> v{0,0,0};PiecesOver(q,W,H,qx,qy,v,[](const PiecePlace& place,int tx,int ty){return place.art->pixels[size_t(ty)*place.art->width+tx];});
             return uint32_t(std::lround(v[0]*255))<<16|uint32_t(std::lround(v[1]*255))<<8|uint32_t(std::lround(v[2]*255));};
         need(colour(7*s,4*s)==0x00ff00&&colour(6*s,3*s+4)==0xffffff,"nothing spills onto the bar (the L's inside corner); the name shows on its pixels");
         PieceFrame again=q;again.places.clear();again.writers.assign(h.writer.size(),0);
         for(size_t i=0;i<h.writer.size();++i)if(h.writer[i]>=mk5draw::kFirst)again.writers[i]=(h.writer[i]-mk5draw::kFirst+1)<<16;
         PlaceHud(h,W,H,shown,store,again);need(store.made==2&&(again.places[0].art==q.places[0].art||again.places[0].art==q.places[1].art),"the next frame's same boxes reuse their pictures");}
        // The HUD "A refinado" (PlaceHudMask, MK3's styles): a life bar at columns 4..15 of lines 3..4 and a face's L at
        // columns 6..8 of line 7 and 6 of line 8, at full fade; a fighter's pixel beside the L at (5,8).
        {using namespace mk5look23;
         const auto byte=[](unsigned kind,unsigned fade){return uint8_t(kind<<1|fade<<4);};
         std::vector<uint8_t> mask(size_t(W)*H,0);std::vector<uint32_t> shown(mask.size(),0);FighterFrame none,fighter;
         fighter.layers.push_back({5,8,1,1,false,{0xff123456u},0});
         {PieceFrame t;t.writers.assign(mask.size(),7);HudPictures st;std::vector<uint8_t> lit(mask.size(),1);
          need(!PlaceHudMask(lit,W,H,shown,none,3,st,t,true)&&t.places.empty()&&t.writers[0]==7,"without the HUD's bits nothing changes");}
         for(unsigned y=3;y<5;++y)for(unsigned x=4;x<16;++x)mask[y*W+x]=byte(kHudLife,15);
         for(const unsigned i:{7*W+6,7*W+7,7*W+8,8*W+6})mask[i]=byte(kHudFace,15);
         HudPictures st;PieceFrame t;
         need(PlaceHudMask(mask,W,H,shown,fighter,3,st,t,true)==28&&t.places.size()==2,"the bar and the L are placed");
         const PiecePlace& bar=t.places[0].oy==3*s?t.places[0]:t.places[1];const PiecePlace& face=&bar==&t.places[0]?t.places[1]:t.places[0];
         need(bar.ox==4*s&&bar.width==12u*s&&bar.height==2u*s&&std::all_of(bar.art->pixels.begin(),bar.art->pixels.end(),[](uint32_t p){return p>>24==255;}),
              "a bar keeps its exact box, every sub-pixel its own");
         need((t.writers[3*W+4]>>16)==kPieceTop-2&&(t.writers[7*W+6]>>16)==kPieceTop-1&&(t.writers[8*W+5]>>16)==kPieceTop&&bar.dim==256,
              "the bars under the glyphs; a fighter's pixel no picture covers");
         need(face.ox==5*s&&face.oy==6*s&&face.width==5u*s&&face.height==4u*s,"a glyph's picture: its box and 1 px around");
         const auto at=[&](int x,int y){return face.art->pixels[size_t(y-face.oy)*face.width+size_t(x-face.ox)];};
         bool whole=true,outline=false,outside=true;
         for(int y=face.oy;y<face.oy+int(face.height);++y)for(int x=face.ox;x<face.ox+int(face.width);++x){
             const bool own=mask[size_t(y/s)*W+size_t(x/s)]==byte(kHudFace,15);const uint32_t p=at(x,y);
             if(own)whole&=p>>24==255&&(p&255)==255;   // MK3's face: blue 255 top to bottom; its outline: blue 30
             if(p==0xff00001eu){outline=true;outside&=!own;}
         }
         need(whole,"every sub-pixel of a face's own pixel is the face's");
         need(outline&&outside,"the outline only outside the face");
         const auto over=[&](int qx,int qy){std::array<float,3> v{0,0,0};
             return PiecesOver(t,W,H,qx,qy,v,[](const PiecePlace& place,int tx,int ty){return place.art->pixels[size_t(ty)*place.art->width+tx];});};
         need(over(5*s+7,7*s+4)&&!over(5*s+7,8*s+4),"the outline reaches the pixel beside, not a fighter's");
         // A fade: the same picture, dimmed; faded to black: none; the game's own outline alone: none.
         for(const unsigned i:{7*W+6,7*W+7,7*W+8,8*W+6})mask[i]=byte(kHudFace,8);
         {PieceFrame u;need(PlaceHudMask(mask,W,H,shown,none,3,st,u,true)==28&&st.made==2,"a fade reuses the pictures");
          need(std::any_of(u.places.begin(),u.places.end(),[](const PiecePlace& p){return p.dim==8*256/15;}),"the fade is the place's dim");}
         for(const unsigned i:{7*W+6,7*W+7,7*W+8,8*W+6})mask[i]=byte(kHudFace,0);
         {PieceFrame u;need(PlaceHudMask(mask,W,H,shown,none,3,st,u,true)==24,"a slot faded to black keeps the 4x picture");}
         for(const unsigned i:{7*W+6,7*W+7,7*W+8,8*W+6})mask[i]=byte(kHudKept,15);
         {PieceFrame u;need(PlaceHudMask(mask,W,H,shown,none,3,st,u,true)==24,"the game's own outline alone keeps the 4x picture");}
         // MK2's faces by the shown colours' ratios: a name (orange), white text, yellow text: three pictures.
         for(const unsigned i:{7*W+6,7*W+7,7*W+8,8*W+6})mask[i]=byte(kHudFace,15);
         HudPictures two;
         for(const uint32_t c:{0xff8000u,0xffffffu,0xffec50u}){
             for(const unsigned i:{7*W+6,7*W+7,7*W+8,8*W+6})shown[i]=c;
             PieceFrame u;PlaceHudMask(mask,W,H,shown,none,2,two,u,true);
         }
         need(two.made==4,"MK2: one bar and three faces");
         // MK2: a lost column 1 px wide beside the frame (the full bar's end) keeps the 4x picture; one not beside it (a pocket
         // between letters) and a wider one are styled.
         {HudPictures st7;PieceFrame u,v,w;for(unsigned y=3;y<5;++y)mask[y*W+16]=byte(kHudLost,15);
          need(PlaceHudMask(mask,W,H,shown,none,2,st7,u,true)==30,"MK2: a lost pocket 1 px wide away from the frame is styled");
          for(unsigned y=3;y<5;++y)mask[y*W+17]=byte(kHudFrame,15);
          need(PlaceHudMask(mask,W,H,shown,none,2,st7,v,true)==30,"MK2: a lost column 1 px wide beside the frame stays the game's");
          for(unsigned y=3;y<5;++y){mask[y*W+17]=byte(kHudLost,15);mask[y*W+18]=byte(kHudFrame,15);}
          need(PlaceHudMask(mask,W,H,shown,none,2,st7,w,true)==34,"MK2: a wider lost part is styled");
          for(unsigned y=3;y<5;++y)mask[y*W+16]=mask[y*W+17]=mask[y*W+18]=0;}
         // MK2: a notch of 1 to 3 px in a frame's row (frame beside it and below) is the frame's; a wider gap, one with
         // nothing above or below, and MK3's stay as they are.
         {std::vector<uint8_t> f(mask.size(),0);
          for(unsigned x=20;x<36;++x)f[12*W+x]=f[13*W+x]=byte(kHudFrame,15);
          for(const unsigned x:{22u,23u,24u,28u,29u,30u,31u})f[12*W+x]=0;   // a 3 px notch, a 4 px gap
          f[13*W+34]=0;f[12*W+34]=0;   // a 1 px hole through both rows
          const auto placed=[&](uint8_t game){HudPictures p;PieceFrame u;return std::pair{PlaceHudMask(f,W,H,shown,none,game,p,u,true),u.writers};};
          const auto [n2,w2]=placed(2);const auto [n3,w3]=placed(3);
          need(n3==23&&n2==26&&w2[12*W+23]&&!w2[12*W+29]&&!w2[12*W+34]&&!w3[12*W+23],"MK2: a frame's 3 px notch is filled; a wider gap, a hole and MK3's are not");}
         // MK2: the lost bar's own darker pixels in its top row (kept, under the frame, the bar below) are the bar's: one
         // patch; a kept pixel with a letter below (a name's outline) and MK3's stay the game's.
         {std::vector<uint8_t> f(mask.size(),0);std::vector<uint32_t> lit(shown.size(),0xffffffu);
          for(unsigned x=20;x<36;++x){f[11*W+x]=byte(kHudFrame,15);f[12*W+x]=f[13*W+x]=byte(kHudLost,15);}
          for(const unsigned x:{24u,25u,27u})f[12*W+x]=byte(kHudKept,15);
          f[12*W+31]=byte(kHudKept,15);f[13*W+31]=byte(kHudFace,15);
          const auto placed=[&](uint8_t game){HudPictures p;PieceFrame u;PlaceHudMask(f,W,H,lit,none,game,p,u,true);return u;};
          const auto u2=placed(2),u3=placed(3);const auto bar2=u2.writers[12*W+20];
          need(bar2>>16==kPieceTop-2&&u2.writers[12*W+24]==bar2&&u2.writers[12*W+25]==bar2&&u2.writers[12*W+27]==bar2&&u2.writers[12*W+31]!=bar2&&
               u3.writers[12*W+24]!=u3.writers[12*W+20],"MK2: the lost bar's dark specks under the frame are the bar's; a name's outline and MK3's are not");}
         // MK3's antialiased font: a face pixel under 60% of its patch's brightest stays the game's (kept), seen by the
         // memo too; a fade (every colour darker alike) keeps the picture.
         {HudPictures st6;PieceFrame a,b,c;const auto saved=shown;
          const auto face=[&](const PieceFrame& f){for(const auto& p:f.places)if(p.ox==5*s&&p.oy==6*s)return p.art;throw std::runtime_error("no face");};
          for(const unsigned i:{7*W+6,7*W+7,7*W+8,8*W+6})shown[i]=0xffffffu;
          PlaceHudMask(mask,W,H,shown,none,3,st6,a,true);
          shown[7*W+8]=0x525252u;PlaceHudMask(mask,W,H,shown,none,3,st6,b,true);
          for(const unsigned i:{7*W+6,7*W+7,8*W+6})shown[i]=0x7f7f7fu;
          shown[7*W+8]=0x292929u;PlaceHudMask(mask,W,H,shown,none,3,st6,c,true);
          need(face(a)!=face(b)&&face(b)->pixels!=face(a)->pixels&&face(c)==face(b),"MK3: a font's grey edge is the game's, at any fade");
          shown=saved;}
         // The gradient's rows: a pocket of the bar on line 4 alone (columns 20..21) and a hyphen on line 8 (column 12)
         // take their line's colours, not a ramp of their own.
         for(const unsigned i:{4*W+20,4*W+21})mask[i]=byte(kHudLife,15);
         mask[8*W+12]=byte(kHudFace,15);
         {HudPictures st2;PieceFrame u;PlaceHudMask(mask,W,H,shown,none,3,st2,u,true);
          const auto find=[&](int x,int y)->const PiecePlace&{for(const auto& p:u.places)if(p.ox==x*s&&p.oy==y*s)return p;throw std::runtime_error("no place");};
          const auto& line=find(4,3);const auto& pocket=find(20,4);const auto& l=find(5,6);const auto& dash=find(11,7);
          bool same=true;
          for(int r=0;r<s;++r)same&=pocket.art->pixels[size_t(r)*pocket.width]==line.art->pixels[size_t(s+r)*line.width];
          for(int r=0;r<s;++r)same&=dash.art->pixels[size_t(s+r)*dash.width+s+s/2]==l.art->pixels[size_t(2*s+r)*l.width+s+s/2];
          need(same,"a pocket of a bar and a hyphen keep their line's gradient");}
         // The frame before's output when nothing changed; a fighter's mark that moves is seen.
         {HudPictures st3,st4;PieceFrame a,b,c,d;
          const uint64_t n=PlaceHudMask(mask,W,H,shown,none,3,st3,a,true),made=st3.made;
          const bool kept=PlaceHudMask(mask,W,H,shown,none,3,st3,b,true)==n&&st3.made==made&&b.writers==a.writers&&b.places.size()==a.places.size()
              &&std::equal(a.places.begin(),a.places.end(),b.places.begin(),[](const PiecePlace& p,const PiecePlace& q){return p.art==q.art&&p.ox==q.ox&&p.oy==q.oy&&p.dim==q.dim&&p.rank==q.rank;});
          auto lit=mask;for(auto& e:lit)e|=1;   // the scenery's emissive bit is not read
          PlaceHudMask(lit,W,H,shown,fighter,3,st3,c,true);PlaceHudMask(lit,W,H,shown,fighter,3,st4,d,true);
          need(kept&&c.writers==d.writers&&c.places.size()==d.places.size()&&c.places[0].art==a.places[0].art,
               "the same frame again reuses its output, under a fighter's new marks and with the emissive bit");}
         {HudPictures st5;PieceFrame a,b,c;auto other=mask;other[4*W+30]=byte(kHudLife,15);   // a HUD that blinks: two frames by turns
          PlaceHudMask(mask,W,H,shown,none,3,st5,a,true);PlaceHudMask(other,W,H,shown,none,3,st5,b,true);const uint64_t made=st5.made;
          PlaceHudMask(mask,W,H,shown,none,3,st5,c,true);
          need(st5.made==made&&c.writers==a.writers&&c.places.size()==a.places.size()&&c.places[0].art==a.places[0].art,"the frame before the last is reused too");}
         // HudGlyphOver: a frame with text whose few pixels change (in the middle, at an edge, a whole row) is the whole
         // glyph made again, pixel for pixel, in each game's styles, with and without the face's and timer's spans.
         {uint32_t seed=12345;const auto rnd=[&](uint32_t n){seed=seed*1103515245u+12345u;return (seed>>16)%n;};
          constexpr unsigned gw=64,gh=18;std::vector<uint32_t> base(gw*gh,0);
          for(unsigned y=1;y+1<gh;++y)for(unsigned x=1;x+1<gw;++x)base[y*gw+x]=y<3||y>gh-4?kHudFrame:x>40?kHudTimer:(x+y)%5<2?kHudFace:(x+y)%7==0?kHudKept:0;
          bool same=true;unsigned partial=0;
          for(unsigned g=0;g<3;++g)for(int trial=0;trial<12;++trial){
              auto next=base;
              const unsigned cx=trial%4==0?0:trial%4==1?gw-1-rnd(3):6+rnd(gw-12),cy=trial%3==0?rnd(gh):3+rnd(gh-6);
              for(int n=0;n<3+trial%5;++n){const unsigned x=std::min(gw-1,cx+rnd(4)),y=std::min(gh-1,cy+rnd(3));next[y*gw+x]=x>40?kHudTimer:rnd(2)?kHudKept:kHudFace;}
              if(trial==11)for(unsigned x=0;x<gw;++x)next[(gh-1)*gw+x]=kHudFrame;   // the frame's rows grow: made whole
              HudSpan spans[8]{};
              if(trial%2){spans[kHudFace]={2,9};spans[kHudTimer]={3,10};}
              const auto& st=kHudStyle[g];const HudStyle& face=g==1?kHudFaces2[1]:st[kHudFace];
              const auto old=HudGlyph(base,gw,gh,st,face,spans),whole=HudGlyph(next,gw,gh,st,face,spans),over=HudGlyphOver(base,*old,next,gw,gh,st,face,spans);
              same&=over->width==whole->width&&over->height==whole->height&&over->pixels==whole->pixels;
              partial+=over->pixels!=old->pixels;
          }
          need(same&&partial>0,"a glyph made again over its last picture is the whole glyph made again");}}
        // MK1's chosen screens off a fight (PlaceScreenText, plan 2026-12-11-mk1-fontes): a yellow letter (an L, columns
        // 6..8 of line 7, 6 of line 8) with the game's shadow at (9,7), dimmed to 10 of 15; a second line of white text below.
        {using namespace mk5look23;
         const auto byte=[](unsigned kind,unsigned fade){return kind>kHudTimer?ScreenMark(kind,fade):uint8_t(kind<<1|fade<<4);};
         need(ScreenLetter(byte(kScreenText,10))&&!ScreenLetter(byte(kScreenKept,10))&&ScreenMarked(byte(kScreenKept,10))&&!byte(kScreenText,1)&&!byte(kScreenKept,1)
              &&!ScreenMarked(1)&&!ScreenMarked(byte(kHudKept,15))&&!(byte(kScreenText,15)&0x0f),"a screen's marks: kind 0, the text's fade; under fade 2 none; never the HUD's bits");
         std::vector<uint8_t> mask(size_t(W)*H,0);std::vector<uint32_t> shown(mask.size(),0x203040u);
         for(const unsigned i:{7*W+6,7*W+7,7*W+8,8*W+6}){mask[i]=byte(kScreenText,10);shown[i]=0xaaaa00u;}
         mask[7*W+9]=byte(kScreenKept,10);shown[7*W+9]=0;mask[2*W+30]=byte(kScreenKept,10);   // and a shadow pixel alone
         for(unsigned x=6;x<12;++x){mask[14*W+x]=byte(kScreenText,10);shown[14*W+x]=0x9a9a9au;}
         HudPictures st;PieceFrame t;
         need(PlaceScreenText(mask,W,H,shown,1,st,t),"a chosen screen's text is placed");
         {HudPictures one;PieceFrame v;mk5stage::RowWorkers::inside()=true;const bool ok=PlaceScreenText(mask,W,H,shown,1,one,v);mk5stage::RowWorkers::inside()=false;
          bool same=ok&&v.places.size()==t.places.size()&&v.writers==t.writers;for(size_t k=0;same&&k<v.places.size();++k)same=v.places[k].art->pixels==t.places[k].art->pixels;
          need(same&&st.made==2,"a frame's missing pictures made side by side are those made one by one");}
         need(t.places.size()==2&&t.writers.size()==mask.size()&&(t.writers[7*W+9]&0xffff)&&!(t.writers[6*W+6]&0xffff)&&!(t.writers[2*W+30]&0xffff),
              "each patch with text is placed, its own pixels (the shadow too) written; the shadow alone keeps the 4x picture");
         const PiecePlace& l=t.places[0].oy<t.places[1].oy?t.places[0]:t.places[1];
         need(l.ox==5*s&&l.oy==6*s&&l.width==6u*s&&l.height==4u*s&&l.dim==uint16_t(10*256/15),"a patch stands at its box with a 1 px margin, dimmed by its fade");
         const auto at=[&](unsigned x,unsigned y){return l.art->pixels[size_t(y)*l.art->width+x];};
         bool whole=true;for(const unsigned i:{7*W+6,7*W+7,7*W+8,8*W+6})for(unsigned y=0;y<s;++y)for(unsigned x=0;x<s;++x){
             const uint32_t p=at((i%W-5)*s+x,(i/W-6)*s+y);whole&=p>>24==255&&(p>>16&255)>(p&255)+60&&(p>>8&255)>(p&255)+20;}
         need(whole,"no letter loses a sub-pixel, each one the yellow ramp (at full light: the fade is the dim)");
         {const uint32_t a=at(s+3,s),b=at(s+3,3*s-1);need((a&255)>(b&255)+100&&(a>>8&255)>(b>>8&255)+100,"the ramp runs down the line");}
         need(at(s-1,s+3)==(0xff000000u|kScreenOutline)&&at(s-2,s+3)==(0xff000000u|kScreenOutline)&&at(s-3,s+3)==0,"a 2 sub-pixel outline outside the letter only");
         need(at(4*s+4,s+4)==(0xff000000u|kScreenShadow),"the game's shadow stays, dark");
         {PieceFrame u;const uint64_t made=st.made;std::vector<uint32_t> faded=shown;for(auto& c:faded)c=c/2&0x7f7f7fu;
          std::vector<uint8_t> m2=mask;for(auto& b:m2)if(ScreenLetter(b))b=byte(kScreenText,5);
          need(PlaceScreenText(m2,W,H,faded,1,st,u)&&st.made==made,"a fade reuses the pictures");}
         {PieceFrame u;const uint64_t made=st.made;need(PlaceScreenText(mask,W,H,shown,1,st,u)&&u.writers==t.writers&&u.places.size()==2&&st.made==made,"the same frame again: the frame before's output");}
         {PieceFrame u;HudPictures p;
          std::vector<uint8_t> hud(mask.size(),0);for(unsigned x=4;x<16;++x)hud[3*W+x]=byte(kHudRun,15);
          need(!PlaceScreenText(hud,W,H,shown,3,p,u),"a fight's HUD is no screen");
          need(!PlaceHudMask(mask,W,H,shown,FighterFrame{},1,p,u,true)&&u.writers.empty(),"nor a screen the HUD");}
         // A fight's notice (MK2/MK3): the HUD's and the text's places and writers side by side, each as it is alone; the
         // text's frame before is reused while only the HUD moves.
         {std::vector<uint8_t> both=mask;std::vector<uint32_t> lit=shown;
          for(unsigned x=20;x<32;++x)for(unsigned y=1;y<4;++y){both[y*W+x]=byte(y==1?kHudFrame:kHudLife,15);lit[y*W+x]=0x30c030u;}
          for(unsigned y=1;y<4;++y){both[y*W+19]=byte(kHudFrame,15);both[y*W+32]=byte(kHudFrame,15);}
          HudPictures ph,pt,ph2,pt2;PieceFrame alone,pair;
          need(PlaceHudMask(both,W,H,lit,FighterFrame{},3,ph,alone,true)>0,"the HUD alone");const size_t hud_places=alone.places.size();
          need(PlaceHudMask(both,W,H,lit,FighterFrame{},3,ph2,pair,true)>0&&PlaceScreenText(both,W,H,lit,3,pt2,pair),"the HUD, then the text");
          PieceFrame text;need(PlaceScreenText(both,W,H,lit,3,pt,text),"the text alone");
          bool same=pair.places.size()==hud_places+text.places.size();
          for(size_t i=0;same&&i<mask.size();++i){const uint32_t w=pair.writers[i];
              same=(w&0xffff)<=hud_places?w==alone.writers[i]:(text.writers[i]&0xffff)+hud_places==(w&0xffff);}
          for(size_t k=0;same&&k<text.places.size();++k)same=pair.places[hud_places+k].art->pixels==text.places[k].art->pixels&&pair.places[hud_places+k].ox==text.places[k].ox;
          need(same,"HUD and text together: the HUD's output, the text's after it");
          for(unsigned x=20;x<26;++x)both[2*W+x]=byte(kHudLost,15);   // a hit: the HUD moves
          PieceFrame next;const uint64_t made=pt2.made;PlaceHudMask(both,W,H,lit,FighterFrame{},3,ph2,next,true);
          need(PlaceScreenText(both,W,H,lit,3,pt2,next)&&pt2.made==made&&next.places.size()>text.places.size(),"the text's frame before, under a moving HUD");}
         // MK3: a 1 sub-pixel outline (its font has its own black contour) and the letter's own light per pixel.
         {HudPictures p3;PieceFrame t3;std::vector<uint32_t> grey=shown;
          for(const unsigned i:{7*W+6,7*W+7,7*W+8,8*W+6})grey[i]=0x848484u;
          grey[7*W+7]=0xffffffu;
          need(PlaceScreenText(mask,W,H,grey,3,p3,t3),"MK3's text");
          const PiecePlace& g=t3.places[0].oy<t3.places[1].oy?t3.places[0]:t3.places[1];
          const auto px=[&](unsigned x,unsigned y){return g.art->pixels[size_t(y)*g.art->width+x];};
          need(px(s-1,s+3)==(0xff000000u|kScreenOutline)&&px(s-2,s+3)!=(0xff000000u|kScreenOutline),"MK3: a 1 sub-pixel outline");
          need((px(2*s+3,s+3)&255)>(px(s+3,s+3)&255)+40,"MK3: a darker grey of the chrome stays darker (its light per pixel)");}
         // The keys: mode and a palette a slot holds (Battle Plan shares the VS's mode 7 but not its palette).
         const auto with=[](uint32_t p){return [p](unsigned s2){return s2==25?p:s2==0?0xffe9f870u:0u;};};
         need(Screen(kScreens1,7,with(0xffe95fb0u))==&kScreens1[1]&&!Screen(kScreens1,7,with(0xffe95e50u)),"VS yes, Battle Plan no");
         need(Screen(kScreens1,1,with(0xffe95e50u))&&Screen(kScreens1,11,with(0xffe95e50u))&&Screen(kScreens1,4,with(0xffe95e50u))&&!Screen(kScreens1,4,with(0xffe95fb0u)),"ranking, bios, comic ad, select");
         need(!Screen(kScreens1,1,with(0xffe9fc70u))&&!Screen(kScreens1,2,with(0xffe95fb0u))&&!Screen(kScreens1,9,with(0xffe95e50u)),"no fight, no other screen");
         need(Screen(kScreens1,14,with(0))&&Screen(kScreens1,14,with(0))->low==kHudBand1,"Player Two over the paused fight: below the HUD's band");
         {const auto rom=[](uint32_t bit)->uint16_t{return bit==0xffe9f870u?64:0x3def;};const auto pointer=[](unsigned s2){return s2?0u:0xffe9f870u;};
          const auto ram=[](unsigned pen)->uint16_t{return pen>=1&&pen<=8?0:0x3def;};   // the game moved pens 1..8, nothing faded
          need(ReadHud(kScreenAll1,std::size(kScreenAll1),256,1,pointer,rom,ram,kScreenFade).fade[0]==15&&ReadHud(kScreenAll1,256,1,pointer,rom,ram).fade[0]<15,
               "a screen's fade is read on its reference pen, not on the pens the game rewrites");}
         HudFrame h;h.band=256;h.low=45;need(!h.Line(44)&&h.Line(45)&&h.Line(255)&&!h.Line(256+44),"a frame's lines from low");}
        // F4, the floor stains (PlaceStains): a 4x2 stain picture whose pixels show at columns 20..23 of lines 12..13 (offset
        // k in its box), laid after draw A (order 20) and before draw B (order 30): its rank falls between theirs.
        {auto h=frame();h.stain.assign(h.writer.size(),0u);h.stains.push_back(mk5draw::MakeStain(std::vector<uint32_t>(8,0xffff0000u),4,2));h.stain_order=25;
         for(unsigned y=12;y<14;++y)for(unsigned x=20;x<24;++x){h.writer[y*W+x]=mk5draw::kGenerated;h.stain[y*W+x]=1u<<16|((y-12)*4+(x-20));}
         PieceFrame q;PlacePieces(h,W,H,[&](const mk5draw::Draw& d,auto&&...){return d.piece==7?a:d.piece==9?c:nullptr;},{},q);
         const auto red=std::make_shared<LargeFighter>();red->width=(4+2*fighter_margin)*large_scale;red->height=(2+2*fighter_margin)*large_scale;red->pixels.assign(size_t(red->width)*red->height,0xffff0000u);
         uint64_t asked=0;const auto find=[&](uint64_t key,unsigned w,unsigned hh)->std::shared_ptr<const LargeFighter>{++asked;return key==h.stains[0].key&&w==4&&hh==2?red:nullptr;};
         PieceFrame r=q;need(PlaceStains(h,W,H,find,{},r)==8&&asked==1&&r.places.size()==q.places.size()+1,"a stain's pixels take its picture, asked once");
         const auto& pl=r.places.back();const uint32_t rank=r.writers[12*W+20]>>16;
         need(pl.ox==(20-fighter_margin)*s&&pl.oy==(12-fighter_margin)*s,"a stain's picture stands at its box (pixel less offset) less KEEP");
         need(rank>(q.writers[5*W+12]>>16)&&rank<(q.writers[5*W+17]>>16),"a stain ranks after the draws before it and before the later ones");
         auto dim=h;dim.stain_shade=128;PieceFrame d2=q;need(PlaceStains(dim,W,H,find,{},d2)==8&&d2.places.back().dim==128,"F6: a stain a fade dims takes its factor");
         {std::array<float,3> v{0,0,0};PiecesOver(d2,W,H,21*s,12*s+4,v,[](const PiecePlace& place,int tx,int ty){return place.art->pixels[size_t(ty)*place.art->width+tx];});
          need(std::abs(v[0]-.5f)<1e-6f&&v[1]<1e-6f,"its red at half");}
         std::vector<uint8_t> near(h.writer.size(),0);near[12*W+20]=1;PieceFrame n2=q;need(PlaceStains(h,W,H,find,near,n2)==7,"not beside a fighter drawn at 4x");}
        // The atlas (Shelve): a side's shelves grow from its edge; a picture that would reach the other side has no place
        // and leaves the shelves as they were; with the other side emptied it has one.
        {AtlasShelf blocks,hud;int x=0,y=0;
         need(Shelve(blocks,hud,100,60,30,x,y)&&x==0&&y==0,"the first picture stands at the side's corner");
         need(Shelve(blocks,hud,100,60,20,x,y)&&x==0&&y==30,"a picture past the shelf's end opens the next shelf");
         need(Shelve(hud,blocks,100,90,40,x,y)&&x==0&&y==0&&hud.h==40,"the other side's shelves start at its own edge");
         const AtlasShelf before=hud;
         need(!Shelve(hud,blocks,100,90,20,x,y)&&hud.y==before.y&&hud.x==before.x,"a picture that would reach the other side has no place");
         need(!Shelve(blocks,hud,100,101,1,x,y),"a picture wider than the atlas has no place");
         blocks={};need(Shelve(hud,blocks,100,90,20,x,y)&&y==40,"with the other side emptied the picture has a place");}
    }catch(const std::exception& error){std::printf("FAIL: %s\n",error.what());return 1;}
    std::printf("pieces 8x: a block is placed by its art's box, shows on its own pixels, spills its edge over older writers "
                "and the clear, never over a later writer or beside a 4x fighter\n");
    return 0;
}
