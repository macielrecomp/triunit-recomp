#pragma once
#include "../include/mk5_draw_record.hpp"
#include "../include/mk5_select.hpp"
#include <cmath>
// MK2 Remastered's select screen (24/12/2026, after the user's reference picture): the facts mk5_select.hpp's sheet is made
// from, read from the game's own RAM, program and graphics (a cache for the picture; not state, and nothing goes back).
namespace mk2select {
using namespace mk5select;
inline constexpr unsigned kChoosing2 = 4, kLeaving2 = 13, kAfter = 7;   // the game's modes: the screen, its last frames, and the ladder's (its first frame still shows this one)
inline constexpr uint32_t kFighter2[2] = {0x01060280, 0x01060e50}, kState2[2] = {0x010601f0, 0x01060dc0};   // RAM: under the cursor; 3 choosing, 4 confirmed
// The grid, four across from its upper left: the graphics bit and the palette of each portrait (7 bits a pixel, not packed),
// and its fighter's number; the palettes once confirmed stand in a table by that number.
struct Portrait { uint32_t source, palette; uint8_t fighter; };
inline constexpr Portrait kGrid[12] = {{0x04031a38, 0xffaec580, 1}, {0x0402b0f2, 0xffaebd80, 0}, {0x0403837e, 0xffaecd70, 2}, {0x0403ecc4, 0xffaed580, 9},
    {0x040247ac, 0xffaeb570, 8}, {0x04017520, 0xffaea570, 6}, {0x0400a294, 0xffae9570, 4}, {0x04010bda, 0xffae9d60, 11},
    {0x0400394e, 0xffae8d60, 5}, {0x0404bf50, 0xffaee590, 3}, {0x0404560a, 0xffaedd90, 10}, {0x0401de66, 0xffaead80, 7}};
inline constexpr uint32_t kConfirmed = 0xff898560;
inline constexpr int kLeft = 150, kTop = 24, kAcross = 60, kDown = 75;   // in the 534-column frame
struct Digit { uint32_t source; unsigned width; };
inline constexpr Digit kDigit[2] = {{0x0400119f, 8}, {0x0400121f, 10}};   // sixteen rows, a bit a pixel
// The emblem the attract shows whole, in six pieces (the select's own is lines over marble): its dark parts are the relief.
struct Piece { uint32_t palette, source; int x, y; unsigned width, height; uint16_t command; };
inline constexpr Piece kEmblem[6] = {{0xffac53e0, 0x05ad6252, 29, 0, 220, 47, 0xea82}, {0xffac5720, 0x05abf73b, 2, 47, 136, 55, 0xd182}, {0xffac5930, 0x05ae1722, 135, 47, 140, 55, 0xd482},
    {0xffac5b30, 0x05ab1958, 0, 102, 144, 81, 0xd082}, {0xffac5d40, 0x05aea3c2, 143, 102, 132, 81, 0xd082}, {0xffac5f50, 0x05ac7d82, 19, 183, 236, 56, 0xef82}};
inline constexpr unsigned kEmblemW = 276, kEmblemH = 240, kMedalX = 3328;   // drawn at twice that, right of the letters

inline void Blur(std::vector<float>& a, unsigned w, unsigned h, float sigma) {
    const int r = int(std::ceil(sigma * 3)); std::vector<float> k(size_t(r) + 1), o(a.size()); float sum = 0;
    for (int i = 0; i <= r; ++i) { k[size_t(i)] = std::exp(-float(i * i) / (2 * sigma * sigma)); sum += i ? 2 * k[size_t(i)] : k[0]; }
    for (int pass = 0; pass < 2; ++pass) {
        const int step = pass ? int(w) : 1, n = int(pass ? h : w);
        for (int y = 0; y < int(h); ++y) for (int x = 0; x < int(w); ++x) {
            const int at = pass ? y : x, base = y * int(w) + x; float v = k[0] * a[size_t(base)];
            for (int i = 1; i <= r; ++i) v += k[size_t(i)] * (a[size_t(base - std::min(i, at) * step)] + a[size_t(base + std::min(i, n - 1 - at) * step)]);
            o[size_t(base)] = v / sum;
        }
        a.swap(o);
    }
}
// Red: where the emblem stands; green: how thick it is there (0 at its edge, 1 from fifteen pixels in).
inline std::shared_ptr<const Patch> Medal(const std::vector<float>& solid) {
    const unsigned w = 2 * kEmblemW, h = 2 * kEmblemH; std::vector<float> cover(size_t(w) * h), far(cover.size(), 0.f);
    for (unsigned y = 0; y < h; ++y) for (unsigned x = 0; x < w; ++x) cover[size_t(y) * w + x] = solid[size_t(y / 2) * kEmblemW + x / 2];
    const auto at = [&](unsigned x, unsigned y) -> float& { return far[size_t(y) * w + x]; };   // the way to the edge, two passes over the grid
    for (unsigned y = 1; y + 1 < h; ++y) for (unsigned x = 1; x + 1 < w; ++x) if (cover[size_t(y) * w + x] > .5f) at(x, y) = std::min({at(x - 1, y) + 1, at(x, y - 1) + 1, at(x - 1, y - 1) + 1.41f, at(x + 1, y - 1) + 1.41f});
    for (unsigned y = h - 1; y-- > 1;) for (unsigned x = w - 1; x-- > 1;) at(x, y) = std::min({at(x, y), at(x + 1, y) + 1, at(x, y + 1) + 1, at(x + 1, y + 1) + 1.41f, at(x - 1, y + 1) + 1.41f});
    for (auto& v : far) v = std::sqrt(std::min(v / 30, 1.f));
    Blur(cover, w, h, 1.5f); Blur(far, w, h, 1.6f);
    auto p = std::make_shared<Patch>(Patch{kMedalX, kSecond.letters, w, h, std::vector<uint32_t>(cover.size())});
    for (size_t i = 0; i < cover.size(); ++i) p->pixels[i] = 0xff000000u | uint32_t(std::clamp((cover[i] - .5f) * 2.2f + .5f, 0.f, 1.f) * 255) << 16 | uint32_t(std::clamp(far[i], 0.f, 1.f) * 255) << 8;
    return p;
}
// word(bit): a word of the program.
template <class Word> std::shared_ptr<const Art> Load(Word&& word, const std::vector<uint8_t>& graphics) {
    const auto rgb = [&](uint32_t palette, unsigned pen) { const unsigned c = word(palette + 16 + 16 * pen); const auto wide = [](unsigned v) { return v << 3 | v >> 2; }; return 0xff000000u | wide(c >> 10 & 31) << 16 | wide(c >> 5 & 31) << 8 | wide(c & 31); };
    const auto pens = [&](uint32_t source, unsigned w, unsigned h, uint16_t command) { return mk5draw::Decode({source, 0, uint16_t(w), uint16_t(h), command}, graphics).pixels; };
    auto art = std::make_shared<Art>();
    for (unsigned i = 0; i < 12; ++i) {
        const auto p = pens(kGrid[i].source, kSecond.width, kSecond.height, 0xf002); const uint32_t row = kConfirmed + 32 * kGrid[i].fighter;
        for (unsigned k = 0; k < 2; ++k) {
            const uint32_t palette = k ? uint32_t(word(row)) | uint32_t(word(row + 16)) << 16 : kGrid[i].palette;
            Picture& to = art->cell[i + 12 * k]; to = {kSecond.width, kSecond.height, std::vector<uint32_t>(p.size())};
            for (size_t n = 0; n < p.size(); ++n) to.pixels[n] = rgb(palette, p[n]);
        }
    }
    for (unsigned d = 0; d < 2; ++d) { const auto p = pens(kDigit[d].source, kDigit[d].width, 16, 0x9008); art->digit[d] = {kDigit[d].width, 16, {p.begin(), p.end()}}; }
    std::vector<float> solid(size_t(kEmblemW) * kEmblemH, 0.f);
    for (const Piece& e : kEmblem) {
        const auto p = pens(e.source, e.width, e.height, e.command);
        for (unsigned y = 0; y < e.height; ++y) for (unsigned x = 0; x < e.width; ++x) {
            const uint16_t pen = p[size_t(y) * e.width + x]; if (!pen || pen == mk5draw::kAbsent) continue;
            const uint32_t c = rgb(e.palette, pen); if (int(c >> 16 & 255) - int(c & 255) <= 70) solid[size_t(e.y + int(y)) * kEmblemW + size_t(e.x + int(x))] = 1;   // the sun behind it is yellow to red
        }
    }
    art->stone = Medal(solid); return art;
}
struct Follow {
    std::shared_ptr<const Art> art; Screen now; bool open = false;   // open: the last frame showed it
    template <class Ram, class Word> void Read(unsigned mode, Ram&& ram, Word&& word, const std::vector<uint8_t>* graphics) {
        if (!graphics || !(mode == kChoosing2 || mode == kLeaving2 || (open && mode == kAfter))) { now = {}; open = false; return; }
        if (!art) art = Load(word, *graphics);
        now.art = art; now.layout = &kSecond;
        if (mode != kChoosing2) return;   // leaving, the cursors stay as they were
        for (unsigned p = 0; p < 2; ++p) {
            const unsigned who = ram(kFighter2[p]), state = ram(kState2[p]); now.state[p] = 0;
            for (unsigned i = 0; i < 12; ++i) if (kGrid[i].fighter == who) { now.who[p] = int(i); now.state[p] = state == 3 ? 1 : state == 4 ? 2 : 0; }
        }
    }
    // Whether the finished frame shows it, asked of its pixels: the modes outlive it on both sides, and so do its palettes. The
    // first frame without it is black: the game clears the page as it shows, in the next screen's colours.
    bool See(const uint32_t* shown, unsigned width, unsigned height) {
        if (!now || height < 254 || width < 400) return open = false;
        const int off = (534 - int(width)) / 2; unsigned seen = 0;
        for (unsigned i = 0; i < 12; ++i) {
            std::array<unsigned, 3> hit{}; unsigned n = 0;
            for (unsigned y = 0; y < kSecond.height; y += 2) for (unsigned x = y / 2 % 2; x < kSecond.width; x += 2) {
                const uint32_t c = shown[size_t(kTop + kDown * int(i / 4) + int(y)) * width + size_t(kLeft + kAcross * int(i % 4) - off + int(x))] & 0xffffff; const size_t at = size_t(y) * kSecond.width + x; ++n;
                hit[kPlain] += c == (now.art->cell[i].pixels[at] & 0xffffff); hit[kPicked] += c == (now.art->cell[i + 12].pixels[at] & 0xffffff);
                hit[kFlash] += (c & 255) > 200 && (c & 255) == (c >> 8 & 255) && (c & 255) == (c >> 16);
            }
            const auto best = std::max_element(hit.begin(), hit.end()); if (*best * 2 > n) { ++seen; now.cell[i] = uint8_t(best - hit.begin()); }
        }
        const bool was = open; open = seen >= 9; now.rows.fill(~0u); now.light = open ? 1.f : 0.f;
        return open || was;
    }
};
}  // namespace mk2select
