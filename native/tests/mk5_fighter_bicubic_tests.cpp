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

int main(int argc,char**){
    painted_stage_test();
    try{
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
        check_large();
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
