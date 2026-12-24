// MK2's Remastered stage looks (mk5_look23.hpp) in the scanout: a frame's arena from the palette slots' table, the looks on
// the presentation only (the arcade raster and the Original edition untouched), the moons over their anchors' boxes, a
// black sky following the key palette's fade, the look of a pixel only the wide layer shows. Invented colours, no ROM byte.
#include "../mk2/mk2_scanout.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace mk5look23;
int failures = 0;
void check(bool ok, const char* what) { if (!ok) { std::cerr << "FAIL: " << what << '\n'; ++failures; } }

struct Board {
    std::vector<uint8_t> rom = std::vector<uint8_t>(0x60400);
    std::vector<uint16_t> ram = std::vector<uint16_t>(0x60000);
    mk2::BootVideo video;
    mk2::BoardBootControls board;
    // A ROM palette at `pointer` (count, then its colours), held by `slot` with the palette RAM at full light.
    void Palette(unsigned slot, uint32_t pointer, std::initializer_list<uint16_t> colours) {
        const size_t at = (pointer - 0xff800000u) / 8; size_t k = 0;
        rom[at] = uint8_t(colours.size());
        for (const uint16_t c : colours) { rom[at + 2 + 2 * k] = uint8_t(c); rom[at + 3 + 2 * k] = uint8_t(c >> 8); video.palette_ram[slot * 256 + k++] = c; }
        const size_t i = (mk2::wide::kPaletteTable + slot * mk2::wide::kPaletteEntry - 0x01000000) / 16;
        ram[i] = uint16_t(pointer); ram[i + 1] = uint16_t(pointer >> 16);
    }
    void Mode(uint16_t mode) { ram[(mk2::wide::kMode - 0x01000000) / 16] = mode; }
    explicit Board(unsigned right = 52) {
        video.wide_rom = &rom; video.slot_ram = &ram; video.EnableBackdrop(); Mode(2);   // a fight
        board.io[1] = 50; board.io[2] = uint16_t(right); board.io[3] = 252;
        board.io[5] = 20; board.io[6] = 21; board.io[7] = 288; board.io[8] = 0xe410; board.io[27] = 255;
    }
    void Frame(mk2::Scanout& s, uint16_t display = 0x10) {   // one line: page line 1, the screen's first column at VRAM 510
        board.vcount = 20; board.display_address = display; s.Line(board, video);
        board.vcount = 21; s.Line(board, video);
    }
};
uint32_t Opaque(uint32_t c) { return c | 0xff000000u; }

// The moons: the picture from the user's ROM (here invented: every graphics byte 0xff, a palette of 64 whites) over the
// look of the pens the moon may cover, by the anchor's box; the anchor's art is told by its source, size and flip.
const std::vector<uint8_t> kGraphics(0xc00000, 0xff);
void Whites(Board& b, uint32_t pointer) {
    const size_t at = (pointer - 0xff800000u) / 8; b.rom[at] = 64;
    for (size_t k = 0; k < 64; ++k) { b.rom[at + 2 + 2 * k] = 0xff; b.rom[at + 3 + 2 * k] = 0x7f; }
}
std::array<uint16_t, 18> Anchor(int art, int column, int line) {   // a draw of the anchor art with its corner near (column, line)
    const auto& m = kMoonArts[art]; std::array<uint16_t, 18> r{};
    r[2] = uint16_t(m.source); r[3] = uint16_t(m.source >> 16); r[6] = m.width; r[7] = m.height;
    r[4] = uint16_t(column); r[5] = uint16_t(line & 0x1ff); return r;
}
// The colour the scanout must show: the base under the picture at the pixel's place in the anchor (the sky first where Pit
// II's old moon was).
uint32_t Expected(Board& b, int art, const MoonBox& box, int column, unsigned line, uint16_t pen, uint32_t base, float fade) {
    const auto& m = kMoonArts[art];
    const auto word = [&](uint32_t bit) { const size_t at = (bit - 0xff800000u) / 8; return uint16_t(b.rom[at] | b.rom[at + 1] << 8); };
    const Reduced picture = Reduce(m.picture, kGraphics, word);
    const auto [x, y] = box.At(column, line);
    const float d2 = Distance2(m, x, y);
    const bool clear = pen != kPit2Sky && d2 <= m.clear_r * m.clear_r, sky = clear || pen == kPit2Sky;
    if (clear) base = mk2::ExpandRgb555(b.video.palette_ram[kPit2Sky]) & 0xffffff;
    return Opaque(OverMoon(m, picture, x, y, base, fade, sky ? Glow(size_t(art), d2) * fade : 0));
}

// Pit II P1: the old moon's pens and the sky inside the anchor's box take the portal's moon; outside it the arcade's colours.
void pit2_moon() {
    Board b; b.video.look_graphics = &kGraphics;
    b.Palette(0x21, 0xffac1230, {0, 0x0c63, 0x5294}); Whites(b, kMoonArts[0].picture.palette);
    b.Palette(0, kClear2, {0}); b.video.palette_ram[0x003f] = 0x0206;
    b.video.CopyBackdrop(512, 512, true);
    const auto r = Anchor(0, 470, 1 - 20);
    check(mk2::BootVideo::MoonArt(r, 0x8002) == 0 && mk2::BootVideo::MoonArt(r, 0x800c) < 0 && mk2::BootVideo::MoonArt(r, 0x8012) < 0,
          "the moon's art is known by its source, size and flip; a fill reads none");
    mk2::BootVideo::Moon(b.video.moons, 0, r, 0x8002, 0); mk2::BootVideo::Moon(b.video.moons, 0, r, 0x8002, 0);
    check(b.video.moons[0].size() == 1 && b.video.moons[1].empty(), "a moon staged twice is one box on its clip's page");
    const uint16_t pens[4] = {0x2102, 0x2101, 0x003f, 0x2102};
    for (unsigned x = 0; x < 4; ++x) b.video.vram[512 + ((510 + x) & 511)] = pens[x];
    b.video.CopyBackdrop(512, 512, true);
    mk2::Scanout original, remastered(true);
    b.Frame(original); b.Frame(remastered);
    check(remastered.pixels() == original.pixels() && original.presentation() == original.pixels(), "the look leaves the arcade raster and the Original edition alone");
    const auto& p = remastered.presentation(); const MoonBox box = b.video.moons[0][0];
    bool all = true, changed = false;
    for (unsigned x = 0; x < 4; ++x) {
        const uint32_t want = Expected(b, 0, box, int((510 + x) & 511), 1, pens[x], original.pixels()[x] & 0xffffff, 1);
        all &= p[x] == want; changed |= p[x] != original.pixels()[x];
    }
    check(all && changed, "the old moon, its halo and the sky inside the box show the portal's moon over the sky");
    check((remastered.backdrop_pixels()[0] & 0xffffff) == (p[0] & 0xffffff), "the backdrop under the moon has its look");
    b.video.StartVents(0); b.Frame(remastered);
    check(remastered.presentation() == remastered.pixels(), "a page built again without the moon's art: the arcade's moon");
    b.ram.assign(b.ram.size(), 0); b.Frame(remastered);
    check(remastered.presentation() == remastered.pixels(), "without the key palette in the slots' table, no look");
}

// Pit II B3 (looks3.py, chosen 07/12): on the old moon's centre row, the old moon and its whole halo to R + 10 (32.5) show the
// sky; the sky takes the new moon's light, 255 x hue x (.26 e^(-t/2) + .10 e^(-t/9)) at t past the picture's radius 22.5
// (the invented picture is white: hue 1); past 58 the light adds nothing; a halo pen past R + 10 keeps its colour.
void pit2_glow() {
    Board b(110); b.video.look_graphics = &kGraphics;   // 120 columns
    b.Palette(0x21, 0xffac1230, {0, 0x0c63, 0x5294}); Whites(b, kMoonArts[0].picture.palette);
    const size_t at = (0xffac1230u - 0xff800000u) / 8; b.rom[at] = 32;   // the moon's palette: 32 colours
    for (size_t k = 3; k < 32; ++k) { b.rom[at + 2 + 2 * k] = 0x94; b.rom[at + 3 + 2 * k] = 0x52; b.video.palette_ram[0x2100 + k] = 0x5294; }
    b.Palette(0, kClear2, {0}); b.video.palette_ram[0x003f] = 0x0206;
    const auto r = Anchor(0, 0, 1 - 28);   // column c = the anchor's (c, 28), on screen at c + 2
    mk2::BootVideo::Moon(b.video.moons, 0, r, 0x8002, 0);
    for (unsigned c = 0; c < 512; ++c) b.video.vram[512 + c] = 0x003f;
    b.video.vram[512 + 31] = 0x2115; b.video.vram[512 + 54] = 0x2112; b.video.vram[512 + 63] = 0x2117; b.video.vram[512 + 64] = 0x2117;
    b.video.CopyBackdrop(512, 512, true);
    mk2::Scanout s(true); b.Frame(s);
    const auto& p = s.presentation(); const uint32_t sky = mk2::ExpandRgb555(0x0206) & 0xffffff;
    const auto lit = [&](float d) {   // the sky at d from the centre, outside the picture
        const float t = std::max(0.f, d - 22.5f), i = 255 * (.26f * std::exp(-t / 2) + .10f * std::exp(-t / 9));
        return Opaque(mk5look::Pack(float(sky >> 16 & 255) + i, float(sky >> 8 & 255) + i, float(sky & 255) + i));
    };
    check(p[33] != s.pixels()[33] && p[33] == Expected(b, 0, b.video.moons[0][0], 31, 1, 0x2115, sky, 1),
          "the old moon's index 21 inside the disc shows the new moon over the lit sky");
    check(p[56] == lit(23) && p[65] == lit(32), "the old disc's rim (23) and the halo at 32 show the moon's light on the sky");
    check(p[66] == s.pixels()[66], "a halo pen past R + 10 keeps its colour");
    check(p[4] == lit(29) && p[75] == lit(42) && p[90] == lit(57) && p[90] != s.pixels()[90], "the sky around the moon takes its light, fading out");
    check(p[92] == s.pixels()[92] && p[119] == s.pixels()[119], "past 58 the sky is the arcade's");
    check((s.backdrop_pixels()[75] & 0xffffff) == (p[75] & 0xffffff), "the backdrop's sky takes the same light");
}

// Kahn's arena: the sky (the page clear's pen and the key palette's lilac pens) as the storm at full light and black when
// the key palette fades out.
void sky_follows_the_key() {
    Board b;
    b.Palette(0, kClear2, {0});
    b.Palette(5, 0xffac5160, {0x7fff, 0x3def, 0x2d6b});
    b.video.palette_ram[0x003f] = 0;
    b.video.vram[512 + 510] = 0x003f; b.video.vram[512 + 511] = 0x0502;
    mk2::Scanout s(true);
    b.Frame(s);
    const uint32_t ash = Opaque(mk5look::Gradient(kBloodNight, 0, 1, 1));
    check(s.presentation()[0] == ash && (ash & 0xffffff) != 0, "the black sky becomes the storm gradient at full light");
    check(s.presentation()[1] == ash, "the key palette's lilac sky pen takes the same gradient");
    b.video.palette_ram[0x500] = b.video.palette_ram[0x501] = b.video.palette_ram[0x502] = 0;
    b.Frame(s);
    check(s.presentation()[0] == 0xff000000u && s.presentation()[1] == 0xff000000u, "a fade to black leaves the sky and the band black");
}

// Only the fight's modes take the look: the key palette stays loaded on the title (1) and the ending (11, a white flash of
// the sky pen there must not hold the sky at white for the next fight).
void fight_modes_only() {
    Board b;
    b.Palette(0, kClear2, {0});
    b.Palette(5, 0xffac5160, {0x7fff});
    b.video.vram[512 + 510] = 0x003f;
    const uint32_t ash = Opaque(mk5look::Gradient(kBloodNight, 0, 1, 1));
    for (const uint16_t mode : {0, 1, 11}) {
        b.Mode(mode); mk2::Scanout s(true); b.Frame(s);
        check(s.presentation() == s.pixels() && s.presentation()[0] != ash, "outside the fight's modes: the arcade's colours");
    }
    for (const uint16_t mode : {3, 5, 6, 7, 9}) {
        b.Mode(mode); mk2::Scanout s(true); b.Frame(s);
        check(s.presentation()[0] == ash, "the fight's modes, its end and the stage's finishing move take the look");
    }
    mk2::Scanout s(true);
    b.Mode(11); b.video.palette_ram[0x003f] = 0x7fff; b.Frame(s);
    b.Mode(2); b.video.palette_ram[0x003f] = 0; b.Frame(s);
    check(s.presentation()[0] == ash, "a white sky pen in the ending does not hold the next fight's sky");
}

// Widescreen: a margin pixel only the layer shows (the black sky's pen) takes the look; the raw wide raster keeps the arcade's.
void wide_margin_takes_the_look() {
    Board b(250);
    b.video.EnableWide();
    b.Palette(0, kClear2, {0});
    b.Palette(5, 0xffac5160, {0x7fff});
    b.video.palette_ram[0x003f] = 0; b.video.CopyBackdrop(512, 512, true);
    constexpr size_t W = mk5wide::kLayerWidth;
    for (size_t c = 0; c < W; ++c) { b.video.wide.pens[W + c] = 0x003f; }
    b.video.wide.Draw(mk5wide::Kind::shadow, 0, int(W)); for (size_t c = 0; c < W; ++c) b.video.wide.Stamp(W + c);
    mk2::Scanout s(true); s.EnableWidePresentation();
    b.Frame(s);
    const uint32_t ash = Opaque(mk5look::Gradient(kBloodNight, 0, 1, 1));
    check(s.wide_presentation().size() == W && s.wide_presentation()[0] == ash && (s.wide_backdrop_pixels()[0] & 0xffffff) == (ash & 0xffffff),
          "a margin sky pixel shows the look, as scenery in the backdrop");
    check(s.wide_pixels()[0] == 0xff000000u, "the raw wide raster keeps the arcade's colour");
}

// A fighter over the moon: the scenery under it (underlay and backdrop) keeps the moon's look.
void fighter_over_the_moon() {
    Board b; b.video.look_graphics = &kGraphics;
    b.Palette(0x21, 0xffac1230, {0, 0x0c63, 0x5294}); Whites(b, kMoonArts[0].picture.palette);
    b.Palette(0, kClear2, {0}); b.video.palette_ram[0x003f] = 0x0206;
    b.video.EnableFighters();
    const auto r = Anchor(0, 470, 2 - 20);
    mk2::BootVideo::Moon(b.video.moons, 0, r, 0x8002, 0);
    b.video.vram[1024 + 510] = 0x2102; b.video.palette_ram[0x103] = 0x7c00;
    b.video.CopyBackdrop(1024, 512, true);
    constexpr uint32_t slot = 0x0102d6f0;
    b.video.BindFighter(slot);
    auto& dma = b.video.dma_registers;
    dma[4] = dma[17] = 510; dma[5] = dma[12] = dma[13] = 2; dma[6] = dma[7] = 1; dma[9] = 3; b.video.dma_palette = 0x0100;
    b.video.StartDma(0x800c, b.board, {}, false, b.video.FighterGeneration(slot));
    mk2::Scanout s(true);
    b.Frame(s, 0x20);
    const auto& f = s.fighter_frame();
    const uint32_t moon = Expected(b, 0, b.video.moons[0][0], 510, 2, 0x2102, mk2::ExpandRgb555(0x5294) & 0xffffff, 1) & 0xffffff;
    check(f.serial && f.covered.at(0) && moon != (mk2::ExpandRgb555(0x5294) & 0xffffff) && f.underlay.at(0) == moon && f.backdrop.at(0) == (mk5stage::scenery | moon),
          "the moon under a fighter keeps its look");
}

// Round 3 (18/12): a pen-only arena in the scanout. The Portal B: a swirl pen on the indigo ramp in the Remastered
// presentation, the arcade raster and the Original edition as they were.
void round3_pens() {
    Board b;
    b.Palette(0, kClear2, {0});
    b.Palette(5, 0xffac1920, {0x7fff, 0x7fff});
    b.video.vram[512 + 510] = 0x0501;
    mk2::Scanout s(true); b.Frame(s);
    check(s.presentation()[0] == Opaque(Ramp(kIndigo, 0xffffff, 1)) && s.pixels()[0] == 0xffffffffu, "the portal's swirl on the indigo ramp, the raster untouched");
    mk2::Scanout original(false); b.Frame(original);
    check(original.presentation() == original.pixels(), "the Original keeps the arcade's colours");
    Board forest;   // the Living Forest B: the black page clear glows by row under the forest's key
    forest.Palette(0, kClear2, {0});
    forest.Palette(5, 0xffabb2d0, {0x7fff, 0x7fff});
    forest.video.vram[512 + 510] = 0x003f;
    mk2::Scanout wood(true); forest.Frame(wood);
    const uint32_t glow = Opaque(mk5look::Gradient(kBloodWood, 0, 1, 1));   // one visible line, as sky_follows_the_key
    check(wood.presentation()[0] == glow && (glow & 0xffffff) != 0 && wood.pixels()[0] == 0xff000000u, "the forest's clear pen takes the glow, the raster untouched");
    forest.video.vram[512 + 510] = 0x0501; forest.Frame(wood);   // 19/12: the far layer's lights are the glow too, not a band of their own
    check(wood.presentation()[0] == glow && wood.pixels()[0] == 0xffffffffu, "the forest's far lights take the same glow");
    Board tomb;   // the Tomb A: the stone under its row's light, with its anchor (no picture) staged on the page
    tomb.Palette(0, kClear2, {0});
    tomb.Palette(5, 0xffab7df0, {0x7fff, 0x7fff});
    tomb.video.vram[512 + 510] = 0x0501;
    mk2::BootVideo::Moon(tomb.video.moons, 1, Anchor(1, 100, 60), 0x8002, 0);
    mk2::Scanout crypt(true); tomb.Frame(crypt);
    check(crypt.presentation()[0] == Opaque(Lit(Stone(0xffffff), Backlight(0, 1))) && crypt.pixels()[0] == 0xffffffffu, "the tomb's stone under its row's light, the raster untouched");
    Board arena;   // Kahn's Arena C: the sky's night plus the moon's light by its place from the anchor (100 columns from its centre here)
    arena.Palette(0, kClear2, {0});
    arena.Palette(5, 0xffac5160, {0x7fff, 0x3def, 0x2d6b});
    arena.video.palette_ram[0x003f] = 0; arena.video.vram[512 + 510] = 0x003f;
    const int far_art = FindMoon(0x5a9c280, 56, 22, false);
    mk2::BootVideo::Moon(arena.video.moons, far_art, Anchor(far_art, 410 - int(kMoonArts[far_art].clear_x), 1 - int(kMoonArts[far_art].clear_y)), 0x8002, 0);
    const MoonBox& far_box = arena.video.moons[0].at(0);
    const unsigned sky_glow = KahnGlow().Row(far_box.At(0, 1).second - int(kMoonArts[far_art].clear_y))[std::abs(510 - (far_box.left + int(kMoonArts[far_art].clear_x)))];
    mk2::Scanout night(true); arena.Frame(night);
    check(night.presentation()[0] == Opaque(Glowed(mk5look::Gradient(kBloodNight, 0, 1, 1), sky_glow, 1024)) && sky_glow > 100 && sky_glow < 1024 && night.pixels()[0] == 0xff000000u,
          "Kahn's sky under the moon's light, by its place");
    arena.video.moons[0].clear(); arena.Frame(night);
    check(night.presentation()[0] == Opaque(Glowed(mk5look::Gradient(kBloodNight, 0, 1, 1), sky_glow, 1024)), "Kahn's anchor not drawn (the fight's end): the moon holds its last place");
    std::vector<float> moon{0, 0, 0, 255, 60, 0, 0, 127.5f, 200, 100, 100, 255, 0, 0, 0, 0}; BloodMoon(moon);
    check(moon[0] == 120 && moon[4] == 75 && moon[8] == 200 && moon[9] == 40 && moon[12] == 0, "Kahn's moon has no black part, its light part and what is outside it stay");
    Board cloudy;   // a cloud (white, on kBloodCloud): 47 columns from the moon's centre (5 off its disc) it is gone, the lit sky there; 100 away, whole
    cloudy.Palette(0, kClear2, {0});
    cloudy.Palette(5, 0xffac5160, {0x7fff, 0x3def, 0x2d6b}); cloudy.Palette(6, 0xffac2df0, {0x7fff, 0x7fff});
    cloudy.video.palette_ram[0x003f] = 0; cloudy.video.vram[512 + 510] = 0x0601;
    for (const int off : {47, 100}) {
        cloudy.video.moons[0].clear();
        mk2::BootVideo::Moon(cloudy.video.moons, far_art, Anchor(far_art, 510 - off - int(kMoonArts[far_art].clear_x), 1 - int(kMoonArts[far_art].clear_y)), 0x8002, 0);
        const MoonBox& at = cloudy.video.moons[0].at(0); const int rows = at.At(0, 1).second - int(kMoonArts[far_art].clear_y);
        mk2::Scanout s(true); cloudy.Frame(s);
        const uint32_t sky = Glowed(mk5look::Gradient(kBloodNight, 0, 1, KahnHaze(rows)), KahnGlow().Row(rows)[off], unsigned(KahnHaze(rows) * 1024 + .5f));
        check(s.presentation()[0] == Opaque(off == 47 ? sky : Ramp(kBloodCloud, 0xffffff, 1)) && s.pixels()[0] == 0xffffffffu, "Kahn's clouds: none touches the moon, whole away from it");
    }
    Board tower;   // the Tower A: a wall pen under the window's light, by its place from the arch's anchor; without it, no light
    tower.Palette(0, kClear2, {0});
    tower.Palette(4, 0xffafe9b0, {0x7fff, 0x7fff});
    tower.Palette(5, 0xffab8e70, {0x7fff, 0x7fff});
    tower.video.vram[512 + 510] = 0x0501;
    const uint32_t wall = Moonlit(kStone, 0xffffff);
    mk2::Scanout dark(true); tower.Frame(dark);
    check(dark.presentation()[0] == Opaque(Shine(wall, Moonlight::kDark[0])) && dark.pixels()[0] == 0xffffffffu, "the tower's wall with no anchor on the page: no light");
    const int arch = FindMoon(0x5816fa2, 56, 42, false);
    mk2::BootVideo::Moon(tower.video.moons, arch, Anchor(arch, 510 - int(kMoonArts[arch].clear_x), 1 - int(kMoonArts[arch].clear_y)), 0x8002, 0);
    const MoonBox& box = tower.video.moons[0].at(0);
    const unsigned light = TowerLight().Rim(box.At(0, 1).second - int(kMoonArts[arch].clear_y))[std::abs(510 - (box.left + int(kMoonArts[arch].clear_x))) * 2];
    mk2::Scanout lit(true); tower.Frame(lit);
    check(lit.presentation()[0] == Opaque(Shine(wall, light)) && light > 4 * Moonlight::kDark[0] && lit.pixels()[0] == 0xffffffffu, "the tower's wall under the window's light, by its place");
    tower.video.moons[0].clear(); tower.Frame(lit);
    check(lit.presentation()[0] == Opaque(Shine(wall, light)), "the tower's anchor not drawn for a frame: its last place on the page holds");
    tower.Palette(4, 0xffafe9b8, {0x7fff, 0x7fff}); tower.Frame(lit); tower.Palette(4, 0xffafe9b0, {0x7fff, 0x7fff}); tower.Frame(lit);
    check(lit.presentation()[0] == Opaque(Shine(wall, Moonlight::kDark[0])), "the tower's look gone and back: the held place is dropped");
}
// The looks of 20/12 by place (mk2_art.hpp), every arena, wide and 4:3: a fighter and a shadow stay, the scenery changes, the
// game's black (its fades) stays black, and neither the threads nor what a pass kept from another arena change a pixel.
void art_scenes() {
    mk2art::Work kept;
    for (const unsigned w : {534u, 400u}) for (unsigned stage = 1; stage < unsigned(mk2art::Stage::count); ++stage) {
        constexpr unsigned h = 254; const std::string name = "art: arena " + std::to_string(stage) + " at " + std::to_string(w) + ": ";
        std::vector<uint8_t> mask(w * h);
        for (unsigned y = 0; y < h; ++y) for (unsigned x = 0; x < w; ++x) mask[y * w + x] = uint8_t(17 * (y >= 190 ? unsigned(mk2art::kFloor) : 1 + (x / 9 + y / 7) % 8));
        const size_t shadow = 200 * w + 5, man = 235 * w + 209; mask[shadow] &= 0xf0; mask[man] &= 0xf0;
        const auto run = [&](mk2art::Work& work, uint32_t rgb, float light) {
            mk2art::Frame f; f.stage = mk2art::Stage(stage); f.light = light; f.from = 180; f.to = 375;
            std::vector<uint32_t> raw(w * h), shown, back(w * h), under; for (size_t i = 0; i < raw.size(); ++i) { raw[i] = rgb ? rgb + uint32_t(i % 7) * 0x080808u : 0; back[i] = raw[i] | mk5stage::scenery; }
            shown = under = raw; shown[shadow] = 0; shown[man] = 0x00ff0000u; auto kinds = mask;   // the Forest writes on what it is given
            mk2art::Apply(f, {shown.data(), back.data(), under.data(), nullptr, kinds.data(), w, h, 0}, raw.data(), work);
            return std::array<std::vector<uint32_t>, 3>{shown, back, under};
        };
        const auto lit = run(kept, 0x00605048u, 1), dark = run(kept, 0, 0); mk2art::Work fresh;
        check(lit[0][shadow] == 0 && lit[0][man] == 0x00ff0000u && lit[2][man] == (lit[1][man] & 0xffffff), (name + "a shadow and a fighter stay, the scenery under them is the look's").c_str());
        size_t changed = 0, bright = 0; for (size_t i = 0; i < lit[0].size(); ++i) { changed += lit[0][i] != 0x00605048u + uint32_t(i % 7) * 0x080808u; bright += i != man && dark[0][i]; }
        if (stage == unsigned(mk2art::Stage::lair)) check(changed == 2, (name + "painted by the window alone, here only the shadow and the fighter are another colour").c_str());
        else check(changed > lit[0].size() / 50, (name + "the scenery takes the look").c_str());
        check(!bright, (name + "a black frame stays black").c_str());
        check(run(fresh, 0x00605048u, 1) == lit, (name + "the same frame, whatever the pass kept").c_str());
        mk2art::Work one; mk5stage::RowWorkers::inside() = true; const auto alone = run(one, 0x00605048u, 1); mk5stage::RowWorkers::inside() = false;
        check(alone == lit, (name + "one thread or the row workers, the same frame").c_str());
    }
}
// The floor's first row is looked for under the HUD: eight pixels of its palette on the picture's first line, for a frame, are not it.
void art_floor_row() {
    constexpr unsigned w = 534, h = 254; std::vector<uint8_t> mask(w * h, uint8_t(16 * mk2art::kWallL)); std::vector<uint32_t> raw(w * h, 0x00605048u), shown = raw;
    std::fill(mask.begin() + 161 * w, mask.end(), uint8_t(16 * mk2art::kFloorL)); std::fill_n(mask.begin(), 8, uint8_t(16 * mk2art::kFloorL));
    mk2art::Frame f; f.stage = mk2art::Stage::lair; mk5stage::StagePass s; mk2art::Hand(f, {shown.data(), nullptr, nullptr, nullptr, mask.data(), w, h, 0}, raw.data(), s);
    check(s.fall == 5, "art: stray floor pixels on the first line do not move the Lair's light");
    const auto hand = [&](mk2art::Stage stage) { f.stage = stage; mk2art::Hand(f, {shown.data(), nullptr, nullptr, nullptr, mask.data(), w, h, 0}, raw.data(), s); };
    // The Tomb: no floor seen and its columns' palette on the first line, for a frame; then under its ceiling, the columns' tops lower.
    std::fill(mask.begin(), mask.end(), uint8_t(16 * mk2art::kWallL)); std::fill_n(mask.begin(), 8, uint8_t(16 * mk2art::kMidL)); std::fill_n(mask.begin() + 97 * w + 40, 60, uint8_t(16 * mk2art::kMidL)); hand(mk2art::Stage::tomb);
    check(s.fall == 20, "art: stray column pixels on the first line do not move the Tomb's light");
    std::fill(mask.begin() + 203 * w, mask.end(), uint8_t(16 * mk2art::kFloorL)); hand(mk2art::Stage::tomb);
    check(s.fall == 0, "art: the Tomb's floor at its place, whatever the columns show");
    // The Pit II: its lanterns and teeth stand over the bridge. A jump moves all, a fall the bridge alone.
    const auto bridge = [&](int row) { std::fill(mask.begin(), mask.end(), uint8_t(16 * mk2art::kSkyL)); if (row < 0) return; std::fill(mask.begin() + row * int(w), mask.begin() + (row + 24) * int(w), uint8_t(16 * mk2art::kFloorL)); for (int y = std::max(0, row - 34); y < row; ++y) std::fill_n(mask.begin() + y * int(w) + 90, 20, uint8_t(16 * mk2art::kWallL)); hand(mk2art::Stage::pit2); };
    bridge(210); check(s.fall == 0 && s.wall == 0, "art: the Pit II's bridge at rest, its lantern over it"); bridge(222); check(s.fall == 12 && s.wall == 0, "art: a jump moves the whole Pit II");
    bridge(150); check(s.fall == 0 && s.wall == -60, "art: a fall moves the Pit II's bridge alone"); hand(mk2art::Stage::lair); check(s.wall == 0, "art: no other stage keeps the bridge's place");
    // A stage's first frame still shows the screen before: dark, nothing of it in front.
    std::fill(mask.begin(), mask.end(), uint8_t(16 * mk2art::kFloorL)); f.fresh = true; hand(mk2art::Stage::tower); check(s.light == 0 && s.fade == 0 && std::none_of(s.kinds.begin(), s.kinds.end(), [](uint8_t k) { return k & mk5stage::kStageFront; }), "art: a stage's first frame is dark");
    f.fresh = false; hand(mk2art::Stage::tower); check(s.light == 1, "art: its second is lit");
    // The Forest: a letter's dark edge is above row 200, a fighter's shadow falls on the ground from there on, grass and all.
    std::fill(mask.begin(), mask.end(), uint8_t(16 * mk2art::kClear | mk2art::kShadeL)); hand(mk2art::Stage::forest);
    check(s.kinds[size_t(150) * w + 200] != s.kinds[size_t(210) * w + 200], "art: the Forest's ground takes the shadows from row 200 on");
}
// The fight's page, held after it: what the game moves on it stays behind the painted scenery until the next screen comes; then that shows, pixel by pixel.
void art_held_page() {
    constexpr unsigned w = 534, h = 254;
    for (const auto stage : {mk2art::Stage::deadpool, mk2art::Stage::tomb, mk2art::Stage::forest, mk2art::Stage::tower}) {
        std::vector<uint8_t> mask(w * h, uint8_t(17 * mk2art::kWallL)); std::vector<uint32_t> raw(w * h, 0x00605048u), shown = raw; mk2art::Work work;
        mk2art::Frame f; f.stage = stage; f.gpu = true; const auto apply = [&] { mk2art::Apply(f, {shown.data(), nullptr, nullptr, nullptr, mask.data(), w, h, 0}, raw.data(), work); };
        const auto put = [&](size_t x, uint32_t c) { for (size_t y = 100; y < 200; ++y) for (size_t i = 0; i < 100; ++i) { raw[y * w + x + i] = c; mask[y * w + x + i] = 0; } };
        const auto front = [&](size_t x) { return (work.stage.kinds[size_t(150) * w + x + 50] & mk5stage::kStageFront) != 0; };
        apply(); f.held = true; f.wait = true; put(100, 0x00112233u); apply(); check(!front(100), "art: the held page's own changes stay behind the scenery");
        f.wait = false; put(300, 0x00445566u); apply(); check(front(300) && !front(100), "art: the next screen shows over it, and nothing else");
    }
}
// Outside the fights the palettes alone name the stage: the one most of them are of; its floor alone counts as one.
void art_named() {
    using S = mk2art::Stage; unsigned found = 9;
    const auto named = [&](std::vector<uint32_t> held) { return mk2art::Named([&](unsigned s) { return s < held.size() ? held[s] : 0u; }, found); };
    check(named({}) == S::none && found == 0, "art: no palette, no stage");
    check(named({0xffaba3c0, 0, 0xffab99d0, 0xffabfab0}) == S::wasteland && found == 2, "art: the stage most palettes are of");
    check(named({0xffabfab0}) == S::pit2 && found == 1, "art: one palette names a stage, and says it is alone");
}
// The continue's doors: each comes in from the wide frame's end, the kept fight between them, and at rest today's frame stays.
void continue_doors() {
    using namespace mk2doors; constexpr int W = mk5wide::kLayerWidth, H = 254, M = mk5wide::kWideMargin;
    check(At(45 + 100, 488 - 94) == Doors{100, 94} && At(45 + 214, 488 - 208) == kRest, "doors: their columns from their trims");
    check(!At(45 + 100, 488 - 60) && !At(45 + 22, 488 - 16) && !At(45 + 220, 488 - 214), "doors: no other strips are the doors");
    const auto close = [&](Doors d) {
        mk2doors::Picture was, now; was.shown.assign(size_t(W) * H, 0xff0000ffu); now.shown.assign(size_t(W) * H, 0xff00ff00u);   // the fight; the arcade's scenery today
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) if (x >= M + d.left - kRest.left && x < M + d.left) now.shown[size_t(y) * W + x] = 0xffff0000u; else if (W - 1 - x >= M + d.right - kRest.right && W - 1 - x < M + d.right) now.shown[size_t(y) * W + x] = 0xffff0001u;
        Close(was, now, d, false, 7); return now.shown; };
    for (const int left : {25, 100, 190}) {
        const auto p = close({left, left - 6}); const uint32_t* row = p.data() + size_t(100) * W; int fight = 0, arcade = 0, first = W, last = -1;
        for (int x = 0; x < W; ++x) { arcade += row[x] == 0xff00ff00u; if (row[x] == 0xff0000ffu) { ++fight; first = std::min(first, x); last = x; } }
        check(!arcade, "doors: none of the arcade's scenery shows"); check(fight > 0 && last - first + 1 == fight && std::abs(first - (W - 1 - last)) < 8, "doors: the fight between them, in the middle");
        check(row[0] != 0xff0000ffu && row[W - 1] != 0xff0000ffu, "doors: they start at the wide frame's ends");
    }
    check(close(kRest)[size_t(100) * W] == 0xff00ff00u, "doors: at rest the frame is the game's own");
}
// Between two rounds the page still being drawn is not shown.
void between_rounds() {
    for (const bool wide : {false, true}) {
        Board b(wide ? 250 : 52); b.Palette(0x21, 0xffaba3c0, {0, 0x2108, 0x4210}); b.Palette(0x22, 0xffab99d0, {0, 0x2108, 0x4210});
        const auto page = [&](uint16_t pen) { for (size_t i = 512; i < 1024; ++i) b.video.vram[i] = pen; };
        mk2::Scanout s(true); s.stages = mk2art::kAll; if (wide) s.EnableWidePresentation();
        const auto shown = [&] { return wide ? s.wide_presentation() : s.presentation(); };
        page(0x2102); b.Frame(s); b.Frame(s);
        b.board.vcount = 20; b.board.display_address = 0x10; s.Line(b.board, b.video); b.Mode(6); b.board.vcount = 21; s.Line(b.board, b.video);   // the mode changes while the frame is out
        const auto kept = shown();
        page(0x2101); b.Frame(s); check(shown() == kept, "between rounds: the frame before stays for one");
        b.Frame(s); check(shown() != kept, "between rounds: and for one alone");
        b.Mode(5); page(0x2102); b.Frame(s); b.board.vcount = 20; b.board.display_address = 0x10; s.Line(b.board, b.video); b.Mode(7); b.board.vcount = 21; s.Line(b.board, b.video); const auto last = shown();
        for (const unsigned slot : {0x21u, 0x22u}) { const size_t i = (mk2::wide::kPaletteTable + slot * mk2::wide::kPaletteEntry - 0x01000000) / 16; b.ram[i] = b.ram[i + 1] = 0; }
        b.Frame(s); check(shown() == last, "after a fight: its page with the table cleared is not shown"); b.Frame(s); check(shown() != last, "after a fight: for one frame");
    }
}
// HDR: under a stage the window paints, the arcade's own sky, moon and lava light nothing (the scene says itself where it
// is lit); without it they do, as before.
void old_light_under_the_art() {
    const uint32_t was = mk5stage::gpu_stages.load();
    for (const auto stage : {mk2art::Stage::pit2, mk2art::Stage::armory}) for (const bool wide : {false, true}) for (const bool painted : {false, true}) {
        const bool pit = stage == mk2art::Stage::pit2; const uint32_t bit = 1u << (mk5stage::kStages2 + unsigned(stage) - 1);
        Board b(wide ? 250 : 52); b.video.look_graphics = &kGraphics;
        if (pit) {
            b.Palette(0x21, 0xffac1230, {0, 0x0c63, 0x5294}); b.Palette(0x22, 0xffafc270, {0, 0x0c63, 0x5294}); Whites(b, kMoonArts[0].picture.palette);
            mk2::BootVideo::Moon(b.video.moons, 0, Anchor(0, 470, 1 - 20), 0x8002, 0);
        } else { b.Palette(0x21, 0xffabd790, {0, 0x0c63, 0x5294}); b.Palette(0x22, 0xffabf580, {0, 0x0c63, 0x5294}); }
        b.Palette(0, kClear2, {0}); for (size_t i = 512; i < 1024; ++i) b.video.vram[i] = 0x2102; b.video.CopyBackdrop(512, 512, true);
        mk5stage::gpu_stages = painted ? was | bit : was & ~bit;
        mk2::Scanout s(true); s.stages = mk2art::kAll; if (wide) s.EnableWidePresentation(); b.Frame(s); std::vector<uint8_t> lit = s.emissive();
        if (wide) s.PresentWide([&](auto&, auto&, auto&, auto&, auto& e) { lit = e; });
        const auto n = std::count_if(lit.begin(), lit.end(), [](uint8_t v) { return v & 1; });
        check(painted ? n == 0 : n > 0, painted ? "HDR: the old scenery lights nothing under the painted stage" : "HDR: the old scenery lights without it");
    }
    mk5stage::gpu_stages = was;
}
// Kahn's end: the page of one colour between two stages is the painted sky's, in his mode alone and with the window's stages on.
void kahns_end_colour() {
    const uint32_t was = mk5stage::gpu_stages.load(), kahn = 1u << (mk5stage::kStages2 + unsigned(mk2art::Stage::kahn) - 1);
    for (const bool wide : {false, true}) for (const int step : {0, 1, 2}) {
        Board b(wide ? 250 : 52); b.Mode(step == 1 ? 4 : 11); b.video.palette_ram[0x2101] = 0x350d; for (size_t i = 512; i < 1024; ++i) b.video.vram[i] = 0x2101;
        mk5stage::gpu_stages = step == 2 ? was & ~kahn : was | kahn; mk2::Scanout s(true); s.stages = mk2art::kAll; if (wide) s.EnableWidePresentation(); b.Frame(s);
        const auto& p = wide ? s.wide_presentation() : s.presentation(); const auto n = [&](uint32_t c) { return std::count_if(p.begin(), p.end(), [&](uint32_t v) { return (v & 0xffffff) == c; }); };
        check(step ? n(0x6b426b) > 0 && !n(0xa86a4c) : !n(0x6b426b) && n(0xa86a4c) > 0, "Kahn's end: the page of one colour takes the new sky's");
    }
    mk5stage::gpu_stages = was;
}
// The nearer plane of two that share a palette: its draw's own pixels (here every graphics byte is 0xff: all but the rows'
// skipped ends) take the shape's kind, flipped or not, on their page and lines only; other kinds stay.
void art_shapes() {
    {   // the Portal: a pillar's edge is the same against the vortex, the black sky and the moon; none against a figure
        const unsigned w = 64, h = 40; std::vector<uint32_t> shown(w * h), raw(w * h); std::vector<uint8_t> mask(w * h);
        const uint8_t behind[] = {mk2art::kSource, mk2art::kClear, mk2art::kDisc, mk2art::kOut};
        for (unsigned y = 0; y < h; ++y) for (unsigned x = 0; x < w; ++x) mask[y * w + x] = uint8_t(17 * (x >= 20 && x < 40 ? unsigned(mk2art::kStone) : behind[y / 10]));
        mk2art::Frame f; f.stage = mk2art::Stage::portal; mk2art::Work work;
        mk2art::Apply(f, {shown.data(), nullptr, nullptr, nullptr, mask.data(), w, h, 0}, raw.data(), work);
        const auto at = [&](unsigned x, unsigned y) { return shown[y * w + x] & 0xffffff; };
        check(at(20, 5) && at(20, 5) == at(39, 5) && at(20, 15) == at(20, 5) && at(39, 15) == at(20, 5) && at(20, 25) == at(20, 5) && !at(20, 35) && !at(39, 35) && !at(30, 15) && !at(19, 15),
              "art: the Portal's pillar edge goes up past the vortex");
    }
    check(mk2art::OfPalette(mk2art::Stage::tomb, 0xffad2640, 1) == mk2art::kStone && mk2art::OfPalette(mk2art::Stage::tomb, 0xffade110, 1) == mk2art::kOut, "art: a figure's palette beside the arenas' is no scenery");
    const auto& s = mk2art::kShapes[0]; std::array<uint16_t, 18> r{}; r[2] = uint16_t(s.source); r[3] = uint16_t(s.source >> 16); r[4] = 10; r[5] = 256 + 20; r[6] = s.width; r[7] = s.height; r[12] = 256;
    mk2art::ShapePages pages; mk2art::Note(pages, r, 0x8002, 3); mk2art::Note(pages, r, 0x8002, 3); r[7] ^= 1; mk2art::Note(pages, r, 0x8002, 3);
    check(pages[0].empty() && pages[1].size() == 1 && pages[1][0].left == 13 && pages[1][0].top == 276, "art: a shape's draw is one box on its clip's page; another size is another art");
    mk2art::Shapes shapes; std::vector<uint16_t> art(size_t(s.width) * s.height, mk5draw::kAbsent); art[s.width + 2] = 7; mk2art::Keep(shapes[0], s, art);   // one pixel: row 1, column 2
    std::vector<uint8_t> row(40, uint8_t(mk2art::kFar * 17)); row[14] = uint8_t(mk2art::kFar << 4);
    auto want = row; mk2art::Carve(pages[1], shapes, 276, row.data(), 40, 0, 40, false); check(row == want, "art: a row the art leaves empty stays");
    want[15] = uint8_t(s.part * 17); mk2art::Carve(pages[1], shapes, 277, row.data(), 40, 0, 40, false); check(row == want, "art: the shape's own pixel takes its kind, the rest stays");
    pages[1][0].flip_x = true; pages[1][0].left = int16_t(14 - (s.width - 3)); want[14] = uint8_t(s.part << 4); mk2art::Carve(pages[1], shapes, 277, row.data(), 40, 0, 40, false);
    check(row == want, "art: flipped, and under a fighter only the kind below changes");
    // Sixteen at a time and one by one, on a page's row whose columns go round: every place of the box, against the rule itself.
    for (size_t i = 0; i < art.size(); ++i) art[i] = i * 7 % 11 < 6 ? uint16_t(1) : i % 3 ? uint16_t(0) : mk5draw::kAbsent;
    mk2art::Keep(shapes[0], s, art); bool same = true;
    for (int left = -200; left < 520; left += 9) for (const bool flip : {false, true}) {
        const int first = (left * 5) & 511; pages[1][0].left = int16_t(left); pages[1][0].flip_x = flip; row.resize(400); for (size_t i = 0; i < row.size(); ++i) row[i] = uint8_t(i * 37 % 9 | (i * 5 % 9) << 4); want = row;
        for (int i = 0; i < s.width; ++i) { const uint16_t v = art[size_t(s.width) + (flip ? s.width - 1 - i : i)]; const int at = left + i, x = (at - first) & 511; if (!v || v == mk5draw::kAbsent || at < 0 || at > 511 || x > 399) continue;
            uint8_t& k = want[size_t(x)]; if ((k & 15) == mk2art::kFar) k = uint8_t((k & 0xf0) | s.part); if (k >> 4 == mk2art::kFar) k = uint8_t((k & 15) | s.part << 4); }
        mk2art::Carve(pages[1], shapes, 277, row.data(), 400, first, 512, true); same &= row == want;
    }
    check(same, "art: a shape's row by blocks is the one by pixels");
}
// The Tower's candles and the Forest's lanterns hang on what the frame shows: they go with the wall's window and with the drawn
// trunks, never with the RAM's camera; a nearer trunk covers a lantern, and one whose trunk's side is all hidden is out.
void art_lights() {
    constexpr unsigned w = 534, h = 254; const mk2art::Fittings& own = mk2art::Ready(); using Picture = std::vector<uint32_t>;
    const auto draw = [&](mk2art::Frame f, uint8_t (*kind)(const mk2art::Frame&, int, int)) {
        std::vector<uint8_t> mask(w * h); for (unsigned i = 0; i < w * h; ++i) mask[i] = uint8_t(17 * kind(f, int(i % w), int(i / w)));
        Picture raw(w * h, 0x00605048u), shown = raw; mk2art::Work work; mk2art::Apply(f, {shown.data(), nullptr, nullptr, nullptr, mask.data(), w, h, 0}, raw.data(), work); return shown;
    };
    const auto bright = [](const Picture& p, int x, int y) { return x >= 0 && x < int(w) && (p[size_t(y) * w + size_t(x)] >> 8 & 255) > 100; };
    const auto wall = [](const mk2art::Frame&, int, int y) { return uint8_t(y >= mk2art::Vigil::kFoot ? mk2art::kFloor : mk2art::kStone); };
    mk2art::Frame f; f.stage = mk2art::Stage::tower; f.from = 180; f.to = 375; f.cam = 300;
    const Picture tower = draw(f, wall); f.cam = 500; check(draw(f, wall) == tower, "art: the Tower's candles do not look at the RAM's camera");
    f.from += 37; f.to += 37; const Picture moved = draw(f, wall); size_t flames = 0, stay = 0;
    for (int y = 40; y < 170; ++y) for (int x = 0; x + 37 < int(w); ++x) if (bright(tower, x, y)) { ++flames; stay += bright(moved, x + 37, y); }
    check(flames > 100 && stay > flames * 9 / 10, "art: the Tower's candles go with the wall, column by column");   // their tips waver by the column

    // Every trunk drawn, the nearer over the farther, as the game's boxes have them.
    const auto wood = [](const mk2art::Frame& g, int x, int y) { 
        for (size_t p = y < 216 ? 5 : 0; p; --p) for (const int home : mk2art::kTrunks[p]) if (const int a = home - g.shift[p]; home && x >= a && x < a + mk2art::kPlanes[p].width) return mk2art::kPlanes[p].kind;
        return uint8_t(y >= 216 ? mk2art::kFloor : mk2art::kClear); };
    const auto open = [](const mk2art::Frame&, int, int y) { return uint8_t(y >= 216 ? mk2art::kFloor : mk2art::kClear); };
    bool found = true, still = true, follow = true, covered = true, out = true; size_t seen = 0, hid = 0, gone = 0;
    for (const bool narrow : {false, true}) for (int at = 65; at <= 798; at += 29) {
        std::array<int, 6> shift{}; for (size_t p = 1; p < 6; ++p) shift[p] = int(std::lround(narrow ? mk2art::kPlanes[p].pace * 65 + mk2art::kPlanes[p].narrow * float(at - 65) : mk2art::kPlanes[p].pace * float(at)));
        std::vector<mk2art::ShapeBox> boxes; for (size_t k = 0; k < std::size(mk2art::kShapes); ++k) for (size_t p = 1; p < 6; ++p) if (mk2art::kShapes[k].source == mk2art::kPlanes[p].art)
            for (const int home : mk2art::kTrunks[p]) if (const int a = home - shift[p]; home && a > -60 && a < (narrow ? 400 : 534)) boxes.push_back({int16_t(a), 0, uint8_t(k), false, false});
        mk2art::Frame g; g.stage = mk2art::Stage::forest; g.cam = at - (narrow ? 65 : 0) + 7;   // the RAM runs ahead of the picture
        mk2art::Moor(g, boxes, narrow, [](const mk2art::ShapeBox& b) { return int(b.left); });
        for (size_t p = 1; p < 6; ++p) if (std::any_of(boxes.begin(), boxes.end(), [&](const auto& b) { return mk2art::kShapes[b.shape].source == mk2art::kPlanes[p].art; })) found &= g.shift[p] == shift[p];
        if (narrow) continue;
        g.shift = shift; const Picture night = draw(g, open), trees = draw(g, wood); g.cam += 90; still &= draw(g, wood) == trees;
        for (size_t k = 0; k < std::size(mk2art::kLanterns); ++k) { const auto& l = mk2art::kLanterns[k]; const auto& p = mk2art::kPlanes[l.layer]; const int edge = l.home - shift[l.layer] + (l.side > 0 ? p.width - 1 : 0), x = edge + int(std::lround(own.hung[k].x)), y = int(std::lround(own.hung[k].y));
            if (x < 0 || x >= int(w)) continue;
            bool open_side = true, any = false; for (int i = 0; i < p.width / 3; ++i) { bool clear = true; for (size_t q = l.layer + 1u; q < 6; ++q) for (const int home : mk2art::kTrunks[q]) if (const int a = home - shift[q], e = edge - l.side * i; home) clear &= e < a || e >= a + mk2art::kPlanes[q].width; open_side &= clear; any |= clear; }
            const uint8_t front = wood(g, x, y); size_t depth = 0; for (size_t q = 1; q < 6; ++q) if (front == mk2art::kPlanes[q].kind) depth = q;
            bool other = false; for (size_t n = 0; n < std::size(mk2art::kLanterns); ++n) { const auto& m = mk2art::kLanterns[n]; other |= n != k && std::abs(m.home - shift[m.layer] + (m.side > 0 ? mk2art::kPlanes[m.layer].width - 1 : 0) + int(std::lround(own.hung[n].x)) - x) < 24; }
            if (open_side) { ++seen; follow &= bright(night, x, y); if (depth <= l.layer) follow &= bright(trees, x, y); else if (!other) { ++hid; covered &= !bright(trees, x, y); } }
            if (!any && !other) { ++gone; out &= !bright(night, x, y); } }
    }
    check(found, "art: every plane of the Forest is where its trunks are drawn, in 16:9 and in 4:3"); check(still, "art: the Forest's lanterns do not look at the RAM's camera");
    check(seen > 20 && follow, "art: a lantern burns at its trunk's side, wherever the plane stands"); check(hid && covered, "art: a nearer trunk covers a lantern"); check(gone && out, "art: a lantern whose trunk's side is behind another is out");
}
// The Pit II's bottom: the fall drops the arena's palettes, and the spikes' own is its key.
void art_at_the_pits_bottom() {
    Board b; b.Mode(9); b.Palette(3, 0xffafc270, {0, 0x2108, 0x4210});
    for (size_t i = 512; i < 1024; ++i) b.video.vram[i] = i < 900 ? 0x0302 : 0x0301;
    mk2::Scanout off(true), on(true); on.stages = 1u << (unsigned(mk2art::Stage::pit2) - 1); b.Frame(off); b.Frame(on);
    check(on.presentation() != off.presentation() && on.pixels() == off.pixels(), "art: the Pit II's bottom takes its look by the spikes' palette");
}
// The scenery under a fighter (underlay and backdrop) is what the look gives there without him; he keeps his own colour. The
// Wasteland's floor starts from today's colour, a mountain's kind comes from its art's box; slot 0x20 is the arena's key.
// The Forest's floor (0xffa0) is drawn by the round, without the scenery's mark: his own draw's pen tells what lies under him.
void art_under_a_fighter() {
    for (const bool wide : {false, true}) for (const uint32_t palette : {0xffaba700u, 0xffaba3c0u, 0xffa0aca0u}) {
        const bool marked = palette != 0xffa0aca0u; std::array<std::vector<uint32_t>, 2> plain; std::array<uint32_t, 2> shown{}, under{}, behind{};
        for (const bool fighter : {false, true}) for (const bool on : {false, true}) {
            Board b(wide ? 250 : 52); b.video.look_graphics = &kGraphics; b.video.EnableFighters();
            b.Palette(0x20, marked ? 0xffaba3c0 : 0xffabb2d0, {0, 0x2108}); b.Palette(0x21, palette, {0, 0x2108, 0x4210}); b.video.palette_ram[0x103] = 0x7c00;
            for (size_t i = 1024; i < 1536; ++i) b.video.vram[i] = 0x2102;
            if (marked) b.video.CopyBackdrop(1024, 512, true);
            b.video.shapes[0].push_back({int16_t(480), uint16_t(0), uint8_t(5), false, false});
            constexpr uint32_t slot = 0x0102d6f0; b.video.BindFighter(slot); auto& dma = b.video.dma_registers;
            dma[4] = dma[17] = 510; dma[5] = dma[12] = dma[13] = 2; dma[6] = dma[7] = 1; dma[9] = 3; b.video.dma_palette = 0x0100;
            if (fighter) b.video.StartDma(0x800c, b.board, {}, false, b.video.FighterGeneration(slot));
            mk2::Scanout s(true); if (wide) s.EnableWidePresentation(); if (on) s.stages = mk2art::kAll; b.Frame(s, 0x20);
            const auto& f = wide ? s.wide_fighter_frame() : s.fighter_frame(); const auto& p = wide ? s.wide_presentation() : s.presentation();
            if (!fighter) { plain[on] = p; continue; }
            const size_t at = size_t(std::find(f.covered.begin(), f.covered.end(), 1) - f.covered.begin());
            check(f.serial && at < p.size() && (p[at] & 0xffffff) == (mk2::ExpandRgb555(0x7c00) & 0xffffff), "art: a fighter keeps his own colour");
            if (at >= p.size()) return;
            shown[on] = plain[on][at] & 0xffffff; under[on] = f.underlay[at]; behind[on] = marked ? f.backdrop.at(at) : 0;
        }
        check(shown[1] != shown[0] && under == shown && (!marked || behind[1] == (mk5stage::scenery | shown[1])), "art: the scenery under a fighter takes the look");
    }
}
// What lies under a fighter or his shadow is the last scenery drawn there, whatever is drawn beside it or over it since: a shadow
// next to a trunk is no trunk (24/12, the Forest).
void beneath_a_shadow() {
    Board b; b.video.EnableFighters(); auto& dma = b.video.dma_registers; const auto at = [](unsigned x) { return size_t(2) * 512 + x; };
    const auto draw = [&](unsigned x, unsigned slot, uint16_t pen) { dma[4] = dma[17] = uint16_t(x); dma[5] = dma[12] = dma[13] = 2; dma[6] = dma[7] = 1; dma[9] = pen; b.video.dma_palette = uint16_t(slot << 8); b.video.StartDma(0x800c, b.board, {}); };
    b.video.scenery_known = true; b.video.scenery_slots.fill(false); b.video.scenery_slots[0x21] = b.video.scenery_slots[0x22] = true;
    draw(100, 0x21, 3); draw(101, 0x22, 5); draw(100, 0x05, 1);   // the floor, a trunk beside it, the shadow on the floor
    check((b.video.vram[at(100)] & 0x7fff) == 0x0501 && (b.video.Beneath(at(100)) & 0x7fff) == 0x2103 && (b.video.Beneath(at(101)) & 0x7fff) == 0x2205, "art: under a shadow lies the floor it was drawn over");
    draw(100, 0x22, 6); check((b.video.Beneath(at(100)) & 0x7fff) == 0x2206, "art: scenery drawn over it later is the scenery there");
}
// The floor's blood of the stages the window paints: a splash is a mound of liquid in the colours' high byte, deeper where two lie.
void floor_blood() {
    std::vector<uint8_t> dot(20 * 6, 1); const mk5gore::Stamp stamp(dot.data(), 20, 6); constexpr unsigned w = 80, h = 40;
    std::vector<uint32_t> none(w * h, 0xff123456u), one = none, two = none, part = none, edge = none; const mk5gore::Stain s{30, 20, false, 0, 256};
    mk5gore::Pour(none, w, h, {}, &stamp); mk5gore::Pour(one, w, h, {s}, &stamp); mk5gore::Pour(two, w, h, {s, s}, &stamp);
    auto half = s; half.part = 128; mk5gore::Pour(part, w, h, {half}, &stamp); auto out = s; out.x = -15; out.y = 36; mk5gore::Pour(edge, w, h, {out}, &stamp);
    const auto depth = [&](const std::vector<uint32_t>& p, unsigned x, unsigned y) { return p[y * w + x] >> 24; };
    check(std::all_of(none.begin(), none.end(), [](uint32_t c) { return c == 0x123456u; }), "blood: a dry floor holds none");
    check(std::all_of(one.begin(), one.end(), [](uint32_t c) { return (c & 0xffffff) == 0x123456u; }), "blood: the scenery's colours stay");
    check(depth(one, 40, 23) > 90 && depth(one, 30, 23) < depth(one, 40, 23) && depth(one, 60, 23) < 14 && depth(one, 5, 5) == 0, "blood: a mound that thins out");
    check(depth(two, 40, 23) == std::min(255u, 2 * depth(one, 40, 23)) && depth(part, 40, 23) == depth(one, 40, 23) / 2, "blood: two lie deeper, one half fallen shallower");
    check(depth(edge, 0, 39) > 0, "blood: a splash across the picture's corner");
}
// In the scanout: off, not a pixel differs; on, the arena's scenery takes it over the presentation alone.
void art_in_the_scanout() {
    for (const bool wide : {false, true}) {
        Board b(wide ? 250 : 52); b.video.look_graphics = &kGraphics;
        b.Palette(0x21, 0xffaba3c0, {0, 0x2108, 0x4210}); for (size_t i = 512; i < 1024; ++i) b.video.vram[i] = 0x2102;
        if (wide) {   // the whole line drawn in the layer too: its margins are the layer's
            constexpr size_t W = mk5wide::kLayerWidth; b.video.EnableWide(); std::fill_n(b.video.wide.pens.begin() + W, W, uint16_t(0x2102));
            b.video.wide.Draw(mk5wide::Kind::shadow, 0, int(W)); for (size_t c = 0; c < W; ++c) b.video.wide.Stamp(W + c);
        }
        mk2::Scanout off(true), on(true), none(true); on.stages = mk2art::kAll; none.stages = mk2art::kAll & ~(1u << (unsigned(mk2art::Stage::wasteland) - 1));
        for (auto* s : {&off, &on, &none}) { if (wide) s->EnableWidePresentation(); b.Frame(*s); }
        const auto shown = [&](const mk2::Scanout& s) { return wide ? s.wide_presentation() : s.presentation(); };
        check(shown(none) == shown(off) && on.pixels() == off.pixels(), "art: another arena's bit, and the arcade's own frame, change nothing");
        check(shown(on).front() != shown(off).front() && shown(on).back() != shown(off).back() && shown(on)[shown(on).size() / 2] != shown(off)[shown(off).size() / 2],
              "art: the Wasteland's bit gives its look, the margins too");
    }
}
}

int main() {
    try { pit2_moon(); pit2_glow(); sky_follows_the_key(); fight_modes_only(); wide_margin_takes_the_look(); fighter_over_the_moon(); round3_pens(); art_scenes(); art_floor_row(); art_held_page(); art_named(); continue_doors(); between_rounds(); kahns_end_colour(); old_light_under_the_art(); art_shapes(); art_lights(); art_in_the_scanout(); art_under_a_fighter(); art_at_the_pits_bottom(); beneath_a_shadow(); floor_blood(); }
    catch (const std::exception& e) { std::cerr << "FAIL: " << e.what() << '\n'; return 1; }
    if (failures) return 1;
    std::cout << "mk2 stage looks: ok\n";
    return 0;
}
