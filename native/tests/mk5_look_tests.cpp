// MK1 Remastered stage looks (mk5_look.hpp) through the scanout: a Courtyard frame (its key palette held, the sky pen,
// the mountains' palette, a fighter's slot) shows the sunset sky and the dusk mountains only on their pens; the Original
// raster stays the canonical one; a fade to black stays black; the sky follows its own fade, not the scenery's; the
// same palette is the Throne Room's panes under its key; no key, no look. Built with -fno-access-control (the scanline
// observer).
#include "mk5_scanout.hpp"
#include "mk5_live_video.hpp"
#include "mk5_widescreen.hpp"
#include "mk5_stage_bicubic.hpp"
#include <iostream>
#include <stdexcept>

namespace {
unsigned checks = 0, negatives = 0;
void need(bool c, const char* m) { if (!c) throw std::runtime_error(m); }
void check(bool c, const char* m) { need(c, m); ++checks; }
void negative(bool c, const char* m) { need(c, m); ++negatives; }
uint32_t expand(uint16_t c) { const auto e = [](unsigned v) { return (v << 3) | (v >> 2); }; return e(c >> 10 & 31) << 16 | e(c >> 5 & 31) << 8 | e(c & 31); }

constexpr unsigned kWidth = 80, kRows = 40, kLeft = 90, kTop = 100;
constexpr unsigned kKeySlot = 3, kSkySlot = 0, kMountainSlot = 5, kFighterSlot = 9;
constexpr uint16_t kSky = 0x003f, kMountain = kMountainSlot << 8 | 4, kFighter = kFighterSlot << 8 | 4, kSkyFull = 0x539f;

struct Rig {
    Mk5MemoryBuffers memory; ResetTrace cpu{}; Mk5IrqEpoch epoch{}; BootDiState di;
    std::unique_ptr<Mk5IrqController> irq; std::unique_ptr<Mk5LiveVideo> video; std::unique_ptr<Mk5Scanout> screen;
    const VerifiedMk5Program& program;
    uint16_t Rom(uint32_t bit) const { const size_t at = (bit - 0xff800000u) / 8; return uint16_t(program.bytes.at(at) | program.bytes.at(at + 1) << 8); }
    void Hold(unsigned slot, uint32_t palette) {   // the slot table entry (kPaletteTable) and the palette RAM loaded from the ROM
        const uint32_t entry = mk5widescreen::kPaletteTable + slot * mk5widescreen::kPaletteEntry;
        memory.ram[(entry - 0x01000000) / 16] = uint16_t(palette); memory.ram[(entry + 16 - 0x01000000) / 16] = uint16_t(palette >> 16);
        memory.ram[(entry + 0x20 - 0x01000000) / 16] = 1;
        const unsigned count = std::min(unsigned(Rom(palette)), 256u);
        for (unsigned k = 0; k < count; ++k) memory.palette[slot * 256 + k] = Rom(palette + 16 + 16 * k);
    }
    Rig(const VerifiedMk5Program& p, const VerifiedMk5GlyphBank& g, bool remastered, uint32_t key) : program(p) {
        cpu.a[15] = 0x01000200;
        auto& io = epoch.io;
        io[1] = 0; io[2] = io[3] = kWidth / 2; io[5] = 0; io[6] = uint16_t(kRows); io[7] = 288; io[8] = 0xe400; io[27] = kLeft / 2;
        epoch.quanta_to_next_scanline = 1;
        irq = std::make_unique<Mk5IrqController>(p, cpu, memory, epoch);
        if (remastered) video = std::make_unique<Mk5LiveVideo>(g, cpu, memory, *irq, di, &p);
        screen = std::make_unique<Mk5Scanout>(*irq, memory, video.get());
        if (key) Hold(kKeySlot, key);
        Hold(kSkySlot, 0xffe9f870); Hold(kMountainSlot, 0xffe848a0);
        memory.palette[kSky] = kSkyFull; memory.palette[kFighter] = 0x7c00;
        // Rows: the sky (top half), then mountains, a fighter's pen in one column.
        for (unsigned y = 0; y < kRows; ++y) for (unsigned x = 0; x < 512; ++x)
            memory.vram[(kTop + y) * 512 + x] = x == kLeft + 40 ? kFighter : y < kRows / 2 ? kSky : kMountain;
    }
    void Present() { for (unsigned v = 0; v <= kRows; ++v) irq->scanline_observer_(Mk5ScanlineEvent{v, uint16_t(v), uint16_t((kTop + v) << 4), false}, epoch.io); }
    uint32_t At(unsigned x, unsigned y) const { return screen->pixels()[y * kWidth + x] & 0xffffff; }
};
}

int main(int argc, char** argv) try {
    need(argc == 2, "pass the MK1 L5.0 ROM directory");
    const auto program = LoadMk5Program(argv[1]);
    const auto graphics = LoadMk5GlyphBank(argv[1]);
    Rig r(program, graphics, true, 0xffe854c0), o(program, graphics, false, 0xffe854c0), none(program, graphics, true, 0);
    r.Present(); o.Present(); none.Present();
    const uint32_t mountain = expand(r.memory.palette[kMountain]);
    bool canonical = true;
    for (unsigned y = 0; y < kRows; ++y) for (unsigned x = 0; x < kWidth; ++x)
        canonical &= o.At(x, y) == expand(o.memory.palette[o.memory.vram[(kTop + y) * 512 + kLeft + x]]);
    check(canonical, "looks: the Original raster is the palette's");
    check(none.screen->pixels() == o.screen->pixels(), "looks: without an arena's key the Remastered raster is the Original's");
    const mk5look::Frame& f = r.screen->look;
    check(f.arena == mk5look::Arena::courtyard && f.Of(kSky) == mk5look::kSky && f.Of(kMountain) == mk5look::kMountain && f.Of(kFighter) == mk5look::kPlain &&
          f.Of(kSkySlot << 8 | 62) == mk5look::kPlain && f.Of(0x8000 | kMountain) == mk5look::kPlain, "looks: the Courtyard's classes by slot palette and index");
    check(r.At(0, 0) == mk5look::Gradient(mk5look::kSunset, 0, kRows, 1) && r.At(0, kRows / 2 - 1) == mk5look::Gradient(mk5look::kSunset, kRows / 2 - 1, kRows, 1),
          "looks: the sky pen shows the sunset gradient by row");
    negative(r.At(0, 0) != expand(kSkyFull), "the sky kept the game's flat colour");
    check(r.At(0, kRows - 1) == mk5look::Apply(mk5look::kDusk, mountain, 1) && r.At(0, kRows - 1) != mountain, "looks: the mountains in dusk silhouette");
    check(r.At(40, 0) == expand(0x7c00) && r.At(40, kRows - 1) == expand(0x7c00), "looks: a fighter's pen is untouched");
    // The scenery dims, the sky does not (the game's own pace, FFC98CC0): the gradient stays full.
    for (unsigned k = 0; k < 256; ++k) r.memory.palette[kMountainSlot * 256 + k] = uint16_t((r.memory.palette[kMountainSlot * 256 + k] >> 1) & 0x3def);
    r.Present();
    check(r.At(0, 0) == mk5look::Gradient(mk5look::kSunset, 0, kRows, 1), "looks: the sky follows the sky pen's fade, not the scenery's");
    // The sky dims to half its light: the gradient dims with it; then the fade to black.
    r.memory.palette[kSky] = uint16_t((kSkyFull >> 1) & 0x3def); r.Present();
    const float half = float(mk5look::Sum(r.memory.palette[kSky])) / float(mk5look::Sum(kSkyFull));
    check(r.At(0, 0) == mk5look::Gradient(mk5look::kSunset, 0, kRows, half), "looks: the gradient dims with the sky pen");
    for (unsigned k = 0; k < 256; ++k) r.memory.palette[kMountainSlot * 256 + k] = 0;
    r.memory.palette[kSky] = 0; r.Present();
    bool black = true;
    for (unsigned y = 0; y < kRows; ++y) for (unsigned x = 0; x < kWidth; ++x) black &= x == 40 || r.At(x, y) == 0;
    check(black, "looks: a fade to black stays black");
    // Back to full: the sky's reference was kept (state), the gradient is full again.
    r.Hold(kMountainSlot, 0xffe848a0); r.memory.palette[kSky] = kSkyFull; r.Present();
    check(r.At(0, 0) == mk5look::Gradient(mk5look::kSunset, 0, kRows, 1), "looks: the sky comes back full");
    // The same mountains' palette is the Throne Room's panes under its key.
    Rig t(program, graphics, true, 0xffea6dc0); t.Present();
    check(t.screen->look.Of(kMountain) == mk5look::kGlass && t.At(0, kRows - 1) == mk5look::Apply(mk5look::kPane, mountain, 1) &&
          t.At(0, 0) == mk5look::Gradient(mk5look::kNight, 0, kRows, mk5look::Sum(kSkyFull) ? 1.f : 0.f), "looks: the Throne Room's panes and night sky");
    // Throne A's stars: the sky pen's scenery pixels carry the sky's fade (bits 24..30); at 4x they add light only on those
    // tiles, none on a fighter's (alpha 0xff), dimmed with the sky, the same field each time.
    for (unsigned y = 0; y < kRows; ++y) for (unsigned x = 0; x < 512; ++x)
        t.video->backdrop[(kTop + y) * 512 + x] = uint16_t(t.memory.vram[(kTop + y) * 512 + x] | Mk5LiveVideo::backdrop_owner);
    t.Present();
    const auto marks = t.screen->backdrop_pixels();
    check((marks[0] & mk5look::kStarFade) == 127u << 24 && (marks[0] & mk5stage::scenery) && !(marks[(kRows - 1) * kWidth] & mk5look::kStarFade),
          "looks: the Throne sky's pixels marked with its fade, the panes not");
    for (unsigned y = 0; y < kRows; ++y) for (unsigned x = 0; x < 512; ++x)
        r.video->backdrop[(kTop + y) * 512 + x] = uint16_t(r.memory.vram[(kTop + y) * 512 + x] | Mk5LiveVideo::backdrop_owner);
    r.Present();
    bool unmarked = !r.screen->backdrop_pixels().empty();
    for (const uint32_t m : r.screen->backdrop_pixels()) unmarked &= !(m & mk5look::kStarFade);
    check(unmarked, "looks: no star mark on the Courtyard's sky");
    const auto stars = [&](std::vector<uint32_t> b, std::vector<uint32_t> s) { mk5look::Stars4x(b, kWidth, kRows, s); return s; };
    const auto base = mk5stage::Bicubic4x(t.screen->pixels(), marks, kWidth, kRows);
    const auto lit = stars(marks, base);
    unsigned brighter = 0, most = 0; bool only_sky = true, gray = true;
    for (size_t i = 0; i < base.size(); ++i) {
        const unsigned add = (lit[i] & 255) - (base[i] & 255); brighter += add > 0; most = std::max(most, add);
        only_sky &= add == 0 || (i / (kWidth * 4)) < kRows * 2; gray &= (lit[i] >> 16 & 255) - (base[i] >> 16 & 255) == add || (lit[i] >> 16 & 255) == 255;
    }
    check(brighter > 0 && most > 40 && most < 110 && only_sky && gray && stars(marks, base) == lit, "looks: the stars at 4x on the sky only, gray, the same each time");
    auto halved = marks; for (auto& m : halved) if (m & mk5look::kStarFade) m = (m & ~mk5look::kStarFade) | 64u << 24;
    const auto dim = stars(halved, base); unsigned dim_most = 0;
    for (size_t i = 0; i < base.size(); ++i) dim_most = std::max(dim_most, (dim[i] & 255) - (base[i] & 255));
    check(dim_most * 2 <= most + 2 && dim_most * 2 + 2 >= most, "looks: the stars dim with the sky");
    auto covered = base; for (auto& p : covered) p |= 0xff000000u;
    negative(stars(marks, covered) == covered, "stars over a fighter's pixels");
    auto unowned = marks; for (auto& m : unowned) m &= ~mk5stage::scenery;
    negative(stars(unowned, base) == base, "stars on a pixel that is not scenery");
    // Looks by place. A box's art column and row, unflipped and flipped (the column wraps at VRAM's 512).
    const mk5look::Box plain{-4, 300, 24, 60, mk5look::kChainArt, false, false}, flipped{-4, 300, 24, 60, mk5look::kChainArt, true, true};
    check(plain.Col(508) == 0 && plain.Col(19) == 23 && plain.Col(20) == -1 && flipped.Col(508) == 23 && plain.Row(300) == 0 && flipped.Row(300) == 59 &&
          plain.Row(299) == -1 && plain.Row(360) == -1, "looks: a box's art column and row, flips and wrap");
    // The Pit: the sky near the moon's box takes the halo, the clouds near it are lit; far from it nothing changes.
    Rig p(program, graphics, true, 0xffe8c440);
    p.Hold(kMountainSlot, 0xffea9530);   // the bottom rows: the Pit's clouds
    const uint32_t sky = expand(kSkyFull), cloud = expand(p.memory.palette[kMountain]);
    auto& page = p.video->look_boxes[0];
    page = {mk5look::Box{int16_t(kLeft - 10), uint16_t(kTop), 77, 74, mk5look::kMoonArt, false, false}};
    p.Present();
    const auto halo = [&](unsigned x, unsigned y) {   // the sheet's B2 halo at a frame pixel, by hand
        const float dx = float(x + 10) - 38, dy = float(y) - 36.5f, d = std::sqrt(dx * dx + dy * dy);
        const float k = std::clamp(1 - (d - 37.5f) / 67.5f, 0.f, 1.f), a = d < 35.5f ? 0 : .3f * k * k;
        const auto m = [&](unsigned s, float t) { const float c = float(sky >> s & 255); return c + (t - c) * a; };
        return mk5look::Pack(m(16, 110), m(8, 130), m(0, 190));
    };
    check(p.screen->look.arena == mk5look::Arena::pit && p.At(0, 0) == halo(0, 0) && p.At(0, 0) != sky && p.At(79, 5) == halo(79, 5),
          "looks: the Pit's halo on the sky by the moon's box");
    check(p.At(30, 15) == sky, "looks: no halo inside the moon's disc");
    check(p.At(0, kRows - 1) != cloud && p.At(40, kRows - 1) == expand(0x7c00), "looks: the clouds near the moon lit, a fighter untouched");
    page = {mk5look::Box{300, uint16_t(kTop), 77, 74, mk5look::kMoonArt, false, false}}; p.Present();
    check(p.At(0, 0) == sky && p.At(0, kRows - 1) == cloud, "looks: beyond the halo's reach nothing changes");
    page.clear(); p.Present();
    negative(p.At(0, 0) == sky, "a halo without the moon's box");
    // The lair: the chain's dark pens inside the run's rectangle turn to blood, the rest of the art does not; the eyes'
    // glow lies on the tunnel's black around them and goes with their fade.
    Rig g(program, graphics, true, 0xffe953f0);
    constexpr unsigned kChainSlot = 6, kEyeSlot = 7, kBlackSlot = 8;
    g.Hold(kChainSlot, 0xffe945e0); g.Hold(kEyeSlot, 0xffeaa470); g.Hold(kBlackSlot, 0xffe94e10); g.memory.palette[kBlackSlot << 8] = 0;
    const uint16_t run = kChainSlot << 8 | 18, eye = kEyeSlot << 8 | 1, tunnel = kBlackSlot << 8;
    for (unsigned y = 0; y < kRows; ++y) for (unsigned x = 0; x < 512; ++x) g.memory.vram[(kTop + y) * 512 + x] = x < kLeft + 30 ? run : tunnel;
    g.memory.vram[(kTop + 20) * 512 + kLeft + 50] = eye;
    g.memory.palette[kFighterSlot << 8] = 0; g.memory.vram[(kTop + 21) * 512 + kLeft + 50] = kFighterSlot << 8;   // a fighter's black under the eye
    auto& lair = g.video->look_boxes[0];
    lair = {mk5look::Box{int16_t(kLeft), uint16_t(kTop - 16), 24, 60, mk5look::kChainArt, false, false},
            mk5look::Box{int16_t(kLeft + 50), uint16_t(kTop + 20), 1, 1, mk5look::kEyeArt, false, false}};
    g.Present();
    const uint32_t dark = expand(g.memory.palette[run]);
    const bool runs_dark = mk5look::Sum(g.memory.palette[run]) * 8 < 175 && (dark >> 16 & 255) >= (dark >> 8 & 255);
    check(runs_dark && g.At(7, 0) != dark && (g.At(7, 0) >> 16 & 255) > (g.At(7, 0) >> 8 & 255) && g.At(6, 0) == dark && g.At(22, 0) == dark && g.At(7, 35) == dark,
          "looks: the blood inside the run's rectangle only");
    const float fall = std::clamp(1.15f - float(30 - 16) / 40, .35f, 1.f), near = std::clamp(1.15f - 0.f / 40, .35f, 1.f);
    check(((g.At(7, 14) >> 16) & 255) < ((g.At(7, 0) >> 16) & 255) && fall < near, "looks: the blood fades down the run");
    check(g.At(51, 20) != 0 && g.At(53, 20) != 0 && g.At(54, 20) == 0 && g.At(60, 20) == 0 && (g.At(51, 20) >> 16 & 255) > (g.At(53, 20) >> 16 & 255),
          "looks: the eyes' glow on the black around them, shorter with distance");
    negative(g.At(50, 21) == 0, "the glow on a fighter's black");
    // Widescreen: a chain only the layer has (the shadow's draw at the lair's right end, VRAM without it) bleeds by its
    // layer box (Mk5LiveVideo::look_wide_boxes), in the margin's columns 2..25.
    g.video->wide.Enable(g.memory.vram, false); g.screen->EnableWidePresentation(*g.video);
    constexpr unsigned kLayerLeft = 2, W = Mk5Scanout::kWideWidth;
    for (unsigned y = 0; y < kRows; ++y) for (unsigned x = kLayerLeft; x < kLayerLeft + 24; ++x) {
        const size_t at = size_t(kTop + y) * W + x; g.video->wide.pens[at] = run; g.video->wide.written[at] = 1;
    }
    const auto wide = [&](unsigned x, unsigned y) { return g.screen->wide_presentation()[y * W + x] & 0xffffff; };
    g.Present();
    negative(wide(kLayerLeft + 7, 0) == dark, "a layer chain without its layer box");
    g.video->look_wide_boxes[0] = {mk5look::Box{int16_t(kLayerLeft), uint16_t(kTop - 16), 24, 60, mk5look::kChainArt, false, false}};
    g.Present();
    check(wide(kLayerLeft + 7, 0) == g.At(7, 0) && wide(kLayerLeft + 6, 0) == dark && wide(kLayerLeft + 22, 0) == dark && wide(kLayerLeft + 7, 35) == dark,
          "looks: the layer's chain bleeds inside its run's rectangle, as VRAM's");
    for (unsigned k = 0; k < 256; ++k) g.memory.palette[kEyeSlot * 256 + k] = g.memory.palette[kChainSlot * 256 + k] = 0;
    g.Present();
    bool lair_black = true;
    for (unsigned y = 0; y < kRows; ++y) for (unsigned x = 0; x < kWidth; ++x) lair_black &= g.At(x, y) == 0;
    check(lair_black, "looks: the lair faded to black stays black");
    // The memo (mk5look::Memo, the scanout's cache) gives Frame::Pen for every pen, live colour and row, in each arena with
    // its rules, over two frames whose sky and fades differ.
    {
        mk5look::Memo memo; bool same = true;
        for (const auto arena : {mk5look::Arena::courtyard, mk5look::Arena::palace, mk5look::Arena::pit, mk5look::Arena::throne, mk5look::Arena::lair})
            for (int frame = 0; frame < 2; ++frame) {
                mk5look::Frame f; f.arena = arena; f.height = kRows; f.sky = frame ? .5f : 1.f;
                for (size_t k = 0; k < std::size(mk5look::kRules); ++k)
                    if (mk5look::kRules[k].arena == arena) { f.rule[k] = uint8_t(k + 1); f.fade[k] = frame ? .25f : .75f; }
                memo.Begin();
                for (unsigned row : {0u, kRows / 2, kRows - 1u, 0u}) for (uint32_t pen = 0; pen < 0x10000; ++pen)
                    for (const uint32_t rgb : {expand(uint16_t(pen & 0x7fff)), 0x00406080u}) same &= memo.Pen(f, uint16_t(pen), rgb, row) == f.Pen(uint16_t(pen), rgb, row);
            }
        check(same, "looks: the per-pen memo equals Frame::Pen for every pen, colour and row");
    }
    std::cout << "PASS MK1 Remastered stage looks: " << checks << " checks, " << negatives << " negatives\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << "FAIL MK1 Remastered stage looks: " << e.what() << '\n';
    return 1;
}
