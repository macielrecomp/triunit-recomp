// MK3's darker stages (the user's sheets of 19/12/2026; docs/superpowers/plans/2026-12-19-mk3-cenarios-sombrios.md):
// the scenery's colours graded by pen and lit by place, Remastered presentation only (the scanout's). One bit of `mask`
// an arena (MK3_DARK_STAGES, the launcher's darkstages): off, the arena shows as before this header.
// A rule goes by the palette a slot holds, not by the frame's arena: an uppercut passage shows two arenas at once. A
// palette two arenas share has a rule of each; it holds only while its arena's key palette is in a slot.
// Every grade only multiplies the live colour, so a stage follows the game's fades. Address-only facts of MK3 2.1; no
// colour of the ROM is kept here.
#pragma once
#include "../include/mk5_look23.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace mk3::dark {
using mk5look23::Bits;
enum Arena : uint8_t { kBank = 2, kArenas = 11 };
struct Grade { float sat, gain, r, g, b; };   // the sheets' grade(): the colour's saturation, then its gain by channel
struct Rule { uint8_t arena; uint32_t palette; uint64_t indices; Grade base, light; };   // indices: 0 = all; light: the colour the arena's full light adds (gain 0: none)
struct Key { uint8_t arena; uint32_t palette; };
inline constexpr Key kKeys[] = {{kBank, 0xffc36920}};
// The Bank, A: graphite marble, the sconces' gold.
inline constexpr uint64_t kFlame = Bits({44, 45, 48, 49, 50});
inline constexpr Grade kGraphite{.3f, .5f, .94f, .98f, 1.08f}, kBankFloor{.3f, .82f, .95f, .98f, 1.06f}, kBankCity{.8f, .68f, 1, 1, 1},
                       kSconce{1, 1.02f, 1.05f, .72f, .3f}, kNone{};
inline constexpr Rule kRules[] = {   // a palette's rules adjacent, the first that holds an index wins
    {kBank, 0xffc36100, kFlame, {1, 1, 1.25f, 1.1f, .8f}, kNone}, {kBank, 0xffc36100, 0, kGraphite, kSconce},
    {kBank, 0xffc36920, 0, kGraphite, kSconce}, {kBank, 0xffc35cf0, 0, kGraphite, kSconce},
    {kBank, 0xffc36510, 0, {1, .62f, .85f, 1, .95f}, kSconce},
    {kBank, 0xffc36d30, 0, kGraphite, kSconce},   // the step: its risers go on in the marble (the sheet left them lighter, a seam)
    {kBank, 0xff9214a0, 0, kBankFloor, kSconce},
    {kBank, 0xffc37910, 0, kBankCity, kNone}, {kBank, 0xffc37d20, 0, kBankCity, kNone}, {kBank, 0xffc38130, 0, kBankCity, kNone},
    {kBank, 0xffc38540, 0, kBankCity, kNone}, {kBank, 0xffc39170, 0, kBankCity, kNone}, {kBank, 0xffc38950, 0, {.9f, .8f, 1, 1, 1}, kNone},
};
inline uint32_t Graded(const Grade& g, uint32_t rgb) {
    const float r = float(rgb >> 16 & 255), gr = float(rgb >> 8 & 255), b = float(rgb & 255), l = .299f * r + .587f * gr + .114f * b;
    const auto m = [&](float c, float k) { return std::clamp((l + (c - l) * g.sat) * g.gain * k, 0.f, 255.f); };
    return mk5look::Pack(m(r, g.r), m(gr, g.g), m(b, g.b));
}
// An arena's light on its own plane (0..255 of the full light), by plane column and scene row; made once, when first shown.
// Its sources stand on a plane that moves `pace` columns a camera column: a source at plane column p shows at column
// p - kOrigin - pace (camera - 67) of the wide frame (measured 19/12 over a walk and three jumps: within 1.4 columns).
struct Field {
    static constexpr int kWidth = 1536, kAbove = 24, kHeight = 254 + kAbove;
    float pace = 0, origin = 0;
    std::vector<uint8_t> light;
    template<class F> void Make(F&& at) {
        light.resize(size_t(kWidth) * kHeight);
        for (int y = 0; y < kHeight; ++y) for (int x = 0; x < kWidth; ++x) light[size_t(y) * kWidth + x] = uint8_t(std::clamp(at(float(x), float(y - kAbove)), 0.f, 1.f) * 255 + .5f);
    }
    int Column(int camera) const { return int(std::lround(origin + pace * float(camera - 67))); }   // the plane column at the wide frame's column 0
};
inline float Glow(float x, float y, float cx, float cy, float rx, float ry) { const float a = (x - cx) / rx, b = (y - cy) / ry; return std::exp(-a * a - b * b); }
inline const Field& Light(unsigned arena) {
    static std::array<Field, kArenas> all;
    Field& f = all[arena];
    if (f.light.empty() && arena == kBank) {
        f.pace = .6987f; f.origin = 274;
        f.Make([](float x, float y) {   // a glow on the wall around each of the two sconces, and its pool on the floor
            float g = 0; for (const float p : {590.7f, 954.f}) g += Glow(x, y, p, 97, 46, 52) + .55f * Glow(x, y, p, 222, 90, 26);
            return g / 1.2f; });
    }
    return f;
}
// The frame's dark stages (a cache, not state): each ruled slot's pens in their new colour, and the colour full light adds.
struct Stage {
    struct Pen { uint32_t base = 0, light = 0; };   // light: its arena above the colour (0: none)
    uint32_t mask = 0;
    bool on = false;                         // a slot of the frame is ruled
    std::array<uint8_t, 128> ruled{};
    std::array<uint32_t, 128> held{}; uint64_t made_from = 0; uint32_t made_arenas = 0;
    std::vector<uint16_t> live;              // the palette `pens` were made from
    std::vector<Pen> pens;
    static constexpr int kFrame = 534;       // the wide frame's columns
    struct View { std::array<int, kArenas> column{}; int row = 0; } narrow, wide;   // where the frame's column 0 and row 0 stand on each arena's light
    std::array<const uint8_t*, kArenas> light{};
    bool apart = false;                      // the wide frame's light does not stand where the arcade's does (its camera stops short)

    template<class Slot> void Read(Slot&& slot, const std::vector<uint16_t>& palette, const uint32_t* colours, uint64_t palettes, int camera_x, int camera_y) {   // palettes: a count of the palettes seen, so an equal one is the same palette
        on = apart = false; light = {};
        if (!mask) return;
        uint32_t arenas = 0; std::array<uint32_t, 128> now{};
        for (unsigned s = 0; s < now.size(); ++s) { now[s] = slot(s); for (const Key& k : kKeys) if (now[s] == k.palette) arenas |= mask & 1u << k.arena; }
        if (!arenas) { ruled.fill(0); made_arenas = 0; return; }
        const bool stale = palettes != made_from || now != held || arenas != made_arenas; made_from = palettes; made_arenas = arenas;
        if (pens.empty()) { pens.resize(0x8000); live.resize(0x8000); }
        for (unsigned s = 0; stale && s < now.size(); ++s) {
            const Rule* first = now[s] ? std::find_if(std::begin(kRules), std::end(kRules), [&](const Rule& r) { return r.palette == now[s] && arenas >> r.arena & 1; }) : std::end(kRules);
            const uint8_t rule = first == std::end(kRules) ? 0 : uint8_t(first - kRules + 1);
            if ((ruled[s] != rule || held[s] != now[s] || std::memcmp(&live[s * 256], &palette[s * 256], 512))) {
                std::copy_n(palette.begin() + s * 256, 256, live.begin() + s * 256);
                if (!rule) for (unsigned i = 0; i < 256; ++i) pens[s * 256 + i] = {colours[s * 256 + i], 0};   // as the arcade's: the scanout then reads every pen here
                else for (unsigned i = 0; i < 256; ++i) {
                    const Rule* r = first; while (r->indices && !(i < 64 && r->indices >> i & 1)) ++r;   // a palette's last rule takes every index
                    const uint32_t rgb = colours[s * 256 + i], light = r->light.gain > 0 ? Graded(r->light, rgb) : 0;
                    pens[s * 256 + i] = {Graded(r->base, rgb), light ? light | uint32_t(r->arena + 1) << 24 : 0};
                }
            }
            ruled[s] = rule;
        }
        held = now; on = std::any_of(ruled.begin(), ruled.end(), [](uint8_t r) { return r != 0; });
        const int shown = std::clamp(camera_x, 67, 734);   // the wide frame's camera
        narrow.row = wide.row = std::clamp(camera_y, -Field::kAbove, 0) + Field::kAbove;   // the fight's camera only rises
        for (unsigned a = 0; a < kArenas; ++a) if (arenas >> a & 1) {
            const Field& f = Light(a); light[a] = f.light.empty() ? nullptr : f.light.data();
            wide.column[a] = std::clamp(f.Column(shown), 0, Field::kWidth - kFrame); narrow.column[a] = std::clamp(f.Column(camera_x) + 67, 0, Field::kWidth - kFrame); apart |= wide.column[a] + 67 != narrow.column[a];
        }
    }
    bool Of(uint16_t pen) const { return ruled[pen >> 8 & 127]; }
    using Row = std::array<const uint8_t*, kArenas + 1>;   // each arena's light along a frame row, by a pen's light >> 24
    Row At(const View& v, unsigned row) const {
        Row r{};
        for (unsigned a = 0; a < kArenas; ++a) if (light[a]) r[a + 1] = light[a] + size_t(std::min(int(row) + v.row, Field::kHeight - 1)) * Field::kWidth + v.column[a];
        return r;
    }
    uint32_t At(uint16_t pen, const View& v, unsigned x, unsigned row) const {
        const Pen& p = pens[pen & 0x7fff]; if (!p.light) return p.base;
        const unsigned a = (p.light >> 24) - 1;
        return Lit(p, light[a][size_t(std::min(int(row) + v.row, Field::kHeight - 1)) * Field::kWidth + size_t(v.column[a]) + std::min(x, unsigned(kFrame - 1))]);
    }
    uint32_t At(uint16_t pen, const Row& row, unsigned x) const { const Pen& p = pens[pen & 0x7fff]; return p.light ? Lit(p, row[p.light >> 24][x]) : p.base; }
    static uint32_t Lit(const Pen& p, uint32_t l) {
        if (!l) return p.base;
        const uint32_t rb = ((p.light & 0xff00ff) * l + 0x800080) >> 8 & 0xff00ff, g = ((p.light & 0xff00) * l + 0x8000) >> 8 & 0xff00;
        const uint32_t srb = (p.base & 0xff00ff) + rb, sg = (p.base & 0xff00) + g, crb = srb & 0x1000100, cg = sg & 0x10000;   // each channel held at 255 (mk5look23::Add)
        return ((srb | (crb - (crb >> 8))) & 0xff00ff) | ((sg | (cg - (cg >> 8))) & 0xff00);
    }
};
}
