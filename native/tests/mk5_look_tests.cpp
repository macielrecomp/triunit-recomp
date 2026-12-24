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
    // The Throne Room in old blood (18/12): the same mountains' palette is its panes, graded dark brown from their tone; the
    // window sky is the blood gradient; the room's palettes take the old-blood map; a fighter's pen and the Original do not.
    Rig t(program, graphics, true, 0xffea6dc0); t.Present();
    const float pane = mk5look::Luma(mk5look::Apply(mk5look::kPane, mountain, 1)) / 40;
    check(t.screen->look.Of(kMountain) == mk5look::kGlass && t.At(0, kRows - 1) == mk5look::Pack(30 * pane, 5 * pane, 8 * pane) &&
          t.At(0, 0) == mk5look::Gradient(mk5look::kBloodSky, 0, kRows, 1), "looks: the Throne Room's panes and blood sky");
    Rig w(program, graphics, true, 0xffea6dc0), wo(program, graphics, false, 0xffea6dc0);
    w.Hold(kMountainSlot, 0xffe91ff0); wo.Hold(kMountainSlot, 0xffe91ff0); w.Present(); wo.Present();   // the bottom rows: the wall
    const uint32_t wall = expand(w.memory.palette[kMountain]);
    check(w.screen->look.Of(kMountain) == mk5look::kRoom && wall && w.At(0, kRows - 1) == mk5look::OldBlood(wall, 1) && w.At(0, kRows - 1) != wall &&
          w.At(40, kRows - 1) == expand(0x7c00), "looks: the Throne's room in old blood, a fighter untouched");
    negative(wo.At(0, kRows - 1) == wall, "the Original's Throne Room graded");
    check(mk5look::OldBlood(0xc80000, 1) == mk5look::Pack(200.f / 255 * 122, 200.f / 255 * 8, 200.f / 255 * 16) && mk5look::OldBlood(0, 1) == 0 &&
          mk5look::OldBlood(0, 0) == 0 && mk5look::OldBlood(0x646464, .5f) == mk5look::Pack(42 * std::pow(200 / 175.f, .35f), 42 * std::pow(200 / 175.f, .35f), 44 * std::pow(200 / 175.f, .35f)),
          "looks: old blood: a pure red to oxblood, black stays black, the stone's contrast from the unfaded light");
    for (unsigned k = 0; k < 256; ++k) w.memory.palette[kMountainSlot * 256 + k] = 0;
    w.Present();
    check(w.At(0, kRows - 1) == 0, "looks: the Throne's room faded to black stays black");
    check(w.screen->look.Booked(0xffe93850, 5) == mk5look::kRoom && w.screen->look.Booked(0xffe9bf90, 5) == mk5look::kPlain &&
          w.screen->look.Booked(0xffe9f870, 5) == mk5look::kPlain, "looks: a booked pen's class by the palette the layer booked");
    // Looks by place. A box's art column and row, unflipped and flipped (the column wraps at VRAM's 512).
    const mk5look::Box plain{-4, 300, 24, 60, mk5look::kChainArt, false, false}, flipped{-4, 300, 24, 60, mk5look::kChainArt, true, true};
    check(plain.Col(508) == 0 && plain.Col(19) == 23 && plain.Col(20) == -1 && flipped.Col(508) == 23 && plain.Row(300) == 0 && flipped.Row(300) == 59 &&
          plain.Row(299) == -1 && plain.Row(360) == -1, "looks: a box's art column and row, flips and wrap");
    // The Pit and the Warrior Shrine under the brick moon (18/12). By hand: the sky at a distance from the moon's centre
    // (exp, where the product reads a table: a level apart at most), the moon's body. The frame: the sky above, the clouds
    // below, single pens set by the cases; the moon's centre at frame (48, 6.5).
    constexpr unsigned kMoonSlot = 6, kHillSlot = 7; constexpr float kMoonY = 6.5f;
    constexpr uint16_t kMoonPen = kMoonSlot << 8 | 4, kRockPen = kHillSlot << 8 | 4, kHillSkyPen = kHillSlot << 8 | 13;
    const auto near1 = [](uint32_t x, uint32_t y) { for (unsigned k = 0; k < 24; k += 8) if (std::abs(int(x >> k & 255) - int(y >> k & 255)) > 1) return false; return true; };
    const auto pack = [](mk5look::Rgb c) { return mk5look::Pack(c.r, c.g, c.b); };
    const auto blend = [](mk5look::Rgb from, mk5look::Rgb to, float w) { return mk5look::Rgb{from.r + (to.r - from.r) * w, from.g + (to.g - from.g) * w, from.b + (to.b - from.b) * w}; };
    const auto rgb = [](uint32_t c) { return mk5look::Rgb{float(c >> 16 & 255), float(c >> 8 & 255), float(c & 255)}; };
    const auto dist = [&](int x, unsigned y, int cx = 48) { const float dx = float(x - cx), dy = float(y) - kMoonY; return std::sqrt(dx * dx + dy * dy); };
    const auto lit = [](uint32_t far, float d, bool pit) {   // looks.py's lit sky; pit2.py's glare and far dimming
        const float t = std::max(d - 36.6f, 0.f), lift = pit ? 1 + .25f * std::clamp(1 - d / 300, 0.f, 1.f) : 1, flare = pit ? std::exp(-t / 80) : 0;
        const float glow = pit ? .13f * std::exp(-t / 4) + .05f * std::exp(-t / 26) : .16f * std::exp(-t / 3) + .05f * std::exp(-t / 12);
        return mk5look::Rgb{float(far >> 16 & 255) * lift + 36 * flare + 255 * glow, float(far >> 8 & 255) * lift + 4 * flare + 255 * glow * 76 / 188,
                            float(far & 255) * lift + 6 * flare + 255 * glow * 50 / 188};
    };
    const auto body = [](float tone, float d) { const float q = std::min(d / 36.6f, 1.f); return mk5look::Ramp(mk5look::kBrick, tone, 1 - .45f * q * q * q); };
    const auto wine = [](unsigned y) { return mk5look::Gradient(mk5look::kWine, y, kRows, .8f); };
    const auto moon_rig = [&](Rig& r, int left) {
        r.Hold(kMoonSlot, 0xffea9120); r.Hold(kHillSlot, 0xffea9940);
        const auto put = [&](unsigned x, unsigned y, uint16_t pen) { r.memory.vram[(kTop + y) * 512 + kLeft + x] = pen; };
        put(48, 7, kMoonPen); put(74, 32, kMoonPen); put(75, 33, kMoonPen); put(5, 38, kRockPen); put(6, 38, kHillSkyPen);
        r.video->look_boxes[0] = {mk5look::Box{int16_t(kLeft + left), uint16_t(kTop - 30), 77, 74, mk5look::kMoonArt, false, false}};
    };
    // Every pixel of a moonlit frame, the arcade's and the wide one, is Frame::Place without the scanout's shortcuts (no
    // remembered row, no direct neighbours, no reach): the wide frame's arcade columns are the arcade frame's, but a
    // sky's or a cloud's under a moved window.
    const auto exact = [&](Rig& r) {
        constexpr unsigned W = Mk5Scanout::kWideWidth; constexpr int kMargin = int(W - kWidth) / 2;
        r.Present();
        const mk5look::Frame& f = r.screen->look; const auto& layer = r.video->wide; const int shift = layer.page_shift[0]; const mk5look::Lit none;
        const auto vram = [&](unsigned at, unsigned on) { return ((at - kLeft) & 511) >= kWidth ? uint16_t(0) : uint16_t(r.memory.vram[(size_t(on & 511) << 9) | (at & 511)]); };
        const auto pens = [&](unsigned at, unsigned on) { return at < W && on < 512 ? layer.pens[size_t(on) * W + at] : uint16_t(0); };
        std::vector<mk5look::Box> boxes;
        for (unsigned y = 0; y < kRows; ++y) {
            f.Near(r.video->look_boxes[0], kTop + y, kLeft, boxes);
            const auto place = [&](uint16_t pen, unsigned column, int x, const auto& pen_at) {
                const uint32_t rgb = f.Pen(pen, expand(r.memory.palette[pen]), y);
                return boxes.empty() ? rgb : f.Place(pen, rgb, column, kTop + y, x, y, boxes, none, pen_at, mk5look::AtEdge);
            };
            for (unsigned x = 0; x < kWidth; ++x) if (r.At(x, y) != place(uint16_t(r.memory.vram[(kTop + y) * 512 + kLeft + x]), kLeft + x, int(x), vram)) return false;
            for (unsigned x = 0; x < W; ++x) {
                const int hud = int(x) - kMargin, column = hud + shift; const uint16_t pen = layer.pens[size_t(kTop + y) * W + x]; const mk5look::Class c = f.Of(pen);
                const bool arcade = column >= 0 && column < int(kWidth) && pen == r.memory.vram[(kTop + y) * 512 + kLeft + unsigned(column)] && !(shift && (c == mk5look::kSky || c == mk5look::kCloud));
                if ((r.screen->wide_presentation()[y * W + x] & 0xffffff) != (arcade ? r.At(unsigned(column), y) : place(pen, x, hud, pens))) return false;
            }
        }
        return true;
    };
    Rig p(program, graphics, true, 0xffe8c440), po(program, graphics, false, 0xffe8c440);
    p.Hold(kMountainSlot, 0xffea9530); po.Hold(kMountainSlot, 0xffea9530);   // the bottom rows: the Pit's clouds
    moon_rig(p, 10); p.Present(); po.Present();
    const uint32_t sky = expand(kSkyFull), cloud = expand(p.memory.palette[kMountain]), moon = expand(p.memory.palette[kMoonPen]), rock = expand(p.memory.palette[kRockPen]);
    const uint32_t plum = pack(mk5look::Ramp(mk5look::kPlum, std::clamp((mk5look::Luma(cloud) - 24) / 130, 0.f, 1.f), 1));
    const auto rim = [&](float d) { return pack(blend(rgb(plum), {214, 104, 84}, (.40f + .60f * std::clamp(1 - d / 260, 0.f, 1.f)) * .85f)); };
    const float tone = std::clamp((mk5look::Luma(moon) - 62) / 120, 0.f, 1.f);
    const mk5look::Frame& pf = p.screen->look;
    check(pf.arena == mk5look::Arena::pit && pf.Of(kSky) == mk5look::kSky && pf.Of(kMountain) == mk5look::kCloud && pf.Of(kMoonPen) == mk5look::kMoon &&
          pf.Of(kHillSkyPen) == mk5look::kSky && pf.Of(kRockPen) == mk5look::kRock && pf.Booked(0xffea9940, 4) == mk5look::kRock && pf.Booked(0xffea9940, 13) == mk5look::kSky,
          "looks: the Pit's classes, the far rocks the rest of the mountains' palette");
    check(near1(p.At(0, 0), pack(lit(wine(0), dist(0, 0), true))) && near1(p.At(0, 19), pack(lit(wine(19), dist(0, 19), true))) && !near1(p.At(0, 0), sky) &&
          near1(p.At(6, 38), pack(lit(wine(38), dist(6, 38), true))), "looks: the Pit's wine sky lit by the distance to the moon");
    check(near1(p.At(48, 7), pack(body(tone, dist(48, 7)))) && !near1(p.At(48, 7), moon) && near1(p.At(48, 0), pack(body(.45f, dist(48, 0)))),
          "looks: the moon's body through the brick ramp, the sky inside the disc its middle tone");
    const float limb = dist(74, 32), past = dist(75, 33);
    check(limb > 36.1f && limb < 37.1f && past > 37.1f &&
          near1(p.At(74, 32), pack(blend(lit(wine(32), limb, true), body(std::max(tone, .42f), limb), 37.1f - limb))) && near1(p.At(75, 33), pack(lit(wine(33), past, true))),
          "looks: a clean limb by coverage, a moon pen past it is sky");
    check(p.At(0, 25) == plum && plum != cloud && p.At(39, 30) == plum && p.At(40, 30) == expand(0x7c00) && near1(p.At(0, 20), rim(dist(0, 20))) &&
          near1(p.At(0, 21), rim(dist(0, 21))) && !near1(p.At(0, 20), plum) && p.At(0, 22) == plum, "looks: the clouds in plum, a lit rim two pixels from the sky only");
    const float stone = std::min(mk5look::Luma(rock) / 90, 1.3f);
    check(p.At(5, 38) == mk5look::Pack(52 * stone, 12 * stone, 30 * stone) && rock, "looks: the Pit's far rocks");
    negative(po.At(0, 0) == sky && po.At(0, 25) == cloud, "the Original's Pit under the new moon");
    // Widescreen: the light is measured from the column a pixel shows at, in the margins too and with the window moved
    // (the arcade frame's sky would come from another column); the rim's neighbours are the wide frame's.
    {
        p.video->wide.Enable(p.memory.vram, false); p.screen->EnableWidePresentation(*p.video);
        constexpr unsigned W = Mk5Scanout::kWideWidth; constexpr int kMargin = int(W - kWidth) / 2;
        for (unsigned y = 0; y < kRows; ++y) for (unsigned x = 0; x < W; ++x) {
            const size_t at = size_t(kTop + y) * W + x; p.video->wide.pens[at] = y < kRows / 2 ? kSky : kMountain; p.video->wide.written[at] = 1;
        }
        const auto wide = [&](int hud, unsigned y) { return p.screen->wide_presentation()[y * W + unsigned(hud + kMargin)] & 0xffffff; };
        const auto skies = [&] {   // the sky pen: lit outside the disc, the body's middle tone inside (the arcade's right edge)
            for (const int hud : {-kMargin, -100, -1, 0, 10, 60, 79, 80, 200, int(W) - kMargin - 1}) {
                const float d = dist(hud, 0);
                if (!near1(wide(hud, 0), pack(d < 36 ? body(.45f, d) : lit(wine(0), d, true)))) return false;
            }
            return true;
        };
        p.Present();
        check(skies() && wide(0, 0) == p.At(0, 0), "looks: the wide frame's sky by the screen's column, the margins and the arcade's columns alike");
        check(near1(wide(-100, 20), rim(dist(-100, 20))) && wide(-100, 22) == plum && near1(wide(200, 21), rim(dist(200, 21))), "looks: the clouds' rim in the margins");
        p.video->wide.page_shift[0] = 8; p.Present();
        negative(!near1(wide(10, 0), p.At(18, 0)), "the moved window shows the arcade column's sky");
        check(p.screen->wide_shift() == 8 && skies() && near1(wide(10, 20), rim(dist(10, 20))) && wide(10, 22) == plum, "looks: with the window moved the sky and the rim stay the screen's");
        // The same frames pixel by pixel, one thing changed at a time (a remembered row has to forget each): the window back,
        // the sky's fade, the moon's, the moon's box moved, the window moved the other way.
        bool pit_exact = exact(p);
        p.video->wide.page_shift[0] = 0; pit_exact &= exact(p);
        p.memory.palette[kSky] = uint16_t((kSkyFull >> 1) & 0x3def); pit_exact &= exact(p);
        for (unsigned k = 0; k < 256; ++k) p.memory.palette[kMoonSlot * 256 + k] = uint16_t((p.memory.palette[kMoonSlot * 256 + k] >> 1) & 0x3def);
        pit_exact &= exact(p);
        p.video->look_boxes[0][0].left += 7; p.video->look_boxes[0][0].top += 3; pit_exact &= exact(p);
        p.video->wide.page_shift[0] = -8; pit_exact &= exact(p);
        check(pit_exact, "looks: every pixel of the Pit's frames is Place's, through fades, a moved moon and a moved window");
        p.Hold(kMoonSlot, 0xffea9120); p.memory.palette[kSky] = kSkyFull; p.video->wide.page_shift[0] = 0;
    }
    p.video->look_boxes[0].clear(); p.Present();
    check(p.At(0, 0) == wine(0) && p.At(48, 7) == moon && p.At(0, 20) == plum, "looks: without the moon's box the far sky, the art's moon, no rim");
    moon_rig(p, 10);
    for (unsigned k = 0; k < 256; ++k) p.memory.palette[kMountainSlot * 256 + k] = p.memory.palette[kMoonSlot * 256 + k] = p.memory.palette[kHillSlot * 256 + k] = 0;
    p.memory.palette[kSky] = 0; p.Present();
    bool pit_black = true;
    for (unsigned y = 0; y < kRows; ++y) for (unsigned x = 0; x < kWidth; ++x) pit_black &= x == 40 || p.At(x, y) == 0;
    check(pit_black, "looks: the Pit faded to black stays black");
    // The Warrior Shrine: the same moon over the game's own sky, its glow short; the rest of the arena is the game's.
    Rig s(program, graphics, true, 0xffe81360);
    moon_rig(s, 40); s.Present();   // the moon's centre at frame (78, 6.5)
    check(s.screen->look.arena == mk5look::Arena::shrine && s.screen->look.Of(kHillSlot << 8 | 21) == mk5look::kSky && s.screen->look.Of(kRockPen) == mk5look::kPlain &&
          s.At(0, 0) == sky && near1(s.At(30, 0), pack(lit(sky, dist(30, 0, 78), false))) && !near1(s.At(30, 0), sky) && s.At(0, 30) == mountain && s.At(5, 38) == rock,
          "looks: the Shrine's sky is the game's, lit only near the moon");
    check(near1(s.At(78, 0), pack(body(.45f, dist(78, 0, 78)))) && dist(75, 33, 78) < 30 && near1(s.At(75, 33), pack(body(tone, dist(75, 33, 78)))), "looks: the Shrine's moon is the Pit's");
    {   // widescreen: the glow ends at its reach, by the column a pixel shows at with the window moved too
        s.video->wide.Enable(s.memory.vram, false); s.screen->EnableWidePresentation(*s.video);
        for (unsigned y = 0; y < kRows; ++y) for (unsigned x = 0; x < Mk5Scanout::kWideWidth; ++x) {
            const size_t at = size_t(kTop + y) * Mk5Scanout::kWideWidth + x; s.video->wide.pens[at] = y < kRows / 2 ? kSky : kMountain; s.video->wide.written[at] = 1;
        }
        bool shrine_exact = exact(s);
        s.video->wide.page_shift[0] = 8; shrine_exact &= exact(s);
        s.video->wide.page_shift[0] = -8; shrine_exact &= exact(s);
        check(shrine_exact, "looks: every pixel of the Shrine's frames is Place's, the window moved too");
    }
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
        for (const auto arena : {mk5look::Arena::courtyard, mk5look::Arena::palace, mk5look::Arena::pit, mk5look::Arena::throne, mk5look::Arena::lair, mk5look::Arena::shrine})
            for (int frame = 0; frame < 2; ++frame) {
                mk5look::Frame f; f.arena = arena; f.height = kRows; f.sky = frame ? .5f : 1.f;
                for (size_t k = 0; k < std::size(mk5look::kRules); ++k)
                    if (mk5look::kRules[k].arena == arena) { f.rule[k] = uint8_t(k + 1); f.fade[k] = frame ? .25f : .75f; }
                memo.Begin();
                for (unsigned row : {0u, kRows / 2, kRows - 1u, 0u}) for (uint32_t pen = 0; pen < 0x10000; ++pen)
                    for (const uint32_t rgb : {expand(uint16_t(pen & 0x7fff)), 0x00406080u}) same &= memo.Pen(f, uint16_t(pen), rgb, row) == f.Pen(uint16_t(pen), rgb, row);
            }
        check(same, "looks: the per-pen memo equals Frame::Pen for every pen, colour and row");
        // The booked pens' memo against Colour of Booked: one pen under each palette booked, dim, colour and row in turn.
        mk5look::BookedMemo booked; same = true;
        for (const auto arena : {mk5look::Arena::courtyard, mk5look::Arena::pit, mk5look::Arena::throne}) for (int frame = 0; frame < 2; ++frame) {
            mk5look::Frame f; f.arena = arena; f.height = kRows; f.sky = frame ? .5f : 1.f;
            booked.Begin();
            for (const auto& u : mk5look::kRules) for (const uint32_t held : {u.palette, 0xffe93850u}) for (const unsigned dim : {256u, 96u}) for (const unsigned row : {0u, kRows - 1u})
                for (uint32_t pen = 0x8000; pen < 0x8200; ++pen) for (const uint32_t rgb : {expand(uint16_t(pen & 0x7fff)), 0x00406080u})
                    same &= booked.Pen(f, uint16_t(pen), held, dim, rgb, row) == f.Colour(f.Booked(held, pen & 0xff), float(dim) / 256, rgb, row);
        }
        check(same, "looks: the booked pens' memo equals Colour of Booked for every pen, palette, dim, colour and row");
    }
    {   // the looks of 20/12 by place (mk5_art.hpp): only the scenery's kinds change; a fighter, a shadow stay; no arena of its own, nothing
        constexpr unsigned w = 40, h = 254; std::vector<uint32_t> shown(w * h, 0x00606060u), back(w * h, 0x80606060u), under(w * h, 0x00606060u); std::vector<uint8_t> mask(w * h);
        for (unsigned y = 0; y < h; ++y) for (unsigned x = 0; x < w; ++x) mask[y * w + x] = uint8_t(y >= 190 ? mk5art::kGround * 17 : y < 100 ? mk5art::kAir * 17 : mk5art::kSolid * 17);
        mask[200 * w + 5] = uint8_t(mk5art::kGround << 4); shown[200 * w + 5] = 0x00000000u; under[200 * w + 5] = 0x00000000u;   // a shadow over the floor
        mask[150 * w + 9] = uint8_t(mk5art::kSolid << 4); shown[150 * w + 9] = 0x00ff0000u;                                     // a fighter over the wall
        mk5art::Work work; mk5art::Frame none; const auto before = shown;
        mk5art::Apply(none, {shown.data(), back.data(), under.data(), nullptr, mask.data(), w, h, 0}, work);
        check(shown == before, "art: without an arena of 20/12 the frame is untouched");
        mk5art::Frame palace; palace.arena = mk5look::Arena::palace; palace.tick = 7;
        mk5art::Apply(palace, {shown.data(), back.data(), under.data(), nullptr, mask.data(), w, h, 0}, work);
        check(shown[200 * w + 5] == 0 && under[200 * w + 5] == 0 && shown[150 * w + 9] == 0x00ff0000u, "art: a shadow and a fighter keep their colours");
        check(under[150 * w + 9] == back[150 * w + 9] - 0x80000000u && shown[10 * w + 3] != before[10 * w + 3] && shown[220 * w + 3] != before[220 * w + 3] && (back[220 * w + 3] >> 31),
              "art: the scenery under a fighter and the frame's take the look; the backdrop keeps its flag");
    }
    {   // Test Your Might is known by its own pedestals, whoever plays: one fighter's palette stood for it once, and the others got the Warrior Shrine's painting
        const auto stage = [](mk5look::Arena look, uint32_t held) { return mk5art::Stage(look, [held](unsigned s) { return s == 9 ? held : 0u; }); };
        check(stage(mk5look::Arena::shrine, 0xffe97020) == mk5look::Arena::tym && stage(mk5look::Arena::shrine, 0xffea3560) == mk5look::Arena::shrine
              && stage(mk5look::Arena::pit, 0xffe97020) == mk5look::Arena::pit, "art: Test Your Might by its scenery, not by a fighter");
    }
    {   // the far walls by their landmarks, at places read off the game's own frames: in widescreen and in 4:3 they scroll at different paces
        constexpr unsigned h = 254; const auto frame = [](unsigned w, uint8_t wall, uint8_t gap, int row, std::vector<std::array<int, 2>> gaps) {
            std::vector<uint8_t> mask(w * h, uint8_t(wall * 17)); for (const auto& g : gaps) for (int y = row; y < row + 3; ++y) for (int x = g[0]; x < g[1]; ++x) mask[size_t(y) * w + size_t(x)] = uint8_t(gap * 17);
            return mask; };
        const auto parapet = [&](unsigned w, int world, std::vector<std::array<int, 2>> gaps) { const auto m = frame(w, mk5art::kColumn, mk5art::kSolid, 169, std::move(gaps)); const int off = int(534 - w) / 2;
            return mk5art::CourtyardParapet({nullptr, nullptr, nullptr, nullptr, m.data(), w, h, world + off}, 0) - off; };
        check(parapet(534, 238, {{27, 29}, {147, 181}, {214, 216}, {389, 391}, {424, 458}}) == -44 && parapet(400, 133, {{31, 33}, {151, 185}, {218, 220}, {393, 395}}) == -115, "art: the Courtyard's parapet by its gaps, not by the slits beside them");
        check(parapet(534, 366, {}) == 0 && parapet(400, 366, {}) == 0, "art: no gap in sight, the parapet where the camera puts it");
        const auto lair = [&](unsigned w, int world, int left) { const auto m = frame(w, mk5art::kBack, mk5art::kAir, 111, {{left, left + 187}}); const int off = int(534 - w) / 2;
            return mk5art::LairWall({nullptr, nullptr, nullptr, nullptr, m.data(), w, h, world + off}, 0) - off; };
        check(lair(534, 244, 139) == -139 && lair(400, 127, 162) == -229, "art: the Lair's back wall by its mouths");
    }
    {   // the scenery built anew: nothing shown from the frame the palettes go until one is whole and like the one before it
        constexpr size_t n = 400 * 254; const auto mask = [&](int air) { std::vector<uint8_t> m(n, uint8_t(mk5art::kGround * 17)); std::fill_n(m.begin(), n * size_t(air) / 100, uint8_t(mk5art::kAir * 17)); return m; };
        const auto run = [&](std::initializer_list<int> airs, mk5look::Arena arena = mk5look::Arena::lair) { mk5art::Rebuild r; r.from = 100; int kept = 0; uint64_t f = 99; for (int a : airs) { const auto m = mask(std::max(a, 0)); r.Frame(f++, arena, a < 0 ? nullptr : m.data(), n); if (r.keeping) ++kept; else if (f > 101) break; } return kept; };
        check(run({15, 15, 70, 15, 15, 15}) == 3, "art: a scene built in two frames is kept for three");
        check(run({15, 15, 15, 70, 70, 70, 15, 15, 15}) == 6, "art: a scene still bare is waited for");
        check(run({60, 60, 60, 60, 60, 60}, mk5look::Arena::pit) == 3, "art: the Pit's sky is no bare scene");
        check(run({15, -1, -1, -1, -1, -1}) == 3, "art: no painted stage, no more waiting");
        mk5art::Rebuild r; const auto m = mask(15); r.Frame(5, mk5look::Arena::lair, m.data(), n); check(!r.keeping, "art: a fight's own frames are all shown");
        // 4:3: the video's own mark of a fighter's shadow (kAir over the scenery, under the fighter's layer)
        std::vector<uint32_t> shown(n, 0u); std::vector<uint8_t> kinds(n, uint8_t(mk5art::kGround * 17)), covered(n, 0); kinds[n - 9] = uint8_t(mk5art::kGround << 4 | mk5art::kAir); covered[n - 9] = 1;
        mk5art::Frame f; f.arena = mk5look::Arena::lair; mk5art::Work work; mk5art::Hand(f, {shown.data(), shown.data(), nullptr, nullptr, kinds.data(), 400, 254, 372, covered.data()}, work);
        check(work.dressing.stage.kinds[n - 9] == (mk5art::kGround | mk5stage::kStageShadow) && work.dressing.stage.kinds[n - 8] == mk5art::kGround, "art: a fighter's shadow in 4:3 is the floor's");
    }
    {   // the Courtyard's floor by a row that crosses the frame: a small piece above it was the floor's for a frame (its palette's slot changed hands), and the scene jumped
        constexpr unsigned w = 534, h = 254; std::vector<uint32_t> shown(w * h, 0x00606060u); std::vector<uint8_t> mask(w * h, uint8_t(mk5art::kSolid * 17));
        for (unsigned y = 210; y < h; ++y) for (unsigned x = 0; x < w; ++x) mask[y * w + x] = uint8_t(mk5art::kGround * 17);
        const auto fall = [&](mk5look::Arena arena) { mk5art::Frame f; f.arena = arena; mk5art::Work work; mk5art::Hand(f, {shown.data(), nullptr, nullptr, nullptr, mask.data(), w, h, 366}, work); return work.dressing.stage.fall; };
        check(fall(mk5look::Arena::courtyard) == 5 && fall(mk5look::Arena::shrine) == 20, "art: the floor's row gives the frame's height");
        for (unsigned y = 160; y < 165; ++y) for (unsigned x = 4; x < 21; ++x) mask[y * w + x] = uint8_t(mk5art::kGround * 17);
        check(fall(mk5look::Arena::courtyard) == 5, "art: a small piece of the floor's kind does not move the Courtyard");
    }
    {   // every arena's, on a frame of every kind, wide and 4:3: a fighter and a shadow stay, the scenery changes; the game's black (its fades) stays
        // black, so no colour of the pass's own escapes them; and what a pass keeps from another arena or size changes nothing.
        mk5art::Work kept;
        for (const unsigned w : {534u, 400u}) for (const auto arena : {mk5look::Arena::shrine, mk5look::Arena::pit, mk5look::Arena::pitfloor, mk5look::Arena::throne, mk5look::Arena::lair, mk5look::Arena::tym}) {
            constexpr unsigned h = 254; const std::string name = "art: arena " + std::to_string(unsigned(arena)) + " at " + std::to_string(w) + ": ";
            std::vector<uint8_t> mask(w * h), covered(w * h);
            for (unsigned y = 0; y < h; ++y) for (unsigned x = 0; x < w; ++x) mask[y * w + x] = uint8_t(17 * (y >= 190 ? unsigned(mk5art::kGround) : 1 + (x / 9 + y / 7) % 15));
            const size_t shadow = 200 * w + 5, man = 235 * w + 209; mask[shadow] &= 0xf0; mask[man] &= 0xf0; covered[man] = 1;
            const auto run = [&](mk5art::Work& work, uint32_t rgb, float light, uint32_t tick) {
                mk5art::Frame f; f.arena = arena; f.cam = 500; f.wall = 480; f.tick = tick; f.fade = f.light = light;
                std::vector<uint32_t> shown(w * h, rgb), back(w * h, rgb | 0x80000000u), under(w * h, rgb); shown[shadow] = 0; shown[man] = 0x00ff0000u;
                mk5art::Apply(f, {shown.data(), back.data(), under.data(), nullptr, mask.data(), w, h, 500, covered.data()}, work);
                return std::array<std::vector<uint32_t>, 3>{shown, back, under};
            };
            const auto lit = run(kept, 0x00806858u, 1, 7), dark = run(kept, 0, 0, 7); mk5art::Work fresh;
            check(lit[0][shadow] == 0 && lit[0][man] == 0x00ff0000u && lit[2][man] == (lit[1][man] & 0xffffff) && lit[2][man] != 0x00806858u, (name + "a shadow and a fighter stay, the scenery under them changes").c_str());
            size_t changed = 0, bright = 0; for (size_t i = 0; i < lit[0].size(); ++i) { changed += lit[0][i] != 0x00806858u; bright += i != man && dark[0][i]; }
            check(changed > lit[0].size() * 95 / 100, (name + "the scenery takes the look").c_str()); check(!bright, (name + "a black frame stays black").c_str());
            check(run(fresh, 0x00806858u, 1, 7) == lit && run(kept, 0x00806858u, 1, 7) == lit, (name + "the same frame, whatever the pass kept").c_str());
            mk5art::Work one; mk5stage::RowWorkers::inside() = true; const auto alone = run(one, 0x00806858u, 1, 7); mk5stage::RowWorkers::inside() = false;
            check(alone == lit, (name + "one thread or the row workers, the same frame").c_str());
        }
    }
    {   // the Throne's wall followed by its own pixels: the RAM's scroll ahead by a frame or two, the frame rising, a fade in between
        constexpr unsigned w = 400, h = 254; mk5art::WallTrack track; bool follows = true;
        const int shown[] = {40, 40, 41, 43, 44, 46, 49, 50, 50, 50, 50, 50, 50}, ram[] = {40, 41, 43, 44, 46, 49, 50, 50, 50, 50, 50, 50, 50};
        for (size_t k = 0; k < std::size(shown); ++k) {
            const int dy = int(k) % 5; std::vector<uint32_t> frame(w * h); std::vector<uint8_t> mask(w * h, uint8_t(mk5art::kWall * 17));
            for (unsigned y = 0; y < h; ++y) for (unsigned x = 0; x < w; ++x) frame[y * w + x] = mk5art::Hash(x + unsigned(shown[k]), y - unsigned(dy)) & (k == 8 ? 0x070707u : 0xffffffu);
            follows &= mk5art::Follow({frame.data(), nullptr, nullptr, nullptr, mask.data(), w, h, 0}, track, dy, ram[k]) == shown[k];
        }
        check(follows, "art: the wall's place is the shown wall's, not the RAM's");
        std::vector<uint32_t> flat(w * h); std::vector<uint8_t> room(w * h, uint8_t(mk5art::kWall * 17)); for (unsigned y = 0; y < 90; ++y) std::fill_n(room.begin() + y * w + 100, 98, uint8_t(mk5art::kStatue * 17));
        check(mk5art::Follow({flat.data(), nullptr, nullptr, nullptr, room.data(), w, h, 0}, track, 0, 50) == 112, "art: the throne's block, where it shows, tells the wall's place");
        std::fill(room.begin(), room.end(), uint8_t(0));
        check(mk5art::Follow({flat.data(), nullptr, nullptr, nullptr, room.data(), w, h, 0}, track, 0, 53) == 115, "art: a frame with no wall takes the RAM's move");
        check(mk5art::Follow({flat.data(), nullptr, nullptr, nullptr, room.data(), w, h, 0}, track, 0, -100) == -100, "art: a cut takes the RAM's place");
    }
    std::cout << "PASS MK1 Remastered stage looks: " << checks << " checks, " << negatives << " negatives\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << "FAIL MK1 Remastered stage looks: " << e.what() << '\n';
    return 1;
}
