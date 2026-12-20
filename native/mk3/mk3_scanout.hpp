// MK3 2.1 (Wolf-Unit) scanout: the screen bitmap as MAME 0.280 builds it, line by line, from live video RAM.
// Contract (S = decoder-research/upstream/tms34010.cpp, SCR = decoder-research/upstream/screen.cpp, V = sources/
// midtunit_v.cpp, W = sources/midwunit.cpp): the scanline timer calls screen().update_partial(vcount) inside the
// visible area before DPYADR's DUDATE step (S:1094-1097, VideoTiming::update_partial); update_partial renders
// [last_partial_scan, vcount] clipped to the visible area (SCR:628-700) through tms340x0_ind16, which draws only the
// clip's first row (S:1168-1196) with get_display_params (S:1137-1155) and midtunit scanline_update (V:845-855):
// pens = VRAM & 0x7fff from HEBLNK to HSBLNK - 1, black pen elsewhere in the clip and on a disabled display. The
// scanline-0 timer resets last_partial_scan (SCR:902). The ind16 bitmap goes through the xRGB_555 palette (W:643) at
// the primary screen's frame_update in vblank_begin (SCR:1153-1162): Present() takes the palette RAM at that point.
// Geometry: 506 x 289 raw, visible 101..500 x 20..273, 1 pixel per 8 MHz clock (W:625-647).
// Not modelled (reject): an HSBLNK past the bitmap width. Frame skipping and render liveness (SCR:633-647) are
// assumed off/live, as for the reference captures.
// Compared with the Original (tools/mk3/test_scanout_original.py): every VBLANK from reset to the native `jogo`
// frontier, visible RGB equal frame by frame (as screen_device::pixels sees it) and palette RAM equal at each VBLANK.
// Remastered layer 2 (presentation only): with `layers` attached, each rendered row also keeps the backdrop pen of
// every pixel (DmaLayers::Backdrop) and Present() resolves it through the same palette into `backdrop`; `pens`,
// `frame` and the hashes are computed exactly as without it. Each row also samples layers->fighters through
// mk5presentation::FighterCapture (as MK2's scanout, with pens instead of colours); Present() completes `fighters`
// through the same palette (serial 0 = no fighter layer this frame or a row the capture cannot follow).
// Floor blood (mk3_blood.hpp): a visible word under a stain of layers->blood is the stain's colour in `presentation`
// (the frame the Remastered window shows), unflagged in `backdrop` and in the fighters' underlay; `frame` stays canonical.
// Present dims the frame's stains by their FloorBlood floor pens through the VBLANK palette against those pens'
// brightness then (mk5blood::Shade, as MK1/MK2), so the program's palette fades take them along and nothing drawn
// under a stain later (a shadow) does.
// Stage looks (mk5_look23.hpp, the user's sheets of 07/12/2026): the street, sunset and graveyard arenas' pens take their
// look in `presentation`, `backdrop`, `fighters` and the wide frame, by pen and frame row (ReadLook, at Present).
// The darker stages (mk3_dark.hpp, 19/12/2026) come before them, by pen and place: the arcade's columns in the arcade's
// frame, the wide frame's own in the wide one.
#pragma once
#include "mk3_dark.hpp"
#include "mk3_dma_observer.hpp"
#include "mk3_video.hpp"
#include "../include/mk5_projectiles.hpp"
#include "../include/mk5_hud_pens.hpp"
#include "../include/mk5_wide.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <functional>
#include <stdexcept>
#include <vector>

namespace mk3 {

struct Scanout {
    using V = VideoTiming;
    static constexpr int kWidth = V::kWidth, kHeight = V::kHeight, kLeft = V::kVisLeft, kRight = V::kVisRight;
    static constexpr int kTop = V::kVisTop, kBottom = V::kVisBottom;
    static constexpr int kFrameWidth = kRight - kLeft + 1, kFrameHeight = kBottom - kTop + 1;   // 400 x 254
    static constexpr uint16_t kBlackPen = 0x8000;   // palette black_pen(): outside the 32768 palette entries

    std::vector<uint16_t> pens = std::vector<uint16_t>(size_t(kWidth) * kHeight, kBlackPen);   // the ind16 bitmap
    std::vector<uint32_t> frame = std::vector<uint32_t>(size_t(kFrameWidth) * kFrameHeight);  // 0x00RRGGBB, visible area
    int last_partial_scan = 0;
    uint64_t frames = 0, lines = 0;
    // Host observer after every Present (window, audio pump, hashes); it reads the frame and never feeds back.
    std::function<void(const Scanout&)> presented;
    DmaLayers* layers = nullptr;
    mk5presentation::FighterCapture fighter_work;
    mk5presentation::FighterFrame fighters;
    std::vector<uint32_t> row_pens = std::vector<uint32_t>(kFrameWidth), row_back = std::vector<uint32_t>(kFrameWidth);
    std::vector<uint32_t> backdrop_pens, backdrop;   // pen | DmaLayers::kScenery; 0x00RRGGBB | kSceneryRgb (visible area)
    std::vector<uint32_t> presentation_pens, presentation;   // visible area: pen or FloorBlood::kMark | RGB555; 0x00RRGGBB
    std::vector<uint16_t> presentation_floor_pen;   // visible area: FloorBlood floor pen and brightness of a stained pixel
    std::vector<uint8_t> presentation_floor;
    std::vector<uint16_t> row_blood = std::vector<uint16_t>(kWidth);
    std::vector<uint16_t> row_floor_pen = std::vector<uint16_t>(kWidth);
    std::vector<uint8_t> row_floor = std::vector<uint8_t>(kWidth);
    static constexpr uint32_t kSceneryRgb = 0x80000000u;   // mk5stage::scenery
    // Rgb of every palette entry as the last Present saw the palette (not state), and 0 at kBlackPen.
    std::vector<uint16_t> rgb_palette; uint64_t palettes = 0;
    std::vector<uint32_t> colours = std::vector<uint32_t>(size_t(kBlackPen) + 1);
    const uint32_t* Colours(const std::vector<uint16_t>& palette) {
        if (rgb_palette != palette) {
            rgb_palette = palette; ++palettes;
            for (size_t i = 0; i < size_t(kBlackPen) && i < palette.size(); ++i) colours[i] = Rgb(palette[i]);
        }
        return colours.data();
    }
    // The stage looks (mk5_look23.hpp, Remastered, with the layers): look_slot(s), the ROM palette a slot holds
    // (mk3::SlotPalette), and look_rom(bit), a program ROM word; none: no look. The frame's look is read at Present with
    // the VBLANK palette and applied per pixel and row to what the window shows; `frame`, `pens` and `colours` stay the
    // arcade's. look_arena, look_sky: the last frame's arena and its flat sky's brightest pen since it came (state).
    // A round's opening fills the screen with pen 003f in the sky's full colour, the key palette still lit (07/12 probe:
    // arenas 1, 5, 9, 4 frames): it sets look_sky, which the fade-in then follows, but shows the arcade's colour (the
    // street's sky look would paint the blank screen crimson). flat: the frame's pixels of pen 003f.
    std::function<uint32_t(unsigned)> look_slot;
    std::function<uint16_t(uint32_t)> look_rom;
    std::function<bool()> look_fight;   // a fight's mode (mk3::wide::FightMode): the HUD's gate (Remastered)
    mk5look23::Frame look_;
    mutable mk5look23::Memo look_memo_;   // a cache of look_'s pen colours (not state)
    uint8_t look_arena = 0; uint16_t look_sky = 0;
    void ReadLook(const std::vector<uint16_t>& palette, size_t flat) {
        look_ = {}; look_memo_.Begin();
        if (!look_slot || !look_rom) return;
        look_ = mk5look23::Read(mk5look23::kKeys3, mk5look23::kRules3, look_slot, look_rom, [&](unsigned pen) { return palette[pen]; }, unsigned(kFrameHeight));
        const uint16_t sky = palette[0x003f];
        if (uint8_t(look_.look) != look_arena || mk5look::Sum(sky) > mk5look::Sum(look_sky)) { look_arena = uint8_t(look_.look); look_sky = sky; }
        look_.Sky(sky, look_sky);
        // shortcut: 3/4 of the frame (a fight shows at most 28%) so a HUD over a blank screen counts too; a second round's
        // opening was never recorded.
        if (flat * 4 >= size_t(kFrameWidth) * kFrameHeight * 3) look_ = {};
    }
    // The darker stages: `mask` from the product (0: none); look_camera: the world camera's column and row at the VBLANK. The
    // page shown was drawn with the camera of the VBLANK before (19/12 probe, 1,326 frames), so that one places the light
    // (not state: the first frame after a load lights a few columns off).
    dark::Stage dark_;
    std::function<std::array<int, 2>()> look_camera;
    std::function<bool()> look_stage;   // an arena is on the screen (mk3::wide::OnStage; unset: yes): else no picture behind it
    std::array<int, 2> camera_{};
    std::vector<uint32_t> under_pens_, behind_pens_;   // the fighters' underlay and backdrop pens, while the wide light stands apart
    uint32_t Look(uint16_t pen, uint32_t rgb, unsigned row, unsigned x, const dark::Stage::View& view) const {
        if (dark_.on && dark_.Of(pen)) return dark_.At(pen, view, x, row);
        return look_ ? look_memo_.Pen(look_, pen, rgb, row) : rgb;
    }
    // The emissives (mk5look23::kEmitKeys3 and kProjectiles3, HDR ARCADE): the frame's, read at Present by look_slot alone (Original too); per
    // visible pixel, 1 over an emissive pen not under a stain, and the wide frame's (empty: none). Presentation only, not state.
    mk5look23::Emits emit_;
    std::vector<uint8_t> emissive, wide_emissive;
    mk5look23::HudFrame hud_;   // the fight's HUD pens (mk5look23::ReadHud): bits 1..7 of the mask
    mk5look23::HudFrame screen_;   // a chosen screen's text pens (mk5look23::kScreen3, Remastered): bits 4..7 of the mask
    std::array<uint16_t, kHeight> page_line_{};   // a screen line's page line (the HUD's band)

    // Widescreen (mk3_wide.hpp, Remastered presentation): each visible line also takes its line of the 16:9 layer, the
    // arcade's 400 columns at its centre, as pen codes resolved through the VBLANK palette like the frame. A line whose
    // raster is not the arcade's (blanked, another tap) shows black sides.
    // wide_source: each wide pixel's arcade column where its pen is the arcade's own at that column (the world's column
    // with the window's offset, the HUD's without), so the Remastered layers of that column apply; kRaw where only the
    // layer has it (margins, an offset window, a block the arcade has not drawn yet); kBlank on a blanked line.
    static constexpr int kWideWidth = mk5wide::kLayerWidth;
    static constexpr uint32_t kWideColour = 0x10000, kWideMasked = 0x20000, kWideSentinel = 0x30000, kWideBlank = 0x40000;   // pen codes above the palette's
    static constexpr int16_t kRaw = -1, kBlank = -2;
    static constexpr uint8_t kWideFresh = 32, kWideSoft = 64;   // mk3::Wide::kFresh, kSoft
    static constexpr uint32_t kWideSoftFlag = 0x100000;        // on a pen code: a pixel past a far backdrop's end, shown soft
    static constexpr int kWideShort = 16;
    const mk5wide::Layer<uint16_t>* wide = nullptr;
    bool wide_present = false;
    std::function<unsigned()> wide_dim;   // the game's fade at the VBLANK, of 256 (mk3::Wide::Dim), for the colours the layer took from the ROM
    // The draw record of the wide frame (mk5_draw_record.hpp; TRIUNIT_DRAW_RECORD), sampled with it; not state (a load
    // drops the frame begun). wide_fades: each palette slot's fade at the VBLANK (mk3::Wide::Fades).
    mk5draw::Sampler draw_sampler; mutable mk5draw::Frame draw_frame_;
    std::function<void(std::array<uint16_t, 128>&)> wide_fades;
    // F2: each slot's ROM palette when exact (mk3::Wide::Exact) and the blocks' contexts made since (mk3::Wide::Contexts).
    std::function<void(mk5draw::Frame&)> wide_exact;
    std::function<std::vector<mk5draw::Context>()> wide_contexts;
    std::function<bool()> wide_fight;   // the build is a fight's (the frame record's fight)
    const mk5draw::Frame& draw_frame() const { draw_frame_.Resolve(); return draw_frame_; }   // the last complete wide frame's record (serial 0: none)
    const mk5draw::Frame& draw_record() const { return draw_frame_; }   // the same as sampled (mk5draw::Frame::raw): the window resolves its copy on its own thread
    std::vector<uint32_t> wide_pens, wide_frame;   // kWideWidth x kFrameHeight: pen codes; 0xffRRGGBB (raw colours, soft sides)
    std::vector<int16_t> wide_source;
    std::vector<uint16_t> wide_blood;              // the floor stain on a kRaw pixel (RGB555 | 8000h; 0: none)
    int wide_shift_work = 0, wide_shift = 0;       // the frame's window offset: arcade column x is wide column x + 67 - shift
    bool wide_whole_work = false, wide_whole = false, wide_soft_work = false, wide_soft = false;
    // Diagnostics of the last presented frame: arcade-column pixels that differ from VRAM (0 when the wide camera is the
    // arcade's), of them the ones a fresh draw filled, and the margin audit (mk5wide::Layer::debug).
    uint64_t wide_centre_work = 0, wide_centre = 0, wide_filled_work = 0, wide_filled = 0;
    mk5wide::Audit wide_audit_work, wide_audit;
    std::vector<uint32_t> wide_presentation, wide_backdrop;   // 0xffRRGGBB; 0x00RRGGBB | kSceneryRgb
    mk5presentation::FighterFrame wide_fighters;
    // Save-state fields: the lines taken so far (a state is saved inside a frame); a state saved with widescreen and read
    // without it is passed over, one saved without it leaves the wide frame as it stands until the next one.
    template<class A> void WideFields(A& a) {
        if constexpr (A::reading) draw_sampler.valid = false;
        bool saved = wide != nullptr;
        a(saved);
        if (!saved) return;
        if (wide) { a(wide_pens, wide_source, wide_blood, wide_shift_work, wide_whole_work, wide_soft_work, wide_centre_work, wide_filled_work); return; }
        std::vector<uint32_t> pens_; std::vector<int16_t> source_; std::vector<uint16_t> blood_;
        int shift_ = 0; bool whole_ = false, soft_ = false; uint64_t centre_ = 0, filled_ = 0;
        a(pens_, source_, blood_, shift_, whole_, soft_, centre_, filled_);
    }
    void EnableWide(const mk5wide::Layer<uint16_t>* layer, bool present) {
        wide = layer; wide_present = present;
        const size_t n = size_t(kWideWidth) * kFrameHeight;
        wide_pens.assign(n, kWideBlank); wide_source.assign(n, kBlank); wide_blood.assign(n, 0); wide_frame.assign(n, 0xff000000u);
    }
    void WideLine(int y, bool on, size_t row_base, unsigned col, const std::vector<uint16_t>& vram) {
        const auto& layer = *wide;
        const bool have = on && layer.Enabled() && (col & 0x1ff) == unsigned(mk5wide::kMargin);   // the row's low bits ride above the tap
        const unsigned page = unsigned(row_base >> 17) & 1;
        if (!y) {
            wide_shift_work = have ? layer.page_shift[page] : 0; wide_whole_work = have && layer.page_whole[page];
            wide_soft_work = have && layer.page_soft[page];
            wide_centre_work = wide_filled_work = 0; wide_audit_work = {};
            if (layer.book.On()) draw_sampler.Begin(layer.book, size_t(kWideWidth) * kFrameHeight, kFrameHeight); else draw_sampler.valid = false;
        }
        const bool record = draw_sampler.valid;
        if (record) draw_sampler.Row(layer.book, size_t(y), uint16_t(row_base >> 9));
        const int shift = wide_shift_work;
        const size_t base = (row_base >> 9) * size_t(kWideWidth), line = size_t(y) * kWideWidth;
        const uint16_t* row = vram.data() + row_base;
        const uint16_t* pens = have ? layer.pens.data() + base : nullptr;
        const uint8_t* marks = have ? layer.fixed.data() + base : nullptr;
        const uint16_t* stains = have && !layer.blood.empty() ? layer.blood.data() + base : nullptr;
        uint32_t* out = wide_pens.data() + line;
        int16_t* sources = wide_source.data() + line;
        uint16_t* bloods = wide_blood.data() + line;
        // The record's stain test, per pixel, only on a line that holds a stain (most hold none).
        const bool stained = record && ((layers && layers->blood.Row(row_base)) || (stains && std::any_of(stains, stains + kWideWidth, [](uint16_t s) { return s != 0; })));
        for (int x = 0; x < kWideWidth; ++x) {
            const int hud = x - mk5wide::kWideMargin;
            if (!have) {   // the arcade's line between black sides
                const bool arcade = on && hud >= 0 && hud < kFrameWidth;
                out[x] = arcade ? uint32_t(row[(col + unsigned(hud)) & 0x1ff] & 0x7fff) : kWideBlank;
                sources[x] = arcade ? int16_t(hud) : kBlank; bloods[x] = 0;
                if (record) draw_sampler.Blank(line + size_t(x), arcade);
                continue;
            }
            const uint16_t pen = pens[x];
            const bool shown = layer.Shown(base + size_t(x));
            const int at = !shift || (marks[x] & mk5wide::Layer<uint16_t>::kFixed) ? hud : hud + shift;
            const bool same = at >= 0 && at < kFrameWidth && (pen & 0x7fff) == (row[(col + unsigned(at)) & 0x1ff] & 0x7fff) && !(pen & 0x8000);
            if (hud >= 0 && hud < kFrameWidth && !wide_whole_work && (pen & 0x7fff) != (row[(col + unsigned(hud)) & 0x1ff] & 0x7fff))
                ++(marks[x] & kWideFresh ? wide_filled_work : wide_centre_work);
            const bool soft = shown && (marks[x] & kWideSoft) && (hud < 0 || hud >= kFrameWidth);
            out[x] = !shown ? (layer.debug && !layer.written[base + size_t(x)] ? kWideSentinel : kWideMasked)
                            : (pen & 0x8000 && !layer.rom_palette[page].empty() ? kWideColour | layer.rom_palette[page][pen & 0x7fff] : uint32_t(pen & 0x7fff)) |
                              (soft ? kWideSoftFlag : 0);
            sources[x] = same && shown && !soft ? int16_t(at) : kRaw;
            bloods[x] = !same && shown && !soft && stains ? stains[x] : uint16_t(0);
            if (record) draw_sampler.Pixel(layer.book, line + size_t(x), base + size_t(x), pen, shown);
            // A floor stain shown there (the presenter's, over the draw the record names) is no draw's: no 8x block covers it.
            if (stained && shown && !soft && (same ? layers && layers->blood.At(row_base + ((col + unsigned(at)) & 0x1ff)) : stains && stains[x])) {
                draw_sampler.Generated(line + size_t(x));
                // F4: where the stain's picture stands (mk5presentation::PlaceStains)
                const size_t own = base + size_t(x);
                if (const uint32_t tag = same ? layers->blood.TagAt(row_base + ((col + unsigned(at)) & 0x1ff)) : own < layer.blood_tag.size() ? layer.blood_tag[own] : 0u) {
                    auto& s = draw_sampler.work.stain; if (s.empty()) s.assign(draw_sampler.work.writer.size(), 0u); s[line + size_t(x)] = tag; }
            }
        }
        if (have) layer.AuditRow(wide_audit_work, unsigned(row_base >> 9));
    }
    void WideEdges() {
        if (dark_.on && !backdrop_pens.empty()) dark_.Edges(true, kWideWidth, [&](int x, int y) { const size_t i = size_t(y) * kWideWidth + size_t(x);
            return int((wide_source[i] >= 0 ? backdrop_pens[size_t(y + kTop) * kWidth + size_t(wide_source[i] + kLeft)] : wide_pens[i]) & 0xffff); });
    }
    void PresentWide(const mk5blood::Shade& shade) {
        bool soft = false;
        unsigned dim = 0;   // 0: not measured yet
        const auto faded = [&](unsigned c) {
            if (!dim) dim = wide_dim ? std::max(1u, wide_dim()) : 256u;
            return dim >= 256 ? uint16_t(c) : uint16_t(((c >> 10 & 31) * dim >> 8) << 10 | ((c >> 5 & 31) * dim >> 8) << 5 | ((c & 31) * dim >> 8));
        };
        // The stage look here, before the soft sides mix the layer's colours (a booked ROM colour takes none).
        // Under a darker stage a pixel that shows the arcade's pen where both lights agree is already made (a stain's is not its pen's).
        if (!dark_.joined) WideEdges();
        const bool fast = dark_.on && !look_, made = fast && !dark_.apart && wide_present && presentation.size() == frame.size(); dark::Stage::Row lights{}; size_t lit_row = ~size_t(0);
        for (size_t i = 0, y = 0; y < size_t(kFrameHeight); ++y) for (size_t x = 0; x < size_t(kWideWidth); ++x, ++i) {
            if (made && wide_source[i] >= 0 && wide_source[i] + 16 <= kFrameWidth && x + 16 <= size_t(kWideWidth) && !dark_.Aside(x, wide_source[i], y)) {   // 16 of them in a row, at once
                const size_t a = y * kFrameWidth + size_t(wide_source[i]); uint32_t now[16], other = 0;
                for (size_t k = 0; k < 16; ++k) other |= (uint32_t(wide_source[i + k] - wide_source[i]) ^ uint32_t(k)) | (wide_pens[i + k] ^ presentation_pens[a + k]);
                if (!other) { for (size_t k = 0; k < 16; ++k) now[k] = 0xff000000u | presentation[a + k]; std::memcpy(&wide_frame[i], now, sizeof now); i += 15; x += 15; continue; }
            }
            const uint32_t code = wide_pens[i] & ~kWideSoftFlag;
            soft |= code != wide_pens[i];
            if (fast) {
                if (lit_row != y) { lit_row = y; lights = dark_.At(dark_.wide, unsigned(y)); }
                if (made && wide_source[i] >= 0 && !dark_.Aside(x, wide_source[i], y)) if (const size_t a = y * kFrameWidth + size_t(wide_source[i]); presentation_pens[a] == code) { wide_frame[i] = 0xff000000u | presentation[a]; continue; }
                if (code < 0x8000) { wide_frame[i] = 0xff000000u | dark_.At(uint16_t(code), lights, unsigned(x)); continue; }
            }
            wide_frame[i] = 0xff000000u | (code < 0x8000 ? Look(uint16_t(code), colours[code], unsigned(y), unsigned(x), dark_.wide) : (code & 0xf0000) == kWideColour ? Rgb(faded(code & 0x7fff)) : code == kWideSentinel ? 0xff00ffu : 0u);
        }
        // A far backdrop's soft sides (mk3::Wide::SoftBackdrop): the plane's own columns, mirrored, shown sharp and dimmed.
        if (soft) mk5wide::SoftBackdropSides(wide_frame.data(), unsigned(kFrameHeight), [&](size_t i) { return (wide_pens[i] & kWideSoftFlag) != 0; });
        // A page with soft sides whose margins already hold what each arcade line ends in (the game filled it whole: a
        // finisher's white flash, a wipe, black) is shown as it is.
        bool filled = wide_soft_work;
        for (int y = 0; y < kFrameHeight && filled; ++y) {
            const uint32_t* line = wide_frame.data() + size_t(y) * kWideWidth;
            for (int x = 0; x < mk5wide::kWideMargin && filled; ++x)
                filled = line[x] == line[mk5wide::kWideMargin] && line[mk5wide::kWideMargin + mk5wide::kVisible + x] == line[mk5wide::kWideMargin + mk5wide::kVisible - 1];
        }
        // A picture that stops up to kWideShort columns short of the arcade's edge on a straight edge (the power-on
        // advisory's bars, 16 columns short on the right: mk5wide::StraightEnd, lines that end short, 9 in 10 of them at
        // one column) starts its soft side where it ends, as MK1's select screen does (mk5wide::SoftMargins, join).
        // Dark ragged ends (the continue screen's doors closing) stay the arcade's.
        if (wide_soft_work && !filled)
            mk5wide::SoftMargins(wide_frame.data(), unsigned(kFrameHeight), mk5wide::StraightEnd(wide_frame.data(), unsigned(kFrameHeight), kWideShort), [&](size_t i) { wide_source[i] = kRaw; wide_blood[i] = 0;
                if (draw_sampler.valid) draw_sampler.Generated(i); }, kWideShort);
        if (draw_sampler.valid && wide_fades) wide_fades(draw_sampler.work.fade);
        if (draw_sampler.valid && wide_exact) wide_exact(draw_sampler.work);
        if (draw_sampler.valid && !draw_sampler.work.stain.empty() && layers) {   // F4: the stains' pictures, their place among the draws, a fade
            draw_sampler.work.stains = layers->blood.pictures; draw_sampler.work.stain_order = layers->blood.order; draw_sampler.work.stain_shade = shade.Factor(); }
        draw_sampler.Complete(wide->book, frames + 1, draw_frame_, wide_contexts ? wide_contexts() : std::vector<mk5draw::Context>{}, wide_fight && wide_fight());   // serial 0 when the frame has no record
        wide_shift = wide_shift_work; wide_whole = wide_whole_work; wide_soft = wide_soft_work;
        wide_centre = wide_centre_work; wide_filled = wide_filled_work; wide_audit = wide_audit_work;
        if (!wide_present || presentation.size() != frame.size()) return;
        const size_t n = wide_frame.size();
        const int move = mk5wide::kWideMargin - wide_shift;
        const bool scenery = backdrop.size() == frame.size(), actors = fighters.serial != 0, actor_backdrop = actors && !fighters.backdrop.empty();
        auto& f = wide_fighters;
        wide_presentation.resize(n); wide_backdrop.resize(scenery ? n : 0);
        f.serial = fighters.serial; f.layers.resize(actors ? fighters.layers.size() : 0);   // assigned below: the pixels' buffers stay
        f.underlay.resize(actors ? n : 0); f.backdrop.resize(actor_backdrop ? n : 0); f.opaque_order.resize(actors ? n : 0); f.covered.resize(actors ? n : 0);
        // The emissive mask: the arcade frame's by column, the layer's pens elsewhere (a soft side's mirrored pixel: its pen's).
        // shortcut: a menu's soft sides (SoftMargins) keep their pens' marks; no emissive arena shows them.
        const bool lit = emissive.size() == frame.size();
        wide_emissive.assign(lit ? n : 0, 0);
        for (size_t i = 0, y = 0; y < size_t(kFrameHeight); ++y)
            for (size_t x = 0, arcade = y * kFrameWidth; x < size_t(kWideWidth); ++x, ++i) {
                if (!x && (dark_.apart || dark_.joined)) lights = dark_.At(dark_.wide, unsigned(y));
                const int source = wide_source[i];
                if (source >= 0) {
                    const size_t a = arcade + size_t(source);
                    const auto take = [&](auto n) {   // the arcade's pixels, n in a row
                        for (size_t k = 0; k < n; ++k) wide_presentation[i + k] = 0xff000000u | presentation[a + k];
                        if (lit) std::copy_n(&emissive[a], n, &wide_emissive[i]);
                        if (scenery) std::copy_n(&backdrop[a], n, &wide_backdrop[i]);
                        if (actors) {
                            std::copy_n(&fighters.underlay[a], n, &f.underlay[i]); std::copy_n(&fighters.opaque_order[a], n, &f.opaque_order[i]); std::copy_n(&fighters.covered[a], n, &f.covered[i]);
                            if (actor_backdrop) std::copy_n(&fighters.backdrop[a], n, &f.backdrop[i]);
                        }
                        // The light stands elsewhere in the wide frame: the same pens at its own columns. Most planes show the pen made there above.
                        if (dark_.apart || dark_.Aside(x, source, y)) for (size_t k = 0; k < n; ++k) {
                            constexpr uint32_t kPen = FloorBlood::kMark | 0xffff;
                            const uint32_t pen = presentation_pens[a + k] & kPen; const bool stain = pen & FloorBlood::kMark;
                            const auto lit_there = [&](uint32_t other, uint32_t& to, uint32_t kept) {
                                if (other &= kPen; other == pen && !stain) to = (wide_frame[i + k] & 0xffffff) | kept;
                                else if (!(other & FloorBlood::kMark) && !(other & kBlackPen) && dark_.Of(uint16_t(other))) to = dark_.At(uint16_t(other), lights, unsigned(x + k)) | kept; };
                            if (!stain) wide_presentation[i + k] = wide_frame[i + k];
                            if (scenery) lit_there(backdrop_pens[size_t(y + kTop) * kWidth + size_t(source + kLeft) + k], wide_backdrop[i + k], backdrop[a + k] & kSceneryRgb);
                            if (actors) lit_there(under_pens_[a + k], f.underlay[i + k], 0);
                            if (actor_backdrop) lit_there(behind_pens_[a + k], f.backdrop[i + k], fighters.backdrop[a + k] & kSceneryRgb);
                        }
                    };
                    uint32_t broken = x + 16 > size_t(kWideWidth);
                    if (!broken) for (size_t k = 0; k < 16; ++k) broken |= uint32_t(wide_source[i + k] - source) ^ uint32_t(k);
                    if (broken) take(std::integral_constant<size_t, 1>{}); else { take(std::integral_constant<size_t, 16>{}); i += 15; x += 15; }
                    continue;
                }
                const uint32_t raw = wide_frame[i];
                const uint32_t stain = wide_blood[i] ? 0xff000000u | Rgb(mk5blood::Dim(uint16_t(wide_blood[i] & 0x7fff), shade.now, shade.then)) : 0;
                const uint32_t shown = stain ? stain : raw, back = source == kRaw && !stain ? (raw & 0xffffff) | kSceneryRgb : 0;
                wide_presentation[i] = shown;
                if (const uint32_t code = wide_pens[i] & ~kWideSoftFlag; lit) wide_emissive[i] = !stain && code < 0x8000 && emit_.Of(uint16_t(code)) == mk5look23::kEmit;
                if (scenery) wide_backdrop[i] = back;
                if (actors) {
                    f.underlay[i] = shown & 0xffffff; f.opaque_order[i] = UINT64_MAX; f.covered[i] = 0;
                    if (actor_backdrop) f.backdrop[i] = back;
                }
            }
        if (scenery) mk5wide::SeamBackdrop(wide_source.data(), wide_presentation.data(), wide_backdrop.data(), kWideWidth, kFrameHeight);
        if (actor_backdrop) mk5wide::SeamBackdrop(wide_source.data(), f.underlay.data(), f.backdrop.data(), kWideWidth, kFrameHeight);
        for (size_t k = 0; k < f.layers.size(); ++k) { f.layers[k] = fighters.layers[k]; f.layers[k].x += move; }   // the fighters are world
    }
    void ResetPartial() { last_partial_scan = 0; }   // scanline-0 timer: reset_partial_updates

    // update_partial(vcount) with the TMS registers and video RAM at that instant.
    void Line(int vcount, const std::array<uint16_t, 32>& io, const std::vector<uint16_t>& vram) {
        if (vcount < last_partial_scan) return;   // already rendered
        const int top = std::max(kTop, last_partial_scan), bottom = std::min(kBottom, vcount);
        if (top > bottom) return;
        last_partial_scan = bottom + 1;
        ++lines;
        uint16_t* dest = &pens[size_t(top) * kWidth];
        int heblnk = io[V::HEBLNK], hsblnk = io[V::HSBLNK];   // m_pixperclock = 1
        size_t row_base = 0; unsigned row_col = 0;
        const bool enabled = io[V::DPYCTL] & 0x8000;
        if (enabled) {   // enabled: midtunit_video_device::scanline_update
            if (hsblnk > kWidth) throw std::runtime_error("MK3 scanout: HSBLNK past the screen bitmap is not modelled");
            uint16_t dpyadr = io[V::DPYADR];
            if (!(io[V::DPYCTL] & 0x0400)) dpyadr ^= 0xfffc;
            const unsigned rowaddr = dpyadr >> 4, coladdr = ((dpyadr & 0x007c) << 4) | (io[V::DPYTAP] & 0x3fff);
            const uint16_t* src = &vram[(rowaddr << 9) & 0x3fe00];
            unsigned col = coladdr << 1;
            row_base = (rowaddr << 9) & 0x3fe00; row_col = col; page_line_[size_t(top)] = uint16_t(rowaddr & 0x1ff);
            if (layers) {
                if (backdrop_pens.empty()) backdrop_pens.assign(pens.size(), kBlackPen);
                uint32_t* back = &backdrop_pens[size_t(top) * kWidth];
                const size_t base = (rowaddr << 9) & 0x3fe00;
                std::fill(row_blood.begin(), row_blood.end(), uint16_t(0));
                // A stain's floor is read where there is one (a byte store in the loop makes every vector be read again).
                for (int x = heblnk, c = int(col); x < hsblnk; ++x, ++c) {
                    back[x] = layers->Backdrop(base + (c & 0x1ff), src[c & 0x1ff]);
                    row_blood[x] = layers->blood.At(base + (c & 0x1ff));
                    if (row_blood[x]) back[x] = FloorBlood::kMark | (row_blood[x] & 0x7fffu);
                }
                for (int x = heblnk, c = int(col); x < hsblnk; ++x, ++c) if (row_blood[x]) {
                    row_floor_pen[x] = layers->blood.Pen(base + (c & 0x1ff)); row_floor[x] = layers->blood.Floor(base + (c & 0x1ff));
                }
            }
            for (int x = heblnk; x < hsblnk; ++x) dest[x] = src[col++ & 0x1ff] & 0x7fff;
        } else heblnk = hsblnk = kRight + 1;
        for (int x = kLeft; x < heblnk && x <= kRight; ++x) dest[x] = kBlackPen;
        for (int x = std::max(hsblnk, kLeft); x <= kRight; ++x) dest[x] = kBlackPen;
        if (layers) {
            if (backdrop_pens.empty()) backdrop_pens.assign(pens.size(), kBlackPen);
            uint32_t* back = &backdrop_pens[size_t(top) * kWidth];
            for (int x = kLeft; x <= kRight; ++x) if (x < heblnk || x >= hsblnk) back[x] = kBlackPen;
            if (top == kTop) fighter_work.Begin(kFrameWidth, kFrameHeight);
            if (!enabled) std::fill(row_blood.begin(), row_blood.end(), uint16_t(0));
            if (presentation_pens.empty()) presentation_pens.assign(frame.size(), kBlackPen);
            if (presentation_floor.empty()) { presentation_floor_pen.assign(frame.size(), 0); presentation_floor.assign(frame.size(), 0); }
            const size_t line = size_t(top - kTop) * kFrameWidth;
            const uint16_t* stains = row_blood.data() + kLeft;
            const uint16_t* floor_pens = row_floor_pen.data() + kLeft;
            const uint8_t* floors = row_floor.data() + kLeft;
            const uint16_t* shown = dest + kLeft;
            const uint32_t* behind = back + kLeft;
            uint32_t* out_pens = row_pens.data();
            uint32_t* out_back = row_back.data();
            uint32_t* kept_pens = presentation_pens.data() + line;
            uint16_t* kept_floor_pens = presentation_floor_pen.data() + line;
            uint8_t* kept_floors = presentation_floor.data() + line;
            for (int x = 0; x < kFrameWidth; ++x) {
                const uint16_t stain = stains[x];
                const uint32_t pen = stain ? FloorBlood::kMark | (stain & 0x7fffu) : shown[x];
                out_pens[x] = kept_pens[x] = pen;
                out_back[x] = stain ? pen : (behind[x] & 0xffff) | (behind[x] & DmaLayers::kScenery ? kSceneryRgb : 0);
                kept_floor_pens[x] = stain ? floor_pens[x] : uint16_t(0);
                kept_floors[x] = stain ? floors[x] : uint8_t(0);
            }
            layers->Flush();
            fighter_work.Line(layers->fighters, unsigned(top - kTop), row_base, row_col, row_pens.data(), row_back.data(),
                              [](uint16_t pen) { return uint32_t(pen); }, enabled && heblnk == kLeft && hsblnk == kRight + 1);
        }
        if (wide) WideLine(top - kTop, enabled && heblnk == kLeft && hsblnk == kRight + 1, row_base, row_col, vram);
    }

    // vblank_begin -> frame_update: the visible area through the palette (xRGB_555, pal5bit expansion).
    std::chrono::steady_clock::time_point present_from{};   // for the slow frames' record (mk3_preview_main.cpp), not state
    void Present(const std::vector<uint16_t>& palette) {
        present_from = std::chrono::steady_clock::now();
        const uint32_t* colour = Colours(palette);   // a pen is a palette entry or kBlackPen
        size_t flat = 0;
        for (int y = 0; y < kFrameHeight; ++y)
            for (int x = 0; x < kFrameWidth; ++x) {
                const uint16_t pen = pens[size_t(y + kTop) * kWidth + size_t(x + kLeft)];
                frame[size_t(y) * kFrameWidth + x] = colour[pen]; flat += pen == 0x003f;
            }
        mk5blood::Shade shade;
        emit_ = look_slot ? mk5look23::Emissive(mk5look23::kEmitKeys3, mk5look23::kEmitRules3, mk5look23::kProjectiles3, look_slot) : mk5look23::Emits{};
        hud_ = look_rom && look_fight && look_fight()
            ? mk5look23::ReadHud(mk5look23::kHud3, mk5look23::kHudBand3, 3, look_slot, look_rom, [&](unsigned pen) { return palette[pen]; }) : mk5look23::HudFrame{};
        screen_ = look_rom && look_fight   // the font's palette is loaded only while its text shows (11/12 probe): no mode key
            ? mk5look23::ReadHud(mk5look23::kScreen3, 256, 3, look_slot, look_rom, [&](unsigned pen) { return palette[pen]; }) : mk5look23::HudFrame{};
        if (emit_ || hud_ || screen_) {   // the HUD's kind and fade above the emissive bit
            emissive.assign(frame.size(), 0);
            const bool stains = layers && presentation_pens.size() == frame.size();
            for (size_t r = 0; r < size_t(kFrameHeight); ++r) {
                const size_t y = r + kTop; const bool hud_line = hud_.Line(page_line_[y]);
                if (!emit_ && !hud_line && !screen_) continue;   // a line with no mark keeps its 0s
                for (size_t x = 0, i = r * kFrameWidth; x < size_t(kFrameWidth); ++x, ++i) {
                    const uint16_t pen = pens[y * kWidth + x + kLeft];
                    emissive[i] = stains && (presentation_pens[i] & FloorBlood::kMark) ? 0
                        : uint8_t((emit_ && emit_.Of(pen) == mk5look23::kEmit) | (hud_line ? hud_.Of(pen) : 0) | screen_.Of(pen));
                }
            }
        } else emissive.clear();
        if (layers) ReadLook(palette, flat); else look_ = {};
        if (layers && look_rom && look_camera) { dark_.tick = uint32_t(frames); dark_.Read(look_slot, look_rom, palette, colour, palettes, camera_[0], camera_[1], flat * 4 >= size_t(kFrameWidth) * kFrameHeight * 3 || (look_stage && !look_stage()), wide != nullptr && std::abs(wide_shift_work) <= mk5wide::kWideMargin + mk5wide::kOvershoot); dark_.Glass(pens.data() + kTop * kWidth + kLeft, kWidth, kFrameHeight, kFrameWidth, look_rom); camera_ = look_camera();
            if (dark_.Replaces(look_.look)) look_ = {};
            if (dark_.joined) { dark_.Join(mk5wide::kWideMargin - wide_shift_work); WideEdges(); }
            else if (!backdrop_pens.empty()) dark_.Edges(false, kFrameWidth, [&](int x, int y) { return int(backdrop_pens[size_t(y + kTop) * kWidth + size_t(x + kLeft)] & 0xffff); }); }
        if (layers) {
            if (backdrop_pens.empty()) backdrop_pens.assign(pens.size(), kBlackPen);
            if (presentation_pens.empty()) presentation_pens.assign(frame.size(), kBlackPen);
            if (presentation_floor.empty()) { presentation_floor_pen.assign(frame.size(), 0); presentation_floor.assign(frame.size(), 0); }
            // this frame's stains: their floor pens through the VBLANK palette and then
            for (size_t i = 0; i < frame.size(); ++i)
                if (presentation_pens[i] & FloorBlood::kMark) shade.Cover(presentation_floor_pen[i], presentation_floor[i], palette.data());
            // A pen's colour at a frame row: a stain's, black, or the palette's with the stage look.
            const auto rgb = [&](uint32_t pen, size_t row, size_t x) {
                return pen & FloorBlood::kMark ? Rgb(mk5blood::Dim(uint16_t(pen & 0x7fff), shade.now, shade.then))
                                               : (pen & 0xffff) == kBlackPen ? 0 : Look(uint16_t(pen & 0x7fff), colour[pen & 0x7fff], unsigned(row), unsigned(x), dark_.narrow);
            };
            // The rare pixel of a loop below, kept out of it (inline, every pixel of the loop paid for it: 0.23 ms a frame).
            const auto made = [&](uint32_t pen, size_t row, size_t x) __attribute__((noinline)) { return rgb(pen, row, x); };
            presentation.resize(frame.size());
            backdrop.resize(frame.size());
            const uint32_t* const shown_pens = presentation_pens.data(); uint32_t* const shown = presentation.data();
            const bool fast = dark_.on && !look_;
            // A row of what is behind the pixels shown (`pens_`, `flag` a mark of theirs kept as kSceneryRgb): most show their own, the
            // same pen at the same place, so 16 at a time are taken as such and only a block with another pen looks at each. (The
            // observer's other marks name no colour: compared, they sent 88,898 of a frame's 101,600 pixels to `made`, 19/12.)
            const auto under = [&](uint32_t* to, const uint32_t* pens_, uint32_t flag, size_t y, const dark::Stage::Row& lights) {
                static_assert(kFrameWidth % 16 == 0); constexpr uint32_t kPen = FloorBlood::kMark | 0xffff;
                const uint32_t *const own = shown_pens + y * kFrameWidth, *const row = shown + y * kFrameWidth;
                for (size_t from = 0; from < size_t(kFrameWidth); from += 16) {
                    uint32_t was[16], now[16], other = 0;
                    for (size_t i = 0; i < 16; ++i) { was[i] = pens_[from + i]; other |= (was[i] ^ own[from + i]) & kPen; }
                    for (size_t i = 0; i < 16; ++i) now[i] = row[from + i] | ((was[i] & flag) ? kSceneryRgb : 0);
                    std::memcpy(to + from, now, sizeof now);
                    if (other) for (size_t i = 0, x = from; i < 16; ++i, ++x) if (const uint32_t pen = was[i] & kPen; pen != (own[x] & kPen))
                        to[x] = (fast && pen < kBlackPen ? dark_.At(uint16_t(pen), lights, unsigned(x)) : made(pen, y, x)) | (was[i] & flag ? kSceneryRgb : 0);
                }
            };
            for (size_t y = 0; y < size_t(kFrameHeight); ++y) {   // a row of both, while its pens are at hand
                const uint32_t *const row_pens_ = shown_pens + y * kFrameWidth, *const behind = &backdrop_pens[(y + kTop) * kWidth + kLeft];
                uint32_t *const row = shown + y * kFrameWidth, *const back = &backdrop[y * kFrameWidth];
                dark::Stage::Row lights{}; if (fast) lights = dark_.At(dark_.narrow, unsigned(y));
                if (fast) for (size_t x = 0; x < size_t(kFrameWidth); ++x) row[x] = row_pens_[x] < kBlackPen ? dark_.At(uint16_t(row_pens_[x]), lights, unsigned(x)) : made(row_pens_[x], y, x);
                else for (size_t x = 0; x < size_t(kFrameWidth); ++x) row[x] = rgb(row_pens_[x], y, x);
                under(back, behind, DmaLayers::kScenery, y, lights);
            }
            fighter_work.Complete(frames + 1, fighters);
            if (fighters.serial) {
                if (wide && (dark_.apart || dark_.joined)) { under_pens_ = fighters.underlay; behind_pens_ = fighters.backdrop; }
                for (size_t y = 0; y < size_t(kFrameHeight); ++y) {
                    const size_t at = y * kFrameWidth; dark::Stage::Row lights{}; if (fast) lights = dark_.At(dark_.narrow, unsigned(y));
                    if (!fighters.underlay.empty()) under(&fighters.underlay[at], &fighters.underlay[at], 0, y, lights);
                    if (!fighters.backdrop.empty()) under(&fighters.backdrop[at], &fighters.backdrop[at], kSceneryRgb, y, lights);
                }
                for (auto& l : fighters.layers)
                    for (unsigned y = 0, i = 0; y < l.height; ++y) for (unsigned x = 0; x < l.width; ++x, ++i)
                        if (auto& v = l.pixels[i]; v >> 24) v = 0xff000000u | rgb(v, size_t(std::max(0, l.y + int(y))), size_t(std::max(0, l.x + int(x))));
            }
        }
        if (wide) PresentWide(shade);
        ++frames;
        if (presented) presented(*this);
    }
    // Self-check of `fighters`: its layers over the underlay at 1x (opaque order kept) must give `presentation`; mismatched pixels.
    uint64_t FighterMismatched() const {
        if (!fighters.serial) return 0;
        std::vector<uint32_t> img = fighters.underlay;
        for (const auto& l : fighters.layers)
            for (unsigned y = 0; y < l.height; ++y) for (unsigned x = 0; x < l.width; ++x) {
                const int fx = l.x + int(x), fy = l.y + int(y);
                const uint32_t v = l.pixels[size_t(y) * l.width + x];
                if (!(v >> 24) || fx < 0 || fy < 0 || fx >= kFrameWidth || fy >= kFrameHeight) continue;
                const size_t i = size_t(fy) * kFrameWidth + size_t(fx);
                if (fighters.opaque_order[i] < l.order) img[i] = v;
            }
        uint64_t n = 0;
        for (size_t i = 0; i < img.size(); ++i) n += (img[i] & 0xffffff) != presentation[i];
        return n;
    }
    static uint32_t Rgb(uint16_t c) {
        const auto five = [](unsigned v) { v &= 31; return (v << 3) | (v >> 2); };
        return five(c >> 10) << 16 | five(c >> 5) << 8 | five(c);
    }
};

} // namespace mk3
