#pragma once
#include "mk5_irq.hpp"
#include "mk5_fighter_video.hpp"
#include "mk5_blood_shade.hpp"
#include "mk5_gore.hpp"
#include "mk5_wide.hpp"
#include "mk5_widescreen.hpp"
#include "mk5_look.hpp"
#include <algorithm>
#include <array>
#include <map>
#include <tuple>

struct VerifiedMk5GlyphBank {std::vector<uint8_t> bytes,graphics;};
VerifiedMk5GlyphBank LoadMk5GlyphBank(const std::filesystem::path&);
struct Mk5DmaCommand {uint32_t pc;uint64_t start_ns,due_ns;std::array<uint16_t,18> registers;};
// Bounded MK1 non-stream DMA, fixed-point scale, up to 1048576 output samples.
// Draws at command issue, busy/IRQ completes at 41ns/pixel, as pinned driver.
class Mk5LiveVideo {
    Mk5MemoryBuffers& m;Mk5IrqController& irq;BootDiState& di;
    const ResetTrace& cpu;
    std::vector<uint8_t> gfx;std::array<uint16_t,18> regs{};
    uint64_t due=0;bool pending=false;
    bool data_bank=true;
    struct BloodSprite {
        uint32_t frame=0;
        int width=0,height=0;
        std::vector<uint8_t> pixels;
        std::array<uint32_t,64> colors{};
    } blood_sprite;
    // A stain per kept pose, with the floor each splash pixel first covered (mk5_blood_shade.hpp): its pen | kTaken
    // (0 = not drawn yet) and that pen's brightness then.
    struct BloodStain {
        std::vector<uint16_t> pen;std::vector<uint8_t> floor;
        template<class A> friend void Fields(A& a,BloodStain& s){a(s.pen,s.floor);}
    };
    std::map<std::tuple<int16_t,int16_t,bool>,BloodStain> blood_stains;
    std::vector<uint8_t> blood_layer;
    std::vector<uint16_t> blood_pen;    // per video RAM word under a stain: the floor of its splash pixel
    std::vector<uint8_t> blood_floor;
    // The painted stages' floor blood (mk5_gore.hpp), none of it state: each page's stains (VRAM columns, page lines), none
    // of them covered, made again by each DrawBlood; a splash's three pictures as it lands; where its flat last one was
    // drawn (star: the pen, wide_star: the layer's, over the pen in wide_under), the pool being in its place.
    struct Splash {uint32_t source=0;int16_t width=0,x=0,y=0;};
    static constexpr std::array<uint16_t,3> kGrown{110,200,256};
    std::array<Splash,3> splashes;mk5gore::Stamp stamp;std::array<std::vector<mk5gore::Stain>,2> pools;
    std::vector<uint16_t> star,wide_star,wide_under;std::array<bool,2> starred{};
    int Landing(uint32_t source)const;
    // The Pit's bridge ends at its front edge: a drop of blood falling past it (one frame, before the splash takes its place)
    // is not shown over the scenery there, as the flat splash. lip: the edge's row on each page as DrawBlood finds it (kBridgeEdge: its row in the world, 221 on a screen at rest), 0 in
    // any other arena; bridge: its floor was drawn on the page.
    static constexpr uint32_t kBridgePalette=0xffe8c440,kBloodPalette=0xffea7c00;static constexpr int kBridgeEdge=266;
    std::array<bool,2> bridge{};std::array<unsigned,2> lip{};bool Past(const std::array<uint16_t,18>& r,unsigned high)const;
    // The Courtyard's monks: which of their nine pictures (kMonks, one each kMonkStep: six that sway, three that clap) each page's back row has;
    // hosts: the host's on his throne, 6..12 his head's turns, 13..15 his claps. -1 none (not state).
    static constexpr uint32_t kMonks=0x24fe9ba,kMonkStep=0x69d2,kMonkPalette=0xffe82db0;std::array<int8_t,2> monks{-1,-1};
    static constexpr uint32_t kHost=0x244d17a,kHostStep=0x189c,kHostPalette=0xffea6dc0;static constexpr std::array<uint32_t,3> kHostClaps{0x24628a0,0x24670ac,0x246a1ba};std::array<int8_t,2> hosts{-1,-1};
    void Starred(unsigned y);
    // The layer's backdrop: the last scenery drawn at each of its words, what a fighter or the HUD there hides (not state).
    std::vector<uint16_t> wide_scene;
    // 4:3 (the wide frame's draw record names them there): where a fighter's floor shadow was drawn, the pen | 0x8000, until
    // anything else is drawn there (not state).
    std::vector<uint16_t> shaded;
    void Pool(int picture,int x,unsigned y,bool flip);
    // The layer's word at `at` takes the splash's flat picture, over the pen it held before it.
    void WideStar(size_t at,uint16_t before){if(!wide_star[at]||wide_star[at]!=before)wide_under[at]=before;wide_star[at]=wide.pens[at];}
    std::vector<uint16_t> backdrop;
    mk5presentation::FighterSurface fighters;
    mk5presentation::FighterSlots fighter_objects;
    uint32_t held_prop=0;
    // Widescreen (mk5_widescreen.hpp, Mk5TaskBodyRunner shadow mode): the 16:9 frame (mk5_wide.hpp). Each frame starts
    // from its page as VRAM holds it when the builder starts (after the page clear). The shadow walk stages every list's
    // draws with the wide clip; the real walk then merges them by object: before each real draw the staged draws up to the
    // same object are drawn outside their arcade columns, and the real draw itself is mirrored inside them (so the arcade's
    // columns are its own draws). With a window offset (mk5wide::WindowShift) the world's staged draws are drawn whole
    // instead, at the shadow's camera, and the world's real draws are not mirrored. Every other draw of the frame (DMAs outside the walk, the page clear, CPU writes) is
    // mirrored as it happens. The blood is the floor splash's shade, as blood_layer.
    mk5wide::Layer<uint8_t> wide;
    std::array<uint16_t,18> shadow_regs{};
    // The real walk runs (wide_walk); the shadow staged its draws (wide_walk_drawn), else the real walk is mirrored whole.
    bool wide_walk_drawn=false,wide_walk=false;
    // A staged draw: its registers (VRAM x), its object, whether it is screen-fixed (the HUD) and its scenery layer (the
    // walk's list it belongs to, mk5wide::Band; -1: none).
    struct WideEntry{std::array<uint16_t,18> regs;uint32_t object;bool fixed;int layer;uint64_t piece=0;bool scenery=false;   // piece: the draw record's key; scenery: IsBackdropDma's (not state)
        template<class A> friend void Fields(A& a,WideEntry& e){a(e.regs,e.object,e.fixed,e.layer);}};
    std::vector<WideEntry> wide_staged;size_t wide_cursor=0;
    std::vector<uint16_t> kept_scene;std::vector<WideEntry> kept_staged;decltype(pools) kept_pools;decltype(monks) kept_monks;decltype(hosts) kept_hosts;   // as kept_views: a frame undone (F6) gives them back
    // The shadow's draw being staged: a screen-fixed object (the drawer's test); the list's scenery draws wait for its end
    // (wide_plane) so the layer's art is measured whole (mk5wide::MeasureBand).
    bool wide_hud=false;int wide_layer=0;int16_t wide_camera=0;int wide_slot=-1;   // the waiting list's camera x and far plane slot (-1: none)
    std::vector<WideEntry> wide_plane;
    // The parts of the far-plane groups the game wraps around a ring (mk5widescreen::kWrapTest): each one's ring length
    // and the frame its group was last tested (every 8 frames; a part not tested for kWrapKeep frames is forgotten).
    struct WideWrapPart{uint32_t object;int length;uint32_t seen;
        template<class A> friend void Fields(A& a,WideWrapPart& w){a(w.object,w.length,w.seen);}};
    static constexpr uint32_t kWrapKeep=24;
    std::vector<WideWrapPart> wide_wrap;uint32_t wide_frames=0;
    void WideRing(const WideEntry& e,std::vector<WideEntry>& to);
    // The palette slots' ROM pointers when the shadow pass starts (mk5widescreen::kPaletteTable); not state (the pass never
    // spans a ContinueMain call). A shadow draw in a slot the pass booked for another palette (the arcade has not built the
    // object, so its colours are not loaded) takes its colours from the ROM (mk5wide::Layer::Book).
    std::array<uint32_t,64> wide_palettes{};const std::vector<uint8_t>* wide_rom=nullptr;   // the program image (Layer::Book)
    const VerifiedMk5Program* rom_program=nullptr;   // the Remastered presentation's program (RomWord)
    void WidePalettes(std::array<uint32_t,64>& to)const;
public:
    unsigned WideDim()const;   // the game's fade right now, of 256 (mk5wide::Layer::Colour)
    void WidePieces(const std::vector<std::array<uint16_t,18>>& draws,int canvas);
    // The scenery blocks' contexts made since the last call (the scanout hands them to the frame record).
    std::vector<mk5draw::Context> WideContexts()const{return std::exchange(wide.contexts,{});}
    bool WideFight()const{return wide.fight;}
    // F4 (not state: after a load a stain stays at 4x until the next blood pass): the stains' pictures for the frame
    // record (the splash, flipped or not; mk5draw::MakeStain), per video RAM word under a stain its tag ((picture + 1)
    // << 16 | its offset in the picture's box), and the Book's order when the blood pass laid them.
    uint32_t StainTag(bool flip);
    uint32_t BloodTag(size_t index)const{return index<blood_tag.size()?blood_tag[index]:0u;}
    const std::vector<mk5draw::Stain>& StainPictures()const{return stain_pictures;}
    uint64_t BloodOrder()const{return blood_order;}
    std::vector<uint32_t> blood_tag;std::unordered_map<uint64_t,uint32_t> stain_kinds;std::vector<mk5draw::Stain> stain_pictures;uint64_t blood_order=0;
    uint32_t WidePalette(unsigned slot)const;   // the ROM pointer of the palette a slot holds (0: no slot)
    uint16_t WideFade(unsigned slot)const;      // one slot's fade (mk5draw::SlotFade)
    void WideFades(std::array<uint16_t,128>& to)const;
    void WideExact(mk5draw::Frame& to)const;   // per slot: the ROM palette it holds when the palette RAM is it exactly or faded (Frame::Shades)
    uint16_t WideShade(unsigned slot,bool exact_only=false)const;   // mk5draw::SlotShade against the ROM palette the slot holds
    bool WideSlotExact(unsigned slot)const{return WideShade(slot,true)==256;}
    uint64_t WideCycle(unsigned slot,std::array<uint64_t,4>& moved)const;   // mk5draw::SlotCycle against the ROM palette the slot holds
private:
    void WideStage(const WideEntry& e);
    const WideEntry* WideMerge(uint32_t object);
    void WideFlush(size_t end);
    void WideOutside(const WideEntry& e,bool unmade=false);
    // Save states: gfx and blood_sprite come from the ROMs and stay with the live object.
    template<class A> friend void Fields(A& a,Mk5LiveVideo& v){
        a(v.regs,v.due,v.pending,v.data_bank,v.blood_stains,v.blood_layer,v.blood_pen,v.blood_floor,v.backdrop,v.fighters,v.fighter_objects,v.held_prop,
          v.commands,v.completions,v.pixels_written,v.shift_loads,v.shift_stores,v.look_boxes,v.look_wide_boxes);
        v.WideFields(a);
        const std::array<uint64_t,2> moment{v.pixels_written,v.shift_loads};
        if constexpr(A::reading){const bool kept=v.kept_views_at==moment;if(kept){v.pools=v.kept_pools;v.monks=v.kept_monks;v.hosts=v.kept_hosts;}else for(auto& p:v.pools)p.clear();v.page_views=kept?v.kept_views:PageViews{};   // another fight's
            if(!v.wide_scene.empty()){if(kept){v.wide_scene=v.kept_scene;v.wide_staged=v.kept_staged;}else v.wide_scene=v.wide.pens;}}
        else{v.kept_views=v.page_views;v.kept_views_at=moment;v.kept_scene=v.wide_scene;v.kept_staged=v.wide_staged;v.kept_pools=v.pools;v.kept_monks=v.monks;v.kept_hosts=v.hosts;}
    }
    // Widescreen state (W4), with a presence mark: a session without the layer drops a file's, one with it starts over from
    // VRAM when the file has none. The shadow pass never spans a ContinueMain call: its own per-pass values are not state.
    template<class A> void WideFields(A& a){
        const bool enabled=wide.Enabled();bool present=enabled;a(present);
        if(present){wide.LayerFields(a);wide.EvenFields(a);a(wide_walk_drawn,wide_walk,wide_streaming,wide_staged,wide_cursor,wide_wrap,wide_frames);}
        if constexpr(A::reading){
            if(enabled==present)return;
            const bool blood=!blood_layer.empty();wide.Reset();wide_walk_drawn=wide_walk=wide_streaming=false;
            wide_staged.clear();wide_cursor=0;wide_wrap.clear();wide_frames=0;
            if(enabled){wide.Enable(m.vram,blood);wide.backdrop=true;}
        }
    }
    void DrawBlood(const ResetTrace&, bool arena_visible);
    bool WidePlane();   // the waiting list's draws: measured (a band's lines) and staged
    void WideFixedBackdrops();   // the staged screen-fixed pictures that keep their edge (mk5wide::Layer::FixedBackdropShift)
    bool IsBackdropMode()const;
    bool IsBackdropDma(uint32_t caller)const;
    uint32_t ObjectDrawReturn(uint32_t pc)const;
    uint64_t FighterOwner(uint32_t caller)const;
public:
    static constexpr uint16_t backdrop_owner=0x8000;
    mk5look::Boxes look_boxes,look_wide_boxes;   // nothing writes them any more; they hold their place in the save state
    // The camera and the planes' scrolls each page was built with (the wide layer's own in widescreen): the RAM's are already the next page's when a page is shown.
    // Not in the file: a load of the moment last saved (run-ahead's undo) takes the copy back, any other one the RAM's.
    struct PageView{int camera=0;std::array<int,mk5widescreen::kScrollSlots> scroll{},shown{};std::array<int,2> fighters{kNoFighter,kNoFighter};bool known=false;};   // shown: the wide layer's in widescreen; fighters: the two players' world columns (where each stands)
    static constexpr int kNoFighter=INT32_MIN;int FighterColumn(uint32_t pointer)const;
    using PageViews=std::array<PageView,2>;
    PageView ReadView()const{
        const auto at=[&](uint32_t bit){return int(int16_t(m.ram[(bit-0x01000000u)/16]));};
        PageView v;v.camera=at(mk5widescreen::kCameraX);v.known=true;v.fighters={FighterColumn(0x01051230),FighterColumn(0x01051510)};
        for(unsigned s=0;s<mk5widescreen::kScrollSlots;++s)v.scroll[s]=v.shown[s]=at(mk5widescreen::kScrollFirst+s*0x20+16);
        return v;}
    PageViews page_views{},kept_views{};std::array<uint64_t,2> kept_views_at{};
    // A word of the program ROM (the Remastered presentation's; 0 without it): the stage looks' ROM palettes (mk5_look.hpp).
    uint16_t RomWord(uint32_t bit)const{
        if(!rom_program || bit<0xff800000u || size_t(bit-0xff800000u)/8+1>=rom_program->bytes.size())return 0;
        const size_t at=(bit-0xff800000u)/8;return uint16_t(rom_program->bytes[at]|rom_program->bytes[at+1]<<8);}
    // A byte of the graphics ROM (the select screen's portraits, mk5_select.hpp).
    uint8_t GraphicsByte(size_t at)const{return at<gfx.size()?gfx[at]:uint8_t(0);}
    std::vector<Mk5DmaCommand> commands;
    std::vector<uint64_t> completions;
    uint64_t pixels_written=0,shift_loads=0,shift_stores=0;
    Mk5LiveVideo(const VerifiedMk5GlyphBank&,ResetTrace&,Mk5MemoryBuffers&,Mk5IrqController&,BootDiState&,const VerifiedMk5Program* blood_program=nullptr);
    void ObserveBlood(uint32_t pc,const ResetTrace&);
    void BindFighter(uint32_t object);
    void BindHeldProp(uint32_t object);
    void FighterRamWrite(uint32_t pc,uint32_t address,uint32_t value);
    bool BackdropEnabled()const{return !backdrop.empty();}
    const mk5presentation::FighterSurface& FighterVideo()const{return fighters;}
    uint16_t BackdropPixel(size_t index)const{return backdrop[index];}
    uint32_t BloodPixel(size_t index)const {
        return blood_layer.empty()?0:blood_sprite.colors[blood_layer[index]];
    }
    // The floor of the stain word at `index` (meaningful where BloodPixel is not 0): pen | kTaken and its brightness then.
    uint16_t BloodPen(size_t index)const{return blood_pen.empty()?0:blood_pen[index];}
    uint8_t BloodFloor(size_t index)const{return blood_floor.empty()?0:blood_floor[index];}
    const std::vector<mk5gore::Stain>& Pools(unsigned page)const{return pools[page];}
    int Monks(unsigned page)const{return monks[page];}
    int Host(unsigned page)const{return hosts[page];}
    const mk5gore::Stamp* Stamps()const{return &stamp;}
    bool Shaded(size_t index)const{return index<shaded.size()&&shaded[index]==(m.vram[index]|0x8000u);}
    bool Star(size_t index)const{return index<star.size()&&star[index]==(m.vram[index]|0x8000u);}
    // A stain's word that something stands on before the floor (the continue's letters): neither scenery nor a fighter's
    // shadow (its pens: the first palette's 1 to 15).
    bool BeforeStain(size_t index)const{return !backdrop.empty()&&!(backdrop[index]&backdrop_owner)&&m.vram[index]>15&&!Star(index);}
    // The pen under a splash's flat picture on the wide layer, -1: none there.
    int WideScene(size_t at)const{return at<wide_scene.size()?int(wide_scene[at]):-1;}
    // No fighter there: scenery, a shadow on it, or a drop already hidden (Past).
    bool WideBare(size_t at)const{return WideScene(at)==wide.pens[at]||WideUnder(at)>=0||wide.Shadow(at);}
    bool Bare(size_t index)const{const auto v=m.vram[index];const auto at=wide.Enabled()?wide.At(index):-1;return v==(backdrop[index]&~backdrop_owner)||Star(index)||Shaded(index)||(at>=0&&wide.pens[size_t(at)]==v&&WideBare(size_t(at)));}
    int WideUnder(size_t at)const{return at<wide_star.size()&&wide_star[at]&&wide_star[at]==wide.pens[at]?int(wide_under[at]):-1;}
    void Update();
    uint16_t Read(unsigned offset)const;
    void Write(uint32_t pc,unsigned offset,uint16_t value);
    uint32_t CpuRead(uint32_t bit,unsigned width)const;
    void CpuWrite(uint32_t bit,unsigned width,uint32_t value,bool draw=true);   // draw: it belongs to the picture (the wide layer takes it)
    void Control(uint16_t value){data_bank=(value&32)!=0;}
    uint32_t ShiftLoad(uint32_t bit);
    uint32_t FillXY(ResetTrace&);
    // Widescreen. EnableWide before the run; the runner drives the frame (WideFrame, WideEndUnbuilt) and the shadow pass
    // (WideBegin, WideList, ShadowWrite/ShadowRead for its DMA registers, WideEnd).
    void EnableWide(const std::vector<uint8_t>& program){wide_rom=&program;wide.Enable(m.vram,!blood_layer.empty());wide.backdrop=true;}
    bool WideEnabled()const{return wide.Enabled();}
    const mk5wide::Layer<uint8_t>& WideLayer()const{return wide;}
    uint32_t WideBloodPixel(size_t index)const{const auto shade=wide.blood.empty()?0:wide.blood[index];return shade?blood_sprite.colors[shade]:0;}
    // Whether a line holds any stain: VRAM's 512 words from `first`, the layer's line from `base` (the scanout tests a
    // line's pixels only then).
    bool BloodRow(size_t first)const{return !blood_layer.empty()&&std::any_of(blood_layer.begin()+first,blood_layer.begin()+first+512,[](uint8_t b){return b!=0;});}
    bool WideBloodRow(size_t base)const{return !wide.blood.empty()&&std::any_of(wide.blood.begin()+base,wide.blood.begin()+base+mk5wide::kLayerWidth,[](uint8_t b){return b!=0;});}
    void WideFrame(unsigned page_row,bool still){wide.StartFrame(page_row,m.vram,blood_layer,still);wide_walk_drawn=false;wide_staged.clear();wide_cursor=0;
        ++wide_frames;wide_wrap.erase(std::remove_if(wide_wrap.begin(),wide_wrap.end(),[&](const WideWrapPart& w){return wide_frames-w.seen>kWrapKeep;}),wide_wrap.end());}   // still: mk5wide::Layer::StartFrame
    void WideWrap(uint32_t object,int length){
        for(auto& w:wide_wrap)if(w.object==object){w.length=length;w.seen=wide_frames;return;}
        wide_wrap.push_back({object,length,wide_frames});
    }
    void WideEndUnbuilt();
    // The real walk starts / ends: its draws merge the staged ones; at its end the rest of them are drawn.
    void WideRealWalk(bool inside){
        if(!inside && wide_walk && wide_walk_drawn){WideFlush(wide_staged.size());wide_staged.clear();wide_cursor=0;}
        wide_walk=inside;
    }
    // The shadow pass starts.
    void WideBegin(){
        shadow_regs=regs;wide_hud=false;wide_layer=0;wide_plane.clear();wide_staged.clear();wide_cursor=0;
        WidePalettes(wide_palettes);shadow_active=true;
    }
    // The frame's window offset (mk5wide::Layer::Offset) and a scroll slot's ratio, set when the shadow pass starts.
    int WideOffset(bool shifting,int camera,int low,int high,bool keep){return wide.Offset(shifting,camera,low,high,keep);}
    bool shadow_active=false;   // no VRAM, layer or timing effect may happen while it is set
    bool wide_streaming=false;  // the real streamer is running (the shadow does not run it then)
    // A list starts (or the walk ends) in the shadow walk: the waiting list's draws are measured and staged.
    bool WideList(){const bool placed=WidePlane();++wide_layer;return placed;}
    void WideFixedObject(bool fixed){wide_hud=fixed;}
    void WideListCamera(int16_t camera,int slot){wide_camera=camera;wide_slot=slot;}   // the list that starts: its camera x and far slot
    void WideWhole(){wide.Whole();}
    mk5wide::Layer<uint8_t>& WideLayerState(){return wide;}   // the shadow pass's scrolls (mk5wide::Layer::PlaneScroll)
    bool ShadowWrite(uint32_t pc,unsigned offset,uint16_t value);
    uint16_t ShadowRead(unsigned offset)const{const auto v=shadow_regs.at(offset==0?1:offset);return offset<=1?uint16_t(v&0x7fff):v;}
    void WideEnd(bool complete){wide_plane.clear();wide_walk_drawn=complete;shadow_active=false;
        if(complete)WideFixedBackdrops();
        if(!complete){page_views[wide.page]=ReadView();wide_staged.clear();wide.bands.clear();wide.page_shift[wide.page]=wide.shift=0;wide.page_whole[wide.page]=wide.whole=false;}}   // the real walk, mirrored whole: centred
    uint64_t wide_faults=0,wide_streamer_skips=0;uint32_t wide_fault_pc=0;   // diagnostics, not state
    uint64_t wide_ring=0;   // ring copies staged (WideRing; diagnostics)
};
