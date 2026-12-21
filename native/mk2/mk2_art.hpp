#pragma once
#include "../include/mk5_art.hpp"
#include "../include/mk5_look23.hpp"
#include <cstring>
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
enum class Stage : uint8_t { none, deadpool, tomb, wasteland, tower, forest, armory, portal, kahn, pit2, count };   // appended only: MK2_DARK_STAGES' bit is Stage - 1
constexpr uint32_t kAll = (1u << (unsigned(Stage::count) - 1)) - 1;
// A pixel's kind, a nibble. kStone: any scenery the table does not name.
enum Part : uint8_t { kOut, kClear, kStone, kFloor, kSource, kFar, kMetal, kChain, kDisc };
struct Fact { Stage stage; uint32_t palette; Part part; uint64_t indices = 0; };   // indices: a mask over 0..63 (0: every index)
inline constexpr Fact kFacts[] = {
    {Stage::deadpool, 0xffab68f0, kFloor}, {Stage::deadpool, 0xffb13120, kChain},
    {Stage::tomb, 0xffab7110, kSource}, {Stage::tomb, 0xffab6d00, kSource}, {Stage::tomb, 0xffab7520, kFar},
    {Stage::wasteland, 0xffaba3c0, kFar, Span(1, 28) | Bits({39})}, {Stage::wasteland, 0xffaba700, kFloor}, {Stage::wasteland, 0xffab9fb0, kFloor},
    {Stage::tower, 0xffafe9b0, kSource}, {Stage::tower, 0xffab9260, kMetal},
    {Stage::forest, 0xffabb2d0, kSource}, {Stage::forest, 0xffabaec0, kFloor}, {Stage::forest, 0xffabd040, kFloor}, {Stage::forest, 0xffabc840, kFloor},
    {Stage::armory, 0xffabdfa0, kFar}, {Stage::armory, 0xffaf9f30, kSource}, {Stage::armory, 0xffabf190, kSource},
    {Stage::portal, 0xffac1920, kSource}, {Stage::portal, 0xffab7110, kSource}, {Stage::portal, 0xffab7520, kSource}, {Stage::portal, 0xffac1d30, kSource}, {Stage::portal, 0xffac2960, kDisc},
    {Stage::kahn, 0xffac2df0, kFar}, {Stage::kahn, 0xffac5160, kFar},
    {Stage::pit2, 0xffac1230, kDisc}, {Stage::pit2, 0xffac13f0, kFar}, {Stage::pit2, 0xffac0a50, kFar}, {Stage::pit2, 0xffafa220, kSource}, {Stage::pit2, 0xffafa110, kSource}};
// Scenery palettes the game loads with the figures' (the forest's far brush, Portal's stairs, Kahn's crowd, the Pit II's
// spikes, the Tomb's ceiling). The figures themselves (Kahn on his throne, his captive, the monks) stay as they are.
inline constexpr uint32_t kLowScenery[] = {0xffaf9bd0, 0xffafae00, 0xffafa9f0, 0xffafc270, 0xffafc670};
inline Part OfPalette(Stage stage, uint32_t palette, unsigned index) {
    for (const Fact& f : kFacts) if (f.stage == stage && f.palette == palette && (!f.indices || (index < 64 && f.indices >> index & 1))) return f.part;
    const unsigned page = palette >> 16;
    if (page == 0xffa0) return kFloor;
    if (page >= 0xffab && palette < 0xffadc000) return kStone;   // above them figures' (a fighter's 0xffade110)
    for (const uint32_t p : kLowScenery) if (p == palette) return kStone;
    return kOut;
}
// Arenas no look has the key of: the Dead Pool (its floor) and the Pit II's bottom (the fall drops the arena's palettes).
struct Key { Stage stage; uint32_t palette; };
inline constexpr Key kKeys[] = {{Stage::deadpool, 0xffab68f0}, {Stage::pit2, 0xffafc270}};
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
    {Stage::armory, kSource, 0x593c4ec, 108, 36, 0x6380}, {Stage::armory, kSource, 0x5941526, 68, 141, 0x6880}};
struct ShapeBox { int16_t left = 0; uint16_t top = 0; uint8_t shape = 0; bool flip_x = false, flip_y = false; 
    bool operator==(const ShapeBox& o) const { return left == o.left && top == o.top && shape == o.shape && flip_x == o.flip_x && flip_y == o.flip_y; } };
using ShapePages = std::array<std::vector<ShapeBox>, 2>;   // the draws on each page since its build began
using Shapes = std::array<std::array<std::vector<uint8_t>, 2>, std::size(kShapes)>;   // 255 where one draws, by the user's ROM, as it is and mirrored (a cache)
constexpr size_t kMostShapes = 32;   // a page never rebuilt keeps at most these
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
constexpr uint16_t kClearPen = 0x003f;   // the page clear's: slot 0, index 63
// One frame's facts (a cache of the RAM, read with the look; not state).
struct Frame {
    Stage stage = Stage::none;
    std::array<uint32_t, 128> palette{};
    std::vector<uint8_t> parts;   // by pen
    int cam = 0; float light = 1;   // light: the scenery's own fade (its slots' palettes against the ROM's)
    // An anchor's columns on the presented frame, found by its draw's box (the Tower's window: first and last).
    int from = INT_MIN, to = INT_MIN;
    explicit operator bool() const { return stage != Stage::none; }
    uint8_t Of(uint16_t pen) const { return parts[pen & 0x7fff]; }
    uint8_t Booked(uint32_t pointer, unsigned index) const { return OfPalette(stage, pointer, index); }   // a pen the wide layer booked
};
// f is reused from frame to frame: a slot's 256 parts are made only when its palette changes.
template <class Pointer, class Rom, class Ram> void Read(Frame& f, Stage stage, Pointer&& pointer, Rom&& rom, Ram&& ram, int cam) {
    if (stage != f.stage || f.parts.empty()) { f.parts.assign(0x8000, kOut); f.palette.fill(0); f.stage = stage; }
    f.cam = cam; f.light = 1; f.from = f.to = INT_MIN; if (!f) return;
    unsigned was = 0, now = 0;
    for (unsigned s = 0; s < 128; ++s) {
        const uint32_t p = pointer(s);
        if (p != f.palette[s]) { f.palette[s] = p; for (unsigned k = 0; k < 256; ++k) f.parts[s * 256 + k] = uint8_t(p ? OfPalette(stage, p, k) : kOut); }
        if (!p || !f.parts[s * 256 + 1]) continue;
        const unsigned count = std::min(unsigned(rom(p)), 256u);
        for (unsigned k = 0; k < count; ++k) { was += mk5look::Sum(rom(p + 16 + 16 * k)); now += mk5look::Sum(ram(s * 256 + k)); }
    }
    f.parts[kClearPen] = kClear;
    if (was) f.light = std::min(1.f, float(now) / float(was));
}

inline float Clamp01(float v) { return std::clamp(v, 0.f, 1.f); }
struct Work { std::vector<float> spread, suns; int sunsW = 0, sunsH = 0; std::array<Tone, 2> tone; };
// raw: the arcade's colours of the scenery, a fighter over it or not.
struct View { const Frame& f; const Planes& p; const uint32_t* raw; Work& w; int W, H; };
constexpr int kWidest = 640;
inline F4 Pick(I4 m, F4 a, F4 b) { return (F4)(((I4)a & m) | ((I4)b & ~m)); }
inline I4 Pick(I4 m, I4 a, I4 b) { return (a & m) | (b & ~m); }
inline F4 All(float v) { return F4{v, v, v, v}; }
inline F4 Min(F4 a, float b) { return Pick(a > b, All(b), a); }
inline F4 Max(F4 a, float b) { return Pick(a < b, All(b), a); }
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
// How much of a source lies around a pixel (the sheets' gaussian of a mask, its rows from `rows` on left out), kept at a
// quarter of the size: it has no detail. On the game's thread: less than waking the others.
inline int Stride(int W) { return ((W + 3) / 4 + 3) & ~3; }
inline void Spread(const View& v, float sigma, Kinds in, int rows = INT_MAX) {
    const int W = v.W, w = (W + 3) / 4, h = (v.H + 3) / 4, S = Stride(W), r = std::max(1, int(sigma * .75f)); std::vector<float>& t = v.w.spread; t.resize(size_t(S) * h * 2); float* a = t.data(); float* b = a + size_t(S) * h;
    std::array<float, 32> k{}; float sum = 0; for (int i = 0; i <= r; ++i) { k[size_t(i)] = std::exp(-float(i * i) * 8 / (sigma * sigma)); sum += k[size_t(i)] * (i ? 2.f : 1.f); }
    const auto fold = [](int i, int n) { return i < 0 ? -1 - i : i >= n ? 2 * n - 1 - i : i; };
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
// Where a thread is, four pixels from column x of row y, and the few rows it keeps, each made when first asked for.
struct Brush {
    const View& v; const Kinds behind; int x = 0, y = 0; bool sloped = false, spread = false, rims = false, rim = false; float share = 0;
    const float *up = nullptr, *mid = nullptr, *down = nullptr, *above = nullptr, *below = nullptr;
    struct Line { int row = -1; std::array<float, kWidest + 16> at{}; }; std::array<Line, 5> smooth; std::array<Line, 3> luma; std::array<Line, 2> wide; std::array<float, kWidest + 16> work{}; std::array<uint8_t, kWidest + 16> close{};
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
    // Spread's field at the pixels: a cell's middle is 1.5 columns in.
    const float* Wide(int j) {
        Line& l = wide[size_t(j % 2)]; float* o = l.at.data(); if (l.row == j) return o;
        l.row = j; const int w = (v.W + 3) / 4; const float* t = v.w.spread.data() + size_t(j) * Stride(v.W); const F4 u{.125f, .375f, .625f, .875f};
        o[0] = o[1] = t[0]; for (int i = 0; i < w - 1; ++i) Store(o + 4 * i + 2, t[i] * (1 - u) + t[i + 1] * u); Store(o + 4 * w - 2, All(t[w - 1])); return o;
    }
    F4 Around() {
        if (!spread) { const int h = (v.H + 3) / 4; const float fy = std::clamp((float(y) - 1.5f) / 4, 0.f, float(h - 1)); const int j = std::min(int(fy), h - 2); above = Wide(j); below = Wide(j + 1); share = fy - float(j); spread = true; }
        return Load<F4>(above + x) * (1 - share) + Load<F4>(below + x) * share;
    }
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
    F4 X() const { return float(x) + F4{0, 1, 2, 3}; }
};
// pixel(brush, part, today's colours, the arcade's) -> the new ones, over every scenery pixel, a row at a time shared out
// among the threads in one go; where the four are of several kinds, once for each. behind: what the rims are drawn against.
template <class Pixel> void Paint(const View& v, Kinds behind, Pixel&& pixel) {
    std::atomic<int> next{0}; const I4 low{0xf, 0xf00, 0xf0000, 0xf000000}, high = low << 4;
    mk5stage::ForRows(mk5stage::kBands, [&](unsigned) { Brush q(v, behind);
        for (int from; (from = next.fetch_add(8)) < v.H;) for (int y = from; y < std::min(from + 8, v.H); ++y) { q.Row(y);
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
                    out = Pick(lane, Pack(pixel(q, uint8_t(kind), now, raw)), out); kinds = left;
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

// The Living Forest A (st2_forest.py): the red behind the trees lights their edges; moss on the ground.
inline void Forest(const View& v) {
    const Kinds red(kClear, kSource); Spread(v, 14, red);
    MakeTone(v.w.tone[0], v.f.light, 1, {{0, {4, 8, 4}}, {60, {20, 34, 16}}, {140, {54, 72, 40}}, {255, {130, 150, 100}}});
    Paint(v, red, [&](Brush& q, uint8_t part, const Rgb4& now, const Rgb4& raw) {
        if (red(part)) return now;
        if (part == kFloor) return At(v.w.tone[0], Luma(raw));
        const F4 k = .85f + .5f * Clamp(q.Relief(0, -1), -.4f, 1); Rgb4 c{now.r * k, now.g * k, now.b * k};
        if (q.y > 60) c = Lit(c, raw, 1.4f, .25f, .12f, Min(q.Rim(1, 0, 2) + q.Rim(-1, 0, 2), 1) * .9f);
        return Lit(c, raw, .6f, .08f, .05f, Min(q.Around() * 1.5f, 1) * .5f);
    });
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
// The Tower A (st2_tower.py): the window's moonlight lies on the floor, the gold near it shines.
inline void Tower(const View& v) {
    const int dy = FirstRow(v.p, kFloor, 181) - 181, from = v.f.from, to = v.f.to; const bool seen = from != INT_MIN; const float wide = float(to - from) * .55f, mid = float(from + to) / 2;
    const Kinds window(kSource, kClear);
    Paint(v, window, [&](Brush& q, uint8_t part, const Rgb4& now, const Rgb4& raw) {
        Rgb4 c = Mul(now, .94f); if (!seen) return c;
        const float row = float(q.y - dy); const F4 x = q.X();
        if (part == kFloor) { const float t = Clamp01((row - 181) / 72); const F4 a = x - (float(from) - wide * t), b = float(to) + wide * t - x, pool = Clamp(Pick(b < a, b, a) / 10, 0, 1); return Lit(c, raw, .45f, .62f, 1, pool * Curve(row, {{181, .3f}, {190, 1}, {253, .5f}}) * .9f); }
        if (window(part)) return c;
        if (part == kMetal) { const float d = (row - 100) / 90; const F4 dx = (x - mid) / 150, r = -dx * dx - d * d, g{std::exp(r[0]), std::exp(r[1]), std::exp(r[2]), std::exp(r[3])}; c = Lit(c, raw, .9f, .7f, .35f, g * (.25f + Max(q.Relief(0, -1), 0)) * .55f); }
        if (row >= 181 || q.x + 3 < from - 3 || q.x > to + 3) return c;
        return Glow(v, c, 110, 140, 200, Pick((x >= float(from - 3)) & (x <= float(to + 3)), (q.Rim(1, 0, 2) + q.Rim(-1, 0, 2)) * .3f, F4{}));
    });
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

inline void Apply(const Frame& f, const Planes& p, const uint32_t* raw, Work& w) {
    if (p.width > unsigned(kWidest)) return;
    const View v{f, p, raw, w, int(p.width), int(p.height)};
    switch (f.stage) {
        case Stage::deadpool: DeadPool(v); break; case Stage::tomb: Tomb(v); break; case Stage::wasteland: Wasteland(v); break; case Stage::tower: Tower(v); break; case Stage::forest: Forest(v); break;
        case Stage::armory: Armory(v); break; case Stage::portal: Portal(v); break; case Stage::kahn: Kahn(v); break; case Stage::pit2: Pit2(v); break; default: break;
    }
}
}  // namespace mk2art
