#pragma once
// MK3 rev 2.1 widescreen (Remastered presentation only; rules in docs/WIDESCREEN.md, the layer in mk5_wide.hpp, the
// game's address facts in mk3_widescreen.hpp). Once per frame, where the frame builder starts its display table walk,
// the shadow pass runs the generated code again on the same machine: main RAM stores go to a journal that is undone
// afterwards, no cycle, record or note is kept, any device access ends the pass as a fault (Ops::shadow_on). With the
// clip longs widened to the 16:9 window and the scrolls at the wide camera, the scenery updater (when the game runs
// one) and then the walk stage their entries, which are drawn into the wide layer in their order. The real walk's own
// entries are then left out of the layer; every other real draw (direct DMAs, the entries staged outside the walk, CPU
// stores, the page clear) is mirrored as it happens.
// Wide is the Board's DMA and CPU video RAM observer in front of the Remastered layers (DmaLayers), and Step runs
// before every TMS instruction (Board::stop).
#include "mk3_board.hpp"
#include "mk3_dma_observer.hpp"
#include "mk3_widescreen.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <utility>
#include <vector>

namespace mk3 {

// The ROM pointer of the palette a slot holds (0: none; the draw record's palette key, the stage looks' slots).
inline uint32_t SlotPalette(const std::vector<uint16_t>& ram, const Program& program, unsigned slot) {
    const uint32_t pointer = slot < wide::kPaletteSlots ? RamLong(ram, wide::kPaletteTable + slot * wide::kPaletteEntry) : 0;
    return pointer < kProgramBaseBit || size_t(pointer - kProgramBaseBit) / 8 + 2 * 257 > program.bytes.size() ? 0 : pointer;
}

struct Wide : DmaObserver, CpuVramObserver {
    using Layer = mk5wide::Layer<uint16_t>;   // the floor stains as FloorBlood::layer keeps them (RGB555 | 8000h)
    // A layer pixel of a draw the arcade has not made yet (an object only the shadow's updater built): in the arcade's
    // columns it fills the arcade's pop-in at a fast scroll (mk5wide::Audit::filled).
    static constexpr uint8_t kFresh = 32;
    // A margin pixel past a far backdrop's end, shown soft (SoftBackdrop; the scanout resolves its colour).
    static constexpr uint8_t kSoft = 64;
    Layer layer;
    Board* board = nullptr;
    DmaObserver* next_dma = nullptr;        // the Remastered layers
    CpuVramObserver* next_cpu = nullptr;
    const FloorBlood* blood = nullptr;      // the kept stains (null: none)

    // State (Fields): the scenery updater has run since the pool reset / is running; this frame's walk entries are in the
    // layer (their real DMAs are not mirrored); the real walk's entries (queue cursors); the shadow's entries after the
    // table's marker, which wait until the real pump has drawn the floor shadows (kMarkerDone).
    bool streamer = false, streaming = false, walk_drawn = false, shadow_post = false;
    uint32_t updater_idle = 0;   // display interrupts since the game last called its updater (up to kUpdaterStopped)
    // This fight's build shows scenery the game is moving by hand, built for its own window alone: the passage between
    // two arenas (a fight under a screen's camera limits: the old arena scrolls away by draws outside the walk), or
    // a finishing move that scrolls the arena away (the shadow's updater gave up: the pass went without it). Its
    // sides are soft.
    bool hand = false;
    std::vector<uint32_t> walk_entries;
    struct Draw {
        std::array<uint16_t, 12> entry{};
        bool fixed = false, fresh = false, stains = false;   // stains: no entry, the floor stains of the world pass (entry: camera, page)
        int16_t layer = -1;
        uint64_t piece = 0;   // the draw record's block key (F2; not state)
        mk5draw::FloorLine line;   // a floor line's place in its picture (F2; not state)
        template<class A> friend void Fields(A& a, Draw& d) { a(d.entry, d.fixed, d.fresh, d.stains, d.layer); }
    };
    std::vector<Draw> pending;
    uint64_t faults = 0, streamer_skips = 0, passes = 0;   // diagnostics (kept with the state, so a loaded session logs the same)
    uint32_t fault_pc = 0;                                  // bit 0: in the walk; bit 1: an exception
    // Diagnostics (not state; the acceptance's floor criterion): the last pass's floor slot (-1: none) with its plane's
    // camera and the world's, the floor picture's column at the layer's first column on the floor's first line and on
    // the line that moves with the world (world_line; kNoLine: not staged), and a slope moved under a routine not known.
    static constexpr int kNoLine = -(1 << 30);
    struct FloorView { int slot = -1, plane = 0, world = 0, world_line = -1, first = kNoLine, at_world = kNoLine; bool unknown = false; } floor_view;
    template<class A> friend void Fields(A& a, Wide& w) {
        w.layer.LayerFields(a); w.layer.EvenFields(a);
        a(w.layer.builds, w.layer.ended, w.layer.idle, w.layer.idle_serial);   // the builds' count and the pause without one (Layer::EndFrame)
        a(w.streamer, w.streaming, w.walk_drawn, w.shadow_post, w.walk_entries, w.pending, w.fill_start, w.fill_count,
          w.faults, w.streamer_skips, w.passes, w.fault_pc, w.updater_idle, w.cpu_next, w.cpu_run, w.hand);
    }

    void Start() { layer.Enable(board->o.vram, true); layer.edges = false; layer.arena_lines = Layer::kPicture; }
    // A state saved without widescreen was loaded: the layer starts over from what VRAM holds.
    void Restart() {
        layer.Reset(); Start();
        streamer = streaming = walk_drawn = shadow_post = hand = false; walk_entries.clear(); pending.clear(); fill_count = cpu_run = 0; updater_idle = 0;
    }
    void Attach(Board& b, DmaLayers* dma, CpuVramObserver* cpu, const FloorBlood* stains) {
        board = &b; next_dma = dma; classes_ = dma; next_cpu = cpu; blood = stains;
        b.o.blitter.observer = this; b.o.vram_observer = this;
        Start();
    }

    // The game's fade right now, of 256: per palette slot, its colours' light in the palette RAM against the ROM palette
    // the slot holds; the median slot (the HUD's palettes do not fade with the scene). 256 when nothing fades. A colour
    // of an object only the wide picture has (mk5wide::Layer::Book) takes it, as the palette RAM would hold the colour
    // had the game loaded it.
    unsigned Dim() const {
        std::vector<unsigned> slots;
        for (unsigned slot = 0; slot < wide::kPaletteSlots; ++slot) if (const uint16_t fade = Fade(slot); fade != mk5draw::kNoFade) slots.push_back(fade);
        if (slots.empty()) return 256;
        std::nth_element(slots.begin(), slots.begin() + ptrdiff_t(slots.size() / 2), slots.end());
        return slots[slots.size() / 2];
    }
    // The ROM pointer of the palette a slot holds (0: none; the draw record's palette key).
    uint32_t RomPalette(unsigned slot) const { return SlotPalette(board->o.ram, board->o.program, slot); }
    // One slot's fade (mk5draw::SlotFade) against the ROM palette it holds; kNoFade without one.
    uint16_t Fade(unsigned slot) const {
        const auto& o = board->o;
        const uint32_t pointer = RomPalette(slot);
        if (!pointer) return mk5draw::kNoFade;
        return mk5draw::SlotFade(std::min(unsigned(o.program.Word(pointer)), 256u), [&](unsigned k) { return unsigned(o.program.Word(pointer + 16 + 16 * k)); },
                                 [&](unsigned k) { return unsigned(o.palette[slot * 256 + k]); });
    }
    void Fades(std::array<uint16_t, 128>& to) const { for (unsigned slot = 0; slot < to.size(); ++slot) to[slot] = Fade(slot); }
    // mk5draw::SlotShade: the slot's palette RAM against the ROM palette it names (256: exactly, no fade, no colour the game
    // put there).
    uint16_t Shade(unsigned slot, bool exact_only = false) const {
        const auto& o = board->o;
        const uint32_t pointer = RomPalette(slot);
        if (!pointer) return mk5draw::kNoFade;
        return mk5draw::SlotShade(std::min(unsigned(o.program.Word(pointer)), 256u), [&](unsigned k) { return unsigned(o.program.Word(pointer + 16 + 16 * k)); },
                                  [&](unsigned k) { return unsigned(o.palette[slot * 256 + k]); }, exact_only);
    }
    bool SlotExact(unsigned slot) const { return Shade(slot, true) == 256; }
    // mk5draw::SlotCycle: the slot's palette RAM as the ROM palette it names with entries moved (a cycle's phase, 0: none).
    uint64_t Cycle(unsigned slot, std::array<uint64_t, 4>& moved) const {
        moved = {}; const auto& o = board->o;
        const uint32_t pointer = RomPalette(slot);
        if (!pointer) return 0;
        return mk5draw::SlotCycle(std::min(unsigned(o.program.Word(pointer)), 256u), [&](unsigned k) { return unsigned(o.program.Word(pointer + 16 + 16 * k)); },
                                  [&](unsigned k) { return unsigned(o.palette[slot * 256 + k]); }, moved);
    }
    // Per slot: the ROM palette it holds when its palette RAM is that palette exactly, faded or in a cycle (mk5draw::Frame::Shades).
    void Exact(mk5draw::Frame& to) const {
        to.Shades([&](unsigned slot) { return RomPalette(slot); }, [&](unsigned slot) { return Shade(slot); },
                  [&](unsigned slot, std::array<uint64_t, 4>& moved) { return Cycle(slot, moved); });
    }
    // The scenery blocks' contexts made since the last call (the scanout hands them to the frame record).
    std::vector<mk5draw::Context> Contexts() { return std::exchange(layer.contexts, {}); }
    // Before every TMS instruction of the game.
    void Step() {
        namespace w = wide;
        auto& s = board->s;
        switch (s.pc) {
        case w::kDisplayIrq: {   // a new frame (entries still waiting: no marker branch ran)
            Flush();
            if (updater_idle < w::kUpdaterStopped) ++updater_idle;
            // A far plane's picture no wider than the arcade's screen (the versus screen) is no arena: its sides are soft.
            if (!layer.wider) layer.scene = false;
            // A fight that stops building while it wipes the screen (a finisher's flash: mk5wide::Layer::EndFrame lets
            // the pages go) is still the fight when its builds come back: its planes stay where they were held.
            const bool fight = layer.fight && w::FightMode(Word(w::kMode));
            layer.EndFrame();
            if (layer.released && fight) layer.fight = true;
            // A fight's build that leaves its margins without art (a finishing move's own scene, no wider than the
            // arcade's screen: a pit under the arena), or whose scenery the game moves by hand, gets soft sides.
            else if (layer.fight && (hand || Bare())) layer.page_soft[layer.page] = true;
            // A frozen picture keeps the fight's sides until the screen draws over it; from then on they are soft.
            else if (Frozen()) layer.page_soft[layer.page] = layer.serial != layer.page_start[layer.page];
            break;
        }
        case w::kStreamer: streamer = streaming = true; updater_idle = 0; break;
        case w::kStreamerEnd: streaming = false; break;
        case w::kPoolReset: streamer = false; NewArena(); break;
        case w::kArenaSwitch: NewArena(); break;
        case w::kQueueReset: {   // the frame's build starts on its page, as VRAM holds it after the page clear
            static const std::vector<uint16_t> none;
            const int camera = int16_t(Word(w::kCameraX));
            const unsigned row = Word(w::kPageOrigin + 16) & 0x1ff;
            // A screen's camera limits end the fight, wherever its camera stands. Over a page the game has not cleared,
            // whose last build had the wide window's own picture, the screen is drawn on the fight's last picture
            // (the match's end: the frozen picture, then the continue screen's doors): the page keeps that picture
            // and its window, and this build's draws keep their screen place over it (Frozen).
            const bool screen = ScreenNow();
            layer.StartFrame(row, board->o.vram, blood ? blood->layer : none, screen || camera == layer.held[0]);
            if (screen && layer.whole) { layer.shift = 0; layer.fight = false; }
            walk_entries.clear(); pending.clear(); walk_drawn = shadow_post = hand = false;
            break;
        }
        case w::kDrawerStage: case w::kFloorStage: walk_entries.push_back(s.a[1] - 0xc0); break;
        case w::kMarkerDone: case w::kMarkerEnd: Flush(); break;
        case w::kWalkStart: Shadow(); break;
        }
    }

    // The built page has kPicture lines or more with kSliver margin pixels or more that show no art.
    bool Bare() const {
        int lines = 0;
        for (size_t row = size_t(layer.page) * 256; row < size_t(layer.page) * 256 + 254; ++row) {
            int bare = 0;
            for (int L = 0; L < mk5wide::kLayerWidth; ++L) bare += !Layer::Arcade(L) && !layer.Shown(row * mk5wide::kLayerWidth + size_t(L));
            lines += bare >= Layer::kSliver;
        }
        return lines >= Layer::kPicture;
    }
    // This build is a screen's, drawn over the fight's last wide picture, which its page keeps with its window
    // (kQueueReset): mk5wide::Layer::whole with no fight (a fight's build that is whole is the fight's).
    bool Frozen() const { return layer.whole && !layer.fight; }
    // The camera limits are a screen's, not an arena's: a fight's last window is not this build's, even if its camera
    // stands where the fight's did (a match ended at the arena's left end, then the continue screen at camera 0).
    bool ScreenNow() const { return wide::ScreenLimits(int16_t(Word(wide::kCameraMin)), int16_t(Word(wide::kCameraMax))); }

    // Another arena's planes: what was measured of the last one's (ratios, art ends) is forgotten.
    void NewArena() { layer.ratio = {}; layer.bound = layer.want = Layer::Unbound(); layer.span = Layer::NoSpan(); }

    // DmaObserver: a real draw. A walk entry the shadow drew is left out; one it did not draw (no shadow this frame) is
    // scenery. The pump's entries outside the walk (text, bars) keep their screen place; every other real DMA draws the
    // world in the arcade's window and lands at the wide window's column.
    void Begin(const DmaDraw& d) override {
        if (next_dma) next_dma->Begin(d);
        mirror_ = mirror_record_ = false; vram_author_ = mk5draw::kUnknown;
        if (!layer.Enabled()) return;
        const bool pump = board->o.instruction_pc == wide::kPump;
        const auto own = pump ? std::find(walk_entries.begin(), walk_entries.end(), board->s.b[14]) : walk_entries.end();
        const bool walked = own != walk_entries.end();
        if (walked) walk_entries.erase(own);
        // The draw record: VRAM's writer of every pixel of the draw, mirrored or not; the class from DmaLayers.
        mk5draw::Draw record;
        if (layer.book.On()) {
            const DmaClass now = classes_ ? classes_->now : DmaClass::None;
            record = Record(board->o.blitter.reg, d.source, RomPalette(d.palette >> 8),
                            now == DmaClass::Fighter ? mk5draw::Class::fighter : Layer::ActorDraw(d.command) ? mk5draw::Class::shadow
                            : now == DmaClass::Scenery ? mk5draw::Class::scenery : mk5draw::Class::none, pump && !walked);
            record.dx = mk5wide::kExtra;
            vram_author_ = layer.book.Add(record);
        }
        if (walked && walk_drawn) return;
        mirror_ = true; mirror_fixed_ = pump && !walked; mirror_actor_ = Layer::ActorDraw(d.command) ? Layer::kActor : 0;
        mirror_shift_ = mirror_fixed_ ? 0 : layer.shift;
        mirror_fill_ = (d.command & 15) == 12 && !mirror_shift_;   // one colour whatever the source: a clear or a wipe
        const auto [lo, hi] = mk5wide::Span(uint16_t(d.x), uint16_t(d.width), d.xstep, (d.command & 0x10) != 0);
        layer.Draw(mk5wide::Kind::real, lo + mk5wide::kExtra - mirror_shift_, hi + mk5wide::kExtra - mirror_shift_);
        layer_author_ = vram_author_; layer.Author(layer_author_);
        if (layer.book.On()) {   // the layer's own record when it differs: shifted, or in ROM colours (Layer::Write books the pen)
            const unsigned slot = d.palette >> 8;
            record.dx = int16_t(mk5wide::kExtra - mirror_shift_); record.booked = layer.booked[slot];
            if (record.booked) record.art.palette = layer.booked_pointer[slot];
            // Added at the draw's first pixel, once VRAM names the draw's own record (a Book::Sweep frees an id no pixel names).
            mirror_record_ = mirror_shift_ || record.booked; mirror_draw_ = record;
        }
    }
    void Pixel(size_t index, uint16_t value) override {
        if (next_dma) next_dma->Pixel(index, value);
        layer.VramAuthor(index, vram_author_);
        if (!mirror_) return;
        if (mirror_record_) { mirror_record_ = false; layer_author_ = layer.book.Add(mirror_draw_); layer.Author(layer_author_); }
        const int column = int(index & 511) + mk5wide::kExtra - mirror_shift_;
        if (column < 0 || column >= mk5wide::kLayerWidth) return;
        const size_t at = (index >> 9) * mk5wide::kLayerWidth + size_t(column);
        layer.Write(at, value, mirror_fixed_);
        layer.fixed[at] |= mirror_actor_;
        // A fill that reaches the VRAM line's end column goes on over the layer's columns past it, as a line copy does
        // (no draw's art there: the record names them cleared).
        if (const size_t c = index & 511; mirror_fill_ && (c == 0 || c == 511)) {
            layer.Author(mk5draw::kClear);
            for (int L = c ? mk5wide::kWidth + mk5wide::kExtra : 0; L < (c ? mk5wide::kLayerWidth : mk5wide::kExtra); ++L)
                layer.Write((index >> 9) * mk5wide::kLayerWidth + size_t(L), value, mirror_fixed_);
            layer.Author(layer_author_);
        }
    }
    // CpuVramObserver: the page clear's shift-register transfers are line copies (two VRAM lines each); any other store
    // is a pixel at its VRAM column.
    // Two whole lines stored in a row are a clear, by the page clear or by a loop of the CPU's. One on the page of the
    // build in progress, after its walk and before the pump draws it (the continue screen's doors opening over a page
    // the game has just wiped), takes the shadow's draws with it: the real ones are then mirrored as they come.
    void CpuVram(uint32_t pc, size_t word, uint16_t value, uint16_t mask, uint64_t cycle) override {
        if (next_cpu) next_cpu->CpuVram(pc, word, value, mask, cycle);
        Stored(pc, word);
    }
    // The next observer takes the run whole: it keeps nothing the layer reads here.
    void CpuVramRun(uint32_t pc, size_t word, size_t count, const uint16_t* values, uint64_t cycle) override {
        if (next_cpu) next_cpu->CpuVramRun(pc, word, count, values, cycle);
        for (size_t k = 0; k < count; ++k) Stored(pc, word + k);
    }
    void Stored(uint32_t pc, size_t word) {
        layer.VramAuthor(word, pc == wide::kPageFill ? mk5draw::kClear : mk5draw::kCpu);   // the draw record's VRAM writer
        if (!layer.Enabled()) return;
        const auto wiped = [&](size_t first) { if (((first >> 17) & 1) == layer.page) walk_drawn = false; };
        if (pc != wide::kPageFill) {
            const auto& vram = board->o.vram;
            layer.Mirror(vram, word, 1);
            cpu_run = word == cpu_next ? cpu_run + 1 : 1; cpu_next = uint32_t(word + 1);
            // A whole line stored in one run, all in one pen, is cleared as the page clear leaves it: the page's
            // background, not art (the power-on clear of video RAM, under the advisory screen's bars).
            if (const size_t first = word - 511; (word & 511) == 511 && cpu_run >= 512 &&
                std::all_of(vram.begin() + ptrdiff_t(first), vram.begin() + ptrdiff_t(word) + 1, [&](uint16_t v) { return v == vram[first]; })) {
                layer.Mirror(vram, first, 512);
                for (size_t k = first; k <= word; ++k) layer.VramAuthor(k, mk5draw::kClear);
            }
            if (cpu_run % 1024 == 0) wiped(word);
            return;
        }
        if (!fill_count || word != fill_start + fill_count) { fill_start = uint32_t(word); fill_count = 0; }
        if (++fill_count == 1024) {
            layer.MarkCleared(fill_start); layer.Mirror(board->o.vram, fill_start, 1024); wiped(fill_start);
            fill_count = 0;
        }
    }

private:
    bool mirror_ = false, mirror_fixed_ = false, mirror_fill_ = false;
    uint8_t mirror_actor_ = 0;
    int mirror_shift_ = 0;
    uint32_t fill_start = 0, fill_count = 0;   // the page clear's transfer in progress (state)
    uint32_t cpu_next = 0, cpu_run = 0;        // the CPU's stores in a row: the word after the last one, their count (state)
    // The draw record (mk5_draw_record.hpp; not state): the classes of the real draws (DmaLayers::now), the writers of
    // the draw in progress, and its layer record still to add (Pixel).
    const DmaLayers* classes_ = nullptr;
    uint32_t vram_author_ = mk5draw::kUnknown, layer_author_ = mk5draw::kUnknown;
    bool mirror_record_ = false;
    mk5draw::Draw mirror_draw_;
    // A draw's record from its registers; palette: the ROM pointer its slot holds (0: none).
    static mk5draw::Draw Record(const std::array<uint16_t, 18>& r, uint32_t source, uint32_t palette, mk5draw::Class cls, bool fixed) {
        mk5draw::Draw e;
        const uint16_t c = r[Dma::COMMAND];
        e.art = {source, palette, uint16_t(r[Dma::WIDTH] & 0x3ff), uint16_t(r[Dma::HEIGHT] & 0x3ff), uint16_t(c & mk5draw::Art::kBits)};
        e.command = c; e.x = r[Dma::XSTART] & 0x3ff; e.y = r[Dma::YSTART] & 0x1ff;
        e.left = r[Dma::LEFTCLIP] & 0x3ff; e.right = r[Dma::RIGHTCLIP] & 0x3ff; e.top = r[Dma::TOPCLIP] & 0x1ff; e.bottom = r[Dma::BOTCLIP] & 0x1ff;
        e.lrskip = r[Dma::LRSKIP]; e.xstep = r[Dma::SCALE_X] ? r[Dma::SCALE_X] : 0x100; e.ystep = r[Dma::SCALE_Y] ? r[Dma::SCALE_Y] : 0x100;
        e.pal = r[Dma::PALETTE] & 0x7f00; e.colour = uint16_t(e.pal | (r[Dma::COLOR] & 0xff));
        e.cls = (c & 15) == 12 ? mk5draw::Class::fill : cls; e.fixed = fixed;
        return e;
    }
    // One pass (not state): the list being walked.
    // object: the drawer's (0: none); still: its velocities are 0; floor: a floor line (a neighbour, never a block).
    struct Staged { std::array<uint16_t, 12> entry; bool fixed, fresh; mk5draw::Class cls; uint32_t object; bool still, floor; mk5draw::FloorLine line; };
    std::vector<Staged> plane_;
    bool hud_ = false;
    int list_ = 0, slot_ = -1, wide_lines_ = 0;
    int16_t camera_ = 0;
    std::vector<uint32_t> free_;                                  // the pool's free objects when the pass starts (sorted)
    // A far plane's own pixels as measured, per VRAM row in canvas columns: its outermost ones, the arcade columns it
    // covers, and the sides where one of its draws reaches past the canvas (1 left, 2 right).
    static constexpr size_t kCoverWords = (mk5wide::kVisible + 63) / 64;
    struct Extent { std::vector<int16_t> lo, hi; std::vector<uint16_t> cover; std::vector<uint64_t> bits; std::vector<uint8_t> reach; } extent_;
    std::array<uint32_t, wide::kPaletteSlots> palettes_{};        // the palette slots' ROM pointers when the pass starts

    uint16_t Word(uint32_t bit) const { return board->o.ram[(bit - 0x01000000) / 16]; }
    uint32_t Long(uint32_t bit) const { return RamLong(board->o.ram, bit); }

    // The shadow's clip and camera, written through the journal: with a window offset the world's scroll moves by it and
    // each far plane at its even pace between the arcade's views of it at the arena's limits (mk5wide::Layer::PlaneScroll).
    void View() {
        namespace w = wide;
        auto& o = board->o;
        floor_view = {};
        o.Write32(w::kClipTopLeft, w::WideTopLeft()); o.Write32(w::kClipBottomRight, w::WideBottomRight());
        const int camera = int16_t(Word(w::kCameraX));
        const int64_t offset = mk5wide::ScrollOffset(int32_t(Long(w::kScrollFirst + w::kWorldSlot * 0x20)), layer.shift, layer.AtLimit(camera));
        for (unsigned slot = 0; slot < w::kScrollSlots; ++slot) {
            const uint32_t scroll = w::kScrollFirst + slot * 0x20;
            const auto arcade = int32_t(Long(scroll));
            const auto wide_scroll = slot == w::kWorldSlot ? int32_t(arcade + offset) : layer.PlaneScroll(slot, arcade, camera, offset);
            if (wide_scroll != arcade) { o.Write32(scroll, uint32_t(wide_scroll)); layer.Whole(); }
            // The floor follows this slot's velocity from its own longs, each line faster than the one above it (the
            // fighters stand on the line that moves with the world). Its first line moves as the slot's plane does here
            // (its even pace), so the floor stays under the wall; the line that moves with the world (128 lines down for
            // each plane column the world gains) moves by the window's offset, so the floor stays under the fighters.
            // A plane that keeps the arcade's place moves by its share of the offset: the arcade's own slope.
            if (Long(w::kFloorVelocity) == scroll - w::kScrollVelocityGap) {
                const auto& r = layer.ratio[slot];
                const int64_t moved = int64_t(wide_scroll) - arcade;
                const int64_t slope = r.plane > 0 && r.plane < r.world ? (offset - moved) * r.plane / ((r.world - r.plane) << w::kFloorSlopeShift)
                                                                       : moved >> w::kFloorSlopeShift;
                floor_view.slot = int(slot); floor_view.plane = wide_scroll >> 16;
                if (r.plane > 0 && r.plane < r.world) floor_view.world_line = int(((r.world - r.plane) * 128 + r.plane / 2) / r.plane);
                if (!moved && !slope) continue;
                o.Write32(w::kFloorX, Long(w::kFloorX) - uint32_t(moved));
                if (Long(w::kFloorRoutine) == w::kFloorPerspective) o.Write32(w::kFloorSlope, Long(w::kFloorSlope) - uint32_t(slope));
                else floor_view.unknown = true;
            }
        }
        floor_view.world = int16_t(Word(w::kCameraX));
    }
    void Undo() {
        auto& o = board->o;
        for (auto it = o.shadow_journal.rbegin(); it != o.shadow_journal.rend(); ++it) o.ram[it->first] = it->second;
        o.shadow_journal.clear(); o.shadow_fault = false;
    }

    void Shadow() {
        namespace w = wide;
        auto& s = board->s;
        auto& o = board->o;
        if (!layer.Enabled() || o.shadow_on) return;
        if (Long(w::kClipTopLeft) != 0 || Long(w::kClipBottomRight) != w::kArcadeBottomRight) return;   // not the arcade's clip: the real walk is mirrored
        ++passes;
        const auto a = s.a; const auto b = s.b;
        const uint32_t status = s.status, pc = s.pc, at_pc = o.instruction_pc;
        const uint64_t cycles = s.cycles, instructions = s.instructions, at_cycles = o.instruction_cycles;
        const unsigned elapsed = o.elapsed;
        const auto restore = [&] { s.a = a; s.b = b; s.status = status; s.pc = pc; s.cycles = cycles; s.instructions = instructions; };
        plane_.clear(); hud_ = false; list_ = 0; slot_ = -1; camera_ = 0; wide_lines_ = 0;
        free_.clear();
        uint32_t object = Long(w::kFreeList), link = w::kFreeList;
        for (; object >= 0x01000000 && object < 0x013fffe0 && free_.size() < w::kPoolObjects; link = object, object = Long(object)) free_.push_back(object);
        std::sort(free_.begin(), free_.end());
        for (unsigned slot = 0; slot < w::kPaletteSlots; ++slot) palettes_[slot] = Long(w::kPaletteTable + slot * w::kPaletteEntry);
        {   // the frame's window offset; a moving world gives each plane's ratio (its velocity over the world's)
            const unsigned mode = Word(w::kMode);
            const int camera = int16_t(Word(w::kCameraX)), low = int16_t(Word(w::kCameraMin)), high = int16_t(Word(w::kCameraMax));
            layer.Offset(w::Shifting(mode) || w::Demo(mode, low, high, layer.arena, layer.fight, camera == layer.held[0]), camera, low, high,
                         mode != w::kAttractMode && !w::ScreenLimits(low, high));
            hand = layer.fight && w::ScreenLimits(low, high);
            // With the world still too: a plane the game moves by itself keeps the arcade's scroll (Layer::Velocity).
            const auto world = int32_t(Long(w::kScrollFirst + w::kWorldSlot * 0x20 - w::kScrollVelocityGap));
            for (unsigned slot = 0; slot < w::kScrollSlots; ++slot)
                layer.Velocity(slot, int32_t(Long(w::kScrollFirst + slot * 0x20 - w::kScrollVelocityGap)), world);
        }
        o.shadow_on = true; o.shadow_fault = false; o.shadow_journal.clear();
        View();
        // A free list that does not end in 0: the game never takes its last object, the shadow's wider window can. In the
        // journal the last link is 0, so the allocator finds the pool empty instead of reading that value as an object.
        if (object) o.Write32(link, 0);
        bool ok = true;
        // Not while the interrupted main process is inside the real updater: its lists are half updated. Only in a fight's
        // build: there a block the updater builds early is scenery entering the screen; on another screen it would show
        // a picture the game has not built yet (the continue screen's doors, staged frames before the game draws them).
        if (streamer && !streaming && layer.fight) {
            o.Push(w::kStreamerReturn); s.pc = w::kStreamer;
            if (!Run(w::kStreamerReturn, false)) {   // the updater met something it cannot do: this frame's walk without it
                Undo(); restore(); ++streamer_skips; View(); hand = true;
                if (object) o.Write32(link, 0);
            }
            s.a = a; s.b = b; s.status = status; s.pc = pc;
        }
        ok = Run(w::kWalkEnd, true) && PlaneEnd();
        if (!ok) {   // an incomplete pass: the real walk, mirrored, centred
            ++faults;
            layer.bands.clear(); pending.clear(); shadow_post = false;
            layer.page_shift[layer.page] = layer.shift = 0; layer.page_whole[layer.page] = layer.whole = false;
        }
        walk_drawn = ok;
        Undo(); restore();
        o.shadow_on = false; o.instruction_pc = at_pc; o.instruction_cycles = at_cycles; o.elapsed = elapsed;
    }

    // The generated code from s.pc until `until`; false: a fault (its PC in fault_pc).
    bool Run(uint32_t until, bool walk) {
        namespace w = wide;
        auto& s = board->s;
        auto& o = board->o;
        constexpr uint64_t kSteps = 4000000;
        for (uint64_t steps = 0;; ++steps) {
            const uint32_t pc = s.pc;
            if (o.shadow_fault) { fault_pc = o.instruction_pc | (walk ? 1u : 0u); return false; }
            if (pc == until) return true;
            if (pc < kProgramBaseBit || steps > kSteps) { fault_pc = pc | (walk ? 1u : 0u); return false; }
            // The game's own updater has stopped and the shadow's would free an object the game still keeps: the game
            // is moving its scenery by hand (a finishing move that scrolls the arena away). This frame goes without it.
            if (pc == w::kPlaneFree && updater_idle >= w::kUpdaterStopped && !std::binary_search(free_.begin(), free_.end(), s.a[8])) { fault_pc = pc; return false; }
            if (walk) {
                if (pc == w::kKick) { s.pc = w::kKickEnd; continue; }
                switch (pc) {
                case w::kMarker: if (!PlaneEnd()) return false; shadow_post = true; break;
                case w::kTableNext: if (!PlaneEnd()) return false; ++list_; slot_ = -1; hud_ = false; break;
                case w::kCameraLoad:   // a list with a screen-fixed camera (HUD) keeps its place
                    hud_ = !w::ScrollCamera(s.a[13]);
                    camera_ = hud_ ? int16_t(0) : int16_t(Word(s.a[13]));
                    slot_ = w::FarSlot(s.a[13]);
                    break;
                case w::kListWalk:   // the world pass: the floor stains lie under its objects
                    if (s.a[0] == w::kWorldList && blood && !Frozen()) {   // a frozen picture keeps its stains
                        Draw stains; stains.stains = true;
                        stains.entry[0] = uint16_t(s.a[4]); stains.entry[1] = uint16_t(s.a[4] >> 16);
                        if (!PlaneEnd()) return false;
                        Place(stains);
                    }
                    break;
                case w::kDrawerStage: {   // A12 r0/r1, A11 r2/r3, A10 r4/r5, A9 r6/r7, A8 r8/r9, A6 r10/r11; A0: the object
                    const unsigned regs[6] = {12, 11, 10, 9, 8, 6};
                    const uint32_t object = s.a[0];
                    const bool still = object >= 0x01000000u && object < 0x01400000u && !(object & 15) &&
                                       !Long(object + w::kObjectXVelocity) && !Long(object + w::kObjectYVelocity);
                    Stage(Entry(regs), hud_ || (s.a[7] & w::kFixedObject), std::binary_search(free_.begin(), free_.end(), s.a[0]),
                          FighterObject(s.a[0], &o.ram) ? mk5draw::Class::fighter : mk5draw::Class::none, object, still);
                    break;
                }
                case w::kFloorStage: {    // the floor producer: A9 r0/r1, A8 r2/r3, A7 r4/r5, A6 r6/r7, A3 r8/r9, A2 r10/r11
                    const unsigned regs[6] = {9, 8, 7, 6, 3, 2};
                    auto entry = Entry(regs);
                    // Each floor line is one unscaled 400-pixel row (at the shadow's camera): the same row of the floor
                    // art from the wide window's left edge (67 pixels earlier) and as wide as the layer.
                    if (entry[6] == 400 && entry[7] == 1 && !(entry[1] & 0x10)) {
                        const unsigned code = (entry[1] >> 12) & 7, bpp = code ? code : 8;
                        const uint32_t source = (entry[2] | uint32_t(entry[3]) << 16) - uint32_t(mk5wide::kWideMargin) * bpp;
                        entry[2] = uint16_t(source); entry[3] = uint16_t(source >> 16);
                        entry[4] = uint16_t(entry[4] - mk5wide::kWideMargin); entry[6] = mk5wide::kLayerWidth;
                    }
                    // The line's place in the floor's picture (mk5draw::FloorLine): its row from B1, its first column from its source.
                    mk5draw::FloorLine line; line.smooth = true;
                    {
                        const auto fold = [](uint32_t bit) { return bit >= 0xf8000000u ? bit - 0xf8000000u : bit; };
                        const uint32_t base = fold(Long(w::kFloorImage)), start = fold(s.b[1]), source = fold(entry[2] | uint32_t(entry[3]) << 16);
                        const int64_t rows = int64_t(start) - int64_t(base), columns = int64_t(source) - int64_t(start);
                        if (rows >= 0 && rows % w::kFloorRowBits == 0 && columns % 6 == 0) {
                            line.base = base; line.row = int16_t(rows / w::kFloorRowBits); line.column = int16_t(columns / 6);
                            line.width = uint16_t(w::kFloorWidth); line.height = Word(w::kFloorHeight);
                            if (!line.row) floor_view.first = line.column;
                            if (line.row == floor_view.world_line) floor_view.at_world = line.column;
                        } else line.row = -2;   // not where the producer's law puts it (counted by the acceptance)
                    }
                    Stage(entry, false, false, mk5draw::Class::scenery, 0, false, true, line);
                    break;
                }
                }
            }
            try { StepGenerated(o); } catch (const std::runtime_error&) { fault_pc = pc | 2u | (walk ? 1u : 0u); return false; }
        }
    }
    std::array<uint16_t, 12> Entry(const unsigned regs[6]) const {
        std::array<uint16_t, 12> entry{};
        for (unsigned k = 0; k < 6; ++k) { entry[2 * k] = uint16_t(board->s.a[regs[k]]); entry[2 * k + 1] = uint16_t(board->s.a[regs[k]] >> 16); }
        return entry;
    }
    // A staged entry waits for its list's end, so that the list's art is measured whole (mk5wide::MeasureBand). One in
    // a palette slot the pass itself booked for another palette takes its colours from the ROM (mk5wide::Layer::Book);
    // it is left out when the slot holds no ROM palette.
    void Stage(const std::array<uint16_t, 12>& entry, bool fixed, bool fresh, mk5draw::Class cls, uint32_t object = 0, bool still = false, bool floor = false,
               const mk5draw::FloorLine& line = {}) {
        namespace w = wide;
        const unsigned slot = (entry[8] >> 8) & 0x7f;
        if (slot < w::kPaletteSlots) {
            const uint32_t pointer = Long(w::kPaletteTable + slot * w::kPaletteEntry);
            if (pointer != palettes_[slot] && !layer.booked[slot]) {
                const auto& rom = board->o.program.bytes;
                if (pointer < kProgramBaseBit || size_t(pointer - kProgramBaseBit) / 8 + 2 * 257 > rom.size()) return;
                layer.Book(slot, pointer, [&](uint32_t bit) { return board->o.program.Word(bit); });
            }
        }
        plane_.push_back({entry, fixed || Frozen(), fresh, cls, object, still, floor, line});   // over a frozen picture every draw is the screen's
    }
    // An entry's registers for the layer: x in layer columns, the layer's own columns as its clip.
    std::array<uint16_t, 18> LayerRegisters(const std::array<uint16_t, 12>& entry) const {
        auto r = board->o.blitter.reg;
        std::copy(entry.begin(), entry.end(), r.begin());
        r[Dma::XSTART] = mk5wide::LayerX(r[Dma::XSTART]); r[Dma::LEFTCLIP] = 0; r[Dma::RIGHTCLIP] = mk5wide::kLayerWidth - 1;
        return r;
    }
    // Registers drawn through the board's blitter into a destination `stride` columns wide; false: it draws nothing the
    // board would (no start bit, a source outside the graphics) or a read the board refuses.
    // check: every ROM read is made before anything is stored.
    template<class Put> bool Render(const std::array<uint16_t, 18>& r, size_t stride, bool check, Put&& put) const {
        const uint16_t command = r[Dma::COMMAND];
        uint32_t source = 0;
        if (!(command & 0x8000) || !Dma::Source(command, r[Dma::OFFSETLO], r[Dma::OFFSETHI], source)) return false;
        const unsigned xstep = r[Dma::SCALE_X] ? r[Dma::SCALE_X] : 0x100, ystep = r[Dma::SCALE_Y] ? r[Dma::SCALE_Y] : 0x100;
        const auto& blitter = board->o.blitter;
        try {
            if (check) blitter.Blit(r, command, source, xstep, ystep, false, stride, [](size_t, uint16_t) {});
            blitter.Blit(r, command, source, xstep, ystep, true, stride, put);
        } catch (const std::runtime_error&) { return false; }
        return true;
    }
    // The waiting list ends: its scenery entries are measured over the shadow's whole clip (the layer and kReach columns
    // on each side, so a far plane's art ends are known before they reach the wide screen) and all are placed in order.
    bool PlaneEnd() {
        if (plane_.empty()) return true;
        constexpr int kOrigin = mk5wide::kReach, kCanvas = mk5wide::kLayerWidth + 2 * mk5wide::kReach;
        std::vector<std::array<uint16_t, 18>> draws;
        std::vector<std::pair<int, int>> meant;
        const bool backdrop = slot_ >= 0 && layer.fight && !shadow_post;   // a far plane of a fight's build, placed now
        if (backdrop) {
            extent_.lo.assign(512, int16_t(kCanvas)); extent_.hi.assign(512, 0); extent_.cover.assign(512, 0);
            extent_.bits.assign(512 * kCoverWords, 0); extent_.reach.assign(512, 0);
        }
        std::vector<size_t> of;          // each measured draw's entry
        std::vector<uint8_t> refused(plane_.size(), 0);   // the board would not draw it: left out of the layer
        for (const auto& e : plane_) {
            if (e.fixed) continue;
            of.push_back(size_t(&e - plane_.data()));
            const auto [lo, hi] = mk5wide::Span(e.entry[4], e.entry[6], e.entry[10], (e.entry[1] & 0x10) != 0);
            auto canvas = LayerRegisters(e.entry);
            canvas[Dma::XSTART] = uint16_t((e.entry[4] + kOrigin + mk5wide::kExtra) & 0x3ff); canvas[Dma::RIGHTCLIP] = kCanvas - 1;
            draws.push_back(canvas); meant.push_back({lo + kOrigin + mk5wide::kExtra, hi + kOrigin + mk5wide::kExtra});
            if (layer.debug) layer.notes.push_back({uint16_t(list_), uint32_t(e.entry[2] | uint32_t(e.entry[3]) << 16), uint16_t(e.entry[5] & 0xff),
                                                    int16_t(lo + mk5wide::kExtra), int16_t(hi + mk5wide::kExtra), camera_});
        }
        if (!draws.empty()) {
            auto band = mk5wide::MeasureBand(uint16_t(list_), draws, meant, [&](const std::array<uint16_t, 18>& r, auto&& put) {
                if (Render(r, kCanvas, false, [&](size_t index, uint16_t) { put(index); })) return true;
                refused[of[size_t(&r - draws.data())]] = 1; return false; },
                [&](size_t row, int a, int b) {   // a run of a line's own columns [a, b) on the canvas
                    if (!backdrop) return;
                    extent_.lo[row] = std::min(extent_.lo[row], int16_t(a)); extent_.hi[row] = std::max(extent_.hi[row], int16_t(b));
                    mk5wide::SetColumns(&extent_.bits[row * kCoverWords], a - kOrigin - mk5wide::kWideMargin, b - kOrigin - mk5wide::kWideMargin);
                }, kCanvas, kOrigin, &layer.shapes, layer.debug);
            if (backdrop) for (size_t y = 0; y < 512; ++y) {
                int covered = 0;
                for (size_t w = 0; w < kCoverWords; ++w) covered += __builtin_popcountll(extent_.bits[y * kCoverWords + w]);
                extent_.cover[y] = uint16_t(covered);
            }
            // An arena here is many planes with holes, none of which need cover kPicture whole lines on its own (one
            // whose floor alone does shows fewer of them while the screen bobs): the lines that go on past the
            // arcade's screen (mk5wide::Layer::wider) are counted over all the build's layers.
            int narrow = 0;
            for (const auto& r : band.rows) narrow += r.left > mk5wide::kWideMargin - Layer::kSliver && r.right < mk5wide::kWideMargin + mk5wide::kVisible + Layer::kSliver;
            wide_lines_ += std::max(int(band.full) - narrow, 0);
            layer.Measured(slot_, camera_, std::move(band));
            layer.wider |= wide_lines_ >= Layer::kPicture;
            if (backdrop) {
                for (size_t k = 0; k < draws.size(); ++k) {
                    const uint8_t past = uint8_t((meant[k].first < 0 ? 1 : 0) | (meant[k].second > kCanvas ? 2 : 0));
                    const auto [first, last] = mk5wide::Rows(draws[k]);
                    if (past) for (int y = std::max(first, 0); y < std::min(last, 512); ++y) extent_.reach[size_t(y)] |= past;
                }
                // Every line of a far plane is its art's end where it stops (a wall with arches, a ragged end, a statue
                // at the arena's end), not only the lines it covers whole: the plane is held at them all
                // (mk5wide::Layer::Learn; only an end the arcade shows within its last columns at its limit counts).
                mk5wide::Band holed;
                for (uint16_t y = 0; y < 512; ++y) if (extent_.hi[y] > extent_.lo[y]) {
                    const int16_t left = int16_t(((extent_.reach[y] & 1) ? 0 : extent_.lo[y]) - kOrigin), right = int16_t(((extent_.reach[y] & 2) ? kCanvas : extent_.hi[y]) - kOrigin);
                    if (left > -kOrigin || right < kCanvas - kOrigin) holed.rows.push_back({y, left, right});
                }
                layer.Learn(unsigned(slot_), camera_, holed);
            }
        }
        std::vector<uint64_t> pieces(plane_.size(), 0);
        if (layer.book.On() && !draws.empty()) {   // F2: the measured blocks' keys and contexts (mk5wide::Layer::Pieces)
            std::vector<Layer::Block> blocks(draws.size());
            for (size_t k = 0; k < draws.size(); ++k) {
                const auto& e = plane_[of[k]]; auto& b = blocks[k]; const auto& r = draws[k]; const unsigned slot = (r[Dma::PALETTE] >> 8) & 0x7f;
                b.r = r; b.x = e.entry[4]; b.object = e.object; b.still = e.still; b.list = list_; b.shaped = !refused[of[k]];
                b.unscaled = !e.floor && (!r[Dma::SCALE_X] || r[Dma::SCALE_X] == 0x100) && (!r[Dma::SCALE_Y] || r[Dma::SCALE_Y] == 0x100);
                b.pointer = layer.booked[slot] ? layer.booked_pointer[slot] : RomPalette(slot);
                uint32_t source = 0; Dma::Source(r[Dma::COMMAND], r[Dma::OFFSETLO], r[Dma::OFFSETHI], source);
                b.art = Record(r, source, b.pointer, mk5draw::Class::scenery, false).art;
            }
            const auto& program = board->o.program;
            // The picture is the whole art: drawn without the board's vertical clip, which cuts some builds' rows.
            layer.Pieces(blocks, kCanvas, camera_, [&](size_t k, auto&& put) {
                    auto r = draws[k]; r[Dma::TOPCLIP] = 0; r[Dma::BOTCLIP] = 0x1ff; Render(r, kCanvas, false, put); },
                [&](uint32_t bit) -> unsigned { return bit >= kProgramBaseBit && size_t(bit - kProgramBaseBit) / 8 + 1 < program.bytes.size() ? unsigned(program.Word(bit)) : 0u; },
                [&](unsigned slot, std::array<uint64_t, 4>& moved) -> uint64_t {
                    if (!(slot < wide::kPaletteSlots && !layer.booked[slot] && palettes_[slot] == RomPalette(slot))) return 0;
                    return SlotExact(slot) ? 1 : Shade(slot) == mk5draw::kNoFade ? Cycle(slot, moved) : 0; },
                [&](unsigned slot, unsigned k) { return unsigned(board->o.palette[slot * 256 + k]); },
                int(int16_t(Word(wide::kCameraY))));
            for (size_t k = 0; k < draws.size(); ++k) pieces[of[k]] = blocks[k].piece;
            for (size_t k = 0; k < draws.size(); ++k) {   // a floor line: its key names its picture's first tile (the window finds each)
                const auto& line = plane_[of[k]].line; if (line.row < 0) continue;
                auto d = Record(draws[k], blocks[k].art.source, blocks[k].pointer, mk5draw::Class::scenery, false); d.floor = line;
                if (!d.art.palette) continue;
                pieces[of[k]] = mk5draw::FloorTileKey(d, 0);
                const unsigned slot = (draws[k][Dma::PALETTE] >> 8) & 0x7f;
                if (layer.fight && slot < wide::kPaletteSlots && !layer.booked[slot] && palettes_[slot] == RomPalette(slot) && SlotExact(slot))
                    layer.FloorTiles(d, board->o.blitter.gfx, [&](uint32_t bit) -> unsigned { return bit >= kProgramBaseBit && size_t(bit - kProgramBaseBit) / 8 + 1 < program.bytes.size() ? unsigned(program.Word(bit)) : 0u; });
            }
        }
        const uint32_t before = layer.serial;
        for (const auto& e : plane_) {
            if (refused[size_t(&e - plane_.data())]) continue;
            Draw d; d.entry = e.entry; d.fixed = e.fixed; d.fresh = e.fresh; d.layer = e.fixed ? int16_t(-1) : int16_t(list_);
            d.piece = pieces[size_t(&e - plane_.data())]; d.line = e.line;
            Place(d, e.cls != mk5draw::Class::none ? e.cls : slot_ >= 0 ? mk5draw::Class::scenery : mk5draw::Class::none);   // the record's class (a far plane: scenery)
        }
        if (backdrop && !draws.empty()) SoftBackdrop(before);
        plane_.clear();
        return true;
    }
    // A far backdrop narrower than the wide screen (a skyline, a sky: a picture the size of the arcade's screen that
    // hardly scrolls): where its lines end on one straight edge in a margin, the margin past it has no art of the
    // plane. There the plane goes on soft: each margin pixel past the edge is marked kSoft, in the plane's own place in
    // the draw order (anything nearer is drawn over it), and holds the pen of the plane's own pixel as far inside the
    // edge as it is outside (the picture mirrored about its edge; where that is no pixel of the plane, the margin pixel
    // stays as it was). The scanout shows them sharp and dimmed towards the screen's edge (mk5wide::SoftBackdropSides): the
    // sky keeps the picture's own outline, colours and detail. (Up to v0.20.0 a line went on in its end's colour: a red
    // block with a straight top beside the rooftop's cloud; the mirror out of focus was chosen on comparison sheets,
    // 06/12/2026, and the sharp mirror on 09/12/2026.)
    // A line counts when the plane's own pixels cover three quarters of the arcade's columns or more (a backdrop's
    // line, not an object's) and none of its draws reaches past the measured canvas on that side; a side counts with
    // kPicture such lines or more, 9 in 10 of them on a straight edge: a column, give or take one, where kPicture
    // lines or more end (a backdrop made of two pictures, one above the other, has two).
    // On a side that counts, every line of the plane that ends on that straight edge goes on, whatever it covers: a
    // picture's top can be a cloud over half the screen (the rooftop's red sky), cut by the same edge as the rest.
    // A line of the plane that does not end on such an edge (the cloud's stepped top, further in) takes the mirror too,
    // about the edge most lines end on; a pixel of the plane's own in the margin stays.
    // before: the layer's serial before the plane's draws (a later one: the plane's own pixel).
    void SoftBackdrop(uint32_t before) {
        constexpr int kOrigin = mk5wide::kReach, W = mk5wide::kLayerWidth, kFirst = mk5wide::kWideMargin, kLast = mk5wide::kWideMargin + mk5wide::kVisible - 1;
        const size_t page = size_t(layer.page) * 256;
        for (int side = 0; side < 2; ++side) {
            // the line's outermost own pixel (layer column) when it ends in the margin; -1: none. covered: a backdrop's line only
            const auto edge = [&](size_t y, bool covered) -> int {
                if ((covered && extent_.cover[y] < mk5wide::kVisible * 3 / 4) || extent_.hi[y] <= extent_.lo[y] || (extent_.reach[y] & (side ? 2 : 1))) return -1;
                const int e = side ? extent_.hi[y] - 1 - kOrigin : extent_.lo[y] - kOrigin;
                return (side ? e >= kLast - mk5wide::kSoftSkip && e < W - 1 : e > 0 && e <= kFirst + mk5wide::kSoftSkip) ? e : -1;
            };
            std::array<int, mk5wide::kLayerWidth + 2> ends{};
            int lines = 0, straight_lines = 0;
            for (size_t y = page; y < page + 256; ++y) if (const int e = edge(y, true); e >= 0) { ++lines; ++ends[size_t(e)]; }
            const auto run = [&](int c) { return c > 0 && c < W - 1 ? ends[size_t(c - 1)] + ends[size_t(c)] + ends[size_t(c + 1)] : 0; };
            const auto straight = [&](int e) { return std::max({run(e - 1), run(e), run(e + 1)}) >= Layer::kPicture; };
            for (size_t y = page; y < page + 256; ++y) if (const int e = edge(y, true); e >= 0) straight_lines += straight(e);
            if (lines < Layer::kPicture || straight_lines * 10 < lines * 9) {   // no picture: bars, if any
                std::vector<size_t> rows;
                for (size_t y = page; y < page + 256; ++y) if (extent_.cover[y] >= mk5wide::kVisible) rows.push_back(y);
                Bars(side, before, rows);
                continue;
            }
            layer.Draw(mk5wide::Kind::continued, side ? kLast + 1 : 0, side ? W : kFirst);
            int most = 0;   // the edge most lines end on
            for (int c = 1; c < W - 1; ++c) if (ends[size_t(c)] > ends[size_t(most)]) most = c;
            for (size_t y = page; y < page + 256; ++y) {
                const size_t row = y * size_t(W);
                int about = edge(y, false);   // the line's own edge when it ends on one
                if (about < 0 || !straight(about) || layer.written[row + size_t(about)] <= before) about = most;
                for (int L = side ? std::max(about + 1, kLast + 1) : std::min(about - 1, kFirst - 1); L >= 0 && L < W; L += side ? 1 : -1) {
                    const int from = 2 * about - L;
                    const size_t to = row + size_t(L);
                    if (from < 0 || from >= W || layer.written[row + size_t(from)] <= before || layer.written[to] > before) continue;
                    layer.pens[to] = layer.pens[row + size_t(from)]; layer.fixed[to] = kSoft;
                    if (!layer.blood.empty()) layer.blood[to] = 0;
                    layer.Stamp(to);
                }
            }
        }
    }
    // A plane that is a few bars across the arcade's whole screen (the subway's rails: two bars of 9 and 11 lines,
    // 402 columns, on a plane that stands still) is no picture to show soft: a rail does not end where a 4:3 screen
    // does. Of the given lines, those the plane's own pixels cover on every arcade column and that end in this margin
    // on one column, give or take one (kBars lines or more, 3 in 4 of them one pen over their last kPattern columns:
    // bars, not a texture), go on to the screen's edge in the pen they end in, in the plane's own place in the draw
    // order. before: the layer's serial before the plane's draws.
    static constexpr int kBars = 8;
    void Bars(int side, uint32_t before, const std::vector<size_t>& rows) {
        constexpr int W = mk5wide::kLayerWidth, kFirst = mk5wide::kWideMargin, kLast = mk5wide::kWideMargin + mk5wide::kVisible - 1;
        const auto own = [&](size_t row, int L) { return L >= 0 && L < W && layer.written[row + size_t(L)] > before; };
        std::vector<std::pair<size_t, int>> lines;   // the row and its last own column in this margin
        std::array<int, mk5wide::kLayerWidth + 2> ends{};
        for (const size_t y : rows) {
            const size_t row = y * size_t(W);
            bool whole = true;
            for (int L = kFirst; L <= kLast && whole; ++L) whole = own(row, L);
            if (!whole) continue;
            int e = side ? kLast : kFirst;
            while (own(row, side ? e + 1 : e - 1)) e += side ? 1 : -1;
            if (side ? e < W - 1 : e > 0) { lines.push_back({row, e}); ++ends[size_t(e)]; }
        }
        int at = 0, most = 0, flat = 0;
        for (int c = 1; c < W; ++c) if (const int n = ends[size_t(c - 1)] + ends[size_t(c)] + ends[size_t(c + 1)]; n > most) { most = n; at = c; }
        if (most < kBars) return;
        const auto bar = [&](int e) { return std::abs(e - at) <= 1; };
        for (const auto& [row, e] : lines) if (bar(e)) {
            bool one = true;
            for (int k = 1; k < Layer::kPattern && one; ++k) one = layer.pens[row + size_t(side ? e - k : e + k)] == layer.pens[row + size_t(e)];
            flat += one;
        }
        if (flat * 4 < most * 3) return;
        layer.Draw(mk5wide::Kind::continued, side ? kLast + 1 : 0, side ? W : kFirst);
        for (const auto& [row, e] : lines) if (bar(e))
            for (int L = side ? e + 1 : e - 1; L >= 0 && L < W; L += side ? 1 : -1) {
                const size_t to = row + size_t(L);
                layer.pens[to] = layer.pens[row + size_t(e)]; layer.fixed[to] = 0;
                if (!layer.blood.empty()) layer.blood[to] = 0;
                layer.Stamp(to);
            }
    }
    void Place(const Draw& d, mk5draw::Class cls = mk5draw::Class::none) { if (shadow_post) pending.push_back(d); else DrawWide(d, cls); }   // pending: no class kept
    void Flush() {
        for (size_t k = 0; k < pending.size();) {   // list by list: a list of a fight that is only bars has them go on (Bars)
            const uint32_t before = layer.serial;
            const int list = pending[k].layer;
            bool bars = layer.fight && list >= 0;
            std::vector<size_t> rows;
            for (; k < pending.size() && pending[k].layer == list; ++k) {
                const Draw& d = pending[k];
                DrawWide(d);
                if (!bars) continue;
                const auto [lo, hi] = mk5wide::Span(d.entry[4], d.entry[6], d.entry[10], (d.entry[1] & 0x10) != 0);
                bars = !d.stains && !d.fixed && lo + mk5wide::kExtra <= mk5wide::kWideMargin && hi + mk5wide::kExtra >= mk5wide::kWideMargin + mk5wide::kVisible;
                const auto [first, last] = mk5wide::Rows(LayerRegisters(d.entry));
                for (int y = std::max(first, 0); y < std::min(last, 512); ++y) rows.push_back(size_t(y));
            }
            if (bars) for (int side = 0; side < 2; ++side) Bars(side, before, rows);
        }
        pending.clear(); shadow_post = false;
    }
    void DrawWide(const Draw& d, mk5draw::Class cls = mk5draw::Class::none) {
        if (d.stains) { Stains(uint32_t(d.entry[0]) | uint32_t(d.entry[1]) << 16); return; }
        const auto r = LayerRegisters(d.entry);
        const auto [lo, hi] = mk5wide::Span(d.entry[4], d.entry[6], d.entry[10], (d.entry[1] & 0x10) != 0);
        layer.Draw(mk5wide::Kind::shadow, lo + mk5wide::kExtra, hi + mk5wide::kExtra, d.layer);
        if (layer.book.On()) {   // the draw record: the registers it is rendered with, in layer columns
            const unsigned slot = (r[Dma::PALETTE] >> 8) & 0x7f;
            uint32_t source = 0;
            Dma::Source(r[Dma::COMMAND], r[Dma::OFFSETLO], r[Dma::OFFSETHI], source);
            auto e = Record(r, source, layer.booked[slot] ? layer.booked_pointer[slot] : RomPalette(slot),
                            Layer::ActorDraw(r[Dma::COMMAND]) ? mk5draw::Class::shadow : d.fixed ? mk5draw::Class::fixed : cls, d.fixed);
            e.layer = true; e.booked = layer.booked[slot]; e.piece = d.piece; e.floor = d.line;
            layer.Author(layer.book.Add(e));
        }
        if (layer.debug) {
            const auto [first, last] = mk5wide::Rows(r);
            layer.placed.push_back({int16_t(lo + mk5wide::kExtra), int16_t(hi + mk5wide::kExtra), uint16_t(first), uint16_t(std::max(last - first, 0)),
                                    uint32_t(d.entry[2] | uint32_t(d.entry[3]) << 16), d.entry[1], d.fixed, d.layer});
        }
        // mk5wide::Layer::Write through plain pointers (the blitter's stores cannot move the layer).
        uint16_t* const pens = layer.pens.data();
        uint8_t* const marks = layer.fixed.data();
        uint16_t* const stains = layer.blood.empty() ? nullptr : layer.blood.data();
        const size_t size = layer.pens.size();
        const uint16_t booked = layer.booked[(r[Dma::PALETTE] >> 8) & 0x7f] ? Layer::kBooked : 0;
        const uint8_t mark = uint8_t((d.fixed ? Layer::kFixed : 0) | (Layer::ActorDraw(r[Dma::COMMAND]) ? Layer::kActor : 0) | (d.fresh ? kFresh : 0));
        Render(r, mk5wide::kLayerWidth, d.layer < 0, [&](size_t i, uint16_t pen) {
            if (i >= size) return;
            pens[i] = uint16_t(pen | booked); marks[i] = mark;
            if (stains) stains[i] = 0;
            layer.Stamp(i);
        });
    }
    // The floor stains over the wide window, at the shadow's world camera (y<<16|x): the stains' own state (the pens
    // they first cover) stays the arcade's (FloorBlood::Draw).
    void Stains(uint32_t camera) {
        if (!blood || layer.blood.empty()) return;
        const uint32_t page = Long(wide::kPageOrigin);
        const int page_x = uint16_t(page), page_y = int(page >> 16);
        if (page_y != 0 && page_y != 256) return;
        std::fill_n(layer.blood.begin() + ptrdiff_t(page_y) * mk5wide::kLayerWidth, size_t(256) * mk5wide::kLayerWidth, uint16_t(0));
        const bool record = layer.book.On(); blood->record = record;   // F4: the stains' pictures, tags and place among the draws
        if (record) { blood->order = layer.book.order; layer.blood_tag.resize(layer.blood.size());
            std::fill_n(layer.blood_tag.begin() + ptrdiff_t(page_y) * mk5wide::kLayerWidth, size_t(256) * mk5wide::kLayerWidth, 0u); }
        if (!Word(FloorBlood::kArenaShown)) return;
        const int camera_x = int16_t(camera), camera_y = int16_t(camera >> 16);
        for (const auto& [pose, stain] : blood->stains) {
            const auto [origin_x, origin_y, flip] = pose;
            const uint32_t picture = record ? blood->Tag(stain.colors, flip) : 0u;
            if (picture) { const auto& s = blood->pictures[(picture >> 16) - 1]; if (layer.Wants(s.key)) layer.contexts.push_back(mk5draw::StainContext(s)); }
            for (int dy = 0; dy < FloorBlood::kHeight; ++dy) {
                const int y = origin_y - camera_y + dy;
                if (y < 0 || y >= 254) continue;
                for (int dx = 0; dx < FloorBlood::kWidth; ++dx) {
                    const int column = page_x + origin_x - camera_x + dx + mk5wide::kExtra;
                    const size_t k = size_t(dy) * FloorBlood::kWidth + size_t(flip ? FloorBlood::kWidth - 1 - dx : dx);
                    if (!blood->shape[k] || column < 0 || column >= mk5wide::kLayerWidth) continue;
                    layer.blood[size_t(page_y + y) * mk5wide::kLayerWidth + size_t(column)] = uint16_t(stain.colors[blood->shape[k]] | 0x8000);
                    if (picture) layer.blood_tag[size_t(page_y + y) * mk5wide::kLayerWidth + size_t(column)] = picture | uint32_t(dy * FloorBlood::kWidth + dx);
                }
            }
        }
    }
};

} // namespace mk3
