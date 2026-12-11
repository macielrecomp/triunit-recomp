#pragma once
#include "mk5_look23.hpp"
namespace mk5look23 {

// The HUD "A refinado" (approved by the user on sheets, 10/12/2026; docs: the plan of 2026-12-10): a fight's HUD pixel is
// known by its pen, as the looks' (its slot's ROM palette and colour index: address-only facts of each revision, recovered
// locally by the pen probes; no colour of the ROM is kept here), only in a fight and only on the HUD's page lines (page
// line mod 256 below the band; the win medals below it stay as they are). Remastered presentation only. The kind rides
// bits 1..3 of the emissive mask's byte and the slot's fade (0..15) bits 4..7 (bit 0 stays the emissive's).
enum HudKind : uint8_t { kHudNone, kHudKept, kHudFrame, kHudLife, kHudLost, kHudRun, kHudFace, kHudTimer };   // kept: the game's own outline and shadow
struct HudRule { uint32_t palette; HudKind kind; uint64_t indices; };   // a palette's rules adjacent
inline constexpr unsigned kHudBand1 = 45, kHudBand2 = 47, kHudBand3 = 42;
inline constexpr HudRule kHud1[] = {
    {0xffe9fc70, kHudKept, Bits({1, 39})}, {0xffe9fc70, kHudFace, Bits({2})}, {0xffe9fc70, kHudFrame, Span(3, 8)},
    {0xffe9fc70, kHudLost, Span(9, 17)}, {0xffe9fc70, kHudTimer, Span(40, 50)},
    {0xffe9f870, kHudLife, Bits({16})}, {0xffe9f870, kHudFace, Bits({12})}, {0xffe9f870, kHudKept, Bits({1, 14, 15})},
};
inline constexpr HudRule kHud2[] = {
    {0xffaf3130, kHudFace, Bits({1}) | Span(3, 11)}, {0xffaf3130, kHudKept, Bits({2, 49})},
    {0xffaf3130, kHudFrame, Span(12, 29) | Span(39, 41)}, {0xffaf3130, kHudLost, Span(30, 38)},
    {0xffaf3130, kHudTimer, Span(42, 48) | Span(50, 53)},
    {kClear2, kHudLife, Bits({8})},
};
inline constexpr HudRule kHud3[] = {
    {0xffcd4980, kHudKept, Bits({1, 24})}, {0xffcd4980, kHudFace, Span(2, 13) | Bits({38, 39})},
    {0xffcd4980, kHudFrame, Span(14, 22)}, {0xffcd4980, kHudLost, Bits({23})}, {0xffcd4980, kHudTimer, Span(25, 37)},
    {kClear3, kHudLife, Bits({11})}, {kClear3, kHudRun, Bits({7})},
};
// The game whose HUD the window styles (1..3; 0: none yet): a process runs one game, its scanout sets it.
inline std::atomic<uint8_t> hud_game{0};
// One frame's HUD pens (a cache, not state): a pen's mask byte, kind << 1 | its slot's fade << 4 (0: not the HUD).
struct HudFrame {
    const HudRule* rules = nullptr; size_t count = 0; unsigned band = 0;
    std::array<uint8_t, 128> rule{}, fade{};   // a slot's first rule + 1 (0: none); its fade, 0..15
    explicit operator bool() const { return band != 0; }
    bool Line(unsigned page_line) const { return (page_line & 255) < band; }
    uint8_t Of(uint16_t pen) const {
        const unsigned s = pen >> 8 & 0x7f, i = pen & 0xff, first = rule[s];
        if ((pen & 0x8000) || !first || i >= 64) return 0;
        for (size_t r = first - 1; r < count && rules[r].palette == rules[first - 1].palette; ++r)
            if (rules[r].indices >> i & 1) return uint8_t(rules[r].kind << 1 | fade[s] << 4);
        return 0;
    }
};
// A fight frame's HUD (Read's contract: pointer(slot), the ROM palette a used slot holds; rom(bit); ram(pen)). The fade:
// the slot's colours against its ROM palette's, as Read's, over the HUD's indices only (the game moves a shared slot's
// others: a sky, a cycle).
template <size_t R, class Pointer, class Rom, class Ram>
HudFrame ReadHud(const HudRule (&rules)[R], unsigned band, uint8_t game, Pointer&& pointer, Rom&& rom, Ram&& ram) {
    HudFrame h; h.rules = rules; h.count = R;
    for (unsigned s = 0; s < h.rule.size(); ++s) if (const uint32_t p = pointer(s))
        for (size_t r = 0; r < R; ++r) if (rules[r].palette == p) {
            const unsigned n = std::min(unsigned(rom(p)), 64u); unsigned was = 0, now = 0; uint64_t used = 0;
            for (size_t q = r; q < R && rules[q].palette == p; ++q) used |= rules[q].indices;
            for (unsigned k = 0; k < n; ++k) if (used >> k & 1) { was += Sum(rom(p + 16 + 16 * k)); now += Sum(ram(s * 256 + k)); }
            h.rule[s] = uint8_t(r + 1); h.fade[s] = uint8_t(was ? std::min(15u, (now * 15 + was / 2) / was) : 15u); h.band = band;
            break;
        }
    if (h) hud_game.store(game, std::memory_order_relaxed);
    return h;
}
}
