#include "mk5_fighter_bicubic.hpp"
#include "mk5_fighter_8x.hpp"
#include "mk5_fighter_video.hpp"
#include <iostream>
#include <utility>

using mk5presentation::FighterLayer;

static FighterLayer pose(int x,int y,unsigned w,unsigned h,unsigned seed){
    FighterLayer layer{x,y,w,h,true,{}};
    constexpr unsigned opacity[]{0,255,127,63,254,1,255};
    for(unsigned i=0;i<w*h;++i)
        layer.pixels.push_back((opacity[(i+seed)%7]<<24)|(((i*47+seed)&255)<<16)|
                               (((i*19+127)&255)<<8)|((i*97+3)&255));
    return layer;
}

static void check(uint64_t expected,const std::vector<uint32_t>& pixels){
    uint64_t hash=14695981039346656037ull;
    for(auto pixel:pixels)hash=(hash^pixel)*1099511628211ull;
    if(hash!=expected)throw std::runtime_error("Pillow 11.1.0 RGBA reference mismatch");
}

static void check_capture(){
    using namespace mk5presentation;
    FighterSlots slots;
    constexpr uint32_t slot=0x01010000;
    slots.Bind(slot);
    const auto old_generation=slots.Generation(slot);
    slots.Bind(slot);
    if(!old_generation || slots.Generation(slot)!=old_generation)
        throw std::runtime_error("Binding an existing actor changed its generation");
    slots.Forget(slot);
    if(slots.Generation(slot))throw std::runtime_error("Freed fighter still has a generation");
    slots.Bind(slot);
    if(slots.Generation(slot)<=old_generation)
        throw std::runtime_error("Reused fighter slot kept an old generation");
    FighterSurface vram(1024);
    const uint16_t backdrop=0x8005;
    vram.Clear(0,512,backdrop);
    vram.Clear(512,512,backdrop);
    auto fighter=vram.Draw(0x01010000);
    vram.Write(fighter,10,8);
    vram.Write(fighter,512+10,8);
    auto component=vram.Draw(0x01010000);
    vram.Write(component,11,7);
    auto other=vram.Draw(0);
    vram.Write(other,11,7);
    vram.Write(other,12,9);
    auto second=vram.Draw(0x01020000);
    vram.Write(second,12,2);
    FighterCapture capture;
    capture.Begin(4,2);
    const auto first_palette=[](uint16_t pen){return uint32_t(pen)*0x10101;};
    const auto second_palette=[](uint16_t pen){return uint32_t(pen)*0x10000;};
    const uint32_t first_row[]={0x080808,0x070707,0x020202,0x050505};
    const uint32_t second_row[]={0x080000,0x050000,0x050000,0x050000};
    const uint32_t base_row[]={0x050505,0x050505,0x050505,0x80050505};
    capture.Line(vram,0,0,10,first_row,base_row,first_palette);
    capture.Line(vram,1,512,10,second_row,nullptr,second_palette);
    FighterFrame frame;
    capture.Complete(42,frame);
    if(frame.serial!=42 || frame.layers.size()!=2 || frame.layers[0].width!=2 ||
       frame.layers[0].height!=2 || frame.layers[0].pixels[1]!=0xff070707 ||
       frame.layers[0].pixels[2]!=0xff080000 || frame.underlay[1]!=0x070707 ||
       frame.underlay[2]!=0x090909 || frame.backdrop[0]!=0x80050505 ||
       frame.underlay[4]!=0x050000 || frame.covered!=std::vector<uint8_t>{1,0,1,0,1,0,0,0})
        throw std::runtime_error("Fighter capture lost order, the lower layer or live palette");
    auto scaled=ComposeFighterFrame4x(frame,4,2);
    if(scaled[4]!=0x070707 || !(scaled[6]&0xff000000) || !(scaled[9]&0xff000000) || !(scaled[0]&0xff000000))
        throw std::runtime_error("Fighter composition covered an intervening draw or lost the actor");
    vram.Clear(10,3,backdrop);
    capture.Begin(4,2);
    capture.Line(vram,0,0,10,first_row,base_row,first_palette);
    capture.Line(vram,1,512,10,second_row,nullptr,second_palette);
    capture.Complete(43,frame);
    if(frame.layers.size()!=1 || frame.layers[0].y!=1 || frame.layers[0].width!=1)
        throw std::runtime_error("Fighter clear retained expired coverage");
    vram.Clear(0,1024,backdrop);
    auto clipped=vram.Draw(0x01010000);
    vram.Write(clipped,9,8);
    vram.Write(clipped,10,8);
    capture.Begin(4,2);
    capture.Line(vram,0,0,10,first_row,base_row,first_palette);
    capture.Line(vram,1,512,10,second_row,nullptr,second_palette);
    capture.Complete(44,frame);
    if(frame.layers.size()!=1 || frame.layers[0].x!=-1 || frame.layers[0].width!=2 ||
       frame.layers[0].pixels[0]!=0xff080808)
        throw std::runtime_error("Scanout clipped a texel that contributes to the visible fighter edge");
    auto cover=vram.Draw(0);
    for(unsigned y=0;y<2;++y)
        for(unsigned x=10;x<14;++x)vram.Write(cover,y*512+x,5);
    capture.Begin(4,2);
    capture.Line(vram,0,0,10,base_row,base_row,first_palette);
    capture.Line(vram,1,512,10,second_row,nullptr,second_palette);
    capture.Complete(45,frame);
    if(frame.serial || !frame.layers.empty())
        throw std::runtime_error("Fighter capture retained a pose behind an opaque cover");
}

// The 8x fighters (mk5_fighter_8x.hpp): a layer with a version leaves the 4x picture and comes back as a tile, behind the
// scenery drawn in front of it; a layer under one left at 4x stays 4x; without versions the frame is the 4x one.
// A mark no layer passes is free within the margin of a fighter's shown pixel, not farther, nor for a pixel hidden itself; an order of its own stays.
static void check_outline(){
    using namespace mk5presentation;constexpr unsigned W=9,H=7;constexpr uint64_t mark=UINT64_MAX;
    FighterFrame f;f.opaque_order.assign(size_t(W)*H,mark);f.opaque_order[3*W+4]=1;f.opaque_order[3*W+5]=9;
    f.layers={{4,3,1,1,true,{0xff808080u},5}};FreeOutline(f,W,H);
    for(int y=0;y<int(H);++y)for(int x=0;x<int(W);++x){const auto o=f.opaque_order[size_t(y)*W+x];
        const uint64_t want=y==3&&x==4?1:y==3&&x==5?9:std::abs(x-4)<=2&&std::abs(y-3)<=2?0:mark;if(o!=want)throw std::runtime_error("the outline's marks");}
    f.opaque_order.assign(size_t(W)*H,mark);f.layers[0].x=-1;FreeOutline(f,W,H);f.layers[0].x=4;FreeOutline(f,W,H);   // off the frame; hidden
    if(std::count(f.opaque_order.begin(),f.opaque_order.end(),mark)!=W*H)throw std::runtime_error("a hidden fighter's marks");
    f.opaque_order[3*W+4]=1;f.layers={{4,3,2,1,true,{0xff808080u,0xff808080u},5}};FreeOutline(f,W,H);   // his second pixel under a chain
    if(f.opaque_order[3*W+5]!=mark||f.opaque_order[3*W+3]||f.opaque_order[2*W+5])throw std::runtime_error("what stands in front of a fighter was freed");
}
// A layer without dark pixels is a light: its whole pixels are told by the alpha 254 at 4x and at 8x, a body's stay 255; without one nothing changes.
static void check_lights(){
    using namespace mk5presentation;constexpr unsigned W=30,H=12;
    FighterFrame f;f.serial=1;f.underlay.assign(W*H,0x203040);f.covered.assign(W*H,0);f.opaque_order.assign(W*H,1);
    f.layers={{2,2,10,5,true,std::vector<uint32_t>(50,0xffe0f0ffu),2},{16,2,10,5,true,std::vector<uint32_t>(50,0xffe0f0ffu),4}};
    f.layers[1].pixels[0]=f.layers[1].pixels[1]=0xff102030u;   // 4% dark: a body
    if(!MarkLights(f,true)||!f.layers[0].light||f.layers[1].light)throw std::runtime_error("a light and a body are not told apart");
    const auto alphas=[&](bool lit){LargeFighters large;for(const auto& l:f.layers){auto a=std::make_shared<LargeFighter>();a->width=(l.width+4)*8;a->height=(l.height+4)*8;a->pixels.assign(size_t(a->width)*a->height,0xffe0f0ffu);large.push_back(a);}
        std::vector<LargeTile> tiles;ComposeFighters8x(f,W,H,large,LargeLayers(f.layers,large),tiles);
        if(LargePixel(tiles,6*8,4*8)!=(lit?0xfee0f0ffu:0xffe0f0ffu)||LargePixel(tiles,20*8,4*8)!=0xffe0f0ffu)throw std::runtime_error("a light's alpha at 8x");};
    alphas(true);f.layers[0].pixels[0]=f.layers[0].pixels[1]=0xff102030u;
    if(MarkLights(f,true))throw std::runtime_error("a body was taken for a light");
    alphas(false);
    f.layers[1].thrown=true;if(!MarkLights(f,false)||f.layers[0].light||!f.layers[1].light)throw std::runtime_error("what is thrown is no light");
    if(LightMark(0x80102030u,true)!=0x80102030u)throw std::runtime_error("an outline's alpha changed");
}
static void check_pieces(){
    using namespace mk5presentation;constexpr unsigned W=30,H=30;constexpr uint32_t head=0xff111111,body=0xff222222;
    const auto box=[](int x,int y,unsigned w,unsigned h,uint32_t p,uint64_t order){return FighterLayer{x,y,w,h,true,std::vector<uint32_t>(size_t(w)*h,p),order};};
    FighterFrame f;f.opaque_order.assign(size_t(W)*H,1);f.layers={box(8,2,10,4,head,5),box(4,6,16,9,body,7),box(20,6,9,9,body,9)};
    f.opaque_order[3*W+9]=6;f.opaque_order[8*W+9]=6;f.opaque_order[3*W+12]=4;   // drawn between the two over the head, over the body's place; before both
    auto apart=f;JoinPieces(f,W,H);
    if(f.layers.size()!=1||f.layers[0].x!=4||f.layers[0].y!=2||f.layers[0].width!=25||f.layers[0].height!=13||f.layers[0].order!=9)throw std::runtime_error("a pose's pieces are not one layer");
    for(int y=0;y<13;++y)for(int x=0;x<25;++x){const uint32_t want=y>=4?body:x>=4&&x<14?head:0;if(f.layers[0].pixels[size_t(y)*25+x]!=want)throw std::runtime_error("a joined pose's pixels");}
    if(f.opaque_order[3*W+9]<f.layers[0].order||f.opaque_order[8*W+9]>=f.layers[0].order||f.opaque_order[3*W+12]>=f.layers[0].order)throw std::runtime_error("what stands before a joined pose");
    for(int n=0;n<3;++n){auto g=apart;g.layers.pop_back();if(n==0)g.layers[1].order=6;if(n==1)g.layers[1].y=5;if(n==2)g.layers[1].x=16;   // the next draw; over each other; 2 pixels of a cut
        const auto before=g.opaque_order;JoinPieces(g,W,H);if(g.layers.size()!=2||g.opaque_order!=before)throw std::runtime_error("two actors were joined");}
    auto g=apart;g.layers.pop_back();g.layers.insert(g.layers.begin()+1,box(10,3,4,2,0xfff0f0ffu,6));g.layers[1].thrown=true;JoinPieces(g,W,H);   // a knife over the head alone
    const auto& l=g.layers;if(l.size()!=3||l[0].order!=5||!l[1].thrown||l[1].order!=6||!l[1].mask.empty()||l[2].order!=7||l[0].pixels!=l[2].pixels||l[0].width!=l[2].width||l[0].height!=13)throw std::runtime_error("a knife kept a pose apart");
    for(size_t i=0;i<l[0].mask.size();++i)if(l[0].mask[i]&&l[2].mask[i])throw std::runtime_error("two pieces show one pixel");
    LargeFighters large;for(const auto& q:l){auto art=std::make_shared<LargeFighter>();art->width=(q.width+4)*8;art->height=(q.height+4)*8;art->pixels.assign(size_t(art->width)*art->height,q.thrown?0xfff0f0ffu:0xff333333u);large.push_back(art);}
    std::vector<LargeTile> tiles;ComposeFighters8x(g,W,H,large,LargeLayers(l,large),tiles);   // the knife over the head, under the body, and nothing missing at the cut
    if(LargePixel(tiles,11*8+4,4*8+4)!=0xfff0f0ffu||LargePixel(tiles,11*8+4,6*8)!=0xff333333u||LargePixel(tiles,17*8,6*8-1)!=0xff333333u||LargePixel(tiles,17*8,6*8)!=0xff333333u)throw std::runtime_error("a knife between two pieces");
    for(const bool same:{true,false}){auto q=apart;q.layers.pop_back();q.layers[1].x=16;q.layers[0].owner=3;q.layers[1].owner=same?3:5;JoinPieces(q,W,H);   // 2 pixels of a cut, told whose
        if(q.layers.size()!=(same?1u:2u))throw std::runtime_error("whose a small piece is");}
    for(const bool same:{true,false}){auto q=apart;q.layers.pop_back();q.layers[0].owner=3;q.layers[1].owner=same?3:5;q.layers.insert(q.layers.begin()+1,box(10,3,4,2,0xfff0f0ffu,6));q.layers[1].thrown=true;JoinPieces(q,W,H);   // a knife between two actors
        if(q.layers.size()!=3||q.layers[0].mask.empty()==same)throw std::runtime_error("a blow joined two actors");}
    for(int n=0;n<4;++n){auto q=apart;q.layers.pop_back();auto &a=q.layers[0],&b=q.layers[1];a.thrown=b.thrown=true;a.owner=b.owner=3;   // a blade in two pieces; of two owners; its glow over it; a hand that holds it
        if(n==1)b.owner=5;
        if(n==2){b.y=5;std::fill(b.pixels.begin(),b.pixels.end(),0xff90b0f0u);}   // a colour of its own where it ends
        if(n==3)b.thrown=false;
        MarkLights(q,false);JoinPieces(q,W,H);
        if(q.layers.size()!=(n?2u:1u)||!q.layers[0].thrown||!q.layers[0].light)throw std::runtime_error("the pieces of what is thrown");}
    for(const bool on:{true,false}){auto q=apart;q.layers.pop_back();auto &a=q.layers[0],&b=q.layers[1];   // what leaves a halo, its first piece in the halo's layer; a bolt of another colour over a glow
        a=box(4,2,10,12,0xfff0e0a0u,5);b=box(4,6,12,5,on?0xfff8f0b0u:0xff900000u,7);a.thrown=b.thrown=true;a.owner=b.owner=3;JoinPieces(q,W,H);
        if(q.layers.size()!=(on?1u:2u)||(on&&(q.layers[0].width!=12||q.layers[0].height!=12||q.layers[0].pixels[4*12]!=0xfff8f0b0u||q.layers[0].pixels[0]!=0xfff0e0a0u)))throw std::runtime_error("what leaves a halo");}
    for(uint64_t n=1;n<100000;++n)if(!(FighterSurface::Tag(n)>>12)||FighterSurface::Tag(n)&0xfff)throw std::runtime_error("an actor not told");
}
static void check_large(){
    using namespace mk5presentation;
    const unsigned W=24,H=16;
    FighterFrame frame;frame.serial=1;
    frame.underlay.assign(W*H,0x203040);frame.covered.assign(W*H,0);frame.opaque_order.assign(W*H,1);
    frame.layers={{4,3,6,5,true,std::vector<uint32_t>(30,0xff905010),2},{8,5,5,6,true,std::vector<uint32_t>(30,0xff1060c0),3}};
    frame.opaque_order[6*W+9]=3;   // scenery in front of both layers at one original pixel
    const auto art=[](const FighterLayer& layer,uint32_t pixel){
        auto large=std::make_shared<LargeFighter>();
        large->width=(layer.width+4)*8;large->height=(layer.height+4)*8;large->pixels.assign(size_t(large->width)*large->height,pixel);
        return large;
    };
    const auto compose=[&](const LargeFighters& large,std::vector<LargeTile>& tiles){
        const auto chosen=LargeLayers(frame.layers,large);
        std::vector<uint32_t> small;ComposeFighterFrame4x(frame,W,H,small,chosen);
        ComposeFighters8x(frame,W,H,large,chosen,tiles);
        return std::make_pair(chosen,small);
    };
    const auto without=[&](size_t layer){auto less=frame;less.layers.erase(less.layers.begin()+layer);return ComposeFighterFrame4x(less,W,H);};
    const auto plain=ComposeFighterFrame4x(frame,W,H);
    std::vector<LargeTile> tiles;
    const auto back=art(frame.layers[0],0xff905010),front=art(frame.layers[1],0x80103060);
    if(compose({nullptr,nullptr},tiles)!=std::make_pair(std::vector<uint8_t>{0,0},plain)||!tiles.empty())
        throw std::runtime_error("A frame without 8x versions is not the 4x frame");
    if(compose({back,nullptr},tiles)!=std::make_pair(std::vector<uint8_t>{0,0},plain)||!tiles.empty())
        throw std::runtime_error("An 8x layer went over a later 4x layer");
    auto wrong=art(frame.layers[1],0xffffffff);wrong=std::make_shared<LargeFighter>(LargeFighter{wrong->width,wrong->height-8,wrong->pixels});
    auto rough=frame.layers;rough[1].smooth=false;
    if(compose({nullptr,wrong},tiles).first[1]||LargeLayers(rough,{nullptr,front})[1])
        throw std::runtime_error("A version of another size or a layer that is not smooth was drawn at 8x");
    if(compose({nullptr,front},tiles)!=std::make_pair(std::vector<uint8_t>{0,1},without(1))||tiles.size()!=1||
       tiles[0].x!=48||tiles[0].y!=24||tiles[0].width!=72||tiles[0].height!=80||
       LargePixel(tiles,48,24)!=0x80103060||LargePixel(tiles,119,103)!=0x80103060||LargePixel(tiles,47,24)||
       LargePixel(tiles,9*8+3,6*8+5)||LargePixel(tiles,9*8-1,6*8)!=0x80103060)
        throw std::runtime_error("The 8x layer lost its place, its 4x twin stayed or the scenery in front was covered");
    // Both at 8x: where they overlap, the later one over the earlier one, in one tile over both rectangles (0 where none reaches).
    const uint32_t over=0x80103060+((0xff*127+127)/255<<24|(0x90*127+127)/255<<16|(0x50*127+127)/255<<8|(0x10*127+127)/255);
    if(compose({back,front},tiles)!=std::make_pair(std::vector<uint8_t>{1,1},std::vector<uint32_t>(size_t(W)*H*16,0x203040))||tiles.size()!=1||
       tiles[0].x!=16||tiles[0].y!=8||tiles[0].width!=104||tiles[0].height!=96||LargePixel(tiles,16,8)!=0xff905010||LargePixel(tiles,60,40)!=over||
       tiles[0].pixels[size_t(40-8)*tiles[0].width+60-16]!=over||LargePixel(tiles,20,100)||LargePixel(tiles,119,103)!=0x80103060)
        throw std::runtime_error("Two 8x layers lost their order");
    // A trail (MK1's Shadow Kick: up to 9 layers that overlap): every 8x pixel is the chosen layers that cover it, composed
    // in order behind the scenery in front, as one tile per layer gave; no two tiles meet.
    // The 8x picture the window keeps is this frame's tiles and nothing else, whatever the frames before left, sent or not.
    {std::vector<uint32_t> buffer(size_t(W)*H*64),texture=buffer;std::vector<LargeBox> shown,copies;size_t sent=0,whole=0;
     uint32_t seed=7;const auto next=[&]{seed=seed*1664525u+1013904223u;return seed>>8;};
     for(int trial=0;trial<40;++trial){
         FighterFrame f=frame;f.layers.clear();LargeFighters big;
         for(size_t i=0;i<f.opaque_order.size();++i)f.opaque_order[i]=next()%12;
         for(unsigned n=2+trial%8,i=0;i<n;++i){
             FighterLayer l{int(next()%28)-4,int(next()%20)-4,2+next()%7,2+next()%6,true,{},2+next()%10};l.pixels.assign(size_t(l.width)*l.height,0xff000000u);
             auto a=std::make_shared<LargeFighter>();a->width=(l.width+4)*8;a->height=(l.height+4)*8;a->pixels.resize(size_t(a->width)*a->height);
             for(auto& p:a->pixels){const uint32_t v=next(),al=v%3==0?0:v%3==1?255:v>>16&255;p=al<<24|((v&0xff)*al/255)<<16|((v>>4&0xff)*al/255)<<8|((v>>2&0xff)*al/255);}
             if(trial%2)for(size_t k=0;k<a->pixels.size();++k)if((k%a->width/48+k/a->width/48+i)%3)a->pixels[k]=0;   // shards: most of the tile is empty
             if(trial%3==0)for(size_t k=0;k<a->pixels.size();++k)if((k%a->width/8+k/a->width/8+i)%2)a->pixels[k]|=0xff000000u;   // whole pixels of a body
             f.layers.push_back(std::move(l));big.push_back(a);
         }
         const std::vector<uint8_t> all(f.layers.size(),1);ComposeFighters8x(f,W,H,big,all,tiles);
         for(size_t a=0;a<tiles.size();++a)for(size_t b=a+1;b<tiles.size();++b)
             if(tiles[a].x<tiles[b].x+int(tiles[b].width)&&tiles[b].x<tiles[a].x+int(tiles[a].width)&&tiles[a].y<tiles[b].y+int(tiles[b].height)&&tiles[b].y<tiles[a].y+int(tiles[a].height))
                 throw std::runtime_error("Two 8x tiles meet");
         for(int y=0;y<int(H)*8;++y)for(int x=0;x<int(W)*8;++x){
             uint32_t want=0;
             for(size_t j=0;j<f.layers.size();++j){
                 const auto& l=f.layers[j];const auto& a=*big[j];const int ax=x-(l.x-2)*8,ay=y-(l.y-2)*8;
                 if(ax<0||ay<0||ax>=int(a.width)||ay>=int(a.height))continue;
                 const uint32_t p=a.pixels[size_t(ay)*a.width+unsigned(ax)],al=p>>24;
                 if(!al||f.opaque_order[size_t(y/8)*W+unsigned(x/8)]>=l.order)continue;
                 if(al==255||!want){want=p;continue;}
                 uint32_t r=0;for(unsigned s=0;s<32;s+=8)r|=std::min(255u,((p>>s)&255)+(((want>>s)&255)*(255-al)+127)/255)<<s;
                 want=r;
             }
             if(LargePixel(tiles,x,y)!=want)throw std::runtime_error("An 8x trail's pixel is not its layers in order");
         }
         if(trial%10==9)tiles.clear();   // no fighter at 8x
         for(auto& t:tiles){DrawnBoxes(t);whole+=t.pixels.size();}
         WriteLarge(tiles,shown,copies,[&](int x,int y){return buffer.data()+size_t(y)*W*8+x;});
         for(const auto& b:shown)sent+=size_t(b.right-b.left)*size_t(b.bottom-b.top);
         if(trial%4==2)continue;   // a frame the window did not draw
         for(const auto& b:copies)for(int y=b.top;y<b.bottom;++y)for(int x=b.left;x<b.right;++x)texture[size_t(y)*W*8+unsigned(x)]=buffer[size_t(y)*W*8+unsigned(x)];
         copies.clear();
         for(int y=0;y<int(H)*8;++y)for(int x=0;x<int(W)*8;++x)
             if(texture[size_t(y)*W*8+unsigned(x)]!=LargePixel(tiles,x,y))throw std::runtime_error("The kept 8x picture is not the frame's tiles");
     }
     if(sent>=whole)throw std::runtime_error("The empty parts of an 8x tile were sent");}
    frame.layers[0].x=-2;frame.layers[0].y=0;
    compose({back,front},tiles);
    if(tiles[0].x||tiles[0].y||tiles[0].width!=48||tiles[0].height!=56)throw std::runtime_error("An 8x tile left the frame");
    auto moved=frame.layers[1];moved.x+=7;auto turned=moved;std::swap(turned.width,turned.height);
    if(LayerKey(moved)!=LayerKey(frame.layers[1])||LayerKey(turned)==LayerKey(moved))
        throw std::runtime_error("A layer's key follows its place or misses its size");
}

// What lies over a painted stage, made cell by cell in a tile kept between frames, is the whole 4x frame made at once.
static void painted_stage_test(){
    using namespace mk5presentation;constexpr unsigned W=70,H=50;uint32_t state=7;const auto next=[&]{state=state*1664525u+1013904223u;return state>>8;};
    LargeTile kept;std::vector<uint32_t> whole,texture(size_t(W)*H*16,0xdeadbeef),buffer=texture;std::vector<LargeBox> shown{{0,0,int(W)*4,int(H)*4}},copies;size_t sent=0;
    for(unsigned trial=0;trial<60;++trial){
        mk5stage::StagePass stage;stage.arena=1;stage.kinds.assign(size_t(W)*H,3);std::vector<uint32_t> colours(stage.kinds.size());for(auto& c:colours)c=next()|0xff000000u;
        for(unsigned n=next()%40;n;--n)stage.kinds[size_t(next()%(trial%3?9:H))*W+next()%W]|=mk5stage::kStageFront;
        FighterFrame f;f.opaque_order.assign(stage.kinds.size(),0);std::vector<uint8_t> large;
        for(unsigned n=next()%4;n;--n){FighterLayer l{int(next()%90)-10,int(next()%70)-10,2+next()%14,2+next()%14,next()%3!=0,{},2+next()%6};l.pixels.resize(size_t(l.width)*l.height);for(auto& q:l.pixels)q=next()%3?0xff000000u|next():0;f.layers.push_back(std::move(l));large.push_back(next()%4==0);}
        SceneBase4x(stage,colours,W,H,whole);ComposeFighters4x(whole,W,H,f.layers,f.opaque_order,large,true);
        SceneOver4x(stage,colours,W,H,&f,large,kept);
        if(kept.pixels!=whole)throw std::runtime_error("The 4x frame over a painted stage, cell by cell, is not the whole one");
        WriteLarge({kept},shown,copies,[&](int x,int y){return buffer.data()+size_t(y)*W*4+x;});
        for(const auto& b:copies){sent+=size_t(b.right-b.left)*size_t(b.bottom-b.top);for(int y=b.top;y<b.bottom;++y)std::copy_n(buffer.data()+size_t(y)*W*4+b.left,b.right-b.left,texture.data()+size_t(y)*W*4+b.left);}
        copies.clear();
        if(texture!=whole)throw std::runtime_error("The kept 4x picture over a painted stage is not the frame's");
    }
    if(sent>=60*texture.size())throw std::runtime_error("The empty parts over a painted stage were sent");
}

static void hidden_scenery_test(){
    constexpr unsigned W=5,H=4;mk5stage::StagePass stage;stage.kinds.assign(W*H,3);stage.kinds[4]|=mk5stage::kStageFront;stage.kinds[11]|=mk5stage::kStageFront;stage.kinds[12]|=mk5stage::kStageFront;
    std::vector<uint32_t> c(W*H,1);c[4]=7;c[11]=8;c[12]=9;mk5presentation::HideBeside(stage,c,W);
    if(c!=std::vector<uint32_t>{1,1,1,7,7, 1,8,9,1,7, 8,8,9,9,1, 1,8,9,1,1})throw std::runtime_error("The scenery hidden beside a pixel over the stage keeps its colour, or a row's end reached the next");
    stage.kinds.assign(6,3);stage.kinds[0]|=mk5stage::kStageFront;stage.kinds[4]|=mk5stage::kStageFront;c={7,1,1,1,8,1};mk5presentation::HideBeside(stage,c,3);
    if(c[1]!=7)throw std::runtime_error("Between two pixels over the stage, the hidden one took the colour below, not the one on its left");
}

// The refined picture lost a scar (all skin): it comes back, the skin round it stays, and white light on skin is no longer white.
void check_keep(){
    using namespace mk5presentation;
    constexpr uint32_t skin=0xffc69c7b,red=0xffb50000,white=0xffffffff,cloth=0xffb5b5b5;constexpr unsigned n=16,wide=(n+4)*8;
    std::vector<uint32_t> own(n*n,skin);own[0]=0;own[8*n+8]=red;
    LargeFighter art;art.width=art.height=wide;art.pixels.assign(size_t(wide)*wide,skin);
    KeepArcade(art,own,n,n);
    const auto green=[&](unsigned x,unsigned y){unsigned sum=0;for(unsigned v=0;v<8;++v)for(unsigned u=0;u<8;++u)sum+=art.pixels[size_t((y+2)*8+v)*wide+(x+2)*8+u]>>8&255;return sum/64;};
    if(green(8,8)>40||green(3,3)!=0x9c||(art.pixels[0]!=skin))throw std::runtime_error("a refined picture did not get the arcade's pixel back");
    auto lit=own;lit[4*n+4]=white;const auto warm=FighterTones(lit,n,n)[4*n+4];
    std::vector<uint32_t> shirt(n*n,cloth);shirt[0]=0;shirt[4*n+4]=white;
    if((warm&255)>240||(warm>>16&255)!=255||FighterTones(shirt,n,n)!=shirt)throw std::runtime_error("the whites among skin");
    // A false crease and a bright ridge can cancel in an 8x8 mean. Both must follow the flat original.
    std::vector<uint32_t> face(n*n,skin);face[0]=0;
    art.pixels.assign(size_t(wide)*wide,skin);
    const auto at=[](unsigned x,unsigned y){return size_t((y+2)*8+4)*wide+(x+2)*8+4;};
    art.pixels[at(8,8)]=0xff8e6443;art.pixels[at(8,8)+1]=0xfffed4b3;
    KeepArcade(art,face,n,n);
    for(unsigned j=0;j<2;++j)if(std::abs(int(art.pixels[at(8,8)+j]>>8&255)-156)>22)
        throw std::runtime_error("opposing subpixel errors survived on a flat cheek");
    face[8*n+8]=0xff000008;face[6*n+7]=face[6*n+8]=face[6*n+9]=white;
    FighterLayer pose{0,0,n,n,true,face};
    const auto four=ScaleFighter4x(pose);
    const auto red4=[&](unsigned y){return four[size_t((y+2)*4+2)*(wide/2)+10*4+2]>>16&255;};
    if(red4(8)<20||red4(8)>100||red4(6)>248||red4(6)<205||pose.pixels!=face)
        throw std::runtime_error("4x tone balance or source pixels changed");
    const auto live=StandIn(pose);
    if(!live)throw std::runtime_error("no live 8x cut-out");
    KeepArcade(art,face,n,n);
    for(const auto* picture: {live.get(),static_cast<const LargeFighter*>(&art)}){
        const auto dot=picture->pixels[at(8,8)],shine=picture->pixels[at(8,6)];
        if((dot>>16&255)<20||(dot>>16&255)>90||(shine>>16&255)>246||(shine>>16&255)<205)
            throw std::runtime_error("small features plugged or clipped at 8x");
    }
    auto flipped=face;Turn(flipped,n);
    auto expected=FighterTones(face,n,n);Turn(expected,n);
    if(FighterTones(flipped,n,n)!=expected)throw std::runtime_error("lighting changed with facing");
    // Two dark pixels under a highlight, a nose's shadow: a baked-in black oval with a white rim must not survive, the shadow must.
    face[7*n+8]=white;face[8*n+7]=face[8*n+8];
    pose.pixels=face;
    art.pixels.assign(size_t(wide)*wide,skin);
    for(unsigned y=0;y<8;++y)for(unsigned x=0;x<16;++x)
        art.pixels[(80+y)*wide+72+x]=(x==0||x==15||y==0||y==7)?white:0xff000008;
    KeepArcade(art,face,n,n);
    const auto instant=StandIn(pose);
    const auto small=ScaleFighter4x(pose);
    for(unsigned x=72;x<88;++x){
        const auto cached=art.pixels[84*wide+x]>>16&255;
        const auto fresh=instant->pixels[84*wide+x]>>16&255;
        const auto fallback=small[42*(wide/2)+x/2]>>16&255;
        const bool edge=x<76||x>=84;   // towards the skin beside it
        const auto wrong=[&](unsigned v){return v<20||v>(edge?205u:90u);};
        if(wrong(cached)||wrong(fresh)||wrong(fallback)||std::abs(int(cached)-int(fresh))>20)
            throw std::runtime_error("a nose's shadow was painted over, became a hole or retained a ring");
    }
    // A shirt's slanted edge on skin: the picture's smooth line stays, no stairs of the arcade's pixels.
    std::vector<uint32_t> strap(n*n,skin);strap[n-1]=0;
    for(unsigned y=0;y<n;++y)for(unsigned x=0;x<y;++x)strap[y*n+x]=0xff0046ff;
    for(unsigned y=0;y<wide;++y)for(unsigned x=0;x<wide;++x)art.pixels[size_t(y)*wide+x]=x<y?0xff0046ffu:skin;
    const auto smooth=art.pixels;KeepArcade(art,strap,n,n);
    float moved=0;for(unsigned y=56;y<104;++y)for(unsigned x=y-4;x<y+4;++x)moved+=std::abs(int(art.pixels[size_t(y)*wide+x]>>16&255)-int(smooth[size_t(y)*wide+x]>>16&255))/384.f;
    if(moved>50)throw std::runtime_error("stairs on a shirt's edge");
    // No skin, so their smooth slant stays too: a fan's slats, white, dark and the greys between them, red by a step; a fire; yellow cloth.
    for(const auto& bands:{std::array<uint32_t,3>{0xff100808u,0xff6b636bu,white},{0xffff6b00u,0xffffad4au,0xffffff94u},{0xffefb54au,0xff100808u,0xffffde5au}}){
        std::vector<uint32_t> slats(n*n);
        const auto band=[&](float d){return bands[d<2?0:d<3?1:2];};
        for(unsigned y=0;y<n;++y)for(unsigned x=0;x<n;++x)slats[y*n+x]=band(float((x+y)%5));
        slats[n-1]=0;
        for(unsigned y=0;y<wide;++y)for(unsigned x=0;x<wide;++x)art.pixels[size_t(y)*wide+x]=band(std::fmod((x+y)/8.f+.5f,5.f));
        const auto drawn=art.pixels;KeepArcade(art,slats,n,n);
        moved=0;for(unsigned y=56;y<104;++y)for(unsigned x=56;x<104;++x)for(int c=0;c<24;c+=8)moved+=std::abs(int(art.pixels[size_t(y)*wide+x]>>c&255)-int(drawn[size_t(y)*wide+x]>>c&255))/6912.f;
        if(moved>7.5f)throw std::runtime_error("what has no skin was taken for a face");
    }
    // One black column stopping at a cheek must taper into it, on either side of the screen.
    std::vector<uint32_t> side(n*n,skin);
    for(unsigned y=0;y<n;++y)side[y*n]=side[y*n+1]=0;
    for(unsigned y=0;y<8;++y)side[y*n+2]=0xff000008;
    side[8*n+2]=0xff737373;side[8*n+3]=white;
    side[5*n+6]=0xff000008;side[6*n+6]=0xff000008;
    const auto profile=FighterTones(side,n,n);
    if((profile[7*n+2]>>16&255)<145||(profile[8*n+2]>>16&255)<145||profile[4*n+2]!=side[4*n+2])
        throw std::runtime_error("abrupt dark edge between temple and cheek");
    auto reversed=profile;Turn(reversed,n);Turn(side,n);
    if(FighterTones(side,n,n)!=reversed)throw std::runtime_error("asymmetric cheek correction");
    for(bool right:{true,false}){
        const unsigned x=right?n-3:2;
        const auto rim=at(x,8)+(right?3:-4);
        pose.pixels=side;
        art.pixels.assign(size_t(wide)*wide,0);
        for(unsigned y=0;y<n;++y)for(unsigned u=0;u<n;++u)
            for(unsigned v=0;v<8;++v)for(unsigned k=0;k<8;++k)
                art.pixels[((y+2)*8+v)*wide+(u+2)*8+k]=side[y*n+u];
        art.pixels[rim]=0;
        KeepArcade(art,side,n,n);
        const auto direct=StandIn(pose);
        const auto fourSide=ScaleFighter4x(pose);
        if((art.pixels[rim]>>24)!=255||art.pixels[right?rim+1:rim-1]!=0||
           (art.pixels[at(x,7)]>>16&255)<130||(direct->pixels[at(x,7)]>>16&255)<130||
           (fourSide[38*(wide/2)+(x+2)*4+2]>>16&255)<130)
            throw std::runtime_error("notch in a straight edge or extension beyond the cut-out");
        Turn(side,n);
    }
    LargeFighter short_art{wide,wide,{skin}};
    KeepArcade(short_art,face,n,n);
    if(short_art.pixels.size()!=1||short_art.pixels.front()!=skin)throw std::runtime_error("truncated 8x image accepted");
    const auto before=art.pixels;own[0]=skin;KeepArcade(art,own,n,n);if(art.pixels!=before)throw std::runtime_error("a portrait was touched");
}

int main(int argc,char**){
    {   // a pose of MK2's select screen past the picture's sides, 67 columns each: each texel stays on its own side
        using namespace mk5presentation;using S=FighterSurface;S wide(1024);auto left=wide.Draw(1);wide.Write(left,512-67,5,0,S::kLeft);wide.Write(left,512-60,5,0,S::kLeft);
        auto right=wide.Draw(2);wide.Write(right,400,6,0,S::kRight);wide.Write(right,466,6,0,S::kRight);
        FighterCapture c;c.Begin(400,1);const std::vector<uint32_t> line(400);FighterFrame f;
        c.Line(wide,0,0,0,line.data(),nullptr,[](uint16_t pen){return uint32_t(pen);},true,56);c.Complete(1,f);
        if(f.layers.size()!=2||f.layers[0].x!=-67||f.layers[0].width!=8||f.layers[1].x!=400||f.layers[1].width!=67)
            throw std::runtime_error("A pose past the picture's side came out on the other");
    }
    {   // a body over the picture's side: whole for the wide frame, the same pose at every step, and shown there but where something stands over it; cut where nothing past the side is kept
        using namespace mk5presentation;using S=FighterSurface;const std::vector<uint32_t> line(400*4);
        const auto need=[](bool good,const char* what){if(!good)throw std::runtime_error(what);};
        const auto capture=[&](int from,int reach,int to){   // 20 columns by 2 lines, drawn up to column `to`; lines 1 and 2 of 4
            S wide(512*4);auto body=wide.Draw(1);for(int y=1;y<3;++y)for(int x=from;x<std::min(from+20,to);++x)wide.Write(body,size_t(y)*512+unsigned(x&511),uint16_t(100+x-from));
            FighterCapture c;c.Begin(400,4);FighterFrame f;for(unsigned y=0;y<4;++y)c.Line(wide,y,y*512,0,line.data()+y*400,nullptr,[](uint16_t pen){return uint32_t(pen);},true,reach);
            c.Complete(1,f);return f;};
        const auto inside=capture(200,fighter_reach,512),over=capture(390,fighter_reach,512),more=capture(395,fighter_reach,512),before=capture(-9,fighter_reach,512);
        for(const auto* f:{&inside,&over,&more,&before})need(f->layers.size()==1&&!f->layers[0].cut&&f->layers[0].width==20&&LayerKey(f->layers[0])==LayerKey(inside.layers[0]),"a body over the side is another pose");
        need(over.layers[0].x==390&&before.layers[0].x==-9,"a body over the side is out of its place");
        for(const auto& f:{capture(390,fighter_margin,512),capture(-9,fighter_margin,512),capture(390,fighter_reach,400),capture(445,fighter_reach,512)})need(f.layers.size()==1&&f.layers[0].cut,"a body cut at a side passed for whole");
        FighterFrame f=over;f.layers[0].x+=67;const size_t n=534*4;f.covered.assign(n,0);f.opaque_order.assign(n,UINT64_MAX);
        std::vector<int16_t> source(n,-1);std::vector<uint32_t> shown(n,7);
        for(unsigned y=0;y<4;++y)for(int x=0;x<400;++x){source[y*534+67+unsigned(x)]=int16_t(x);f.opaque_order[y*534+67+unsigned(x)]=0;}
        for(int y=1;y<3;++y)for(int x=467;x<477;++x)shown[size_t(y)*534+unsigned(x)]=0xff000000u|unsigned(100+x-457);
        shown[534+470]=9;   // something of the game's over the body
        ShowBeyond(f,source.data(),shown.data(),67,400,534,4);
        const auto at=[&](unsigned y,unsigned x){return f.opaque_order[y*534+x];};
        need(!at(1,467)&&!at(2,476)&&f.covered[534+467]&&at(1,470)==UINT64_MAX&&!f.covered[534+470],"past the side: the body, less what stands over it");
        need(!at(0,470)&&!at(1,478)&&at(1,479)==UINT64_MAX&&!f.covered[534+478],"and its smooth outline");
    }
    painted_stage_test();hidden_scenery_test();
    try{
        check_outline();check_lights();check_pieces();
        using namespace mk5presentation;
        const auto first=pose(0,1,7,5,3),second=pose(4,2,4,6,11);
        const auto first_scaled=ScaleFighter4x(first),second_scaled=ScaleFighter4x(second);
        check(0x39b769b452b1a0dfull,first_scaled);
        check(0x00d20a4dd881091aull,second_scaled);
        auto flipped=first;
        for(unsigned y=0;y<first.height;++y)
            std::reverse(flipped.pixels.begin()+y*first.width,flipped.pixels.begin()+(y+1)*first.width);
        auto flipped_scaled=ScaleFighter4x(flipped);
        const unsigned stride=(first.width+4)*4;
        for(unsigned y=0;y<(first.height+4)*4;++y){
            const auto row=y*stride;
            for(unsigned x=0;x<stride;++x)
                if(flipped_scaled[row+x]!=first_scaled[row+stride-x-1])
                    throw std::runtime_error("Fighter horizontal flip changes the filter");
        }
        std::vector<uint32_t> composed;
        for(unsigned y=0;y<32;++y)
            for(unsigned x=0;x<40;++x)
                composed.push_back(x<20?0xffe7ded3:0xff17263d);
        const FighterLayer between{3,3,1,3,false,{0xff11f129,0xff11f129,0xff11f129}};
        const FighterLayer front{8,5,1,1,false,{0xfffd0881}};
        ComposeFighters4x(composed,10,8,{first,between,second,front});
        check(0xdfd0b849637f1b32ull,composed);
        check_capture();
        check_large();check_keep();
        if(argc>1){
            std::cout<<std::hex;
            for(const auto* pixels:{&first_scaled,&second_scaled,&std::as_const(composed)}){
                for(auto pixel:*pixels)std::cout<<pixel<<' ';
                std::cout<<'\n';
            }
        }else std::cout<<"PASS bicubic RGBA, flip, transparent margin, draw order and 8x layers\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}
