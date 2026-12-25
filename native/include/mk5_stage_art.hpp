#pragma once
#include "mk5_select.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <utility>
#include <vector>
// The figures four of MK1's painted stages stand on (mk5_stage_gpu.hpp, texture t10): cut from the player's own ROM when the
// game opens, four times as large with smooth outlines. Nothing of them is in the repository, only where each piece is and
// where it goes. A figure's place here is the one its shader reads (GUARD, MAN, HEAD.. in mk5_stage_gpu_shader.hpp).
namespace mk5stageart {
struct Art { unsigned width = 0, height = 0; std::vector<uint8_t> rgba; explicit operator bool() const { return !rgba.empty(); } };
using Texel = std::array<float, 4>;   // red, green, blue, cover, 0..1
struct Image {
    int w = 0, h = 0; std::vector<Texel> at;
    Image() = default;
    Image(int wide, int high) : w(wide), h(high), at(size_t(wide) * size_t(high)) {}
    Texel& operator()(int x, int y) { return at[size_t(y) * size_t(w) + size_t(x)]; }
    const Texel& operator()(int x, int y) const { return at[size_t(y) * size_t(w) + size_t(x)]; }
};
inline constexpr int kUp = 4;
inline float Unit(float v) { return std::clamp(v, 0.f, 1.f); }
// A picture of the graphics ROM: its bit, size and palette, mirrored or not, and its corner in the figure it is part of.
struct Cut { uint32_t source; int w, h; uint32_t palette; bool flip = false; int x = 0, y = 0; };
struct Rom {
    const std::vector<uint8_t>&program, &graphics;
    uint16_t Word(uint32_t bit) const { const size_t at = (bit - 0xff800000u) / 8; return at + 1 < program.size() ? uint16_t(program[at] | program[at + 1] << 8) : uint16_t(0); }
    uint8_t Byte(size_t at) const { return at < graphics.size() ? graphics[at] : uint8_t(0); }
    Image operator()(const Cut& c) const {
        std::array<Texel, 64> colour{}; const unsigned n = std::min<unsigned>(Word(c.palette), 64);
        for (unsigned i = 0; i < 64; ++i) { const unsigned v = i < n ? Word(c.palette + 16 + 16 * i) : 0; colour[i] = {float(v >> 10 & 31) / 31, float(v >> 5 & 31) / 31, float(v & 31) / 31, i ? 1.f : 0.f}; }
        Image o(c.w, c.h);
        for (int y = 0; y < c.h; ++y) for (int x = 0; x < c.w; ++x) {
            const uint32_t bit = c.source + 6 * uint32_t(y * c.w + x);
            o(c.flip ? c.w - 1 - x : x, y) = colour[(unsigned(Byte(bit >> 3)) | unsigned(Byte((bit >> 3) + 1)) << 8) >> (bit & 7) & 63];
        }
        return o;
    }
    // inked: a piece's x is that of its first column with ink.
    Image Compose(int w, int h, const std::vector<Cut>& cuts, bool inked = false) const {
        Image o(w, h);
        for (const Cut& c : cuts) {
            const Image p = (*this)(c); int first = 0;
            const auto ink = [&](int x) { for (int y = 0; y < p.h; ++y) if (p(x, y)[3] > 0) return true; return false; };
            if (inked) while (first + 1 < p.w && !ink(first)) ++first;
            for (int y = 0; y < p.h; ++y) for (int x = 0; x < p.w; ++x) { const int u = c.x - first + x, v = c.y + y; if (p(x, y)[3] > 0 && u >= 0 && u < w && v >= 0 && v < h) o(u, v) = p(x, y); }
        }
        return o;
    }
};
template <class F> void Clear(Image& o, F&& where) { for (int y = 0; y < o.h; ++y) for (int x = 0; x < o.w; ++x) if (where(x, y)) o(x, y) = {}; }
// Colours grow n pixels past the outline: none of the empty pixels' leaks in. The cover stays.
inline Image Fill(const Image& a, int n = 6) {
    Image c = a; for (auto& t : c.at) for (int k = 0; k < 3; ++k) t[size_t(k)] *= t[3];
    for (bool grew = true; n-- && grew;) {
        const Image was = c; grew = false;
        for (int y = 0; y < c.h; ++y) for (int x = 0; x < c.w; ++x) if (was(x, y)[3] == 0) {
            Texel s{}; for (int v = std::max(y - 1, 0); v <= std::min(y + 1, c.h - 1); ++v) for (int u = std::max(x - 1, 0); u <= std::min(x + 1, c.w - 1); ++u) for (size_t k = 0; k < 4; ++k) s[k] += was(u, v)[k];
            if (s[3] > 0) { c(x, y) = {s[0] / s[3], s[1] / s[3], s[2] / s[3], 1}; grew = true; }
        }
    }
    for (size_t i = 0; i < c.at.size(); ++i) c.at[i][3] = a.at[i][3];
    return c;
}
inline std::array<float, 4> Cubic(float f) { return {f * (-.5f + f * (1 - .5f * f)), 1 + f * f * (-2.5f + 1.5f * f), f * (.5f + f * (2 - 1.5f * f)), f * f * (-.5f + .5f * f)}; }
// Catmull-Rom at (x, y), pixel centres at whole numbers.
inline Texel Sample(const Image& a, float x, float y) {
    const int ix = int(std::floor(x)), iy = int(std::floor(y)); const auto wx = Cubic(x - float(ix)), wy = Cubic(y - float(iy)); Texel o{};
    for (int j = 0; j < 4; ++j) { const Texel* row = &a(0, std::clamp(iy + j - 1, 0, a.h - 1)); for (int i = 0; i < 4; ++i) { const Texel& t = row[std::clamp(ix + i - 1, 0, a.w - 1)]; const float w = wy[size_t(j)] * wx[size_t(i)]; for (size_t k = 0; k < 4; ++k) o[k] += t[k] * w; } }
    return o;
}
struct Plane {
    int w, h; std::vector<float> at;
    Plane(int wide, int high) : w(wide), h(high), at(size_t(wide) * size_t(high)) {}
    float& operator()(int x, int y) { return at[size_t(y) * size_t(w) + size_t(x)]; }
    float operator()(int x, int y) const { return at[size_t(y) * size_t(w) + size_t(x)]; }
    float Dx(int x, int y) const { const int l = std::max(x - 1, 0), r = std::min(x + 1, w - 1); return ((*this)(r, y) - (*this)(l, y)) / float(r - l); }
    float Dy(int x, int y) const { const int l = std::max(y - 1, 0), r = std::min(y + 1, h - 1); return ((*this)(x, r) - (*this)(x, l)) / float(r - l); }
};
inline Plane Blur(const Plane& a) {
    Plane b(a.w, a.h), c(a.w, a.h);
    for (int y = 0; y < a.h; ++y) for (int x = 0; x < a.w; ++x) b(x, y) = (a(x, std::max(y - 1, 0)) + 2 * a(x, y) + a(x, std::min(y + 1, a.h - 1))) / 4;
    for (int y = 0; y < a.h; ++y) for (int x = 0; x < a.w; ++x) c(x, y) = (b(std::max(x - 1, 0), y) + 2 * b(x, y) + b(std::min(x + 1, a.w - 1), y)) / 4;
    return c;
}
// Twice as large, then every pixel drawn towards the middle of its edge: outlines stay smooth and thin.
inline Image Twice(const Image& a, float k) {
    Image b(2 * a.w, 2 * a.h); Plane l(b.w, b.h);
    for (int y = 0; y < b.h; ++y) for (int x = 0; x < b.w; ++x) {
        Texel t = Sample(a, (float(x) + .5f) / 2 - .5f, (float(y) + .5f) / 2 - .5f); for (float& v : t) v = Unit(v);
        b(x, y) = t; l(x, y) = (t[0] * .3f + t[1] * .59f + t[2] * .11f + t[3]) * .6f;
    }
    l = Blur(l); Plane e(b.w, b.h); for (int y = 0; y < b.h; ++y) for (int x = 0; x < b.w; ++x) e(x, y) = std::hypot(l.Dx(x, y), l.Dy(x, y));
    e = Blur(Blur(e)); Image o(b.w, b.h);
    for (int y = 0; y < b.h; ++y) for (int x = 0; x < b.w; ++x) {
        const float u = e.Dx(x, y), v = e.Dy(x, y), n = std::max(std::hypot(u, v), 1e-5f), s = k * std::min(n * 40, 1.f);
        Texel t = Sample(b, float(x) - u / n * s, float(y) - v / n * s); for (float& c : t) c = Unit(c);
        o(x, y) = t;
    }
    return o;
}
// round: its columns go on from the last to the first (a row of monks).
inline Image Soft(const Image& a, bool round = false) {
    constexpr float k = .55f; Image c = Fill(a);
    if (round) { Image t(3 * a.w, a.h); for (int y = 0; y < t.h; ++y) for (int x = 0; x < t.w; ++x) t(x, y) = c(x % a.w, y); c = std::move(t); }
    c = Twice(Twice(c, k), k * 1.3f);
    if (round) { const int n = kUp * a.w; Image t(n + 32, c.h); for (int y = 0; y < t.h; ++y) for (int x = 0; x < t.w; ++x) t(x, y) = c(n - 16 + x, y); c = std::move(t); }
    for (auto& t : c.at) t[3] = Unit((t[3] - .5f) * 1.7f + .5f);
    return c;
}
// Straight pieces: whole pixels, the steps of their outline cut (scale2x, twice).
inline Image Hard(const Image& a) {
    const auto cut = [](const Image& p) {
        Image o(2 * p.w, 2 * p.h);
        for (int y = 0; y < p.h; ++y) for (int x = 0; x < p.w; ++x) {
            const Texel &e = p(x, y), &b = p(x, std::max(y - 1, 0)), &h = p(x, std::min(y + 1, p.h - 1)), &d = p(std::max(x - 1, 0), y), &f = p(std::min(x + 1, p.w - 1), y); const bool on = b != h && d != f;
            o(2 * x, 2 * y) = on && d == b ? d : e; o(2 * x + 1, 2 * y) = on && b == f ? b : e; o(2 * x, 2 * y + 1) = on && d == h ? d : e; o(2 * x + 1, 2 * y + 1) = on && h == f ? h : e;
        }
        return o;
    };
    const Image c = Fill(a); Image o = cut(cut(a));
    for (int y = 0; y < o.h; ++y) for (int x = 0; x < o.w; ++x) { const Texel& t = c(x / kUp, y / kUp); o(x, y) = {t[0], t[1], t[2], o(x, y)[3]}; }
    return o;
}
// ---- the figures
inline constexpr uint32_t kShang = 0xffea6dc0, kFrieze = 0xffe80f50;
// The host on his throne: his lap, and on it a head in one of its seven turns, or one of the three pictures of his claps.
inline Image Host(const Rom& rom, int head, int clap = 0) {
    constexpr uint32_t p = kShang; std::vector<Cut> c{{0x245a176, 47, 60, p, false, 17, 57}}; const auto add = [&](std::initializer_list<Cut> more) { c.insert(c.end(), more); };
    if (clap == 0) add({{0x244d17a + 0x189cu * uint32_t(head), 25, 42, p, false, 25, 1}, {0x2458a7e, 18, 35, p, false, 50, 22}, {0x2457dbe, 16, 34, p, false, 9, 23}, {0x2459942, 25, 14, p, false, 25, 43}});
    if (clap == 1) add({{0x2462378, 20, 11, p, false, 27, 1}, {0x24628a0, 66, 37, p, false, 10, 12}, {0x24661dc, 34, 8, p, false, 20, 49}});
    if (clap == 2) add({{0x2462378, 20, 11, p, false, 27, 1}, {0x246683c, 36, 10, p, false, 24, 12}, {0x24670ac, 56, 26, p, false, 12, 22}, {0x24692cc, 33, 9, p, false, 21, 48}});
    if (clap == 3) add({{0x24699c2, 20, 17, p, false, 27, 2}, {0x246a1ba, 44, 25, p, false, 17, 19}, {0x246bb82, 36, 13, p, false, 19, 44}});
    return rom.Compose(76, 117, c);
}
// The big guard with his spear, as the ROM has him.
inline Image Guard(const Rom& rom) {
    constexpr uint32_t g = 0xffe860f0, head = 0xffe85ce0;
    return rom.Compose(82, 92, {{0x271bc2c, 8, 41, g, false, 5, 50}, {0x271d15c, 8, 50, g, false, 0, 0}, {0x2702414, 48, 64, g, false, 33, 27}, {0x270be7c, 24, 23, head, false, 39, 12}, {0x270e5dc, 28, 22, g, false, 7, 34}});
}
// His shaft a straight one, in the place of the ROM's steps of a pixel, and a blade of two faces: behind his hand.
inline Image Spearman(const Rom& rom) {
    Image g = Guard(rom); Clear(g, [](int x, int y) { return (y < 40 && x < 6) || (y >= 48 && y < 87 && x >= 4 && x < 11); });
    Image o = Soft(g);
    for (int j = 0; j < o.h; ++j) for (int i = 0; i < o.w; ++i) {
        const float y = (float(j) + .5f) / kUp, x = (float(i) + .5f) / kUp, t = Unit((y - 9) / 78), half = 1.4f - .55f * t, u = x - 3 - .08f * (y - 10), s = u / half;
        float a = y > 9.2f && y < 87.6f ? Unit((1 - std::abs(s)) * half * kUp + .5f) : 0; const float l = .30f + .55f * Unit(1 - std::abs(s + .35f) * 1.1f);
        std::array<float, 3> c{l * .92f, l * .86f, l * .82f}; const float turn = (y - 9.2f) / 2.4f; if (y > 9.2f && y < 16.5f && turn - std::floor(turn) < .75f) c = {l, l * .42f, l * .34f};
        for (float& v : c) v *= 1 - .35f * t;
        const float v = Unit(y / 10), w = 2 * (v < .25f ? .05f + .33f * v / .25f : v < .62f ? .38f + .62f * (v - .25f) / .37f : v < .88f ? 1 - .38f * (v - .62f) / .26f : .62f - .17f * (v - .88f) / .12f);
        const float e = y < 9.8f ? Unit((w - std::abs(u)) * kUp * .9f + .5f) : 0, m = (u < 0 ? .98f : .66f) - .22f * Unit(v - .8f); if (e > a) { c = {m, m * .97f, m * .94f}; a = e; }
        Texel& to = o(i, j); const float n = to[3]; for (size_t k = 0; k < 3; ++k) to[k] = to[k] * n + c[k] * (1 - n);
        to[3] = n + a * (1 - n);
    }
    return o;
}
// The same guard without his spear, his robe smoothed and let down to his feet.
inline Image Robed(const Rom& rom) {
    Image g = Guard(rom); Clear(g, [](int x, int y) { return x < 3 || (y < 40 && x < 6) || (y >= 48 && x >= 3 && x < 12) || (y >= 60 && x < 30); });
    Image o = g;
    for (int y = 31; y < g.h; ++y) for (int x = 0; x < g.w; ++x) if (g(x, y)[3] > 0) {
        const bool low = y > 62; const int top = low ? std::max(y - 4, 57) : y - 1, end = std::min(low ? y + 5 : y + 2, g.h), left = low ? x : std::max(x - 1, 0), right = std::min(low ? x + 1 : x + 2, g.w);
        for (size_t k = 0; k < 3; ++k) {
            std::vector<float> v; for (int j = top; j < end; ++j) for (int i = left; i < right; ++i) if (g(i, j)[3] > 0) v.push_back(g(i, j)[k]);
            std::sort(v.begin(), v.end()); o(x, y)[k] = (v[(v.size() - 1) / 2] + v[v.size() / 2]) / 2;
        }
    }
    const Image a = Soft(o); constexpr int more = 12 * kUp; constexpr float from = 62 * kUp, was = 28.5f * kUp; o = Image(a.w, a.h + more);
    for (int j = 0; j < o.h; ++j) for (int i = 0; i < o.w; ++i) {
        const float y = float(j) / kUp, x = float(i) / kUp, z = (x - 55) / 17, hem = 100.6f + 1.6f * std::sqrt(Unit(1 - z * z));
        Texel t = Sample(a, float(i), float(j) < from ? float(j) : from + (float(j) - from) * was / (was + more)); t[3] *= Unit((hem - y) * kUp + .5f); for (size_t k = 0; k < 3; ++k) t[k] *= 1 - .45f * Unit((y - hem + 5) / 5);
        for (const auto& [cx, cy, rx, ry] : {std::array{44.5f, 101.6f, 3.6f, 1.7f}, std::array{66.f, 101.8f, 4.2f, 1.7f}}) {   // his shoes, under the hem
            const float in = Unit((1 - std::hypot((x - cx) / rx, (y - cy) / ry)) * rx * kUp * .6f + .5f) * (1 - t[3]), l = (.80f - .25f * (y - cy) / ry) * in;
            t = {t[0] * (1 - in) + .86f * l, t[1] * (1 - in) + .80f * l, t[2] * (1 - in) + .74f * l, t[3] + in};
        }
        for (float& v : t) v = Unit(v);
        o(i, j) = t;
    }
    return o;
}
// The throne's golden dragon without its ring and whiskers (the shader draws them, thin and round), without the flat shadow
// under it and the crumbs that leaves.
inline Image Dragon(const Rom& rom) {
    constexpr uint32_t p = 0xffe92810;
    Image o = rom.Compose(148, 92, {{0x28a2094, 116, 30, p, false, 12, 59}, {0x28a1794, 24, 16, p, false, 125, 63}, {0x28a7224, 44, 23, p, false, 51, 36}, {0x28a89dc, 20, 7, p, false, 51, 19}, {0x28a8d24, 52, 55, p, false, 1, 4}}, true);
    Clear(o, [](int x, int y) { return (y <= 10 && x < 24 && !(x >= 14 && x <= 18)) || (y > 10 && y <= 17 && x <= 10) || (y >= 18 && y <= 19 && x <= 16) || (y <= 26 && x >= 51); });
    Plane flat(o.w, o.h), core(o.w, o.h); const auto near_ = [](const Plane& a, int x, int y, int wide) { int n = 0; for (int v = std::max(y - 1, 0); v <= std::min(y + 1, a.h - 1); ++v) for (int u = std::max(x - wide, 0); u <= std::min(x + wide, a.w - 1); ++u) n += a(u, v) > 0; return n; };
    for (int y = 0; y < o.h; ++y) for (int x = 0; x < o.w; ++x) for (const auto& c : {std::array{90.f, 66.f, 49.f}, std::array{115.f, 90.f, 74.f}}) {
        const Texel& t = o(x, y); if (t[3] > 0 && std::max({std::abs(t[0] * 255 - c[0]), std::abs(t[1] * 255 - c[1]), std::abs(t[2] * 255 - c[2])}) < 1.5f) flat(x, y) = 1; }
    for (int y = 70; y < o.h; ++y) for (int x = 0; x < o.w; ++x) core(x, y) = flat(x, y) > 0 && near_(flat, x, y, 1) >= 6;
    Clear(o, [&](int x, int y) { return flat(x, y) > 0 && near_(core, x, y, 2) > 0; });
    Plane seen(o.w, o.h);
    for (int y = 0; y < o.h; ++y) for (int x = 0; x < o.w; ++x) if (o(x, y)[3] > 0 && !(seen(x, y) > 0)) {
        std::vector<std::pair<int, int>> bit{{x, y}}; seen(x, y) = 1;
        for (size_t i = 0; i < bit.size(); ++i) { const auto [a, b] = bit[i]; for (int v = std::max(b - 1, 0); v <= std::min(b + 1, o.h - 1); ++v) for (int u = std::max(a - 1, 0); u <= std::min(a + 1, o.w - 1); ++u) if (o(u, v)[3] > 0 && !(seen(u, v) > 0)) { seen(u, v) = 1; bit.push_back({u, v}); } }
        if (bit.size() < 60) for (const auto& [a, b] : bit) o(a, b) = {};
    }
    return o;
}
// A portrait of the select screen in a cell of 64x80, inside its fighter's own outline (corners, the portrait's pixels): the statues' heads.
struct Corner { float x, y; };
inline Image Head(const Rom& rom, unsigned who, const std::vector<Corner>& outline) {
    constexpr int fine = 8; const Image p = rom({mk5select::kFacts[who].source, int(mk5select::kWidth), int(mk5select::kHeight), mk5select::kFacts[who].palette}); Image o(64, 80), w(64, 80);
    for (int y = 0; y < o.h; ++y) for (int x = 0; x < o.w; ++x) {
        int in = 0;
        for (int j = 0; j < fine; ++j) for (int i = 0; i < fine; ++i) {
            const float u = float(x) + float(i) / fine - 2, v = float(y) + float(j) / fine - 2; bool on = false;
            for (size_t a = 0, b = outline.size() - 1; a < outline.size(); b = a++) { const Corner &q = outline[a], &r = outline[b]; if ((q.y > v) != (r.y > v) && u < (r.x - q.x) * (v - q.y) / (r.y - q.y) + q.x) on = !on; }
            in += on;
        }
        const float cover = float(in) / (fine * fine); const bool inside = x >= 2 && x < 61 && y >= 2 && y < 76; if (inside) o(x, y) = p(x - 2, y - 2);
        o(x, y)[3] = cover; w(x, y) = o(x, y); w(x, y)[3] = cover > .98f && !(who == 4 && y >= 50 && x >= 44);   // fighter 4's yellow shoulder is not the cowl
    }
    w = Fill(w, 80); for (size_t i = 0; i < o.at.size(); ++i) w.at[i][3] = o.at[i][3];
    return w;
}
// The atlas of a stage (its number in mk5stagegpu::kStage), empty: it has none.
inline Art Build(unsigned stage, const Rom& rom) {
    Art art; const auto size = [&](unsigned w, unsigned h) { art = {w, h, std::vector<uint8_t>(size_t(w) * h * 4)}; };
    const auto put = [&](int x, int y, const Image& p) { for (int j = 0; j < p.h; ++j) for (int i = 0; i < p.w; ++i) for (size_t k = 0; k < 4; ++k) art.rgba[(size_t(y + j) * art.width + size_t(x + i)) * 4 + k] = uint8_t(p(i, j)[k] * 255 + .5f); };
    if (stage == 1) {   // the Courtyard
        size(1600, 2832); constexpr uint32_t f = kFrieze, d = 0xffe83860, r = 0xffe858d0;
        for (int i = 0; i < 9; ++i) {   // a period of the monks' back row, 87 columns: six pictures that sway, three that clap
            const Image m = rom({0x24fe9ba + 0x69d2u * uint32_t(i), 105, 43, 0xffe82db0}); Image row(87, 45);
            for (const int at : {87, 0, -87}) for (int y = 0; y < m.h; ++y) for (int x = 0; x < m.w; ++x) if (const int u = x + at - 9; u >= 0 && u < row.w && m(x, y)[3] > 0) row(u, y + 2) = m(x, y);
            put(4 + 388 * (i % 4), 1324 + 188 * (i / 4), Soft(row, true));
        }
        for (int i = 0; i < 4; ++i) put(4 + 312 * i, 4, Soft(Host(rom, 0, i)));
        for (int i = 0; i < 6; ++i) put(4 + 312 * (i % 5), 1888 + 472 * (i / 5), Soft(Host(rom, i + 1)));
        put(1252, 4, Spearman(rom)); put(4, 480, Soft(rom({0x26f3c6c, 28, 83, 0xffe831b0})));
        put(124, 480, Hard(rom.Compose(264, 72, {{0x270ab5c, 48, 17, f, false, 0, 1}, {0x2711cfc, 168, 14, f, false, 46, 1}, {0x270ab5c, 48, 17, f, true, 212, 1}, {0x270f50c, 24, 71, f, false, 46, 12}, {0x270f50c, 24, 71, f, false, 190, 12}})));
        put(4, 820, Soft(rom.Compose(384, 62, {{0x26f79a4, 96, 62, r, true, 0, 0}, {0x271577c, 48, 62, f, false, 96, 0}, {0x271577c, 48, 62, f, false, 144, 0}, {0x271577c, 48, 62, f, false, 192, 0}, {0x271577c, 48, 62, f, false, 240, 0}, {0x26f79a4, 96, 62, r, false, 288, 0}})));
        put(4, 1076, Soft(rom({0x26dee4c, 104, 60, 0xffe83c70}))); put(428, 1076, Soft(rom({0x271dabc, 88, 55, 0xffe84080}))); put(788, 1076, Soft(rom({0x2724c2c, 48, 55, 0xffe84490})));
        put(988, 1076, Soft(rom.Compose(77, 47, {{0x270f44c, 8, 4, d, false, 0, 41}, {0x270cb6c, 24, 47, d, false, 8, 0}, {0x2700524, 44, 30, d, false, 32, 16}})));
        put(392, 1700, Soft(rom({0x2708ce4, 12, 43, f}))); put(448, 1700, Soft(rom({0x265e8cc, 48, 26, 0xffe80950}))); put(648, 1700, Hard(rom({0x26dd7fc, 56, 17, f})));
    } else if (stage == 2) {   // the Palace Gates
        size(1600, 1656); constexpr uint32_t g = 0xffe80540, w = 0xffe80950, t = 0xffe87740, h = 0xffe87f60, s = 0xffe88b90, j = 0xffe88370, d = 0xffe8b430;
        put(4, 4, Soft(rom.Compose(190, 254, {{0x261ffec, 72, 143, g, false, 3, 111}, {0x263315c, 72, 111, g, false, 3, 0}, {0x26558fc, 44, 69, g, false, 72, 0}, {0x266333c, 28, 81, g, false, 115, 0}, {0x2667e0c, 40, 104, g, false, 143, 107}, {0x266df8c, 48, 91, g, false, 143, 16}})));
        put(772, 4, Soft(rom.Compose(104, 214, {{0x274ceec, 36, 46, h, true, 1, 209}, {0x274ceec, 36, 46, h, true, 1, 163}, {0x274ceec, 36, 46, h, true, 1, 117}, {0x2764e5c, 20, 97, h, true, 17, 117}, {0x27594bc, 176, 45, h, false, 4, 0},
            {0x274fd3c, 96, 27, d, true, 3, 45}, {0x27857e4, 80, 50, h, true, 99, 44}, {0x274ceec, 36, 46, h, true, 1, 71}, {0x276d004, 16, 142, j, true, 37, 71}, {0x2767bd4, 8, 9, h, true, 17, 104}})));
        put(1196, 4, Soft(rom.Compose(68, 165, {{0x277daec, 64, 24, s, true, 4, 141}, {0x27772dc, 60, 74, s, true, 0, 67}, {0x278204c, 44, 31, s, true, 15, 36}, {0x2784044, 28, 36, s, true, 23, 0}})));
        put(4, 1028, Soft(rom.Compose(46, 119, {{0x268af3c, 36, 57, w, false, 3, 0}, {0x26805d4, 44, 62, w, false, 0, 57}}))); put(196, 1028, Robed(rom));
        put(532, 1028, Soft(rom.Compose(36, 102, {{0x274f5bc, 16, 20, s, true, 12, 0}, {0x274bc2c, 28, 20, s, true, 8, 20}, {0x27487dc, 36, 43, s, true, 0, 40}, {0x274ac24, 36, 19, s, true, 0, 83}}, true)));
        put(684, 1028, Soft(rom({0x26af554, 28, 83, 0xffe81770}))); put(804, 1028, Soft(rom.Compose(64, 41, {{0x2644afc, 32, 41, w, false, 0, 0}, {0x2644afc, 32, 41, w, true, 30, 0}})));
        put(1068, 1028, Soft(rom({0x263ecac, 64, 41, t}))); put(4, 1512, Soft(rom({0x26761c4, 84, 34, t}))); put(348, 1512, Soft(rom({0x267a4b4, 44, 26, t})));
    } else if (stage == 4) {   // the Throne Room
        size(1600, 2172); constexpr uint32_t w = 0xffe91ff0, b = 0xffe91be0, q = 0xffe93030, c = 0xffe93c60;
        constexpr int man[10][2] = {{944, 4}, {1256, 4}, {4, 836}, {316, 836}, {628, 836}, {940, 836}, {1252, 836}, {4, 1312}, {316, 1312}, {628, 1312}};
        for (int i = 0; i < 10; ++i) put(man[i][0], man[i][1], Soft(Host(rom, i < 7 ? i : 0, std::max(i - 6, 0))));
        put(4, 4, Soft(rom.Compose(48, 206, {{0x28682e4, 44, 50, c, false, 2, 0}, {0x2866d3c, 44, 71, c, false, 2, 50}, {0x2866d3c, 44, 71, c, false, 2, 121}, {0x2864d8c, 52, 26, c, false, 0, 179}}, true)));
        put(204, 4, Soft(rom.Compose(53, 164, {{0x28bd34c, 12, 70, b, false, 10, 95}, {0x28be6fc, 16, 114, b, false, 20, 34}, {0x28c11bc, 12, 18, b, false, 20, 147}, {0x28c16cc, 20, 36, b, false, 34, 37}}, true)));
        put(424, 4, Soft(rom.Compose(128, 158, {{0x286c4e4, 28, 158, w, false, 0, 0}, {0x2880254, 40, 29, w, false, 25, 0}, {0x287bcf4, 40, 52, w, false, 25, 106}, {0x2880254, 40, 29, w, true, 64, 0}, {0x287bcf4, 40, 52, w, true, 64, 106}, {0x286c4e4, 28, 158, w, true, 103, 0}, {0x2872c94, 80, 77, w, true, 25, 29}}, true)));
        put(940, 1312, Soft(rom({0x2888474, 44, 104, 0xffe93440}))); put(1124, 1312, Soft(rom({0x2895bfc, 52, 99, 0xffe93850})));
        put(4, 1788, Soft(rom.Compose(98, 94, {{0x28aec34, 52, 38, q, false, 4, 0}, {0x28aec34, 52, 38, q, true, 49, 0}, {0x28b1a84, 36, 56, q, false, 0, 38}, {0x28b1a84, 36, 56, q, true, 62, 38}}, true)));
        put(404, 1788, Soft(Dragon(rom)));
    } else if (stage == 6) {   // the Warrior Shrine: the fighters by their numbers, all but number 5
        size(448, 80);
        put(0, 0, Head(rom, 0, {{14, 29}, {13.5f, 20}, {14, 11}, {17, 7}, {21, 4}, {27, 2.5f}, {34, 2.8f}, {40, 5}, {45, 9.5f}, {48.5f, 16}, {49, 22}, {47.5f, 27.5f}, {47.3f, 32}, {46, 37}, {43.5f, 40.5f}, {42.5f, 46}, {41.5f, 51}, {41, 56}, {42, 61}, {16, 61}, {18, 55}, {19, 50}, {18.8f, 43}, {17.5f, 40}, {15.5f, 37}, {14, 33}}));
        put(64, 0, Head(rom, 1, {{11, 29}, {12, 20}, {13.5f, 15}, {17, 9}, {21, 5.5f}, {27, 4}, {33, 4.8f}, {38, 8.5f}, {41, 13}, {43, 20}, {43.3f, 25}, {44.3f, 28}, {44, 32.5f}, {42, 37}, {40.5f, 40}, {39.5f, 46}, {38.8f, 52}, {39.5f, 58}, {35, 60}, {18, 60}, {17, 53}, {16.5f, 47}, {15, 41}, {13, 37}, {11.5f, 33}}));
        put(128, 0, Head(rom, 2, {{1.8f, 27.3f}, {10, 18.2f}, {20, 9.5f}, {28, 2.6f}, {31, 2.6f}, {37, 8}, {45, 15.8f}, {52, 24}, {57.2f, 31}, {56, 32.8f}, {51, 35}, {45, 36}, {42.5f, 40}, {41.5f, 46}, {41, 52}, {41, 60}, {17, 60}, {18, 54}, {19.5f, 50}, {17.5f, 43}, {16, 37}, {10, 34.6f}, {5, 32}, {2.2f, 29}}));
        put(192, 0, Head(rom, 3, {{7, 20}, {8.5f, 14.5f}, {12, 9}, {17, 5}, {22, 3}, {29, 2.8f}, {35, 5}, {41, 9}, {45, 14}, {46.8f, 19}, {46.3f, 25}, {45, 30}, {44.6f, 36}, {43.4f, 42}, {42.4f, 48}, {43, 53}, {44, 59}, {17, 59}, {18, 53}, {15, 49.5f}, {12.8f, 44}, {11, 38}, {9, 33}, {7.7f, 27}}));
        put(256, 0, Head(rom, 4, {{13, 29}, {15, 19}, {16, 12}, {18.5f, 7}, {22, 4.6f}, {29, 3.8f}, {37, 4}, {41, 6}, {43.6f, 10}, {44.4f, 17}, {44.6f, 25}, {46, 31}, {45, 38}, {45.3f, 45}, {47.5f, 48.5f}, {51.5f, 53.5f}, {53.5f, 59}, {54, 66}, {12, 66}, {12, 55}, {12.5f, 49}, {14.6f, 45}, {14.8f, 40}, {13, 35}}));
        put(384, 0, Head(rom, 6, {{10, 22}, {10.6f, 14}, {13.5f, 8}, {17.5f, 3.5f}, {23, 1}, {29, .6f}, {34.5f, 2.5f}, {38.5f, 7}, {42, 12}, {44.6f, 18.5f}, {46.7f, 26}, {48, 33}, {47.8f, 40}, {46, 46.6f}, {42.5f, 43}, {40, 41}, {38.6f, 47}, {37.6f, 52}, {38, 59}, {20, 59}, {20.5f, 52}, {17, 47}, {14.3f, 41.5f}, {12.6f, 36}, {11, 30}}));
    }
    return art;
}
}  // namespace mk5stageart
