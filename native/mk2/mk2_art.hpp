#pragma once
#include "../include/mk5_art.hpp"
#include "../include/mk5_look23.hpp"
#include "mk2_art_lights.hpp"
#include <cstring>
#include <future>
// MK2 Remastered stage looks of 20/12/2026 (the user's sheets; docs/superpowers/plans/2026-12-20-mk1-mk2-direcao-de-arte.md,
// local): what a stage's sheet does by place, over the finished frame, as MK1's (mk5_art.hpp, whose rows, planes and
// helpers this reuses). Only where MK2_DARK_STAGES has the arena's bit; off, nothing here runs and the frame is the look
// before it. The sheets start from two pictures: the frame's own (the look before, the game's fades in it) and the arcade's
// colours of the same scenery, under a fighter too. A pixel's kind comes from its pen, by the ROM palette its slot holds
// (address-only facts of MK2 L3.1). The sheets' own constant colours follow the scenery's fade.
namespace mk2art {
using namespace mk5art;
using mk5look23::Bits;
using mk5look23::Span;
enum class Stage : uint8_t { none, deadpool, tomb, wasteland, tower, forest, armory, portal, kahn, pit2, lair, count };   // appended only: MK2_DARK_STAGES' bit is Stage - 1
constexpr uint32_t kAll = (1u << (unsigned(Stage::count) - 1)) - 1;
// A pixel's kind, a nibble. kStone: any scenery the table does not name.
enum Part : uint8_t { kOut, kClear, kStone, kFloor, kSource, kFar, kMetal, kChain, kDisc, kColumn, kFigure };
struct Fact { Stage stage; uint32_t palette; Part part; uint64_t indices = 0; };   // indices: a mask over 0..63 (0: every index)
inline constexpr Fact kFacts[] = {
    {Stage::deadpool, 0xffab68f0, kFloor}, {Stage::deadpool, 0xffb13120, kChain},
    {Stage::tomb, 0xffab7110, kSource}, {Stage::tomb, 0xffab6d00, kSource}, {Stage::tomb, 0xffab7520, kFar},
    {Stage::wasteland, 0xffaba3c0, kFar, Span(1, 28) | Bits({39})}, {Stage::wasteland, 0xffaba700, kFloor}, {Stage::wasteland, 0xffab9fb0, kFloor},
    {Stage::tower, 0xffafe9b0, kSource}, {Stage::tower, 0xffab9260, kMetal}, {Stage::tower, 0xffab95c0, kColumn}, {Stage::tower, 0xffafa4a0, kFigure},
    {Stage::forest, 0xffabb2d0, kSource}, {Stage::forest, 0xffabb650, kMetal}, {Stage::forest, 0xffabbce0, kFar}, {Stage::forest, 0xffabb8f0, kChain},   // the trunks by plane, far to near (kDepth); the bushes: kStone
    {Stage::forest, 0xffabc0e0, kDisc}, {Stage::forest, 0xffabc440, kDisc}, {Stage::forest, 0xffabd2d0, kColumn}, {Stage::forest, 0xffaf9bd0, kColumn},
    {Stage::armory, 0xffabdfa0, kFar}, {Stage::armory, 0xffaf9f30, kSource}, {Stage::armory, 0xffabf190, kSource},
    {Stage::portal, 0xffac1920, kSource}, {Stage::portal, 0xffab7110, kSource}, {Stage::portal, 0xffab7520, kSource}, {Stage::portal, 0xffac1d30, kSource}, {Stage::portal, 0xffac2960, kDisc},
    {Stage::kahn, 0xffac2df0, kFar}, {Stage::kahn, 0xffac5160, kFar},
    {Stage::pit2, 0xffac1230, kDisc}, {Stage::pit2, 0xffac13f0, kFar}, {Stage::pit2, 0xffac0a50, kFar}, {Stage::pit2, 0xffafa220, kSource}, {Stage::pit2, 0xffafa110, kSource}};
// Scenery palettes the game loads with the figures' (the forest's far brush, Portal's stairs, Kahn's crowd, the Pit II's
// spikes, the Tomb's ceiling). The figures themselves (Kahn on his throne, his captive, the monks) stay as they are, but the
// Tower's monk, who stands in the room's light.
inline constexpr uint32_t kLowScenery[] = {0xffaf9bd0, 0xffafae00, 0xffafa9f0, 0xffafc270, 0xffafc670};
inline Part OfPalette(Stage stage, uint32_t palette, unsigned index) {
    for (const Fact& f : kFacts) if (f.stage == stage && f.palette == palette && (!f.indices || (index < 64 && f.indices >> index & 1))) return f.part;
    const unsigned page = palette >> 16;
    if (page == 0xffa0) return kFloor;
    if (page >= 0xffab && palette < 0xffadc000) return kStone;   // above them figures' (the fighters')
    for (const uint32_t p : kLowScenery) if (p == palette) return kStone;
    return kOut;
}
// Arenas no look has the key of: the Dead Pool (its floor) and the Pit II's bottom (the fall drops the arena's palettes).
struct Key { Stage stage; uint32_t palette; };
inline constexpr Key kKeys[] = {{Stage::deadpool, 0xffab68f0}, {Stage::pit2, 0xffafc270}, {Stage::lair, 0xffad2230}};   // the Lair: painted by the window alone; without it, the look before
inline Stage Of(mk5look23::Look look) {
    using L = mk5look23::Look;
    switch (look) {
        case L::ember: return Stage::tomb; case L::wasteland: return Stage::wasteland; case L::tower: return Stage::tower; case L::forest: return Stage::forest;
        case L::armory: return Stage::armory; case L::portal: return Stage::portal; case L::coliseum: return Stage::kahn; case L::pit2: return Stage::pit2; default: return Stage::none;
    }
}
// Four pixels at a time, in the compilers' own vectors (GCC's and Clang's, x86-64 and arm64): the same operations on floats,
// in the same order, as one pixel's.
using F4 = float __attribute__((vector_size(16)));
using I4 = int32_t __attribute__((vector_size(16)));
using B16 = uint8_t __attribute__((vector_size(16)));
template <class V, class T> V Load(const T* p) { V v; std::memcpy(&v, p, sizeof v); return v; }
template <class T, class V> void Store(T* p, V v) { std::memcpy(p, &v, sizeof v); }
// Two planes that share a palette, a slot and pens (the Wasteland's clouds and its mountains and castle; the Armory's wall
// and its lava): the nearer one's arts (address-only facts, as kMoonArts: graphics bit, size, the command bits
// mk5draw::Decode reads). A kFar pixel under such a draw's own pixels is `part`.
struct Shape { Stage stage; Part part; uint32_t source; uint16_t width, height, command; };
inline constexpr Shape kShapes[] = {
    {Stage::wasteland, kStone, 0x5838505, 168, 58, 0x6f80}, {Stage::wasteland, kStone, 0x5870964, 140, 41, 0x6c80}, {Stage::wasteland, kStone, 0x589c008, 88, 27, 0x6080},
    {Stage::wasteland, kStone, 0x589f6aa, 80, 80, 0x6280}, {Stage::wasteland, kStone, 0x58a36ec, 76, 65, 0x6880}, {Stage::wasteland, kStone, 0x58a7ca4, 72, 22, 0x6080},
    {Stage::armory, kSource, 0x593c4ec, 108, 36, 0x6380}, {Stage::armory, kSource, 0x5941526, 68, 141, 0x6880},
    // the Forest's: nearer trunks in the palette of the third plane; and, with one art a plane, where each plane stands (Grove::Moor)
    {Stage::forest, kChain, 0x58ce63a, 36, 25, 0x6680}, {Stage::forest, kDisc, 0x590230e, 56, 25, 0x6a80}, {Stage::forest, kChain, 0x58c7036, 72, 64, 0x6580}, {Stage::forest, kChain, 0x58faede, 76, 64, 0x6580},
    {Stage::forest, kOut, 0x58d0312, 68, 41, 0x6000}, {Stage::forest, kOut, 0x58b3f18, 28, 19, 0x6580}, {Stage::forest, kOut, 0x58e73ba, 24, 10, 0x4580}};
struct ShapeBox { int16_t left = 0; uint16_t top = 0; uint8_t shape = 0; bool flip_x = false, flip_y = false; 
    bool operator==(const ShapeBox& o) const { return left == o.left && top == o.top && shape == o.shape && flip_x == o.flip_x && flip_y == o.flip_y; } };
using ShapePages = std::array<std::vector<ShapeBox>, 2>;   // the draws on each page since its build began
using Shapes = std::array<std::array<std::vector<uint8_t>, 2>, std::size(kShapes)>;   // 255 where one draws, by the user's ROM, as it is and mirrored (a cache)
constexpr size_t kMostShapes = 48;   // a page never rebuilt keeps at most these
// A draw's box by the DMA registers (mk2::BootVideo), dx columns further on, if its art is a shape.
inline void Note(ShapePages& to, const std::array<uint16_t, 18>& r, uint16_t command, int dx) {
    uint32_t source = r[2] | uint32_t(r[3]) << 16; if (source >= 0xf8000000) source -= 0xf8000000;
    for (size_t k = 0; k < std::size(kShapes); ++k) if (const Shape& s = kShapes[k]; s.source == source && (r[6] & 0x3ff) == s.width && (r[7] & 0x3ff) == s.height) {
        const auto corner = mk5draw::ArtCorner(command, r[4], r[5], mk5draw::Art{s.source, 0, s.width, s.height, 0}, r[0]); auto& page = to[r[12] >> 8 & 1];
        const ShapeBox box{int16_t(corner.first + dx), uint16_t(corner.second), uint8_t(k), (command & 0x10) != 0, (command & 0x20) != 0};
        if (page.size() < kMostShapes && std::find(page.begin(), page.end(), box) == page.end()) page.push_back(box);
    }
}
// A shape's pixels of its size, as mk5draw::Decode gives them, for Shapes.
inline void Keep(std::array<std::vector<uint8_t>, 2>& to, const Shape& s, const std::vector<uint16_t>& art) {
    for (auto& v : to) v.assign(size_t(s.width) * s.height, 0);
    for (size_t i = 0; i < std::min(art.size(), to[0].size()); ++i) if (art[i] && art[i] != mk5draw::kAbsent) to[0][i] = to[1][i / s.width * s.width + (s.width - 1 - i % s.width)] = 255;
}
// A row of kinds (both nibbles) on a page line: the kFar ones under a shape's own pixels take its part. The row starts at
// the boxes' column `first` and their columns go on to `columns`, round to 0 again when `round`.
inline void Carve(const std::vector<ShapeBox>& boxes, const Shapes& shapes, unsigned line, uint8_t* kinds, int width, int first, int columns, bool round) {
    for (const ShapeBox& b : boxes) {
        const Shape& s = kShapes[b.shape]; int y = ((int(line) - int(b.top) + 256) & 511) - 256; if (y < 0 || y >= s.height || shapes[b.shape][0].empty()) continue;
        if (b.flip_y) y = s.height - 1 - y;
        const uint8_t* art = shapes[b.shape][b.flip_x].data() + size_t(y) * s.width; const uint8_t part = s.part;
        for (int turn = 0; turn < (round ? 2 : 1); ++turn) {
            const int x0 = b.left - first + turn * columns, end = std::min({int(s.width), columns - b.left, width - x0}); int i = std::max({0, -int(b.left), -x0});
            for (; i + 16 <= end; i += 16) {
                const B16 k = Load<B16>(kinds + x0 + i), on = Load<B16>(art + i), low = on & (B16)((k & 15) == uint8_t(kFar)) & 15, high = on & (B16)((k & 0xf0) == uint8_t(kFar << 4)) & 0xf0;
                Store(kinds + x0 + i, (k & ~(low | high)) | (low & part) | (high & uint8_t(part << 4)));
            }
            for (; i < end; ++i) if (uint8_t& k = kinds[x0 + i]; art[i]) { if ((k & 15) == kFar) k = uint8_t((k & 0xf0) | part); if (k >> 4 == kFar) k = uint8_t((k & 15) | part << 4); }
        }
    }
}
// The stages the window paints on the GPU (mk5_stage_gpu.hpp, arena mk5stage::kStages2 + Stage): there a pixel's kind is its layer.
enum Layer : uint8_t { kSkyL = 1, kFarL, kMidL, kWallL, kFloorL, kPropsL, kCloudL, kMoonL, kLitL, kLit2L, kSolidL, kShadeL };   // kShadeL: the constant black of a fighter's shadow, a letter's edge too
struct LayerFact { Stage stage; uint32_t palette; Layer layer; };
inline constexpr LayerFact kLayers[] = {
    {Stage::deadpool, 0xffab64e0, kWallL}, {Stage::deadpool, 0xffb13120, kPropsL}, {Stage::deadpool, 0xffab68f0, kLitL}, {Stage::deadpool, 0xffab60e0, kLit2L},
    {Stage::tomb, 0xffab7a10, kMidL}, {Stage::tomb, 0xffab8200, kWallL}, {Stage::tomb, 0xffab85c0, kWallL}, {Stage::tomb, 0xffab7df0, kWallL}, {Stage::tomb, 0xffab89b0, kWallL},
    {Stage::tomb, 0xffab7520, kCloudL}, {Stage::tomb, 0xffab7110, kCloudL}, {Stage::tomb, 0xffab6d00, kCloudL}, {Stage::tomb, 0xffafa330, kFarL},   // the last: the dragons in flight
    {Stage::tower, 0xffab8e70, kWallL}, {Stage::tower, 0xffab95c0, kPropsL}, {Stage::tower, 0xffab9260, kLitL}, {Stage::tower, 0xffafe9b0, kCloudL}, {Stage::tower, 0xffafa4a0, Layer(kOut)},   // the last: the monk outside, as the arcade drew it
    {Stage::forest, 0xffabb2d0, kSkyL}, {Stage::forest, 0xffabb650, kFarL}, {Stage::forest, 0xffabb8f0, kFarL}, {Stage::forest, 0xffabbce0, kFarL},   // the first: trunks that jump as the camera goes, lost in the haze
    {Stage::forest, 0xffabaec0, kMidL}, {Stage::forest, 0xffabd040, kMidL}, {Stage::forest, 0xffabc840, kMidL}, {Stage::forest, 0xffabcc40, kMidL},
    {Stage::forest, 0xffabd2d0, kWallL}, {Stage::forest, 0xffaf9bd0, kWallL}, {Stage::forest, 0xffabc440, kPropsL}, {Stage::forest, 0xffabc0e0, kPropsL},   // the nearest trunks, then those behind them
    {Stage::armory, 0xffabd790, kWallL}, {Stage::armory, 0xffabdba0, kWallL}, {Stage::armory, 0xffabf580, kLit2L}, {Stage::armory, 0xffaf9f30, kLit2L},   // the wall, its seal, the thread of lava at a door
    {Stage::armory, 0xffabe5a0, kMidL}, {Stage::armory, 0xffabeda0, kMidL}, {Stage::armory, 0xffabe9a0, kPropsL}, {Stage::armory, 0xffabf190, kFarL}, {Stage::armory, 0xffabdfa0, kLitL},   // pillars, the near weapons, the far ones, lava
    {Stage::portal, 0xffac2550, kWallL}, {Stage::portal, 0xffafae00, kPropsL}, {Stage::portal, 0xffab7110, kCloudL}, {Stage::portal, 0xffab7520, kCloudL},   // pillars and rail, the steps, the sky's bands
    {Stage::portal, 0xffac2960, kMoonL}, {Stage::portal, 0xffac1920, kLitL}, {Stage::portal, 0xffac1d30, kLitL},   // the moon, the vortex and its veil
    {Stage::kahn, 0xffac2df0, kCloudL}, {Stage::kahn, 0xffac5160, kCloudL}, {Stage::kahn, 0xffafa9f0, kMidL}, {Stage::kahn, 0xffac31c0, kWallL},   // the sky's clouds and moon, the crowd
    {Stage::kahn, 0xffac4970, kWallL}, {Stage::kahn, 0xffac39b0, kWallL}, {Stage::kahn, 0xffac3dc0, kPropsL},   // the arena; the throne and the posts
    {Stage::lair, 0xffad16e0, kMidL}, {Stage::lair, 0xffad2230, kWallL}, {Stage::lair, 0xffad2640, kWallL}, {Stage::lair, 0xffad2060, kFloorL},   // the wall behind, the near piers
    {Stage::lair, 0xffad1c50, kPropsL}, {Stage::lair, 0xffad1ac0, kPropsL}, {Stage::lair, 0xffad1420, kPropsL},   // bones, plinths, chains
    {Stage::pit2, 0xffac1230, kMoonL}, {Stage::pit2, 0xffac0a50, kCloudL}, {Stage::pit2, 0xffac0970, kCloudL}, {Stage::pit2, 0xffac13f0, kFarL}, {Stage::pit2, 0xffac06b0, kMidL},   // the moon, two decks of cloud, the peaks, the far bridge
    {Stage::pit2, 0xffabfab0, kWallL}, {Stage::pit2, 0xffabfec0, kFloorL}, {Stage::pit2, 0xffac02d0, kPropsL}, {Stage::pit2, 0xffac0e50, kPropsL},   // the bridge; its bones and lamp
    {Stage::wasteland, 0xffaba3c0, kCloudL}, {Stage::wasteland, 0xffab99d0, kMidL}, {Stage::wasteland, 0xffaba700, kPropsL},
    {Stage::wasteland, 0xffabaa50, kWallL}, {Stage::wasteland, 0xffab9fb0, kPropsL}};
// The stage most of the table's palettes are of: outside the fights (the attract's parade and demo fights, the game over,
// the ending's) no look names it. found: how many; one alone is a page still being drawn, or another screen with a palette in common.
template <class Pointer> Stage Named(Pointer&& pointer, unsigned& found) {
    std::array<uint8_t, size_t(Stage::count)> n{};
    for (unsigned s = 0; s < 128; ++s) if (const uint32_t p = pointer(s)) for (const LayerFact& l : kLayers) if (l.palette == p) ++n[size_t(l.stage)];
    if (std::all_of(n.begin(), n.end(), [](uint8_t k) { return !k; }))   // its floor alone, the first thing on a page
        for (unsigned s = 0; s < 128; ++s) if (const uint32_t p = pointer(s)) for (size_t k = 1; k < n.size(); ++k) if (OfPalette(Stage(k), p, 0) == kFloor) n[k] = 1;
    const auto most = std::max_element(n.begin(), n.end()); found = *most; return found ? Stage(most - n.begin()) : Stage::none;
}
inline uint8_t Behind(Stage stage) { return stage == Stage::deadpool ? kMoonL : kSkyL; }   // what the page's clear shows: the fire behind the grates keeps its colour, a sky does not
inline uint8_t LayerOf(Stage stage, uint32_t palette, unsigned index) {
    if (palette == mk5look23::kClear2) return index == 63 ? Behind(stage) : index == 15 ? uint8_t(kShadeL) : uint8_t(kOut);   // its others: letters, bars
    for (const LayerFact& f : kLayers) if (f.stage == stage && f.palette == palette) return f.layer;
    const Part part = OfPalette(stage, palette, 0); return part == kOut ? uint8_t(kOut) : part == kFloor ? uint8_t(kFloorL) : uint8_t(kSolidL);
}
constexpr uint16_t kClearPen = 0x003f;   // the page clear's: slot 0, index 63
// One frame's facts (a cache of the RAM, read with the look; not state).
struct Frame {
    Stage stage = Stage::none; bool gpu = false, held = false, left = false, fresh = false, wait = false;   // painted by the window: parts are layers; the last fight page, still shown; the mode after the fight; the stage's first frame; no next screen yet over that page
    std::array<uint32_t, 128> palette{};
    std::vector<uint8_t> parts;   // by pen
    int cam = 0, was = 0; unsigned tick = 0; float light = 1;   // tick: frames read, the flames' clock; light: the scenery's own fade (its slots' palettes against the ROM's)
    // An anchor's columns on the presented frame, found by its draw's box (the Tower's window: first and last).
    int from = INT_MIN, to = INT_MIN;
    std::array<int, 6> shift{};   // the Forest's planes, far to near: a trunk stands at its home column less this
    explicit operator bool() const { return stage != Stage::none; }
    uint8_t Of(uint16_t pen) const { return parts[pen & 0x7fff]; }
    uint8_t Booked(uint32_t pointer, unsigned index) const { return gpu ? LayerOf(stage, pointer, index) : uint8_t(OfPalette(stage, pointer, index)); }   // a pen the wide layer booked
};
// f is reused from frame to frame: a slot's 256 parts are made only when its palette changes.
template <class Pointer, class Rom, class Ram> void Read(Frame& f, Stage stage, Pointer&& pointer, Rom&& rom, Ram&& ram, int cam) {
    const unsigned bit = mk5stage::kStages2 + unsigned(stage) - 1; const bool gpu = stage != Stage::none && !mk5stage::gpu_slow.load(std::memory_order_relaxed) && (mk5stage::gpu_stages.load(std::memory_order_relaxed) >> bit & 1);
    f.fresh = stage != f.stage; if (f.fresh || gpu != f.gpu || f.parts.empty()) { f.gpu = gpu; f.parts.assign(0x8000, kOut); f.palette.fill(0); f.stage = stage; }
    f.held = false; f.was = f.cam; f.cam = cam; ++f.tick; f.light = 1; f.from = f.to = INT_MIN; if (!f) return;
    unsigned was = 0, now = 0;
    for (unsigned s = 0; s < 128; ++s) {
        const uint32_t p = pointer(s);
        if (p != f.palette[s]) { f.palette[s] = p; for (unsigned k = 0; k < 256; ++k) f.parts[s * 256 + k] = p ? f.Booked(p, k) : uint8_t(kOut); }
        if (!p || !f.parts[s * 256 + 1]) continue;
        const unsigned count = std::min(unsigned(rom(p)), 256u);
        for (unsigned k = 0; k < count; ++k) { was += mk5look::Sum(rom(p + 16 + 16 * k)); now += mk5look::Sum(ram(s * 256 + k)); }
    }
    f.parts[kClearPen] = f.gpu ? Behind(stage) : uint8_t(kClear);
    if (was) f.light = std::min(1.f, float(now) / float(was));
}

inline float Clamp01(float v) { return std::clamp(v, 0.f, 1.f); }
// Linear light to the screen through a film's curve and the scenery's fade, by the light's own bits (64 steps an octave).
constexpr int kFilmLow = 0x37000000 >> 17, kFilmSize = (0x41000000 >> 17) - kFilmLow;
struct Reel { float light = -1; std::array<uint8_t, size_t(kFilmSize) + 1> at{}; };
// The Tower's wall by its own columns, from the window's middle: made once, when the arena first shows.
struct Vigil {
    static constexpr int kReach = 640, kWide = 2 * kReach, kHigh = 254, kFoot = 181, kFloorWide = 1120, kFloorFrom = 300;   // the arena's wall spans some 540 columns to each side
    std::vector<float> x, y, z, air, ink[3], cover, lick;   // the light's direction times its strength; the lit air; the fittings, their flames' tips
    std::vector<float> pool, mirror, streak, tint; std::vector<int8_t> waver;   // the floor's: light, the flames' reflections (the wall's columns); its polish (its own columns)
    float monk = 0;
};
struct Work { std::vector<uint32_t> strip; std::vector<float> spread, broad, suns; std::vector<float> beams; int sunsW = 0, sunsH = 0; std::array<Tone, 2> tone; Reel film; std::array<float, 2 * Vigil::kWide> flicker{}; mk5stage::StagePass stage; };   // stage: the frame for the GPU (arena 0: none)
// raw: the arcade's colours of the scenery, a fighter over it or not.
struct View { const Frame& f; const Planes& p; const uint32_t* raw; Work& w; int W, H; };
constexpr int kWidest = 640;
inline F4 Pick(I4 m, F4 a, F4 b) { return (F4)(((I4)a & m) | ((I4)b & ~m)); }
inline I4 Pick(I4 m, I4 a, I4 b) { return (a & m) | (b & ~m); }
inline F4 All(float v) { return F4{v, v, v, v}; }
inline F4 Min(F4 a, float b) { const F4 c = All(b); return c < a ? c : a; }   // one instruction each
inline F4 Max(F4 a, float b) { const F4 c = All(b); return c > a ? c : a; }
inline F4 Clamp(F4 v, float a, float b) { return Min(Max(v, a), b); }
struct Rgb4 { F4 r, g, b; };
inline Rgb4 Unpack(I4 c) { return {__builtin_convertvector(c >> 16 & 255, F4), __builtin_convertvector(c >> 8 & 255, F4), __builtin_convertvector(c & 255, F4)}; }
inline I4 Pack(const Rgb4& c) { const auto one = [](F4 v) { return __builtin_convertvector(Clamp(v, 0, 255) + .5f, I4); }; return one(c.r) << 16 | one(c.g) << 8 | one(c.b); }
inline F4 Luma(const Rgb4& c) { return .299f * c.r + .587f * c.g + .114f * c.b; }
inline Rgb4 Mul(const Rgb4& c, float k) { return {c.r * k, c.g * k, c.b * k}; }
inline Rgb4 Grade(const Rgb4& c, float sat, float gain, float r, float g, float b) { const F4 l = Luma(c); return {(l + (c.r - l) * sat) * r * gain, (l + (c.g - l) * sat) * g * gain, (l + (c.b - l) * sat) * b * gain}; }
inline Rgb4 At(const Tone& t, F4 luma) {
    const I4 i = __builtin_convertvector(Min(luma + .5f, 255), I4); const Rgbf &a = t[size_t(i[0])], &b = t[size_t(i[1])], &c = t[size_t(i[2])], &d = t[size_t(i[3])];
    return {F4{a.r, b.r, c.r, d.r}, F4{a.g, b.g, c.g, d.g}, F4{a.b, b.b, c.b, d.b}};
}
template <class T> Rgb4 Lit(const Rgb4& c, const Rgb4& raw, float r, float g, float b, T t) { return {c.r + raw.r * r * t, c.g + raw.g * g * t, c.b + raw.b * b * t}; }   // light over the arcade's colour
inline Rgb4 Glow(const View& v, const Rgb4& c, float r, float g, float b, F4 t) { t *= v.f.light; return {c.r + r * t, c.g + g * t, c.b + b * t}; }                     // light of its own
// One to three kinds, by a mask row's high nibbles.
struct Kinds {
    uint8_t a, b, c; Kinds(uint8_t one, uint8_t two, uint8_t three) : a(one), b(two), c(three) {} Kinds(uint8_t one, uint8_t two) : Kinds(one, two, two) {} Kinds(uint8_t one) : Kinds(one, one) {}
    bool operator()(uint8_t k) const { return k == a || k == b || k == c; }
    B16 In(const uint8_t* mask) const { const B16 k = Load<B16>(mask) & 0xf0; return (B16)(k == uint8_t(a << 4)) | (B16)(k == uint8_t(b << 4)) | (B16)(k == uint8_t(c << 4)); }   // 255 where it is
};
// mk5art::FirstRow, sixteen columns at a time.
inline int FirstRow(const Planes& p, uint8_t kind, int rest) {
    const int W = int(p.width);
    for (int y = 0; y < int(p.height); ++y) { const uint8_t* m = p.mask + size_t(y) * p.width; int x = 0; I4 hit{};
        for (; x + 16 <= W; x += 16) hit |= (Load<I4>(m + x) & 0xf0) == kind << 4;
        bool any = hit[0] | hit[1] | hit[2] | hit[3]; for (; x < W; x += 4) any |= m[x] >> 4 == kind;
        if (any) return y; }
    return rest;
}
inline I4 Pack(I4 c) { return c; }   // a pixel already
// How much of a source lies around a pixel (the sheets' gaussian of a mask, its rows from `rows` on left out), kept at a
// quarter of the size: it has no detail. On the game's thread: less than waking the others.
inline int Stride(int W) { return ((W + 3) / 4 + 3) & ~3; }
inline void Spread(const View& v, float sigma, Kinds in, int rows = INT_MAX) {
    const int W = v.W, w = (W + 3) / 4, h = (v.H + 3) / 4, S = Stride(W), r = std::max(1, int(sigma * .75f)); std::vector<float>& t = v.w.spread; t.resize(size_t(S) * h * 2); float* a = t.data(); float* b = a + size_t(S) * h;
    std::array<float, 32> k{}; float sum = 0; for (int i = 0; i <= r; ++i) { k[size_t(i)] = std::exp(-float(i * i) * 8 / (sigma * sigma)); sum += k[size_t(i)] * (i ? 2.f : 1.f); }
    const auto fold = [](int i, int n) { while (i < 0 || i >= n) i = i < 0 ? -1 - i : 2 * n - 1 - i; return i; };   // again and again: a small picture is shorter than r
    float pad[kWidest / 4 + 80];
    for (int y = 0; y < h; ++y) {
        const int from = y * 4, to = std::min(from + 4, v.H), last = std::min(to, rows); float* line = b + size_t(y) * S; int x = 0;
        for (; x + 4 <= W / 4; x += 4) {
            B16 n{}; for (int j = from; j < last; ++j) n -= in.In(v.p.mask + size_t(j) * W + x * 4);
            I4 s = (I4)n; s += s >> 8; s += s >> 16; Store(line + x, __builtin_convertvector(s & 255, F4) / float((to - from) * 4) / sum);
        }
        for (; x < w; ++x) { int n = 0; const int end = std::min(x * 4 + 4, W); for (int j = from; j < last; ++j) for (int i = x * 4; i < end; ++i) n += in(Under(v.p, size_t(j) * W + i)); line[x] = float(n) / float((to - from) * (end - x * 4)) / sum; }
        for (int i = -r; i < w + r; ++i) pad[r + i] = line[fold(i, w)];
        for (x = 0; x < w; x += 4) { const float* at = pad + r + x; F4 s = k[0] * Load<F4>(at); for (int i = 1; i <= r; ++i) s += k[size_t(i)] * (Load<F4>(at - i) + Load<F4>(at + i)); Store(a + size_t(y) * S + x, s / sum); }
    }
    std::copy_n(a, size_t(S) * h, b);
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; x += 4) {
        F4 s = k[0] * Load<F4>(b + size_t(y) * S + x); for (int i = 1; i <= r; ++i) s += k[size_t(i)] * (Load<F4>(b + size_t(fold(y - i, h)) * S + x) + Load<F4>(b + size_t(fold(y + i, h)) * S + x)); Store(a + size_t(y) * S + x, s); }
}
// The arcade picture's brightness around a pixel, over the kinds alone (a mean some 16 pixels wide): Brush::Around reads it.
template <class In> void Level(const View& v, In in, std::vector<float>& t, int r = 6) {
    const int W = v.W, w = (W + 3) / 4, h = (v.H + 3) / 4, S = Stride(W); t.assign(size_t(S) * h * 3, 0); float* sum = t.data(); float* n = sum + size_t(S) * h; float* down = n + size_t(S) * h;
    for (int y = 0; y < h; ++y) { const size_t at = size_t(std::min(y * 4 + 2, v.H - 1)) * W; const uint8_t* m = v.p.mask + at; const uint32_t* c = v.raw + at; float* to = sum + size_t(y) * S; float* many = n + size_t(y) * S;
        for (int x = 0; x + 16 <= W; x += 16) { const I4 on = (I4)in.In(m + x), one = on & 0x01010101; Store(many + x / 4, __builtin_convertvector((one + (one >> 8) + (one >> 16) + (one >> 24)) & 7, F4));   // a row of every four; its light by shifts: r, 2g and b
            for (int k = 0; k < 4; ++k) { const uint32_t b = uint32_t(on[k]); if (!b) continue; const I4 q = Load<I4>(c + x + k * 4), l = (q >> 16 & 255) + (q >> 7 & 510) + (q & 255), a = l & (I4{int32_t(b << 24), int32_t(b << 16), int32_t(b << 8), int32_t(b)} >> 31); to[x / 4 + k] = float(a[0] + a[1] + a[2] + a[3]) / 4; } } }
    float pad[2][kWidest / 4 + 32];
    for (int turn = 0; turn < 2; ++turn) {   // two boxes each way, the light and the count together
        for (int y = 0; y < h; ++y) { float *a = sum + size_t(y) * S, *b = n + size_t(y) * S; F4 s{}; std::fill_n(pad[0], r + 1, 0.f); std::fill_n(pad[1], r + 1, 0.f);
            for (int x = 0; x < w; ++x) { s += F4{a[x], b[x], 0, 0}; pad[0][r + 1 + x] = s[0]; pad[1][r + 1 + x] = s[1]; }
            for (int k = 0; k < 2; ++k) { std::fill_n(pad[k] + r + 1 + w, r + 4, s[k]); float* to = k ? b : a; for (int x = 0; x < w; x += 4) Store(to + x, Load<F4>(pad[k] + x + 2 * r + 1) - Load<F4>(pad[k] + x)); } }
        for (float* p : {sum, n}) { float* s = down; std::copy_n(p, size_t(S) * h, down); std::array<float, kWidest / 4 + 8> run{};
            for (int y = -r; y < h; ++y) for (int x = 0; x < w; x += 4) { F4 k = Load<F4>(run.data() + x); if (y + r < h) k += Load<F4>(s + size_t(y + r) * S + x); if (y - r - 1 >= 0) k -= Load<F4>(s + size_t(y - r - 1) * S + x); Store(run.data() + x, k); if (y >= 0) Store(p + size_t(y) * S + x, k); } }
    }
    for (int i = 0; i < S * h; i += 4) { const F4 k = Load<F4>(n + i); Store(sum + i, Pick(k > .5f, Max(Load<F4>(sum + i), 0) / Max(k, .5f), F4{})); }
}
// Where a thread is, four pixels from column x of row y, and the few rows it keeps, each made when first asked for.
struct Brush {
    const View& v; const Kinds behind; int x = 0, y = 0; bool sloped = false, spread = false, rims = false, rim = false; float share = 0; uint8_t also = kOut;   // also: a kind the pixel function has drawn together with the one it was given
    const float *up = nullptr, *mid = nullptr, *down = nullptr, *above = nullptr, *below = nullptr;
    struct Line { int row = -1; std::array<float, kWidest + 16> at{}; }; std::array<Line, 5> smooth; std::array<Line, 3> luma; std::array<Line, 2> wide, vast; std::array<float, kWidest + 16> work{}; std::array<uint8_t, kWidest + 16> close{};
    Brush(const View& view, Kinds b) : v(view), behind(b) {}
    void Row(int row) { y = row; sloped = spread = rims = false; }
    void Column(int column) { x = column; if (rims) Close(); }
    // The arcade picture's brightness, smoothed along the row, then across the rows too; a column more at each end.
    const float* Smooth(int row) {
        Line& l = smooth[size_t(row % 5)]; float* s = l.at.data() + 4; if (l.row == row) return s;
        l.row = row; const uint32_t* r = v.raw + size_t(row) * v.W; float* b = work.data() + 4; int i = 0;
        for (; i + 4 <= v.W; i += 4) Store(b + i, Luma(Unpack(Load<I4>(r + i))));
        for (; i < v.W; ++i) b[i] = Luma(mk5art::Unpack(r[i]));
        b[-1] = b[0]; b[v.W] = b[v.W - 1]; for (i = 0; i < v.W; i += 4) Store(s + i, (Load<F4>(b + i - 1) + 2 * Load<F4>(b + i) + Load<F4>(b + i + 1)) / 4);
        return s;
    }
    const float* Bright(int row) {
        Line& l = luma[size_t(row % 3)]; float* o = l.at.data() + 4; if (l.row == row) return o;
        l.row = row; const float *u = Smooth(std::max(row - 1, 0)), *s = Smooth(row), *d = Smooth(std::min(row + 1, v.H - 1));
        for (int i = 0; i < v.W; i += 4) Store(o + i, (Load<F4>(u + i) + 2 * Load<F4>(s + i) + Load<F4>(d + i)) / 4);
        o[-1] = o[0]; o[v.W] = o[v.W - 1]; return o;
    }
    // The sheets' relief(b, lx, ly): the light over the art from its own shading.
    F4 Relief(float lx, float ly) {
        if (!sloped) { up = Bright(std::max(y - 1, 0)); mid = Bright(y); down = Bright(std::min(y + 1, v.H - 1)); sloped = true; }
        const auto at = [&](const float* l, int d) { return Load<F4>(l + x + d); };
        F4 s = ly * (-((at(down, -1) + 2 * at(down, 0) + at(down, 1)) - (at(up, -1) + 2 * at(up, 0) + at(up, 1))) / 104);
        if (lx != 0) s = lx * (-((at(up, 1) + 2 * at(mid, 1) + at(down, 1)) - (at(up, -1) + 2 * at(mid, -1) + at(down, -1))) / 104) + s;
        return Clamp(s / std::sqrt(lx * lx + ly * ly), -1, 1);
    }
    // The art as a height, by its brightness: how it falls along x and y.
    std::pair<F4, F4> Slope() {
        Relief(0, 1); const auto at = [&](const float* l, int d) { return Load<F4>(l + x + d); };
        return {(at(up, 1) + 2 * at(mid, 1) + at(down, 1)) - (at(up, -1) + 2 * at(mid, -1) + at(down, -1)), (at(down, -1) + 2 * at(down, 0) + at(down, 1)) - (at(up, -1) + 2 * at(up, 0) + at(up, 1))};
    }
    // Spread's field at the pixels: a cell's middle is 1.5 columns in.
    const float* Wide(int j, bool vast_one = false) {
        Line& l = (vast_one ? vast : wide)[size_t(j % 2)]; float* o = l.at.data(); if (l.row == j) return o;
        l.row = j; const int w = (v.W + 3) / 4; const float* t = (vast_one ? v.w.broad : v.w.spread).data() + size_t(j) * Stride(v.W); const F4 u{.125f, .375f, .625f, .875f};
        o[0] = o[1] = t[0]; for (int i = 0; i < w - 1; ++i) Store(o + 4 * i + 2, t[i] * (1 - u) + t[i + 1] * u); Store(o + 4 * w - 2, All(t[w - 1])); return o;
    }
    F4 Around() {
        if (!spread) { const int h = (v.H + 3) / 4; const float fy = std::clamp((float(y) - 1.5f) / 4, 0.f, float(h - 1)); const int j = std::min(int(fy), h - 2); above = Wide(j); below = Wide(j + 1); share = fy - float(j); spread = true; }
        return Load<F4>(above + x) * (1 - share) + Load<F4>(below + x) * share;
    }
    F4 Broad() { Around(); const int j = int(above == wide[0].at.data() ? wide[0].row : wide[1].row); return Load<F4>(Wide(j, true) + x) * (1 - share) + Load<F4>(Wide(j + 1, true) + x) * share; }   // Level's other field, broader
    // Whether anything of `behind` lies where a rim looks (two columns to each side, three rows up); it may say so of none.
    void Rims() {
        const uint8_t* m = v.p.mask + size_t(y) * v.W; rims = true;
        if (y == 0 || y >= v.H - 1) { close.fill(1); return; }
        for (int i = 0; i < v.W; i += 16) { B16 n = behind.In(m + i - 2) | behind.In(m + i - 1) | behind.In(m + i + 1) | behind.In(m + i + 2); for (int k = 1; k <= 3 && k <= y; ++k) n |= behind.In(m + i - k * v.W); Store(close.data() + i, n); }
    }
    void Close() { uint32_t c; std::memcpy(&c, close.data() + x, 4); rim = c != 0; }
    F4 Rim(int dx, int dy, int n) {
        if (!rims) { Rims(); Close(); }
        if (!rim) return F4{};
        const auto one = [&](int k) { return x + k < v.W ? mk5art::Rim(v.p, x + k, y, dx, dy, n, behind) : 0.f; }; return F4{one(0), one(1), one(2), one(3)};
    }
    I4 Is(uint8_t kind) const { const uint8_t* m = v.p.mask + size_t(y) * v.W + x; const auto one = [&](int k) { return x + k < v.W && m[k] >> 4 == kind ? -1 : 0; }; return I4{one(0), one(1), one(2), one(3)}; }
    F4 X() const { return float(x) + F4{0, 1, 2, 3}; }
};
// pixel(brush, part, today's colours, the arcade's) -> the new ones, over every scenery pixel, a row at a time shared out
// among the threads in one go; where the four are of several kinds, once for each. behind: what the rims are drawn against.
// before(): what the threads make together first (Share), so a scene wakes them once.
struct Share {
    std::atomic<int> next{0}, done{0};
    template <class Part> void Run(int count, Part&& part) { for (int k; (k = next.fetch_add(1)) < count; done.fetch_add(1)) part(k); while (done.load() < count) std::this_thread::yield(); }
};
struct Nothing { void operator()() const {} };
template <class Pixel, class Before = Nothing> void Paint(const View& v, Kinds behind, Pixel&& pixel, Before before = {}) {
    std::atomic<int> next{0}; const I4 low{0xf, 0xf00, 0xf0000, 0xf000000}, high = low << 4;
    mk5stage::ForRows(mk5stage::kBands, [&](unsigned) { before(); Brush q(v, behind);
        for (int from; (from = next.fetch_add(16)) < v.H;) for (int y = from; y < std::min(from + 16, v.H); ++y) { q.Row(y);
            for (int x = 0; x < v.W; x += 4) {
                const size_t i = size_t(y) * v.W + x, n = size_t(std::min(v.W - x, 4)); const auto load = [n](const uint32_t* p) { I4 c{}; if (n == 4) return Load<I4>(p); std::memcpy(&c, p, n * 4); return c; };
                uint32_t m = 0; if (n == 4) std::memcpy(&m, v.p.mask + i, 4); else std::memcpy(&m, v.p.mask + i, n);
                uint32_t kinds = m >> 4 & 0x0f0f0f0f; if (!kinds) continue;
                q.Column(x); const Planes& p = v.p; const I4 shown = load(p.shown + i), backdrop = p.backdrop ? load(p.backdrop + i) : I4{}, under = p.behind ? load(p.behind + i) : I4{};
                const Rgb4 now = Unpack(Pick(backdrop < 0, backdrop, Pick(under < 0, under, shown))), raw = Unpack(load(v.raw + i)); I4 out;   // today's scenery: behind, under a fighter
                if (kinds == (kinds & 15) * 0x01010101u) out = Pack(pixel(q, uint8_t(kinds & 15), now, raw));
                else for (out = I4{}; kinds;) {
                    const int k = __builtin_ctz(kinds) / 8 * 8; const uint32_t kind = kinds >> k & 15; I4 lane{}; uint32_t left = 0;
                    for (int j = 0; j < 4; ++j) { if ((kinds >> 8 * j & 15) == kind) lane[j] = -1; else left |= kinds & 0xfu << 8 * j; }
                    q.also = kOut; const I4 c = Pack(pixel(q, uint8_t(kind), now, raw));
                    if (q.also) for (int j = 0; j < 4; ++j) if ((left >> 8 * j & 15) == q.also) { lane[j] = -1; left &= ~(15u << 8 * j); }
                    out = Pick(lane, c, out); kinds = left;
                }
                const int32_t bits = int32_t(m); const I4 all{bits, bits, bits, bits}, on = (all & high) != 0, scenery = on & ((all & low) != 0);   // as mk5art::Put
                const auto store = [n](uint32_t* p, I4 c) { if (n == 4) Store(p, c); else std::memcpy(p, &c, n * 4); };
                if (p.underlay) { const I4 u = load(p.underlay + i); store(p.underlay + i, Pick(on & (scenery | (u != shown)), out, u)); }
                store(p.shown + i, Pick(scenery, out, shown)); const I4 flags = I4{} + int32_t(0xff000000);
                if (p.backdrop) store(p.backdrop + i, Pick(on & (backdrop < 0), (backdrop & flags) | out, backdrop));
                if (p.behind) store(p.behind + i, Pick(on & (under < 0), (under & flags) | out, under));
            }
        }
    }, 1);
}

// Dead Pool A (st2_deadpool.py): the vents' red falls on the wall, the chains and the floor; the wall in dark ochre.
inline void DeadPool(const View& v) {
    const int dy = FirstRow(v.p, kFloor, 176) - 176; Spread(v, 16, kClear, 170 + dy);
    Paint(v, kClear, [&](Brush& q, uint8_t part, const Rgb4& now, const Rgb4& raw) {
        Rgb4 c = part == kStone ? q.y < 190 + dy ? Grade(now, .85f, .72f, 1.02f, .84f, .66f) : Grade(now, .85f, .9f, 1, .9f, .8f) : part == kFloor ? Grade(now, .9f, .75f, 1, .85f, .8f) : now;
        if (part == kClear && q.y < 170 + dy) return c;
        c = Lit(c, raw, 1.15f, .22f, .1f, Min(q.Around() * 4.2f, 1) * Clamp(q.Relief(0, 1) * .5f + .6f, 0, 1.2f) * .85f);
        return part == kChain ? Glow(v, c, 180, 40, 16, (q.Rim(1, 0, 2) + q.Rim(-1, 0, 2)) * .55f) : c;
    });
}
// The Tomb A (st2_tomb.py), its spiked ceiling too: the horizon's fire draws the stone's edges and the floor's far end.
inline void Tomb(const View& v) {
    const int dy = FirstRow(v.p, kFloor, 203) - 203; Spread(v, 22, kSource);
    Paint(v, kSource, [&](Brush& q, uint8_t part, const Rgb4& now, const Rgb4& raw) {
        if (part == kFloor) return Lit(now, raw, .5f, .22f, .08f, Curve(float(q.y - dy), {{203, 1}, {212, .6f}, {240, 0}}) * .7f);
        if (part != kStone) return now;
        const F4 e = Min(q.Rim(0, -1, 3) + q.Rim(1, 0, 2) + q.Rim(-1, 0, 2), 1);
        return Lit(Glow(v, now, 255, 120, 40, e * .55f), raw, .9f, .4f, .15f, Max(q.Relief(0, -1), 0) * Min(q.Around() * 2.64f, 1) * .7f);
    });
}
inline F4 Step(float a, float b, F4 x) { const F4 t = Clamp((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }
inline float Step(float a, float b, float x) { const float t = Clamp01((x - a) / (b - a)); return t * t * (3 - 2 * t); }
template <int N = 2> F4 Inverse(F4 v) { F4 y = (F4)(0x5f375a86 - ((I4)v >> 1)); for (int k = 0; k < N; ++k) y *= 1.5f - .5f * v * y * y; return y; }   // 1 / sqrt(v), to 1e-5; to 2e-3 with one step
template <int N = 2> F4 Root(F4 v) { return v * Inverse<N>(v); }
inline void Load(Reel& t, float light) {
    if (t.light == light) return;
    t.light = light; for (int i = 1; i <= kFilmSize; ++i) { const float v = ((F4)(I4{} + ((i + kFilmLow) << 17)))[0] * 1.2569f; t.at[size_t(i)] = uint8_t(255 * light * std::pow(Clamp01(v * (2.51f * v + .03f) / (v * (2.43f * v + .59f) + .14f)), 1 / 2.2f) + .5f); }
}
inline I4 Print(const View& v, const Rgb4& c) {
    const uint8_t* t = v.w.film.at.data(); const auto one = [](F4 l) { return ((I4)Clamp(l, 7.62939453125e-06f, 8) >> 17) - kFilmLow; }; const I4 r = one(c.r), g = one(c.g), b = one(c.b);
    const auto at = [&](int k) { return int32_t(t[r[k]]) << 16 | int32_t(t[g[k]]) << 8 | int32_t(t[b[k]]); }; return I4{at(0), at(1), at(2), at(3)};
}
template <class Row> void Each(int count, Row&& row) { for (int y = 0; y < count; ++y) row(y); }   // on the caller's thread: the others are the game's
inline void Raise(Vigil& g) {
    constexpr int W = Vigil::kWide, H = Vigil::kHigh, R = Vigil::kReach, F = Vigil::kFoot, D = H - F, w = W / 2, h = (F + 1) / 2; const size_t n = size_t(W) * H;
    for (auto* p : {&g.x, &g.y, &g.z}) p->assign(size_t(W) * F, 0);
    for (auto* p : {&g.air, &g.cover, &g.lick, &g.ink[0], &g.ink[1], &g.ink[2]}) p->assign(n, 0);
    for (auto* p : {&g.pool, &g.mirror}) p->assign(size_t(W) * D, 0);
    std::vector<float> glow(n), shade(n);   // the flames' bloom; the fittings' own shade on the wall, a little lower than they are
    const auto splat = [&](std::vector<float>& to, int x, int y, int x0, int x1, int y0, int y1, auto&& k) { for (int b = y0; b <= y1; ++b) for (int a = x0; a <= x1; ++a) if (x + a >= 0 && x + a < W && y + b >= 0 && y + b < H) to[size_t(y + b) * W + size_t(x + a)] += k(float(a), float(b)); };
    for (const Fitting& f : kFittings) {   // the stamps, whole pixels
        const Stamp& s = kStamps[f.stamp]; const uint8_t* d = kStampData + s.data; int at = 0;
        for (const uint8_t* e = d + s.size; d < e; d += 2) { if (!d[0]) { at += d[1]; continue; }
            const size_t i = size_t(f.y + s.top + at / s.width) * W + size_t(R + f.x + s.left + at % s.width); ++at; if (i >= n) continue;
            const float a = float(d[0] & 63) / 63; g.cover[i] = a; g.lick[i] = float(d[0] >> 6) / 3; for (int k = 0; k < 3; ++k) g.ink[k][i] = kInk[d[1]][k] * a;
            const int px = int(i) % W, py = int(i) / W; splat(shade, px, py, -3, 3, -1, 5, [&](float u, float w) { return a * std::exp(-(u * u + (w - 2.2f) * (w - 2.2f)) / 5.1f) / 16; });
            if (const float c = g.ink[1][i] - .4f; c > 0) splat(glow, px, py, -4, 4, -4, 4, [&](float u, float w) { return c * std::exp(-(u * u + w * w) / 5.8f) * .030f; }); }
    }
    struct Lamp { float x, y, z, p, foot, half, drop; int kind; }; std::vector<Lamp> lamps; float monk = 0;
    for (const Fitting& f : kFittings) { const Stamp& s = kStamps[f.stamp]; for (unsigned k = 0; k < s.flames; ++k) { const Flame& l = kFlames[s.flame + k];
        lamps.push_back({float(f.x) + l.x, float(f.y) + l.y, l.z, l.power * (s.half > 0 ? .42f / 7 : s.flames == 3 ? .135f : .11f), float(f.y), s.half, s.drop, int(f.x)}); monk += lamps.back().p * 1500 / (lamps.back().x * lamps.back().x + 900); } }
    g.monk = monk * .25f;
    std::array<float, 4096> halo{}; for (size_t i = 0; i < halo.size(); ++i) { const float r = std::sqrt(float(i) * 8); halo[i] = .050f * std::exp(-r / 9) + .020f * std::exp(-r / 48); }
    std::vector<float> ex(size_t(w) * h), ey(ex.size()), ez(ex.size()), air(size_t(w) * (H / 2));
    Each(H / 2, [&](int j) { const float py = float(j * 2) + .5f;
        for (int i = 0; i < w; i += 4) { const float px0 = float(i * 2 - R) + .5f; const F4 px = px0 + F4{0, 2, 4, 6}; F4 sx{}, sy{}, sz{}, sa{};
            for (const Lamp& l : lamps) { if (std::abs(l.x - px0) > 230) continue;
                const F4 dx = l.x - px; const float dy = l.y - py, dz = l.z + 5; const F4 r2 = dx * dx + dy * dy; for (int k = 0; k < 4; ++k) sa[k] += l.p * halo[size_t(std::min(r2[k] / 8, 4095.f))];
                if (j >= h) continue;
                const F4 d2 = r2 + dz * dz; const float below = py - l.y, soft = std::max(below, 1e-3f); F4 e = l.p * 2300 / (d2 + 60) / (1 + d2 / 5200) / Root(d2);
                if (l.half > 0) { const float c = Step(l.foot - .5f, l.foot + 1.5f, py); if (c > 0) { const F4 a = l.x - dx * ((l.foot + 1 - l.y) / soft) - float(l.kind); e *= 1 - .93f * c * (1 - Step(l.half - 1.5f, l.half + 2.5f, Max(a, 0) + Max(-a, 0))); } }
                else { const float drop = 10, c = Step(drop, drop + 8, below) * (1 - Step(1.6f, 3.2f, l.z * drop / soft)); if (c > 0) { const F4 a = dx * (drop / soft); e *= 1 - .72f * c * (1 - Step(2.2f, 3.6f, Max(a, 0) + Max(-a, 0))); } }
                sx += e * dx; sy += e * dy; sz += e * dz; }
            F4 grime; for (int k = 0; k < 4; ++k) { const float smoke = Noise(px[k] / 55 + py / 80, py / 26, 17, 5); sa[k] = sa[k] * (.55f + .9f * smoke) * .8f + std::exp(-py / 52) * Step(.36f, .72f, smoke) * .030f; grime[k] = j < h ? .45f + .95f * Noise(px[k] / 26, py / 40, 91, 4) : 0; }
            sx *= grime; sy *= grime; sz *= grime; Store(air.data() + size_t(j) * w + i, sa); if (j < h) { Store(ex.data() + size_t(j) * w + i, sx); Store(ey.data() + size_t(j) * w + i, sy); Store(ez.data() + size_t(j) * w + i, sz); } }
    });
    Each(H, [&](int y) { const float ao = std::clamp(1 - .55f * std::exp(-float(F - y) / 7) - .35f * std::exp(-float(y) / 14), .2f, 1.f); const auto fold = [&](const std::vector<float>& t, int x, int rows) { const float fx = std::clamp(float(x) / 2 - .25f, 0.f, float(w - 1)), fy = std::clamp(float(y) / 2 - .25f, 0.f, float(rows - 1)); const int i = std::min(int(fx), w - 2), k = std::min(int(fy), rows - 2); const float u = fx - float(i), v = fy - float(k); const float* p = t.data() + size_t(k) * w + i; return (p[0] * (1 - u) + p[1] * u) * (1 - v) + (p[w] * (1 - u) + p[w + 1] * u) * v; };
        for (int x = 0; x < W; ++x) { const size_t i = size_t(y) * W + x;
            g.air[i] = fold(air, x, H / 2) + glow[i];
            if (y >= F) continue;
            const float k = ao * (1 - .55f * Clamp01(shade[i])); g.x[i] = fold(ex, x, h) * k; g.y[i] = fold(ey, x, h) * k; g.z[i] = fold(ez, x, h) * k; }
    });
    g.streak.resize(size_t(Vigil::kFloorWide) * D); g.tint.resize(g.streak.size()); g.waver.resize(g.streak.size());
    Each(D, [&](int j) { const float y = float(F + j), dep = std::max(float(j) - 2, 0.f);
        for (int x = 0; x < Vigil::kFloorWide; ++x) { const size_t i = size_t(j) * Vigil::kFloorWide + x; const float X = float(x - Vigil::kFloorFrom); g.streak[i] = .25f + 1.25f * Noise(X / 9, y / 1.7f, 13, 3); g.tint[i] = .75f + .5f * Noise(X / 30, y / 9, 15, 3); g.waver[i] = int8_t(std::lround((Noise(X / 13, y / 2.3f, 19, 3) - .5f) * (1.6f + dep * .11f))); }
        for (const Lamp& l : lamps) { const float fy = (y - 183) * 2.6f, up = float(F) - l.y, m = (y - (185 + (184 - l.y) * .46f)) / (9 + (184 - l.y) * .17f), tall = std::exp(-m * m) * l.p * 13 / (1 + dep * .05f), thin = 1.3f + dep * .05f;
            const int c = int(l.x) + R, reach = int(5 * thin) + 1;
            for (int x = std::max(0, c - 260) & ~3; x < std::min(W, c + 260); x += 4) { const F4 X = float(x - R) + F4{0, 1, 2, 3}, dx = X - l.x, r2 = dx * dx * .8f + fy * fy + up * up * .6f + 90; F4 k = l.p * 4600 * .62f / (r2 + 520) / (1 + r2 / 9000);
                if (l.half > 0) { const F4 a = X - float(l.kind); k *= 1 - .8f * (1 - Step(l.half - 4, l.half + 5, Max(a, 0) + Max(-a, 0))) * std::exp(-float(j) / 3.2f); }
                Store(g.pool.data() + size_t(j) * W + x, Load<F4>(g.pool.data() + size_t(j) * W + x) + k); }
            for (int x = std::max(0, c - reach); x < std::min(W, c + reach + 1); ++x) { const float a = std::abs(float(x - R) - l.x) / thin; g.mirror[size_t(j) * W + x] += tall * std::exp(-a * std::sqrt(a)); } }
    });
}
// The Living Forest's planes, far to near: L2 (its trunks jump as the camera goes: no home), then the five that glide.
struct Plane { float pace, narrow; int width, high, foot; float z, flare, before; uint8_t kind; uint32_t art; };   // high: the art's first row, foot: the last; before: how far in front of its trunk a lantern hangs; narrow: the pace in 4:3 (the wide picture's planes go slower, to end with the arena)
inline constexpr Plane kPlanes[] = {{0, 0, 16, 109, 166, 8, .5f, 9, kSource, 0}, {.1855f, .3125f, 22, 97, 172, 5.6f, .45f, 12, kMetal, 0x58e73ba}, {.407f, .5f, 28, 72, 181, 4.3f, .55f, 16, kFar, 0x58b3f18},
    {.555f, .625f, 36, 66, 188, 3.4f, .55f, 20, kChain, 0x58ce63a}, {.703f, .75f, 55, 22, 197, 2.1f, .75f, 26, kDisc, 0x590230e}, {1, 1, 68, 0, 214, 1.4f, .75f, 26, kColumn, 0x58d0312}};
inline constexpr int16_t kTrunks[][5] = {{}, {93, 239, 367, 505, 654}, {66, 301, 470, 662, 781}, {43, 247, 475, 774}, {244, 494, 805}, {143, 401, 698, 986, 1215}};   // their left edges; 0: no more
constexpr int kBark = 6;   // the planes with bark of their own; past them the bushes
constexpr uint8_t kPlane[16] = {7, 7, kBark, 7, 0, 2, 1, 3, 4, 5, 7, 7, 7, 7, 7, 7};   // by kind; 7: none (the sky, the path)
// What stays of the arena, by its own columns (from kWest on): how far across its trunk a column of each plane is (-1..1), how
// a trunk swells to its foot, and the ragged edge of the path.
struct Grove { static constexpr int kWest = 400, kWide = 2400; std::array<std::array<float, kWide>, kBark> across; std::array<std::array<float, Vigil::kHigh>, kBark> swell; std::array<float, kWide> lip; std::array<float, Vigil::kHigh> leaves; };
inline Grove Plant() {
    Grove g; for (auto& a : g.across) a.fill(9);
    for (size_t p = 0; p < kBark; ++p) { const Plane& l = kPlanes[p]; const float h = float(l.width) / 2;
        for (const int home : kTrunks[p]) if (home) for (int x = 0; x < Grove::kWide; ++x) { const float u = (float(x - Grove::kWest - home) - h + .5f) / h; float& to = g.across[p][size_t(x)]; if (std::abs(u) < std::abs(to)) to = u; }
        for (int y = 0; y < Vigil::kHigh; ++y) g.swell[p][size_t(y)] = 1 / (1 + l.flare * std::pow(Clamp01(float(y - l.foot + 40) / 40), 2.2f)); }
    g.across[0].fill(0); for (int x = 0; x < Grove::kWide; ++x) g.lip[size_t(x)] = 219.5f + 4.5f * Noise(float(x) / 2.6f, 0, 77, 3);
    for (int y = 0; y < Vigil::kHigh; ++y) g.leaves[size_t(y)] = std::exp(-.13f * std::max(.4f, 4 - (float(y) - 165) * .068f));   // the air before the bushes
    return g;
}
// A lantern's own: its stamp whole, a border of kRim around it for its flames' bloom, and its glow in the air, every fourth pixel.
struct Hung { static constexpr int kReach = 120, kRim = 4, kAcross = 2 * kReach / 4 + 8, kDown = Vigil::kHigh / 4 + 2; std::vector<float> ink[3], cover, lick, bloom, air; int wide = 0; float x = 0, y = 0, power = 0; };
inline std::array<Hung, std::size(kLanterns)> Hang() {
    std::array<Hung, std::size(kLanterns)> all; constexpr int R = Hung::kReach;
    for (size_t k = 0; k < all.size(); ++k) { Hung& g = all[k]; const Lantern& l = kLanterns[k]; const Stamp& s = kStamps[l.stamp]; const Flame& f = kFlames[s.flame]; const size_t n = size_t(s.width) * s.height; constexpr int B = Hung::kRim; g.wide = s.width + 2 * B + 8;
        const float mist = std::exp(-.030f * (kPlanes[l.layer].z - 1.4f)); g.x = f.x; g.y = float(l.y) + f.y; g.power = f.power; for (auto* v : {&g.cover, &g.lick, &g.bloom, &g.ink[0], &g.ink[1], &g.ink[2]}) v->assign(size_t(g.wide) * (s.height + 2 * B), 0);
        g.air.assign(size_t(Hung::kAcross) * Hung::kDown, 0); const uint8_t* d = kStampData + s.data; size_t at = 0;
        for (int y = 0; y < Hung::kDown; ++y) for (int x = 0; x < 2 * R / 4; ++x) { const float a = float(x * 4 - R) - g.x, b = float(y * 4) - g.y, r = std::sqrt(a * a + b * b), edge = 1 - Step(float(R) - 40, float(R) - 8, std::abs(a)); g.air[size_t(y) * Hung::kAcross + size_t(x)] = g.power * (.055f * std::exp(-r / 9) + .014f * std::exp(-r / 38)) * (.7f + .6f * Noise(float(x) / 5.5f, float(y) / 4, 51 + unsigned(k), 4)) * .62f * edge; }
        for (const uint8_t* e = d + s.size; d < e; d += 2) { if (!d[0]) { at += d[1]; continue; } if (at >= n) break; const size_t i = (at / s.width + B) * size_t(g.wide) + at % s.width + B + 4; const float a = float(d[0] & 63) / 63; g.cover[i] = a; g.lick[i] = float(d[0] >> 6) / 3; for (int c = 0; c < 3; ++c) g.ink[c][i] = kInk[d[1]][c] * a * mist;
            if (const float c = g.ink[1][i] - .4f; c > 0) for (int v = -B; v <= B; ++v) for (int u = -B; u <= B; ++u) g.bloom[size_t(ptrdiff_t(i) + v * g.wide + u)] += c * std::exp(-float(u * u + v * v) / 6.5f) * .024f;
            ++at; } }
    return all;
}
// The Tower's and the Forest's own drawing: a sixth of a second of one core, so a thread of its own makes it as the looks go on
// (the scanout's first frame with them), long before a fight.
struct Fittings { Vigil vigil; std::array<Hung, std::size(kLanterns)> hung; Grove grove; };
inline const std::shared_future<Fittings>& Making() { static const std::shared_future<Fittings> made = std::async(std::launch::async, [] { Fittings f; Raise(f.vigil); f.hung = Hang(); f.grove = Plant(); return f; }).share(); return made; }
inline const Fittings& Ready() { return Making().get(); }
// The Tower 1, "the vigil" (st3_tower.py; the user's choice of 21/12): no light from outside; wrought sconces and candles on
// corbels light the stone, the polished floor and the monk. All that burns is the wall's own: it sits on the wall by the
// window as drawn on this frame (Frame::from), never by the camera's RAM, and only the flames' tips and the light waver.
inline void Tower(const View& v) {
    if (v.f.from == INT_MIN) { Paint(v, kSource, [&](Brush&, uint8_t, const Rgb4& now, const Rgb4&) { return Mul(now, .4f); }); return; }
    const Vigil& g = Ready().vigil;
    Load(v.w.film, v.f.light); Share round;
    constexpr int W = Vigil::kWide, F = Vigil::kFoot; const int mid = v.f.from + 98, dy = FirstRow(v.p, kFloor, F) - F, shift = Vigil::kReach - mid; const float roll = float(v.W / 2 - 3 - mid) / 154;
    const float t = float(v.f.tick); auto& flick = v.w.flicker;
    for (int x = std::clamp(shift, 0, W) & ~7, end = std::clamp(shift + v.W + 8, 8, W); x < end; x += 8) {   // a value every eight columns: the light's, the tips'
        const auto light = [&](int at) { return 1 + .10f * (Noise(float(at) / 60, t / 9, 211, 2) - .5f); }; const float a = light(x), b = light(x + 8), tip = 1.4f * (Noise(float(x / 8) * 1.7f, t / 5, 212, 2) - .62f);
        for (int k = 0; k < 8; ++k) { flick[size_t(x + k)] = a + (b - a) * float(k) / 8; flick[size_t(W + x + k)] = tip; } }
    std::array<float, 4> post{}; int posts = 0;   // the columns' middles, by their shafts on this frame
    for (int x = 0, y = std::clamp(120 + dy, 0, v.H - 1); x < v.W; ++x) if (Under(v.p, size_t(y) * v.W + x) == kColumn) { const int a = x; while (x < v.W && Under(v.p, size_t(y) * v.W + x) == kColumn) ++x; if (posts < 4) post[size_t(posts++)] = a == 0 ? float(x) - 23.5f : x == v.W ? float(a) + 22.5f : float(a + x - 1) / 2; }
    const auto cloth = [](F4 c) { c /= 255; return c * (1.25f - .25f * c); };
    Paint(v, Kinds(kStone, kMetal), [&](Brush& q, uint8_t part, const Rgb4&, const Rgb4& raw) {
        const int row = std::clamp(q.y - dy, 0, Vigil::kHigh - 1), at = std::clamp(q.x + shift, 0, W - 4); const size_t i = size_t(row) * W + at, w = size_t(std::min(row, F - 1)) * W + at; const F4 bright = Luma(raw), x = q.X(), gain = Load<F4>(flick.data() + at); Rgb4 o{};
        if (part == kFigure) {
            const F4 side = Min((Max(x - float(mid), 0) + Max(float(mid) - x, 0)) / 16, 1.2f), d = Clamp(bright / 60, .02f, 3), l = g.monk * (.22f + side * Root(side)) * d * (.8f + .2f * d) * gain * .55f, a = .0066f * d;
            return Print(v, {(l + a) * cloth(raw.r), (l * .52f + a) * cloth(raw.g), (l * .19f + a) * cloth(raw.b)});
        }
        if (part == kFloor) {
            const int j = std::clamp(row - F, 0, Vigil::kHigh - F - 1), own = std::clamp(q.x + Vigil::kFloorFrom + (534 - v.W) / 2 + int(std::lround(roll * (180 + 1.4167f * float(j)))), 0, Vigil::kFloorWide - 4); const size_t f = size_t(j) * Vigil::kFloorWide + own; F4 back;
            for (int k = 0; k < 4; ++k) back[k] = g.mirror[size_t(j) * W + size_t(std::clamp(at + k + g.waver[f + k], 0, W - 1))];
            const F4 det = Clamp((bright + 6) / (q.Around() + 6), .12f, 3); F4 shade = All(1);
            for (int k = 0; k < posts; ++k) { const F4 a = x - post[size_t(k)]; shade *= 1 - Step(24 + float(j) * .4f, 15, Max(a, 0) + Max(-a, 0)) * std::max(0.f, 1 - float(j) / 40) * .75f; }
            const F4 l = Load<F4>(g.pool.data() + size_t(j) * W + at) * det * Load<F4>(g.tint.data() + f) * shade * gain; const I4 red = raw.r > raw.g * 2.2f; back *= Load<F4>(g.streak.data() + f) * Clamp(det, .4f, 1.3f) * Pick(red, All(.02f), All(.26f)) * gain;
            o = {l * Pick(red, All(.190f), All(.085f)) + back, l * .52f * Pick(red, All(.014f), All(.072f)) + back * .5f, l * .19f * Pick(red, All(.016f), All(.060f)) + back * .165f};
        } else if (part == kSource || part == kClear) { const F4 l = Min(bright / 150, 1), n = l * l * (.8f + .2f * l) * .010f + .0012f; o = {n * .9f, n * .95f, n * 1.1f}; }
        else {
            const auto [gx, gy] = q.Slope(); F4 lx = Load<F4>(g.x.data() + w), ly = Load<F4>(g.y.data() + w), lz = Load<F4>(g.z.data() + w); const F4 plain = Load<F4>(q.Bright(q.y) + q.x), fine = .5f * bright + .5f * plain;
            if (part == kColumn) {
                F4 u = All(1); for (int k = 0; k < posts; ++k) { const F4 a = (x - post[size_t(k)]) / 19; u = Pick((a < 1.45f) & (a > -1.45f), a, u); }
                u = Clamp(u, -1, 1); const F4 au = Max(u, 0) + Max(-u, 0), det = Clamp((fine + 6) / (plain * .6f + 14), .12f, 3), rim = Max(au - .62f, 0), close_by = Max(Pick(u > 0, lx, -lx), 0) * gain * det;
                const F4 l = close_by * (.055f * Max(au - .35f, 0) + .16f * rim * Root(rim)) + .0012f * det; o = {l, l * .52f, l * .19f};
            } else {
                const F4 r = Clamp((fine + 4) / (q.Around() + 4), .15f, 2.2f), det = r * (.375f + .625f * r), lean = -1.125f / (q.Around() + 12), nx = gx * lean, ny = gy * lean, inv = Inverse(nx * nx + ny * ny + 1);
                const I4 gold = q.Is(kMetal); q.also = part == kMetal ? kStone : kMetal; const F4 e = Max(nx * lx + ny * ly + lz, 0) * inv * gain, k = det * (1 + Clamp(det - 1.12f, 0, 1.4f) * Pick(gold, All(2.4f), All(.25f))); const float d = float(130 - row) / 90, amb = .010f * std::exp(-d * d);
                o = {(e + amb * .8f) * k * Pick(gold, All(.24f), All(.125f)), (e * .52f + amb * .8f) * k * Pick(gold, All(.150f), All(.103f)), (e * .19f + amb) * k * Pick(gold, All(.048f), All(.082f))};
            }
        }
        const F4 air = Load<F4>(g.air.data() + i) * gain; o = {o.r + air, o.g + air * .54f, o.b + air * .22f};
        if (part != kColumn && row < F) if (const F4 a = Load<F4>(g.cover.data() + i); a[0] + a[1] + a[2] + a[3] > 0) {
            const F4 lick = Load<F4>(g.lick.data() + i), tip = Clamp(1 + lick * lick * Load<F4>(flick.data() + W + at), 0, 1.4f), k = 1 - a * Min(tip, 1); o = {o.r * k + Load<F4>(g.ink[0].data() + i) * tip, o.g * k + Load<F4>(g.ink[1].data() + i) * tip, o.b * k + Load<F4>(g.ink[2].data() + i) * tip}; }
        return Print(v, o);
    }, [&] { round.Run(1, [&](int) { Level(v, Kinds(kStone, kMetal, kFloor), v.w.spread); }); });
}
// Where every plane stands on the frame, by its trunks as drawn on it. The RAM's camera, some columns off and free where the
// wide picture's stops, only tells which trunk is which.
template <class Left> void Moor(Frame& f, const std::vector<ShapeBox>& boxes, bool narrow, Left&& left) {
    const auto look = [&](size_t plane, int guess, int reach) { int best = reach, at = guess; for (const ShapeBox& b : boxes) if (kShapes[b.shape].source == kPlanes[plane].art) for (const int home : kTrunks[plane]) if (const int off = std::abs(home - left(b) - guess); home && off < best) { best = off; at = home - left(b); } return at; };
    f.shift[5] = look(5, narrow ? f.cam + 65 : std::clamp(f.cam, 65, 798), 100); for (size_t p = 1; p < 5; ++p) f.shift[p] = look(p, int(std::lround(narrow ? kPlanes[p].pace * 65 + kPlanes[p].narrow * float(f.shift[5] - 65) : kPlanes[p].pace * float(f.shift[5]))), 12);
}
// The Living Forest 3, "the lanterns" (st3_forest.py; the user's choice of 21/12): no light but old lanterns, each hung on a
// trunk of its own plane and gliding with it, behind the nearer trunks; as its trunk's side goes behind another, it goes out.
inline void Forest(const View& v) {
    const Fittings& all = Ready(); const auto& hung = all.hung; const Grove& grove = all.grove; Load(v.w.film, v.f.light); const int W = v.W, H = v.H, dy = FirstRow(v.p, kFloor, 216) - 216; constexpr int R = Hung::kReach; const float t = float(v.f.tick);
    std::array<int, kBark> west; for (size_t p = 0; p < kBark; ++p) west[p] = std::clamp(v.f.shift[p] + Grove::kWest, 0, Grove::kWide - kWidest - 8);
    struct Trunk { int from, to; }; std::array<std::array<Trunk, 5>, kBark> trunks{}; std::array<size_t, kBark> many{};
    for (size_t p = 1; p < kBark; ++p) for (const int home : kTrunks[p]) if (const int a = home - v.f.shift[p]; home && a + kPlanes[p].width > 0 && a < W) trunks[p][many[p]++] = {a, a + kPlanes[p].width};
    // The bark goes on above the art, mirrored from what is under it, and the gaps among the bushes close: in upright strips.
    uint8_t* kinds = const_cast<uint8_t*>(v.p.mask); uint32_t* art = const_cast<uint32_t*>(v.raw);   // the caller made both for this pass alone
    const auto wood = [&](int strip) { const int x0 = strip * W / 4, x1 = (strip + 1) * W / 4;
        const auto name = [&](size_t i, uint8_t k) { kinds[i] = uint8_t(k << 4 | (kinds[i] & 15 ? k : 0)); }; std::array<uint8_t, kWidest> on{};
        const auto grow = [&](size_t p, int from, int to) { const Plane& l = kPlanes[p]; std::array<uint32_t, kWidest + 4> kept; kept.fill(0x2a2420); constexpr I4 own{0xf0, 0xf000, 0xf00000, int32_t(0xf0000000)}, unit{0x10, 0x1000, 0x100000, 0x10000000}, byte{0xff, 0xff00, 0xff0000, int32_t(0xff000000)};
            for (int row = l.high - 1; row >= 0; --row) { const int y = row + dy, under = l.high + (l.high - row) % 58 + dy; if (y < 0 || y >= H || under < 0 || under >= H) continue;
                uint32_t beside = 0; const size_t i = size_t(y) * W, u = size_t(under) * W;
                for (int x = from; x < to; x += 4) { const size_t some = size_t(std::min(4, to - x));   // a copy of a fixed size is no call
                    const auto four = [&](const uint8_t* p) { uint32_t m = 0; if (some == 4) std::memcpy(&m, p + x, 4); else std::memcpy(&m, p + x, some); return m; }; const auto pixels = [&](const uint32_t* p) { I4 c{}; if (some == 4) return Load<I4>(p + x); std::memcpy(&c, p + x, some * 4); return c; };
                    const I4 good = ((I4{} + int32_t(four(v.p.mask + u))) & own) == unit * l.kind, close_by = pixels(v.raw + u), last = Pick(good, close_by, Load<I4>(kept.data() + x)), bark = Pick(good, close_by, beside ? I4{} + int32_t(beside) : last); Store(kept.data() + x, last); for (int k = 0; k < 4; ++k) if (good[k]) beside = uint32_t(close_by[k]);
                    uint32_t m = four(kinds + i); const I4 was = (I4{} + int32_t(m)) & own; I4 free = was == unit * int(kClear); for (size_t q = 0; q <= p; ++q) free |= was == unit * int(kPlanes[q].kind);
                    if (!p) free &= ((I4{} + int32_t(four(on.data()))) & byte) != 0;
                    const I4 c = free & byte; const uint32_t to4 = uint32_t(c[0] | c[1] | c[2] | c[3]), shown = ((m & 0x0f0f0f0fu) + 0x7f7f7f7fu) >> 7 & 0x01010101u; if (!to4) continue;
                    m = (m & ~to4) | ((l.kind * 0x10101010u | l.kind * shown) & to4); const I4 now = Pick(free, bark, pixels(art + i)); if (some == 4) { std::memcpy(kinds + i + x, &m, 4); Store(art + i + x, now); } else { std::memcpy(kinds + i + x, &m, some); std::memcpy(art + i + x, &now, some * 4); } } } };
        // The farthest plane is trunks only where it shows between the boughs and the leaves; the rest of it is night.
        if (const int y = 118 + dy; y >= 0 && y < H) for (int x = x0; x < x1; ++x) on[size_t(x)] = v.p.mask[size_t(y) * W + x] >> 4 == kSource;
        for (int y = std::max(0, 96 + dy); y < std::min(H, 170 + dy); ++y) for (int x = x0; x < x1; ++x) if (const size_t i = size_t(y) * W + x; kinds[i] >> 4 == kSource && !on[size_t(x)]) name(i, kClear);
        grow(0, x0, x1); for (size_t p = 1; p < kBark; ++p) for (size_t k = 0; k < many[p]; ++k) grow(p, std::max(x0, trunks[p][k].from), std::min(x1, trunks[p][k].to));
        on.fill(0); for (int y = std::max(0, 165 + dy); y < std::min(H, 222 + dy); ++y) for (int x = x0; x < x1; ++x) { const size_t i = size_t(y) * W + x; const uint8_t k = kinds[i] >> 4; if (k == kStone) on[size_t(x)] = 1; else if ((k == kClear || k == kSource) && (on[size_t(x)] || y - dy > 180)) { name(i, kStone); art[i] = 0x080a06; } }
    };
    // The lanterns on the frame, far to near.
    struct Lit { const Hung* own; const Stamp* stamp; int edge, depth, top; float x, y, power, gain, cap, sill, lick; }; std::array<Lit, std::size(kLanterns)> lit; size_t lamps = 0;
    for (size_t k = 0; k < std::size(kLanterns); ++k) { const Lantern& l = kLanterns[k]; const Plane& p = kPlanes[l.layer]; const int from = l.home - v.f.shift[l.layer], edge = l.side > 0 ? from + p.width - 1 : from; if (edge < -R || edge >= W + R) continue;
        int seen = 0; const int deep = p.width / 3; for (int i = 0; i < deep; ++i) { const int x = edge - l.side * i; bool open = true; for (size_t q = l.layer + 1u; q < kBark; ++q) for (const int home : kTrunks[q]) { const int a = home - v.f.shift[q]; open &= !home || x < a || x >= a + kPlanes[q].width; } seen += open; }
        const float shown = Step(.1f, .7f, float(seen) / float(deep)); if (shown <= 0) continue;
        const float wave = Noise(t / 9, float(k) * 7.3f, 311, 2) - .5f; lit[lamps++] = {&hung[k], &kStamps[l.stamp], edge, l.layer, l.y, float(edge) + hung[k].x, hung[k].y, hung[k].power * shown * (1 + .12f * wave), shown, 1 / l.cap, 1 / l.sill, 1.4f * (Noise(t / 5, float(k) * 3.7f, 312, 2) - .62f)}; }
    std::array<float, kWidest + 24> pool{}; for (int x = 0; x < W + 16; x += 16) { for (size_t k = 0; k < lamps; ++k) { static constexpr float kOn[] = {0, .12f, .26f, .4f, .8f, 1.1f}; const float d = (float(x) - lit[k].x) / 52; pool[size_t(x)] += lit[k].power * std::exp(-d * d) * kOn[lit[k].depth]; }
        for (int i = 1; i < 16 && x; ++i) pool[size_t(x - 16 + i)] = pool[size_t(x - 16)] + (pool[size_t(x)] - pool[size_t(x - 16)]) * float(i) / 16; }
    // Their light on each plane, from the left and from the right, at every fourth column and row: only where the plane shows.
    const int w = ((W + 3) / 4 + 2 + 3) & ~3, h = (H + 3) / 4 + 1; v.w.beams.resize(size_t(w) * h * ((kBark + 1) * 8 + kBark + 1)); const auto cell = [&, beams = v.w.beams.data()](size_t plane, int j, int i) { return beams + ((plane * size_t(h) + size_t(j)) * size_t(w) + size_t(i)) * 8; };
    const auto misty = [&, fogs = cell(kBark + 1, 0, 0)](size_t plane, int j) { return fogs + (plane * size_t(h) + size_t(j)) * size_t(w); };   // the lit air before each plane; the last: before the bushes and the path
    struct Bark { B16 In(const uint8_t* m) const { const B16 k = Load<B16>(m) >> 4; return (B16)(k >= uint8_t(kFar)) | (B16)(k == uint8_t(kFloor)); } };
    const auto light = [&](int task) { const int j = task - 2; if (j < 0) return Level(v, Bark{}, j < -1 ? v.w.spread : v.w.broad, j < -1 ? 2 : 6);
        std::array<uint8_t, kWidest / 4 + 8> here{}; std::array<uint32_t, kWidest / 4 + 8> was{}; uint8_t any = 0;
        for (int y = std::max(0, j * 4 - 4); y < std::min(H, j * 4 + 4); ++y) for (int i = 0; i * 4 < W; ++i) { uint32_t m = 0; std::memcpy(&m, kinds + size_t(y) * W + i * 4, size_t(std::min(4, W - i * 4))); m = m >> 4 & 0x0f0f0f0f; if (m == was[size_t(i)]) continue; was[size_t(i)] = m; for (int k = 0; k < 4; ++k) here[size_t(i)] |= uint8_t(1u << kPlane[m >> 8 * k & 15]); }
        for (int i = w - 1; i > 0; --i) here[size_t(i)] |= here[size_t(i - 1)];
        for (int i = 0; i < w; ++i) any |= here[size_t(i)];
        const uint8_t hazy = any >> 7 ? any | 1 | 1 << kBark : any;   // the sky and the path have air too
        const float y = float(j * 4 - dy);
        const float deep = std::clamp(y / 4, 0.f, float(Hung::kDown) - 1.001f); const int line = int(deep); for (size_t p = 0; p <= kBark; ++p) if (hazy >> p & 1) std::fill_n(misty(p, j), w, 0.f);
        for (size_t k = 0; k < lamps; ++k) { const Lit& l = lit[k]; const float* close_by = l.own->air.data() + size_t(line) * Hung::kAcross; const float down = deep - float(line);   // its columns fall between ours
            const int off = l.edge - R, c0 = (off + 4 * kWidest) / 4 - kWidest, part = off - c0 * 4; const float share = float(part) / 4;
            for (int i = std::max(0, c0) & ~3; i < std::min(w, c0 + 2 * R / 4 + 1); i += 4) { F4 a{}; for (int n = 0; n < 4; ++n) { const int at = i + n - c0; if (at < 0 || at > 2 * R / 4) continue; const float *u = close_by + at, *b = u + Hung::kAcross; a[n] = (u[0] * (1 - share) + (at ? u[-1] : 0) * share) * (1 - down) + (b[0] * (1 - share) + (at ? b[-1] : 0) * share) * down; }
                a *= l.gain; for (int p = 0; p <= kBark; ++p) if (hazy >> p & 1) { float* to = misty(size_t(p), j) + i; Store(to, Load<F4>(to) + a * (p <= l.depth ? 1.f : .35f)); } } }
        for (size_t p = 0; p <= kBark; ++p) if (any >> p & 1) for (int i = 0; i < w; i += 4) { uint32_t need; std::memcpy(&need, here.data() + i, 4); if (!(need & 0x01010101u << p)) continue;
            const F4 X = float(i * 4) + F4{0, 4, 8, 12}; F4 a[3]{}, b[3]{};
            for (size_t k = 0; k < lamps; ++k) { const Lit& l = lit[k]; if (l.x < X[0] - 200 || l.x > X[3] + 200) continue;
                const F4 dx = l.x - X; const float up = l.y - y; if (p == kBark) { a[0] += l.power * 900 / (dx * dx + up * up + 700); continue; }
                const Plane &own = kPlanes[l.depth], &at = kPlanes[p]; const float dz = (at.z - own.z) * -26 + own.before; const F4 flat = dx * dx + dz * dz, d2 = flat + up * up, tilt = std::abs(up) / (Root<1>(flat) + 2);
                const F4 e = l.power * 1500 * (at.z < own.z - .6f ? .25f : 1.f) * (1 - (up > 0 ? .80f : .45f) * Step(.8f, 1.5f, tilt * (up > 0 ? l.cap : l.sill))) / ((d2 + 240) * (Root<1>(d2) + 1)), left = Pick(dx < 0, e, F4{}), right = e - left; const float face = std::abs(dz) * (at.z <= own.z + 1.4f ? 1.f : .75f);
                a[0] += left * dx; a[1] += left * up; a[2] += left * face; b[0] += right * dx; b[1] += right * up; b[2] += right * face; }
            float* to = cell(p, j, i); for (int k = 0; k < 4; ++k, to += 8) { Store(to, F4{a[0][k], a[1][k], a[2][k], 0}); Store(to + 4, F4{b[0][k], b[1][k], b[2][k], 0}); } } };
    std::array<float, kBark> dim; for (size_t p = 0; p < kBark; ++p) dim[p] = std::exp(-.13f * (kPlanes[p].z - 1));
    const size_t below = size_t(w) * 8; constexpr int B = Hung::kRim;
    std::array<uint16_t, Vigil::kHigh> rows{}; static_assert(std::size(kLanterns) <= 16); for (size_t k = 0; k < lamps; ++k) for (int y = std::max(0, lit[k].top + lit[k].stamp->top - B); y < std::min(Vigil::kHigh, lit[k].top + lit[k].stamp->top + lit[k].stamp->height + B); ++y) rows[size_t(y)] |= uint16_t(1u << k);
    Share first, second; Paint(v, kClear, [&](Brush& q, uint8_t part, const Rgb4&, const Rgb4& raw) {
        const int row = std::clamp(q.y - dy, 0, Vigil::kHigh - 1); const float y = float(row), fy = float(q.y % 4) / 4; const F4 bright = Luma(raw); constexpr F4 fx{.125f, .375f, .625f, .875f}; Rgb4 o; int depth = 9;
        const auto four = [&](const float* a) { return Load<F4>(a) * (1 - fy) + Load<F4>(a + below) * fy; };
        if (part == kFloor) { const F4 around = q.Around(), det = Clamp((bright + 6) / (around + 6), .12f, 3), lip = Step(0, 5, y - Load<F4>(grove.lip.data() + q.x + west[5])); q.Slope(); const F4 gy = (Load<F4>(q.down + q.x) - Load<F4>(q.up + q.x)) * 3 / (around + 12);
            const F4 l = det * (.12f + .88f * lip) * .070f * Clamp(1 + gy * 1.5f, .5f, 1.5f) * (Load<F4>(pool.data() + q.x) * (1.1f - .76f * Clamp01((y - 216) / 37)) + .012f); o = {l, l * .60f, l * .27f};
        } else if (part == kStone) { const float* a = cell(kBark, q.y / 4, q.x / 4); const float k = (four(a)[0] + four(a + 8)[0]) * .5f; const F4 d = Clamp(bright / 50, .05f, 2.6f), det = d * (.78f + .22f * d) * (row < 166 ? .4f : 1.f);
            const F4 l = det * (.80f + .20f * det) * .070f * k * grove.leaves[size_t(row)]; o = {l * .95f + det * .001f, l * .72f + det * .001f, l * .30f + det * .001f};
        } else if (part == kClear) { depth = 0; o = {All(.0016f), All(.0018f), All(.0022f)};
        } else { const size_t p = kPlane[part]; depth = int(p); const float* a = cell(p, q.y / 4, q.x / 4);
            const auto [gx, gy] = q.Slope(); const F4 around = q.Around(), lean = -1.5f / (around + 12), u = Clamp(Load<F4>(grove.across[p].data() + q.x + west[p]) * grove.swell[p][size_t(row)], -1, 1) * .95f, nz = Root<1>(Max(1 - u * u, .02f)), nx = u + gx * lean, ny = gy * lean, inv = Inverse<1>(nx * nx + ny * ny + nz * nz);
            const auto on = [&](F4 f, F4 to) { to = (to - f); return Max(nx * (f[0] + to[0] * fx) + ny * (f[1] + to[1] * fx) + nz * (f[2] + to[2] * fx), 0); }; const F4 e = (on(four(a), four(a + 8)) + on(four(a + 4), four(a + 12))) * inv * (y < 100 ? .6f + .4f * Clamp01((y - 40) / 60) : 1.f);
            const F4 r = Clamp((bright + 6) / (around + 6), .12f, 3); F4 det = p ? r * (.72f + .28f * r) : All(.8f); if (p >= 4 && row > 85) { const F4 f = Clamp((.5f * Load<F4>(q.mid + q.x) + .5f * around + 5) / (q.Broad() + 5), .3f, 1.9f); det *= f * Root<1>(f); }
            const F4 k = det * dim[p]; o = {(e + .012f) * k * .13f, (e * .50f + .016f) * k * .105f, (e * .17f + .022f) * k * .08f}; }
        const float* mist = misty(size_t(std::min(depth, kBark)), q.y / 4) + q.x / 4; const F4 fog = (mist[0] + (mist[1] - mist[0]) * fx) * (1 - fy) + (mist[w] + (mist[w + 1] - mist[w]) * fx) * fy; o = {o.r + fog, o.g + fog * .5f, o.b + fog * .17f};
        for (unsigned left = rows[size_t(row)]; left; left &= left - 1) { const Lit& l = lit[size_t(__builtin_ctz(left))]; const int sx = q.x - l.edge - l.stamp->left + B, sy = row - l.top - l.stamp->top + B; if (depth > l.depth || sx <= -4 || sx >= l.stamp->width + 2 * B) continue;
            const size_t i = size_t(sy) * size_t(l.own->wide) + size_t(sx + 4); const auto of = [i](const std::vector<float>& plane) { return Load<F4>(plane.data() + i); };
            const F4 bloom = of(l.own->bloom) * l.gain, lick = of(l.own->lick), tip = Clamp(1 + lick * lick * l.lick, 0, 1.4f) * l.gain, c = 1 - of(l.own->cover) * Min(tip, l.gain); o = {(o.r + bloom) * c + of(l.own->ink[0]) * tip, (o.g + bloom * .5f) * c + of(l.own->ink[1]) * tip, (o.b + bloom * .17f) * c + of(l.own->ink[2]) * tip}; }
        return Print(v, o);
    }, [&] { first.Run(4, wood); second.Run(h + 2, light); });
}
// The Armory A (st2_armory.py): the lava glows crimson and warms the walls; a glint on the blades.
inline void Armory(const View& v) {
    Spread(v, 18, kSource); MakeTone(v.w.tone[0], v.f.light, 1, {{0, {60, 0, 8}}, {55, {200, 20, 30}}, {110, {255, 150, 110}}});
    Paint(v, kSource, [&](Brush& q, uint8_t part, const Rgb4& now, const Rgb4& raw) {
        if (part == kSource) return At(v.w.tone[0], Luma(raw));
        const F4 h = Min(q.Around() * 1.7f, 1); const Rgb4 c = Lit(Mul(now, .8f), raw, 1, .25f, .2f, h * .45f);
        return part == kFloor ? c : Glow(v, c, 255, 190, 170, Clamp((q.Relief(0, -1) - .2f) * 2.5f, 0, 1) * (.15f + h) * .3f);
    });
}
// The Portal A (st2_portal.py): the vortex draws the pillars' and the stairs' edges in indigo and falls on the floor. The
// edges go up to the pillars' tops, past the vortex: over the black sky and the moon too (the user, 21/12).
inline void Portal(const View& v) {
    Spread(v, 16, kSource);
    Paint(v, Kinds(kSource, kClear, kDisc), [&](Brush& q, uint8_t part, const Rgb4& now, const Rgb4& raw) {
        if (part == kFloor) return Lit(now, raw, .25f, .25f, .9f, Curve(float(q.y), {{228, .8f}, {253, .2f}}));
        if (part != kStone) return now;
        const F4 e = Min(q.Rim(1, 0, 2) + q.Rim(-1, 0, 2) + q.Rim(0, -1, 2), 1);
        return Lit(Glow(v, now, 90, 80, 255, e * .55f), raw, .3f, .3f, 1.1f, Min(q.Around() * 1.4f, 1) * .45f);
    });
}
// Kahn's Arena A (st2_kahn.py): the moon's red on the crowd's and the roofs' edges; a wine sheen on the floor.
inline void Kahn(const View& v) {
    const int dy = FirstRow(v.p, kFloor, 212) - 212; const Kinds sky(kClear, kFar);
    Paint(v, sky, [&](Brush& q, uint8_t part, const Rgb4& now, const Rgb4& raw) {
        if (sky(part)) return now;
        const F4 n = q.Relief(0, -1);
        if (part == kFloor) return Glow(v, {now.r * .95f, now.g * .85f, now.b * .92f}, 120, 20, 40, Clamp((n - .1f) * 2, 0, 1) * .5f + Curve(float(q.y - dy), {{212, .25f}, {253, 0}}));
        const F4 e = Min(q.Rim(0, -1, 3) + q.Rim(1, 0, 2) * .6f + q.Rim(-1, 0, 2) * .6f, 1);
        return Lit(Glow(v, now, 230, 40, 50, e * .6f), raw, .5f, .08f, .12f, Max(n, 0) * .35f);
    });
}
// The Pit II A (st2_pit2.py), its fall and its bottom too: the moon's orange on the parapets and the rocks, a pool of light
// at each lantern. The moon stands still on the screen (column 331 in both cameras of the sheets).
inline void Pit2(const View& v) {
    const Kinds sky(kClear, kFar), source(kSource); struct Lamp { int from, to, low; }; std::array<Lamp, 8> lamps{}; size_t count = 0;
    std::array<int, kWidest> lows{}, pens{};   // a lantern: the columns that hold its pens, and its lowest one
    for (int y = 0; y < v.H; ++y) { const uint8_t* m = v.p.mask + size_t(y) * v.W; for (int x = 0; x < v.W; x += 16) {
        if (x + 16 <= v.W) { const I4 hit = (I4)source.In(m + x); if (!(hit[0] | hit[1] | hit[2] | hit[3])) continue; }
        for (int i = x; i < std::min(x + 16, v.W); ++i) if (m[i] >> 4 == kSource) { lows[size_t(i)] = y; ++pens[size_t(i)]; } } }
    for (int x = 0; x < v.W; ++x) {
        const int low = lows[size_t(x)]; if (pens[size_t(x)] < 2) continue;
        if (count && x - lamps[count - 1].to <= 4) { lamps[count - 1].to = x; lamps[count - 1].low = std::max(lamps[count - 1].low, low); } else if (count < lamps.size()) lamps[count++] = {x, x, low};
    }
    const float lx = float(331 - 267) / 534;
    Paint(v, sky, [&](Brush& q, uint8_t part, const Rgb4& now, const Rgb4& raw) {
        if (part != kStone && part != kFloor) return now;
        const Rgb4 c = Glow(v, Lit(now, raw, 1.3f, .7f, .3f, Max(q.Relief(lx, -1), 0) * .55f), 255, 140, 60, q.Rim(0, -1, 2) * .35f);
        F4 pool{}; bool any = false;
        for (size_t k = 0; k < count; ++k) {
            const float d = float(q.y - lamps[k].low - 9) / 18; if (d * d >= 9) continue;
            const F4 dx = (q.X() - float(lamps[k].from + lamps[k].to) / 2) / 26, r = dx * dx + d * d; for (int j = 0; j < 4; ++j) if (r[j] < 9) { pool[j] += std::exp(-r[j]); any = true; }
        }
        return any ? Lit(c, raw, 1.4f, .8f, .3f, Min(pool, 1) * .8f) : c;
    });
}
// The Wasteland B (st2_wasteland.py): two low suns, cyan and magenta, behind the skyline, their light on the ruins' two sides. The sky's
// plane stands still on the screen (0 columns over 422 of the camera's), and the suns with it: their halos are made once.
inline void Wasteland(const View& v) {
    const float x1 = float(261 - (534 - v.W) / 2), x2 = x1 + 190; const size_t n = size_t(v.W) * v.H; std::vector<float>& suns = v.w.suns;
    MakeTone(v.w.tone[0], v.f.light, 1, {{0, {14, 14, 26}}, {120, {70, 66, 90}}, {255, {170, 166, 190}}}); MakeTone(v.w.tone[1], v.f.light, 1, {{0, {8, 8, 14}}, {90, {46, 44, 62}}, {170, {104, 100, 122}}, {255, {200, 196, 214}}});
    if (v.w.sunsW != v.W || v.w.sunsH != v.H) {   // over the open sky, then over the clouds: each sun's
        const auto glow = [](float x, float y, float cx, float cy, float rx, float ry) { const float a = (x - cx) / rx, b = (y - cy) / ry, r = a * a + b * b; return r < 9 ? std::exp(-r) : 0.f; };
        suns.resize(n * 4 + 16); Rows(v.H, [&](int y) { for (int x = 0; x < v.W; ++x) { float* s = suns.data() + size_t(y) * v.W + x; const float fx = float(x), fy = float(y);
            s[0] = glow(fx, fy, x1, 92, 70, 40); s[n] = glow(fx, fy, x2, 104, 60, 34); s[n * 2] = glow(fx, fy, x1, 92, 90, 46); s[n * 3] = glow(fx, fy, x2, 104, 80, 40); } });
        v.w.sunsW = v.W; v.w.sunsH = v.H;
    }
    const auto disc = [](float x, float y, float cx, float cy, float r) { const float a = x - cx, b = y - cy, d = a * a + b * b; return d > (r + 1) * (r + 1) ? 0.f : Clamp01((r - std::sqrt(d)) / 1.5f + .5f); };
    Paint(v, kClear, [&](Brush& q, uint8_t part, const Rgb4& now, const Rgb4& raw) {
        if (part == kFloor) return Lit(Grade(now, .6f, .85f, .95f, .95f, 1.05f), raw, .275f, .902f, .941f, Max(q.Relief(-1, -1), 0) * .25f);
        if (part == kStone) {
            const Rgb4 c = Lit(Lit(At(v.w.tone[1], Luma(raw)), raw, .275f, .902f, .941f, Max(q.Relief(-1, -.4f), 0) * .8f), raw, .98f, .275f, .784f, Max(q.Relief(1, -.4f), 0) * .7f);
            return Glow(v, Glow(v, c, 70, 230, 240, q.Rim(-1, 0, 2) * .45f), 250, 70, 200, q.Rim(1, 0, 2) * .4f);
        }
        const bool open = part == kClear; const float t = Clamp01((float(q.y) - 20) / 180), l = v.f.light; const float* s = suns.data() + size_t(q.y) * v.W + q.x + (open ? 0 : n * 2);
        Rgb4 c = open ? Rgb4{All((4 + 36 * t) * l), All((6 + 14 * t) * l), All((14 + 36 * t) * l)} : At(v.w.tone[0], Luma(raw));
        c = Glow(v, Glow(v, c, 70, 230, 240, Load<F4>(s) * .5f), 250, 70, 200, Load<F4>(s + n) * .45f);
        const auto sun = [&](float cx, float cy, float r) { F4 a{}; if (std::abs(float(q.y) - cy) <= r + 1 && float(q.x + 3) >= cx - r - 1 && float(q.x) <= cx + r + 1) for (int k = 0; k < 4; ++k) a[k] = disc(float(q.x + k), float(q.y), cx, cy, r); return a; };
        const F4 a = sun(x1, 92, 13), b = sun(x2, 104, 9), k = 1 - Pick(a < b, b, a);
        return Glow(v, Glow(v, {c.r * k, c.g * k, c.b * k}, 220, 255, 255, a), 255, 200, 240, b);
    });
}

// The frame handed to the GPU's pass: the scenery's arcade colours and layers. What is not known (no owner under it) takes its neighbour's.
inline constexpr unsigned kUnderCeiling = 128;   // the HUD strip's last row while the Tomb's ceiling shows
inline constexpr unsigned kStray = 4;   // the picture's first lines: a few pixels there borrow the scenery's palettes for a frame
inline void Hand(const Frame& f, const Planes& p, const uint32_t* raw, mk5stage::StagePass& s) {
    const size_t n = size_t(p.width) * p.height; s.arena = mk5stage::kStages2 + unsigned(f.stage); s.world = p.world; s.tick = f.tick; s.wall = 0; s.light = s.fade = f.light;
    const bool pool = f.stage == Stage::deadpool, tomb = f.stage == Stage::tomb; if (f.stage != Stage::wasteland) s.world += f.was - f.cam;   // the page shown was drawn with the camera of the frame before
    const int rest = pool ? 176 : tomb ? 203 : f.stage == Stage::tower ? 181 : f.stage == Stage::armory ? 192 : f.stage == Stage::portal || f.stage == Stage::kahn ? 212 : f.stage == Stage::lair ? 156 : 210;
    constexpr unsigned top = 120; Planes low = p; low.mask += size_t(top) * p.width; low.height -= top;   // a flashing letter borrows the acid's palette, up there, and a few pixels of the first line the floor's, for a frame
    const int floor = FirstRow(low, pool ? kLitL : kFloorL, -1); s.fall = floor < 0 ? 0 : int(top) + floor - rest;   // the acid's first row, or the floor's
    if (tomb && floor < 0) { Planes tops = p; tops.mask += size_t(kStray) * p.width; tops.height -= kStray; s.fall = int(kStray) + FirstRow(tops, kMidL, 77 - int(kStray)) - 77; }   // under its ceiling no floor is seen: the columns' tops
    if (f.stage == Stage::forest) {   // the brush's last row: how much of the path shows under it changes as the camera goes
        int y = int(p.height); for (Planes row = p; row.height = 1, y > 0; --y) if (row.mask = p.mask + size_t(y - 1) * p.width; FirstRow(row, kMidL, -1) == 0) break;
        s.fall = y ? y - 220 : 0;
    }
    if (f.stage == Stage::pit2) {   // the bridge's back edge: the lanterns and the teeth stand over it, so the first row it fills by two thirds
        unsigned y = 20; for (; y < p.height; ++y) { unsigned on = 0; for (unsigned x = 0; x < p.width; ++x) { const uint8_t k = p.mask[size_t(y) * p.width + x] >> 4; on += k == kWallL || k == kFloorL; } if (on > p.width * 2 / 3) break; }
        const int moved = y < p.height ? int(y) - rest : -int(p.height); const bool up = moved < -6; s.fall = up ? 0 : moved; s.wall = up ? moved : 0;   // somebody falls: the bridge alone goes up, what is far stays
    }
    const size_t ground = f.stage == Stage::forest ? size_t(200) * p.width : pool || tomb ? size_t(std::max(0, rest + s.fall - (tomb ? 20 : 0))) * p.width : n;   // no floor layer in the Dead Pool, a wall behind the Tomb's: a shadow falls on what is from here on, a letter's edge is above
    // Leaving a fight, the game copies the HUD's strip over the page: a window off the arcade's would show it twice. That HUD is still: its rows stay (under the Tomb's ceiling the strip lies lower).
    const size_t first = f.left && s.kinds.size() == n ? (tomb && s.fall > 0 ? kUnderCeiling : 56) * size_t(p.width) : 0, ceiling = tomb ? size_t(std::max(0, s.fall)) * p.width : 0; s.colours.resize(n); s.kinds.resize(n); bool own = false;
    for (size_t i = first; i < n; ++i) {
        const uint8_t shown = p.mask[i] & 15; uint8_t k = p.mask[i] >> 4; if (k == kShadeL) k = 0; uint32_t c = raw[i] & 0xffffff; own |= k && k != kSkyL && k != kMoonL && k != kSolidL;
        if (k == kSkyL && i < ceiling) { k = kWallL; c = 0; }   // the ceiling's art ends before a wide window does: a dark hollow, no sky
        if (k == kSkyL && f.stage == Stage::kahn && i >= size_t(std::max(0, 120 + s.fall)) * p.width) k = 0;   // a hole in the crowd's art or in a slab's, no sky
        if (!k && i) { const size_t from = i % p.width || i < p.width ? i - 1 : i - p.width; k = s.kinds[from] & 15; c = s.colours[from]; }
        s.kinds[i] = uint8_t(k | (shown == kShadeL && (k == kFloorL || i >= ground) ? mk5stage::kStageShadow : (!shown || shown == kShadeL) && !(p.covered && p.covered[i]) ? mk5stage::kStageFront : 0)); s.colours[i] = c;
    }
    if (f.fresh) { s.light = s.fade = 0; for (uint8_t& k : s.kinds) k &= 15; }   // the page shown is still the screen before, in the stage's palettes: one dark frame, no flash
    if (!own) s.arena = 0;   // nothing of the stage: another screen (the continue one), while the game still names it
}
inline void Apply(const Frame& f, const Planes& p, const uint32_t* raw, Work& w) {
    if (f.gpu && f.held && w.stage.arena && w.stage.kinds.size() == size_t(p.width) * p.height) {
        if (f.wait) w.strip.assign(raw, raw + w.stage.kinds.size());   // the game's page, its fighters 67 columns off in a wide window: what differs from it later is the next screen
        else if (w.strip.empty() && f.stage == Stage::tomb && w.stage.fall > 0) w.strip.assign(raw, raw + kUnderCeiling * p.width);   // that strip is no next screen
        if (f.stage == Stage::tower || f.stage == Stage::forest || f.stage == Stage::armory || f.stage == Stage::portal || f.stage == Stage::kahn || f.stage == Stage::pit2 || f.stage == Stage::lair) {   // one more page comes, bits of the scenery out of place: the last good one stays, the next screen's own pixels over it
            const size_t n = w.stage.kinds.size(); if (w.strip.empty()) w.strip.assign(raw, raw + n);
            w.stage.tick = f.tick; size_t other = 0; for (size_t i = 0; i < n; ++i) other += raw[i] != w.strip[i];
            for (size_t i = 0; i < n; ++i) if (const uint8_t k = p.mask[i] & 15; k && k != kShadeL) w.stage.kinds[i] &= uint8_t(~mk5stage::kStageFront);   // where the game has wiped blood or letters off: the painted scenery, not the arcade's
            if (!f.wait && other > n / 24) for (size_t i = 0; i < n; ++i) if (const uint8_t k = p.mask[i] & 15; (!k || k == kShadeL) && raw[i] != w.strip[i]) w.stage.kinds[i] |= mk5stage::kStageFront;   // the continue's doors: they close over the painted scenery
            return;
        }
        w.stage.tick = f.tick;
        for (size_t i = 0; i < w.stage.kinds.size(); ++i) {
            if (const uint8_t k = p.mask[i] & 15; k && k != kShadeL) w.stage.kinds[i] &= uint8_t(~mk5stage::kStageFront);   // its palettes may go first: still the painted scenery
            else if (!f.wait && (raw[i] & 0xffffff) != w.stage.colours[i] && (i >= w.strip.size() || raw[i] != w.strip[i])) w.stage.kinds[i] |= mk5stage::kStageFront;   // the next screen, drawn over it bit by bit
        }
        return;
    }
    w.strip.clear(); w.stage.arena = 0; if (f.gpu) { Hand(f, p, raw, w.stage); return; }
    if (p.width > unsigned(kWidest)) return;
    const View v{f, p, raw, w, int(p.width), int(p.height)};
    switch (f.stage) {
        case Stage::deadpool: DeadPool(v); break; case Stage::tomb: Tomb(v); break; case Stage::wasteland: Wasteland(v); break; case Stage::tower: Tower(v); break; case Stage::forest: Forest(v); break;
        case Stage::armory: Armory(v); break; case Stage::portal: Portal(v); break; case Stage::kahn: Kahn(v); break; case Stage::pit2: Pit2(v); break; default: break;
    }
}
}  // namespace mk2art
