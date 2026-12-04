#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>
// The Dead Pool's vents (Remastered only): the light behind the two grates of the back wall. The arcade shows the page
// clear's pen through the holes of the grates' art; the Remastered scanout (mk2_scanout.hpp) shows there a ramp over the
// art's rows, dimmed as the game dims the grate's own palette. The arts are address-only facts of MK2 L3.1, recovered
// locally from the user's ROM; the ramps are this project's own art direction (approved by eye on 04/12/2026).
namespace mk2::vents {
struct Knot { uint8_t at, r, g, b; };   // at: hundredths of the ramp's rows
// A grate's art: its first graphics bit and size, the art row its ramp starts at (the rows above keep the first knot).
struct Art {
    uint32_t source; uint16_t width, height, first; std::array<Knot, 7> ramp;
    // The light on one art row at `fade` of 256, 0xffRRGGBB: the knots joined by lines, rounded to the nearest level.
    constexpr uint32_t Light(int row, unsigned fade) const {
        const int span = int(height) - 1 - int(first), n = std::clamp(row - int(first), 0, span);
        size_t k = 0; while (k + 2 < ramp.size() && n * 100 >= int(ramp[k + 1].at) * span) ++k;
        const Knot &a = ramp[k], &b = ramp[k + 1];
        const int den = (int(b.at) - int(a.at)) * span, part = n * 100 - int(a.at) * span;
        const auto mix = [&](int from, int to) { return uint32_t((2 * (from * den + (to - from) * part) + den) / (2 * den)) * fade >> 8; };
        return 0xff000000u | mix(a.r, b.r) << 16 | mix(a.g, b.g) << 8 | mix(a.b, b.b);
    }
};
inline constexpr Art kArts[] = {
    {0x57924f7, 68, 168, 48, {{{0, 112, 14, 0}, {12, 124, 17, 0}, {30, 170, 34, 0}, {42, 186, 48, 0}, {55, 184, 46, 0}, {68, 170, 34, 0}, {100, 166, 31, 0}}}},   // the tall grate
    {0x5741cfb, 48, 103, 0, {{{0, 78, 15, 7}, {22, 84, 16, 6}, {36, 140, 23, 0}, {50, 186, 48, 0}, {74, 184, 46, 0}, {86, 166, 32, 0}, {100, 124, 18, 0}}}},      // a half of the round one
};
// A grate's draw on a page: its art's whole box (mk5draw::ArtCorner; the column signed, in the target's own columns),
// the palette slot it draws with and the ROM palette that slot held then (0: none to compare, no fade).
struct Box {
    int16_t left = 0; uint16_t top = 0; uint8_t art = 0, slot = 0; bool flipped = false; uint32_t palette = 0;
    bool operator==(const Box& o) const { return left == o.left && top == o.top && art == o.art && slot == o.slot && flipped == o.flipped && palette == o.palette; }
    // The art row on a page line, -1 outside the box (the box may start above its page: the row difference is signed).
    int Row(unsigned line) const {
        const int d = ((int(line) - int(top) + 256) & 511) - 256, h = kArts[art].height;
        return d < 0 || d >= h ? -1 : flipped ? h - 1 - d : d;
    }
    template <class A> friend void Fields(A& a, Box& b) { a(b.left, b.top, b.art, b.slot, b.flipped, b.palette); }
};
// The boxes drawn on each page since its frame's build began (a draw staged twice counts once; kMost guards a page that
// is never built again).
inline constexpr size_t kMost = 16;
using Pages = std::array<std::vector<Box>, 2>;
inline int Find(uint32_t source, unsigned width, unsigned height) {
    for (size_t k = 0; k < std::size(kArts); ++k) if (kArts[k].source == source && kArts[k].width == width && kArts[k].height == height) return int(k);
    return -1;
}
}
