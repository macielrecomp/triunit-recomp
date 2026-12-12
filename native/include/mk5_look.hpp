#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <vector>
// MK1 Remastered stage looks (approved by the user on sheets, 06/12/2026; docs: the plan of 2026-12-06): a new sky over
// The Courtyard (sunset), Palace Gates (rain) and the Throne Room's windows (starry night), a silver moon over The Pit,
// red eyes and blood over the lair. Only the Remastered presentation (Mk5Scanout with a presentation); the game's
// state and the Original raster never change. A pixel's class comes from its pen: the ROM palette its slot holds and
// its colour index, under the arena's key palette (address-only facts of MK1 L5.0, recovered locally from the user's
// ROM; no colour of the ROM is kept here). The colours are this project's art direction, the sheets' panels; each look
// follows the game's fades (the live colour, or the slot's fade for the constant terms), so a fade to black stays black.
namespace mk5look {
enum class Arena : uint8_t { none, courtyard, palace, pit, throne, lair };
enum Class : uint8_t { kPlain, kSky, kMountain, kCloud, kMoon, kGlass, kEye, kChain, kTunnel };
// An arena: a palette held only while it is on screen (the fights, the round's start and end, the attract's demos).
struct Key { uint32_t palette; Arena arena; };
inline constexpr Key kKeys[] = {{0xffe854c0, Arena::courtyard}, {0xffea8d10, Arena::palace}, {0xffe8c440, Arena::pit},
                                {0xffea6dc0, Arena::throne}, {0xffe953f0, Arena::lair}};
// A class: the slot's ROM palette and its indices (mask over 0..63; 0: every index). The sky is the page clear's pen
// (slot 0, index 63: FillXY's 0x003f) and, in The Pit, the sky's colour inside the mountains' art.
struct Rule { Arena arena; uint32_t palette; Class cls; uint64_t indices; };
inline constexpr uint64_t kSkyPen = uint64_t(1) << 63;
inline constexpr Rule kRules[] = {
    {Arena::courtyard, 0xffe9f870, kSky, kSkyPen}, {Arena::courtyard, 0xffe848a0, kMountain, 0},
    {Arena::palace, 0xffe9f870, kSky, kSkyPen}, {Arena::palace, 0xffe848a0, kMountain, 0}, {Arena::palace, 0xffea8d10, kCloud, 0},
    {Arena::pit, 0xffe9f870, kSky, kSkyPen}, {Arena::pit, 0xffea9940, kSky, (1ull << 13) | (1ull << 17) | (1ull << 18) | (1ull << 22) | (1ull << 25)},
    {Arena::pit, 0xffea9120, kMoon, 0}, {Arena::pit, 0xffea9530, kCloud, 0},
    {Arena::throne, 0xffe9f870, kSky, kSkyPen}, {Arena::throne, 0xffe848a0, kGlass, 0},   // the mountains seen through the windows
    {Arena::lair, 0xffeaa470, kEye, 0}, {Arena::lair, 0xffe945e0, kChain, 0},
    {Arena::lair, 0xffe94e10, kTunnel, 0},   // the tunnel and the skeleton: the eyes' glow lands on its black
};
// The panels' colours (stages.py of the approved sheets).
struct Stop { float at, r, g, b; };
struct Tint { float mul[3], add[3], sat; };
inline constexpr Stop kSunset[] = {{0, 48, 30, 78}, {.22f, 112, 50, 98}, {.42f, 222, 108, 82}, {.58f, 250, 178, 110}, {1, 250, 178, 110}};
inline constexpr Stop kRain[] = {{0, 70, 80, 90}, {.5f, 140, 150, 154}, {1, 164, 170, 172}};
inline constexpr Stop kNight[] = {{0, 6, 8, 30}, {.5f, 16, 22, 60}, {1, 30, 40, 86}};
inline constexpr Tint kDusk{{.55f, .42f, .62f}, {18, 6, 22}, .6f};          // Courtyard A: the mountains in purple silhouette
inline constexpr Tint kMist{{.75f, .8f, .82f}, {30, 32, 34}, .3f};          // Palace B: cold mist on the mountains
inline constexpr Tint kStorm{{.6f, .64f, .68f}, {0, 0, 0}, .3f};            // Palace B: the clouds
inline constexpr Tint kSilver{{1.15f, 1.16f, 1.2f}, {7, 8, 11}, 1};         // Pit B2: silver(.5)'s moon
inline constexpr Tint kPane{{.35f, .45f, .85f}, {4, 4, 14}, 1};             // Throne A: the panes darkened

inline constexpr Tint kMoonlit{{1.3f, 1.3f, 1.275f}, {4, 4, 4}, 1};        // Pit B2: the clouds' edges near the moon
// The looks by place: the boxes of the arts they need, drawn on each page since its build began (Mk5LiveVideo::LookPage
// at the builder, after the page clear; Look at each DMA). Address-only facts of MK1 L5.0: the moon of The Pit (its halo
// and the clouds near it), the chain and run under each shackle of the lair (the blood), the tunnel's eyes (their glow).
enum ArtKind : uint8_t { kMoonArt, kChainArt, kEyeArt };
struct ArtFact { uint32_t source; uint16_t width, height; ArtKind kind; };   // width, height 0: any size
inline constexpr ArtFact kArts[] = {{0x259db40, 77, 74, kMoonArt}, {0x29266f4, 24, 60, kChainArt},
                                    {0x26049ce, 0, 0, kEyeArt}, {0x2604a0a, 0, 0, kEyeArt}};
inline int FindArt(uint32_t source, unsigned width, unsigned height) {
    for (const ArtFact& a : kArts) if (a.source == source && (!a.width || (a.width == width && a.height == height))) return a.kind;
    return -1;
}
// A draw's whole art box in VRAM (mk5draw::ArtCorner: the column signed, the row with its page) and its flips.
struct Box {
    int16_t left = 0; uint16_t top = 0, width = 0, height = 0; uint8_t kind = 0; bool flip_x = false, flip_y = false;
    bool operator==(const Box& o) const { return left == o.left && top == o.top && width == o.width && height == o.height && kind == o.kind && flip_x == o.flip_x && flip_y == o.flip_y; }
    static int Wrap(int d) { return ((d + 256) & 511) - 256; }
    int Dx(unsigned column) const { return Wrap(int(column) - left); }   // from the box's left column (unflipped)
    int Dy(unsigned line) const { return Wrap(int(line) - int(top)); }
    // The art's column and row at a VRAM column and line, -1 outside the box.
    int Col(unsigned column) const { const int d = Dx(column); return d < 0 || d >= width ? -1 : flip_x ? width - 1 - d : d; }
    int Row(unsigned line) const { const int d = Dy(line); return d < 0 || d >= height ? -1 : flip_y ? height - 1 - d : d; }
    template <class A> friend void Fields(A& a, Box& b) { a(b.left, b.top, b.width, b.height, b.kind, b.flip_x, b.flip_y); }
};
inline constexpr size_t kMostBoxes = 48;   // a page never rebuilt keeps at most these
inline constexpr int kGlowReach = 3;       // the eyes' glow: the pixels around an eye it reaches (1x)
using Boxes = std::array<std::vector<Box>, 2>;

inline unsigned Sum(uint16_t c) { return (c >> 10 & 31) + (c >> 5 & 31) + (c & 31); }
inline uint32_t Pack(float r, float g, float b) {
    const auto c = [](float v) { return uint32_t(std::clamp(v, 0.f, 255.f) + .5f); };
    return c(r) << 16 | c(g) << 8 | c(b);
}
// A vertical gradient at a frame row (the sheets' rows over the 4x frame, sampled at the 1x row's centre), times gain.
template <size_t N> uint32_t Gradient(const Stop (&s)[N], unsigned row, unsigned height, float gain) {
    const float t = std::clamp((4.f * float(row) + 1.5f) / (4.f * float(height) - 1.f), 0.f, 1.f);
    size_t k = 0; while (k + 2 < N && t > s[k + 1].at) ++k;
    const float u = s[k + 1].at > s[k].at ? std::clamp((t - s[k].at) / (s[k + 1].at - s[k].at), 0.f, 1.f) : 0.f;
    const auto lerp = [&](float a, float b) { return (a + (b - a) * u) * gain; };
    return Pack(lerp(s[k].r, s[k + 1].r), lerp(s[k].g, s[k + 1].g), lerp(s[k].b, s[k + 1].b));
}
// tint() of the sheets on a live colour; the constant term follows the slot's fade (gain).
inline uint32_t Apply(const Tint& t, uint32_t rgb, float gain) {
    const float c[3] = {float(rgb >> 16 & 255), float(rgb >> 8 & 255), float(rgb & 255)}, g = (c[0] + c[1] + c[2]) / 3;
    float o[3];
    for (int k = 0; k < 3; ++k) o[k] = (g + (c[k] - g) * t.sat) * t.mul[k] + t.add[k] * gain;
    return Pack(o[0], o[1], o[2]);
}
// One frame's look: the arena, each slot's rule and fade, the sky's fade. Read from the RAM at the frame's first line (a
// cache of the RAM, not state).
struct Frame {
    Arena arena = Arena::none;
    std::array<uint8_t, 128> rule{};       // a slot's rule in kRules, + 1 (0: none)
    std::array<float, 128> fade{};         // a ruled slot's fade (palette RAM against its ROM palette), at most 1
    float sky = 1;                         // the sky pen's light against the arena's full sky
    unsigned height = 0;
    explicit operator bool() const { return arena != Arena::none; }
    // The sky pen's light against the arena's full sky (RGB555): the game fades the sky on its own pace (FFC98CC0 copies
    // it into the palette), not with the scenery's palettes.
    void Sky(uint16_t live, uint16_t full) { const unsigned f = Sum(full); sky = f ? std::min(1.f, float(Sum(live)) / float(f)) : 1.f; }
    Class Of(uint16_t pen) const {
        if (arena == Arena::none || (pen & 0x8000)) return kPlain;
        const unsigned r = rule[pen >> 8 & 0x7f]; if (!r) return kPlain;
        const Rule& u = kRules[r - 1]; const unsigned i = pen & 0xff;
        return !u.indices || (i < 64 && (u.indices >> i & 1)) ? u.cls : kPlain;
    }
    // The colour of a pen shown at a frame row (rgb: its live colour, 0x00RRGGBB): the pen-only looks.
    uint32_t Pen(uint16_t pen, uint32_t rgb, unsigned row) const {
        const Class c = Of(pen); if (c == kPlain) return rgb;
        const float f = fade[pen >> 8 & 0x7f];
        switch (arena) {
        case Arena::courtyard: return c == kSky ? Gradient(kSunset, row, height, sky) : c == kMountain ? Apply(kDusk, rgb, f) : rgb;
        case Arena::palace: return c == kSky ? Gradient(kRain, row, height, sky) : c == kMountain ? Apply(kMist, rgb, f) : c == kCloud ? Apply(kStorm, rgb, f) : rgb;
        case Arena::pit: return c == kMoon ? Apply(kSilver, rgb, f) : rgb;
        case Arena::throne: return c == kSky ? Gradient(kNight, row, height, sky) : c == kGlass ? Apply(kPane, rgb, f) : rgb;
        case Arena::lair:
            if (c == kEye) {   // Lair B: red_eyes(4.2)
                const float l = (float(rgb >> 16 & 255) + float(rgb >> 8 & 255) + float(rgb & 255)) / 3;
                return Pack(l * 4.2f, l * .168f, l * .112f);
            }
            return rgb;
        default: return rgb;
        }
    }
    // A pen's fade: the sky pen's own (Sky), any other ruled slot's.
    float Fade(uint16_t pen) const { return (pen & 0x7fff) == 0x003f ? sky : fade[pen >> 8 & 0x7f]; }
    // Throne A's stars: a scenery pixel of the sky pen carries the sky's fade in its backdrop's bits 24..30 (Stars4x).
    uint32_t Star(uint16_t pen) const { return arena == Arena::throne && (pen & 0x7fff) == 0x003f ? uint32_t(sky * 127 + .5f) << 24 : 0; }
    // The boxes a page line's looks by place need (empty: the line has none).
    void Near(const std::vector<Box>& page, unsigned line, std::vector<Box>& out) const {
        out.clear();
        for (const Box& b : page) {
            const int d = b.Dy(line);
            if ((arena == Arena::pit && b.kind == kMoonArt) || (arena == Arena::lair && b.kind == kChainArt && b.Row(line) >= 0) ||
                (arena == Arena::lair && b.kind == kEyeArt && d >= -kGlowReach && d < b.height + kGlowReach)) out.push_back(b);
        }
    }
    // The looks by place over a pixel's look (rgb: Pen's), at a VRAM column and page line; pen_at(column, line): VRAM's pen.
    // Pit B2: the halo on the sky and the clouds lit near the moon; Lair B: the blood on the runs, the eyes' glow on the
    // tunnel's black. Each constant follows the fade of the pen it lands on (or the eye's).
    template <class PenAt>
    uint32_t Place(uint16_t pen, uint32_t rgb, unsigned column, unsigned line, const std::vector<Box>& boxes, PenAt&& pen_at) const {   // not `near`: <windows.h> defines it empty
        const Class c = Of(pen);
        const auto mix = [&](uint32_t to, float a) {
            const auto m = [&](unsigned s) { const float f = float(rgb >> s & 255); return f + (float(to >> s & 255) - f) * a; };
            return Pack(m(16), m(8), m(0));
        };
        if (arena == Arena::pit && (c == kSky || c == kCloud) && !boxes.empty()) {
            const Box& b = boxes.front();   // one moon box per page (the probe's record lookboxes)
            constexpr float kMoon = 37.5f, kReach = 105;
            const float dx = float(b.Dx(column)) - float(b.width - 1) / 2, dy = float(b.Dy(line)) - float(b.height - 1) / 2;
            if (std::fabs(dx) >= kReach || std::fabs(dy) >= kReach) return rgb;   // d >= |dx|, |dy| (exact squares)
            const float d = std::sqrt(dx * dx + dy * dy), f = Fade(pen);
            if (d >= kReach) return rgb;
            if (c == kCloud) { const float k = 1 - d / kReach; return mix(Apply(kMoonlit, rgb, f), .5f * k * std::sqrt(k)); }
            if (d < kMoon - 2) return rgb;
            const float k = std::clamp(1 - (d - kMoon) / (kReach - kMoon), 0.f, 1.f);
            return mix(Pack(110 * f, 130 * f, 190 * f), .3f * k * k);
        }
        if (arena != Arena::lair) return rgb;
        const float r = float(rgb >> 16 & 255), g = float(rgb >> 8 & 255), b = float(rgb & 255);
        if (c == kChain) {   // a run under a shackle: the art's dark pens inside its rectangle (as the sheet's colours, unfaded)
            const float f = Fade(pen);
            for (const Box& x : boxes) {
                if (x.kind != kChainArt) continue;
                const int ax = x.Col(column), ay = x.Row(line);
                if (ax < 7 || ax > 21 || ay < 16 || ay > 50 || f <= 0 || r + g + b >= 175 * f || r < g) continue;
                const float l = (r + g + b) / 3;
                return mix(Pack(l * 1.4f + 10.8f * f, l * .26f, l * .228f), std::clamp(1.15f - float(ay - 16) / 40, .35f, 1.f));
            }
            return rgb;
        }
        if (c != kTunnel || r + g + b >= 12) return rgb;   // the glow lies on the tunnel's black only
        float glow = 0;
        for (const Box& x : boxes) {
            if (x.kind != kEyeArt) continue;
            for (int dy = -kGlowReach; dy <= kGlowReach; ++dy) for (int dx = -kGlowReach; dx <= kGlowReach; ++dx) {
                const unsigned at = unsigned(int(column) + dx) & 511, on = unsigned(int(line) + dy) & 511;
                if (x.Col(at) < 0 || x.Row(on) < 0) continue;
                const uint16_t eye = pen_at(at, on);
                if (Of(eye) == kEye) glow = std::max(glow, Fade(eye) * std::exp(-float(dx * dx + dy * dy) / 2.88f));
            }
        }
        return glow > 0 ? mix(Pack(200, 20, 10), .55f * glow) : rgb;
    }
};
// Throne A's starfield at 4x (the sheet: 1600 one-pixel stars of light .5..1 over its 2136x1016 frame, blurred σ .9 px, then
// x2.2x230 over the night): the light each 4x pixel adds, fixed on the screen. shortcut: a seeded splitmix64, not the
// sheet's numpy draw (same density and light, other places).
inline constexpr uint32_t kStarFade = 0x7f000000;
inline std::vector<uint8_t> StarField(unsigned w, unsigned h) {
    std::vector<float> field(size_t(w) * h);
    uint64_t s = 7;
    const auto next = [&] { uint64_t z = s += 0x9e3779b97f4a7c15ull; z = (z ^ z >> 30) * 0xbf58476d1ce4e5b9ull; z = (z ^ z >> 27) * 0x94d049bb133111ebull; return z ^ z >> 31; };
    float g[7], sum = 0;
    for (int k = 0; k < 7; ++k) sum += g[k] = std::exp(-float((k - 3) * (k - 3)) / (2 * .81f));
    for (float& k : g) k /= sum;
    const unsigned n = unsigned(1600. * w * h / (2136. * 1016.) + .5);
    for (unsigned i = 0; i < n; ++i) {
        const int y = int(next() % h), x = int(next() % w);
        const float v = std::floor((.5f + .5f * float(next() >> 40) / float(1 << 24)) * 255) / 255;
        for (int dy = -3; dy <= 3; ++dy) for (int dx = -3; dx <= 3; ++dx)
            if (y + dy >= 0 && y + dy < int(h) && x + dx >= 0 && x + dx < int(w)) field[size_t(y + dy) * w + size_t(x + dx)] += v * g[dy + 3] * g[dx + 3];
    }
    std::vector<uint8_t> out(field.size());
    for (size_t i = 0; i < out.size(); ++i) out[i] = uint8_t(std::min(255.f, std::round(std::round(field[i] * 255) * 2.2f * 230 / 255)));
    return out;
}
// The stars over a 4x stage (Bicubic4x's or ComposeFighterFrame4x's): only on the scenery tiles of marked pixels no fighter
// drew over (alpha 0x80), times the sky's fade.
inline void Stars4x(const std::vector<uint32_t>& backdrop, unsigned width, unsigned height, std::vector<uint32_t>& scaled) {
    constexpr unsigned k = 4; const unsigned w = width * k;
    if (backdrop.size() != size_t(width) * height || scaled.size() != size_t(w) * height * k) return;
    thread_local std::vector<uint8_t> field; thread_local unsigned field_w = 0, field_h = 0;
    for (size_t y = 0; y < height; ++y) for (size_t x = 0; x < width; ++x) {
        const uint32_t b = backdrop[y * width + x], fade = b >> 24 & 0x7f;
        if (!fade || !(b & 0x80000000u)) continue;
        if (field_w != w || field_h != height * k) { field = StarField(w, height * k); field_w = w; field_h = height * k; }
        for (size_t dy = 0; dy < k; ++dy) for (size_t dx = 0; dx < k; ++dx) {
            const size_t i = (y * k + dy) * w + x * k + dx; uint32_t& p = scaled[i];
            const unsigned add = (field[i] * fade + 63) / 127;
            if (!add || (p >> 24) != 0x80) continue;
            const auto c = [&](unsigned s) { return std::min(255u, (p >> s & 255) + add) << s; };
            p = (p & 0xff000000u) | c(16) | c(8) | c(0);
        }
    }
}
// The frame's look from the board: pointer(slot), the ROM palette a used slot holds (0: none); rom(bit), a ROM word;
// ram(pen), the palette RAM. A slot's fade is SlotFade's light ratio; the sky's is set apart (Frame::Sky).
template <class Pointer, class Rom, class Ram>
Frame Read(Pointer&& pointer, Rom&& rom, Ram&& ram, unsigned height) {
    Frame f; f.height = height;
    std::array<uint32_t, 128> held{};
    for (unsigned s = 0; s < held.size(); ++s) held[s] = pointer(s);
    for (const uint32_t p : held) for (const Key& k : kKeys) if (p && p == k.palette) f.arena = k.arena;
    if (f.arena == Arena::none) return f;
    for (unsigned s = 0; s < held.size(); ++s) for (size_t r = 0; r < std::size(kRules); ++r) {
        if (kRules[r].arena != f.arena || kRules[r].palette != held[s]) continue;
        f.rule[s] = uint8_t(r + 1);
        const unsigned count = std::min(unsigned(rom(held[s])), 256u);
        unsigned was = 0, now = 0;
        for (unsigned k = 0; k < count; ++k) { was += Sum(rom(held[s] + 16 + 16 * k)); now += Sum(ram(s * 256 + k)); }
        f.fade[s] = was ? std::min(1.f, float(now) / float(was)) : 1.f;
    }
    return f;
}
// A frame's pen colours remembered (a cache, not state): Frame::Pen is pure in the pen, its live colour and, for a sky
// (Gradient), the row. Begin whenever the Frame changes. One thread at a time.
struct Memo {
    struct Entry { uint32_t gen = 0, rgb = 0, out = 0; uint16_t row = 0; uint8_t cls = kPlain; bool coloured = false; };
    std::vector<Entry> e; uint32_t gen = 0;
    void Begin() { if (e.empty()) e.resize(0x8000); if (!++gen) { std::fill(e.begin(), e.end(), Entry{}); gen = 1; } }
    uint32_t Pen(const Frame& f, uint16_t pen, uint32_t rgb, unsigned row) {
        if ((pen & 0x8000) || e.empty()) return f.Pen(pen, rgb, row);
        Entry& x = e[pen];
        if (x.gen != gen) { x.gen = gen; x.cls = f.Of(pen); x.coloured = false; }
        if (x.cls == kPlain) return rgb;
        const uint16_t r = x.cls == kSky ? uint16_t(row) : 0;
        if (!x.coloured || x.rgb != rgb || x.row != r) { x.out = f.Pen(pen, rgb, row); x.rgb = rgb; x.row = r; x.coloured = true; }
        return x.out;
    }
};
}
