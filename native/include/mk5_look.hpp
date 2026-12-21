#pragma once
#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <utility>
#include <vector>
// MK1 Remastered stage looks (approved by the user on sheets, 06/12 and 18/12/2026; docs: the plans of 2026-12-06 and
// 2026-12-18): a new sky over The Courtyard (sunset) and Palace Gates (rain), the Throne Room in old blood (its room's
// colours and a blood sky in the windows), a brick-red moon over The Pit (a wine sky with its glare, plum clouds with a
// lit rim) and the Warrior Shrine, red eyes and blood over the lair. Only the Remastered presentation (Mk5Scanout with a presentation); the game's
// state and the Original raster never change. A pixel's class comes from its pen: the ROM palette its slot holds and
// its colour index, under the arena's key palette (address-only facts of MK1 L5.0, recovered locally from the user's
// ROM; no colour of the ROM is kept here). The colours are this project's art direction, the sheets' panels; each look
// follows the game's fades (the live colour, or the slot's fade for the constant terms), so a fade to black stays black.
namespace mk5look {
enum class Arena : uint8_t { none, courtyard, palace, pit, throne, lair, shrine, tym, pitfloor };   // appended only: the scanout saves the arena's byte; the last two only for mk5art (Read never gives them)
enum Class : uint8_t { kPlain, kSky, kMountain, kCloud, kMoon, kGlass, kEye, kChain, kTunnel, kRoom, kRock };
// An arena: a palette held only while it is on screen (the fights, the round's start and end, the attract's demos).
struct Key { uint32_t palette; Arena arena; };
inline constexpr Key kKeys[] = {{0xffe854c0, Arena::courtyard}, {0xffea8d10, Arena::palace}, {0xffe8c440, Arena::pit},
                                {0xffea6dc0, Arena::throne}, {0xffe953f0, Arena::lair}, {0xffe81360, Arena::shrine}};
// A class: the slot's ROM palette and its indices (mask over 0..63; 0: every index), the palette's other indices being
// `rest`. The sky is the page clear's pen (slot 0, index 63: FillXY's 0x003f) and, under the moon, the sky's colour inside
// the mountains' art.
struct Rule { Arena arena; uint32_t palette; Class cls; uint64_t indices; Class rest = kPlain; };
inline constexpr uint64_t kSkyPen = uint64_t(1) << 63, kHillSky = (1ull << 13) | (1ull << 17) | (1ull << 18) | (1ull << 22) | (1ull << 25);
inline constexpr Rule kRules[] = {
    {Arena::courtyard, 0xffe9f870, kSky, kSkyPen}, {Arena::courtyard, 0xffe848a0, kMountain, 0},
    {Arena::palace, 0xffe9f870, kSky, kSkyPen}, {Arena::palace, 0xffe848a0, kMountain, 0}, {Arena::palace, 0xffea8d10, kCloud, 0},
    {Arena::pit, 0xffe9f870, kSky, kSkyPen}, {Arena::pit, 0xffea9940, kSky, kHillSky, kRock},   // the far rocks: the rest of that art
    {Arena::pit, 0xffea9120, kMoon, 0}, {Arena::pit, 0xffea9530, kCloud, 0},
    {Arena::shrine, 0xffe9f870, kSky, kSkyPen}, {Arena::shrine, 0xffea9940, kSky, kHillSky | 1ull << 21}, {Arena::shrine, 0xffea9120, kMoon, 0},
    {Arena::throne, 0xffe9f870, kSky, kSkyPen}, {Arena::throne, 0xffe848a0, kGlass, 0},   // the mountains seen through the windows
    // The room: wall and lattice, floor, carpet, pillars, the throne and its canopy, the far layer in the windows; ffe93850
    // was seen only as a pen the wide layer booked (Frame::Booked). The key palette (the figure on the throne) stays out.
    {Arena::throne, 0xffe91ff0, kRoom, 0}, {Arena::throne, 0xffe92400, kRoom, 0}, {Arena::throne, 0xffe94070, kRoom, 0},
    {Arena::throne, 0xffe93c60, kRoom, 0}, {Arena::throne, 0xffe92810, kRoom, 0}, {Arena::throne, 0xffe91be0, kRoom, 0},
    {Arena::throne, 0xffe93030, kRoom, 0}, {Arena::throne, 0xffe93850, kRoom, 0}, {Arena::throne, 0xffe92c20, kRoom, 0},
    {Arena::lair, 0xffeaa470, kEye, 0}, {Arena::lair, 0xffe945e0, kChain, 0},
    {Arena::lair, 0xffe94e10, kTunnel, 0},   // the tunnel and the skeleton: the eyes' glow lands on its black
};
// The panels' colours (stages.py of the sheets approved on 06/12; throne2.py and pit2.py of 18/12's).
struct Stop { float at, r, g, b; };
struct Tint { float mul[3], add[3], sat; };
inline constexpr Stop kSunset[] = {{0, 48, 30, 78}, {.22f, 112, 50, 98}, {.42f, 222, 108, 82}, {.58f, 250, 178, 110}, {1, 250, 178, 110}};
inline constexpr Stop kRain[] = {{0, 70, 80, 90}, {.5f, 140, 150, 154}, {1, 164, 170, 172}};
inline constexpr Stop kBloodSky[] = {{0, 34, 4, 8}, {.2f, 84, 12, 14}, {.4f, 132, 28, 22}, {.56f, 170, 50, 32}, {1, 170, 50, 32}};   // Throne A (18/12)
inline constexpr Tint kDusk{{.55f, .42f, .62f}, {18, 6, 22}, .6f};          // Courtyard A: the mountains in purple silhouette
inline constexpr Tint kMist{{.75f, .8f, .82f}, {30, 32, 34}, .3f};          // Palace B: cold mist on the mountains
inline constexpr Tint kStorm{{.6f, .64f, .68f}, {0, 0, 0}, .3f};            // Palace B: the clouds
inline constexpr Tint kPane{{.35f, .45f, .85f}, {4, 4, 14}, 1};             // Throne: the panes' tone (06/12's), which 18/12's dark brown is graded from
// Pit B and Shrine A (18/12): the sky's rows, the moon's and the clouds' light through their ramps.
inline constexpr Stop kWine[] = {{0, 8, 0, 8}, {.22f, 34, 3, 12}, {.48f, 52, 5, 13}, {.70f, 64, 8, 14}, {.80f, 46, 6, 12}, {1, 24, 3, 9}};
inline constexpr Stop kBrick[] = {{0, 36, 7, 8}, {.3f, 92, 24, 19}, {.6f, 146, 46, 32}, {.85f, 188, 76, 50}, {1, 216, 112, 78}};
inline constexpr Stop kPlum[] = {{0, 12, 3, 10}, {.35f, 40, 18, 34}, {.65f, 78, 36, 50}, {.86f, 150, 66, 66}, {1, 206, 100, 82}};
// The moon's disc (its art's box centre is the disc's) and the light around it by the distance past its limb, a table half
// a pixel apart: flare, The Pit's red glare on the sky; glow, the moon's own (The Pit's, the Shrine's shorter one).
inline constexpr float kDisc = 36.6f, kGlow = kDisc + 39;   // kGlow: where the Shrine's glow ends (under half a level)
struct Halo { float flare, pit, shrine; };
inline const std::array<Halo, 800> kHalo = [] {
    std::array<Halo, 800> h{};
    for (size_t k = 0; k < h.size(); ++k) {
        const float t = float(k) / 2;
        h[k] = {std::exp(-t / 80), .13f * std::exp(-t / 4) + .05f * std::exp(-t / 26), .16f * std::exp(-t / 3) + .05f * std::exp(-t / 12)};
    }
    return h;
}();
// The looks by place: the boxes of the arts they need, drawn on each page since its build began (Mk5LiveVideo::LookPage
// at the builder, after the page clear; Look at each DMA). Address-only facts of MK1 L5.0: the moon of The Pit (its halo
// and the clouds near it), the chain and run under each shackle of the lair (the blood), the tunnel's eyes (their glow).
enum ArtKind : uint8_t { kMoonArt, kChainArt, kEyeArt };
struct ArtFact { uint32_t source; uint16_t width, height; ArtKind kind; };   // width, height 0: any size
inline constexpr ArtFact kArts[] = {{0x259db40, 77, 74, kMoonArt}, {0x29266f4, 24, 60, kChainArt},
                                    {0x26049ce, 0, 0, kEyeArt}, {0x2604a0a, 0, 0, kEyeArt}};
inline int FindArt(uint32_t source, unsigned width, unsigned height) {
    for (const ArtFact& a : kArts) if (a.source == source && (!a.width || (a.width == width && a.height == height))) return a.kind;
    return -1;
}
// A draw's whole art box in VRAM (mk5draw::ArtCorner: the column signed, the row with its page) and its flips.
struct Box {
    int16_t left = 0; uint16_t top = 0, width = 0, height = 0; uint8_t kind = 0; bool flip_x = false, flip_y = false;
    bool operator==(const Box& o) const { return left == o.left && top == o.top && width == o.width && height == o.height && kind == o.kind && flip_x == o.flip_x && flip_y == o.flip_y; }
    static int Wrap(int d) { return ((d + 256) & 511) - 256; }
    int Dx(unsigned column) const { return Wrap(int(column) - left); }   // from the box's left column (unflipped)
    int Dy(unsigned line) const { return Wrap(int(line) - int(top)); }
    // The art's column and row at a VRAM column and line, -1 outside the box.
    int Col(unsigned column) const { const int d = Dx(column); return d < 0 || d >= width ? -1 : flip_x ? width - 1 - d : d; }
    int Row(unsigned line) const { const int d = Dy(line); return d < 0 || d >= height ? -1 : flip_y ? height - 1 - d : d; }
    template <class A> friend void Fields(A& a, Box& b) { a(b.left, b.top, b.width, b.height, b.kind, b.flip_x, b.flip_y); }
};
inline std::pair<const uint16_t*, int> AtEdge() { return {nullptr, 0}; }   // Frame::Place's around: no direct neighbours
inline constexpr size_t kMostBoxes = 48;   // a page never rebuilt keeps at most these
inline constexpr int kGlowReach = 3;       // the eyes' glow: the pixels around an eye it reaches (1x)
using Boxes = std::array<std::vector<Box>, 2>;

inline unsigned Sum(uint16_t c) { return (c >> 10 & 31) + (c >> 5 & 31) + (c & 31); }
inline uint32_t Pack(float r, float g, float b) {
    const auto c = [](float v) { return uint32_t(std::clamp(v, 0.f, 255.f) + .5f); };
    return c(r) << 16 | c(g) << 8 | c(b);
}
// rgb a of the way to another colour.
inline uint32_t Mix(uint32_t rgb, uint32_t to, float a) {
    const auto m = [&](unsigned s) { const float f = float(rgb >> s & 255); return f + (float(to >> s & 255) - f) * a; };
    return Pack(m(16), m(8), m(0));
}
// A ramp's colour at t, times gain.
struct Rgb { float r, g, b; };
template <size_t N> Rgb Ramp(const Stop (&s)[N], float t, float gain) {
    size_t k = 0; while (k + 2 < N && t > s[k + 1].at) ++k;
    const float u = s[k + 1].at > s[k].at ? std::clamp((t - s[k].at) / (s[k + 1].at - s[k].at), 0.f, 1.f) : 0.f;
    const auto lerp = [&](float a, float b) { return (a + (b - a) * u) * gain; };
    return {lerp(s[k].r, s[k + 1].r), lerp(s[k].g, s[k + 1].g), lerp(s[k].b, s[k + 1].b)};
}
// A vertical gradient at a frame row (the sheets' rows over the 4x frame, sampled at the 1x row's centre), times gain.
template <size_t N> uint32_t Gradient(const Stop (&s)[N], unsigned row, unsigned height, float gain) {
    const Rgb c = Ramp(s, std::clamp((4.f * float(row) + 1.5f) / (4.f * float(height) - 1.f), 0.f, 1.f), gain);
    return Pack(c.r, c.g, c.b);
}
// tint() of the sheets on a live colour; the constant term follows the slot's fade (gain).
inline uint32_t Apply(const Tint& t, uint32_t rgb, float gain) {
    const float c[3] = {float(rgb >> 16 & 255), float(rgb >> 8 & 255), float(rgb & 255)}, g = (c[0] + c[1] + c[2]) / 3;
    float o[3];
    for (int k = 0; k < 3; ++k) o[k] = (g + (c[k] - g) * t.sat) * t.mul[k] + t.add[k] * gain;
    return Pack(o[0], o[1], o[2]);
}
inline float Luma(uint32_t rgb) { return .299f * float(rgb >> 16 & 255) + .587f * float(rgb >> 8 & 255) + .114f * float(rgb & 255); }
// Throne A of 18/12 ("old blood", throne2.py's grade): one colour -> colour map of the room, by the colour's own hue. The
// wall's pure reds go to oxblood, the orange-reds (carpet, pillars) to carmine, the golds stay bright, the rest (lattice,
// marble, silver) goes to iron and dark stone, its contrast taken from the unfaded light (fade: the slot's).
inline uint32_t OldBlood(uint32_t rgb, float fade) {
    const float r = float(rgb >> 16 & 255), g = float(rgb >> 8 & 255), b = float(rgb & 255), most = std::max({r, g, b, 1.f});
    const auto smooth = [](float x, float lo, float hi) { const float t = std::clamp((x - lo) / (hi - lo), 0.f, 1.f); return t * t * (3 - 2 * t); };
    const float rho = std::clamp((r - std::max(g, b)) / most, 0.f, 1.f), gam = std::clamp((std::min(r, g) - b) / most, 0.f, 1.f);
    const float wall = smooth(rho, .90f, .99f), red = smooth(rho, .35f, .70f) * (1 - wall), gold = smooth(gam, .03f, .14f) * (1 - wall - red);
    const float stone = (1 - wall - red - gold) * std::pow(std::clamp(Luma(rgb) / (175 * std::max(fade, 1 / 256.f)), .05f, 1.4f), .35f);
    const float pure = wall * r / 255;
    return Pack(pure * 122 + r * (red * .56f + gold * .96f + stone * .42f), pure * 8 + g * (red * .26f + gold * .84f + stone * .42f),
                pure * 16 + b * (red * .40f + gold * .58f + stone * .44f));
}
// The sky and the moon of a moonlit frame remembered by place (a cache, not state): such a pixel's colour is one of its
// class, live colour, screen column and frame row while the moon's box and the frame's fades stay (Frame::Place). A frame
// row forgets when what lit it changes (Frame::Light, each line).
struct Lit {
    struct Entry { uint32_t in = 0, out = 0; };   // in: the class << 24 | the live colour (0: none)
    struct By {
        Arena arena = Arena::none; unsigned height = 0; float sky = 0, moon = 0; uint32_t night = 0; int left = 0, width = 0, tall = 0, dy = 0;
        bool operator==(const By& o) const { return arena == o.arena && height == o.height && sky == o.sky && moon == o.moon && night == o.night && left == o.left && width == o.width && tall == o.tall && dy == o.dy; }
    };
    static constexpr int kFirst = -80; static constexpr unsigned kWidth = 560;   // the screen's columns kept: the wide frame's and a moved window's
    std::vector<Entry> e; std::vector<By> by; Entry* row = nullptr;   // row: the line's (null: no moon on it)
};
// One frame's look: the arena, each slot's rule and fade, the sky's fade. Read from the RAM at the frame's first line (a
// cache of the RAM, not state).
struct Frame {
    Arena arena = Arena::none;
    std::array<uint8_t, 128> rule{};       // a slot's rule in kRules, + 1 (0: none)
    std::array<float, 128> fade{};         // a ruled slot's fade (palette RAM against its ROM palette), at most 1
    float sky = 1;                         // the sky pen's light against the arena's full sky
    float moon = 1;                        // the moon's slot's fade
    uint32_t night = 0;                    // the sky pen's live colour (the Shrine's sky)
    unsigned height = 0;
    bool art = false;                      // the arena's look of 20/12 (MK1_DARK_STAGES' bit, Arena - 1); off: the look before it
    explicit operator bool() const { return arena != Arena::none; }
    bool operator==(const Frame& o) const { return arena == o.arena && rule == o.rule && fade == o.fade && sky == o.sky && moon == o.moon && night == o.night && height == o.height && art == o.art; }
    // The sky pen's light against the arena's full sky (RGB555): the game fades the sky on its own pace (FFC98CC0 copies
    // it into the palette), not with the scenery's palettes.
    void Sky(uint16_t live, uint16_t full) { const unsigned f = Sum(full); sky = f ? std::min(1.f, float(Sum(live)) / float(f)) : 1.f; }
    Class Of(uint16_t pen) const {
        if (arena == Arena::none || (pen & 0x8000)) return kPlain;
        const unsigned r = rule[pen >> 8 & 0x7f]; if (!r) return kPlain;
        const Rule& u = kRules[r - 1]; const unsigned i = pen & 0xff;
        return !u.indices || (i < 64 && (u.indices >> i & 1)) ? u.cls : u.rest;
    }
    // The class of a pen the wide layer booked: by the ROM palette its slot takes there (Layer::booked_pointer), not the RAM's.
    Class Booked(uint32_t palette, unsigned index) const {
        for (const Rule& u : kRules) if (u.arena == arena && u.palette == palette) return !u.indices || (index < 64 && (u.indices >> index & 1)) ? u.cls : u.rest;
        return kPlain;
    }
    // The colour of a pen shown at a frame row (rgb: its live colour, 0x00RRGGBB): the pen-only looks.
    uint32_t Pen(uint16_t pen, uint32_t rgb, unsigned row) const { return Colour(Of(pen), fade[pen >> 8 & 0x7f], rgb, row); }
    // The same by class (f: the fade of the pen's slot, or the layer's dim for a booked pen).
    uint32_t Colour(Class c, float f, uint32_t rgb, unsigned row) const {
        if (c == kPlain) return rgb;
        switch (arena) {
        case Arena::courtyard: return c == kSky ? Gradient(kSunset, row, height, sky) : c == kMountain ? Apply(kDusk, rgb, f) : rgb;
        case Arena::palace: return c == kSky ? Gradient(kRain, row, height, sky) : c == kMountain ? Apply(kMist, rgb, f) : c == kCloud ? Apply(kStorm, rgb, f) : rgb;
        case Arena::pit: {   // Pit B (pit2.py's b_): the pens' part; the sky's glare, the moon and the clouds' rim are by place
            if (c == kSky) return Far(row);
            const float light = Luma(rgb);
            if (c == kCloud) { const Rgb p = Ramp(kPlum, std::clamp((light / std::max(f, 1 / 256.f) - 24) / 130, 0.f, 1.f), f); return Pack(p.r, p.g, p.b); }
            if (c == kRock) { const float k = std::min(light / 90, 1.3f * f); return Pack(52 * k, 12 * k, 30 * k); }
            return rgb;
        }
        case Arena::throne:
            if (c == kSky) return Gradient(kBloodSky, row, height, sky);
            if (c == kGlass) { const float l = Luma(Apply(kPane, rgb, f)) / 40; return Pack(30 * l, 5 * l, 8 * l); }
            return c == kRoom ? OldBlood(rgb, f) : rgb;
        case Arena::lair:
            if (c == kEye) {   // Lair B: red_eyes(4.2)
                const float l = (float(rgb >> 16 & 255) + float(rgb >> 8 & 255) + float(rgb & 255)) / 3;
                return Pack(l * 4.2f, l * .168f, l * .112f);
            }
            return rgb;
        default: return rgb;
        }
    }
    bool Moonlit() const { return arena == Arena::pit || arena == Arena::shrine; }
    // The sky far from the moon at a frame row: The Pit's wine rows at their far light, the Shrine's own colour.
    uint32_t Far(unsigned row) const { return arena == Arena::pit ? Gradient(kWine, row, height, sky * .8f) : night; }
    // A pen's fade: the sky pen's own (Sky), any other ruled slot's.
    float Fade(uint16_t pen) const { return (pen & 0x7fff) == 0x003f ? sky : fade[pen >> 8 & 0x7f]; }
    // The boxes a page line's looks by place need (empty: the line has none). The moon's box comes with its left as the
    // screen's column (origin: the line's first VRAM column): its light reaches further than VRAM's 512 columns wrap. The
    // Shrine's only on the lines its glow reaches.
    void Near(const std::vector<Box>& page, unsigned line, unsigned origin, std::vector<Box>& out) const {
        out.clear();
        for (const Box& b : page) {
            const int d = b.Dy(line);
            if (b.kind == kMoonArt && Moonlit()) {
                if (arena == Arena::shrine && std::fabs(float(d) - float(b.height - 1) / 2) >= kGlow) continue;
                out.push_back(b); out.back().left = int16_t(Box::Wrap(b.left - int(origin & 511)));
            } else if ((arena == Arena::lair && b.kind == kChainArt && b.Row(line) >= 0) ||
                       (arena == Arena::lair && b.kind == kEyeArt && d >= -kGlowReach && d < b.height + kGlowReach)) out.push_back(b);
        }
    }
    // The screen's columns a line's looks by place reach (boxes: Near's; the first, past the last): all of them, but under
    // the Shrine's moon, whose light ends kGlow from its centre's column (Place leaves the rest as it is).
    std::pair<int, int> Reach(const std::vector<Box>& boxes) const {
        if (boxes.empty()) return {0, 0};
        if (arena != Arena::shrine) return {INT_MIN, INT_MAX};
        const Box& b = boxes.front(); const int w = b.width - 1, m = int(std::ceil(2 * kGlow));   // |2 (x - left) - w| < m
        return {b.left + ((w - m) >> 1) + 1, b.left + ((w + m + 1) >> 1)};
    }
    // The line's remembered row (lit.row), at a page line and frame row under Near's boxes.
    void Light(Lit& lit, const std::vector<Box>& boxes, unsigned line, unsigned row) const {
        lit.row = nullptr;
        if (!Moonlit() || boxes.empty() || row >= height) return;
        if (lit.by.size() != height) { lit.by.assign(height, {}); lit.e.assign(size_t(height) * Lit::kWidth, {}); }
        const Box& b = boxes.front();
        const Lit::By now{arena, height, sky, moon, night, b.left, b.width, b.height, b.Dy(line)};
        lit.row = lit.e.data() + size_t(row) * Lit::kWidth;
        if (!(lit.by[row] == now)) { lit.by[row] = now; std::fill_n(lit.row, Lit::kWidth, Lit::Entry{}); }
    }
    // The looks by place over a pixel's look (rgb: Pen's), at a column and page line of the pixels pen_at(column, line)
    // reads (VRAM's or the wide layer's; a neighbour may be off them: pen_at's care), the screen's column x and frame row.
    // Under the moon (Pit B, Shrine A; looks.py's blood_moon): the sky lit around the moon, the moon's body by the art's
    // light with a clean limb, the clouds' lit rim; Lair B: the blood on the runs, the eyes' glow on the tunnel's black. Each
    // constant follows the fade of the pen it lands on (or the eye's; at the limb, the sky's and the moon's).
    template <class PenAt, class Around>
    uint32_t Place(uint16_t pen, uint32_t rgb, unsigned column, unsigned line, int x, unsigned row, const std::vector<Box>& boxes, const Lit& lit, PenAt&& pen_at, Around&& around) const {   // not `near`: <windows.h> defines it empty
        const Class c = Of(pen);
        if (Moonlit() && (c == kSky || c == kMoon || c == kCloud) && !boxes.empty()) {
            // A sky's or a moon's pixel is one of its live colour and place while the line's row stands (Light): remembered.
            Lit::Entry* const kept = lit.row && c != kCloud && unsigned(x - Lit::kFirst) < Lit::kWidth && (c == kSky || Fade(pen) == moon) ? lit.row + (x - Lit::kFirst) : nullptr;
            const uint32_t in = uint32_t(c) << 24 | (rgb & 0xffffff);
            if (kept && kept->in == in) return kept->out;
            const uint32_t out = Moon(c, pen, rgb, column, line, x, row, boxes.front(), pen_at, around);
            if (kept) *kept = {in, out};
            return out;
        }
        return Lair(c, pen, rgb, column, line, boxes, pen_at);
    }
    // Place under a moon, by its box (one per page: the probe's record lookboxes; its left the screen's, Near).
    // around(): the pixel among its neighbours and their line's length (AtEdge: at an edge, pen_at reads them).
    template <class PenAt, class Around>
    uint32_t Moon(Class c, uint16_t pen, uint32_t rgb, unsigned column, unsigned line, int x, unsigned row, const Box& b, PenAt&& pen_at, Around&& around) const {
        const bool pit = arena == Arena::pit;
        const float dx = float(x - b.left) - float(b.width - 1) / 2, dy = float(b.Dy(line)) - float(b.height - 1) / 2;
        if (!pit && (std::fabs(dx) >= kGlow || std::fabs(dy) >= kGlow)) return rgb;   // d >= |dx|, |dy|
        if (c == kCloud) {   // the rim: a cloud's pixel two steps or less from the sky or the moon, more lit near the moon
            static constexpr int8_t kRim[12][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {2, 0}, {-2, 0}, {0, 2}, {0, -2}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
            const std::pair<const uint16_t*, int> direct = around();
            for (const auto& o : kRim) {
                const uint16_t n = direct.first ? direct.first[o[0] + o[1] * direct.second] : pen_at(unsigned(int(column) + o[0]), unsigned(int(line) + o[1]));
                if ((n ^ pen) < 256) continue;   // its own slot: a cloud
                const Class k = Of(n);
                if (k != kSky && k != kMoon) continue;
                const float f = Fade(pen), d = std::sqrt(dx * dx + dy * dy);
                return Mix(rgb, Pack(214 * f, 104 * f, 84 * f), (.40f + .60f * std::clamp(1 - d / 260, 0.f, 1.f)) * .85f);
            }
            return rgb;
        }
        const float d = std::sqrt(dx * dx + dy * dy);
        const float cover = std::clamp(kDisc + .5f - d, 0.f, 1.f);   // the disc over the pixel: a clean limb
        if (c == kSky && cover <= 0 && !pit && d >= kGlow) return rgb;
        const auto lit = [&](uint32_t away) {   // the sky at d over its far colour (not `far`: <windows.h> defines it empty)
            const float t = std::max(d - kDisc, 0.f) * 2; const size_t i = std::min(size_t(t), kHalo.size() - 2); const float u = std::min(t - float(i), 1.f);
            const Halo& h = kHalo[i], & e = kHalo[i + 1];
            const float lift = pit ? 1 + .25f * std::clamp(1 - d / 300, 0.f, 1.f) : 1, flare = pit ? (h.flare + (e.flare - h.flare) * u) * sky : 0;
            const float glow = (pit ? h.pit + (e.pit - h.pit) * u : h.shrine + (e.shrine - h.shrine) * u) * sky;
            return Rgb{float(away >> 16 & 255) * lift + 36 * flare + 255 * glow, float(away >> 8 & 255) * lift + 4 * flare + 103.09f * glow,
                       float(away & 255) * lift + 6 * flare + 67.82f * glow};   // the glow in the moon's hue (kBrick's fourth stop)
        };
        if (c == kSky && cover <= 0) { const Rgb s = lit(rgb); return Pack(s.r, s.g, s.b); }
        float tone = .45f, f = moon;   // the sky inside the disc: the body's middle tone
        if (c == kMoon) {   // the art's light, its dark edge pens relit
            f = Fade(pen); tone = std::clamp((Luma(rgb) / std::max(f, 1 / 256.f) - 62) / 120, 0.f, 1.f);
            tone += (std::clamp(tone, .42f, 1.f) - tone) * std::clamp((d - (kDisc - 6.5f)) / 4, 0.f, 1.f);
        }
        const float q = std::min(d / kDisc, 1.f);
        const Rgb body = Ramp(kBrick, tone, f * (1 - .45f * q * q * q));   // darker to the limb
        if (cover >= 1) return Pack(body.r, body.g, body.b);
        const Rgb s = lit(c == kSky ? rgb : Far(row));   // a moon pen past the limb is sky
        return Pack(s.r + (body.r - s.r) * cover, s.g + (body.g - s.g) * cover, s.b + (body.b - s.b) * cover);
    }
    // Place in the lair.
    template <class PenAt>
    uint32_t Lair(Class c, uint16_t pen, uint32_t rgb, unsigned column, unsigned line, const std::vector<Box>& boxes, PenAt&& pen_at) const {
        if (arena != Arena::lair) return rgb;
        const float r = float(rgb >> 16 & 255), g = float(rgb >> 8 & 255), b = float(rgb & 255);
        if (c == kChain) {   // a run under a shackle: the art's dark pens inside its rectangle (as the sheet's colours, unfaded)
            const float f = Fade(pen);
            for (const Box& x : boxes) {
                if (x.kind != kChainArt) continue;
                const int ax = x.Col(column), ay = x.Row(line);
                if (ax < 7 || ax > 21 || ay < 16 || ay > 50 || f <= 0 || r + g + b >= 175 * f || r < g) continue;
                const float l = (r + g + b) / 3;
                return Mix(rgb, Pack(l * 1.4f + 10.8f * f, l * .26f, l * .228f), std::clamp(1.15f - float(ay - 16) / 40, .35f, 1.f));
            }
            return rgb;
        }
        if (c != kTunnel || r + g + b >= 12) return rgb;   // the glow lies on the tunnel's black only
        float glow = 0;
        for (const Box& x : boxes) {
            if (x.kind != kEyeArt) continue;
            for (int dy = -kGlowReach; dy <= kGlowReach; ++dy) for (int dx = -kGlowReach; dx <= kGlowReach; ++dx) {
                const unsigned at = unsigned(int(column) + dx) & 511, on = unsigned(int(line) + dy) & 511;
                if (x.Col(at) < 0 || x.Row(on) < 0) continue;
                const uint16_t eye = pen_at(at, on);
                if (Of(eye) == kEye) glow = std::max(glow, Fade(eye) * std::exp(-float(dx * dx + dy * dy) / 2.88f));
            }
        }
        return glow > 0 ? Mix(rgb, Pack(200, 20, 10), .55f * glow) : rgb;
    }
};
// The frame's look from the board: pointer(slot), the ROM palette a used slot holds (0: none); rom(bit), a ROM word;
// ram(pen), the palette RAM. A slot's fade is SlotFade's light ratio; the sky's is set apart (Frame::Sky).
template <class Pointer, class Rom, class Ram>
Frame Read(Pointer&& pointer, Rom&& rom, Ram&& ram, unsigned height) {
    Frame f; f.height = height;
    std::array<uint32_t, 128> held{};
    for (unsigned s = 0; s < held.size(); ++s) held[s] = pointer(s);
    for (const uint32_t p : held) for (const Key& k : kKeys) if (p && p == k.palette) f.arena = k.arena;
    if (f.arena == Arena::none) return f;
    for (unsigned s = 0; s < held.size(); ++s) for (size_t r = 0; r < std::size(kRules); ++r) {
        if (kRules[r].arena != f.arena || kRules[r].palette != held[s]) continue;
        f.rule[s] = uint8_t(r + 1);
        const unsigned count = std::min(unsigned(rom(held[s])), 256u);
        unsigned was = 0, now = 0;
        for (unsigned k = 0; k < count; ++k) { was += Sum(rom(held[s] + 16 + 16 * k)); now += Sum(ram(s * 256 + k)); }
        f.fade[s] = was ? std::min(1.f, float(now) / float(was)) : 1.f;
        if (kRules[r].cls == kMoon) f.moon = f.fade[s];
    }
    return f;
}
// A frame's pen colours remembered (a cache, not state): Frame::Pen is pure in the pen, its live colour and, for a sky
// (Gradient), the row. Begin whenever the Frame changes. One thread at a time.
struct Memo {
    struct Entry { uint32_t gen = 0, rgb = 0, out = 0; uint16_t row = 0; uint8_t cls = kPlain; bool coloured = false; };
    std::vector<Entry> e; uint32_t gen = 0;
    void Begin() { if (e.empty()) e.resize(0x8000); if (!++gen) { std::fill(e.begin(), e.end(), Entry{}); gen = 1; } }
    // Inlined by force: the scanout asks it for every pixel, and the compiler left it out of line once Colour grew.
    __attribute__((always_inline)) inline uint32_t Pen(const Frame& f, uint16_t pen, uint32_t rgb, unsigned row) {
        if (f.arena == Arena::shrine) return rgb;   // no pen has a colour of its own there (Colour): its look is by place
        if ((pen & 0x8000) || e.empty()) return f.Pen(pen, rgb, row);
        Entry& x = e[pen];
        if (x.gen != gen) { x.gen = gen; x.cls = f.Of(pen); x.coloured = false; }
        if (x.cls == kPlain) return rgb;
        const uint16_t r = x.cls == kSky ? uint16_t(row) : 0;
        if (!x.coloured || x.rgb != rgb || x.row != r) { x.out = f.Pen(pen, rgb, row); x.rgb = rgb; x.row = r; x.coloured = true; }
        return x.out;
    }
};
// The same for the pens the wide layer booked: Colour of Booked is pure in the pen, the palette booked (held), the
// layer's dim (of 256), the live colour and, for a sky, the row. Begin whenever the Frame changes.
struct BookedMemo {
    struct Entry { uint32_t gen = 0, held = 0, rgb = 0, out = 0; uint16_t dim = 0, row = 0; uint8_t cls = kPlain; };
    std::vector<Entry> e; uint32_t gen = 1;
    void Begin() { if (!++gen) { std::fill(e.begin(), e.end(), Entry{}); gen = 1; } }
    uint32_t Pen(const Frame& f, uint16_t pen, uint32_t held, unsigned dim, uint32_t rgb, unsigned row) {
        if (e.empty()) e.resize(0x8000);
        Entry& x = e[pen & 0x7fff];
        if (x.gen != gen || x.held != held) { x.gen = gen; x.held = held; x.cls = f.Booked(held, pen & 0xff); x.dim = 0xffff; }
        if (x.cls == kPlain) return rgb;
        const uint16_t r = x.cls == kSky ? uint16_t(row) : 0;
        if (x.dim != dim || x.rgb != rgb || x.row != r) { x.out = f.Colour(Class(x.cls), float(dim) / 256, rgb, row); x.dim = uint16_t(dim); x.rgb = rgb; x.row = r; }
        return x.out;
    }
};
}
