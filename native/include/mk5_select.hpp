#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>
// MK1 Remastered's select screen, carved in stone (22/12/2026, the user's pick "Pedra talhada"): what the window needs to
// know of a frame of it, read from the arcade's RAM, its program and its graphics (a cache for the picture; not state, and
// nothing goes back). The window paints it as one more stage (mk5_stage_gpu.hpp, kArena); without a GPU the arcade's own shows.
namespace mk5select {
inline constexpr unsigned kArena = 9, kArena2 = 20 /* MK2's (mk2_select.hpp) */, kMost = 12, kCells = 8, kWidth = 59, kHeight = 74, kScale = 8, kMedal = 7;
inline constexpr bool Is(unsigned arena) { return arena == kArena || arena == kArena2; }
// A game's sheet (mk5_select_sheet.hpp): its portraits plain, then confirmed, a row each; three bands of letters under them.
// stone: the part the stone is carved after (new pixels: carved again); line: their pixels a row; rows: of the frame that a band keeps.
struct Layout { unsigned arena, cells, width, height, stone, sheet_width, sheet_height, letters, line, rows, band_top[2]; };
inline constexpr Layout kFirst{kArena, kCells, kWidth, kHeight, kMedal, 3776, 1712, 1184, 3776, 22, {8, 232}}, kSecond{kArena2, 12, 55, 70, 2 * kMost + 1, 5280, 1648, 1120, 3328, 19, {3, 254}};
inline constexpr const Layout& Of(unsigned arena) { return arena == kArena2 ? kSecond : kFirst; }
// The seven portraits by the fighter's number, then the medal: graphics bit, palette, the palette once confirmed, place in the 534-column frame.
struct Fact { uint32_t source, palette, picked; int x, y; };
inline constexpr Fact kFacts[kCells] = {{0x01fff088, 0xffea08e0, 0xffdb9140, 101, 46}, {0x020056dc, 0xffea0cf0, 0xffdb9550, 168, 46}, {0x020189d8, 0xffea1920, 0xffdba180, 168, 128}, {0x0200bd30, 0xffea1100, 0xffdb9960, 235, 128},
    {0x02012384, 0xffea1510, 0xffdb9d70, 302, 128}, {0x0201f02c, 0xffea1d30, 0xffdba590, 302, 46}, {0x02025680, 0xffea2140, 0xffdba9a0, 369, 46}, {0x02936b64, 0xffe95e50, 0, 235, 46}};
inline constexpr int kMedalSize[4] = {64, 61, -1, 5};                  // the medal's own width, height and place in its cell
inline constexpr uint32_t kStone = 0xffe95e50;                         // the screen's own palette
inline constexpr uint32_t kDigits[2] = {0xffe3d580, 0xffe3d5e0};       // the players' numbers in the font: width, height, two offsets, graphics bit
inline constexpr uint32_t kFighter[2] = {0x01051290, 0x01051570}, kState[2] = {0x01051200, 0x010514e0};   // RAM: under the cursor; 3 choosing, 4 confirmed
inline constexpr unsigned kChoosing = 4, kLeaving = 13;                // the game's modes: the screen, and its fade

enum Cell : uint8_t { kPlain, kPicked, kFlash };
struct Picture { unsigned width = 0, height = 0; std::vector<uint32_t> pixels; };   // 0xffRRGGBB
// A part of the sheet the shader reads (mk5_select_sheet.hpp); a new object whenever its pixels change.
struct Patch { unsigned x = 0, y = 0, width = 0, height = 0; std::vector<uint32_t> pixels; };
struct Art { std::array<Picture, 2 * kMost> cell; std::array<Picture, 2> digit; std::shared_ptr<const Patch> stone; };   // cell: as shown, then as confirmed (Layout::cells later); digit: nonzero where drawn; stone: MK2's medal, a part of its own
struct Screen {
    std::shared_ptr<const Art> art;                       // null: the frame does not show this screen
    const Layout* layout = &kFirst;
    std::array<int, 2> who{}, state{};                    // state: 0 out, 1 choosing, 2 confirmed
    std::array<uint8_t, kMost> cell{};
    std::array<uint32_t, 8> rows{};                       // a bit a row: shown (the screen comes in by strips)
    float light = 1;                                      // the fade as it leaves
    std::array<std::shared_ptr<const Patch>, 2 * kMost + 2> sheet{};   // the portraits, the letters (at 2 * Layout::cells), MK2's medal
    explicit operator bool() const { return art != nullptr; }
};
template <class Rom, class Gfx> Picture Decode(uint32_t source, unsigned width, unsigned height, uint32_t palette, Rom&& rom, Gfx&& gfx) {
    Picture p{width, height, std::vector<uint32_t>(size_t(width) * height)};
    for (size_t i = 0; i < p.pixels.size(); ++i) {
        const uint32_t bit = source + uint32_t(6 * i), pen = (unsigned(gfx(bit >> 3)) | unsigned(gfx((bit >> 3) + 1)) << 8) >> (bit & 7) & 63;
        const unsigned c = palette ? rom(palette + 16 + 16 * pen) : 0; const auto wide = [](unsigned v) { return v << 3 | v >> 2; };
        p.pixels[i] = palette ? 0xff000000u | wide(c >> 10 & 31) << 16 | wide(c >> 5 & 31) << 8 | wide(c & 31) : pen;
    }
    return p;
}
template <class Rom, class Gfx> std::shared_ptr<const Art> Load(Rom&& rom, Gfx&& gfx) {
    auto art = std::make_shared<Art>();
    for (unsigned i = 0; i < kMedal; ++i) for (unsigned k = 0; k < 2; ++k) art->cell[i + k * kCells] = Decode(kFacts[i].source, kWidth, kHeight, k ? kFacts[i].picked : kFacts[i].palette, rom, gfx);
    const Picture medal = Decode(kFacts[kMedal].source, unsigned(kMedalSize[0]), unsigned(kMedalSize[1]), kFacts[kMedal].palette, rom, gfx);
    auto& cell = art->cell[kMedal]; cell = {kWidth, kHeight, std::vector<uint32_t>(size_t(kWidth) * kHeight, medal.pixels[0])};
    for (int y = 0; y < kMedalSize[1]; ++y) for (int x = 0; x < int(kWidth); ++x) cell.pixels[size_t(y + kMedalSize[3]) * kWidth + size_t(x)] = medal.pixels[size_t(y) * medal.width + size_t(x - kMedalSize[2])];
    for (unsigned d = 0; d < 2; ++d) { const uint32_t at = kDigits[d]; art->digit[d] = Decode(uint32_t(rom(at + 64) | rom(at + 80) << 16) - 0x02000000u, std::min<unsigned>(rom(at), 32), std::min<unsigned>(rom(at + 16), 32), 0, rom, gfx); }
    return art;
}
// Follows the screen from frame to frame. Mode 4 starts with the screen before it; its own palette comes into use as this one is drawn. (Not its
// clock: that is in the memory of a process of the game's, elsewhere after every fight: a continue's screen was missed by it.)
struct Follow {
    std::shared_ptr<const Art> art; Screen now; bool open = false;
    // ram(address): a word; pointer(slot): its palette, 0 when free; pen(index): the colour RAM's word.
    template <class Ram, class Pointer, class Rom, class Pen, class Gfx> void Read(unsigned mode, Ram&& ram, Pointer&& pointer, Rom&& rom, Pen&& pen, Gfx&& gfx) {
        unsigned stone = 128;
        if (mode == kChoosing || (mode == kLeaving && open)) for (stone = 0; stone < 128 && pointer(stone) != kStone;) ++stone;
        open = mode == kChoosing ? open || stone < 128 : mode == kLeaving && open;
        if (!open) { now = {}; return; }
        if (!art) art = Load(rom, gfx);
        now.art = art; if (mode == kChoosing) now.light = 1;   // the palette is given back before the fade's last frames: they keep its light
        if (mode == kChoosing) for (unsigned p = 0; p < 2; ++p) {
            const unsigned who = ram(kFighter[p]), state = ram(kState[p]);
            now.who[p] = who < 7 ? int(who) : 0; now.state[p] = who < 7 ? state == 3 ? 1 : state == 4 ? 2 : 0 : 0;
        }
        else if (stone < 128) {
            const auto sum = [](unsigned c) { return (c >> 10 & 31) + (c >> 5 & 31) + (c & 31); };
            unsigned was = 0, is = 0; const unsigned count = std::min<unsigned>(rom(kStone), 64);
            for (unsigned k = 0; k < count; ++k) { was += sum(rom(kStone + 16 + 16 * k)); is += sum(pen(stone * 256 + k)); }
            if (was) now.light = std::min(1.f, float(is) / float(was));
        }
    }
};
// What only the finished picture says: which rows are in, and how each portrait is drawn (its own colours, the confirmed
// ones, or the flash between them). Asked of the pixels; a row or a portrait that is not in keeps what it had.
inline void See(Screen& s, const uint32_t* shown, unsigned width, unsigned height, bool leaving) {
    const int off = (534 - int(width)) / 2;
    s.rows.fill(leaving ? ~0u : 0u);
    if (leaving) return;
    for (unsigned y = 0; y < std::min(height, 256u); ++y) {
        unsigned lit = 0; for (int x = 97; x < 437; ++x) lit += (shown[size_t(y) * width + size_t(x - off)] & 0xffffff) != 0;
        if (lit > 60) s.rows[y / 32] |= 1u << (y % 32);
    }
    for (unsigned i = 0; i < 7; ++i) {
        unsigned n = 0; std::array<unsigned, 3> hit{};
        for (unsigned y = 0; y < kHeight; ++y) for (unsigned x = 0; x < kWidth; ++x) {
            const uint32_t c = shown[size_t(kFacts[i].y + int(y)) * width + size_t(kFacts[i].x - off + int(x))] & 0xffffff; if (!c) continue;
            const size_t at = size_t(y) * kWidth + x; ++n;
            hit[kPlain] += c == (s.art->cell[i].pixels[at] & 0xffffff); hit[kPicked] += c == (s.art->cell[i + kCells].pixels[at] & 0xffffff);
            hit[kFlash] += (c & 255) > 200 && (c & 255) == (c >> 8 & 255) && (c & 255) == (c >> 16);
        }
        const auto best = std::max_element(hit.begin(), hit.end()); if (n > 400 && *best * 2 > n) s.cell[i] = uint8_t(best - hit.begin());
    }
}
}  // namespace mk5select
