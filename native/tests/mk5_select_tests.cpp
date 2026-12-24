// MK1 and MK2 Remastered's select screens (mk5_select.hpp, mk2_select.hpp, mk5_select_sheet.hpp): following each, seeing its frame, the sheet and the lift. Made-up pixels, no ROM, no GPU.
#include "mk5_select_sheet.hpp"
#include "../mk2/mk2_select.hpp"
#include <iostream>
#include <map>
#include <stdexcept>

namespace {
using namespace mk5select;
void verify(bool value, const char* why) { if (!value) throw std::runtime_error(why); }
unsigned rom(uint32_t at) {
    for (const uint32_t d : kDigits) { if (at == d) return 8; if (at == d + 16) return 12; if (at == d + 64 || at == d + 80) return at == d + 80 ? 0x200 : 0; }
    if (at == kStone) return 64;
    return (at * 2654435761u >> 17 & 0x7fff) | 0x0421;   // no black: See skips it
}
uint8_t gfx(size_t at) { return uint8_t(at * 2654435761u >> 13 | 1); }
// The arcade's frame: every row lit, each portrait as asked.
std::vector<uint32_t> frame(const Art& art, unsigned width, const std::array<uint8_t, kMost>& cell) {
    std::vector<uint32_t> f(size_t(width) * 254, 0xff101010); const int off = (534 - int(width)) / 2;
    for (unsigned i = 0; i < 7; ++i) for (unsigned y = 0; y < kHeight; ++y) for (unsigned x = 0; x < kWidth; ++x)
        f[size_t(kFacts[i].y + int(y)) * width + size_t(kFacts[i].x - off + int(x))] = cell[i] == kFlash ? 0xfff8f8f8 : art.cell[i + cell[i] * kCells].pixels[size_t(y) * kWidth + x];
    return f;
}
// MK2's: twelve portraits, its modes outliving it, its medal a part of its own.
void second() {
    std::vector<uint8_t> graphics(0xc00000); for (size_t i = 0; i < graphics.size(); ++i) graphics[i] = gfx(i);
    const auto word = [](uint32_t at) { return uint16_t(at * 2654435761u >> 15); };
    std::map<uint32_t, unsigned> ram; const auto held = [&](uint32_t at) { const auto i = ram.find(at); return i == ram.end() ? 0u : i->second; };
    mk2select::Follow follow; const auto read = [&](unsigned mode) { follow.Read(mode, held, word, &graphics); };
    follow.Read(mk2select::kChoosing2, held, word, nullptr); verify(!follow.now, "MK2: no graphics, no screen");
    for (const unsigned mode : {2u, 3u, mk2select::kAfter}) { read(mode); verify(!follow.now, "MK2: another mode is not this screen"); }
    ram[mk2select::kFighter2[0]] = 9; ram[mk2select::kState2[0]] = 3; ram[mk2select::kFighter2[1]] = 0xffff; ram[mk2select::kState2[1]] = 3;
    read(mk2select::kChoosing2); verify(follow.now && follow.now.layout == &kSecond && follow.now.who[0] == 3 && follow.now.state == std::array<int, 2>{1, 0}, "MK2: P1 on the fourth, P2 out");
    ram[mk2select::kFighter2[1]] = 7; ram[mk2select::kState2[1]] = 4; read(mk2select::kChoosing2); verify(follow.now.who[1] == 11 && follow.now.state[1] == 2, "MK2: P2 confirmed the last");
    ram[mk2select::kState2[0]] = 0; read(mk2select::kLeaving2); verify(follow.now.state == std::array<int, 2>{1, 2}, "MK2: leaving, the cursors stay");
    const auto art = follow.now.art; for (unsigned i = 0; i < 24; ++i) verify(art->cell[i].width == 55 && art->cell[i].height == 70 && art->cell[i].pixels.size() == 55 * 70, "MK2: a portrait's size");
    verify(art->cell[3].pixels != art->cell[15].pixels && art->digit[0].width == 8 && art->digit[1].width == 10, "MK2: the confirmed colours, the numbers");
    const auto frame = [&](unsigned width, const std::array<uint8_t, kMost>& cell, unsigned shown) {
        std::vector<uint32_t> f(size_t(width) * 254, 0xff000000); const int off = (534 - int(width)) / 2;
        for (unsigned i = 0; i < shown; ++i) for (unsigned y = 0; y < 70; ++y) for (unsigned x = 0; x < 55; ++x)
            f[size_t(24 + 75 * (i / 4) + y) * width + size_t(150 + 60 * int(i % 4) - off + int(x))] = cell[i] == kFlash ? 0xfff8f8f8 : art->cell[i + 12 * cell[i]].pixels[size_t(y) * 55 + x];
        return f;
    };
    for (const unsigned width : {534u, 400u}) {
        mk2select::Follow f = follow; f.open = false; std::array<uint8_t, kMost> as{}; as[2] = kPicked; as[5] = kFlash;
        verify(!f.See(frame(width, as, 0).data(), width, 254), "MK2: the modes are not enough: the frame shows it");
        verify(f.See(frame(width, as, 12).data(), width, 254) && f.open && f.now.light == 1 && f.now.cell == as, "MK2: each portrait as the frame draws it");
        verify(f.See(frame(width, as, 3).data(), width, 254) && !f.open && f.now.light == 0, "MK2: the first frame without it is black");
        verify(!f.See(frame(width, as, 3).data(), width, 254), "MK2: then the next screen");
        verify(!f.See(frame(width, as, 12).data(), width, 200), "MK2: another picture's size");
    }
    follow.open = true; read(mk2select::kAfter); verify(bool(follow.now), "MK2: the ladder's first frame still shows it"); follow.open = false; read(mk2select::kAfter); verify(!follow.now, "MK2: gone in the ladder");
    Screen s; s.art = art; s.layout = &kSecond; s.light = 1; s.rows.fill(~0u); Maker maker; std::vector<uint8_t> mask(size_t(534) * 254, 0);
    uint8_t letter = 0; for (unsigned v = 1; v < 256 && !letter; ++v) if (mk5look23::ScreenLetter(uint8_t(v))) letter = uint8_t(v);
    mask[size_t(kSecond.band_top[0] + 5) * 534 + kBandLeft + 100] = mask[size_t(kSecond.band_top[0] + kSecond.rows) * 534 + kBandLeft + 100] = letter;   // the second: a cursor's frame, in the letters' palette
    maker.Make(s, mask, 534, 254, [](const mk5presentation::FighterLayer& l) { verify(l.width == 55 && l.height == 70, "MK2: asked for whole"); return std::shared_ptr<const mk5presentation::LargeFighter>(); });
    for (unsigned i = 0; i < s.sheet.size(); ++i) { const auto& p = s.sheet[i]; verify(p && p->pixels.size() == size_t(p->width) * p->height && p->x + p->width <= kSecond.sheet_width && p->y + p->height <= kSecond.sheet_height, "MK2: every part, inside the sheet"); }
    verify(s.sheet[kSecond.stone] == art->stone && s.sheet[kSecond.stone]->x >= s.sheet[24]->width, "MK2: the medal beside the letters");
    const auto lit = [&](unsigned row) { const auto& p = *s.sheet[24]; return p.pixels[size_t(row * 8 + 4) * p.width + 100 * 8 + 4] == 0xffffffffu; }; verify(lit(5) && !lit(kSecond.rows), "MK2: the title's rows alone");
}
}  // namespace

int main() try {
    second();
    // Follow
    std::map<uint32_t, unsigned> ram; unsigned dim = 1, stone = 128;
    const auto word = [&](uint32_t at) { const auto i = ram.find(at); return i == ram.end() ? 0u : i->second; };
    const auto pointer = [&](unsigned slot) { return slot == stone ? kStone : 0u; };
    const auto pen = [&](unsigned at) { verify(at >= 5 * 256 && at < 5 * 256 + 64, "the stone's own pens"); const unsigned c = rom(kStone + 16 + 16 * (at - 5 * 256)); return dim ? c : 0u; };
    Follow follow; const auto read = [&](unsigned mode) { follow.Read(mode, word, pointer, rom, pen, gfx); };
    read(kLeaving); verify(!follow.now, "the fade of another screen is not this one");
    stone = 5; for (const unsigned mode : {7u, 11u, kLeaving}) { read(mode); verify(!follow.now, "its palette on another screen is not this one"); }
    stone = 128;
    read(kChoosing); verify(!follow.now, "mode 4 before its palette is in use still shows the screen before");
    stone = 5; ram[kFighter[0]] = 3; ram[kState[0]] = 3; ram[kFighter[1]] = 0xffff; ram[kState[1]] = 3;
    read(kChoosing); verify(follow.now && follow.now.who[0] == 3 && follow.now.state == std::array<int, 2>{1, 0}, "P1 choosing, P2 out");
    ram[kFighter[1]] = 6; ram[kState[1]] = 4;
    read(kChoosing); verify(follow.now && follow.now.who[1] == 6 && follow.now.state[1] == 2, "P2 confirmed");
    read(kLeaving); verify(follow.now && follow.now.light == 1 && follow.now.who[0] == 3, "the fade keeps the cursors");
    dim = 0; read(kLeaving); verify(follow.now.light == 0, "black at its end");
    stone = 128; dim = 1; read(kLeaving); verify(follow.now && follow.now.light == 0, "its palette given back, the fade's last frames stay dark");
    read(7); verify(!follow.now && !follow.open, "gone in the fight");
    // A continue, a challenger, a coin after game over: again, whatever the fight left in memory and in whichever slot (22/12/2026).
    read(kChoosing); verify(!follow.now, "again mode 4, still the screen before");
    stone = 5; ram[kFighter[0]] = 0xffff; ram[kState[0]] = 1; ram[kFighter[1]] = 5; ram[kState[1]] = 3;
    read(kChoosing); verify(follow.now && follow.now.light == 1 && follow.now.who[1] == 5 && follow.now.state == std::array<int, 2>{0, 1}, "the second choice, P2 alone");
    read(7); verify(!follow.now, "gone again");
    const auto art = follow.art; verify(art->digit[0].width == 8 && art->digit[1].height == 12, "the numbers' sizes");

    // See, in the wide frame and in the arcade's
    for (const unsigned width : {534u, 400u}) {
        Screen s; s.art = art; std::array<uint8_t, kMost> as{kPlain, kPicked, kFlash, kPlain, kPicked, kPlain, kFlash}; auto f = frame(*art, width, as);
        See(s, f.data(), width, 254, false); verify(s.cell == as, "each portrait as the frame draws it"); verify(s.rows[0] == ~0u && s.rows[7] == ~0u >> 2, "every row in");
        std::fill(f.begin() + ptrdiff_t(100 * width), f.end(), 0xff000000u); s.cell.fill(kPlain);
        See(s, f.data(), width, 254, false); verify(s.rows[3] == 0xfu && s.rows[4] == 0, "the strips still to come are dark"); verify(s.cell[2] == kPlain && s.cell[1] == kPicked, "a portrait not in keeps what it had");
        See(s, f.data(), width, 254, true); verify(s.rows[7] == ~0u, "leaving, every row stays");
    }

    // The sheet
    Screen s; s.art = art; s.rows.fill(~0u); Maker maker; std::vector<uint8_t> mask(size_t(534) * 254, 0); bool ready = false; unsigned asked = 0;
    const auto find = [&](const mk5presentation::FighterLayer& l) {
        ++asked; std::shared_ptr<mk5presentation::LargeFighter> p; verify(l.smooth && l.width == kWidth && l.height == kHeight, "asked for as a fighter's layer");
        if (ready && l.pixels == art->cell[4].pixels) { p = std::make_shared<mk5presentation::LargeFighter>(); p->width = (kWidth + 4) * 8; p->height = (kHeight + 4) * 8; p->pixels.assign(size_t(p->width) * p->height, 0x80402010u); }
        return std::shared_ptr<const mk5presentation::LargeFighter>(p);
    };
    maker.Make(s, mask, 534, 254, find); const auto first = s.sheet;
    for (unsigned i = 0; i < first.size(); ++i) {
        if (i == 2 * kCells - 1 || i > 2 * kCells) { verify(!first[i], "one medal, no part past the letters"); continue; }
        const auto& p = *first[i]; verify(p.pixels.size() == size_t(p.width) * p.height && p.x + p.width <= kFirst.sheet_width && p.y + p.height <= kFirst.sheet_height, "a part inside the sheet");
    }
    Picture flat{4, 4, std::vector<uint32_t>(16, 0xff336699)}; const auto wide = Larger(flat); verify(wide.size() == 32 * 32 && std::all_of(wide.begin(), wide.end(), [](uint32_t c) { return c == 0xff336699; }), "a flat picture stays flat");
    maker.Make(s, mask, 534, 254, find); verify(s.sheet == first, "nothing new, nothing uploaded");
    ready = true; maker.Make(s, mask, 534, 254, find); verify(s.sheet[4] != first[4] && s.sheet[3] == first[3], "the Hi-Res picture takes its portrait's place alone");
    verify(s.sheet[4]->pixels[0] == 0xff7f3f1fu, "whole: its coverage divided out");
    asked = 0; maker.Make(s, mask, 534, 254, find); verify(asked == 2 * kCells - 2, "a portrait with its picture is asked for no more");
    uint8_t letter = 0; for (unsigned v = 1; v < 256 && !letter; ++v) if (mk5look23::ScreenLetter(uint8_t(v))) letter = uint8_t(v);
    mask[size_t(kFirst.band_top[0] + 5) * 534 + kBandLeft + 100] = letter; const auto before = s.sheet; maker.Make(s, mask, 534, 254, find);
    const auto lit = [&] { const auto& p = *s.sheet[2 * kCells]; return p.pixels[size_t(5 * 8 + 4) * p.width + 100 * 8 + 4] == 0xffffffffu; };
    verify(s.sheet[2 * kCells] != before[2 * kCells] && lit(), "a letter of the title, at 8x");
    s.light = .5f; std::fill(mask.begin(), mask.end(), uint8_t(0)); maker.Make(s, mask, 534, 254, find); verify(lit(), "the fade keeps its letters");
    Screen narrow; narrow.art = art; narrow.rows.fill(~0u); std::vector<uint8_t> small(size_t(400) * 254, 0); small[size_t(kFirst.band_top[0] + 5) * 400 + 100] = letter;
    s = narrow; maker.Make(s, small, 400, 254, find); verify(lit(), "4:3: the same column of the sheet");

    // Lift
    mk5presentation::FighterFrame fighters; fighters.layers.resize(1); fighters.layers[0].y = 100; fighters.opaque_order.assign(size_t(10) * 20, 0); fighters.opaque_order[10 * kLift + 3] = 7;
    Lift(fighters, 10); verify(fighters.layers[0].y == 96 && fighters.opaque_order.size() == 200 && fighters.opaque_order[3] == 7 && fighters.opaque_order[199] == 0, "the fighters and their order, four rows up");
    std::cout << "select screen: ok\n"; return 0;
} catch (const std::exception& e) { std::cerr << "select screen: " << e.what() << '\n'; return 1; }
