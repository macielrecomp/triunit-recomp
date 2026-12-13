#pragma once
#include <atomic>
#include <initializer_list>
#include "mk5_look.hpp"
#include "mk5_draw_record.hpp"
// MK2 and MK3 Remastered stage looks (approved by the user on sheets, 07/12/2026; docs: the plan of 2026-12-07): MK2's
// second pit under the portal's moon, the wasteland at dusk, a storm sky over the coliseum,
// night in the tower's window, the armory's forge alight; MK3's street at crimson dusk, its sunset in dark wine and a blood moon over the graveyard.
// Same method as MK1 (mk5_look.hpp, whose colour helpers this reuses): a pixel's class comes from its pen, the ROM palette
// its slot holds and its colour index, under the arena's key palette (address-only facts of MK2 L3.1 and MK3 1.0,
// recovered locally from the user's ROM by the phase 0 probe; no colour of the ROM is kept here). Only the Remastered
// presentation; the game's state and the Original raster never change. Each look follows the game's fades.
namespace mk5look23 {
using mk5look::Pack;
using mk5look::Stop;
using mk5look::Sum;
using mk5look::Tint;
enum class Look : uint8_t { none, pit2, wasteland, coliseum, ember, street, sunset, graveyard, tower, armory,
                            shrine, pit1, lair1, portal, skulls, temple, church, chamber, vortex, any };   // from shrine: the emissives' arenas (kEmitKeys*); any: every arena (mk5_projectiles.hpp)   // ember: the arena of skulls, back to the arcade 07/12; kept so saved arena numbers stay
enum Class : uint8_t { kPlain, kSky, kRamp, kTint, kMoon, kHalo, kLift, kHeat, kHaze, kEmit };
struct Key { uint32_t palette; Look look; };
struct Rule { Look look; uint32_t palette; Class cls; uint64_t indices; };   // indices: a mask over 0..63 (0: every index)
constexpr uint64_t Bits(std::initializer_list<int> list) { uint64_t m = 0; for (const int i : list) m |= uint64_t(1) << i; return m; }
constexpr uint64_t Span(int from, int to) { uint64_t m = 0; for (int i = from; i <= to; ++i) m |= uint64_t(1) << i; return m; }
inline constexpr uint64_t kSkyPen = uint64_t(1) << 63;   // slot 0, index 63: MK2's page clear, MK3's flat sky (a scenery DMA)

// MK2 (each key: a palette present in every visit of its arena over the recorded campaign and in no other chunk).
inline constexpr Key kKeys2[] = {{0xffac1230, Look::pit2}, {0xffaba3c0, Look::wasteland}, {0xffac5160, Look::coliseum},
                                 {0xffafe9b0, Look::tower}, {0xffabf580, Look::armory}};
inline constexpr uint32_t kClear2 = 0xffafe5a0;   // slot 0's palette
inline constexpr Rule kRules2[] = {
    {Look::pit2, 0xffac1230, kMoon, Span(2, 4) | Span(6, 21)}, {Look::pit2, 0xffac1230, kHalo, Bits({1}) | Span(22, 26)},
    {Look::pit2, kClear2, kSky, kSkyPen}, {Look::pit2, 0xffac0a50, kSky, Bits({2})},   // the clouds' art's own sky pen takes the moon's light too (B3)
    {Look::wasteland, kClear2, kRamp, kSkyPen},
    {Look::wasteland, 0xffaba3c0, kRamp, Span(1, 28) | Bits({30}) | Span(32, 38) | Span(40, 45) | Bits({48, 49})},
    {Look::wasteland, 0xffab99d0, kRamp, Bits({1, 3, 4, 5, 8, 9, 11, 13, 16, 18, 20, 24, 26, 29, 31, 32, 35, 36})},
    {Look::wasteland, 0xffabaa50, kRamp, Bits({17, 25, 28, 32, 34, 36, 38, 39, 40, 45, 47, 48, 51, 52})},
    // The coliseum K1 (looks4.py, chosen 07/12): the horizon's haze (13..18 of the sky's palette) joins the storm.
    {Look::coliseum, kClear2, kSky, kSkyPen}, {Look::coliseum, 0xffac5160, kSky, Bits({2, 3})}, {Look::coliseum, 0xffac5160, kHaze, Span(13, 18)},
    {Look::tower, 0xffafe9b0, kRamp, Span(2, 12) | Span(14, 61)}, {Look::tower, kClear2, kRamp, kSkyPen}, {Look::tower, 0xffab95c0, kRamp, Bits({12, 27, 49})},
    // The armory: a palette's lava and room rules adjacent (Frame::Of reads a palette's rules in a row).
    {Look::armory, 0xffabdfa0, kTint, Bits({35}) | Span(37, 43) | Span(45, 59)},
    {Look::armory, 0xffabdfa0, kHeat, Span(1, 23) | Span(25, 30) | Bits({44}) | Span(60, 62)},
    {Look::armory, 0xffabd790, kTint, Span(1, 5) | Bits({8, 15, 18})},
    {Look::armory, 0xffabd790, kHeat, Span(10, 14) | Bits({16, 17}) | Span(19, 63)},
    {Look::armory, kClear2, kHeat, Bits({15})},
    {Look::armory, 0xffa0a480, kHeat, Span(1, 3) | Span(5, 18) | Span(20, 27) | Bits({29, 30, 34, 37, 40, 44, 47, 51, 53, 54, 56, 63})},
    {Look::armory, 0xffabeda0, kHeat, Bits({25}) | Span(31, 33) | Bits({47})},
    {Look::armory, 0xffabdba0, kHeat, Span(1, 17) | Span(19, 24) | Bits({27, 28}) | Span(31, 44) | Bits({46})},
    // the dragon medallion's block (the key palette): its wall stone takes the room's heat; the disc (19, 48..63) stays (13/12)
    {Look::armory, 0xffabf580, kHeat, Span(1, 18) | Span(20, 47)},
};
// MK3 (each key: a palette of one arena index alone, over the arena indices 0..18).
inline constexpr Key kKeys3[] = {{0xffc3a030, Look::street}, {0xffc3bda0, Look::sunset}, {0xffcc9710, Look::graveyard}};
inline constexpr uint32_t kClear3 = 0xffcd43d0;
inline constexpr Rule kRules3[] = {
    {Look::street, kClear3, kSky, kSkyPen},
    {Look::sunset, 0xffc3bda0, kRamp, Bits({10, 16}) | Span(18, 20) | Span(22, 33) | Span(35, 37) | Bits({39, 41, 43, 44}) | Span(46, 56) | Bits({58, 59})},
    {Look::graveyard, 0xffcc9710, kMoon, Span(1, 8) | Span(10, 14) | Bits({16, 17, 19, 21, 24, 26, 29, 31, 32, 36, 37, 39, 43, 49})},
    {Look::graveyard, 0xffcc9710, kLift, Bits({46}) | Span(57, 63)}, {Look::graveyard, kClear3, kLift, kSkyPen},
};

// The emissives (approved by the user on HDR sheets, 08/12/2026; docs: the plan of 2026-12-08): the scenery pens that
// glow (moons, lava, fire, torches, candles, stained glass, the vortex, the portal) rise above paper white in the HDR
// ARCADE pass, Original and Remastered (presentation only: the raster and the game's state never change). Same facts as
// the looks (a pen's slot ROM palette and index under the arena's key, address-only, no colour of the ROM); the HUD's and
// the fighters' slots are never ruled. Keys measured over the probes' slot tables (each present in every visit of its
// arena and in no other); a rule whose palette shows in another arena holds only under its own key.
// MK1: the moon's palette also shows in a scene before the lair, never on a sheet: only the shrine's and the pit's keys light it.
inline constexpr Key kEmitKeys1[] = {{0xffe81a40, Look::shrine}, {0xffe8c440, Look::pit1}, {0xffe953f0, Look::lair1}};
inline constexpr Rule kEmitRules1[] = {
    {Look::shrine, 0xffea9120, kEmit, 0}, {Look::pit1, 0xffea9120, kEmit, 0}, {Look::lair1, 0xffeaa470, kEmit, 0},
};
inline constexpr Key kEmitKeys2[] = {{0xffac1230, Look::pit2}, {0xffabf580, Look::armory}, {0xffac1920, Look::portal}, {0xffab6d00, Look::skulls}};
inline constexpr Rule kEmitRules2[] = {
    {Look::pit2, 0xffac1230, kEmit, Span(1, 4) | Span(6, 26)}, {Look::pit2, 0xffafa220, kEmit, Span(3, 14)},
    {Look::armory, 0xffabdfa0, kEmit, Bits({35}) | Span(37, 43) | Span(45, 59)}, {Look::armory, 0xffabd790, kEmit, Span(1, 14) | Bits({17, 18, 20})},
    // a sky drawn in blocks of different palettes lights every block, or its glow stops on a straight seam (09/12, option A)
    {Look::portal, 0xffac1920, kEmit, Span(3, 24) | Bits({42, 51, 52, 55, 57, 58})}, {Look::portal, 0xffac2960, kEmit, 0},
    {Look::portal, 0xffac1d30, kEmit, Span(3, 24) | Bits({42, 51, 52, 55, 57, 58})}, {Look::portal, 0xffab7110, kEmit, 0},
    {Look::portal, 0xffab7520, kEmit, 0},
    {Look::skulls, 0xffab7110, kEmit, 0}, {Look::skulls, 0xffab6d00, kEmit, 0}, {Look::skulls, 0xffab7520, kEmit, 0},
};
inline constexpr Key kEmitKeys3[] = {{0xffc3a030, Look::street}, {0xffcc9100, Look::temple}, {0xffc3bda0, Look::sunset}, {0xffc44ce0, Look::church},
                                     {0xffcc9710, Look::graveyard}, {0xffc49a00, Look::chamber}, {0xffc51550, Look::vortex}};
inline constexpr Rule kEmitRules3[] = {
    {Look::street, 0xffc39850, kEmit, Bits({37, 38, 40, 41, 45, 46, 49, 50, 53})},
    {Look::temple, 0xffcc9100, kEmit, Bits({3}) | Span(5, 22)},
    {Look::sunset, 0xffc3bda0, kEmit, Bits({10, 16}) | Span(18, 20) | Span(22, 33) | Span(35, 37) | Bits({39, 41})}, {Look::sunset, 0xffc3c1b0, kEmit, Span(1, 5)},
    {Look::church, 0xffc44ce0, kEmit, Bits({4}) | Span(6, 8) | Span(10, 13) | Span(15, 17) | Span(19, 20) | Span(22, 25) | Bits({27, 32, 34, 36, 39, 42, 45})},
    {Look::church, 0xffcca340, kEmit, Bits({15, 20, 24, 44}) | Span(48, 59)},
    {Look::church, 0xffc45500, kEmit, Span(36, 37) | Bits({39, 41, 43, 45}) | Span(47, 50) | Span(52, 55) | Span(58, 59) | Span(61, 62)},
    {Look::graveyard, 0xffcc9710, kEmit, Span(1, 8) | Span(10, 14) | Bits({16, 17, 19, 21, 24, 26, 29, 31, 32, 36, 37, 39, 43, 49})},
    {Look::chamber, 0xffc49a00, kEmit, Bits({3, 29, 30, 35, 38, 58})}, {Look::chamber, 0xffc49e10, kEmit, Bits({12, 42})},
    {Look::vortex, 0xffc50540, kEmit, Span(2, 19) | Span(21, 26) | Span(28, 30) | Bits({33, 34, 37, 38, 40}) | Span(42, 44) | Bits({46}) | Span(49, 53) | Bits({57, 60, 61})},
};

// The panels' colours (looks.py of the approved sheets). A ramp: luminance (the mean of r, g, b) -> colour.
struct Level { float l, r, g, b; };
// The second MK2 round (looks2.py, chosen 07/12): wasteland R1's dusk and the tower window's night, each blended with the
// half-saturated original (keep); the armory's lava graded up and a heat band added to its room by row.
inline constexpr Level kDusk[] = {{0, 4, 6, 14}, {25, 20, 24, 42}, {45, 52, 48, 66}, {70, 150, 88, 70}, {100, 214, 140, 96}, {255, 250, 214, 160}};
inline constexpr Level kNight[] = {{0, 0, 4, 16}, {80, 0, 16, 49}, {150, 40, 60, 100}, {210, 110, 130, 170}, {255, 190, 205, 230}};
inline constexpr float kDuskKeep = .35f, kNightKeep = .15f;
inline constexpr Tint kHalfGrey{{1, 1, 1}, {0, 0, 0}, .5f};
inline constexpr Tint kLava{{1.2f, 1.2f, 1.2f}, {0, 0, 0}, 1.15f};
inline constexpr Stop kHeatBand[] = {{0, 0, 0, 0}, {.3f, 0, 0, 0}, {.42f, 60, 22, 4}, {.5f, 90, 36, 8}, {.62f, 20, 8, 2}, {1, 0, 0, 0}};
inline constexpr Level kWine[] = {{0, 4, 0, 0}, {40, 40, 6, 8}, {110, 130, 22, 18}, {255, 150, 26, 20}};   // sunset A; 09/12: dark red to the top, no orange or yellow (sheet A)
inline constexpr Stop kStorm[] = {{0, 30, 4, 10}, {.2f, 70, 14, 22}, {.35f, 120, 34, 34}, {1, 120, 34, 34}};                     // coliseum A
inline constexpr Stop kCrimson[] = {{0, 4, 0, 4}, {.16f, 26, 4, 12}, {.3f, 80, 16, 24}, {.42f, 124, 32, 28}, {1, 124, 32, 28}};      // street A
inline constexpr Stop kGraveWine[] = {{0, 10, 0, 14}, {.5f, 36, 4, 18}, {1, 36, 4, 18}};                                          // graveyard A
inline constexpr Tint kBloodMoon{{1.12f, .48f, .40f}, {18, 0, 0}, 1};

inline float Blue(uint16_t c) { const unsigned v = c & 31; return float(v << 3 | v >> 2); }
inline float Luma(uint32_t rgb) { return (float(rgb >> 16 & 255) + float(rgb >> 8 & 255) + float(rgb & 255)) / 3; }
inline float Luma555(uint16_t c) { return (Blue(c >> 10) + Blue(c >> 5) + Blue(c)) / 3; }
// ramp() of the sheets on a live colour: the colour the full-light pen would take, times the slot's fade, so a fade to
// black stays black.
template <size_t N> uint32_t Ramp(const Level (&s)[N], uint32_t rgb, float fade) {
    if (fade <= 0) return 0;
    const float l = (float(rgb >> 16 & 255) + float(rgb >> 8 & 255) + float(rgb & 255)) / 3 / fade;
    size_t k = 0; while (k + 2 < N && l > s[k + 1].l) ++k;
    const float u = std::clamp((l - s[k].l) / (s[k + 1].l - s[k].l), 0.f, 1.f);
    const auto lerp = [&](float a, float b) { return (a + (b - a) * u) * fade; };
    return Pack(lerp(s[k].r, s[k + 1].r), lerp(s[k].g, s[k + 1].g), lerp(s[k].b, s[k + 1].b));
}
// hue_ramp() of the sheets: the ramp blended with the half-saturated live colour (keep), which already carries the fade.
template <size_t N> uint32_t HueRamp(const Level (&s)[N], uint32_t rgb, float fade, float keep) {
    const uint32_t a = Ramp(s, rgb, fade), b = mk5look::Apply(kHalfGrey, rgb, fade);
    const auto m = [&](unsigned k) { return float(a >> k & 255) * (1 - keep) + float(b >> k & 255) * keep; };
    return Pack(m(16), m(8), m(0));
}
// The armory's room: its live colour plus the heat band at its row, the band following the slot's fade.
inline uint32_t Heat(uint32_t rgb, float fade, unsigned row, unsigned height) {
    const uint32_t h = mk5look::Gradient(kHeatBand, row, height, fade);
    const auto m = [&](unsigned k) { return float(rgb >> k & 255) + float(h >> k & 255); };
    return Pack(m(16), m(8), m(0));
}
// The graveyard's sky: the gradient times the pen's blue against the flat sky's (its halo's shape kept), at full light.
template <size_t N> uint32_t Lift(const Stop (&s)[N], uint32_t rgb, float fade, float sky_blue, unsigned row, unsigned height) {
    if (fade <= 0 || sky_blue <= 0) return 0;
    const float lift = std::clamp(float(rgb & 255) / fade / sky_blue, .4f, 2.2f);
    const uint32_t g = mk5look::Gradient(s, row, height, fade);
    return Pack(float(g >> 16 & 255) * lift, float(g >> 8 & 255) * lift, float(g & 255) * lift);
}

// One frame's look: the arena, each slot's rule and fade, the flat sky's fade and full blue (a cache, not state).
struct Frame {
    Look look = Look::none;
    const Rule* rules = nullptr; size_t rule_count = 0;
    std::array<uint8_t, 128> rule{};       // a slot's first rule in `rules`, + 1 (0: none)
    std::array<float, 128> fade{};
    float sky = 1, sky_blue = 0, key = 1;   // key: the fade of the slot holding the arena's key palette
    float haze = 0;   // the live luminance of the key palette's index 3 (the coliseum's flat sky): its haze's reference
    unsigned height = 0;
    explicit operator bool() const { return look != Look::none; }
    // The flat sky pen's light against its brightest since the arena came (RGB555), as MK1's; a black sky has no light of
    // its own to follow, so it takes the key palette's fade.
    void Sky(uint16_t live, uint16_t full) { const unsigned f = Sum(full); sky = f ? std::min(1.f, float(Sum(live)) / float(f)) : key; sky_blue = Blue(full); }
    Class Of(uint16_t pen) const {
        if (look == Look::none || (pen & 0x8000)) return kPlain;
        const unsigned first = rule[pen >> 8 & 0x7f], i = pen & 0xff; if (!first) return kPlain;
        for (size_t r = first - 1; r < rule_count && rules[r].look == look && rules[r].palette == rules[first - 1].palette; ++r)   // a palette's rules are adjacent
            if (!rules[r].indices || (i < 64 && (rules[r].indices >> i & 1))) return rules[r].cls;
        return kPlain;
    }
    float Fade(uint16_t pen) const { return (pen & 0x7fff) == 0x003f ? sky : fade[pen >> 8 & 0x7f]; }
    // The colour of a pen shown at a frame row (rgb: its live colour, 0x00RRGGBB): the pen-only looks (the moons are by
    // place: the scanout's).
    uint32_t Pen(uint16_t pen, uint32_t rgb, unsigned row) const {
        const Class c = Of(pen); if (c == kPlain) return rgb;
        const float f = Fade(pen);
        switch (look) {
        case Look::pit2: return rgb;   // only the moon's art changes, by place (the scanout's moon)
        case Look::wasteland: return HueRamp(kDusk, rgb, f, kDuskKeep);
        case Look::tower: return HueRamp(kNight, rgb, f, kNightKeep);
        case Look::armory: return c == kHeat ? Heat(rgb, f, row, height) : mk5look::Apply(kLava, rgb, f);
        // The haze: the storm times its pen's light against the flat sky's (its dither kept); both live, so the fade is f's.
        case Look::coliseum: return mk5look::Gradient(kStorm, row, height, c != kHaze ? f : haze > 0 ? f * Luma(rgb) / haze : 0);
        case Look::street: return mk5look::Gradient(kCrimson, row, height, f);
        case Look::sunset: return Ramp(kWine, rgb, f);
        case Look::graveyard: return c == kMoon ? mk5look::Apply(kBloodMoon, rgb, f) : Lift(kGraveWine, rgb, f, sky_blue, row, height);
        default: return rgb;
        }
    }
};
// A frame's pen looks remembered (a cache, not state): Frame::Pen is pure in the pen, its live colour and, for the looks
// drawn by row, the row; Of in the pen alone. Begin whenever the Frame changes. One thread at a time.
struct Memo {
    struct Entry { uint32_t gen = 0, rgb = 0, out = 0; uint16_t row = 0; uint8_t cls = kPlain; bool coloured = false; };
    std::vector<Entry> e; uint32_t gen = 0;
    void Begin() { if (e.empty()) e.resize(0x8000); if (!++gen) { std::fill(e.begin(), e.end(), Entry{}); gen = 1; } }
    static bool Rowed(Look l, Class c) { return l == Look::coliseum || l == Look::street || (l == Look::armory && c == kHeat) || (l == Look::graveyard && c == kLift); }
    Entry& At(const Frame& f, uint16_t pen) {
        Entry& x = e[pen & 0x7fff];
        if (x.gen != gen) { x.gen = gen; x.cls = f.Of(pen & 0x7fff); x.coloured = false; }
        return x;
    }
    Class Of(const Frame& f, uint16_t pen) { return pen & 0x8000 || e.empty() ? f.Of(pen) : Class(At(f, pen).cls); }
    uint32_t Pen(const Frame& f, uint16_t pen, uint32_t rgb, unsigned row) {
        if (pen & 0x8000 || e.empty()) return f.Pen(pen, rgb, row);
        Entry& x = At(f, pen);
        if (x.cls == kPlain) return rgb;
        const uint16_t r = Rowed(f.look, Class(x.cls)) ? uint16_t(row) : 0;
        if (!x.coloured || x.rgb != rgb || x.row != r) { x.out = f.Pen(pen, rgb, row); x.rgb = rgb; x.row = r; x.coloured = true; }
        return x.out;
    }
};
// The second MK2 round's moons (looks2.py, chosen 07/12): a ROM art (an address-only fact of MK2 L3.1: graphics bit, size,
// the DMA command bits mk5draw::Decode reads, its ROM palette) cut to its disc and reduced as the sheet's PIL resize
// (Image.BOX: a source pixel counts where its centre falls in the target pixel's span); its colours come from the user's
// ROM when the arena first shows it. The picture stands at (ox, oy) from the top-left corner of the anchor art, whose
// draws the board's DMA places (Pit II: the old moon's own art).
struct Picture { uint32_t source, palette; uint16_t width, height, command; float cx, cy, r; int16_t x0, y0; uint16_t n, side; };
struct MoonArt {
    Look look; uint32_t source; uint16_t width, height; bool flip;   // the anchor: its art and horizontal flip
    int16_t ox, oy;
    float clear_x, clear_y, clear_r;   // the old moon's pens inside this disc (anchor pixels, an integer centre) show the sky first (r 0: none)
    float glow;   // the sky to this distance from that centre takes the picture's own light (Glow; 0: none)
    Picture picture;
};
inline constexpr uint16_t kPit2Sky = 0x003f;   // Pit II's sky: the page clear's pen
inline constexpr MoonArt kMoonArts[] = {
    // Pit II P1: the portal's moon (disc R 42.5) at the old moon's radius 22.5, the disc's centre on its pixel (31, 28); B3
    // (looks3.py, chosen 07/12): the old moon's whole blue halo (to R + 10) shows the sky, lit by the new moon to 58 (where
    // its light falls under half a level).
    {Look::pit2, 0x59fdda8, 64, 51, false, 9, 6, 31, 28, 32.5f, 58, {0x5a2969a, 0xffac2960, 88, 82, 0x6582, 42.5f, 41.5f, 42.5f, 0, -1, 85, 45}},
};
// A picture at full light, premultiplied by its alpha (r, g, b, a in 0..255), side x side; hue: its mean colour at full
// brightness (the brightest channel 255), the colour of its light.
struct Reduced { uint16_t side = 0; std::vector<float> rgba; float hue[3] = {}; };
// rom(bit): a main ROM word (the palette: its count, then RGB555 colours).
template <class Rom> Reduced Reduce(const Picture& p, const std::vector<uint8_t>& gfx, Rom&& rom) {
    const mk5draw::Piece art = mk5draw::Decode(mk5draw::Art{p.source, p.palette, p.width, p.height, p.command}, gfx);
    const unsigned count = std::min(unsigned(rom(p.palette)), 256u);
    Reduced out{p.side, std::vector<float>(size_t(p.side) * p.side * 4)};
    const double scale = double(p.n) / p.side;
    const auto span = [&](unsigned i, int& from, int& to) {   // PIL's precompute_coeffs with the box filter
        const double centre = (i + .5) * scale; from = std::max(0, int(centre - scale / 2 + .5)); to = std::min(int(p.n), int(centre + scale / 2 + .5));
        while (from < to && !((from + .5 - centre) / scale > -.5)) ++from;
        while (to > from && !((to - 1 + .5 - centre) / scale <= .5)) --to;
    };
    for (unsigned oy = 0; oy < p.side; ++oy) for (unsigned ox = 0; ox < p.side; ++ox) {
        int y0, y1, x0, x1; span(oy, y0, y1); span(ox, x0, x1);
        float sum[4] = {}; const float n = float((y1 - y0) * (x1 - x0));
        for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) {
            const int ax = x + p.x0, ay = y + p.y0;
            if (ax < 0 || ay < 0 || ax >= p.width || ay >= p.height || std::hypot(ax + .5f - p.cx, ay + .5f - p.cy) > p.r) continue;
            const uint16_t v = art.pixels[size_t(ay) * p.width + size_t(ax)];
            if (v == mk5draw::kAbsent || !v || v >= count) continue;
            const uint16_t c = rom(p.palette + 16 + 16 * v);
            const auto e = [](unsigned q) { return float(q << 3 | q >> 2); };
            sum[0] += e(c >> 10 & 31); sum[1] += e(c >> 5 & 31); sum[2] += e(c & 31); sum[3] += 255;
        }
        for (int k = 0; k < 4; ++k) out.rgba[(size_t(oy) * p.side + ox) * 4 + k] = n ? sum[k] / n : 0;
    }
    double tone[3] = {};
    for (size_t i = 0; i < out.rgba.size(); i += 4) for (int k = 0; k < 3; ++k) tone[k] += out.rgba[i + k];
    const double most = std::max({tone[0], tone[1], tone[2]});
    for (int k = 0; k < 3; ++k) out.hue[k] = most > 0 ? float(tone[k] / most * 255) : 0;
    return out;
}
// A moon's light on the sky at a squared distance d2 from its centre (B3 of looks3.py): .26 e^(-t/2) + .10 e^(-t/9), t the
// distance past the picture's rim; 0 past m.glow. A table made once by moon.
inline float Glow(size_t art, float d2) {
    static const auto tables = [] {
        std::array<std::vector<float>, std::size(kMoonArts)> t;
        for (size_t k = 0; k < t.size(); ++k) {
            const MoonArt& m = kMoonArts[k]; t[k].resize(size_t(m.glow * m.glow) + 1);
            for (size_t d = 0; d < t[k].size(); ++d) {
                const float past = std::max(0.f, std::sqrt(float(d)) - m.picture.side / 2.f);
                t[k][d] = .26f * std::exp(-past / 2) + .10f * std::exp(-past / 9);
            }
        }
        return t;
    }();
    const std::vector<float>& g = tables[art]; return d2 < float(g.size()) ? g[size_t(d2)] : 0.f;
}
// A pixel over the moon's picture: base (its look, or the sky where the old moon was) plus the moon's light (glow: Glow at
// the slot's fade) under the picture at (x, y) from the anchor's corner, the picture at the slot's fade.
inline uint32_t OverMoon(const MoonArt& m, const Reduced& p, int x, int y, uint32_t base, float fade, float glow = 0) {
    const int sx = x - m.ox, sy = y - m.oy;
    const bool in = sx >= 0 && sy >= 0 && sx < p.side && sy < p.side;
    if (!in && !glow) return base;
    const float* q = in ? &p.rgba[(size_t(sy) * p.side + size_t(sx)) * 4] : nullptr; const float a = in ? q[3] / 255 : 0;
    const auto c = [&](int k, unsigned s) { return (float(base >> s & 255) + p.hue[k] * glow) * (1 - a) + (in ? q[k] * fade : 0); };
    return Pack(c(0, 16), c(1, 8), c(2, 0));
}
// The squared distance of (x, y) from the anchor's corner to the old moon's centre.
inline float Distance2(const MoonArt& m, int x, int y) { const float dx = float(x) - m.clear_x, dy = float(y) - m.clear_y; return dx * dx + dy * dy; }
// Whether (x, y) stands in the square around the old moon's centre that holds Clears' and Glow's discs (past it, neither
// changes a pixel).
inline bool Near(const MoonArt& m, int x, int y) { const float r = std::max(m.clear_r, m.glow); return std::abs(x - m.clear_x) <= r && std::abs(y - m.clear_y) <= r; }
// Whether a pen of class c at squared distance d2 shows the sky first: as the approved panel B3, the old moon and its whole
// halo to clear_r.
inline bool Clears(const MoonArt& m, Class c, float d2) { return m.clear_r > 0 && c != kSky && d2 <= m.clear_r * m.clear_r; }
// An anchor's draw on a page (as mk2::vents::Box): its art's top-left corner, in the target's own columns, and its flips.
struct MoonBox {
    int16_t left = 0; uint16_t top = 0; uint8_t art = 0; bool flip_x = false, flip_y = false;
    bool operator==(const MoonBox& o) const { return left == o.left && top == o.top && art == o.art && flip_x == o.flip_x && flip_y == o.flip_y; }
    // A column and page line in the anchor art's own pixels (flips undone).
    std::pair<int, int> At(int column, unsigned line) const {
        const MoonArt& m = kMoonArts[art];
        const int x = column - left, y = ((int(line) - int(top) + 256) & 511) - 256;
        return {flip_x ? m.width - 1 - x : x, flip_y ? m.height - 1 - y : y};
    }
    // Whether a page line can show the moon, the sky it clears or its light (Look's picture rows, Clears' and Glow's discs).
    bool Reaches(unsigned line) const {
        const MoonArt& m = kMoonArts[art]; const int y = At(0, line).second;
        return (y >= m.oy && y < m.oy + int(m.picture.side)) || std::abs(float(y) - m.clear_y) <= std::max(m.clear_r, m.glow);
    }
    // The columns (as At's) where Look can change a pixel: the centre's, give or take the reach of the picture, Clears and Glow.
    std::pair<int, int> Columns() const {
        const MoonArt& m = kMoonArts[art];
        const int c = int(m.clear_x), reach = int(std::ceil(std::max({m.clear_r, m.glow, float(c - m.ox), float(m.ox + m.picture.side - 1 - c)})));
        const int at = left + (flip_x ? m.width - 1 - c : c);
        return {at - reach, at + reach};
    }
    template <class A> friend void Fields(A& a, MoonBox& b) { a(b.left, b.top, b.art, b.flip_x, b.flip_y); }
};
using MoonPages = std::array<std::vector<MoonBox>, 2>;   // the boxes drawn on each page since its build began (at most kMost)
// The anchor art a draw shows (-1: none): source (folded), size and horizontal flip.
inline int FindMoon(uint32_t source, unsigned width, unsigned height, bool flip_x) {
    for (size_t k = 0; k < std::size(kMoonArts); ++k)
        if (kMoonArts[k].source == source && kMoonArts[k].width == width && kMoonArts[k].height == height && kMoonArts[k].flip == flip_x) return int(k);
    return -1;
}
// The frame's look from the board (mk5look::Read's contract): pointer(slot), the ROM palette a used slot holds (0: none);
// rom(bit), a ROM word; ram(pen), the palette RAM.
template <size_t K, size_t R, class Pointer, class Rom, class Ram>
Frame Read(const Key (&keys)[K], const Rule (&rules)[R], Pointer&& pointer, Rom&& rom, Ram&& ram, unsigned height) {
    Frame f; f.height = height; f.rules = rules; f.rule_count = R;
    std::array<uint32_t, 128> held{};
    for (unsigned s = 0; s < held.size(); ++s) held[s] = pointer(s);
    unsigned key_slot = 0;
    for (unsigned s = 0; s < held.size(); ++s) for (const Key& k : keys) if (held[s] && held[s] == k.palette) { f.look = k.look; key_slot = s; }
    if (f.look == Look::none) return f;
    const auto fade = [&](unsigned s) {
        const unsigned count = std::min(unsigned(rom(held[s])), 256u);
        unsigned was = 0, now = 0;
        for (unsigned k = 0; k < count; ++k) { was += Sum(rom(held[s] + 16 + 16 * k)); now += Sum(ram(s * 256 + k)); }
        return was ? std::min(1.f, float(now) / float(was)) : 1.f;
    };
    f.key = fade(key_slot); f.haze = Luma555(ram(key_slot * 256 + 3));
    for (unsigned s = 0; s < held.size(); ++s) for (size_t r = 0; r < R; ++r) {
        if (rules[r].look != f.look || rules[r].palette != held[s] || f.rule[s]) continue;
        f.rule[s] = uint8_t(r + 1); f.fade[s] = fade(s);
    }
    return f;
}
// The frame's emissive pens (Of(pen) == kEmit): Read's contract with the slots' palettes alone (the RAM's table, in the
// Original too); the light comes from the live colour in the HDR pass, so no fade is read. anywhere: rules of Look::any,
// held whatever the arena (the projectiles' own palettes, mk5_projectiles.hpp).
struct Emits {
    Frame scene, any;
    explicit operator bool() const { return scene || any; }
    Class Of(uint16_t pen) const { return scene.Of(pen) == kEmit || any.Of(pen) == kEmit ? kEmit : kPlain; }
};
// Whether the window shows the emissive masks (HDR ARCADE): Mk5Window clears it otherwise; tests and probes keep it.
inline std::atomic<bool> emissive_wanted{true};
// holds(slot, palette): whether the slot's colours really are that palette's (a game can load other colours into a slot
// and leave its pointer stale: MK2).
template <size_t K, size_t R, size_t A, class Pointer, class Holds>
Emits Emissive(const Key (&keys)[K], const Rule (&rules)[R], const Rule (&anywhere)[A], Pointer&& pointer, Holds&& holds) {
    if (!emissive_wanted.load(std::memory_order_relaxed)) return {};   // SDR or not ARCADE: no window reads the mask
    Emits e{Read(keys, rules, pointer, [](uint32_t) { return uint16_t(0); }, [](unsigned) { return uint16_t(0); }, 0), {}};
    Frame& f = e.any; f.rules = anywhere; f.rule_count = A;
    for (unsigned s = 0; s < f.rule.size(); ++s) if (const uint32_t p = pointer(s))
        for (size_t r = 0; r < A; ++r) if (anywhere[r].palette == p && !f.rule[s] && holds(s, p)) { f.rule[s] = uint8_t(r + 1); f.look = Look::any; }
    return e;
}
template <size_t K, size_t R, size_t A, class Pointer>
Emits Emissive(const Key (&keys)[K], const Rule (&rules)[R], const Rule (&anywhere)[A], Pointer&& pointer) {
    return Emissive(keys, rules, anywhere, pointer, [](unsigned, uint32_t) { return true; });
}
}
