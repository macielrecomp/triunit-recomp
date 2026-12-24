#pragma once
// The draw record (Remastered, plan 2026-11-30 "8x em tudo", F1): every DMA draw that reaches the picture, kept as the
// art it shows (its key) and where the board put it, and per pixel of the wide layer and of VRAM its last writer, so
// the presenter can tell which art each shown pixel is. Read-only: it never changes VRAM, the layer, timing or the
// game, and it is no part of a save state (a load forgets the writers: their pixels show as unknown until drawn again).
// On with TRIUNIT_DRAW_RECORD set when the wide layer is enabled (mk5_wide.hpp), off by default.
// The three boards' DMA (MK1, MK2, MK3) is MAME's dma_draw: Decode reads a draw's art from its key alone and Place puts
// it where the record says, so a frame rebuilt from the record proves the record whole.
#include <type_traits>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace mk5draw {
// A pixel's last writer: these, or kFirst + a record (Book) / a Frame's draw index.
enum Writer : uint32_t { kUnknown = 0, kClear = 1, kCpu = 2, kGenerated = 3, kHidden = 4, kFirst = 5 };
inline constexpr const char* kWriterNames[] = {"unknown", "clear", "cpu", "generated", "hidden", "draw"};
// The draw's class, from what each game's product already tells (no new ROM fact).
enum class Class : uint8_t { none, scenery, fighter, shadow, fixed, fill };

// The art: graphics bit offset (folded), size, and the command bits that change the pixels (bpp, the per-row skip
// compression and its shifts, the zero/nonzero ops); palette: the ROM pointer of the palette its slot holds (0: none
// known, the draw has no key). The constant colour, flips, clip and skips are not the art's.
struct Art {
    uint32_t source = 0, palette = 0;
    uint16_t width = 0, height = 0, command = 0;
    static constexpr uint16_t kBits = 0x7f8f;
    bool operator==(const Art& o) const { return source == o.source && palette == o.palette && width == o.width && height == o.height && command == o.command; }
};
// A floor line (F2): the floor is one picture read a line at a time; the line shows row `row` of that picture (graphics
// bit `base`, `height` rows of `width` pixels) from its column `column` on at the draw's x. Not part of the art's key.
// smooth: at 8x its rows take a shift that goes from line to line (choice Bc, MK3), not the line's own held (A, MK2).
struct FloorLine { uint32_t base = 0; int16_t row = -1, column = 0; uint16_t width = 0, height = 0; bool smooth = false; };
struct Draw {
    Art art;
    uint16_t command = 0;                       // the whole command (flips 0x30, start/end skip encoding 0x40)
    uint16_t x = 0, y = 0;                      // x 10 bits, y 9 bits, in the target's columns and rows
    uint16_t left = 0, right = 0, top = 0, bottom = 0, lrskip = 0, xstep = 0x100, ystep = 0x100;
    uint16_t pal = 0, colour = 0;               // pal: slot << 8; colour: pal | the constant colour
    bool booked = false;                        // the layer's pen carries mk5wide::Layer::kBooked (ROM colours)
    bool layer = false;                         // target: the wide layer (stride kLayerWidth), else VRAM (stride 512)
    int16_t dx = 0;                             // VRAM target: layer column = VRAM column + dx
    Class cls = Class::none;
    bool fixed = false;                         // screen-fixed (the HUD's)
    uint32_t frame = 0;                         // the build it belongs to (Book::frame)
    uint64_t order = 0;                         // the board's order of the draws
    uint64_t piece = 0;                         // a scenery block's cache key (PieceKey), 0: none
    FloorLine floor;                            // a floor line's place in its picture (row -1: not a floor line)
    uint64_t phase = 0;                         // the cycle phase (SlotCycle) its piece's picture was made in, 0: the ROM palette's
    bool cycled = false;                        // a Frame's: it shows an entry its slot's cycle moved (Frame::Mark)
};
// A scenery block's cache key (F2): its list, its art key and flips, where it stands in its list's world (the row folded
// to a page, the x plus the list's camera). Its 8x picture is made with the neighbours' border it has there (Context).
inline uint64_t PieceKey(int list, const Art& a, uint16_t command, unsigned row, int world_x) {
    uint64_t h = 14695981039346656037ull;
    for (const uint64_t v : {uint64_t(uint32_t(list)), uint64_t(a.source), uint64_t(a.palette), uint64_t(a.width) << 16 | a.height,
                             uint64_t(a.command), uint64_t(command & 0x30), uint64_t(row & 0xff), uint64_t(uint32_t(world_x))})
        for (unsigned s = 0; s < 64; s += 8) h = (h ^ ((v >> s) & 255)) * 1099511628211ull;
    return h ? h : 1;
}
// A block as its 8x picture is made from it: its art's whole box (ArtCorner, width x height) with kBorder more on every
// side, in the key's colours (the ROM palette), 0xAARRGGBB with alpha 255 on the block's own pixels, 128 on its list's
// other pixels, 0 empty.
inline constexpr unsigned kBorder = 8;
// The art's box's top left column and row for a draw at x, y (flips 0x10, 0x20 in the command): what the block's piece
// is placed by. x, y as the record holds them (10 and 9 bits); the column is signed, the row taken modulo 512. A start
// skip (command 0x40, lrskip's low byte) puts the skipped column, not the first, at x (Place: the column it starts from
// moves, the screen column does not).
inline int StartSkip(uint16_t command, uint16_t lrskip) { return command & 0x40 ? lrskip & 0xff : 0; }
inline std::pair<int, int> ArtCorner(uint16_t command, unsigned x, unsigned y, const Art& a, uint16_t lrskip = 0) {
    int c = int(x & 0x3ff); if (c >= 768) c -= 1024;
    const int skip = StartSkip(command, lrskip);
    return {command & 0x10 ? c + skip - int(a.width) + 1 : c - skip, int(command & 0x20 ? (y - a.height + 1) & 0x1ff : y & 0x1ff)};
}
// The floor's 8x pictures (F2): kFloorTile of its picture's columns each (a 1200-pixel floor is 9600 at 8x, wider than
// the atlas); a tile's key names the picture (its first row's bit, palette, size, bits per pixel) and the tile.
inline constexpr unsigned kFloorTile = 300;
inline uint64_t FloorTileKey(const Draw& d, unsigned tile) {
    return PieceKey(0x50000000 | int(tile), Art{d.floor.base, d.art.palette, d.floor.width, d.floor.height, d.art.command}, 0, 0, 0);
}
// A floor line's pixel at layer column x: the picture's row and column it shows (the board reads the picture as one
// strip: past a row's end is the next row's start).
inline std::pair<int, int> FloorCell(const Draw& d, int x) {
    const int64_t w = d.floor.width, at = int64_t(d.floor.row) * w + d.floor.column + (x - int(d.x & 0x3ff));
    const int64_t row = at >= 0 ? at / w : -1 - (-at - 1) / w;
    return {int(row), int(at - row * w)};
}
// F4: a floor stain's picture (the presenter's, not a draw): its cache key, its box and its colours at 1x as shown
// (flipped), 0xAARRGGBB with alpha 255 on its own pixels, 0 elsewhere.
struct Stain { uint64_t key = 0; uint16_t width = 0, height = 0; std::vector<uint32_t> argb; };
struct Context { uint64_t key = 0; uint16_t width = 0, height = 0; std::vector<uint32_t> argb; int list = -1; Art art; int world = 0, row = 0; };   // art, world, row: its key's (diagnostics)
// F4: a stain picture from its colours as shown (w x h, 0: none): its key is its content (two stains that look the same
// share one 8x picture), and its context for the 8x tool is the picture alone with kBorder empty pixels around.
inline Stain MakeStain(std::vector<uint32_t> argb, uint16_t width, uint16_t height) {
    uint64_t h = 14695981039346656037ull;
    for (const uint64_t v : {uint64_t(0x5354414eu), uint64_t(width) << 16 | height}) for (unsigned s = 0; s < 64; s += 8) h = (h ^ ((v >> s) & 255)) * 1099511628211ull;
    for (const uint32_t p : argb) for (unsigned s = 0; s < 32; s += 8) h = (h ^ ((p >> s) & 255)) * 1099511628211ull;
    return Stain{h ? h : 1, width, height, std::move(argb)};
}
inline Context StainContext(const Stain& s) {
    Context c; c.key = s.key; c.width = uint16_t(s.width + 2 * 8); c.height = uint16_t(s.height + 2 * 8); c.argb.assign(size_t(c.width) * c.height, 0u);
    for (unsigned y = 0; y < s.height; ++y) for (unsigned x = 0; x < s.width; ++x) c.argb[size_t(y + 8) * c.width + x + 8] = s.argb[size_t(y) * s.width + x];
    c.world = -3; return c;
}
// The graphics a draw reads: bits LSB first, two bytes at a time as the boards' EXTRACTGEN.
inline unsigned Bits(const std::vector<uint8_t>& gfx, uint64_t bit, unsigned mask) {
    const size_t at = size_t(bit >> 3);
    if (at + 1 >= gfx.size()) return 0;
    return ((unsigned(gfx[at]) | unsigned(gfx[at + 1]) << 8) >> (bit & 7)) & mask;
}
// The art decoded: width x height pixel values, kAbsent where a compressed row stores none.
struct Piece { uint16_t width = 0, height = 0; std::vector<uint16_t> pixels; };
inline constexpr uint16_t kAbsent = 0xffff;
inline Piece Decode(const Art& a, const std::vector<uint8_t>& gfx) {
    Piece p{a.width, a.height, std::vector<uint16_t>(size_t(a.width) * a.height, kAbsent)};
    const unsigned bpp = (a.command >> 12) & 7 ? (a.command >> 12) & 7 : 8, mask = (1u << bpp) - 1;
    const bool skip = a.command & 0x80, fill = (a.command & 15) == 12;
    uint64_t bit = a.source;
    for (unsigned y = 0; y < a.height; ++y) {
        unsigned pre = 0, end = a.width;
        if (skip) {
            const unsigned packed = Bits(gfx, bit, 0xff); bit += 8;
            pre = (packed & 15) << ((a.command >> 8) & 3); const unsigned post = (packed >> 4) << ((a.command >> 10) & 3);
            end = a.width > pre + post ? a.width - post : pre;
        }
        for (unsigned x = pre; x < end; ++x, bit += bpp) p.pixels[size_t(y) * a.width + x] = fill ? 0 : uint16_t(Bits(gfx, bit, mask));
    }
    return p;
}
// The board's placement of a decoded piece (MAME dma_draw): put(index, pen) for each word it stores, index = row * stride
// + column as the board computes it. False for a scaled draw of compressed art (the board reads its skipped rows' headers
// otherwise: not placed from the piece).
template <class Put> bool Place(const Draw& d, const Piece& p, size_t stride, Put&& put) {
    enum Op : uint8_t { kSkip, kCopy, kColour };
    static constexpr Op zero_op[16] = {kSkip, kCopy, kSkip, kCopy, kColour, kColour, kColour, kColour, kSkip, kCopy, kSkip, kCopy, kColour, kColour, kColour, kColour};
    static constexpr Op nonzero_op[16] = {kSkip, kSkip, kCopy, kCopy, kSkip, kSkip, kCopy, kCopy, kColour, kColour, kColour, kColour, kColour, kColour, kColour, kColour};
    const uint16_t c = d.command;
    const bool scale = d.xstep != 0x100 || d.ystep != 0x100;
    if ((c & 15) == 0) return true;
    if (scale && (c & 0x80)) return false;
    const Op zero = zero_op[c & 15], nonzero = nonzero_op[c & 15];
    const int xstep = scale ? d.xstep : 0x100, ystep = d.ystep, width_px = p.width, height = p.height << 8;
    const int startskip = c & 0x40 ? (d.lrskip & 0xff) << 8 : 0, endskip = c & 0x40 ? d.lrskip >> 8 : d.lrskip;
    int sy = d.y & 0x1ff;
    for (int iy = 0; iy < height; iy += scale ? ystep : 0x100, sy = (c & 0x20 ? sy - 1 : sy + 1) & 0x1ff) {
        const uint16_t* row = p.pixels.data() + size_t(iy >> 8) * p.width;
        int ix = 0;
        while (ix < width_px << 8 && row[ix >> 8] == kAbsent) ix += 0x100;   // the row's pre-skip (unscaled only)
        int sx = (c & 0x10 ? d.x - (ix >> 8) : d.x + (ix >> 8)) & 0x3ff, end = width_px << 8;
        while (end > ix && row[(end >> 8) - 1] == kAbsent) end -= 0x100;
        if (sy < d.top || sy > d.bottom) continue;
        if (ix < startskip) ix += ((startskip - ix) / xstep) * xstep;
        end = std::min(end, (width_px - endskip) << 8);
        for (; ix < end; ix += xstep, sx = (c & 0x10 ? sx - 1 : sx + 1) & 0x3ff) {
            if (sx < d.left || sx > d.right) continue;
            const uint16_t v = row[ix >> 8];
            const Op op = v ? nonzero : zero;
            if (op == kColour) put(size_t(sy) * stride + size_t(sx), d.colour);
            else if (op == kCopy) put(size_t(sy) * stride + size_t(sx), uint16_t(d.pal | v));
        }
    }
    return true;
}

// The records and the writers: ids kFirst + slot; a slot no pixel names any more is reused (Sweep).
struct Book {
    std::vector<Draw> slots;
    // Per slot, beside it: its draw's order and whether it is a shadow (the per-pixel tests read these, not the Draw).
    std::vector<uint64_t> orders;
    std::vector<uint8_t> shadows;
    std::vector<uint32_t> free;
    std::vector<uint16_t> layer, vram;   // writers per layer pixel and per VRAM word: 16 bits each (kSlots records at most)
    // Under a shadow (a Class::shadow draw, the floor's dark copy of a fighter): the writer before it, per pixel. Kept and
    // read only where the writer is a shadow (Sampler::Pixel): any other writer leaves what was there.
    std::vector<uint16_t> layer_under, vram_under;
    uint32_t frame = 0;uint64_t order = 0;size_t live = 0;
    std::unordered_map<uint64_t, uint64_t> phases;   // a piece key minted for a cycle's phase: that phase (Add gives it to the draw)
    // The sampler's, not the record's: while a frame is sampled (logging), the draw each reused slot held (Frame::Resolve).
    mutable std::vector<std::pair<uint32_t, Draw>> replaced; mutable bool logging = false;
    bool On() const { return !vram.empty(); }
    // A copy whose big lists go through copy(to, from, bytes): run-ahead makes one every frame.
    template <class Copy> void CopyTo(Book& to, Copy&& copy) const {
        static_assert(std::is_trivially_copyable_v<Draw>);
        const auto list = [&](const auto& from, auto& into) { into.resize(from.size()); if (!from.empty()) copy(into.data(), from.data(), from.size() * sizeof from[0]); };
        list(slots, to.slots); list(orders, to.orders); list(shadows, to.shadows); list(free, to.free);
        list(layer, to.layer); list(vram, to.vram); list(layer_under, to.layer_under); list(vram_under, to.vram_under);
        to.frame = frame; to.order = order; to.live = live; to.phases = phases; to.replaced = replaced; to.logging = logging; to.swept = swept;
    }
    void Enable(size_t layer_size, size_t vram_size) {
        *this = Book{}; layer.assign(layer_size, kUnknown); vram.assign(vram_size, kUnknown);
        layer_under.assign(layer_size, kUnknown); vram_under.assign(vram_size, kUnknown);
    }
    void Forget() {
        if (!On()) return;
        slots.clear(); orders.clear(); shadows.clear(); free.clear(); live = 0;
        for (auto* w : {&layer, &vram, &layer_under, &vram_under}) std::fill(w->begin(), w->end(), kUnknown);
    }
    const Draw& At(uint32_t id) const { return slots[id - kFirst]; }
    bool Shadow(uint32_t id) const { return id >= kFirst && shadows[id - kFirst]; }
    // id writes pixel i of the layer (vram: of VRAM): a shadow keeps the writer it covers, unless that is a shadow too.
    void Write(bool on_vram, size_t i, uint32_t id) {
        auto& w = on_vram ? vram : layer;
        if (Shadow(id) && !Shadow(w[i])) (on_vram ? vram_under : layer_under)[i] = w[i];
        w[i] = uint16_t(id);
    }
    uint32_t Add(Draw d) {
        d.frame = frame; d.order = ++order;
        if (d.piece && !phases.empty()) { const auto it = phases.find(d.piece); d.phase = it == phases.end() ? 0 : it->second; }
        if (free.empty() && (slots.size() >= 2 * live + 4096 || (slots.size() >= kSlots && order >= swept + 4096))) Sweep();
        if (free.empty() && slots.size() >= kSlots) return kUnknown;   // every record still names a pixel: this draw's show as unknown (4x)
        const uint8_t shadow = d.cls == Class::shadow;
        if (free.empty()) { slots.push_back(d); orders.push_back(d.order); shadows.push_back(shadow); return uint32_t(kFirst + slots.size() - 1); }
        const uint32_t id = free.back(); free.pop_back(); if (logging) replaced.emplace_back(id, slots[id - kFirst]); slots[id - kFirst] = d; orders[id - kFirst] = d.order; shadows[id - kFirst] = shadow; return id;
    }
    // Records no pixel names are freed, but not the last kFresh added: a draw adds its records before its pixels name them.
    static constexpr uint64_t kFresh = 16;
    static constexpr size_t kSlots = 0x10000 - kFirst;   // the ids a pixel's 16 bits hold
    uint64_t swept = 0;                                  // the order at the last Sweep (a full book is not swept at every draw)
    void Sweep() {
        std::vector<uint8_t> used(slots.size());
        swept = order;
        const auto name = [&](const std::vector<uint16_t>& w, const std::vector<uint16_t>& u) {
            for (size_t i = 0; i < w.size(); ++i) {
                if (w[i] < kFirst) continue;
                used[w[i] - kFirst] = 1;
                if (shadows[w[i] - kFirst] && u[i] >= kFirst) used[u[i] - kFirst] = 1;
            }
        };
        name(layer, layer_under); name(vram, vram_under);
        for (size_t k = 0; k < slots.size(); ++k) used[k] |= orders[k] + kFresh > order;
        free.clear();
        for (size_t k = slots.size(); k--;) if (!used[k]) free.push_back(uint32_t(kFirst + k));
        live = slots.size() - free.size();
    }
};

// The game's fade of one palette slot, of 256: its colours' light in the palette RAM against the ROM palette it holds
// (count colours; rom(k), ram(k) RGB555). kNoFade when the ROM palette has no light to compare.
inline constexpr uint16_t kNoFade = 0xffff;
template <class Rom, class Ram> uint16_t SlotFade(unsigned count, Rom&& rom, Ram&& ram) {
    const auto light = [](unsigned c) { return (c >> 10 & 31) + (c >> 5 & 31) + (c & 31); };
    unsigned was = 0, now = 0;
    for (unsigned k = 0; k < count; ++k) { was += light(rom(k)); now += light(ram(k)); }
    return was ? uint16_t(std::min(256u, now * 256 / was)) : kNoFade;
}
// F6 (the user's choice A, "fade depois"): the slot's colours in the palette RAM as the ROM palette it holds times d / 256.
// 256 when they are that palette exactly; d (0..255) when every channel of every colour is the ROM's times d / 256 within
// one 5-bit step (the game truncates, the 8x picture does not), d the least-squares fit inside that range; kNoFade when
// no d holds (a cycle, a colour the game put there) or the slot holds no colours. exact_only: kNoFade at the first colour
// that differs (the game's own exactness checks, per block and build).
template <class Rom, class Ram> uint16_t SlotShade(unsigned count, Rom&& rom, Ram&& ram, bool exact_only = false) {
    bool same = count != 0;
    for (unsigned k = 0; k < count && same; ++k) same = rom(k) == ram(k);
    if (same || !count || exact_only) return same ? 256 : kNoFade;
    int64_t lo = 0, hi = 255, rm = 0, rr = 0;
    for (unsigned k = 0; k < count; ++k) {
        const unsigned a = rom(k), b = ram(k);
        for (const unsigned shift : {10u, 5u, 0u}) {
            const int64_t r = a >> shift & 31, m = b >> shift & 31;
            if (!r) { if (m > 1) return kNoFade; continue; }
            lo = std::max(lo, ((m - 1) * 256 + r - 1) / r); hi = std::min(hi, (m + 1) * 256 / r);   // |m - r d / 256| <= 1
            rm += r * m; rr += r * r;
        }
        if (lo > hi) return kNoFade;
    }
    return uint16_t(rr ? std::clamp((256 * rm + rr / 2) / rr, lo, hi) : 0);
}
// A palette cycle (the user's choice, 03/12: one 8x picture per phase): the slot's colours in the palette RAM are the ROM
// palette's own colours, some moved to other entries. Its phase: a hash of the slot's RAM colours (never 0 or 1), and in
// differs the entries whose colour is not the ROM's; 0 when no colour moved or a colour is not one of the ROM palette's.
template <class Rom, class Ram> uint64_t SlotCycle(unsigned count, Rom&& rom, Ram&& ram, std::array<uint64_t, 4>& differs) {
    differs = {};
    std::vector<unsigned> colours(count);
    for (unsigned k = 0; k < count; ++k) colours[k] = rom(k);
    std::sort(colours.begin(), colours.end());
    uint64_t h = 14695981039346656037ull; bool moved = false;
    for (unsigned k = 0; k < count; ++k) {
        const unsigned a = rom(k), b = ram(k);
        h = (h ^ b) * 1099511628211ull;
        if (a == b) continue;
        if (!std::binary_search(colours.begin(), colours.end(), b)) return 0;
        differs[k >> 6] |= 1ull << (k & 63); moved = true;
    }
    return !moved ? 0 : h < 2 ? h + 2 : h;
}
// A block's key in a cycle's phase: its key from the ROM palette (base) mixed with the phase, one to one (the window turns
// a draw keyed in the phase of its build into the key of the phase shown: Frame::Piece).
inline constexpr uint64_t kPhaseMix = 0x9e3779b97f4a7c15ull, kKeyPrime = 1099511628211ull;
inline constexpr uint64_t kKeyInverse = [] { uint64_t v = kKeyPrime; for (int k = 0; k < 6; ++k) v *= 2 - kKeyPrime * v; return v; }();
inline uint64_t PhaseKey(uint64_t base, uint64_t phase) { return (base ^ phase * kPhaseMix) * kKeyPrime; }
inline uint64_t PhaseBase(uint64_t key, uint64_t phase) { return (key * kKeyInverse) ^ phase * kPhaseMix; }

// A shown frame's record, made by the scanout with the picture: per shown pixel its writer (Writer, or kFirst + index
// into draws) and its pen as the layer held it; per shown line its layer row; per palette slot the fade (SlotFade, or
// kNoFade). serial: 0 when the frame has no record (off, or a frame begun before a load).
struct Frame {
    uint64_t serial = 0;
    std::vector<Draw> draws;
    std::vector<uint32_t> writer, under;   // under: where the writer is a shadow, the writer it covers (as writer)
    std::vector<uint16_t> pen, row;
    std::array<uint16_t, 128> fade{};
    // Per palette slot: the ROM palette it holds when its colours in the palette RAM are that palette's exactly, else 0 (a
    // draw's key colours are shown only where this is its art's palette: a slot can hold another palette by scanout).
    std::array<uint32_t, 128> exact{};
    // F6: per slot, the ROM palette it holds faded (SlotShade below 256), else 0; shade: SlotShade.
    std::array<uint32_t, 128> faded{};
    std::array<uint16_t, 128> shade{};
    // Per slot holding a ROM palette in a cycle (SlotCycle): that palette (cycled), the phase (cycle) and the entries moved.
    std::array<uint32_t, 128> cycled{};
    std::array<uint64_t, 128> cycle{};
    std::array<std::array<uint64_t, 4>, 128> differs{};
    // Fills exact, faded and shade from each slot's ROM palette (pointer(slot), 0: none) and its SlotShade (of(slot)); a slot
    // neither, its cycle (cyc(slot, differs): SlotCycle, 0 none).
    template <class Pointer, class Of, class Cycle> void Shades(Pointer&& pointer, Of&& of, Cycle&& cyc) {
        for (unsigned s = 0; s < 128; ++s) {
            const uint16_t d = of(s); const uint32_t p = d == kNoFade ? 0 : pointer(s);
            exact[s] = d == 256 ? p : 0; faded[s] = d < 256 ? p : 0; shade[s] = d;
            cycle[s] = d == kNoFade ? cyc(s, differs[s]) : 0; cycled[s] = cycle[s] ? pointer(s) : 0;
            if (!cycle[s]) differs[s] = {};
        }
    }
    // The factor of 256 a draw's picture takes: 256 where its slot holds its art's ROM palette, the slot's shade where it
    // holds that palette faded; in a cycle, 256 where its key has a phase (Piece: the phase shown), or it is the ROM
    // palette's and the draw shows no entry the cycle moved (Mark); kNoFade elsewhere (no key, another palette).
    uint16_t Shade(const Draw& d) const {
        const unsigned s = (d.pal >> 8) & 0x7f;
        if (!d.art.palette) return kNoFade;
        if (exact[s] == d.art.palette) return 256;
        if (faded[s] == d.art.palette) return shade[s];
        if (cycled[s] == d.art.palette && (d.phase || !d.cycled)) return 256;
        return kNoFade;
    }
    // The key of the picture a draw shows: its own, or, keyed in a cycle's phase while its slot shows another, that phase's
    // (the palette moves between the build and the frame shown).
    uint64_t Piece(const Draw& d) const {
        const unsigned s = (d.pal >> 8) & 0x7f;
        if (!d.phase || !d.piece || cycled[s] != d.art.palette || !cycle[s] || cycle[s] == d.phase) return d.piece;
        return PhaseKey(PhaseBase(d.piece, d.phase), cycle[s]);
    }
    // Each draw's `cycled`: a pixel it shows is an entry its slot's cycle moved.
    void Mark() {
        for (auto& d : draws) d.cycled = false;
        if (std::none_of(cycle.begin(), cycle.end(), [](uint64_t c) { return c != 0; })) return;
        for (size_t i = 0; i < writer.size() && i < pen.size(); ++i) {
            if (writer[i] < kFirst) continue;
            auto& d = draws[writer[i] - kFirst]; const unsigned s = (d.pal >> 8) & 0x7f, k = pen[i] & 0xff;
            if (cycle[s] && differs[s][k >> 6] >> (k & 63) & 1) d.cycled = true;
        }
    }
    std::array<uint64_t, 6> count{};   // the frame's pixels per writer (kWriterNames; hidden: masked, not shown)
    std::vector<Context> contexts;     // blocks first seen since the frame before (Book::contexts)
    bool fight = false;                // the build it shows is a fight's (the HUD at 8x: mk5_hud_8x.hpp)
    // F4, the floor stains: per pixel that shows one, (its picture in stains + 1) << 16 | its offset in that picture's box
    // (empty: no stain); stain_order: the last draw's order before the stains were laid; stain_shade: the factor of 256 a
    // fade dims them by (mk5blood::Shade's now / then, 256: none).
    std::vector<uint32_t> stain;
    std::vector<Stain> stains;
    uint64_t stain_order = 0;
    uint16_t stain_shade = 256;
    // As the scanout leaves it (raw; plan 2026-12-04, F5): writer and under hold the book's ids, hidden pixels kHidden, and
    // the draws are not named yet. book: the book's slots when the frame ended; replaced: the draws its reused slots held
    // before, oldest first; line_order: the book's order when each line was sampled (a slot held then its newest draw not
    // after it); sampled: the lines that were; generated: pixels that end as kGenerated (after their draws are named, as
    // the scanout always did). Resolve makes it the frame described above, on the thread that reads it.
    bool raw = false;
    std::vector<Draw> book;
    std::vector<std::pair<uint32_t, Draw>> replaced;
    std::vector<uint64_t> line_order;
    std::vector<uint8_t> sampled;
    std::vector<uint32_t> generated;
    void Resolve() {
        if (!raw) return;
        raw = false; draws.clear();
        const size_t lines = row.size(), width = lines ? writer.size() / lines : 0;
        std::vector<uint32_t> index(book.size(), 0u);        // per book slot: its copy among the draws + 1 (0: none yet)
        std::vector<uint64_t> index_order(book.size(), 0);   // the order of the draw copied there (a slot reused in the frame)
        for (size_t y = 0, i = 0; y < lines; ++y) {
            if (!sampled[y]) {
                std::fill_n(writer.begin() + i, width, uint32_t(kHidden)); std::fill_n(under.begin() + i, width, uint32_t(kUnknown)); std::fill_n(pen.begin() + i, width, uint16_t(0));
                i += width; continue;
            }
            const uint64_t then = line_order[y];
            uint32_t last_id = 0, last = 0;   // a line's pixels mostly share one writer
            const auto copy = [&](uint32_t id) {
                if (id < kFirst) return id;
                if (id == last_id) return last;
                const size_t slot = id - kFirst; const Draw* d = &book[slot];
                if (d->order > then) for (auto r = replaced.rbegin(); r != replaced.rend(); ++r) if (r->first == id && r->second.order <= then) { d = &r->second; break; }   // the slot was reused after this line
                uint32_t& at = index[slot];
                if (at && index_order[slot] != d->order) at = 0;
                if (!at) { draws.push_back(*d); at = uint32_t(draws.size()); index_order[slot] = d->order; }
                last_id = id; last = kFirst + at - 1;
                return last;
            };
            for (size_t x = 0; x < width; ++x, ++i) {
                const uint32_t below = under[i]; under[i] = kUnknown;
                if (writer[i] < kFirst) continue;
                writer[i] = copy(writer[i]);
                if (draws[writer[i] - kFirst].cls == Class::shadow) under[i] = copy(below);
            }
        }
        for (const uint32_t i : generated) writer[i] = kGenerated;
        Mark();
        count = {};
        for (const uint32_t w : writer) ++count[std::min<uint32_t>(w, kFirst)];
        book.clear(); replaced.clear(); generated.clear();
    }
};
// The scanout's side of a Frame being sampled: a line at a time, the book's ids as they are (Frame::raw). Naming the
// draws, Mark and the counts wait for Frame::Resolve, on the thread that reads the frame, not the game's.
struct Sampler {
    Frame work;
    bool valid = false;
    uint32_t last = kUnknown; bool last_shadow = false;   // the line's last writer and whether it is a shadow (neighbours share one)
    void Begin(const Book& b, size_t pixels, unsigned lines) {
        b.logging = true; b.replaced.clear();
        work.raw = true; work.draws.clear(); work.generated.clear();
        work.stain.clear(); work.stains.clear(); work.stain_order = 0; work.stain_shade = 256;
        work.writer.resize(pixels); work.under.resize(pixels); work.pen.resize(pixels);   // a sampled line writes all of its own; Resolve fills the others
        work.row.assign(lines, 0); work.line_order.assign(lines, 0); work.sampled.assign(lines, 0);
        valid = true;
    }
    // A line begins: its layer row. Its pixels all follow (Pixel), before the game draws again.
    void Row(const Book& b, size_t y, uint16_t row) { work.row[y] = row; work.line_order[y] = b.order; work.sampled[y] = 1; last = kUnknown; last_shadow = false; }
    // One pixel of the frame, the layer's pixel `at`: its writer in the book (shown: not masked) and, under a shadow, the
    // writer it covers. Under any other writer `under` keeps what the buffer held: Resolve reads it only under a shadow.
    __attribute__((always_inline)) inline void Pixel(const Book& b, size_t dest, size_t at, uint16_t pen, bool shown) {
        const uint32_t id = b.layer[at];
        if (id != last) { last = id; last_shadow = b.Shadow(id); }
        work.pen[dest] = pen; work.writer[dest] = shown ? id : uint32_t(kHidden);
        if (last_shadow) work.under[dest] = b.layer_under[at];
    }
    // A pixel of a line the layer does not hold: no draw's.
    void Blank(size_t dest, bool shown) { work.pen[dest] = 0; work.writer[dest] = shown ? uint32_t(kUnknown) : uint32_t(kHidden); }
    // The pixel is the presenter's (a stain, a soft side), no draw's: kGenerated once its draw is named.
    void Generated(size_t dest) { work.generated.push_back(uint32_t(dest)); }
    // The frame is complete: it becomes `to` (a frame begun before a load is no record).
    void Complete(const Book& b, uint64_t serial, Frame& to, std::vector<Context>&& contexts = {}, bool fight = false) {
        // No record: begun before a load, or the book is not the one Begin saw (a load or Enable since: its ids name nothing).
        if (!valid || !b.logging) { b.logging = false; valid = false; to.serial = 0; return; }
        b.logging = false;
        work.contexts = std::move(contexts); work.fight = fight;
        work.book = b.slots; work.replaced.swap(b.replaced);
        work.serial = serial; std::swap(work, to); valid = false;
    }
};
}
