#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <utility>
#include <vector>
// MK1's stages by their key palettes, and the light of the moon over the Warrior Shrine (18/12/2026: a brick-red moon and
// its glow on the sky), which Test Your Might's art is drawn over: that screen is held under the Shrine's palettes. Only the
// Remastered presentation (Mk5Scanout with a presentation); the game's state and the Original raster never change. A
// pixel's class comes from its pen: the ROM palette its slot holds and its colour index, under the arena's key palette
// (address-only facts of MK1 L5.0, recovered locally from the user's ROM; no colour of the ROM is kept here). The look
// follows the game's fades (the live colour, or the slot's fade for the constant terms), so a fade to black stays black.
namespace mk5look {
enum class Arena : uint8_t { none, courtyard, palace, pit, throne, lair, shrine, tym, pitfloor };   // appended only: the scanout saves the arena's byte; the last two only for mk5art (Read never gives them)
enum Class : uint8_t { kPlain, kSky, kMoon };
// An arena: a palette held only while it is on screen (the fights, the round's start and end, the attract's demos).
struct Key { uint32_t palette; Arena arena; };
inline constexpr Key kKeys[] = {{0xffe854c0, Arena::courtyard}, {0xffea8d10, Arena::palace}, {0xffe8c440, Arena::pit},
                                {0xffea6dc0, Arena::throne}, {0xffe953f0, Arena::lair}, {0xffe81360, Arena::shrine}};
// A class: the slot's ROM palette and its indices (mask over 0..63; 0: every index), the palette's other indices being
// plain. The sky is the page clear's pen (slot 0, index 63: FillXY's 0x003f) and the sky's colour inside the mountains' art.
struct Rule { Arena arena; uint32_t palette; Class cls; uint64_t indices; };
inline constexpr uint64_t kSkyPen = uint64_t(1) << 63, kHillSky = (1ull << 13) | (1ull << 17) | (1ull << 18) | (1ull << 21) | (1ull << 22) | (1ull << 25);
inline constexpr Rule kRules[] = {
    {Arena::shrine, 0xffe9f870, kSky, kSkyPen}, {Arena::shrine, 0xffea9940, kSky, kHillSky}, {Arena::shrine, 0xffea9120, kMoon, 0},
};
struct Stop { float at, r, g, b; };
struct Tint { float mul[3], add[3], sat; };
// The moon's light through its ramp (Shrine A, 18/12).
inline constexpr Stop kBrick[] = {{0, 36, 7, 8}, {.3f, 92, 24, 19}, {.6f, 146, 46, 32}, {.85f, 188, 76, 50}, {1, 216, 112, 78}};
// The moon's disc (its art's box centre is the disc's) and its glow by the distance past its limb, a table half a pixel apart.
inline constexpr float kDisc = 36.6f, kGlow = kDisc + 39;   // kGlow: where the glow ends (under half a level)
inline const std::array<float, 800> kHalo = [] {
    std::array<float, 800> h{};
    for (size_t k = 0; k < h.size(); ++k) { const float t = float(k) / 2; h[k] = .16f * std::exp(-t / 3) + .05f * std::exp(-t / 12); }
    return h;
}();
// The look by place: the box of the moon's art, drawn on each page since its build began (Mk5LiveVideo::LookPage at the
// builder, after the page clear; Look at each DMA). Address-only facts of MK1 L5.0.
enum ArtKind : uint8_t { kMoonArt };   // saved with the box
struct ArtFact { uint32_t source; uint16_t width, height; ArtKind kind; };   // width, height 0: any size
inline constexpr ArtFact kArts[] = {{0x259db40, 77, 74, kMoonArt}};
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
    template <class A> friend void Fields(A& a, Box& b) { a(b.left, b.top, b.width, b.height, b.kind, b.flip_x, b.flip_y); }
};
inline constexpr size_t kMostBoxes = 48;   // a page never rebuilt keeps at most these
using Boxes = std::array<std::vector<Box>, 2>;

inline unsigned Sum(uint16_t c) { return (c >> 10 & 31) + (c >> 5 & 31) + (c & 31); }
inline uint32_t Pack(float r, float g, float b) {
    const auto c = [](float v) { return uint32_t(std::clamp(v, 0.f, 255.f) + .5f); };
    return c(r) << 16 | c(g) << 8 | c(b);
}
// A ramp's colour at t, times gain.
struct Rgb { float r, g, b; };
template <size_t N> Rgb Ramp(const Stop (&s)[N], float t, float gain) {
    size_t k = 0; while (k + 2 < N && t > s[k + 1].at) ++k;
    const float u = s[k + 1].at > s[k].at ? std::clamp((t - s[k].at) / (s[k + 1].at - s[k].at), 0.f, 1.f) : 0.f;
    const auto lerp = [&](float a, float b) { return (a + (b - a) * u) * gain; };
    return {lerp(s[k].r, s[k + 1].r), lerp(s[k].g, s[k + 1].g), lerp(s[k].b, s[k + 1].b)};
}
// A vertical gradient at a frame row (the sheets' rows over the 4x frame, sampled at the 1x row's centre), times gain.
template <size_t N> uint32_t Gradient(const Stop (&s)[N], unsigned row, unsigned height, float gain) {
    const Rgb c = Ramp(s, std::clamp((4.f * float(row) + 1.5f) / (4.f * float(height) - 1.f), 0.f, 1.f), gain);
    return Pack(c.r, c.g, c.b);
}
// tint() of the sheets on a live colour; the constant term follows the slot's fade (gain).
inline uint32_t Apply(const Tint& t, uint32_t rgb, float gain) {
    const float c[3] = {float(rgb >> 16 & 255), float(rgb >> 8 & 255), float(rgb & 255)}, g = (c[0] + c[1] + c[2]) / 3;
    float o[3];
    for (int k = 0; k < 3; ++k) o[k] = (g + (c[k] - g) * t.sat) * t.mul[k] + t.add[k] * gain;
    return Pack(o[0], o[1], o[2]);
}
inline float Luma(uint32_t rgb) { return .299f * float(rgb >> 16 & 255) + .587f * float(rgb >> 8 & 255) + .114f * float(rgb & 255); }
// The sky and the moon of a moonlit frame remembered by place (a cache, not state): such a pixel's colour is one of its
// class, live colour, screen column and frame row while the moon's box and the frame's fades stay (Frame::Place). A frame
// row forgets when what lit it changes (Frame::Light, each line).
struct Lit {
    struct Entry { uint32_t in = 0, out = 0; };   // in: the class << 24 | the live colour (0: none)
    struct By {
        unsigned height = 0; float sky = 0, moon = 0; uint32_t night = 0; int left = 0, width = 0, tall = 0, dy = 0;
        bool operator==(const By& o) const { return height == o.height && sky == o.sky && moon == o.moon && night == o.night && left == o.left && width == o.width && tall == o.tall && dy == o.dy; }
    };
    static constexpr int kFirst = -80; static constexpr unsigned kWidth = 560;   // the screen's columns kept: the wide frame's and a moved window's
    std::vector<Entry> e; std::vector<By> by; Entry* row = nullptr;   // row: the line's (null: no moon on it)
};
// One frame's look: the arena, each slot's rule and fade, the sky's fade. Read from the RAM at the frame's first line (a
// cache of the RAM, not state).
struct Frame {
    Arena arena = Arena::none;
    std::array<uint8_t, 128> rule{};       // a slot's rule in kRules, + 1 (0: none)
    std::array<float, 128> fade{};         // a ruled slot's fade (palette RAM against its ROM palette), at most 1
    float sky = 1;                         // the sky pen's light against the arena's full sky
    float moon = 1;                        // the moon's slot's fade
    uint32_t night = 0;                    // the sky pen's live colour
    unsigned height = 0;
    bool art = false;                      // the arena's look is on (MK1_DARK_STAGES' bit, Arena - 1); off: the arcade's stage
    explicit operator bool() const { return arena != Arena::none; }
    bool operator==(const Frame& o) const { return arena == o.arena && rule == o.rule && fade == o.fade && sky == o.sky && moon == o.moon && night == o.night && height == o.height && art == o.art; }
    // The sky pen's light against the arena's full sky (RGB555): the game fades the sky on its own pace (FFC98CC0 copies
    // it into the palette), not with the scenery's palettes.
    void Sky(uint16_t live, uint16_t full) { const unsigned f = Sum(full); sky = f ? std::min(1.f, float(Sum(live)) / float(f)) : 1.f; }
    Class Of(uint16_t pen) const {
        if (arena == Arena::none || (pen & 0x8000)) return kPlain;
        const unsigned r = rule[pen >> 8 & 0x7f]; if (!r) return kPlain;
        const Rule& u = kRules[r - 1]; const unsigned i = pen & 0xff;
        return !u.indices || (i < 64 && (u.indices >> i & 1)) ? u.cls : kPlain;
    }
    bool Moonlit() const { return arena == Arena::shrine; }
    // A pen's fade: the sky pen's own (Sky), any other ruled slot's.
    float Fade(uint16_t pen) const { return (pen & 0x7fff) == 0x003f ? sky : fade[pen >> 8 & 0x7f]; }
    // The moon's box on the page lines its glow reaches (empty: none), its left the screen's column (origin: the line's first
    // VRAM column): its light reaches further than VRAM's 512 columns wrap.
    void Near(const std::vector<Box>& page, unsigned line, unsigned origin, std::vector<Box>& out) const {
        out.clear();
        if (Moonlit()) for (const Box& b : page) {
            if (b.kind != kMoonArt || std::fabs(float(b.Dy(line)) - float(b.height - 1) / 2) >= kGlow) continue;
            out.push_back(b); out.back().left = int16_t(Box::Wrap(b.left - int(origin & 511)));
        }
    }
    // The screen's columns its light reaches (boxes: Near's; the first, past the last): kGlow from its centre's column.
    std::pair<int, int> Reach(const std::vector<Box>& boxes) const {
        if (boxes.empty()) return {0, 0};
        const Box& b = boxes.front(); const int w = b.width - 1, m = int(std::ceil(2 * kGlow));   // |2 (x - left) - w| < m
        return {b.left + ((w - m) >> 1) + 1, b.left + ((w + m + 1) >> 1)};
    }
    // The line's remembered row (lit.row), at a page line and frame row under Near's boxes.
    void Light(Lit& lit, const std::vector<Box>& boxes, unsigned line, unsigned row) const {
        lit.row = nullptr;
        if (!Moonlit() || boxes.empty() || row >= height) return;
        if (lit.by.size() != height) { lit.by.assign(height, {}); lit.e.assign(size_t(height) * Lit::kWidth, {}); }
        const Box& b = boxes.front();
        const Lit::By now{height, sky, moon, night, b.left, b.width, b.height, b.Dy(line)};
        lit.row = lit.e.data() + size_t(row) * Lit::kWidth;
        if (!(lit.by[row] == now)) { lit.by[row] = now; std::fill_n(lit.row, Lit::kWidth, Lit::Entry{}); }
    }
    // The look over a pixel (rgb: its live colour), at a page line, the screen's column x and frame row: the sky lit around the
    // moon, the moon's body by the art's light with a clean limb. Each constant follows the fade of the pen it lands on (at the
    // limb, the sky's and the moon's).
    uint32_t Place(uint16_t pen, uint32_t rgb, unsigned line, int x, const std::vector<Box>& boxes, const Lit& lit) const {   // not `near`: <windows.h> defines it empty
        const Class c = Of(pen);
        if (c == kPlain || boxes.empty()) return rgb;
        // A pixel is one of its live colour and place while the line's row stands (Light): remembered.
        Lit::Entry* const kept = lit.row && unsigned(x - Lit::kFirst) < Lit::kWidth && (c == kSky || Fade(pen) == moon) ? lit.row + (x - Lit::kFirst) : nullptr;
        const uint32_t in = uint32_t(c) << 24 | (rgb & 0xffffff);
        if (kept && kept->in == in) return kept->out;
        const uint32_t out = Moon(c, pen, rgb, line, x, boxes.front());
        if (kept) *kept = {in, out};
        return out;
    }
    // Place, by the moon's box (one per page; its left the screen's, Near).
    uint32_t Moon(Class c, uint16_t pen, uint32_t rgb, unsigned line, int x, const Box& b) const {
        const float dx = float(x - b.left) - float(b.width - 1) / 2, dy = float(b.Dy(line)) - float(b.height - 1) / 2;
        if (std::fabs(dx) >= kGlow || std::fabs(dy) >= kGlow) return rgb;   // d >= |dx|, |dy|
        const float d = std::sqrt(dx * dx + dy * dy);
        const float cover = std::clamp(kDisc + .5f - d, 0.f, 1.f);   // the disc over the pixel: a clean limb
        if (c == kSky && cover <= 0 && d >= kGlow) return rgb;
        const auto lit = [&](uint32_t away) {   // the sky at d over its far colour (not `far`: <windows.h> defines it empty)
            const float t = std::max(d - kDisc, 0.f) * 2; const size_t i = std::min(size_t(t), kHalo.size() - 2); const float u = std::min(t - float(i), 1.f);
            const float glow = (kHalo[i] + (kHalo[i + 1] - kHalo[i]) * u) * sky;
            return Rgb{float(away >> 16 & 255) + 255 * glow, float(away >> 8 & 255) + 103.09f * glow,
                       float(away & 255) + 67.82f * glow};   // the glow in the moon's hue (kBrick's fourth stop)
        };
        if (c == kSky && cover <= 0) { const Rgb s = lit(rgb); return Pack(s.r, s.g, s.b); }
        float tone = .45f, f = moon;   // the sky inside the disc: the body's middle tone
        if (c == kMoon) {   // the art's light, its dark edge pens relit
            f = Fade(pen); tone = std::clamp((Luma(rgb) / std::max(f, 1 / 256.f) - 62) / 120, 0.f, 1.f);
            tone += (std::clamp(tone, .42f, 1.f) - tone) * std::clamp((d - (kDisc - 6.5f)) / 4, 0.f, 1.f);
        }
        const float q = std::min(d / kDisc, 1.f);
        const Rgb body = Ramp(kBrick, tone, f * (1 - .45f * q * q * q));   // darker to the limb
        if (cover >= 1) return Pack(body.r, body.g, body.b);
        const Rgb s = lit(c == kSky ? rgb : night);   // a moon pen past the limb is sky
        return Pack(s.r + (body.r - s.r) * cover, s.g + (body.g - s.g) * cover, s.b + (body.b - s.b) * cover);
    }
};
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
        if (kRules[r].cls == kMoon) f.moon = f.fade[s];
    }
    return f;
}
}
