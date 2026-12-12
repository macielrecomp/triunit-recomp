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
// MK1's screens off a fight whose text takes the "A refinado" (the user's choice of 11/12/2026, "Estáticas com A"; plan
// 2026-12-11-mk1-fontes): known by the mode and a palette a slot holds (address-only facts, measured on the legal tapes:
// 0xffe95e50 the ranking, bios, comic ad and select; 0xffe95fb0 the credits and the VS; Battle Plan shares the VS's mode 7
// and holds 0xffe95e50 only), on page lines low.. only. The text by its pens, the game's 3D shadow kept (drawn dark).
// A screen's text and its kept shadow or contour are rules' kinds only: in the mask the text is kind 0 with its fade (2..15)
// in bits 4..7, its kept pixel 0x10 (ScreenMark); a fade under 2 leaves the game's pixel. The HUD's placing never sees
// them, so a fight's notice (MK2/MK3) shares a frame with the HUD.
inline constexpr HudKind kScreenText = HudKind(8), kScreenKept = HudKind(9);
inline constexpr uint8_t ScreenMark(unsigned kind, unsigned fade) { return fade < 2 ? 0 : kind == kScreenText ? uint8_t(fade << 4) : 0x10; }
inline constexpr bool ScreenLetter(uint8_t b) { return !(b & 0x0f) && b > 0x10; }
inline constexpr bool ScreenMarked(uint8_t b) { return !(b & 0x0f) && b; }   // text or kept
inline constexpr uint64_t kScreenPens = Span(1, 62) & ~Bits({15, 16});   // not 0 (black), 16 (the life green), 63 (sky)
// The fade is read on the yellow (12) alone: the game rewrites other text pens (1: the credits' green, Player Two's white,
// the INSERT COIN's alternating colour), which would dim the text every other frame.
inline constexpr uint64_t kScreenFade = Bits({12});
inline constexpr HudRule kScreenAll1[] = {{0xffe9f870, kScreenKept, Bits({15})}, {0xffe9f870, kScreenText, kScreenPens}};
inline constexpr HudRule kScreenSelect1[] = {{0xffe9f870, kScreenKept, Bits({15})}, {0xffe9f870, kScreenText, kScreenPens & ~Bits({1, 2})}};   // the cursors and their player's digit
inline constexpr HudRule kScreenEntered1[] = {{0xffe9f870, kScreenKept, Bits({15})}, {0xffe9f870, kScreenText, Bits({1})}};   // not the box's fill (13) and border (12)
struct ScreenKey { uint32_t modes; uint32_t palette; const HudRule* rules; size_t count; unsigned low; };   // palette 0: the mode alone
inline constexpr ScreenKey kScreens1[] = {
    {1 << 1 | 1 << 11, 0xffe95e50, kScreenAll1, std::size(kScreenAll1), 0}, {1 << 1 | 1 << 7 | 1 << 11, 0xffe95fb0, kScreenAll1, std::size(kScreenAll1), 0},
    {1 << 4, 0xffe95e50, kScreenSelect1, std::size(kScreenSelect1), 0}, {1 << 14, 0, kScreenEntered1, std::size(kScreenEntered1), kHudBand1},   // Player Two, over the fight's HUD
};
// MK2's (plan 2026-12-11-mk23-fontes, "Todas com A"; 11/12 probe of the attract and campaign replays): the font is slot
// 0's fixed palette (kClear2, always loaded; the HUD's life bar is its 8, an arena's dark its 15), the opening card its own;
// the game's 3D shadow (15) kept. Of a fight's modes only 7's ROUND N (12), below the HUD's band; the others' text is not
// chosen (X WINS blinks between 1 and a palette of its own; mode 3's continue). Select (modes 4, 13): the title (12) alone,
// the cursors (1, recoloured by the game) stay. The attract's demo fights run in its screens' mode 1: their HUD has no 12 nor 8.
inline constexpr uint64_t kScreenFade2 = Bits({12, 14});   // the game rewrites 1 (the credits' INSERT COIN)
inline constexpr HudRule kScreenAll2[] = {{kClear2, kScreenKept, Bits({15})}, {kClear2, kScreenText, Span(1, 62) & ~Bits({8, 15, 16})},
                                          {0xffaf3020, kScreenText, Span(1, 15)}};
inline constexpr HudRule kScreenTitle2[] = {{kClear2, kScreenKept, Bits({15})}, {kClear2, kScreenText, Bits({12})}};
inline constexpr ScreenKey kScreens2[] = {
    {1u << 1 | 1u << 11, kClear2, kScreenAll2, std::size(kScreenAll2), 0},   // the attract's screens, the ending's (modes seen only)
    {1u << 4 | 1u << 13, kClear2, kScreenTitle2, std::size(kScreenTitle2), 0},
    {1u << 7, kClear2, kScreenTitle2, std::size(kScreenTitle2), kHudBand2},
};
// MK3's (plan 2026-12-11-mk23-fontes, "Todas com A"): the font's palette, wherever its text shows (the attract's screens,
// select, ROUND, X WINS, continue, initials, game over); its 1 the font's own black contour, kept.
inline constexpr HudRule kScreen3[] = {{0xffcd4870, kScreenKept, Bits({1})}, {0xffcd4870, kScreenText, Span(2, 15)}};
// The screen a frame shows (mode; pointer(slot): the ROM palette a used slot holds, 0 past them), or null.
template <size_t N, class Pointer> const ScreenKey* Screen(const ScreenKey (&keys)[N], unsigned mode, Pointer&& pointer) {
    if (mode >= 32) return nullptr;
    for (const auto& k : keys) if (k.modes >> mode & 1) {
        if (!k.palette) return &k;
        for (unsigned s = 0; s < 128; ++s) if (pointer(s) == k.palette) return &k;
    }
    return nullptr;
}
// The game whose HUD the window styles (1..3; 0: none yet): a process runs one game, its scanout sets it.
inline std::atomic<uint8_t> hud_game{0};
// One frame's HUD pens (a cache, not state): a pen's mask byte, kind << 1 | its slot's fade << 4 (0: not the HUD).
struct HudFrame {
    const HudRule* rules = nullptr; size_t count = 0; unsigned band = 0, low = 0;   // page lines low..band-1
    std::array<uint8_t, 128> rule{}, fade{};   // a slot's first rule + 1 (0: none); its fade, 0..15
    explicit operator bool() const { return band != 0; }
    bool Line(unsigned page_line) const { return (page_line & 255) >= low && (page_line & 255) < band; }
    uint8_t Of(uint16_t pen) const {
        const unsigned s = pen >> 8 & 0x7f, i = pen & 0xff, first = rule[s];
        if ((pen & 0x8000) || !first || i >= 64) return 0;
        for (size_t r = first - 1; r < count && rules[r].palette == rules[first - 1].palette; ++r)
            if (rules[r].indices >> i & 1) return rules[r].kind > kHudTimer ? ScreenMark(rules[r].kind, fade[s]) : uint8_t(rules[r].kind << 1 | fade[s] << 4);
        return 0;
    }
};
// A fight frame's HUD (Read's contract: pointer(slot), the ROM palette a used slot holds; rom(bit); ram(pen)). The fade:
// the slot's colours against its ROM palette's, as Read's, over the HUD's indices only (the game moves a shared slot's
// others: a sky, a cycle).
template <class Pointer, class Rom, class Ram>
HudFrame ReadHud(const HudRule* rules, size_t R, unsigned band, uint8_t game, Pointer&& pointer, Rom&& rom, Ram&& ram, uint64_t reference = 0) {
    HudFrame h; h.rules = rules; h.count = R;
    for (unsigned s = 0; s < h.rule.size(); ++s) if (const uint32_t p = pointer(s))
        for (size_t r = 0; r < R; ++r) if (rules[r].palette == p) {
            const unsigned n = std::min(unsigned(rom(p)), 64u); unsigned was = 0, now = 0; uint64_t used = 0;
            for (size_t q = r; q < R && rules[q].palette == p; ++q) used |= rules[q].indices;
            if (reference) used = reference;   // the fade's own pens
            for (unsigned k = 0; k < n; ++k) if (used >> k & 1) { was += Sum(rom(p + 16 + 16 * k)); now += Sum(ram(s * 256 + k)); }
            h.rule[s] = uint8_t(r + 1); h.fade[s] = uint8_t(was ? std::min(15u, (now * 15 + was / 2) / was) : 15u); h.band = band;
            break;
        }
    if (h) hud_game.store(game, std::memory_order_relaxed);
    return h;
}
template <size_t R, class Pointer, class Rom, class Ram>
HudFrame ReadHud(const HudRule (&rules)[R], unsigned band, uint8_t game, Pointer&& pointer, Rom&& rom, Ram&& ram) {
    return ReadHud(rules, R, band, game, pointer, rom, ram);
}
}
