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
        // The Armory B (round 3): toned(CRIMSON) on the lava; the room grade(sat .2, gain .48, mul (.84, .94, 1.16)) + HEAT x (60, 5, 9).
        near(Ramp(kBloodLava, Rgb(110, 110, 110), 1), 139, 9, 13, "the armory's lava on the crimson ramp");
        near(Heat(Rgb(120, 100, 80), 1, 117, 254), 92, 49, 61, "the room graded to steel, the red band added at row 117");
        check(Heat(Rgb(120, 100, 80), 1, 30, 254) == Rgb(42, 45, 53) && Heat(Rgb(10, 10, 10), 0, 117, 254) == Rgb(4, 5, 6),
              "no heat above the band, none at a fade to black");
        check(Ramp(kWine, Rgb(0, 0, 0), 0) == 0, "a ramp at a fade to black is black");
        // Gradients at 1x rows of a 254-line frame (the 4x sheet rows' mean).
        near(mk5look::Gradient(kBloodNight, 30, 254, 1), 4.788f, 2.394f, 17.168f, "coliseum C at row 30");
        near(mk5look::Gradient(kBloodNight, 200, 254, 1), 30, 10, 44, "coliseum C below its last stop");
        check(Glowed(0x1e0a2c, 1024, 1024) == Rgb(126, 24, 60) && Glowed(0x1e0a2c, 512, 2048) == Rgb(126, 24, 60) && Glowed(0x1e0a2c, 0, 1024) == 0x1e0a2c &&
              Glowed(0xf00000, 1024, 1024) == Rgb(255, 14, 16), "coliseum C: the moon's light on the sky, (96, 14, 16) at the rim, held at 255");
        check(KahnGlow().Row(0)[42] == 1024 && KahnGlow().Row(-50)[0] == KahnGlow().Row(0)[50] && std::abs(int(KahnGlow().Row(0)[92]) - 380) <= 1, "its light by place: whole on the disc, e^-.99 past the rim's 49.5 pixels");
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
            negative(FindMoon(0x59fdda8, 64, 51, false) == 0 && FindMoon(0x59fdda8, 64, 51, true) < 0 &&
                     FindMoon(0x59fdda8, 64, 50, false) < 0, "an anchor by its source, size and flip");
            const int arch = FindMoon(0x5816fa2, 56, 42, false), mirrored = FindMoon(0x5816fa2, 56, 42, true);
            check(arch > 0 && mirrored > 0 && arch != mirrored && !kMoonArts[arch].picture.side && kMoonArts[mirrored].clear_x == -1 - kMoonArts[arch].clear_x &&
                  kMoonArts[mirrored].clear_y == kMoonArts[arch].clear_y, "the tower's arch anchors the window's light by either half, one centre");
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
        near(coliseum.Pen(0x003f, Rgb(107, 66, 107), 30), 4.788f, 2.394f, 17.168f, "the clear pen shows the night by row");
        {
            const auto arena = Read(kKeys2, kRules2, [](unsigned s) -> uint32_t { return s == 0x1f ? 0xffac5160 : s == 2 ? 0xffa0a070 : s == 0x1e ? 0xffac2df0 : s == 0x19 ? 0xffac4970 : s == 3 ? 0xffafa9f0 : 0; }, rom,
                                    [&](unsigned p) { return ram[p]; }, 254);
            check(arena.Of(0x1e05) == kRamp && arena.Of(0x1905) == kStone && arena.Of(0x0205) == kFloor && arena.Of(0x0305) == kTint, "coliseum C: clouds, buildings, floor and crowd by pen");
            negative(arena.Of(0x0405) == kPlain && arena.Of(0x1f04) == kPlain, "a slot with no rule and the key palette's other pens stay");
            check(Memo::Rowed(Look::coliseum, kSky) && Memo::Rowed(Look::coliseum, kHaze), "its sky is made by row");
            negative(!Memo::Rowed(Look::coliseum, kStone) && !Memo::Rowed(Look::coliseum, kFloor), "its pens by colour alone are not");
        }
        // K1: the haze (13..18 of the sky's palette) is the storm times its light against the key palette's index 3 (132 each).
        check(coliseum.Of(0x1f0d) == kHaze && coliseum.Of(0x1f12) == kHaze && std::abs(coliseum.haze - 132) < .01f, "the coliseum's haze pens and its reference");
        negative(coliseum.Of(0x1f0c) == kPlain && coliseum.Of(0x1f13) == kPlain, "the indices around the haze stay");
        near(coliseum.Pen(0x1f0e, Rgb(66, 66, 66), 30), 4.788f / 2, 2.394f / 2, 17.168f / 2, "a haze pen at half the flat sky's light: half the night");
        near(coliseum.Pen(0x1f0e, Rgb(0, 132, 0), 30), 4.788f * .587f, 2.394f * .587f, 17.168f * .587f, "the haze's light is its luma (the sheets' weights), not its mean");
        // The armory: lava and room rules of one palette side by side; the wasteland's and the tower's clear pen ramped.
        const auto armory = Read(kKeys2, kRules2, [](unsigned s) -> uint32_t { return s == 0 ? kClear2 : s == 3 ? 0xffabf580 : s == 5 ? 0xffabdfa0 : s == 6 ? 0xffaf9f30 : 0; }, rom,
                                 [&](unsigned p) { return ram[p]; }, 254);
        check(armory.look == Look::armory && armory.Of(0x0523) == kTint && armory.Of(0x0501) == kHeat && armory.Of(0x053c) == kHeat && armory.Of(0x000f) == kHeat,
              "the armory's lava and room pens");
        check(armory.Of(0x0524) == kHeat && armory.Of(0x0500) == kHeat, "every other pen of the lava's palette is the room (B)");
        check(armory.Of(0x0604) == kTint && armory.Of(0x0612) == kTint && armory.Of(0x061a) == kTint && armory.Of(0x0601) == kHeat && armory.Of(0x061b) == kHeat,
              "the lava falling from the roof is lava, its spout the room");
        negative(armory.Of(0x003f) == kPlain && armory.Of(0x0008) == kPlain && armory.Of(0x0405) == kPlain, "the clear pen, the HUD's green and a fighter stay");
        check(armory.Of(0x0301) == kHeat && armory.Of(0x0313) == kHeat && armory.Of(0x033f) == kHeat, "the dragon medallion, its disc too, is the room (B)");
        // The Living Forest B: the page clear between the trunks glows dark red by row, at the key's fade (a black pen has no
        // light of its own); the teal lights burn as embers; trees, brush, ground and the figure in the vines graded to ash.
        auto forest = Read(kKeys2, kRules2, [](unsigned s) -> uint32_t {
            return s == 0 ? kClear2 : s == 2 ? 0xffa0aca0 : s == 3 ? 0xffaf9bd0 : s == 0x19 ? 0xffabd2d0 : s == 0x20 ? 0xffabb8f0 : s == 0x22 ? 0xffabb2d0 : s == 0x23 ? 0xffabcc40 : 0; },
            rom, [&](unsigned p) { return ram[p]; }, 254);
        forest.key = 1; forest.Sky(0, 0);
        check(forest.look == Look::forest && forest.Of(0x003f) == kSky && forest.Of(0x2205) == kSky && forest.Of(0x1905) == kStone && forest.Of(0x0205) == kStone &&
              forest.Of(0x0305) == kStone && forest.Of(0x2005) == kStone && forest.Of(0x2305) == kStone, "the forest's pens");
        negative(forest.Of(0x0008) == kPlain && forest.Of(0x0905) == kPlain, "the HUD's and a fighter's pens stay");
        near(forest.Pen(0x003f, 0, 152), 58.851f, 6.693f, 7.795f, "the black between the trunks: the glow at row 152");
        near(forest.Pen(0x003f, 0, 20), 4.635f, 0, .527f, "and near the top");
        forest.key = .5f; forest.Sky(0, 0);
        near(forest.Pen(0x003f, 0, 152), 58.851f / 2, 6.693f / 2, 7.795f / 2, "the glow follows the key palette's fade");
        forest.key = 1; forest.fade[0x22] = 1; forest.Sky(0, 0);
        near(forest.Pen(0x2205, Rgb(75, 75, 75), 152), 58.851f, 6.693f, 7.795f, "a far light: the same glow at its row, whatever its colour");
        near(forest.Pen(0x1905, Rgb(120, 100, 80), 0), 66.211f, 49.5f, 43.613f, "a tree: grade(sat .28, gain .55, mul (1.14, .9, .84))");
        for (const auto& [key, look] : {std::pair{0xffaba3c0u, Look::wasteland}, std::pair{0xffafe9b0u, Look::tower}}) {
            const auto k = Read(kKeys2, kRules2, [k = key](unsigned s) -> uint32_t { return s == 0 ? kClear2 : s == 4 ? k : 0; }, rom, [&](unsigned p) { return ram[p]; }, 254);
            check(k.look == look && k.Of(0x003f) == kRamp && k.Of(0x0402) == kRamp, "the wasteland's and the tower's sky pens");
        }
        // Round 3 (looks.py of 18/12). The Portal B: every pen of the swirl's and the horizon's palettes on the indigo ramp, the
        // moon on silver, stone and stairs graded down, the floor too; the clear pen, the monks and the spark stay.
        const auto portal = Read(kKeys2, kRules2, [](unsigned s) -> uint32_t {
            return s == 0 ? kClear2 : s == 2 ? 0xffafae00 : s == 3 ? 0xffafb010 : s == 4 ? 0xffa09c60 : s == 0x19 ? 0xffac2550 : s == 0x1a ? 0xffac1920 : s == 0x1b ? 0xffab7110 : s == 0x1d ? 0xffac2960 : 0; },
            rom, [&](unsigned p) { return ram[p]; }, 254);
        check(portal.look == Look::portal && portal.Of(0x1a00) == kRamp && portal.Of(0x1a3f) == kRamp && portal.Of(0x1b07) == kRamp && portal.Of(0x1d05) == kMoon &&
              portal.Of(0x1905) == kStone && portal.Of(0x0205) == kStone && portal.Of(0x0405) == kFloor, "the portal's pens");
        negative(portal.Of(0x003f) == kPlain && portal.Of(0x0305) == kPlain && portal.Of(0x0905) == kPlain, "its clear pen, its monks and a fighter stay");
        near(portal.Pen(0x1a05, Rgb(110, 110, 110), 0), 48, 45, 148, "the swirl: indigo between two levels");
        near(portal.Pen(0x1b05, Rgb(255, 200, 90), 0), 104, 108, 210, "the horizon's fire: the ramp holds its last level");
        near(portal.Pen(0x1d05, Rgb(115, 115, 115), 0), 152, 154, 175, "the moon in silver");
        near(portal.Pen(0x1905, Rgb(120, 100, 80), 0), 34.94f, 36.12f, 52.42f, "stone: grade(sat .2, gain .42, mul (.8, .86, 1.3))");
        near(portal.Pen(0x0405, Rgb(120, 100, 80), 0), 41.6f, 44, 62.4f, "floor: grade(sat .2, gain .5, mul (.8, .88, 1.3))");
        {   // the ember's palettes under another arena's key take no portal rule
            const auto other = Read(kKeys2, kRules2, [](unsigned s) -> uint32_t { return s == 0 ? kClear2 : s == 4 ? 0xffafe9b0 : s == 0x1b ? 0xffab7110 : 0; }, rom, [&](unsigned p) { return ram[p]; }, 254);
            negative(other.Of(0x1b07) == kPlain, "the portal's rules hold only under its key");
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
        // The Tower A (round 3): the room under the window's light by place (looks.py numbers: columns and rows from the
        // window's centre; the floor by its row, 82 under the centre the first); the window keeps its night.
        {
            const auto tower = Read(kKeys2, kRules2, [](unsigned s) -> uint32_t { return s == 0 ? kClear2 : s == 2 ? 0xffa0a890 : s == 4 ? 0xffafe9b0 : s == 5 ? 0xffab95c0 : s == 6 ? 0xffab9260 : 0; },
                                    [](uint32_t) { return uint16_t(1); }, [](unsigned) { return uint16_t(0x7fff); }, 254);
            check(tower.look == Look::tower && tower.Of(0x0403) == kRamp && tower.Of(0x050c) == kRamp && tower.Of(0x0505) == kStone && tower.Of(0x0605) == kGold &&
                  tower.Of(0x0205) == kFloor, "the tower's window, wall, gilt and floor");
            const Moonlight& light = TowerLight();
            const auto wall = [&](int dx, int dy) { return Shine(Moonlit(kStone, Rgb(120, 100, 80)), light.Rim(dy)[dx * 2]); };
            const auto gilt = [&](int dx, int dy) { return Shine(Moonlit(kGold, Rgb(200, 160, 60)), light.Rim(dy)[dx * 2 + 1]); };
            const auto floor = [&](uint32_t rgb, int dx, int row) { return Shine(Moonlit(kFloor, rgb), light.Shaft(row - 100)[dx]); };
            near(wall(0, 0), 92.4f, 99.75f, 119.07f, "the wall inside the window's rim: cold, at full light");
            near(wall(130, 30), 18.387f, 19.85f, 23.694f, "the wall past the rim");
            near(wall(300, -80), 8.8f, 9.5f, 11.34f, "the wall in the dark");
            near(gilt(60, -50), 190.41f, 156.515f, 71.777f, "the gilt at the rim");
            near(gilt(150, 10), 76.844f, 63.165f, 28.967f, "the gilt past it");
            near(floor(Rgb(180, 40, 50), 0, 182), 230.846f, 45.9f, 71.808f, "the carpet under the shaft");
            near(floor(Rgb(180, 40, 50), 70, 230), 139.654f, 27.768f, 43.441f, "the carpet at the shaft's side, toward the viewer");
            near(floor(Rgb(90, 80, 70), 40, 200), 66.741f, 73.726f, 90.45f, "the stone floor in the shaft: cold");
            check(tower.Pen(0x0505, Rgb(120, 100, 80), 0) == Shine(Moonlit(kStone, Rgb(120, 100, 80)), Moonlight::kDark[0]) &&
                  tower.Pen(0x0205, Rgb(90, 80, 70), 0) == Shine(Moonlit(kFloor, Rgb(90, 80, 70)), Moonlight::kDark[1]), "no anchor: the room without the light");
            check(Moonlight::Lead(82, 132) == 0 && Moonlight::Lead(82 + 64, 128) == 64 && Moonlight::Lead(82 + 64, -128) == -64 && Moonlight::Lead(0, 132) == 0 && Moonlight::Lead(82 + 200, 128) == 74,
                  "the floor's rows lead the wall as the camera pans");
            Memo memo; memo.Begin();
            check(memo.Pen(tower, 0x0505, Rgb(120, 100, 80), 7) == tower.Pen(0x0505, Rgb(120, 100, 80), 7) && memo.base[0x0505] == Moonlit(kStone, Rgb(120, 100, 80)) &&
                  memo.Pen(tower, 0x0403, Rgb(120, 100, 80), 7) == tower.Pen(0x0403, Rgb(120, 100, 80), 7), "the memo keeps the room's colour before the light");
        }
        // The Tomb A "Meia-luz" (round 3): the stone under the horizon's light by scene row (looks.py numbers); the embers stay.
        const auto tomb = Read(kKeys2, kRules2, [](unsigned s) -> uint32_t { return s == 0 ? kClear2 : s == 2 ? 0xffa0b4b0 : s == 4 ? 0xffab7520 : s == 5 ? 0xffab7df0 : 0; },
                               rom, [&](unsigned p) { return ram[p]; }, 254);
        check(tomb.look == Look::ember && tomb.Of(0x0505) == kStone && tomb.Of(0x0220) == kStone, "the tomb's stone and floor");
        negative(tomb.Of(0x0405) == kPlain && tomb.Of(0x003f) == kPlain, "the tomb's embers and the black above stay the arcade's");
        near(tomb.Pen(0x0505, Rgb(120, 100, 80), 0), 60.84f, 48.25f, 37.973f, "the tomb's stone in the half-light above");
        near(tomb.Pen(0x0505, Rgb(120, 100, 80), 203), 151.288f, 95.968f, 61.206f, "the tomb's floor where the horizon's light falls");
        near(tomb.Pen(0x0505, Rgb(250, 240, 230), 203), 255, 230.322f, 170.712f, "a bright stone held at white");
        near(tomb.Pen(0x0505, Rgb(120, 100, 80), 253), 91.073f, 63.14f, 44.272f, "the tomb's floor dimmer toward the viewer");
        Frame lifted = tomb; lifted.lift = 8;
        check(lifted.Pen(0x0505, Rgb(120, 100, 80), 211) == tomb.Pen(0x0505, Rgb(120, 100, 80), 203) && lifted.Pen(0x0505, Rgb(120, 100, 80), 3) == tomb.Pen(0x0505, Rgb(120, 100, 80), 0),
              "the light stands on the scenery: 8 rows down with the camera up, held at the frame's edges");
        // The memo gives Frame::Pen's colour and Of's class in any order of pens, live colours and rows.
        {
            Memo memo; uint32_t seed = 1;
            const auto rnd = [&] { seed = seed * 1664525u + 1013904223u; return seed >> 8; };
            const uint16_t slots[] = {0x00, 0x02, 0x04, 0x05, 0x1f, 0x21, 0x40};
            Frame faded = armory; faded.fade[0] = .5f; faded.fade[5] = .25f;   // the armory's band at each slot's own fade
            for (const Frame* fr : std::initializer_list<const Frame*>{&f, &coliseum, &armory, &faded, &g, &none, &portal, &forest, &tomb, &lifted}) {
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
