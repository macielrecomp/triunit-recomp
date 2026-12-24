#pragma once
#include "mk2_art.hpp"
#include "mk2_board.hpp"
#include "mk2_program.hpp"
#include "mk2_widescreen.hpp"
#include "mk2_vents.hpp"
#include "../include/mk5_look23.hpp"
#include "../include/mk5_fighter_video.hpp"
#include "../include/mk5_blood_shade.hpp"
#include "../include/mk5_gore.hpp"
#include <algorithm>
#include <optional>
#include <cstdlib>
#include <map>
#include <string>
#include <tuple>
#include <vector>

namespace mk2 {
// Each 5-bit channel v as (v<<3)|(v>>2), opaque. Asked several times per shown pixel: a table of the 32768 colours (a
// frame uses a few hundred of them), where the shifts took 7% of the game thread.
inline constexpr std::array<uint32_t,32768> kRgb555=[]{
    std::array<uint32_t,32768> table{};
    for(unsigned color=0;color<32768;++color){
        const unsigned r=(color>>10)&31,g=(color>>5)&31,b=color&31;
        table[color]=0xff000000|(((r<<3)|(r>>2))<<16)|(((g<<3)|(g>>2))<<8)|((b<<3)|(b>>2));
    }
    return table;
}();
[[gnu::always_inline]] inline uint32_t ExpandRgb555(uint16_t color) { return kRgb555[color&0x7fff]; }
struct BootVideo {
    std::vector<uint16_t> palette_ram = std::vector<uint16_t>(32768);
    std::vector<uint16_t> vram = std::vector<uint16_t>(524288);
    std::array<uint16_t, 4096> shift_register{};
    uint16_t dma_palette = 0;
    std::array<uint16_t, 18> dma_registers{};
    static constexpr uint16_t backdrop_owner=0x8000;
    void EnableBackdrop(){backdrop.resize(vram.size());beneath.resize(vram.size());}
    // The pen a pixel had before a fighter or his shadow was drawn on it, the floor's too (the backdrop holds the scenery
    // list's alone). Each page is drawn anew every frame: not state. scenery_slots: the stage's palettes, told by the scanout: a
    // piece the game does not name as a fighter's is known by its own (none told: every draw that is not a fighter's).
    mutable std::array<bool,128> scenery_slots{};mutable bool scenery_known=false;
    std::vector<uint16_t> layer_beneath;   // the wide layer's: its planes may stand elsewhere than the arcade's
    uint16_t Beneath(size_t index)const{return beneath[index];}
    void EnableFighters(){fighters_enabled=true;}
    bool FightersEnabled()const{return fighters_enabled;}
    const mk5presentation::FighterSurface& FighterVideo()const{return fighters;}
    uint64_t FighterGeneration(uint32_t object)const{return fighter_objects.Generation(object);}
    void BindFighter(uint32_t object){
        if(fighters_enabled && object>=0x0102d6f0 && object<0x0105b950 &&
           (object-0x0102d6f0)%0x210==0)fighter_objects.Bind(object);
    }
    void ForgetFighter(uint32_t object){fighter_objects.Forget(object);}
    void ResetFighters(){fighter_objects.Clear();}
    bool BackdropEnabled()const{return !backdrop.empty();}
    uint16_t BackdropPixel(size_t index)const{return backdrop[index];}
    bool backdrop_list=false,world_object_list=false;
    struct DrawOwner {bool scenery=false;uint64_t fighter=0;
        template<class A> friend void Fields(A& a,DrawOwner& o){a(o.scenery,o.fighter);}};
    void StageDraw(uint32_t cursor,DrawOwner owner){
        if(owner.scenery || owner.fighter)draw_queue[cursor]=owner;
        else draw_queue.erase(cursor);
    }
    DrawOwner TakeDraw(uint32_t cursor){
        auto node=draw_queue.extract(cursor);
        return node.empty()?DrawOwner{}:node.mapped();
    }
    void ResetDrawQueue(){draw_queue.clear();}
    void CopyBackdrop(size_t index,size_t count,bool scenery){
        fighters.ClearWith(index,count,[this,index,scenery](size_t x){
            return uint16_t((vram[index+x]&0x7fff)|(scenery?backdrop_owner:0));
        });
        if(!BackdropEnabled())return;
        std::copy_n(vram.begin()+index,count,beneath.begin()+index);
        std::transform(vram.begin()+index,vram.begin()+index+count,backdrop.begin()+index,
            [scenery](uint16_t pen){return uint16_t((pen&0x7fff)|(scenery?backdrop_owner:0));});
    }
    void EnableBlood(const Program& program) {
        const auto word=[&](uint32_t bit) {
            const size_t index=(bit-0xff800000u)/8;
            return uint16_t(program.bytes.at(index)|(unsigned(program.bytes.at(index+1))<<8));
        };
        constexpr uint32_t frame=0xffbecd10;
        const auto width=word(frame), height=word(frame+16);
        if(width!=35 || height!=11)throw std::runtime_error("MK2 invalid original floor splash");
        // Use the board's compressed-row DMA with the final frame's exact command and source.
        BootVideo decoded;
        BoardBootControls board;
        auto& r=decoded.dma_registers;
        r[2]=word(frame+64); r[3]=word(frame+80);
        r[6]=width; r[7]=height; r[13]=height-1; r[17]=width-1;
        decoded.StartDma(word(frame+96)|0x8002,board,program.graphics);
        for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x) {
            const auto pixel=decoded.vram[y*512+x];
            if(pixel>=BloodPalette{}.size())throw std::runtime_error("MK2 invalid floor splash palette index");
            blood_pixels[y*width+x]=uint8_t(pixel);
        }
        stain_memo.clear();
        // The painted stages' floor blood (mk5_gore.hpp): both splashes' last pictures as depths, and every picture from the landing on.
        for(size_t k=0;k<kLandings.size();++k){
            const uint32_t at=kLandings[k];auto& l=landings[k];l={word(at+64),word(at+80),int16_t(word(at)),int16_t(word(at+32)),int16_t(word(at+48))};
            if(k!=kFlat[0]&&k!=kFlat[1])continue;
            const unsigned w=word(at),h=word(at+16);BootVideo one;BoardBootControls controls;auto& q=one.dma_registers;
            q[2]=l.low;q[3]=l.high;q[6]=uint16_t(w);q[7]=uint16_t(h);q[13]=uint16_t(h-1);q[17]=uint16_t(w-1);one.StartDma(word(at+96)|0x8002,controls,program.graphics);
            std::vector<uint8_t> shape(size_t(w)*h);for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x)shape[y*w+x]=one.vram[y*512+x]!=0;
            stamps[k==kFlat[1]]=mk5gore::Stamp(shape.data(),int(w),int(h),k==kFlat[1]?64:mk5gore::kDepth);
        }
        star.assign(vram.size(),0);spills.clear();for(auto& p:pools)p.clear();
        blood_layer.resize(vram.size());
        blood_pen.resize(vram.size());
        blood_floor.resize(vram.size());
    }
    bool BloodEnabled()const { return !blood_layer.empty(); }
    void ClearBlood() {
        blood_stains.clear();spills.clear();for(auto& p:pools)p.clear();
        std::fill(blood_layer.begin(),blood_layer.end(),0);
        std::fill(blood_pen.begin(),blood_pen.end(),0);
        std::fill(blood_floor.begin(),blood_floor.end(),0);
        std::fill(wide.blood.begin(),wide.blood.end(),0);
        blood_draw.cursor=0;
    }
    void KeepBlood(int16_t x,int16_t y,bool flip,uint16_t palette) {
        if(!BloodEnabled())return;
        // The next object can reuse this slot as soon as the original removes the splash.
        auto& colors=blood_stains[{x,y,flip}].colors;
        std::copy_n(palette_ram.begin()+(palette&0x7f00),colors.size(),colors.begin());
    }
    // The other splash (a blade's, a punch's), which the arcade wipes: it stays on the painted stages' floor only.
    void KeepSpill(int16_t x,int16_t y,bool flip){
        if(!BloodEnabled())return;
        if(spills.size()>=kSpills)spills.erase(spills.begin());
        spills.push_back({x,y,flip,1});
    }
    // A splash being drawn: which of its pictures (kLandings), -1 none.
    int Landing(const std::array<uint16_t,18>& r)const{
        if(!BloodEnabled()||(r[2]|r[3])==0)return -1;
        for(size_t k=0;k<landings.size();++k)if(r[2]==landings[k].low&&r[3]==landings[k].high)return int(k);
        return -1;
    }
    // Its pool while it falls, where its last picture will lie: x, y where its draw starts in VRAM's page.
    void Pool(int k,int x,int y,bool flip,unsigned page){
        const bool other=k>int(kFlat[0]);const auto& l=landings[size_t(k)];const auto& last=landings[kFlat[other]];
        if(x>=768)x-=1024;
        if(flip)x-=l.width-1;   // a flipped draw goes left from its x
        const auto hot=[&](const Splash& s){return flip?s.width-1-s.x:s.x;};
        pools[page].push_back({int16_t(x+hot(l)-hot(last)),int16_t(y+l.y-last.y),flip,uint8_t(other),kGrown[size_t(k)]});
    }
    const std::vector<mk5gore::Stain>& Pools(unsigned page)const{return pools[page];}
    const mk5gore::Stamp* Stamps()const{return stamps.data();}
    // The splash's flat last picture shown there: the pool is in its place.
    bool Star(size_t index)const{return index<star.size()&&star[index]==(vram[index]|0x8000u);}
    bool WideStar(size_t at)const{return at<wide_star.size()&&wide_star[at]&&wide_star[at]==wide.pens[at];}
    // The palette fades of the program dim the stains in the scanout (mk5_blood_shade.hpp): each stain pixel keeps the
    // pen of the word it first covers here and that pen's brightness through the palette of this draw.
    void DrawBlood(uint32_t page,uint32_t camera,uint32_t clip_start,uint32_t clip_end,bool visible=true) {
        const unsigned page_x=uint16_t(page), page_y=page>>16;
        if(page_y!=0 && page_y!=256)return;
        auto& pool=pools[page_y?1:0];pool.clear();
        if(visible)for(const auto& s:spills)pool.push_back({int16_t(int(page_x)+s.x-int16_t(camera)),int16_t(s.y-int16_t(camera>>16)),s.flip,s.kind});
        if(blood_stains.empty())return;
        std::fill_n(blood_layer.begin()+page_y*512,256*512,0);
        if(wide.book.On()){   // F4: the stains' pictures and where each pixel stands in its own (not state)
            blood_tag.resize(vram.size());std::fill_n(blood_tag.begin()+page_y*512,256*512,0u);
            wide_blood_tag.resize(mk5wide::kLayerSize);std::fill_n(wide_blood_tag.begin()+page_y*mk5wide::kLayerWidth,256*mk5wide::kLayerWidth,0u);
            blood_order=wide.book.order;
        }
        // Widescreen: the stains over the wide window too (screen x -67+d .. 467+d, layer column page_x+x+11-d), into the
        // wide blood layer; the stains' own state (the pen they first cover) stays the arcade's.
        const bool wide_on=wide.Enabled();
        if(wide_on){wide.blood.resize(mk5wide::kLayerSize);std::fill_n(wide.blood.begin()+page_y*mk5wide::kLayerWidth,256*mk5wide::kLayerWidth,0);}
        if(!visible)return;
        const int camera_x=int16_t(camera),camera_y=int16_t(camera>>16);
        const int left=uint16_t(clip_start),top=clip_start>>16;
        const int right=uint16_t(clip_end),bottom=clip_end>>16;
        for(auto& [pose,stain]:blood_stains) {
            const auto [origin_x,origin_y,flip]=pose;
            const uint32_t tag=StainTag(stain.colors,flip);
            pool.push_back({int16_t(page_x+origin_x-camera_x),int16_t(origin_y-camera_y),flip});
            for(int dy=0;dy<11;++dy) {
                const int y=origin_y-camera_y+dy;
                if(y<top || y>=bottom || y>=256)continue;
                for(int dx=0;dx<35;++dx) {
                    const int x=origin_x-camera_x+dx;
                    const size_t k=size_t(dy*35+(flip?34-dx:dx));
                    const auto shade=blood_pixels[k];
                    if(!shade)continue;
                    if(tag&&wide_on){const int column=int(page_x)+x+mk5wide::kExtra-wide.page_shift[page_y?1:0];
                        if(column>=0&&column<mk5wide::kLayerWidth)wide_blood_tag[(page_y+y)*mk5wide::kLayerWidth+size_t(column)]=tag|uint32_t(dy*35+dx);}
                    if(wide_on){
                        const int column=int(page_x)+x+mk5wide::kExtra-wide.page_shift[page_y?1:0];
                        if(column>=0 && column<mk5wide::kLayerWidth)
                            wide.blood[(page_y+y)*mk5wide::kLayerWidth+size_t(column)]=uint16_t(stain.colors[shade]|0x8000);
                    }
                    if(x<left || x>=right || x+int(page_x)>=512)continue;
                    const size_t i=(page_y+y)*512+page_x+x;
                    if(!stain.pen[k]){
                        stain.pen[k]=uint16_t(vram[i]|mk5blood::kTaken);
                        stain.floor[k]=uint8_t(mk5blood::Sum(palette_ram[vram[i]&0x7fff]));
                    }
                    blood_layer[i]=stain.colors[shade]|0x8000;
                    if(tag)blood_tag[i]=tag|uint32_t(dy*35+dx);
                    blood_pen[i]=stain.pen[k];
                    blood_floor[i]=stain.floor[k];
                }
            }
        }
    }
    // F4: a stain's picture (its kept colours and flip) for the frame record: its tag ((picture + 1) << 16), the picture
    // and, once a session, its context for the 8x tool (the splash alone, kBorder empty pixels around). 0: no record.
    uint32_t StainTag(const std::array<uint16_t,12>& colors,bool flip){   // colors: a BloodPalette
        if(!wide.book.On())return 0;
        if(const auto it=stain_memo.find({colors,flip});it!=stain_memo.end())return it->second;
        std::vector<uint32_t> argb(35*11,0u);
        for(unsigned y=0;y<11;++y)for(unsigned x=0;x<35;++x){const auto v=blood_pixels[y*35+(flip?34-x:x)];if(v)argb[y*35+x]=0xff000000u|(ExpandRgb555(colors[v])&0xffffff);}
        auto s=mk5draw::MakeStain(std::move(argb),35,11);
        const auto [at,fresh]=stain_kinds.try_emplace(s.key,uint32_t(stain_pictures.size()));
        if(fresh){
            if(wide.Wants(s.key))wide.contexts.push_back(mk5draw::StainContext(s));
            stain_pictures.push_back(std::move(s));
        }
        return stain_memo[{colors,flip}]=(at->second+1)<<16;
    }
    uint32_t BloodTag(size_t index)const{return index<blood_tag.size()?blood_tag[index]:0u;}
    uint32_t WideBloodTag(size_t at)const{return at<wide_blood_tag.size()?wide_blood_tag[at]:0u;}
    const std::vector<mk5draw::Stain>& StainPictures()const{return stain_pictures;}
    uint64_t BloodOrder()const{return blood_order;}
    uint32_t BloodPixel(size_t index)const {
        const auto pixel=BloodEnabled()?blood_layer[index]:0;
        return pixel?ExpandRgb555(uint16_t(pixel)):0;
    }
    // Whether VRAM's 512 words from `first` hold any stain (the scanout tests a line's pixels only then).
    bool BloodRow(size_t first)const{return BloodEnabled()&&std::any_of(blood_layer.begin()+first,blood_layer.begin()+first+512,[](uint16_t b){return b!=0;});}
    // The floor of the stain word at `index` (meaningful where BloodPixel is not 0): pen | kTaken and its brightness then.
    uint16_t BloodPen(size_t index)const { return blood_pen.empty()?0:blood_pen[index]; }
    uint8_t BloodFloor(size_t index)const { return blood_floor.empty()?0:blood_floor[index]; }
    void MaskBlood(size_t index,size_t count=1) {
        if(BloodEnabled())std::fill_n(blood_layer.begin()+index,count,0);
    }
    void QueueBloodDraw(uint32_t cursor,uint32_t page,uint32_t camera,
                        uint32_t clip_start,uint32_t clip_end,bool visible) {
        if(BloodEnabled())blood_draw={cursor,page,camera,clip_start,clip_end,visible};
    }
    void DrawQueuedBlood(uint32_t cursor) {
        if(!blood_draw.cursor || blood_draw.cursor!=cursor)return;
        DrawBlood(blood_draw.page,blood_draw.camera,blood_draw.clip_start,blood_draw.clip_end,blood_draw.visible);
        blood_draw.cursor=0;
    }
    void WriteDma(unsigned offset, uint16_t data, BoardBootControls& board, uint16_t mask = 0xffff) {
        if (offset == 1) board.WriteDmaCommand(data, mask);
        else if (offset == 8)
            dma_palette = uint16_t((dma_palette & uint16_t(~mask)) | (data & mask));
        else if (offset == 12 || offset == 13 || offset == 15) {
            const unsigned physical = offset != 15 && !(dma_registers[15] & 0x20) ? offset + 4 : offset;
            auto& word = dma_registers[physical];
            word = uint16_t((word & uint16_t(~mask)) | (data & mask));
        }
        else if (offset <= 11 || offset == 14) {
            auto& word = dma_registers[offset];
            word = uint16_t((word & uint16_t(~mask)) | (data & mask));
        } else throw std::runtime_error("MK2 DMA register outside qualified video initialization");
    }
    uint16_t ReadDma(unsigned offset, const BoardBootControls& board) const {
        if (offset == 0 || offset == 1) return board.dma_command;
        if (offset == 8) return dma_palette;
        if (offset <= 15) return dma_registers[offset];
        throw std::runtime_error("MK2 DMA register outside qualified video initialization");
    }
    // Measured commands plus the pinned finite unscaled sets below, as a table built once.
    static bool KnownCommand(uint16_t command){
        static const std::vector<bool> table=[]{
            std::vector<bool> known(65536);
            known[0x8423]=true;   // the opaque copy
            for(auto value : {0x9008,0xe002,0xe482,0xef82,0xe082,0xe282,0xd782,0xd182,0xd382,
                              0xec82,0xe882,0xee92,0xe192,0xe182,0xeb92,0xeb82,0xe012,0xe292,0xee82,0xc382,0xe092,
                              0xb002,0xc002,0xc012,0xe582,0xf002,0x900c,0xe982,0xf00c,
                              0xa00c,0xb082,0xb182,0xb582,0xd002,0xd082,0xd192,0xd282,0xd582,0xd682,0xd882,0xe098,0xe198,0xe382,0xe488,0xe492,0xe498,0xe588,0xe592,0xe598,0xe682,0xe692,0xe698,0xe782,0xe892,0xea82,0xea92,0xea98,0xed92,0xed98,
                              0xe088,0xe188,0xe792,0xd692,0xe008,0xe898,0xe992,0xe998,0xd592,0xe5b2,0xe888,0xa002,0xc082,0xc092,0xc192,0xc482,0xc582,0xc592,0xc692,0xd092,0xed82,0xe018,0xe988,0xe688,0xea88,0xc182,0xc492,0xca92,0xd012,0xd492})
                known[value]=true;
            // Pinned unscaled 1..8bpp skip/copy: all16 pre/post pairs and both X directions tested.
            for(unsigned base : {0x8082u,0x9082u,0xa082u,0xb082u,0xc082u,0xd082u,0xe082u,0xf082u})
                for(unsigned pair=0;pair<16;++pair)
                    for(unsigned flip : {0u,0x10u})
                        known[base|(pair<<8)|flip]=true;
            // Pinned uncompressed copy: both X directions and start/end skip encodings.
            for(unsigned base : {0x8002u,0x9002u,0xa002u,0xb002u,0xc002u,0xd002u,0xe002u,0xf002u})
                for(unsigned flags : {0u,0x10u,0x40u,0x50u})
                    known[base|flags]=true;
            // Pinned 1..8bpp Y flip, all row-header pairs, both X directions and skip encodings.
            for(unsigned base : {0x80a2u,0x90a2u,0xa0a2u,0xb0a2u,0xc0a2u,0xd0a2u,0xe0a2u,0xf0a2u})
                for(unsigned pair=0;pair<16;++pair)
                    for(unsigned flip : {0u,0x10u})
                        known[base|(pair<<8)|flip]=true;
            for(unsigned base : {0x8002u,0x9002u,0xa002u,0xb002u,0xc002u,0xd002u,0xe002u,0xf002u})
                for(unsigned flags : {0x20u,0x30u,0x60u,0x70u})
                    known[base|flags]=true;
            // Pinned 6bpp skip/color: all pre/post pairs and independent X/Y flips.
            for(unsigned pair=0;pair<16;++pair)
                for(unsigned flips : {0u,0x10u,0x20u,0x30u})
                    known[0xe088u|(pair<<8)|flips]=true;
            // Pinned non-skipping unscaled fill: all BPP encodings and independent X/Y flips.
            for(unsigned base : {0x800cu,0x900cu,0xa00cu,0xb00cu,0xc00cu,0xd00cu,0xe00cu,0xf00cu})
                for(unsigned flips : {0u,0x10u,0x20u,0x30u})
                    known[base|flips]=true;
            // Pinned uncompressed nonzero-color: 1..8bpp, X/Y flips and both edge-skip encodings.
            for(unsigned base : {0x8008u,0x9008u,0xa008u,0xb008u,0xc008u,0xd008u,0xe008u,0xf008u})
                for(unsigned flags : {0u,0x10u,0x20u,0x30u,0x40u,0x50u,0x60u,0x70u})
                    known[base|flags]=true;
            return known;
        }();
        return table[command];
    }
    // Render's passes: both (the board's DMA: the whole draw validated, then written), only the validating one (put
    // always gets write false), or only the writing one when no read of the draw can fail (its source ends inside the
    // graphics ROM); else both, so a refused draw still changes nothing.
    enum class Passes{both,check,write};
    // The board's DMA over registers r (the destination clip in r12/r13 and r16/r17) and the palette register: every pixel
    // goes to put(index, pen, write), first with write false (the whole draw is validated before any change), then true;
    // between() runs between the passes. Returns the pixels the DMA timing charges.
    template<class Put,class Between>
    static unsigned Render(uint16_t command,const std::array<uint16_t,18>& r,uint16_t palette_register,
                           const std::vector<uint8_t>& graphics,Put&& put,Between&& between,size_t stride=512,
                           Passes passes=Passes::both) {
        // Validate the whole draw before framebuffer mutation.
        const bool fill=(command&15)==12;
        const bool opaque_copy=command==0x8423;
        const bool known=KnownCommand(command);
        const unsigned xstep=r[10]?r[10]:0x100,ystep=r[11]?r[11]:0x100;
        const bool scaled=xstep!=0x100 || ystep!=0x100;
        // The secret-fighter route's D002 zoom reaches step 0x40. E002 uses the qualified shrink path.
        const bool scaled_copy=(command==0xd002 && xstep>=0x40) || (command==0xe002 && xstep>=0x100);
        if(!known || (scaled && (!scaled_copy || xstep!=ystep)) ||
           (!fill && graphics.empty()))
            throw std::runtime_error("MK2 pair DMA outside measured unscaled commands; command " +
                std::to_string(command) + "; xstep " + std::to_string(xstep) +
                "; ystep " + std::to_string(ystep));
        const unsigned encoded_bpp=(command>>12)&7;
        const unsigned bpp=encoded_bpp?encoded_bpp:8, mask=(1u<<bpp)-1;
        const bool skip=command&0x80, flip=command&0x10;
        const unsigned width=r[6]&0x3ff,height=r[7]&0x3ff;
        const unsigned startskip=command&0x40?r[0]&0xff:0, endskip=command&0x40?r[0]>>8:r[0];
        const unsigned palette=palette_register&0x7f00;
        uint32_t source=fill?0:r[2]|(uint32_t(r[3])<<16);
        if(source>=0xf8000000) source-=0xf8000000;
        if(source>=0x10000000) throw std::runtime_error("MK2 pair DMA source outside graphics mapping");
        const uint8_t* const bytes=graphics.data();bool unchecked=false;
        auto extract=[&](uint32_t bit,unsigned bits) {
            if(unchecked)return ((unsigned(bytes[bit/8])|(unsigned(bytes[bit/8+1])<<8))>>(bit&7))&bits;
            return ((unsigned(graphics.at(bit/8))|(unsigned(graphics.at(bit/8+1))<<8))>>(bit&7))&bits;
        };
        // Every bit the draw reads lies before its source's end (the rows' headers and pixels), so no read fails when that
        // end's bytes are inside the ROM and the reads go unchecked; a write that does not fit gets both passes. A row header
        // read here fails as the validating pass would.
        if(!fill || skip){
            uint64_t end=source;
            if(scaled)end+=uint64_t(height)*width*bpp;
            else for(unsigned y=0;y<height;++y){
                if(skip){const unsigned packed=extract(uint32_t(end),0xff),pre=(packed&15)<<((command>>8)&3),post=(packed>>4)<<((command>>10)&3);
                    end+=8;if(width>pre+post)end+=uint64_t(width-pre-post)*bpp;}
                else end+=uint64_t(width)*bpp;
            }
            unchecked=end/8+1<graphics.size();
            if(!unchecked&&passes==Passes::write)passes=Passes::both;
        }
        // Both passes over reads that cannot fail (or none: a plain fill): the validating one would change nothing, as the
        // board's put only checks an index the masks keep inside the page (sy <= 0x1ff, sx <= 0x3ff, stride 512).
        const bool sure=passes==Passes::both&&(unchecked||(fill&&!skip));
        const bool check_pass=passes==Passes::check||(passes==Passes::both&&!sure),write_pass=passes!=Passes::check;
        const unsigned clip_top=r[12]&0x1ff,clip_bottom=r[13]&0x1ff,clip_left=r[16]&0x3ff,clip_right=r[17]&0x3ff,color=r[9]&0xff;
        if(scaled) {
            // D002 and E002 share the uncompressed scaler for nonzero pixels.
            auto render_scaled=[&](bool write) {
                unsigned sy=r[5]&0x1ff;
                const int end=(int(width)-int(endskip))*256;
                for(unsigned iy=0;iy<(height<<8);iy+=ystep,sy=(sy+1)&0x1ff) {
                    if(sy<clip_top || sy>clip_bottom) continue;
                    const uint32_t row_bit=source+(iy>>8)*width*bpp;
                    unsigned sx=r[4]&0x3ff;
                    for(int ix=0;ix<end;ix+=int(xstep),sx=(sx+1)&0x3ff) {
                        if(sx<clip_left || sx>clip_right) continue;
                        const auto pixel=extract(row_bit+unsigned(ix>>8)*bpp,mask);
                        if(pixel)put(size_t(sy)*stride+sx,uint16_t(palette|pixel),write);
                    }
                }
            };
            if(check_pass)render_scaled(false);
            if(write_pass){if(passes==Passes::both)between();render_scaled(true);}
            return ((width<<8)/xstep)*((height<<8)/ystep);
        }
        auto render=[&](bool write) {
            uint32_t offset=source;
            unsigned sy=r[5]&0x1ff;
            for(unsigned y=0;y<height;++y,sy=(command&0x20?sy-1:sy+1)&0x1ff) {
                unsigned sx=r[4]&0x3ff, pre=0,post=0,ix=0;
                uint32_t bit=offset;
                int end=int(width);
                if(skip) {
                    const unsigned packed=extract(bit,0xff); bit+=8;
                    pre=(packed&15)<<((command>>8)&3); post=(packed>>4)<<((command>>10)&3);
                    sx=(flip?sx-pre:sx+pre)&0x3ff; ix=pre; end-=int(post);
                }
                if(sy>=clip_top && sy<=clip_bottom) {
                    if(ix<startskip) {bit+=(startskip-ix)*bpp; ix=startskip;}
                    if(end>int(width)-int(endskip)) end=int(width)-int(endskip);
                    for(;int(ix)<end && clip_left<=clip_right;++ix,sx=(flip?sx-1:sx+1)&0x3ff,bit+=bpp) {
                        if(sx<clip_left || sx>clip_right) {
                            // Every step up to the clip's next column draws nothing: taken at once.
                            const unsigned steps=(flip?sx-clip_right:clip_left-sx)&0x3ff;
                            if(int(ix)+int(steps)>=end) break;
                            ix+=steps-1; bit+=(steps-1)*bpp; sx=(flip?sx-(steps-1):sx+(steps-1))&0x3ff;
                            continue;
                        }
                        const auto pixel=fill?0u:extract(bit,mask);
                        if(fill || opaque_copy || pixel)
                            put(size_t(sy)*stride+sx,uint16_t(palette|(fill || (command&15)==8?color:pixel)),write);
                    }
                }
                if(skip) {
                    offset+=8;
                    if(width>pre+post) offset+=(width-pre-post)*bpp;
                } else offset+=width*bpp;
            }
        };
        if(check_pass)render(false);
        if(write_pass){if(passes==Passes::both)between();render(true);}
        return width*height;
    }

    unsigned StartDma(uint16_t command, BoardBootControls& board, const std::vector<uint8_t>& graphics,
                      bool scenery=false,uint64_t fighter=0,const std::vector<uint16_t>* ram=nullptr) {   // ram: the palette slots' table (main RAM)
        auto draw=fighters.Draw(fighter);
        const auto prepare_fighter_surface=[&]{
            if(!fighter || !fighters_enabled || fighters.enabled())return;
            fighters=mk5presentation::FighterSurface(vram.size());
            fighters.ClearWith(0,vram.size(),[this](size_t pixel){
                const auto tag=BackdropEnabled()?backdrop[pixel]&backdrop_owner:0;
                return uint16_t((vram[pixel]&0x7fff)|tag);
            });
        };
        const auto present_pixel=[&](size_t index){
            fighters.Write(draw,index,uint16_t(vram[index]|(scenery?backdrop_owner:0)),
                           fighter?BloodPixel(index):0);
            MaskBlood(index);
            UpdateBackdrop(index,scenery);
        };
        // Widescreen: a mirrored DMA reaches the layer where it lands in VRAM; one that draws the world (a fighter's floor
        // shadow, by direct DMA) lands at the wide window's column, so it stays under its fighter near an arena's end.
        const bool actor=mk5wide::Layer<uint16_t>::ActorDraw(command);   // a floor shadow
        const int mirror_extra=mk5wide::kExtra-(wide_mirror_world?wide.shift:0);
        if(wide_mirror){const auto [lo,hi]=mk5wide::Span(dma_registers[4],dma_registers[6],dma_registers[10],(command&0x10)!=0);
            wide.Draw(mk5wide::Kind::real,lo+mirror_extra,hi+mirror_extra);}
        if(BackdropEnabled())if(const int art=VentArt(dma_registers,command);art>=0){   // a grate (mk2_vents.hpp): its box in VRAM, and in the layer when mirrored
            const unsigned slot=(dma_palette>>8)&0x7f;const size_t at=(mk2::wide::kPaletteTable+slot*mk2::wide::kPaletteEntry-0x01000000)/16;
            const uint32_t palette=ram&&slot<mk2::wide::kPaletteSlots&&at+1<ram->size()?(*ram)[at]|uint32_t((*ram)[at+1])<<16:0;
            Vent(vents,art,dma_registers,command,0,slot,palette);
            if(wide_mirror)Vent(wide_vents,art,dma_registers,command,mirror_extra,slot,palette);
        }
        if(BackdropEnabled())if(const int art=MoonArt(dma_registers,command);art>=0){Moon(moons,art,dma_registers,command,0);if(wide_mirror)Moon(wide_moons,art,dma_registers,command,mirror_extra);}
        if(BackdropEnabled()&&(command&15)!=12){mk2art::Note(shapes,dma_registers,command,0);if(wide_mirror)mk2art::Note(wide_shapes,dma_registers,command,mirror_extra);}
        // The draw record: VRAM's writer, and the layer's when mirrored (at its own column offset; ROM colours when booked).
        uint32_t vram_author=mk5draw::kUnknown;
        if(wide.book.On()){
            const unsigned slot=(dma_palette>>8)&0x7f;
            const auto cls=fighter?mk5draw::Class::fighter:actor?mk5draw::Class::shadow:scenery?mk5draw::Class::scenery:mk5draw::Class::none;
            auto e=Record(command,dma_registers,dma_palette,slot<wide_slots.size()?wide_slots[slot]:0,cls,wide_mirror&&!wide_mirror_world);
            e.dx=mk5wide::kExtra;vram_author=wide.book.Add(e);
            if(wide_mirror){
                e.booked=wide.booked[slot];if(e.booked)e.art.palette=wide.booked_pointer[slot];e.dx=int16_t(mirror_extra);
                wide.Author(e.booked||e.dx!=mk5wide::kExtra?wide.book.Add(e):vram_author);
            }
        }
        uint16_t* const under=BackdropEnabled()&&!fighter&&!actor&&(!scenery_known||scenery_slots[(dma_palette>>8)&0x7f])?beneath.data():nullptr;
        const int landing=Landing(dma_registers);const bool flat=landing==int(kFlat[0])||landing==int(kFlat[1]);   // a splash on the floor
        if(landing>=0&&!wide.Enabled())Pool(landing,dma_registers[4]&0x3ff,dma_registers[5]&0xff,(command&0x10)!=0,dma_registers[5]>>8&1);
        const auto pixels=Render(command,dma_registers,dma_palette,graphics,[&](size_t index,uint16_t pen,bool write){
            auto& dest=vram.at(index);
            if(write){dest=pen;if(under)under[index]=pen;if(flat)star[index]=uint16_t(pen|0x8000);present_pixel(index);wide.VramAuthor(index,vram_author);
                if(wide_mirror){const int column=int(index&511)+mirror_extra;
                    if(column>=0&&column<mk5wide::kLayerWidth){const size_t at=(index>>9)*mk5wide::kLayerWidth+size_t(column);
                        wide.Write(at,pen,!wide_mirror_world);if(under&&at<layer_beneath.size())layer_beneath[at]=wide.pens[at];if(actor)wide.fixed[at]|=mk5wide::Layer<uint16_t>::kActor;}}}
        },[&]{prepare_fighter_surface();});
        board.dma_command=command; board.io[18]&=uint16_t(~2);
        return pixels;
    }
    // A draw's record (mk5_draw_record.hpp) from the registers Render reads; palette: the ROM pointer its slot holds.
    static mk5draw::Draw Record(uint16_t command,const std::array<uint16_t,18>& r,uint16_t palette_register,uint32_t palette,mk5draw::Class cls,bool fixed){
        const bool fill=(command&15)==12;
        uint32_t source=fill?0:r[2]|(uint32_t(r[3])<<16);if(source>=0xf8000000)source-=0xf8000000;
        mk5draw::Draw e;
        e.art={source,palette>=0xff800000u?palette:0,uint16_t(r[6]&0x3ff),uint16_t(r[7]&0x3ff),uint16_t(command&mk5draw::Art::kBits)};
        e.command=command;e.x=r[4]&0x3ff;e.y=r[5]&0x1ff;e.left=r[16]&0x3ff;e.right=r[17]&0x3ff;e.top=r[12]&0x1ff;e.bottom=r[13]&0x1ff;
        e.lrskip=r[0];e.xstep=r[10]?r[10]:0x100;e.ystep=r[11]?r[11]:0x100;e.pal=palette_register&0x7f00;e.colour=uint16_t(e.pal|(r[9]&255));
        e.cls=fill?mk5draw::Class::fill:cls;e.fixed=fixed;return e;
    }
    // The ROM palette each slot holds (mk2::wide::kPaletteTable, read by BootOps::WideSlots) and the program ROM: the draw
    // record's keys and fades; not state.
    std::array<uint32_t,mk2::wide::kPaletteSlots> wide_slots{};const std::vector<uint8_t>* wide_rom=nullptr;
    // One slot's fade (mk5draw::SlotFade): its colours in the palette RAM against the ROM palette it holds; kNoFade without one.
    uint16_t WideFade(unsigned slot)const{return PaletteFade(slot<wide_slots.size()?wide_slots[slot]:0,slot);}
    uint16_t PaletteFade(uint32_t pointer,unsigned slot)const{   // the slot's colours against the ROM palette at `pointer`
        if(!wide_rom||pointer<0xff800000u||size_t(pointer-0xff800000u)/8+2*257>wide_rom->size())return mk5draw::kNoFade;
        const auto rom=[&](uint32_t bit){const size_t at=(bit-0xff800000u)/8;return unsigned((*wide_rom)[at]|(*wide_rom)[at+1]<<8);};
        return mk5draw::SlotFade(std::min(rom(pointer),256u),[&](unsigned k){return rom(pointer+16+16*k);},[&](unsigned k){return unsigned(palette_ram[slot*256+k]);});
    }
    // mk5draw::SlotShade: the slot's palette RAM against the ROM palette it names (256: exactly, no fade, no colour the game
    // put there).
    uint16_t WideShade(unsigned slot,bool exact_only=false)const{return PaletteShade(slot<wide_slots.size()?wide_slots[slot]:0,slot,exact_only);}
    uint16_t PaletteShade(uint32_t pointer,unsigned slot,bool exact_only=false)const{   // the slot's colours against the ROM palette at `pointer`
        if(!wide_rom||pointer<0xff800000u||size_t(pointer-0xff800000u)/8+2*257>wide_rom->size())return mk5draw::kNoFade;
        const auto rom=[&](uint32_t bit){const size_t at=(bit-0xff800000u)/8;return unsigned((*wide_rom)[at]|(*wide_rom)[at+1]<<8);};
        return mk5draw::SlotShade(std::min(rom(pointer),256u),[&](unsigned k){return rom(pointer+16+16*k);},[&](unsigned k){return unsigned(palette_ram[slot*256+k]);},exact_only);
    }
    bool WideSlotExact(unsigned slot)const{return WideShade(slot,true)==256;}
    // mk5draw::SlotCycle: the slot's palette RAM as the ROM palette it names with entries moved (a cycle's phase, 0: none).
    uint64_t WideCycle(unsigned slot,std::array<uint64_t,4>& moved)const{
        moved={};const uint32_t pointer=slot<wide_slots.size()?wide_slots[slot]:0;
        if(!wide_rom||pointer<0xff800000u||size_t(pointer-0xff800000u)/8+2*257>wide_rom->size())return 0;
        const auto rom=[&](uint32_t bit){const size_t at=(bit-0xff800000u)/8;return unsigned((*wide_rom)[at]|(*wide_rom)[at+1]<<8);};
        return mk5draw::SlotCycle(std::min(rom(pointer),256u),[&](unsigned k){return rom(pointer+16+16*k);},[&](unsigned k){return unsigned(palette_ram[slot*256+k]);},moved);
    }
    void WideExact(mk5draw::Frame& to)const{to.Shades([&](unsigned slot){return slot<wide_slots.size()?wide_slots[slot]:0u;},[&](unsigned slot){return WideShade(slot);},
                                                      [&](unsigned slot,std::array<uint64_t,4>& moved){return WideCycle(slot,moved);});}
    // The scenery blocks' contexts made since the last call (the scanout hands them to the frame record).
    std::vector<mk5draw::Context> WideContexts()const{return std::exchange(wide.contexts,{});}
    void WideFades(std::array<uint16_t,128>& to)const{for(unsigned slot=0;slot<to.size();++slot)to[slot]=WideFade(slot);}
    // Widescreen (mk2_task_batch.cpp): the frame as the shadow pass composes it over all 512 VRAM columns. Each frame starts
    // from its page as VRAM holds it at the queue reset (after the page clear); the shadow walk draws its entries with the
    // wide clip; every other draw of the frame (DMAs not staged by the walk, the page clear, CPU writes) is mirrored as it
    // happens. Not in save states (shortcut, until W4).
    bool margin_streamer=false,margin_streaming=false;   // the scenery streamer has run since the pool reset / is running
    uint32_t margin_fault_pc=0;   // the last fault's PC (bit 0: in the walk, bit 1: an exception)
    uint64_t margin_streamer_skips=0;   // frames whose shadow walk ran without the streamer
    uint64_t margin_faults=0;   // shadow passes left incomplete (an outside PC, a refused access, a refused DMA)
    bool wide_walk_drawn=false;   // this frame's walk entries are in the layer: their real DMAs are not mirrored
    bool wide_mirror=false;       // set around a real DMA that the layer takes too
    // The wide layer (mk5_wide.hpp): pens, floor stains, marks and writers over both pages.
    mk5wide::Layer<uint16_t> wide;
    bool wide_hud=false,wide_mirror_world=false;   // a list with a screen-fixed camera (the HUD); a mirrored real DMA of scenery
    void MarkCleared(size_t index){wide.MarkCleared(index);vent_pen[(index>>17)&1]=vram[index];}
    // The vents (mk2_vents.hpp), for the Remastered scanout: the grates' boxes drawn on each page of VRAM and of the wide
    // layer since the page's build began (StartVents, at the frame's queue reset: after its page clear, before its draws),
    // and the pen of each VRAM page's last clear (the layer keeps its own, line by line). Recorded with the backdrop (the
    // Remastered presentation).
    mk2::vents::Pages vents,wide_vents;std::array<uint16_t,2> vent_pen{};
    void StartVents(unsigned page_row){const unsigned page=(page_row>>8)&1;vents[page].clear();wide_vents[page].clear();moons[page].clear();wide_moons[page].clear();shapes[page].clear();wide_shapes[page].clear();}
    // The moons' anchors (mk5_look23.hpp, Remastered): their boxes on each page of VRAM and of the layer, kept as the vents'.
    mk5look23::MoonPages moons,wide_moons;
    mk2art::ShapePages shapes,wide_shapes;   // the nearer planes of the looks of 20/12 (mk2_art.hpp), kept as the moons'; not state: a load shows one build without them
    static int MoonArt(const std::array<uint16_t,18>& r,uint16_t command){
        if((command&15)==12)return -1;
        uint32_t source=r[2]|(uint32_t(r[3])<<16);if(source>=0xf8000000)source-=0xf8000000;
        return mk5look23::FindMoon(source,r[6]&0x3ff,r[7]&0x3ff,(command&0x10)!=0);
    }
    static void Moon(mk5look23::MoonPages& to,int art,const std::array<uint16_t,18>& r,uint16_t command,int dx){
        const auto& a=mk5look23::kMoonArts[art];
        const auto corner=mk5draw::ArtCorner(command,r[4],r[5],mk5draw::Art{a.source,0,a.width,a.height,0},r[0]);
        const mk5look23::MoonBox box{int16_t(corner.first+dx),uint16_t(corner.second),uint8_t(art),(command&0x10)!=0,(command&0x20)!=0};
        auto& page=to[(r[12]>>8)&1];
        if(page.size()<mk2::vents::kMost&&std::find(page.begin(),page.end(),box)==page.end())page.push_back(box);
    }
    // The main RAM, for the Remastered scanout's stage looks (the palette slots' table, mk2::wide::kPaletteTable); set with
    // wide_rom by BootOps; not state.
    const std::vector<uint16_t>* slot_ram=nullptr;
    const std::vector<uint8_t>* look_graphics=nullptr;   // the graphics ROM, for the looks' moons (set with slot_ram)
    static int VentArt(const std::array<uint16_t,18>& r,uint16_t command){
        if((command&15)==12)return -1;   // a fill reads no art
        uint32_t source=r[2]|(uint32_t(r[3])<<16);if(source>=0xf8000000)source-=0xf8000000;
        return mk2::vents::Find(source,r[6]&0x3ff,r[7]&0x3ff);
    }
    // A grate's draw at registers r into `to` (dx: the target's column offset); its page is its clip's; palette: the ROM
    // palette its slot holds (0: none).
    static void Vent(mk2::vents::Pages& to,int art,const std::array<uint16_t,18>& r,uint16_t command,int dx,unsigned slot,uint32_t palette){
        const auto& a=mk2::vents::kArts[art];
        const auto corner=mk5draw::ArtCorner(command,r[4],r[5],mk5draw::Art{a.source,0,a.width,a.height,0},r[0]);
        const mk2::vents::Box box{int16_t(corner.first+dx),uint16_t(corner.second),uint8_t(art),uint8_t(slot),(command&0x20)!=0,palette};
        auto& page=to[(r[12]>>8)&1];
        if(page.size()<mk2::vents::kMost&&std::find(page.begin(),page.end(),box)==page.end())page.push_back(box);
    }
    // A vent's light, of 256: the game's fade of its grate's palette, from the palette RAM as it is now.
    unsigned VentFade(const mk2::vents::Box& box)const{const auto fade=PaletteFade(box.palette,box.slot);return fade==mk5draw::kNoFade?256u:fade;}
    // The frame ends at the display interrupt: the margins without a scenery layer's art are masked.
    void EndWideFrame(){wide.EndFrame();}
    std::vector<uint32_t> wide_walk_entries;   // queue cursors of the walk's entries this frame (real staging)
    // The table's marker: the shadow's entries after it wait (wide_pending) until the drain reaches the real entries after
    // it (from wide_post_key on), so the floor shadows drawn at the marker stay under the world objects, as in VRAM.
    bool wide_shadow_post=false,wide_real_post=false;uint32_t wide_post_key=0;bool wide_post_keyed=false;
    // An entry for the layer: fixed, a screen-fixed (HUD) draw; outside, an object the arcade has not built yet (WideFresh):
    // its margin columns only; layer, its scenery layer (the walk's table entry, mk5wide::Band; -1: none).
    struct WideDraw{std::array<uint16_t,12> entry;bool fixed;bool outside=false;int layer=-1;uint64_t piece=0;mk5draw::FloorLine line{};   // piece, line: the draw record's (not state)
        template<class A> friend void Fields(A& a,WideDraw& d){a(d.entry,d.fixed,d.outside,d.layer);}};
    std::vector<WideDraw> wide_pending;
    // A scenery layer's entries (a list or a callback of the walk's table) wait in wide_plane until it ends (WidePlane), so
    // its art is measured whole (mk5wide::MeasureBand).
    struct WideStaged{std::array<uint16_t,12> entry;bool fresh;uint32_t object;bool floor;bool still;mk5draw::FloorLine line;};   // object: the drawer's (0: none); floor: a floor line; still: its x velocity is 0
    int wide_layer=0;int16_t wide_camera=0,wide_camera_y=0;int wide_slot=-1;std::vector<WideStaged> wide_plane;   // the waiting list's camera x and y (mk2::wide::kCameraY) and far plane slot (-1: none)
    // The objects on the pool's free list when the shadow pass starts (sorted): one the shadow walk stages was built by the
    // shadow's own streamer run. The real streamer builds only every 8 frames, so such an object that reaches the arcade's
    // columns is not on the arcade screen yet: it draws only its margin columns (WideDraw::outside).
    std::vector<uint32_t> wide_free;
    // The palette slots' ROM pointers when the shadow pass starts (mk2::wide::kPaletteTable); not state (the pass never spans
    // a batch). A shadow draw in a slot the pass booked for another palette takes its colours from the ROM (Layer::Book).
    std::array<uint32_t,mk2::wide::kPaletteSlots> wide_palettes{};
    // Far-plane objects the shadow walk staged moving (x velocity long 16.16, not 0): the red-sky arena's dragons. The game
    // flies each across the arcade's screen: it puts the object just off one side of that screen, moves it by its
    // velocity, parks it once it is off the other side (velocity 0), waits and starts again. The wide picture shows more
    // of the plane than that screen (the margins, and the plane's own place under the wide camera: wide_delta), so the
    // game's flight would start out of nothing inside the picture, stand still at its end and then vanish. Here each
    // flight goes from one edge of the wide picture to the other:
    //  - a flight the game starts off the arcade's screen but inside the wide picture is shown further back on its way
    //    (lead, columns), where it starts just off the picture's edge, and keeps that distance all the way;
    //  - when the game parks the object off the arcade's screen, the flight goes on by itself (a WideGhost: its velocity
    //    and its recorded wing cycle) until it has left the picture, the next flight starting meanwhile;
    //  - so does a flight whose object the game stops staging while it flies off the arcade's screen (it frees it there,
    //    a cloud past the round window's wall): WideOrphans draws it as its list ends.
    // An object the game stops well inside the arcade's own screen stays where it is shown; a parked one is not drawn, even
    // when the walking camera brings it back over the screen's edge (the arcade's stands there, its wings still, and
    // vanishes). One not staged for kMoverKeep frames, with no flight going on, is forgotten (freed, reused), and so are all of them when the game resets its object pool (a new scene). Nothing but the game's own velocity and poses is used; the acceptance counts a
    // ghost's draws (wide_flown) like any other of the shadow's.
    struct WideFlight{std::array<uint16_t,12> entry;int16_t hot;template<class A> friend void Fields(A& a,WideFlight& f){a(f.entry,f.hot);}};
    struct WideGhost{int32_t velocity=0,park_x=0;uint32_t parked=0;int16_t lead=0;uint32_t id=0;std::vector<WideFlight> flight;
        template<class A> friend void Fields(A& a,WideGhost& g){a(g.velocity,g.park_x,g.parked,g.lead,g.id,g.flight);}};
    // slot, x, off: its list's far plane, x position long and whether it was off the arcade's screen when last staged.
    struct WideMover{uint32_t object=0,seen=0;int32_t velocity=0;int16_t lead=0;uint8_t flying=0;uint32_t id=0;std::vector<WideFlight> flight;std::vector<WideGhost> ghosts;
        int8_t slot=-1;int32_t x=0;uint8_t off=0;
        template<class A> friend void Fields(A& a,WideMover& m){a(m.object,m.seen,m.velocity,m.lead,m.flying,m.id,m.flight,m.ghosts,m.slot,m.x,m.off);}};
    // Debug (wide.debug, the acceptance): each flight's draw in a build: its id (bit 0: the game started it on the
    // arcade's own screen, a scene that opens with the object in view), its layer columns and whether the game's object
    // is on the arcade's own screen now (a ghost's is not).
    struct WideSeen{uint32_t id;int16_t lo,hi;bool on_arcade;};
    std::vector<WideSeen> wide_seen,wide_seen_done;uint32_t wide_flights=0;   // wide_flights: flights started (their ids; state)
    static constexpr uint32_t kMoverKeep=8,kFlightOut=600;static constexpr size_t kFlight=48;static constexpr int kFlightEdge=8,kFlightJump=64;   // kFlightOut: frames, a bound
    std::array<int16_t,10> wide_delta{};   // per scroll slot, this pass: the shadow's camera minus the arcade's (columns); not state
    std::vector<WideMover> wide_moving;uint32_t wide_frame=0;uint64_t wide_flown=0;   // wide_flown: ghost draws (diagnostics)
    static int EntryX(const std::array<uint16_t,12>& e){const int x=e[4]&0x3ff;return x>=768?x-1024:x;}
    static std::array<uint16_t,12> EntryAt(std::array<uint16_t,12> e,int x){e[4]=uint16_t((e[4]&~0x3ffu)|(unsigned(x)&0x3ffu));return e;}
    // The entries to draw for an object of a far list (x: its x position long, screen: its x on the plane's screen under
    // the shadow's camera, both from the game's RAM): its own, and its earlier flights still crossing the picture.
    std::vector<std::array<uint16_t,12>> WideMove(uint32_t object,int32_t velocity,int32_t x,int screen,const std::array<uint16_t,12>& entry){
        if(wide_slot<0)return {entry};
        if(const unsigned slot=(entry[8]>>8)&0x7f;slot<wide_palettes.size()&&(wide_palettes[slot]==mk2::wide::kSpies[0]||wide_palettes[slot]==mk2::wide::kSpies[1]))return {entry};
        auto it=std::find_if(wide_moving.begin(),wide_moving.end(),[&](const WideMover& m){return m.object==object;});
        if(!velocity&&it==wide_moving.end())return {entry};
        if(it==wide_moving.end()){wide_moving.push_back({});it=wide_moving.end()-1;it->object=object;}
        auto& m=*it;m.seen=wide_frame;
        const auto [lo,hi]=WideSpan(entry);   // VRAM columns under the shadow's camera
        const int delta=wide_delta[size_t(wide_slot)];
        // On the arcade's own screen: more than its edge columns (the game starts a flight with the object's first columns there).
        const bool on_arcade=std::min(hi+delta,mk2::wide::kMargin+400)-std::max(lo+delta,mk2::wide::kMargin)>kFlightEdge;
        // Across the edge it flies to: parked there, it is on its way out, however much of it the camera's walk has left on that screen.
        const bool leaving=m.velocity<0?lo+delta<mk2::wide::kMargin:hi+delta>mk2::wide::kMargin+400;
        std::vector<std::array<uint16_t,12>> shown;
        if(velocity&&m.flying&&!m.flight.empty()&&std::abs((x>>16)-(m.x>>16))>kFlightJump){   // the next flight, its park never staged: the one before goes on
            m.ghosts.push_back({m.velocity,m.x,wide_frame,m.lead,m.id,std::move(m.flight)});m.flight.clear();m.flying=0;
        }
        m.slot=int8_t(wide_slot);m.x=x;m.off=!on_arcade;
        if(velocity){
            if(!m.flying){   // a flight starts: off the arcade's screen, it starts off the wide picture's edge too
                m.flying=1;m.flight.clear();m.lead=0;m.id=++wide_flights<<1|uint32_t(on_arcade);
                if(!on_arcade){
                    const int left=lo+mk5wide::kExtra,right=hi+mk5wide::kExtra;   // layer columns
                    if(velocity<0&&left<mk5wide::kLayerWidth)m.lead=int16_t(mk5wide::kLayerWidth-left);
                    else if(velocity>0&&right>0)m.lead=int16_t(-right);
                }
            }
            m.velocity=velocity;
            m.flight.push_back({entry,int16_t(EntryX(entry)-screen)});
            if(m.flight.size()>kFlight)m.flight.erase(m.flight.begin());
            shown.push_back(EntryAt(entry,EntryX(entry)+m.lead));
        }else if(m.flying&&(!on_arcade||leaving)&&!m.flight.empty()){   // parked off the arcade's screen: the flight goes on by itself
            m.ghosts.push_back({m.velocity,x,wide_frame,m.lead,m.id,std::move(m.flight)});m.flight.clear();m.flying=0;
        }else if(m.flying)shown.push_back(EntryAt(entry,EntryX(entry)+m.lead));   // stopped on the arcade's screen: as shown
        const bool waits=!velocity&&!m.flying;   // parked, its flight over or going on by itself: never drawn, though the camera's walk brings it back over the screen's edge
        WideGhosts(m,(x>>16)-screen,entry[5]&0x100u,shown);   // the list's camera under the shadow
        if(wide.debug&&m.flying){const auto [a,b]=WideSpan(shown.front());wide_seen.push_back({m.id,int16_t(a+mk5wide::kExtra),int16_t(b+mk5wide::kExtra),on_arcade});}
        // A flight shown away from the game's object is no part of the arcade's picture: the build's world is the shadow's.
        if((m.flying&&m.lead)||!m.ghosts.empty()||(waits&&on_arcade))wide.Whole();
        return shown;
    }
    // The flights of objects of the waiting far list that the game did not stage this frame (WideMove's): one flying off
    // the arcade's screen turns into a ghost, as a parked one does, and every ghost goes on. Once a frame per object.
    std::vector<std::array<uint16_t,12>> WideOrphans(){
        std::vector<std::array<uint16_t,12>> shown;
        if(wide_slot<0)return shown;
        for(auto& m:wide_moving)if(m.slot==wide_slot&&m.seen!=wide_frame){
            if(m.flying&&m.off&&!m.flight.empty()){m.ghosts.push_back({m.velocity,m.x,wide_frame,m.lead,m.id,std::move(m.flight)});m.flight.clear();m.flying=0;}
            if(m.ghosts.empty())continue;
            m.seen=wide_frame;WideGhosts(m,wide_camera,uint16_t(wide.page<<8),shown);
            if(!m.ghosts.empty())wide.Whole();
        }
        return shown;
    }
    // A mover's ghosts this frame under the list's camera (columns) on the page (the y register's bit 8), into shown.
    void WideGhosts(WideMover& m,int camera,unsigned page_bit,std::vector<std::array<uint16_t,12>>& shown){
        for(size_t g=0;g<m.ghosts.size();){
            auto& ghost=m.ghosts[g];const size_t n=ghost.flight.size();size_t period=n;
            // The wing cycle: the shortest period whose last frames repeat the ones before (image source), else the whole record.
            const auto source=[&](size_t i){return uint32_t(ghost.flight[i].entry[2])|uint32_t(ghost.flight[i].entry[3])<<16;};
            for(size_t p=4;p<=n/2&&period==n;++p){bool same=true;for(size_t k=0;k<p&&same;++k)same=source(n-1-k)==source(n-1-k-p);if(same)period=p;}
            const uint32_t t=wide_frame-ghost.parked+1;const auto& pose=ghost.flight[n-period+t%period];
            const int at=int((int64_t(ghost.park_x)+int64_t(ghost.velocity)*t)>>16)-camera+ghost.lead+pose.hot;
            auto e=EntryAt(pose.entry,at);
            e[5]=uint16_t((e[5]&~0x100u)|page_bit);   // the y register's page bit: this frame's page
            const auto [a,b]=WideSpan(e);
            const bool gone=ghost.velocity<0?b+mk5wide::kExtra<=0:a+mk5wide::kExtra>=mk5wide::kLayerWidth;
            if(gone||t>kFlightOut||at<-256||at>=768){m.ghosts.erase(m.ghosts.begin()+std::ptrdiff_t(g));continue;}
            shown.push_back(e);++wide_flown;++g;
            if(wide.debug)wide_seen.push_back({ghost.id,int16_t(a+mk5wide::kExtra),int16_t(b+mk5wide::kExtra),false});
        }
    }
    bool WideFresh(uint32_t object)const{return std::binary_search(wide_free.begin(),wide_free.end(),object);}
    // An entry's columns in the layer [first, last) from its x (10-bit DMA x read as -256..767), width, X step and flip.
    static std::pair<int,int> WideSpan(const std::array<uint16_t,12>& e){return mk5wide::Span(e[4],e[6],e[10],(e[1]&0x10)!=0);}
    static bool WideOnArcade(const std::array<uint16_t,12>& e){
        const auto [lo,hi]=WideSpan(e);return hi>mk2::wide::kMargin&&lo<mk2::wide::kMargin+400;
    }
    void EnableWide(){wide.Enable(vram,false);}   // from what VRAM already holds; the stains' layer comes with the first stain
    bool WideEnabled()const{return wide.Enabled();}
    void StartWideFrame(unsigned page_row){
        wide.StartFrame(page_row,vram,blood_layer);
        wide_walk_entries.clear();wide_walk_drawn=false;wide_shadow_post=wide_real_post=wide_post_keyed=false;wide_pending.clear();
        wide_plane.clear();wide_layer=0;
        wide_seen_done.swap(wide_seen);wide_seen.clear();
        ++wide_frame;wide_moving.erase(std::remove_if(wide_moving.begin(),wide_moving.end(),[&](const WideMover& m){return wide_frame-m.seen>kMoverKeep;}),wide_moving.end());
    }
    // Every VRAM store that is no DMA (CPU words, the pixblt, the page clear's line copies) comes here: VRAM's writer is the
    // CPU, or the clear for whole lines (as Layer::Mirror tells them).
    void MirrorWide(size_t start,size_t count){
        if(wide.book.On())std::fill_n(wide.book.vram.begin()+std::ptrdiff_t(start),count,!(start&511)&&count&&!(count&511)?mk5draw::kClear:mk5draw::kCpu);
        wide.Mirror(vram,start,count);
        if(BackdropEnabled()&&wide.Enabled()&&!(start&511)&&count&&!(count&511)){layer_beneath.resize(wide.pens.size());   // a page clear
            const size_t from=(start>>9)*mk5wide::kLayerWidth,many=(count>>9)*mk5wide::kLayerWidth;std::copy_n(wide.pens.begin()+from,many,layer_beneath.begin()+from);}
    }
    uint32_t WideBloodPixel(size_t index)const{const auto pixel=wide.blood.empty()?0:wide.blood[index];return pixel?ExpandRgb555(pixel):0;}
    // One entry staged by the shadow walk (r0..r11 as the queue holds them) with the board's current clip; false when the
    // board's DMA would refuse it (it then draws nothing). A scenery entry waits for its layer's end.
    bool WideEntry(const std::array<uint16_t,12>& entry,const std::vector<uint8_t>& graphics,bool fresh=false,uint32_t object=0,bool floor=false,bool still=false,
                   const mk5draw::FloorLine& line={}){
        if(!wide_hud){wide_plane.push_back({entry,fresh,object,floor,still,line});return true;}
        return WidePlace({entry,true,fresh&&WideOnArcade(entry),-1,0,{}},graphics);
    }
    bool WidePlace(const WideDraw& draw,const std::vector<uint8_t>& graphics){
        if(wide_shadow_post){wide_pending.push_back(draw);return true;}
        return DrawWide(draw,graphics);
    }
    void FlushWide(const std::vector<uint8_t>& graphics){for(const auto& e:wide_pending)DrawWide(e,graphics);wide_pending.clear();}
    // A list or callback starts (or ends) in the shadow walk: the waiting layer is measured and placed.
    bool WideList(const std::vector<uint8_t>& graphics){const bool placed=WidePlane(graphics);++wide_layer;return placed;}
    bool WidePlane(const std::vector<uint8_t>& graphics){
        if(wide_plane.empty())return true;
        // An entry the board would refuse (its source outside the graphics: a stale object that only the shadow's wider
        // window stages, the game never draws it) is left out of the layer.
        // Measured over the shadow's whole clip (the layer and kReach columns on each side): a far plane's art ends are
        // known before they reach the wide screen (mk5wide::Layer::Learn).
        constexpr int kOrigin=mk5wide::kReach,kCanvas=mk5wide::kLayerWidth+2*mk5wide::kReach;
        std::vector<std::array<uint16_t,18>> draws;std::vector<std::pair<int,int>> meant;std::vector<uint8_t> refused;
        const auto measure=[&]{
            draws.clear();meant.clear();
            for(const auto& staged:wide_plane){
                const auto& e=staged.entry;const auto [a,b]=mk5wide::Span(e[4],e[6],e[10],(e[1]&0x10)!=0);
                auto canvas=LayerRegisters(e);canvas[4]=uint16_t((e[4]+kOrigin+mk5wide::kExtra)&0x3ff);canvas[17]=kCanvas-1;
                draws.push_back(canvas);meant.push_back({a+kOrigin+mk5wide::kExtra,b+kOrigin+mk5wide::kExtra});
            }
            refused.assign(draws.size(),0);
            return mk5wide::MeasureBand(uint16_t(wide_layer),draws,meant,[&](const std::array<uint16_t,18>& r,auto&& put){
                try{Render(r[1],r,r[8],graphics,[&](size_t index,uint16_t,bool){put(index);},[]{},kCanvas,Passes::check);return true;}   // the check pass (write false) gives every pixel
                catch(const std::runtime_error&){refused[size_t(&r-draws.data())]=1;return false;}},[](size_t,int,int){},kCanvas,kOrigin,&wide.shapes,wide.debug);
        };
        auto band=measure();
        if(std::find(refused.begin(),refused.end(),1)!=refused.end()){   // measured again without the refused entries
            for(size_t n=wide_plane.size();n--;)if(refused[n])wide_plane.erase(wide_plane.begin()+std::ptrdiff_t(n));
            band=measure();
        }
        if(wide.debug)for(const auto& staged:wide_plane){const auto& e=staged.entry;const auto [a,b]=mk5wide::Span(e[4],e[6],e[10],(e[1]&0x10)!=0);
            wide.notes.push_back({uint16_t(wide_layer),uint32_t(e[2]|uint32_t(e[3])<<16),uint16_t(e[5]&0xff),   // the row within its page
                int16_t(a+mk5wide::kExtra),int16_t(b+mk5wide::kExtra),wide_camera});}
        wide.Measured(wide_slot,wide_camera,std::move(band));
        std::vector<mk5wide::Layer<uint16_t>::Block> blocks;
        if(wide.book.On()){   // F2: the blocks' keys and contexts (mk5wide::Layer::Pieces)
            const auto rom=[&](uint32_t bit)->unsigned{const size_t at=(bit-0xff800000u)/8;return wide_rom&&bit>=0xff800000u&&at+1<wide_rom->size()?unsigned((*wide_rom)[at]|(*wide_rom)[at+1]<<8):0;};
            blocks.resize(wide_plane.size());
            for(size_t i=0;i<wide_plane.size();++i){
                const auto& r=draws[i];auto& k=blocks[i];const unsigned slot=(r[8]>>8)&0x7f;
                k.r=r;k.x=wide_plane[i].entry[4];k.object=wide_plane[i].object;k.still=wide_plane[i].still;k.list=wide_layer;k.shaped=true;
                // A floor line is a neighbour, never a block: the floor is one picture read by lines (its own slice of F2).
                k.unscaled=!wide_plane[i].floor&&(!r[10]||r[10]==0x100)&&(!r[11]||r[11]==0x100);
                k.pointer=slot<wide_palettes.size()?(wide.booked[slot]?wide.booked_pointer[slot]:wide_palettes[slot]):0;
                k.art=Record(r[1],r,r[8],k.pointer,mk5draw::Class::scenery,false).art;
            }
            const auto exact=[&](unsigned slot){return slot<wide_palettes.size()&&!wide.booked[slot]&&wide_palettes[slot]==wide_slots[slot]&&WideSlotExact(slot);};
            // The picture is the whole art: drawn without the board's vertical clip (r12/r13), which cuts some builds' rows.
            wide.Pieces(blocks,kCanvas,wide_camera,[&](size_t i,auto&& put){
                    auto r=draws[i];r[12]=0;r[13]=0x1ff;
                    try{Render(r[1],r,r[8],graphics,[&](size_t index,uint16_t pen,bool write){if(write)put(index,pen);},[]{},kCanvas,Passes::write);}
                    catch(const std::runtime_error&){}},
                rom,[&](unsigned slot,std::array<uint64_t,4>& moved)->uint64_t{
                    if(!(slot<wide_palettes.size()&&!wide.booked[slot]&&wide_palettes[slot]==wide_slots[slot]))return 0;
                    return WideSlotExact(slot)?1:WideShade(slot)==mk5draw::kNoFade?WideCycle(slot,moved):0;},
                [&](unsigned slot,unsigned k){return unsigned(palette_ram[slot*256+k]);},wide_camera_y);
            for(size_t i=0;i<wide_plane.size();++i){   // a floor line: its key names its picture's first tile (the window finds each)
                const auto& line=wide_plane[i].line;if(line.row<0)continue;
                auto d=Record(draws[i][1],draws[i],draws[i][8],blocks[i].pointer,mk5draw::Class::scenery,false);d.floor=line;
                if(!d.art.palette)continue;
                blocks[i].piece=mk5draw::FloorTileKey(d,0);
                if(wide.fight&&exact((draws[i][8]>>8)&0x7f))wide.FloorTiles(d,graphics,rom);
            }
        }
        bool placed=true;
        // A build whose world is the shadow's draws alone (an offset window, far planes at their even pace) has no arcade
        // columns to keep to: its planes stand elsewhere, and an object the arcade has not built yet is drawn whole.
        for(size_t i=0;i<wide_plane.size();++i){const auto& [e,fresh,object,floor,still,line]=wide_plane[i];
            placed&=WidePlace({e,false,fresh&&!wide.whole&&WideOnArcade(e),wide_layer,blocks.empty()?0:blocks[i].piece,line},graphics);}
        wide_plane.clear();return placed;
    }
    // An entry's registers for the layer: x in layer columns, the layer's own clip.
    std::array<uint16_t,18> LayerRegisters(const std::array<uint16_t,12>& entry)const{
        auto r=dma_registers;std::copy(entry.begin(),entry.end(),r.begin());
        r[4]=mk5wide::LayerX(r[4]);r[16]=0;r[17]=mk5wide::kLayerWidth-1;return r;
    }
    bool DrawWide(const WideDraw& draw,const std::vector<uint8_t>& graphics){
        auto r=LayerRegisters(draw.entry);
        {const auto [a,b]=mk5wide::Span(draw.entry[4],draw.entry[6],draw.entry[10],(draw.entry[1]&0x10)!=0);
            wide.Draw(mk5wide::Kind::shadow,a+mk5wide::kExtra,b+mk5wide::kExtra,draw.layer);
            if(wide.debug){const auto [first,last]=mk5wide::Rows(r);
                wide.placed.push_back({int16_t(a+mk5wide::kExtra),int16_t(b+mk5wide::kExtra),uint16_t(first),uint16_t(std::max(last-first,0)),
                                       uint32_t(draw.entry[2]|uint32_t(draw.entry[3])<<16),draw.entry[1],draw.fixed,int16_t(draw.layer)});}}
        if(draw.outside){   // the margin columns only (an object the arcade has not built yet)
            const int first=mk5wide::kWideMargin-wide.shift,last=first+mk5wide::kVisible;   // the arcade's columns in the wide window
            auto left=r,right=r;left[17]=uint16_t(std::max(first,1)-1);right[16]=uint16_t(std::min(last,mk5wide::kLayerWidth-1));
            return (first<=0||RenderLayer(left,graphics,false,&draw))&&(last>=mk5wide::kLayerWidth||RenderLayer(right,graphics,false,&draw));
        }
        return RenderLayer(r,graphics,draw.fixed,&draw);
    }
    // Layer registers drawn into the layer; fixed: screen-fixed pixels. The draw record: the draw at these registers (its
    // layer x and clip), its class from `draw`.
    bool RenderLayer(const std::array<uint16_t,18>& r,const std::vector<uint8_t>& graphics,bool fixed=false,const WideDraw* draw=nullptr){
        if(BackdropEnabled())if(const int art=VentArt(r,r[1]);art>=0){const unsigned slot=(r[8]>>8)&0x7f;   // a grate (mk2_vents.hpp): its box in the layer
            Vent(wide_vents,art,r,r[1],0,slot,slot<wide_palettes.size()&&!wide.booked[slot]?wide_palettes[slot]:0);}
        if(BackdropEnabled())if(const int art=MoonArt(r,r[1]);art>=0)Moon(wide_moons,art,r,r[1],0);
        if(BackdropEnabled()&&(r[1]&15)!=12)mk2art::Note(wide_shapes,r,r[1],0);
        if(wide.book.On()){
            const unsigned slot=(r[8]>>8)&0x7f;const bool held=draw&&draw->fixed;
            const auto cls=mk5wide::Layer<uint16_t>::ActorDraw(r[1])?mk5draw::Class::shadow:held?mk5draw::Class::fixed:draw&&draw->layer>=0?mk5draw::Class::scenery:mk5draw::Class::none;
            auto e=Record(r[1],r,r[8],wide.booked[slot]?wide.booked_pointer[slot]:slot<wide_palettes.size()?wide_palettes[slot]:0,cls,held);
            e.layer=true;e.booked=wide.booked[slot];e.piece=draw?draw->piece:0;if(draw)e.floor=draw->line;wide.Author(wide.book.Add(e));
        }
        // mk5wide::Layer::Write through plain pointers (the render's stores cannot move the layer).
        uint16_t* const pens=wide.pens.data();uint8_t* const marks=wide.fixed.data();uint16_t* const stains=wide.blood.empty()?nullptr:wide.blood.data();
        const size_t size=wide.pens.size();const uint16_t booked=wide.booked[(r[8]>>8)&0x7f]?wide.kBooked:0;   // Layer::Book
        const uint8_t actor=mk5wide::Layer<uint16_t>::ActorDraw(r[1])?mk5wide::Layer<uint16_t>::kActor:0;   // a floor shadow
        uint16_t* const under=scenery_known&&!actor&&!fixed&&layer_beneath.size()==size&&(booked?draw&&draw->layer>=0:scenery_slots[(r[8]>>8)&0x7f])?layer_beneath.data():nullptr;
        const int landing=Landing(r);const bool flat=landing==int(kFlat[0])||landing==int(kFlat[1]);
        if(landing>=0){const unsigned page=r[5]>>8&1;if(wide_star.size()!=size)wide_star.assign(size,0);Pool(landing,int(r[4])-mk5wide::kExtra+wide.page_shift[page],r[5]&0xff,(r[1]&0x10)!=0,page);}
        try{
            Render(r[1],r,r[8],graphics,[&](size_t i,uint16_t pen,bool write){
                if(!write||i>=size)return;
                pens[i]=uint16_t(pen|booked);if(flat)wide_star[i]=pens[i];if(under)under[i]=pens[i];marks[i]=uint8_t(fixed|actor);if(stains)stains[i]=0;wide.Stamp(i);
            },[]{},mk5wide::kLayerWidth,Passes::write);
        }catch(const std::runtime_error&){return false;}
        return true;
    }
    std::array<uint16_t, 18> DmaRegisters(const BoardBootControls& board) const {
        auto result = dma_registers;
        result[1] = board.dma_command;
        result[8] = dma_palette;
        return result;
    }
    void WritePalette(uint32_t address, uint16_t data, uint16_t mask = 0xffff) {
        auto& word = palette_ram.at(PaletteOffset(address));
        word = uint16_t((word & uint16_t(~mask)) | (data & mask));
    }
    uint16_t ReadPalette(uint32_t address) const { return palette_ram.at(PaletteOffset(address)); }
    void WriteVram(uint32_t address, uint16_t data, const BoardBootControls& board,
                   uint16_t mask = 0xffff) {
        const unsigned offset = VramOffset(address);
        if (board.VideoBank()) {
            if (mask & 0x00ff) vram[offset] = uint16_t((data & 0xff) | ((dma_palette & 0xff) << 8));
            if (mask & 0xff00) vram[offset + 1] = uint16_t((data >> 8) | (dma_palette & 0xff00));
        } else {
            if (mask & 0x00ff) vram[offset] = uint16_t((vram[offset] & 0xff) | ((data & 0xff) << 8));
            if (mask & 0xff00) vram[offset + 1] = uint16_t((vram[offset + 1] & 0xff) | (data & 0xff00));
        }
        if (mask & 0x00ff) { fighters.Clear(offset,1,vram[offset]&0x7fff);MaskBlood(offset);UpdateBackdrop(offset,false); }
        if (mask & 0xff00) { fighters.Clear(offset+1,1,vram[offset+1]&0x7fff);MaskBlood(offset+1);UpdateBackdrop(offset+1,false); }
        if (mask & 0x00ff) MirrorWide(offset,1);
        if (mask & 0xff00) MirrorWide(offset+1,1);
    }
    uint16_t ReadVram(uint32_t address, const BoardBootControls& board) const {
        const unsigned offset = VramOffset(address);
        return board.VideoBank()
            ? uint16_t((vram[offset] & 0xff) | (vram[offset + 1] << 8))
            : uint16_t((vram[offset] >> 8) | (vram[offset + 1] & 0xff00));
    }
private:
    std::vector<uint16_t> backdrop,beneath;
    bool fighters_enabled=false;
    mk5presentation::FighterSurface fighters;
    mk5presentation::FighterSlots fighter_objects;
    std::map<uint32_t,DrawOwner> draw_queue;
    void UpdateBackdrop(size_t index,bool scenery){
        if(!BackdropEnabled())return;
        if(scenery)backdrop[index]=vram[index]|backdrop_owner;
        else backdrop[index]&=~backdrop_owner;
    }
    struct BloodDraw { uint32_t cursor,page,camera,clip_start,clip_end; bool visible;
        template<class A> friend void Fields(A& a,BloodDraw& d){a(d.cursor,d.page,d.camera,d.clip_start,d.clip_end,d.visible);}
    } blood_draw{};
    using BloodPalette=std::array<uint16_t,12>;
    // The kept colours and, per splash pixel, the floor it first covered: pen | kTaken (0 = not drawn yet), Sum then.
    struct BloodStain { BloodPalette colors{}; std::array<uint16_t,35*11> pen{}; std::array<uint8_t,35*11> floor{};
        template<class A> friend void Fields(A& a,BloodStain& s){a(s.colors,s.pen,s.floor);} };
    std::array<uint8_t,35*11> blood_pixels{};
    // The splashes' pictures from the landing on (the lists at ff9b00c0 and ff9b02a0), the last of each a flat star; how much of the pool has fallen by each.
    static constexpr std::array<uint32_t,7> kLandings{0xffbecc30,0xffbecca0,0xffbecd10,0xffbed1e0,0xffbed250,0xffbed2c0,0xffbed330};
    static constexpr std::array<size_t,2> kFlat{2,6};static constexpr std::array<uint16_t,7> kGrown{110,200,256,70,140,210,256};static constexpr size_t kSpills=256;
    struct Splash{uint16_t low=0,high=0;int16_t width=0,x=0,y=0;};std::array<Splash,7> landings{};
    std::vector<mk5gore::Stain> spills;std::vector<uint16_t> star,wide_star;   // spills: in the world, not state (a loaded fight starts without them)
    std::array<std::vector<mk5gore::Stain>,2> pools;std::array<mk5gore::Stamp,2> stamps;   // each page's stains (VRAM columns, page lines), none of them covered: the painted stages' (mk5_gore.hpp); made again by each DrawBlood
    std::map<std::tuple<int16_t,int16_t,bool>,BloodStain> blood_stains;
    std::vector<uint16_t> blood_layer;
    std::vector<uint16_t> blood_pen;    // per video RAM word under a stain: the floor of its splash pixel
    std::vector<uint8_t> blood_floor;
    // F4 (not state: after a load a stain stays at 4x until the next blood pass): per video RAM word and wide layer pixel
    // under a stain, its picture tag | its offset in the picture's box; the pictures made (StainTag); the Book's order then.
    std::vector<uint32_t> blood_tag,wide_blood_tag;
    std::unordered_map<uint64_t,uint32_t> stain_kinds;std::vector<mk5draw::Stain> stain_pictures;uint64_t blood_order=0;
    std::map<std::pair<std::array<uint16_t,12>,bool>,uint32_t> stain_memo;   // StainTag's by (colours, flip), as blood_pixels since EnableBlood
    // Save-state value fields (mk2_save_state.hpp). Which layers exist is the edition, checked by the file header;
    // blood_pixels is decoded from the program ROM by EnableBlood and stays with the live session.
    template<class A> friend void Fields(A& a,BootVideo& v){
        a(v.palette_ram,v.vram,v.shift_register,v.dma_palette,v.dma_registers,v.backdrop_list,v.world_object_list,
          v.backdrop,v.fighters,v.fighter_objects,v.draw_queue,v.blood_draw,v.blood_stains,v.blood_layer,v.blood_pen,v.blood_floor,
          v.vents,v.wide_vents,v.vent_pen,v.moons,v.wide_moons);
        v.WideFields(a);
        if constexpr(A::reading){v.spills.clear();for(auto& p:v.pools)p.clear();}   // another fight's
    }
    // Widescreen state (W4), kept when the session has the wide layer: a session without it drops a file's, and one with
    // it starts over from VRAM when the file has none (a state saved without widescreen). The shadow pass never spans a
    // chunk boundary, so its own per-pass values are not state.
    template<class A> void WideFields(A& a){
        const bool enabled=WideEnabled();bool present=enabled;a(present);
        if(present){wide.LayerFields(a);wide.EvenFields(a);a(margin_streamer,margin_streaming,wide_walk_entries,wide_walk_drawn,wide_shadow_post,
                                          wide_real_post,wide_post_key,wide_post_keyed,wide_pending,wide_moving,wide_frame,wide_flights);}
        if constexpr(A::reading){
            if(enabled==present)return;
            wide.Reset();wide_walk_entries.clear();wide_pending.clear();wide_moving.clear();wide_frame=0;wide_flights=0;
            wide_walk_drawn=wide_shadow_post=wide_real_post=wide_post_keyed=false;
            wide_post_key=0;margin_streamer=margin_streaming=false;
            if(enabled)EnableWide();
        }
    }
    static unsigned PaletteOffset(uint32_t address) {
        if (address < 0x01800000 || address > 0x0187fff0 || (address & 15))
            throw std::runtime_error("MK2 palette access outside aligned mapped words");
        return (address - 0x01800000) / 16;
    }
    static unsigned VramOffset(uint32_t address) {
        if (address > 0x003ffff0 || (address & 15))
            throw std::runtime_error("MK2 VRAM access outside aligned mapped words");
        return address / 8;
    }
};
}
