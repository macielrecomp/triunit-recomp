#pragma once
#include "mk5_irq.hpp"
#include "mk5_fighter_video.hpp"
#include "mk5_blood_shade.hpp"
#include "mk5_gore.hpp"
#include "mk5_wide.hpp"
#include "mk5_projectiles.hpp"
#include "mk5_art.hpp"
#include "mk5_hud_pens.hpp"
#include <filesystem>
class Mk5LiveVideo;
// RGB is sampled from live VRAM/palette at each raster edge, before DPYADR
// advances. CPU instructions remain atomic at the fixed model's granularity.
class Mk5Scanout {
    Mk5IrqController& irq;const Mk5MemoryBuffers& memory;
    const Mk5LiveVideo* presentation;
    unsigned width_=0,height_=0,rows_=0;uint64_t frames_=0,last_frame_quanta_=0;
    bool collecting=false;
    bool scenery_visible=false;
    std::vector<uint32_t> work,complete;
    std::vector<uint32_t> backdrop_work,backdrop_complete;
    std::vector<unsigned> blood_cover;
    // The floor of this frame's stains (mk5_blood_shade.hpp): their first covered pens through each line's palette,
    // against their references; the stains dim with it at the frame's end (palette fades), never brighten. fighter_blood:
    // pixels whose actor underlay is a covered stain.
    mk5blood::Shade blood_shade,frame_shade;
    std::vector<unsigned> fighter_blood;
    // The stage looks (mk5_look.hpp): the frame's, read at its first line (and again after a load); the arena of the last
    // frame read and its sky at its brightest since the arena came (state: the sky's own fade has no other reference).
    // The emissives (mk5look23::kEmitKeys1 and kProjectiles1, HDR ARCADE): the frame's, read with the look (Original too); per pixel, 1 over an
    // emissive pen; the last whole frame's (empty: none). Presentation only, not in a save state: a load shows none until a frame ends.
    mk5look23::Emits emit;std::vector<uint8_t> emissive_work,emissive_complete;bool emissive_seen=false;
    mk5look23::HudFrame hud;   // the fight's HUD pens (Remastered; mk5look23::ReadHud): bits 1..7 of the mask
    bool look_read=false,look_kept=false;uint64_t look_seen=UINT64_MAX;   // look_seen: the frame whose blood and people were read, at its first line: an undone one (F6) reads its look again halfway down
   
    uint8_t look_arena=0;uint16_t look_sky=0;
    std::array<uint32_t,64> slots{};uint64_t slots_at=0;mk5art::Rebuild rebuild;   // the palette slots as the last frame had them (not state)
    uint32_t stages=0;   // the painted stages shown, one bit an arena (Arena - 1; MK1_DARK_STAGES, the launcher's darkstages; absent: none, the arcade's stages)
    // The painted stages (mk5_art.hpp), where Frame::art is on: the frame's facts and its kinds per pixel (the arcade
    // frame's; the wide layer's where only it has the pixel), the last whole frame's with its facts. Empty when off; not state.
    mk5art::Frame art,art_done;std::vector<uint8_t> art_work,art_complete,wide_art_work,wide_art;mutable std::vector<uint8_t> wide_art_mask_;mutable mk5art::Work art_cache;
    mk5select::Follow select;mutable mk5select::Screen select_done;bool select_leaving=false;   // the select screen painted by the window (mk5_select.hpp)
    void ShowSelect(mk5stage::StagePass&,const std::vector<uint32_t>&,unsigned width)const;
    std::vector<mk5gore::Stain> gore,gore_done;void Bleed(int move)const;struct Monks{int pose=-1,from=-1;unsigned age=0;void See(int p);float At()const;} monks;float monks_done=0;
    // The host's head, turned to the fighters: off, how many columns to his right their middle stands on the screen. The
    // arcade's seven pictures, the one that faces that point: each turns his face some 18 degrees more, and the fighters
    // stand about 320 columns in front of him. A turn at a time, and none for a step back and forth at a turn's edge.
    struct Gaze{static constexpr float kTurn=18,kAway=320,kPlay=.1f;static constexpr unsigned kHold=5;int turn=0;unsigned age=kHold;void See(float off);int Head()const{return turn<0?-turn:turn?3+turn:0;}} gaze;int head_done=0;void Look(unsigned page);   // the painted stages' floor blood: of the frame being collected, of the last whole one (not state)
    void ReadLook(unsigned page);
    mk5presentation::FighterCapture fighter_work;
    mk5presentation::FighterFrame fighter_complete;
    // Widescreen: every VRAM column of each line, the visible ones at the centre, from the shadow pass's wide layer
    // (Mk5LiveVideo::EnableWide) or VRAM itself; raw colours. Per frame: its window offset, its fitted planes and its visible
    // pixels that differ from VRAM (0 when exact).
    const Mk5LiveVideo* wide_video=nullptr;
    std::vector<uint32_t> wide_work,wide_complete;
    uint64_t wide_centre_work=0,wide_centre_=0;mk5wide::Audit wide_audit_work,wide_audit_;
    int wide_shift_work=0,wide_shift_=0;bool wide_whole_work=false,wide_whole_=false,wide_soft_work=false,wide_soft_=false;   // the frame's window offset; its world from the shadow alone (mk5wide::Layer::whole); its sides soft
    // Widescreen presentation (Remastered): each wide pixel's arcade column, where its pen is the arcade's own at that column
    // (the world's x = L-67+d; a pixel of a screen-fixed draw, the HUD's x = L-67), so the Remastered layers of that column
    // apply; kRaw where only the shadow pass has it (margins, fitted planes): its raw colour, as scenery, with the wide floor
    // stain; kBlank on a blanked line. The composed frame is not state: ComposeWide makes it from the rest.
    static constexpr int16_t kRaw=-1,kBlank=-2;
    bool wide_present=false;
    std::vector<int16_t> wide_source_work,wide_source;
    std::vector<uint32_t> wide_blood_work,wide_blood;
    std::vector<uint32_t> wide_look_work,wide_look;   // a pixel's scenery under what is drawn there: its colour | how it is taken, 0: none
    static constexpr uint32_t kShown=0x80000000u,kBehind=0x40000000u;   // in its place; behind it (wide_art: its kind)
    std::vector<uint8_t> wide_emit_work,wide_emit;   // a layer pixel's emissive pen (as emissive_work; empty: none), not state
    // Composed when first asked for (wide_stale), so a frame nobody presents (run-ahead's held real frame, a run-ahead
    // snapshot's load) is never composed.
    mutable std::vector<uint32_t> wide_presentation_,wide_backdrop_;mutable mk5presentation::FighterFrame wide_fighters_;mutable std::vector<uint8_t> wide_emissive_;
    mutable bool wide_stale=false;
    // The draw record of the wide frame (mk5_draw_record.hpp), sampled with it; not state (a load drops the frame begun).
    mk5draw::Sampler draw_sampler;mutable mk5draw::Frame draw_frame_;
    unsigned wide_dim_work=256;   // the frame's fade for booked colours (Mk5LiveVideo::WideDim); found again at each frame's first line
    void wide_line(unsigned row,unsigned col,bool enabled);
    void ComposeWide()const;
    void Composed()const{if(wide_stale){wide_stale=false;ComposeWide();}}
    void line(const Mk5ScanlineEvent&,const std::array<uint16_t,32>&);
    template<class A> friend void Fields(A& a,Mk5Scanout& s){   // save states, the partial frame included
        a(s.width_,s.height_,s.rows_,s.frames_,s.last_frame_quanta_,s.collecting,s.scenery_visible,s.work,s.complete,
          s.backdrop_work,s.backdrop_complete,s.blood_cover,s.fighter_work,s.fighter_complete,s.blood_shade,s.frame_shade,
          s.fighter_blood,s.look_arena,s.look_sky);
        if constexpr(A::reading)s.look_read=false;
        // The masks (emissive, kinds) of the frame in progress: the frame ahead swaps the buffer away (line()), so run-ahead's snapshot
        // holds them; a save state does not, and the next line starts them over. The monks' age: a frame seen twice counts once.
        if(a.snapshot)a(s.emissive_seen,s.emissive_work,s.wide_emit_work,s.art_work,s.wide_art_work,s.monks.pose,s.monks.from,s.monks.age,s.gaze.turn,s.gaze.age,s.monks_done,s.head_done,s.gore,s.gore_done,s.look_seen);
        else if constexpr(A::reading)s.emissive_seen=false;
        s.WideFields(a);
    }
    // Widescreen state (W4) with a presence mark, kept when the session captures the wide layer: a session without it drops
    // a file's; one with it that loads a state without it starts from blank wide frames until the next one completes.
    template<class A> void WideFields(A& a){
        const bool enabled=wide_video!=nullptr;bool present=enabled;a(present);
        if(present)a(wide_work,wide_complete,wide_centre_work,wide_centre_,
                     wide_source_work,wide_source,wide_blood_work,wide_blood,wide_look_work,wide_look,wide_shift_work,wide_shift_,wide_whole_work,wide_whole_);
        if constexpr(A::reading){
            draw_sampler.valid=false;
            const size_t n=size_t(kWideWidth)*height_;
            if(!enabled){wide_work.clear();wide_complete.clear();wide_source_work.clear();wide_source.clear();wide_blood_work.clear();wide_blood.clear();wide_look_work.clear();wide_look.clear();}
            else if(!present){
                wide_work.assign(n,0);wide_complete=wide_work;
                wide_centre_work=wide_centre_=0;
                if(wide_present){wide_source_work.assign(n,kBlank);wide_source=wide_source_work;wide_blood_work.assign(n,0);wide_blood=wide_blood_work;wide_look_work=wide_blood_work;wide_look=wide_blood_work;}
            }
            wide_stale=wide_present && wide_complete.size()==n && wide_source.size()==n && wide_blood.size()==n && wide_look.size()==n &&
                       complete.size()==size_t(width_)*height_;
        }
    }
public:
    Mk5Scanout(Mk5IrqController&,const Mk5MemoryBuffers&,const Mk5LiveVideo* presentation=nullptr);
    ~Mk5Scanout(){irq.ClearScanlineObserver();}
    Mk5Scanout(const Mk5Scanout&)=delete;
    Mk5Scanout& operator=(const Mk5Scanout&)=delete;
    unsigned width()const{return width_;}unsigned height()const{return height_;}
    bool Remastered()const{return presentation!=nullptr;}
    bool Keeping()const{return rebuild.keeping;}   // the last frame is not to be shown (mk5art::Rebuild): Mk5Window::Keep
    uint64_t frames()const{return frames_;}uint64_t last_frame_quanta()const{return last_frame_quanta_;}
    const std::vector<uint32_t>& pixels()const{return complete;}
    const std::vector<uint8_t>& emissive()const{return emissive_complete;}
    const std::vector<uint32_t>& backdrop_pixels()const{return backdrop_complete;}
    const mk5presentation::FighterFrame& fighter_frame()const{return fighter_complete;}
    const mk5blood::Shade& blood_frame_shade()const{return frame_shade;}   // the last complete frame's
    static constexpr unsigned kWideWidth=mk5wide::kLayerWidth;   // the 16:9 layer (mk5_wide.hpp)
    void EnableWide(const Mk5LiveVideo& video){wide_video=&video;}
    const std::vector<uint32_t>& wide_pixels()const{return wide_complete;}   // kWideWidth x height(), the last complete frame
    uint64_t wide_centre()const{return wide_centre_;}
    bool wide_whole()const{return wide_whole_;}   // the last complete frame's arcade columns are not the real draws' (offset window, held far plane)
    int wide_shift()const{return wide_shift_;}   // the last complete frame's window offset: arcade column x is wide column x+67-shift
    bool wide_soft()const{return wide_soft_;}   // the last complete frame has soft sides (mk5wide::SoftMargins); diagnostics, not state
    const mk5wide::Audit& wide_audit()const{return wide_audit_;}   // the last complete frame's margins (mk5wide::Layer::debug)
    // Widescreen presentation (Remastered, from the attached video): the frame, backdrop and fighter layers over kWideWidth.
    void EnableWidePresentation(const Mk5LiveVideo& video){wide_video=&video;wide_present=presentation!=nullptr;}
    bool wide_presentation_enabled()const{return wide_present;}
    const std::vector<uint32_t>& wide_presentation()const{Composed();return wide_presentation_;}
    const std::vector<uint32_t>& wide_backdrop_pixels()const{Composed();return wide_backdrop_;}
    const mk5presentation::FighterFrame& wide_fighter_frame()const{Composed();return wide_fighters_;}
    const mk5draw::Frame& draw_frame()const{draw_frame_.Resolve();return draw_frame_;}   // the last complete wide frame's draw record (serial 0: none)
    const mk5draw::Frame& draw_record()const{return draw_frame_;}   // the same as sampled (mk5draw::Frame::raw): the window resolves its copy on its own thread
    // The wide frame and its record handed to present(pixels,backdrop,fighters,record), Mk5Window::PresentSwap's: they come
    // back an older frame's, so the frame is composed again when next asked for; the record is not (draw_frame() after it
    // reads an older frame).
    template<class Present> void PresentWide(Present&& present){Composed();present(wide_presentation_,wide_backdrop_,wide_fighters_,draw_frame_,wide_emissive_);wide_stale=true;}
    void SavePpm(const std::filesystem::path&)const;
};
