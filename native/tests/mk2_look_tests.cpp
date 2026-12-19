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
}

int main() {
    try { pit2_moon(); pit2_glow(); sky_follows_the_key(); fight_modes_only(); wide_margin_takes_the_look(); fighter_over_the_moon(); round3_pens(); }
    catch (const std::exception& e) { std::cerr << "FAIL: " << e.what() << '\n'; return 1; }
    if (failures) return 1;
    std::cout << "mk2 stage looks: ok\n";
    return 0;
}
