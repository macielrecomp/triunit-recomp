// MK3's darker stages (the user's sheets of 19/12/2026; docs/superpowers/plans/2026-12-19-mk3-cenarios-sombrios.md):
// the scenery's colours graded by pen and lit by place, Remastered presentation only (the scanout's). One bit of `mask`
// an arena (MK3_DARK_STAGES, the launcher's darkstages): off, the arena shows as before this header.
// A rule goes by the palette a slot holds, not by the frame's arena: an uppercut passage shows two arenas at once. A
// palette two arenas share has a rule of each; it holds only while its arena's key palette is in a slot.
// A grade only multiplies the live colour; a ramp's and a haze's own colours take the slot's fade: a stage follows the
// game's fades. Address-only facts of MK3 2.1; no colour of the ROM is kept here.
#pragma once
#include "../include/mk5_look23.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <future>
#include <initializer_list>
#include <type_traits>
#include <vector>

namespace mk3::dark {
using mk5look23::Bits;
enum Arena : uint8_t { kSubway = 0, kStreet, kBank = 2, kRooftop = 3, kBalcony = 4, kBridge = 5, kSoul = 6, kBelltower = 7, kTemple = 8, kGraveyard = 9, kPit = 10 };
enum Lamp : uint8_t { kSconces, kHaze, kFoot, kSlab, kTorches, kBellWall, kBellPosts, kBellPillars, kTempleFires, kCandles, kGlare, kFume, kRise, kBrink, kClouds, kHalo, kPool, kCones, kBleed, kBleedPost, kFog, kCoals, kRails, kWhirl, kWhirlCloud, kWhirlEye, kWhirlFar, kBolts, kDusk, kWarm, kPanes, kFlames, kCityFire, kPuddle, kMagma, kFork, kLavaLight, kThorns, kBurn, kReflect, kAfterglow, kSide,   // the tables of light by place (Field)
                      kNight, kShaft, kRim, kStained, kRays, kBreath, kSunset, kLamps,   // pictures: what is drawn behind the scenery, or a light with a colour of its own (a rule's wash)
                      kMade = kLamps, kSmoke, kSparks, kGlowing, kShade, kLights };   // made each frame (Stage::Compose): a table, and four pictures (a wash, or a sky)
struct Grade { float sat, gain, r, g, b; };   // the sheets' grade(): the colour's saturation, then its gain by channel
struct Stop { float l, r, g, b; };            // the sheets' tone(): a colour by the pen's brightness at full light
using Tone = std::array<Stop, 5>;
struct Rule {
    uint8_t arena; uint32_t palette; uint64_t indices;   // indices: 0 = all
    Grade base, light; Lamp lamp = kSconces;              // light: the colour the lamp's full light adds (gain 0: none)
    const Tone* tone = nullptr;                           // instead of base
    uint32_t haze = 0;                                    // instead of light: the colour the lamp's full light turns the pen to
    const Tone* to = nullptr;                             // the same, a tone
    uint32_t air = 0;                                     // a colour of its own the lamp's full light adds, over `light`
    Lamp wash = kSconces;                                 // a picture added over the lamp's light (kSconces: none), `grain` of it
    float grain = 0;                                      // 0: the whole of it; else this much; under 0: by the pen's brightness
    bool veil = false;                                    // the picture covers the pen as much as its own colour's top byte says
};
struct Key { uint8_t arena; uint32_t palette; };
// An uppercut's passages, from and to. The vertical camera rises (negative) from the fight's 0; once the arena above is in, it
// counts from that one's 0, kPassage rows up (19/12: the same in the three), and a jump there never reaches -Field::kAbove.
inline constexpr uint8_t kPassages[][2] = {{0, 1}, {kBank, kRooftop}, {kSoul, kBalcony}};
inline constexpr int kPassage = 343;
inline constexpr Key kKeys[] = {{kSubway, 0xffc32a30}, {kStreet, 0xffc39440}, {kBank, 0xffc36920}, {kRooftop, 0xffc2de30}, {kBalcony, 0xffc4f230}, {kBridge, 0xffc3d1f0}, {kSoul, 0xffc35390}, {kBelltower, 0xffc3fe70}, {kTemple, 0xffc42c60}, {kGraveyard, 0xffcc9710}, {kPit, 0xffc49280}};
// The Bank, A: graphite marble, the sconces' gold.
inline constexpr uint64_t kFlame = Bits({44, 45, 48, 49, 50});
inline constexpr Grade kGraphite{.3f, .5f, .94f, .98f, 1.08f}, kBankFloor{.3f, .82f, .95f, .98f, 1.06f}, kBankCity{.8f, .68f, 1, 1, 1},
                       kSconce{1, 1.02f, 1.05f, .72f, .3f}, kNone{};
// The Rooftop, A: cold mist over the city, slate stone.
inline constexpr uint64_t kRed9 = Bits({9, 14, 15, 16, 18, 19, 29, 30, 32, 33, 36, 37, 44, 45, 47, 48, 49, 50, 52, 54, 55, 56, 57, 59, 61, 62}),
                          kRed5 = Bits({6, 9, 23, 35, 36, 39, 40, 44, 45, 46, 47, 49, 50, 51, 52, 54, 55, 56, 57, 58, 59, 60, 61});   // the burning sky's pens
inline constexpr Grade kCity{.3f, .55f, .86f, .98f, 1.18f}, kEmber{.85f, .62f, 1, .9f, .95f}, kSlate{.3f, .84f, .92f, 1, 1.1f};
inline constexpr Tone kMist{{{0, 5, 8, 12}, {70, 36, 46, 58}, {130, 84, 100, 116}, {200, 134, 150, 162}, {255, 190, 200, 208}}};
inline constexpr uint32_t kCold = 0x687a8c;
// The Balcony, A: cold mossy stone, the torches its only light.
inline constexpr Grade kMoss{.35f, .58f, .82f, 1.02f, 1.04f}, kTorch{1, .96f, 1.5f, .86f, .3f}, kHall{.5f, .75f, .85f, 1.02f, 1};
// The Belltower, B: a night sky through its openings, the moonlight in beams (the dust in them `air`).
inline constexpr uint32_t kClear = 0xffcd43d0;   // every arena's: its pen 63 is what no scenery covers
inline constexpr uint64_t kOpen = Bits({63}), kMoonDark = Bits({28, 29, 30, 31, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43});
inline constexpr Grade kSame{1, 1, 1, 1, 1}, kNightStone{.25f, .38f, .72f, .88f, 1.38f}, kMoonlit{.25f, .7f, .95f, 1.12f, 1.5f};
inline constexpr uint32_t kDust = 0x262e3c;
// The Temple, B: moonlight through the stained glass, which colours the floor.
inline constexpr uint32_t kGlass = 0xffc44ce0;
inline constexpr Grade kCrypt{.2f, .4f, .74f, .9f, 1.36f}, kFire{1, 1, 1.2f, .62f, .25f};
// The Pit 3, B: fire far below, its amber light climbing the walls, smoke and sparks.
inline constexpr Grade kPitStone{.25f, .42f, .95f, .95f, 1.05f}, kPitRise{.3f, 1, 1.7f, .78f, .26f}, kPitWall{.3f, .5f, 1, 1, 1}, kPitFire{.5f, 1.2f, 3.1f, 1.35f, .4f}, kPitWalk{.2f, .72f, 1, .96f, .98f}, kPitBrink{.2f, 1, 1.6f, .6f, .15f};
inline constexpr Tone kMolten{{{0, 90, 22, 4}, {60, 226, 92, 14}, {255, 255, 220, 130}, {256, 255, 220, 130}, {257, 255, 220, 130}}};
constexpr Rule Sparked(uint32_t palette, Grade base, Grade light, Lamp lamp, Lamp wash = kSparks, const Tone* tone = nullptr, uint64_t indices = 0) { return {kPit, palette, indices, base, light, lamp, tone, 0, nullptr, 0, wash}; }
// The Graveyard, B: a greenish storm, its clouds drifting before the moon, the moon's light behind the tombs.
inline constexpr uint64_t kMoonlitPens = (uint64_t(1) << 36) - 2;   // the moon's disc; the rest of its palette is its halo
constexpr Tone Scaled(Tone t, float k) { for (auto& q : t) { q.r *= k; q.g *= k; q.b *= k; } return t; }
inline constexpr Tone kTombs = Scaled({{{0, 3, 6, 6}, {40, 16, 25, 24}, {90, 46, 62, 56}, {160, 110, 132, 112}, {255, 215, 232, 205}}}, .602f),
                      kHills = Scaled({{{0, 6, 14, 13}, {60, 30, 50, 44}, {255, 120, 150, 120}, {256, 120, 150, 120}, {257, 120, 150, 120}}}, .7f),
                      kMoonDisc = Scaled({{{0, 60, 80, 60}, {140, 205, 225, 170}, {255, 250, 255, 225}, {256, 250, 255, 225}, {257, 250, 255, 225}}}, .8f);
constexpr Rule Moonward(uint32_t palette, bool edged, const Tone* tone = &kTombs) { return {kGraveyard, palette, 0, kNone, kNone, kMade, tone, 0, nullptr, edged ? 0x47563bu : 0u, kRays, .7f}; }
// The Subway, C: the rails in embers, blood down the walls, smoke and sparks.
inline constexpr Tone kCoal{{{0, 46, 6, 2}, {25, 150, 34, 6}, {70, 236, 104, 18}, {255, 255, 190, 90}, {256, 255, 190, 90}}},
                      kRail{{{0, 150, 30, 4}, {110, 255, 130, 30}, {220, 255, 226, 150}, {256, 255, 226, 150}, {257, 255, 226, 150}}},
                      kUnder{{{0, 16, 2, 2}, {30, 86, 18, 8}, {80, 170, 52, 16}, {255, 255, 160, 80}, {256, 255, 160, 80}}}, kCoalLow = Scaled(kCoal, .55f), kCoalHigh = Scaled(kCoal, .45f);
inline constexpr Grade kSoot{.3f, .42f, 1.1f, .85f, .85f}, kEmbers{1, 1, 1.275f, .425f, .2125f};
constexpr Rule Sooty(uint32_t palette, Lamp wash = kSparks) { return {kSubway, palette, 0, kSoot, kEmbers, kMade, nullptr, 0, nullptr, 0, wash, 0, true}; }
// The Street, C: the siege: a vortex over the whole sky, lightning, fire behind the windows, sparks.
inline constexpr Grade kAsh{.25f, .6f, 1.04f, .93f, .95f}, kSiege{1, 1, 1.9f, .68f, .28f}, kBurning{.5f, .5f, 1.3f, .75f, .6f};
inline constexpr uint64_t kGlassPens = Bits({56, 62, 63}), kVortexDark = (uint64_t(1) << 22) - 4;
constexpr Rule Ashen(uint32_t palette) { return {kStreet, palette, 0, kAsh, kSiege, kMade, nullptr, 0, nullptr, 0, kSparks}; }
constexpr Rule Ablaze(uint32_t palette) { return {kStreet, palette, 0, kBurning, kNone, kCityFire, nullptr, 0, nullptr, 0x782208, kSparks}; }
// The Soul Chamber, C: souls and green lightning in the void, a horizon of lava, the mouth's green breath on the stone.
inline constexpr Grade kBone{.45f, .5f, 1, .9f, .9f}, kLavaLit{1, .7f, 1.7f, .5f, .2f}, kBreathing{1.25f, 1.3f, .85f, 1.15f, .85f};
inline constexpr Tone kHorizon{{{0, 26, 4, 2}, {90, 190, 56, 10}, {255, 255, 216, 120}, {256, 255, 216, 120}, {257, 255, 216, 120}}};
constexpr Rule Haunted(uint32_t palette) { return {kSoul, palette, 0, kBone, kLavaLit, kLavaLight, nullptr, 0, nullptr, 0, kBreath, -1}; }
// The Bridge, C: a giant sun of blood, the horizon in flames, their light in the glass, sparks.
inline constexpr uint64_t kRoofs = Bits({42, 43, 44, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 58, 59, 61, 62}),   // the sky palette's dark pens: what stands before the sky, low in it
                          kLeads = Bits({42, 44, 45, 49, 50, 51, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62});   // the glass wall's, between its panes
inline constexpr Tone kAgainst{{{0, 8, 1, 2}, {255, 70, 12, 10}, {256, 70, 12, 10}, {257, 70, 12, 10}, {258, 70, 12, 10}}}, kPaneRed{{{0, 8, 1, 2}, {60, 70, 12, 6}, {255, 240, 120, 70}, {256, 240, 120, 70}, {257, 240, 120, 70}}};
constexpr Rule Sunlit(uint32_t palette, Grade base = {.3f, .52f, 1.06f, .92f, .92f}, Grade light = kNone, Lamp lamp = kSconces) { return {kBridge, palette, 0, base, light, lamp, nullptr, 0, nullptr, 0, kSparks}; }
inline constexpr Grade kGirder{.3f, .52f, 1.06f, .92f, .92f}, kGirderLit{1, .4f, 1.3f, .35f, .15f}, kHouses{.3f, .36f, 1.1f, .8f, .8f}, kHousesLit{1, .75f, 1.7f, .4f, .16f};
inline constexpr Rule kRules[] = {   // a palette's rules adjacent, the first that holds an index wins
    Sooty(0xffc32a30, kSmoke), Sooty(0xffc30bb0, kSmoke), Sooty(0xffc307a0), Sooty(0xffc30fc0), Sooty(0xffc32100), Sooty(0xffcc6ce0), Sooty(0xffc32620), Sooty(0xffc313c0),
    Sooty(0xffcc64c0), Sooty(0xffcc68d0), Sooty(0xffc317d0), Sooty(0xffcc70f0), Sooty(0xffcc5b90), Sooty(0xffcc60b0), Sooty(0xffc32e40), Sooty(0xffc31cf0),
    {kSubway, 0xffc32510, 0, {1, 1, 1, .86f, .78f}, kNone}, {kSubway, 0xffcc5fa0, 0, {1, 1, 1, .86f, .78f}, kNone},
    {kSubway, 0xffc31be0, 0, kNone, kNone, kMade, &kUnder, 0, nullptr, 0, kSparks, 0, true}, {kSubway, 0xffcc5980, 0, kNone, kNone, kMade, &kRail, 0, nullptr, 0, kSparks, 0, true},
    {kSubway, 0xffcc5870, 0, kNone, kNone, kCoals, &kCoalLow, 0, &kCoalHigh, 0, kSparks, 0, true},
    {kSubway, 0xff921090, 0, {.5f, .92f, .95f, .95f, 1}, {1, 1, 1.7f, .5f, .2f}, kRails, nullptr, 0, nullptr, 0, kSmoke, -2, true},
    {kStreet, kClear, kOpen, kSame, kNone, kSmoke}, {kStreet, kClear, 0, kSame, kNone},
    {kStreet, 0xffccaae0, kVortexDark, kSame, kNone, kSmoke}, {kStreet, 0xffccaae0, 0, {1, 1.35f, 1.05f, 1.3f, 1.2f}, kNone},
    {kStreet, 0xffc39440, kGlassPens, kAsh, kSiege, kMade, nullptr, 0, nullptr, 0, kGlowing, 0, true}, Ashen(0xffc39440), Ashen(0xffc39850), Ashen(0xffc39c60), Ashen(0xffc3a440), Ashen(0xffcc9f30),
    Ablaze(0xffc3ac50), Ablaze(0xffc3b450), Ablaze(0xffc3b040), {kStreet, 0xffc3b860, 0, {1.15f, 1.02f, 1.08f, .9f, .75f}, kNone, kMade, nullptr, 0, nullptr, 0, kSparks},
    {kStreet, 0xffc3a850, 0, {1.1f, 1.25f, 1.1f, 1.2f, 1}, kNone, kMade, nullptr, 0, nullptr, 0, kSparks},
    {kStreet, 0xffc3a030, 0, {.2f, .95f, .98f, .96f, 1.04f}, {1, .35f, 1.4f, .35f, .2f}, kPuddle, nullptr, 0, nullptr, 0, kSparks},
    {kBank, 0xffc36100, kFlame, {1, 1, 1.25f, 1.1f, .8f}, kNone}, {kBank, 0xffc36100, 0, kGraphite, kSconce},
    {kBank, 0xffc36920, 0, kGraphite, kSconce}, {kBank, 0xffc35cf0, 0, kGraphite, kSconce},
    {kBank, 0xffc36510, 0, {1, .62f, .85f, 1, .95f}, kSconce},
    {kBank, 0xffc36d30, 0, kGraphite, kSconce},   // the step: its risers go on in the marble (the sheet left them lighter, a seam)
    {kBank, 0xff9214a0, 0, kBankFloor, kSconce},
    {kBank, 0xffc37910, 0, kBankCity, kNone}, {kBank, 0xffc37d20, 0, kBankCity, kNone}, {kBank, 0xffc38130, 0, kBankCity, kNone},
    {kBank, 0xffc38540, 0, kBankCity, kNone}, {kBank, 0xffc39170, 0, kBankCity, kNone}, {kBank, 0xffc38950, 0, {.9f, .8f, 1, 1, 1}, kNone},
    {kRooftop, 0xffc2f9d0, kRed9, kEmber, kNone, kHaze, nullptr, kCold}, {kRooftop, 0xffc2f9d0, 0, kCity, kNone, kHaze, nullptr, kCold},
    {kRooftop, 0xffc2f5c0, kRed5, kEmber, kNone, kHaze, nullptr, kCold}, {kRooftop, 0xffc2f5c0, 0, kCity, kNone, kHaze, nullptr, kCold},
    {kRooftop, 0xffc2e240, 0, kCity, kNone, kHaze, nullptr, kCold}, {kRooftop, 0xffc2edd0, 0, kCity, kNone, kHaze, nullptr, kCold},
    {kRooftop, 0xffc301f0, 0, kCity, kNone, kHaze, nullptr, kCold}, {kRooftop, 0xffc2f1b0, 0, kCity, kNone, kHaze, nullptr, kCold},
    {kRooftop, 0xffc2fde0, 0, kNone, kNone, kHaze, &kMist, kCold}, {kRooftop, 0xffc2e9d0, 0, kNone, kNone, kHaze, &kMist, kCold},
    {kRooftop, 0xffc2e5d0, 0, {.7f, .74f, 1.05f, .95f, .9f}, kNone, kFoot, nullptr, 0, &kMist},   // the fortress: its foot sinks into the mist, whose palette goes on below row 112 (the sheet left a straight seam)
    {kRooftop, 0xffccaae0, 0, {.9f, .75f, 1, 1, 1}, kNone}, {kRooftop, 0xffcc9300, 0, {.25f, .62f, .92f, 1, 1.12f}, kNone},
    {kRooftop, 0xff9214a0, 0, kSlate, kNone}, {kRooftop, 0xffc2de30, 0, kSlate, kNone}, {kRooftop, 0xffc2d610, 0, kSlate, kNone}, {kRooftop, 0xffc2d200, 0, kSlate, kNone},
    {kRooftop, 0xffc2da20, 0, {.3f, .6f, .9f, 1, 1.14f}, {.3f, .23f, .9f, 1, 1.14f}, kSlab},   // its slab under the fighters lighter than the sheet's: their shadows keep 0.8 of today's contrast
    {kBalcony, 0xffc4f230, 0, kMoss, kTorch, kTorches}, {kBalcony, 0xffc4ee20, 0, kMoss, kTorch, kTorches}, {kBalcony, 0xffc4dfb0, 0, kMoss, kTorch, kTorches},
    {kBalcony, 0xffc4e3b0, 0, kMoss, kTorch, kTorches}, {kBalcony, 0xffc4ebb0, 0, kMoss, kTorch, kTorches}, {kBalcony, 0xffc4f640, 0, kMoss, kTorch, kTorches},
    {kBalcony, 0xffc4fa50, 0, kMoss, kTorch, kTorches}, {kBalcony, 0xff9233c0, 0, {.35f, .92f, .86f, 1, 1.04f}, kTorch, kTorches},
    {kBalcony, 0xffcc9100, 0, {1, 1, 1.2f, 1, .85f}, kNone}, {kBalcony, 0xffc501c0, 0, {1, 1, 1.2f, 1, .85f}, kNone}, {kBalcony, 0xffc4dba0, 0, {1.1f, 1.25f, 1, 1, 1}, kNone},
    {kBalcony, 0xffc4e7b0, 0, {1.2f, .95f, .8f, 1.1f, .8f}, kNone}, {kBalcony, 0xffc4d8d0, 0, kHall, kNone}, {kBalcony, 0xffc4fe60, 0, kHall, kNone},
    {kBridge, kClear, kOpen, kSame, kNone, kSmoke}, {kBridge, kClear, 0, kSame, kNone},
    {kBridge, 0xffc3bda0, kRoofs, kNone, kNone, kSconces, &kAgainst, 0, nullptr, 0, kShade, 0, true}, {kBridge, 0xffc3bda0, 0, kSame, kNone, kSmoke},
    {kBridge, 0xffc3c1b0, kLeads, kNone, kNone, kSconces, &kPaneRed, 0, nullptr, 0, kSparks}, {kBridge, 0xffc3c1b0, 0, kNone, kNone, kSconces, &kPaneRed, 0, nullptr, 0, kGlowing},
    Sunlit(0xffc3c5c0, kHouses, kHousesLit, kAfterglow), Sunlit(0xffc3c9d0, kHouses, kHousesLit, kAfterglow), Sunlit(0xff9220d0, {.2f, .88f, 1, .96f, 1}, {1, .6f, 1.8f, .42f, .2f}, kAfterglow),
    Sunlit(0xffc3e990, kGirder, kGirderLit, kSide), Sunlit(0xffc3ed90, kGirder, kGirderLit, kSide), Sunlit(0xffc3f5b0, kGirder, kGirderLit, kSide),
    Sunlit(0xffc3f1a0), Sunlit(0xffc3d1f0), Sunlit(0xffc3d600), Sunlit(0xffc3cde0), Sunlit(0xffc3da10), Sunlit(0xffc3de20), Sunlit(0xffc3e580), Sunlit(0xffc3e170), Sunlit(0xffcc9f30),
    {kSoul, kClear, kOpen, kSame, kNone, kSmoke}, {kSoul, kClear, 0, kSame, kNone},
    Haunted(0xffc35390), Haunted(0xffc34c30), Haunted(0xffc33bf0), Haunted(0xffc34410), Haunted(0xffc337e0), Haunted(0xffc34820),
    {kSoul, 0xffc35040, 0, kBone, kLavaLit, kLavaLight, nullptr, 0, nullptr, 0, kSparks}, {kSoul, 0xffc333d0, 0, kNone, kNone, kSconces, &kHorizon},
    {kSoul, 0xffc357a0, 0, {.4f, .55f, 1, 1, 1}, {1, .6f, 1.8f, .55f, .15f}, kThorns}, {kSoul, 0xff922490, 0, {.3f, .92f, 1, 1, 1}, {1, .3f, 1.2f, .4f, .1f}, kLavaLight, nullptr, 0, nullptr, 0, kBreath, -1},
    {kSoul, 0xffcc8930, 0, kBreathing, kNone}, {kSoul, 0xffc34000, 0, kBreathing, kNone},
    {kBelltower, kClear, kOpen, kSame, kNone, kNight}, {kBelltower, kClear, 0, kSame, kNone},
    {kBelltower, 0xffc3fba0, kMoonDark, kSame, kNone, kNight}, {kBelltower, 0xffc3fba0, 0, {1, 1.36f, 1, 1, 1}, kNone},
    {kBelltower, 0xffc40aa0, 0, kNightStone, kMoonlit, kMade, nullptr, 0, nullptr, kDust}, {kBelltower, 0xffc3fe70, 0, kNightStone, kMoonlit, kMade, nullptr, 0, nullptr, kDust},
    {kBelltower, 0xffc40280, 0, kNightStone, kMoonlit, kMade, nullptr, 0, nullptr, kDust}, {kBelltower, 0xffc40690, 0, kNightStone, kMoonlit, kMade, nullptr, 0, nullptr, kDust},
    {kBelltower, 0xffc40eb0, 0, kNightStone, kMoonlit, kMade, nullptr, 0, nullptr, kDust}, {kBelltower, 0xffc412c0, 0, kNightStone, kMoonlit, kMade, nullptr, 0, nullptr, kDust},
    {kBelltower, 0xffc417b0, 0, {.22f, .56f, .74f, .9f, 1.34f}, {.25f, 1.11f, .95f, 1.12f, 1.5f}, kMade, nullptr, 0, nullptr, 0x0e1116},
    {kBelltower, 0xffc41bc0, 0, kNightStone, kNone}, {kBelltower, 0xffc41fd0, 0, kNightStone, kNone}, {kBelltower, 0xffc423e0, 0, kNightStone, kNone}, {kBelltower, 0xffc427f0, 0, kNightStone, kNone},   // the spikes' pit under it
    {kTemple, 0xffc42c60, 0, kCrypt, kFire, kMade, nullptr, 0, nullptr, 0, kShaft}, {kTemple, 0xffc43480, 0, kCrypt, kFire, kMade, nullptr, 0, nullptr, 0, kShaft},
    {kTemple, 0xffc444c0, 0, kCrypt, kFire, kMade, nullptr, 0, nullptr, 0, kShaft}, {kTemple, 0xffc43070, 0, kCrypt, kFire, kMade, nullptr, 0, nullptr, 0, kShaft},
    {kTemple, 0xffc43ca0, 0, kCrypt, kFire, kMade, nullptr, 0, nullptr, 0, kShaft}, {kTemple, 0xffc440b0, 0, kCrypt, kFire, kMade, nullptr, 0, nullptr, 0, kShaft},
    {kTemple, 0xffc450f0, 0, kCrypt, kFire, kMade, nullptr, 0, nullptr, 0, kRim, -1}, {kTemple, 0xffc448d0, 0, kCrypt, kFire, kMade, nullptr, 0, nullptr, 0, kRim, -1},
    {kTemple, 0xff922ba0, 0, {.15f, .56f, .78f, .9f, 1.28f}, kFire, kMade, nullptr, 0, nullptr, 0, kStained, -1},
    {kGraveyard, kClear, kOpen, kSame, kNone, kSmoke}, {kGraveyard, kClear, 0, kSame, kNone},
    {kGraveyard, 0xffcc9710, kMoonlitPens, kNone, kNone, kMade, &kMoonDisc, 0, nullptr, 0, kSmoke, .45f}, {kGraveyard, 0xffcc9710, 0, kSame, kNone, kSmoke},
    Moonward(0xffc47fe0, false, &kHills), Moonward(0xffc46fa0, true), Moonward(0xffc473b0, true), Moonward(0xffc46b90, true), Moonward(0xffc48ba0, true), Moonward(0xffcc9b20, true), Moonward(0xffc47bd0, true), Moonward(0xffc48390, true),
    Moonward(0xffc477c0, true), Moonward(0xffc487a0, true), Moonward(0xffc45e90, true), Moonward(0xffc460a0, true), Moonward(0xffc464b0, true), Moonward(0xffc46780, false),
    {kGraveyard, 0xff922fb0, 0, {.2f, .86f, .9f, 1.04f, .94f}, {1, .55f, .75f, 1, .6f}, kPool, nullptr, 0, nullptr, 0, kRays},
    Sparked(0xffc49280, kPitWall, kPitFire, kMade, kSmoke), Sparked(0xffc49640, kPitWall, kPitFire, kMade, kSmoke),
    Sparked(0xffc4a630, kPitStone, kPitRise, kRise), Sparked(0xffc4b650, kPitStone, kPitRise, kRise), Sparked(0xffc4ae40, kPitStone, kPitRise, kRise),
    Sparked(0xffc4b250, kPitStone, kPitRise, kRise), Sparked(0xffc4ca90, kPitStone, kPitRise, kRise), Sparked(0xffc4ce90, kPitStone, kPitRise, kRise), Sparked(0xffc4c680, kPitStone, kPitRise, kRise), Sparked(0xffc4a220, kPitStone, kPitRise, kRise),
    Sparked(0xffc4aa40, kPitStone, kPitRise, kRise), Sparked(0xffc4be60, kPitStone, kPitRise, kRise),   // the right ledge (no sheet shows it): as the left one
    Sparked(0xffc4ba50, kPitWalk, kPitBrink, kBrink), Sparked(0xffc4d2a0, kPitWalk, kPitBrink, kBrink), Sparked(0xffc49e10, kNone, kNone, kMade, kSparks, &kMolten), Sparked(0xffc49a00, {.5f, .7f, 1, 1, 1}, kNone, kMade),
    Sparked(kClear, kSame, kNone, kMade, kSparks, nullptr, kOpen), {kPit, kClear, 0, kSame, kNone},
    {kTemple, kGlass, 0, {1.25f, 1.5f, 1, 1, 1.15f}, kNone}, {kTemple, 0xffcca340, 0, {1, .9f, 1, 1, 1}, kNone}, {kTemple, 0xffc45500, 0, {.8f, .6f, .95f, .9f, 1.25f}, kNone},
};
inline bool Plain(const Grade& g) { return g.sat == 1 && g.gain == 1 && g.r == 1 && g.g == 1 && g.b == 1; }
inline uint32_t Graded(const Grade& g, uint32_t rgb) {
    const float r = float(rgb >> 16 & 255), gr = float(rgb >> 8 & 255), b = float(rgb & 255), l = .299f * r + .587f * gr + .114f * b;
    const auto m = [&](float c, float k) { return std::clamp((l + (c - l) * g.sat) * g.gain * k, 0.f, 255.f); };
    return mk5look::Pack(m(r, g.r), m(gr, g.g), m(b, g.b));
}
// tone() on a live colour: the one the full-light pen takes, times the slot's fade.
inline uint32_t Toned(const Tone& t, uint32_t rgb, float fade) {
    if (fade <= 0) return 0;
    const float l = mk5look::Luma(rgb) / fade;
    size_t k = 0; while (k + 2 < t.size() && l > t[k + 1].l) ++k;
    const float u = std::clamp((l - t[k].l) / (t[k + 1].l - t[k].l), 0.f, 1.f);
    const auto c = [&](float Stop::*q) { return (t[k].*q + (t[k + 1].*q - t[k].*q) * u) * fade; };
    return mk5look::Pack(c(&Stop::r), c(&Stop::g), c(&Stop::b));
}
// The numbers numpy's generator (PCG64) gives for a sheet's seed: its random(), in order.
class Random {
    using Wide = unsigned __int128;
    Wide state, add;
public:
    explicit Random(unsigned seed) {
        struct Start { unsigned seed; uint64_t high, low, add_high, add_low; };   // np.random.PCG64(seed).state
        static constexpr Start kStarts[] = {{4, 8517322375825454835ull, 5722368736861632356ull, 15085204465990324908ull, 12172579930492415065ull}, {3, 17549235812328738701ull, 12103184833025431703ull, 12034810169469137754ull, 3375601353159786015ull},
            {8, 17233682529384853067ull, 14661264504321363931ull, 3296219516337109775ull, 3493541976942057517ull}, {5, 16501402138779226499ull, 15669071083784695790ull, 12641458522751153316ull, 5693125502614643533ull}, {14, 7075001870509190071ull, 17430068480078183258ull, 11416800593474760065ull, 14309617161275319821ull},
            {1, 11266678384032970092ull, 3057519113565879422ull, 10532497697318238357ull, 11644153290110833531ull}, {2, 7576205432023074716ull, 3035966128325428172ull, 6606229073310526373ull, 15108749501222411247ull}, {6, 18008164132537155628ull, 153643967836267036ull, 2603883371337256194ull, 14504933606422033771ull},
            {7, 11316117344166709393ull, 11160554683178229816ull, 14156248039698386623ull, 7388295216453704025ull}, {9, 6665981682204938311ull, 86915659917957071ull, 2583144820526236504ull, 1075227266478823899ull}, {11, 7710392338900243704ull, 12230647357394389358ull, 430282914771530179ull, 12682161369169425227ull}, {12, 15602789394112044972ull, 7836652460388442489ull, 7675827246293940359ull, 4875823745977988523ull}};
        const Start& s = *std::find_if(std::begin(kStarts), std::end(kStarts) - 1, [&](const Start& q) { return q.seed == seed; });
        state = Wide(s.high) << 64 | s.low; add = Wide(s.add_high) << 64 | s.add_low;
    }
    float operator()() {
        state = state * (Wide(2549297995355413924ull) << 64 | 4865540595714422341ull) + add;
        const uint64_t mix = uint64_t(state >> 64) ^ uint64_t(state); const unsigned turn = unsigned(state >> 122);
        return float(double((mix >> turn | mix << (-turn & 63)) >> 11) * 0x1p-53);
    }
};
// The sheets' noise(): octaves of smooth value noise, 0..1, over a table of those numbers. With `wrap` it repeats every
// `wrap` units of y, for a picture that scrolls (the sheet's own within the first).
class Noise {
    std::vector<float> table = std::vector<float>(65536);   // not on the stack: macOS gives a thread 512 KB, and MakeLamp runs on its own
    float At(int x, int y) const { return table[size_t(y & 255) << 8 | size_t(x & 255)]; }
public:
    explicit Noise(unsigned seed) { Random next(seed); for (float& v : table) v = next(); }
    float operator()(float x, float y, int octaves = 4, int wrap = 0) const {
        float sum = 0, total = 0, a = .5f, first = 0;
        for (int k = 0; k < octaves; ++k, a /= 2, x = x * 2 + 17.3f, y = y * 2 + 9.1f, first = first * 2 + 9.1f) {
            const int xi = int(std::floor(x)), yi = int(std::floor(y)), from = int(first), period = wrap << k; float u = x - float(xi), v = y - float(yi); u *= u * (3 - 2 * u); v *= v * (3 - 2 * v);
            const auto row = [&](int at) { return wrap ? from + ((at - from) % period + period) % period : at; }; const int y0 = row(yi), y1 = row(yi + 1);
            sum += a * ((At(xi, y0) * (1 - u) + At(xi + 1, y0) * u) * (1 - v) + (At(xi, y1) * (1 - u) + At(xi + 1, y1) * u) * v); total += a;
        }
        return sum / total;
    }
};
// A lamp's light on its own plane (0..255 of the full light), by plane column and scene row.
// Its sources stand on a plane that moves `pace` columns a camera column: a source at plane column p shows at column
// p - origin - pace (camera - 67) of the wide frame (measured 19/12 over a walk and three jumps: within 1.4 columns).
struct Field {
    static constexpr int kAbove = 24, kHeight = 254 + kAbove, kFrame = 534, kSpan = 544;   // kFrame: the wide frame's columns; kSpan: a row's as Compose runs through it, whole vectors
    uint8_t arena = 0;
    float pace = 0, origin = 0;
    int width = 0;
    std::vector<uint8_t> light;
    std::vector<uint32_t> picture;   // instead of light: the colour itself (0: the pen's)
    template<class F> Field(uint8_t of, float pace_, float origin_, F&& at) : arena(of), pace(pace_), origin(origin_), width(int(std::ceil(origin_ + pace_ * 735)) + 67 + kSpan) {
        const size_t size = size_t(width) * kHeight;
        if constexpr (std::is_same_v<decltype(at(0.f, 0.f)), uint32_t>) picture.resize(size); else light.resize(size);
        for (int y = 0, i = 0; y < kHeight; ++y) for (int x = 0; x < width; ++x, ++i) {
            const auto v = at(float(x), float(y - kAbove));
            if constexpr (std::is_same_v<decltype(v), const uint32_t>) picture[size_t(i)] = v; else light[size_t(i)] = uint8_t(std::clamp(v, 0.f, 1.f) * 255 + .5f);
        }
    }
    int Column(int camera) const { return int(std::lround(origin + pace * float(camera - 67))); }   // the plane column at the wide frame's column 0
};
inline float Glow(float x, float y, float cx, float cy, float rx, float ry) { const float a = (x - cx) / rx, b = (y - cy) / ry; return std::exp(-a * a - b * b); }
inline const Noise& Clouds() { static const Noise noise(4); return noise; }
// A wall with openings: the light that comes through it, 0..1, carried sideways by `lean` a row below `from` and softer on its way; above it, the openings themselves.
inline float Through(std::initializer_list<std::array<float, 2>> walls, float x, float y, float from, float lean, float grown = 0) {
    const float down = std::max(0.f, y - from), soft = y < from ? 1.6f : std::sqrt(9 + (1 + .05f * down) * (1 + .05f * down)), at = x - lean * down;
    float open = 1; for (const auto& w : walls) open -= .5f * (std::erf((at - w[0] + grown) / (soft * 1.4142f)) - std::erf((at - w[1] - grown) / (soft * 1.4142f)));
    return open;
}
constexpr int kSill = 97;   // the Belltower's openings end above this scene row
// The Temple's windows on their plane: the centre and half width of each, the big one's head higher.
struct Window { float x, half, head, arch; };
inline constexpr Window kWindows[] = {{94.5f, 12.5f, 74, 21}, {206.5f, 12.5f, 74, 21}, {323.5f, 34, 68, 30}, {441.5f, 12.5f, 74, 21}, {553.5f, 12.5f, 74, 21}};
constexpr int kDrift = 3000;   // columns the Graveyard's clouds drift before they turn back, minutes later
constexpr int kEmberRows = 276, kFumeRows = 264;   // the Pit's fire light and smoke climb: their pictures repeat after these rows
constexpr int kFogDrift = 1500, kArches = 680;   // kArches: the Soul Chamber's far wall, its columns
// Blood run down a wall from scene row 40: `at` the plane column of the sheet's column 0, `span` where it goes round.
inline Field Bleed(float pace, float at, std::initializer_list<std::array<float, 2>> on) {
    struct Run { float x, end, dark, half; }; std::array<Run, 46> runs; Random next(9);
    for (Run& q : runs) q.x = std::fmod(next() * 900 + 500, 900.f) + at;   // (the sheet's camera stood at 400)
    for (Run& q : runs) { const float l = next(); q.end = 40 + 86 * (.25f + .75f * l * l); }
    for (Run& q : runs) { q.dark = .5f + .5f * next(); q.half = 1.3f * (.5f + .5f * q.dark); }
    return {kSubway, pace, at - pace * 333, [=](float x, float y) {
        if (y < 40 || y > 130 || std::none_of(on.begin(), on.end(), [&](const auto& w) { return x > w[0] && x <= w[1]; })) return 0.f;
        float d = 0; for (const Run& q : runs) for (const float from : {q.x, q.x - 900}) if (const float off = std::abs(x - from); off < 4)
            d = std::max(d, (off < q.half * (1 - .4f * (y - 40) / (q.end - 40)) && y <= q.end ? q.dark : 0.f) + (off * off + (y - q.end) * (y - q.end) < q.half * q.half * 2 ? 1.f : 0.f));
        return std::min(d, 1.f) * .88f; }};
}
// The Street: its vortex's eye, the flames' rows before they repeat, and the windows on the houses' plane.
constexpr float kEye = 277;
constexpr int kFlameRows = 266, kGlassRows = 273;
inline constexpr float kPaneAt[][2] = {{157, 169}, {201, 214}, {246, 261}, {623, 637}, {669, 682}, {714, 727}, {108, 116}, {767, 775}, {852, 860}};
// Three strikes of lightning, each `stripe` columns on: 0..140 the glow round a bolt, over that the bolt itself.
struct Strike { unsigned of, seed; float x; };
inline Field Bolts(Arena arena, float pace, int stripe, float end_, std::initializer_list<Strike> strikes) {
    struct Part { float x0, y0, x1, y1, bright; }; std::array<std::vector<Part>, 3> bolts;
    for (const auto& [of, seed, start] : strikes) {
        Random next(seed); std::vector<Part>& to = bolts[of]; int forks = 3;
        const auto run = [&](auto&& self, float x, float y, float end, float bright, float lean, bool main) -> void {
            while (y < end) {
                const float step = 4 + 6 * next(), there = x + lean * step * .5f + (next() + next() + next() - 1.5f) * 10; to.push_back({x, y, there, y + step, bright});
                if (main && forks && next() < .35f) { --forks; self(self, there, y + step, y + step + (end - y) * .45f, .55f, next() < .5f ? -1.3f : 1.3f, false); }
                x = there; y += step;
            } };
        run(run, start, 8, end_, 1, 0, true);
    }
    return {arena, pace, float(2 * stripe), [=](float x, float y) {
        const int of = std::min(2, int(x) / stripe); x -= float(stripe * of); float glow = 0, core = 0;
        for (const Part& q : bolts[size_t(of)]) {
            const float dx = q.x1 - q.x0, dy = q.y1 - q.y0, t = std::clamp(((x - q.x0) * dx + (y - q.y0) * dy) / (dx * dx + dy * dy), 0.f, 1.f), d = std::hypot(x - q.x0 - t * dx, y - q.y0 - t * dy);
            glow = std::max(glow, q.bright * std::min(.55f, .8f * std::exp(-d * d / 8) + .53f * std::exp(-d * d / 162))); if (d < .75f) core = std::max(core, q.bright);
        }
        return core > 0 ? (140 + 115 * core) / 255 : glow / .55f * 140 / 255; }};
}
inline Field MakeLamp(unsigned lamp) {
    if (lamp == kBolts) return Bolts(kStreet, 0, 534, 100, {{0, 12, kEye + 74}, {1, 7, kEye - 96}, {2, 9, kEye + 22}});
    constexpr float kSunX = 326, kSunY = 82, kSun = 58;   // the Bridge's sun, its radius
    if (lamp == kSunset) { const Noise clouds(7), face(9); return {kBridge, 0, 0, [&](float x, float y) -> uint32_t {
        if (y >= 145) return 0;
        constexpr Stop kSky[] = {{0, 9, 1, 5}, {.45f, 44, 4, 12}, {.8f, 92, 12, 12}, {1, 150, 40, 14}}, kFace[] = {{0, 196, 14, 10}, {.5f, 250, 62, 22}, {1, 255, 168, 62}};
        const auto along = [](const auto& stops, float l) { size_t k = 0; while (k + 2 < std::size(stops) && l > stops[k + 1].l) ++k; const Stop &a = stops[k], &b = stops[k + 1]; const float u = std::clamp((l - a.l) / (b.l - a.l), 0.f, 1.f); return Stop{l, a.r + (b.r - a.r) * u, a.g + (b.g - a.g) * u, a.b + (b.b - a.b) * u}; };
        const float d = std::hypot(x - kSunX, y - kSunY), disc = std::clamp((kSun - d) / 1.5f, 0.f, 1.f), cloud = .55f + .85f * clouds(x / 80 + 19.6f, y / 13), glow = .5f * std::exp(-std::max(0.f, d - kSun) / 34);
        const float band = (y > kSunY + 8 && std::sin((y - kSunY) * .62f) > .45f + .004f * (kSunY + 40 - y) ? .55f : 1.f) * (.82f + .36f * face(x / 14 + 57.7143f, y / 7)); const Stop s = along(kSky, y / 144), f = along(kFace, (y - kSunY + kSun) / (2 * kSun));
        const auto c = [&](float Stop::*q, float g) { return std::min(255.f, (s.*q * cloud + g * glow) * (1 - disc) + std::min(255.f, f.*q * band) * disc); };
        return 0xff000000u | mk5look::Pack(c(&Stop::r, 255), c(&Stop::g, 60), c(&Stop::b, 20)); }}; }
    if (lamp == kBurn) { const Noise noise(5); return {kBridge, 0, 0, [&](float x, float y) { return noise(x / 8 + 86, y / 14, 4, kFlameRows / 14); }}; }
    if (lamp == kReflect) { const Noise noise(11); return {kBridge, .096f, 368, [&](float x, float y) { return noise(x / 10, y / 13, 4, kGlassRows / 13); }}; }   // (on the glass wall's plane: on the world's, as the sheet's, it would run along it)
    if (lamp == kAfterglow) return {kBridge, 0, 0, [](float x, float y) { return y < 204 ? std::clamp(1 - std::abs(x - kSunX) / 330, 0.f, 1.f) * std::clamp((y - 40) / 100, .25f, 1.f) : Glow(x, y, kSunX, 206, 150, 15); }};
    if (lamp == kSide) return {kBridge, 0, 0, [](float x, float y) { return std::clamp(1 - std::abs(x - kSunX) / 330, 0.f, 1.f) * std::clamp((146 - y) / 36, 0.f, 1.f); }};   // (gone at the wall's top: the pillars' palette has some of the wall too, a seam in the sheet)
    if (lamp == kFork) return Bolts(kSoul, .099f, kArches, 132, {{0, 3, 178}, {0, 8, 438}, {1, 1, 72}, {1, 6, 330}, {2, 2, 222}, {2, 14, 486}});   // in the far wall's arches
    if (lamp == kMagma) { const Noise noise(6); return {kSoul, .099f, float(kFogDrift), [&](float x, float y) { return y > 175 ? 0 : noise((x - kFogDrift + 367) / 18, y / 5); }}; }   // (the far wall's plane: on the world's, as the sheet's, it would run past it)
    if (lamp == kLavaLight) return {kSoul, 0, 0, [](float, float y) { return y < 212 ? std::pow(std::clamp((y - 70) / 100, 0.f, 1.f), 1.5f) : std::exp(-(y - 212) / 9); }};
    if (lamp == kThorns) return {kSoul, 0, 0, [](float, float y) { return (200 - y) / 40; }};
    if (lamp == kBreath) return {kSoul, .3988f, 403, [](float x, float y) -> uint32_t {   // the mouth's light on the walls, and on the floor before it
        const bool floor = y >= 212; const float g = 123 * .9f * Glow(x, y, 800, floor ? 216.f : 122.f, 130, floor ? 20.f : 100.f);
        return floor ? mk5look::Pack(.25f * g, 1.2f * g, .35f * g) : mk5look::Pack(.3f * g, 1.3f * g, .4f * g); }};
    if (lamp >= kWhirl && lamp <= kWhirlFar) { const Noise noise(3); return {kStreet, 0, 0, [&](float x, float y) {   // the arms' turn, their cloud, the eye's glow, how far they reach
        const float dx = x - kEye, dy = (y - 8) / .34f, away = std::hypot(dx, dy) + 1;
        if (lamp == kWhirlEye) return Glow(x, y, kEye, 8, 120, 34);
        if (lamp == kWhirlFar) return std::clamp(away / 60, .35f, 1.f) * std::exp(-away / 420);
        const float a = std::atan2(dy, dx), cloud = noise(std::cos(a) * away / 46 + 40, std::sin(a) * away / 46 + 40), turn = (3 * a + std::log(away) * 5.5f + cloud * 5) / 6.2831853f;
        return lamp == kWhirlCloud ? cloud : turn - std::floor(turn); }}; }
    if (lamp == kDusk) return {kStreet, 0, 0, [](float x, float y) { return .1f * std::clamp((y - 100) / 24, 0.f, 1.f) + .474f * .6f * std::clamp(1 - y / 190, 0.f, 1.f) * std::exp(-std::abs(x - kEye) / 260) * (1 - .7f * std::clamp((y - 100) / 50, 0.f, 1.f)); }};
    // (behind the fighters the stone is lighter than the sheet's: they stood out less than before)
    if (lamp == kPuddle) return {kStreet, 0, 0, [](float x, float y) { return Glow(x, y, kEye, 176, 210, 30); }};
    if (lamp == kCityFire) { const Noise noise(6); return {kStreet, 0, 0, [&](float x, float y) { return std::clamp((y - 74) / 46, 0.f, 1.f) * (.4f + .6f * noise((x + 400) / 16, y / 9)); }}; }
    if (lamp == kFlames) { const Noise noise(3); return {kStreet, .3988f, 94, [&](float x, float y) { return noise(x / 5, y / 7, 4, kFlameRows / 7); }}; }
    if (lamp == kPanes) return {kStreet, .3988f, 94, [](float x, float y) { return y >= 66 && y <= 95 && std::any_of(std::begin(kPaneAt), std::end(kPaneAt), [&](const auto& w) { return x >= w[0] && x <= w[1]; }) ? 1.f : 0.f; }};
    if (lamp == kWarm) return {kStreet, .3988f, 94, [](float x, float y) {   // the windows' fire on the stone about them
        const auto over = [](float v, float a, float b) { return .5f * (std::erf((b - v) / 9.9f) - std::erf((a - v) / 9.9f)); }; float g = 0;
        for (const auto& w : kPaneAt) g += 1.7f * over(x, w[0], w[1]) * over(y, 67, 92);
        return g; }};
    if (lamp == kBleed) return Bleed(.099f, 211, {{0, 2000}});
    if (lamp == kBleedPost) return Bleed(.5487f, 710.7f, {{616, 652}, {839, 875}, {1050, 1086}, {1272, 1308}});
    if (lamp == kFog) { const Noise noise(12); return {kSubway, 1, float(67 + kFogDrift), [&](float x, float y) { const float h = (y - 170) / 26, e = std::exp(-h * h); return e < .01f ? 0 : std::min(.62f, std::max(0.f, noise((x - kFogDrift) / 46 + 64, y / 15) - .34f) * e * 1.5f); }}; }
    if (lamp == kCoals) { const Noise noise(3); return {kSubway, 1, 67, [&](float x, float y) { return y < 165 || y > 210 ? 0 : noise(x / 22, y / 12, 3); }}; }
    if (lamp == kRails) return {kSubway, 0, 67, [](float, float y) { return .7f * std::exp(-(y - 203) / 16); }};
    if (lamp == kCones) { const Noise noise(5); return {kSubway, .5487f, 528, [&](float x, float y) {   // each ceiling lamp's cone on the wall, and its wet shine on the floor
        float g = 0; for (const float p : {518.f, 740.f, 962.f, 1184.f, 1406.f}) if (const float off = std::abs(x - p), down = y - 42.7f; y < 144)
            g += down <= 0 ? 0 : std::clamp((34 + down * .5f - off) / 16, 0.f, 1.f) * std::min(down / 4, 1.f) * std::exp(-down / 70);
            else if (y > 204) g += Glow(x, 0, p, 0, 26, 1) * std::min((y - 204) / 8, 1.f) * std::exp(-(y - 204) / 34);
        return g * (y > 204 ? .25f + .75f * noise((x - 528) / 10, y / 1.5f, 3) : 1); }}; }
    if (lamp == kGlare) { const Noise noise(5); return {kPit, 0, 400, [&](float x, float y) { return .5f + .5f * noise(x / 40, y / 46, 3, kEmberRows / 46); }}; }
    if (lamp == kFume) { const Noise noise(14); return {kPit, .25f, 316.75f, [&](float x, float y) { return 2 * (noise(x / 44, y / 24, 4, kFumeRows / 24) - .42f); }}; }
    if (lamp == kClouds) { const Noise noise(8); return {kGraveyard, 0, float(kDrift), [&](float x, float y) { return y >= 132 ? 0 : noise(x / 60, y / 14 + x / 160, 5); }}; }
    if (lamp == kHalo) return {kGraveyard, 0, 0, [](float x, float y) { return std::exp(-std::hypot(x - 176, y - 61) / 46); }};
    if (lamp == kPool) return {kGraveyard, 0, 0, [](float x, float y) { return Glow(x, y, 176, 214, 150, 18); }};
    if (lamp == kRays) { const Noise noise(3); return {kGraveyard, 0, 0, [&](float x, float y) -> uint32_t {   // the moonlight coming down from the moon's place
        const float d = std::max(.01f, std::hypot(x - 176, y - 61)), l = .34f * std::clamp(noise((x - 176) / d * 8 + 40, (y - 61) / d * 8 + 40, 3) * 2.2f - .85f, 0.f, 1.f) * std::exp(-d / 210) * std::clamp((y - 80) / 30, 0.f, 1.f);
        return mk5look::Pack(170 * l, 205 * l, 140 * l); }}; }
    if (lamp == kRise) return {kPit, 0, 0, [](float, float y) { return std::pow(std::clamp((y - 40) / 170, 0.f, 1.f), 1.4f); }};
    if (lamp == kBrink) return {kPit, 0, 0, [](float, float y) { return .6f * std::clamp((206 - y) / 14, 0.f, 1.f) + .5f * std::clamp((y - 226) / 20, 0.f, 1.f); }};
    if (lamp == kTempleFires) return {kTemple, .5487f, 217, [](float x, float y) { float g = 0; for (const float p : {350.f, 500.f, 863.f, 1012.f}) g += .7f * Glow(x, y, p, 72, 34, 40); return g; }};
    if (lamp == kCandles) return {kTemple, 1.2999f, 118, [](float x, float y) { float g = 0; for (int k = 0; k < 9; ++k) g += .4f * Glow(x, y, 226 + 150 * float(k), 178, 34, 26); return g; }};
    if (lamp == kShaft || lamp == kStained || lamp == kRim) return {kTemple, .1739f, 0, [lamp](float x, float y) -> uint32_t {   // the moonlight's dust under each window; on the stone beside it, its edge's glow
        float dust = 0, edge = 0;
        for (const Window& w : kWindows) {
            const float wide = w.half * (1 + .9f * std::clamp((y - 50) / 180, 0.f, 1.f)), over = std::max(0.f, (w.head - y) / w.arch), at = w.half * std::sqrt(std::max(0.f, 1 - over * over)) - std::abs(x - w.x);
            dust += std::clamp((wide - std::abs(x - w.x - std::max(0.f, y - 70) * .17f)) / 7, 0.f, 1.f);
            if (over < 1 && y < 141) edge += std::min(1.f, 1.2f * std::exp(-at * at / 12.5f));
        }
        dust = std::min(1.f, dust * std::clamp((y - 60) / 30, 0.f, 1.f) * std::exp(-std::max(0.f, y - 110) / 120));
        // By the pen's brightness: the brick's is a third of the floor's. The floor where the fighters' shadows fall is lighter than the sheet's: they keep 0.8 of today's contrast.
        const float b = lamp == kRim ? 2.9f * dust : dust, rim = lamp == kRim ? edge : 0, under = lamp == kStained ? .3f * std::clamp((y - 200) / 10, 0.f, 1.f) * std::clamp((252 - y) / 14, 0.f, 1.f) : 0;
        return mk5look::Pack(std::min(255.f, 24 * b + 121 * rim + 96 * under), std::min(255.f, 24 * b + 88 * rim + 111 * under), std::min(255.f, 38 * b + 81 * rim + 157 * under)); }};

    if (lamp == kBellWall) return {kBelltower, .099f, 114, [](float x, float y) {   // the round wall's stone pillars, their corners cut
        return y < 48 ? 0 : Through({{114, 129}, {210, 242}, {326, 356}, {466, 496}, {583, 615}, {696, 714}}, x, y, kSill, .42f, y < kSill ? std::max(0.f, 55 - y) * .5f + std::max(0.f, y - 89) * .6f : 0); }};
    if (lamp == kBellPosts) return {kBelltower, .3988f, 9, [](float x, float y) { return Through({{304, 337}, {480, 513}}, x, y, kSill, .42f); }};
    if (lamp == kBellPillars) return {kBelltower, .6987f, 61, [](float x, float y) {   // and how strong the beam is down its way, dust and all
        const float dust = std::exp(-std::max(0.f, y - 96) / 90) * (.6f + .5f * Clouds()((x - .42f * y) / 12, y / 60)) / .85f;
        return Through({{406, 462}, {661, 717}}, x, y, kSill, .42f) * (y < kSill ? 1 : y < 177 ? (34 + 40 * dust) / 86 * std::min(1.f, (y - 80) / 20) : (63 * std::exp(-std::max(0.f, y - 190) / 55) + 39 * dust) / 84); }};
    if (lamp == kNight) return {kBelltower, .099f, 114, [](float x, float y) -> uint32_t {   // clouds and the moon's glow, on the moon's plane
        if (y >= 100) return 0;
        const float t = std::clamp((y / 96 - .4f) / .6f, 0.f, 1.f), cloud = .7f + .6f * Clouds()((x - 184) / 46, y / 12), moon = .6f * Glow(x, y, 459, 72, 80, 46);
        const auto c = [&](float a, float b, float m) { return std::min(255.f, (a + (b - a) * t) * cloud + m * moon); };
        return 0xff000000u | mk5look::Pack(c(10, 40, 150), c(16, 58, 175), c(46, 110, 230)); }};
    if (lamp == kSconces) return {kBank, .6987f, 274, [](float x, float y) {   // a glow on the wall around each of the two sconces, and its pool on the floor
        float g = 0; for (const float p : {590.7f, 954.f}) g += Glow(x, y, p, 97, 46, 52) + .55f * Glow(x, y, p, 222, 90, 26);
        return g / 1.2f; }};
    if (lamp == kHaze) return {kRooftop, 1, 67, [](float x, float y) { const float h = (y - 168) / 34, e = std::exp(-h * h); return e < .004f ? 0 : .5f * e * (.5f + .5f * Clouds()(x / 60, y / 14)); }};
    if (lamp == kFoot) return {kRooftop, 0, 67, [](float, float y) { const float t = std::clamp((y - 74) / 39, 0.f, 1.f); return t * t * (3 - 2 * t); }};
    if (lamp == kSlab) return {kRooftop, 0, 67, [](float, float y) { return (y - 186) / 14; }};
    return {kBalcony, .6228f, 0, [](float x, float y) {   // the two torches on the wall, and their pools (19/12: 958 frames of a walk, within 0.9 columns)
        float g = 0; for (const float p : {189.6f, 778.3f}) g += Glow(x, y, p, 92, 92, 84) + .7f * Glow(x, y, p, 204, 130, 34);
        return g / 1.2f; }};
}
// Every lamp, made on threads of their own from the first frame with a darker stage on, long before a fight shows one.
inline const std::array<std::shared_future<Field>, kLamps>& Lamps() {
    static const auto all = [] { std::array<std::shared_future<Field>, kLamps> a; for (unsigned k = 0; k < kLamps; ++k) a[k] = std::async(std::launch::async, MakeLamp, k).share(); return a; }();
    return all;
}
// The frame's dark stages (a cache, not state): each ruled slot's pens in their new colour, and the colour full light adds.
struct Stage {
    struct Pen {
        uint32_t base = 0; uint8_t lamp = 0, how = 0, wash = 0, grain = 0;   // lamp: its lamp + 1 (0: no light); wash: the same of its picture, whose colour it takes grain / 128 of
        uint64_t light = 0;                             // red and blue in place, green 32 bits up: one product lights the three
        Pen() = default;
        Pen(uint32_t base_, uint32_t light_, unsigned lamp_, bool mix) : base(base_), lamp(light_ || mix ? uint8_t(lamp_ + 1) : uint8_t(0)), light(uint64_t(light_ & 0xff00) << 32 | (light_ & 0xff00ff)) {
            const auto over = [&](unsigned s) { return (base_ >> s & 255) + (light_ >> s & 255) > 255; };
            if (Painted(lamp_)) { how = kPaint; light = light_; return; }
            how = mix ? kMix : over(0) || over(8) || over(16) ? kHeld : kAdd;
        }
        void Wash(unsigned picture, float k, bool veil = false) { if (!lamp) { lamp = uint8_t(kMade + 1); light = 0; } how = veil ? kVeiled : kWashed; wash = uint8_t(picture + 1); grain = uint8_t(std::min(255.f, k * 128 + .5f)); }
    };
    enum : uint8_t { kAdd, kHeld, kMix, kPaint, kWashed, kVeiled };   // the light added; added and each channel held at 255; the colour it turns the pen to (a haze); the picture's (light: the slot's fade of 256); kHeld, and the picture's added; the same, the picture over it
    uint32_t mask = 0;
    bool on = false;                         // a slot of the frame is ruled
    std::array<uint8_t, 128> ruled{};
    std::array<uint32_t, 128> held{}; uint64_t made_from = 0; uint32_t made_arenas = 0;
    std::vector<uint16_t> live;              // the palette `pens` were made from
    std::vector<Pen> pens;
    struct View { std::array<int, kLights> column{}; } narrow, wide;   // where the frame's column 0 stands on each lamp's light
    std::array<int, kLights> top{};           // and its row 0
    std::array<const uint8_t*, kLights> light{}; std::array<const uint32_t*, kLights> picture{}; std::array<int, kLights> width{};
    std::vector<uint8_t> made; std::array<int, 6> made_at{-1};   // the lights Compose made (a row: the wide frame's, then the arcade's where it stands apart), and of which cameras
    std::vector<uint32_t> drawn;             // kSmoke, kSparks and kGlowing, the same
    uint32_t tick = 0;                       // the presentation's frame: what moves in a stage goes by it, never by the game's state
    bool apart = false;                      // the wide frame's light does not stand where the arcade's does (its camera stops short)
    bool joined = false;                     // it does not, and only the wide frame is shown: the arcade's takes the light of the wide one (Join), made once

    template<class Slot, class Rom> void Read(Slot&& slot, Rom&& rom, const std::vector<uint16_t>& palette, const uint32_t* colours, uint64_t palettes, int camera_x, int camera_y, bool blank = false, bool join = false) {   // join: see joined; blank: no arena on the screen, or nothing but the HUD: no picture, no beams; palettes: a count of the palettes seen, so an equal one is the same palette
        on = apart = joined = false; light = {}; picture.fill(kNothing);
        if (!mask) return;
        const auto& lamps = Lamps();
        uint32_t arenas = 0, seen = 0; std::array<uint32_t, 128> now{};
        for (unsigned s = 0; s < now.size(); ++s) { now[s] = slot(s); for (const Key& k : kKeys) if (now[s] == k.palette) seen |= 1u << k.arena; }
        arenas = mask & seen;
        if (!arenas) { ruled.fill(0); made_arenas = 0; return; }
        const bool stale = palettes != made_from || now != held || arenas != made_arenas; made_from = palettes; made_arenas = arenas;
        if (pens.empty()) { pens.resize(0x8000); live.resize(0x8000); }
        for (unsigned s = 0; stale && s < now.size(); ++s) {
            const Rule* first = now[s] ? std::find_if(std::begin(kRules), std::end(kRules), [&](const Rule& r) { return r.palette == now[s] && arenas >> r.arena & 1; }) : std::end(kRules);
            const uint8_t rule = first == std::end(kRules) ? 0 : uint8_t(first - kRules + 1);
            if ((ruled[s] != rule || held[s] != now[s] || std::memcmp(&live[s * 256], &palette[s * 256], 512))) {
                std::copy_n(palette.begin() + s * 256, 256, live.begin() + s * 256);
                if (!rule) for (unsigned i = 0; i < 256; ++i) pens[s * 256 + i] = {colours[s * 256 + i], 0, 0, false};   // as the arcade's: the scanout then reads every pen here
                else { const float fade = Fade(rom, now[s], &palette[s * 256]); for (unsigned i = 0; i < 256; ++i) {
                    const Rule* r = first; while (r->indices && !(i < 64 && r->indices >> i & 1)) ++r;   // a palette's last rule takes every index
                    const uint32_t rgb = colours[s * 256 + i], lit = r->to ? Toned(*r->to, rgb, fade) : r->haze ? Faded(r->haze, fade) : r->light.gain > 0 ? Graded(r->light, rgb) : 0, light = Painted(r->lamp) ? uint32_t(fade * 256 + .5f) : r->air ? mk5look23::Add(lit, Faded(r->air, fade)) : lit;
                    pens[s * 256 + i] = {r->tone ? Toned(*r->tone, rgb, fade) : Plain(r->base) ? rgb : Graded(r->base, rgb), light, r->lamp, r->to || r->haze};
                    if (r->wash) pens[s * 256 + i].Wash(r->wash, r->grain < 0 ? -r->grain * mk5look::Luma(rgb) / 123 : fade * (r->grain > 0 ? r->grain : 1), r->veil);
                } }
            }
            ruled[s] = rule;
        }
        held = now; on = std::any_of(ruled.begin(), ruled.end(), [](uint8_t r) { return r != 0; });
        const int shown = std::clamp(camera_x, 67, 734);   // the wide frame's camera
        for (unsigned k = 0; k < kLamps; ++k) if (const Field& f = lamps[k].get(); arenas >> f.arena & 1) {
            if (f.light.empty()) { if (!blank) picture[k] = f.picture.data(); } else light[k] = f.light.data();
            width[k] = f.width;
            top[k] = camera_y + Field::kAbove;
            for (const auto& p : kPassages) if (f.arena == p[0] && seen >> p[1] & 1 && camera_y > -Field::kAbove) top[k] -= kPassage;
            wide.column[k] = std::clamp(f.Column(shown), 0, f.width - Field::kSpan); narrow.column[k] = std::clamp(f.Column(camera_x) + 67, 0, f.width - Field::kSpan);
            apart |= f.pace != 0 ? wide.column[k] + 67 != narrow.column[k] : f.arena == kGraveyard && shown != camera_x;   // (its sky stands still: one pen of it, two columns)
        }
        if (join && apart) { apart = false; joined = true; }
        for (const int of : {kSubway, kStreet, kBelltower, kTemple, kPit, kGraveyard, kSoul, kBridge}) if (arenas >> of & 1) Compose({camera_x, top[of == kSubway ? kFog : of == kStreet ? kWhirl : of == kTemple ? kCandles : of == kPit ? kRise : of == kGraveyard ? kHalo : of == kSoul ? kMagma : of == kBridge ? kBurn : kBellWall], int(blank), int(apart), of, Moves(of) ? int(tick) : 0});
        glass = -1;
        if (arenas >> kTemple & 1 && !blank) {
            for (unsigned s = 0; s < now.size(); ++s) if (now[s] == kGlass) glass = int(s);
            if (cast.empty()) cast = lamps[kStained].get().picture;
            picture[kStained] = cast.data();
        }
    }
    // The Temple's glass as the game draws it: its pens, kept once seen (the four small windows are one figure), and their
    // light on the floor in the palette's colours. `pens`: the arcade's page from its first pixel shown, rows `stride` apart.
    int glass = -1; unsigned turn = 0;       // the slot that holds its palette (-1: none); after the first frame an eighth of its rows a frame
    bool more = false;                       // pens seen that `cast` does not show yet
    std::array<uint8_t, 108 * 110> seen{};   // a pen's index + 1, by scene row from 36: a small window in 34 columns, the big one in 76
    std::vector<uint32_t> cast;              // kStained's picture with that light over it
    template<class Rom> void Glass(const uint16_t* pens_, size_t stride, int rows, int columns, Rom&& rom) {
        if (glass < 0) { turn = 0; return; }
        for (const Window& w : kWindows) {
            const bool big = w.half > 20; const int half = int(w.half), left = int(w.x - .5f) - half, from = std::max(0, narrow.column[kStained] - left), to = std::min(2 * half + 2, narrow.column[kStained] + columns - left);
            for (int y = std::max(40, top[kStained] - Field::kAbove); y < 139 && y - top[kStained] + Field::kAbove < rows; ++y) {
                if (turn && unsigned(y) % 8 != turn % 8) continue;
                const uint16_t* const row = pens_ + size_t(y - top[kStained] + Field::kAbove) * stride; uint8_t* const kept = &seen[size_t(y - 36) * 110 + (big ? 38 : 4)];
                for (int x = from; x < to; ++x) if (const uint16_t pen = row[x + left - narrow.column[kStained]]; pen >> 8 == glass && !kept[x]) { kept[x] = uint8_t((pen & 255) + 1); more = true; }
            }
        }
        if (turn++ % 8 || !more) return;
        more = false;
        std::array<std::array<float, 3>, 256> of{};
        for (unsigned i = 0, n = std::min(unsigned(rom(kGlass)), 255u); i < n; ++i) { const uint16_t c = rom(kGlass + 16 + 16 * i); of[i + 1] = {mk5look23::Blue(c >> 10), mk5look23::Blue(c >> 5), mk5look23::Blue(c)}; }
        constexpr float kSoft[] = {.3325f, .2349f, .0829f, .0146f};   // a gaussian of 1.2
        std::vector<std::array<float, 3>> across(seen.size()), soft(seen.size());
        for (const int step : {1, 110}) for (size_t i = 330; i + 330 < seen.size(); ++i) for (int k = -3; k <= 3; ++k) for (size_t c = 0; c < 3; ++c)
            (step == 1 ? across : soft)[i][c] += kSoft[std::abs(k)] * (step == 1 ? of[seen[i + size_t(k)]] : across[i + size_t(k * 110)])[c];
        const Field& floor = Lamps()[kStained].get(); cast = floor.picture;
        for (const Window& w : kWindows) for (int y = 201; y < 254; ++y) {   // the glass upside down, wider and further right as it comes near
            const float k = float(y - 200) / 54, z = 1.5f + .9f * k, sy = 132 - 92 * k - 36, middle = w.x + 26 * k + 14, reach = (w.half + 3) * z; const bool big = w.half > 20;
            for (int x = int(middle - reach); x < int(middle + reach); ++x) {
                const float sx = (float(x) - middle) / z + (big ? 72.5f : 16.5f); const size_t i = size_t(sy) * 110 + size_t(sx); const float u = sx - std::floor(sx), v = sy - std::floor(sy);
                const auto c = [&](size_t q) { return .95f * ((soft[i][q] * (1 - u) + soft[i + 1][q] * u) * (1 - v) + (soft[i + 110][q] * (1 - u) + soft[i + 111][q] * u) * v); };
                uint32_t& to = cast[size_t(y + Field::kAbove) * size_t(floor.width) + size_t(x)]; to = mk5look23::Add(to, mk5look::Pack(c(0), c(1), c(2)));
            }
        }
    }
    // After Glass, which reads the arcade's page at its own columns. move: the wide frame's column of the arcade's first, below 0 where
    // the arcade's camera passes its limit (mk5wide::kOvershoot): those columns are not shown, and a table's first row has none before it.
    int moved = 0, loose = -1;               // joined: move, and the last frame row whose light may not stand at it
    void Join(int move) { moved = move; loose = move < 0 ? -*std::min_element(top.begin(), top.end()) : -1; for (unsigned k = 0; k < kLights; ++k) narrow.column[k] = wide.column[k] + move; }
    bool Aside(size_t x, int source, size_t y) const { return joined && (int(x) - source != moved || int(y) <= loose); }   // a wide pixel not under the light its arcade pixel took (the HUD's: no offset)
    // What each arena makes of its tables: where the camera stands, how far down, no arena on the screen, the two views apart, which, when.
    static constexpr int kStride = 2 * Field::kSpan;
    static constexpr bool Moves(int arena) { return arena >= kGraveyard || arena <= kStreet || arena == kSoul || arena == kBridge; }
    void Compose(const std::array<int, 6>& at) {
        for (unsigned k = kMade; k < kLights; ++k) { width[k] = kStride; top[k] = 0; wide.column[k] = 0; narrow.column[k] = apart ? Field::kSpan : 67; }
        if (made.empty()) made.resize(size_t(kStride) * 254);
        light[kMade] = made.data();
        if (Moves(at[4])) { if (drawn.empty()) drawn.resize(made.size() * (kLights - kSmoke)); if (!at[2]) for (unsigned k = kSmoke; k < kLights; ++k) picture[k] = drawn.data() + (k - kSmoke) * made.size(); }
        if (at == made_at) return;
        made_at = at;
        if (at[2]) { std::fill(made.begin(), made.end(), uint8_t(0)); return; }   // no arena: the pit under the tower
        for (const View* v : {&wide, &narrow}) if (v == &wide || apart) {
            const size_t from = v == &wide ? 0 : Field::kSpan;
            for (int y = 0; y < 254; ++y) if (uint8_t* const to = &made[size_t(y) * kStride + from]; at[4] == kBelltower) Moonlight(*v, y, to); else if (at[4] == kTemple) Fires(*v, y, to); else if (uint32_t* const sky = &drawn[size_t(y) * kStride + from]; at[4] == kPit) Below(*v, y, to, sky); else if (at[4] == kSubway) Inferno(*v, y, to, sky, sky + made.size()); else if (at[4] == kStreet) Vortex(*v, y, to, sky); else if (at[4] == kSoul) Void(*v, y, sky); else if (at[4] == kBridge) Horizon(*v, y, sky); else Storm(*v, y, sky);
        }
        if (at[4] == kSoul) Souls(at[0], at[1] - Field::kAbove);
        if (at[4] == kBridge) Sparks(8, 240, 0, 200, .5f, 0xd97f33, {kSmoke, kSparks, kGlowing, kShade}, at[0], at[1] - Field::kAbove);
        if (at[4] == kStreet) Sparks(4, 260, 0, 200, .6f, 0xd9772a, {kSmoke, kSparks, kGlowing}, at[0], at[1] - Field::kAbove);
        if (at[4] == kSubway) Sparks(2, 150, 60, 215, 1, 0xcc7830, {kSmoke, kSparks}, at[0], at[1] - Field::kAbove);
        if (at[4] == kPit) {
            std::fill(drawn.begin() + std::ptrdiff_t(made.size()), drawn.begin() + std::ptrdiff_t(2 * made.size()), 0u);
            Sparks(3, 300, 30, 250, .5f, 0xe69036, {kSmoke, kSparks}, at[0], at[1] - Field::kAbove);
        }
    }
    // The moonlight of the Belltower: what its three planes let through, and the openings' edges alight on the stone and the wood beside them.
    void Moonlight(const View& v, int y, uint8_t* __restrict to) const {
        std::array<uint8_t, Field::kSpan> open{};
        const uint8_t *const a = Along(v, kBellWall, unsigned(y)), *const b = Along(v, kBellPosts, unsigned(y)), *const c = Along(v, kBellPillars, unsigned(y));
        uint8_t* __restrict through = y + top[kBellWall] - Field::kAbove < kSill ? open.data() : to;
        for (int x = 0; x < Field::kSpan; ++x) through[x] = uint8_t((a[x] * b[x] / 256 + 1) * c[x] / 256);
        if (through != to) for (int x = 1; x + 1 < Field::kSpan; ++x) { const int d = open[size_t(x) + 1] - open[size_t(x) - 1], e = (d < 0 ? -d : d) * 5 / 4; to[x] = uint8_t(e > 255 ? 255 : e); }
    }
    // The Temple's fires, on two planes.
    void Fires(const View& v, int y, uint8_t* __restrict to) const {
        const uint8_t *const a = Along(v, kTempleFires, unsigned(y)), *const b = Along(v, kCandles, unsigned(y));
        for (int x = 0; x < Field::kSpan; ++x) { const int l = a[x] + b[x]; to[x] = uint8_t(l > 255 ? 255 : l); }
    }
    // The Pit 3: the light of the fire below, climbing, and the smoke over it.
    void Below(const View& v, int y, uint8_t* __restrict to, uint32_t* __restrict smoke) const {
        const int row = y + top[kRise] - Field::kAbove;
        const float rise = std::clamp(float(row - 30) / 160, 0.f, 1.f), thick = std::clamp(float(row - 60) / 100, 0.f, 1.f);
        const int up = int(256 * std::pow(rise, 1.7f)), fume = int(102 * thick);   // (kFume holds twice the sheet's smoke, at .8)
        const auto along = [&](Lamp k, int rows, uint32_t climbed) { return light[k] + size_t((row + Field::kAbove + int(climbed % unsigned(rows)) + rows) % rows) * size_t(width[k]) + size_t(v.column[k]); };
        const uint8_t *const a = along(kGlare, kEmberRows, tick / 2), *const b = along(kFume, kFumeRows, tick * 2 / 3);
        for (int x = 0; x < Field::kSpan; ++x) { const int s = b[x] * fume >> 8; to[x] = uint8_t((a[x] * up >> 8) * (255 - s) >> 8); smoke[x] = uint32_t(190 * s >> 8) << 16 | uint32_t(92 * s >> 8) << 8 | uint32_t(36 * s >> 8); }
    }
    // The Subway: the embers' light on the walls and the lamps' cones; over the pens, the blood and the smoke (`wall` also
    // the floor's: the rails' heat and the lamps' shine, by its pens' brightness; `rest` every other palette's).
    void Inferno(const View& v, int y, uint8_t* __restrict to, uint32_t* __restrict wall, uint32_t* __restrict rest) const {
        const int row = y + top[kFog] - Field::kAbove; if (row < -90) return;   // (an uppercut's passage: the arena above it)
        const int gone = int(tick / 4 % unsigned(2 * kFogDrift)), part = int(tick % 4) * 64, turn = gone < kFogDrift ? gone : 2 * kFogDrift - 1 - gone, next = gone < kFogDrift ? 1 : -1;
        const uint8_t *const cone = Along(v, kCones, unsigned(y)), *const fog = Along(v, kFog, unsigned(y)) - std::max(1, turn), *const blood = Along(v, kBleed, unsigned(y)), *const post = Along(v, kBleedPost, unsigned(y));
        const int rise = row >= 172 ? 0 : int(255 * std::pow(std::clamp(float(row - 40) / 150, 0.f, 1.f), 1.6f)); const bool floor = row > 150;
        const float hot = floor ? std::max(0.f, .7f * std::exp(-float(row - 203) / 16) - 1) : 0; const int red = int(178 * hot), green = int(21 * hot), blue = int(8 * hot);
        const uint8_t* const beside = fog - next;
        const auto over = [](uint32_t f, uint32_t b, uint32_t r, uint32_t g, uint32_t l) {   // the smoke over the blood, each a colour over what is under it
            const uint32_t k = 256 - f, a = 255 - ((255 - b) * k >> 8); return a << 24 | std::min(255u, ((92 * b >> 8) * k >> 8) + (150 * f >> 8) + r) << 16 | std::min(255u, (2 * b >> 8) + (44 * f >> 8) + g) << 8 | std::min(255u, (4 * b >> 8) + (26 * f >> 8) + l); };
        const auto smoke = [&](int x) { return uint32_t(fog[x] * (256 - part) + beside[x] * part) >> 8; };
        if (floor) {
            for (int x = 0; x < Field::kSpan; ++x) to[x] = uint8_t(rise);
            for (int x = 0; x < Field::kSpan; ++x) { const uint32_t c = cone[x] * 110u >> 8; wall[x] = over(smoke(x), 0, uint32_t(red) + c, uint32_t(green) + c * 190 / 255, uint32_t(blue) + c * 150 / 255); }
            for (int x = 0; x < Field::kSpan; ++x) rest[x] = over(smoke(x), post[x], 0, 0, 0);
            return;
        }
        for (int x = 0; x < Field::kSpan; ++x) { const int l = rise + (cone[x] * 126 >> 8); to[x] = uint8_t(l > 255 ? 255 : l); }
        for (int x = 0; x < Field::kSpan; ++x) { const uint32_t c = cone[x]; wall[x] = over(smoke(x), blood[x], c * 4 >> 8, c * 12 >> 8, c * 14 >> 8); }
        for (int x = 0; x < Field::kSpan; ++x) { const uint32_t c = cone[x]; rest[x] = over(smoke(x), post[x], 0, c * 12 >> 8, c * 14 >> 8); }
    }
    // The Street: the vortex turning, lightning now and then, the fire behind the windows and its light on the houses.
    void Vortex(const View& v, int y, uint8_t* __restrict to, uint32_t* __restrict sky) const {
        static const auto kArm = [] { std::array<float, 256> t{}; for (size_t i = 0; i < 256; ++i) t[i] = .75f * (.5f + .5f * std::sin(float(i) * 6.2831853f / 255)) - .38f; return t; }();
        static const auto kBlood = [] { std::array<std::array<float, 3>, 256> t{}; constexpr Stop kStops[] = {{0, 9, 2, 5}, {.35f, 62, 6, 10}, {.7f, 168, 26, 14}, {1, 255, 120, 44}};
            for (int i = 0; i < 256; ++i) { const float l = float(i) / 255; int k = 0; while (k < 2 && l > kStops[k + 1].l) ++k; const Stop &a = kStops[k], &b = kStops[k + 1]; const float u = (l - a.l) / (b.l - a.l); t[size_t(i)] = {a.r + (b.r - a.r) * u, a.g + (b.g - a.g) * u, a.b + (b.b - a.b) * u}; } return t; }();
        const int row = y + top[kWhirl] - Field::kAbove; if (row >= 254) return;   // (an uppercut's passage: the arena under it)
        uint32_t *const sparks = sky + made.size(), *const glowing = sparks + made.size(); std::fill_n(sparks, Field::kSpan, 0u);
        const uint8_t *const dusk = Along(v, kDusk, unsigned(y)), *const warm = Along(v, kWarm, unsigned(y)), *const pane = Along(v, kPanes, unsigned(y)), *const flame = light[kFlames] + size_t((row + Field::kAbove + int(tick / 2 % unsigned(kFlameRows)) + kFlameRows) % kFlameRows) * size_t(width[kFlames]) + size_t(v.column[kFlames]);
        const int flicker = 225 + int(20 * std::sin(float(tick % 100000u) * .21f) + 11 * std::sin(float(tick % 100000u) * .47f));
        for (int x = 0; x < Field::kSpan; ++x) { const int l = dusk[x] + (warm[x] * flicker >> 8); to[x] = uint8_t(l > 255 ? 255 : l); }
        for (int x = 0; x < Field::kSpan; ++x) if (glowing[x] = 0; pane[x]) {
            const float t = std::clamp(float(row - 60) / 36 + float(flame[x]) / 510 - .2f, 0.f, 1.f) * 2, u = t < 1 ? t : t - 1; const bool low = t < 1;
            glowing[x] = 0xff000000u | mk5look::Pack(low ? 70 + 144 * u : 214 + 41 * u, low ? 14 + 70 * u : 84 + 112 * u, low ? 2 + 8 * u : 10 + 60 * u);
        }
        if (row > 165) { std::fill_n(sky, Field::kSpan, 0xff000000u); return; }
        const int since = int(tick % 290); const float flash = since < 3 ? 1.f : since < 7 ? .35f : since < 11 ? .9f : since < 40 ? .02f * float(40 - since) : 0.f;
        const uint8_t *const turn = Along(v, kWhirl, unsigned(y)), *const cloud = Along(v, kWhirlCloud, unsigned(y)), *const eye = Along(v, kWhirlEye, unsigned(y)), *const reach = Along(v, kWhirlFar, unsigned(y)), *const bolt = Along(v, kBolts, unsigned(y)) - 1068 + 534 * int(tick / 290 % 3);
        const float low = std::clamp(float(row - 60) / 60, 0.f, 1.f); const unsigned gone = unsigned(tick * 3 / 10);
        std::array<float, Field::kSpan> arm, red, green, blue, glow, halo, core;
        for (int x = 0; x < Field::kSpan; ++x) arm[size_t(x)] = kArm[(turn[x] + gone) & 255];
        for (int x = 0; x < Field::kSpan; ++x) { const float a = (arm[size_t(x)] + float(cloud[x]) * (.55f / 255)) * 1.5f, b = a < 0 ? 0 : a; arm[size_t(x)] = (b > 1 ? 1 : b) * float(reach[x]); }
        for (int x = 0; x < Field::kSpan; ++x) { const auto& c = kBlood[size_t(arm[size_t(x)])]; red[size_t(x)] = c[0]; green[size_t(x)] = c[1]; blue[size_t(x)] = c[2]; }
        for (int x = 0; x < Field::kSpan; ++x) {
            const float h = float(bolt[x]) / 140, k = float(bolt[x]) - 140; const size_t q = size_t(x);
            glow[q] = float(eye[x]) * (.5f / 255); halo[q] = flash * (.12f + (h > 1 ? 1 : h) * .55f); core[q] = flash * (k < 0 ? 0 : k) / 115;
        }
        for (int x = 0; x < Field::kSpan; ++x) {
            const size_t q = size_t(x); const auto sum = [&](float a, float e, float l, float h, float k) { const float c = a + e * glow[q] + l * low * low + h * halo[q] + k * core[q]; return uint32_t(int((c > 255 ? 255 : c) + .5f)); };
            sky[x] = 0xff000000u | sum(red[q], 150, 130, 255, 255) << 16 | sum(green[q], 40, 38, 120, 236) << 8 | sum(blue[q], 16, 8, 110, 226);
        }
    }
    // The Bridge's sky: the sun, the flames climbing before it, and their light on the glass wall; `shade`: the sky's dark pens' (cloud high up, a roof low down).
    void Horizon(const View& v, int y, uint32_t* __restrict sky) const {
        static const auto kFire = [] { std::array<std::array<uint32_t, 256>, 2> t{};   // the flames, and their light on the panes (.8 of it)
            for (int i = 0; i < 256; ++i) { const float l = float(i) / 255, a = std::min(1.f, l * 2), b = std::max(0.f, l * 2 - 1), c = std::min(1.f, l / .6f), d = std::max(0.f, (l - .6f) / .4f);
                t[0][size_t(i)] = mk5look::Pack(160 * a + 95 * b, 50 * a + 150 * b, 6 * a + 84 * b); t[1][size_t(i)] = mk5look::Pack(136 * c + 68 * d, 36.8f * c + 99.2f * d, 6.4f * c + 41.6f * d); } return t; }();
        const int row = y + top[kBurn] - Field::kAbove; uint32_t *const sparks = sky + made.size(), *const panes = sparks + made.size(), *const shade = panes + made.size();
        std::fill_n(sparks, Field::kSpan, 0u); std::fill_n(panes, Field::kSpan, 0u); std::fill_n(shade, Field::kSpan, 0u); if (row >= 146) { std::fill_n(sky, Field::kSpan, 0u); return; }
        const auto along = [&](Lamp k, int rows, uint32_t climbed) { return light[k] + size_t((row + Field::kAbove + int(climbed % unsigned(rows)) + rows) % rows) * size_t(width[k]) + size_t(v.column[k]); };
        const uint8_t *const burn = along(kBurn, kFlameRows, tick / 2), *const glass = along(kReflect, kGlassRows, tick / 3); const uint32_t* const sun = reinterpret_cast<const uint32_t*>(Along(v, kSunset, unsigned(y)));
        const float low = std::clamp(float(row - 104) / 40, 0.f, 1.f) - 1.12f, strong = std::clamp(float(row + 30) / 150, 0.f, 1.f);
        for (int x = 0; x < Field::kSpan; ++x) {
            const float f = row > 100 ? std::clamp((float(burn[x]) * (1.2f / 255) + low) * 2.4f, 0.f, 1.f) : 0, g = std::clamp(float(glass[x]) * (1.5f / 255) - .35f, 0.f, 1.f) * strong;
            sky[x] = 0xff000000u | (f > 0 ? mk5look23::Add(sun[x], kFire[0][size_t(f * 255)]) : sun[x]); panes[x] = kFire[1][size_t(g * 255)]; if (row <= 82) shade[x] = sky[x];
        }
    }
    // The Soul Chamber's void: lava on its horizon, lightning now and then, its green haze after it; `walls`: that haze and the mouth's breath on the far wall.
    std::array<std::array<uint32_t, 256>, 2> strike{};   // the frame's: the haze by the bolt's byte, the bolt
    void Void(const View& v, int y, uint32_t* __restrict sky) {
        static const auto kLava = [] { std::array<uint32_t, 256> t{}; constexpr Stop kStops[] = {{0, 4, 8, 8}, {.58f, 14, 10, 8}, {.74f, 84, 18, 6}, {.88f, 214, 66, 10}, {1, 255, 178, 60}};
            for (int i = 0; i < 256; ++i) { const float l = float(i) / 255; int k = 0; while (k < 3 && l > kStops[k + 1].l) ++k; const Stop &a = kStops[k], &b = kStops[k + 1]; const float u = (l - a.l) / (b.l - a.l); t[size_t(i)] = 0xff000000u | mk5look::Pack(a.r + (b.r - a.r) * u, a.g + (b.g - a.g) * u, a.b + (b.b - a.b) * u); } return t; }();
        const int since = int(tick % 170);
        if (!y) for (int b = 0; b < 256; ++b) {
            const float flash = since < 3 ? 1.f : since < 7 ? .35f : since < 11 ? .9f : since < 45 ? .9f * float(45 - since) / 34 : 0.f, haze = std::max(flash, since < 11 ? 0.f : .9f * float(170 - since) / 159) * .45f / 140;
            const float h = haze * float(std::min(b, 140)), c = flash * float(std::max(0, b - 140)) / 115; strike[0][size_t(b)] = mk5look::Pack(60 * h, 255 * h, 110 * h); strike[1][size_t(b)] = mk5look::Pack(225 * c, 255 * c, 230 * c);
        }
        const int row = y + top[kMagma] - Field::kAbove; uint32_t* const walls = sky + made.size();
        if (row >= 175 || row < -90) { std::fill_n(sky, Field::kSpan, 0u); std::fill_n(walls, Field::kSpan, 0u); return; }   // (an uppercut's passage: the arena above it)
        const int gone = int(tick / 4 % unsigned(2 * kFogDrift)), part = int(tick % 4) * 64, turn = gone < kFogDrift ? gone : 2 * kFogDrift - 1 - gone, next = gone < kFogDrift ? 1 : -1;
        const uint8_t *const magma = Along(v, kMagma, unsigned(y)) - std::max(1, turn), *const bolt = Along(v, kFork, unsigned(y)) - 2 * kArches + kArches * int(tick / 170 % 3);
        const uint32_t* const breath = reinterpret_cast<const uint32_t*>(Along(v, kBreath, unsigned(y)));
        for (int x = 0; x < Field::kSpan; ++x) {
            const int t = row * 255 / 171 + ((magma[x] * (256 - part) + magma[x - next] * part) * 36 >> 16) - 18; const uint32_t b = breath[x];
            sky[x] = kLava[size_t(std::clamp(t, 0, 255))]; walls[x] = ((b & 0xff00ff) * 75 >> 8 & 0xff00ff) | ((b & 0xff00) * 75 >> 8 & 0xff00);   // (75: the far wall's brightness, of 256 for 123)
            if (!bolt[x]) continue;
            walls[x] = mk5look23::Add(walls[x], strike[0][bolt[x]]); sky[x] = 0xff000000u | mk5look23::Add(mk5look23::Add(sky[x], strike[0][bolt[x]]), strike[1][bolt[x]]);
        }
    }
    // The souls in it, rising from the lava, each its head and the wisp it trails, before the far wall.
    void Souls(int camera, int down) {
        struct Soul { float x, y, bright, sway; }; constexpr float kReach = 760, kHigh = 142;
        static const auto kSouls = [] { std::array<Soul, 62> a{}; Random next(5); for (Soul& q : a) q.x = next() * kReach; for (Soul& q : a) q.y = next() * kHigh; for (Soul& q : a) q.bright = .5f + .5f * next(); for (Soul& q : a) q.sway = next() * 6; return a; }();
        static const auto kBell = [] { std::array<float, 64> t{}; for (size_t i = 0; i < 64; ++i) t[i] = std::exp(-float(i) / 10); return t; }();
        const auto bell = [](float d, float ten) { const int i = int(d * d * ten); return i < 64 ? kBell[size_t(i)] : 0.f; }; const float now = float(tick % 1000000u);
        for (const Soul& q : kSouls) {
            const float gone = std::fmod(q.y - now * (.12f + .3f * q.bright), kHigh), y = gone < 0 ? gone + kHigh : gone, alive = q.bright * std::clamp(y / 24, 0.f, 1.f) * std::clamp((kHigh - y) / 12, 0.f, 1.f), tail = 46 * (.5f + .5f * q.bright);
            for (const View* v : {&wide, &narrow}) if (v == &wide || apart) {
                float at = std::fmod(q.x - 40 + kReach * 2 - float(v == &wide ? std::clamp(camera, 67, 734) : camera) * .2f, kReach); if (at > kReach - 20) at -= kReach;
                for (int k = -6; k < int(tail); ++k) {
                    const int row = int(8 + y) + k - down; if (row < 0 || row > 253 || row + down >= 175) continue;
                    const float t = std::max(0.f, float(k) / tail), body = k < 0 ? 0 : alive * .75f * (1 - t) * std::sqrt(std::sqrt(1 - t)), half = 3.4f * (1 - t) + .8f, middle = at + 5 * std::sin(float(k) / 9 + q.sway + now * .05f) * t, head = k < 12 ? alive * .8f * bell(float(k) - 2, .625f) : 0, ten = 10 / (half * half);
                    if (body + head < .01f) continue;
                    const float less = head > 0 ? std::min(middle - 2.6f * half, at - 7.8f) : middle - 2.6f * half, more = head > 0 ? std::max(middle + 2.6f * half, at + 7.8f) : middle + 2.6f * half;
                    for (int x = std::max(v == &wide ? 0 : 67, int(std::max(less, middle - 10))), to = std::min(Field::kFrame, int(std::min(more, middle + 10)) + 1); x < to; ++x) {
                        const float b = body * bell(float(x) - middle, ten), h = head > 0 ? head * bell(float(x) - at, 10.f / 9) : 0; if (b + h < .01f) continue;
                        const uint32_t c = mk5look::Pack(std::min(255.f, 110 * b + 210 * h), std::min(255.f, 255 * (b + h)), std::min(255.f, 150 * b + 215 * h));
                        for (const Lamp on_ : {kSmoke, kSparks}) { uint32_t& p = drawn[size_t(on_ - kSmoke) * made.size() + size_t(row) * kStride + (v == &wide ? 0 : Field::kSpan - 67) + size_t(x)]; p = (p & 0xff000000) | mk5look23::Add(p, c); }
                    }
                }
            }
        }
    }
    // The Graveyard's sky: clouds drifting, lit by the moon behind them, darker away from it.
    void Storm(const View& v, int y, uint32_t* __restrict sky) const {
        static const auto kCloud = [] { std::array<std::array<float, 3>, 256> t{}; constexpr float kStops[3][3] = {{4, 9, 9}, {24, 44, 36}, {92, 122, 88}};
            for (int i = 0; i < 256; ++i) { const float u = std::clamp(float(i) / 255 * 1.5f - .25f, 0.f, 1.f) * 2; const int k = u < 1 ? 0 : 1; for (size_t c = 0; c < 3; ++c) t[size_t(i)][c] = kStops[k][c] + (kStops[k + 1][c] - kStops[k][c]) * (u - float(k)); } return t; }();
        const int row = y + top[kHalo] - Field::kAbove; if (row > 150) { std::fill_n(sky, Field::kSpan, 0xff030505u); return; }   // (what shows between the hills' foot and the grass)
        const float deep = std::clamp(.7f + float(row) * .55f / 130, .7f, 1.25f) * std::clamp(float(150 - row) / 20, 0.f, 1.f), gone = std::fmod(float(tick % 10000000u) * .2f, float(2 * kDrift - 2)), drift = gone < float(kDrift - 1) ? gone : float(2 * kDrift - 2) - gone;
        const int whole = int(drift), part = int((drift - float(whole)) * 256);
        const uint8_t *const cloud = Along(v, kClouds, unsigned(y)) - (kDrift - whole), *const halo = Along(v, kHalo, unsigned(y));
        for (int x = 0; x < Field::kSpan; ++x) {
            const int c = (cloud[x] * (256 - part) + cloud[x + 1] * part) >> 8; const float h = float(halo[x]) / 255, glow = h * (.35f + .75f * float(c) / 255), dim = .7f + .3f * std::min(1.f, h * 2);   // (the sheet's own circle of light round the moon, its edge made soft)
            const auto& t = kCloud[size_t(c)]; sky[x] = 0xff000000u | mk5look::Pack(std::clamp((t[0] * deep + 190 * glow) * dim, 3.f, 255.f), std::clamp((t[1] * deep + 225 * glow) * dim, 5.f, 255.f), std::clamp((t[2] * deep + 160 * glow) * dim, 5.f, 255.f));
        }
    }
    // The edges of the tombs and the trees against the Graveyard's sky, lit from behind: kMade's, each frame, from what the
    // scenery shows (`behind(x, y)`: its pen at a column and row of this view).
    template<class Behind> void Edges(bool in_wide, int columns, Behind&& behind) {
        if (!(made_arenas >> kGraveyard & 1) || picture[kSmoke] == kNothing) return;
        static const auto kEdge = [] { std::array<uint8_t, Field::kSpan> t{}; for (int x = 0; x < Field::kSpan; ++x) t[size_t(x)] = uint8_t(255 * std::exp(-std::abs(float(x - 176)) / 260)); return t; }();
        int hills = -1, sky = -1; for (int s = 0; s < 128; ++s) if (held[size_t(s)] == 0xffc47fe0) hills = s; else if (held[size_t(s)] == kClear) sky = s << 8 | 63;
        const size_t from = size_t((in_wide ? wide : narrow).column[kMade]); const int left = in_wide ? 0 : 67, down = top[kHalo] - Field::kAbove;
        for (int y = 0; y < 254; ++y) {
            uint8_t* const to = &made[size_t(y) * kStride + from]; std::fill_n(to, columns, uint8_t(0));
            if (y < 2 || y + down >= 158) continue;
            for (int x = 1; x < columns; ++x) if (const int pen = behind(x - 1, y - 2); pen >> 8 == hills || (pen == sky && y + down < 132)) to[x] = kEdge[size_t(x + left)];
        }
    }
    // The sheets' specks(), rising: each from the bottom of its reach to the top at its own pace, swaying, born and gone in the dark.
    void Sparks(unsigned seed, size_t count, float highest, float lowest, float pace, uint32_t colour, std::initializer_list<Lamp> on, int camera, int down) {
        struct Spark { float x, y, bright; bool big; };
        static std::array<std::vector<Spark>, 32> all; std::vector<Spark>& mine = all[seed % 32]; constexpr float kReach = 900;
        if (mine.empty()) {
            mine.resize(count); Random next(seed);
            for (Spark& q : mine) q.x = next() * kReach;
            for (Spark& q : mine) q.y = next() * (lowest - highest);
            for (Spark& q : mine) q.bright = .35f + .65f * next();
            for (Spark& q : mine) q.big = next() < .5f;
        }
        const float high = lowest - highest;
        for (const Spark& q : mine) {
            const float gone = std::fmod(q.y - float(tick % 1000000u) * (.25f + .5f * q.bright) , high), y = gone < 0 ? gone + high : gone, sway = 3 * std::sin(float(tick % 1000000u) * .04f + q.x);
            const float bright = q.bright * std::clamp(y / 30, 0.f, 1.f) * std::clamp((high - y) / 12, 0.f, 1.f);
            const int row = int(highest + y) - down; if (row < 0 || row > 252) continue;
            for (const View* v : {&wide, &narrow}) if (v == &wide || apart) {
                const float at = std::fmod(q.x + sway + kReach * 2 - float(v == &wide ? std::clamp(camera, 67, 734) : camera) * pace, kReach); const int x = int(at); if (x >= Field::kFrame - 1) continue;
                for (const Lamp k : on) {
                    uint32_t* const to = &drawn[size_t(k - kSmoke) * made.size() + size_t(row) * kStride + (v == &wide ? 0 : Field::kSpan - 67) + size_t(x)];
                    const auto put = [&](size_t i, float f) { to[i] = (to[i] & 0xff000000) | mk5look23::Add(to[i], Faded(colour, f)); };
                    if (v == &narrow && x < 67) continue;
                    put(0, bright); if (q.big) { put(1, bright * .5f); put(kStride, bright * .4f); }
                }
            }
        }
    }
    template<class Rom> static float Fade(Rom&& rom, uint32_t palette, const uint16_t* live) {   // the slot's live colours against the ROM's (mk5look23::Read's)
        const unsigned count = std::min(unsigned(rom(palette)), 256u); unsigned was = 0, now = 0;
        for (unsigned i = 0; i < count; ++i) { was += mk5look::Sum(rom(palette + 16 + 16 * i)); now += mk5look::Sum(live[i]); }
        return was ? std::min(1.f, float(now) / float(was)) : 1.f;
    }
    static uint32_t Faded(uint32_t c, float f) { return mk5look::Pack(float(c >> 16 & 255) * f, float(c >> 8 & 255) * f, float(c & 255) * f); }
    // The arena's look before this header gives way to the new one (Street, Bridge and Graveyard had one).
    bool Replaces(mk5look23::Look l) const { return on && ((l == mk5look23::Look::graveyard && made_arenas >> kGraveyard & 1) || (l == mk5look23::Look::street && made_arenas >> kStreet & 1) || (l == mk5look23::Look::sunset && made_arenas >> kBridge & 1)); }
    bool Of(uint16_t pen) const { return ruled[pen >> 8 & 127]; }
    static constexpr bool Painted(unsigned lamp) { return lamp >= kNight && lamp != kMade; }
    static constexpr uint32_t kNothing[Field::kSpan] = {};   // a picture's row with no colour
    const uint8_t* Along(const View& v, unsigned k, unsigned row) const {   // a picture's: its colours' bytes
        const size_t at = size_t(std::max(0, std::clamp(int(row) + top[k], 0, Field::kHeight - 1) * width[k] + v.column[k]));
        return Painted(k) ? reinterpret_cast<const uint8_t*>(picture[k] == kNothing ? kNothing : picture[k] + at) : light[k] + at;
    }
    using Row = std::array<const uint8_t*, kLights + 1>;   // each lamp's light along a frame row, by a pen's lamp
    Row At(const View& v, unsigned row) const {
        Row r{};
        for (unsigned k = 0; k < kLights; ++k) if (light[k] || Painted(k)) r[k + 1] = Along(v, k, row);
        return r;
    }
    uint32_t At(uint16_t pen, const View& v, unsigned x, unsigned row) const {
        const Pen& p = pens[pen & 0x7fff]; if (!p.lamp) return p.base;
        x = std::min(x, unsigned(Field::kFrame - 1)); const uint8_t* const l = Along(v, p.lamp - 1u, row);
        return p.how >= kWashed ? Over(p, l[x], reinterpret_cast<const uint32_t*>(Along(v, p.wash - 1u, row))[x]) : By(p, l, x);
    }
    // By row, for the loops over a frame: always inline (a call a pixel costs more than the light).
    [[gnu::always_inline]] uint32_t At(uint16_t pen, const Row& row, unsigned x) const { const Pen& p = pens[pen & 0x7fff]; return p.how >= kWashed ? Over(p, row[p.lamp][x], reinterpret_cast<const uint32_t*>(row[p.wash])[x]) : p.lamp ? By(p, row[p.lamp], x) : p.base; }
    [[gnu::always_inline]] static uint32_t By(const Pen& p, const uint8_t* row, unsigned x) {
        if (p.how != kPaint) return Lit(p, row[x]);
        const uint32_t c = reinterpret_cast<const uint32_t*>(row)[x];
        return !c ? p.base : p.light == 256 ? c & 0xffffff : Faded(c, float(p.light) / 256);
    }
    [[gnu::always_inline]] static uint32_t Over(const Pen& p, uint32_t l, uint32_t w) { return p.how == kWashed ? Washed(p, l, w) : Veiled(p, l, w); }
    [[gnu::always_inline]] static uint32_t Veiled(const Pen& p, uint32_t l, uint32_t w) {   // the pen lit, then the picture over it
        constexpr uint64_t kByte = 0xff0000ff00ff, kMore = 0x1ff0001ff01ff, kOne = 0x10000010001;
        const auto wide = [](uint32_t c) { return uint64_t(c & 0xff00) << 32 | (c & 0xff00ff); };
        uint64_t sum = wide(p.base) + ((p.light * l + 0x800000800080) >> 8 & kByte); sum = (sum | (sum >> 8 & kOne) * 255) & kByte;
        sum = (sum * (256 - (w >> 24)) >> 8 & kByte) + ((wide(w) * p.grain) >> 7 & kMore); sum |= ((sum >> 8 | sum >> 9) & kOne) * 255;
        return uint32_t(sum & 0xff00ff) | uint32_t(sum >> 32 & 0xff00);
    }
    [[gnu::always_inline]] static uint32_t Washed(const Pen& p, uint32_t l, uint32_t w) {   // the three channels at once, no branch: nearly every pixel of the Temple
        constexpr uint64_t kByte = 0xff0000ff00ff, kMore = 0x1ff0001ff01ff, kOne = 0x10000010001;
        const auto wide = [](uint32_t c) { return uint64_t(c & 0xff00) << 32 | (c & 0xff00ff); };
        uint64_t sum = wide(p.base) + ((p.light * l + 0x800000800080) >> 8 & kByte) + ((wide(w) * p.grain) >> 7 & kMore);
        sum |= ((sum >> 8 | sum >> 9) & kOne) * 255;
        return uint32_t(sum & 0xff00ff) | uint32_t(sum >> 32 & 0xff00);
    }
    [[gnu::always_inline]] static uint32_t Lit(const Pen& p, uint32_t l) {
        if (!l) return p.base;
        const auto rgb = [](uint64_t x) { return uint32_t(x >> 8 & 0xff00ff) | uint32_t(x >> 40 & 0xff00); };
        constexpr uint64_t kHalf = 0x800000800080;
        if (p.how == kAdd) return p.base + rgb(p.light * l + kHalf);
        if (p.how == kMix) return rgb((uint64_t(p.base & 0xff00) << 32 | (p.base & 0xff00ff)) * (256 - l) + p.light * l + kHalf);
        return mk5look23::Add(p.base, rgb(p.light * l + kHalf));
    }
};
}
