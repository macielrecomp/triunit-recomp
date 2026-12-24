#include "mk5_scanout.hpp"
#include "mk5_live_video.hpp"
#include "mk5_stage_bicubic.hpp"
#include "mk5_widescreen.hpp"
#include "mk5_file.hpp"
#include <cstdlib>
#include <stdexcept>
namespace {
// Each 5-bit channel v as (v<<3)|(v>>2). Asked several times per shown pixel: a table of the 32768 colours.
constexpr std::array<uint32_t,32768> kRgb555=[]{
    std::array<uint32_t,32768> table{};
    for(unsigned color=0;color<32768;++color){
        const auto expand=[](unsigned v){return (v<<3)|(v>>2);};
        table[color]=(expand((color>>10)&31)<<16)|(expand((color>>5)&31)<<8)|expand(color&31);
    }
    return table;
}();
inline uint32_t expand_rgb(uint16_t color){return kRgb555[color&0x7fff];}
}
Mk5Scanout::Mk5Scanout(Mk5IrqController& controller,const Mk5MemoryBuffers& buffers,const Mk5LiveVideo* video)
    :irq(controller),memory(buffers),presentation(video){
    const auto& io=irq.io();
    if(io[1]>=io[2] || io[5]>=io[6] || io[2]>io[3]+1 || (io[8]&0x6000)!=0x6000 || memory.vram.size()!=524288 || memory.palette.size()!=32768)throw std::runtime_error("MK5 unsupported scanout geometry");
    width_=2u*(io[2]-io[1]);height_=io[6]-io[5];work.resize(width_*height_);
    if(presentation && presentation->BackdropEnabled())backdrop_work.resize(work.size());
    irq.SetScanlineObserver([this](const auto& edge,const auto& regs){line(edge,regs);});
    if(const char* mask=std::getenv("MK1_DARK_STAGES");mask && presentation)stages=uint32_t(std::strtoul(mask,nullptr,10));
}
// The frame's stage look (Remastered): the slots' ROM palettes as the RAM holds them now, and the sky's fade against its
// brightest since the arena came.
void Mk5Scanout::ReadLook(){
    look_read=true;
    using namespace mk5widescreen;
    const unsigned mode=memory.ram[(kMode-0x01000000u)/16];   // the HUD only in a fight's modes; a chosen screen's text off one
    const auto pointer=[&](unsigned s){
        if(s>=kPaletteSlots || !PaletteUsed(memory.ram,kPaletteTable+s*kPaletteEntry))return 0u;
        const size_t at=(kPaletteTable+s*kPaletteEntry-0x01000000u)/16;return uint32_t(memory.ram[at])|uint32_t(memory.ram[at+1])<<16;};
    const auto rom=[&](uint32_t bit){return presentation->RomWord(bit);};const auto ram=[&](unsigned pen){return memory.palette[pen];};
    if(presentation){
        if(!mk5stage::gpu_slow.load(std::memory_order_relaxed)&&(mk5stage::gpu_stages.load(std::memory_order_relaxed)>>(mk5select::kArena-1)&1))
            select.Read(mode,[&](uint32_t at){return memory.ram[(at-0x01000000u)/16];},pointer,rom,ram,[&](size_t at){return presentation->GraphicsByte(at);});
        else select={};
        select_leaving=mode==mk5select::kLeaving;
    }
    const mk5look::Frame last=look;const auto last_hud=hud;const auto last_emit=emit;const mk5art::Frame last_art=art;look={};hud={};art={};
    emit=mk5look23::Emissive(mk5look23::kEmitKeys1,mk5look23::kEmitRules1,mk5look23::kProjectiles1,pointer);
    if(!presentation)return;
    if(Shifting(mode)||(mode<16&&(kAfterModes>>mode&1)))hud=mk5look23::ReadHud(mk5look23::kHud1,mk5look23::kHudBand1,1,pointer,rom,ram);
    else if(const auto* k=mk5look23::Screen(mk5look23::kScreens1,mode,pointer)){hud=mk5look23::ReadHud(k->rules,k->count,256,1,pointer,rom,ram,mk5look23::kScreenFade);hud.low=k->low;}
    look=mk5look::Read([&](unsigned s){return s<kPaletteSlots && PaletteUsed(memory.ram,kPaletteTable+s*kPaletteEntry)?presentation->WidePalette(s):0u;},
                       [&](uint32_t bit){return presentation->RomWord(bit);},[&](unsigned pen){return memory.palette[pen];},height_);
    const uint16_t sky=memory.palette[0x003f];
    if(uint8_t(look.arena)!=look_arena || mk5look::Sum(sky)>mk5look::Sum(look_sky)){look_arena=uint8_t(look.arena);look_sky=sky;}
    look.Sky(sky,look_sky);look.night=expand_rgb(sky);
    const auto stage=stages?mk5art::Stage(look.arena,pointer):mk5look::Arena::none;look.art=stage!=mk5look::Arena::none && (stages>>(unsigned(stage)-1)&1);
    art=look.art?mk5art::Read(stage,pointer,rom,ram,int(int16_t(memory.ram[(kCameraX-0x01000000u)/16])),uint32_t(frames_),look.sky,int(int16_t(memory.ram[(stage==mk5look::Arena::lair?0x4f820u:0x4f7c0u)/16]))):mk5art::Frame{};
    if(art.gpu)emit.scene={};   // the window's scene says itself where it is lit
    if(art && (art.gpu || mk5art::FromArcade(stage)))look={};   // that art takes the arcade's colours
    // The game gives a stage's palettes back one frame before its picture leaves the screen (a round's or a fight's end): that
    // frame keeps the look of the one before, or the stage flashes in the arcade's colours.
    const auto staged=[](const mk5look::Frame& l,const mk5art::Frame& a){return l.arena!=mk5look::Arena::none||bool(a);};
    look_kept=!look_kept&&staged(last,last_art)&&!staged(look,art);
    if(look_kept){look=last;hud=last_hud;emit=last_emit;art=last_art;}
    // A round's or a fight's start (the game's modes 5 and 6): it lets go of the fight's palettes at once (2 of 9 on the Pit, 5 to 12 of 15 to 18 elsewhere) and builds the scenery
    // anew over the next frames. A frame that does not follow the last one (a loaded state) tells nothing, and what was marked before it
    // no longer holds (its number may come round again); run-ahead goes back a frame or two.
    if(frames_>slots_at+1||frames_+2<slots_at)rebuild={};
    unsigned gone=0,had=0;
    for(unsigned s=0;s<kPaletteSlots;++s){const uint32_t p=pointer(s);had+=slots[s]!=0;gone+=slots[s]&&slots[s]!=p;slots[s]=p;}
    const bool painted=stages&&(mk5stage::gpu_stages.load(std::memory_order_relaxed)&0x3f)&&!mk5stage::gpu_slow.load(std::memory_order_relaxed);
    if(frames_==slots_at+1&&gone>1&&gone*5>had&&(mode==5||mode==6)&&painted)rebuild.from=frames_;
    slots_at=frames_;
    art.rebuilt=rebuild.Age(frames_);
    if(!(look==last)){look_memo.Begin();booked_memo.Begin();}   // the memos stand while the frame's look does (Frame::Pen is pure in it)
}
void Mk5Scanout::ShowSelect(mk5stage::StagePass& stage,const std::vector<uint32_t>& shown,unsigned width)const{
    mk5select::See(select_done,shown.data(),width,height_,select_leaving);
    stage.arena=mk5select::kArena;stage.tick=uint32_t(frames_);stage.select=select_done;stage.colours=shown;stage.kinds.assign(shown.size(),0);
}
void Mk5Scanout::line(const Mk5ScanlineEvent& edge,const std::array<uint16_t,32>& io){
    if(2u*(io[2]-io[1])!=width_ || unsigned(io[6]-io[5])!=height_)throw std::runtime_error("MK5 live scanout geometry changed");
    if(edge.vcount==io[6]){
        if(collecting && rows_==height_){
            for(auto pixel:blood_cover)work[pixel]=blood_shade.Apply(work[pixel]);
            frame_shade=blood_shade;
            // The finished buffers change places with the last frame's, which the next frame overwrites whole before it
            // reads them (every line writes every pixel; the wide ones are assigned at its first line).
            complete.swap(work);work.resize(complete.size());   // the first frame's: no last frame yet
            if(emissive_seen)emissive_complete.swap(emissive_work);else emissive_complete.clear();
            ++frames_;last_frame_quanta_=edge.at_quanta;
            if(presentation && presentation->FighterVideo().enabled()){
                fighter_work.Complete(frames_,fighter_complete);
                if(fighter_complete.serial)for(auto pixel:fighter_blood)
                    if(fighter_complete.covered[pixel])fighter_complete.underlay[pixel]=blood_shade.Apply(fighter_complete.underlay[pixel]);
                // The persistent blood pass can cover actor texels retained on the page.
                if(fighter_complete.serial && !art.gpu)for(auto pixel:blood_cover){
                    fighter_complete.opaque_order[pixel]=UINT64_MAX;
                    fighter_complete.covered[pixel]=0;
                    fighter_complete.underlay[pixel]=complete[pixel];
                    if(!fighter_complete.backdrop.empty())fighter_complete.backdrop[pixel]=backdrop_work[pixel];
                }
            }
            if(scenery_visible){backdrop_complete.swap(backdrop_work);backdrop_work.resize(complete.size());}   // non-empty: the backdrop is on
            else backdrop_complete.clear();
            gore_done=gore;monks_done=monks.At();
            rebuild.Frame(frames_-1,art.arena,art.gpu?art_work.data():nullptr,art_work.size());
            if(art && art_work.size()==complete.size()){art_complete.swap(art_work);art_done=art;
                if(!wide_present){   // 4:3: the looks by place over the arcade frame itself (in widescreen, ComposeWide's)
                    const bool covered=fighter_complete.serial!=0;
                    mk5art::Apply(art_done,{complete.data(),backdrop_complete.empty()?nullptr:backdrop_complete.data(),covered?fighter_complete.underlay.data():nullptr,
                        covered && !fighter_complete.backdrop.empty()?fighter_complete.backdrop.data():nullptr,art_complete.data(),width_,height_,art_done.cam+int(kWideWidth-width_)/2,covered?fighter_complete.covered.data():nullptr},art_cache);
                    Bleed(0);fighter_complete.dressing=art_cache.dressing;}
            }else{art_complete.clear();art_done={};fighter_complete.dressing={};}
            if(!select.now)select_done={};
            else{const auto cell=select_done.cell;select_done=select.now;select_done.cell=cell;if(!wide_present)ShowSelect(fighter_complete.dressing.stage,complete,width_);}
            if(wide_video){
                if(wide_soft_work&&wide_work.size()==size_t(kWideWidth)*height_){   // a menu's soft sides (mk5wide::SoftMargins)
                    mk5wide::SoftMargins(wide_work.data(),height_,true,[&](size_t i){if(wide_present){wide_source_work[i]=kRaw;wide_blood_work[i]=0;}
                        if(!wide_emit_work.empty())wide_emit_work[i]=0;
                        if(draw_sampler.valid)draw_sampler.Generated(i);});
                }
                if(draw_sampler.valid){wide_video->WideFades(draw_sampler.work.fade);wide_video->WideExact(draw_sampler.work);}
                if(draw_sampler.valid && !draw_sampler.work.stain.empty()){   // F4: the stains' pictures, their place among the draws, a fade
                    draw_sampler.work.stains=wide_video->StainPictures();draw_sampler.work.stain_order=wide_video->BloodOrder();draw_sampler.work.stain_shade=blood_shade.Factor();}
                draw_sampler.Complete(wide_video->WideLayer().book,frames_,draw_frame_,wide_video->WideContexts(),wide_video->WideFight());   // serial 0 when the frame has no record (begun before a load)
                wide_complete.swap(wide_work);wide_centre_=wide_centre_work;wide_audit_=wide_audit_work;wide_shift_=wide_shift_work;wide_whole_=wide_whole_work;wide_soft_=wide_soft_work;
                if(wide_present){wide_source.swap(wide_source_work);wide_blood.swap(wide_blood_work);wide_look.swap(wide_look_work);wide_emit.swap(wide_emit_work);wide_art.swap(wide_art_work);wide_stale=true;}
            }
        }
        collecting=false;return;
    }
    if(edge.vcount==io[5]){
        collecting=true;rows_=0;scenery_visible=false;blood_cover.clear();fighter_blood.clear();blood_shade={};wide_centre_work=0;look_read=false;emissive_seen=false;
        if(presentation && presentation->FighterVideo().enabled())fighter_work.Begin(width_,height_);
    }
    if(!collecting || edge.vcount<io[5] || edge.vcount>=io[6])return;
    uint16_t dpy=edge.dpyadr;if(!(io[8]&0x400))dpy^=0xfffc;
    unsigned row=((unsigned(dpy>>4)<<9)&0x3fe00),col=((((dpy&0x7c)<<4)|(io[27]&0x3fff))<<1);
    const bool enabled=(io[8]&0x8000)!=0;
    if(!look_read){
        ReadLook();
        if(presentation && !look_kept){gore=presentation->Pools((row>>17)&1);for(auto& g:gore){g.x=int16_t(g.x-int(col&511));g.y=int16_t(g.y-int(row>>9&255));}   // in the arcade's frame
            monks.See(presentation->Monks((row>>17)&1));}
    }
    const bool hud_line=hud&&hud.Line(row>>9);
    const auto shown=[&](uint16_t pen){const uint32_t rgb=expand_rgb(memory.palette[pen&0x7fff]);return look?look_memo.Pen(look,pen&0x7fff,rgb,rows_):rgb;};
    // The looks by place (mk5_look.hpp): this page line's boxes; a pixel at a VRAM index and screen column. A neighbour
    // under a moon is a pixel of the screen (none off its columns). placed is inlined by force: with Place in it the
    // compiler left it out of line, a call for every pixel of every screen (+0.6 ms a frame; wide_line's moon_place too).
    if(look)look.Near(presentation->look_boxes[(row>>17)&1],row>>9,col,look_near);else look_near.clear();
    look.Light(look_lit,look_near,row>>9,rows_);
    const bool moonlit=look.Moonlit();const std::pair<int,int> reach=look.Reach(look_near);
    const auto pen_at=[&](unsigned at,unsigned on){return moonlit && ((at-col)&511)>=width_?uint16_t(0):uint16_t(memory.vram[(size_t(on&511)<<9)|(at&511)]);};
    const auto placed=[&](uint16_t pen,size_t index,int x)__attribute__((always_inline)){const uint32_t rgb=shown(pen);
        return x<reach.first||x>=reach.second?rgb:look.Place(pen&0x7fff,rgb,unsigned(index&511),unsigned(index>>9),x,rows_,look_near,look_lit,pen_at,
            [&]{const bool in=unsigned(x-2)<width_-4 && (index&511)-2<508 && (index>>9)-2<508;return std::pair<const uint16_t*,int>(in?memory.vram.data()+index:nullptr,512);});};
    if((emit||hud)&&!emissive_seen){emissive_work.assign(work.size(),0);emissive_seen=true;}
    if(art)art_work.resize(work.size());else art_work.clear();   // every pixel of every line written below
    const bool marks=emit||hud_line;   // off it every byte stays the 0 the frame starts with
    for(unsigned x=0;x<width_;++x){
        const auto index=row+((col+x)&511);
        const auto pixel=rows_*width_+x;
        auto blood=presentation && enabled?presentation->BloodPixel(index):0;
        if(blood && art.gpu && presentation->BeforeStain(index))blood=0;   // the GPU's stage lays the stain on its floor: the letters stand before it
        const uint16_t pen=uint16_t(memory.vram.at(index));
        const uint32_t pen_rgb=enabled?placed(pen,index,int(x)):0;   // also the backdrop's, when it holds the same pen
        work.at(pixel)=blood?blood:pen_rgb;
        if(marks){   // an emissive pen shown (not under the blood); the HUD's kind and fade above it
            emissive_work[pixel]=enabled && !blood?uint8_t((emit&&emit.Of(pen)==mk5look23::kEmit)|(hud_line?hud.Of(pen):0)):0;
        }
        if(blood){
            blood_cover.push_back(pixel);
            blood_shade.Cover(presentation->BloodPen(index),presentation->BloodFloor(index),memory.palette.data());
        }
        if(!backdrop_work.empty()){
            const uint16_t backdrop=enabled?presentation->BackdropPixel(index):0;
            const bool scenery=(backdrop&Mk5LiveVideo::backdrop_owner) && !blood;
            const uint16_t under=uint16_t(backdrop&~Mk5LiveVideo::backdrop_owner);
            backdrop_work[pixel]=!enabled?0:under==pen?pen_rgb:placed(under,index,int(x));
            if(scenery)backdrop_work[pixel]|=mk5stage::scenery;
            scenery_visible|=scenery;
        }
    }
    // The looks by place's kinds, in a loop of their own: in the one above they cost every arena's scanout ~0.35 ms a frame.
    if(art)for(unsigned x=0;x<width_;++x){
        const auto index=row+((col+x)&511);
        const bool blood=!art.gpu && presentation && enabled && presentation->BloodPixel(index);   // the GPU's stage paints it on its floor (Bleed)
        const bool star=art.gpu && enabled && presentation && presentation->Star(index);           // and a splash's flat picture: the floor is shown there
        uint8_t shown_kind=enabled && !blood?art.Of(star?uint16_t(presentation->BackdropPixel(index)&0x7fff):uint16_t(memory.vram[index])):0;
        if(art.gpu && enabled && !shown_kind && presentation && presentation->BloodPixel(index) && !presentation->BeforeStain(index))shown_kind=art.Of(presentation->BackdropPixel(index)&0x7fff);   // a stain over a shadow lies on the floor too
        uint8_t under_kind=shown_kind;
        if(!backdrop_work.empty()){const uint16_t b=enabled?presentation->BackdropPixel(index):0;under_kind=(star||(b&Mk5LiveVideo::backdrop_owner)) && !blood?art.Of(b&0x7fff):0;
            if(art.gpu && !wide_present && enabled && presentation && presentation->Shaded(index)){   // no draw record in 4:3 (mk5stagegpu::TakeShadows)
                under_kind=art.Of(b&0x7fff);shown_kind=mk5art::kAir;}}
        art_work[rows_*width_+x]=uint8_t(shown_kind|under_kind<<4);
    }
    if(presentation && presentation->FighterVideo().enabled()){
        const auto start=rows_*width_;
        fighter_work.Line(presentation->FighterVideo(),rows_,row,col,work.data()+start,
                          backdrop_work.empty()?nullptr:backdrop_work.data()+start,
                          shown,enabled);
        // The wide frame shows the arcade's scenery under a fighter (ComposeWide): with its window moved, a moon's sky
        // there is lit by the column it shows at.
        const int moved=moonlit && wide_video && wide_present && wide_video->WideLayer().Enabled()?wide_video->WideLayer().page_shift[(row>>17)&1]:0;
        if(!look_near.empty() && enabled)fighter_work.Covered(rows_,[&](unsigned x,uint32_t& under,uint32_t& behind){   // the scenery under a fighter
            if(!(behind&mk5stage::scenery))return;
            const size_t index=row+((col+x)&511);
            const uint16_t pen=presentation->BackdropPixel(index)&0x7fff;
            under=placed(pen,index,int(x)-(look.Of(pen)==mk5look::kSky?moved:0))&0xffffff;behind=under|mk5stage::scenery;});
        for(unsigned x=0;x<width_;++x)
            if(presentation->FighterVideo().Blood(row+((col+x)&511)))fighter_blood.push_back(rows_*width_+x);
    }
    if(wide_video)wide_line(row,col,enabled);
    ++rows_;
}
void Mk5Scanout::wide_line(unsigned row,unsigned col,bool enabled){
    const auto& layer=wide_video->WideLayer();const unsigned margin=(kWideWidth-width_)/2;const size_t n=size_t(kWideWidth)*height_;
    if(!rows_){
        wide_work.assign(n,0);
        if(wide_present){wide_source_work.assign(n,kBlank);wide_blood_work.assign(n,0);wide_look_work.assign(n,0);}
        if(wide_present&&emit)wide_emit_work.assign(n,0);else wide_emit_work.clear();
        if(wide_present&&art)wide_art_work.assign(n,0);else wide_art_work.clear();
        wide_audit_work={};wide_shift_work=layer.Enabled()?layer.page_shift[(row>>17)&1]:0;wide_whole_work=layer.Enabled()&&layer.page_whole[(row>>17)&1];
        wide_soft_work=layer.Enabled()&&layer.page_soft[(row>>17)&1];wide_dim_work=wide_video->WideDim();
        if(layer.book.On())draw_sampler.Begin(layer.book,n,height_);else draw_sampler.valid=false;
    }
    if(draw_sampler.valid)draw_sampler.Row(layer.book,rows_,uint16_t(row>>9));
    const int shift=wide_shift_work;
    const size_t base=size_t(row>>9)*mk5wide::kLayerWidth;   // the layer's line (mk5_wide.hpp)
    // The record's stain test, per pixel, only on a line that holds a stain (most hold none).
    const bool stained=draw_sampler.valid && ((presentation && presentation->BloodRow(row)) || (layer.Enabled() && wide_video->WideBloodRow(base)));
    // The chains only the layer has (Mk5LiveVideo::look_wide_boxes), by layer column. shortcut: Box wraps columns at 512, so
    // a chain box at layer columns 0..23 also reaches 512..533; two chains are never that far apart in the lair.
    if(look && presentation && layer.Enabled())look.Near(presentation->look_wide_boxes[(row>>17)&1],row>>9,0,wide_near);else wide_near.clear();
    const auto layer_pen=[&](unsigned at,unsigned on){return at<kWideWidth && on<512 && layer.Enabled()?uint16_t(layer.pens[size_t(on)*kWideWidth+at]):uint16_t(0);};
    const bool moonlit=look.Moonlit();const std::pair<int,int> reach=look.Reach(look_near);
    for(unsigned dest_x=0;dest_x<kWideWidth;++dest_x){
        const auto index=row+((col+dest_x-margin)&511);
        const size_t dest=size_t(rows_)*kWideWidth+dest_x,at=base+dest_x;
        const uint16_t pen=layer.Enabled()?layer.pens[at]:memory.vram[index];
        const bool shown=!layer.Enabled() || layer.Shown(at);
        // The pixel's arcade column: the HUD's (screen space) or, with a window offset, the world's.
        const int hud=int(dest_x)-int(margin),world=hud+shift;
        const bool fixed=!shift || (layer.fixed[at]&mk5wide::Layer<uint8_t>::kFixed);
        const int column=fixed?hud:world;const bool arcade=column>=0 && column<int(width_);
        const bool same=arcade && pen==memory.vram[row+((col+unsigned(column))&511)];
        wide_centre_work+=arcade && !same;   // the arcade's columns against the arcade
        if(arcade && !same && layer.debug && layer.origin[at].kind==mk5wide::Kind::shadow && layer.origin[at].Covers(int(dest_x)) &&
           layer.written[at]>layer.page_start[(row>>17)&1])++wide_audit_work.filled;
        wide_work[dest]=enabled?expand_rgb(pen&0x8000?layer.Colour(at,pen,memory.palette.data(),wide_dim_work):memory.palette.at(pen&0x7fff)):0;   // Layer::Book
        if(enabled && !shown)wide_work[dest]=layer.debug && !layer.written[at]?mk5wide::kSentinel:mk5wide::kMasked;
        if(draw_sampler.valid)draw_sampler.Pixel(layer.book,dest,at,pen,enabled && shown);
        // A floor stain shown there (the presenter's, over the draw the record names) is no draw's: no 8x block covers it.
        if(stained && enabled && shown && (same?presentation && presentation->BloodPixel(row+((col+unsigned(column))&511)):layer.Enabled() && wide_video->WideBloodPixel(at))){
            if(!art.gpu)draw_sampler.Generated(dest);   // the GPU's stage has none over it: the record goes on naming the draw (a shadow)
            // F4: where the stain's picture stands (mk5presentation::PlaceStains)
            if(const uint32_t tag=same?presentation->BloodTag(row+((col+unsigned(column))&511)):at<layer.blood_tag.size()?layer.blood_tag[at]:0u){
                auto& s=draw_sampler.work.stain;if(s.empty())s.assign(draw_sampler.work.writer.size(),0u);s[dest]=tag;}
        }
        if(!wide_present)continue;
        const int16_t source=!enabled?kBlank:same && shown?int16_t(column):kRaw;
        wide_source_work[dest]=source;
        wide_blood_work[dest]=source==kRaw && shown && layer.Enabled()?wide_video->WideBloodPixel(at):0;
        if(!wide_emit_work.empty())wide_emit_work[dest]=enabled && shown && !wide_blood_work[dest] && emit.Of(pen)==mk5look23::kEmit;   // the margins' emissives
        // The moon stays on the screen (a fixed draw) while the window moves the world, and its light reaches the margins:
        // under it a pixel's look by place is measured from the column it shows at, its neighbours the wide frame's (the
        // layer's); with the window moved that holds for the arcade's columns too (the arcade frame keeps its own).
        const size_t place=row+((col+unsigned(column))&511);
        const auto pen_at=[&](unsigned at,unsigned on){return uint16_t(memory.vram[(size_t(on)<<9)|at]);};
        const bool reached=hud>=reach.first && hud<reach.second;   // by the line's looks by place
        const auto moon_place=[&](uint32_t rgb)__attribute__((always_inline)){return reached?look.Place(pen,rgb,dest_x,row>>9,hud,rows_,look_near,look_lit,layer_pen,
            [&]{const bool in=layer.Enabled() && dest_x-2<kWideWidth-4 && (row>>9)-2<508;return std::pair<const uint16_t*,int>(in?layer.pens.data()+at:nullptr,int(kWideWidth));}):rgb;};
        if(look && source==kRaw && shown && !(pen&0x8000)){   // the look of a pen only the layer shows (by place only where the boxes reach: VRAM's)
            uint32_t rgb=look_memo.Pen(look,pen,wide_work[dest],rows_);
            const uint32_t pen_look=rgb;
            if(reached && (arcade || moonlit))rgb=moonlit?moon_place(rgb):look.Place(pen,rgb,unsigned(place&511),unsigned(place>>9),hud,rows_,look_near,look_lit,pen_at,mk5look::AtEdge);
            if(rgb==pen_look && !wide_near.empty())rgb=look.Place(pen,rgb,dest_x,row>>9,hud,rows_,wide_near,look_lit,layer_pen,mk5look::AtEdge);
            if(rgb!=wide_work[dest])wide_look_work[dest]=0x80000000u|rgb;
        }else if(look && source==kRaw && shown){   // a pen the layer booked: its class by the palette booked, its fade the layer's dim
            const uint32_t rgb=booked_memo.Pen(look,pen,layer.booked_pointer[pen>>8&0x7f],wide_dim_work,wide_work[dest],rows_);
            if(rgb!=wide_work[dest])wide_look_work[dest]=0x80000000u|rgb;
        }else if(moonlit && shift && source>=0 && !look_near.empty() && (look.Of(pen)==mk5look::kCloud || (!fixed && look.Of(pen)==mk5look::kSky)) &&
                 !(presentation && presentation->BloodPixel(place)))
            wide_look_work[dest]=0x80000000u|moon_place(look_memo.Pen(look,pen,wide_work[dest],rows_));
    }
    if(!wide_art_work.empty() && enabled)for(unsigned dest_x=0;dest_x<kWideWidth;++dest_x){   // the margins' kinds: the pixel is its own scenery (apart, as in line())
        const size_t dest=size_t(rows_)*kWideWidth+dest_x,at=base+dest_x;
        if(wide_source_work[dest]!=kRaw || (wide_blood_work[dest] && !art.gpu) || (layer.Enabled() && !layer.Shown(at)))continue;
        const int under=art.gpu?wide_video->WideUnder(at):-1;   // a splash's flat picture: the floor is shown there
        if(under>=0)wide_look_work[dest]=0x80000000u|expand_rgb(under&0x8000?layer.Colour(at,uint16_t(under),memory.palette.data(),wide_dim_work):memory.palette[size_t(under)]);
        const uint16_t pen=under>=0?uint16_t(under):layer.Enabled()?layer.pens[at]:memory.vram[row+((col+dest_x-margin)&511)];
        const uint8_t k=pen&0x8000?art.Booked(layer.booked_pointer[pen>>8&0x7f],pen&0xff):art.Of(pen);wide_art_work[dest]=uint8_t(k|k<<4);
    }
    if(layer.Enabled())layer.AuditRow(wide_audit_work,row>>9);
}
// The Courtyard's monks between two of the arcade's poses: the move into a new one takes most of the eight frames it stays.
void Mk5Scanout::Monks::See(int p){if(p!=pose){from=pose;pose=p;age=0;}else ++age;}
float Mk5Scanout::Monks::At()const{
    if(pose<0)return 0;
    if(from<0||(from+1)%6!=pose)return float(pose);
    return float(from)+std::min(1.f,float(age+1)/7);
}
// The floor's blood into the painted stage (mk5_gore.hpp); move: the arcade's column 0 in the frame.
void Mk5Scanout::Bleed(int move)const{
    auto& s=art_cache.dressing.stage;s.crowd=monks_done;s.gore=art_done.gpu && s.arena && !gore_done.empty();if(!s.gore)return;
    auto stains=gore_done;for(auto& g:stains)g.x=int16_t(g.x+move);
    mk5gore::Pour(s.colours,unsigned(s.colours.size()/height_),height_,stains,wide_video?wide_video->Stamps():presentation->Stamps());
}
// The wide frame of the Remastered layers: a pixel with an arcade column takes that column's data (colour with blood,
// backdrop, fighter order and cover); a pixel only the shadow has is its raw colour as scenery, or its floor stain dimmed
// as the frame's. The fighter layers are world: they move with the window.
void Mk5Scanout::ComposeWide()const{
    const size_t n=size_t(kWideWidth)*height_;const int move=int(kWideWidth-width_)/2-wide_shift_;
    const bool backdrop=!backdrop_complete.empty(),fighters=fighter_complete.serial!=0,fighter_backdrop=fighters && !fighter_complete.backdrop.empty();
    // Every pixel of each layer is written below: sized, not cleared.
    wide_presentation_.resize(n);wide_backdrop_.resize(backdrop?n:0);
    auto& f=wide_fighters_;f.serial=fighter_complete.serial;f.layers.clear();f.dressing={};
    f.underlay.resize(fighters?n:0);f.backdrop.resize(fighter_backdrop?n:0);f.opaque_order.resize(fighters?n:0);f.covered.resize(fighters?n:0);
    // The emissive mask (HDR ARCADE): the arcade frame's by column, the layer's elsewhere; none when neither has one.
    const bool arcade_lit=emissive_complete.size()==size_t(width_)*height_,layer_lit=wide_emit.size()==n;
    wide_emissive_.assign(arcade_lit||layer_lit?n:0,0);
    const int16_t* sources=wide_source.data();
    for(size_t y=0;y<height_;++y)for(size_t x=0,line=y*width_;x<kWideWidth;){   // line: the arcade frame's
        const size_t i=y*kWideWidth+x;const int source=sources[i];
        if(source>=0){   // arcade columns in a row (a frame's whole centre, most of the time) are copied as one run
            size_t run=1;while(x+run<kWideWidth && sources[i+run]==source+int(run))++run;
            const size_t a=line+size_t(source);
            std::copy_n(complete.data()+a,run,wide_presentation_.data()+i);if(arcade_lit)std::copy_n(emissive_complete.data()+a,run,wide_emissive_.data()+i);if(backdrop)std::copy_n(backdrop_complete.data()+a,run,wide_backdrop_.data()+i);
            if(fighters){std::copy_n(fighter_complete.underlay.data()+a,run,f.underlay.data()+i);std::copy_n(fighter_complete.opaque_order.data()+a,run,f.opaque_order.data()+i);
                std::copy_n(fighter_complete.covered.data()+a,run,f.covered.data()+i);
                if(fighter_backdrop)std::copy_n(fighter_complete.backdrop.data()+a,run,f.backdrop.data()+i);}
            for(size_t k=i;k<i+run;++k)if(const uint32_t l=wide_look[k]){   // the Pit's halo where the wide frame shows it (wide_line)
                const uint32_t rgb=l&0xffffff;wide_presentation_[k]=rgb;
                if(backdrop && (wide_backdrop_[k]&mk5stage::scenery))wide_backdrop_[k]=(wide_backdrop_[k]&0xff000000u)|rgb;
                if(fighters && !f.covered[k]){f.underlay[k]=rgb;if(fighter_backdrop && (f.backdrop[k]&mk5stage::scenery))f.backdrop[k]=(f.backdrop[k]&0xff000000u)|rgb;}
            }
            x+=run;continue;
        }
        const uint32_t raw=wide_look[i]?wide_look[i]&0xffffff:wide_complete[i],blood=wide_blood[i]?frame_shade.Apply(wide_blood[i]):0,shown=blood?blood:raw;
        const uint32_t scenery=source==kRaw && (!blood || art_done.gpu)?(raw&0xffffff)|mk5stage::scenery:0;
        wide_presentation_[i]=shown;if(backdrop)wide_backdrop_[i]=scenery;if(layer_lit)wide_emissive_[i]=wide_emit[i]&&!blood;
        if(fighters){f.underlay[i]=shown&0xffffff;f.opaque_order[i]=UINT64_MAX;f.covered[i]=0;if(fighter_backdrop)f.backdrop[i]=scenery;}
        ++x;
    }
    if(backdrop)mk5wide::SeamBackdrop(sources,wide_presentation_.data(),wide_backdrop_.data(),kWideWidth,height_);
    if(fighter_backdrop)mk5wide::SeamBackdrop(sources,f.underlay.data(),f.backdrop.data(),kWideWidth,height_);
    if(art_done && art_complete.size()==size_t(width_)*height_ && wide_art.size()==n){   // the looks by place: the kinds as the pixels came
        wide_art_mask_.resize(n);
        for(size_t i=0;i<n;++i){const int source=sources[i];wide_art_mask_[i]=source>=0?art_complete[(i/kWideWidth)*width_+size_t(source)]:wide_art[i];}
        mk5art::Apply(art_done,{wide_presentation_.data(),backdrop?wide_backdrop_.data():nullptr,fighters?f.underlay.data():nullptr,fighter_backdrop?f.backdrop.data():nullptr,
            wide_art_mask_.data(),kWideWidth,height_,art_done.cam+wide_shift_,fighters?f.covered.data():nullptr},art_cache);
        Bleed(move);f.dressing=art_cache.dressing;
    }
    if(select_done)ShowSelect(f.dressing.stage,wide_presentation_,kWideWidth);
    if(fighters)for(auto layer:fighter_complete.layers){layer.x+=move;f.layers.push_back(std::move(layer));}
}
void Mk5Scanout::SavePpm(const std::filesystem::path& path)const{
    if(!frames_)throw std::runtime_error("MK5 no complete scanout frame");
    std::string bytes="P6\n"+std::to_string(width_)+" "+std::to_string(height_)+"\n255\n";
    for(auto rgb:complete){bytes.push_back(char(rgb>>16));bytes.push_back(char(rgb>>8));bytes.push_back(char(rgb));}
    if(!mk5file::WriteNew(path,bytes.data(),bytes.size()))throw std::runtime_error("MK5 scanout export must be a new, completely written file");
}
