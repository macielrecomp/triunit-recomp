// The wide layer's line continuation (mk5wide::Layer::Ends, MaskBands), on a made-up layer (no ROM): a scenery layer
// narrower than the wide screen goes on into the margins from its own art, whatever stands over its ends afterwards. A
// nearer layer over an end (a pillar passing by, a fighter, a flying object) is drawn over the continued lines and is
// never drawn out across the margin.
// A textured layer that stops more than its kept columns short of the screen's edge has them over again as far as the
// gap goes, and a line with a hole inside the arcade's columns (it cannot be measured) goes on like the measured lines
// next to it when it ends where they do.
// The window's offset after a fight (mk5wide::Layer::Offset, Paused): it stays while the camera does, build after
// build, and not across display interrupts without a build (another screen, whatever its camera).
// A build the game drops (mk5wide::Layer::StartFrame): its margins stay only beside the picture it drew.
// A picture that ends short of the arcade's edge on a straight edge (mk5wide::StraightEnd) has its soft side start where
// it ends (SoftMargins, join); art with ragged dark ends does not.
// A far backdrop's soft sides (mk5wide::SoftBackdropSides): sharp, pixel by pixel, dimmed towards the screen's edge;
// every other pixel stays.
// The acceptance's flash advisory (mk5wide::Flash): a block that shows in a margin for one frame of a standing picture is
// listed; a texture that scrolls and a block that flashes in the arcade's columns too are not.
#include "../include/mk5_wide.hpp"
#include <cstring>
#include <cstdio>
#include <stdexcept>
#ifndef _WIN32
#include <cstdlib>
#include <string>
// The Windows _putenv("NAME=") removes NAME; the record switch only asks whether it is set.
static int _putenv(const char* entry){const std::string s(entry);const auto eq=s.find('=');const auto name=s.substr(0,eq);
    return eq+1==s.size()?unsetenv(name.c_str()):setenv(name.c_str(),s.c_str()+eq+1,1);}
#endif

namespace {
using namespace mk5wide;
constexpr int W=kLayerWidth,kFirst=100,kLines=40,kLeft=40,kRight=500;   // the far layer: lines 100..139, columns 40..499
constexpr uint16_t kNear=0x7777,kFighter=0x5555;
void need(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
uint16_t art(int y,int L,bool dither){return uint16_t(0x100+y*2+(dither?(L&1):0));}

// One build: the far layer, then (covered) a nearer layer over each of its ends, then the frame's end.
Layer<uint16_t> build(bool dither,bool covered){
    std::vector<uint16_t> vram(512*512,0);
    Layer<uint16_t> l;l.Enable(vram,false);l.StartFrame(0,vram,{});l.fight=true;
    Band band;band.layer=0;band.full=kLines;
    for(int y=kFirst;y<kFirst+kLines;++y)band.rows.push_back({uint16_t(y),int16_t(kLeft),int16_t(kRight)});
    l.Measured(-1,0,std::move(band));
    const auto fill=[&](int layer,int lo,int hi,auto pen){
        l.Draw(Kind::shadow,lo,hi,layer);
        for(int y=kFirst;y<kFirst+kLines;++y)for(int L=lo;L<hi;++L)l.Write(size_t(y)*W+size_t(L),pen(y,L));
    };
    fill(0,kLeft,kRight,[&](int y,int L){return art(y,L,dither);});
    if(covered){
        fill(1,kRight-10,kRight+10,[](int,int){return kNear;});      // over the right end, reaching into the margin
        fill(2,kLeft-10,kLeft+10,[](int,int){return kFighter;});     // over the left end
    }
    l.EndFrame();
    return l;
}
void check(bool dither){
    const auto plain=build(dither,false),covered=build(dither,true);
    for(int y=kFirst;y<kFirst+kLines;++y)for(int L=0;L<W;++L){
        const size_t at=size_t(y)*W+size_t(L);
        need(plain.Shown(at)&&covered.Shown(at),"every pixel of the layer's lines is shown");
        need(plain.pens[at]==art(y,L,dither),"the line goes on into both margins in its own pattern");
        const bool near=L>=kRight-10&&L<kRight+10,fighter=L>=kLeft-10&&L<kLeft+10;
        need(covered.pens[at]==(near?kNear:fighter?kFighter:art(y,L,dither)),
             "a nearer layer over the line's end stays where it was drawn and is not drawn out across the margin");
    }
}
// A textured picture (no flat line, no two-column dither) on columns kShort..W-kShort-1: every line's margins take the
// kSliver columns next to them, over again; lines 110..119 have a hole in the arcade's columns and are not measured.
void texture(){
    constexpr int kShort=29;
    const auto pen=[](int y,int L){return uint16_t(0x400+(L*7+y*3)%23);};
    std::vector<uint16_t> vram(512*512,0);
    Layer<uint16_t> l;l.Enable(vram,false);l.StartFrame(0,vram,{});l.fight=true;
    Band band;band.layer=0;
    for(int y=kFirst;y<kFirst+kLines;++y)if(y<110||y>=120){band.rows.push_back({uint16_t(y),int16_t(kShort),int16_t(W-kShort)});++band.full;}
    l.Measured(-1,0,std::move(band));
    l.Draw(Kind::shadow,kShort,W-kShort,0);
    for(int y=kFirst;y<kFirst+kLines;++y)for(int L=kShort;L<W-kShort;++L)
        if(y<110||y>=120||L<250||L>=280)l.Write(size_t(y)*W+size_t(L),pen(y,L));
    l.EndFrame();
    for(int y=kFirst;y<kFirst+kLines;++y)for(int L=0;L<kShort;++L){
        const size_t left=size_t(y)*W+size_t(L),right=size_t(y)*W+size_t(W-1-L);
        need(l.Shown(left)&&l.Shown(right),"a textured line's margins are shown, measured or with a hole, 29 columns from the edge");
        need(l.pens[left]==pen(y,kShort+L%Layer<uint16_t>::kSliver),"the left margin has the columns next to it, over again");
        need(l.pens[right]==pen(y,W-kShort-1-L%Layer<uint16_t>::kSliver),"the right margin has the columns next to it, over again");
    }
}
void offset(){
    std::vector<uint16_t> vram(512*512,0);
    const auto fight_at_the_left_end=[&](Layer<uint16_t>& l){
        l.Enable(vram,false);l.StartFrame(0,vram,{});
        need(l.Offset(true,0,0,883)!=0,"a fight at the arena's left end has its window offset");
        l.EndFrame();
    };
    Layer<uint16_t> going;fight_at_the_left_end(going);
    going.StartFrame(0,vram,{});
    need(going.Offset(false,0,-80,4095,!going.Paused())!=0,"the build after the fight keeps the offset while the camera stands");
    Layer<uint16_t> paused;fight_at_the_left_end(paused);
    for(unsigned k=0;k<Layer<uint16_t>::kIdle;++k)paused.EndFrame();
    paused.StartFrame(0,vram,{});
    need(paused.Offset(false,0,-80,4095,!paused.Paused())==0,"a build after display interrupts without one is centred, with the same camera");
}
// The next build starts on a page not cleared. VRAM's arcade columns hold what the last build drew there (the board drew
// its whole queue): its margins stay; they hold less (the game dropped the queue first): the margins go with the build.
void dropped(){
    for(const bool drawn:{true,false}){
        std::vector<uint16_t> vram(512*512,0);
        Layer<uint16_t> l;l.Enable(vram,false);l.StartFrame(0,vram,{});l.fight=true;
        l.Draw(Kind::shadow,0,W,0);
        for(int y=kFirst;y<kFirst+kLines;++y)for(int L=0;L<W;++L){
            l.Write(size_t(y)*W+size_t(L),kNear);
            if(drawn&&L>=kExtra&&L<kExtra+512)vram[size_t(y)*512+size_t(L-kExtra)]=kNear;
        }
        l.StartFrame(0,vram,{});
        for(int y=kFirst;y<kFirst+kLines;++y)for(int L=0;L<kWideMargin;++L)
            need(l.Shown(size_t(y)*W+size_t(L))==drawn&&l.Shown(size_t(y)*W+size_t(W-1-L))==drawn,
                 drawn?"a build's margins stay beside the picture it drew":"a dropped build's margins go with it");
    }
}
void straight(){
    constexpr unsigned H=254;constexpr int kShortBy=7;
    const auto frame=[&](bool ragged){   // a grey picture over the arcade's columns, short on the right
        std::vector<uint32_t> f(size_t(W)*H,0xff000000u);
        for(unsigned y=0;y<H;++y){const int end=kWideMargin+kVisible-(ragged?int(y%12):kShortBy);
            for(int x=kWideMargin;x<end;++x)f[size_t(y)*W+size_t(x)]=0xff808080u;}
        return f;
    };
    auto picture=frame(false),art=frame(true);
    need(StraightEnd(picture.data(),H,kSoftSkip),"a picture 7 columns short on a straight edge is a short picture");
    need(!StraightEnd(art.data(),H,kSoftSkip),"ragged dark ends are the picture's own");
    SoftMargins(picture.data(),H,true,[](size_t){});
    for(unsigned y=0;y<H;++y)for(int x=kWideMargin+kVisible-kShortBy;x<W;++x)
        need(picture[size_t(y)*W+size_t(x)]&0xffffffu,"no black column between a short picture and its soft side");
}
void backdrop(){
    constexpr unsigned H=40;constexpr uint32_t kGrey=0xff808080u,kArt=0xffffffffu;
    std::vector<uint32_t> f(size_t(W)*H,kArt);   // the left margin soft and grey, but for one pixel of a nearer layer and a bright soft spot
    const size_t nearer=size_t(20)*W+size_t(kWideMargin-2);
    const auto soft=[&](size_t i){return int(i%W)<kWideMargin&&i!=nearer;};
    for(size_t i=0;i<f.size();++i)if(soft(i))f[i]=kGrey;
    for(int y=18;y<23;++y)for(int x=28;x<33;++x)f[size_t(y)*W+size_t(x)]=0xffff8080u;
    const auto before=f;SoftBackdropSides(f.data(),H,soft);
    for(size_t i=0;i<f.size();++i)if(!soft(i))need(f[i]==before[i],"a soft side leaves every other pixel as it was");
    need(f[size_t(20)*W+size_t(kWideMargin-1)]==kGrey,"beside the picture a soft pixel keeps its colour: a nearer layer's pixel is not mixed in");
    need(f[size_t(5)*W]==0xff3b3b3bu,"a soft side is dimmed to 45% at the screen's edge");
    const auto red=[&](int y,int x){return f[size_t(y)*W+size_t(x)]>>16&255;};
    const auto dim=[](int x){return 128u*(256-141u*unsigned(kWideMargin-1-x)/unsigned(kWideMargin))>>8;};   // the grey there
    const auto bright=[](int x){return 255u*(256-141u*unsigned(kWideMargin-1-x)/unsigned(kWideMargin))>>8;};   // the spot's red there
    need(red(20,30)==bright(30)&&red(20,32)==bright(32)&&red(20,33)==dim(33)&&red(20,27)==dim(27),"a soft side is sharp: a bright spot stays on its own pixels");
}
void flash(){
    constexpr unsigned H=254;
    const auto frame=[&](int scroll,bool margin_block,bool centre_block){
        std::vector<uint32_t> f(size_t(W)*H);
        for(unsigned y=0;y<H;++y)for(int x=0;x<W;++x){
            const bool block=y>=100&&y<140&&((margin_block&&x<40)||(centre_block&&x>=200&&x<440));
            f[size_t(y)*W+size_t(x)]=block?0xffffffu:uint32_t(((x+scroll)*7+int(y)*3)%23*0x0a0b0c);
        }
        return f;
    };
    const auto listed=[&](const std::array<std::vector<uint32_t>,3>& frames){Flash flash;unsigned n=0;for(const auto& f:frames)n=flash.Feed(f,unsigned(W),H);return n;};
    need(listed({frame(0,false,false),frame(0,true,false),frame(0,false,false)})==40*40,"a block that shows in a margin for one frame of a standing picture is listed");
    need(!listed({frame(0,false,false),frame(0,true,true),frame(0,false,false)}),"a flash in the arcade's columns too is not listed");
    need(!listed({frame(0,false,false),frame(2,false,false),frame(3,false,false)}),"a texture that scrolls is not listed");
}
}
// The draw record (mk5_draw_record.hpp) is no state: a save keeps a copy of the writers, a load of the same moment (the
// serials it restores) takes it back, a load of another moment forgets them.
struct Saving{static constexpr bool reading=false;static void copy(void* to,const void* from,size_t size){std::memcpy(to,from,size);}template<class... T> void operator()(T&...){}};
struct Loading{static constexpr bool reading=true;static void copy(void* to,const void* from,size_t size){std::memcpy(to,from,size);}template<class... T> void operator()(T&...){}};
void record(){
    _putenv("TRIUNIT_DRAW_RECORD=1");
    Layer<uint16_t> layer;layer.Enable(std::vector<uint16_t>(512*512,0),false);_putenv("TRIUNIT_DRAW_RECORD=");
    need(layer.book.On(),"the switch turns the record on");
    const auto draw=[&](uint16_t source){layer.Draw(Kind::shadow,0,1);mk5draw::Draw d;d.art.source=source;layer.Author(layer.book.Add(d));layer.Write(5,1);
        return layer.book.layer[5];};
    const uint32_t first=draw(1);Saving save;Loading load;
    layer.LayerFields(save);const auto saved=layer.serial;
    need(draw(2)!=first,"a later draw is the pixel's writer");
    layer.serial=saved;layer.LayerFields(load);   // the file's serial, as a load restores it
    need(layer.book.layer[5]==first && layer.book.At(first).art.source==1,"a load of the saved moment takes its writers back");
    draw(3);layer.LayerFields(load);
    need(layer.book.layer[5]==mk5draw::kUnknown,"a load of another moment forgets the writers");
    Layer<uint16_t> plain;plain.Enable(std::vector<uint16_t>(512*512,0),false);need(!plain.book.On(),"off by default");
}
// The kept draws (mk5wide::MeasureCache): a full generation drains a few shapes at a time, and a shape drawn every frame
// is never measured again.
void kept(){
    MeasureCache cache;const auto key=[](unsigned n){MeasureCache::Key k{};k[0]=uint16_t(n);k[1]=uint16_t(n>>16);return k;};
    const std::vector<MeasureCache::Run> mine{{7,1,2}},other(size_t(1)<<10,MeasureCache::Run{1,0,9});size_t most=0;unsigned turns=0;
    cache.Keep(key(0),mine);
    for(unsigned n=1;n<5000;++n){
        const size_t before=cache.old.size();cache.Keep(key(n),other);
        if(cache.old.size()>before)++turns;else need(before-cache.old.size()<=4,"a full generation leaves a few shapes at a time");
        const auto* runs=cache.Find(key(0));need(runs&&*runs==mine,"a shape drawn every frame stays");most=std::max(most,cache.shapes.size()+cache.old.size());
    }
    need(turns==4&&most<2100&&!cache.Find(key(1)),"two generations at the most");
}

int main(){
    try{check(false);check(true);texture();offset();dropped();straight();backdrop();flash();record();kept();}
    catch(const std::exception& error){std::printf("FAIL: %s\n",error.what());return 1;}
    std::printf("wide layer: a line goes on from its own art, flat and dithered, with and without a nearer layer over its ends; "
                "the window's offset does not outlive a pause in the builds; a dropped build's margins go with it; a short picture's soft side starts where it ends; a far backdrop's soft side is sharp and dimmed; "
                "a margin that flashes alone is listed; the draw record survives a load of its own moment only\n");
    return 0;
}
