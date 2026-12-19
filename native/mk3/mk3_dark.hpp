// MK3's darker stages (the user's sheets of 19/12/2026; docs/superpowers/plans/2026-12-19-mk3-cenarios-sombrios.md):
// the scenery's colours graded by pen and lit by place, Remastered presentation only (the scanout's). One bit of `mask`
// an arena (MK3_DARK_STAGES, the launcher's darkstages): off, the arena shows as before this header.
// A rule goes by the palette a slot holds, not by the frame's arena: an uppercut passage shows two arenas at once. A
// palette two arenas share has a rule of each; it holds only while its arena's key palette is in a slot.
// A grade only multiplies the live colour; a ramp's and a haze's own colours take the slot's fade: a stage follows the
// game's fades. Address-only facts of MK3 2.1; no colour of the ROM is kept here.
#pragma once
#include "../include/mk5_look23.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <future>
#include <initializer_list>
#include <type_traits>
#include <vector>

namespace mk3::dark {
using mk5look23::Bits;
enum Arena : uint8_t { kBank = 2, kRooftop = 3, kBalcony = 4, kBelltower = 7 };
enum Lamp : uint8_t { kSconces, kHaze, kFoot, kSlab, kTorches, kBellWall, kBellPosts, kBellPillars,   // the tables of light by place (Field)
                      kNight, kLamps,                                                                // pictures: what is drawn behind the scenery
                      kBeams = kLamps, kLights };                                                    // made each frame from the tables (Stage::Compose)
struct Grade { float sat, gain, r, g, b; };   // the sheets' grade(): the colour's saturation, then its gain by channel
struct Stop { float l, r, g, b; };            // the sheets' tone(): a colour by the pen's brightness at full light
using Tone = std::array<Stop, 5>;
struct Rule {
    uint8_t arena; uint32_t palette; uint64_t indices;   // indices: 0 = all
    Grade base, light; Lamp lamp = kSconces;              // light: the colour the lamp's full light adds (gain 0: none)
    const Tone* tone = nullptr;                           // instead of base
    uint32_t haze = 0;                                    // instead of light: the colour the lamp's full light turns the pen to
    const Tone* to = nullptr;                             // the same, a tone
    uint32_t air = 0;                                     // a colour of its own the lamp's full light adds, over `light`
};
struct Key { uint8_t arena; uint32_t palette; };
// An uppercut's passages, from and to. The vertical camera rises (negative) from the fight's 0; once the arena above is in, it
// counts from that one's 0, kPassage rows up (19/12: the same in the three), and a jump there never reaches -Field::kAbove.
inline constexpr uint8_t kPassages[][2] = {{0, 1}, {kBank, kRooftop}, {6, kBalcony}};
inline constexpr int kPassage = 343;
inline constexpr Key kKeys[] = {{kBank, 0xffc36920}, {kRooftop, 0xffc2de30}, {kBalcony, 0xffc4f230}, {kBelltower, 0xffc3fe70}};
// The Bank, A: graphite marble, the sconces' gold.
inline constexpr uint64_t kFlame = Bits({44, 45, 48, 49, 50});
inline constexpr Grade kGraphite{.3f, .5f, .94f, .98f, 1.08f}, kBankFloor{.3f, .82f, .95f, .98f, 1.06f}, kBankCity{.8f, .68f, 1, 1, 1},
                       kSconce{1, 1.02f, 1.05f, .72f, .3f}, kNone{};
// The Rooftop, A: cold mist over the city, slate stone.
inline constexpr uint64_t kRed9 = Bits({9, 14, 15, 16, 18, 19, 29, 30, 32, 33, 36, 37, 44, 45, 47, 48, 49, 50, 52, 54, 55, 56, 57, 59, 61, 62}),
                          kRed5 = Bits({6, 9, 23, 35, 36, 39, 40, 44, 45, 46, 47, 49, 50, 51, 52, 54, 55, 56, 57, 58, 59, 60, 61});   // the burning sky's pens
inline constexpr Grade kCity{.3f, .55f, .86f, .98f, 1.18f}, kEmber{.85f, .62f, 1, .9f, .95f}, kSlate{.3f, .84f, .92f, 1, 1.1f};
inline constexpr Tone kMist{{{0, 5, 8, 12}, {70, 36, 46, 58}, {130, 84, 100, 116}, {200, 134, 150, 162}, {255, 190, 200, 208}}};
inline constexpr uint32_t kCold = 0x687a8c;
// The Balcony, A: cold mossy stone, the torches its only light.
inline constexpr Grade kMoss{.35f, .58f, .82f, 1.02f, 1.04f}, kTorch{1, .96f, 1.5f, .86f, .3f}, kHall{.5f, .75f, .85f, 1.02f, 1};
// The Belltower, B: a night sky through its openings, the moonlight in beams (the dust in them `air`).
inline constexpr uint32_t kClear = 0xffcd43d0;   // every arena's: its pen 63 is what no scenery covers
inline constexpr uint64_t kOpen = Bits({63}), kMoonDark = Bits({28, 29, 30, 31, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43});
inline constexpr Grade kSame{1, 1, 1, 1, 1}, kNightStone{.25f, .38f, .72f, .88f, 1.38f}, kMoonlit{.25f, .7f, .95f, 1.12f, 1.5f};
inline constexpr uint32_t kDust = 0x262e3c;
inline constexpr Rule kRules[] = {   // a palette's rules adjacent, the first that holds an index wins
    {kBank, 0xffc36100, kFlame, {1, 1, 1.25f, 1.1f, .8f}, kNone}, {kBank, 0xffc36100, 0, kGraphite, kSconce},
    {kBank, 0xffc36920, 0, kGraphite, kSconce}, {kBank, 0xffc35cf0, 0, kGraphite, kSconce},
    {kBank, 0xffc36510, 0, {1, .62f, .85f, 1, .95f}, kSconce},
    {kBank, 0xffc36d30, 0, kGraphite, kSconce},   // the step: its risers go on in the marble (the sheet left them lighter, a seam)
    {kBank, 0xff9214a0, 0, kBankFloor, kSconce},
    {kBank, 0xffc37910, 0, kBankCity, kNone}, {kBank, 0xffc37d20, 0, kBankCity, kNone}, {kBank, 0xffc38130, 0, kBankCity, kNone},
    {kBank, 0xffc38540, 0, kBankCity, kNone}, {kBank, 0xffc39170, 0, kBankCity, kNone}, {kBank, 0xffc38950, 0, {.9f, .8f, 1, 1, 1}, kNone},
    {kRooftop, 0xffc2f9d0, kRed9, kEmber, kNone, kHaze, nullptr, kCold}, {kRooftop, 0xffc2f9d0, 0, kCity, kNone, kHaze, nullptr, kCold},
    {kRooftop, 0xffc2f5c0, kRed5, kEmber, kNone, kHaze, nullptr, kCold}, {kRooftop, 0xffc2f5c0, 0, kCity, kNone, kHaze, nullptr, kCold},
    {kRooftop, 0xffc2e240, 0, kCity, kNone, kHaze, nullptr, kCold}, {kRooftop, 0xffc2edd0, 0, kCity, kNone, kHaze, nullptr, kCold},
    {kRooftop, 0xffc301f0, 0, kCity, kNone, kHaze, nullptr, kCold}, {kRooftop, 0xffc2f1b0, 0, kCity, kNone, kHaze, nullptr, kCold},
    {kRooftop, 0xffc2fde0, 0, kNone, kNone, kHaze, &kMist, kCold}, {kRooftop, 0xffc2e9d0, 0, kNone, kNone, kHaze, &kMist, kCold},
    {kRooftop, 0xffc2e5d0, 0, {.7f, .74f, 1.05f, .95f, .9f}, kNone, kFoot, nullptr, 0, &kMist},   // the fortress: its foot sinks into the mist, whose palette goes on below row 112 (the sheet left a straight seam)
    {kRooftop, 0xffccaae0, 0, {.9f, .75f, 1, 1, 1}, kNone}, {kRooftop, 0xffcc9300, 0, {.25f, .62f, .92f, 1, 1.12f}, kNone},
    {kRooftop, 0xff9214a0, 0, kSlate, kNone}, {kRooftop, 0xffc2de30, 0, kSlate, kNone}, {kRooftop, 0xffc2d610, 0, kSlate, kNone}, {kRooftop, 0xffc2d200, 0, kSlate, kNone},
    {kRooftop, 0xffc2da20, 0, {.3f, .6f, .9f, 1, 1.14f}, {.3f, .23f, .9f, 1, 1.14f}, kSlab},   // its slab under the fighters lighter than the sheet's: their shadows keep 0.8 of today's contrast
    {kBalcony, 0xffc4f230, 0, kMoss, kTorch, kTorches}, {kBalcony, 0xffc4ee20, 0, kMoss, kTorch, kTorches}, {kBalcony, 0xffc4dfb0, 0, kMoss, kTorch, kTorches},
    {kBalcony, 0xffc4e3b0, 0, kMoss, kTorch, kTorches}, {kBalcony, 0xffc4ebb0, 0, kMoss, kTorch, kTorches}, {kBalcony, 0xffc4f640, 0, kMoss, kTorch, kTorches},
    {kBalcony, 0xffc4fa50, 0, kMoss, kTorch, kTorches}, {kBalcony, 0xff9233c0, 0, {.35f, .92f, .86f, 1, 1.04f}, kTorch, kTorches},
    {kBalcony, 0xffcc9100, 0, {1, 1, 1.2f, 1, .85f}, kNone}, {kBalcony, 0xffc501c0, 0, {1, 1, 1.2f, 1, .85f}, kNone}, {kBalcony, 0xffc4dba0, 0, {1.1f, 1.25f, 1, 1, 1}, kNone},
    {kBalcony, 0xffc4e7b0, 0, {1.2f, .95f, .8f, 1.1f, .8f}, kNone}, {kBalcony, 0xffc4d8d0, 0, kHall, kNone}, {kBalcony, 0xffc4fe60, 0, kHall, kNone},
    {kBelltower, kClear, kOpen, kSame, kNone, kNight}, {kBelltower, kClear, 0, kSame, kNone},
    {kBelltower, 0xffc3fba0, kMoonDark, kSame, kNone, kNight}, {kBelltower, 0xffc3fba0, 0, {1, 1.36f, 1, 1, 1}, kNone},
    {kBelltower, 0xffc40aa0, 0, kNightStone, kMoonlit, kBeams, nullptr, 0, nullptr, kDust}, {kBelltower, 0xffc3fe70, 0, kNightStone, kMoonlit, kBeams, nullptr, 0, nullptr, kDust},
    {kBelltower, 0xffc40280, 0, kNightStone, kMoonlit, kBeams, nullptr, 0, nullptr, kDust}, {kBelltower, 0xffc40690, 0, kNightStone, kMoonlit, kBeams, nullptr, 0, nullptr, kDust},
    {kBelltower, 0xffc40eb0, 0, kNightStone, kMoonlit, kBeams, nullptr, 0, nullptr, kDust}, {kBelltower, 0xffc412c0, 0, kNightStone, kMoonlit, kBeams, nullptr, 0, nullptr, kDust},
    {kBelltower, 0xffc417b0, 0, {.22f, .56f, .74f, .9f, 1.34f}, {.25f, 1.11f, .95f, 1.12f, 1.5f}, kBeams, nullptr, 0, nullptr, 0x0e1116},
    {kBelltower, 0xffc41bc0, 0, kNightStone, kNone}, {kBelltower, 0xffc41fd0, 0, kNightStone, kNone}, {kBelltower, 0xffc423e0, 0, kNightStone, kNone}, {kBelltower, 0xffc427f0, 0, kNightStone, kNone},   // the spikes' pit under it
};
inline bool Plain(const Grade& g) { return g.sat == 1 && g.gain == 1 && g.r == 1 && g.g == 1 && g.b == 1; }
inline uint32_t Graded(const Grade& g, uint32_t rgb) {
    const float r = float(rgb >> 16 & 255), gr = float(rgb >> 8 & 255), b = float(rgb & 255), l = .299f * r + .587f * gr + .114f * b;
    const auto m = [&](float c, float k) { return std::clamp((l + (c - l) * g.sat) * g.gain * k, 0.f, 255.f); };
    return mk5look::Pack(m(r, g.r), m(gr, g.g), m(b, g.b));
}
// tone() on a live colour: the one the full-light pen takes, times the slot's fade.
inline uint32_t Toned(const Tone& t, uint32_t rgb, float fade) {
    if (fade <= 0) return 0;
    const float l = mk5look::Luma(rgb) / fade;
    size_t k = 0; while (k + 2 < t.size() && l > t[k + 1].l) ++k;
    const float u = std::clamp((l - t[k].l) / (t[k + 1].l - t[k].l), 0.f, 1.f);
    const auto c = [&](float Stop::*q) { return (t[k].*q + (t[k + 1].*q - t[k].*q) * u) * fade; };
    return mk5look::Pack(c(&Stop::r), c(&Stop::g), c(&Stop::b));
}
// The sheets' noise(): 4 octaves of smooth value noise, 0..1, over the table numpy's generator (PCG64) gives from `state`.
class Noise {
    std::array<float, 65536> table;
    float At(int x, int y) const { return table[size_t(y & 255) << 8 | size_t(x & 255)]; }
public:
    Noise(uint64_t high, uint64_t low, uint64_t add_high, uint64_t add_low) {
        using Wide = unsigned __int128;
        Wide state = Wide(high) << 64 | low; const Wide add = Wide(add_high) << 64 | add_low, step = Wide(2549297995355413924ull) << 64 | 4865540595714422341ull;
        for (float& v : table) {
            state = state * step + add;
            const uint64_t mix = uint64_t(state >> 64) ^ uint64_t(state); const unsigned turn = unsigned(state >> 122);
            v = float(double((mix >> turn | mix << (-turn & 63)) >> 11) * 0x1p-53);
        }
    }
    float operator()(float x, float y) const {
        float sum = 0, a = .5f;
        for (int k = 0; k < 4; ++k, a /= 2, x = x * 2 + 17.3f, y = y * 2 + 9.1f) {
            const int xi = int(std::floor(x)), yi = int(std::floor(y)); float u = x - float(xi), v = y - float(yi); u *= u * (3 - 2 * u); v *= v * (3 - 2 * v);
            sum += a * ((At(xi, yi) * (1 - u) + At(xi + 1, yi) * u) * (1 - v) + (At(xi, yi + 1) * (1 - u) + At(xi + 1, yi + 1) * u) * v);
        }
        return sum / .9375f;
    }
};
// A lamp's light on its own plane (0..255 of the full light), by plane column and scene row.
// Its sources stand on a plane that moves `pace` columns a camera column: a source at plane column p shows at column
// p - origin - pace (camera - 67) of the wide frame (measured 19/12 over a walk and three jumps: within 1.4 columns).
struct Field {
    static constexpr int kAbove = 24, kHeight = 254 + kAbove, kFrame = 534, kSpan = 544;   // kFrame: the wide frame's columns; kSpan: a row's as Compose runs through it, whole vectors
    uint8_t arena = 0;
    float pace = 0, origin = 0;
    int width = 0;
    std::vector<uint8_t> light;
    std::vector<uint32_t> picture;   // instead of light: the colour itself (0: the pen's)
    template<class F> Field(uint8_t of, float pace_, float origin_, F&& at) : arena(of), pace(pace_), origin(origin_), width(int(std::ceil(origin_ + pace_ * 735)) + 67 + kSpan) {
        const size_t size = size_t(width) * kHeight;
        if constexpr (std::is_same_v<decltype(at(0.f, 0.f)), uint32_t>) picture.resize(size); else light.resize(size);
        for (int y = 0, i = 0; y < kHeight; ++y) for (int x = 0; x < width; ++x, ++i) {
            const auto v = at(float(x), float(y - kAbove));
            if constexpr (std::is_same_v<decltype(v), const uint32_t>) picture[size_t(i)] = v; else light[size_t(i)] = uint8_t(std::clamp(v, 0.f, 1.f) * 255 + .5f);
        }
    }
    int Column(int camera) const { return int(std::lround(origin + pace * float(camera - 67))); }   // the plane column at the wide frame's column 0
};
inline float Glow(float x, float y, float cx, float cy, float rx, float ry) { const float a = (x - cx) / rx, b = (y - cy) / ry; return std::exp(-a * a - b * b); }
inline const Noise& Clouds() { static const Noise noise(8517322375825454835ull, 5722368736861632356ull, 15085204465990324908ull, 12172579930492415065ull); return noise; }
// A wall with openings: the light that comes through it, 0..1, carried sideways by `lean` a row below `from` and softer on its way; above it, the openings themselves.
inline float Through(std::initializer_list<std::array<float, 2>> walls, float x, float y, float from, float lean, float grown = 0) {
    const float down = std::max(0.f, y - from), soft = y < from ? 1.6f : std::sqrt(9 + (1 + .05f * down) * (1 + .05f * down)), at = x - lean * down;
    float open = 1; for (const auto& w : walls) open -= .5f * (std::erf((at - w[0] + grown) / (soft * 1.4142f)) - std::erf((at - w[1] - grown) / (soft * 1.4142f)));
    return open;
}
constexpr int kSill = 97;   // the Belltower's openings end above this scene row
inline Field MakeLamp(unsigned lamp) {
    if (lamp == kBellWall) return {kBelltower, .099f, 114, [](float x, float y) {   // the round wall's stone pillars, their corners cut
        return y < 48 ? 0 : Through({{114, 129}, {210, 242}, {326, 356}, {466, 496}, {583, 615}, {696, 714}}, x, y, kSill, .42f, y < kSill ? std::max(0.f, 55 - y) * .5f + std::max(0.f, y - 89) * .6f : 0); }};
    if (lamp == kBellPosts) return {kBelltower, .3988f, 9, [](float x, float y) { return Through({{304, 337}, {480, 513}}, x, y, kSill, .42f); }};
    if (lamp == kBellPillars) return {kBelltower, .6987f, 61, [](float x, float y) {   // and how strong the beam is down its way, dust and all
        const float dust = std::exp(-std::max(0.f, y - 96) / 90) * (.6f + .5f * Clouds()((x - .42f * y) / 12, y / 60)) / .85f;
        return Through({{406, 462}, {661, 717}}, x, y, kSill, .42f) * (y < kSill ? 1 : y < 177 ? (34 + 40 * dust) / 86 * std::min(1.f, (y - 80) / 20) : (63 * std::exp(-std::max(0.f, y - 190) / 55) + 39 * dust) / 84); }};
    if (lamp == kNight) return {kBelltower, .099f, 114, [](float x, float y) -> uint32_t {   // clouds and the moon's glow, on the moon's plane
        if (y >= 100) return 0;
        const float t = std::clamp((y / 96 - .4f) / .6f, 0.f, 1.f), cloud = .7f + .6f * Clouds()((x - 184) / 46, y / 12), moon = .6f * Glow(x, y, 459, 72, 80, 46);
        const auto c = [&](float a, float b, float m) { return std::min(255.f, (a + (b - a) * t) * cloud + m * moon); };
        return 0xff000000u | mk5look::Pack(c(10, 40, 150), c(16, 58, 175), c(46, 110, 230)); }};
    if (lamp == kSconces) return {kBank, .6987f, 274, [](float x, float y) {   // a glow on the wall around each of the two sconces, and its pool on the floor
        float g = 0; for (const float p : {590.7f, 954.f}) g += Glow(x, y, p, 97, 46, 52) + .55f * Glow(x, y, p, 222, 90, 26);
        return g / 1.2f; }};
    if (lamp == kHaze) return {kRooftop, 1, 67, [](float x, float y) { const float h = (y - 168) / 34, e = std::exp(-h * h); return e < .004f ? 0 : .5f * e * (.5f + .5f * Clouds()(x / 60, y / 14)); }};
    if (lamp == kFoot) return {kRooftop, 0, 67, [](float, float y) { const float t = std::clamp((y - 74) / 39, 0.f, 1.f); return t * t * (3 - 2 * t); }};
    if (lamp == kSlab) return {kRooftop, 0, 67, [](float, float y) { return (y - 186) / 14; }};
    return {kBalcony, .6228f, 0, [](float x, float y) {   // the two torches on the wall, and their pools (19/12: 958 frames of a walk, within 0.9 columns)
        float g = 0; for (const float p : {189.6f, 778.3f}) g += Glow(x, y, p, 92, 92, 84) + .7f * Glow(x, y, p, 204, 130, 34);
        return g / 1.2f; }};
}
// Every lamp, made on threads of their own from the first frame with a darker stage on, long before a fight shows one.
inline const std::array<std::shared_future<Field>, kLamps>& Lamps() {
    static const auto all = [] { std::array<std::shared_future<Field>, kLamps> a; for (unsigned k = 0; k < kLamps; ++k) a[k] = std::async(std::launch::async, MakeLamp, k).share(); return a; }();
    return all;
}
// The frame's dark stages (a cache, not state): each ruled slot's pens in their new colour, and the colour full light adds.
struct Stage {
    struct Pen {
        uint32_t base = 0; uint8_t lamp = 0, how = 0;   // lamp: its lamp + 1 (0: no light)
        uint64_t light = 0;                             // red and blue in place, green 32 bits up: one product lights the three
        Pen() = default;
        Pen(uint32_t base_, uint32_t light_, unsigned lamp_, bool mix) : base(base_), lamp(light_ || mix ? uint8_t(lamp_ + 1) : uint8_t(0)), light(uint64_t(light_ & 0xff00) << 32 | (light_ & 0xff00ff)) {
            const auto over = [&](unsigned s) { return (base_ >> s & 255) + (light_ >> s & 255) > 255; };
            if (Painted(lamp_)) { how = kPaint; light = light_; return; }
            how = mix ? kMix : over(0) || over(8) || over(16) ? kHeld : kAdd;
        }
    };
    enum : uint8_t { kAdd, kHeld, kMix, kPaint };   // the light added; added and each channel held at 255; the colour it turns the pen to (a haze); the picture's (light: the slot's fade of 256)
    uint32_t mask = 0;
    bool on = false;                         // a slot of the frame is ruled
    std::array<uint8_t, 128> ruled{};
    std::array<uint32_t, 128> held{}; uint64_t made_from = 0; uint32_t made_arenas = 0;
    std::vector<uint16_t> live;              // the palette `pens` were made from
    std::vector<Pen> pens;
    struct View { std::array<int, kLights> column{}; } narrow, wide;   // where the frame's column 0 stands on each lamp's light
    std::array<int, kLights> top{};           // and its row 0
    std::array<const uint8_t*, kLights> light{}; std::array<const uint32_t*, kLights> picture{}; std::array<int, kLights> width{};
    std::vector<uint8_t> made; std::array<int, 4> made_at{-1};   // the lights Compose made (a row: the wide frame's, then the arcade's where it stands apart), and of which cameras
    bool apart = false;                      // the wide frame's light does not stand where the arcade's does (its camera stops short)

    template<class Slot, class Rom> void Read(Slot&& slot, Rom&& rom, const std::vector<uint16_t>& palette, const uint32_t* colours, uint64_t palettes, int camera_x, int camera_y, bool blank = false) {   // blank: no arena on the screen, or nothing but the HUD: no picture, no beams; palettes: a count of the palettes seen, so an equal one is the same palette
        on = apart = false; light = {}; picture.fill(kNothing);
        if (!mask) return;
        const auto& lamps = Lamps();
        uint32_t arenas = 0, seen = 0; std::array<uint32_t, 128> now{};
        for (unsigned s = 0; s < now.size(); ++s) { now[s] = slot(s); for (const Key& k : kKeys) if (now[s] == k.palette) seen |= 1u << k.arena; }
        arenas = mask & seen;
        if (!arenas) { ruled.fill(0); made_arenas = 0; return; }
        const bool stale = palettes != made_from || now != held || arenas != made_arenas; made_from = palettes; made_arenas = arenas;
        if (pens.empty()) { pens.resize(0x8000); live.resize(0x8000); }
        for (unsigned s = 0; stale && s < now.size(); ++s) {
            const Rule* first = now[s] ? std::find_if(std::begin(kRules), std::end(kRules), [&](const Rule& r) { return r.palette == now[s] && arenas >> r.arena & 1; }) : std::end(kRules);
            const uint8_t rule = first == std::end(kRules) ? 0 : uint8_t(first - kRules + 1);
            if ((ruled[s] != rule || held[s] != now[s] || std::memcmp(&live[s * 256], &palette[s * 256], 512))) {
                std::copy_n(palette.begin() + s * 256, 256, live.begin() + s * 256);
                if (!rule) for (unsigned i = 0; i < 256; ++i) pens[s * 256 + i] = {colours[s * 256 + i], 0, 0, false};   // as the arcade's: the scanout then reads every pen here
                else { const float fade = Fade(rom, now[s], &palette[s * 256]); for (unsigned i = 0; i < 256; ++i) {
                    const Rule* r = first; while (r->indices && !(i < 64 && r->indices >> i & 1)) ++r;   // a palette's last rule takes every index
                    const uint32_t rgb = colours[s * 256 + i], lit = r->to ? Toned(*r->to, rgb, fade) : r->haze ? Faded(r->haze, fade) : r->light.gain > 0 ? Graded(r->light, rgb) : 0, light = Painted(r->lamp) ? uint32_t(fade * 256 + .5f) : r->air ? mk5look23::Add(lit, Faded(r->air, fade)) : lit;
                    pens[s * 256 + i] = {r->tone ? Toned(*r->tone, rgb, fade) : Plain(r->base) ? rgb : Graded(r->base, rgb), light, r->lamp, r->to || r->haze};
                } }
            }
            ruled[s] = rule;
        }
        held = now; on = std::any_of(ruled.begin(), ruled.end(), [](uint8_t r) { return r != 0; });
        const int shown = std::clamp(camera_x, 67, 734);   // the wide frame's camera
        for (unsigned k = 0; k < kLamps; ++k) if (const Field& f = lamps[k].get(); arenas >> f.arena & 1) {
            if (f.light.empty()) { if (!blank) picture[k] = f.picture.data(); } else light[k] = f.light.data();
            width[k] = f.width;
            top[k] = camera_y + Field::kAbove;
            for (const auto& p : kPassages) if (f.arena == p[0] && seen >> p[1] & 1 && camera_y > -Field::kAbove) top[k] -= kPassage;
            wide.column[k] = std::clamp(f.Column(shown), 0, f.width - Field::kSpan); narrow.column[k] = std::clamp(f.Column(camera_x) + 67, 0, f.width - Field::kSpan);
            apart |= f.pace != 0 && wide.column[k] + 67 != narrow.column[k];
        }
        if (arenas >> kBelltower & 1) Compose({camera_x, top[kBellWall], int(blank), int(apart)});
    }
    // The moonlight of the Belltower: what its three planes let through, and the openings' edges alight on the stone and the wood beside them.
    void Compose(const std::array<int, 4>& at) {
        constexpr int kStride = 2 * Field::kSpan;
        light[kBeams] = nullptr; width[kBeams] = kStride; top[kBeams] = 0; wide.column[kBeams] = 0; narrow.column[kBeams] = apart ? Field::kSpan : 67;
        if (made.empty()) made.resize(size_t(kStride) * 254);
        light[kBeams] = made.data();
        if (at == made_at) return;
        made_at = at;
        if (at[2]) { std::fill(made.begin(), made.end(), uint8_t(0)); return; }   // not the tower: the pit under it
        for (const View* v : {&wide, &narrow}) if (v == &wide || apart) for (int y = 0; y < 254; ++y) {
            uint8_t* __restrict to = &made[size_t(y) * kStride + (v == &wide ? 0 : Field::kSpan)]; std::array<uint8_t, Field::kSpan> open{};
            const uint8_t *const a = Along(*v, kBellWall, unsigned(y)), *const b = Along(*v, kBellPosts, unsigned(y)), *const c = Along(*v, kBellPillars, unsigned(y));
            uint8_t* __restrict through = y + top[kBellWall] - Field::kAbove < kSill ? open.data() : to;
            for (int x = 0; x < Field::kSpan; ++x) through[x] = uint8_t((a[x] * b[x] / 256 + 1) * c[x] / 256);
            if (through != to) for (int x = 1; x + 1 < Field::kSpan; ++x) { const int d = open[size_t(x) + 1] - open[size_t(x) - 1], e = (d < 0 ? -d : d) * 5 / 4; to[x] = uint8_t(e > 255 ? 255 : e); }
        }
    }
    template<class Rom> static float Fade(Rom&& rom, uint32_t palette, const uint16_t* live) {   // the slot's live colours against the ROM's (mk5look23::Read's)
        const unsigned count = std::min(unsigned(rom(palette)), 256u); unsigned was = 0, now = 0;
        for (unsigned i = 0; i < count; ++i) { was += mk5look::Sum(rom(palette + 16 + 16 * i)); now += mk5look::Sum(live[i]); }
        return was ? std::min(1.f, float(now) / float(was)) : 1.f;
    }
    static uint32_t Faded(uint32_t c, float f) { return mk5look::Pack(float(c >> 16 & 255) * f, float(c >> 8 & 255) * f, float(c & 255) * f); }
    bool Of(uint16_t pen) const { return ruled[pen >> 8 & 127]; }
    static constexpr bool Painted(unsigned lamp) { return lamp >= kNight && lamp < kLamps; }
    static constexpr uint32_t kNothing[Field::kSpan] = {};   // a picture's row with no colour
    const uint8_t* Along(const View& v, unsigned k, unsigned row) const {   // a picture's: its colours' bytes
        const size_t at = size_t(std::clamp(int(row) + top[k], 0, Field::kHeight - 1)) * size_t(width[k]) + size_t(v.column[k]);
        return Painted(k) ? reinterpret_cast<const uint8_t*>(picture[k] == kNothing ? kNothing : picture[k] + at) : light[k] + at;
    }
    using Row = std::array<const uint8_t*, kLights + 1>;   // each lamp's light along a frame row, by a pen's lamp
    Row At(const View& v, unsigned row) const {
        Row r{};
        for (unsigned k = 0; k < kLights; ++k) if (light[k] || Painted(k)) r[k + 1] = Along(v, k, row);
        return r;
    }
    uint32_t At(uint16_t pen, const View& v, unsigned x, unsigned row) const {
        const Pen& p = pens[pen & 0x7fff]; if (!p.lamp) return p.base;
        return By(p, Along(v, p.lamp - 1u, row), std::min(x, unsigned(Field::kFrame - 1)));
    }
    uint32_t At(uint16_t pen, const Row& row, unsigned x) const { const Pen& p = pens[pen & 0x7fff]; return p.lamp ? By(p, row[p.lamp], x) : p.base; }
    static uint32_t By(const Pen& p, const uint8_t* row, unsigned x) {
        if (p.how != kPaint) return Lit(p, row[x]);
        const uint32_t c = reinterpret_cast<const uint32_t*>(row)[x];
        return !c ? p.base : p.light == 256 ? c & 0xffffff : Faded(c, float(p.light) / 256);
    }
    static uint32_t Lit(const Pen& p, uint32_t l) {
        if (!l) return p.base;
        const auto rgb = [](uint64_t x) { return uint32_t(x >> 8 & 0xff00ff) | uint32_t(x >> 40 & 0xff00); };
        constexpr uint64_t kHalf = 0x800000800080;
        if (p.how == kAdd) return p.base + rgb(p.light * l + kHalf);
        if (p.how == kMix) return rgb((uint64_t(p.base & 0xff00) << 32 | (p.base & 0xff00ff)) * (256 - l) + p.light * l + kHalf);
        return mk5look23::Add(p.base, rgb(p.light * l + kHalf));
    }
};
}
