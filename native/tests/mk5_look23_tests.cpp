// MK2/MK3 Remastered stage looks' core (mk5_look23.hpp) against the approved sheets' numbers (looks.py, 07/12/2026):
// the luminance ramps, the gradients at 1x rows, the tints, the graveyard's lift and Pit II's rim; a fade to black stays
// black; a frame's arena by its key palette, its rules by palette and index (a pen outside the indices stays plain); no
// key, no look.
#include "mk5_look23.hpp"
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
unsigned checks = 0, negatives = 0;
void need(bool c, const std::string& m) { if (!c) throw std::runtime_error(m); }
void check(bool c, const std::string& m) { need(c, m); ++checks; }
void negative(bool c, const std::string& m) { need(c, m); ++negatives; }
uint32_t Rgb(int r, int g, int b) { return uint32_t(r) << 16 | uint32_t(g) << 8 | uint32_t(b); }
// Within one level of the sheet's float (Pack rounds).
void near(uint32_t got, float r, float g, float b, const std::string& what) {
    const auto ok = [](unsigned v, float want) { return std::abs(float(v) - want) <= 1.f; };
    check(ok(got >> 16 & 255, r) && ok(got >> 8 & 255, g) && ok(got & 255, b), what);
}
}  // namespace

int main() {
    using namespace mk5look23;
    try {
        // Ramps (looks.py ramp(), luminance = mean of r, g, b).
        near(Ramp(kWine, Rgb(214, 120, 40), 1), 132.023f, 22.405f, 18.202f, "sunset A ramp");
        near(Ramp(kWine, Rgb(255, 255, 255), 1), 150, 26, 20, "a ramp holds its last level");
        near(Ramp(kWine, Rgb(107, 60, 20), .5f), 66.011f, 11.202f, 9.101f, "a faded pen: the full pen's ramp times the fade");
        // looks2.py hue_ramp (ramp blended with the half-saturated original) and grade.
        near(HueRamp(kDusk, Rgb(60, 60, 60), 1, kDuskKeep), 93.02f, 67.8f, 65.46f, "wasteland R1 between levels");
        near(HueRamp(kDusk, Rgb(214, 120, 40), 1, kDuskKeep), 202.091f, 141.471f, 97.837f, "wasteland R1, a warm pen");
        near(HueRamp(kNight, Rgb(90, 165, 230), 1, kNightKeep), 64.444f, 87.069f, 125.944f, "the tower window's night");
        near(HueRamp(kDusk, Rgb(30, 30, 30), .5f, kDuskKeep), 46.51f, 33.9f, 32.73f, "a faded pen: ramp and kept original both at its fade");
        check(HueRamp(kNight, 0, 0, kNightKeep) == 0, "the night at a fade to black is black");
        near(mk5look::Apply(kLava, Rgb(200, 100, 50), 1), 255, 117, 48, "the armory's lava graded up (clipped)");
        near(mk5look::Apply(kLava, Rgb(60, 40, 30), 1), 75, 47.4f, 33.6f, "a dim lava pen");
        near(Heat(Rgb(10, 10, 10), 1, 117, 254), 85.961f, 39.448f, 16.128f, "the heat band added at row 117");
        check(Heat(Rgb(10, 10, 10), 1, 30, 254) == Rgb(10, 10, 10) && Heat(Rgb(10, 10, 10), 0, 117, 254) == Rgb(10, 10, 10),
              "no heat above the band, none at a fade to black");
        check(Ramp(kWine, Rgb(0, 0, 0), 0) == 0, "a ramp at a fade to black is black");
        // Gradients at 1x rows of a 254-line frame (the 4x sheet rows' mean).
        near(mk5look::Gradient(kStorm, 30, 254, 1), 53.941f, 9.985f, 17.182f, "coliseum A at row 30");
        near(mk5look::Gradient(kStorm, 200, 254, 1), 120, 34, 34, "coliseum A below its last stop");
        near(mk5look::Gradient(kCrimson, 60, 254, 1), 56.059f, 10.68f, 18.68f, "street A at row 60");
        near(mk5look::Gradient(kGraveWine, 30, 254, 1), 16.225f, .958f, 14.958f, "graveyard A at row 30");
        // Tints.
        near(mk5look::Apply(kBloodMoon, Rgb(150, 140, 220), 1), 186, 67.2f, 88, "the graveyard's blood moon");
        // The graveyard's lift: the flat sky pen's blue keeps the gradient, the halo's twice as blue doubles it; clamped.
        near(Lift(kGraveWine, Rgb(0, 0, 33), 1, 33, 60, 254), 22.372f, 1.903f, 15.903f, "the flat sky: the gradient");
        near(Lift(kGraveWine, Rgb(0, 8, 66), 1, 33, 60, 254), 44.744f, 3.806f, 31.806f, "a halo shade: lifted by its blue");
        near(Lift(kGraveWine, Rgb(0, 0, 255), 1, 33, 200, 254), 36 * 2.2f, 4 * 2.2f, 18 * 2.2f, "the lift's ceiling");
        near(Lift(kGraveWine, Rgb(0, 0, 16), .5f, 33, 60, 254), 10.847f, .923f, 7.711f, "a faded pen: its full blue lifts half the gradient");
        check(Lift(kGraveWine, Rgb(0, 0, 0), 0, 33, 60, 254) == 0, "the lift at a fade to black is black");

        // The moons' pictures reduced as the sheets' PIL Image.BOX (looks2.py numbers on an all-opaque art; 8 bits a pixel,
        // index 255 white): the alpha's sum and partial pixels; a pixel over the picture keeps 1 - alpha of its base.
        {
            const std::vector<uint8_t> gfx(0xc00000, 0xff);   // every pixel 255 at any bit offset
            const auto white = [](uint32_t bit) -> uint16_t { return bit == kMoonArts[0].picture.palette ? 256 : 0x7fff; };
            const double sums[1] = {403665.0};
            const float points[1][3][3] = {{{0, 16, 63.75f}, {0, 17, 127.5f}, {3, 10, 191.25f}}};
            for (int m = 0; m < 1; ++m) {
                Picture pic = kMoonArts[m].picture; pic.command = 0x0002;
                const Reduced r = Reduce(pic, gfx, white);
                double sum = 0; for (size_t k = 3; k < r.rgba.size(); k += 4) sum += r.rgba[k];
                check(r.side == pic.side && std::abs(sum - sums[m]) < .01, "a moon's alpha as the sheet's resize");
                for (const auto& q : points[m]) {
                    const float* v = &r.rgba[(size_t(q[0]) * r.side + size_t(q[1])) * 4];
                    check(std::abs(v[3] - q[2]) < .01f && std::abs(v[0] - q[2]) < .01f, "a partial pixel of the moon's edge, premultiplied");
                }
                const int y = int(points[m][0][0]) + kMoonArts[m].oy, x = int(points[m][0][1]) + kMoonArts[m].ox;
                near(OverMoon(kMoonArts[m], r, x, y, Rgb(200, 100, 40), .5f), 150 + 31.875f, 75 + 31.875f, 30 + 31.875f, "over the edge: a quarter of the moon at half light");
                check(OverMoon(kMoonArts[m], r, kMoonArts[m].ox - 1, y, Rgb(1, 2, 3), 1) == Rgb(1, 2, 3), "outside the picture the base stays");
                check(r.hue[0] == 255 && r.hue[1] == 255 && r.hue[2] == 255, "a white moon's light is white");
                near(OverMoon(kMoonArts[m], r, kMoonArts[m].ox - 1, y, Rgb(1, 2, 3), 1, .1f), 26.5f, 27.5f, 28.5f, "outside the picture the base takes the light");
            }
            // B3 (looks3.py): .26 e^(-t/2) + .10 e^(-t/9) at t past the picture's radius (22.5), to 58 where it adds under half a level.
            check(std::abs(Glow(0, 0) - .36f) < 1e-5f && std::abs(Glow(0, 22 * 22) - .36f) < 1e-5f, "the light at full inside the disc");
            check(std::abs(Glow(0, 30 * 30) - .049574f) < 1e-5f, "the light 7.5 past the rim");
            check(MoonBox{100, 0, 0, false, false}.Columns() == std::pair{73, 189} && MoonBox{100, 0, 0, true, false}.Columns() == std::pair{74, 190},
                  "the columns a moon's box can change: its centre's, give or take the light's reach");
            check(Glow(0, 58 * 58) > 0 && Glow(0, 58 * 58) * 255 < .5f && Glow(0, 58 * 58 + 1) == 0, "the light's reach");
            check(Near(kMoonArts[0], 31 + 58, 28 - 58) && Near(kMoonArts[0], 31 - 58, 28) && !Near(kMoonArts[0], 31 + 59, 28) && !Near(kMoonArts[0], 31, 28 - 59),
                  "the square holding the light and the cleared sky");
            negative(FindMoon(0x59fdda8, 64, 51, false) == 0 && FindMoon(0x5816fa2, 56, 42, false) < 0 &&
                     FindMoon(0x59fdda8, 64, 50, false) < 0, "an anchor by its source and size; the tower's arch anchors none (its moon was removed 07/12)");
        }
        // A frame: slot 0 the clear (MK2), slot 0x21 the moon's palette (the key), slot 9 a fighter's.
        const auto rom = [](uint32_t bit) -> uint16_t {   // each palette: 64 colours, each (16,16,16)
            for (const uint32_t p : {kClear2, 0xffac1230u, 0xffac5160u, kClear3, 0xffcc9710u, 0xff900000u}) if (bit == p) return 64;
            return 0x4210;
        };
        uint16_t ram[0x8000]; for (auto& c : ram) c = 0x4210;
        const auto pointer = [](uint32_t key) { return [key](unsigned s) -> uint32_t { return s == 0 ? kClear2 : s == 0x21 ? key : s == 9 ? 0xff900000u : 0; }; };
        auto f = Read(kKeys2, kRules2, pointer(0xffac1230), rom, [&](unsigned p) { return ram[p]; }, 254);
        check(f.look == Look::pit2, "the moon's palette is Pit II's key");
        check(f.Of(0x2106) == kMoon && f.Of(0x2119) == kHalo && f.Of(0x2101) == kHalo, "the moon's and the halo's indices");
        negative(f.Of(0x2106 | 0x8000) == kPlain && f.Of(0x2105) == kPlain, "a pen past the palette, and an index the art never shows, are plain");
        negative(f.Of(0x2100) == kPlain, "index 0 is not the moon's");
        check(f.Of(0x2115) == kMoon, "index 21 is the old disc's (P1 keeps the arcade's colours; proof of 07/12, frame 85800)");
        negative(f.Pen(0x2106, Rgb(1, 2, 3), 9) == Rgb(1, 2, 3), "Pit II's pens keep their colours (its moon is by place)");
        negative(f.Of(0x0905) == kPlain, "a fighter's slot is plain");
        check(f.fade[0x21] == 1.f, "a slot at its ROM colours is at full light");
        for (unsigned k = 0; k < 64; ++k) ram[0x2100 + k] = 0x2108;   // half of each channel
        f = Read(kKeys2, kRules2, pointer(0xffac1230), rom, [&](unsigned p) { return ram[p]; }, 254);
        check(std::abs(f.fade[0x21] - .5f) < .01f, "a faded slot's light");
        const auto coliseum = Read(kKeys2, kRules2, [](unsigned s) -> uint32_t { return s == 0 ? kClear2 : s == 0x1f ? 0xffac5160 : 0; }, rom,
                                   [&](unsigned p) { return ram[p]; }, 254);
        check(coliseum.look == Look::coliseum && coliseum.Of(0x003f) == kSky && coliseum.Of(0x1f02) == kSky, "the coliseum's sky pens");
        negative(coliseum.Of(0x1f04) == kPlain && coliseum.Of(0x0010) == kPlain, "its other pens stay");
        near(coliseum.Pen(0x003f, Rgb(107, 66, 107), 30), 53.941f, 9.985f, 17.182f, "the clear pen shows the storm gradient");
        // K1: the haze (13..18 of the sky's palette) is the storm times its light against the key palette's index 3 (132 each).
        check(coliseum.Of(0x1f0d) == kHaze && coliseum.Of(0x1f12) == kHaze && std::abs(coliseum.haze - 132) < .01f, "the coliseum's haze pens and its reference");
        negative(coliseum.Of(0x1f0c) == kPlain && coliseum.Of(0x1f13) == kPlain, "the indices around the haze stay");
        near(coliseum.Pen(0x1f0e, Rgb(66, 66, 66), 30), 53.941f / 2, 9.985f / 2, 17.182f / 2, "a haze pen at half the flat sky's light: half the storm");
        // The armory: lava and room rules of one palette side by side; the wasteland's and the tower's clear pen ramped.
        const auto armory = Read(kKeys2, kRules2, [](unsigned s) -> uint32_t { return s == 0 ? kClear2 : s == 3 ? 0xffabf580 : s == 5 ? 0xffabdfa0 : 0; }, rom,
                                 [&](unsigned p) { return ram[p]; }, 254);
        check(armory.look == Look::armory && armory.Of(0x0523) == kTint && armory.Of(0x0501) == kHeat && armory.Of(0x053c) == kHeat && armory.Of(0x000f) == kHeat,
              "the armory's lava and room pens");
        negative(armory.Of(0x0524) == kPlain && armory.Of(0x003f) == kPlain, "its other pens stay");
        check(armory.Of(0x0301) == kHeat && armory.Of(0x032f) == kHeat, "the dragon medallion's stone takes the room's heat");
        negative(armory.Of(0x0313) == kPlain && armory.Of(0x0330) == kPlain && armory.Of(0x033f) == kPlain, "the medallion's disc stays");
        for (const auto& [key, look] : {std::pair{0xffaba3c0u, Look::wasteland}, std::pair{0xffafe9b0u, Look::tower}}) {
            const auto k = Read(kKeys2, kRules2, [k = key](unsigned s) -> uint32_t { return s == 0 ? kClear2 : s == 4 ? k : 0; }, rom, [&](unsigned p) { return ram[p]; }, 254);
            check(k.look == look && k.Of(0x003f) == kRamp && k.Of(0x0402) == kRamp, "the wasteland's and the tower's sky pens");
        }
        const auto none = Read(kKeys2, kRules2, [](unsigned s) -> uint32_t { return s == 0 ? kClear2 : 0; }, rom, [&](unsigned p) { return ram[p]; }, 254);
        negative(!none && none.Of(0x003f) == kPlain && none.Pen(0x003f, Rgb(1, 2, 3), 9) == Rgb(1, 2, 3), "no key, no look");
        // MK3's graveyard: the moon art's palette carries both the moon and the halo; the flat sky lifted.
        auto g = Read(kKeys3, kRules3, [](unsigned s) -> uint32_t { return s == 0 ? kClear3 : s == 2 ? 0xffcc9710 : 0; }, rom,
                      [&](unsigned p) { return ram[p]; }, 254);
        g.Sky(0x0004, 0x0004);
        check(g.look == Look::graveyard && g.Of(0x0201) == kMoon && g.Of(0x022e) == kLift && g.Of(0x023f) == kLift && g.Of(0x003f) == kLift,
              "the graveyard's moon, halo and sky");
        negative(g.Of(0x0209) == kPlain && g.Of(0x0238) == kPlain, "the moon art's other pens stay");
        near(g.Pen(0x003f, Rgb(0, 0, 33), 60), 22.372f, 1.903f, 15.903f, "the graveyard's flat sky");
        g.Sky(0x0000, 0x0004);
        check(g.Pen(0x003f, Rgb(0, 0, 0), 60) == 0, "the graveyard's sky follows its fade to black");
        // The memo gives Frame::Pen's colour and Of's class in any order of pens, live colours and rows.
        {
            Memo memo; uint32_t seed = 1;
            const auto rnd = [&] { seed = seed * 1664525u + 1013904223u; return seed >> 8; };
            const uint16_t slots[] = {0x00, 0x02, 0x04, 0x05, 0x1f, 0x21, 0x40};
            for (const Frame* fr : std::initializer_list<const Frame*>{&f, &coliseum, &armory, &g, &none}) {
                memo.Begin(); size_t bad = 0;
                for (int i = 0; i < 200000; ++i) {
                    const uint16_t pen = uint16_t(slots[rnd() % 7] << 8 | rnd() % 64 | (rnd() % 16 ? 0 : 0x8000));
                    const uint32_t rgb = Rgb(pen % 7 * 30 + rnd() % 3, 40, rnd() % 2 * 90), row = rnd() % 254;
                    bad += memo.Pen(*fr, pen, rgb, row) != fr->Pen(pen, rgb, row) || memo.Of(*fr, pen) != fr->Of(pen);
                }
                check(!bad, "the memo matches Frame::Pen and Of");
            }
        }
        // Projectiles (Emissive's anywhere): lit with or without an arena key, by their slot's palette and indices alone;
        // a keyed scenery rule still holds beside them.
        {
            static constexpr Key keys[] = {{0x100, Look::pit1}};
            static constexpr Rule scene[] = {{Look::pit1, 0x200, kEmit, Bits({4})}};
            static constexpr Rule any[] = {{Look::any, 0x300, kEmit, 0}, {Look::any, 0x400, kEmit, Bits({2})}};
            const auto keyless = Emissive(keys, scene, any, [](unsigned s) -> uint32_t { return s == 3 ? 0x300 : s == 5 ? 0x400 : s == 6 ? 0x200 : 0; });
            check(keyless && keyless.Of(0x0311) == kEmit && keyless.Of(0x0502) == kEmit, "a projectile glows in an arena with no key");
            negative(keyless.Of(0x0503) == kPlain && keyless.Of(0x0604) == kPlain && keyless.Of(0x8311) == kPlain && keyless.Of(0x0711) == kPlain,
                     "outside its indices, a scenery rule with no key, a blank pen or another slot stay plain");
            const auto keyed = Emissive(keys, scene, any, [](unsigned s) -> uint32_t { return s == 1 ? 0x100 : s == 3 ? 0x300 : s == 6 ? 0x200 : 0; });
            check(keyed.Of(0x0604) == kEmit && keyed.Of(0x0311) == kEmit && keyed.Of(0x0605) == kPlain, "scenery and projectile lit together");
            negative(!Emissive(keys, scene, any, [](unsigned) -> uint32_t { return 0x999; }), "no projectile and no key: nothing lit");
            negative(!Emissive(keys, scene, any, [](unsigned s) -> uint32_t { return s == 3 ? 0x300 : 0; }, [](unsigned, uint32_t) { return false; }),
                     "a slot whose colours are not its palette's (a stale pointer) stays plain");
            // Outside HDR ARCADE the window clears emissive_wanted: no rules, so no mask is built (SDR frames unchanged).
            emissive_wanted = false;
            negative(!Emissive(keys, scene, any, [](unsigned s) -> uint32_t { return s == 1 ? 0x100 : s == 3 ? 0x300 : s == 6 ? 0x200 : 0; }),
                     "no emissive rules outside HDR ARCADE");
            emissive_wanted = true;
        }
        // An MK2 key never opens an MK3 look.
        negative(!Read(kKeys3, kRules3, pointer(0xffac1230), rom, [&](unsigned p) { return ram[p]; }, 254), "the other game's key");
    } catch (const std::exception& e) {
        std::cerr << "FAIL " << e.what() << " (after " << checks << " checks)\n";
        return 1;
    }
    std::cout << "mk5_look23_tests: " << checks << " checks, " << negatives << " negatives\n";
    return 0;
}
