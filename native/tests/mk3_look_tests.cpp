// MK3's Remastered stage looks (mk5_look23.hpp) in the scanout: a frame's arena from the palette slots, the looks on what
// the window shows only (the arcade frame and the Original edition untouched), per frame row, the graveyard's lift and its
// sky following its brightest pen, the fighters' underlay, the wide frame's margins (soft ones mixed after the look).
// Invented colours on the remaster tests' rig, no ROM byte.
#include "../mk3/mk3_remaster_tests.hpp"
#include "../mk3/mk3_widescreen.hpp"
#include <cstdlib>
#include <map>

namespace {
using namespace mk3remaster_tests;
using namespace mk5look23;

// The slots' ROM palettes as the look reads them: a palette at `pointer` (count, then its colours) held by `slot`, with the
// palette RAM at full light.
struct Book {
    std::map<uint32_t, uint16_t> rom;
    std::array<uint32_t, 128> slots{};
    void Palette(Rig& r, unsigned slot, uint32_t pointer, const std::vector<uint16_t>& colours) {
        rom[pointer] = uint16_t(colours.size());
        for (size_t k = 0; k < colours.size(); ++k) { rom[pointer + 16 + 16 * uint32_t(k)] = colours[k]; r.palette[slot * 256 + k] = colours[k]; }
        slots[slot] = pointer;
    }
    void Attach(Scanout& s) {
        s.look_slot = [this](unsigned slot) { return slot < slots.size() ? slots[slot] : 0u; };
        s.look_rom = [this](uint32_t bit) { const auto it = rom.find(bit); return it == rom.end() ? uint16_t(0) : it->second; };
    }
};
std::vector<uint16_t> Clear(uint16_t sky) { std::vector<uint16_t> c(64, 0x0421); c[63] = sky; return c; }   // slot 0: index 63 is the flat sky
constexpr unsigned kH = Scanout::kFrameHeight;

// A scenery plane of pen 003f over the visible area, its ground (pen 0001, rows kGround..) unless blank, a fighter (slot 2)
// over part of it.
constexpr int kGround = 180;
void Sky(Rig& r, bool fighter, bool blank = false) {
    std::fill(r.gfx.begin(), r.gfx.end(), uint8_t(63));
    if (!blank) std::fill(r.gfx.begin() + kGround * Scanout::kFrameWidth, r.gfx.begin() + Scanout::kFrameHeight * Scanout::kFrameWidth, uint8_t(1));
    r.Slot(0, kFighter);
    r.Queued(0x0105db70, kPlaneScroll); r.Draw(0, 0, Scanout::kFrameWidth, Scanout::kFrameHeight, 0x0000, 0);
    if (fighter) { r.Queued(kWorld, kWorldScroll, kFighter); r.Draw(100, 60, 40, 80, 0x0200, 0x40000); }
}
bool Row(const std::vector<uint32_t>& v, int y, uint32_t rgb) {
    for (int x = 0; x < Scanout::kFrameWidth; ++x) if ((v[At(x, y)] & 0xffffff) != rgb) return false;
    return true;
}
uint64_t Flagged(const Scanout& s) {   // flagged backdrop pixels whose colour is not the shown one (the preview's `mismatched`)
    uint64_t n = 0;
    for (size_t i = 0; i < s.frame.size(); ++i) n += (s.backdrop[i] & Scanout::kSceneryRgb) && (s.backdrop[i] & 0xffffff) != s.presentation[i];
    return n;
}

void Street() {
    Rig r; Book k; Sky(r, true);
    k.Palette(r, 0, kClear3, Clear(0)); k.Palette(r, 1, 0xffc3a030, {0x7fff});
    Scanout plain, looked; plain.layers = &r.layers; looked.layers = &r.layers;
    k.Attach(looked); r.Render(looked);
    Rig r2; Sky(r2, true); r2.palette = r.palette; plain.layers = &r2.layers; r2.Render(plain);
    Check(plain.frame == looked.frame && plain.pens == looked.pens, "street: the arcade frame and pens are the same with the look");
    Check(plain.presentation == plain.frame, "street: no look without its hooks (the Original's colours)");
    bool rows = true;   // rows clear of the fighter (60..139)
    for (const int y : {0, 40, 150, kGround - 1}) rows &= Row(looked.presentation, y, mk5look::Gradient(kCrimson, unsigned(y), kH, 1));
    Check(rows && looked.presentation[At(0, 0)] != looked.presentation[At(0, kGround - 1)] && Row(looked.presentation, 200, Scanout::Rgb(0x0421)),
          "street: the black sky is the crimson gradient, row by row; the ground is the arcade's");
    Check(looked.look_arena == uint8_t(Look::street) && Flagged(looked) == 0 && (looked.backdrop[At(5, 5)] & Scanout::kSceneryRgb),
          "street: the flagged backdrop shows the look");
    Check(looked.fighters.serial && looked.FighterMismatched() == 0 && (looked.fighters.underlay[At(110, 70)] & 0xffffff) == mk5look::Gradient(kCrimson, 70, kH, 1),
          "street: the fighters' underlay takes the look; layers over it rebuild the shown frame");
    auto bad = looked; for (size_t i = 0; i < bad.fighters.underlay.size(); ++i) bad.fighters.underlay[i] = bad.frame[i];
    Negative(bad.FighterMismatched() != 0, "street: an underlay without the look");
    // The key palette faded: the black sky follows it, down to black.
    for (const uint16_t live : {uint16_t(0x3def), uint16_t(0)}) {
        r.palette[0x100] = live; r.Render(looked);
        const float f = float(mk5look::Sum(live)) / float(mk5look::Sum(0x7fff));
        Check(Row(looked.presentation, 10, mk5look::Gradient(kCrimson, 10, kH, f)), live ? "street: the sky dims with the key" : "street: the sky goes black with the key");
    }
    // No key palette in any slot: no look.
    Rig n; Book none; Sky(n, false); none.Palette(n, 0, kClear3, Clear(0)); Scanout s; s.layers = &n.layers; none.Attach(s); n.Render(s);
    Check(s.presentation == s.frame && s.look_arena == 0, "no key palette: the arcade's colours");
}

void Graveyard() {
    Rig r; Book k; Sky(r, false);
    std::vector<uint16_t> moon(64, 0x0004); moon[1] = 0x5294; moon[57] = 0x0008;
    k.Palette(r, 0, kClear3, Clear(0x0004)); k.Palette(r, 1, 0xffcc9710, moon);
    r.dma.vram[size_t(20) * 512 + 10] = 0x0101; r.dma.vram[size_t(20) * 512 + 11] = 0x0139;
    Scanout s; s.layers = &r.layers; k.Attach(s); r.Render(s);
    const float blue = 33;   // the flat sky's full blue
    Check(s.presentation[At(10, 20)] == mk5look::Apply(kBloodMoon, Scanout::Rgb(0x5294), 1), "graveyard: the moon tinted");
    Check(s.presentation[At(11, 20)] == Lift(kGraveWine, Scanout::Rgb(0x0008), 1, blue, 20, kH), "graveyard: the halo lifted over the wine sky");
    Check(Row(s.presentation, 100, mk5look::Gradient(kGraveWine, 100, kH, 1)), "graveyard: the flat sky is the wine gradient");
    // The sky dimmed: it follows its brightest pen since the arena came (state); a scanout that never saw it lit does not.
    r.palette[0x003f] = 0x0002; r.Render(s);
    const uint32_t dim = Lift(kGraveWine, Scanout::Rgb(0x0002), .5f, blue, 100, kH);
    Check(s.look_sky == 0x0004 && Row(s.presentation, 100, dim), "graveyard: the dimmed sky follows its brightest pen");
    Scanout fresh; fresh.layers = &r.layers; k.Attach(fresh); r.Render(fresh);
    Negative(!Row(fresh.presentation, 100, dim), "graveyard: the dimmed sky without the brightest pen kept");
}

// A round's opening: the whole screen pen 003f in the sky's full colour, the key palette lit. It shows the arcade's
// colours (the street's would be crimson) but keeps the sky's full colour for the fade-in that follows.
void Opening() {
    Rig r; Book k; Sky(r, false, true);
    k.Palette(r, 0, kClear3, Clear(0)); k.Palette(r, 1, 0xffc3a030, {0x7fff});
    Scanout s; s.layers = &r.layers; k.Attach(s); r.Render(s);
    Check(s.presentation == s.frame && s.look_arena == uint8_t(Look::street), "opening: the street's blank screen in the arcade's black");
    Rig g; Book gk; Sky(g, false, true);
    gk.Palette(g, 0, kClear3, Clear(0x0004)); gk.Palette(g, 1, 0xffcc9710, std::vector<uint16_t>(64, 0x0004));
    Scanout t; t.layers = &g.layers; gk.Attach(t); g.Render(t);
    Check(t.presentation == t.frame && t.look_sky == 0x0004, "opening: the graveyard's blank screen as the arcade's, its full sky kept");
    Rig f; Sky(f, false); f.palette = g.palette; f.palette[0x003f] = 0x0002; t.layers = &f.layers; f.Render(t);
    Check(Row(t.presentation, 100, Lift(kGraveWine, Scanout::Rgb(0x0002), .5f, 33, 100, kH)), "opening: the fade-in follows the sky the blank screen kept");
    Rig b; Book bk; Sky(b, false, true);   // a quarter of the screen not 003f: the look is on
    std::fill(b.gfx.begin() + 190 * Scanout::kFrameWidth, b.gfx.begin() + Scanout::kFrameHeight * Scanout::kFrameWidth, uint8_t(1));
    bk.Palette(b, 0, kClear3, Clear(0)); bk.Palette(b, 1, 0xffc3a030, {0x7fff});
    Scanout u; u.layers = &b.layers; bk.Attach(u); b.Render(u);
    Negative(u.presentation == u.frame, "opening: a screen with 25% scenery is not blank");
}

// The wide frame: an arcade column shows the presentation's pixel; a margin only the layer shows takes the look; soft
// margins mix the looked colours (the street's raw sky is black).
void Wide() {
    constexpr int W = Scanout::kWideWidth, M = mk5wide::kWideMargin;
    const uint32_t want = mk5look::Gradient(kCrimson, 100, kH, 1);
    // The street with a hard right margin and a soft left one of pen 003f; the soft pixel at the arcade's edge, row 100.
    const auto run = [&](bool look, bool& centre, bool& margin) {
        Rig r; Book k; Sky(r, false);
        k.Palette(r, 0, kClear3, Clear(0)); k.Palette(r, 1, 0xffc3a030, {0x7fff});
        mk5wide::Layer<uint16_t> layer;
        Scanout s; s.layers = &r.layers; if (look) k.Attach(s);
        s.EnableWide(&layer, true); r.Render(s);
        for (int y = 0; y < Scanout::kFrameHeight; ++y) for (int x = 0; x < M; ++x) {
            const size_t left = size_t(y) * W + size_t(x), right = size_t(y) * W + size_t(M + Scanout::kFrameWidth + x);
            s.wide_pens[left] = 0x003f | Scanout::kWideSoftFlag; s.wide_pens[right] = 0x003f; s.wide_source[left] = s.wide_source[right] = Scanout::kRaw;
        }
        s.Present(r.palette);
        const auto at = [&](int x, int y) { return s.wide_presentation[size_t(y) * W + size_t(x)] & 0xffffff; };
        centre = at(M + 5, 100) == s.presentation[At(5, 100)] && at(M + 5, 100) == want;
        margin = at(M + Scanout::kFrameWidth + 5, 100) == want;
        return at(M - 1, 100);
    };
    const auto near = [&](uint32_t c) { bool n = c != 0; for (const int sh : {16, 8, 0}) n &= std::abs(int(c >> sh & 255) - int(want >> sh & 255)) <= 3; return n; };
    bool centre = false, margin = false;
    const uint32_t soft = run(true, centre, margin);
    Check(centre, "wide: an arcade column keeps the presentation's look");
    Check(margin, "wide: a margin only the layer shows takes the look");
    Check(near(soft), "wide: the soft margin mixes the looked sky");
    Negative(!near(run(false, centre, margin)), "wide: a soft margin of the raw black sky");
}

// The darker stages (mk3_dark.hpp): the Bank's marble (slot 0's plane here) under its sconces, by its arena's bit; the floor
// palette it shares with the Rooftop only beside its key; the camera of the frame before; the wide frame's own columns.
void Dark() {
    constexpr uint32_t kMarble = 0xffc36920, kShared = 0xff9214a0; constexpr int W = Scanout::kWideWidth;
    const uint32_t raw = Scanout::Rgb(0x5294), wall = mk3::dark::Graded(mk3::dark::kGraphite, raw);
    Rig r; Book k; Sky(r, true); std::vector<uint16_t> grey(64, 0x5294);
    k.Palette(r, 0, kMarble, grey); k.Palette(r, 1, kShared, grey);
    std::array<int, 2> camera{400, 0};
    const auto shown = [&](Scanout& s, uint32_t mask) { s.layers = &r.layers; k.Attach(s); s.dark_.mask = mask; s.look_camera = [&] { return camera; }; r.Render(s); r.Render(s); };
    Scanout off, other, on; shown(off, 0); shown(other, ~(1u << mk3::dark::kBank)); shown(on, 1u << mk3::dark::kBank);
    Check(off.presentation == off.frame && other.presentation == other.frame, "dark: the Bank as the arcade's with its bit off");
    Check(on.frame == off.frame && on.pens == off.pens, "dark: the arcade frame and pens are the same");
    const int lamp = 954 - 274 - int(std::lround(.6987 * 333)) - 67;   // the second sconce's column in the arcade's frame
    Check(on.presentation[At(lamp - 150, 97)] == wall && mk5look::Luma(on.presentation[At(lamp, 97)]) > 2 * mk5look::Luma(wall), "dark: the marble graded, lit at the sconce");
    Check(on.fighters.serial && on.FighterMismatched() == 0 && Flagged(on) == 0, "dark: the fighters' underlay and the backdrop take the light");
    const auto still = on.presentation; camera = {410, 0}; r.Render(on); const auto before = on.presentation; r.Render(on);
    Check(before == still && before != on.presentation && mk5look::Luma(on.presentation[At(lamp - 7, 97)]) >= mk5look::Luma(on.presentation[At(lamp + 7, 97)]), "dark: the light follows the camera, one frame later as the page does");
    k.slots[0] = 0xffc2de30; shown(on, 1u << mk3::dark::kBank);   // the Rooftop's key instead of the Bank's
    Check(on.presentation == on.frame, "dark: the shared floor keeps its colours in the other arena");
    k.slots[0] = kMarble; k.slots[2] = 0xffc2de30;   // an uppercut's passage: the sconces stay on their wall, and leave with it
    const auto lit = [&](int y, int x, int row) { camera = {400, y}; shown(on, 1u << mk3::dark::kBank); return mk5look::Luma(on.presentation[At(x, row)]) > 2 * mk5look::Luma(wall); };
    Check(lit(-40, lamp, 137) && lit(293, lamp, 147) && !lit(293, lamp, 40), "dark: the light goes down with its arena across the camera's change of origin");
    Check(!lit(0, lamp, 97) && !lit(-18, lamp, 97), "dark: the arena below gives the one above no light");
    k.slots[2] = 0;
    k.slots[0] = kMarble; camera = {0, 0};   // the arena's end: the wide camera stops at 67
    mk5wide::Layer<uint16_t> layer; Scanout s; s.layers = &r.layers; k.Attach(s); s.dark_.mask = 1u << mk3::dark::kBank; s.look_camera = [&] { return camera; };
    s.EnableWide(&layer, true); r.Render(s); r.Render(s);
    Scanout plain; plain.layers = &r.layers; k.Attach(plain); plain.dark_.mask = s.dark_.mask; plain.look_camera = s.look_camera; r.Render(plain); r.Render(plain);
    bool own = s.dark_.joined && plain.dark_.apart; uint64_t moved = 0;
    for (int y : {60, 97, 140}) for (int x = 0; x < Scanout::kFrameWidth; ++x) {
        const size_t i = size_t(y) * W + size_t(x + mk5wide::kWideMargin); const uint16_t pen = uint16_t(s.pens[size_t(y + Scanout::kTop) * Scanout::kWidth + size_t(x + Scanout::kLeft)]);
        if (s.wide_source[i] < 0 || !s.dark_.Of(pen)) continue;
        own &= (s.wide_presentation[i] & 0xffffff) == s.dark_.At(pen, s.dark_.wide, unsigned(x + mk5wide::kWideMargin), unsigned(y)); moved += (s.wide_presentation[i] & 0xffffff) != plain.presentation[At(x, y)]; own &= (s.wide_presentation[i] & 0xffffff) == s.presentation[At(x, y)];
    }
    Check(own, "dark: past the wide camera's stop each wide pixel takes the light of its own column");
    Negative(moved != 0, "dark: the arcade column's light in the wide frame");
}
// The Rooftop's own colours (a ramp, the haze a pen turns to) follow the slot's fade; its mist stays on the world.
void DarkFades() {
    using mk3::dark::Stage; constexpr uint32_t kMist = 0xffc2fde0; constexpr int kRow = 168;
    Rig r; Book k; Sky(r, false); const std::vector<uint16_t> grey(64, 0x5294); k.Palette(r, 0, kMist, grey); k.Palette(r, 1, 0xffc2de30, grey);
    const auto shown = [&](unsigned level, int camera) {
        for (unsigned i = 0; i < 64; ++i) r.palette[i] = uint16_t(level << 10 | level << 5 | level);
        Scanout s; s.layers = &r.layers; k.Attach(s); s.dark_.mask = 1u << mk3::dark::kRooftop; s.look_camera = [&] { return std::array<int, 2>{camera, 0}; }; r.Render(s); r.Render(s); return s.presentation; };
    const auto full = shown(20, 400), half = shown(10, 400), black = shown(0, 400), walked = shown(20, 410);
    bool halved = true, hazed = false, with_world = true;
    for (int x = 0; x < 380; ++x) {
        const uint32_t a = full[At(x, kRow)], b = half[At(x, kRow)]; hazed |= a != full[At(x, 40)];
        for (unsigned c : {0u, 8u, 16u}) halved &= std::abs(int(a >> c & 255) - 2 * int(b >> c & 255)) <= 3;
        with_world &= walked[At(x, kRow)] == full[At(x + 10, kRow)];
    }
    Check(hazed && halved, "dark: a ramp and a haze at half the slot's light are half as bright");
    Check(Row(black, kRow, 0) && Row(black, 40, 0), "dark: they fade to black");
    Check(with_world, "dark: the mist stands on the world");
    Check(Stage::Lit({0x204060, 0x687a8c, 0, true}, 128) == 0x445d76 && Stage::Lit({0x20f060, 0x404080, 0, false}, 128) == 0x40ffa0, "dark: a haze replaces half the colour at half light, a light adds half of it, held at 255");
}
// The Belltower: its sky drawn on the pen no scenery covers, on the moon's plane, with the slot's fade; the beams of its three planes.
void DarkSky() {
    constexpr uint32_t kStone = 0xffc3fe70, kBell = 1u << mk3::dark::kBelltower; const std::vector<uint16_t> grey(64, 0x5294);
    const auto shown = [&](uint32_t mask, int camera, unsigned level, uint32_t first, bool blank = false) {   // first: what slot 0's plane holds
        Rig r; Book k; Sky(r, false, blank); k.Palette(r, 1, kStone, grey); k.Palette(r, 0, first, grey); for (unsigned i = 0; i < 64; ++i) r.palette[i] = uint16_t(level << 10 | level << 5 | level);
        Scanout s; s.layers = &r.layers; k.Attach(s); s.dark_.mask = mask; s.look_camera = [&] { return std::array<int, 2>{camera, 0}; }; r.Render(s); r.Render(s); return s.presentation; };
    const uint32_t flat = Scanout::Rgb(0x5294); using mk3::dark::kClear;
    const auto off = shown(~kBell, 400, 20, kClear), sky = shown(kBell, 400, 20, kClear), half = shown(kBell, 400, 10, kClear), walked = shown(kBell, 501, 20, kClear);
    bool halved = true, with_moon = true;
    for (int x = 0; x < 380; ++x) {
        for (unsigned c : {0u, 8u, 16u}) halved &= std::abs(int(sky[At(x, 60)] >> c & 255) - 2 * int(half[At(x, 60)] >> c & 255)) <= 2;
        with_moon &= walked[At(x, 60)] == sky[At(x + 10, 60)];   // 101 columns of the camera, 10 of the moon's plane
    }
    Check(Row(off, 60, flat) && !Row(sky, 60, flat) && Row(sky, int(kH) - 4, flat), "dark: a sky where nothing covers it, above the sill only, by its arena's bit");
    Check(halved && Row(shown(kBell, 400, 0, kClear), 60, 0), "dark: the sky follows the slot's fade, to black");
    Check(with_moon, "dark: the sky stands on the moon's plane");
    Check(Row(shown(kBell, 400, 20, kClear, true), 60, flat), "dark: an empty screen takes no sky");
    using mk3::wide::OnStage;
    Check(OnStage(2, 0, 800) && OnStage(2, -80, 4095) && OnStage(17, 0, 800) && OnStage(1, 0, 800) && !OnStage(3, -80, 4095) && !OnStage(5, -1280, 1280) && !OnStage(0, 0, 800), "dark: an arena is on the screen in a fight, its end and its passage, not on the continue screen");
    const auto beams = shown(kBell, 400, 20, kStone); const auto light = [&](int x, int y) { return mk5look::Luma(beams[At(x, y)]); };
    const int pillar = 434 - 61 - int(std::lround(.6987 * 333)) - 67, window = 400 - 114 - int(std::lround(.099 * 333)) - 67;
    Check(light(window, 110) > 1.5f * light(pillar, 110), "dark: the moonlight comes through an opening and not through a pillar");
    Check(light(window + 27, 170) > 1.5f * light(pillar + 30, 170), "dark: it leans on its way down");
}
// The Temple: the glass seen so far lights the floor in the palette's colours, and goes on when a fighter stands before it.
void DarkGlass() {
    using namespace mk3::dark; constexpr uint32_t kFloor = 0xff922ba0; constexpr int kRow = 227;
    std::vector<uint16_t> palette(0x8000, 0x5294), page(400 * 254, 0x0101); std::vector<uint32_t> colours(0x8000, Scanout::Rgb(0x5294));
    const auto slot = [&](unsigned s) -> uint32_t { return s == 0 ? kFloor : s == 1 ? 0xffc42c60 : s == 2 ? kGlass : 0; };
    const auto rom = [&](uint32_t at) -> uint16_t { return at == kGlass || at == kFloor || at == 0xffc42c60 ? 64 : at > kGlass && at < kGlass + 0x1000 ? 0x7c00 : 0x5294; };
    Stage s; s.mask = 1u << kTemple; const auto frame = [&](int camera) { s.Read(slot, rom, palette, colours.data(), 1, camera, 0); s.Glass(page.data(), 400, 254, 400, rom); };
    const auto red = [&](int plane) { const uint32_t c = s.At(uint16_t(0), s.narrow, unsigned(plane - s.narrow.column[kStained]), kRow); return int(c >> 16 & 255) - int(c >> 8 & 255); };
    const int spot = int(206.5f + 14 + 26 * .5f), dark = spot + 60;   // where the second window's light falls at that row, and beside it
    frame(400); const int before = red(spot);
    for (int y = 60; y < 139; ++y) for (int x = 194; x < 219; ++x) page[size_t(y * 400 + x - s.narrow.column[kStained])] = 0x0203;
    for (int n = 0; n < 8; ++n) frame(400);
    const int lit = red(spot); Check(lit > before + 80 && red(dark) < before + 20, "dark: the glass colours the floor under it");
    std::fill(page.begin(), page.end(), uint16_t(0x0101)); for (int n = 0; n < 16; ++n) frame(430);
    Check(std::abs(red(spot) - lit) <= 8, "dark: it stays when the window is hidden, on the window's plane");
    Check(red(int(441.5f + 14 + 13)) > before + 80, "dark: the four small windows are one figure");
    const Stage::Pen plain(0x204060, 0x404080, 0, false); Stage::Pen washed = plain; washed.Wash(kShaft, .5f);
    Check(Stage::Washed(washed, 128, 0) == Stage::Lit(plain, 128) && Stage::Washed(washed, 128, 0x102030) == mk5look23::Add(Stage::Lit(plain, 128), 0x081018) && Stage::Washed(washed, 255, 0xffffffff) == 0xdfffff, "dark: a light of its own colour over the lamp's, held at 255");
}
// The Pit 3: its fire light, smoke and sparks move with the presentation's frame alone, loop without a seam and leave with the arena.
void DarkMoves() {
    using namespace mk3::dark; constexpr uint32_t kWall = 0xffc49280;
    std::vector<uint16_t> palette(0x8000, 0x294a); std::vector<uint32_t> colours(0x8000, Scanout::Rgb(0x294a));
    const auto slot = [&](unsigned s) -> uint32_t { return s == 0 ? kClear : s == 1 ? kWall : 0; }; const auto rom = [&](uint32_t at) -> uint16_t { return at == kClear || at == kWall ? 64 : 0x294a; };
    const auto shown = [&](uint32_t tick, uint16_t pen, bool blank = false) {
        Stage s; s.mask = 1u << kPit; s.tick = tick; s.Read(slot, rom, palette, colours.data(), 1, 400, 0, blank); std::vector<uint32_t> out;
        for (unsigned y = 0; y < 254; ++y) { const auto row = s.At(s.narrow, y); for (unsigned x = 0; x < 400; ++x) out.push_back(s.At(pen, row, x)); } return out; };
    const auto wall = shown(100, 0x0101); Check(wall == shown(100, 0x0101) && wall != shown(140, 0x0101), "dark: the fire's light moves by the presentation's frame alone");
    const auto mean = [&](int y) { float sum = 0; for (int x = 0; x < 400; ++x) sum += mk5look::Luma(wall[size_t(y * 400 + x)]); return sum / 400; };
    Check(mean(190) > 2 * mean(40), "dark: the light comes from below");
    const uint32_t clear = colours[0]; const auto sparks = [&](const std::vector<uint32_t>& f) { return std::count_if(f.begin(), f.end(), [&](uint32_t c) { return c != clear; }); };
    Check(sparks(shown(100, 63)) > 100 && sparks(shown(100, 63)) < 1500 && !sparks(shown(100, 63, true)), "dark: sparks on what no scenery covers, none without an arena");
    const Noise noise(5); bool seam = true; for (int x = 0; x < 200; ++x) seam &= std::abs(noise(float(x) / 40, 5.999f, 3, 6) - noise(float(x) / 40, 0.f, 3, 6)) < .02f;
    Check(seam, "dark: a picture that scrolls repeats without a seam");
}
// The Graveyard: its sky stands still while the wide camera stops short of the arcade's, and a tomb's edge is lit against it.
void DarkStorm() {
    using namespace mk3::dark; constexpr uint32_t kMoon = 0xffcc9710, kTomb = 0xffc46fa0;
    std::vector<uint16_t> palette(0x8000, 0x294a); std::vector<uint32_t> colours(0x8000, Scanout::Rgb(0x294a));
    const auto slot = [&](unsigned s) -> uint32_t { return s == 0 ? kClear : s == 1 ? kMoon : s == 2 ? kTomb : 0; }; const auto rom = [&](uint32_t at) -> uint16_t { return (at & 0xffff) % 16 == 0 && (at == kClear || at == kMoon || at == kTomb) ? 64 : 0x294a; };
    Stage s; s.mask = 1u << kGraveyard; s.tick = 100; s.Read(slot, rom, palette, colours.data(), 1, 400, 0);
    const auto sky = [&](unsigned x, unsigned y) { return s.At(uint16_t(63), s.wide, x, y); };
    Check(!s.apart && mk5look::Luma(sky(176, 61)) > 2 * mk5look::Luma(sky(500, 61)), "dark: the moon lights the clouds about it");
    const uint32_t there = sky(300, 40); s.Read(slot, rom, palette, colours.data(), 1, 760, 0);
    Check(s.apart && sky(300, 40) == there && s.At(uint16_t(63), s.narrow, 300 - 67, 40) == there, "dark: past the wide camera's stop its sky is drawn at its own columns");
    s.Edges(false, 400, [](int x, int y) { return x > 200 && y > 60 ? 0x0201 : 63; });
    Check(mk5look::Luma(s.At(uint16_t(0x0201), s.narrow, 201, 100)) > mk5look::Luma(s.At(uint16_t(0x0201), s.narrow, 230, 100)), "dark: a tomb's edge is lit against the sky");
    Check(s.Replaces(mk5look23::Look::graveyard) && !s.Replaces(mk5look23::Look::street), "dark: it takes the place of its own older look alone");
}
// The Subway: the smoke moves by the presentation's frame, the blood stays on its wall's plane, the rails' heat is the floor's.
void DarkRails() {
    using namespace mk3::dark; constexpr uint32_t kWall = 0xffc32a30, kGround = 0xff921090;
    std::vector<uint16_t> palette(0x8000, 0x294a); std::vector<uint32_t> colours(0x8000, Scanout::Rgb(0x294a));
    const auto slot = [&](unsigned s) -> uint32_t { return s == 0 ? kWall : s == 1 ? kGround : 0; }; const auto rom = [&](uint32_t at) -> uint16_t { return at == kWall || at == kGround ? 64 : 0x294a; };
    Stage s; s.mask = 1u << kSubway; const auto at = [&](uint32_t tick, int camera, uint16_t pen, int x, int y) { s.tick = tick; s.Read(slot, rom, palette, colours.data(), 1, camera, 0); return s.At(pen, s.narrow, unsigned(x), unsigned(y)); };
    const Field& blood = Lamps()[kBleed].get(); int run = 0, from = 0, gone = 0;
    for (int x = 300; x < 600; ++x) if (blood.light[size_t(45 + Field::kAbove) * size_t(blood.width) + size_t(x)] > 120) { ++run; from = x; }
    at(0, 400, 0, 0, 45); const int x = from - s.narrow.column[kBleed]; const auto red = [](uint32_t c) { return int(c >> 16 & 255) - 4 * int(c >> 8 & 255); };
    const uint32_t stain = at(0, 400, 0, x, 45); at(0, 500, 0, 0, 45); const uint32_t there = at(0, 500, 0, from - s.narrow.column[kBleed], 45);
    Check(run > 5 && run < 150 && red(stain) > 30 && red(there) > 30, "dark: the blood stays on its wall");
    for (int k = 0; k < 400; k += 7) gone += at(0, 400, 0, k, 168) != at(900, 400, 0, k, 168);
    Check(gone > 10 && at(900, 400, 0, 50, 168) == at(900, 400, 0, 50, 168), "dark: the smoke moves by the presentation's frame alone");
    Check((at(0, 400, 0x0100, 200, 180) >> 16 & 255) > (at(0, 400, 0x0100, 200, 240) >> 16 & 255) + 60, "dark: the rails' heat fades down the floor");
    Stage::Pen pen(0x204060, 0x404080, 0, false); pen.Wash(kSmoke, 1, true);
    Check(Stage::Veiled(pen, 0, 0) == 0x204060 && Stage::Veiled(pen, 0, 0x102030) == 0x306090 && Stage::Veiled(pen, 0, 0x80102030) == 0x204060, "dark: a picture over the pen, as much as its top byte");
}// The Street: lightning now and then, the vortex turning, fire in a window's glass alone.
void DarkSiege() {
    using namespace mk3::dark; constexpr uint32_t kHouse = 0xffc39440;
    std::vector<uint16_t> palette(0x8000, 0x294a); std::vector<uint32_t> colours(0x8000, Scanout::Rgb(0x294a));
    const auto slot = [&](unsigned s) -> uint32_t { return s == 0 ? kClear : s == 1 ? kHouse : 0; }; const auto rom = [&](uint32_t at) -> uint16_t { return at == kClear || at == kHouse ? 64 : 0x294a; };
    Stage s; s.mask = 1u << kStreet; const auto row = [&](uint32_t tick, uint16_t pen, int y) { s.tick = tick; s.Read(slot, rom, palette, colours.data(), 1, 400, 0); std::vector<uint32_t> out; for (unsigned x = 0; x < 400; ++x) out.push_back(s.At(pen, s.narrow, x, unsigned(y))); return out; };
    const auto white = [](const std::vector<uint32_t>& r) { return std::count_if(r.begin(), r.end(), [](uint32_t c) { return (c & 255) > 200; }); };
    for (const uint32_t bolt : {0u, 290u, 580u}) { const auto n = white(row(bolt, 63, 40)); Check(n > 0 && n < 12 && !white(row(bolt + 100, 63, 40)), "dark: a bolt of lightning, and the sky dark again"); }
    Check(row(100, 63, 40) != row(160, 63, 40), "dark: the vortex turns");
    const auto glass = row(100, 0x0100 | 62, 80), wall = row(100, 0x0101, 80); const Field& pane = Lamps()[kPanes].get(); int alight = 0, astray = 0;
    for (size_t x = 0; x < 400; ++x) { const bool in = pane.light[size_t(80 + Field::kAbove) * size_t(pane.width) + size_t(s.narrow.column[kPanes]) + x]; alight += in && glass[x] != wall[x]; astray += !in && glass[x] != wall[x]; }
    Check(alight > 20 && alight < 120 && !astray, "dark: fire in the windows' glass, and nowhere on their stone");
    Check(s.Replaces(mk5look23::Look::street), "dark: the Street's older look gives way");
}
// The Soul Chamber: lightning now and then and its haze after it, souls rising, the mouth's green on the stone near it, nothing above it in a passage.
void DarkSouls() {
    using namespace mk3::dark; constexpr uint32_t kPillar = 0xffc35390, kWall = 0xffc35040;
    std::vector<uint16_t> palette(0x8000, 0x294a); std::vector<uint32_t> colours(0x8000, Scanout::Rgb(0x294a));
    const auto slot = [&](unsigned s) -> uint32_t { return s == 0 ? kClear : s == 1 ? kPillar : s == 2 ? kWall : 0; }; const auto rom = [&](uint32_t at) -> uint16_t { return at == kClear || at == kPillar || at == kWall ? 64 : 0x294a; };
    Stage s; s.mask = 1u << kSoul; const auto row = [&](uint32_t tick, uint16_t pen, int y, int down = 0) { s.tick = tick; s.Read(slot, rom, palette, colours.data(), 1, 400, down); std::vector<uint32_t> out; for (unsigned x = 0; x < 400; ++x) out.push_back(s.At(pen, s.narrow, x, unsigned(y))); return out; };
    for (const uint32_t bolt : {0u, 170u, 340u}) {
        const auto lit = row(bolt, 63, 60), after = row(bolt + 80, 63, 60), dark = row(bolt + 169, 63, 60); const Field& fork = Lamps()[kFork].get();
        const uint8_t* const on = &fork.light[size_t(60 + Field::kAbove) * size_t(fork.width) + size_t(s.narrow.column[kFork]) - 2 * kArches + kArches * (bolt / 170)]; int core = 0, held = 0;
        for (size_t x = 0; x < 400; ++x) if (on[x] > 200) { const auto green = [&](const auto& r) { return int(r[x] >> 8 & 255); }; ++core; held += green(lit) > green(after) + 60 && green(after) > green(dark) + 20; }
        Check(core > 0 && core < 24 && held * 2 > core, "dark: lightning over the void, then its haze, then the dark");   // (a soul may cross a column)
    }
    Check(row(168, 63, 90) != row(160, 63, 90) && row(168, 63, 90) == row(168, 63, 90), "dark: the souls rise by the presentation's frame alone");
    const auto stone = row(100, 0x0101, 122); Check(int(stone[197] >> 8 & 255) > int(stone[0] >> 8 & 255) + 20, "dark: the mouth lights the stone near it");
    Check(row(0, 0x0201, 60) != row(0, 0x0201, 60, -120) && row(0, 63, 10, -120) == std::vector<uint32_t>(400, Scanout::Rgb(0x294a)) && row(0, 63, 190) == std::vector<uint32_t>(400, Scanout::Rgb(0x294a)), "dark: no void over the arena above it, nor under its horizon");
}
// The Bridge: the flames and the panes' light move, the sun does not; the roofs stay dark before it, the clouds' same pens are sky.
void DarkSun() {
    using namespace mk3::dark; constexpr uint32_t kSky = 0xffc3bda0, kKey = 0xffc3d1f0, kPane = 0xffc3c1b0;
    std::vector<uint16_t> palette(0x8000, 0x294a); std::vector<uint32_t> colours(0x8000, Scanout::Rgb(0x294a));
    const auto slot = [&](unsigned s) -> uint32_t { return s == 0 ? kSky : s == 1 ? kKey : s == 2 ? kPane : 0; }; const auto rom = [&](uint32_t at) -> uint16_t { return slot(at == kSky ? 0 : at == kKey ? 1 : at == kPane ? 2 : 3) ? 64 : 0x294a; };
    Stage s; s.mask = 1u << kBridge; const auto row = [&](uint32_t tick, uint16_t pen, int y, int camera = 400) { s.tick = tick; s.Read(slot, rom, palette, colours.data(), 1, camera, 0); std::vector<uint32_t> out; for (unsigned x = 0; x < 400; ++x) out.push_back(s.At(pen, s.narrow, x, unsigned(y))); return out; };
    const auto apart = [](const std::vector<uint32_t>& a, const std::vector<uint32_t>& b) { int n = 0; for (size_t x = 0; x < a.size(); ++x) n += a[x] != b[x]; return n; };
    const auto light = [](const std::vector<uint32_t>& r) { int64_t n = 0; for (const uint32_t c : r) n += int(c >> 16 & 255); return n; };
    Check(apart(row(0, 1, 140), row(60, 1, 140)) > 150 && apart(row(0, 1, 82), row(60, 1, 82)) < 40 && apart(row(0, 1, 82), row(0, 1, 82, 300)) < 40, "dark: the flames move before a still sun");   // (sparks cross it)
    Check((row(0, 1, 60)[259] >> 16 & 255) > 180 && light(row(0, 1, 120)) > 4 * light(row(0, 50, 120)) && apart(row(0, 1, 60), row(0, 50, 60)) < 3, "dark: a roof stays dark before the sky, a cloud's same pen is sky");
    Check(apart(row(0, 0x0201, 100), row(60, 0x0201, 100)) > 150 && apart(row(0, 0x0200 | 50, 100), row(60, 0x0200 | 50, 100)) < 40, "dark: the flames' light in the panes, not on their leads");
    Check(s.Replaces(mk5look23::Look::sunset) && !s.Replaces(mk5look23::Look::street), "dark: the Bridge's older look gives way");
}
}

int main() {
    Street(); Graveyard(); Opening(); Wide(); Dark(); DarkFades(); DarkSky(); DarkGlass(); DarkMoves(); DarkStorm(); DarkRails(); DarkSiege(); DarkSouls(); DarkSun();
    std::printf("{\"checks\":%d,\"failures\":%d,\"negatives\":%d,\"detected\":%d}\n", checks, failures, negatives, detected);
    return failures || detected != negatives;
}
