#pragma once
#include "mk2_video.hpp"
#include "mk2_art.hpp"
#include "mk2_doors.hpp"
#include "mk2_select.hpp"
#include "../include/mk5_stage_bicubic.hpp"
#include "../include/mk5_projectiles.hpp"
#include "../include/mk5_hud_pens.hpp"
#include <bitset>
#include <climits>
#include <optional>
#include <utility>

namespace mk2 {
class Scanout {
    unsigned width_=0,height_=0,rows_=0;
    uint64_t frames_=0;
    bool collecting_=false;
    bool remastered_;
    bool scenery_visible_=false;
    bool fighter_capture_started_=false;
    std::bitset<289> display_enabled_;
    std::vector<uint32_t> work_,complete_;
    std::vector<uint32_t> blood_work_,presentation_;
    std::vector<size_t> blood_cover_;
    // The floor of this frame's stains (mk5_blood_shade.hpp): their first covered pens through each line's palette,
    // against their references; stains dim with it at the frame's end (palette fades), never brighten. fighter_blood_: pixels
    // whose actor underlay is a covered stain.
    mk5blood::Shade shade_,frame_shade_;
    std::vector<size_t> fighter_blood_;
    std::vector<uint32_t> backdrop_work_,backdrop_;
    // The Dead Pool's vents (mk2_vents.hpp, Remastered): the light shown in the holes of the grates. This line's by arcade
    // column (alpha 255: shown; alpha 0: in the backdrop, under what covers the hole; 0: none) and the light of the layer's
    // boxes by wide column (scratch of one Line call); vent_under_: the frame's holes with something drawn over them, as
    // triples (pixel, light, the hole's own colour), for the fighters' underlay at the frame's end.
    std::vector<uint32_t> vent_line_,vent_wide_line_,vent_under_;
    mk5presentation::FighterCapture fighter_work_;
    mk5presentation::FighterFrame fighters_;
    // Widescreen: every VRAM column of each line, the visible ones at the centre, from the shadow pass's wide layer when it
    // runs (BootVideo::EnableWide). Raw colours of the original scanout.
    mk5wide::Audit wide_audit_work_,wide_audit_;   // diagnostics, not state (mk5wide::Layer::debug)
    bool wide_on_=false;std::vector<uint32_t> wide_work_,wide_;uint64_t wide_added_work_=0,wide_added_=0,wide_centre_work_=0,wide_centre_=0;
    int wide_shift_work_=0,wide_shift_=0;bool wide_whole_work_=false,wide_whole_=false,wide_soft_work_=false;   // the frame's window offset; its wide camera is not the arcade's (mk5wide::Layer::whole)
    // Widescreen presentation (Remastered, W3): each wide pixel's arcade column, where its pen is the arcade's own at that
    // column (the world's x = L-56+d; a pixel of a screen-fixed draw, the layer's fixed mark, the HUD's x = L-56), so the
    // Remastered layers of that column apply; kRaw where
    // only the shadow pass has it (margins, fitted planes): its raw colour, as scenery; kBlank on a blanked line; kVent
    // where the layer shows a vent's light that the arcade column does not (its colour in wide_blood_); kUnder - x: arcade
    // column x, whose backdrop holds a vent's light under what covers the hole, where the layer has no grate behind the
    // pixel (a HUD pixel with the window offset): the backdrop gets the hole's own colour (in wide_blood_).
    static constexpr int16_t kRaw=-1,kBlank=-2,kVent=-3,kUnder=-4;
    bool wide_present_=false;std::vector<int16_t> wide_source_work_,wide_source_;
    std::vector<uint32_t> wide_blood_work_,wide_blood_;   // the floor stain on a kRaw pixel (0: none), dimmed as the frame's
    std::vector<uint32_t> wide_presentation_,wide_backdrop_;mk5presentation::FighterFrame wide_fighters_;
    // The draw record of the wide frame (mk5_draw_record.hpp), sampled with it; not state (a load drops the frame begun).
    mk5draw::Sampler draw_sampler_;mutable mk5draw::Frame draw_frame_;
    // The stage looks (mk5_look23.hpp, Remastered): the frame's, read at its first line (and again after a load); the arena
    // of the last frame read and its flat sky's brightest pen since it came (state, as MK1's).
    mk5look23::Frame look_;mutable mk5look23::Memo look_memo_;bool look_read_=false;mk5look23::Look look_was_=mk5look23::Look::none;uint8_t look_arena_=0;uint16_t look_sky_=0;
    // The moons' pictures from the user's ROM (made once, when their arena first shows: a cache, not state) and the frame's
    // sky colour under Pit II's old moon.
    std::array<mk5look23::Reduced,std::size(mk5look23::kMoonArts)> moon_pictures_;uint32_t moon_sky_=0;
    bool moon_look_=false;   // the frame's look is by place: a moon's picture, the Tower's light (an anchor may only place a look by row: the Tomb's)
    // The Tower's light (mk5look23::Moonlight): the camera's columns from the sheet's frame, and this line's light by the
    // arcade page's anchor (placed once a Line call, not once a pixel; rim null: no anchor). The layer's wall takes the
    // light of its own window (wide_centre, a layer column; INT_MIN: none): the layer fits the wall's plane to the wide
    // window, up to some 40 columns from the arcade's at the stage's ends (measured 18/12), its floor at the arcade's
    // column or near it (wide: a layer column's VRAM column, less its own).
    // The page shown's anchor boxes (BootVideo's). The Tower's and Kahn's stand at their last place on a page while the
    // arena's look holds: a round's change and the fight's end show the scenery's page with its anchor not drawn
    // (measured 18/12: 1 frame of the Tower's fight, 115 after Kahn's). Presentation, not state.
    mk5look23::MoonPages moons_,wide_moons_;std::array<std::optional<mk5look23::MoonBox>,4> held_;
    int tower_pan_=0;
    struct TowerLine{const mk5look23::MoonPages* boxes=nullptr;const uint16_t *rim=nullptr,*shaft=nullptr;int centre=0,shaft_centre=0,wide=0,wide_centre=INT_MIN;};
    mutable TowerLine tower_line_;
    static int TowerCentre(const mk5look23::MoonBox& box){const auto& m=mk5look23::kMoonArts[box.art];const int c=int(m.clear_x);return box.left+(box.flip_x?m.width-1-c:c);}
    void PlaceTower(const mk5look23::MoonPages& moons,const mk5look23::MoonPages& layer,unsigned line)const{
        tower_line_={&moons};
        for(const auto& box:layer[(line>>8)&1])if(mk5look23::kMoonArts[box.art].look==mk5look23::Look::tower){tower_line_.wide_centre=TowerCentre(box);break;}
        for(const auto& box:moons[(line>>8)&1]){const auto& m=mk5look23::kMoonArts[box.art];if(m.look!=mk5look23::Look::tower)continue;
            const int rows=box.At(0,line).second-int(m.clear_y);const auto& light=mk5look23::TowerLight();
            tower_line_.rim=light.Rim(rows);tower_line_.shaft=light.Shaft(rows);tower_line_.centre=TowerCentre(box);
            tower_line_.shaft_centre=tower_line_.centre+mk5look23::Moonlight::Lead(rows,tower_pan_);break;}
    }
    // Kahn's moon (round 3): this line's light and picture row by the anchor's box, the arcade page's and the layer's (glow
    // null: no anchor), placed once a Line call as the Tower's: the light reaches the whole sky.
    struct KahnLine{const mk5look23::MoonPages* boxes=nullptr;struct Side{const uint16_t* glow=nullptr;const float* picture=nullptr;int centre=0,left=0;unsigned side=0,light=0;uint32_t night=0;}arcade,layer;};
    mutable KahnLine kahn_line_;
    void PlaceKahn(unsigned line)const{
        kahn_line_={};kahn_line_.boxes=&moons_;
        for(auto [boxes,side]:{std::pair{&moons_,&kahn_line_.arcade},std::pair{&wide_moons_,&kahn_line_.layer}})for(const auto& box:(*boxes)[(line>>8)&1]){
            const auto& m=mk5look23::kMoonArts[box.art];if(m.look!=mk5look23::Look::coliseum)continue;
            const auto& picture=moon_pictures_[box.art];const int y=box.At(0,line).second;
            side->glow=mk5look23::KahnGlow().Row(y-int(m.clear_y));side->centre=box.left+int(m.clear_x);side->left=box.left+m.ox;side->side=picture.side;
            const float under=mk5look23::KahnHaze(y-int(m.clear_y))*look_.Fade(mk5look23::kPit2Sky);   // the sky a cloud there gives way to
            side->light=unsigned(under*1024+.5f);side->night=mk5look::Gradient(mk5look23::kBloodNight,rows_,height_,under);
            if(y>=m.oy&&y<m.oy+int(picture.side))side->picture=&picture.rgba[size_t(y-m.oy)*picture.side*4];
            break;}
    }
    // The emissives (mk5look23::kEmitKeys2 and kProjectiles2, HDR ARCADE): the frame's, read with the look under its fight gate (Original
    // too); per pixel, 1 over an emissive pen (Pit II's moon: where the new moon's picture covers); the last whole frame's
    // and the layer's (empty: none). Presentation only, not state.
    mk5look23::Emits emit_;std::vector<uint8_t> emissive_work_,emissive_,wide_emit_work_,wide_emit_,wide_emissive_;bool emissive_seen_=false;
    mk5look23::HudFrame hud_;   // the fight's HUD pens (Remastered; mk5look23::ReadHud): bits 1..7 of the mask
    mk5look23::HudFrame screen_;   // a chosen screen's text pens (Remastered; mk5look23::kScreens2): bits 4..7 of the mask
    // The looks of 20/12 by place (mk2_art.hpp): the frame's facts, each pixel's kind and its scenery's arcade colour (the
    // arcade frame's, and the layer's own in the margins). Presentation only, not state: a load shows one frame without them.
    std::vector<size_t> stars_;std::vector<mk5gore::Stain> gore_;   // the floor's stains of the frame being collected, then of the last one
    mk2art::Frame art_,art_done_;bool art_on_=false;std::vector<uint8_t> art_work_,art_complete_,wide_art_work_,wide_art_,wide_mask_;
    std::vector<uint32_t> raw_work_,raw_complete_,wide_raw_work_,wide_raw_,wide_under_;mk2art::Work art_cache_;
    mk2art::Shapes shapes_;mk2art::ShapePages art_boxes_,wide_art_boxes_;   // the nearer planes' pixels (made when their arena first shows) and the draws on the pages shown
    template<class Slot,class Word> void ReadArt(const BootVideo& video,Slot&& slot,Word&& word,unsigned page,unsigned column){
        using S=mk2art::Stage;S stage=mk2art::Of(look_.look);if(stages)mk2art::Making();
        if(stage==S::none)for(unsigned s=0;s<mk2::wide::kPaletteSlots;++s)for(const auto& k:mk2art::kKeys)if(slot(s)==k.palette)stage=k.stage;
        if(stage==S::none||!(stages>>(unsigned(stage)-1)&1))return;
        const auto& ram=*video.slot_ram;
        // After a fight the game clears its camera and reloads its palette table while the fight's last page still shows: that page keeps its facts.
        // The Tower's and the Armory's palettes go first, some frames earlier, and the Forest's, the Portal's, Kahn's Arena's, the Pit II's and the Lair's pages break up: from their second frame after the fight.
        const auto mode=ram[(mk2::wide::kMode-0x01000000)/16];const bool left=mode==3,fight=mode==2||mode==5;   // in a fight 0, 0 is a place, no cleared camera: the Portal's left end, in a jump
        if(art_.gpu&&art_.stage==stage&&((left&&art_.left&&(stage==S::tower||stage==S::forest||stage==S::armory||stage==S::portal||stage==S::kahn||stage==S::pit2||stage==S::lair))||(!fight&&!ram[(mk2::wide::kCameraX-0x01000000)/16]&&!ram[(mk2::wide::kCameraY-0x01000000)/16]))){++art_.tick;art_.held=art_on_=true;return;}
        art_.left=left;
        const auto inside=[&](uint32_t p){return p>=0xff800000u&&size_t(p-0xff800000u)/8+2*257<=video.wide_rom->size();};
        mk2art::Read(art_,stage,[&](unsigned s){const uint32_t p=slot(s);return inside(p)?p:0u;},word,[&](unsigned pen){return video.palette_ram[pen];},int(int16_t(ram[(mk2::wide::kCameraX-0x01000000)/16])));
        if(stage==S::lair&&!art_.gpu)return;
        if(stage==S::tower)for(const auto& box:(wide_present_?wide_moons_:moons_)[page&1])if(mk5look23::kMoonArts[box.art].look==look_.look){
            const int centre=wide_present_?TowerCentre(box):((TowerCentre(box)-int(column)+56)&511)-56;art_.from=centre-98;art_.to=centre+97;break;}
        if(stage==S::forest)mk2art::Moor(art_,(wide_present_?video.wide_shapes:video.shapes)[page&1],!wide_present_,[&](const mk2art::ShapeBox& b){return wide_present_?int(b.left):((int(b.left)-int(column)+100)&511)-100;});
        if(video.look_graphics)for(size_t k=0;k<shapes_.size();++k)if(const auto& s=mk2art::kShapes[k];s.stage==stage&&s.part!=mk2art::kOut&&shapes_[k][0].empty())
            mk2art::Keep(shapes_[k],s,mk5draw::Decode({s.source,0,s.width,s.height,s.command},*video.look_graphics).pixels);
        art_boxes_=video.shapes;wide_art_boxes_=video.wide_shapes;if(art_.gpu){art_boxes_={};wide_art_boxes_={};}art_on_=true;   // Carve reads parts, not layers
        // These two start from the arcade's colours alone and every pen of their old look is scenery: that look would be drawn over.
        if(stage==S::forest||(stage==S::tower&&art_.from!=INT_MIN)){look_={};moon_look_=false;}
    }
    mk2select::Follow select_;   // the select screen, painted by the window (mk2_select.hpp)
    void ShowSelect(mk5presentation::FighterFrame& f,const std::vector<uint32_t>& shown,unsigned width){
        if(!select_.See(shown.data(),width,height_))return;
        if(select_.now.light==0)f.layers.clear();
        auto& stage=f.dressing.stage;stage={};stage.arena=mk5select::kArena2;stage.tick=uint32_t(frames_);stage.select=select_.now;stage.colours=shown;stage.kinds.assign(shown.size(),0);
    }
    // Any other screen that shows a stage the window paints: the palettes alone name it, two of them with their own colours still (a stage's others may cycle).
    unsigned lone_=0;   // frames in a row with one of a stage's palettes alone
    template<class Slot,class Word> void ReadScene(const BootVideo& video,Slot&& slot,Word&& word){
        const auto own=[&](unsigned s){const uint32_t p=slot(s);return p>=0xff800000u&&size_t(p-0xff800000u)/8+2*257<=video.wide_rom->size()?p:0u;};
        unsigned found=0;const auto stage=mk2art::Named([&](unsigned s){const uint32_t p=own(s);return p&&video.PaletteShade(p,s)!=mk5draw::kNoFade?p:0u;},found);
        no_vents_=(mode_==kEndMode||mode_==kRoundMode+1)&&stage!=mk2art::Stage::deadpool;   // their boxes outlive its page: orange squares over the flashes of Kahn's end, and on the battle plan's first frame
        lone_=found==1?lone_+1:0;if(stage==mk2art::Stage::none||lone_>3||!(stages>>(unsigned(stage)-1)&1))return;
        const bool same=stage==art_.stage;   // its table is cleared a frame before its page goes: the slots keep what they held
        mk2art::Read(art_,stage,[&](unsigned s){const uint32_t p=own(s);return !p&&same&&!slot(s)?art_.palette[s]:p;},word,[&](unsigned pen){return video.palette_ram[pen];},int(int16_t((*video.slot_ram)[(mk2::wide::kCameraX-0x01000000)/16])));
        art_.left=false;if(!art_.gpu)return;if(lone_)art_.fresh=true;   // a frame or two of a page half drawn: dark
        art_boxes_={};wide_art_boxes_={};art_on_=true;
    }
    void ReadLook(const BootVideo& video,unsigned page,unsigned column){
        const auto was=std::exchange(look_was_,mk5look23::Look::none);moons_=video.moons;wide_moons_=video.wide_moons;
        look_read_=true;art_on_=false;mode_=0;no_vents_=false;door_slot_=-1;doors_work_={};look_={};emit_={};hud_={};screen_={};look_memo_.Begin();moon_look_=false;tower_pan_=0;tower_line_={};kahn_line_={};
        if(!video.slot_ram)return;
        const auto& ram=*video.slot_ram;
        const auto slot=[&](unsigned s)->uint32_t{const size_t i=(mk2::wide::kPaletteTable+s*mk2::wide::kPaletteEntry-0x01000000)/16;
            return s<mk2::wide::kPaletteSlots&&i+1<ram.size()?ram[i]|uint32_t(ram[i+1])<<16:0;};
        // Only the fight's modes (mk2_widescreen.hpp): the keys stay loaded on the title, the attract and the ending (11,
        // Kahn's death included: its white flashes would also hold the sky at white). shortcut: the attract's demo fights
        // go without the looks; upgrade with mk2::wide::Demo if the user wants them there.
        const size_t at=(mk2::wide::kMode-0x01000000)/16;
        const unsigned mode=at<ram.size()?ram[at]:0;mode_=mode;
        if(mode==mk2doors::kMode)for(unsigned s=0;s<mk2::wide::kPaletteSlots;++s)if(slot(s)==mk2doors::kTrim)door_slot_=int(s);
        const auto word=[&](uint32_t bit){const auto& rom=*video.wide_rom;const size_t at=(bit-0xff800000u)/8;return bit>=0xff800000u&&at+1<rom.size()?uint16_t(rom[at]|rom[at+1]<<8):uint16_t(0);};
        if(remastered_&&stages&&video.wide_rom&&!mk5stage::gpu_slow.load(std::memory_order_relaxed)&&(mk5stage::gpu_stages.load(std::memory_order_relaxed)>>(mk5select::kArena2-1)&1))
            select_.Read(mode,[&](uint32_t bit){return unsigned(uint16_t(ram[(bit-0x01000000)/16]));},word,video.look_graphics);
        else select_.now={};
        if(remastered_&&video.wide_rom)if(const auto* k=mk5look23::Screen(mk5look23::kScreens2,mode,slot)){
            screen_=mk5look23::ReadHud(k->rules,k->count,256,2,slot,word,[&](unsigned pen){return video.palette_ram[pen];},mk5look23::kScreenFade2);screen_.low=k->low;}
        if(!mk2::wide::Shifting(mode)&&!(mode<16&&(mk2::wide::kAfterModes>>mode&1))&&mode!=mk2::wide::kStageFinishMode){if(remastered_&&stages&&video.wide_rom)ReadScene(video,slot,word);return;}
        // A projectile's slot lights only while its colours are its ROM palette, exact or faded: the game loads other colours
        // under a stale pointer (09/12: the Battle Plan's portraits, blood specks after a fight).
        emit_=mk5look23::Emissive(mk5look23::kEmitKeys2,mk5look23::kEmitRules2,mk5look23::kProjectiles2,slot,
                                  [&](unsigned s,uint32_t p){return video.PaletteShade(p,s)!=mk5draw::kNoFade;});
        if(!remastered_||!video.wide_rom)return;
        const auto& rom=*video.wide_rom;
        hud_=mk5look23::ReadHud(mk5look23::kHud2,mk5look23::kHudBand2,2,slot,word,[&](unsigned pen){return video.palette_ram[pen];});
        // A slot's ROM palette as the table holds it (as the phase 0 probe read it: no test of a free slot), inside the ROM.
        look_=mk5look23::Read(mk5look23::kKeys2,mk5look23::kRules2,[&](unsigned s)->uint32_t{
                const uint32_t p=slot(s);
                return p>=0xff800000u&&size_t(p-0xff800000u)/8+2*257<=rom.size()?p:0;},
            word,
            [&](unsigned pen){return video.palette_ram[pen];},height_);
        look_was_=look_.look;const uint16_t sky=video.palette_ram[0x003f];
        if(uint8_t(look_.look)!=look_arena_||mk5look::Sum(sky)>mk5look::Sum(look_sky_)){look_arena_=uint8_t(look_.look);look_sky_=sky;}
        look_.Sky(sky,look_sky_);
        if(look_.look!=was)held_={};
        if(look_.look==mk5look23::Look::tower||look_.look==mk5look23::Look::coliseum){size_t k=page&1;
            for(auto* boxes:{&moons_[page&1],&wide_moons_[page&1]}){auto& held=held_[k];k+=2;
                const auto at=std::find_if(boxes->begin(),boxes->end(),[&](const mk5look23::MoonBox& b){return mk5look23::kMoonArts[b.art].look==look_.look;});
                if(at!=boxes->end())held=*at;else if(held)boxes->push_back(*held);}}
        if(video.look_graphics)for(size_t k=0;k<moon_pictures_.size();++k)
            if(mk5look23::kMoonArts[k].look==look_.look&&mk5look23::kMoonArts[k].picture.side){
                if(!moon_pictures_[k].side){moon_pictures_[k]=mk5look23::Reduce(mk5look23::kMoonArts[k].picture,*video.look_graphics,word);
                    if(look_.look==mk5look23::Look::coliseum)mk5look23::BloodMoon(moon_pictures_[k].rgba);}
                moon_look_=true;}
        // The Tomb's light stands on its scenery: the rows its anchor's draw on the page shown stands under its rest place.
        if(look_.look==mk5look23::Look::ember)for(const auto& box:moons_[page&1])if(mk5look23::kMoonArts[box.art].look==look_.look)
            look_.lift=((int(box.top)-int(page&1)*256-mk5look23::kMoonArts[box.art].oy+256)&511)-256;
        // The Tower's: the window's centre on the screen (off it too) against the sheet's.
        if(look_.look==mk5look23::Look::coliseum)moon_look_=true;   // by place with or without the picture (under a fighter too)
        if(look_.look==mk5look23::Look::tower){moon_look_=true;
            for(const auto& box:moons_[page&1])if(mk5look23::kMoonArts[box.art].look==look_.look){
                tower_pan_=((TowerCentre(box)-int(column)+56)&511)-56-mk5look23::kTowerCentre;break;}}
        moon_sky_=ExpandRgb555(video.palette_ram[mk5look23::kPit2Sky])&0xffffff;
        if(stages)ReadArt(video,slot,word,page,column);
        video.scenery_known=art_on_&&art_.gpu;
        if(video.scenery_known)for(unsigned s=0;s<128;++s){const uint8_t k=art_.parts[s*256+1];video.scenery_slots[s]=s==0||(k&&k!=mk2art::kShadeL);}   // slot 0: the page clear's pen
        if(art_on_&&art_.gpu)emit_.scene={};   // the window's scene says itself where it is lit (mk5_scanout.cpp): not the old sky, moon and lava under it
        art_.wait=mode==unsigned(mk2doors::kMode)&&door_slot_<0;
        if(stages&&!art_on_&&look_.look==mk5look23::Look::none)ReadScene(video,slot,word);
    }
    // A pen's look at this frame row (rgb: its live colour), 0xffRRGGBB; a moon over it by its anchor's box on the page at a
    // page line and column (the boxes' own columns). moon: set to 1 where a moon's box draws the pixel, 2 where its picture
    // covers it (the emissive mask follows the new moon, not the old pens).
    // Its front, inside the scanout's loops (pen: no 0x8000): a pen whose look is its own alone is one read of the memo;
    // only a pen a place can change enters the body (18/12: entering it cost more than the look itself).
    __attribute__((always_inline)) inline uint32_t Look(const mk5look23::MoonPages& moons,uint16_t pen,uint32_t rgb,unsigned line,int column,uint8_t* moon=nullptr)const{
        auto& x=look_memo_.At(look_,pen);const auto cls=x.cls;
        if(tower_line_.rim&&cls>=mk5look23::kStone)return TowerLit(x,moons,pen,rgb,column);
        if(kahn_line_.boxes&&(cls==mk5look23::kSky||cls==mk5look23::kHaze))return KahnLit(moons,pen,rgb,column);
        if(kahn_line_.boxes&&cls==mk5look23::kRamp)return KahnCloud(moons,pen,rgb,column);
        if(!moon_look_||cls==mk5look23::kPlain||look_.look==mk5look23::Look::tower||
           (look_.look==mk5look23::Look::coliseum&&cls!=mk5look23::kSky&&cls!=mk5look23::kHaze))return look_memo_.Pen(look_,pen,rgb,rows_)|0xff000000u;
        return Placed(moons,pen,rgb,line,column,moon);
    }
    // The Tower's room under the window's light (x: the pen's entry, of the room's classes): one read of the memo a pixel.
    __attribute__((always_inline)) inline uint32_t TowerLit(mk5look23::Memo::Entry& x,const mk5look23::MoonPages& moons,uint16_t pen,uint32_t rgb,int column)const{
        if(!x.coloured||x.rgb!=rgb)look_memo_.Fill(look_,x,pen,rgb,rows_,0);
        using L=mk5look23::Moonlight;const bool layer=&moons!=tower_line_.boxes;const int wide=layer?tower_line_.wide:0;   // column: the layer's or VRAM's
        const int wall=layer&&tower_line_.wide_centre!=INT_MIN?tower_line_.wide_centre:tower_line_.centre-wide;
        const unsigned light=x.cls==mk5look23::kFloor?tower_line_.shaft[std::min(std::abs(column+wide-tower_line_.shaft_centre),L::kReach-1)]
            :tower_line_.rim[std::min(std::abs(column-wall),L::kWidth-1)*2+(x.cls==mk5look23::kGold)];
        return mk5look23::Shine(look_memo_.base[pen&0x7fff],light)|0xff000000u;
    }
    // Kahn's sky (a sky or haze pen): the night at this row (the memo's) plus the moon's light, the moon over both; all at
    // the pen's own light. The moon's blend stays out of line: the loop's part is whole numbers.
    __attribute__((always_inline)) inline uint32_t KahnLit(const mk5look23::MoonPages& moons,uint16_t pen,uint32_t rgb,int column)const{
        uint32_t c=look_memo_.Pen(look_,pen,rgb,rows_);const auto& s=&moons!=kahn_line_.boxes?kahn_line_.layer:kahn_line_.arcade;
        if(s.glow){const unsigned light=look_memo_.base[pen&0x7fff];
            c=mk5look23::Glowed(c,s.glow[std::min(std::abs(column-s.centre),mk5look23::BloodGlow::kWidth-1)],light);
            if(const unsigned x=unsigned(column-s.left);s.picture&&x<s.side&&s.picture[size_t(x)*4+3]>0)c=KahnMoon(c,s.picture+size_t(x)*4,light);}
        return c|0xff000000u;
    }
    // A cloud under the moon's picture shows the moon, and around it the clouds give way to the lit sky, back whole some 45 px
    // out (19/12 and 21/12: a dark cloud on the disc, then one touching it, read as defects).
    __attribute__((always_inline)) inline uint32_t KahnCloud(const mk5look23::MoonPages& moons,uint16_t pen,uint32_t rgb,int column)const{
        const uint32_t c=look_memo_.Pen(look_,pen,rgb,rows_)|0xff000000u;const auto& s=&moons!=kahn_line_.boxes?kahn_line_.layer:kahn_line_.arcade;
        const unsigned glow=s.glow?s.glow[std::min(std::abs(column-s.centre),mk5look23::BloodGlow::kWidth-1)]:0;
        return glow>mk5look23::kCloudWhole?KahnClear(c,s,glow,column)|0xff000000u:c;
    }
    __attribute__((noinline)) static uint32_t KahnClear(uint32_t c,const KahnLine::Side& s,unsigned glow,int column){
        const uint32_t sky=mk5look23::Glowed(s.night,glow,s.light);
        if(const unsigned x=unsigned(column-s.left);s.picture&&x<s.side&&s.picture[size_t(x)*4+3]>0)return KahnMoon(sky,s.picture+size_t(x)*4,s.light);
        const float t=std::min(float(glow-mk5look23::kCloudWhole)/float(mk5look23::kCloudGone-mk5look23::kCloudWhole),1.f);
        const auto mix=[&](unsigned at){const float a=float(c>>at&255);return a+(float(sky>>at&255)-a)*t;};return mk5look23::Pack(mix(16),mix(8),mix(0));}
    __attribute__((noinline)) static uint32_t KahnMoon(uint32_t c,const float* q,unsigned light){const float a=q[3]/255,l=float(light)/1024;
        return mk5look23::Pack(float(c>>16&255)*(1-a)+q[0]*l,float(c>>8&255)*(1-a)+q[1]*l,float(c&255)*(1-a)+q[2]*l);}
    __attribute__((noinline)) uint32_t Placed(const mk5look23::MoonPages& moons,uint16_t pen,uint32_t rgb,unsigned line,int column,uint8_t* moon=nullptr)const{
        if(tower_line_.rim&&!(pen&0x8000))if(auto& x=look_memo_.At(look_,pen);x.cls>=mk5look23::kStone)return TowerLit(x,moons,pen,rgb,column);
        if(kahn_line_.boxes&&!(pen&0x8000)){const auto cls=look_memo_.Of(look_,pen);
            if(cls==mk5look23::kSky||cls==mk5look23::kHaze)return KahnLit(moons,pen,rgb,column);
            if(cls==mk5look23::kRamp)return KahnCloud(moons,pen,rgb,column);}
        uint32_t c=look_memo_.Pen(look_,pen,rgb,rows_);
        if(!moon_look_||look_.look==mk5look23::Look::tower||look_.look==mk5look23::Look::coliseum)return c|0xff000000u;   // no moon in this arena (the Tower's window, its room with no anchor on the page): the pen's look alone
        const mk5look23::Class cls=look_memo_.Of(look_,pen);
        if(cls!=mk5look23::kPlain)for(const auto& box:moons[(line>>8)&1]){
            const auto& m=mk5look23::kMoonArts[box.art];const auto& picture=moon_pictures_[box.art];
            if(m.look!=look_.look||!picture.side)continue;
            const auto [x,y]=box.At(column,line);
            const bool in=x>=m.ox&&y>=m.oy&&x<m.ox+picture.side&&y<m.oy+picture.side;
            if(!in&&!mk5look23::Near(m,x,y))continue;   // most of the sky: past Clears' and Glow's reach
            const float d2=mk5look23::Distance2(m,x,y);const bool clear=mk5look23::Clears(m,cls,d2);
            const float glow=clear||cls==mk5look23::kSky?mk5look23::Glow(box.art,d2):0.f;   // the moon's light, on the sky only
            if(!clear&&!glow&&!in)continue;
            if(moon)*moon=in&&picture.rgba[(size_t(y-m.oy)*picture.side+size_t(x-m.ox))*4+3]>0?2:1;
            c=mk5look23::OverMoon(m,picture,x,y,clear?moon_sky_:c,look_.key,glow*look_.key);break;
        }
        return c|0xff000000u;
    }
    void ComposeWide(const mk5gore::Stamp* stamps=nullptr){
        const size_t n=size_t(kWideWidth)*height_;const int move=int(kWideWidth-width_)/2-wide_shift_;
        const bool backdrop=!backdrop_.empty(),fighters=fighters_.serial!=0,fighter_backdrop=fighters&&!fighters_.backdrop.empty();
        // Every pixel of each layer is written below: sized, not cleared.
        wide_presentation_.resize(n);wide_backdrop_.resize(backdrop?n:0);
        auto& f=wide_fighters_;f.serial=fighters_.serial;f.layers.clear();f.dressing.stage.arena=0;
        f.underlay.resize(fighters?n:0);f.backdrop.resize(fighter_backdrop?n:0);f.opaque_order.resize(fighters?n:0);f.covered.resize(fighters?n:0);
        // Plain pointers: the loop's stores cannot move the layers.
        const int16_t* sources=wide_source_.data();const uint32_t *raws=wide_.data(),*bloods=wide_blood_.data(),*shown_from=presentation_.data(),
            *backdrop_from=backdrop_.data(),*underlay_from=fighters_.underlay.data(),*fighter_backdrop_from=fighters_.backdrop.data();
        const uint64_t* order_from=fighters_.opaque_order.data();const uint8_t* covered_from=fighters_.covered.data();
        uint32_t *shown_to=wide_presentation_.data(),*backdrop_to=wide_backdrop_.data(),*underlay_to=f.underlay.data(),*fighter_backdrop_to=f.backdrop.data();
        uint64_t* order_to=f.opaque_order.data();uint8_t* covered_to=f.covered.data();
        // The emissive mask (HDR ARCADE): the arcade frame's by column, the layer's elsewhere; none when neither has one.
        const bool arcade_lit=emissive_.size()==size_t(width_)*height_,layer_lit=wide_emit_.size()==n;
        wide_emissive_.assign(arcade_lit||layer_lit?n:0,0);
        for(size_t y=0;y<height_;++y)for(size_t x=0,line=y*width_;x<kWideWidth;){   // line: the arcade frame's
            const size_t i=y*kWideWidth+x;const int source=sources[i];
            if(source>=0){   // arcade columns in a row (a frame's whole centre, most of the time) are copied as one run
                size_t run=1;while(x+run<kWideWidth&&sources[i+run]==source+int(run))++run;
                const size_t a=line+size_t(source);
                std::copy_n(shown_from+a,run,shown_to+i);if(backdrop)std::copy_n(backdrop_from+a,run,backdrop_to+i);
                if(arcade_lit)std::copy_n(emissive_.data()+a,run,wide_emissive_.data()+i);
                if(fighters){std::copy_n(underlay_from+a,run,underlay_to+i);std::copy_n(order_from+a,run,order_to+i);std::copy_n(covered_from+a,run,covered_to+i);
                    if(fighter_backdrop)std::copy_n(fighter_backdrop_from+a,run,fighter_backdrop_to+i);}
                x+=run;continue;
            }
            if(source<=kUnder){
                const size_t a=line+size_t(kUnder-source);const uint32_t hole=bloods[i];
                shown_to[i]=shown_from[a];if(backdrop)backdrop_to[i]=(backdrop_from[a]&~0xffffffu)|hole;if(arcade_lit)wide_emissive_[i]=emissive_[a];
                if(fighters){underlay_to[i]=underlay_from[a];order_to[i]=order_from[a];covered_to[i]=covered_from[a];
                    if(fighter_backdrop)fighter_backdrop_to[i]=(fighter_backdrop_from[a]&~0xffffffu)|hole;}
                ++x;continue;
            }
            const bool vent=source==kVent;   // a vent's light: scenery, as the hole it fills
            const uint32_t raw=vent?bloods[i]:raws[i],blood=!vent&&bloods[i]?frame_shade_.Apply(bloods[i]):0,shown=blood?blood:raw;
            const uint32_t scenery=(source==kRaw||vent)&&!blood?(raw&0xffffff)|mk5stage::scenery:0;
            shown_to[i]=shown;if(backdrop)backdrop_to[i]=scenery;if(layer_lit)wide_emissive_[i]=wide_emit_[i]&&!blood;
            if(fighters){underlay_to[i]=shown&0xffffff;order_to[i]=UINT64_MAX;covered_to[i]=0;if(fighter_backdrop)fighter_backdrop_to[i]=scenery;}
            ++x;
        }
        if(backdrop)mk5wide::SeamBackdrop(sources,shown_to,backdrop_to,kWideWidth,height_);
        if(fighter_backdrop)mk5wide::SeamBackdrop(sources,underlay_to,fighter_backdrop_to,kWideWidth,height_);
        if(fighters)for(auto layer:fighters_.layers){layer.x+=move;f.layers.push_back(std::move(layer));}   // the fighters are world
        if(art_done_&&art_complete_.size()==size_t(width_)*height_&&wide_art_.size()==n){   // the looks by place: the kinds as the pixels came
            wide_mask_.resize(n);wide_under_.resize(n);
            for(size_t y=0;y<height_;++y)for(size_t x=0,line=y*width_;x<kWideWidth;){
                const size_t i=y*kWideWidth+x;const int source=sources[i];size_t run=1;
                const bool arcade=source>=0||source<=kUnder;   // copied by runs, as above: arcade columns in a row, or the layer's own pixels
                if(source>=0)while(x+run<kWideWidth&&sources[i+run]==source+int(run))++run;else if(!arcade)while(x+run<kWideWidth&&sources[i+run]<0&&sources[i+run]>kUnder)++run;
                const size_t a=arcade?line+size_t(source>=0?source:kUnder-source):i;
                std::copy_n((arcade?art_complete_:wide_art_).data()+a,run,wide_mask_.data()+i);std::copy_n((arcade?raw_complete_:wide_raw_).data()+a,run,wide_under_.data()+i);x+=run;
            }
            // Under a fighter or his shadow the layer's own scenery: its planes may stand off the arcade's.
            if(art_done_.gpu)for(size_t i=0;i<n;++i)if(sources[i]>=0)if(const uint8_t shown=wide_mask_[i]&15;(!shown||shown==mk2art::kShadeL)&&wide_art_[i]>>4){
                wide_mask_[i]=uint8_t(shown|(wide_art_[i]&0xf0));wide_under_[i]=wide_raw_[i];}
            mk2art::Apply(art_done_,{wide_presentation_.data(),backdrop?wide_backdrop_.data():nullptr,fighters?f.underlay.data():nullptr,fighter_backdrop?f.backdrop.data():nullptr,
                wide_mask_.data(),kWideWidth,height_,art_done_.cam+wide_shift_,fighters?f.covered.data():nullptr},wide_under_.data(),art_cache_);
            if(art_done_.gpu){if(stamps)Bleed(stamps,int(kWideWidth-width_)/2-wide_shift_);f.dressing.stage=art_cache_.stage;}
        }
    }
    // The stage's floor blood (mk5_gore.hpp). The fight over, the game drops its stains before the page: the last ones stay.
    void Bleed(const mk5gore::Stamp* stamps,int move){
        auto& s=art_cache_.stage;if(!s.arena||(art_done_.held&&gore_.empty()))return;
        s.gore=!gore_.empty();if(!s.gore)return;
        auto stains=gore_;for(auto& g:stains)g.x=int16_t(g.x+move);
        mk5gore::Pour(s.colours,unsigned(s.colours.size()/height_),height_,stains,stamps);
    }
    // The continue's doors over the wide frame (mk2_doors.hpp): each frame after a fight is kept until they come in.
    mk2doors::Doors doors_work_;mk2doors::Picture before_doors_;int door_slot_=-1;unsigned mode_=0;
    void CloseDoors(){
        if(!remastered_||mode_!=unsigned(mk2doors::kMode)){before_doors_={};return;}
        if(!doors_work_){before_doors_={wide_presentation_,wide_backdrop_,wide_emissive_,wide_fighters_,draw_frame_};return;}
        if(doors_work_==mk2doors::kRest){wide_fighters_.dressing.stage.arena=0;return;}   // shut: nothing of the fight is seen
        if(!before_doors_)return;
        if(before_doors_.record.serial)before_doors_.record.Resolve();
        ++before_doors_.fighters.dressing.stage.tick;   // the painted stage goes on moving
        mk2doors::Picture now{std::move(wide_presentation_),std::move(wide_backdrop_),std::move(wide_emissive_),std::move(wide_fighters_),std::move(draw_frame_)};
        mk2doors::Close(before_doors_,now,doors_work_,wide_soft_,frames_);
        wide_presentation_=std::move(now.shown);wide_backdrop_=std::move(now.backdrop);wide_emissive_=std::move(now.lit);wide_fighters_=std::move(now.fighters);draw_frame_=std::move(now.record);
    }
    // Between two rounds the game shows a page it is still drawing, for a frame (the one after the mode turns 6): half the scenery,
    // narrow, in the arcade's colours; and leaving the last one, the fight's page once more with its palettes' table cleared, so that
    // no stage is named, and somebody's fall under the Pit II's bridge. The frame before stays instead. The stage's first one is dark already (Frame::fresh).
    static constexpr unsigned kRoundMode=6,kEndMode=11;mk2doors::Picture round_;
    void HoldRound(const BootVideo& video){
        if(!remastered_||!video.slot_ram){round_={};return;}
        const unsigned next=(*video.slot_ram)[(mk2::wide::kMode-0x01000000)/16];const bool painted=art_done_&&!art_done_.fresh;
        auto& shown=wide_present_?wide_presentation_:presentation_;auto& backdrop=wide_present_?wide_backdrop_:backdrop_;auto& lit=wide_present_?wide_emissive_:emissive_;auto& fighters=wide_present_?wide_fighters_:fighters_;
        const bool bare=!art_done_||(art_done_.gpu&&!art_done_.fresh&&!fighters.dressing.stage.arena);   // nothing of a stage on the page
        const size_t from=wide_present_?mk5wide::kWideMargin:0,width=wide_present_?kWideWidth:width_;bool flash=false;
        if(bare&&art_done_&&mode_!=kEndMode){   // a finisher's flash, the scenery hidden: one colour over the whole window, not the arcade's moon and soft sides
            const uint32_t plain=shown[size_t(height_/2)*width+width/2]&0xffffff;size_t n=0;   // the moon and its glow are some 6% of it
            for(size_t y=0;y<height_;++y)for(size_t x=from;x<width-from;++x)n+=(shown[y*width+x]&0xffffff)==plain;
            if((flash=n*8>=(width-2*from)*height_*7&&(!fighters.serial||std::find(fighters.covered.begin(),fighters.covered.end(),1)==fighters.covered.end()))){
                std::fill(shown.begin(),shown.end(),plain|0xff000000u);std::fill(backdrop.begin(),backdrop.end(),0u);std::fill(lit.begin(),lit.end(),uint8_t(0));fighters.serial=0;draw_frame_={};}
        }
        if(round_&&mode_!=kEndMode&&(bare?!flash:painted&&(mode_==kRoundMode||mode_==kRoundMode+1))){Again(round_,shown,backdrop,lit,fighters);return;}   // it may be in the next mode by then
        round_={};if(painted&&!bare&&(next==kRoundMode||next==mk2::wide::kStageFinishMode||next!=mode_))round_={shown,backdrop,lit,fighters,wide_present_?draw_frame_:mk5draw::Frame{}};
    }
    // Kahn's end (mode 11): he goes through every arena, a white flash before each, then the next one's page of one colour,
    // then its scenery. Three things of the arcade's would show between the painted stages: the flash's soft sides, the
    // page the game is still wiping (a frame of scraps: the one before stays), and the colour of the page (its sky's).
    mk2doors::Picture end_;bool no_vents_=false;
    template<class Touched> bool PlainSides(Touched&& touched){
        constexpr size_t W=kWideWidth,M=mk5wide::kWideMargin;if(!remastered_||mode_!=kEndMode)return false;
        const uint32_t plain=wide_work_[size_t(height_/2)*W+M];size_t n=0;if(!(plain&0xffffff))return false;
        for(size_t y=0;y<height_;++y)n+=(wide_work_[y*W+M]==plain)+(wide_work_[(y+1)*W-1-M]==plain);
        if(n*4<size_t(height_)*2*3)return false;
        for(size_t y=0;y<height_;++y)for(size_t k=0;k<M;++k)for(const size_t i:{y*W+k,(y+1)*W-1-k}){wide_work_[i]=plain;touched(i);}
        return true;
    }
    void KahnsEnd(){
        if(!remastered_||!stages||mode_!=kEndMode){end_={};return;}
        auto& shown=wide_present_?wide_presentation_:presentation_;auto& backdrop=wide_present_?wide_backdrop_:backdrop_;auto& lit=wide_present_?wide_emissive_:emissive_;auto& fighters=wide_present_?wide_fighters_:fighters_;
        if(art_done_&&(!art_done_.gpu||fighters.dressing.stage.arena)){if(art_done_.gpu&&!art_done_.fresh)end_={shown,backdrop,lit,fighters,wide_present_?draw_frame_:mk5draw::Frame{}};else end_={};return;}
        const uint32_t plain=shown[shown.size()/2]&0xffffff;size_t n=0;for(const uint32_t c:shown)n+=(c&0xffffff)==plain;
        if(!plain||n*5<shown.size()*2){if(end_&&n<shown.size()){Again(end_,shown,backdrop,lit,fighters);return;}}
        end_={};if(!(mk5stage::gpu_stages.load(std::memory_order_relaxed)>>(mk5stage::kStages2+unsigned(mk2art::Stage::kahn)-1)&1))return;
        struct Page{uint32_t was,now;};static constexpr Page pages[]={{0x6b426b,0xa86a4c},{0x182908,0x46180e}};   // Kahn's sky, the Dead Pool's wall
        for(const Page& p:pages){
            const auto swap=[&](std::vector<uint32_t>& v){for(uint32_t& c:v)if((c&0xffffff)==p.was)c=(c&~0xffffffu)|p.now;};
            if(std::find_if(shown.begin(),shown.end(),[&](uint32_t c){return (c&0xffffff)==p.was;})==shown.end())continue;
            swap(shown);swap(backdrop);swap(fighters.underlay);swap(fighters.backdrop);}
    }
    // A kept frame in place of this one.
    template<class A,class B,class C,class D> void Again(mk2doors::Picture& kept,A& shown,B& backdrop,C& lit,D& fighters){
        shown=std::move(kept.shown);backdrop=std::move(kept.backdrop);lit=std::move(kept.lit);fighters=std::move(kept.fighters);if(fighters.serial)fighters.serial=frames_;
        if(draw_frame_.serial&&kept.record.serial){kept.record.serial=draw_frame_.serial;kept.record.contexts=std::move(draw_frame_.contexts);draw_frame_=std::move(kept.record);}
        kept={};
    }
    // Save-state value fields; remastered_ is the edition, checked by the file header.
    template<class A> friend void Fields(A& a,Scanout& s){
        auto enabled=s.display_enabled_.to_string();
        a(s.width_,s.height_,s.rows_,s.frames_,s.collecting_,s.scenery_visible_,s.fighter_capture_started_,enabled,
          s.work_,s.complete_,s.blood_work_,s.presentation_,s.blood_cover_,s.backdrop_work_,s.backdrop_,
          s.fighter_work_,s.fighters_,s.shade_,s.frame_shade_,s.fighter_blood_,s.vent_under_,s.look_arena_,s.look_sky_);
        if constexpr(A::reading){s.display_enabled_=std::bitset<289>(enabled);s.look_read_=false;}
        s.WideFields(a);
    }
    // Widescreen state (W4), kept when the session captures the wide layer (as BootVideo::WideFields): the composed frame
    // is not state, ComposeWide makes it again from the rest.
    template<class A> void WideFields(A& a){
        const bool enabled=wide_on_;bool present=enabled;a(present);
        if(present)a(wide_work_,wide_,wide_added_work_,wide_added_,wide_centre_work_,wide_centre_,wide_source_work_,wide_source_,wide_blood_work_,wide_blood_,
                     wide_shift_work_,wide_shift_,wide_whole_work_,wide_whole_);
        if constexpr(A::reading){
            draw_sampler_.valid=false;
            const size_t n=size_t(kWideWidth)*height_;
            if(!enabled){wide_work_.clear();wide_.clear();wide_source_work_.clear();wide_source_.clear();wide_blood_work_.clear();wide_blood_.clear();}
            else if(!present){   // a state saved without widescreen: blank wide frames until the next one completes
                wide_work_.assign(n,0xff000000);wide_=wide_work_;
                wide_added_work_=wide_added_=wide_centre_work_=wide_centre_=0;
                if(wide_present_){wide_source_work_.assign(n,kBlank);wide_source_=wide_source_work_;wide_blood_work_.assign(n,0);wide_blood_=wide_blood_work_;}
            }
            if(wide_present_&&wide_.size()==n&&wide_source_.size()==n&&wide_blood_.size()==n&&presentation_.size()==size_t(width_)*height_)ComposeWide();
        }
    }
public:
    explicit Scanout(bool remastered=false):remastered_(remastered){}
    bool remastered() const { return remastered_; }
    uint32_t stages=0;   // the stage looks of 20/12 shown, one bit an arena (mk2art::Stage - 1; MK2_DARK_STAGES, the launcher's darkstages; absent: none)
    unsigned width() const { return width_; }
    unsigned height() const { return height_; }
    uint64_t frames() const { return frames_; }
    const std::vector<uint32_t>& pixels() const { return complete_; }
    const std::vector<uint32_t>& presentation() const { return remastered_?presentation_:complete_; }
    const std::vector<uint32_t>& backdrop_pixels() const { return backdrop_; }
    const std::vector<uint8_t>& emissive() const { return emissive_; }   // per pixel, 1 over an emissive pen (HDR ARCADE; empty: none)
    const mk5presentation::FighterFrame& fighter_frame() const { return fighters_; }
    const mk5blood::Shade& blood_shade() const { return frame_shade_; }   // the last complete frame's
    static constexpr unsigned kWideWidth=mk5wide::kLayerWidth;   // the 16:9 layer (mk5_wide.hpp)
    void EnableWide(){wide_on_=true;}
    bool wide_whole()const{return wide_whole_;}   // the last complete frame's wide camera is not the arcade's (offset window, held far plane)
    int wide_shift()const{return wide_shift_;}     // its window offset: arcade column x is wide column x+67-shift
    const std::vector<uint32_t>& wide_pixels() const { return wide_; }
    const mk5wide::Audit& wide_audit() const { return wide_audit_; }   // the last complete frame's margins (Layer::debug)   // kWideWidth x height(), the last complete frame
    uint64_t wide_centre() const { return wide_centre_; }   // its visible pixels that differ from VRAM (0 when exact)
    bool wide_soft() const { return wide_soft_; }   // the last complete frame has soft sides (diagnostics, not state)
    bool wide_soft_=false;
    // Its visible pixels the background continuation filled where the arcade leaves its edge columns in the page clear's pen
    // (mk5wide::Layer::edge_fill; not counted in wide_centre).
    uint64_t wide_added() const { return wide_added_; }   // its margin pixels the shadow drew beyond the arcade's own spill
    // Widescreen presentation (Remastered): the frame, backdrop and fighter layers over kWideWidth columns.
    void EnableWidePresentation(){wide_on_=true;wide_present_=remastered_;}
    bool wide_presentation_enabled() const { return wide_present_; }
    const std::vector<uint32_t>& wide_presentation() const { return wide_presentation_; }
    const std::vector<uint32_t>& wide_backdrop_pixels() const { return wide_backdrop_; }
    const mk5presentation::FighterFrame& wide_fighter_frame() const { return wide_fighters_; }
    const mk5draw::Frame& draw_frame() const { draw_frame_.Resolve(); return draw_frame_; }   // the last complete wide frame's draw record (serial 0: none)
    const mk5draw::Frame& draw_record() const { return draw_frame_; }   // the same as sampled (mk5draw::Frame::raw): the window resolves its copy on its own thread
    // The wide frame and its record handed to present(pixels,backdrop,fighters,record), Mk5Window::PresentSwap's: they come
    // back an older frame's until the next frame (or a load) composes them; the record is not (draw_frame() after it reads
    // an older frame).
    template<class Present> void PresentWide(Present&& present) { present(wide_presentation_, wide_backdrop_, wide_fighters_, draw_frame_, wide_emissive_); }
    // Sample live memory before DPYADR advances; never rebuild past rows from final VRAM.
    void Line(const BoardBootControls& board, const BootVideo& video) {
        const auto& io=board.io;
        if (io[1]>=io[2] || io[2]>io[3]+1 || io[5]>=io[6] || io[6]>io[7]+1 ||
            io[3]!=252 || io[7]!=288 || (io[8]&0x6000)!=0x6000 ||
            video.vram.size()!=524288 || video.palette_ram.size()!=32768)
            throw std::runtime_error("MK2 scanout outside supported T-unit geometry or memory");
        const unsigned width=2u*(io[2]-io[1]),height=io[6]-io[5];
        if (width_ && (width_!=width || height_!=height))
            throw std::runtime_error("MK2 scanout geometry changed during collection");
        if (!width_) {
            width_=width;height_=height;work_.resize(size_t(width)*height);
            if(remastered_)blood_work_.resize(work_.size());
            if(wide_on_)wide_work_.resize(size_t(kWideWidth)*height);
            if(wide_present_){wide_source_work_.resize(size_t(kWideWidth)*height);wide_blood_work_.resize(size_t(kWideWidth)*height);}
        }
        if (board.vcount==io[6]) {
            if (collecting_ && rows_==height_) {
                complete_=work_;
                if(emissive_seen_)emissive_=emissive_work_;else emissive_.clear();
                if(wide_on_&&wide_soft_work_&&wide_work_.size()==size_t(kWideWidth)*height_){   // a menu's soft sides (mk5wide::SoftMargins)
                    // A picture that ends short of the arcade's edge on a straight edge has its soft side start where it
                    // ends (mk5wide::StraightEnd): no black bar between the two.
                    const auto touched=[&](size_t i){if(wide_present_){wide_source_work_[i]=kRaw;wide_blood_work_[i]=0;}if(!wide_emit_work_.empty())wide_emit_work_[i]=0;
                                             if(draw_sampler_.valid)draw_sampler_.Generated(i);};
                    if(!PlainSides(touched))mk5wide::SoftMargins(wide_work_.data(),height_,mk5wide::StraightEnd(wide_work_.data(),height_,mk5wide::kSoftSkip),touched);
                }
                if(wide_on_){wide_=wide_work_;wide_audit_=wide_audit_work_;wide_added_=wide_added_work_;wide_centre_=wide_centre_work_;
                    wide_shift_=wide_shift_work_;wide_whole_=wide_whole_work_;wide_soft_=wide_soft_work_;}
                if(remastered_){
                    for(const auto pixel:blood_cover_)blood_work_[pixel]=shade_.Apply(blood_work_[pixel]);
                    presentation_=blood_work_;
                    frame_shade_=shade_;
                }
                if(scenery_visible_)backdrop_=backdrop_work_;
                else backdrop_.clear();
                ++frames_;
                if(draw_sampler_.valid){video.WideFades(draw_sampler_.work.fade);video.WideExact(draw_sampler_.work);}
                if(draw_sampler_.valid&&!draw_sampler_.work.stain.empty()){   // F4: the stains' pictures, their place among the draws, a fade
                    draw_sampler_.work.stains=video.StainPictures();draw_sampler_.work.stain_order=video.BloodOrder();draw_sampler_.work.stain_shade=shade_.Factor();}
                draw_sampler_.Complete(video.wide.book,frames_,draw_frame_,video.WideContexts(),video.wide.fight);   // serial 0 when the frame has no record (begun before a load)
                if(fighter_capture_started_){
                    fighter_work_.Complete(frames_,fighters_);
                    if(fighters_.serial)for(const auto pixel:fighter_blood_)
                        if(fighters_.covered[pixel])fighters_.underlay[pixel]=shade_.Apply(fighters_.underlay[pixel]);
                    if(fighters_.serial)for(size_t k=0;k+2<vent_under_.size();k+=3){   // a vent's hole under a fighter shows its light
                        const size_t pixel=vent_under_[k];const uint32_t light=vent_under_[k+1]&0xffffff,hole=vent_under_[k+2];
                        if(!fighters_.covered[pixel]||fighters_.underlay[pixel]!=hole)continue;
                        fighters_.underlay[pixel]=light;
                        if(!fighters_.backdrop.empty()&&(fighters_.backdrop[pixel]&0xffffff)==hole)
                            fighters_.backdrop[pixel]=(fighters_.backdrop[pixel]&~0xffffffu)|light;
                    }
                    if(fighters_.serial)for(const size_t pixel:stars_)fighters_.opaque_order[pixel]=0;   // a splash's star is no pixel there: the feet it covered show
                    // Persistent blood can cover actor texels retained on the page.
                    if(fighters_.serial&&!(art_on_&&art_.gpu))for(const auto pixel:blood_cover_){
                        fighters_.opaque_order[pixel]=UINT64_MAX;
                        fighters_.covered[pixel]=0;
                        fighters_.underlay[pixel]=blood_work_[pixel]&0xffffff;
                        if(!fighters_.backdrop.empty())fighters_.backdrop[pixel]&=~mk5stage::scenery;
                    }
                }
                fighters_.dressing.stage.arena=0;
                if(art_on_&&art_work_.size()==complete_.size()){art_done_=art_;art_complete_.swap(art_work_);raw_complete_.swap(raw_work_);}
                else art_done_.stage=mk2art::Stage::none;
                if(wide_present_){wide_source_=wide_source_work_;wide_blood_=wide_blood_work_;wide_emit_=wide_emit_work_;wide_art_.swap(wide_art_work_);wide_raw_.swap(wide_raw_work_);ComposeWide(video.Stamps());CloseDoors();if(select_.now)ShowSelect(wide_fighters_,wide_presentation_,kWideWidth);}
                else if(art_done_){const bool fighters=fighters_.serial!=0;   // 4:3: over the arcade frame itself
                    mk2art::Apply(art_done_,{presentation_.data(),backdrop_.empty()?nullptr:backdrop_.data(),fighters?fighters_.underlay.data():nullptr,fighters&&!fighters_.backdrop.empty()?fighters_.backdrop.data():nullptr,
                        art_complete_.data(),width_,height_,art_done_.cam,fighters?fighters_.covered.data():nullptr},raw_complete_.data(),art_cache_);
                    if(art_done_.gpu){Bleed(video.Stamps(),0);fighters_.dressing.stage=art_cache_.stage;}}
                if(!wide_present_&&select_.now)ShowSelect(fighters_,presentation_,width_);
                HoldRound(video);
                KahnsEnd();
            }
            collecting_=false;return;
        }
        if (board.vcount==io[5]) {
            collecting_=true;rows_=0;scenery_visible_=false;wide_added_work_=0;wide_centre_work_=0;
            if(remastered_ && video.BackdropEnabled())backdrop_work_.resize(work_.size());
            else backdrop_work_.clear();
            fighter_capture_started_=false;
            blood_cover_.clear();stars_.clear();fighter_blood_.clear();shade_={};vent_under_.clear();look_read_=false;emissive_seen_=false;
        }
        if (!collecting_ || board.vcount<io[5] || board.vcount>=io[6]) return;
        if (rows_!=unsigned(board.vcount-io[5])) { collecting_=false;return; }
        uint16_t dpy=board.display_address;
        if (!(io[8]&0x0400)) dpy^=0xfffc;
        const unsigned row=((unsigned(dpy>>4)<<9)&0x3fe00);
        const unsigned column=(((dpy&0x7c)<<4)|(io[27]&0x3fff))<<1;
        const bool enabled=(io[8]&0x8000)!=0;
        if(!look_read_){ReadLook(video,(row>>17)&1,column&511);
            gore_=video.Pools((row>>17)&1);for(auto& g:gore_){g.x=int16_t(g.x-int(column&511));g.y=int16_t(g.y-int(row>>9&255));}}   // in the arcade's frame
        const unsigned page_line=row>>9;
        if(look_.look==mk5look23::Look::tower)PlaceTower(moons_,wide_moons_,page_line);else if(look_.look==mk5look23::Look::coliseum)PlaceKahn(page_line);
        {   // The line as plain pointers (a stain's push_back in the loop would make every vector be read again).
            const size_t first=size_t(rows_)*width_;
            const uint16_t* pens=video.vram.data()+row;const uint16_t* palette=video.palette_ram.data();
            uint32_t* out=work_.data()+first;uint32_t* shown=remastered_?blood_work_.data()+first:nullptr;
            uint32_t* behind=remastered_&&!backdrop_work_.empty()?backdrop_work_.data()+first:nullptr;
            bool scenery_seen=false;const size_t covers=blood_cover_.size();
            uint8_t* glow=nullptr;   // the line's emissive pens (not under the blood); a moon's box overrides below
            if(emit_||hud_||screen_){   // the HUD's kind and fade, a screen's text, above the emissive bit
                if(!emissive_seen_){emissive_work_.assign(work_.size(),0);emissive_seen_=true;}
                glow=emissive_work_.data()+first;const bool hud_line=hud_&&hud_.Line(page_line),screen_line=screen_&&screen_.Line(page_line);
                if(emit_||hud_line||screen_line)for(unsigned x=0;x<width_;++x){const unsigned at=(column+x)&511;   // off it the frame's 0 stays
                    glow[x]=enabled&&!(remastered_&&video.BloodPixel(row+at))?uint8_t((emit_&&emit_.Of(pens[at])==mk5look23::kEmit)|(hud_line?hud_.Of(pens[at]):0)|(screen_line?screen_.Of(pens[at]):0)):0;}
            }
            for (unsigned x=0;x<width_;++x) {
                const unsigned at=(column+x)&511;
                const uint32_t rgb=enabled?ExpandRgb555(palette[pens[at]&0x7fff]):0xff000000;
                out[x]=rgb;
                if(!shown)continue;
                const auto blood=enabled?video.BloodPixel(row+at):0;
                uint8_t moon=0;const bool looked=!blood&&look_&&enabled;   // Look is a function of the pen here: the backdrop reuses it
                shown[x]=looked?Look(moons_,pens[at]&0x7fff,rgb,page_line,int(at),&moon):blood?blood:rgb;
                if(glow&&moon)glow[x]=moon==2&&emit_.scene;
                if(blood){blood_cover_.push_back(first+x);shade_.Cover(video.BloodPen(row+at),video.BloodFloor(row+at),palette);}
                if(behind) {
                    const uint16_t pen=enabled?video.BackdropPixel(row+at):0;
                    const bool scenery=(pen&BootVideo::backdrop_owner) && !blood;
                    const uint32_t bg=!enabled?0:(look_?looked&&(pen&0x7fff)==(pens[at]&0x7fff)?shown[x]:Placed(moons_,pen&0x7fff,ExpandRgb555(palette[pen&0x7fff]),page_line,int(at)):ExpandRgb555(palette[pen&0x7fff]))&0xffffff;
                    behind[x]=bg|(scenery?mk5stage::scenery:0);
                    scenery_seen|=scenery;
                }
            }
            scenery_visible_|=scenery_seen;
            if(art_on_){   // the kinds and the arcade's colours, in a loop of their own (mk5_scanout.cpp)
                art_work_.resize(work_.size());raw_work_.resize(work_.size());
                uint8_t* art=art_work_.data()+first;uint32_t* raw=raw_work_.data()+first;const uint8_t* parts=art_.parts.data();const bool bled=blood_cover_.size()!=covers,exact=art_.gpu&&video.BackdropEnabled();
                std::copy_n(out,width_,raw);   // the high byte is never read
                if(!enabled)std::fill_n(art,width_,uint8_t(0));
                else for(unsigned x=0;x<width_;++x){const unsigned at=(column+x)&511;
                    if(bled&&!art_.gpu&&video.BloodPixel(row+at)){art[x]=0;continue;}   // the window's stages paint it on their floor (Bleed)
                    const unsigned pen=pens[at]&0x7fff,back=behind?video.BackdropPixel(row+at):pen,own=back&0x7fff;
                    const uint8_t kind=parts[pen];art[x]=uint8_t(kind*17);   // the scenery's pen is most often the pixel's own
                    // The window's stages: what a fighter or his shadow stands over. Guessed from the pixel beside, a shadow next to a trunk was
                    // a trunk, and threw a tree's shadow of its own on the path (24/12, the Forest).
                    if(exact&&(!kind||kind==mk2art::kShadeL)){unsigned under=video.Beneath(row+at)&0x7fff;uint8_t k=parts[under];
                        if(!k){under=own;k=parts[own];if(k==mk2art::kSkyL&&rows_>=140)k=0;}   // a piece the game does not name as a fighter's: the scenery list's last, which knows no floor
                        if(k&&k!=mk2art::kShadeL){const bool star=!kind&&video.Star(row+at);if(star)stars_.push_back(first+x);art[x]=uint8_t((star?k:kind)|k<<4);raw[x]=ExpandRgb555(palette[under]);continue;}}
                    if(own!=pen&&(back&BootVideo::backdrop_owner)){art[x]=uint8_t(kind|parts[own]<<4);raw[x]=ExpandRgb555(palette[own]);}}
            }
            // The vents: a pixel inside a grate's box whose pen is its page clear's (a hole of the grate, the wall behind it
            // cleared) shows the light of its art row; so does the backdrop under whatever is drawn over a hole.
            bool lit=false;
            if(shown&&enabled&&!no_vents_)for(const auto& box:video.vents[(row>>17)&1]){
                const int art_row=box.Row(row>>9);if(art_row<0)continue;
                const auto& art=mk2::vents::kArts[box.art];
                const uint32_t light=art.Light(art_row,video.VentFade(box));const uint16_t hole=video.vent_pen[(row>>17)&1]&0x7fff;
                if(!lit){vent_line_.assign(width_,0);lit=true;}
                for(int v=std::max<int>(box.left,0),end=std::min<int>(box.left+art.width,512);v<end;++v){
                    const unsigned x=(unsigned(v)-column)&511;if(x>=width_)continue;
                    const bool open=(pens[v]&0x7fff)==hole&&!video.BloodPixel(row+unsigned(v));
                    if(open){shown[x]=light;vent_line_[x]=light;}
                    if(behind&&(video.BackdropPixel(row+unsigned(v))&0x7fff)==hole){
                        if(!open){vent_under_.insert(vent_under_.end(),{uint32_t(first+x),light,behind[x]&0xffffff});vent_line_[x]=light&0xffffff;}
                        behind[x]=(behind[x]&~0xffffffu)|(light&0xffffff);
                    }
                }
            }
            if(!lit)vent_line_.clear();
        }
        if(wide_on_){
            const unsigned margin=(kWideWidth-width_)/2;
            const bool layer=video.WideEnabled();
            if(!rows_){wide_audit_work_={};wide_shift_work_=layer?video.wide.page_shift[(row>>17)&1]:0;wide_whole_work_=layer&&video.wide.page_whole[(row>>17)&1];
                wide_soft_work_=layer&&video.wide.page_soft[(row>>17)&1];
                if(layer&&video.wide.book.On())draw_sampler_.Begin(video.wide.book,size_t(kWideWidth)*height_,height_);else draw_sampler_.valid=false;
                if(wide_present_&&emit_)wide_emit_work_.assign(size_t(kWideWidth)*height_,0);else wide_emit_work_.clear();}
            if(draw_sampler_.valid)draw_sampler_.Row(video.wide.book,rows_,uint16_t(row>>9));
            const int shift=wide_shift_work_;tower_line_.wide=int(column&511)-int(margin)+shift;
            // The wide layer when the shadow pass composes it (BootVideo::EnableWide), else VRAM itself.
            const size_t base=size_t(row>>9)*mk5wide::kLayerWidth;   // the layer's line (mk5_wide.hpp)
            const uint16_t* vram=video.vram.data()+row;const uint16_t* palette=video.palette_ram.data();
            const size_t line=size_t(rows_)*kWideWidth;uint32_t* out=wide_work_.data()+line;
            int16_t* sources=wide_present_?wide_source_work_.data()+line:nullptr;uint32_t* bloods=wide_present_?wide_blood_work_.data()+line:nullptr;
            uint64_t added=0,centre=0;
            // The layer's line as plain pointers (the loop's stores cannot move them).
            const uint16_t* pens=layer?video.wide.pens.data()+base:nullptr;
            const uint16_t* stains=layer&&!video.wide.blood.empty()?video.wide.blood.data()+base:nullptr;
            const uint8_t* marks=layer?video.wide.fixed.data()+base:nullptr;
            const auto* written=layer?video.wide.written.data()+base:nullptr;   // Layer::Shown, column by column
            static_assert(kWideWidth<=mk5wide::kLayerWidth);
            // The vents in the layer (as the arcade line's above): the light of the grates' boxes by wide column, shown where
            // the layer's pen is its line's page clear's; the arcade page's hole colour on this line.
            const uint32_t* arcade_light=vent_line_.empty()?nullptr:vent_line_.data();uint32_t* wide_light=nullptr;
            const uint16_t wide_hole=layer?video.wide.clear_pen[row>>9]:0;
            const uint32_t hole_colour=arcade_light?ExpandRgb555(palette[video.vent_pen[(row>>17)&1]&0x7fff])&0xffffff:0;
            if(sources&&layer&&enabled&&!no_vents_)for(const auto& box:video.wide_vents[(row>>17)&1]){
                const int art_row=box.Row(row>>9);if(art_row<0)continue;
                const auto& art=mk2::vents::kArts[box.art];const uint32_t light=art.Light(art_row,video.VentFade(box));
                if(!wide_light){vent_wide_line_.assign(kWideWidth,0);wide_light=vent_wide_line_.data();}
                const int from=std::max<int>(box.left,0),to=std::min<int>(box.left+art.width,int(kWideWidth));
                if(from<to)std::fill(wide_light+from,wide_light+to,light);
            }
            // The record's stain test, per pixel, only on a line that holds a stain (most hold none).
            // A layer pixel the arcade column also shows differs only by a moon: only on a line a moon's box reaches.
            const auto moon_line=[&](const auto& boxes){return std::any_of(boxes.begin(),boxes.end(),[&](const mk5look23::MoonBox& m){return m.Reaches(page_line);});};
            const bool moon_row=look_&&moon_look_&&!wide_moons_[(row>>17)&1].empty()&&(moon_line(wide_moons_[(row>>17)&1])||moon_line(moons_[(row>>17)&1]));
            // And only in the columns a box reaching the line can change (MoonBox::Columns): wide columns, arcade VRAM columns.
            std::pair<int,int> wide_moon{INT_MAX,INT_MIN},arcade_moon{INT_MAX,INT_MIN};
            if(moon_row)for(auto [boxes,span]:{std::pair{&wide_moons_[(row>>17)&1],&wide_moon},std::pair{&moons_[(row>>17)&1],&arcade_moon}})
                for(const auto& m:*boxes)if(m.Reaches(page_line)){const auto c=m.Columns();span->first=std::min(span->first,c.first);span->second=std::max(span->second,c.second);}
            const auto moon_column=[&](int wide,int arcade){return (wide>=wide_moon.first&&wide<=wide_moon.second)||(arcade>=arcade_moon.first&&arcade<=arcade_moon.second);};
            // The Tower's wall where the layer's window stands apart from the arcade's: every pixel the arcade column also shows takes the layer's light.
            const bool apart=look_.look==mk5look23::Look::tower&&tower_line_.rim&&tower_line_.wide_centre!=INT_MIN&&tower_line_.wide_centre!=tower_line_.centre-tower_line_.wide;
            // Kahn's sky the same way: the layer's moon where its box is not the arcade's (the wide window off the arcade's centre).
            const bool sky_apart=look_.look==mk5look23::Look::coliseum&&kahn_line_.layer.glow&&(kahn_line_.layer.glow!=kahn_line_.arcade.glow||
                kahn_line_.layer.picture!=kahn_line_.arcade.picture||kahn_line_.layer.centre!=kahn_line_.arcade.centre-tower_line_.wide);
            const bool stained=draw_sampler_.valid&&(video.BloodRow(row)||(stains&&std::any_of(stains,stains+kWideWidth,[](uint16_t s){return s!=0;})));
            for(unsigned dest_x=0;dest_x<kWideWidth;++dest_x){
                const uint16_t own=vram[(column+dest_x-margin)&511];
                const uint16_t pen=layer?pens[dest_x]:own;
                const bool side=dest_x<margin||dest_x>=margin+width_;
                const bool shown=!layer||mk5wide::ArcadeColumn(int(dest_x))||(written[dest_x]&&!(marks[dest_x]&mk5wide::Layer<uint16_t>::kMask));
                // The pixel's arcade column: the HUD's (screen space) or, with a window offset, the world's.
                const int hud=int(dest_x)-int(margin),at=!shift||(marks[dest_x]&mk5wide::Layer<uint16_t>::kFixed)?hud:hud+shift;
                const bool same=at>=0&&at<int(width_)&&pen==vram[(column+unsigned(at))&511];
                added+=side&&pen!=own;centre+=!wide_whole_work_&&!side&&pen!=own;
                out[dest_x]=enabled?ExpandRgb555(pen&0x8000?video.wide.Colour(base+dest_x,pen,palette):palette[pen&0x7fff]):0xff000000;   // Layer::Book
                if(enabled&&!shown)out[dest_x]=video.wide.debug&&!video.wide.written[base+dest_x]?mk5wide::kSentinel:mk5wide::kMasked;
                if(draw_sampler_.valid)draw_sampler_.Pixel(video.wide.book,line+dest_x,base+dest_x,pen,enabled&&shown);
                // A floor stain shown there (the presenter's, over the draw the record names) is no draw's: no 8x block covers it.
                if(stained&&enabled&&shown&&(same?video.BloodPixel(row+((column+unsigned(at))&511))!=0:stains&&stains[dest_x])){
                    draw_sampler_.Generated(line+dest_x);
                    // F4: where the stain's picture stands (mk5presentation::PlaceStains)
                    if(const uint32_t tag=same?video.BloodTag(row+((column+unsigned(at))&511)):video.WideBloodTag(base+dest_x)){
                        auto& s=draw_sampler_.work.stain;if(s.empty())s.assign(draw_sampler_.work.writer.size(),0u);s[line+dest_x]=tag;}
                }
                if(sources){
                    // A pixel is the arcade column's only when both show the same light, or none (the layer's grate may stand
                    // elsewhere than the arcade's: a margin, a plane fitted to the wide window); and the light the arcade
                    // column keeps under its pixel stays only where the layer has that grate behind it too (kUnder).
                    const uint32_t box=wide_light?wide_light[dest_x]:0,light=box&&shown&&pen==wide_hole&&!(stains&&stains[dest_x])?box:0;
                    const uint32_t arcade=same&&arcade_light?arcade_light[at]:0;
                    const bool copy=same&&shown&&(!layer||(arcade>>24?light==arcade:!light));
                    const bool under=copy&&layer&&arcade&&!(arcade>>24)&&(box&0xffffff)!=arcade;
                    const int16_t source=!enabled?kBlank:under?int16_t(kUnder-at):copy?int16_t(at):light?kVent:kRaw;
                    sources[dest_x]=source;
                    uint8_t* lit=wide_emit_work_.empty()?nullptr:wide_emit_work_.data()+line+dest_x;   // the margins' emissives
                    if(lit)*lit=enabled&&shown&&!(stains&&stains[dest_x])&&emit_.Of(pen)==mk5look23::kEmit;
                    bloods[dest_x]=under?hole_colour:source==kVent?light:source==kRaw&&shown&&stains&&stains[dest_x]?ExpandRgb555(stains[dest_x]):0;
                    // The stage look of a pen only the layer shows, as a vent's light (scenery, a colour in wide_blood_); and
                    // of a moon pixel whose layer box is not the arcade column's (a plane fitted to the wide window).
                    // A plain pen has no look: its class is read once, before anything else.
                    if(look_&&enabled&&shown&&!(pen&0x8000)&&!bloods[dest_x]&&(source==kRaw||(source>=0&&layer&&(apart||sky_apart||moon_row))))
                    if(const auto cls=look_memo_.At(look_,pen).cls;cls!=mk5look23::kPlain&&(source==kRaw||((apart?cls==mk5look23::kStone||cls==mk5look23::kGold:   // the floor stands at the arcade's column
                       sky_apart?cls==mk5look23::kSky||cls==mk5look23::kHaze||cls==mk5look23::kRamp:moon_column(int(dest_x),int((column+unsigned(source))&511)))&&
                       !video.BloodPixel(row+((column+unsigned(source))&511))))){
                        uint8_t moon=0;const uint32_t c=Look(wide_moons_,pen,out[dest_x],page_line,int(dest_x),&moon);
                        if(c!=(source>=0?blood_work_[size_t(rows_)*width_+size_t(source)]:out[dest_x])){sources[dest_x]=kVent;bloods[dest_x]=c;if(lit&&moon)*lit=moon==2&&emit_.scene;}
                    }
                }
            }
            if(art_on_&&sources){   // the margins' kinds: the pixel is its own scenery (an arcade column's come from the arcade frame's)
                wide_art_work_.resize(size_t(kWideWidth)*height_);wide_raw_work_.resize(wide_art_work_.size());
                const uint16_t* beneath=art_.gpu&&layer&&video.layer_beneath.size()==video.wide.pens.size()?video.layer_beneath.data()+base:nullptr;
                const auto named=[&](uint16_t pen){return pen&0x8000?art_.Booked(video.wide.booked_pointer[pen>>8&0x7f],pen&0xff):art_.Of(pen);};
                for(unsigned x=0;x<kWideWidth;++x){const bool arcade=sources[x]>=0;if(arcade&&!beneath)continue;
                    if(beneath)if(const uint8_t kind=named(pens[x]);!kind||kind==mk2art::kShadeL){   // the window's stages: what the layer has under a fighter or his shadow
                        const uint8_t k=enabled?named(beneath[x]):uint8_t(0);const bool known=k&&k!=mk2art::kShadeL;wide_art_work_[line+x]=uint8_t(known&&!kind&&video.WideStar(base+x)?k*17:kind|(known?k<<4:0));
                        wide_raw_work_[line+x]=known?ExpandRgb555(beneath[x]&0x8000?video.wide.Colour(base+x,beneath[x],palette):palette[beneath[x]&0x7fff])&0xffffff:out[x]&0xffffff;
                        if(arcade||known)continue;}
                    if(arcade){wide_art_work_[line+x]=0;continue;}
                    const uint16_t pen=layer?pens[x]:vram[(column+x-margin)&511];
                    const bool open=enabled&&(!layer||mk5wide::ArcadeColumn(int(x))||(written[x]&&!(marks[x]&mk5wide::Layer<uint16_t>::kMask)))&&!(!art_.gpu&&stains&&stains[x]);   // as shown, above
                    const uint8_t kind=!open?uint8_t(0):named(pen);
                    wide_art_work_[line+x]=uint8_t(kind|kind<<4);wide_raw_work_[line+x]=out[x]&0xffffff;}
                mk2art::Carve(wide_art_boxes_[(row>>17)&1],shapes_,page_line,wide_art_work_.data()+line,int(kWideWidth),0,int(kWideWidth),false);
            }
            if(door_slot_>=0&&layer&&rows_==mk2doors::kLine){   // the continue's doors: where their trims stand
                int from=-1,to=-1;for(int x=0;x<int(kWideWidth);++x)if(int(pens[x]>>8&0x7f)==door_slot_){if(from<0)from=x;to=x;}
                if(from>=0)doors_work_=mk2doors::At(from,to);}
            wide_added_work_+=added;wide_centre_work_+=centre;
            if(layer)video.wide.AuditRow(wide_audit_work_,row>>9);
        }
        if(remastered_ && video.FightersEnabled()){
            if(video.FighterVideo().enabled()){
                const auto sample=[&](const auto& surface,unsigned y,size_t base,unsigned x,bool on){
                    const auto start=size_t(y)*width_;
                    fighter_work_.Line(surface,y,base,x,blood_work_.data()+start,
                                       backdrop_work_.empty()?nullptr:backdrop_work_.data()+start,
                                       [&](uint16_t pen){const uint32_t rgb=ExpandRgb555(video.palette_ram[pen]);return look_?look_memo_.Pen(look_,pen,rgb,y)|0xff000000u:art_on_&&look_was_!=mk5look23::Look::none&&art_.Of(pen)?rgb^1:rgb;},on);   // ^1: no fighter's colour, so the look that took an older one's place (ReadArt) goes under him everywhere
                };
                if(!fighter_capture_started_){
                    fighter_work_.Begin(width_,height_);
                    if(rows_){
                        // Earlier scanlines had no actor writes. Reuse their sampled colors and blanking.
                        static const mk5presentation::FighterSurface empty_line(512);
                        for(unsigned y=0;y<rows_;++y)sample(empty_line,y,0,0,display_enabled_[y]);
                    }
                    fighter_capture_started_=true;
                }
                sample(video.FighterVideo(),rows_,row,column,enabled);
                if(enabled&&look_&&moon_look_&&!moons_[(row>>17)&1].empty())   // a moon under a fighter
                    fighter_work_.Covered(rows_,[&](unsigned x,uint32_t& under,uint32_t& behind){
                        if(!(behind&mk5stage::scenery))return;
                        const unsigned at=(column+x)&511;const uint16_t pen=video.BackdropPixel(row+at)&0x7fff;
                        if(look_memo_.Of(look_,pen)==mk5look23::kPlain)return;
                        under=Placed(moons_,pen,ExpandRgb555(video.palette_ram[pen]),page_line,int(at))&0xffffff;behind=under|mk5stage::scenery;});
                for(unsigned x=0;x<width_;++x)
                    if(video.FighterVideo().Blood(row+((column+x)&511)))fighter_blood_.push_back(size_t(rows_)*width_+x);
                if(art_on_)fighter_work_.Covered(rows_,[&](unsigned x,uint32_t& under,uint32_t& behind){   // the scenery under a fighter: his draw took its mark off the backdrop
                    const size_t at=row+((column+x)&511),i=size_t(rows_)*width_+x;const bool marked=behind&mk5stage::scenery;
                    const uint16_t pen=(marked?video.BackdropPixel(at):video.FighterVideo().Under(at))&0x7fff;
                    if(!marked&&(look_||((under^ExpandRgb555(video.palette_ram[pen]))&0xffffff)!=1))return;   // or its pen itself lies under him, by the ^1 above
                    art_work_[i]=uint8_t((art_work_[i]&15)|art_.Of(pen)<<4);raw_work_[i]=ExpandRgb555(video.palette_ram[pen])&0xffffff;});
            }else display_enabled_[rows_]=enabled;
        }
        if(art_on_)mk2art::Carve(art_boxes_[(row>>17)&1],shapes_,page_line,art_work_.data()+size_t(rows_)*width_,int(width_),int(column&511),512,true);
        ++rows_;
    }
};
}
